#include "Fx.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

using namespace geode::prelude;

namespace {
    std::mt19937& rng() {
        static std::mt19937 g{std::random_device{}()};
        return g;
    }
    float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng()); }
    int rndi(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng()); }

    // a piece that is as big as the whole popup is the "backdrop" (the panel), not a button
    bool isBackdrop(CCNode* n, CCNode* main) {
        auto s = n->getContentSize();
        auto m = main->getContentSize();
        return s.width >= m.width * 0.8f && s.height >= m.height * 0.8f;
    }

    void collect(CCNode* main, CCNode* menu, CCNode* bg, std::vector<CCNode*>& pieces, std::vector<CCNode*>& backs) {
        auto add = [&](CCNode* n) {
            if (!n || !n->isVisible() || n == menu || n == bg) return;
            if (isBackdrop(n, main)) backs.push_back(n);
            else pieces.push_back(n);
        };
        if (menu) {
            if (auto kids = menu->getChildren()) for (auto k : CCArrayExt<CCNode*>(kids)) add(k);
        }
        if (auto kids = main->getChildren()) for (auto k : CCArrayExt<CCNode*>(kids)) add(k);
        if (bg && bg->isVisible()) backs.push_back(bg);
    }

    // little squares that fly out and fade: the sparks of an explosion
    void burst(CCNode* parent, CCPoint pos, int count, float power) {
        if (!parent) return;
        static ccColor3B const palette[4] = {{255, 60, 40}, {255, 160, 30}, {255, 255, 255}, {200, 20, 20}};
        for (int i = 0; i < count; ++i) {
            float sz = rnd(2.5f, 6.f);
            auto c = palette[rndi(0, 3)];
            auto sq = CCLayerColor::create(ccc4(c.r, c.g, c.b, 255), sz, sz);
            sq->ignoreAnchorPointForPosition(false);
            sq->setAnchorPoint(CCPoint(0.5f, 0.5f));
            sq->setPosition(pos);
            sq->setRotation(rnd(0.f, 360.f));
            float ang = rnd(0.f, 6.2831853f);
            float dist = rnd(0.25f, 1.f) * power;
            float t = rnd(0.35f, 0.6f);
            sq->runAction(CCSequence::create(
                CCSpawn::create(
                    CCEaseOut::create(CCMoveBy::create(t, CCPoint(std::cos(ang) * dist, std::sin(ang) * dist)), 2.f),
                    CCFadeOut::create(t),
                    CCRotateBy::create(t, rnd(-540.f, 540.f)),
                    CCScaleTo::create(t, 0.2f),
                    nullptr),
                CCRemoveSelf::create(),
                nullptr));
            parent->addChild(sq, 60);
        }
    }

    CCPoint sideOffset(float dist) {                 // a random way off-screen: left, right, up or down
        switch (rndi(0, 3)) {
            case 0: return CCPoint(-dist, 0.f);
            case 1: return CCPoint(dist, 0.f);
            case 2: return CCPoint(0.f, dist);
            default: return CCPoint(0.f, -dist);
        }
    }

    CCPoint centerOf(CCNode* n) {
        auto s = n->getContentSize();
        return CCPoint(s.width / 2.f, s.height / 2.f);
    }

    // When the enter effect is over this puts every button exactly where it belongs (position, size, angle),
    // so a button can never stay stuck off-screen or at size 0 (where it can't be tapped).
    class FxFinal : public CCNode {
    public:
        struct Item {
            Ref<CCNode> node;
            CCPoint pos;
            float scale;
            float rot;
        };
        std::vector<Item> items;

        static FxFinal* create() {
            auto ret = new FxFinal();
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        void apply(float) {
            for (auto& it : items) {
                if (!it.node || !it.node->getParent()) continue;
                CCPoint p = it.node->getPosition();
                if (std::abs(p.x - it.pos.x) > 4.f || std::abs(p.y - it.pos.y) > 4.f) it.node->setPosition(it.pos);
                if (std::abs(it.node->getScale() - it.scale) > 0.01f) it.node->setScale(it.scale);
                if (std::abs(it.node->getRotation() - it.rot) > 0.5f) it.node->setRotation(it.rot);
            }
            this->removeFromParent();
        }
    };
}

