// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/iw3_runtime.hpp"
#include "openiw/animation.hpp"
#include <bit>
#include <fstream>
#include <chrono>
#include <miniz.h>
namespace {
using namespace openiw;
void put(Bytes& b,std::size_t p,std::uint32_t n,unsigned count=4){for(unsigned i=0;i<count;++i)b[p+i]=static_cast<std::uint8_t>(n>>(8*i));}
void f(Bytes& b,std::size_t p,float x){put(b,p,std::bit_cast<std::uint32_t>(x));}
void append(Bytes& b,const Bytes& a){b.insert(b.end(),a.begin(),a.end());}
}
int main(){
    using namespace openiw;
    Bytes zone(68);put(zone,8+7*4,96);put(zone,8+8*4,6);put(zone,52,1);put(zone,56,0xffffffffu);put(zone,60,16);put(zone,64,0xffffffffu);
    Bytes world(732);for(unsigned p:{0u,4u,20u,52u,660u})put(world,p,0xffffffffu);
    put(world,16,3);put(world,24,1);put(world,48,3);put(world,60,4);put(world,64,0xffffffffu);put(world,580,1);put(world,668,0xffffffffu);put(world,264,1);put(world,268,0xffffffffu);
    append(zone,world);append(zone,Bytes{'w',0,'b',0,0,0,1,0,2,0});
    Bytes lightrefs(8);put(lightrefs,0,0xffffffffu);append(zone,lightrefs);
    Bytes light(36);put(light,0,3);put(light,24,1,2);put(light,26,1,2);put(light,28,1,2);put(light,32,0xffffffffu);
    append(zone,light);append(zone,Bytes{'l','i','g','h','t',0});
    Bytes surf(48);put(surf,8,3,2);put(surf,10,1,2);put(surf,16,0xffffffffu);surf[20]=0;
    append(zone,surf);
    Bytes mat(80);put(mat,0,0xffffffffu);mat[58]=1;put(mat,68,0xffffffffu);
    append(zone,mat);append(zone,Bytes{'m',0});
    Bytes table(12);table[7]=2;put(table,8,0xffffffffu);append(zone,table);
    Bytes image(36);put(image,0,3);put(image,24,1,2);put(image,26,1,2);put(image,28,1,2);put(image,32,0xffffffffu);
    put(image,4,0xffffffffu);
    append(zone,image);append(zone,Bytes{'s','t','o','n','e',0});
    append(zone,Bytes{1,0,1,0,1,0,1,0,21,0,0,0,4,0,0,0,10,20,30,255});
    Bytes placement(76);f(placement,4,3);f(placement,16,1);f(placement,32,1);f(placement,48,1);f(placement,52,1);put(placement,56,0xffffffffu);
    append(zone,placement);
    Bytes model(220);put(model,0,0xffffffffu);model[6]=1;put(model,32,0xffffffffu);put(model,44,1,2);put(model,196,1,2);
    append(zone,model);append(zone,Bytes{'p',0});
    Bytes surface(56);put(surface,2,3,2);put(surface,4,1,2);put(surface,12,0xffffffffu);put(surface,28,0xffffffffu);
    append(zone,surface);
    Bytes pv(96);f(pv,32,1);f(pv,72,1);for(unsigned j=0;j<3;++j)put(pv,j*32+16,0xffffffffu);
    append(zone,pv);append(zone,Bytes{0,0,1,0,2,0});
    Bytes verts(132);f(verts,44,2);f(verts,96,2);
    for(unsigned j=0;j<3;++j)put(verts,j*44+16,0xffffffffu);
    append(zone,verts);append(zone,Bytes{1,2,3,4});
    auto result=read_inline_world_zone(zone);
    if(!result.scene||result.scene->mesh.indices.size()!=6||result.scene->mesh.ranges[0].material!="stone"||result.scene->lightmaps.size()!=1||result.scene->lightmaps[0].primary!="light"||result.scene->mesh.ranges[0].lightmap!=0||result.scene->embedded.at("stone").rgba!=Bytes{30,20,10,255})return 1;
    auto bad=zone;put(bad,68+260,1);if(read_inline_world_zone(bad).scene)return 2;
    bad=zone;bad.pop_back();if(read_inline_world_zone(bad).scene)return 3;
    Bytes packed(mz_compressBound(static_cast<mz_ulong>(zone.size())));mz_ulong size=static_cast<mz_ulong>(packed.size());
    if(mz_compress(packed.data(),&size,zone.data(),static_cast<mz_ulong>(zone.size()))!=MZ_OK)return 4;
    auto path=std::filesystem::temp_directory_path()/("openiw-retail-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".ff");
    struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove(p,e);}} cleanup{path};
    {std::ofstream o(path,std::ios::binary);const char h[12]={'I','W','f','f','u','1','0','0',5,0,0,0};o.write(h,12);o.write(reinterpret_cast<const char*>(packed.data()),size);}
    if(!read_inline_world_fastfile(path).scene||read_fastfile_stream(path,32))return 5;
    Bone a,b;a.rotation={0,0,0,1};b.rotation={0,0,0,-1};b.translation={2,0,0};
    auto pose=interpolate_pose(std::span<const Bone>(&a,1),std::span<const Bone>(&b,1),.5f);
    if(!pose||(*pose)[0].translation[0]!=1.f||(*pose)[0].rotation[3]!=1.f)return 6;
    b.parent=0;if(interpolate_pose(std::span<const Bone>(&a,1),std::span<const Bone>(&b,1),.5f))return 7;
    return 0;
}
