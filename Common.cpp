#include "Common.hpp"
#include <algorithm>
#include "Bot.hpp"
#include <Geode/ui/TextInput.hpp>

namespace spry {
    RedButton makeRedButton(char const* text, float width, CCObject* target, SEL_MenuHandler selector,
                            ccColor3B color) {
        auto bg = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
        bg->setContentSize({width, 32.f});
        bg->setColor(color);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->limitLabelWidth(width - 14.f, 0.55f, 0.2f);
        label->setPosition(bg->getContentSize() / 2);
        bg->addChild(label);

        auto item = CCMenuItemSpriteExtra::create(bg, nullptr, target, selector);
        return {item, label, bg};
    }

    void loadState() {
        auto m = Mod::get();
        g_noclip      = m->getSavedValue<bool>("noclip", false);
        g_speedOn     = m->getSavedValue<bool>("speed-on", false);
        g_speed       = m->getSavedValue<float>("speed", 1.f);
        g_noParticles = m->getSavedValue<bool>("no-particles", false);
        g_rainbow     = m->getSavedValue<bool>("rainbow", false);
        g_fabOpacity  = std::clamp(m->getSavedValue<int>("fab-opacity", 100), 1, 100);
        g_menuOpacity = std::clamp(m->getSavedValue<int>("menu-opacity", 100), 10, 100);
        g_keystrokes  = m->getSavedValue<bool>("keystrokes", false);
        g_unlockAll   = m->getSavedValue<bool>("unlock-all", false);
        g_autoSafe    = m->getSavedValue<bool>("auto-safe", false);
        g_verifyHack  = m->getSavedValue<bool>("verify-hack", false);
        g_noZoomLimit = m->getSavedValue<bool>("no-zoom-limit", false);
        g_smoothTrails = m->getSavedValue<bool>("smooth-trails", false);
        for (auto const& h : levelHacks()) *h.flag = m->getSavedValue<bool>(std::string("lv-") + h.id, false);
        g_killPercent = std::clamp(m->getSavedValue<int>("kill-percent", 50), 1, 100);
        g_clickCps    = std::clamp(m->getSavedValue<int>("click-cps", 10), 1, 60);
        g_layoutMode  = m->getSavedValue<bool>("layout-mode", false);
        g_levelLDM    = m->getSavedValue<bool>("level-ldm", false);
        g_perfBoost   = m->getSavedValue<bool>("perf-boost", false);
        g_perfFps     = std::clamp(m->getSavedValue<int>("perf-fps", 120), 30, 360);
        g_menuFx      = m->getSavedValue<bool>("menu-fx", true);
    }

    void setNoclip(bool v)      { g_noclip = v;      Mod::get()->setSavedValue<bool>("noclip", v); }
    void setSpeedOn(bool v)     { g_speedOn = v;     Mod::get()->setSavedValue<bool>("speed-on", v); }
    void setNoParticles(bool v) { g_noParticles = v; Mod::get()->setSavedValue<bool>("no-particles", v); }
    void setRainbow(bool v)     { g_rainbow = v;     Mod::get()->setSavedValue<bool>("rainbow", v); }
    void setFabOpacity(int v) {
        g_fabOpacity = std::clamp(v, 1, 100);
        Mod::get()->setSavedValue<int>("fab-opacity", g_fabOpacity);
    }
    void setMenuOpacity(int v) {
        g_menuOpacity = std::clamp(v, 10, 100);
        Mod::get()->setSavedValue<int>("menu-opacity", g_menuOpacity);
    }
    void setAutoSafe(bool v)     { g_autoSafe = v;     Mod::get()->setSavedValue<bool>("auto-safe", v); }
    void setVerifyHack(bool v)   { g_verifyHack = v;   Mod::get()->setSavedValue<bool>("verify-hack", v); }
    void setNoZoomLimit(bool v)  { g_noZoomLimit = v;  Mod::get()->setSavedValue<bool>("no-zoom-limit", v); }
    void setSmoothTrails(bool v) { g_smoothTrails = v; Mod::get()->setSavedValue<bool>("smooth-trails", v); }

