// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/texture_cache.hpp"
#include <chrono>
#include <fstream>
int main(){
    using namespace openiw;
    namespace fs=std::filesystem;
    std::error_code ec;
    auto root=fs::temp_directory_path(ec);
    if(ec)return 1;
    root/="openiw-cache-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    if(!fs::create_directory(root,ec)||ec)return 1;
    struct Cleanup {fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);}} cleanup{root};
    Bytes image(29);image[0]='I';image[1]='W';image[2]='i';image[3]=6;image[4]=4;image[5]=2;
    image[6]=image[8]=image[10]=1;image[12]=29;image[28]=17;
    {
        TextureDiskCache cache(root,104);
        auto a=cache.decode(image,4);
        if(!a||a->rgba!=Bytes{17,17,17,255}||cache.stats().writes!=1)return 2;
    }
    TextureDiskCache cache(root,104);
    auto hit=cache.decode(image,4);
    if(!hit||cache.stats().hits!=1)return 3;
    for(const auto& entry:fs::directory_iterator(root)){
        if(entry.path().extension()==".otc"){
            std::fstream f(entry.path(),std::ios::in|std::ios::out|std::ios::binary);
            f.seekp(-1,std::ios::end);f.put(0);
        }
    }
    auto repaired=cache.decode(image,4);
    if(!repaired||repaired->rgba!=hit->rgba||cache.stats().rejected!=1)return 4;
    image[28]=35;
    if(!cache.decode(image,4)||cache.stats().misses!=2)return 5;
    image[28]=42;
    if(!cache.decode(image,4)||!cache.stats().evictions)return 6;
    std::uintmax_t bytes=0;
    for(const auto& entry:fs::directory_iterator(root))if(entry.path().extension()==".otc")bytes+=entry.file_size();
    if(bytes>104||cache.decode(image,3))return 7;
    return 0;
}
