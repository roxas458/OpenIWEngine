// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/texture_stream.hpp"
#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <utility>
namespace openiw {
std::vector<std::string> prioritized_textures(const std::vector<TexturePriority>& requests){
    std::map<std::string,std::uint64_t> weights;
    for(const auto& r:requests){
        if(r.name.empty()||r.name.size()>4096)continue;
        if(!weights.contains(r.name)&&weights.size()>=4096)continue;
        auto& w=weights[r.name];
        w+=std::min(r.weight,std::numeric_limits<std::uint64_t>::max()-w);
    }
    std::vector<TexturePriority> sorted;
    for(const auto& [name,weight]:weights)sorted.push_back({name,weight});
    std::sort(sorted.begin(),sorted.end(),[](const auto& a,const auto& b){
        return a.weight!=b.weight?a.weight>b.weight:a.name<b.name;
    });
    std::vector<std::string> result;
    for(auto& r:sorted){if(result.size()==128)break;result.push_back(std::move(r.name));}
    return result;
}
TextureStream::TextureStream(std::vector<std::string> names,std::size_t budget,Loader loader,bool progressive){
    worker_=std::thread([this,names=std::move(names),budget,loader=std::move(loader),progressive]() mutable {
        run(std::move(names),budget,std::move(loader),progressive);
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
void TextureStream::run(std::vector<std::string> names,std::size_t budget,Loader loader,bool progressive){
    try{
        std::set<std::string> seen;
        std::vector<std::string> unique;
        for(auto& name:names){
            if(unique.size()>=128)break;
            if(!name.empty()&&name.size()<=4096&&seen.insert(name).second)unique.push_back(std::move(name));
        }
        budget=std::min<std::size_t>(budget,64u*1024u*1024u);
        std::map<std::string,std::size_t> delivered;
        auto pass=[&](std::size_t allowance,std::size_t image_limit){
            for(const auto& name:unique){
                if(allowance<4||budget<4)break;
                {
                    std::unique_lock lock(mutex_);
                    changed_.wait(lock,[this]{return stopped_||(!paused_&&!ready_);});
                    if(stopped_)return false;
                }
                const auto limit=std::min({budget,allowance,image_limit});
                if(delivered[name]>=limit)continue;
                auto decoded=loader(name,limit);
                if(!decoded||!decoded->width||!decoded->height||
                   decoded->rgba.size()!=std::size_t(decoded->width)*decoded->height*4||decoded->rgba.size()>limit||
                   decoded->rgba.size()<=delivered[name])continue;
                const auto size=decoded->rgba.size();
                // Charge both generations conservatively, including transient replacements.
                budget-=size;allowance-=size;delivered[name]=size;
                {
                    std::lock_guard lock(mutex_);
                    if(stopped_)return false;
                    ready_=StreamedTexture{name,std::move(*decoded)};
                }
                changed_.notify_all();
            }
            return true;
        };
        bool proceed=true;
        if(progressive)proceed=pass(budget/2,256u*1024u);
        if(proceed)pass(budget,4u*1024u*1024u);
    }catch(...){/* Stop optional streaming on loader failure. */}
    {std::lock_guard lock(mutex_);done_=true;}
    changed_.notify_all();
}
}
