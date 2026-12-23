#include <Geode/Geode.hpp>
#include <Geode/modify/FLAlertLayer.hpp>
#include <algorithm>
#include <string>
#include <vector>
#include "Levels.hpp"

using namespace geode::prelude;

// The level options window (Low Detail Mode, Disable Shake, Enable CBS, Disable CBS ...) gets a
// "Layout Mode" checkbox as the third row of the left column. It only shows up while the
// "Enable Layout Button" hack (Levels tab) is on.

namespace {
    void walk(CCNode* n, std::vector<CCMenuItemToggler*>& togs, CCLabelBMFont*& ldm, bool& already) {
        if (!n) return;
        if (auto t = typeinfo_cast<CCMenuItemToggler*>(n)) {
            togs.push_back(t);
            if (t->getID() == "spry-layout-toggle"_spr) already = true;
        }
        if (auto l = typeinfo_cast<CCLabelBMFont*>(n)) {
            if (std::string(l->getString()) == "Low Detail Mode") ldm = l;
        }
        if (auto kids = n->getChildren()) {
            for (auto k : CCArrayExt<CCNode*>(kids)) walk(k, togs, ldm, already);
        }
    }

    CCPoint worldOf(CCNode* n) {
        return n->getParent() ? n->getParent()->convertToWorldSpace(n->getPosition()) : n->getPosition();
    }
}

class $modify(SpryOptionsAlert, FLAlertLayer) {
    void show() {
        FLAlertLayer::show();
        if (spry::g_lvLayoutBtn) this->scheduleOnce(schedule_selector(SpryOptionsAlert::spryAddLayout), 0.f);
    }

    void spryAddLayout(float) {
        std::vector<CCMenuItemToggler*> togs;
        CCLabelBMFont* ldm = nullptr;
        bool already = false;
        walk(this, togs, ldm, already);
        if (already || !ldm || togs.size() < 2) return;       // not the level options window (or already done)

        // the left column = the checkboxes with the smallest x
        float minX = 1e9f;
        for (auto t : togs) minX = std::min(minX, worldOf(t).x);
        std::vector<CCMenuItemToggler*> col;
        for (auto t : togs) if (worldOf(t).x < minX + 20.f) col.push_back(t);
        if (col.size() < 2) return;
        std::sort(col.begin(), col.end(), [](CCMenuItemToggler* a, CCMenuItemToggler* b) { return worldOf(a).y > worldOf(b).y; });

        CCPoint w1 = worldOf(col[0]);
        CCPoint w2 = worldOf(col[1]);
        CCPoint row3(w1.x, w2.y - (w1.y - w2.y));              // the next free row, same column

        auto menu = col[0]->getParent();
        auto box = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(SpryOptionsAlert::onSpryLayout), 1.f);
        box->setScale(col[0]->getScale());
        box->toggle(spry::g_layoutMode);
        box->setID("spry-layout-toggle"_spr);
        box->setPosition(menu->convertToNodeSpace(row3));
        menu->addChild(box);

        auto label = CCLabelBMFont::create("Layout Mode", "bigFont.fnt");
        label->setScale(ldm->getScale());
        label->setAnchorPoint(ldm->getAnchorPoint());
        CCPoint lw = worldOf(ldm);
        label->setPosition(ldm->getParent()->convertToNodeSpace(CCPoint(lw.x, row3.y)));
        ldm->getParent()->addChild(label);
    }

    void onSpryLayout(CCObject* sender) {
        bool on = !static_cast<CCMenuItemToggler*>(sender)->isToggled();     // the box flips after this runs
        spry::setLayoutMode(on);
        spry::levels::applyLayoutMode();
    }
};
