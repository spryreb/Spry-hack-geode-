#include "Popups.hpp"
#include "Bot.hpp"
#include "Cosmetics.hpp"
#include <algorithm>
#include <vector>
#include <functional>

// Menu entry animation (based on your video): the red panel flips in tilted and settles flat,
// the title fades in, then the buttons come in one by one: left ones pop, right ones slide in from the right.
struct IntroItem {
    CCNode* node;
    bool slide;     // true = slide in from the right, false = pop in
};

template <class B, class T>   // B / T = the popup background / title types (NineSlice / Label on newer Geode)
static void playSpryIntro(B* bg, T* title, std::vector<IntroItem> const& items) {
    // panel
    bg->setScale(0.55f);
    bg->setRotation(-9.f);
    bg->setSkewX(22.f);
    bg->setSkewY(-8.f);
    bg->setOpacity(0);
    bg->runAction(CCSpawn::create(
        CCEaseBackOut::create(CCScaleTo::create(0.38f, 1.f)),
        CCEaseOut::create(CCRotateTo::create(0.38f, 0.f), 2.f),
        CCEaseOut::create(CCSkewTo::create(0.38f, 0.f, 0.f), 2.f),
        CCFadeIn::create(0.2f),
        nullptr));

    // title
    title->setOpacity(0);
    title->runAction(CCSequence::create(CCDelayTime::create(0.3f), CCFadeIn::create(0.25f), nullptr));

    // buttons, staggered
    float t = 0.42f;
    for (auto const& it : items) {
        auto n = it.node;
        if (it.slide) {
            CCPoint end = n->getPosition();
            n->setPositionX(end.x + 150.f);
            n->runAction(CCSequence::create(
                CCDelayTime::create(t),
                CCEaseBackOut::create(CCMoveTo::create(0.32f, end)),
                nullptr));
        } else {
            float target = n->getScale();
            n->setScale(0.f);
            n->runAction(CCSequence::create(
                CCDelayTime::create(t),
                CCEaseBackOut::create(CCScaleTo::create(0.28f, target)),
                nullptr));
        }
        t += 0.07f;
    }
}

// Blurry background: grab the whole screen, shrink it in two steps, then stretch it back up with
// smoothing. A cheap blur with no shaders. Returns nullptr if anything goes wrong.
static CCRenderTexture* shrinkTexture(CCRenderTexture* src, int srcW, int srcH, int w, int h) {
    auto rt = CCRenderTexture::create(w, h);
    if (!rt) return nullptr;
    auto spr = CCSprite::createWithTexture(src->getSprite()->getTexture());
    if (!spr) return nullptr;
    spr->getTexture()->setAntiAliasTexParameters();      // smooth, not blocky
    spr->setFlipY(true);
    spr->setAnchorPoint(CCPoint(0.f, 0.f));
    spr->setPosition(CCPoint(0.f, 0.f));
    spr->setScaleX(static_cast<float>(w) / static_cast<float>(srcW));
    spr->setScaleY(static_cast<float>(h) / static_cast<float>(srcH));
    rt->beginWithClear(0.f, 0.f, 0.f, 1.f);
    spr->visit();
    rt->end();
    return rt;
}

static CCSprite* makeBlurredScene() {
    auto dir = CCDirector::sharedDirector();
    auto scene = dir->getRunningScene();
    if (!scene) return nullptr;
    auto win = dir->getWinSize();
    int fw = std::max(64, static_cast<int>(win.width));
    int fh = std::max(36, static_cast<int>(win.height));

    // 1) the screen at full size (the scene is NOT scaled or moved, so nothing can go missing)
    auto full = CCRenderTexture::create(fw, fh);
    if (!full) return nullptr;
    full->beginWithClear(0.f, 0.f, 0.f, 1.f);
    scene->visit();
    full->end();

    // 2) shrink, 3) shrink again
    int w1 = std::max(32, fw / 4), h1 = std::max(18, fh / 4);
    int w2 = std::max(12, w1 / 3), h2 = std::max(7, h1 / 3);
    auto small1 = shrinkTexture(full, fw, fh, w1, h1);
    if (!small1) return nullptr;
    auto small2 = shrinkTexture(small1, w1, h1, w2, h2);
    if (!small2) return nullptr;

    // 4) stretch the tiny picture over the screen: smooth = blurry
    auto tex = small2->getSprite()->getTexture();
    tex->setAntiAliasTexParameters();
    auto spr = CCSprite::createWithTexture(tex);
    if (!spr) return nullptr;
    spr->setFlipY(true);
    spr->setAnchorPoint(CCPoint(0.f, 0.f));
    spr->setPosition(CCPoint(0.f, 0.f));
    spr->setScaleX(win.width / static_cast<float>(w2));
    spr->setScaleY(win.height / static_cast<float>(h2));
    return spr;
}

// helper: every popup gets the same red look
template <class T, class U>
static void redStyle(T* title, U* bg) {
    title->setColor(spry::BRIGHT_RED);
    bg->setColor(spry::PANEL_RED);
}

// ---- Spry main menu look (matches the design video) ----
// Wide dark-red frame, an inner panel that goes from dark (left) to bright (right), a square X in the
// top-left corner, small flat buttons, and the title UNDER the panel.
namespace {
    constexpr float MENU_W = 458.f;
    constexpr float MENU_H = 206.f;

