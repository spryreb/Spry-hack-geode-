#pragma once
#include "Common.hpp"
#include <Geode/ui/TextInput.hpp>
#include "Cosmetics.hpp"
#include <functional>
#include <vector>
#include "Decorator.hpp"

// ---------- Main red "Spry Hacks" menu ----------
// Base of all the Spry menus: every one gets a random enter effect when it opens and a random exit effect
// (buttons fly out, spin, fall, sometimes explode) when it closes.
class SpryPopup : public Popup {
protected:
    bool m_closing = false;
    bool m_customEnter = false;       // true = the menu plays its own enter animation, skip the random one
    void onCloseFx(CCObject*);        // the X button
    void finishClose();               // after the exit effect
    void finishCloseTick(float);
    void unlockMenu();                // makes sure the buttons can be tapped

public:
    void show() override;
    void keyBackClicked() override;   // back key / X / Done: play the exit effect, then really close
};

class SpryMenu : public SpryPopup {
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
    void onCreator(CCObject*);
    void onLevels(CCObject*);
    void onCloseX(CCObject*);

public:
    static SpryMenu* create();
    static SpryMenu* s_current;                // the menu that is open right now (or nullptr)
    void applyOpacity();                       // re-apply the saved menu transparency
    ~SpryMenu() override;
};

// ---------- Settings: menu transparency, keystrokes on/off, key square positions ----------
class SettingsPopup : public SpryPopup {
protected:
    CCLabelBMFont* m_opLabel = nullptr;
    CCLayerColor* m_barFill = nullptr;
    CCLayerColor* m_thumb = nullptr;
    CCLabelBMFont* m_ksLabel = nullptr;
    CCLabelBMFont* m_perfLabel = nullptr;
    CCLabelBMFont* m_fxLabel = nullptr;
    CCNode* m_keys[2] = {nullptr, nullptr};
    int m_drag = -1;

    bool init();
    void onKeystrokes(CCObject*);
    void onSounds(CCObject*);
    void onPerf(CCObject*);
    void onPerfGear(CCObject*);
    void onFx(CCObject*);
    void setTransparency(int t);               // 0 (solid) .. 90 (very see-through)

public:
    static SettingsPopup* create();
};

// ---------- Hacks: noclip + speedhack ----------
class HacksPopup : public SpryPopup {
protected:
    CCLabelBMFont* m_noclipLabel = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    CCLabelBMFont* m_unlockLabel = nullptr;
    CCLabelBMFont* m_safeLabel = nullptr;

    bool init();
    void onNoclip(CCObject*);
    void onSpeedToggle(CCObject*);
    void onUnlock(CCObject*);
    void onSafe(CCObject*);

public:
    static HacksPopup* create();
};

// ---------- Creator: level editor hacks ----------
class CreatorPopup : public SpryPopup {
protected:
    CCLabelBMFont* m_verifyLabel = nullptr;
    CCLabelBMFont* m_zoomLabel = nullptr;
    CCLabelBMFont* m_trailLabel = nullptr;

    bool init();
    void onVerify(CCObject*);
    void onZoom(CCObject*);
    void onTrail(CCObject*);

public:
    static CreatorPopup* create();
};

// ---------- Levels: all the level hacks (10 per page) ----------
class LevelsPopup : public SpryPopup {
protected:
    int m_page = 0;
    CCMenuItemSpriteExtra* m_items[10] = {};
    CCMenuItemSpriteExtra* m_gears[10] = {};
    CCLabelBMFont* m_labels[10] = {};
    CCScale9Sprite* m_bgs[10] = {};
    CCLabelBMFont* m_pageLabel = nullptr;

    bool init();
    void refresh();
    void onToggle(CCObject*);
    void onGear(CCObject*);
    void onPage(CCObject*);

public:
    static LevelsPopup* create();
};

// ---------- A number you set with a bar (kill percent, clicks per second) ----------
class ValuePopup : public SpryPopup {
protected:
    int m_min = 0, m_max = 100, m_val = 0;
    std::string m_unit;
    std::function<void(int)> m_cb;
    CCLabelBMFont* m_lbl = nullptr;
    std::function<void(float)> m_setBar;

    bool init(std::string title, int mn, int mx, int val, std::string unit, std::function<void(int)> cb);
    void apply(bool moveBar);
    void onStep(CCObject*);
    void onDone(CCObject*);

public:
    static ValuePopup* create(std::string title, int mn, int mx, int val, std::string unit, std::function<void(int)> cb);
};

// ---------- Custom click sounds: one for pressing, one for letting go ----------
class ClickSoundsPopup : public SpryPopup {
protected:
    CCLabelBMFont* m_name[2] = {nullptr, nullptr};
    CCLabelBMFont* m_status = nullptr;

    bool init();
    void refresh();
    void setStatus(std::string const& msg);
    void onPick(CCObject*);
    void onTest(CCObject*);
    void onClear(CCObject*);

public:
    static ClickSoundsPopup* create();
};

// ---------- Layout panel (opened from the pause menu) ----------
class LayoutPopup : public SpryPopup {
protected:
    bool init();
    void onLDM(CCObject*);
    void onLayoutMode(CCObject*);

public:
    static LayoutPopup* create();
};

