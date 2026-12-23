#include "Popups.hpp"
#include "Levels.hpp"
#include "Fx.hpp"
#include "Sounds.hpp"
#include "Bot.hpp"
#include "Cosmetics.hpp"
#include <algorithm>
#include <vector>
#include <functional>

// ======================= SpryPopup: random enter / exit effects =======================

void SpryPopup::show() {
    m_noElasticity = true;                               // our effects replace the default pop
    Popup::show();
    // The stock X is a geode::Button (no way to change what it does), so a normal GD close button takes its
    // place: it plays the exit effect and then closes. (The main Spry menu hides the stock X and has its own.)
    // The new X goes INTO the button menu (only a menu receives taps), at the exact spot of the stock X.
    if (m_closeBtn && m_closeBtn->isVisible() && m_closeBtn->getParent() && m_buttonMenu) {
        auto spr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        auto btn = CCMenuItemSpriteExtra::create(spr, nullptr, this, menu_selector(SpryPopup::onCloseFx));
        CCPoint world = m_closeBtn->getParent()->convertToWorldSpace(m_closeBtn->getPosition());
        btn->setPosition(m_buttonMenu->convertToNodeSpace(world));
        m_buttonMenu->addChild(btn, 100);
        m_closeBtn->setVisible(false);
    }
    if (spry::g_menuFx && !m_customEnter) spry::fx::playEnter(m_mainLayer, m_buttonMenu, m_bgSprite);

    // safety: the buttons can always be tapped, also right after the effect
    if (m_buttonMenu) m_buttonMenu->setEnabled(true);
    m_mainLayer->runAction(CCSequence::create(
        CCDelayTime::create(1.2f),
        CCCallFunc::create(this, callfunc_selector(SpryPopup::unlockMenu)),
        nullptr));
}

void SpryPopup::unlockMenu() {
    if (!m_closing && m_buttonMenu) m_buttonMenu->setEnabled(true);
}

void SpryPopup::onCloseFx(CCObject*) { this->keyBackClicked(); }

void SpryPopup::keyBackClicked() {
    if (m_closing) return;
    if (!spry::g_menuFx || !m_mainLayer) {
        Popup::keyBackClicked();
        return;
    }
    m_closing = true;
    if (m_buttonMenu) m_buttonMenu->setEnabled(false);   // no more taps while it blows up
    float t = spry::fx::playExit(m_mainLayer, m_buttonMenu, m_bgSprite);
    this->scheduleOnce(schedule_selector(SpryPopup::finishCloseTick), t);
}

void SpryPopup::finishCloseTick(float) { this->finishClose(); }

void SpryPopup::finishClose() {
    Ref<SpryPopup> self(this);                       // keeps it alive for the checks below
    Popup::keyBackClicked();
    if (self->getParent()) {                         // still there? remove it ourselves so it always closes
        self->setKeypadEnabled(false);
        self->setTouchEnabled(false);
        self->removeFromParentAndCleanup(true);
    }
}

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
    ccColor3B const BTN_FILL     {200, 25, 25};      // bright red buttons in the main menu
    ccColor3B const BTN_TEXT     {255, 235, 235};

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

// a horizontal bar you drag; returns a function that moves the thumb to 0..1
std::function<void(float)> addBar(CCNode* parent, CCPoint pos, float w, std::function<void(float)> onChange) {
    auto box = CCNode::create();
    box->setContentSize(CCSize(w + 20.f, 30.f));
    box->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto track = CCLayerColor::create(ccc4(40, 0, 0, 255), w, 8.f);
    track->setPosition(CCPoint(10.f, 11.f));
    box->addChild(track);
    auto fill = CCLayerColor::create(ccc4(190, 20, 20, 255), w, 8.f);
    fill->setPosition(CCPoint(10.f, 11.f));
    box->addChild(fill);
    auto thumb = CCLayerColor::create(ccc4(255, 90, 90, 255), 10.f, 24.f);
    thumb->setPosition(CCPoint(5.f, 3.f));
    box->addChild(thumb);

    auto setter = [fill, thumb, w](float f) {
        f = std::clamp(f, 0.f, 1.f);
        fill->setContentSize(CCSize(std::max(0.5f, w * f), 8.f));
        thumb->setPositionX(10.f + w * f - 5.f);
    };

    auto area = DragArea::create(CCSize(w + 20.f, 30.f));
    auto fromX = [setter, onChange, w](float x) {
        float f = std::clamp((x - 10.f) / w, 0.f, 1.f);
        setter(f);
        onChange(f);
    };
    area->onBegin = [fromX](CCPoint p) { fromX(p.x); return true; };
    area->onMove = [fromX](CCPoint p) { fromX(p.x); };
    box->addChild(area);

    parent->addChildAtPosition(box, Anchor::Center, pos);
    return setter;
}

