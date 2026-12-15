// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
#include <array>
namespace openiw {
constexpr unsigned preview_width=320, preview_height=192;
Texture checker_texture();
constexpr std::size_t preview_texture_budget(bool mobile){return (mobile?32u:64u)*1024u*1024u;}
struct PreviewMaterialMaps { Texture normal,reflection; };
// Generated texture data for the platform-independent material test.
PreviewMaterialMaps material_test_maps();
// Reference lighting factor for the diagnostic tangent-space shader.
float preview_normal_factor(std::array<float,4> sample);
// Diagnostic diffuse lighting in tangent space, not a material shader.
bool light_normal_preview(Texture& texture);
void render_preview(Bytes& frame,const Texture& texture,float yaw,float pitch);
}
