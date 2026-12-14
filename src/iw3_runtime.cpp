// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/iw3_runtime.hpp"
#include <algorithm>
#include <bit>
#include <fstream>
#include <limits>
#include <cmath>
namespace openiw {
namespace {
using Span=std::span<const std::uint8_t>;
std::uint32_t u16(Span b,std::size_t p){return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8);}
std::uint32_t u32(Span b,std::size_t p){return u16(b,p)|(u16(b,p+2)<<16);}
constexpr std::uint32_t inline_ref=0xffffffffu;
constexpr std::size_t model_header=220,surface_header=56;
std::optional<std::string> name_at(const ZoneArena& arena,std::uint32_t ref){
    // Name reads are deliberately bounded, even if an input block contains no terminator.
    std::string out;
    auto b=arena.resolve(ref,1);if(!b)return std::nullopt;
    for(std::size_t i=0;i<4096;++i){
        auto bytes=arena.resolve(ref,i+1);if(!bytes)return std::nullopt;
        auto ch=(*bytes)[i];if(!ch)return out.empty()?std::nullopt:std::optional<std::string>(out);
        out+=static_cast<char>(ch);
    }return std::nullopt;
}
std::string material_name(const ZoneArena& arena,std::uint32_t ref){
    if(auto material=read_resolved_material(arena,ref))return material->albedo.empty()?material->name:material->albedo;
    if(auto record=arena.resolve(ref,4))if(auto name=name_at(arena,u32(*record,0)))return *name;
    return {};
}
bool append_mesh(Mesh& dst,Mesh&& src,std::string material,std::uint8_t lightmap=255){
    if(dst.vertices.size()+src.vertices.size()>500000||dst.indices.size()+src.indices.size()>1500000)return false;
    auto start=static_cast<std::uint32_t>(dst.vertices.size()),first=static_cast<std::uint32_t>(dst.indices.size());
    dst.vertices.insert(dst.vertices.end(),src.vertices.begin(),src.vertices.end());
    for(auto i:src.indices)dst.indices.push_back(start+i);
    // Keep distinct surface metadata, including lightmap slot, rather than merging unlike ranges.
    dst.ranges.push_back({first,static_cast<std::uint32_t>(src.indices.size()),std::move(material),lightmap});
    return true;
}
bool surface_geometry(Mesh& out,Span s,Span vertices,Span triangles,std::string material){
    if(s.size()!=surface_header||s[1]||u16(s,2)==0||u16(s,4)==0||
       vertices.size()!=std::size_t(u16(s,2))*32||triangles.size()!=std::size_t(u16(s,4))*6)return false;
    auto mesh=read_native_geometry_raw(NativeGeometryKind::xsurface,vertices,triangles);
    return mesh&&append_mesh(out,std::move(*mesh),std::move(material));
}
}
std::uint32_t ZoneArena::encode(ZoneAddress a){
    if(a.block>=9||a.offset>=0x0fffffffu)return 0;
    return (std::uint32_t(a.block)<<28)+a.offset+1;
}
std::optional<ZoneAddress> ZoneArena::append(unsigned block,std::size_t alignment,Span bytes){
    if(block>=9||bytes.empty()||alignment==0||alignment>4096||(alignment&(alignment-1)))return std::nullopt;
    auto& dst=data_[block];
    const auto offset=(dst.size()+alignment-1)&~(alignment-1);
    if(offset>sizes_[block]||bytes.size()>sizes_[block]-offset||offset>=0x0fffffffu)return std::nullopt;
    const auto growth=offset-dst.size()+bytes.size();
    if(growth>budget_-used_)return std::nullopt;
    // Copy first so a caller may append bytes from an existing view into the same block.
    Bytes copy(bytes.begin(),bytes.end());
    dst.resize(offset,0);dst.insert(dst.end(),copy.begin(),copy.end());used_+=growth;
    return ZoneAddress{block,static_cast<std::uint32_t>(offset)};
}
bool ZoneArena::patch_word(ZoneAddress a,std::size_t relative,std::uint32_t value){
    if(a.block>=9)return false;
    auto& b=data_[a.block];
    if(a.offset>b.size()||relative>b.size()-a.offset||b.size()-a.offset-relative<4)return false;
    for(unsigned i=0;i<4;++i)b[a.offset+relative+i]=static_cast<std::uint8_t>(value>>(i*8));
    return true;
}
ZoneBlocks ZoneArena::views()const{
    ZoneBlocks result{};for(unsigned i=0;i<9;++i)result[i]=data_[i];return result;
}
bool ZoneArena::alias(std::uint32_t from,std::uint32_t to){
    const auto a=decode_zone_ref(from,sizes_),b=decode_zone_ref(to,sizes_);
    if(!a||!b||a->kind!=ZoneRefKind::block_offset||b->kind!=ZoneRefKind::block_offset||from==to||aliases_.contains(from)||aliases_.size()>=250000)return false;
    // Resolve only direct aliases to populated storage, eliminating chains/cycles.
    if(aliases_.contains(to)||!resolve(to,1))return false;
    if(resolve(from,1))return false;
    aliases_.emplace(from,to);return true;
}
std::optional<Span> ZoneArena::resolve(std::uint32_t serialized,std::size_t length)const{
    auto alias=aliases_.find(serialized);if(alias!=aliases_.end())serialized=alias->second;
    auto ref=decode_zone_ref(serialized,sizes_);if(!ref)return std::nullopt;
    return resolve_zone_range(*ref,views(),length);
}
std::optional<NativeModel> read_resolved_xmodel(const ZoneArena& arena,std::uint32_t model_ref,bool normalize){
    auto h=arena.resolve(model_ref,model_header);if(!h)return std::nullopt;
    const unsigned count=(*h)[6],lods=u16(*h,196);
    auto name=name_at(arena,u32(*h,0));
    if(!name||!count||!lods||lods>4)return std::nullopt;
    // Select the first LOD, but reject malformed or empty ranges.
    auto first=u16(*h,46),n=u16(*h,44);
    if(!n||first+n>count)return std::nullopt;
    auto surfaces=arena.resolve(u32(*h,32),std::size_t(count)*surface_header);
    if(!surfaces)return std::nullopt;
    auto materials=arena.resolve(u32(*h,36),std::size_t(count)*4);
    NativeModel out{std::move(*name),{},{}};
    if((*h)[4]){auto bones=read_resolved_skeleton(arena,model_ref);if(!bones)return std::nullopt;out.bones=std::move(*bones);}
    for(unsigned i=first;i<first+n;++i){
        auto s=surfaces->subspan(i*surface_header,surface_header);
        auto v=arena.resolve(u32(s,28),std::size_t(u16(s,2))*32);
        auto t=arena.resolve(u32(s,12),std::size_t(u16(s,4))*6);
        if(!v||!t||!surface_geometry(out.mesh,s,*v,*t,materials?material_name(arena,u32(*materials,i*4)):std::string{}))return std::nullopt;
    }
    if(normalize&&!normalize_mesh(out.mesh))return std::nullopt;
    return out;
}
std::optional<Mesh> read_resolved_gfxworld(const ZoneArena& arena,std::uint32_t world_ref,std::uint32_t surfaces_ref,bool normalize){
    // Only the stable leading GfxWorld fields; the DPVS surface array reference is supplied by caller.
    auto h=arena.resolve(world_ref,56);if(!h)return std::nullopt;
    const auto vertex_count=u32(*h,48),index_count=u32(*h,16),surface_count=u32(*h,24);
    if(!vertex_count||vertex_count>500000||!index_count||index_count>1500000||!surface_count||surface_count>100000)return std::nullopt;
    auto verts=arena.resolve(u32(*h,52),std::size_t(vertex_count)*44);
    auto inds=arena.resolve(u32(*h,20),std::size_t(index_count)*2);
    auto surfaces=arena.resolve(surfaces_ref,std::size_t(surface_count)*48);
    if(!verts||!inds||!surfaces)return std::nullopt;
    Mesh out;
    for(unsigned i=0;i<surface_count;++i){
        auto s=surfaces->subspan(std::size_t(i)*48,48);
        auto fv=u32(s,4),nv=u16(s,8),ni=u16(s,10)*3,fi=u32(s,12);
        if(!ni)continue;
        if(!nv||fv>vertex_count||nv>vertex_count-fv||fi>index_count||ni>index_count-fi)return std::nullopt;
        auto geometry=read_native_geometry_raw(NativeGeometryKind::gfxworld,verts->subspan(std::size_t(fv)*44,std::size_t(nv)*44),inds->subspan(std::size_t(fi)*2,std::size_t(ni)*2));
        if(!geometry||!append_mesh(out,std::move(*geometry),material_name(arena,u32(s,16)),s[20]))return std::nullopt;
    }
    if(out.indices.empty()||(normalize&&!normalize_mesh(out)))return std::nullopt;
    return out;
}
std::optional<std::vector<LightmapNames>> read_resolved_lightmaps(const ZoneArena& arena,std::uint32_t ref,std::uint32_t count){
    if(count>4096)return std::nullopt;
    if(!count)return std::vector<LightmapNames>{};
    auto entries=arena.resolve(ref,std::size_t(count)*8);if(!entries)return std::nullopt;
    std::vector<LightmapNames> result;result.reserve(count);
    auto image_name=[&](std::uint32_t ptr)->std::optional<std::string>{
        if(!ptr)return std::string{};
        auto image=arena.resolve(ptr,36);
        if(!image)return std::nullopt;
        return name_at(arena,u32(*image,32));
    };
    for(unsigned i=0;i<count;++i){
        auto a=image_name(u32(*entries,i*8)),b=image_name(u32(*entries,i*8+4));
        if(!a||!b)return std::nullopt;
        result.push_back({std::move(*a),std::move(*b)});
    }
    return result;
}
bool append_resolved_static_instance(Mesh& world,const ZoneArena& arena,std::uint32_t instance_ref){
    // GfxStaticModelDrawInst leading cullDist, placement and XModel pointer.
    auto data=arena.resolve(instance_ref,60);if(!data)return false;
    auto model=read_resolved_xmodel(arena,u32(*data,56),false);if(!model)return false;
    return append_static_instance(world,std::move(*model),*data);
}
bool append_static_instance(Mesh& world,NativeModel model,Span data){
    if(data.size()<60||!validate_mesh(model.mesh))return false;
    auto f=[&](unsigned p){return std::bit_cast<float>(u32(data,p));};
    float origin[3]={f(4),f(8),f(12)},axis[3][3]{},scale=f(52);
    if(!std::isfinite(scale)||scale<=0||scale>10000)return false;
    for(unsigned i=0;i<3;++i){
        if(!std::isfinite(origin[i])||std::abs(origin[i])>1e8f)return false;
        for(unsigned j=0;j<3;++j){axis[i][j]=f(16+4*(i*3+j));if(!std::isfinite(axis[i][j])||std::abs(axis[i][j])>2)return false;}
    }
    for(auto& v:model.mesh.vertices){
        float local[3]={v.x,-v.z,v.y},p[3]={origin[0],origin[1],origin[2]};
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)p[j]+=scale*local[i]*axis[i][j];
        for(float c:p)if(!std::isfinite(c)||std::abs(c)>1e8f)return false;
        v.x=p[0];v.y=p[2];v.z=-p[1];
    }
    auto& m=model.mesh;
    if(world.vertices.size()+m.vertices.size()>500000||world.indices.size()+m.indices.size()>1500000)return false;
    auto vbase=static_cast<std::uint32_t>(world.vertices.size()),ibase=static_cast<std::uint32_t>(world.indices.size());
    if(world.ranges.empty()&&ibase)world.ranges.push_back({0,ibase,{},255});
    world.vertices.insert(world.vertices.end(),m.vertices.begin(),m.vertices.end());
    for(auto i:m.indices)world.indices.push_back(vbase+i);
    for(auto range:m.ranges){range.first+=ibase;world.ranges.push_back(std::move(range));}
    return true;
}
std::optional<NativeModel> read_inline_xmodel_zone(Span zone){
    const auto catalog=read_zone_catalog(zone);
    const auto prefix=deserialize_zone_prefix(zone);
    if(!catalog||!prefix||prefix->next_asset>=catalog->assets.size())return std::nullopt;
    const auto& item=catalog->assets[prefix->next_asset];
    if(item.type!=3||item.ref.kind!=ZoneRefKind::inline_data)return std::nullopt;
    std::size_t consumed=0;
    return read_inline_model_payload(zone.subspan(prefix->next_offset),catalog->block_sizes,consumed);
}
std::optional<NativeModel> read_inline_model_payload(Span zone,const std::array<std::uint32_t,9>& blocks,std::size_t& consumed,bool normalize){
    consumed=0;std::size_t pos=0;
    auto take=[&](std::size_t n)->std::optional<Span>{if(pos>zone.size()||n>zone.size()-pos)return std::nullopt;auto s=zone.subspan(pos,n);pos+=n;return s;};
    auto h=take(model_header);if(!h)return std::nullopt;
    // Strict subset: static geometry, optionally inline skeleton metadata; no skinning or external objects.
    const unsigned bones=(*h)[4],roots=(*h)[5];
    if(u32(*h,0)!=inline_ref||roots>bones||(bones&&!roots)||!(*h)[6]||u32(*h,32)!=inline_ref||
       (u32(*h,36)!=0&&u32(*h,36)!=inline_ref)||u32(*h,152)||u32(*h,156)||u32(*h,212)||u32(*h,216))return std::nullopt;
    for(unsigned p:{12u,16u,20u})if(u32(*h,p)!=(bones>roots?inline_ref:0u))return std::nullopt;
    for(unsigned p:{8u,24u,28u,164u})if(u32(*h,p)!=(bones?inline_ref:0u))return std::nullopt;
    const unsigned count=(*h)[6],lods=u16(*h,196),first=u16(*h,46),n=u16(*h,44);
    if(!lods||lods>4||!n||first+n>count)return std::nullopt;
    auto tail=zone.subspan(pos,std::min<std::size_t>(zone.size()-pos,4096));
    auto end=std::find(tail.begin(),tail.end(),0);
    if(end==tail.end()||end==tail.begin())return std::nullopt;
    auto length=static_cast<std::size_t>(end-tail.begin());
    NativeModel result{std::string(reinterpret_cast<const char*>(tail.data()),length),{},{}};
    auto name=take(length+1);
    if(bones){
        auto ids=take(std::size_t(bones)*2);
        auto parents=take(bones-roots);
        auto quats=take(std::size_t(bones-roots)*8);
        auto translations=take(std::size_t(bones-roots)*16);
        auto classifications=take(bones),matrices=take(std::size_t(bones)*32);
        if(!ids||!parents||!quats||!translations||!classifications||!matrices)return std::nullopt;
        for(unsigned i=0;i<bones;++i){
            Bone bone;bone.script_name=static_cast<std::uint16_t>(u16(*ids,i*2));
            if(i>=roots){
                auto delta=(*parents)[i-roots];if(!delta||delta>i)return std::nullopt;
                bone.parent=static_cast<int>(i-delta);
            }
            for(unsigned j=0;j<4;++j)bone.rotation[j]=std::bit_cast<float>(u32(*matrices,i*32+4*j));
            for(unsigned j=0;j<3;++j)bone.translation[j]=std::bit_cast<float>(u32(*matrices,i*32+16+4*j));
            for(auto x:bone.rotation)if(!std::isfinite(x))return std::nullopt;
            for(auto x:bone.translation)if(!std::isfinite(x))return std::nullopt;
            result.bones.push_back(bone);
        }
    }
    auto surfaces=take(std::size_t(count)*surface_header);
    if(!name||!surfaces)return std::nullopt;
    // The stream stores the full surface header array, then each surface's nested data.
    std::uint64_t vertex_bytes=0,index_bytes=0;
    for(unsigned i=0;i<count;++i){
        auto s=surfaces->subspan(i*surface_header,surface_header);
        if(s[1]||u32(s,12)!=inline_ref||u32(s,28)!=inline_ref||u32(s,24)||u32(s,32)||u32(s,36))return std::nullopt;
        for(unsigned j=16;j<24;j+=2)if(u16(s,j))return std::nullopt;
        vertex_bytes=(vertex_bytes+15)&~std::uint64_t(15);
        index_bytes=(index_bytes+15)&~std::uint64_t(15);
        vertex_bytes+=std::uint64_t(u16(s,2))*32;index_bytes+=std::uint64_t(u16(s,4))*6;
        if(vertex_bytes>blocks[7]||index_bytes>blocks[8])return std::nullopt;
        auto v=take(std::size_t(u16(s,2))*32),t=take(std::size_t(u16(s,4))*6);
        if(!v||!t)return std::nullopt;
        if(i>=first&&i<first+n&&!surface_geometry(result.mesh,s,*v,*t,{}))return std::nullopt;
    }
    if(u32(*h,36)==inline_ref){
        auto refs=take(std::size_t(count)*4);if(!refs)return std::nullopt;
        for(unsigned i=0;i<count;++i)if(u32(*refs,4*i))return std::nullopt;
    }
    if(bones&&!take(std::size_t(bones)*40))return std::nullopt;
    if(normalize&&!normalize_mesh(result.mesh))return std::nullopt;
    consumed=pos;return result;
}
std::optional<NativeModel> read_inline_xmodel_fastfile(const std::filesystem::path& file){
    auto zone=read_fastfile_stream(file);
    if(!zone)return std::nullopt;
    return read_inline_xmodel_zone(*zone);
}
}
