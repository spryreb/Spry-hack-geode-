#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include <vector>
#include <cmath>

using namespace geode::prelude;

namespace spry {
    inline constexpr ccColor3B RED        {200, 30, 30};
    inline constexpr ccColor3B BRIGHT_RED {255, 70, 70};
    inline constexpr ccColor3B PANEL_RED  {120, 15, 15};
    inline constexpr ccColor3B OFF_GRAY   {165, 22, 22};     // "off" buttons are still clearly red

    // hollow ring (used for the "ding" circles on the frame counter)
    inline void drawRing(CCDrawNode* n, float radius, float width, ccColor4F color) {
        constexpr int SEG = 28;
        CCPoint pts[SEG];
        for (int i = 0; i < SEG; ++i) {
            float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(SEG);
            pts[i] = CCPoint(std::cos(a) * radius, std::sin(a) * radius);
        }
        n->drawPolygon(pts, SEG, ccc4f(0.f, 0.f, 0.f, 0.f), width, color);
    }
    inline ccColor4F dingOrange() { return ccc4f(1.f, 0.62f, 0.12f, 1.f); }

    // ---- cached hack state (read every frame, so no JSON lookups) ----
    inline bool  g_noclip      = false;
    inline bool  g_speedOn     = false;
    inline float g_speed       = 1.f;
    inline bool  g_noParticles = false;
    inline bool  g_rainbow     = false;
    inline int   g_fabOpacity  = 100;     // opacity of the round S button, 1..100
    inline bool  g_fabReset    = false;   // set to true to snap the S button back to its default spot

    // ---- settings ----
    inline int  g_menuOpacity = 100;      // how solid the Spry menu is, 10..100
    inline bool g_keystrokes  = false;    // show the P1 / P2 key squares in levels
    inline bool g_unlockAll   = false;    // every icon / colour counts as unlocked
    void setUnlockAll(bool v);

    // Auto Safe Mode: hacks can still be switched on, but they turn off when a level is completed
    inline bool g_autoSafe    = false;
    void setAutoSafe(bool v);
    std::vector<std::string> activeHackNames();     // names of the hacks that are on right now
    bool disableAllHacks();                          // switch the level hacks off, true if any were on

    // ---- Levels tab ----
    inline bool g_lvAllPlatformer = false, g_lvAntiKick = false, g_lvNoShake = false, g_lvAutoKill = false;
    inline bool g_lvAutoLDM = false, g_lvAutoCoins = false, g_lvAutoSong = false, g_lvAutoClick = false;
    inline bool g_lvCheatDot = false, g_lvDuelClicks = false, g_lvForcePlat = false, g_lvInstant = false;
    inline bool g_lvJump = false, g_lvLayoutBtn = false, g_lvPauseComplete = false, g_lvPracticeFix = false;
    inline bool g_lvRespawnFix = false, g_lvExtrap = false;
    inline int  g_killPercent = 50;       // Auto Kill At %: the percent where you die
    inline int  g_clickCps    = 10;       // Auto Clicker: clicks per second
    inline bool g_layoutMode  = false;    // "Layout Mode" box in the pause-menu layout panel
    inline bool g_levelLDM    = false;    // "LDM" box in the layout panel

    // ---- Settings: performance + menu effects ----
    inline bool g_perfBoost = false;      // Performance Boost: higher FPS + lighter particles
    inline int  g_perfFps   = 120;        // the FPS Performance Boost asks for
    inline bool g_menuFx    = true;       // random enter / exit effects on the menus
    void setPerfBoost(bool v);
    void setPerfFps(int v);
    void setMenuFx(bool v);
    void applyPerf();                     // push the FPS / draw settings to the game

    struct LevelHack {
        char const* id;       // saved name
        char const* label;    // shown on the button
        bool* flag;           // the on / off switch
        bool cheat;           // counts as cheating for the Cheat Indicator
        int gear;             // 0 = no gear, 1 = kill percent, 2 = clicks per second
    };
    std::vector<LevelHack> const& levelHacks();
    void setLevelHack(int index, bool on);
    void setKillPercent(int v);
    void setClickCps(int v);
    void setLayoutMode(bool v);
    void setLevelLDM(bool v);
    bool isCheating();                    // is any cheat on right now?

    // Creator (level editor) hacks
    inline bool g_verifyHack   = false;   // upload without verifying
    inline bool g_noZoomLimit  = false;   // editor zoom has no limit
    inline bool g_smoothTrails = false;   // smoother trail while playtesting in the editor
    void setVerifyHack(bool v);
    void setNoZoomLimit(bool v);
    void setSmoothTrails(bool v);
    void setMenuOpacity(int v);           // clamped to 10 .. 100
    void setKeystrokes(bool v);
    CCPoint keyPos(int idx);              // saved spot of key square 0 (P1) / 1 (P2), each value 0..1
    void setKeyPos(int idx, float nx, float ny);

    // ---- text that goes up and down ----
    constexpr int BOB_GROUP = 7701;       // tag a node with this to bob it as one piece
    void bobNode(CCNode* n, int seed = 0);
    void bobAll(CCNode* root);            // every label under root goes up and down

    void loadState();                 // called once when the mod loads
    void setNoclip(bool v);
    void setSpeedOn(bool v);
    void setSpeed(float v);           // clamped to 0.01 .. 100
    void setNoParticles(bool v);
    void setRainbow(bool v);
    void setFabOpacity(int v);        // clamped to 1 .. 100

    // ---- frame counter settings ----
    inline bool frameCounterOn() { return Mod::get()->getSavedValue<bool>("frame-counter", false); }
    inline void setFrameCounter(bool v) { Mod::get()->setSavedValue<bool>("frame-counter", v); }

    // The counter has 7 rows: 1, 2, 3, 4, 5-6, 7-8, 9-12 (12 frames in the cycle).
    // dingMask: bit i set = a circle is placed on row i, and a click landing on that row dings.
    inline int dingMask() { return Mod::get()->getSavedValue<int>("ding-mask", 1); }
    inline void setDingMask(int v) { Mod::get()->setSavedValue<int>("ding-mask", v); }

    inline int frameBucket(int frame) {           // frame 1..12 -> row 0..6
        if (frame <= 4) return frame - 1;
        if (frame <= 6) return 4;
        if (frame <= 8) return 5;
        return 6;
    }
    inline char const* bucketName(int i) {
        static char const* n[7] = {"1", "2", "3", "4", "5-6", "7-8", "9-12"};
        return n[i];
    }
    inline ccColor3B bucketColor(int i) {
        static const ccColor3B c[7] = {
            {255, 70, 70}, {255, 160, 50}, {255, 235, 60}, {255, 255, 255},
            {110, 240, 90}, {90, 200, 255}, {160, 130, 255}
        };
        return c[i];
    }

    inline std::string onoff(char const* name, bool v) {
        return std::string(name) + ": " + (v ? "ON" : "OFF");
    }
    inline std::string frameCounterText() { return onoff("Frame Counter", frameCounterOn()); }

    // ---- red button helper ----
    struct RedButton {
        CCMenuItemSpriteExtra* item;
        CCLabelBMFont* label;
        CCScale9Sprite* bg;
    };

    RedButton makeRedButton(char const* text, float width, CCObject* target, SEL_MenuHandler selector,
                            ccColor3B color = RED);
}
