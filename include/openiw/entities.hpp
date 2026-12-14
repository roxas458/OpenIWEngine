// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/iw3_runtime.hpp"
namespace openiw {
std::optional<std::vector<SceneEntity>> parse_scene_entities(std::string_view text);
std::optional<std::vector<SceneEntity>> read_resolved_map_entities(const ZoneArena&,std::uint32_t);
std::vector<SceneStart> scene_starts(std::span<const SceneEntity>);
void attach_scene_entities(NativeScene&,std::vector<SceneEntity>,const PreviewTransform&);
std::optional<Mesh> read_resolved_clip_triangles(const ZoneArena&,std::uint32_t);
}