    ccColor3B const FRAME_DARK   {71, 0, 1};
    ccColor3B const LINE_RED     {147, 10, 10};
    ccColor3B const BTN_FILL     {152, 0, 0};
    ccColor3B const BTN_TEXT     {206, 0, 0};

    CCNodeRGBA* buildSpryPanel() {
        auto panel = CCNodeRGBA::create();
        panel->setContentSize(CCSize(MENU_W, MENU_H));

        // outer frame: thin bright line, dark fill
        auto line = CCLayerColor::create(ccc4(LINE_RED.r, LINE_RED.g, LINE_RED.b, 255), MENU_W, MENU_H);
        line->setPosition(CCPoint(0.f, 0.f));
        panel->addChild(line);
        auto frame = CCLayerColor::create(ccc4(FRAME_DARK.r, FRAME_DARK.g, FRAME_DARK.b, 255), MENU_W - 3.f, MENU_H - 3.f);
        frame->setPosition(CCPoint(1.5f, 1.5f));
        panel->addChild(frame);

        // inner panel: thin line + left-to-right gradient
        float iw = 413.f, ih = 162.f;
        float ix = (MENU_W - iw) / 2.f, iy = (MENU_H - ih) / 2.f;
        auto iline = CCLayerColor::create(ccc4(142, 0, 1, 255), iw + 3.f, ih + 3.f);
        iline->setPosition(CCPoint(ix - 1.5f, iy - 1.5f));
        panel->addChild(iline);
        auto grad = CCLayerGradient::create(ccc4(71, 0, 0, 255), ccc4(147, 0, 0, 255), CCPoint(1.f, 0.f));
        grad->setContentSize(CCSize(iw, ih));
        grad->setPosition(CCPoint(ix, iy));
        panel->addChild(grad);
        return panel;
    }

    // small flat button like the video
    spry::RedButton flatButton(char const* text, float w, CCObject* target, SEL_MenuHandler sel) {
        constexpr float H = 22.f;
        auto bg = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
        bg->setContentSize({w, H});
        bg->setColor(BTN_FILL);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->limitLabelWidth(w - 10.f, 0.42f, 0.15f);
        label->setColor(BTN_TEXT);
        label->setPosition(bg->getContentSize() / 2);
        bg->addChild(label);

        auto item = CCMenuItemSpriteExtra::create(bg, nullptr, target, sel);
        return {item, label, bg};
    }

    // square dark button with a red X (top-left corner)
    CCNode* makeSquareX() {
        auto box = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
        box->setContentSize({46.f, 42.f});
        box->setColor(LINE_RED);
        auto inner = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
        inner->setContentSize({43.f, 39.f});
        inner->setColor(FRAME_DARK);
        inner->setPosition(box->getContentSize() / 2);
        box->addChild(inner);
        for (float rot : {45.f, -45.f}) {
            auto bar = CCLayerColor::create(ccc4(152, 0, 0, 255), 26.f, 5.5f);
            bar->ignoreAnchorPointForPosition(false);
            bar->setAnchorPoint(CCPoint(0.5f, 0.5f));
            bar->setRotation(rot);
            bar->setPosition(box->getContentSize() / 2);
            box->addChild(bar);
        }
        return box;
    }

    // "SPRY HACK" under the panel: two words, each with a shadow in the other word's color
    CCNodeRGBA* makeSpryTitle() {
        auto node = CCNodeRGBA::create();
        node->setCascadeOpacityEnabled(true);
        auto word = [&](char const* text, bool left, ccColor3B mainCol, ccColor3B shadowCol) {
            float x = left ? -5.f : 5.f;
            float ax = left ? 1.f : 0.f;
            auto sh = CCLabelBMFont::create(text, "bigFont.fnt");
            sh->setScale(0.7f);
            sh->setColor(shadowCol);
            sh->setAnchorPoint(CCPoint(ax, 0.5f));
            sh->setPosition(CCPoint(x + 1.4f, -1.4f));
            node->addChild(sh);
            auto lb = CCLabelBMFont::create(text, "bigFont.fnt");
            lb->setScale(0.7f);
            lb->setColor(mainCol);
            lb->setAnchorPoint(CCPoint(ax, 0.5f));
            lb->setPosition(CCPoint(x, 0.f));
            node->addChild(lb);
        };
        word("SPRY", true,  ccColor3B{25, 0, 0},   ccColor3B{150, 0, 0});
        word("HACK", false, ccColor3B{135, 0, 0},  ccColor3B{20, 0, 0});
        node->setTag(spry::BOB_GROUP);
        spry::bobNode(node, 2);          // both words and their shadows move together
        return node;
    }
}

// ---- a touch area you can drag in (used by the transparency bar and the key-position pad) ----
namespace {
class DragArea : public CCLayer {
public:
    std::function<bool(CCPoint)> onBegin;     // return true to grab the touch
    std::function<void(CCPoint)> onMove;
    std::function<void(CCPoint)> onEnd;

