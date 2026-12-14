// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/iw3_runtime.hpp"
namespace openiw {
// Preview interpolation only; not a decoder for original XAnimParts.
std::optional<std::vector<Bone>> interpolate_pose(std::span<const Bone> a,std::span<const Bone> b,float alpha);
}
