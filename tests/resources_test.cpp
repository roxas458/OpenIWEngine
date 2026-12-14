// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/formats.hpp"
#include <miniz.h>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <string>
#include <utility>

namespace {
bool make_zip(const std::filesystem::path& p, const char* name, const openiw::Bytes& data) {
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip,0,0)) return false;
    void* buffer = nullptr; size_t size = 0;
    bool ok = mz_zip_writer_add_mem(&zip,name,data.data(),data.size(),MZ_BEST_COMPRESSION) &&
        mz_zip_writer_finalize_heap_archive(&zip,&buffer,&size);
    if (ok) {
        std::ofstream out(p,std::ios::binary);
        ok = bool(out.write(static_cast<const char*>(buffer),static_cast<std::streamsize>(size)));
    }
    mz_free(buffer); mz_zip_writer_end(&zip);
    return ok;
}
}
int main() {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / ("openiw-res-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup { fs::path p; ~Cleanup(){ std::error_code e; fs::remove_all(p,e); } } cleanup{root};
    openiw::Bytes iwi(32);
    iwi[0]='I'; iwi[1]='W'; iwi[2]='i'; iwi[3]=6; iwi[4]=1; iwi[5]=2;
    iwi[6]=1; iwi[8]=1; iwi[10]=1; iwi[12]=32;
    iwi[28]=10; iwi[29]=20; iwi[30]=30; iwi[31]=255;
    if (!make_zip(root/"a.iwd","images/test.iwi",iwi)) return 2;
    openiw::Vfs vfs; std::string error;
    if (!vfs.mount_iwd(root/"a.iwd",error)) return 3;
    auto data = vfs.read("IMAGES\\test.iwi");
    if (!data || *data != iwi || vfs.names().size()!=1 || vfs.read("../images/test.iwi")) return 4;
    auto tex = openiw::decode_iwi6_bgra(*data);
    if (!tex || tex->width != 1 || tex->height != 1 || tex->rgba != openiw::Bytes{30,20,10,255}) return 5;
    iwi.pop_back();
    if (openiw::decode_iwi6_bgra(iwi)) return 6;
    if (!make_zip(root/"b.iwd","images/test.iwi",openiw::Bytes{1,2,3})) return 7;
    if (!vfs.mount_iwd(root/"b.iwd",error) || vfs.read("images/test.iwi") != openiw::Bytes{1,2,3}) return 8;
    if (openiw::virtual_path("/absolute") || openiw::virtual_path("a/../b") || openiw::virtual_path("C:/x")) return 9;
    if (!make_zip(root/"unsafe.iwd","../bad",openiw::Bytes{1})) return 10;
    if (vfs.mount_iwd(root/"unsafe.iwd",error) || vfs.names().size()!=1) return 11;
    openiw::Bytes ff{'I','W','f','f','u','1','0','0',5,0,0,0};
    if (!openiw::inspect_iw3_fastfile(ff)) return 12;
    ff[8]=6;
    if (openiw::inspect_iw3_fastfile(ff)) return 13;
    std::ofstream(root/"bad.iwd") << "invalid";
    if (vfs.mount_iwd(root/"bad.iwd",error)) return 14;
    return 0;
}
