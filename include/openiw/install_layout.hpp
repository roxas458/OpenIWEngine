// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <filesystem>

namespace openiw {
struct InstallLayout {
    bool root_exists{};
    bool main_directory{};
    bool zone_directory{};
    [[nodiscard]] bool has_expected_directories() const noexcept {
        return root_exists && main_directory && zone_directory;
    }
};
[[nodiscard]] InstallLayout inspect_installation(const std::filesystem::path& root);
}
