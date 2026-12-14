// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/mesh.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
namespace openiw {
namespace {
using Span=std::span<const std::uint8_t>;
std::uint32_t u16(Span b,std::size_t p){return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8);}
std::uint32_t u32(Span b,std::size_t p){return u16(b,p)|(u16(b,p+2)<<16);}
float f32(Span b,std::size_t p){return std::bit_cast<float>(u32(b,p));}
float shade(float x,float y,float z){
    float n=std::sqrt(x*x+y*y+z*z);
    return std::isfinite(n)&&n>1e-6f?.45f+.55f*std::max(0.f,(x*.3f+y*.8f+z*.5f)/n):.8f;
}
}
std::optional<Mesh> read_iw3_bsp(Span b){
    if(b.size()<12||b.size()>128u*1024u*1024u||u32(b,0)!=0x50534249||u32(b,4)!=22)return std::nullopt;
    const auto count=u32(b,8);if(count>256||12u+8u*count>b.size())return std::nullopt;
    std::map<unsigned,Span> lumps;std::size_t off=12+8*count;
    for(unsigned i=0;i<count;++i){
        auto id=u32(b,12+8*i),len=u32(b,16+8*i);
        if(id!=7)off=(off+3)&~std::size_t(3);
        if(off>b.size()||len>b.size()-off||lumps.contains(id))return std::nullopt;
        lumps.emplace(id,b.subspan(off,len));off+=len;
    }
    Mesh m;
    for(unsigned base:{9u,47u}){
        if(!lumps.contains(base)&&!lumps.contains(base+1)&&!lumps.contains(base+2))continue;
        if(!lumps.contains(base)||!lumps.contains(base+1)||!lumps.contains(base+2))return std::nullopt;
        auto soups=lumps[base],verts=lumps[base+1],inds=lumps[base+2];
        if(soups.size()%24||verts.size()%68||inds.size()%2)return std::nullopt;
        for(std::size_t p=0;p<soups.size();p+=24){
            auto first=u32(soups,p+12),nv=u16(soups,p+16),ni=u16(soups,p+18),fi=u32(soups,p+20);
            if(std::uint64_t(first)+nv>verts.size()/68||std::uint64_t(fi)+ni>inds.size()/2||ni%3||
               m.vertices.size()+nv>500000||m.indices.size()+ni>1500000)return std::nullopt;
            const auto start=static_cast<std::uint32_t>(m.vertices.size());
            for(unsigned j=0;j<nv;++j){
                auto o=std::size_t(first+j)*68;
                float k=shade(f32(verts,o+12),f32(verts,o+20),-f32(verts,o+16));
                m.vertices.push_back({f32(verts,o),f32(verts,o+8),-f32(verts,o+4),k*verts[o+24]/255.f,k*verts[o+25]/255.f,k*verts[o+26]/255.f,f32(verts,o+28),f32(verts,o+32)});
            }
            for(unsigned j=0;j<ni;++j){auto idx=u16(inds,2*std::size_t(fi+j));if(idx>=nv)return std::nullopt;m.indices.push_back(start+idx);}
        }
    }
    if(!normalize_mesh(m))return std::nullopt;
    return m;
}
std::optional<Mesh> read_xmodel_export(std::istream& in){
    Mesh m;std::vector<std::array<float,3>> pos;std::vector<bool> seen;
    std::map<int,std::string> materials;
    std::string line;std::size_t total=0;int version=0;bool model=false,faces=false;
    int current=-1,expected=-1,face_count=0,corner=0,material=-1,first_material=-1;
    Vertex v{};bool normal=false,color=false;
    while(std::getline(in,line)){
        total+=line.size()+1;if(total>32u*1024u*1024u||line.size()>65536)return std::nullopt;
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream r(line);r.imbue(std::locale::classic());std::string tag;r>>tag;
        if(tag=="MODEL")model=true;
        else if(tag=="VERSION"){if(!(r>>version)||version!=6)return std::nullopt;}
        else if(tag=="NUMVERTS"){unsigned n;if(!(r>>n)||!n||n>250000||!pos.empty())return std::nullopt;pos.resize(n);seen.resize(n);}
        else if(tag=="NUMFACES"){if(!(r>>expected)||expected<1||expected>166666||pos.empty()||std::find(seen.begin(),seen.end(),false)!=seen.end())return std::nullopt;faces=true;current=-1;}
        else if(tag=="TRI"){
            int object;if(!faces||corner!=0||current!=-1||!(r>>object>>material)||object<0||material<0||++face_count>expected)return std::nullopt;
            if(first_material<0)first_material=material;
            corner=3;
        }else if(tag=="VERT"){
            if(pos.empty()||!(r>>current)||current<0||std::size_t(current)>=pos.size())return std::nullopt;
            if(faces){if(!corner)return std::nullopt;auto a=pos[current];v={a[0],a[2],-a[1],.85f,.85f,.85f};normal=color=false;}
        }else if(tag=="OFFSET"&&!faces&&!pos.empty()&&current>=0){
            auto& a=pos[current];if(!(r>>a[0]>>a[1]>>a[2])||seen[current])return std::nullopt;seen[current]=true;current=-1;
        }else if(tag=="NORMAL"&&faces&&corner&&current>=0){
            float x,y,z;if(!(r>>x>>y>>z))return std::nullopt;float k=shade(x,z,-y);v.r=v.g=v.b=k;normal=true;
        }else if(tag=="COLOR"&&faces&&corner&&current>=0){
            float a,b,c,d;if(!(r>>a>>b>>c>>d)||!std::isfinite(a)||!std::isfinite(b)||!std::isfinite(c))return std::nullopt;
            v.r*=std::clamp(a,0.f,1.f);v.g*=std::clamp(b,0.f,1.f);v.b*=std::clamp(c,0.f,1.f);color=true;
        }else if(tag=="UV"&&faces&&corner&&current>=0){
            int n;if(!(r>>n>>v.u>>v.v)||n!=1||!normal||!color)return std::nullopt;
            m.indices.push_back(static_cast<std::uint32_t>(m.vertices.size()));m.vertices.push_back(v);--corner;current=-1;
            if(!corner)add_mesh_range(m,static_cast<std::uint32_t>(m.indices.size()-3),std::to_string(material));
        }else if(tag=="MATERIAL"){
            int id;std::string name,type,path;
            if(r>>id>>std::quoted(name)>>std::quoted(type)>>std::quoted(path))
                {materials[id]=path;if(id==first_material)m.texture_name=path;}
        }
    }
    if(in.bad()||!model||version!=6||expected<1||face_count!=expected||corner||current!=-1||!normalize_mesh(m))return std::nullopt;
    for(auto& range:m.ranges){auto id=std::stoi(range.material);auto it=materials.find(id);range.material=it==materials.end()?std::string{}:it->second;}
    return m;
}
}
