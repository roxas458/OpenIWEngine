// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/mesh.hpp"
#include "openiw/zone.hpp"
#include <bit>
namespace {
void put(openiw::Bytes& b,std::size_t p,std::uint32_t n,unsigned count=4){for(unsigned i=0;i<count;++i)b[p+i]=static_cast<std::uint8_t>(n>>(8*i));}
}
int main(){
    for(auto kind:{openiw::NativeGeometryKind::xsurface,openiw::NativeGeometryKind::gfxworld}){
        bool world=kind==openiw::NativeGeometryKind::gfxworld;unsigned stride=world?44:32;
        openiw::Bytes v(stride*3),i{0,0,1,0,2,0};
        put(v,stride,std::bit_cast<unsigned>(2.f));put(v,2*stride+8,std::bit_cast<unsigned>(2.f));
        for(unsigned j=0;j<3;++j)put(v,j*stride+16,0xffffffffu);
        if(world)put(v,stride+20,std::bit_cast<unsigned>(1.f));else put(v,stride+22,0x3c00,2);
        auto m=openiw::read_native_geometry(kind,v,i);
        if(!m||m->vertices.size()!=3||m->vertices[1].u!=1.f||m->indices.size()!=3)return 1;
        i[4]=3;if(openiw::read_native_geometry(kind,v,i))return 2;
    }
    openiw::Bytes b(76+12+2+4);
    put(b,8+4*4,128);put(b,52,2);put(b,56,0xffffffffu);
    put(b,60,31);put(b,64,0xffffffffu);put(b,68,3);put(b,72,0xffffffffu);
    put(b,76,0xffffffffu);put(b,80,3);put(b,84,0xffffffffu);
    b[88]='a';b[90]='x';b[91]='y';b[92]='z';
    auto prefix=openiw::deserialize_zone_prefix(b);
    if(!prefix||prefix->named.size()!=1||prefix->named[0].name!="a"||prefix->next_asset!=1||prefix->next_offset!=94)return 3;
    b.pop_back();if(openiw::deserialize_zone_prefix(b))return 4;
    openiw::Bytes block{1,2,3,4};openiw::ZoneBlocks blocks{};blocks[4]=block;
    openiw::ZoneRef ref{openiw::ZoneRefKind::block_offset,4,1};
    auto data=openiw::resolve_zone_range(ref,blocks,3);
    if(!data||(*data)[0]!=2||openiw::resolve_zone_range(ref,blocks,4))return 5;
    return 0;
}
