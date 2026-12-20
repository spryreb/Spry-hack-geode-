#pragma once
#include "Common.hpp"
#include <functional>
#include <algorithm>

namespace spry::cosmetics {
    constexpr int COUNT = 8;       // Icon, Ship, UFO, Ball, Wave, Robot, Swing, Spider

    inline char const* name(int c) {
        static char const* n[COUNT] = {"Icon", "Ship", "UFO", "Ball", "Wave", "Robot", "Swing", "Spider"};
        return n[c];
    }
    inline float targetSize(int c) {
        static float s[COUNT] = {30.f, 42.f, 36.f, 30.f, 26.f, 36.f, 34.f, 36.f};
        return s[c];
    }

    // How the PNG is drawn: scale, crop (fraction of the image cut off each side) and layer.
    struct Look {
        float scale = 1.f;                         // 0.2 .. 2.0   (1 = fits the icon box)
        float cropL = 0.f, cropR = 0.f, cropT = 0.f, cropB = 0.f;   // each 0 .. 0.9
        int layer = 0;                             // 0 = Default (on top), 1..4 = L1..L4 (further back)
    };
    Look look(int cat);
    void setLook(int cat, Look const& l);
    void resetLook(int cat);

    inline char const* layerName(int l) {
        static char const* n[5] = {"Default", "L1", "L2", "L3", "L4"};
        return n[std::clamp(l, 0, 4)];
    }
    // Hitbox guide shown in the editor: red box = hazard hitbox, small blue box = the part you land on.
    inline float hitSize(int c) {
        static float s[COUNT] = {30.f, 30.f, 30.f, 30.f, 16.f, 30.f, 30.f, 30.f};
        return s[c];
    }
    inline float innerSize(int c) { return hitSize(c) * 0.3f; }
    // modes where the game flips the icon upside down with gravity (instead of just rotating it)
    inline bool flipsUpsideDown(int c) { return c == 1 || c == 2 || c == 5 || c == 6 || c == 7; }

    // the part of the PNG that is kept after cropping (in texture points, origin top-left)
    inline CCRect cropRect(CCSize full, Look const& l) {
        float x = full.width * l.cropL, y = full.height * l.cropT;
        float w = full.width * (1.f - l.cropL - l.cropR);
        float h = full.height * (1.f - l.cropT - l.cropB);
        return CCRect(x, y, std::max(1.f, w), std::max(1.f, h));
    }

    CCTexture2D* texture(int cat);        // nullptr = no custom PNG for this category
    void clear(int cat);
    int categoryOf(PlayerObject* p);      // which of the 8 the player currently is, -1 = not supported

    // Opens the phone's file picker. done(message, success) is called when it finishes.
    void pickPng(int cat, std::function<void(std::string, bool)> done);
}