    std::vector<LevelHack> const& levelHacks() {
        static std::vector<LevelHack> v = {
            {"all-plat",   "All Platformer Modes",  &g_lvAllPlatformer, false, 0},
            {"anti-kick",  "Anti Level Kick",       &g_lvAntiKick,      false, 0},
            {"no-shake",   "Auto Disable Shake",    &g_lvNoShake,       false, 0},
            {"auto-kill",  "Auto Kill At %",        &g_lvAutoKill,      false, 1},
            {"auto-ldm",   "Auto Low Detail",       &g_lvAutoLDM,       false, 0},
            {"auto-coins", "Auto Pick Up Coins",    &g_lvAutoCoins,     true,  0},
            {"auto-song",  "Auto Song Download",    &g_lvAutoSong,      false, 0},
            {"auto-click", "Auto Clicker",          &g_lvAutoClick,     true,  2},
            {"cheat-dot",  "Cheat Indicator",       &g_lvCheatDot,      false, 0},
            {"duel-click", "Duel Clicks",           &g_lvDuelClicks,    false, 0},
            {"extrap",     "Frame Extrapolation",   &g_lvExtrap,        false, 0},
            {"force-plat", "Force Platformer",      &g_lvForcePlat,     false, 0},
            {"instant",    "Instant Complete",      &g_lvInstant,       true,  0},
            {"jump",       "Jump Hack",             &g_lvJump,          true,  0},
            {"layout-btn", "Enable Layout Button",  &g_lvLayoutBtn,     false, 0},
            {"pause-comp", "Pause During Complete", &g_lvPauseComplete, false, 0},
            {"prac-fix",   "Practice Fix",          &g_lvPracticeFix,   false, 0},
            {"respawn",    "Respawn Lag Fix",       &g_lvRespawnFix,    false, 0},
        };
        return v;
    }

    void setLevelHack(int index, bool on) {
        auto const& v = levelHacks();
        if (index < 0 || index >= static_cast<int>(v.size())) return;
        *v[static_cast<size_t>(index)].flag = on;
        Mod::get()->setSavedValue<bool>(std::string("lv-") + v[static_cast<size_t>(index)].id, on);
    }
    void setKillPercent(int v) { g_killPercent = std::clamp(v, 1, 100); Mod::get()->setSavedValue<int>("kill-percent", g_killPercent); }
    void setClickCps(int v)    { g_clickCps = std::clamp(v, 1, 60);     Mod::get()->setSavedValue<int>("click-cps", g_clickCps); }
    void setLayoutMode(bool v) { g_layoutMode = v; Mod::get()->setSavedValue<bool>("layout-mode", v); }
    void setLevelLDM(bool v)   { g_levelLDM = v;   Mod::get()->setSavedValue<bool>("level-ldm", v); }
    void setPerfBoost(bool v)  { g_perfBoost = v;  Mod::get()->setSavedValue<bool>("perf-boost", v); }
    void setPerfFps(int v)     { g_perfFps = std::clamp(v, 30, 360); Mod::get()->setSavedValue<int>("perf-fps", g_perfFps); }
    void setMenuFx(bool v)     { g_menuFx = v;     Mod::get()->setSavedValue<bool>("menu-fx", v); }

    // Performance Boost: asks the game for more frames per second and turns the (useless in 2D) depth test off.
    // Turning it off puts nothing back on purpose: restart the game to get your normal FPS limit back.
    void applyPerf() {
        if (!g_perfBoost) return;
        auto d = CCDirector::sharedDirector();
        d->setAnimationInterval(1.0 / static_cast<double>(std::max(30, g_perfFps)));
        d->setDepthTest(false);
    }

    bool isCheating() {
        if (g_noclip || g_speedOn) return true;
        if (bot::mode() == bot::Mode::Playing) return true;
        for (auto const& h : levelHacks()) if (h.cheat && *h.flag) return true;
        return false;
    }

