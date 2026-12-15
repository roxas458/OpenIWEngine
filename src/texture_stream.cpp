// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/texture_stream.hpp"
#include <algorithm>
#include <set>
#include <utility>
namespace openiw {
TextureStream::TextureStream(std::vector<std::string> names,std::size_t budget,Loader loader){
    worker_=std::thread([this,names=std::move(names),budget,loader=std::move(loader)]() mutable {
        run(std::move(names),budget,std::move(loader));
    });
}
TextureStream::~TextureStream(){stop();if(worker_.joinable())worker_.join();}
void TextureStream::stop(){
    {std::lock_guard lock(mutex_);stopped_=true;ready_.reset();}
    changed_.notify_all();
}
void TextureStream::pause(bool paused){
    {std::lock_guard lock(mutex_);paused_=paused;}
    changed_.notify_all();
}
std::optional<StreamedTexture> TextureStream::take(bool wait){
    std::unique_lock lock(mutex_);
    if(wait)changed_.wait(lock,[this]{return stopped_||done_||ready_.has_value();});
    if(stopped_||!ready_)return std::nullopt;
    auto item=std::move(ready_);ready_.reset();
    lock.unlock();changed_.notify_all();return item;
}
void TextureStream::run(std::vector<std::string> names,std::size_t budget,Loader loader){
    try{
        std::set<std::string> seen;
        budget=std::min<std::size_t>(budget,64u*1024u*1024u);
        for(auto& name:names){
            if(seen.size()>=128||budget<4)break;
            if(name.empty()||name.size()>4096||!seen.insert(name).second)continue;
            {
                std::unique_lock lock(mutex_);
                changed_.wait(lock,[this]{return stopped_||(!paused_&&!ready_);});
                if(stopped_)break;
            }
            const auto limit=std::min<std::size_t>(budget,4u*1024u*1024u);
            auto decoded=loader(name,limit);
            if(!decoded||!decoded->width||!decoded->height||
               decoded->rgba.size()!=std::size_t(decoded->width)*decoded->height*4||decoded->rgba.size()>limit)continue;
            budget-=decoded->rgba.size();
            {
                std::lock_guard lock(mutex_);
                if(stopped_)break;
                ready_=StreamedTexture{std::move(name),std::move(*decoded)};
            }
            changed_.notify_all();
        }
    }catch(...){/* Stop optional streaming on loader failure. */}
    {std::lock_guard lock(mutex_);done_=true;}
    changed_.notify_all();
}
}
