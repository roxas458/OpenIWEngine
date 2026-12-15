// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/preview.hpp"
#include <miniz.h>
#include <algorithm>
int main(){
    for(unsigned format:{11u,12u,13u}){
        unsigned n=format==11?8:16;
        openiw::Bytes b(28+n);b[0]='I';b[1]='W';b[2]='i';b[3]=6;b[4]=format;b[5]=2;
        b[6]=4;b[8]=4;b[10]=1;b[12]=28+n;
        unsigned c=28+(format==11?0:8);b[c]=0;b[c+1]=248;
        if(format==12)std::fill(b.begin()+28,b.begin()+36,255);
        if(format==13)b[28]=255;
        auto t=openiw::decode_iwi6(b);
        if(!t||t->rgba.size()!=64||t->rgba[0]!=255||t->rgba[1]!=0||t->rgba[2]!=0||t->rgba[3]!=255)return 1;
        b.pop_back();if(openiw::decode_iwi6(b))return 2;
    }
    // Uncompressed IWI formats and allocation limits, using synthetic 1x1 pixels.
    for(unsigned format=2;format<=5;++format){
        const openiw::Bytes payloads[]={{10,20,30},{60,70},{90},{120}};
        const openiw::Bytes expected[]={{30,20,10,255},{60,60,60,70},{90,90,90,255},{255,255,255,120}};
        const auto& payload=payloads[format-2];
        openiw::Bytes image(28);image[0]='I';image[1]='W';image[2]='i';image[3]=6;
        image[4]=static_cast<std::uint8_t>(format);image[5]=2;image[6]=image[8]=image[10]=1;
        image[12]=static_cast<std::uint8_t>(28+payload.size());image.insert(image.end(),payload.begin(),payload.end());
        auto texture=openiw::decode_iwi6(image,4);
        if(!texture||texture->rgba!=expected[format-2]||openiw::decode_iwi6(image,3))return 7;
        image.pop_back();if(openiw::decode_iwi6(image))return 8;
    }
    openiw::Bytes ff{'I','W','f','f','u','1','0','0',5,0,0,0};
    unsigned char plain[]={1,2,3,4};unsigned char compressed[64];mz_ulong len=sizeof(compressed);
    if(mz_compress(compressed,&len,plain,sizeof(plain))!=MZ_OK)return 3;
    ff.insert(ff.end(),compressed,compressed+len);
    auto prefix=openiw::inflate_fastfile_prefix(ff);
    if(!prefix||*prefix!=openiw::Bytes{1,2,3,4})return 4;
    auto tex=openiw::checker_texture();openiw::Bytes a,b;
    openiw::render_preview(a,tex,.4f,.3f);openiw::render_preview(b,tex,.9f,.3f);
    if(a.size()!=openiw::preview_width*openiw::preview_height*4||a==b)return 5;
    const auto center=4*(openiw::preview_height/2*openiw::preview_width+openiw::preview_width/2);
    if(a[center]==19&&a[center+1]==28&&a[center+2]==40)return 6;
    return 0;
}
