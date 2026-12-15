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
struct NamedZoneAsset { std::uint32_t type{}; std::string name; std::size_t payload_size{}; };
struct ZonePrefixResult { std::vector<NamedZoneAsset> named; std::size_t next_asset{}; std::size_t next_offset{}; std::string map_entities; bool has_map_entities{}; std::string stop_reason; std::size_t stop_offset{}; std::size_t reused_graphics_refs{}, shader_bytes{}; };
// Leading supported RawFile, MapEnts and MaterialTechniqueSet records. Unsupported entries stop traversal.
std::optional<ZonePrefixResult> deserialize_zone_prefix(std::span<const std::uint8_t> bytes);
std::optional<ZonePrefixResult> deserialize_zone_file(const std::filesystem::path& file);
using ZoneBlocks = std::array<std::span<const std::uint8_t>,9>;
std::optional<std::span<const std::uint8_t>> resolve_zone_range(const ZoneRef& ref,const ZoneBlocks& blocks,std::size_t length);
std::optional<ZoneRef> decode_zone_ref(std::uint32_t raw,const std::array<std::uint32_t,9>& blocks);
std::optional<ZoneCatalog> read_zone_catalog(std::span<const std::uint8_t> prefix);
std::optional<ZoneCatalog> inspect_zone_file(const std::filesystem::path& file);
}
