#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <cmath>
#include "Common.hpp"
#include "Bot.hpp"

using namespace geode::prelude;

static int s_frame = 1;     // frame counter cycle 1..10
static float s_hue = 0.f;   // rainbow icons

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

// ================= PlayLayer: frame counter, bot setup, rainbow icons, noclip =================
class $modify(SpryPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        s_frame = 1;
        spry::bot::onLevelStart(level);

        auto win = CCDirector::sharedDirector()->getWinSize();

        if (spry::frameCounterOn()) {
            auto label = CCLabelBMFont::create("1", "bigFont.fnt");
            label->setID("frame-counter"_spr);
            label->setAnchorPoint({0.f, 1.f});
            label->setPosition({8.f, win.height - 8.f});
            label->setScale(0.7f);
            label->setColor(spry::BRIGHT_RED);
            this->addChild(label, 1000);
        }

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

        if (auto label = static_cast<CCLabelBMFont*>(this->getChildByID("frame-counter"_spr))) {
            s_frame = s_frame % 10 + 1;            // 1,2,3 ... 10, 1,2,3 ...
            label->setString(std::to_string(s_frame).c_str());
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

// ================= Frame counter ding =================
class $modify(SpryPlayer, PlayerObject) {
    bool pushButton(PlayerButton button) {
        bool ret = PlayerObject::pushButton(button);

        auto pl = PlayLayer::get();
        if (pl && spry::frameCounterOn() && button == PlayerButton::Jump && this == pl->m_player1) {
            int target = spry::dingFrame();
            if (target == 0 || target == s_frame) {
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
