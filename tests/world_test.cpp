// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/mesh.hpp"
#include <sstream>
#include <bit>
#include <cmath>
namespace {
void put(openiw::Bytes& b,std::size_t p,unsigned v,unsigned n=4){for(unsigned i=0;i<n;++i)b[p+i]=static_cast<std::uint8_t>(v>>(8*i));}
}
int main(){
    std::istringstream x("MODEL\nVERSION 6\nNUMVERTS 3\nVERT 0\nOFFSET 0,0,0\nVERT 1\nOFFSET 2,0,0\nVERT 2\nOFFSET 0,0,2\nNUMFACES 1\nTRI 0 0 0 0\nVERT 0\nNORMAL 0 1 0\nCOLOR 1 1 1 1\nUV 1 0 0\nVERT 1\nNORMAL 0 1 0\nCOLOR 1 1 1 1\nUV 1 1 0\nVERT 2\nNORMAL 0 1 0\nCOLOR 1 1 1 1\nUV 1 0 1\nNUMMATERIALS 1\nMATERIAL 0 \"stone\" \"lambert\" \"../images/stone.dds\"\n");
    auto mesh=openiw::read_xmodel_export(x);
    if(!mesh||mesh->indices.size()!=3||mesh->texture_name!="../images/stone.dds"||mesh->vertices[1].u!=1)return 1;
    openiw::Bytes b(36+24+204+6);
    put(b,0,0x50534249);put(b,4,22);put(b,8,3);
    put(b,12,9);put(b,16,24);put(b,20,10);put(b,24,204);put(b,28,11);put(b,32,6);
    put(b,36+16,3,2);put(b,36+18,3,2);
    put(b,60+68,std::bit_cast<unsigned>(2.f));put(b,60+136+8,std::bit_cast<unsigned>(2.f));
    put(b,264,0,2);put(b,266,1,2);put(b,268,2,2);
    auto world=openiw::read_iw3_bsp(b);
    if(!world||world->vertices.size()!=3||world->indices.size()!=3)return 2;
    put(b,268,3,2);if(openiw::read_iw3_bsp(b))return 3;
    b.pop_back();if(openiw::read_iw3_bsp(b))return 4;
    return 0;
}
