// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/install_layout.hpp"
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: openiw-inspect <installation-directory>\n";
        return 2;
    }
    const auto layout = openiw::inspect_installation(argv[1]);
    std::cout << std::boolalpha
              << "root directory: " << layout.root_exists << '\n'
              << "main directory: " << layout.main_directory << '\n'
              << "zone directory: " << layout.zone_directory << '\n'
              << "expected layout: " << layout.has_expected_directories() << '\n';
    return layout.has_expected_directories() ? 0 : 1;
}
