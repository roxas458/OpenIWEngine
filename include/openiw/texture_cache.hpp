// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"

namespace openiw {
struct TextureCacheStats {std::uint64_t hits{},misses{},writes{},evictions{},rejected{};};
// Best-effort, local, disposable cache. One owner thread per instance.
// Source bytes are still read and fingerprinted before every lookup.
class TextureDiskCache {
public:
    explicit TextureDiskCache(std::filesystem::path directory,std::uintmax_t limit=64u*1024u*1024u);
    std::optional<Texture> decode(std::span<const std::uint8_t> source,std::size_t budget);
    const TextureCacheStats& stats()const{return stats_;}
private:
    std::filesystem::path directory_;
    std::uintmax_t limit_{};
    TextureCacheStats stats_;
    bool trim(std::uintmax_t incoming);
};
}
