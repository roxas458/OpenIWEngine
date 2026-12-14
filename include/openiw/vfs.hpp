// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace openiw {
using Bytes = std::vector<std::uint8_t>;
std::optional<std::string> virtual_path(std::string_view input);
class Vfs {
    struct Location { std::size_t archive; unsigned entry; };
    struct Archive { std::filesystem::path path; std::uintmax_t size; std::filesystem::file_time_type stamp; };
    std::vector<Archive> archives_;
    std::map<std::string, Location> index_;
public:
    // Read-only, file-backed; later mounts override earlier ones.
    bool mount_iwd(const std::filesystem::path& file, std::string& error);
    [[nodiscard]] std::optional<Bytes> read(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> names() const;
};
}
