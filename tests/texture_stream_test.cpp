// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/texture_stream.hpp"
#include <atomic>
int main(){
    using namespace openiw;
    std::atomic_uint calls{0};
    {
        TextureStream stream({"one","one","bad","two","three"},8,[&](const std::string& name,std::size_t budget)->std::optional<Texture>{
            ++calls;
            if(name=="bad")return Texture{2,2,Bytes(1)};
            if(budget<4)return std::nullopt;
            return Texture{1,1,{1,2,3,255}};
        });
        auto first=stream.take(true),second=stream.take(true);
        if(!first||!second||first->name!="one"||second->name!="two"||stream.take(true)||calls.load()!=3)return 1;
    }
    {
        TextureStream stream({"a","b"},4,[](const std::string&,std::size_t)->std::optional<Texture>{return Texture{1,1,{0,0,0,255}};});
        stream.stop();if(stream.take(true))return 2;
    }
    {
        TextureStream stream({"oversized"},4,[](const std::string&,std::size_t)->std::optional<Texture>{return Texture{2,2,Bytes(16)};});
        if(stream.take(true))return 3;
    }
    return 0;
}
