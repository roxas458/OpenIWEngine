// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/iw3_runtime.hpp"
#include <miniz.h>
#include <bit>
#include <fstream>
#include <chrono>
#include <cmath>
namespace {
using namespace openiw;
void put(Bytes& b,std::size_t p,std::uint32_t n,unsigned count=4){for(unsigned i=0;i<count;++i)b[p+i]=static_cast<std::uint8_t>(n>>(8*i));}
void f(Bytes& b,std::size_t p,float x){put(b,p,std::bit_cast<std::uint32_t>(x));}
std::uint32_t store(ZoneArena& a,unsigned block,unsigned alignment,const Bytes& b){
    auto r=a.append(block,alignment,b);return r?ZoneArena::encode(*r):0;
}
Bytes model_header(std::uint32_t name,std::uint32_t surface,std::uint32_t material){
    Bytes b(220);put(b,0,name);b[6]=1;put(b,32,surface);put(b,36,material);
    put(b,44,1,2);put(b,196,1,2);return b;
}
Bytes surface_header(std::uint32_t v,std::uint32_t i){
    Bytes b(56);put(b,2,3,2);put(b,4,1,2);put(b,12,i);put(b,28,v);return b;
}
Bytes vertices(unsigned stride){
    Bytes b(stride*3);
    f(b,stride,2);f(b,stride*2+8,2);
    for(unsigned j=0;j<3;++j)put(b,j*stride+16,0xffffffffu);
    if(stride==44){f(b,stride+20,1);f(b,stride+28,.5f);}
    else put(b,stride+22,0x3c00,2);
    return b;
}
void append(Bytes& b,const Bytes& a){b.insert(b.end(),a.begin(),a.end());}
}
int main(){
    using namespace openiw;
    std::array<std::uint32_t,9> sizes{};sizes.fill(8192);
    ZoneArena arena(sizes,65536);
    auto n=store(arena,4,1,Bytes{'p','r','o','p',0});
    auto tn=store(arena,4,1,Bytes{'s','t','o','n','e',0});
    Bytes mat(4);put(mat,0,tn);
    auto mr=store(arena,4,4,mat);
    Bytes mats(4);put(mats,0,mr);auto ma=store(arena,4,4,mats);
    auto vr=store(arena,7,16,vertices(32)),ir=store(arena,8,16,Bytes{0,0,1,0,2,0});
    auto sr=store(arena,0,4,surface_header(vr,ir));
    auto model=store(arena,0,4,model_header(n,sr,ma));
    auto mesh=read_resolved_xmodel(arena,model);
    if(!mesh||mesh->name!="prop"||mesh->mesh.ranges.size()!=1||mesh->mesh.ranges[0].material!="stone"||mesh->mesh.vertices[1].u!=1)return 1;
    auto alias=ZoneArena::encode({4,4096});
    if(!arena.alias(alias,n)||!arena.resolve(alias,5)||arena.alias(ZoneArena::encode({4,4100}),alias))return 2;
    if(arena.append(7,3,Bytes{1})||arena.resolve(0xffffffffu,1)||arena.resolve(vr,9000))return 3;
    ZoneArena tiny(sizes,4);if(tiny.append(0,1,Bytes(5)))return 4;
    auto wv=store(arena,4,4,vertices(44)),wi=store(arena,4,2,Bytes{0,0,1,0,2,0});
    Bytes world(56);put(world,16,3);put(world,20,wi);put(world,24,1);put(world,48,3);put(world,52,wv);
    Bytes surf(48);put(surf,8,3,2);put(surf,10,1,2);put(surf,16,mr);surf[20]=2;
    auto wr=store(arena,0,4,world),ws=store(arena,4,4,surf);
    auto wm=read_resolved_gfxworld(arena,wr,ws,false);
    if(!wm||wm->ranges[0].lightmap!=2||wm->vertices[1].light_u!=.5f)return 5;
    Bytes placement(60);f(placement,4,10);f(placement,16,1);f(placement,32,1);f(placement,48,1);f(placement,52,1);put(placement,56,model);
    auto instance=store(arena,4,4,placement);
    if(!append_resolved_static_instance(*wm,arena,instance)||wm->vertices.size()!=6||wm->vertices[3].x!=10)return 6;
    Bytes image(36);put(image,32,tn);auto im=store(arena,4,4,image);
    Bytes lm(8);put(lm,0,im);auto lmr=store(arena,4,4,lm);
    auto lights=read_resolved_lightmaps(arena,lmr,1);
    if(!lights||(*lights)[0].primary!="stone"||!(*lights)[0].secondary.empty())return 7;
    // Synthetic unsigned IW3 zone with one deliberately simple inline model.
    Bytes zone(68);put(zone,8+7*4,96);put(zone,8+8*4,6);
    put(zone,52,1);put(zone,56,0xffffffffu);put(zone,60,3);put(zone,64,0xffffffffu);
    append(zone,model_header(0xffffffffu,0xffffffffu,0));append(zone,Bytes{'p',0});
    append(zone,surface_header(0xffffffffu,0xffffffffu));append(zone,vertices(32));append(zone,Bytes{0,0,1,0,2,0});
    auto direct=read_inline_xmodel_zone(zone);
    if(!direct||direct->mesh.indices.size()!=3||direct->name!="p")return 8;
    Bytes packed(mz_compressBound(static_cast<mz_ulong>(zone.size())));mz_ulong size=static_cast<mz_ulong>(packed.size());
    if(mz_compress(packed.data(),&size,zone.data(),static_cast<mz_ulong>(zone.size()))!=MZ_OK)return 9;
    auto path=std::filesystem::temp_directory_path()/("openiw-model-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".ff");
    struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove(p,e);}} cleanup{path};
    {std::ofstream out(path,std::ios::binary);const char header[12]={'I','W','f','f','u','1','0','0',5,0,0,0};out.write(header,12);out.write(reinterpret_cast<const char*>(packed.data()),size);}
    if(!read_inline_xmodel_fastfile(path))return 10;
    zone.pop_back();if(read_inline_xmodel_zone(zone))return 11;
    return 0;
}
