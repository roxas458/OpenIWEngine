// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/zone.hpp"
#include "technique_reader.hpp"
#include <miniz.h>
#include <algorithm>
#include <fstream>
namespace openiw {
namespace {
constexpr std::size_t metadata_limit=16u*1024u*1024u;
std::uint32_t word(std::span<const std::uint8_t> b,std::size_t p){
    return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8)|(std::uint32_t(b[p+2])<<16)|(std::uint32_t(b[p+3])<<24);
}
}
std::optional<ZoneRef> decode_zone_ref(std::uint32_t raw,const std::array<std::uint32_t,9>& blocks){
    if(raw==0)return ZoneRef{ZoneRefKind::null_ref};
    if(raw==0xffffffffu)return ZoneRef{ZoneRefKind::inline_data};
    if(raw==0xfffffffeu)return ZoneRef{ZoneRefKind::insert};
    const auto value=raw-1u,block=value>>28,offset=value&0x0fffffffu;
    if(block>=blocks.size()||offset>=blocks[block])return std::nullopt;
    return ZoneRef{ZoneRefKind::block_offset,block,offset};
}
std::optional<ZoneCatalog> read_zone_catalog(std::span<const std::uint8_t> b){
    if(b.size()<60)return std::nullopt;
    ZoneCatalog out;out.declared_size=word(b,0);out.external_size=word(b,4);
    std::uint64_t total=0;
    for(unsigned i=0;i<9;++i){out.block_sizes[i]=word(b,8+4*i);total+=out.block_sizes[i];}
    if(total>0x3c000000ull)return std::nullopt;
    const auto strings=word(b,44),sp=word(b,48),assets=word(b,52),ap=word(b,56);
    if(strings>65536||assets>250000||(strings&&sp!=0xffffffffu)||(assets&&ap!=0xffffffffu))return std::nullopt;
    if((!strings&&sp!=0&&sp!=0xffffffffu)||(!assets&&ap!=0&&ap!=0xffffffffu))return std::nullopt;
    out.script_strings=strings;
    std::size_t pos=60;
    if(std::size_t(strings)*4>b.size()-pos)return std::nullopt;
    const auto table=pos;pos+=std::size_t(strings)*4;
    for(unsigned i=0;i<strings;++i){
        auto ref=decode_zone_ref(word(b,table+4*i),out.block_sizes);
        if(!ref||ref->kind==ZoneRefKind::insert)return std::nullopt;
        if(ref->kind==ZoneRefKind::inline_data){
            auto tail=b.subspan(pos,std::min<std::size_t>(b.size()-pos,65536));
            auto end=std::find(tail.begin(),tail.end(),0);
            if(end==tail.end()||std::size_t(end-tail.begin())>65535)return std::nullopt;
            pos+=std::size_t(end-tail.begin())+1;
        }
    }
    if(std::size_t(assets)*8>b.size()-pos||pos+std::size_t(assets)*8>metadata_limit)return std::nullopt;
    out.assets.reserve(assets);
    for(unsigned i=0;i<assets;++i){
        auto type=word(b,pos),raw=word(b,pos+4);pos+=8;
        auto ref=decode_zone_ref(raw,out.block_sizes);
        if(type>=33||!ref)return std::nullopt;
        out.assets.push_back({type,*ref});
    }
    out.content_offset=pos;return out;
}
std::optional<ZoneCatalog> inspect_zone_file(const std::filesystem::path& file){
    std::ifstream in(file,std::ios::binary);
    std::array<std::uint8_t,12> header{};
    if(!in.read(reinterpret_cast<char*>(header.data()),header.size())||!inspect_iw3_fastfile(header))return std::nullopt;
    mz_stream stream{};
    if(mz_inflateInit(&stream)!=MZ_OK)return std::nullopt;
    struct End {mz_stream* s;~End(){mz_inflateEnd(s);}} guard{&stream};
    std::array<std::uint8_t,32768> input{},chunk{};
    Bytes prefix;std::size_t next_check=60,compressed=0;
    while(prefix.size()<metadata_limit){
        if(!stream.avail_in){
            in.read(reinterpret_cast<char*>(input.data()),input.size());
            auto n=in.gcount();if(n<=0)return std::nullopt;
            compressed+=static_cast<std::size_t>(n);
            if(compressed>32u*1024u*1024u)return std::nullopt;
            stream.next_in=input.data();stream.avail_in=static_cast<unsigned>(n);
        }
        stream.next_out=chunk.data();stream.avail_out=static_cast<unsigned>(std::min(chunk.size(),metadata_limit-prefix.size()));
        auto capacity=stream.avail_out;auto before=stream.avail_in;
        int rc=mz_inflate(&stream,MZ_NO_FLUSH);
        auto n=capacity-stream.avail_out;
        if(rc!=MZ_OK&&rc!=MZ_STREAM_END)return std::nullopt;
        prefix.insert(prefix.end(),chunk.begin(),chunk.begin()+n);
        if(prefix.size()>=next_check||rc==MZ_STREAM_END){
            if(auto catalog=read_zone_catalog(prefix))return catalog;
            next_check=std::min(metadata_limit,std::max(prefix.size()+1,prefix.size()*2));
        }
        if(rc==MZ_STREAM_END||(n==0&&before==stream.avail_in))break;
    }
    return read_zone_catalog(prefix);
}

