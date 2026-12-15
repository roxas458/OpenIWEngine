// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/vfs.hpp"
#include <span>

namespace openiw {
struct FastfileHeader { std::uint32_t version; };
struct Texture {
    std::uint16_t width{}, height{};
    Bytes rgba;
};
std::optional<FastfileHeader> inspect_iw3_fastfile(std::span<const std::uint8_t> bytes);
std::optional<Bytes> inflate_fastfile_bounded(std::span<const std::uint8_t> bytes,std::size_t limit);
std::optional<Bytes> inflate_fastfile_prefix(std::span<const std::uint8_t> bytes);
std::optional<Texture> decode_iwi6(std::span<const std::uint8_t> bytes,std::size_t rgba_budget=64u*1024u*1024u);
std::optional<Texture> decode_iwi6_bgra(std::span<const std::uint8_t> bytes);
}
