#include "Common.hpp"
#include <algorithm>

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
    }

    void setNoclip(bool v)      { g_noclip = v;      Mod::get()->setSavedValue<bool>("noclip", v); }
    void setSpeedOn(bool v)     { g_speedOn = v;     Mod::get()->setSavedValue<bool>("speed-on", v); }
    void setNoParticles(bool v) { g_noParticles = v; Mod::get()->setSavedValue<bool>("no-particles", v); }
    void setRainbow(bool v)     { g_rainbow = v;     Mod::get()->setSavedValue<bool>("rainbow", v); }
    void setFabOpacity(int v) {
        g_fabOpacity = std::clamp(v, 1, 100);
        Mod::get()->setSavedValue<int>("fab-opacity", g_fabOpacity);
    }
    void setSpeed(float v) {
        g_speed = std::clamp(v, 0.01f, 100.f);
        Mod::get()->setSavedValue<float>("speed", g_speed);
    }
}

$on_mod(Loaded) {
    spry::loadState();
}
