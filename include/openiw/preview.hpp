// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
#include <array>
#include <algorithm>
#include <string_view>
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
struct PreviewMaterialMaps { Texture normal,reflection; };
// Generated texture data for the platform-independent material test.
PreviewMaterialMaps material_test_maps();
// Reference lighting factor for the diagnostic tangent-space shader.
float preview_normal_factor(std::array<float,4> sample);
// Diagnostic diffuse lighting in tangent space, not a material shader.
bool light_normal_preview(Texture& texture);
void render_preview(Bytes& frame,const Texture& texture,float yaw,float pitch);
}
