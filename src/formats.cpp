// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/formats.hpp"
#include <algorithm>
#include <string_view>

namespace openiw {
namespace {
std::uint16_t le16(std::span<const std::uint8_t> b, std::size_t p) {
    return static_cast<std::uint16_t>(b[p] | (static_cast<unsigned>(b[p+1]) << 8));
}
std::uint32_t le32(std::span<const std::uint8_t> b, std::size_t p) {
    return static_cast<std::uint32_t>(le16(b,p)) |
        (static_cast<std::uint32_t>(le16(b,p+2)) << 16);
}
bool magic(std::span<const std::uint8_t> b, std::string_view text) {
    return b.size() >= text.size() && std::equal(text.begin(), text.end(), b.begin());
}
}
std::optional<FastfileHeader> inspect_iw3_fastfile(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < 12 || !magic(bytes, "IWffu100") || le32(bytes,8) != 5) return std::nullopt;
    return FastfileHeader{5};
}
std::optional<Texture> decode_iwi6_bgra(std::span<const std::uint8_t> bytes) {
    // IW3 version 6: only non-mipmapped 2D BGRA8, no cubemap/volume/streaming.
    if (bytes.size() < 28 || !magic(bytes,"IWi") || bytes[3] != 6 || bytes[4] != 1 ||
        !(bytes[5] & 2) || (bytes[5] & 28)) return std::nullopt;
    const auto w = le16(bytes,6), h = le16(bytes,8), depth = le16(bytes,10);
    if (!w || !h || w > 4096 || h > 4096 || depth != 1) return std::nullopt;
    const auto n = static_cast<std::size_t>(w) * h * 4;
    if (bytes.size() != 28 + n || le32(bytes,12) != bytes.size()) return std::nullopt;
    Texture out{w,h,Bytes(n)};
    for (std::size_t i = 0; i < n; i += 4) {
        out.rgba[i] = bytes[28+i+2];
        out.rgba[i+1] = bytes[28+i+1];
        out.rgba[i+2] = bytes[28+i];
        out.rgba[i+3] = bytes[28+i+3];
    }
    return out;
}
}
