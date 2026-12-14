// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace openiw {
enum class AssetKind { fastfile, iwd_archive, image, other };
struct AssetEntry {
    std::string path;
    AssetKind kind{};
    std::uintmax_t bytes{};
};
struct AssetCatalog {
    std::vector<AssetEntry> entries;
    std::vector<std::string> warnings;
    [[nodiscard]] const AssetEntry* find(std::string_view path) const noexcept;
};
[[nodiscard]] AssetCatalog scan_assets(const std::filesystem::path& root);
[[nodiscard]] std::string_view kind_name(AssetKind kind) noexcept;
}
