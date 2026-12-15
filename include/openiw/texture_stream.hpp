// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
namespace openiw {
struct StreamedTexture {std::string name;Texture texture;};
struct TexturePriority {std::string name;std::uint64_t weight{};};
// Stable ordering by static mesh coverage, not camera visibility.
std::vector<std::string> prioritized_textures(const std::vector<TexturePriority>& requests);
// One worker, one pending decoded image. GPU work belongs to the consumer.
class TextureStream {
public:
    using Loader=std::function<std::optional<Texture>(const std::string&,std::size_t)>;
    TextureStream(std::vector<std::string> names,std::size_t budget,Loader loader,bool progressive=false);
    ~TextureStream();
    TextureStream(const TextureStream&)=delete;
    TextureStream& operator=(const TextureStream&)=delete;
    std::optional<StreamedTexture> take(bool wait=false);
    void pause(bool paused);
    void stop();
private:
    void run(std::vector<std::string> names,std::size_t budget,Loader loader,bool progressive);
    std::mutex mutex_;
    std::condition_variable changed_;
    std::optional<StreamedTexture> ready_;
    bool paused_=false,stopped_=false,done_=false;
    std::thread worker_;
};
}
