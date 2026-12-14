// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/iw3_runtime.hpp"
#include "openiw/entities.hpp"
#include <algorithm>
#include <fstream>
#include <miniz.h>
namespace openiw {
namespace {
using Span=std::span<const std::uint8_t>;
std::uint32_t u16(Span b,std::size_t p){return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8);}
std::uint32_t u32(Span b,std::size_t p){return u16(b,p)|(u16(b,p+2)<<16);}
constexpr std::uint32_t following=0xffffffffu;
constexpr std::size_t world_size=732;
struct Cursor {
    Span bytes;std::size_t at{};
    std::optional<Span> take(std::size_t n){
        if(at>bytes.size()||n>bytes.size()-at)return std::nullopt;
        auto out=bytes.subspan(at,n);at+=n;return out;
    }
    std::optional<Span> string(){
        auto tail=bytes.subspan(at,std::min<std::size_t>(bytes.size()-at,4096));
        auto end=std::find(tail.begin(),tail.end(),0);
        if(end==tail.end()||end==tail.begin())return std::nullopt;
        return take(static_cast<std::size_t>(end-tail.begin())+1);
    }
};
// Reconstruct a small supported subset of inline material/image dependencies.
std::optional<std::uint32_t> inline_image(Cursor& c,ZoneArena& arena,std::map<std::string,Texture>& embedded,std::size_t& budget){
    auto h=c.take(36);if(!h||u32(*h,0)!=3)return std::nullopt;
    auto name=c.string();if(!name||u32(*h,32)!=following)return std::nullopt;
    if(u32(*h,4)==following){
        auto load=c.take(16);if(!load)return std::nullopt;
        auto size=u32(*load,12);
        if(size){
            if(size>budget)return std::nullopt;
            auto data=c.take(size);if(!data)return std::nullopt;
            auto image=decode_embedded_image(*load,*data);
            if(!image||image->width!=u16(*h,24)||image->height!=u16(*h,26))return std::nullopt;
            std::string key(reinterpret_cast<const char*>(name->data()),name->size()-1);
            if(!embedded.contains(key)){budget-=image->rgba.size();embedded.emplace(std::move(key),std::move(*image));}
        }
    }else if(u32(*h,4))return std::nullopt;
    auto addr=arena.append(4,4,*h),n=arena.append(4,1,*name);
    if(!addr||!n||!arena.patch_word(*addr,32,ZoneArena::encode(*n))||!arena.patch_word(*addr,4,0))return std::nullopt;
    auto ref=ZoneArena::encode(*addr);if(!read_resolved_image(arena,ref))return std::nullopt;
    return ref;
}
std::optional<std::uint32_t> inline_material(Cursor& c,ZoneArena& arena,std::map<std::string,Texture>& embedded,std::size_t& budget){
    auto h=c.take(80);if(!h||u32(*h,0)!=following||u32(*h,64)||u32(*h,72)||u32(*h,76)||(*h)[59]||(*h)[60])return std::nullopt;
    unsigned count=(*h)[58];
    if(count>32||u32(*h,68)!=(count?following:0u))return std::nullopt;
    auto name=c.string();if(!name)return std::nullopt;
    auto addr=arena.append(4,4,*h),n=arena.append(4,1,*name);
    if(!addr||!n||!arena.patch_word(*addr,0,ZoneArena::encode(*n)))return std::nullopt;
    if(count){
        auto entries=c.take(count*12);if(!entries)return std::nullopt;
        auto table=arena.append(4,4,*entries);
        if(!table||!arena.patch_word(*addr,68,ZoneArena::encode(*table)))return std::nullopt;
        for(unsigned j=0;j<count;++j){
            auto e=entries->subspan(j*12,12);
            if(!u32(e,8))continue;
            if(e[7]!=2||u32(e,8)!=following)return std::nullopt;
            auto image=inline_image(c,arena,embedded,budget);
            if(!image||!arena.patch_word(*table,j*12+8,*image))return std::nullopt;
        }
    }
    return ZoneArena::encode(*addr);
}
}
std::optional<Bytes> read_fastfile_stream(const std::filesystem::path& file,std::size_t limit){
    if(!limit||limit>256u*1024u*1024u)return std::nullopt;
    std::error_code ec;auto size=std::filesystem::file_size(file,ec);
    if(ec||size<12||size>256u*1024u*1024u)return std::nullopt;
    std::ifstream in(file,std::ios::binary);std::array<std::uint8_t,12> h{};
    if(!in.read(reinterpret_cast<char*>(h.data()),h.size())||!inspect_iw3_fastfile(h))return std::nullopt;
    mz_stream s{};if(mz_inflateInit(&s)!=MZ_OK)return std::nullopt;
    struct End{mz_stream* s;~End(){mz_inflateEnd(s);}} end{&s};
    std::array<std::uint8_t,32768> input{},output{};Bytes result;
    for(;;){
        if(!s.avail_in){
            in.read(reinterpret_cast<char*>(input.data()),input.size());
            auto n=in.gcount();if(n<=0)return std::nullopt;
            s.next_in=input.data();s.avail_in=static_cast<unsigned>(n);
        }
        auto before=s.avail_in;s.next_out=output.data();s.avail_out=static_cast<unsigned>(output.size());
        int rc=mz_inflate(&s,MZ_NO_FLUSH);auto n=output.size()-s.avail_out;
        if(n>limit-result.size()||(rc!=MZ_OK&&rc!=MZ_STREAM_END))return std::nullopt;
        result.insert(result.end(),output.begin(),output.begin()+n);
        if(rc==MZ_STREAM_END){
            if(s.avail_in||in.peek()!=std::char_traits<char>::eof())return std::nullopt;
            return result;
        }
        if(!n&&before==s.avail_in)return std::nullopt;
    }
}
WorldReadResult read_inline_world_zone(Span zone){
    const auto catalog=read_zone_catalog(zone);
    const auto prefix=deserialize_zone_prefix(zone);
    auto fail=[](std::string reason)->WorldReadResult{return {std::nullopt,std::move(reason)};};
    if(!catalog||!prefix)return fail("Invalid zone metadata");
    if(prefix->next_asset>=catalog->assets.size())return fail("No supported world record");
    auto asset=catalog->assets[prefix->next_asset];
    if(asset.type!=16||asset.ref.kind!=ZoneRefKind::inline_data)return fail("First unresolved asset is not an inline GfxWorld: type "+std::to_string(asset.type)+" at asset "+std::to_string(prefix->next_asset)+"; "+prefix->stop_reason);
    Cursor c{zone,prefix->next_offset};auto h=c.take(world_size);
    if(!h)return fail("Truncated PC32 world header");
    // Restricted static subset only. Other graph branches must be decoded by a future loader.
    const auto indices=u32(*h,16),surfaces=u32(*h,24),vertices=u32(*h,48);
    if(!indices||indices>1500000||!surfaces||surfaces>100000||!vertices||vertices>500000||
       u32(*h,0)!=following||u32(*h,4)!=following||u32(*h,20)!=following||
       u32(*h,52)!=following||u32(*h,660)!=following)return fail("Unsupported world geometry references");
    // Validate all non-supported pointer fields, rather than blindly skipping serialized records.
    for(unsigned p:{8u,12u,32u,36u,40u,56u,68u,200u,224u,228u,232u,236u,
        240u,244u,248u,252u,256u,260u,296u,300u,304u,308u,312u,316u,320u,324u,
        328u,332u,336u,340u,372u,376u,384u,388u,540u,544u,548u,552u,556u,560u,564u,
        568u,572u,576u,624u,628u,632u,636u,640u,644u,648u,652u,664u,672u,676u,
        684u,688u,692u,696u,700u,704u,708u,712u,716u,720u,724u,728u})
        if(u32(*h,p))return fail("Unsupported GfxWorld field at offset "+std::to_string(p));
    const auto instances=u32(*h,580);
    if(instances>4096||u32(*h,668)!=(instances?following:0u)||
       (u32(*h,656)!=0&&u32(*h,656)!=following)||(!instances&&u32(*h,656)))return fail("Unsupported static instance table");
    if((*h)[380]||(*h)[272])return fail("Unsupported sun/light-grid data");
    auto name=c.string(),base=c.string(),ix=c.take(std::size_t(indices)*2);
    // In the IW3 schema vd/vld are moved after the other fields; only the supported lightmap table and surfaces remain here.
    if(!name||!base||!ix)return fail("Truncated inline world data");
    // Reconstruct only fields actually traversed. The logical scratch arena uses its own
    // addresses, not presumed original offsets; no original alias is silently fabricated.
    std::array<std::uint32_t,9> sizes{};sizes[0]=world_size;sizes[4]=128u*1024u*1024u;
    ZoneArena arena(sizes);
    std::map<std::string,Texture> embedded;std::size_t budget=32u*1024u*1024u;
    auto root=arena.append(0,4,*h),n=arena.append(4,1,*name),b=arena.append(4,1,*base),
        i=arena.append(4,2,*ix);
    if(!root||!n||!b||!i)return fail("World memory budget exceeded");
    const auto lm_count=u32(*h,264);
    if(lm_count>255||u32(*h,268)!=(lm_count?following:0u))return fail("Unsupported lightmap table reference");
    if(lm_count){
        auto table=c.take(std::size_t(lm_count)*8);if(!table)return fail("Truncated lightmap table");
        auto lm=arena.append(4,4,*table);if(!lm)return fail("Lightmap memory budget exceeded");
        for(unsigned j=0;j<lm_count*2;++j){
            auto ptr=u32(*table,j*4);if(!ptr)continue;
            if(ptr!=following)return fail("Unsupported lightmap image alias");
            auto image=inline_image(c,arena,embedded,budget);
            if(!image||!arena.patch_word(*lm,j*4,*image))return fail("Unsupported inline lightmap image");
        }
        if(!arena.patch_word(*root,268,ZoneArena::encode(*lm)))return fail("Lightmap fixup failed");
    }
    if(u32(*h,656)==following&&!c.take(std::size_t(instances)*28))return fail("Truncated static bounds");
    auto sf=c.take(std::size_t(surfaces)*48);if(!sf)return fail("Truncated world surfaces");
    auto s=arena.append(4,4,*sf);if(!s)return fail("Surface memory budget exceeded");
    for(unsigned j=0;j<surfaces;++j){
        auto ptr=u32(*sf,j*48+16);
        if(!ptr)continue;
        if(ptr!=following)return fail("Unsupported world material alias");
        auto material=inline_material(c,arena,embedded,budget);
        if(!material||!arena.patch_word(*s,j*48+16,*material))return fail("Unsupported inline material/image dependency");
    }
    std::optional<Span> placement;
    std::vector<NativeModel> models;
    if(instances){
        placement=c.take(std::size_t(instances)*76);if(!placement)return fail("Truncated static draw instances");
        models.reserve(instances);
        std::size_t vertex_total=0,index_total=0;
        for(unsigned j=0;j<instances;++j){
            if(u32(*placement,j*76+56)!=following)return fail("Unsupported static model reference");
            std::size_t consumed=0;
            auto model=read_inline_model_payload(zone.subspan(c.at),catalog->block_sizes,consumed,false);
            if(!model||!consumed||!c.take(consumed))return fail("Unsupported inline static model");
            vertex_total+=model->mesh.vertices.size();index_total+=model->mesh.indices.size();
            if(vertex_total>500000||index_total>1500000)return fail("Static model geometry budget exceeded");
            models.push_back(std::move(*model));
        }
    }
    auto vx=c.take(std::size_t(vertices)*44);if(!vx)return fail("Truncated inline vertices");
    const auto layers=u32(*h,60);
    if(layers>16u*1024u*1024u||u32(*h,64)!=(layers?following:0u))return fail("Unsupported vertex layer reference");
    if(layers&&!c.take(layers))return fail("Truncated vertex layer data");
    auto v=arena.append(4,4,*vx);if(!v)return fail("World memory budget exceeded");
    for(auto [offset,address]:std::array<std::pair<unsigned,ZoneAddress>,5>{{{0,*n},{4,*b},{20,*i},{52,*v},{660,*s}}})
        if(!arena.patch_word(*root,offset,ZoneArena::encode(address)))return fail("World fixup failed");
    auto mesh=read_resolved_gfxworld(arena,ZoneArena::encode(*root),ZoneArena::encode(*s),false);
    auto world_header=arena.resolve(ZoneArena::encode(*root),world_size);
    if(!mesh||!world_header)return fail("Invalid world surface ranges");
    auto maps=read_resolved_lightmaps(arena,u32(*world_header,268),lm_count);
    if(!maps)return fail("Invalid lightmap table");
    for(unsigned j=0;j<instances;++j)
        if(!append_static_instance(*mesh,std::move(models[j]),placement->subspan(j*76,76)))return fail("Invalid static instance placement");
    for(auto& range:mesh->ranges)if(range.lightmap>=maps->size())range.lightmap=255;
    PreviewTransform transform;
    if(!normalize_mesh(*mesh,&transform))return fail("Invalid combined world geometry");
    NativeScene scene{std::move(*mesh),std::move(*maps),std::move(embedded),{},{},{}};
    if(prefix->has_map_entities){
        auto entities=parse_scene_entities(prefix->map_entities);
        if(!entities)return fail("Invalid leading MapEnts text");
        attach_scene_entities(scene,std::move(*entities),transform);
    }
    if(!validate_mesh(scene.mesh))return fail("Invalid final mesh");
    return {std::move(scene),"Restricted static GfxWorld reconstructed"};
}
WorldReadResult read_inline_world_fastfile(const std::filesystem::path& file){
    auto zone=read_fastfile_stream(file);
    if(!zone)return {std::nullopt,"Unsupported FastFile header, compressed stream or size"};
    return read_inline_world_zone(*zone);
}
}
