// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/mesh.hpp"
#include <miniz.h>
#include <sstream>
#include <cmath>
#include <limits>
int main(){
    std::istringstream obj("v 0 0 0\nv 2 0 0\nv 2 2 0\nv 0 2 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nf 1/1 2/2 3/3 4/4\n");
    auto mesh=openiw::read_obj(obj);
    if(!mesh||mesh->vertices.size()!=4||mesh->indices!=std::vector<std::uint32_t>{0,1,2,0,2,3})return 1;
    if(mesh->vertices[0].x!=-1.f||mesh->vertices[2].y!=1.f)return 2;
    std::istringstream bad("v 0 0 0\nf 1 2 3\n");if(openiw::read_obj(bad))return 3;
    std::istringstream neg("v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n");if(!openiw::read_obj(neg))return 4;
    auto cube=openiw::sample_mesh();if(cube.vertices.size()!=8||cube.indices.size()!=36)return 5;
    auto mat=openiw::orbit_matrix(.5f,.3f,1.8f,4.f);for(float x:mat)if(!std::isfinite(x))return 6;
    openiw::OrbitInput stick;stick.set(3,4);if(std::abs(stick.x-.6f)>.001f||!stick.active)return 7;stick.reset();if(stick.active)return 8;
    openiw::Bytes ff{'I','W','f','f','u','1','0','0',5,0,0,0};
    unsigned char plain[]={1,2,3,4};unsigned char packed[64];mz_ulong len=sizeof(packed);
    if(mz_compress(packed,&len,plain,sizeof(plain))!=MZ_OK)return 9;
    ff.insert(ff.end(),packed,packed+len);
    auto out=openiw::inflate_fastfile_bounded(ff,16);
    if(!out||*out!=openiw::Bytes{1,2,3,4}||openiw::inflate_fastfile_bounded(ff,2))return 10;
    ff.pop_back();if(openiw::inflate_fastfile_bounded(ff,16))return 11;
    if(!openiw::validate_mesh(cube))return 12;
    auto corrupt=cube;corrupt.indices[0]=99;if(openiw::validate_mesh(corrupt))return 13;
    corrupt=cube;corrupt.vertices[0].light_u=std::numeric_limits<float>::quiet_NaN();
    if(openiw::validate_mesh(corrupt))return 14;
    corrupt=cube;corrupt.ranges={{0,3,"a"},{6,30,"b"}};
    if(openiw::validate_mesh(corrupt))return 15;
    return 0;
}
