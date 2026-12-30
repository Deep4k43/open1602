// SPDX-License-Identifier: GPL-3.0-or-later
#include "../../engine/app/src/touch_input.hpp"
#include "../test_framework.hpp"

namespace {
struct Gesture {
    o1602::app::TouchInput touch;
    std::vector<SDL_Event> events;
    bool panel = false;
    bool* aim = nullptr;
    float dx = 0, dy = 0;
    int rows = 0, zoom = 0;
    void finger(SDL_EventType type, int x, int y, Uint64 ms = 1, SDL_FingerID id = 0) {
        SDL_TouchFingerEvent f{};
        f.type = type;
        f.timestamp = ms * 1000000;
        f.fingerID = id;
        f.x = static_cast<float>(x) / 1024;
        f.y = static_cast<float>(y) / 512;
        touch.handle(
            f, 1024, 512, [&](SDL_Event e) { events.push_back(e); }, [&](float, float) { return panel; },
            [&](float xrel, float yrel) {
                dx += xrel;
                dy += yrel;
            },
            [&](float, float, int steps, bool ui) { (ui ? rows : zoom) += steps; }, aim);
    }
};
}  // namespace

TEST_CASE("touch: jitter gives a single tap at the original position, hold gives a right click") {
    Gesture g;
    g.finger(SDL_EVENT_FINGER_DOWN, 500, 100);
    g.finger(SDL_EVENT_FINGER_MOTION, 503, 101);
    CHECK(g.events.empty());
    g.finger(SDL_EVENT_FINGER_UP, 502, 100, 100);
    REQUIRE(g.events.size() == 3);
    CHECK(g.events[0].type == SDL_EVENT_MOUSE_MOTION);
    CHECK(g.events[1].button.x == 500);
    CHECK(g.events[1].button.button == SDL_BUTTON_LEFT);
    CHECK(g.events[2].type == SDL_EVENT_MOUSE_BUTTON_UP);
    g.finger(SDL_EVENT_FINGER_DOWN, 40, 50, 200);
    g.finger(SDL_EVENT_FINGER_UP, 40, 50, 800);
    REQUIRE(g.events.size() == 6);
    CHECK(g.events[4].button.button == SDL_BUTTON_RIGHT);
}

TEST_CASE("touch: map swipes pan and menu swipes scroll without clicking") {
    Gesture g;
    g.finger(SDL_EVENT_FINGER_DOWN, 100, 100);
    g.finger(SDL_EVENT_FINGER_MOTION, 130, 150);
    g.finger(SDL_EVENT_FINGER_UP, 180, 160);
    CHECK(g.dx == -80);
    CHECK(g.dy == -60);
    g.panel = true;
    g.finger(SDL_EVENT_FINGER_DOWN, 250, 300);
    g.finger(SDL_EVENT_FINGER_UP, 250, 210);
    CHECK(g.rows < 0);
    CHECK(g.dy == -60);
    CHECK(g.zoom == 0);
    CHECK(g.events.empty());
}

TEST_CASE("touch: pinch consumes both fingers without orders or leftover scroll") {
    Gesture g;
    g.finger(SDL_EVENT_FINGER_DOWN, 100, 100);
    g.finger(SDL_EVENT_FINGER_DOWN, 200, 100, 2, 7);
    g.finger(SDL_EVENT_FINGER_MOTION, 240, 100, 3, 7);
    CHECK(g.zoom == 1);
    g.finger(SDL_EVENT_FINGER_MOTION, 212, 100, 4, 7);
    CHECK(g.zoom == 1);
    g.finger(SDL_EVENT_FINGER_MOTION, 211, 100, 5, 7);
    CHECK(g.zoom == 0);
    g.finger(SDL_EVENT_FINGER_UP, 100, 100, 6);
    g.finger(SDL_EVENT_FINGER_UP, 250, 100, 7, 7);
    CHECK(g.events.empty());
    CHECK(g.dx == 0);
}

TEST_CASE("touch: cancel drops held selection and a fresh contact can tap") {
    Gesture g;
    g.finger(SDL_EVENT_FINGER_DOWN, 10, 10);
    g.finger(SDL_EVENT_FINGER_MOTION, 40, 30, 600);
    g.finger(SDL_EVENT_FINGER_CANCELED, 40, 30, 610);
    REQUIRE(g.events.size() == 4);
    CHECK(g.events.back().type == SDL_EVENT_WINDOW_FOCUS_LOST);
    g.finger(SDL_EVENT_FINGER_DOWN, 50, 60, 700);
    g.finger(SDL_EVENT_FINGER_UP, 50, 60, 710);
    REQUIRE(g.events.size() == 7);
    CHECK(g.events.back().type == SDL_EVENT_MOUSE_BUTTON_UP);
}

TEST_CASE("touch: menu pinch never zooms the map and focus loss abandons a tap") {
    Gesture g;
    g.panel = true;
    g.finger(SDL_EVENT_FINGER_DOWN, 40, 40);
    g.finger(SDL_EVENT_FINGER_DOWN, 140, 40, 4, 1);
    g.finger(SDL_EVENT_FINGER_MOTION, 300, 40, 6, 1);
    g.finger(SDL_EVENT_FINGER_UP, 300, 40, 10, 1);
    g.finger(SDL_EVENT_FINGER_UP, 40, 40, 11);
    g.finger(SDL_EVENT_FINGER_DOWN, 70, 20, 20);
    g.touch.reset();
    g.finger(SDL_EVENT_FINGER_UP, 70, 20, 30);
    CHECK(g.events.empty());
    CHECK(g.zoom == 0);
    CHECK(g.rows == 0);
}

TEST_CASE("touch: aiming only moves the preview and panel taps still click") {
    Gesture g;
    bool aimed = false;
    g.aim = &aimed;
    g.finger(SDL_EVENT_FINGER_DOWN, 210, 220);
    g.finger(SDL_EVENT_FINGER_UP, 210, 220, 100);
    REQUIRE(g.events.size() == 1);
    CHECK(g.events[0].type == SDL_EVENT_MOUSE_MOTION);
    CHECK(aimed);
    g.finger(SDL_EVENT_FINGER_DOWN, 300, 250, 120);
    g.finger(SDL_EVENT_FINGER_UP, 300, 250, 190);
    REQUIRE(g.events.size() == 2);
    CHECK(g.events.back().motion.x == 300);
    g.panel = true;
    g.finger(SDL_EVENT_FINGER_DOWN, 940, 200, 300);
    g.finger(SDL_EVENT_FINGER_UP, 940, 200, 410);
    REQUIRE(g.events.size() == 5);
    CHECK(g.events.back().type == SDL_EVENT_MOUSE_BUTTON_UP);
}

TEST_CASE("touch: road drag retains the normal press and release while aiming") {
    Gesture g;
    bool aimed = false;
    g.aim = &aimed;
    g.finger(SDL_EVENT_FINGER_DOWN, 180, 250);
    g.finger(SDL_EVENT_FINGER_MOTION, 290, 250, 600);
    g.finger(SDL_EVENT_FINGER_UP, 350, 250, 700);
    REQUIRE(g.events.size() == 5);
    CHECK(g.events[1].type == SDL_EVENT_MOUSE_BUTTON_DOWN);
    CHECK(g.events[1].button.x == 180);
    CHECK(g.events.back().type == SDL_EVENT_MOUSE_BUTTON_UP);
    CHECK(g.events.back().button.x == 350);
    CHECK(!aimed);
}
