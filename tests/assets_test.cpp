// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/assets.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
int main() {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / ("openiw-assets-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{root};
    fs::create_directories(root / "main");
    fs::create_directories(root / "zone" / "english");
    std::ofstream(root / "main" / "example.IWD") << "abc";
    std::ofstream(root / "zone" / "english" / "example.ff") << "data";
    std::ofstream(root / "main" / "sample.iwi") << "image";
    std::ofstream(root / "outside.ff") << "excluded";
    std::error_code ec;
    fs::create_symlink(root / "outside.ff", root / "main" / "link.ff", ec);
    const auto catalog = openiw::scan_assets(root);
    if (!catalog.warnings.empty() || catalog.entries.size() != 3) return 2;
    const auto* archive = catalog.find("main/example.IWD");
    const auto* zone = catalog.find("zone/english/example.ff");
    const auto* image = catalog.find("main/sample.iwi");
    if (!archive || archive->kind != openiw::AssetKind::iwd_archive || archive->bytes != 3) return 3;
    if (!zone || zone->kind != openiw::AssetKind::fastfile || zone->bytes != 4) return 4;
    if (!image || image->kind != openiw::AssetKind::image) return 5;
    if (catalog.find("outside.ff") || catalog.find("main/link.ff")) return 6;
    if (openiw::scan_assets(root / "missing").warnings.empty()) return 7;
    std::cout << "Asset catalog checks passed\n";
    return 0;
}
