// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/zone.hpp"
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
    if(b.size()<60||b.size()>metadata_limit)return std::nullopt;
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
            auto tail=b.subspan(pos);
            auto end=std::find(tail.begin(),tail.end(),0);
            if(end==tail.end()||std::size_t(end-tail.begin())>65535)return std::nullopt;
            pos+=std::size_t(end-tail.begin())+1;
        }
    }
    if(std::size_t(assets)*8>b.size()-pos)return std::nullopt;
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
}
