// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/zone.hpp"
namespace {
using namespace openiw;
void put(Bytes& b,std::size_t p,std::uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b[p+i]=static_cast<std::uint8_t>(v>>(8*i));}
void append(Bytes& b,const Bytes& a){b.insert(b.end(),a.begin(),a.end());}
}
int main(){
    using namespace openiw;
    Bytes b(84);put(b,8,148);put(b,24,4096);put(b,52,3);put(b,56,0xffffffffu);
    put(b,60,5);put(b,64,0xffffffffu);put(b,68,5);put(b,72,0xfffffffeu);put(b,76,16);put(b,80,0xffffffffu);
    Bytes set(148);put(set,0,0xffffffffu);put(set,12,0xffffffffu);
    append(b,set);append(b,Bytes{'s',0});
    // Virtual block: 24 asset bytes, two name bytes, align to 28 for technique header/pass.
    Bytes tech(28);put(tech,0,0xffffffffu);put(tech,6,1,2);
    put(tech,8,0xffffffffu);put(tech,12,0xffffffffu);tech[20]=1;put(tech,24,0xffffffffu);
    append(b,tech);append(b,Bytes(100)); // declaration at 56
    Bytes shader(16);put(shader,0,0xffffffffu);put(shader,8,0xffffffffu);put(shader,12,1,2);
    append(b,shader);append(b,Bytes{'v',0});append(b,Bytes{1,2,3,4});
    Bytes args(8);put(args,0,1,2);put(args,4,0xffffffffu);append(b,args);append(b,Bytes(16));append(b,Bytes{'t',0});
    Bytes second(148);put(second,0,0xffffffffu);put(second,12,0x40000001u+28);
    append(b,second);append(b,Bytes{'r',0});
    auto prefix=deserialize_zone_prefix(b);
    if(!prefix||prefix->next_asset!=2||prefix->next_offset!=b.size()||prefix->named[1].name!="r"||prefix->reused_graphics_refs!=1||prefix->shader_bytes!=4)return 1;
    auto bad=b;put(bad,b.size()-150+12,0x40000001u+56);
    auto stopped=deserialize_zone_prefix(bad);
    if(!stopped||stopped->next_asset!=1||stopped->stop_reason.empty())return 2;
    // Every truncated prefix must be rejected or stop safely before the complete second record.
    for(std::size_t n=0;n<b.size();++n){
        auto truncated=deserialize_zone_prefix(std::span<const std::uint8_t>(b).first(n));
        if(truncated&&(truncated->next_offset>n||truncated->stop_offset>n||truncated->next_asset>1))return 4;
    }
    // A reference to the first technique-set asset-table slot consumes no serialized data.
    auto alias=b;put(alias,72,0x40000005u);alias.resize(alias.size()-150);
    auto aliased=deserialize_zone_prefix(alias);
    if(!aliased||aliased->next_asset!=2||aliased->named[1].name!="s"||aliased->named[1].payload_size!=0||aliased->reused_graphics_refs!=1)return 5;
    // Deterministic mutations exercise malformed counts, pointers and names.
    for(std::size_t i=0;i<b.size();++i){
        auto mutated=b;mutated[i]^=0xff;
        auto result=deserialize_zone_prefix(mutated);
        auto catalog=read_zone_catalog(mutated);
        if(result&&(!catalog||result->next_asset>catalog->assets.size()||result->next_offset>mutated.size()||result->stop_offset>mutated.size()))return 6;
    }
    b.pop_back();stopped=deserialize_zone_prefix(b);
    if(!stopped||stopped->next_asset!=1||stopped->stop_reason.empty())return 3;
    return 0;
}
