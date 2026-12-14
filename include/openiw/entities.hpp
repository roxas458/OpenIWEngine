// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/iw3_runtime.hpp"
namespace openiw {
struct SceneEntity { std::uint32_t id{}; std::map<std::string,std::string> properties; };
struct SceneStart { std::uint32_t entity{}; std::array<float,3> origin{}; float yaw{}; };
std::optional<std::vector<SceneEntity>> parse_scene_entities(std::string_view text);
std::optional<std::vector<SceneEntity>> read_resolved_map_entities(const ZoneArena&,std::uint32_t);
std::vector<SceneStart> scene_starts(std::span<const SceneEntity>);
std::optional<Mesh> read_resolved_clip_triangles(const ZoneArena&,std::uint32_t);
}
