// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <SDL3/SDL_audio.h>
#include <filesystem>
#include <array>
class PreviewAudio {
    SDL_AudioStream* stream_{};
    float volume_{1.f};
public:
    PreviewAudio()=default;
    ~PreviewAudio(){stop();}
    PreviewAudio(const PreviewAudio&)=delete;
    PreviewAudio& operator=(const PreviewAudio&)=delete;
    bool play(const std::filesystem::path&);
    void pause(bool);
    // Preview-only distance gain from a fixed scene-center sound source.
    void listener(std::array<float,3> position);
    void volume(float gain);
    void stop();
};
