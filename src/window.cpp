// SPDX-License-Identifier: GPL-3.0-only
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    const bool vulkan = argc == 2 && std::string_view(argv[1]) == "--vulkan";
    if (argc != 1 && !smoke && !vulkan) return 2;
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << SDL_GetError() << '\n'; return 1;
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (smoke) flags |= SDL_WINDOW_HIDDEN;
    if (vulkan) flags |= SDL_WINDOW_VULKAN;
    SDL_Window* window = SDL_CreateWindow("OpenIWEngine 0.3.0", 960, 540, flags);
    if (!window) { std::cerr << SDL_GetError() << '\n'; SDL_Quit(); return 1; }
    int result = 0;
    if (vulkan) {
        Uint32 count = 0;
        if (!SDL_Vulkan_GetInstanceExtensions(&count) || !count) {
            std::cerr << SDL_GetError() << '\n'; result = 1;
        } else {
            std::cout << "Vulkan window ready; required extensions: " << count << '\n';
        }
    } else {
        SDL_Renderer* renderer = SDL_CreateRenderer(window, smoke ? "software" : nullptr);
        if (!renderer) { std::cerr << SDL_GetError() << '\n'; result = 1; }
        else {
            bool running = true;
            while (running) {
                SDL_Event event;
                while (SDL_PollEvent(&event)) if (event.type == SDL_EVENT_QUIT) running = false;
                if (!SDL_SetRenderDrawColor(renderer, 19, 28, 40, 255) ||
                    !SDL_RenderClear(renderer) || !SDL_RenderPresent(renderer)) {
                    std::cerr << SDL_GetError() << '\n'; result = 1; break;
                }
                if (smoke) break;
                SDL_Delay(16);
            }
            SDL_DestroyRenderer(renderer);
        }
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
