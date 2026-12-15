// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/iw3_runtime.hpp"
#include "openiw/animation.hpp"
#include <bit>
#include <chrono>
#include <fstream>
namespace {
using namespace openiw;
void put(Bytes& b,std::size_t p,std::uint32_t n,unsigned count=4){for(unsigned i=0;i<count;++i)b[p+i]=static_cast<std::uint8_t>(n>>(8*i));}
void f(Bytes& b,std::size_t p,float x){put(b,p,std::bit_cast<std::uint32_t>(x));}
std::uint32_t store(ZoneArena& a,unsigned block,const Bytes& b){auto r=a.append(block,4,b);return r?ZoneArena::encode(*r):0;}
}
int main(){
    using namespace openiw;
    std::array<std::uint32_t,9> sizes{};sizes.fill(8192);
    ZoneArena a(sizes);
    auto name=store(a,4,Bytes{'s','t','o','n','e',0});
    Bytes image(36);put(image,0,3);put(image,24,1,2);put(image,26,1,2);put(image,28,1,2);put(image,32,name);
    auto im=store(a,4,image);
    Bytes table(12);table[7]=2;put(table,8,im);
    auto tr=store(a,4,table);
    Bytes material(80);put(material,0,name);material[58]=1;put(material,68,tr);
    auto mr=store(a,4,material);
    auto m=read_resolved_material(a,mr);
    if(!m||m->albedo!="stone"||m->images.size()!=1)return 1;
    Bytes extra_table(36);
    put(extra_table,0,42);extra_table[6]=3;extra_table[7]=2;put(extra_table,8,im);
    extra_table[19]=5;put(extra_table,20,im);
    extra_table[31]=11;put(extra_table,32,0xffffffffu);
    Bytes technique(148);put(technique,0,name);auto technique_ref=store(a,4,technique);
    auto extended=material;extended[58]=3;put(extended,64,technique_ref);put(extended,68,store(a,4,extra_table));
    auto extended_material=read_resolved_material(a,store(a,4,extended));
    if(!extended_material||extended_material->bindings.size()!=2||extended_material->images.size()!=1||
       extended_material->albedo!="stone"||extended_material->technique_set!="stone"||
       extended_material->unsupported_bindings!=1||extended_material->bindings[0].name_hash!=42||
       extended_material->bindings[1].semantic!=5)return 10;
    auto decoded=read_resolved_image(a,im);if(!decoded||decoded->width!=1)return 2;
    Bytes header(220);header[4]=2;header[5]=1;
    auto ids=store(a,4,Bytes{1,0,2,0}),parents=store(a,4,Bytes{1});
    Bytes pose(64);f(pose,12,1);f(pose,44,1);f(pose,48,2);
    auto pr=store(a,4,pose);put(header,8,ids);put(header,12,parents);put(header,28,pr);
    auto model=store(a,0,header);
    auto skeleton=read_resolved_skeleton(a,model);
    if(!skeleton||skeleton->size()!=2||(*skeleton)[1].parent!=0||(*skeleton)[1].translation[0]!=2)return 3;
    Bytes verts(132);f(verts,44,2);f(verts,96,2);
    for(unsigned i=0;i<3;++i)put(verts,i*44+16,0xffffffffu);
    f(verts,44+28,.5f);
    auto vr=store(a,4,verts),ir=store(a,4,Bytes{0,0,1,0,2,0});
    Bytes surf(48);put(surf,8,3,2);put(surf,10,1,2);put(surf,16,mr);
    auto sr=store(a,4,surf);
    Bytes world(56);put(world,16,3);put(world,20,ir);put(world,24,1);put(world,48,3);put(world,52,vr);
    auto wr=store(a,0,world);
    Bytes lm(8);put(lm,0,im);auto lr=store(a,4,lm);
    SceneSpec spec{wr,sr,0,0,lr,1};
    auto scene=assemble_resolved_scene(a,spec);
    if(!scene||scene->mesh.vertices.size()!=3||scene->mesh.ranges[0].material!="stone"||scene->mesh.ranges[0].lightmap!=0||scene->lightmaps[0].primary!="stone")return 4;
    auto path=std::filesystem::temp_directory_path()/("openiw-scene-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".oiws");
    struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove(p,e);}} cleanup{path};
    Bytes h(68);put(h,0,0x5357494fu);put(h,4,1);put(h,8,wr);put(h,12,sr);put(h,24,lr);put(h,28,1);
    auto blocks=a.views();
    for(unsigned i=0;i<9;++i)put(h,32+4*i,static_cast<std::uint32_t>(blocks[i].size()));
    {std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(h.data()),h.size());for(auto b:blocks)if(!b.empty())out.write(reinterpret_cast<const char*>(b.data()),b.size());}
    if(!read_resolved_scene_file(path))return 5;
    Bytes clipverts(36);f(clipverts,12,2);f(clipverts,32,2);
    auto cv=store(a,4,clipverts);
    Bytes clip(104);put(clip,88,3);put(clip,92,cv);put(clip,96,1);put(clip,100,ir);
    spec.clipmap=store(a,4,clip);
    std::string ents="{ \"classname\" \"info_player_start\" \"origin\" \"1 0 1\" \"angle\" \"90\" }";
    Bytes text(ents.begin(),ents.end());text.push_back(0);
    auto er=store(a,4,text);
    Bytes map(12);put(map,4,er);put(map,8,static_cast<std::uint32_t>(text.size()));
    spec.map_entities=store(a,4,map);
    auto combined=assemble_resolved_scene(a,spec);
    if(!combined||!combined->collision||combined->starts.size()!=1||combined->starts[0].origin!=std::array<float,3>{0,0,0}||
       combined->collision->vertices[1].x!=combined->mesh.vertices[1].x)return 6;
    h.resize(76);put(h,4,2);put(h,68,spec.clipmap);put(h,72,spec.map_entities);
    blocks=a.views();
    for(unsigned i=0;i<9;++i)put(h,32+4*i,static_cast<std::uint32_t>(blocks[i].size()));
    {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(h.data()),h.size());for(auto b:blocks)if(!b.empty())out.write(reinterpret_cast<const char*>(b.data()),b.size());}
    auto loaded=read_resolved_scene_file(path);if(!loaded||!loaded->collision||loaded->starts.size()!=1)return 7;
    spec.instance_count=10001;if(assemble_resolved_scene(a,spec))return 8;
    Bone first,second;first.rotation=second.rotation={0,0,0,1};second.translation={2,0,0};
    std::array<PoseKey,2> keys{{{0,{first}},{2,{second}}}};
    auto pose_sample=sample_pose_keys(keys,3,true);
    if(!pose_sample||(*pose_sample)[0].translation[0]!=1.f)return 9;
    return 0;
}
