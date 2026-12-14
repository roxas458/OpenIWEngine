// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/iw3_runtime.hpp"
namespace openiw {
// Preview interpolation only; not a decoder for original XAnimParts.
std::optional<std::vector<Bone>> interpolate_pose(std::span<const Bone> a,std::span<const Bone> b,float alpha);
struct PoseKey { float time{}; std::vector<Bone> bones; };
// Project-generated poses only, not retail XAnimParts compressed tracks.
std::optional<std::vector<Bone>> sample_pose_keys(std::span<const PoseKey>,float seconds,bool loop);
}