// a round red button with a little pencil drawn on it
CCNode* makePencilIcon() {
    auto icon = CCNode::create();
    icon->setContentSize(CCSize(30.f, 30.f));
    icon->setAnchorPoint(CCPoint(0.5f, 0.5f));

    auto bg = CCDrawNode::create();
    bg->drawDot(CCPoint(15.f, 15.f), 15.f, ccc4f(0.45f, 0.03f, 0.05f, 1.f));
    bg->drawDot(CCPoint(15.f, 15.f), 13.5f, ccc4f(0.86f, 0.10f, 0.13f, 1.f));
    icon->addChild(bg);

    auto pen = CCDrawNode::create();
    auto poly = [&](std::vector<CCPoint> pts, ccColor4F col) {
        pen->drawPolygon(pts.data(), static_cast<unsigned int>(pts.size()), col, 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
    };
    poly({CCPoint(-6.f, -3.f), CCPoint(8.f, -3.f), CCPoint(8.f, 3.f), CCPoint(-6.f, 3.f)}, ccc4f(1.f, 0.78f, 0.20f, 1.f));    // body
    poly({CCPoint(-6.f, -3.f), CCPoint(-6.f, 3.f), CCPoint(-13.f, 0.f)}, ccc4f(0.95f, 0.80f, 0.60f, 1.f));                    // wood tip
    poly({CCPoint(-11.2f, -1.1f), CCPoint(-11.2f, 1.1f), CCPoint(-13.f, 0.f)}, ccc4f(0.15f, 0.15f, 0.15f, 1.f));              // lead
    poly({CCPoint(8.f, -3.f), CCPoint(10.f, -3.f), CCPoint(10.f, 3.f), CCPoint(8.f, 3.f)}, ccc4f(0.80f, 0.80f, 0.80f, 1.f));  // band
    poly({CCPoint(10.f, -3.f), CCPoint(13.f, -3.f), CCPoint(13.f, 3.f), CCPoint(10.f, 3.f)}, ccc4f(0.95f, 0.50f, 0.55f, 1.f)); // eraser
    pen->setPosition(CCPoint(15.f, 15.f));
    pen->setRotation(-45.f);                // tip points to the bottom-left
    icon->addChild(pen);
    return icon;
}

// a round red button with a little gear drawn on it
CCNode* makeGearIcon() {
    auto icon = CCNode::create();
    icon->setContentSize(CCSize(28.f, 28.f));
    icon->setAnchorPoint(CCPoint(0.5f, 0.5f));

    auto bg = CCDrawNode::create();
    bg->drawDot(CCPoint(14.f, 14.f), 14.f, ccc4f(0.45f, 0.03f, 0.05f, 1.f));
    bg->drawDot(CCPoint(14.f, 14.f), 12.5f, ccc4f(0.86f, 0.10f, 0.13f, 1.f));
    icon->addChild(bg);

    auto gear = CCDrawNode::create();
    std::vector<CCPoint> pts;
    for (int i = 0; i < 32; ++i) {                      // 8 teeth: two points out, two points in
        float a = 6.2831853f * static_cast<float>(i) / 32.f;
        float r = (i % 4 < 2) ? 9.5f : 7.2f;
        pts.push_back(CCPoint(std::cos(a) * r, std::sin(a) * r));
    }
    gear->drawPolygon(pts.data(), 32, ccc4f(0.95f, 0.95f, 0.95f, 1.f), 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
    gear->drawDot(CCPoint(0.f, 0.f), 3.2f, ccc4f(0.55f, 0.05f, 0.07f, 1.f));
    gear->setPosition(CCPoint(14.f, 14.f));
    icon->addChild(gear);
    return icon;
}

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

    // Creator button (middle, above Settings)
    auto creator = flatButton("Creator", 90.f, this, menu_selector(SpryMenu::onCreator));
    m_buttonMenu->addChildAtPosition(creator.item, Anchor::Center, {-41.f, -8.f});

    // Levels button (middle, top)
    auto levels = flatButton("Levels", 90.f, this, menu_selector(SpryMenu::onLevels));
    m_buttonMenu->addChildAtPosition(levels.item, Anchor::Center, {-41.f, 41.f});

    for (auto b : {hacks.bg, cosmic.bg, bot.bg, deco.bg, player.bg, fc.bg, settings.bg, creator.bg, levels.bg}) m_btnBgs.push_back(b);
    this->applyOpacity();

    // Sometimes the original "flip in" intro, otherwise one of the random enter effects (played in show())
    if (!spry::g_menuFx || spry::fx::pickClassic()) {
        m_customEnter = true;
        playSpryIntro(panel, title, {
            {hacks.item,  false},
            {cosmic.item, false},
            {bot.item,    false},
            {settings.item, false},
            {creator.item, false},
            {levels.item, false},
            {deco.item,   true},
            {player.item, true},
            {fc.item,     true},
        });
    }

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
void SpryMenu::onCreator(CCObject*) { CreatorPopup::create()->show(); }
void SpryMenu::onLevels(CCObject*) { LevelsPopup::create()->show(); }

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
    if (!Popup::init(480.f, 300.f)) return false;      // fits on the screen (the old 330 was cut off)
    this->setTitle("Settings");
    redStyle(m_title, m_bgSprite);

    // ---- menu transparency + scroll bar ----
    m_opLabel = CCLabelBMFont::create("Menu Transparency: 0%", "bigFont.fnt");
    m_opLabel->setScale(0.5f);
    m_mainLayer->addChildAtPosition(m_opLabel, Anchor::Center, {-80.f, 118.f});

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
    m_mainLayer->addChildAtPosition(barBox, Anchor::Center, {-80.f, 92.f});
    this->setTransparency(100 - spry::g_menuOpacity);

    // ---- keystrokes on / off ----
    auto ks = spry::makeRedButton(spry::onoff("Keystrokes", spry::g_keystrokes).c_str(), 250.f, this, menu_selector(SettingsPopup::onKeystrokes));
    m_ksLabel = ks.label;
    m_buttonMenu->addChildAtPosition(ks.item, Anchor::Center, {-80.f, 52.f});

    auto hint = CCLabelBMFont::create("Drag P1 / P2 to place them", "chatFont.fnt");
    hint->setScale(0.7f);
    hint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {-80.f, 26.f});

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
    m_mainLayer->addChildAtPosition(pad, Anchor::Center, {-80.f, -52.f});

    // ---- right column: click sounds, performance, menu effects ----
    constexpr float RX = 165.f;
    auto snd = spry::makeRedButton("Custom Click Sounds", 150.f, this, menu_selector(SettingsPopup::onSounds), spry::BRIGHT_RED);
    m_buttonMenu->addChildAtPosition(snd.item, Anchor::Center, {RX, 80.f});

    auto perf = spry::makeRedButton(spry::onoff("Performance Boost", spry::g_perfBoost).c_str(), 112.f, this, menu_selector(SettingsPopup::onPerf));
    m_perfLabel = perf.label;
    m_buttonMenu->addChildAtPosition(perf.item, Anchor::Center, {RX - 19.f, 30.f});
    auto gear = CCMenuItemSpriteExtra::create(makeGearIcon(), nullptr, this, menu_selector(SettingsPopup::onPerfGear));
    m_buttonMenu->addChildAtPosition(gear, Anchor::Center, {RX + 55.f, 30.f});
    auto perfHint = CCLabelBMFont::create("More FPS, lighter particles", "chatFont.fnt");
    perfHint->setScale(0.65f);
    perfHint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(perfHint, Anchor::Center, {RX, 6.f});

    auto fx = spry::makeRedButton(spry::onoff("Menu Effects", spry::g_menuFx).c_str(), 150.f, this, menu_selector(SettingsPopup::onFx));
    m_fxLabel = fx.label;
    m_buttonMenu->addChildAtPosition(fx.item, Anchor::Center, {RX, -34.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void SettingsPopup::onSounds(CCObject*) { ClickSoundsPopup::create()->show(); }

void SettingsPopup::onPerf(CCObject*) {
    spry::setPerfBoost(!spry::g_perfBoost);
    m_perfLabel->setString(spry::onoff("Performance Boost", spry::g_perfBoost).c_str());
    if (spry::g_perfBoost) {
        spry::applyPerf();
        Notification::create(fmt::format("Performance Boost on: {} FPS", spry::g_perfFps).c_str(), NotificationIcon::Success)->show();
    } else {
        Notification::create("Performance Boost off. Restart the game for your normal FPS limit.", NotificationIcon::Info)->show();
    }
}

void SettingsPopup::onPerfGear(CCObject*) {
    ValuePopup::create("FPS Limit", 30, 360, spry::g_perfFps, " FPS", [](int v) {
        spry::setPerfFps(v);
        spry::applyPerf();
    })->show();
}

void SettingsPopup::onFx(CCObject*) {
    spry::setMenuFx(!spry::g_menuFx);
    m_fxLabel->setString(spry::onoff("Menu Effects", spry::g_menuFx).c_str());
}

void SettingsPopup::onKeystrokes(CCObject*) {
    spry::setKeystrokes(!spry::g_keystrokes);
    m_ksLabel->setString(spry::onoff("Keystrokes", spry::g_keystrokes).c_str());
}

// ======================= CreatorPopup =======================

CreatorPopup* CreatorPopup::create() {
    auto ret = new CreatorPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool CreatorPopup::init() {
    if (!Popup::init(280.f, 230.f)) return false;
    this->setTitle("Creator");
    redStyle(m_title, m_bgSprite);

    auto verify = spry::makeRedButton(spry::onoff("Verify Hack", spry::g_verifyHack).c_str(), 230.f, this, menu_selector(CreatorPopup::onVerify));
    m_verifyLabel = verify.label;
    m_buttonMenu->addChildAtPosition(verify.item, Anchor::Center, {0.f, 52.f});

    auto zoom = spry::makeRedButton(spry::onoff("No Zoom Limit", spry::g_noZoomLimit).c_str(), 230.f, this, menu_selector(CreatorPopup::onZoom));
    m_zoomLabel = zoom.label;
    m_buttonMenu->addChildAtPosition(zoom.item, Anchor::Center, {0.f, 14.f});

    auto trail = spry::makeRedButton(spry::onoff("Smooth Editor Trail", spry::g_smoothTrails).c_str(), 230.f, this, menu_selector(CreatorPopup::onTrail));
    m_trailLabel = trail.label;
    m_buttonMenu->addChildAtPosition(trail.item, Anchor::Center, {0.f, -24.f});

    auto hint = CCLabelBMFont::create("These work inside the level editor", "chatFont.fnt");
    hint->setScale(0.7f);
    hint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, -60.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void CreatorPopup::onVerify(CCObject*) {
    spry::setVerifyHack(!spry::g_verifyHack);
    m_verifyLabel->setString(spry::onoff("Verify Hack", spry::g_verifyHack).c_str());
}
void CreatorPopup::onZoom(CCObject*) {
    spry::setNoZoomLimit(!spry::g_noZoomLimit);
    m_zoomLabel->setString(spry::onoff("No Zoom Limit", spry::g_noZoomLimit).c_str());
}
void CreatorPopup::onTrail(CCObject*) {
    spry::setSmoothTrails(!spry::g_smoothTrails);
    m_trailLabel->setString(spry::onoff("Smooth Editor Trail", spry::g_smoothTrails).c_str());
}

// ======================= ColorPopup =======================

namespace {
    ccColor3B const COLOR_PRESETS[8] = {
        {0, 0, 0}, {28, 0, 0}, {70, 70, 70}, {255, 255, 255},
        {30, 255, 30}, {10, 25, 100}, {70, 0, 100}, {255, 140, 0},
    };
}

ColorPopup* ColorPopup::create(ccColor3B start, std::function<void(ccColor3B)> cb) {
    auto ret = new ColorPopup();
    if (ret->init(start, std::move(cb))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ColorPopup::init(ccColor3B start, std::function<void(ccColor3B)> cb) {
    if (!Popup::init(320.f, 300.f)) return false;
    m_col = start;
    m_cb = std::move(cb);
    this->setTitle("Background Color");
    redStyle(m_title, m_bgSprite);

    // big swatch + hex code
    auto sw = CCNode::create();
    sw->setContentSize(CCSize(120.f, 50.f));
    sw->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto swLine = CCLayerColor::create(ccc4(140, 0, 0, 255), 124.f, 54.f);
    swLine->setPosition(CCPoint(-2.f, -2.f));
    sw->addChild(swLine);
    m_swatch = CCLayerColor::create(ccc4(255, 255, 255, 255), 120.f, 50.f);
    sw->addChild(m_swatch);
    m_mainLayer->addChildAtPosition(sw, Anchor::Center, {0.f, 92.f});

    m_hex = CCLabelBMFont::create("#000000", "bigFont.fnt");
    m_hex->setScale(0.4f);
    m_mainLayer->addChildAtPosition(m_hex, Anchor::Center, {0.f, 60.f});

    // red / green / blue bars
    char const* names[3] = {"Red", "Green", "Blue"};
    float labelY[3] = {34.f, 0.f, -34.f};
    float barY[3] = {18.f, -16.f, -50.f};
    for (int i = 0; i < 3; ++i) {
        auto lb = CCLabelBMFont::create("", "bigFont.fnt");
        lb->setScale(0.38f);
        lb->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_mainLayer->addChildAtPosition(lb, Anchor::Center, {-108.f, labelY[i]});
        m_lbl[i] = lb;
        (void)names;
        m_setBar[i] = addBar(m_mainLayer, {0.f, barY[i]}, 220.f, [this, i](float f) {
            GLubyte v = static_cast<GLubyte>(std::round(f * 255.f));
            if (i == 0) m_col.r = v; else if (i == 1) m_col.g = v; else m_col.b = v;
            this->apply();
        });
    }

    // presets: black, dark red, gray, white, green (chroma), blue, purple, orange
    for (int i = 0; i < 8; ++i) {
        auto box = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
        box->setContentSize({26.f, 26.f});
        box->setColor(COLOR_PRESETS[i]);
        auto item = CCMenuItemSpriteExtra::create(box, nullptr, this, menu_selector(ColorPopup::onPreset));
        item->setTag(i);
        m_buttonMenu->addChildAtPosition(item, Anchor::Center, {-105.f + 30.f * static_cast<float>(i), -88.f});
    }

    auto done = spry::makeRedButton("Done", 110.f, this, menu_selector(ColorPopup::onDone), spry::BRIGHT_RED);
    m_buttonMenu->addChildAtPosition(done.item, Anchor::Center, {0.f, -122.f});

    this->syncBars();
    this->apply();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void ColorPopup::syncBars() {
    m_setBar[0](static_cast<float>(m_col.r) / 255.f);
    m_setBar[1](static_cast<float>(m_col.g) / 255.f);
    m_setBar[2](static_cast<float>(m_col.b) / 255.f);
}

void ColorPopup::apply() {
    m_swatch->setColor(m_col);
    m_hex->setString(fmt::format("#{:02X}{:02X}{:02X}", m_col.r, m_col.g, m_col.b).c_str());
    m_lbl[0]->setString(fmt::format("Red: {}", m_col.r).c_str());
    m_lbl[1]->setString(fmt::format("Green: {}", m_col.g).c_str());
    m_lbl[2]->setString(fmt::format("Blue: {}", m_col.b).c_str());
    if (m_cb) m_cb(m_col);
}

void ColorPopup::onPreset(CCObject* sender) {
    int i = static_cast<CCNode*>(sender)->getTag();
    if (i < 0 || i > 7) return;
    m_col = COLOR_PRESETS[i];
    this->syncBars();
    this->apply();
}

void ColorPopup::onDone(CCObject*) { this->keyBackClicked(); }

// ======================= LevelsPopup =======================

LevelsPopup* LevelsPopup::create() {
    auto ret = new LevelsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool LevelsPopup::init() {
    if (!Popup::init(440.f, 300.f)) return false;
    this->setTitle("Levels");
    redStyle(m_title, m_bgSprite);

    float const colX[2] = {-96.f, 100.f};
    float const rowY[5] = {88.f, 50.f, 12.f, -26.f, -64.f};
    for (int s = 0; s < 10; ++s) {
        float x = colX[s / 5], y = rowY[s % 5];
        auto b = spry::makeRedButton("", 150.f, this, menu_selector(LevelsPopup::onToggle));
        b.item->setTag(s);
        m_items[s] = b.item;
        m_labels[s] = b.label;
        m_bgs[s] = b.bg;
        m_buttonMenu->addChildAtPosition(b.item, Anchor::Center, {x, y});

        auto gear = CCMenuItemSpriteExtra::create(makeGearIcon(), nullptr, this, menu_selector(LevelsPopup::onGear));
        gear->setTag(s);
        m_gears[s] = gear;
        m_buttonMenu->addChildAtPosition(gear, Anchor::Center, {x + 92.f, y});
    }

    auto prev = spry::makeRedButton("<", 34.f, this, menu_selector(LevelsPopup::onPage));
    prev.item->setTag(-1);
    m_buttonMenu->addChildAtPosition(prev.item, Anchor::Center, {-60.f, -110.f});
    auto next = spry::makeRedButton(">", 34.f, this, menu_selector(LevelsPopup::onPage));
    next.item->setTag(1);
    m_buttonMenu->addChildAtPosition(next.item, Anchor::Center, {60.f, -110.f});
    m_pageLabel = CCLabelBMFont::create("1/2", "bigFont.fnt");
    m_pageLabel->setScale(0.4f);
    m_buttonMenu->addChildAtPosition(m_pageLabel, Anchor::Center, {0.f, -110.f});

    this->refresh();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void LevelsPopup::refresh() {
    auto const& hacks = spry::levelHacks();
    int total = static_cast<int>(hacks.size());
    int pages = std::max(1, (total + 9) / 10);
    m_page = std::clamp(m_page, 0, pages - 1);

    for (int s = 0; s < 10; ++s) {
        int idx = m_page * 10 + s;
        bool has = idx < total;
        m_items[s]->setVisible(has);
        m_items[s]->setEnabled(has);
        if (!has) {
            m_gears[s]->setVisible(false);
            m_gears[s]->setEnabled(false);
            continue;
        }
        auto const& h = hacks[static_cast<size_t>(idx)];
        bool on = *h.flag;
        m_labels[s]->setString(fmt::format("{}: {}", h.label, on ? "ON" : "OFF").c_str());
        m_labels[s]->limitLabelWidth(136.f, 0.42f, 0.12f);
        m_bgs[s]->setColor(on ? spry::BRIGHT_RED : spry::OFF_GRAY);
        bool gear = h.gear != 0;
        m_gears[s]->setVisible(gear);
        m_gears[s]->setEnabled(gear);
    }
    m_pageLabel->setString(fmt::format("{}/{}", m_page + 1, pages).c_str());
}

void LevelsPopup::onToggle(CCObject* sender) {
    int idx = m_page * 10 + static_cast<CCNode*>(sender)->getTag();
    auto const& hacks = spry::levelHacks();
    if (idx < 0 || idx >= static_cast<int>(hacks.size())) return;
    spry::setLevelHack(idx, !*hacks[static_cast<size_t>(idx)].flag);
    this->refresh();
}

void LevelsPopup::onGear(CCObject* sender) {
    int idx = m_page * 10 + static_cast<CCNode*>(sender)->getTag();
    auto const& hacks = spry::levelHacks();
    if (idx < 0 || idx >= static_cast<int>(hacks.size())) return;
    int type = hacks[static_cast<size_t>(idx)].gear;
    if (type == 1) {
        ValuePopup::create("Kill At %", 1, 100, spry::g_killPercent, "%", [](int v) { spry::setKillPercent(v); })->show();
    } else if (type == 2) {
        ValuePopup::create("Clicks Per Second", 1, 60, spry::g_clickCps, " CPS", [](int v) { spry::setClickCps(v); })->show();
    }
}

void LevelsPopup::onPage(CCObject* sender) {
    m_page += static_cast<CCNode*>(sender)->getTag();
    this->refresh();
}

// ======================= ValuePopup =======================

ValuePopup* ValuePopup::create(std::string title, int mn, int mx, int val, std::string unit, std::function<void(int)> cb) {
    auto ret = new ValuePopup();
    if (ret->init(std::move(title), mn, mx, val, std::move(unit), std::move(cb))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ValuePopup::init(std::string title, int mn, int mx, int val, std::string unit, std::function<void(int)> cb) {
    if (!Popup::init(300.f, 210.f)) return false;
    m_min = mn;
    m_max = std::max(mn + 1, mx);
    m_val = std::clamp(val, m_min, m_max);
    m_unit = std::move(unit);
    m_cb = std::move(cb);
    this->setTitle(title.c_str());
    redStyle(m_title, m_bgSprite);

    m_lbl = CCLabelBMFont::create("", "bigFont.fnt");
    m_lbl->setScale(0.7f);
    m_mainLayer->addChildAtPosition(m_lbl, Anchor::Center, {0.f, 40.f});

    m_setBar = addBar(m_mainLayer, {0.f, 8.f}, 220.f, [this](float f) {
        m_val = m_min + static_cast<int>(std::round(f * static_cast<float>(m_max - m_min)));
        this->apply(false);
    });

    auto minus = spry::makeRedButton("-", 50.f, this, menu_selector(ValuePopup::onStep));
    minus.item->setTag(-1);
    m_buttonMenu->addChildAtPosition(minus.item, Anchor::Center, {-60.f, -32.f});
    auto plus = spry::makeRedButton("+", 50.f, this, menu_selector(ValuePopup::onStep));
    plus.item->setTag(1);
    m_buttonMenu->addChildAtPosition(plus.item, Anchor::Center, {60.f, -32.f});

    auto done = spry::makeRedButton("Done", 110.f, this, menu_selector(ValuePopup::onDone), spry::BRIGHT_RED);
    m_buttonMenu->addChildAtPosition(done.item, Anchor::Center, {0.f, -72.f});

    this->apply(true);
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void ValuePopup::apply(bool moveBar) {
    m_lbl->setString(fmt::format("{}{}", m_val, m_unit).c_str());
    if (moveBar) m_setBar(static_cast<float>(m_val - m_min) / static_cast<float>(m_max - m_min));
    if (m_cb) m_cb(m_val);
}

void ValuePopup::onStep(CCObject* sender) {
    m_val = std::clamp(m_val + static_cast<CCNode*>(sender)->getTag(), m_min, m_max);
    this->apply(true);
}

void ValuePopup::onDone(CCObject*) { this->keyBackClicked(); }

// ======================= ClickSoundsPopup =======================

ClickSoundsPopup* ClickSoundsPopup::create() {
    auto ret = new ClickSoundsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ClickSoundsPopup::init() {
    if (!Popup::init(380.f, 270.f)) return false;
    this->setTitle("Custom Click Sounds");
    redStyle(m_title, m_bgSprite);

    char const* heads[2] = {"First Click Sound", "Release Click Sound"};
    float y0[2] = {62.f, -26.f};
    for (int s = 0; s < 2; ++s) {
        auto head = CCLabelBMFont::create(heads[s], "bigFont.fnt");
        head->setScale(0.5f);
        m_mainLayer->addChildAtPosition(head, Anchor::Center, {0.f, y0[s] + 34.f});

        m_name[s] = CCLabelBMFont::create("", "chatFont.fnt");
        m_name[s]->setScale(0.8f);
        m_mainLayer->addChildAtPosition(m_name[s], Anchor::Center, {0.f, y0[s] + 12.f});

        auto pick = spry::makeRedButton("Choose File", 120.f, this, menu_selector(ClickSoundsPopup::onPick), spry::BRIGHT_RED);
        pick.item->setTag(s);
        m_buttonMenu->addChildAtPosition(pick.item, Anchor::Center, {-100.f, y0[s] - 18.f});
        auto test = spry::makeRedButton("Test", 80.f, this, menu_selector(ClickSoundsPopup::onTest));
        test.item->setTag(s);
        m_buttonMenu->addChildAtPosition(test.item, Anchor::Center, {0.f, y0[s] - 18.f});
        auto clr = spry::makeRedButton("Clear", 80.f, this, menu_selector(ClickSoundsPopup::onClear), spry::OFF_GRAY);
        clr.item->setTag(s);
        m_buttonMenu->addChildAtPosition(clr.item, Anchor::Center, {96.f, y0[s] - 18.f});
    }

    m_status = CCLabelBMFont::create("Works with .ogg .mp3 .wav .m4a .mp4", "chatFont.fnt");
    m_status->setScale(0.75f);
    m_status->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0.f, -92.f});
    auto hint = CCLabelBMFont::create("The first sound plays when you press, the second when you let go", "chatFont.fnt");
    hint->setScale(0.6f);
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, -112.f});

    this->refresh();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void ClickSoundsPopup::refresh() {
    for (int s = 0; s < 2; ++s) {
        std::string n = spry::sounds::fileName(s);
        m_name[s]->setString(n.empty() ? "Nothing picked yet" : n.c_str());
        m_name[s]->limitLabelWidth(330.f, 0.8f, 0.3f);
        m_name[s]->setColor(n.empty() ? ccColor3B{200, 140, 140} : ccColor3B{255, 255, 255});
    }
}

void ClickSoundsPopup::setStatus(std::string const& msg) {
    m_status->setString(msg.c_str());
    m_status->limitLabelWidth(350.f, 0.75f, 0.3f);
}

void ClickSoundsPopup::onPick(CCObject* sender) {
    int slot = static_cast<CCNode*>(sender)->getTag();
    Ref<ClickSoundsPopup> self(this);
    spry::sounds::pick(slot, [self](std::string msg, bool) {
        self->setStatus(msg);
        self->refresh();
    });
}

void ClickSoundsPopup::onTest(CCObject* sender) {
    int slot = static_cast<CCNode*>(sender)->getTag();
    if (!spry::sounds::has(slot)) { this->setStatus("Pick a sound first."); return; }
    spry::sounds::play(slot);
}

void ClickSoundsPopup::onClear(CCObject* sender) {
    spry::sounds::clear(static_cast<CCNode*>(sender)->getTag());
    this->setStatus("Sound removed.");
    this->refresh();
}

// ======================= LayoutPopup =======================

LayoutPopup* LayoutPopup::create() {
    auto ret = new LayoutPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool LayoutPopup::init() {
    if (!Popup::init(320.f, 230.f)) return false;
    this->setTitle("Layout");
    redStyle(m_title, m_bgSprite);

    // gear + LDM box
    m_mainLayer->addChildAtPosition(makeGearIcon(), Anchor::Center, {-110.f, 52.f});
    auto ldm = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(LayoutPopup::onLDM), 0.8f);
    ldm->toggle(spry::g_levelLDM);
    m_buttonMenu->addChildAtPosition(ldm, Anchor::Center, {-62.f, 52.f});
    auto ldmLbl = CCLabelBMFont::create("LDM", "bigFont.fnt");
    ldmLbl->setScale(0.5f);
    ldmLbl->setAnchorPoint(CCPoint(0.f, 0.5f));
    m_mainLayer->addChildAtPosition(ldmLbl, Anchor::Center, {-40.f, 52.f});

    // Layout Mode box
    auto lay = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(LayoutPopup::onLayoutMode), 0.8f);
    lay->toggle(spry::g_layoutMode);
    m_buttonMenu->addChildAtPosition(lay, Anchor::Center, {-110.f, 6.f});
    auto layLbl = CCLabelBMFont::create("Layout Mode", "bigFont.fnt");
    layLbl->setScale(0.5f);
    layLbl->setAnchorPoint(CCPoint(0.f, 0.5f));
    m_mainLayer->addChildAtPosition(layLbl, Anchor::Center, {-88.f, 6.f});

    auto hint1 = CCLabelBMFont::create("Layout Mode: only the layout is left -", "chatFont.fnt");
    hint1->setScale(0.7f);
    hint1->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint1, Anchor::Center, {0.f, -34.f});
    auto hint2 = CCLabelBMFont::create("decoration hidden, saws stop, orbs don't pulse", "chatFont.fnt");
    hint2->setScale(0.7f);
    hint2->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint2, Anchor::Center, {0.f, -50.f});
    auto hint3 = CCLabelBMFont::create("LDM is fully applied when you restart the level", "chatFont.fnt");
    hint3->setScale(0.7f);
    hint3->setColor({255, 255, 255});
    m_mainLayer->addChildAtPosition(hint3, Anchor::Center, {0.f, -76.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void LayoutPopup::onLDM(CCObject* sender) {
    bool on = !static_cast<CCMenuItemToggler*>(sender)->isToggled();    // the box flips after this runs
    spry::setLevelLDM(on);
    spry::levels::applyLDM(on);
}

void LayoutPopup::onLayoutMode(CCObject* sender) {
    bool on = !static_cast<CCMenuItemToggler*>(sender)->isToggled();
    spry::setLayoutMode(on);
    spry::levels::applyLayoutMode();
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
    if (!Popup::init(280.f, 280.f)) return false;
    this->setTitle("Hacks");
    redStyle(m_title, m_bgSprite);

    auto noclip = spry::makeRedButton(spry::onoff("Noclip", spry::g_noclip).c_str(), 230.f, this, menu_selector(HacksPopup::onNoclip));
    m_noclipLabel = noclip.label;
    m_buttonMenu->addChildAtPosition(noclip.item, Anchor::Center, {0.f, 100.f});

    auto speed = spry::makeRedButton(spry::onoff("Speedhack", spry::g_speedOn).c_str(), 230.f, this, menu_selector(HacksPopup::onSpeedToggle));
    m_speedLabel = speed.label;
    m_buttonMenu->addChildAtPosition(speed.item, Anchor::Center, {0.f, 62.f});

    auto unlock = spry::makeRedButton(spry::onoff("Unlock All Icons", spry::g_unlockAll).c_str(), 230.f, this, menu_selector(HacksPopup::onUnlock));
    m_unlockLabel = unlock.label;
    m_buttonMenu->addChildAtPosition(unlock.item, Anchor::Center, {0.f, 24.f});

    auto safe = spry::makeRedButton(spry::onoff("Auto Safe Mode", spry::g_autoSafe).c_str(), 230.f, this, menu_selector(HacksPopup::onSafe));
    m_safeLabel = safe.label;
    m_buttonMenu->addChildAtPosition(safe.item, Anchor::Center, {0.f, -14.f});

    auto lbl = CCLabelBMFont::create("Speed:", "bigFont.fnt");
    lbl->setScale(0.6f);
    m_mainLayer->addChildAtPosition(lbl, Anchor::Center, {-85.f, -56.f});

    auto input = TextInput::create(120.f, "Speed", "bigFont.fnt");
    input->setFilter("0123456789.");
    input->setMaxCharCount(7);
    input->setString(fmt::format("{:g}", spry::g_speed), false);
    input->setCallback([](std::string const& text) {
        if (text.empty()) return;
        float v = std::strtof(text.c_str(), nullptr);
        if (v > 0.f) spry::setSpeed(v);
    });
    m_mainLayer->addChildAtPosition(input, Anchor::Center, {35.f, -56.f});

    auto hint = CCLabelBMFont::create("Any speed from 0.01 to 100", "chatFont.fnt");
    hint->setScale(0.7f);
    hint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, -88.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void HacksPopup::onNoclip(CCObject*) {
    spry::setNoclip(!spry::g_noclip);
    m_noclipLabel->setString(spry::onoff("Noclip", spry::g_noclip).c_str());
}

void HacksPopup::onSafe(CCObject*) {
    spry::setAutoSafe(!spry::g_autoSafe);
    m_safeLabel->setString(spry::onoff("Auto Safe Mode", spry::g_autoSafe).c_str());
    if (spry::g_autoSafe) Notification::create("Auto Safe Mode on: hacks turn off when you complete a level", NotificationIcon::Success)->show();
}

void HacksPopup::onUnlock(CCObject*) {
    spry::setUnlockAll(!spry::g_unlockAll);
    m_unlockLabel->setString(spry::onoff("Unlock All Icons", spry::g_unlockAll).c_str());
    if (spry::g_unlockAll) Notification::create("All icons unlocked! Open the garage to use them.", NotificationIcon::Success)->show();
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
    if (!Popup::init(440.f, 300.f)) return false;
    this->setTitle("Bot");
    redStyle(m_title, m_bgSprite);

    // ---- left: the bar with all your replays ----
    auto plate = CCNode::create();
    plate->setContentSize(CCSize(204.f, 190.f));
    plate->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto plateLine = CCLayerColor::create(ccc4(140, 0, 0, 255), 208.f, 194.f);
    plateLine->setPosition(CCPoint(-2.f, -2.f));
    plate->addChild(plateLine);
    auto plateBg = CCLayerColor::create(ccc4(24, 0, 0, 255), 204.f, 190.f);
    plate->addChild(plateBg);
    m_listHead = CCLabelBMFont::create("Replays", "bigFont.fnt");
    m_listHead->setScale(0.4f);
    m_listHead->setPosition(CCPoint(102.f, 178.f));
    plate->addChild(m_listHead);
    m_buttonMenu->addChildAtPosition(plate, Anchor::Center, {-110.f, 16.f});

    for (int i = 0; i < 4; ++i) {
        auto row = spry::makeRedButton("", 192.f, this, menu_selector(BotPopup::onRow), spry::OFF_GRAY);
        row.item->setTag(i);
        m_rowItems[i] = row.item;
        m_rowBG[i] = row.bg;
        m_rowLabel[i] = row.label;
        m_buttonMenu->addChildAtPosition(row.item, Anchor::Center, {-110.f, 84.f - 36.f * static_cast<float>(i)});
    }

    auto prev = spry::makeRedButton("<", 34.f, this, menu_selector(BotPopup::onPage));
    prev.item->setTag(-1);
    m_buttonMenu->addChildAtPosition(prev.item, Anchor::Center, {-190.f, -60.f});
    auto next = spry::makeRedButton(">", 34.f, this, menu_selector(BotPopup::onPage));
    next.item->setTag(1);
    m_buttonMenu->addChildAtPosition(next.item, Anchor::Center, {-30.f, -60.f});
    m_pageLabel = CCLabelBMFont::create("1/1", "bigFont.fnt");
    m_pageLabel->setScale(0.4f);
    m_buttonMenu->addChildAtPosition(m_pageLabel, Anchor::Center, {-110.f, -60.f});   // in the menu so the list bar never covers it

    // ---- right: the line the selected replay drew ----
    auto box = CCNode::create();
    box->setContentSize(CCSize(190.f, 92.f));
    box->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto boxLine = CCLayerColor::create(ccc4(140, 0, 0, 255), 194.f, 96.f);
    boxLine->setPosition(CCPoint(-2.f, -2.f));
    box->addChild(boxLine);
    auto boxBg = CCLayerColor::create(ccc4(18, 0, 0, 255), 190.f, 92.f);
    box->addChild(boxBg);
    m_preview = CCDrawNode::create();
    box->addChild(m_preview, 2);
    m_noPath = CCLabelBMFont::create("No line recorded", "bigFont.fnt");
    m_noPath->setScale(0.3f);
    m_noPath->setColor({200, 140, 140});
    m_noPath->setPosition(CCPoint(95.f, 46.f));
    box->addChild(m_noPath, 1);
    m_buttonMenu->addChildAtPosition(box, Anchor::Center, {110.f, 72.f});

    m_info = CCLabelBMFont::create("", "chatFont.fnt");
    m_info->setScale(0.75f);
    m_info->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(m_info, Anchor::Center, {110.f, 14.f});

    auto rec = spry::makeRedButton("Record", 90.f, this, menu_selector(BotPopup::onRecord));
    auto done = spry::makeRedButton("Done", 90.f, this, menu_selector(BotPopup::onDone));
    auto play = spry::makeRedButton("Play", 90.f, this, menu_selector(BotPopup::onPlay));
    auto del = spry::makeRedButton("Delete", 90.f, this, menu_selector(BotPopup::onDelete), spry::OFF_GRAY);
    m_buttonMenu->addChildAtPosition(rec.item,  Anchor::Center, {60.f,  -20.f});
    m_buttonMenu->addChildAtPosition(done.item, Anchor::Center, {160.f, -20.f});
    m_buttonMenu->addChildAtPosition(play.item, Anchor::Center, {60.f,  -56.f});
    m_buttonMenu->addChildAtPosition(del.item,  Anchor::Center, {160.f, -56.f});

    m_status = CCLabelBMFont::create("Press Record, play a level, then Done.", "bigFont.fnt");
    m_status->setScale(0.4f);
    m_status->limitLabelWidth(400.f, 0.4f, 0.2f);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0.f, -100.f});

    m_mode = CCLabelBMFont::create("", "goldFont.fnt");
    m_mode->setScale(0.5f);
    m_mainLayer->addChildAtPosition(m_mode, Anchor::Center, {0.f, -124.f});

    this->refresh();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void BotPopup::refresh() {
    auto list = spry::bot::list();
    int sel = spry::bot::selected();
    int pages = std::max(1, (static_cast<int>(list.size()) + 3) / 4);
    m_page = std::clamp(m_page, 0, pages - 1);

    for (int i = 0; i < 4; ++i) {
        size_t idx = static_cast<size_t>(m_page * 4 + i);
        bool has = idx < list.size();
        m_rowItems[i]->setVisible(has);
        m_rowItems[i]->setEnabled(has);
        if (has) {
            auto const& m = list[idx];
            m_rowId[i] = m.id;
            m_rowLabel[i]->setString(fmt::format("{} - {} clicks", m.name, m.clicks).c_str());
            m_rowLabel[i]->limitLabelWidth(178.f, 0.45f, 0.15f);
            m_rowBG[i]->setColor(m.id == sel ? spry::BRIGHT_RED : spry::OFF_GRAY);
        } else {
            m_rowId[i] = 0;
        }
    }
    m_listHead->setString(fmt::format("Replays ({})", list.size()).c_str());
    m_pageLabel->setString(fmt::format("{}/{}", m_page + 1, pages).c_str());

    std::string info = "Select a replay";
    for (auto const& m : list) {
        if (m.id == sel) {
            info = fmt::format("{} clicks - {:.1f}s", m.clicks, m.frames / 240.f);
            break;
        }
    }
    m_info->setString(info.c_str());
    m_info->limitLabelWidth(190.f, 0.75f, 0.3f);

    this->drawPreview(sel);

    char const* names[] = {"Idle", "Recording", "Playing"};
    m_mode->setString((std::string("Mode: ") + names[static_cast<int>(spry::bot::mode())]).c_str());
}

// draws the recorded line (the same line the bot follows in the level) as a small picture
void BotPopup::drawPreview(int id) {
    m_preview->clear();
    auto path = spry::bot::pathOf(id);
    m_noPath->setVisible(path.size() < 2);
    if (path.size() < 2) return;

    float minX = path[0].x, maxX = path[0].x, minY = path[0].y, maxY = path[0].y;
    for (auto const& p : path) {
        minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
        minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
    }
    constexpr float W = 190.f, H = 92.f, M = 10.f;
    float rx = std::max(1.f, maxX - minX), ry = std::max(1.f, maxY - minY);
    auto map = [&](spry::bot::PathPoint const& p) {
        return CCPoint(M + (p.x - minX) / rx * (W - 2.f * M), M + (p.y - minY) / ry * (H - 2.f * M));
    };
    for (size_t i = 1; i < path.size(); ++i) {
        m_preview->drawSegment(map(path[i - 1]), map(path[i]), 0.9f, ccc4f(0.25f, 0.9f, 1.f, 1.f));
    }
    m_preview->drawDot(map(path.front()), 3.f, ccc4f(0.3f, 1.f, 0.3f, 1.f));
    m_preview->drawDot(map(path.back()), 3.f, ccc4f(1.f, 0.3f, 0.3f, 1.f));
}

void BotPopup::setStatus(std::string const& msg) {
    m_status->setString(msg.c_str());
    m_status->limitLabelWidth(400.f, 0.4f, 0.2f);
    this->refresh();
}

void BotPopup::onRow(CCObject* sender) {
    int i = static_cast<CCNode*>(sender)->getTag();
    if (i < 0 || i > 3 || m_rowId[i] == 0) return;
    spry::bot::select(m_rowId[i]);
    this->setStatus("Replay selected. Press Play, then open its level.");
}

void BotPopup::onPage(CCObject* sender) {
    m_page += static_cast<CCNode*>(sender)->getTag();
    this->refresh();
}

void BotPopup::onRecord(CCObject*) { RecordNamePopup::create(this)->show(); }
void BotPopup::onDone(CCObject*)   { this->setStatus(spry::bot::done()); }
void BotPopup::onPlay(CCObject*)   { this->setStatus(spry::bot::armPlay()); }
void BotPopup::onDelete(CCObject*) { this->setStatus(spry::bot::remove(spry::bot::selected())); }

// ======================= RecordNamePopup =======================

namespace {
    // Enter key: used only if this version of the text box has an "enter" callback
    template <class I, class P> void hookEnter(I* in, P* popup) {
        if constexpr (requires { in->setEnterCallback([popup](std::string const&) { popup->confirm(); }); }) {
            in->setEnterCallback([popup](std::string const&) { popup->confirm(); });
        }
    }
}

RecordNamePopup* RecordNamePopup::create(BotPopup* parent) {
    auto ret = new RecordNamePopup();
    if (ret->init(parent)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool RecordNamePopup::init(BotPopup* parent) {
    if (!Popup::init(360.f, 210.f)) return false;
    m_parent = parent;
    this->setTitle("Name Your Replay");
    redStyle(m_title, m_bgSprite);

    auto hint = CCLabelBMFont::create("This bar shows the level's name. Change it if you like.", "chatFont.fnt");
    hint->setScale(0.7f);
    hint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, 52.f});

    m_input = TextInput::create(290.f, "Level name", "bigFont.fnt");
    m_input->setMaxCharCount(40);
    std::string pre;                                           // the level you are in right now, if any
    if (auto pl = PlayLayer::get()) {
        if (pl->m_level) pre = std::string(pl->m_level->m_levelName);
    }
    if (pre.empty()) pre = spry::bot::lastLevelName();       // otherwise the last level you played
    m_input->setString(pre, false);
    m_mainLayer->addChildAtPosition(m_input, Anchor::Center, {0.f, 16.f});
    hookEnter(m_input, this);

    auto start = spry::makeRedButton("Start Recording", 230.f, this, menu_selector(RecordNamePopup::onStart), spry::BRIGHT_RED);
    m_buttonMenu->addChildAtPosition(start.item, Anchor::Center, {0.f, -32.f});

    auto hint2 = CCLabelBMFont::create("Press Enter or the button. Empty = the level's own name.", "chatFont.fnt");
    hint2->setScale(0.65f);
    m_mainLayer->addChildAtPosition(hint2, Anchor::Center, {0.f, -66.f});

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void RecordNamePopup::onStart(CCObject*) { this->confirm(); }

void RecordNamePopup::confirm() {
    if (m_closing) return;
    std::string name = m_input ? m_input->getString() : "";
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());      // trim the spaces
    while (!name.empty() && name.back() == ' ') name.pop_back();
    std::string msg = spry::bot::armRecord(name);
    if (m_parent) m_parent->notify(msg);
    this->keyBackClicked();
}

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

PlayerCosmeticsPopup* PlayerCosmeticsPopup::create(bool second) {
    auto ret = new PlayerCosmeticsPopup();
    if (ret->init(second)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PlayerCosmeticsPopup::init(bool second) {
    if (!Popup::init(440.f, 290.f)) return false;      // wider: the preview card lives on the right
    m_second = second;
    this->setTitle(second ? "Second Icon" : "Player Cosmetics");
    redStyle(m_title, m_bgSprite);
    if (second) m_title->setScale(m_title->getScale() * 1.3f);      // the big "Second Icon" name

    constexpr float LX = -70.f;                         // centre of the left column
    int const shift = second ? spry::cosmetics::COUNT : 0;

    if (!second) {
        auto add = spry::makeRedButton("Add Player Stuff", 250.f, this, menu_selector(PlayerCosmeticsPopup::onAdd), spry::BRIGHT_RED);
        m_buttonMenu->addChildAtPosition(add.item, Anchor::Center, {LX, 90.f});
    }
    m_open = second;                                    // the second-icon menu starts open

    // which gamemodes are shown: your icon = all 8, second icon = cube, ball, ship, ufo, spider, swing, wave
    std::vector<int> order = second ? std::vector<int>{0, 3, 1, 2, 7, 6, 4} : std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7};
    int total = static_cast<int>(order.size());
    for (int j = 0; j < total; ++j) {
        int cat = order[static_cast<size_t>(j)];
        auto b = spry::makeRedButton(spry::cosmetics::name(cat + shift), 62.f, this, menu_selector(PlayerCosmeticsPopup::onCat));
        b.item->setTag(cat + shift);
        m_catItems[cat] = b.item;
        m_catBG[cat] = b.bg;
        float x, y;
        if (j < 4) { x = LX - 99.f + 66.f * j; y = 50.f; }
        else {
            int inRow = total - 4;                       // 4 buttons (your icon) or 3 buttons (second icon)
            x = LX - 33.f * static_cast<float>(inRow - 1) + 66.f * static_cast<float>(j - 4);
            y = 14.f;
        }
        m_buttonMenu->addChildAtPosition(b.item, Anchor::Center, {x, y});
    }

    auto drag = spry::makeRedButton("Drag PNG file from storage", 250.f, this, menu_selector(PlayerCosmeticsPopup::onPick), spry::BRIGHT_RED);
    m_dragItem = drag.item;
    m_buttonMenu->addChildAtPosition(drag.item, Anchor::Center, {LX, -26.f});

    auto rem = spry::makeRedButton("Remove custom PNG", 200.f, this, menu_selector(PlayerCosmeticsPopup::onRemove), spry::OFF_GRAY);
    m_removeItem = rem.item;
    m_buttonMenu->addChildAtPosition(rem.item, Anchor::Center, {LX, -64.f});

    if (!second) {
        auto sec = spry::makeRedButton("Second Duel Icon", 250.f, this, menu_selector(PlayerCosmeticsPopup::onSecond), spry::BRIGHT_RED);
        m_buttonMenu->addChildAtPosition(sec.item, Anchor::Center, {LX, -104.f});
    }

    m_status = CCLabelBMFont::create(second ? "Pick the second icon you want to change." : "Tap Add Player Stuff to begin.", "bigFont.fnt");
    m_status->setScale(0.38f);
    m_status->limitLabelWidth(270.f, 0.38f, 0.2f);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {LX, -132.f});

    // ---- preview card (right side) ----
    m_card = CCNode::create();
    m_card->setContentSize(CCSize(124.f, 190.f));
    m_card->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto cardLine = CCLayerColor::create(ccc4(140, 0, 0, 255), 128.f, 194.f);
    cardLine->setPosition(CCPoint(-2.f, -2.f));
    m_card->addChild(cardLine);
    auto cardBg = CCLayerColor::create(ccc4(30, 0, 0, 255), 124.f, 190.f);
    m_card->addChild(cardBg);

    m_cardTitle = CCLabelBMFont::create("", "bigFont.fnt");     // the category, above the image
    m_cardTitle->setScale(0.5f);
    m_cardTitle->setPosition(CCPoint(62.f, 172.f));
    m_card->addChild(m_cardTitle);

    auto boxLine = CCLayerColor::create(ccc4(90, 0, 0, 255), 104.f, 104.f);
    boxLine->setPosition(CCPoint(10.f, 53.f));
    m_card->addChild(boxLine);
    m_imgBg = CCLayerColor::create(ccc4(28, 0, 0, 255), 100.f, 100.f);
    m_imgBg->setPosition(CCPoint(12.f, 55.f));
    m_imgBg->setColor(spry::cosmetics::editBg());
    m_card->addChild(m_imgBg);

    m_imgHolder = CCNode::create();                              // the picked image goes here
    m_imgHolder->setPosition(CCPoint(62.f, 105.f));
    m_card->addChild(m_imgHolder, 1);

    m_noImg = CCLabelBMFont::create("No custom PNG yet", "bigFont.fnt");
    m_noImg->setScale(0.3f);
    m_noImg->limitLabelWidth(92.f, 0.3f, 0.15f);
    m_noImg->setColor({200, 140, 140});
    m_noImg->setPosition(CCPoint(62.f, 105.f));
    m_card->addChild(m_noImg, 1);

    m_buttonMenu->addChildAtPosition(m_card, Anchor::Center, {150.f, -12.f});   // inside the menu, under the pencil

    // the pencil: tap it to edit the picked image
    auto pencil = CCMenuItemSpriteExtra::create(makePencilIcon(), nullptr, this, menu_selector(PlayerCosmeticsPopup::onEdit));
    m_pencilItem = pencil;
    m_buttonMenu->addChildAtPosition(pencil, Anchor::Center, {150.f, -79.f});

    this->refresh();
    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void PlayerCosmeticsPopup::refresh() {
    int const shift = m_second ? spry::cosmetics::COUNT : 0;
    for (int i = 0; i < spry::cosmetics::COUNT; ++i) {
        if (!m_catItems[i]) continue;                  // the second-icon menu has no Robot
        m_catItems[i]->setVisible(m_open);
        m_catItems[i]->setEnabled(m_open);
        m_catBG[i]->setColor(i + shift == m_cat ? spry::BRIGHT_RED : spry::OFF_GRAY);
    }
    bool act = m_open && m_cat >= 0;
    m_dragItem->setVisible(act);
    m_dragItem->setEnabled(act);
    m_removeItem->setVisible(act);
    m_removeItem->setEnabled(act);
    this->refreshPreview();
}

// The right-hand card: category name on top, the picked image under it, and the pencil
void PlayerCosmeticsPopup::refreshPreview() {
    bool show = m_open && m_cat >= 0;
    m_card->setVisible(show);
    if (!show) {
        m_pencilItem->setVisible(false);
        m_pencilItem->setEnabled(false);
        return;
    }

    m_imgBg->setColor(spry::cosmetics::editBg());
    m_cardTitle->setString(spry::cosmetics::name(m_cat));
    m_cardTitle->limitLabelWidth(112.f, 0.5f, 0.25f);

    m_imgHolder->removeAllChildren();
    auto tex = spry::cosmetics::texture(m_cat);
    m_noImg->setVisible(tex == nullptr);
    if (tex) {
        auto spr = CCSprite::createWithTexture(tex);
        CCRect rect = spry::cosmetics::cropRect(tex->getContentSize(), spry::cosmetics::look(m_cat));
        spr->setTextureRect(rect);
        float fit = std::min(96.f / std::max(1.f, rect.size.width), 96.f / std::max(1.f, rect.size.height));
        spr->setScale(fit);                           // fit inside the box
        m_imgHolder->addChild(spr);
    }
    m_pencilItem->setVisible(tex != nullptr);
    m_pencilItem->setEnabled(tex != nullptr);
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
    this->setStatus(spry::cosmetics::fullName(m_cat) + (has ? ": custom PNG is set" : ": no custom PNG yet"), false);
    this->refresh();
}

void PlayerCosmeticsPopup::onPick(CCObject*) {
    if (m_cat < 0) return;
    Ref<PlayerCosmeticsPopup> self = this;
    spry::cosmetics::pickPng(m_cat, [self](std::string msg, bool ok) {
        self->setStatus(msg, ok);
        self->refreshPreview();
    });
}

void PlayerCosmeticsPopup::onRemove(CCObject*) {
    if (m_cat < 0) return;
    spry::cosmetics::clear(m_cat);
    this->setStatus(spry::cosmetics::fullName(m_cat) + (m_second ? " cleared (player 2 uses your normal icon again)." : " reset to your normal icon."), true);
    this->refreshPreview();
}

void PlayerCosmeticsPopup::onSecond(CCObject*) { PlayerCosmeticsPopup::create(true)->show(); }

void PlayerCosmeticsPopup::onEdit(CCObject*) {
    if (m_cat < 0 || !spry::cosmetics::texture(m_cat)) return;
    CosmeticEditPopup::create(m_cat, this)->show();
}

// ======================= CosmeticEditPopup =======================

namespace {
    constexpr float EDIT_ZOOM = 1.9f;      // editor pixels per game unit
    constexpr float STAGE_W = 200.f;
    constexpr float STAGE_H = 160.f;
}

CosmeticEditPopup* CosmeticEditPopup::create(int cat, PlayerCosmeticsPopup* parent) {
    auto ret = new CosmeticEditPopup();
    if (ret->init(cat, parent)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool CosmeticEditPopup::init(int cat, PlayerCosmeticsPopup* parent) {
    if (!Popup::init(440.f, 300.f)) return false;
    auto tex = spry::cosmetics::texture(cat);
    if (!tex) return false;
    m_cat = cat;
    m_parent = parent;
    m_look = spry::cosmetics::look(cat);

    this->setTitle(fmt::format("Edit {}", spry::cosmetics::fullName(cat)).c_str());
    redStyle(m_title, m_bgSprite);

    // ---- stage: the image with the hitbox drawn on top ----
    auto stage = CCNode::create();
    stage->setContentSize(CCSize(STAGE_W, STAGE_H));
    stage->setAnchorPoint(CCPoint(0.5f, 0.5f));
    auto sLine = CCLayerColor::create(ccc4(140, 0, 0, 255), STAGE_W + 4.f, STAGE_H + 4.f);
    sLine->setPosition(CCPoint(-2.f, -2.f));
    stage->addChild(sLine);
    m_stageBg = CCLayerColor::create(ccc4(28, 0, 0, 255), STAGE_W, STAGE_H);
    m_stageBg->setColor(spry::cosmetics::editBg());
    stage->addChild(m_stageBg);
    auto crossH = CCLayerColor::create(ccc4(70, 0, 0, 255), STAGE_W, 1.f);
    crossH->setPosition(CCPoint(0.f, STAGE_H / 2.f));
    stage->addChild(crossH);
    auto crossV = CCLayerColor::create(ccc4(70, 0, 0, 255), 1.f, STAGE_H);
    crossV->setPosition(CCPoint(STAGE_W / 2.f, 0.f));
    stage->addChild(crossV);

    m_img = CCSprite::createWithTexture(tex);
    m_img->setPosition(CCPoint(STAGE_W / 2.f, STAGE_H / 2.f));
    stage->addChild(m_img, 1);

    // the hitboxes: big red = hazards, small blue square in the middle = what you land on
    auto hit = CCDrawNode::create();
    hit->setPosition(CCPoint(STAGE_W / 2.f, STAGE_H / 2.f));
    float rh = spry::cosmetics::hitSize(cat) * EDIT_ZOOM / 2.f;
    CCPoint red[4] = {CCPoint(-rh, -rh), CCPoint(rh, -rh), CCPoint(rh, rh), CCPoint(-rh, rh)};
    hit->drawPolygon(red, 4, ccc4f(0.f, 0.f, 0.f, 0.f), 1.6f, ccc4f(1.f, 0.15f, 0.15f, 1.f));          // outline only
    float bh = spry::cosmetics::innerSize(cat) * EDIT_ZOOM / 2.f;
    CCPoint blue[4] = {CCPoint(-bh, -bh), CCPoint(bh, -bh), CCPoint(bh, bh), CCPoint(-bh, bh)};
    hit->drawPolygon(blue, 4, ccc4f(0.f, 0.f, 0.f, 0.f), 1.4f, ccc4f(0.35f, 0.6f, 1.f, 1.f));          // outline only
    stage->addChild(hit, 2);

    // drag the image around inside the stage
    auto dragArea = DragArea::create(CCSize(STAGE_W, STAGE_H));
    dragArea->onBegin = [this](CCPoint p) {
        m_dragStart = p;
        m_dragOff = CCPoint(m_look.offX, m_look.offY);
        return true;
    };
    dragArea->onMove = [this](CCPoint p) {
        m_look.offX = std::clamp(m_dragOff.x + (p.x - m_dragStart.x) / EDIT_ZOOM, -40.f, 40.f);
        m_look.offY = std::clamp(m_dragOff.y + (p.y - m_dragStart.y) / EDIT_ZOOM, -40.f, 40.f);
        this->changed();
    };
    stage->addChild(dragArea, 3);
    m_mainLayer->addChildAtPosition(stage, Anchor::Center, {-112.f, 25.f});

    auto legendRed = CCLabelBMFont::create("Red box = hazard hitbox", "chatFont.fnt");
    legendRed->setScale(0.75f);
    legendRed->setColor({255, 100, 100});
    m_mainLayer->addChildAtPosition(legendRed, Anchor::Center, {-112.f, -64.f});
    auto legendBlue = CCLabelBMFont::create("Blue square = what you land on", "chatFont.fnt");
    legendBlue->setScale(0.75f);
    legendBlue->setColor({110, 160, 255});
    m_mainLayer->addChildAtPosition(legendBlue, Anchor::Center, {-112.f, -77.f});
    auto dragHint = CCLabelBMFont::create("Drag the image to move it", "chatFont.fnt");
    dragHint->setScale(0.75f);
    dragHint->setColor({255, 255, 255});
    m_mainLayer->addChildAtPosition(dragHint, Anchor::Center, {-112.f, -90.f});

    // ---- layer picker:  <  Layer: Default  > ----
    auto prev = spry::makeRedButton("<", 34.f, this, menu_selector(CosmeticEditPopup::onLayer));
    prev.item->setTag(-1);
    m_buttonMenu->addChildAtPosition(prev.item, Anchor::Center, {-190.f, -109.f});
    auto next = spry::makeRedButton(">", 34.f, this, menu_selector(CosmeticEditPopup::onLayer));
    next.item->setTag(1);
    m_buttonMenu->addChildAtPosition(next.item, Anchor::Center, {-34.f, -109.f});
    m_layerLabel = CCLabelBMFont::create("Layer: Default", "bigFont.fnt");
    m_layerLabel->setScale(0.45f);
    m_mainLayer->addChildAtPosition(m_layerLabel, Anchor::Center, {-112.f, -109.f});
    auto layerHint = CCLabelBMFont::create("Lower layers go behind more of the level", "chatFont.fnt");
    layerHint->setScale(0.6f);
    layerHint->setColor({255, 200, 200});
    m_mainLayer->addChildAtPosition(layerHint, Anchor::Center, {-112.f, -131.f});

    // ---- bars on the right: Scale, Crop Left / Right / Top / Bottom ----
    float labelY[5] = {102.f, 66.f, 30.f, -6.f, -42.f};
    float barY[5]   = {86.f, 50.f, 14.f, -22.f, -58.f};
    for (int i = 0; i < 5; ++i) {
        auto lb = CCLabelBMFont::create("", "bigFont.fnt");
        lb->setScale(0.38f);
        lb->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_mainLayer->addChildAtPosition(lb, Anchor::Center, {12.f, labelY[i]});
        m_labels[i] = lb;
    }
    m_setBar[0] = addBar(m_mainLayer, {105.f, barY[0]}, 190.f, [this](float f) {
        m_look.scale = 0.2f + f * 1.8f;
        this->changed();
    });
    m_setBar[1] = addBar(m_mainLayer, {105.f, barY[1]}, 190.f, [this](float f) {
        m_look.cropL = f * 0.9f;
        if (m_look.cropL + m_look.cropR > 0.9f) { m_look.cropR = 0.9f - m_look.cropL; m_setBar[2](m_look.cropR / 0.9f); }
        this->changed();
    });
    m_setBar[2] = addBar(m_mainLayer, {105.f, barY[2]}, 190.f, [this](float f) {
        m_look.cropR = f * 0.9f;
        if (m_look.cropL + m_look.cropR > 0.9f) { m_look.cropL = 0.9f - m_look.cropR; m_setBar[1](m_look.cropL / 0.9f); }
        this->changed();
    });
    m_setBar[3] = addBar(m_mainLayer, {105.f, barY[3]}, 190.f, [this](float f) {
        m_look.cropT = f * 0.9f;
        if (m_look.cropT + m_look.cropB > 0.9f) { m_look.cropB = 0.9f - m_look.cropT; m_setBar[4](m_look.cropB / 0.9f); }
        this->changed();
    });
    m_setBar[4] = addBar(m_mainLayer, {105.f, barY[4]}, 190.f, [this](float f) {
        m_look.cropB = f * 0.9f;
        if (m_look.cropT + m_look.cropB > 0.9f) { m_look.cropT = 0.9f - m_look.cropB; m_setBar[3](m_look.cropT / 0.9f); }
        this->changed();
    });

    // ---- Reset / Done ----
    auto reset = spry::makeRedButton("Reset", 60.f, this, menu_selector(CosmeticEditPopup::onReset), spry::OFF_GRAY);
    m_buttonMenu->addChildAtPosition(reset.item, Anchor::Center, {40.f, -109.f});
    auto color = spry::makeRedButton("BG Color", 64.f, this, menu_selector(CosmeticEditPopup::onColor), spry::OFF_GRAY);
    m_buttonMenu->addChildAtPosition(color.item, Anchor::Center, {106.f, -109.f});
    auto done = spry::makeRedButton("Done", 60.f, this, menu_selector(CosmeticEditPopup::onDone), spry::BRIGHT_RED);
    m_buttonMenu->addChildAtPosition(done.item, Anchor::Center, {172.f, -109.f});

    // start the bars where the saved look is
    m_setBar[0]((m_look.scale - 0.2f) / 1.8f);
    m_setBar[1](m_look.cropL / 0.9f);
    m_setBar[2](m_look.cropR / 0.9f);
    m_setBar[3](m_look.cropT / 0.9f);
    m_setBar[4](m_look.cropB / 0.9f);
    this->refreshStage();

    spry::bobAll(this);
    spry::bobNode(m_title);
    return true;
}

void CosmeticEditPopup::refreshStage() {
    auto tex = spry::cosmetics::texture(m_cat);
    if (!tex) return;
    CCRect rect = spry::cosmetics::cropRect(tex->getContentSize(), m_look);
    if (!m_img->getTextureRect().equals(rect)) m_img->setTextureRect(rect);
    // same maths as in the level, just zoomed so you can see it
    float base = spry::cosmetics::targetSize(m_cat) / std::max(1.f, std::max(rect.size.width, rect.size.height));
    m_img->setScale(base * m_look.scale * EDIT_ZOOM);
    m_img->setPosition(CCPoint(STAGE_W / 2.f + m_look.offX * EDIT_ZOOM, STAGE_H / 2.f + m_look.offY * EDIT_ZOOM));

    m_labels[0]->setString(fmt::format("Scale: {:.2f}x", m_look.scale).c_str());
    m_labels[1]->setString(fmt::format("Crop Left: {}%", static_cast<int>(std::round(m_look.cropL * 100.f))).c_str());
    m_labels[2]->setString(fmt::format("Crop Right: {}%", static_cast<int>(std::round(m_look.cropR * 100.f))).c_str());
    m_labels[3]->setString(fmt::format("Crop Top: {}%", static_cast<int>(std::round(m_look.cropT * 100.f))).c_str());
    m_labels[4]->setString(fmt::format("Crop Bottom: {}%", static_cast<int>(std::round(m_look.cropB * 100.f))).c_str());
    m_layerLabel->setString(fmt::format("Layer: {}", spry::cosmetics::layerName(m_look.layer)).c_str());
}

void CosmeticEditPopup::changed() {
    spry::cosmetics::setLook(m_cat, m_look);
    this->refreshStage();
    if (m_parent) m_parent->refreshPreview();
}

void CosmeticEditPopup::onLayer(CCObject* sender) {
    int step = static_cast<CCNode*>(sender)->getTag();
    m_look.layer = (m_look.layer + step + 5) % 5;
    this->changed();
}

void CosmeticEditPopup::onReset(CCObject*) {
    m_look = spry::cosmetics::Look{};
    m_setBar[0]((m_look.scale - 0.2f) / 1.8f);
    for (int i = 1; i < 5; ++i) m_setBar[i](0.f);
    this->changed();
}

void CosmeticEditPopup::onDone(CCObject*) { this->keyBackClicked(); }

void CosmeticEditPopup::onColor(CCObject*) {
    ColorPopup::create(spry::cosmetics::editBg(), [this](ccColor3B c) {
        spry::cosmetics::setEditBg(c);
        m_stageBg->setColor(c);
        if (m_parent) m_parent->refreshPreview();
    })->show();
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
