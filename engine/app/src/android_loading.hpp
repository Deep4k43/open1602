// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <future>

namespace o1602::app {

// Only the SDL thread may pump events or draw. Do not process game commands while
// the old world is being replaced. Skip the loading screen for short operations.
class AndroidLoading {
    SDL_Renderer* renderer;
    Uint64 next = SDL_GetTicks() + 200;

public:
    explicit AndroidLoading(SDL_Renderer* r) : renderer(r) {}

    void frame() {
        SDL_PumpEvents();
        const Uint64 now = SDL_GetTicks();
        if (now < next || SDL_GetRenderTarget(renderer))
            return;
        next = now + 80;
        int width = 0, height = 0;
        if (!SDL_GetRenderOutputSize(renderer, &width, &height) || height <= 0 || width <= 0)
            return;
        float sx = 1, sy = 1;
        SDL_GetRenderScale(renderer, &sx, &sy);
        const float scale = static_cast<float>(std::max(1, height / 270));
        SDL_SetRenderScale(renderer, scale, scale);
        SDL_SetRenderDrawColor(renderer, 16, 43, 53, 255);
        SDL_RenderClear(renderer);
        const float x = static_cast<float>(width) / scale / 2 - 60;
        const float y = static_cast<float>(height) / scale / 2;
        SDL_SetRenderDrawColor(renderer, 255, 212, 145, 255);
        SDL_RenderDebugText(renderer, x, y - 12, "Loading map...");
        SDL_FRect bar{x, y + 6, 112, 2};
        SDL_SetRenderDrawColor(renderer, 48, 81, 89, 255);
        SDL_RenderFillRect(renderer, &bar);
        bar.x += static_cast<float>((now / 80) % 13) * 8;
        bar.w = 16;
        SDL_SetRenderDrawColor(renderer, 188, 229, 223, 255);
        SDL_RenderFillRect(renderer, &bar);
        SDL_SetRenderScale(renderer, sx, sy);
        SDL_RenderPresent(renderer);
    }

    template <class Work>
    auto run(Work work) {
        auto result = std::async(std::launch::async | std::launch::deferred, work);
        while (result.wait_for(std::chrono::milliseconds(16)) == std::future_status::timeout)
            frame();
        return result.get();
    }
};

}  // namespace o1602::app
