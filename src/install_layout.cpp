// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/install_layout.hpp"
#include <system_error>

namespace openiw {
namespace {
bool is_directory(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::is_directory(path, ec) && !ec;
}
}
InstallLayout inspect_installation(const std::filesystem::path& root) {
    if (root.empty() || !is_directory(root)) return {};
    return {true, is_directory(root / "main"), is_directory(root / "zone")};
}
}
