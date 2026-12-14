// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/entities.hpp"
#include <bit>
namespace {
using namespace openiw;
void put(Bytes& b,std::size_t p,std::uint32_t v){for(unsigned j=0;j<4;++j)b[p+j]=static_cast<std::uint8_t>(v>>(8*j));}
}
int main(){
    using namespace openiw;
    std::string text="{ \"classname\" \"worldspawn\" }\n{ \"classname\" \"info_player_start\" \"origin\" \"1 2 3\" \"angle\" \"90\" }";
    auto e=parse_scene_entities(text);if(!e||e->size()!=2)return 1;
    auto starts=scene_starts(*e);if(starts.size()!=1||starts[0].origin[2]!=3||starts[0].yaw!=90)return 2;
    if(parse_scene_entities("{ \"key\" }"))return 3;
    std::array<std::uint32_t,9> sizes{};sizes[4]=4096;ZoneArena arena(sizes);
    auto store=[&](const Bytes& b){auto p=arena.append(4,4,b);return p?ZoneArena::encode(*p):0u;};
    Bytes str(text.begin(),text.end());str.push_back(0);
    Bytes ent(12);put(ent,4,store(str));put(ent,8,static_cast<std::uint32_t>(str.size()));
    auto loaded=read_resolved_map_entities(arena,store(ent));if(!loaded||loaded->size()!=2)return 4;
    Bytes verts(36);put(verts,12,std::bit_cast<std::uint32_t>(1.f));put(verts,32,std::bit_cast<std::uint32_t>(1.f));
    Bytes h(104);put(h,88,3);put(h,92,store(verts));put(h,96,1);put(h,100,store(Bytes{0,0,1,0,2,0}));
    auto mesh=read_resolved_clip_triangles(arena,store(h));if(!mesh||mesh->indices.size()!=3)return 5;
    put(h,100,store(Bytes{0,0,1,0,3,0}));if(read_resolved_clip_triangles(arena,store(h)))return 6;
    if(parse_scene_entities("{ \"key\" \"a\" \"key\" \"b\" }"))return 7;
    h.resize(168);put(h,164,store(ent));
    auto linked=read_clipmap_entities(arena,store(h));
    if(!linked||linked->size()!=2)return 8;
    return 0;
}
