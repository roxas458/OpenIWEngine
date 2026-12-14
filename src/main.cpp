// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/install_layout.hpp"
#include "openiw/assets.hpp"
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    const bool list = argc == 3 && std::string_view(argv[2]) == "--list";
    if (argc != 2 && !list) {
        std::cerr << "Usage: openiw-inspect <installation-directory> [--list]\n";
        return 2;
    }
    const auto layout = openiw::inspect_installation(argv[1]);
    std::cout << std::boolalpha
              << "root directory: " << layout.root_exists << '\n'
              << "main directory: " << layout.main_directory << '\n'
              << "zone directory: " << layout.zone_directory << '\n'
              << "expected layout: " << layout.has_expected_directories() << '\n';
    const auto catalog = openiw::scan_assets(argv[1]);
    std::cout << "indexed files: " << catalog.entries.size() << '\n';
    for (const auto& warning : catalog.warnings) std::cerr << warning << '\n';
    if (list) for (const auto& entry : catalog.entries)
        std::cout << openiw::kind_name(entry.kind) << '\t' << entry.bytes << '\t' << entry.path << '\n';
    return layout.has_expected_directories() && catalog.warnings.empty() ? 0 : 1;
}
