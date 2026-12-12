#pragma once
#include "Common.hpp"
#include "Decorator.hpp"

// ---------- Main red "Spry Hacks" menu ----------
class SpryMenu : public Popup {
protected:
    CCLabelBMFont* m_fcLabel = nullptr;
    CCLabelBMFont* m_dingLabel = nullptr;

    bool init();
    void onHacks(CCObject*);
    void onBot(CCObject*);
    void onCosmic(CCObject*);
    void onDecorate(CCObject*);
    void onFrameCounter(CCObject*);
    void onDing(CCObject*);

public:
    static SpryMenu* create();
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

// ---------- Cosmic: no particles + rainbow icons ----------
class CosmicPopup : public Popup {
protected:
    CCLabelBMFont* m_partLabel = nullptr;
    CCLabelBMFont* m_rainbowLabel = nullptr;

    bool init();
    void onParticles(CCObject*);
    void onRainbow(CCObject*);

public:
    static CosmicPopup* create();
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