    static DragArea* create(CCSize size) {
        auto ret = new DragArea();
        if (ret->init()) {
            ret->setContentSize(size);
            ret->setTouchEnabled(true);
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    void registerWithTouchDispatcher() override {
        // higher priority than the popup, so we get the touch first
        CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -520, true);
    }

    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        CCPoint p = this->convertToNodeSpace(t->getLocation());
        CCSize s = this->getContentSize();
        if (p.x < 0.f || p.y < 0.f || p.x > s.width || p.y > s.height) return false;
        m_grab = onBegin ? onBegin(p) : false;
        return m_grab;
    }
    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        if (m_grab && onMove) onMove(this->convertToNodeSpace(t->getLocation()));
    }
    void ccTouchEnded(CCTouch* t, CCEvent*) override {
        if (m_grab && onEnd) onEnd(this->convertToNodeSpace(t->getLocation()));
        m_grab = false;
    }
    void ccTouchCancelled(CCTouch* t, CCEvent*) override {
        if (m_grab && onEnd) onEnd(this->convertToNodeSpace(t->getLocation()));
        m_grab = false;
    }

private:
    bool m_grab = false;
};

constexpr float BAR_W = 230.f;     // transparency bar length
constexpr float PAD_W = 260.f;     // key-position pad (a tiny copy of the screen)
constexpr float PAD_H = 146.f;
}

// ======================= SpryMenu =======================

