#pragma once
#include <Geode/Geode.hpp>
#include <string>

using namespace geode::prelude;

namespace spry {
    inline constexpr ccColor3B RED        {200, 30, 30};
    inline constexpr ccColor3B BRIGHT_RED {255, 70, 70};
    inline constexpr ccColor3B PANEL_RED  {120, 15, 15};
    inline constexpr ccColor3B OFF_GRAY   {80, 40, 40};

    // ---- cached hack state (read every frame, so no JSON lookups) ----
    inline bool  g_noclip      = false;
    inline bool  g_speedOn     = false;
    inline float g_speed       = 1.f;
    inline bool  g_noParticles = false;
    inline bool  g_rainbow     = false;

    void loadState();                 // called once when the mod loads
    void setNoclip(bool v);
    void setSpeedOn(bool v);
    void setSpeed(float v);           // clamped to 0.01 .. 100
    void setNoParticles(bool v);
    void setRainbow(bool v);

    // ---- frame counter settings ----
    inline bool frameCounterOn() { return Mod::get()->getSavedValue<bool>("frame-counter", false); }
    inline void setFrameCounter(bool v) { Mod::get()->setSavedValue<bool>("frame-counter", v); }

    // 0 = ding on every click, 1..10 = ding only when you click on that frame
    inline int dingFrame() { return Mod::get()->getSavedValue<int>("ding-frame", 1); }
    inline void setDingFrame(int v) { Mod::get()->setSavedValue<int>("ding-frame", v); }

    inline std::string onoff(char const* name, bool v) {
        return std::string(name) + ": " + (v ? "ON" : "OFF");
    }
    inline std::string frameCounterText() { return onoff("Frame Counter", frameCounterOn()); }
    inline std::string dingText() {
        int d = dingFrame();
        return d == 0 ? std::string("Ding on: any click") : ("Ding on frame: " + std::to_string(d));
    }

    // ---- red button helper ----
    struct RedButton {
        CCMenuItemSpriteExtra* item;
        CCLabelBMFont* label;
        CCScale9Sprite* bg;
    };

    RedButton makeRedButton(char const* text, float width, CCObject* target, SEL_MenuHandler selector,
                            ccColor3B color = RED);
}
