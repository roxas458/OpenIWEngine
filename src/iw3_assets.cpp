// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/iw3_runtime.hpp"
#include "openiw/entities.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
namespace openiw {
namespace {
using Span=std::span<const std::uint8_t>;
std::uint32_t u16(Span s,std::size_t i){return std::uint32_t(s[i])|(std::uint32_t(s[i+1])<<8);}
std::uint32_t u32(Span s,std::size_t i){return u16(s,i)|(u16(s,i+2)<<16);}
float f32(Span s,std::size_t i){return std::bit_cast<float>(u32(s,i));}
std::optional<std::string> name(const ZoneArena& a,std::uint32_t ptr){
    std::string result;
    for(std::size_t n=1;n<=4096;++n){
        auto s=a.resolve(ptr,n);if(!s)return std::nullopt;
        auto c=s->back();if(!c)return result.empty()?std::nullopt:std::optional<std::string>(result);
        result+=static_cast<char>(c);
    }
    return std::nullopt;
}
}
std::optional<AnimInfo> read_resolved_animation(const ZoneArena& a,std::uint32_t ptr){
    auto h=a.resolve(ptr,88);if(!h)return std::nullopt;
    auto n=name(a,u32(*h,0));if(!n)return std::nullopt;
    unsigned frames=u16(*h,14),bones=(*h)[27];
    float fps=f32(*h,40);
    if(!std::isfinite(fps)||fps<=0||fps>1000)return std::nullopt;
    if(bones&&!a.resolve(u32(*h,48),bones*2))return std::nullopt;
    return AnimInfo{std::move(*n),frames,bones,fps,(*h)[16]!=0};
}
std::optional<AnimStreams> read_resolved_animation_streams(const ZoneArena& a,std::uint32_t ptr){
    auto info=read_resolved_animation(a,ptr);auto h=a.resolve(ptr,88);
    if(!info||!h||(*h)[17]||u32(*h,84))return std::nullopt;
    AnimStreams out;out.info=std::move(*info);
    const std::uint64_t sizes[]={u16(*h,4),2ull*u16(*h,6),4ull*u16(*h,8),2ull*u32(*h,32),u16(*h,10),4ull*u16(*h,12),std::uint64_t(u32(*h,36))*(out.info.frames<256?1:2)};
    std::size_t total=0;
    for(unsigned j=0;j<7;++j){
        if(sizes[j]>16u*1024u*1024u-total)return std::nullopt;
        if(!sizes[j])continue;
        auto b=a.resolve(u32(*h,52+4*j),static_cast<std::size_t>(sizes[j]));if(!b)return std::nullopt;
        out.arrays[j].assign(b->begin(),b->end());total+=static_cast<std::size_t>(sizes[j]);
    }
    if(out.info.bones){
        auto ids=a.resolve(u32(*h,48),out.info.bones*2);if(!ids)return std::nullopt;
        for(unsigned j=0;j<out.info.bones;++j)out.bone_ids.push_back(static_cast<std::uint16_t>(u16(*ids,j*2)));
    }
    return out;
}
std::optional<Texture> decode_embedded_image(Span h,Span bytes){
    if(h.size()!=16||h[0]!=1||h[1]!=0||u32(h,8)!=21||u16(h,6)!=1)return std::nullopt;
    auto w=u16(h,2),height=u16(h,4);
    if(!w||!height||w>4096||height>4096||u32(h,12)!=bytes.size()||bytes.size()!=std::size_t(w)*height*4)return std::nullopt;
    Texture out{static_cast<std::uint16_t>(w),static_cast<std::uint16_t>(height),Bytes(bytes.begin(),bytes.end())};
    for(std::size_t i=0;i<out.rgba.size();i+=4)std::swap(out.rgba[i],out.rgba[i+2]);
    return out;
}
std::optional<NativeImage> read_resolved_image(const ZoneArena& a,std::uint32_t ptr){
    auto s=a.resolve(ptr,36);if(!s)return std::nullopt;
    auto n=name(a,u32(*s,32));if(!n)return std::nullopt;
    const auto w=u16(*s,24),h=u16(*s,26),d=u16(*s,28);
    if(u32(*s,0)!=3||!w||!h||w>4096||h>4096||d!=1)return std::nullopt;
    return NativeImage{std::move(*n),static_cast<std::uint16_t>(w),static_cast<std::uint16_t>(h),static_cast<std::uint16_t>(d),(*s)[11],(*s)[30]};
}
std::optional<NativeMaterial> read_resolved_material(const ZoneArena& a,std::uint32_t ptr){
    auto h=a.resolve(ptr,80);if(!h)return std::nullopt;
    auto n=name(a,u32(*h,0));if(!n)return std::nullopt;
    NativeMaterial result;result.name=std::move(*n);
    if(auto ref=u32(*h,64)){
        auto technique=a.resolve(ref,148);
        if(!technique)return std::nullopt;
        auto label=name(a,u32(*technique,0));if(!label)return std::nullopt;
        result.technique_set=std::move(*label);
    }
    const unsigned count=(*h)[58];
    if(!count)return result;
    auto table=a.resolve(u32(*h,68),std::size_t(count)*12);if(!table)return std::nullopt;
    for(unsigned i=0;i<count;++i){
        auto entry=table->subspan(i*12,12);
        // Metadata for supported 2D image bindings; do not interpret water or unknown unions.
        const auto semantic=entry[7];
        if(semantic!=0&&semantic!=1&&semantic!=2&&semantic!=5&&semantic!=8){++result.unsupported_bindings;continue;}
        auto ref=u32(entry,8);if(!ref){++result.unsupported_bindings;continue;}
        auto image=read_resolved_image(a,ref);if(!image)return std::nullopt;
        result.bindings.push_back({image->name,u32(entry,0),semantic,entry[6]});
        if(std::find(result.images.begin(),result.images.end(),image->name)==result.images.end())result.images.push_back(image->name);
        if(semantic==2&&result.albedo.empty())result.albedo=image->name;
    }
    return result;
}
std::optional<std::vector<Bone>> read_resolved_skeleton(const ZoneArena& a,std::uint32_t ptr){
    auto h=a.resolve(ptr,220);if(!h)return std::nullopt;
    const unsigned count=(*h)[4],roots=(*h)[5];
    if(!count)return roots?std::nullopt:std::optional<std::vector<Bone>>(std::vector<Bone>{});
    if(!roots||roots>count)return std::nullopt;
    auto ids=a.resolve(u32(*h,8),count*2);
    auto pose=a.resolve(u32(*h,28),count*32);
    if(!ids||!pose)return std::nullopt;
    std::optional<Span> parents;
    if(count>roots){parents=a.resolve(u32(*h,12),count-roots);if(!parents)return std::nullopt;}
    std::vector<Bone> result(count);
    for(unsigned i=0;i<count;++i){
        auto& b=result[i];b.script_name=static_cast<std::uint16_t>(u16(*ids,i*2));
        if(i>=roots){
            auto delta=(*parents)[i-roots];if(!delta||delta>i)return std::nullopt;
            b.parent=static_cast<int>(i-delta);
        }
        for(unsigned j=0;j<4;++j){b.rotation[j]=f32(*pose,32*i+4*j);if(!std::isfinite(b.rotation[j]))return std::nullopt;}
        for(unsigned j=0;j<3;++j){b.translation[j]=f32(*pose,32*i+16+4*j);if(!std::isfinite(b.translation[j]))return std::nullopt;}
    }
    return result;
}
std::optional<NativeScene> assemble_resolved_scene(const ZoneArena& arena,const SceneSpec& s){
    if(s.instance_count>10000||s.lightmap_count>255)return std::nullopt;
    auto mesh=read_resolved_gfxworld(arena,s.world,s.surfaces,false);
    if(!mesh)return std::nullopt;
    auto maps=read_resolved_lightmaps(arena,s.lightmaps,s.lightmap_count);
    if(!maps)return std::nullopt;
    if(s.instance_count){
        if(!arena.resolve(s.instances,std::size_t(s.instance_count)*76))return std::nullopt;
        for(unsigned i=0;i<s.instance_count;++i){
            const auto offset=std::uint64_t(s.instances)+76ull*i;
            if(offset>0xffffffffu||((offset-1)>>28)!=((s.instances-1)>>28))return std::nullopt;
            if(!append_resolved_static_instance(*mesh,arena,static_cast<std::uint32_t>(offset)))return std::nullopt;
        }
    }
    for(auto& range:mesh->ranges)if(range.lightmap>=maps->size())range.lightmap=255;
    PreviewTransform transform;
    if(!normalize_mesh(*mesh,&transform))return std::nullopt;
    NativeScene scene{std::move(*mesh),std::move(*maps),{},{},{},{}};
    if(s.clipmap){
        auto clip=read_resolved_clip_triangles(arena,s.clipmap);
        if(!clip||!transform.apply_to(*clip))return std::nullopt;
        scene.collision=std::move(*clip);
    }
    if(s.map_entities){
        auto entities=read_resolved_map_entities(arena,s.map_entities);
        if(!entities)return std::nullopt;
        attach_scene_entities(scene,std::move(*entities),transform);
    }
    return scene;
}
std::optional<NativeScene> assemble_resolved_world(const ZoneArena& arena,std::uint32_t root){
    // PC32 GfxWorld fields: lightmaps at 264, DPVS static at 580.
    auto h=arena.resolve(root,684);if(!h)return std::nullopt;
    SceneSpec s{root,u32(*h,660),u32(*h,668),u32(*h,580),u32(*h,268),u32(*h,264)};
    return assemble_resolved_scene(arena,s);
}
std::optional<NativeScene> read_resolved_scene_file(const std::filesystem::path& file){
    // Project-specific OIWS container: explicitly reconstructed blocks, never a retail FastFile.
    std::error_code ec;auto size=std::filesystem::file_size(file,ec);
    if(ec||size<68||size>128u*1024u*1024u)return std::nullopt;
    std::ifstream in(file,std::ios::binary);Bytes header(68);
    if(!in.read(reinterpret_cast<char*>(header.data()),header.size())||u32(header,0)!=0x5357494fu)return std::nullopt;
    auto version=u32(header,4);if(version!=1&&version!=2)return std::nullopt;
    SceneSpec spec{u32(header,8),u32(header,12),u32(header,16),u32(header,20),u32(header,24),u32(header,28)};
    std::array<std::uint32_t,9> sizes{};std::uint64_t total=68;
    for(unsigned i=0;i<9;++i){sizes[i]=u32(header,32+4*i);total+=sizes[i];}
    if(version==2){
        Bytes extra(8);if(!in.read(reinterpret_cast<char*>(extra.data()),extra.size()))return std::nullopt;
        spec.clipmap=u32(extra,0);spec.map_entities=u32(extra,4);total+=8;
    }
    if(total!=size)return std::nullopt;
    ZoneArena arena(sizes);
    for(unsigned i=0;i<9;++i)if(sizes[i]){
        Bytes data(sizes[i]);if(!in.read(reinterpret_cast<char*>(data.data()),data.size())||!arena.append(i,1,data))return std::nullopt;
    }
    return assemble_resolved_scene(arena,spec);
}
}
