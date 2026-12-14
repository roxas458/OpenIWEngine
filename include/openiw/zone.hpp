// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
#include <array>
namespace openiw {
enum class ZoneRefKind { null_ref, inline_data, insert, block_offset };
struct ZoneRef { ZoneRefKind kind{}; unsigned block{}; std::uint32_t offset{}; };
struct ZoneAsset { std::uint32_t type{}; ZoneRef ref; };
struct ZoneCatalog {
    std::uint32_t declared_size{}, external_size{}, script_strings{};
    std::array<std::uint32_t,9> block_sizes{};
    std::vector<ZoneAsset> assets;
    std::size_t content_offset{};
};
std::optional<ZoneRef> decode_zone_ref(std::uint32_t raw,const std::array<std::uint32_t,9>& blocks);
std::optional<ZoneCatalog> read_zone_catalog(std::span<const std::uint8_t> prefix);
std::optional<ZoneCatalog> inspect_zone_file(const std::filesystem::path& file);
}
