// SPDX-License-Identifier: GPL-3.0-only
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_gpu.h>
#include "openiw/assets.hpp"
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <string_view>

namespace {
std::atomic_bool suspended{false};
bool lifecycle(void*, SDL_Event* e) {
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND || e->type == SDL_EVENT_DID_ENTER_BACKGROUND)
        suspended.store(true);
    if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) suspended.store(false);
    return true;
}
bool gpu_frame(SDL_GPUDevice* gpu, SDL_Window* window, SDL_FColor color) {
    auto* cmd = SDL_AcquireGPUCommandBuffer(gpu);
    if (!cmd) return false;
    SDL_GPUTexture* texture = nullptr;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &texture, nullptr, nullptr)) {
        SDL_CancelGPUCommandBuffer(cmd);
        return false;
    }
    if (texture) {
        SDL_GPUColorTargetInfo target{};
        target.texture = texture;
        target.clear_color = color;
        target.load_op = SDL_GPU_LOADOP_CLEAR;
        target.store_op = SDL_GPU_STOREOP_STORE;
        auto* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
        if (!pass) {
            SDL_SubmitGPUCommandBuffer(cmd);
            return false;
        }
        SDL_EndGPURenderPass(pass);
    }
    return SDL_SubmitGPUCommandBuffer(cmd);
}
void prepare_local_data() {
    // All writable game data is scoped to the application's private directory.
    char* path = SDL_GetPrefPath("OpenIWEngine", "OpenIWEngine");
    if (!path) { SDL_Log("Preference directory unavailable: %s", SDL_GetError()); return; }
    std::filesystem::path root = std::filesystem::path(path) / "game-data";
    SDL_free(path);
    std::error_code ec;
    std::filesystem::create_directories(root / "main", ec);
    if (ec) { SDL_Log("Cannot create main directory"); return; }
    std::filesystem::create_directories(root / "zone", ec);
    if (ec) { SDL_Log("Cannot create zone directory"); return; }
    const auto assets = openiw::scan_assets(root);
    SDL_Log("Local assets: %zu", assets.entries.size());
}
}
int main(int argc, char** argv) {
    bool smoke = false;
    const char* backend = nullptr;
#if defined(SDL_PLATFORM_ANDROID)
    backend = "vulkan";
#elif defined(SDL_PLATFORM_IOS)
    backend = "metal";
#endif
    for (int i=1;i<argc;++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--smoke") { smoke = true; backend = nullptr; }
        else if (arg == "--vulkan") backend = "vulkan";
        else if (arg == "--metal") backend = "metal";
        else return 2;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) { SDL_Log("%s",SDL_GetError()); return 1; }
    SDL_SetEventFilter(lifecycle,nullptr);
    if (!smoke) prepare_local_data();
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (smoke) flags |= SDL_WINDOW_HIDDEN;
    SDL_Window* window = SDL_CreateWindow("OpenIWEngine 0.4.0",960,540,flags);
    if (!window) { SDL_Log("%s",SDL_GetError()); SDL_Quit(); return 1; }
    SDL_GPUDevice* gpu = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (backend) {
        const bool metal = std::string_view(backend) == "metal";
        gpu = SDL_CreateGPUDevice(metal ? SDL_GPU_SHADERFORMAT_MSL : SDL_GPU_SHADERFORMAT_SPIRV, false, backend);
        if (gpu && !SDL_ClaimWindowForGPUDevice(gpu,window)) {
            SDL_DestroyGPUDevice(gpu); gpu = nullptr;
        }
        if (!gpu) SDL_Log("GPU backend unavailable: %s; trying SDL renderer",SDL_GetError());
        else SDL_Log("GPU backend: %s", SDL_GetGPUDeviceDriver(gpu));
    }
    if (!gpu) renderer = SDL_CreateRenderer(window,smoke ? "software" : nullptr);
    int status = 0;
    if (!gpu && !renderer) { SDL_Log("%s",SDL_GetError()); status = 1; }
    else {
        SDL_FColor color{0.075f,0.11f,0.16f,1.0f};
        bool running = true;
        while (running) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_TERMINATING) running = false;
                if (e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_FINGER_MOTION) {
                    color.r = std::clamp(e.tfinger.x,0.0f,1.0f);
                    color.g = std::clamp(e.tfinger.y,0.0f,1.0f);
                }
                if (e.type == SDL_EVENT_FINGER_UP) color = {0.075f,0.11f,0.16f,1.0f};
            }
            if (!running) break;
            if (suspended.load()) { SDL_Delay(50); continue; }
            const bool ok = gpu ? gpu_frame(gpu,window,color) :
                SDL_SetRenderDrawColorFloat(renderer,color.r,color.g,color.b,color.a) &&
                SDL_RenderClear(renderer) && SDL_RenderPresent(renderer);
            if (!ok) { SDL_Log("Frame failed: %s",SDL_GetError()); status = 1; break; }
            if (smoke) break;
            SDL_Delay(16);
        }
    }
    if (renderer) SDL_DestroyRenderer(renderer);
    if (gpu) { SDL_ReleaseWindowFromGPUDevice(gpu,window); SDL_DestroyGPUDevice(gpu); }
    SDL_DestroyWindow(window);
    SDL_SetEventFilter(nullptr,nullptr);
    SDL_Quit();
    return status;
}