std::optional<std::span<const std::uint8_t>> resolve_zone_range(const ZoneRef& ref,const ZoneBlocks& blocks,std::size_t length){
    if(ref.kind!=ZoneRefKind::block_offset||ref.block>=blocks.size())return std::nullopt;
    const auto block=blocks[ref.block];
    if(ref.offset>=block.size()||length>block.size()-ref.offset)return std::nullopt;
    return block.subspan(ref.offset,length);
}
std::optional<ZonePrefixResult> deserialize_zone_prefix(std::span<const std::uint8_t> bytes){
    if(bytes.size()>128u*1024u*1024u)return std::nullopt;
    const auto catalog=read_zone_catalog(bytes);
    if(!catalog)return std::nullopt;
    ZonePrefixResult out;std::size_t pos=catalog->content_offset;
    detail::TechniqueReader graphics(bytes,*catalog);
    std::size_t name_bytes=0;
    constexpr std::size_t name_budget=16u*1024u*1024u;
    for(const auto& item:catalog->assets){
        // IW3 RawFile: name pointer, length, buffer pointer, then inline name and buffer.
        // Never skip unknown asset payloads or guess their serialized size.
        if(item.type==5){
            auto name=graphics.read(pos,item.ref,out.next_asset);
            if(!name){out.stop_reason="MaterialTechniqueSet: "+graphics.error();out.stop_offset=graphics.offset();break;}
            auto end=graphics.offset();
            if(name->size()>name_budget-name_bytes){out.stop_reason="Prefix name memory budget";out.stop_offset=pos;break;}
            name_bytes+=name->size();
            out.reused_graphics_refs=graphics.reused();out.shader_bytes=graphics.shader_bytes();
            out.named.push_back({item.type,std::move(*name),end-pos});++out.next_asset;pos=end;continue;
        }
        if((item.type!=31&&item.type!=15)||item.ref.kind!=ZoneRefKind::inline_data){
            out.stop_reason="Unsupported asset type or reference: "+std::to_string(item.type);out.stop_offset=pos;break;
        }
        const auto start=pos;
        auto stop=[&](const char* reason){out.stop_reason=reason;out.stop_offset=pos;pos=start;};
        if(bytes.size()-pos<12){stop("Truncated simple asset header");break;}
        const bool map=item.type==15;
        const auto name_ref=word(bytes,pos),length=word(bytes,pos+(map?8:4)),data_ref=word(bytes,pos+(map?4:8));
        if(name_ref!=0xffffffffu||data_ref!=0xffffffffu){stop("Unsupported simple asset reference");break;}
        pos+=12;
        if(length>(map?4u:16u)*1024u*1024u||(map&&!length)){stop("Invalid simple asset size");break;}
        auto tail=bytes.subspan(pos,std::min<std::size_t>(bytes.size()-pos,4096));
        auto end=std::find(tail.begin(),tail.end(),0);
        if(end==tail.end()||end==tail.begin()){stop("Invalid simple asset name");break;}
        const auto n=static_cast<std::size_t>(end-tail.begin());
        if(n>name_budget-name_bytes){stop("Prefix name memory budget");break;}
        std::string name(reinterpret_cast<const char*>(tail.data()),n);pos+=n+1;
        const auto stored=std::size_t(length)+(map?0u:1u);
        if(stored>bytes.size()-pos||!stored||bytes[pos+stored-1]!=0){stop("Invalid simple asset payload");break;}
        if(map){
            if(out.has_map_entities){stop("Duplicate MapEnts record");break;}
            out.has_map_entities=true;
            out.map_entities.assign(reinterpret_cast<const char*>(bytes.data()+pos),stored-1);
        }
        pos+=stored;
        name_bytes+=name.size();
        graphics.simple(item.type,name,stored);
        out.named.push_back({item.type,std::move(name),length});++out.next_asset;
    }
    out.next_offset=pos;return out;
}
std::optional<ZonePrefixResult> deserialize_zone_file(const std::filesystem::path& file){
    // Diagnostic for smaller zones; no guessing when an unsupported record is encountered.
    std::error_code ec;const auto size=std::filesystem::file_size(file,ec);
    if(ec||size<12||size>64u*1024u*1024u)return std::nullopt;
    Bytes bytes(static_cast<std::size_t>(size));std::ifstream in(file,std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return std::nullopt;
    auto inflated=inflate_fastfile_bounded(bytes,128u*1024u*1024u);
    if(!inflated)return std::nullopt;
    return deserialize_zone_prefix(*inflated);
}
}
