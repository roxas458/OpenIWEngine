// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/install_layout.hpp"
#include <system_error>

namespace openiw {
namespace {
bool directory_exists(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::is_directory(path, ec) && !ec;
}
}
InstallLayout inspect_installation(const std::filesystem::path& root) {
    if (root.empty() || !directory_exists(root)) return {};
    return {true, directory_exists(root / "main"), directory_exists(root / "zone")};
}
}
