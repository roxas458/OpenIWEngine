// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
namespace openiw {
constexpr unsigned preview_width=320, preview_height=192;
Texture checker_texture();
// Diagnostic diffuse lighting in tangent space, not a material shader.
bool light_normal_preview(Texture& texture);
void render_preview(Bytes& frame,const Texture& texture,float yaw,float pitch);
}
