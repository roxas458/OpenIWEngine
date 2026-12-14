// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/vfs.hpp"
#include <miniz.h>
#include <fstream>
#include <limits>
#include <utility>

namespace openiw {
namespace {
constexpr std::size_t archive_limit = 512u * 1024u * 1024u;
constexpr std::size_t total_limit = 1024u * 1024u * 1024u;
constexpr std::size_t asset_limit = 64u * 1024u * 1024u;
struct Zip {
    mz_zip_archive zip{};
    bool opened{};
    explicit Zip(const Bytes& data) {
        opened = mz_zip_reader_init_mem(&zip, data.data(), data.size(), 0) != 0;
    }
    ~Zip() { if (opened) mz_zip_reader_end(&zip); }
    Zip(const Zip&) = delete;
};
}
std::optional<std::string> virtual_path(std::string_view input) {
    if (input.empty() || input.size() > 4096) return std::nullopt;
    std::string result, part;
    auto append = [&]() {
        if (part.empty() || part == "." || part == "..") return false;
        if (!result.empty()) result += '/';
        result += part;
        part.clear();
        return true;
    };
    for (char c : input) {
        if (c == '/' || c == '\\') {
            if (!append()) return std::nullopt;
        } else {
            if (static_cast<unsigned char>(c) < 32 || c == ':') return std::nullopt;
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            part += c;
        }
    }
    if (!append()) return std::nullopt;
    return result;
}
bool Vfs::mount_iwd(const std::filesystem::path& file, std::string& error) {
    error.clear();
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) { error = "Cannot open archive"; return false; }
    const auto end = in.tellg();
    if (end <= 0 || static_cast<std::uint64_t>(end) > archive_limit ||
        static_cast<std::uint64_t>(end) > total_limit - mounted_bytes_) {
        error = "Archive exceeds configured memory limits or is empty"; return false;
    }
    Bytes data(static_cast<std::size_t>(end));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()))) {
        error = "Cannot read archive"; return false;
    }
    Zip zip(data);
    if (!zip.opened) { error = "Invalid ZIP/IWD archive"; return false; }
    const auto count = mz_zip_reader_get_num_files(&zip.zip);
    if (count > 100000u || index_.size() + count > 250000u) { error = "Too many entries"; return false; }
    std::map<std::string, Location> pending;
    for (unsigned i = 0; i < count; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&zip.zip, i, &stat)) { error = "Invalid archive entry"; return false; }
        if (stat.m_is_directory) continue;
        const auto size = mz_zip_reader_get_filename(&zip.zip, i, nullptr, 0);
        if (size < 2 || size > 4097) { error = "Invalid archive path length"; return false; }
        std::string raw(size, '\0');
        if (mz_zip_reader_get_filename(&zip.zip, i, raw.data(), size) != size) {
            error = "Cannot read archive entry name"; return false;
        }
        raw.pop_back();
        auto key = virtual_path(raw);
        if (!key || pending.contains(*key)) { error = "Unsafe or duplicate archive path"; return false; }
        if (stat.m_is_encrypted || !stat.m_is_supported || stat.m_uncomp_size > asset_limit) {
            error = "Unsupported or oversized archive entry"; return false;
        }
        pending.emplace(std::move(*key), Location{archives_.size(), i});
    }
    const auto bytes = data.size();
    archives_.push_back(std::move(data));
    mounted_bytes_ += bytes;
    for (const auto& [key, loc] : pending) index_.insert_or_assign(key, loc);
    return true;
}
std::optional<Bytes> Vfs::read(std::string_view name) const {
    const auto key = virtual_path(name);
    if (!key) return std::nullopt;
    const auto it = index_.find(*key);
    if (it == index_.end()) return std::nullopt;
    const auto loc = it->second;
    Zip zip(archives_[loc.archive]);
    mz_zip_archive_file_stat stat{};
    if (!zip.opened || !mz_zip_reader_file_stat(&zip.zip, loc.entry, &stat) ||
        stat.m_uncomp_size > asset_limit) return std::nullopt;
    Bytes result(static_cast<std::size_t>(stat.m_uncomp_size));
    std::uint8_t empty{};
    if (!mz_zip_reader_extract_to_mem(&zip.zip, loc.entry,
        result.empty() ? &empty : result.data(), result.size(), 0)) return std::nullopt;
    return result;
}
std::vector<std::string> Vfs::names() const {
    std::vector<std::string> result;
    result.reserve(index_.size());
    for (const auto& item : index_) result.push_back(item.first);
    return result;
}
}