// ---------- Pick any colour (red / green / blue bars + presets) ----------
class ColorPopup : public SpryPopup {
protected:
    ccColor3B m_col{0, 0, 0};
    std::function<void(ccColor3B)> m_cb;
    CCLayerColor* m_swatch = nullptr;
    CCLabelBMFont* m_hex = nullptr;
    CCLabelBMFont* m_lbl[3] = {nullptr, nullptr, nullptr};
    std::function<void(float)> m_setBar[3];

    bool init(ccColor3B start, std::function<void(ccColor3B)> cb);
    void apply();                                // update swatch / labels and tell the owner
    void syncBars();
    void onPreset(CCObject*);
    void onDone(CCObject*);

public:
    static ColorPopup* create(ccColor3B start, std::function<void(ccColor3B)> cb);
};

// ---------- Bot: record / done / play ----------
class BotPopup : public SpryPopup {
protected:
    // left: the list of replays (4 per page)
    CCLabelBMFont* m_listHead = nullptr;
    CCLabelBMFont* m_pageLabel = nullptr;
    CCMenuItemSpriteExtra* m_rowItems[4] = {};
    CCScale9Sprite* m_rowBG[4] = {};
    CCLabelBMFont* m_rowLabel[4] = {};
    int m_rowId[4] = {0, 0, 0, 0};
    int m_page = 0;

    // right: the line the selected replay drew
    CCDrawNode* m_preview = nullptr;
    CCLabelBMFont* m_noPath = nullptr;
    CCLabelBMFont* m_info = nullptr;

    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_mode = nullptr;

    bool init();
    void refresh();
    void drawPreview(int id);
    void setStatus(std::string const& msg);
    void onRow(CCObject*);
    void onPage(CCObject*);
    void onRecord(CCObject*);
    void onDone(CCObject*);
    void onPlay(CCObject*);
    void onDelete(CCObject*);

public:
    static BotPopup* create();
    void notify(std::string const& msg) { this->setStatus(msg); }     // used by the name box
};

// ---------- "Name Your Replay": shown when you press Record ----------
class RecordNamePopup : public SpryPopup {
protected:
    Ref<BotPopup> m_parent;
    TextInput* m_input = nullptr;

    bool init(BotPopup* parent);
    void onStart(CCObject*);

public:
    static RecordNamePopup* create(BotPopup* parent);
    void confirm();                     // Enter key or the button
};

// ---------- Cosmic: no particles, rainbow icons, button opacity ----------
class CosmicPopup : public SpryPopup {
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
class FrameCounterPopup : public SpryPopup {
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
class PlayerCosmeticsPopup : public SpryPopup {
protected:
    int m_cat = -1;                              // the picked key (0..7 = your icon, 8..15 = second icon)
    bool m_open = false;
    bool m_second = false;                       // true = this is the "Second Icon" menu (player 2 in duels)
    CCMenuItemSpriteExtra* m_catItems[8] = {};   // by category: Icon, Ship, UFO, Ball, Wave, Robot, Swing, Spider
    CCScale9Sprite* m_catBG[8] = {};
    CCMenuItemSpriteExtra* m_dragItem = nullptr;
    CCMenuItemSpriteExtra* m_removeItem = nullptr;
    CCLabelBMFont* m_status = nullptr;

    // preview card (right side): category name, the picked image, and the pencil
    CCNode* m_card = nullptr;
    CCLabelBMFont* m_cardTitle = nullptr;
    CCNode* m_imgHolder = nullptr;
    CCLabelBMFont* m_noImg = nullptr;
    CCLayerColor* m_imgBg = nullptr;
    CCMenuItemSpriteExtra* m_pencilItem = nullptr;

    bool init(bool second);
    void refresh();
    void setStatus(std::string const& msg, bool ok);
    void onAdd(CCObject*);
    void onSecond(CCObject*);
    void onCat(CCObject*);
    void onPick(CCObject*);
    void onRemove(CCObject*);
    void onEdit(CCObject*);

public:
    static PlayerCosmeticsPopup* create(bool second = false);
    void refreshPreview();                       // redraw the preview card
};

// ---------- Edit a custom PNG: scale, crop, layer, with the hitbox shown ----------
class CosmeticEditPopup : public SpryPopup {
protected:
    int m_cat = 0;
    Ref<PlayerCosmeticsPopup> m_parent;
    spry::cosmetics::Look m_look;
    CCSprite* m_img = nullptr;
    CCLayerColor* m_stageBg = nullptr;
    CCPoint m_dragStart;                         // where the finger started (stage space)
    CCPoint m_dragOff;                           // the image offset when the drag started
    CCLabelBMFont* m_labels[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    CCLabelBMFont* m_layerLabel = nullptr;
    std::function<void(float)> m_setBar[5];      // move each bar to 0..1

    bool init(int cat, PlayerCosmeticsPopup* parent);
    void refreshStage();
    void changed();                              // save + update the preview card
    void onLayer(CCObject*);
    void onReset(CCObject*);
    void onDone(CCObject*);
    void onColor(CCObject*);

public:
    static CosmeticEditPopup* create(int cat, PlayerCosmeticsPopup* parent);
};

// ---------- Auto Decorate picker ----------
class AutoDecoratePopup : public SpryPopup {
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