namespace spry::fx {

bool pickClassic() { return rndi(0, 5) == 0; }

void playEnter(CCNode* main, CCNode* menu, CCNode* bg) {
    if (!main) return;
    std::vector<CCNode*> pieces, backs;
    collect(main, menu, bg, pieces, backs);
    std::shuffle(pieces.begin(), pieces.end(), rng());
    int fx = rndi(0, 7);
    auto fin = FxFinal::create();

    // the panel grows in
    for (auto b : backs) {
        float s0 = b->getScale();
        if (fin) fin->items.push_back(FxFinal::Item{Ref<CCNode>(b), b->getPosition(), s0, b->getRotation()});
        b->setScale(s0 * 0.7f);
        b->runAction(CCEaseBackOut::create(CCScaleTo::create(0.45f, s0)));
    }
    if (fx == 4) burst(main, centerOf(main), 30, 150.f);          // "burst in" starts with a flash of sparks

    int n = static_cast<int>(pieces.size());
    for (int i = 0; i < n; ++i) {
        auto p = pieces[static_cast<size_t>(i)];
        CCPoint end = p->getPosition();
        float s0 = p->getScale();
        float r0 = p->getRotation();
        float d = std::min(0.02f * static_cast<float>(i), 0.25f) + rnd(0.f, 0.04f);
        auto wait = CCDelayTime::create(d);
        if (fin) fin->items.push_back(FxFinal::Item{Ref<CCNode>(p), end, s0, r0});

        switch (fx) {
            case 0: {   // fly in from a random side
                p->setPosition(end + sideOffset(rnd(300.f, 520.f)));
                p->runAction(CCSequence::create(wait, CCEaseBackOut::create(CCMoveTo::create(0.5f, end)), nullptr));
                break;
            }
            case 1: {   // pop with a springy bounce
                p->setScale(0.f);
                p->runAction(CCSequence::create(wait, CCEaseElasticOut::create(CCScaleTo::create(0.6f, s0), 0.4f), nullptr));
                break;
            }
            case 2: {   // spin in
                p->setScale(0.f);
                p->setRotation(r0 - 360.f);
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCEaseOut::create(CCRotateTo::create(0.55f, r0), 2.f),
                    CCEaseBackOut::create(CCScaleTo::create(0.55f, s0)), nullptr), nullptr));
                break;
            }
            case 3: {   // drop from the top and bounce
                p->setPosition(end + CCPoint(0.f, 320.f));
                p->runAction(CCSequence::create(wait, CCEaseBounceOut::create(CCMoveTo::create(0.7f, end)), nullptr));
                break;
            }
            case 4: {   // burst out of the middle
                auto par = p->getParent();
                CCPoint c = par ? centerOf(par) : end;
                p->setPosition(c);
                p->setScale(s0 * 0.1f);
                p->setRotation(rnd(-180.f, 180.f));
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCEaseExponentialOut::create(CCMoveTo::create(0.6f, end)),
                    CCEaseBackOut::create(CCScaleTo::create(0.6f, s0)),
                    CCEaseOut::create(CCRotateTo::create(0.6f, r0), 2.f), nullptr), nullptr));
                break;
            }
            case 5: {   // swirl in
                float a = static_cast<float>(i) * 0.8f + rnd(0.f, 1.f);
                p->setPosition(end + CCPoint(std::cos(a) * 170.f, std::sin(a) * 170.f));
                p->setScale(0.f);
                p->setRotation(r0 + 540.f);
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCEaseOut::create(CCMoveTo::create(0.65f, end), 2.f),
                    CCScaleTo::create(0.5f, s0),
                    CCEaseOut::create(CCRotateTo::create(0.65f, r0), 2.f), nullptr), nullptr));
                break;
            }
            case 6: {   // slide in from the left and right, one after the other
                p->setPosition(end + CCPoint((i % 2 == 0) ? -520.f : 520.f, 0.f));
                p->runAction(CCSequence::create(wait, CCEaseBackOut::create(CCMoveTo::create(0.5f, end)), nullptr));
                break;
            }
            default: {  // rise up from below, small to big
                p->setPosition(end + CCPoint(0.f, -200.f));
                p->setScale(s0 * 0.4f);
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCEaseExponentialOut::create(CCMoveTo::create(0.6f, end)),
                    CCEaseBackOut::create(CCScaleTo::create(0.6f, s0)), nullptr), nullptr));
                break;
            }
        }
    }

    if (fin) {                                   // put everything in its exact final place once the effect is done
        main->addChild(fin);
        fin->scheduleOnce(schedule_selector(FxFinal::apply), 1.1f);
    }
}