    std::vector<std::string> activeHackNames() {
        std::vector<std::string> v;
        if (g_noclip) v.push_back("Noclip");
        if (g_speedOn) v.push_back(fmt::format("Speedhack {:g}x", g_speed));
        if (g_unlockAll) v.push_back("Unlock All Icons");
        auto m = bot::mode();
        if (m == bot::Mode::Playing) v.push_back("Bot (Play)");
        if (m == bot::Mode::Recording) v.push_back("Bot (Record)");
        if (g_verifyHack) v.push_back("Verify Hack");
        if (g_noZoomLimit) v.push_back("No Zoom Limit");
        if (g_smoothTrails) v.push_back("Smooth Editor Trail");
        for (auto const& h : levelHacks()) {
            if (!*h.flag) continue;
            std::string id = h.id;
            if (id == "auto-kill") v.push_back(fmt::format("Auto Kill At {}%", g_killPercent));
            else if (id == "auto-click") v.push_back(fmt::format("Auto Clicker {} CPS", g_clickCps));
            else v.push_back(h.label);
        }
        return v;
    }

    bool disableAllHacks() {
        bool any = g_noclip || g_speedOn || g_unlockAll;
        if (g_noclip) setNoclip(false);
        if (g_speedOn) setSpeedOn(false);
        if (g_unlockAll) setUnlockAll(false);
        return any;
    }

    void setUnlockAll(bool v) { g_unlockAll = v; Mod::get()->setSavedValue<bool>("unlock-all", v); }
    void setKeystrokes(bool v) { g_keystrokes = v; Mod::get()->setSavedValue<bool>("keystrokes", v); }

    CCPoint keyPos(int idx) {
        auto m = Mod::get();
        float dx = idx == 0 ? 0.10f : 0.19f;
        return CCPoint(m->getSavedValue<float>(fmt::format("key{}-x", idx), dx),
                       m->getSavedValue<float>(fmt::format("key{}-y", idx), 0.14f));
    }
    void setKeyPos(int idx, float nx, float ny) {
        auto m = Mod::get();
        m->setSavedValue<float>(fmt::format("key{}-x", idx), std::clamp(nx, 0.f, 1.f));
        m->setSavedValue<float>(fmt::format("key{}-y", idx), std::clamp(ny, 0.f, 1.f));
    }

    void bobNode(CCNode* n, int seed) {
        constexpr int ACTION_TAG = 7731;
        if (!n || n->getActionByTag(ACTION_TAG)) return;
        float half = 0.5f + 0.04f * static_cast<float>(seed % 7);     // slightly different speeds = a wave
        auto up   = CCEaseSineInOut::create(CCMoveBy::create(half, CCPoint(0.f, 1.6f)));
        auto down = CCEaseSineInOut::create(CCMoveBy::create(half, CCPoint(0.f, -1.6f)));
        auto loop = CCRepeatForever::create(CCSequence::create(up, down, nullptr));
        loop->setTag(ACTION_TAG);
        n->runAction(loop);
    }

    namespace {
        void bobWalk(CCNode* root, int& seed) {
            if (!root || root->getTag() == BOB_GROUP) return;       // already bobbing as a group
            if (typeinfo_cast<TextInput*>(root)) return;            // leave typing boxes alone
            if (typeinfo_cast<CCLabelBMFont*>(root)) bobNode(root, seed++);
            if (auto kids = root->getChildren()) {
                for (auto k : CCArrayExt<CCNode*>(kids)) bobWalk(k, seed);
            }
        }
    }
    void bobAll(CCNode* root) {
        int seed = 0;
        bobWalk(root, seed);
    }

    void setSpeed(float v) {
        g_speed = std::clamp(v, 0.01f, 100.f);
        Mod::get()->setSavedValue<float>("speed", g_speed);
    }
}

$on_mod(Loaded) {
    spry::loadState();
}
