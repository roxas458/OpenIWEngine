// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/audio.hpp"
#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>
bool PreviewAudio::play(const std::filesystem::path& path){
    stop();
    std::error_code ec;auto size=std::filesystem::file_size(path,ec);
    if(ec||size>16u*1024u*1024u)return false;
    if(!SDL_InitSubSystem(SDL_INIT_AUDIO))return false;
    SDL_AudioSpec spec{};Uint8* data=nullptr;Uint32 length=0;
    auto utf8=path.u8string();
    if(!SDL_LoadWAV(reinterpret_cast<const char*>(utf8.c_str()),&spec,&data,&length))return false;
    if(length<=16u*1024u*1024u&&length){
        stream_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
        if(stream_&&(!SDL_PutAudioStreamData(stream_,data,static_cast<int>(length))||!SDL_FlushAudioStream(stream_)||!SDL_ResumeAudioStreamDevice(stream_)))stop();
    }
    SDL_free(data);if(stream_)SDL_SetAudioStreamGain(stream_,volume_);return stream_!=nullptr;
}
void PreviewAudio::pause(bool paused){
    if(stream_){if(paused)SDL_PauseAudioStreamDevice(stream_);else SDL_ResumeAudioStreamDevice(stream_);}
}
void PreviewAudio::listener(std::array<float,3> p){
    if(!stream_)return;
    float distance2=0;
    for(float x:p){if(!std::isfinite(x))return;distance2+=x*x;}
    SDL_SetAudioStreamGain(stream_,volume_/(1.f+distance2));
}
void PreviewAudio::volume(float gain){
    if(!std::isfinite(gain))return;
    volume_=std::clamp(gain,0.f,1.f);
    if(stream_)SDL_SetAudioStreamGain(stream_,volume_);
}
void PreviewAudio::stop(){if(stream_){SDL_DestroyAudioStream(stream_);stream_=nullptr;}}
