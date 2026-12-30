// SPDX-License-Identifier: GPL-3.0-or-later
#include <SDL3/SDL.h>
#include <jni.h>

#include "map_viewer.hpp"

#include "o1602/assets/game_data.hpp"
#include "o1602/sim/construction.hpp"

namespace {
char toolbar_source;

void hint(const char* text) {
    SDL_ShowAndroidToast(text, 0, -1, 0, 0);
}
}  // namespace

// Android runs its views on a different thread. Only enqueue commands here.
extern "C" JNIEXPORT void JNICALL Java_org_open1602_MainActivity_gameAction(JNIEnv*, jclass, jint action) {
    SDL_Event event{};
    event.type = SDL_EVENT_USER;
    event.user.data1 = &toolbar_source;
    event.user.code = action;
    SDL_PushEvent(&event);
}

namespace o1602::app {

int MapViewer::android_toolbar() const {
    if (!m_hud || in_menu() || m_editor || m_hud->modal() || m_hud->typing() || m_hud->picking() ||
        m_hud->quick_build_open() || m_video->full_screen() || m_local_player == sim::kNoPlayer) {
        return 0;
    }
    return m_tool.places() ? 2 : 1;
}

bool MapViewer::android_action(const SDL_Event& event) {
    if (event.type != SDL_EVENT_USER || event.user.data1 != &toolbar_source)
        return false;
    const int mode = android_toolbar();
    if (!mode)
        return true;
    const int action = event.user.code;
    if (action >= 0 && action <= 3) {
        if (action != 0) {
            const auto id = action == 1   ? assets::id::kHouse
                            : action == 2 ? assets::id::kRoadDirt
                                          : assets::id::kMarket;
            const auto* player = m_state->world.player(m_local_player);
            const auto* building = m_buildings.by_id(id);
            if (!player || !building || !sim::building_available(*player, *building) ||
                !m_hud->show_in_build_menu(id)) {
                hint("This building is not unlocked in this game.");
                return true;
            }
        }
        if (const auto pick = m_hud->set_mode(Hud::kModeBuild))
            apply_hud(*pick);
        m_touch_aim = false;
        if (action != 0)
            hint("Tap a tile to preview, then tap Place.");
        return true;
    }
    if (mode != 2 || m_hud->build_popup_open())
        return true;
    if (action == 5) {
        m_tool.rotate(1);
    } else if (action == 4) {
        const auto x = static_cast<int>(m_input->mouse_x());
        const auto y = static_cast<int>(m_input->mouse_y());
        if (!m_touch_aim || m_hud->covers(x, y) || !m_input->spot_at_mouse()) {
            hint("Tap explored land inside your settlement. Start with a coastal warehouse.");
            return true;
        }
        // Reuse the normal command path, including resource costs, territory,
        // blueprints, road anchors, multiplayer and the founding ship.
        SDL_Event click{};
        click.button.x = static_cast<float>(m_input->mouse_x());
        click.button.y = static_cast<float>(m_input->mouse_y());
        click.button.button = SDL_BUTTON_LEFT;
        click.button.clicks = 1;
        click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        click.button.down = true;
        m_input->handle_event(click);
        click.type = SDL_EVENT_MOUSE_BUTTON_UP;
        click.button.down = false;
        m_input->handle_event(click);
        if (m_tool.anchored())
            hint("Tap the road endpoint, then Place.");
        else if (m_touch_refused && !m_tool_status.empty())
            hint(m_tool_status.c_str());
        m_touch_aim = false;
    }
    return true;
}

}  // namespace o1602::app
