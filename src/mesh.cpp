// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/mesh.hpp"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <sstream>
#include <limits>
#include <locale>
#include <map>
#include <tuple>

namespace openiw {
Mesh sample_mesh(){
    Mesh m;
    for(unsigned i=0;i<8;++i){
        float x=(i&1)?1.f:-1.f,y=(i&2)?1.f:-1.f,z=(i&4)?1.f:-1.f;
        m.vertices.push_back({x,y,z,.6f+.2f*x,.65f+.2f*y,.7f+.2f*z,(x+1)*.5f,(y+1)*.5f});
    }
    m.indices={0,2,3,0,3,1,4,5,7,4,7,6,0,4,6,0,6,2,1,3,7,1,7,5,0,1,5,0,5,4,2,6,7,2,7,3};
    return m;
}
void add_mesh_range(Mesh& m,std::uint32_t first,std::string material){
    const auto count=static_cast<std::uint32_t>(m.indices.size())-first;
    if(!count)return;
    if(!m.ranges.empty()&&m.ranges.back().material==material&&m.ranges.back().first+m.ranges.back().count==first)
        m.ranges.back().count+=count;
    else m.ranges.push_back({first,count,std::move(material)});
}
std::array<float,3> PreviewTransform::apply(std::array<float,3> p)const{
    for(unsigned i=0;i<3;++i)p[i]=(p[i]-center[i])*scale;
    return p;
}
bool PreviewTransform::apply_to(Mesh& mesh)const{
    if(!std::isfinite(scale)||scale<=0)return false;
    for(const auto& v:mesh.vertices){
        auto p=apply({v.x,v.y,v.z});
        for(auto x:p)if(!std::isfinite(x)||std::abs(x)>1e5f)return false;
    }
    for(auto& v:mesh.vertices){auto p=apply({v.x,v.y,v.z});v.x=p[0];v.y=p[1];v.z=p[2];}
    return true;
}
bool validate_mesh(const Mesh& m){
    if(m.vertices.empty()||m.vertices.size()>500000||m.indices.empty()||m.indices.size()>1500000||m.indices.size()%3)return false;
    for(const auto& v:m.vertices){
        for(float x:{v.x,v.y,v.z,v.r,v.g,v.b,v.u,v.v,v.light_u,v.light_v})
            if(!std::isfinite(x))return false;
    }
    for(auto i:m.indices)if(i>=m.vertices.size())return false;
    std::size_t next=0;
    for(const auto& r:m.ranges){
        if(r.first!=next||!r.count||r.count%3||r.count>m.indices.size()-next)return false;
        next+=r.count;
    }
    return m.ranges.empty()||next==m.indices.size();
}
bool normalize_mesh(Mesh& m,PreviewTransform* transform){
    if(!validate_mesh(m))return false;
    float lo[3]={m.vertices[0].x,m.vertices[0].y,m.vertices[0].z},hi[3]={lo[0],lo[1],lo[2]};
    for(auto& v:m.vertices){
        float a[3]={v.x,v.y,v.z};
        for(int i=0;i<3;++i){if(!std::isfinite(a[i])||std::abs(a[i])>1e8f)return false;lo[i]=std::min(lo[i],a[i]);hi[i]=std::max(hi[i],a[i]);}
        if(!std::isfinite(v.u)||!std::isfinite(v.v))return false;
    }
    const float extent=std::max({hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2]});
    if(extent<1e-8f)return false;
    PreviewTransform t{{(lo[0]+hi[0])*.5f,(lo[1]+hi[1])*.5f,(lo[2]+hi[2])*.5f},2.f/extent};
    if(!t.apply_to(m))return false;
    if(transform)*transform=t;
    return true;
}
namespace {
int index_of(std::string_view token,std::size_t count){
    int i{};auto r=std::from_chars(token.data(),token.data()+token.size(),i);
    if(r.ec!=std::errc{}||r.ptr!=token.data()+token.size()||!i)return -1;
    auto n=static_cast<long long>(count);
    auto j=i>0?static_cast<long long>(i)-1:n+i;
    return j>=0&&j<n?static_cast<int>(j):-1;
}
float light(float x,float y,float z){
    float len=std::sqrt(x*x+y*y+z*z);
    if(!std::isfinite(len)||len<1e-6f)return .8f;
    return .45f+.55f*std::max(0.f,(x*.3f+y*.8f+z*.5f)/len);
}
}
std::optional<Mesh> read_obj(std::istream& in){
    Mesh m; std::vector<std::array<float,3>> positions,normals;std::vector<std::array<float,2>> uv;
    std::map<std::tuple<int,int,int>,std::uint32_t> remap;
    std::string line,current_material;std::size_t total=0;
    while(std::getline(in,line)){
        total+=line.size()+1;if(total>32u*1024u*1024u||line.size()>65536)return std::nullopt;
        std::istringstream row(line);row.imbue(std::locale::classic());std::string tag;row>>tag;
        if(tag=="v"||tag=="vn"){
            std::array<float,3> a{};
            if(!(row>>a[0]>>a[1]>>a[2])||!std::isfinite(a[0])||!std::isfinite(a[1])||!std::isfinite(a[2]))return std::nullopt;
            auto& target=tag=="v"?positions:normals;if(target.size()>=250000)return std::nullopt;target.push_back(a);
        }else if(tag=="vt"){
            std::array<float,2> a{};
            if(!(row>>a[0]>>a[1])||!std::isfinite(a[0])||!std::isfinite(a[1])||uv.size()>=250000)return std::nullopt;
            uv.push_back(a);
        }else if(tag=="usemtl"){
            row>>current_material;if(m.texture_name.empty())m.texture_name=current_material;
        }else if(tag=="f"){
            std::vector<std::uint32_t> face;std::string token;
            while(row>>token){
                if(token.starts_with("#"))break;
                if(face.size()>=64)return std::nullopt;
                auto p=token.find('/'),q=p==std::string::npos?p:token.find('/',p+1);
                int a=index_of(std::string_view(token).substr(0,p),positions.size()),b=-1,c=-1;
                if(a<0)return std::nullopt;
                if(p!=std::string::npos&&q!=p+1&&p+1<token.size()){
                    b=index_of(std::string_view(token).substr(p+1,q==std::string::npos?q:q-p-1),uv.size());if(b<0)return std::nullopt;
                }
                if(q!=std::string::npos&&q+1<token.size()){c=index_of(std::string_view(token).substr(q+1),normals.size());if(c<0)return std::nullopt;}
                auto key=std::make_tuple(a,b,c);auto it=remap.find(key);
                if(it==remap.end()){
                    if(m.vertices.size()>=500000)return std::nullopt;
                    auto pos=positions[a];float shade=c<0?.85f:light(normals[c][0],normals[c][1],normals[c][2]);
                    Vertex v{pos[0],pos[1],pos[2],shade,shade,shade};
                    if(b>=0){v.u=uv[b][0];v.v=1.f-uv[b][1];}
                    else {v.u=pos[0]*.5f+.5f;v.v=pos[1]*.5f+.5f;}
                    auto id=static_cast<std::uint32_t>(m.vertices.size());m.vertices.push_back(v);it=remap.emplace(key,id).first;
                }
                face.push_back(it->second);
            }
            if(face.size()<3||m.indices.size()+3*(face.size()-2)>1500000)return std::nullopt;
            const auto first=static_cast<std::uint32_t>(m.indices.size());
            for(std::size_t i=1;i+1<face.size();++i)m.indices.insert(m.indices.end(),{face[0],face[i],face[i+1]});
            add_mesh_range(m,first,current_material);
        }
    }
    if(in.bad()||!normalize_mesh(m))return std::nullopt;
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
