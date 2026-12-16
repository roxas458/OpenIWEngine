// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/preview.hpp"
#include <miniz.h>
#include <algorithm>
#include <cmath>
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
    // BC5 two-channel block, cropped edge, normal reconstruction and bounded mip selection.
    openiw::Bytes bc(44);bc[0]='I';bc[1]='W';bc[2]='i';bc[3]=6;bc[4]=14;bc[5]=2;
    bc[6]=3;bc[8]=2;bc[10]=1;bc[12]=44;bc[28]=128;bc[36]=128;
    auto rg=openiw::decode_iwi6(bc);
    auto normal=openiw::decode_iwi6_with_options(bc,{24,0,false,true});
    if(!rg||!normal||rg->rgba.size()!=24||rg->rgba[0]!=128||rg->rgba[1]!=128||rg->rgba[2]!=0||normal->rgba[2]!=255)return 9;
    if(!openiw::light_normal_preview(*normal)||normal->rgba[0]<200||normal->rgba[0]!=normal->rgba[1])return 10;
    bc[28]=255;bc[29]=0;bc[30]=2;bc[36]=0;bc[37]=255;bc[38]=7;
    auto interpolated=openiw::decode_iwi6(bc);
    if(!interpolated||interpolated->rgba[0]!=218||interpolated->rgba[1]!=255)return 11;
    bc.pop_back();if(openiw::decode_iwi6(bc))return 12;
    // IWI luminance 4x4, stored as 1x1 then 2x2 then 4x4.
    openiw::Bytes mip(49);mip[0]='I';mip[1]='W';mip[2]='i';mip[3]=6;mip[4]=4;
    mip[6]=4;mip[8]=4;mip[10]=1;mip[12]=49;mip[16]=33;mip[20]=29;
    mip[28]=17;std::fill(mip.begin()+29,mip.begin()+33,42);std::fill(mip.begin()+33,mip.end(),90);
    auto full=openiw::decode_iwi6(mip);
    auto half=openiw::decode_iwi6_with_options(mip,{16,0,true,false});
    auto smallest=openiw::decode_iwi6_with_options(mip,{4,2,false,false});
    if(!full||full->width!=4||full->rgba[0]!=90||!half||half->width!=2||half->rgba[0]!=42||!smallest||smallest->rgba[0]!=17)return 13;
    if(openiw::decode_iwi6(mip,16)||openiw::decode_iwi6_with_options(mip,{64,3,false,false}))return 14;
    mip[16]=32;if(openiw::decode_iwi6(mip))return 15;
    // Generated diagnostic maps and a CPU reference for the shared shader's neutral fallback.
    auto maps=openiw::material_test_maps();
    if(maps.normal.width!=32||maps.normal.rgba.size()!=4096||maps.reflection.rgba.size()!=4096)return 16;
    if(openiw::preview_texture_budget(true)!=32u*1024u*1024u||openiw::preview_texture_budget(false)!=64u*1024u*1024u)return 17;
    if(openiw::preview_normal_factor({0,0,0,0})!=1.f||
       std::abs(openiw::preview_normal_factor({.5f,.5f,1.f,1.f})-1.f)>1e-5f||
       openiw::preview_normal_factor({.5f,.5f,0.f,1.f})>=1.f)return 18;
    using openiw::PreviewQuality;
    constexpr auto low=openiw::preview_settings(PreviewQuality::low,true);
    constexpr auto medium=openiw::preview_settings(PreviewQuality::medium,true);
    constexpr auto high=openiw::preview_settings(PreviewQuality::high,false);
    static_assert(low.scale_percent==50&&low.fps==30&&low.texture_budget==16u*1024u*1024u);
    static_assert(medium.scale_percent==75&&medium.texture_budget==24u*1024u*1024u);
    static_assert(high.scale_percent==100&&high.fps==60&&high.texture_budget==64u*1024u*1024u);
    static_assert(openiw::scaled_extent(1920,75)==1440&&openiw::scaled_extent(1080,50)==540);
    static_assert(openiw::scaled_extent(1,50)==1&&openiw::scaled_extent(0,75)==0);
    static_assert(openiw::frame_delay_ns(10000000,30)==23333333&&openiw::frame_delay_ns(40000000,30)==0);
    if(openiw::parse_preview_quality("invalid")||openiw::parse_preview_quality("medium")!=PreviewQuality::medium)return 19;
    auto prefs=openiw::decode_preferences(openiw::encode_preferences({PreviewQuality::high,false}));
    if(!prefs||prefs->quality!=PreviewQuality::high||prefs->adaptive||openiw::decode_preferences("v2 high fixed")||openiw::decode_preferences("v1 low bad"))return 20;
    openiw::AdaptiveScale scale;scale.reset(75);
    for(unsigned i=0;i<30;++i)scale.observe(50000000,30);
    if(scale.scale!=70)return 21;
    for(unsigned i=0;i<90;++i)scale.observe(10000000,30);
    if(scale.scale!=75)return 22;
    for(unsigned i=0;i<300;++i)scale.observe(50000000,30);
    if(scale.scale!=50)return 23;
    scale.reset(50);for(unsigned i=0;i<90;++i)scale.observe(10000000,30);if(scale.scale!=50)return 24;
    openiw::FrameMetrics metrics;
    for(unsigned i=0;i<10;++i)metrics.add(100000000,20000000);
    if(std::abs(metrics.fps()-10.)>1e-6||std::abs(metrics.frame_ms()-100.)>1e-6||std::abs(metrics.work_ms()-20.)>1e-6)return 25;
    metrics.clear();if(metrics.frames||metrics.fps()!=0.)return 26;
    static_assert(openiw::recovery_snapshot_budget(true)==16u*1024u*1024u);
    static_assert(openiw::recovery_snapshot_budget(false)==32u*1024u*1024u);
    openiw::RecoveryBudget snapshot{16};
    if(!snapshot.add(3,4)||snapshot.remaining!=4||snapshot.add(2,4)||snapshot.remaining!=4||
       snapshot.add(static_cast<std::size_t>(-1),8)||!snapshot.add(4))return 27;
    openiw::PreviewRecovery recovery;
    if(recovery.request(true,true)||recovery.request(false,false)||recovery.attempts)return 28;
    if(!recovery.request(false,true))return 29;
    recovery.succeeded();
    if(!recovery.request(false,true)||recovery.request(false,true)||recovery.successes!=1)return 30;
    openiw::PreviewRecovery disabled;disabled.disable();
    if(disabled.request(false,true))return 31;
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
