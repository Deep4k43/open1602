// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL_events.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace o1602::app {

// Finger positions are normalized by SDL. Keep gestures in window coordinates until
// dispatch so clicks take exactly the same coordinate conversion as a real mouse.
class TouchInput {
    struct Point {
        float x, y;
    };
    enum class Mode { Idle, Pending, Pan, Scroll, Drag, Pinch, Ignore };
    Mode mode = Mode::Idle;
    SDL_FingerID first{}, second{};
    Point origin{}, last{}, other{};
    std::uint64_t started{};
    float slop{}, span{}, scroll{};
    bool panel{};

    static float distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

public:
    void reset() { mode = Mode::Idle; }

    template <class Send, class OverUi, class Pan, class Wheel>
    void handle(const SDL_TouchFingerEvent& f, int width, int height, Send send, OverUi over_ui, Pan pan, Wheel wheel,
                bool* aim = nullptr) {
        const Point p{f.x * static_cast<float>(width), f.y * static_cast<float>(height)};
        auto motion = [&](Point pos) {
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_MOTION;
            e.motion.windowID = f.windowID;
            e.motion.timestamp = f.timestamp;
            e.motion.x = pos.x;
            e.motion.y = pos.y;
            send(e);
        };
        auto button = [&](Point pos, Uint8 which, bool down) {
            SDL_Event e{};
            e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            e.button.windowID = f.windowID;
            e.button.timestamp = f.timestamp;
            e.button.button = which;
            e.button.down = down;
            e.button.clicks = 1;
            e.button.x = pos.x;
            e.button.y = pos.y;
            send(e);
        };
        if (f.type == SDL_EVENT_FINGER_CANCELED) {
            if (mode == Mode::Drag) {
                SDL_Event cancel{};
                cancel.type = SDL_EVENT_WINDOW_FOCUS_LOST;
                send(cancel);  // discard the pending order without clicking
            }
            reset();
            return;
        }
        if (f.type == SDL_EVENT_FINGER_DOWN) {
            if (mode == Mode::Idle) {
                first = f.fingerID;
                origin = last = p;
                started = f.timestamp;
                slop = std::max(6.0F, static_cast<float>(std::min(width, height)) * 0.014F);
                panel = over_ui(p.x, p.y);
                scroll = 0;
                mode = Mode::Pending;
            } else if ((mode == Mode::Pending || mode == Mode::Pan || mode == Mode::Scroll) && f.fingerID != first) {
                second = f.fingerID;
                other = p;
                span = std::max(slop, distance(last, other));
                mode = Mode::Pinch;
            }
            return;
        }
        const bool up = f.type == SDL_EVENT_FINGER_UP;
        if (mode == Mode::Pinch) {
            if (f.fingerID != first && f.fingerID != second)
                return;
            if (up) {
                if (first == f.fingerID)
                    first = second;
                mode = Mode::Ignore;  // the remaining finger must not issue an order
                return;
            }
            (f.fingerID == first ? last : other) = p;
            const float d = std::max(slop, distance(last, other));
            if (!panel && (d > span * 1.25F || d < span * 0.8F)) {
                wheel((last.x + other.x) / 2, (last.y + other.y) / 2, d > span ? 1 : -1, false);
                span = d;
            }
            return;
        }
        if (mode == Mode::Idle || f.fingerID != first)
            return;
        const bool held = f.timestamp >= started && f.timestamp - started >= 500000000ULL;
        if (mode == Mode::Pending && distance(p, origin) > slop) {
            if (held || (panel && std::abs(p.x - origin.x) > std::abs(p.y - origin.y))) {
                mode = Mode::Drag;  // sliders, selection boxes and road placement
                motion(origin);
                button(origin, SDL_BUTTON_LEFT, true);
            } else {
                mode = panel ? Mode::Scroll : Mode::Pan;
            }
        }
        if (mode == Mode::Pending && up) {
            motion(origin);
            if (aim && !panel && !held) {
                *aim = true;
                reset();
                return;
            }
            const Uint8 key = held ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
            button(origin, key, true);
            button(origin, key, false);
        } else if (mode == Mode::Drag) {
            motion(p);
            if (up)
                button(p, SDL_BUTTON_LEFT, false);
        } else if (mode == Mode::Pan) {
            pan(last.x - p.x, last.y - p.y);
        } else if (mode == Mode::Scroll) {
            scroll += (p.y - last.y) / (3 * slop);
            const int rows = static_cast<int>(scroll);
            if (rows != 0) {
                wheel(origin.x, origin.y, rows, true);
                scroll -= static_cast<float>(rows);
            }
        }
        if (mode != Mode::Pending)
            last = p;
        if (up)
            reset();
    }
};

}  // namespace o1602::app
