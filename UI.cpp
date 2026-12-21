#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include "Common.hpp"
#include "Popups.hpp"
#include "Fab.hpp"
#include "Levels.hpp"

using namespace geode::prelude;

static CCMenu* makeCornerMenu(CCNode* parent, CCPoint pos, std::string const& id) {
    auto menu = CCMenu::create();
    menu->setPosition(pos);
    menu->setID(id);
    parent->addChild(menu, 100);
    return menu;
}

// ---------- Main menu: the big round red S ----------
class $modify(SpryMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        spry::applyPerf();                          // Performance Boost (FPS) if it is switched on
        SpryFab::addTo(this);
        return true;
    }
};

// ---------- Creator tab: Auto Decorate button + the S ----------
class $modify(SpryCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = makeCornerMenu(this, {win.width - 95.f, 30.f}, "spry-menu"_spr);
        auto btn = spry::makeRedButton("Auto Decorate", 150.f, this, menu_selector(SpryCreatorLayer::onDeco));
        menu->addChild(btn.item);
        SpryFab::addTo(this);
        return true;
    }
    void onDeco(CCObject*) {
        AutoDecoratePopup::create(nullptr)->show();
    }
};

// ---------- Level page: Frame Counter toggle, Auto Decorate (own levels), the S ----------
class $modify(SpryLevelInfo, LevelInfoLayer) {
    struct Fields {
        CCLabelBMFont* fcLabel = nullptr;
    };

    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        spry::levels::autoSong(level);                       // Auto Song Download

        auto menu = makeCornerMenu(this, {85.f, 110.f}, "spry-menu"_spr);

        auto fc = spry::makeRedButton(spry::frameCounterText().c_str(), 150.f, this, menu_selector(SpryLevelInfo::onFrames));
        fc.item->setPosition({0.f, 0.f});
        m_fields->fcLabel = fc.label;
        menu->addChild(fc.item);

        if (level && level->m_levelType == GJLevelType::Editor) {
            auto deco = spry::makeRedButton("Auto Decorate", 150.f, this, menu_selector(SpryLevelInfo::onDeco));
            deco.item->setPosition({0.f, -38.f});
            menu->addChild(deco.item);
        }
        SpryFab::addTo(this);
        return true;
    }

    void onFrames(CCObject*) {
        spry::setFrameCounter(!spry::frameCounterOn());
        m_fields->fcLabel->setString(spry::frameCounterText().c_str());
    }
    void onDeco(CCObject*) { AutoDecoratePopup::create(m_level)->show(); }
};

// ---------- Pause menu: the S (so you can press Done mid-level) ----------
class $modify(SpryPause, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        SpryFab::addTo(this);

        // Enable Layout Button: a Layout button next to the gear / options button
        if (spry::g_lvLayoutBtn) {
            auto win = CCDirector::sharedDirector()->getWinSize();
            auto menu = makeCornerMenu(this, {win.width - 52.f, 82.f}, "spry-layout"_spr);
            auto btn = spry::makeRedButton("Layout", 84.f, this, menu_selector(SpryPause::onLayout));
            menu->addChild(btn.item);
        }
    }
    void onLayout(CCObject*) { LayoutPopup::create()->show(); }
};
