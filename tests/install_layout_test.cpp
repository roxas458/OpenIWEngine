// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/install_layout.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>

int main() {
    namespace fs = std::filesystem;
    auto root = fs::temp_directory_path() / ("openiw-layout-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{root};
    const auto empty = openiw::inspect_installation(root);
    if (!empty.root_exists || empty.has_expected_directories()) return 2;
    fs::create_directory(root / "main");
    if (openiw::inspect_installation(root).has_expected_directories()) return 3;
    fs::create_directory(root / "zone");
    if (!openiw::inspect_installation(root).has_expected_directories()) return 4;
    if (openiw::inspect_installation(root / "missing").root_exists) return 5;
    std::cout << "Layout checks passed\n";
    return 0;
}
