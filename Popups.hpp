#pragma once
#include "Common.hpp"
#include <vector>
#include "Decorator.hpp"

// ---------- Main red "Spry Hacks" menu ----------
class SpryMenu : public Popup {
protected:
    std::vector<CCLayerColor*> m_layers;       // the panel pieces (for transparency)
    std::vector<CCScale9Sprite*> m_btnBgs;     // button backgrounds (for transparency)

    bool init();
    void onHacks(CCObject*);
    void onBot(CCObject*);
    void onCosmic(CCObject*);
    void onDecorate(CCObject*);
    void onPlayer(CCObject*);
    void onFrameCounter(CCObject*);
    void onSettings(CCObject*);
    void onCloseX(CCObject*);

public:
    static SpryMenu* create();
    static SpryMenu* s_current;                // the menu that is open right now (or nullptr)
    void applyOpacity();                       // re-apply the saved menu transparency
    ~SpryMenu() override;
};

// ---------- Settings: menu transparency, keystrokes on/off, key square positions ----------
class SettingsPopup : public Popup {
protected:
    CCLabelBMFont* m_opLabel = nullptr;
    CCLayerColor* m_barFill = nullptr;
    CCLayerColor* m_thumb = nullptr;
    CCLabelBMFont* m_ksLabel = nullptr;
    CCNode* m_keys[2] = {nullptr, nullptr};
    int m_drag = -1;

    bool init();
    void onKeystrokes(CCObject*);
    void setTransparency(int t);               // 0 (solid) .. 90 (very see-through)

public:
    static SettingsPopup* create();
};

// ---------- Hacks: noclip + speedhack ----------
class HacksPopup : public Popup {
protected:
    CCLabelBMFont* m_noclipLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;

    bool init();
    void onNoclip(CCObject*);
    void onSpeedToggle(CCObject*);

public:
    static HacksPopup* create();
};

// ---------- Bot: record / done / play ----------
class BotPopup : public Popup {
protected:
    CCLabelBMFont* m_barLabel = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_mode = nullptr;

    bool init();
    void refresh();
    void setStatus(std::string const& msg);
    void onBar(CCObject*);
    void onRecord(CCObject*);
    void onDone(CCObject*);
    void onPlay(CCObject*);

public:
    static BotPopup* create();
};

// ---------- Cosmic: no particles, rainbow icons, button opacity ----------
class CosmicPopup : public Popup {
protected:
    CCLabelBMFont* m_partLabel = nullptr;
    CCLabelBMFont* m_rainbowLabel = nullptr;

    bool init();
    void onParticles(CCObject*);
    void onRainbow(CCObject*);
    void onResetButton(CCObject*);

public:
    static CosmicPopup* create();
};

// ---------- Frame counter: on/off + place ding circles on rows ----------
class FrameCounterPopup : public Popup {
protected:
    CCLabelBMFont* m_onLabel = nullptr;
    CCDrawNode* m_dots[7] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};

    bool init();
    void onToggle(CCObject*);
    void onRow(CCObject*);

public:
    static FrameCounterPopup* create();
};

// ---------- Player cosmetics: custom PNG icons ----------
class PlayerCosmeticsPopup : public Popup {
protected:
    int m_cat = -1;
    bool m_open = false;
    CCMenuItemSpriteExtra* m_catItems[8] = {};   // Icon, Ship, UFO, Ball, Wave, Robot, Swing, Spider
    CCScale9Sprite* m_catBG[8] = {};
    CCMenuItemSpriteExtra* m_dragItem = nullptr;
    CCMenuItemSpriteExtra* m_removeItem = nullptr;
    CCLabelBMFont* m_status = nullptr;

    bool init();
    void refresh();
    void setStatus(std::string const& msg, bool ok);
    void onAdd(CCObject*);
    void onCat(CCObject*);
    void onPick(CCObject*);
    void onRemove(CCObject*);

public:
    static PlayerCosmeticsPopup* create();
};

// ---------- Auto Decorate picker ----------
class AutoDecoratePopup : public Popup {
protected:
    int m_index = 0;
    spry::Style m_style = spry::Style::Neon;
    CCLabelBMFont* m_levelLabel = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCScale9Sprite* m_styleBG[3] = {nullptr, nullptr, nullptr};

    bool init(GJGameLevel* preselected);
    GJGameLevel* current();
    void refresh();
    void setStatus(std::string const& msg, bool ok);
    void onPrev(CCObject*);
    void onNext(CCObject*);
    void onStyle(CCObject*);
    void onDecorate(CCObject*);
    void onUndo(CCObject*);

public:
    static AutoDecoratePopup* create(GJGameLevel* preselected);
};
