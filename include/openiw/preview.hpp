// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
#include <array>
#include <algorithm>
#include <string_view>
#include <string>
#include <optional>
#include <cstdint>
namespace openiw {
constexpr unsigned preview_width=320, preview_height=192;
Texture checker_texture();
constexpr std::size_t preview_texture_budget(bool mobile){return (mobile?32u:64u)*1024u*1024u;}
enum class PreviewQuality { low, medium, high };
struct PreviewSettings { unsigned scale_percent, fps; std::size_t texture_budget; };
constexpr PreviewSettings preview_settings(PreviewQuality quality,bool mobile){
    const auto budget=preview_texture_budget(mobile);
    switch(quality){
        case PreviewQuality::low:return {50,30,budget/2};
        case PreviewQuality::medium:return {75,30,budget*3/4};
        case PreviewQuality::high:return {100,60,budget};
    }
    return {100,60,budget};
}
constexpr std::optional<PreviewQuality> parse_preview_quality(std::string_view s){
    if(s=="low")return PreviewQuality::low;
    if(s=="medium")return PreviewQuality::medium;
    if(s=="high")return PreviewQuality::high;
    return std::nullopt;
}
constexpr unsigned scaled_extent(unsigned pixels,unsigned percent){
    if(!pixels)return 0;
    return static_cast<unsigned>(std::max<std::uint64_t>(1,std::uint64_t(pixels)*std::clamp(percent,50u,100u)/100));
}
constexpr std::uint64_t frame_delay_ns(std::uint64_t elapsed,unsigned fps){
    if(!fps)return 0;
    auto period=1000000000ull/fps;
    return elapsed<period?period-elapsed:0;
}
constexpr std::string_view quality_name(PreviewQuality q){
    switch(q){case PreviewQuality::low:return "low";case PreviewQuality::medium:return "medium";default:return "high";}
}
struct PreviewPreferences {PreviewQuality quality=PreviewQuality::medium;bool adaptive=true;};
inline std::string encode_preferences(PreviewPreferences p){
    return "v1 "+std::string(quality_name(p.quality))+(p.adaptive?" adaptive\n":" fixed\n");
}
inline std::optional<PreviewPreferences> decode_preferences(std::string_view s){
    if(s.size()>64||!s.starts_with("v1 "))return std::nullopt;
    s.remove_prefix(3);
    if(s.ends_with("\n"))s.remove_suffix(1);
    auto space=s.find(' ');if(space==s.npos)return std::nullopt;
    auto q=parse_preview_quality(s.substr(0,space));if(!q)return std::nullopt;
    auto mode=s.substr(space+1);
    if(mode!="adaptive"&&mode!="fixed")return std::nullopt;
    return PreviewPreferences{*q,mode=="adaptive"};
}
// Work time includes CPU submission/acquisition waits, not GPU timestamp queries.
struct AdaptiveScale {
    unsigned ceiling=100,scale=100,samples=0,fast_windows=0;
    std::uint64_t total=0;
    void reset(unsigned cap){ceiling=scale=std::clamp(cap,50u,100u);clear();}
    void clear(){samples=fast_windows=0;total=0;}
    bool observe(std::uint64_t work_ns,unsigned fps){
        if(!fps||!work_ns)return false;
        total+=std::min<std::uint64_t>(work_ns,250000000);
        if(++samples<30)return false;
        auto avg=total/samples;total=0;samples=0;
        auto target=1000000000ull/fps;auto previous=scale;
        if(avg>target*115/100){scale=std::max(50u,scale-std::min(scale-50u,5u));fast_windows=0;}
        else if(avg<target*80/100){
            if(++fast_windows>=3){scale=std::min(ceiling,scale+5);fast_windows=0;}
        }else fast_windows=0;
        return previous!=scale;
    }
};
struct FrameMetrics {
    std::uint64_t duration=0,work=0;unsigned frames=0;
    void clear(){duration=work=0;frames=0;}
    bool add(std::uint64_t interval,std::uint64_t cpu_work){
        if(!interval||interval>1000000000ull){clear();return false;}
        duration+=interval;work+=cpu_work;++frames;return duration>=1000000000ull;
    }
    double fps()const{return duration?double(frames)*1e9/double(duration):0.;}
    double frame_ms()const{return frames?double(duration)/frames/1e6:0.;}
    double work_ms()const{return frames?double(work)/frames/1e6:0.;}
};
// Bound retained CPU data used to rebuild a small static preview.
constexpr std::size_t recovery_snapshot_budget(bool mobile){return (mobile?16u:32u)*1024u*1024u;}
struct RecoveryBudget {
    std::size_t remaining;
    bool add(std::size_t count,std::size_t element_size=1){
        if(element_size&&count>remaining/element_size)return false;
        remaining-=count*element_size;return true;
    }
};
struct PreviewRecovery {
    unsigned attempts{},successes{};
    bool allowed=true;
    bool request(bool suspended,bool has_snapshot){
        if(!allowed||suspended||!has_snapshot||attempts>=2)return false;
        ++attempts;return true;
    }
    void succeeded(){++successes;}
    void disable(){allowed=false;}
};
struct PreviewMaterialMaps { Texture normal,reflection; };
// Generated texture data for the platform-independent material test.
PreviewMaterialMaps material_test_maps();
// Reference lighting factor for the diagnostic tangent-space shader.
float preview_normal_factor(std::array<float,4> sample);
// Diagnostic diffuse lighting in tangent space, not a material shader.
bool light_normal_preview(Texture& texture);
void render_preview(Bytes& frame,const Texture& texture,float yaw,float pitch);
}