SpryMenu* SpryMenu::create() {
    auto ret = new SpryMenu();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

SpryMenu* SpryMenu::s_current = nullptr;

SpryMenu::~SpryMenu() {
    if (s_current == this) s_current = nullptr;
}

void SpryMenu::applyOpacity() {
    auto o = static_cast<GLubyte>(std::clamp(spry::g_menuOpacity, 10, 100) * 255 / 100);
    for (auto l : m_layers) l->setOpacity(o);
    for (auto b : m_btnBgs) b->setOpacity(o);
}

bool SpryMenu::init() {
    if (!Popup::init(MENU_W, MENU_H)) return false;
    s_current = this;
    m_noElasticity = true;     // turn off the default pop, we play our own entry animation below

    // blurry background (grabbed now, before this popup is on screen)
    if (auto blur = makeBlurredScene()) {
        blur->setOpacity(0);
        blur->runAction(CCFadeTo::create(0.3f, 255));
        this->addChild(blur, -10);     // under the popup's own dark tint
    }

    // throw away the stock Geode look, we draw our own panel
    m_bgSprite->setVisible(false);
    m_closeBtn->setVisible(false);
    m_closeBtn->setEnabled(false);

    auto panel = buildSpryPanel();
    if (auto kids = panel->getChildren()) {
        for (auto k : CCArrayExt<CCNode*>(kids)) {
            if (auto l = typeinfo_cast<CCLayerColor*>(k)) m_layers.push_back(l);
        }
    }
    panel->setAnchorPoint(CCPoint(0.5f, 0.5f));   // scale / rotate around the middle
    m_mainLayer->addChildAtPosition(panel, Anchor::Center);
    panel->setZOrder(-1);

    // title under the panel
    auto title = makeSpryTitle();
    m_mainLayer->addChildAtPosition(title, Anchor::Bottom, {0.f, -27.f});

    // square X, top-left corner (sticks out a little, like the video)
    auto closeItem = CCMenuItemSpriteExtra::create(makeSquareX(), nullptr, this, menu_selector(SpryMenu::onCloseX));
    m_buttonMenu->addChildAtPosition(closeItem, Anchor::TopLeft, {12.f, -15.f});

    // left column: small buttons
    auto hacks  = flatButton("Hacks",  71.f, this, menu_selector(SpryMenu::onHacks));
    auto cosmic = flatButton("Cosmic", 71.f, this, menu_selector(SpryMenu::onCosmic));
    auto bot    = flatButton("Bot",    71.f, this, menu_selector(SpryMenu::onBot));
    m_buttonMenu->addChildAtPosition(hacks.item,  Anchor::Center, {-155.f,  41.f});
    m_buttonMenu->addChildAtPosition(cosmic.item, Anchor::Center, {-155.f,  -8.f});
    m_buttonMenu->addChildAtPosition(bot.item,    Anchor::Center, {-155.f, -57.f});

    // right column: wide buttons
    auto deco   = flatButton("Auto Decorate",    166.f, this, menu_selector(SpryMenu::onDecorate));
    auto player = flatButton("Player Cosmetics", 166.f, this, menu_selector(SpryMenu::onPlayer));
    auto fc     = flatButton("Frame Counter",    166.f, this, menu_selector(SpryMenu::onFrameCounter));
    m_buttonMenu->addChildAtPosition(deco.item,   Anchor::Center, {120.f,  41.f});
    m_buttonMenu->addChildAtPosition(player.item, Anchor::Center, {120.f,   4.f});
    m_buttonMenu->addChildAtPosition(fc.item,     Anchor::Center, {120.f, -33.f});

    // Settings button (middle, bottom row)
    auto settings = flatButton("Settings", 90.f, this, menu_selector(SpryMenu::onSettings));
    m_buttonMenu->addChildAtPosition(settings.item, Anchor::Center, {-41.f, -57.f});

    for (auto b : {hacks.bg, cosmic.bg, bot.bg, deco.bg, player.bg, fc.bg, settings.bg}) m_btnBgs.push_back(b);
    this->applyOpacity();

    playSpryIntro(panel, title, {
        {hacks.item,  false},
        {cosmic.item, false},
        {bot.item,    false},
        {settings.item, false},
        {deco.item,   true},
        {player.item, true},
        {fc.item,     true},
    });

    // the panel fades in up to the saved transparency
    auto target = static_cast<GLubyte>(std::clamp(spry::g_menuOpacity, 10, 100) * 255 / 100);
    for (auto l : m_layers) {
        l->setOpacity(0);
        l->runAction(CCFadeTo::create(0.2f, target));
    }

    spry::bobAll(this);          // all the text goes up and down
    return true;
}

void SpryMenu::onCloseX(CCObject*) { this->keyBackClicked(); }
void SpryMenu::onSettings(CCObject*) { SettingsPopup::create()->show(); }

void SpryMenu::onHacks(CCObject*)  { HacksPopup::create()->show(); }
void SpryMenu::onBot(CCObject*)    { BotPopup::create()->show(); }
void SpryMenu::onCosmic(CCObject*) { CosmicPopup::create()->show(); }
void SpryMenu::onDecorate(CCObject*) { AutoDecoratePopup::create(nullptr)->show(); }
void SpryMenu::onPlayer(CCObject*) { PlayerCosmeticsPopup::create()->show(); }
void SpryMenu::onFrameCounter(CCObject*) { FrameCounterPopup::create()->show(); }

// ======================= SettingsPopup =======================

SettingsPopup* SettingsPopup::create() {
    auto ret = new SettingsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void SettingsPopup::setTransparency(int t) {
    t = std::clamp(t, 0, 90);
    spry::setMenuOpacity(100 - t);
    float f = static_cast<float>(t) / 90.f;
    m_barFill->setContentSize(CCSize(std::max(0.5f, BAR_W * f), 8.f));
    m_thumb->setPositionX(BAR_W * f - 5.f + 10.f);
    m_opLabel->setString(fmt::format("Menu Transparency: {}%", t).c_str());
    m_opLabel->limitLabelWidth(280.f, 0.5f, 0.2f);
    if (SpryMenu::s_current) SpryMenu::s_current->applyOpacity();      // live preview
}

bool SettingsPopup::init() {
    if (!Popup::init(320.f, 330.f)) return false;
    this->setTitle("Settings");
    redStyle(m_title, m_bgSprite);

    // ---- menu transparency + scroll bar ----
    m_opLabel = CCLabelBMFont::create("Menu Transparency: 0%", "bigFont.fnt");
    m_opLabel->setScale(0.5f);
    m_mainLayer->addChildAtPosition(m_opLabel, Anchor::Center, {0.f, 118.f});

    auto barBox = CCNode::create();
    barBox->setContentSize(CCSize(BAR_W + 20.f, 30.f));
    barBox->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto track = CCLayerColor::create(ccc4(40, 0, 0, 255), BAR_W, 8.f);
    track->setPosition(CCPoint(10.f, 11.f));
    barBox->addChild(track);
    m_barFill = CCLayerColor::create(ccc4(190, 20, 20, 255), BAR_W, 8.f);
    m_barFill->setPosition(CCPoint(10.f, 11.f));
    barBox->addChild(m_barFill);
    m_thumb = CCLayerColor::create(ccc4(255, 90, 90, 255), 10.f, 24.f);
    m_thumb->setPosition(CCPoint(5.f, 3.f));
    barBox->addChild(m_thumb);

    auto barArea = DragArea::create(CCSize(BAR_W + 20.f, 30.f));
    auto setFromX = [this](float x) {
        float f = std::clamp((x - 10.f) / BAR_W, 0.f, 1.f);
        this->setTransparency(static_cast<int>(std::round(f * 90.f)));
    };
    barArea->onBegin = [setFromX](CCPoint p) { setFromX(p.x); return true; };
    barArea->onMove = [setFromX](CCPoint p) { setFromX(p.x); };
    barBox->addChild(barArea);
    m_mainLayer->addChildAtPosition(barBox, Anchor::Center, {0.f, 92.f});
    this->setTransparency(100 - spry::g_menuOpacity);

    // ---- keystrokes on / off ----
    auto ks = spry::makeRedButton(spry::onoff("Keystrokes", spry::g_keystrokes).c_str(), 250.f, this, menu_selector(SettingsPopup::onKeystrokes));
    m_ksLabel = ks.label;
    m_buttonMenu->addChildAtPosition(ks.item, Anchor::Center, {0.f, 52.f});

    auto hint = CCLabelBMFont::create("Drag P1 / P2 to place them", "chatFont.fnt");
    hint->setScale(0.7f);
    hint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, 26.f});

    // ---- key position pad: a tiny copy of the screen ----
    auto pad = CCNode::create();
    pad->setContentSize(CCSize(PAD_W, PAD_H));
    pad->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto padLine = CCLayerColor::create(ccc4(140, 0, 0, 255), PAD_W + 4.f, PAD_H + 4.f);
    padLine->setPosition(CCPoint(-2.f, -2.f));
    pad->addChild(padLine);
    auto padBg = CCLayerColor::create(ccc4(20, 0, 0, 255), PAD_W, PAD_H);
    pad->addChild(padBg);

    for (int i = 0; i < 2; ++i) {
        auto key = CCNode::create();
        auto box = CCDrawNode::create();
        CCPoint sq[4] = {CCPoint(-9.f, -9.f), CCPoint(9.f, -9.f), CCPoint(9.f, 9.f), CCPoint(-9.f, 9.f)};
        box->drawPolygon(sq, 4, ccc4f(0.f, 0.f, 0.f, 0.f), 1.5f, ccc4f(1.f, 1.f, 1.f, 1.f));
        key->addChild(box);
        auto lbl = CCLabelBMFont::create(i == 0 ? "P1" : "P2", "bigFont.fnt");
        lbl->setScale(0.28f);
        key->addChild(lbl);
        CCPoint p = spry::keyPos(i);
        key->setPosition(CCPoint(p.x * PAD_W, p.y * PAD_H));
        pad->addChild(key, 2);
        m_keys[i] = key;
    }

    auto padArea = DragArea::create(CCSize(PAD_W, PAD_H));
    padArea->onBegin = [this](CCPoint p) {
        m_drag = -1;
        float best = 20.f;
        for (int i = 0; i < 2; ++i) {
            float d = ccpDistance(p, m_keys[i]->getPosition());
            if (d < best) { best = d; m_drag = i; }
        }
        if (m_drag >= 0) m_keys[m_drag]->setPosition(CCPoint(std::clamp(p.x, 9.f, PAD_W - 9.f), std::clamp(p.y, 9.f, PAD_H - 9.f)));
        return m_drag >= 0;
    };
    padArea->onMove = [this](CCPoint p) {
        if (m_drag < 0) return;
        m_keys[m_drag]->setPosition(CCPoint(std::clamp(p.x, 9.f, PAD_W - 9.f), std::clamp(p.y, 9.f, PAD_H - 9.f)));
    };
    padArea->onEnd = [this](CCPoint) {
        if (m_drag < 0) return;
        auto pos = m_keys[m_drag]->getPosition();
        spry::setKeyPos(m_drag, pos.x / PAD_W, pos.y / PAD_H);
        m_drag = -1;
    };
    pad->addChild(padArea, 3);
    m_mainLayer->addChildAtPosition(pad, Anchor::Center, {0.f, -52.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void SettingsPopup::onKeystrokes(CCObject*) {
    spry::setKeystrokes(!spry::g_keystrokes);
    m_ksLabel->setString(spry::onoff("Keystrokes", spry::g_keystrokes).c_str());
}

// ======================= HacksPopup =======================

HacksPopup* HacksPopup::create() {
    auto ret = new HacksPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool HacksPopup::init() {
    if (!Popup::init(280.f, 230.f)) return false;
    this->setTitle("Hacks");
    redStyle(m_title, m_bgSprite);

    auto noclip = spry::makeRedButton(spry::onoff("Noclip", spry::g_noclip).c_str(), 230.f, this, menu_selector(HacksPopup::onNoclip));
    m_noclipLabel = noclip.label;
    m_buttonMenu->addChildAtPosition(noclip.item, Anchor::Center, {0.f, 50.f});

    auto speed = spry::makeRedButton(spry::onoff("Speedhack", spry::g_speedOn).c_str(), 230.f, this, menu_selector(HacksPopup::onSpeedToggle));
    m_speedLabel = speed.label;
    m_buttonMenu->addChildAtPosition(speed.item, Anchor::Center, {0.f, 10.f});

    auto lbl = CCLabelBMFont::create("Speed:", "bigFont.fnt");
    lbl->setScale(0.6f);
    m_mainLayer->addChildAtPosition(lbl, Anchor::Center, {-85.f, -32.f});

    auto input = TextInput::create(120.f, "Speed", "bigFont.fnt");
    input->setFilter("0123456789.");
    input->setMaxCharCount(7);
    input->setString(fmt::format("{:g}", spry::g_speed), false);
    input->setCallback([](std::string const& text) {
        if (text.empty()) return;
        float v = std::strtof(text.c_str(), nullptr);
        if (v > 0.f) spry::setSpeed(v);
    });
    m_mainLayer->addChildAtPosition(input, Anchor::Center, {35.f, -32.f});

    auto hint = CCLabelBMFont::create("Any speed from 0.01 to 100", "chatFont.fnt");
    hint->setScale(0.7f);
    hint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, -65.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void HacksPopup::onNoclip(CCObject*) {
    spry::setNoclip(!spry::g_noclip);
    m_noclipLabel->setString(spry::onoff("Noclip", spry::g_noclip).c_str());
}

void HacksPopup::onSpeedToggle(CCObject*) {
    spry::setSpeedOn(!spry::g_speedOn);
    m_speedLabel->setString(spry::onoff("Speedhack", spry::g_speedOn).c_str());
}

// ======================= BotPopup =======================

BotPopup* BotPopup::create() {
    auto ret = new BotPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool BotPopup::init() {
    if (!Popup::init(300.f, 230.f)) return false;
    this->setTitle("Bot");
    redStyle(m_title, m_bgSprite);

    // the bar: click it to see your last recorded bot
    auto bar = spry::makeRedButton(spry::bot::summary().c_str(), 270.f, this, menu_selector(BotPopup::onBar), spry::BRIGHT_RED);
    m_barLabel = bar.label;
    m_buttonMenu->addChildAtPosition(bar.item, Anchor::Center, {0.f, 60.f});

    auto rec = spry::makeRedButton("Record", 86.f, this, menu_selector(BotPopup::onRecord));
    auto done = spry::makeRedButton("Done", 86.f, this, menu_selector(BotPopup::onDone));
    auto play = spry::makeRedButton("Play", 86.f, this, menu_selector(BotPopup::onPlay));
    m_buttonMenu->addChildAtPosition(rec.item, Anchor::Center, {-93.f, 15.f});
    m_buttonMenu->addChildAtPosition(done.item, Anchor::Center, {0.f, 15.f});
    m_buttonMenu->addChildAtPosition(play.item, Anchor::Center, {93.f, 15.f});

    m_status = CCLabelBMFont::create("Press Record, play a level, then Done.", "bigFont.fnt");
    m_status->setScale(0.4f);
    m_status->limitLabelWidth(270.f, 0.4f, 0.2f);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0.f, -30.f});

    m_mode = CCLabelBMFont::create("", "goldFont.fnt");
    m_mode->setScale(0.5f);
    m_mainLayer->addChildAtPosition(m_mode, Anchor::Center, {0.f, -65.f});

    this->refresh();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void BotPopup::refresh() {
    m_barLabel->setString(spry::bot::summary().c_str());
    m_barLabel->limitLabelWidth(256.f, 0.55f, 0.2f);
    char const* names[] = {"Idle", "Recording", "Playing"};
    m_mode->setString((std::string("Mode: ") + names[static_cast<int>(spry::bot::mode())]).c_str());
}

void BotPopup::setStatus(std::string const& msg) {
    m_status->setString(msg.c_str());
    m_status->limitLabelWidth(270.f, 0.4f, 0.2f);
    this->refresh();
}

void BotPopup::onBar(CCObject*) {
    FLAlertLayer::create("Last Bot", spry::bot::details(), "OK")->show();
}

void BotPopup::onRecord(CCObject*) { this->setStatus(spry::bot::armRecord()); }
void BotPopup::onDone(CCObject*)   { this->setStatus(spry::bot::done()); }
void BotPopup::onPlay(CCObject*)   { this->setStatus(spry::bot::armPlay()); }

// ======================= CosmicPopup =======================

CosmicPopup* CosmicPopup::create() {
    auto ret = new CosmicPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool CosmicPopup::init() {
    if (!Popup::init(280.f, 260.f)) return false;
    this->setTitle("Cosmic");
    redStyle(m_title, m_bgSprite);

    auto part = spry::makeRedButton(spry::onoff("No Particles", spry::g_noParticles).c_str(), 230.f, this, menu_selector(CosmicPopup::onParticles));
    m_partLabel = part.label;
    m_buttonMenu->addChildAtPosition(part.item, Anchor::Center, {0.f, 75.f});

    auto rb = spry::makeRedButton(spry::onoff("Rainbow Icons", spry::g_rainbow).c_str(), 230.f, this, menu_selector(CosmicPopup::onRainbow));
    m_rainbowLabel = rb.label;
    m_buttonMenu->addChildAtPosition(rb.item, Anchor::Center, {0.f, 35.f});

    // button opacity: type any number from 1 to 100
    auto lbl = CCLabelBMFont::create("Button Opacity:", "bigFont.fnt");
    lbl->setScale(0.42f);
    m_mainLayer->addChildAtPosition(lbl, Anchor::Center, {-62.f, -8.f});

    auto input = TextInput::create(80.f, "100", "bigFont.fnt");
    input->setFilter("0123456789");
    input->setMaxCharCount(3);
    input->setString(std::to_string(spry::g_fabOpacity), false);
    input->setCallback([](std::string const& text) {
        if (text.empty()) return;
        int v = std::atoi(text.c_str());
        if (v > 0) spry::setFabOpacity(v);
    });
    m_mainLayer->addChildAtPosition(input, Anchor::Center, {75.f, -8.f});

    auto hint = CCLabelBMFont::create("Opacity of the round S button (1-100)", "chatFont.fnt");
    hint->setScale(0.7f);
    hint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, -34.f});

    auto reset = spry::makeRedButton("Reset Button Position", 230.f, this, menu_selector(CosmicPopup::onResetButton), spry::OFF_GRAY);
    m_buttonMenu->addChildAtPosition(reset.item, Anchor::Center, {0.f, -72.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void CosmicPopup::onParticles(CCObject*) {
    spry::setNoParticles(!spry::g_noParticles);
    m_partLabel->setString(spry::onoff("No Particles", spry::g_noParticles).c_str());
}

void CosmicPopup::onRainbow(CCObject*) {
    spry::setRainbow(!spry::g_rainbow);
    m_rainbowLabel->setString(spry::onoff("Rainbow Icons", spry::g_rainbow).c_str());
}

void CosmicPopup::onResetButton(CCObject*) {
    spry::g_fabReset = true;
}

// ======================= FrameCounterPopup =======================

FrameCounterPopup* FrameCounterPopup::create() {
    auto ret = new FrameCounterPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool FrameCounterPopup::init() {
    if (!Popup::init(300.f, 255.f)) return false;
    this->setTitle("Frame Counter");
    redStyle(m_title, m_bgSprite);

    auto on = spry::makeRedButton(spry::frameCounterText().c_str(), 260.f, this, menu_selector(FrameCounterPopup::onToggle), spry::BRIGHT_RED);
    m_onLabel = on.label;
    m_buttonMenu->addChildAtPosition(on.item, Anchor::Center, {0.f, 82.f});

    auto hint = CCLabelBMFont::create("Tap a frame to place a circle on it.\nClicks on a circled frame ding.", "chatFont.fnt");
    hint->setScale(0.75f);
    hint->setColor({255, 210, 210});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, 50.f});

    int mask = spry::dingMask();
    for (int idx = 0; idx < 7; ++idx) {
        int col = idx < 4 ? 0 : 1;
        int row = idx < 4 ? idx : idx - 4;
        float x = col == 0 ? -75.f : 75.f;
        float y = 12.f - row * 36.f;

        auto base = spry::bucketColor(idx);
        ccColor3B dim = {static_cast<GLubyte>(base.r * 0.72f), static_cast<GLubyte>(base.g * 0.72f), static_cast<GLubyte>(base.b * 0.72f)};
        auto b = spry::makeRedButton(spry::bucketName(idx), 125.f, this, menu_selector(FrameCounterPopup::onRow), dim);
        b.item->setTag(idx);
        m_buttonMenu->addChildAtPosition(b.item, Anchor::Center, {x, y});

        auto dot = CCDrawNode::create();
        spry::drawRing(dot, 8.f, 2.f, spry::dingOrange());     // same hollow orange ring as the HUD
        dot->setPosition(CCPoint(125.f - 18.f, 16.f));
        dot->setVisible(((mask >> idx) & 1) != 0);
        b.bg->addChild(dot);
        m_dots[idx] = dot;
    }
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void FrameCounterPopup::onToggle(CCObject*) {
    spry::setFrameCounter(!spry::frameCounterOn());
    m_onLabel->setString(spry::frameCounterText().c_str());
}

void FrameCounterPopup::onRow(CCObject* sender) {
    int idx = static_cast<CCNode*>(sender)->getTag();
    if (idx < 0 || idx > 6) return;
    int mask = spry::dingMask() ^ (1 << idx);
    spry::setDingMask(mask);
    m_dots[idx]->setVisible(((mask >> idx) & 1) != 0);
}

// ======================= PlayerCosmeticsPopup =======================

PlayerCosmeticsPopup* PlayerCosmeticsPopup::create() {
    auto ret = new PlayerCosmeticsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PlayerCosmeticsPopup::init() {
    if (!Popup::init(300.f, 270.f)) return false;
    this->setTitle("Player Cosmetics");
    redStyle(m_title, m_bgSprite);

    auto add = spry::makeRedButton("Add Player Stuff", 250.f, this, menu_selector(PlayerCosmeticsPopup::onAdd), spry::BRIGHT_RED);
    m_buttonMenu->addChildAtPosition(add.item, Anchor::Center, {0.f, 80.f});

    for (int i = 0; i < spry::cosmetics::COUNT; ++i) {
        auto b = spry::makeRedButton(spry::cosmetics::name(i), 62.f, this, menu_selector(PlayerCosmeticsPopup::onCat));
        b.item->setTag(i);
        m_catItems[i] = b.item;
        m_catBG[i] = b.bg;
        float x, y;
        if (i < 4) { x = -99.f + 66.f * i; y = 42.f; }
        else       { x = -99.f + 66.f * (i - 4); y = 6.f; }   // 4 + 4 now that Spider is added
        m_buttonMenu->addChildAtPosition(b.item, Anchor::Center, {x, y});
    }

    auto drag = spry::makeRedButton("Drag PNG file from storage", 250.f, this, menu_selector(PlayerCosmeticsPopup::onPick), spry::BRIGHT_RED);
    m_dragItem = drag.item;
    m_buttonMenu->addChildAtPosition(drag.item, Anchor::Center, {0.f, -34.f});

    auto rem = spry::makeRedButton("Remove custom PNG", 200.f, this, menu_selector(PlayerCosmeticsPopup::onRemove), spry::OFF_GRAY);
    m_removeItem = rem.item;
    m_buttonMenu->addChildAtPosition(rem.item, Anchor::Center, {0.f, -72.f});

    m_status = CCLabelBMFont::create("Tap Add Player Stuff to begin.", "bigFont.fnt");
    m_status->setScale(0.38f);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0.f, -106.f});

    this->refresh();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void PlayerCosmeticsPopup::refresh() {
    for (int i = 0; i < spry::cosmetics::COUNT; ++i) {
        m_catItems[i]->setVisible(m_open);
        m_catItems[i]->setEnabled(m_open);
        m_catBG[i]->setColor(i == m_cat ? spry::BRIGHT_RED : spry::OFF_GRAY);
    }
    bool act = m_open && m_cat >= 0;
    m_dragItem->setVisible(act);
    m_dragItem->setEnabled(act);
    m_removeItem->setVisible(act);
    m_removeItem->setEnabled(act);
}

void PlayerCosmeticsPopup::setStatus(std::string const& msg, bool ok) {
    m_status->setString(msg.c_str());
    m_status->limitLabelWidth(270.f, 0.38f, 0.2f);
    m_status->setColor(ok ? ccColor3B{120, 255, 120} : ccColor3B{255, 255, 255});
}

void PlayerCosmeticsPopup::onAdd(CCObject*) {
    m_open = !m_open;
    if (m_open) this->setStatus("Pick what you want to change.", false);
    this->refresh();
}

void PlayerCosmeticsPopup::onCat(CCObject* sender) {
    m_cat = static_cast<CCNode*>(sender)->getTag();
    bool has = spry::cosmetics::texture(m_cat) != nullptr;
    this->setStatus(std::string(spry::cosmetics::name(m_cat)) + (has ? ": custom PNG is set" : ": no custom PNG yet"), false);
    this->refresh();
}

void PlayerCosmeticsPopup::onPick(CCObject*) {
    if (m_cat < 0) return;
    Ref<PlayerCosmeticsPopup> self = this;
    spry::cosmetics::pickPng(m_cat, [self](std::string msg, bool ok) {
        self->setStatus(msg, ok);
    });
}

void PlayerCosmeticsPopup::onRemove(CCObject*) {
    if (m_cat < 0) return;
    spry::cosmetics::clear(m_cat);
    this->setStatus(std::string(spry::cosmetics::name(m_cat)) + " reset to your normal icon.", true);
}

// ======================= AutoDecoratePopup =======================

AutoDecoratePopup* AutoDecoratePopup::create(GJGameLevel* preselected) {
    auto ret = new AutoDecoratePopup();
    if (ret->init(preselected)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool AutoDecoratePopup::init(GJGameLevel* preselected) {
    if (!Popup::init(320.f, 240.f)) return false;
    this->setTitle("Auto Decorate");
    redStyle(m_title, m_bgSprite);

    if (preselected) {
        auto arr = LocalLevelManager::sharedState()->m_localLevels;
        if (arr) {
            for (unsigned i = 0; i < arr->count(); ++i) {
                if (arr->objectAtIndex(i) == preselected) { m_index = static_cast<int>(i); break; }
            }
        }
    }

    auto prev = spry::makeRedButton("<", 40.f, this, menu_selector(AutoDecoratePopup::onPrev));
    auto next = spry::makeRedButton(">", 40.f, this, menu_selector(AutoDecoratePopup::onNext));
    m_buttonMenu->addChildAtPosition(prev.item, Anchor::Center, {-125.f, 68.f});
    m_buttonMenu->addChildAtPosition(next.item, Anchor::Center, {125.f, 68.f});

    m_levelLabel = CCLabelBMFont::create("", "goldFont.fnt");
    m_mainLayer->addChildAtPosition(m_levelLabel, Anchor::Center, {0.f, 68.f});

    char const* names[3] = {"Neon", "Horror", "Modern"};
    for (int i = 0; i < 3; ++i) {
        auto btn = spry::makeRedButton(names[i], 90.f, this, menu_selector(AutoDecoratePopup::onStyle));
        btn.item->setTag(i);
        m_styleBG[i] = btn.bg;
        m_buttonMenu->addChildAtPosition(btn.item, Anchor::Center, {-97.f + 97.f * i, 25.f});
    }

    auto deco = spry::makeRedButton("Decorate Level", 190.f, this, menu_selector(AutoDecoratePopup::onDecorate), spry::BRIGHT_RED);
    m_buttonMenu->addChildAtPosition(deco.item, Anchor::Center, {0.f, -20.f});

    auto undo = spry::makeRedButton("Undo Last Decorate", 190.f, this, menu_selector(AutoDecoratePopup::onUndo), spry::OFF_GRAY);
    m_buttonMenu->addChildAtPosition(undo.item, Anchor::Center, {0.f, -60.f});

    m_status = CCLabelBMFont::create("", "bigFont.fnt");
    m_status->setScale(0.4f);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0.f, -97.f});

    this->refresh();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

GJGameLevel* AutoDecoratePopup::current() {
    auto arr = LocalLevelManager::sharedState()->m_localLevels;
    if (!arr || arr->count() == 0) return nullptr;
    m_index = std::clamp(m_index, 0, static_cast<int>(arr->count()) - 1);
    return static_cast<GJGameLevel*>(arr->objectAtIndex(m_index));
}

void AutoDecoratePopup::refresh() {
    auto level = this->current();
    std::string name = level ? std::string(level->m_levelName) : "No levels yet";
    m_levelLabel->setString(name.c_str());
    m_levelLabel->limitLabelWidth(180.f, 0.7f, 0.25f);

    for (int i = 0; i < 3; ++i) {
        m_styleBG[i]->setColor(i == static_cast<int>(m_style) ? spry::BRIGHT_RED : spry::OFF_GRAY);
    }
}

void AutoDecoratePopup::setStatus(std::string const& msg, bool ok) {
    m_status->setString(msg.c_str());
    m_status->setColor(ok ? ccColor3B{120, 255, 120} : ccColor3B{255, 200, 120});
}

void AutoDecoratePopup::onPrev(CCObject*) {
    auto arr = LocalLevelManager::sharedState()->m_localLevels;
    if (!arr || arr->count() == 0) return;
    m_index = (m_index - 1 + static_cast<int>(arr->count())) % static_cast<int>(arr->count());
    this->refresh();
}

void AutoDecoratePopup::onNext(CCObject*) {
    auto arr = LocalLevelManager::sharedState()->m_localLevels;
    if (!arr || arr->count() == 0) return;
    m_index = (m_index + 1) % static_cast<int>(arr->count());
    this->refresh();
}

void AutoDecoratePopup::onStyle(CCObject* sender) {
    m_style = static_cast<spry::Style>(static_cast<CCNode*>(sender)->getTag());
    this->refresh();
}

void AutoDecoratePopup::onDecorate(CCObject*) {
    auto res = spry::decorate(this->current(), m_style);
    this->setStatus(res.message, res.ok);
}

void AutoDecoratePopup::onUndo(CCObject*) {
    auto res = spry::undoDecorate(this->current());
    this->setStatus(res.message, res.ok);
}
