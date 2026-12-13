#include "Fab.hpp"
#include "Popups.hpp"
#include <algorithm>

namespace {
    constexpr float FAB_R = 17.f;          // small round button (was 28)
    constexpr float HIT_R = FAB_R + 6.f;   // round touch area, a bit bigger than the dot so it is easy to tap
}

SpryFab* SpryFab::create() {
    auto ret = new SpryFab();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool SpryFab::init() {
    if (!CCMenu::init()) return false;
    this->setID("spry-fab"_spr);

    auto icon = CCNode::create();
    icon->setContentSize(CCSize(FAB_R * 2.f, FAB_R * 2.f));
    icon->setAnchorPoint(CCPoint(0.5f, 0.5f));

    m_outer = CCDrawNode::create();
    icon->addChild(m_outer);
    m_inner = CCDrawNode::create();
    icon->addChild(m_inner);

    m_s = CCLabelBMFont::create("S", "bigFont.fnt");
    m_s->setPosition(CCPoint(FAB_R, FAB_R));
    m_s->setScale(FAB_R / 28.f);           // keep the S fitting the smaller circle
    icon->addChild(m_s);

    auto item = CCMenuItemSpriteExtra::create(icon, nullptr, this, menu_selector(SpryFab::onTap));
    item->setPosition(CCPoint(0.f, 0.f));
    this->addChild(item);

    this->redraw();
    this->applySavedPos();
    this->scheduleUpdate();
    return true;
}

void SpryFab::redraw() {
    float a = static_cast<float>(std::clamp(spry::g_fabOpacity, 1, 100)) / 100.f;
    m_outer->clear();
    m_outer->drawDot(CCPoint(FAB_R, FAB_R), FAB_R, ccc4f(0.42f, 0.02f, 0.04f, a));
    m_inner->clear();
    m_inner->drawDot(CCPoint(FAB_R, FAB_R), FAB_R - 2.f, ccc4f(0.86f, 0.10f, 0.13f, a));
    m_s->setOpacity(static_cast<GLubyte>(255.f * a));
    m_shown = spry::g_fabOpacity;
}

void SpryFab::applySavedPos() {
    auto win = CCDirector::sharedDirector()->getWinSize();
    float fx = Mod::get()->getSavedValue<float>("fab-x", 0.07f);
    float fy = Mod::get()->getSavedValue<float>("fab-y", 0.60f);
    this->setPosition(CCPoint(fx * win.width, fy * win.height));
}

void SpryFab::savePos() {
    auto win = CCDirector::sharedDirector()->getWinSize();
    auto p = this->getPosition();
    Mod::get()->setSavedValue<float>("fab-x", p.x / win.width);
    Mod::get()->setSavedValue<float>("fab-y", p.y / win.height);
}

void SpryFab::update(float) {
    if (m_shown != spry::g_fabOpacity) this->redraw();
    if (spry::g_fabReset) {
        spry::g_fabReset = false;
        Mod::get()->setSavedValue<float>("fab-x", 0.07f);
        Mod::get()->setSavedValue<float>("fab-y", 0.60f);
        this->applySavedPos();
    }
}

void SpryFab::onTap(CCObject*) {
    SpryMenu::create()->show();
}

bool SpryFab::ccTouchBegan(CCTouch* t, CCEvent* e) {
    // round hit test: only touches inside the circle count (the button's own box is square)
    CCPoint startLoc = t->getLocation();
    CCPoint local = this->getParent() ? this->getParent()->convertToNodeSpace(startLoc) : startLoc;
    if (ccpDistance(local, this->getPosition()) > HIT_R) return false;

    if (!CCMenu::ccTouchBegan(t, e)) return false;
    m_moved = false;
    m_startLoc = startLoc;
    m_grab = this->getPosition() - local;
    return true;
}

void SpryFab::ccTouchMoved(CCTouch* t, CCEvent* e) {
    CCPoint loc = t->getLocation();
    if (!m_moved) {
        if (ccpDistance(loc, m_startLoc) < 10.f) return;   // still a tap
        m_moved = true;
        CCMenu::ccTouchCancelled(t, e);                     // un-press the button, we're dragging now
    }
    CCPoint local = this->getParent() ? this->getParent()->convertToNodeSpace(loc) : loc;
    CCPoint p = local + m_grab;
    auto win = CCDirector::sharedDirector()->getWinSize();
    p.x = std::clamp(p.x, FAB_R, win.width - FAB_R);
    p.y = std::clamp(p.y, FAB_R, win.height - FAB_R);
    this->setPosition(p);
}

void SpryFab::ccTouchEnded(CCTouch* t, CCEvent* e) {
    if (m_moved) {
        m_moved = false;
        this->savePos();
        return;
    }
    CCMenu::ccTouchEnded(t, e);
}

void SpryFab::addTo(CCNode* parent) {
    if (!parent || parent->getChildByID("spry-fab"_spr)) return;
    auto fab = SpryFab::create();
    if (fab) parent->addChild(fab, 1000);
}
