#pragma once
#include "Common.hpp"
#include <functional>

namespace spry::cosmetics {
    constexpr int COUNT = 7;       // Icon, Ship, UFO, Ball, Wave, Robot, Swing

    inline char const* name(int c) {
        static char const* n[COUNT] = {"Icon", "Ship", "UFO", "Ball", "Wave", "Robot", "Swing"};
        return n[c];
    }
    inline float targetSize(int c) {
        static float s[COUNT] = {30.f, 42.f, 36.f, 30.f, 26.f, 36.f, 34.f};
        return s[c];
    }

    CCTexture2D* texture(int cat);        // nullptr = no custom PNG for this category
    void clear(int cat);
    int categoryOf(PlayerObject* p);      // which of the 7 the player currently is, -1 = not supported

    // Opens the phone's file picker. done(message, success) is called when it finishes.
    void pickPng(int cat, std::function<void(std::string, bool)> done);
}
