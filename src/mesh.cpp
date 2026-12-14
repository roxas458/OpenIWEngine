// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/mesh.hpp"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <sstream>
#include <limits>
#include <locale>

namespace openiw {
Mesh sample_mesh(){
    Mesh m;
    for(unsigned i=0;i<8;++i){
        float x=(i&1)?1.f:-1.f,y=(i&2)?1.f:-1.f,z=(i&4)?1.f:-1.f;
        m.vertices.push_back({x,y,z,.6f+.2f*x,.65f+.2f*y,.7f+.2f*z});
    }
    m.indices={0,2,3,0,3,1,4,5,7,4,7,6,0,4,6,0,6,2,1,3,7,1,7,5,0,1,5,0,5,4,2,6,7,2,7,3};
    return m;
}
std::optional<Mesh> read_obj(std::istream& in){
    Mesh m; std::string line; std::size_t total=0;
    while(std::getline(in,line)){
        total+=line.size()+1;
        if(total>32u*1024u*1024u||line.size()>65536)return std::nullopt;
        std::istringstream row(line);row.imbue(std::locale::classic());std::string tag;row>>tag;
        if(tag=="v"){
            Vertex v{0,0,0,.85f,.85f,.85f};
            if(!(row>>v.x>>v.y>>v.z)||!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||
               std::abs(v.x)>1e8f||std::abs(v.y)>1e8f||std::abs(v.z)>1e8f||m.vertices.size()>=250000)return std::nullopt;
            m.vertices.push_back(v);
        }else if(tag=="f"){
            std::vector<std::uint32_t> face;std::string token;
            while(row>>token){
                if(token.starts_with("#"))break;
                auto p=token.find('/');auto end=token.data()+(p==std::string::npos?token.size():p);
                int idx=0;auto result=std::from_chars(token.data(),end,idx);
                if(result.ec!=std::errc{}||result.ptr!=end||idx==0)return std::nullopt;
                auto n=static_cast<long long>(m.vertices.size());
                long long resolved=idx>0?static_cast<long long>(idx)-1:n+idx;
                if(resolved<0||resolved>=n||face.size()>=64)return std::nullopt;
                face.push_back(static_cast<std::uint32_t>(resolved));
            }
            if(face.size()<3||m.indices.size()+3*(face.size()-2)>1500000)return std::nullopt;
            for(std::size_t i=1;i+1<face.size();++i)m.indices.insert(m.indices.end(),{face[0],face[i],face[i+1]});
        }
    }
    if(in.bad()||m.vertices.empty()||m.indices.empty())return std::nullopt;
    float lo[3]={m.vertices[0].x,m.vertices[0].y,m.vertices[0].z},hi[3]={lo[0],lo[1],lo[2]};
    for(auto& v:m.vertices){float a[3]={v.x,v.y,v.z};for(int i=0;i<3;++i){lo[i]=std::min(lo[i],a[i]);hi[i]=std::max(hi[i],a[i]);}}
    float extent=std::max({hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2]});
    if(extent<1e-8f)return std::nullopt;
    for(auto& v:m.vertices){
        v.x=(v.x-(lo[0]+hi[0])*.5f)*2/extent;v.y=(v.y-(lo[1]+hi[1])*.5f)*2/extent;v.z=(v.z-(lo[2]+hi[2])*.5f)*2/extent;
        const float shade=.68f+.22f*std::clamp(v.y,-1.f,1.f);
        v.r=shade;v.g=shade;v.b=shade;
    }
    return m;
}
void tint_mesh(Mesh& m,const Texture& t){
    if(t.rgba.empty()||t.rgba.size()!=std::size_t(t.width)*t.height*4)return;
    std::uint64_t sum[3]={};const auto n=t.rgba.size()/4;
    for(std::size_t i=0;i<n;++i)for(unsigned j=0;j<3;++j)sum[j]+=t.rgba[4*i+j];
    for(auto& v:m.vertices){v.r*=float(sum[0])/float(n*255ull);v.g*=float(sum[1])/float(n*255ull);v.b*=float(sum[2])/float(n*255ull);}
}
using Mat=std::array<float,16>;
static Mat multiply(const Mat& a,const Mat& b){
    Mat m{};for(int col=0;col<4;++col)for(int row=0;row<4;++row)for(int k=0;k<4;++k)m[col*4+row]+=a[k*4+row]*b[col*4+k];return m;
}
Mat orbit_matrix(float yaw,float pitch,float aspect,float distance){
    float c=std::cos(yaw),s=std::sin(yaw),p=std::cos(pitch),q=std::sin(pitch);
    Mat ry{c,0,-s,0,0,1,0,0,s,0,c,0,0,0,0,1};
    Mat rx{1,0,0,0,0,p,q,0,0,-q,p,0,0,0,0,1};
    auto model=multiply(rx,ry);model[14]=-std::clamp(distance,3.f,12.f);
    float f=1.8f;aspect=std::max(aspect,.1f);
    Mat projection{f/aspect,0,0,0,0,f,0,0,0,0,-100.f/99.9f,-1,0,0,-10.f/99.9f,0};
    return multiply(projection,model);
}
void OrbitInput::set(float dx,float dy){
    active=true;float len=std::sqrt(dx*dx+dy*dy);float scale=1.f/std::max(1.f,len);
    x=dx*scale;y=dy*scale;
}
}
