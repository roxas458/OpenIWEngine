// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/entities.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <sstream>
#include <locale>
namespace openiw {
namespace {
using Span=std::span<const std::uint8_t>;
std::uint32_t u16(Span s,std::size_t p){return std::uint32_t(s[p])|(std::uint32_t(s[p+1])<<8);}
std::uint32_t u32(Span s,std::size_t p){return u16(s,p)|(u16(s,p+2)<<16);}
bool space(char c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
struct Reader {
    std::string_view s;std::size_t p{};
    void skip(){
        for(;;){
            while(p<s.size()&&space(s[p]))++p;
            if(s.substr(p,2)!="//")break;
            while(p<s.size()&&s[p]!='\n')++p;
        }
    }
    std::optional<std::string> quoted(){
        skip();if(p==s.size()||s[p++]!='"')return std::nullopt;
        std::string result;
        while(p<s.size()){
            char c=s[p++];if(c=='"')return result;
            if(c=='\n'||c=='\r'||c=='\0'||result.size()>=4096)return std::nullopt;
            if(c=='\\'&&p<s.size()&&(s[p]=='"'||s[p]=='\\'))c=s[p++];
            result+=c;
        }return std::nullopt;
    }
};
}
std::optional<std::vector<SceneEntity>> parse_scene_entities(std::string_view text){
    if(text.size()>4u*1024u*1024u)return std::nullopt;
    Reader r{text};std::vector<SceneEntity> result;
    for(;;){
        r.skip();if(r.p==text.size())return result;
        if(text[r.p++]!='{'||result.size()>=16384)return std::nullopt;
        SceneEntity e;e.id=static_cast<std::uint32_t>(result.size()+1);
        unsigned pairs=0;
        for(;;){
            r.skip();if(r.p==text.size())return std::nullopt;
            if(text[r.p]=='}'){++r.p;break;}
            auto k=r.quoted(),v=r.quoted();
            if(!k||!v||k->empty()||++pairs>128||e.properties.contains(*k))return std::nullopt;
            e.properties.insert_or_assign(std::move(*k),std::move(*v));
        }
        result.push_back(std::move(e));
    }
}
std::optional<std::vector<SceneEntity>> read_resolved_map_entities(const ZoneArena& arena,std::uint32_t ptr){
    auto h=arena.resolve(ptr,12);if(!h)return std::nullopt;
    auto length=u32(*h,8);if(!length||length>4u*1024u*1024u)return std::nullopt;
    auto s=arena.resolve(u32(*h,4),length);if(!s||s->back()!=0)return std::nullopt;
    return parse_scene_entities(std::string_view(reinterpret_cast<const char*>(s->data()),s->size()-1));
}
std::vector<SceneStart> scene_starts(std::span<const SceneEntity> entities){
    std::vector<SceneStart> result;
    for(const auto& e:entities){
        auto kind=e.properties.find("classname"),origin=e.properties.find("origin");
        if(kind==e.properties.end()||origin==e.properties.end()||kind->second!="info_player_start")continue;
        SceneStart p;p.entity=e.id;
        std::istringstream s(origin->second);s.imbue(std::locale::classic());
        if(!(s>>p.origin[0]>>p.origin[1]>>p.origin[2]))continue;
        s>>std::ws;if(!s.eof())continue;
        if(!std::all_of(p.origin.begin(),p.origin.end(),[](float v){return std::isfinite(v)&&std::abs(v)<=1e8f;}))continue;
        if(auto a=e.properties.find("angle");a!=e.properties.end()){
            std::istringstream angle(a->second);angle.imbue(std::locale::classic());float v{};
            if(angle>>v&&std::isfinite(v)){angle>>std::ws;if(angle.eof())p.yaw=std::remainder(v,360.f);}
        }
        result.push_back(p);
    }return result;
}
void attach_scene_entities(NativeScene& scene,std::vector<SceneEntity> entities,const PreviewTransform& transform){
    scene.starts=scene_starts(entities);
    for(auto& s:scene.starts){
        s.origin=transform.apply({s.origin[0],s.origin[2],-s.origin[1]});
        s.yaw=(90.f-s.yaw)*.017453292519943295f;
    }
    std::erase_if(scene.starts,[](const SceneStart& s){
        return !std::all_of(s.origin.begin(),s.origin.end(),[](float v){return std::isfinite(v)&&std::abs(v)<=2.f;});
    });
    scene.entities=std::move(entities);
}
std::optional<std::vector<SceneEntity>> read_clipmap_entities(const ZoneArena& arena,std::uint32_t ptr){
    auto h=arena.resolve(ptr,168);
    if(!h)return std::nullopt;
    auto ref=u32(*h,164);
    if(!ref)return std::vector<SceneEntity>{};
    return read_resolved_map_entities(arena,ref);
}
std::optional<Mesh> read_resolved_clip_triangles(const ZoneArena& arena,std::uint32_t ptr){
    // PC32 clipMap leading fields; explicit resolved reference only. Brushes are not decoded.
    auto h=arena.resolve(ptr,104);if(!h)return std::nullopt;
    auto nv=u32(*h,88),nt=u32(*h,96);
    if(!nv||!nt||nv>500000||nt>500000)return std::nullopt;
    auto v=arena.resolve(u32(*h,92),std::size_t(nv)*12),i=arena.resolve(u32(*h,100),std::size_t(nt)*6);
    if(!v||!i)return std::nullopt;
    Mesh result;result.vertices.reserve(nv);result.indices.reserve(nt*3);
    auto f=[&](std::size_t p){return std::bit_cast<float>(u32(*v,p));};
    for(unsigned j=0;j<nv;++j){
        auto p=std::size_t(j)*12;auto x=f(p),y=f(p+8),z=-f(p+4);
        if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>1e8f||std::abs(y)>1e8f||std::abs(z)>1e8f)return std::nullopt;
        result.vertices.push_back({x,y,z,1,1,1});
    }
    for(unsigned j=0;j<nt*3;++j){auto k=u16(*i,j*2);if(k>=nv)return std::nullopt;result.indices.push_back(k);}
    return result;
}
}
