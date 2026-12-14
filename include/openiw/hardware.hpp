// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/mesh.hpp"
#include <SDL3/SDL_gpu.h>
struct HardwareMesh {
    SDL_GPUDevice* gpu{};
    SDL_GPUBuffer* vertices{};
    SDL_GPUBuffer* indices{};
    SDL_GPUGraphicsPipeline* pipeline{};
    SDL_GPUTexture* depth{};
    SDL_GPUTexture* albedo{};
    SDL_GPUTexture* ui_white{};
    SDL_GPUBuffer* ui_vertices{};
    SDL_GPUSampler* sampler{};
    Uint32 width{},height{},count{};
    bool init(SDL_GPUDevice*, SDL_Window*, const openiw::Mesh&, const openiw::Texture&);
    bool draw(SDL_Window*,float yaw,float pitch,float distance,bool touch_ui=false,float stick_x=0.f,float stick_y=0.f);
    void release();
};