float playExit(CCNode* main, CCNode* menu, CCNode* bg) {
    if (!main) return 0.f;
    std::vector<CCNode*> pieces, backs;
    collect(main, menu, bg, pieces, backs);
    std::shuffle(pieces.begin(), pieces.end(), rng());
    int fx = rndi(0, 7);
    float dur = 0.42f;
    float maxDelay = 0.f;
    CCPoint mainCenter = centerOf(main);

    // the panel: shakes and swells on an explosion, shrinks away otherwise
    for (auto b : backs) {
        float s0 = b->getScale();
        if (fx == 4 || fx == 7) {
            b->runAction(CCSequence::create(
                CCMoveBy::create(0.04f, CCPoint(4.f, 2.f)), CCMoveBy::create(0.04f, CCPoint(-8.f, -4.f)),
                CCMoveBy::create(0.04f, CCPoint(6.f, 3.f)), CCMoveBy::create(0.04f, CCPoint(-2.f, -1.f)),
                CCScaleTo::create(0.12f, s0 * 1.12f), CCHide::create(), nullptr));
        } else {
            b->runAction(CCSequence::create(CCDelayTime::create(0.1f), CCEaseBackIn::create(CCScaleTo::create(0.35f, s0 * 0.6f)), nullptr));
        }
    }
    if (fx == 4) burst(main, mainCenter, 45, 220.f);              // big flash in the middle

    int n = static_cast<int>(pieces.size());
    for (int i = 0; i < n; ++i) {
        auto p = pieces[static_cast<size_t>(i)];
        CCPoint pos = p->getPosition();
        float d = std::min(0.015f * static_cast<float>(i), 0.18f);
        maxDelay = std::max(maxDelay, d);
        auto wait = CCDelayTime::create(d);

        switch (fx) {
            case 0: {   // fly out to a random side
                p->runAction(CCSequence::create(wait, CCEaseBackIn::create(CCMoveBy::create(dur, sideOffset(rnd(320.f, 520.f)))), nullptr));
                break;
            }
            case 1: {   // pop out
                p->runAction(CCSequence::create(wait, CCEaseBackIn::create(CCScaleTo::create(0.3f, 0.f)), nullptr));
                break;
            }
            case 2: {   // spin away
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCRotateBy::create(dur, (i % 2 == 0) ? 360.f : -360.f),
                    CCEaseIn::create(CCScaleTo::create(dur, 0.f), 2.f), nullptr), nullptr));
                break;
            }
            case 3: {   // fall off the bottom
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCEaseIn::create(CCMoveBy::create(0.5f, CCPoint(rnd(-40.f, 40.f), -460.f)), 2.f),
                    CCRotateBy::create(0.5f, rnd(-120.f, 120.f)), nullptr), nullptr));
                dur = std::max(dur, 0.5f);
                break;
            }
            case 4: {   // EXPLODE: every piece blows apart with sparks
                CCPoint dir = pos - mainCenter;
                float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
                if (len < 1.f) { float a = rnd(0.f, 6.2831853f); dir = CCPoint(std::cos(a), std::sin(a)); len = 1.f; }
                dir = CCPoint(dir.x / len + rnd(-0.3f, 0.3f), dir.y / len + rnd(-0.3f, 0.3f));
                float dist = rnd(260.f, 460.f);
                if (auto par = p->getParent()) burst(par, pos, 7, 110.f);
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCEaseOut::create(CCMoveBy::create(0.45f, CCPoint(dir.x * dist, dir.y * dist)), 1.6f),
                    CCRotateBy::create(0.45f, rnd(-540.f, 540.f)),
                    CCScaleTo::create(0.45f, 0.f), nullptr), nullptr));
                dur = std::max(dur, 0.45f);
                break;
            }
            case 5: {   // implode into the middle
                auto par = p->getParent();
                CCPoint c = par ? centerOf(par) : pos;
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCEaseIn::create(CCMoveTo::create(dur, c), 2.f),
                    CCScaleTo::create(dur, 0.f),
                    CCRotateBy::create(dur, 360.f), nullptr), nullptr));
                break;
            }
            case 6: {   // dissolve one by one
                p->runAction(CCSequence::create(wait, CCSpawn::create(
                    CCScaleTo::create(0.25f, 0.f),
                    CCMoveBy::create(0.25f, CCPoint(0.f, 12.f)), nullptr), nullptr));
                break;
            }
            default: {  // jump up, then everything crashes down with sparks
                if (auto par = p->getParent()) burst(par, pos, 4, 70.f);
                p->runAction(CCSequence::create(wait,
                    CCEaseOut::create(CCMoveBy::create(0.12f, CCPoint(0.f, 36.f)), 2.f),
                    CCSpawn::create(
                        CCEaseIn::create(CCMoveBy::create(0.4f, CCPoint(rnd(-60.f, 60.f), -520.f)), 2.f),
                        CCRotateBy::create(0.4f, rnd(-300.f, 300.f)), nullptr),
                    nullptr));
                dur = std::max(dur, 0.55f);
                break;
            }
        }
    }
    return maxDelay + dur + 0.05f;
}

}
