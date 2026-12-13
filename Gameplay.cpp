#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <algorithm>
#include <cmath>
#include "Common.hpp"
#include "Bot.hpp"
#include "Cosmetics.hpp"

using namespace geode::prelude;

static int s_frame = 1;                 // position in the 1..12 frame cycle
static int s_counts[7] = {0, 0, 0, 0, 0, 0, 0};
static float s_hue = 0.f;               // rainbow icons

static ccColor3B hsv(float h) {
    h = h - std::floor(h);
    float f = h * 6.f;
    int i = static_cast<int>(f);
    f -= i;
    float q = 1.f - f;
    float r = 0, g = 0, b = 0;
    switch (i % 6) {
        case 0: r = 1; g = f; b = 0; break;
        case 1: r = q; g = 1; b = 0; break;
        case 2: r = 0; g = 1; b = f; break;
        case 3: r = 0; g = q; b = 1; break;
        case 4: r = f; g = 0; b = 1; break;
        default: r = 1; g = 0; b = q; break;
    }
    return {static_cast<GLubyte>(r * 255), static_cast<GLubyte>(g * 255), static_cast<GLubyte>(b * 255)};
}

// The frame counter list in the top-left: rows 9-12 / 7-8 / 5-6 / 4 / 3 / 2 / 1,
// each with a click count, and a circle on every row that dings.
static void buildFrameCounter(CCNode* parent) {
    auto win = CCDirector::sharedDirector()->getWinSize();
    auto root = CCNode::create();
    root->setID("frame-counter"_spr);
    root->setPosition(CCPoint(6.f, win.height - 8.f));

    int mask = spry::dingMask();
    for (int idx = 6; idx >= 0; --idx) {
        float y = -12.f - static_cast<float>(6 - idx) * 21.f;
        ccColor3B col = spry::bucketColor(idx);

        std::string label = std::string(spry::bucketName(idx)) + ":";
        auto name = CCLabelBMFont::create(label.c_str(), "bigFont.fnt");
        name->setAnchorPoint(CCPoint(0.f, 0.5f));
        name->setScale(0.5f);
        name->setColor(col);
        name->setPosition(CCPoint(16.f, y));
        root->addChild(name);

        auto cnt = CCLabelBMFont::create("0", "bigFont.fnt");
        cnt->setAnchorPoint(CCPoint(1.f, 0.5f));
        cnt->setScale(0.5f);
        cnt->setColor(col);
        cnt->setPosition(CCPoint(122.f, y));
        cnt->setTag(100 + idx);
        root->addChild(cnt);

        auto dot = CCDrawNode::create();
        dot->drawDot(CCPoint(0.f, 0.f), 5.f, ccc4f(col.r / 255.f, col.g / 255.f, col.b / 255.f, 1.f));
        dot->setPosition(CCPoint(6.f, y));
        dot->setTag(200 + idx);
        dot->setVisible(((mask >> idx) & 1) != 0);
        root->addChild(dot);
    }
    parent->addChild(root, 1000);
}

