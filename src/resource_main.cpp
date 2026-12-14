// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/formats.hpp"
#include <iostream>
#include <fstream>
#include <array>
#include <vector>
#include <string_view>

int main(int argc, char** argv) {
    if (argc == 3 && std::string_view(argv[1]) == "fastfile") {
        std::ifstream in(argv[2], std::ios::binary);
        openiw::Bytes bytes(65548);
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        bytes.resize(static_cast<std::size_t>(in.gcount()));
        auto header = openiw::inspect_iw3_fastfile(bytes);
        if (!header) { std::cerr << "Unsupported FastFile header\n"; return 1; }
        std::cout << "IW3 PC FastFile version " << header->version << '\n';
        if(auto prefix=openiw::inflate_fastfile_prefix(bytes)) std::cout << "Inflated prefix bytes: " << prefix->size() << '\n';
        else std::cout << "No supported compressed prefix\n";
        return 0;
    }
    if ((argc == 3 || argc == 4) && std::string_view(argv[1]) == "iwd") {
        openiw::Vfs fs; std::string error;
        if (!fs.mount_iwd(argv[2],error)) { std::cerr << error << '\n'; return 1; }
        if (argc == 3) {
            for (const auto& name : fs.names()) std::cout << name << '\n';
            return 0;
        }
        auto bytes = fs.read(argv[3]);
        if (!bytes) { std::cerr << "Asset missing or invalid\n"; return 1; }
        std::cout << "Read " << bytes->size() << " bytes\n";
        if (auto tex = openiw::decode_iwi6(*bytes))
            std::cout << "Decoded RGBA8 " << tex->width << " x " << tex->height << '\n';
        return 0;
    }
    std::cerr << "Usage: openiw-resources fastfile <file.ff> | iwd <file.iwd> [virtual-path]\n";
    return 2;
}
