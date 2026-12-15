// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/zone.hpp"
#include "openiw/mesh.hpp"
#include <miniz.h>
#include <sstream>
#include <fstream>
#include <chrono>
namespace {
void put(openiw::Bytes& b,std::size_t p,std::uint32_t n){for(unsigned i=0;i<4;++i)b[p+i]=static_cast<std::uint8_t>(n>>(8*i));}
}
int main(){
    openiw::Bytes b(60+4+4+16);
    put(b,0,200);put(b,8+4*4,128);put(b,44,1);put(b,48,0xffffffffu);put(b,52,2);put(b,56,0xffffffffu);
    put(b,60,0xffffffffu);b[64]='a';b[65]='b';b[66]='c';
    put(b,68,3);put(b,72,0xffffffffu);put(b,76,16);put(b,80,0x40000005u);
    auto z=openiw::read_zone_catalog(b);
    if(!z||z->assets.size()!=2||z->content_offset!=84||z->assets[1].ref.block!=4||z->assets[1].ref.offset!=4)return 1;
    auto bad=b;put(bad,80,0x90000001u);if(openiw::read_zone_catalog(bad))return 2;
    bad=b;bad.pop_back();if(openiw::read_zone_catalog(bad))return 3;
    unsigned char compressed[256];mz_ulong len=sizeof(compressed);
    if(mz_compress(compressed,&len,b.data(),b.size())!=MZ_OK)return 4;
    auto path=std::filesystem::temp_directory_path()/("openiw-zone-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".ff");
    struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove(p,e);}} cleanup{path};
    {std::ofstream f(path,std::ios::binary);const char header[12]={'I','W','f','f','u','1','0','0',5,0,0,0};f.write(header,12);f.write(reinterpret_cast<char*>(compressed),len);}
    if(!openiw::inspect_zone_file(path))return 5;
    std::istringstream obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\nusemtl stone\nf 1 2 3\nusemtl wood\nf 2 4 3\n");
    auto mesh=openiw::read_obj(obj);
    if(!mesh||mesh->ranges.size()!=2||mesh->ranges[0].material!="stone"||mesh->ranges[1].first!=3||mesh->ranges[1].material!="wood")return 6;
    openiw::Bytes map(76);put(map,52,2);put(map,56,0xffffffffu);
    put(map,60,15);put(map,64,0xffffffffu);put(map,68,16);put(map,72,0xffffffffu);
    const std::string entities="{ \"classname\" \"worldspawn\" }";
    map.resize(88);put(map,76,0xffffffffu);put(map,80,0xffffffffu);put(map,84,static_cast<std::uint32_t>(entities.size()+1));
    map.insert(map.end(),{'m',0});map.insert(map.end(),entities.begin(),entities.end());map.push_back(0);
    auto prefix=openiw::deserialize_zone_prefix(map);
    if(!prefix||prefix->next_asset!=1||prefix->next_offset!=map.size()||!prefix->has_map_entities||prefix->map_entities!=entities)return 7;
    map.pop_back();
    auto truncated=openiw::deserialize_zone_prefix(map);
    if(!truncated||truncated->next_asset!=0||truncated->next_offset!=76||truncated->stop_reason.empty()||truncated->has_map_entities)return 8;
    return 0;
}