// ================= PlayLayer: frame counter, bot setup, rainbow icons, custom icons, noclip =================
class $modify(SpryPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        s_frame = 1;
        std::fill(std::begin(s_counts), std::end(s_counts), 0);
        spry::bot::onLevelStart(level);

        auto win = CCDirector::sharedDirector()->getWinSize();

        if (spry::frameCounterOn()) buildFrameCounter(this);

        auto mode = spry::bot::mode();
        if (mode != spry::bot::Mode::Idle) {
            auto tag = CCLabelBMFont::create(mode == spry::bot::Mode::Recording ? "REC" : "BOT", "bigFont.fnt");
            tag->setAnchorPoint({1.f, 1.f});
            tag->setPosition({win.width - 8.f, win.height - 8.f});
            tag->setScale(0.5f);
            tag->setColor(mode == spry::bot::Mode::Recording ? spry::BRIGHT_RED : ccColor3B{120, 255, 120});
            this->addChild(tag, 1000);
        }
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (this->getChildByID("frame-counter"_spr)) {
            s_frame = s_frame % 12 + 1;            // 1,2,3 ... 12, 1,2,3 ...
        }

        if (spry::g_rainbow) {
            s_hue = std::fmod(s_hue + dt * 0.4f, 1.f);
            auto c1 = hsv(s_hue);
            auto c2 = hsv(s_hue + 0.5f);
            for (auto p : {m_player1, m_player2}) {
                if (!p) continue;
                p->setColor(c1);
                p->setSecondColor(c2);
            }
        }

        this->applyCustomIcons();
    }

    // Player Cosmetics: swap the stock icon for the PNG the user picked
    void applyCustomIcons() {
        for (int i = 0; i < 2; ++i) {
            PlayerObject* p = (i == 0) ? m_player1 : m_player2;
            std::string id = (i == 0) ? "custom-icon-1"_spr : "custom-icon-2"_spr;
            auto old = static_cast<CCSprite*>(m_objectLayer->getChildByID(id));
            if (!p) {
                if (old) old->removeFromParent();
                continue;
            }
            int cat = spry::cosmetics::categoryOf(p);
            CCTexture2D* tex = cat >= 0 ? spry::cosmetics::texture(cat) : nullptr;
            if (!tex) {
                if (old) old->removeFromParent();
                continue;
            }
            if (!old || old->getTexture() != tex) {
                if (old) old->removeFromParent();
                old = CCSprite::createWithTexture(tex);
                old->setID(id);
                m_objectLayer->addChild(old, 1000);
            }
            // hide the stock icon pieces (the game re-shows them, so do it every frame)
            if (auto kids = p->getChildren()) {
                for (auto k : CCArrayExt<CCNode*>(kids)) k->setVisible(false);
            }
            auto cs = old->getContentSize();
            float base = spry::cosmetics::targetSize(cat) / std::max(1.f, std::max(cs.width, cs.height));
            CCPoint world = p->getParent() ? p->getParent()->convertToWorldSpace(p->getPosition()) : p->getPosition();
            old->setPosition(m_objectLayer->convertToNodeSpace(world));
            old->setRotation(p->getRotation());
            old->setScale(base * std::fabs(p->getScale()));
            old->setVisible(p->isVisible() && !p->m_isDead);
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        spry::bot::onReset(m_gameState.m_currentProgress);
    }

    // Noclip: survive spikes and walls
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (spry::g_noclip) return;
        PlayLayer::destroyPlayer(player, object);
    }
};

// ================= Frame counter: count the click on its row, ding on circled rows =================
class $modify(SpryPlayer, PlayerObject) {
    bool pushButton(PlayerButton button) {
        bool ret = PlayerObject::pushButton(button);

        auto pl = PlayLayer::get();
        if (pl && spry::frameCounterOn() && button == PlayerButton::Jump && this == pl->m_player1) {
            int idx = spry::frameBucket(s_frame);
            ++s_counts[idx];

            if (auto root = pl->getChildByID("frame-counter"_spr)) {
                if (auto lbl = static_cast<CCLabelBMFont*>(root->getChildByTag(100 + idx))) {
                    lbl->setString(std::to_string(s_counts[idx]).c_str());
                }
                if (auto dot = root->getChildByTag(200 + idx)) {
                    if (dot->isVisible()) {
                        dot->stopAllActions();
                        dot->setScale(1.8f);
                        dot->runAction(CCScaleTo::create(0.2f, 1.f));
                    }
                }
            }
            if (((spry::dingMask() >> idx) & 1) != 0) {
                FMODAudioEngine::sharedEngine()->playEffect("counter003.ogg");
            }
        }
        return ret;
    }
};

// ================= Bot: record + replay inputs =================
class $modify(SpryBase, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer* self = this;
        GJBaseGameLayer* pl = PlayLayer::get();
        if (self == pl && spry::bot::mode() == spry::bot::Mode::Playing) {
            spry::bot::Input in;
            int frame = m_gameState.m_currentProgress;
            while (spry::bot::popDue(frame, in)) {
                spry::bot::setInjecting(true);
                this->handleButton(in.down, in.button, in.p1);
                spry::bot::setInjecting(false);
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer* self = this;
        GJBaseGameLayer* pl = PlayLayer::get();
        if (self == pl && !spry::bot::injecting()) {
            auto mode = spry::bot::mode();
            if (mode == spry::bot::Mode::Playing) return; // bot is in control, ignore real clicks
            if (mode == spry::bot::Mode::Recording) {
                spry::bot::recordButton(m_gameState.m_currentProgress, down, button, isPlayer1);
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

// ================= Speedhack =================
class $modify(SprySched, CCScheduler) {
    void update(float dt) {
        if (spry::g_speedOn) dt *= spry::g_speed;
        CCScheduler::update(dt);
    }
};

// ================= Cosmic: no particles =================
class $modify(SpryParticles, CCParticleSystemQuad) {
    void draw() {
        if (spry::g_noParticles) return;
        CCParticleSystemQuad::draw();
    }
};
