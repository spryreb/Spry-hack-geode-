#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include "Common.hpp"
#include "Popups.hpp"

using namespace geode::prelude;

static CCMenu* makeCornerMenu(CCNode* parent, CCPoint pos, std::string const& id) {
    auto menu = CCMenu::create();
    menu->setPosition(pos);
    menu->setID(id);
    parent->addChild(menu, 100);
    return menu;
}

// ---------- Main menu: red "Spry Hacks" button ----------
class $modify(SpryMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = makeCornerMenu(this, {70.f, win.height - 60.f}, "spry-menu"_spr);
        auto btn = spry::makeRedButton("Spry Hacks", 110.f, this, menu_selector(SpryMenuLayer::onSpry));
        menu->addChild(btn.item);
        return true;
    }
    void onSpry(CCObject*) {
        SpryMenu::create()->show();
    }
};

// ---------- Creator tab: Auto Decorate button ----------
class $modify(SpryCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = makeCornerMenu(this, {win.width - 95.f, 30.f}, "spry-menu"_spr);
        auto btn = spry::makeRedButton("Auto Decorate", 150.f, this, menu_selector(SpryCreatorLayer::onDeco));
        menu->addChild(btn.item);
        return true;
    }
    void onDeco(CCObject*) {
        AutoDecoratePopup::create(nullptr)->show();
    }
};

// ---------- Level page: Frame Counter, Spry menu, Auto Decorate (own levels) ----------
class $modify(SpryLevelInfo, LevelInfoLayer) {
    struct Fields {
        CCLabelBMFont* fcLabel = nullptr;
    };

    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        auto menu = makeCornerMenu(this, {85.f, 125.f}, "spry-menu"_spr);

        auto fc = spry::makeRedButton(spry::frameCounterText().c_str(), 150.f, this, menu_selector(SpryLevelInfo::onFrames));
        fc.item->setPosition({0.f, 0.f});
        m_fields->fcLabel = fc.label;
        menu->addChild(fc.item);

        auto spryBtn = spry::makeRedButton("Spry Menu", 150.f, this, menu_selector(SpryLevelInfo::onSpry));
        spryBtn.item->setPosition({0.f, -38.f});
        menu->addChild(spryBtn.item);

        if (level && level->m_levelType == GJLevelType::Editor) {
            auto deco = spry::makeRedButton("Auto Decorate", 150.f, this, menu_selector(SpryLevelInfo::onDeco));
            deco.item->setPosition({0.f, -76.f});
            menu->addChild(deco.item);
        }
        return true;
    }

    void onFrames(CCObject*) {
        spry::setFrameCounter(!spry::frameCounterOn());
        m_fields->fcLabel->setString(spry::frameCounterText().c_str());
    }
    void onSpry(CCObject*) { SpryMenu::create()->show(); }
    void onDeco(CCObject*) { AutoDecoratePopup::create(m_level)->show(); }
};

// ---------- Pause menu: Spry Menu button (so you can press Done mid-level) ----------
class $modify(SpryPause, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = makeCornerMenu(this, {win.width - 85.f, 30.f}, "spry-menu"_spr);
        auto btn = spry::makeRedButton("Spry Menu", 130.f, this, menu_selector(SpryPause::onSpry));
        menu->addChild(btn.item);
    }
    void onSpry(CCObject*) { SpryMenu::create()->show(); }
};
