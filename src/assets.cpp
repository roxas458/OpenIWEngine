// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/assets.hpp"
#include <algorithm>
#include <system_error>

namespace openiw {
namespace fs = std::filesystem;
namespace {
AssetKind classify(const fs::path& path) {
    auto ext = path.extension().string();
    for (char& c : ext) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    if (ext == ".ff") return AssetKind::fastfile;
    if (ext == ".iwd") return AssetKind::iwd_archive;
    if (ext == ".iwi") return AssetKind::image;
    return AssetKind::other;
}
}
const AssetEntry* AssetCatalog::find(std::string_view path) const noexcept {
    const auto it = std::lower_bound(entries.begin(), entries.end(), path,
        [](const AssetEntry& e, std::string_view key) { return e.path < key; });
    return it != entries.end() && it->path == path ? &*it : nullptr;
}
std::string_view kind_name(AssetKind kind) noexcept {
    switch (kind) {
    case AssetKind::fastfile: return "fastfile";
    case AssetKind::iwd_archive: return "iwd";
    case AssetKind::image: return "iwi";
    default: return "other";
    }
}
AssetCatalog scan_assets(const fs::path& root) {
    AssetCatalog catalog;
    std::error_code ec;
    if (root.empty() || !fs::is_directory(root, ec) || ec) {
        catalog.warnings.emplace_back("Invalid installation root");
        return catalog;
    }
    for (const char* name : {"main", "zone"}) {
        const auto dir = root / name;
        const auto status = fs::symlink_status(dir, ec);
        if (ec || fs::is_symlink(status) || !fs::is_directory(status)) {
            catalog.warnings.emplace_back(std::string("Unavailable directory: ") + name);
            ec.clear();
            continue;
        }
        fs::recursive_directory_iterator it(dir, fs::directory_options::none, ec), end;
        if (ec) {
            catalog.warnings.emplace_back(std::string("Cannot scan: ") + name);
            ec.clear();
            continue;
        }
        while (it != end) {
            const auto path = it->path();
            const auto status_entry = it->symlink_status(ec);
            if (ec || fs::is_symlink(status_entry)) {
                it.disable_recursion_pending();
                if (ec) catalog.warnings.emplace_back("Cannot inspect: " + path.generic_string());
                ec.clear();
            } else if (fs::is_regular_file(status_entry)) {
                const auto bytes = it->file_size(ec);
                if (!ec) catalog.entries.push_back({path.lexically_relative(root).generic_string(), classify(path), bytes});
                else catalog.warnings.emplace_back("Cannot read size: " + path.generic_string());
                ec.clear();
            }
            it.increment(ec);
            if (ec) {
                catalog.warnings.emplace_back(std::string("Incomplete scan: ") + name + ": " + ec.message());
                ec.clear();
                break;
            }
        }
    }
    std::sort(catalog.entries.begin(), catalog.entries.end(),
        [](const AssetEntry& a, const AssetEntry& b) { return a.path < b.path; });
    return catalog;
}
}
