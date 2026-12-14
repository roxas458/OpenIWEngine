// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <SDL3/SDL_audio.h>
#include <filesystem>
class PreviewAudio {
    SDL_AudioStream* stream_{};
public:
    PreviewAudio()=default;
    ~PreviewAudio(){stop();}
    PreviewAudio(const PreviewAudio&)=delete;
    PreviewAudio& operator=(const PreviewAudio&)=delete;
    bool play(const std::filesystem::path&);
    void pause(bool);
    void stop();
};
