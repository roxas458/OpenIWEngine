// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/texture_cache.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <system_error>
#include <utility>
namespace openiw {
namespace fs=std::filesystem;
namespace {
constexpr std::size_t header_size=48;
constexpr std::size_t max_image=4u*1024u*1024u;
constexpr std::size_t max_source=64u*1024u*1024u;
constexpr std::size_t max_entries=256;
std::uint64_t hash(std::span<const std::uint8_t> bytes,std::uint64_t seed){
    for(auto byte:bytes){seed^=byte;seed*=1099511628211ull;}
    return seed;
}
struct Key {std::uint64_t a,b;std::uint32_t length,budget;};
Key key_for(std::span<const std::uint8_t> bytes,std::size_t budget){
    return {hash(bytes,14695981039346656037ull),hash(bytes,7809847782465536322ull),
            static_cast<std::uint32_t>(bytes.size()),static_cast<std::uint32_t>(budget)};
}
std::string filename(Key key){
    std::ostringstream s;s<<"v1-"<<std::hex<<std::setfill('0')<<std::setw(16)<<key.a
       <<std::setw(16)<<key.b<<std::setw(8)<<key.length<<std::setw(8)<<key.budget<<".otc";
    return s.str();
}
bool cache_name(const std::string& s){
    return s.size()==55&&s.starts_with("v1-")&&s.ends_with(".otc")&&
        std::all_of(s.begin()+3,s.end()-4,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
void put(Bytes& b,std::size_t pos,std::uint64_t value,unsigned n){
    for(unsigned i=0;i<n;++i)b[pos+i]=static_cast<std::uint8_t>(value>>(i*8));
}
std::uint64_t get(std::span<const std::uint8_t> b,std::size_t pos,unsigned n){
    std::uint64_t value=0;for(unsigned i=0;i<n;++i)value|=std::uint64_t(b[pos+i])<<(i*8);return value;
}
Bytes header(Key key,const Texture& t){
    Bytes b(header_size);
    b[0]='O';b[1]='T';b[2]='C';b[3]=1;
    put(b,4,key.a,8);put(b,12,key.b,8);put(b,20,key.length,4);put(b,24,key.budget,4);
    put(b,28,t.width,2);put(b,30,t.height,2);put(b,32,t.rgba.size(),4);
    put(b,36,hash(t.rgba,14695981039346656037ull),8);
    return b;
}
bool regular(const fs::path& path){
    std::error_code ec;return fs::is_regular_file(fs::symlink_status(path,ec))&&!ec;
}
std::optional<Texture> read_entry(const fs::path& path,Key key){
    if(!regular(path))return std::nullopt;
    std::error_code ec;const auto size=fs::file_size(path,ec);
    if(ec||size<header_size||size>header_size+std::min<std::size_t>(key.budget,max_image))return std::nullopt;
    std::ifstream in(path,std::ios::binary);Bytes b(header_size);
    if(!in.read(reinterpret_cast<char*>(b.data()),b.size())||b[0]!='O'||b[1]!='T'||b[2]!='C'||b[3]!=1||
       get(b,4,8)!=key.a||get(b,12,8)!=key.b||get(b,20,4)!=key.length||get(b,24,4)!=key.budget)return std::nullopt;
    auto w=get(b,28,2),h=get(b,30,2),n=get(b,32,4);
    if(!w||!h||w>4096||h>4096||n!=w*h*4||n>key.budget||size!=header_size+n)return std::nullopt;
    Texture t{static_cast<std::uint16_t>(w),static_cast<std::uint16_t>(h),Bytes(static_cast<std::size_t>(n))};
    if(!in.read(reinterpret_cast<char*>(t.rgba.data()),t.rgba.size())||
       in.peek()!=std::char_traits<char>::eof()||hash(t.rgba,14695981039346656037ull)!=get(b,36,8))return std::nullopt;
    return t;
}
}
TextureDiskCache::TextureDiskCache(fs::path directory,std::uintmax_t limit):
    directory_(std::move(directory)),limit_(std::min<std::uintmax_t>(limit,128u*1024u*1024u)){
    if(directory_.empty()||limit_<header_size+4){directory_.clear();return;}
    std::error_code ec;fs::create_directories(directory_,ec);
    if(ec||!fs::is_directory(fs::symlink_status(directory_,ec))||ec)directory_.clear();
}
bool TextureDiskCache::trim(std::uintmax_t incoming){
    if(directory_.empty()||incoming>limit_)return false;
    struct Entry {fs::path path;std::uintmax_t bytes;fs::file_time_type stamp;};
    std::vector<Entry> entries;
    std::uintmax_t used=0;std::error_code ec;
    for(fs::directory_iterator it(directory_,ec),end;!ec&&it!=end;it.increment(ec)){
        const auto path=it->path();
        if(!cache_name(path.filename().string())||!regular(path))continue;
        auto size=fs::file_size(path,ec);if(ec)return false;
        auto stamp=fs::last_write_time(path,ec);if(ec)return false;
        if(entries.size()>=4096||size>std::numeric_limits<std::uintmax_t>::max()-used)return false;
        used+=size;entries.push_back({path,size,stamp});
    }
    if(ec)return false;
    std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){
        return a.stamp!=b.stamp?a.stamp<b.stamp:a.path<b.path;
    });
    auto count=entries.size();
    for(const auto& item:entries){
        if(used<=limit_-incoming&&count<max_entries)break;
        if(!fs::remove(item.path,ec)||ec)return false;
        used-=item.bytes;--count;++stats_.evictions;
    }
    return used<=limit_-incoming&&count<max_entries;
}
std::optional<Texture> TextureDiskCache::decode(std::span<const std::uint8_t> source,std::size_t budget){
    // Larger requests bypass the disk cache, keeping the old decoder semantics.
    if(directory_.empty()||budget<4||budget>max_image||source.size()>max_source)
        return decode_iwi6_with_options(source,{budget,0,true,false});
    const auto key=key_for(source,budget);
    const auto path=directory_/filename(key);
    std::error_code ec;
    if(auto hit=read_entry(path,key)){
        ++stats_.hits;fs::last_write_time(path,fs::file_time_type::clock::now(),ec);return hit;
    }
    ++stats_.misses;
    if(regular(path)){++stats_.rejected;fs::remove(path,ec);}
    auto decoded=decode_iwi6_with_options(source,{budget,0,true,false});
    if(!decoded)return std::nullopt;
    if(!trim(header_size+decoded->rgba.size()))return decoded;
    // A unique directory avoids sharing partial files between concurrent instances.
    fs::path temp;
    const auto tick=std::chrono::steady_clock::now().time_since_epoch().count();
    for(unsigned i=0;i<16;++i){
        auto candidate=directory_/("pending-"+std::to_string(tick)+"-"+std::to_string(i));
        ec.clear();if(fs::create_directory(candidate,ec)){temp=std::move(candidate);break;}
    }
    if(temp.empty())return decoded;
    auto partial=temp/"entry";
    auto b=header(key,*decoded);
    std::ofstream out(partial,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(b.data()),b.size());
    out.write(reinterpret_cast<const char*>(decoded->rgba.data()),decoded->rgba.size());
    out.close();
    if(out){
        ec.clear();fs::rename(partial,path,ec);if(!ec)++stats_.writes;
    }
    fs::remove(partial,ec);fs::remove(temp,ec);
    return decoded;
}
}
