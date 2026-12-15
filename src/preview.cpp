// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/preview.hpp"
#include <algorithm>
#include <cmath>
#include <array>
namespace openiw {
Texture checker_texture(){
    Texture t{32,32,Bytes(32*32*4)};
    for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x){
        auto i=4*(y*32+x);bool a=((x/4+y/4)%2)==0;
        t.rgba[i]=a?170:55;t.rgba[i+1]=a?190:95;t.rgba[i+2]=a?210:145;t.rgba[i+3]=255;
    }
    return t;
}
float preview_normal_factor(std::array<float,4> sample){
    const float x=sample[0]*2.f-1.f,y=sample[1]*2.f-1.f,z=sample[2]*2.f-1.f;
    const float inv=1.f/std::sqrt(std::max(x*x+y*y+z*z,1e-6f));
    const float d=std::clamp((x*.36f+y*.48f+z*.8f)*inv,0.f,1.f);
    return 1.f+std::clamp(sample[3],0.f,1.f)*((.25f+.75f*d)/.85f-1.f);
}
PreviewMaterialMaps material_test_maps(){
    PreviewMaterialMaps maps{{32,32,Bytes(32*32*4)},{32,32,Bytes(32*32*4)}};
    for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x){
        auto i=4*(y*32+x);
        auto nx=.35f*std::sin(float(x)*6.2831853f/16.f);
        auto ny=.35f*std::cos(float(y)*6.2831853f/16.f);
        auto nz=std::sqrt(1.f-nx*nx-ny*ny);
        auto enc=[](float v){return static_cast<std::uint8_t>(std::lround((v*.5f+.5f)*255.f));};
        maps.normal.rgba[i]=enc(nx);maps.normal.rgba[i+1]=enc(ny);maps.normal.rgba[i+2]=enc(nz);maps.normal.rgba[i+3]=255;
        const auto band=static_cast<std::uint8_t>(((x/8+y/8)%2)?100:20);
        maps.reflection.rgba[i]=band/2;maps.reflection.rgba[i+1]=band;maps.reflection.rgba[i+2]=band;maps.reflection.rgba[i+3]=255;
    }
    return maps;
}
bool light_normal_preview(Texture& texture){
    if(!texture.width||!texture.height||texture.rgba.size()!=std::size_t(texture.width)*texture.height*4)return false;
    constexpr float lx=.36f,ly=.48f,lz=.8f;
    for(std::size_t i=0;i<texture.rgba.size();i+=4){
        const float x=texture.rgba[i]/127.5f-1.f,y=texture.rgba[i+1]/127.5f-1.f,z=texture.rgba[i+2]/127.5f-1.f;
        const float n=std::sqrt(x*x+y*y+z*z);
        const float diffuse=n>1e-6f?std::clamp((x*lx+y*ly+z*lz)/n,0.f,1.f):0.f;
        const auto shade=static_cast<std::uint8_t>(std::lround((.25f+.75f*diffuse)*255.f));
        texture.rgba[i]=texture.rgba[i+1]=texture.rgba[i+2]=shade;
    }
    return true;
}
void render_preview(Bytes& frame,const Texture& tex,float yaw,float pitch){
    frame.resize(preview_width*preview_height*4);
    const float sy=std::sin(yaw),cy=std::cos(yaw),sp=std::sin(pitch),cp=std::cos(pitch);
    auto rotate=[&](std::array<float,3> v){
        const float y=cp*v[1]-sp*v[2],z=sp*v[1]+cp*v[2];
        return std::array<float,3>{cy*v[0]+sy*z,y,-sy*v[0]+cy*z};
    };
    const auto origin=rotate({0,0,-4});
    for(unsigned y=0;y<preview_height;++y)for(unsigned x=0;x<preview_width;++x){
        auto i=4*(y*preview_width+x);
        frame[i]=19;frame[i+1]=28;frame[i+2]=40;frame[i+3]=255;
        const auto ray=rotate({(float(x)+.5f-preview_width*.5f)/float(preview_height),
            (float(y)+.5f-preview_height*.5f)/float(preview_height),1.f});
        float near=0,far=100;unsigned axis=0;bool hit=true;
        for(unsigned a=0;a<3;++a){
            if(std::abs(ray[a])<1e-6f){if(std::abs(origin[a])>1)hit=false;continue;}
            float t0=(-1-origin[a])/ray[a],t1=(1-origin[a])/ray[a];
            if(t0>t1)std::swap(t0,t1);
            if(t0>near){near=t0;axis=a;}
            far=std::min(far,t1);if(near>far){hit=false;break;}
        }
        if(!hit || !tex.width || !tex.height || tex.rgba.size()!=std::size_t(tex.width)*tex.height*4)continue;
        const auto u=(axis+1)%3,v=(axis+2)%3;
        const float s=std::clamp((origin[u]+near*ray[u]+1)*.5f,0.f,.99999f);
        const float t=std::clamp((origin[v]+near*ray[v]+1)*.5f,0.f,.99999f);
        const auto j=4*(std::size_t(unsigned(t*tex.height))*tex.width+unsigned(s*tex.width));
        const float light=axis==1?.72f:axis==0?.86f:1.f;
        for(unsigned c=0;c<3;++c)frame[i+c]=static_cast<std::uint8_t>(tex.rgba[j+c]*light);
    }
}
}
