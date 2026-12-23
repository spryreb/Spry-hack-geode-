#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include "Levels.hpp"
#include "Bot.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace geode::prelude;

// ================= Levels tab hacks =================
// A lot of these touch game fields that are named differently between game versions. Every such access
// is "probed" at compile time (if constexpr + requires): if the field or function exists the hack uses
// it, if it doesn't the hack quietly does nothing instead of breaking the build.

namespace {
    bool  s_userHeld = false;        // is your finger / key down right now
    bool  s_autoInject = false;      // true while the Auto Clicker is pressing
    bool  s_clickDown = false;       // what the Auto Clicker last sent
    float s_clickTimer = 0.f;
    bool  s_killed = false;          // Auto Kill already fired this attempt
    bool  s_coinsDone = false;       // Auto Pick Up Coins already ran this attempt
    bool  s_instantDone = false;     // Instant Complete already fired
    int   s_lagFrames = 0;           // Respawn Lag Fix: frames left to smooth
    size_t s_lastCheckpoints = 0;    // Practice Fix: how many checkpoints there were last frame
    bool  s_lastCheat = false;

    struct Extra {                   // Practice Fix: what we remember about each player at a checkpoint
        double yVel[2] = {0.0, 0.0};
        float rot[2] = {0.f, 0.f};
    };
    std::vector<Extra> s_extras;

    // ---------- probes ----------
    template <class P> double readYVel(P* p) {
        if constexpr (requires { static_cast<double>(p->m_yVelocity); }) return static_cast<double>(p->m_yVelocity);
        else return 0.0;
    }
    template <class P> void writeYVel(P* p, double v) {
        if constexpr (requires { p->m_yVelocity = v; }) p->m_yVelocity = v;
    }
    template <class L> size_t checkpointCount(L* pl) {
        if constexpr (requires { pl->m_checkpoints->count(); }) return pl->m_checkpoints ? static_cast<size_t>(pl->m_checkpoints->count()) : 0;
        else return 0;
    }
    template <class L> bool inPractice(L* pl) {
        if constexpr (requires { pl->m_isPracticeMode; }) return static_cast<bool>(pl->m_isPracticeMode);
        else return false;
    }
    template <class L> bool hasCompleted(L* l) {
        if constexpr (requires { l->m_hasCompletedLevel; }) return static_cast<bool>(l->m_hasCompletedLevel);
        else return false;
    }
    template <class L> void setCompleted(L* l, bool v) {
        if constexpr (requires { l->m_hasCompletedLevel = v; }) l->m_hasCompletedLevel = v;
    }
    template <class L> bool twoPlayerMode(L* l) {
        if constexpr (requires { l->m_levelSettings->m_twoPlayerMode; }) return l->m_levelSettings && l->m_levelSettings->m_twoPlayerMode;
        else return true;
    }
    template <class L> void clearAntiKick(L* pl) {
        if constexpr (requires { pl->m_shouldTryToKick = false; }) pl->m_shouldTryToKick = false;
    }
    template <class V> void writeLdm(V* level, bool on) {
        if constexpr (requires { level->m_lowDetailModeToggled = on; }) level->m_lowDetailModeToggled = on;
        if constexpr (requires { level->m_lowDetailMode = on; }) level->m_lowDetailMode = on;
    }
    template <class V> void writeNoShake(V* level) {
        if constexpr (requires { level->m_disableShakeToggled = true; }) level->m_disableShakeToggled = true;
        if constexpr (requires { level->m_disableShake = true; }) level->m_disableShake = true;
    }
    template <class L> void forcePlatformer(L* pl, bool both) {
        if constexpr (requires { pl->m_isPlatformer = true; }) pl->m_isPlatformer = true;
        auto apply = [](auto* p) {
            if (!p) return;
            if constexpr (requires { p->togglePlatformerMode(true); }) p->togglePlatformerMode(true);
        };
        apply(pl->m_player1);
        if (both) apply(pl->m_player2);
    }
    template <class P> void makeJumpable(P* p) {
        if constexpr (requires { p->m_isOnGround = true; }) p->m_isOnGround = true;
    }

    // Auto Pick Up Coins: the coin pickup function is probed; if it isn't there nothing happens
    template <class L, class O> void tryCollect(L* pl, O* obj) {
        if constexpr (requires { pl->collectedObject(obj); }) pl->collectedObject(obj);
    }
    template <class L> void collectAllCoins(L* pl) {
        if constexpr (requires { pl->m_objects; }) {
            auto arr = pl->m_objects;
            if (!arr) return;
            for (auto obj : CCArrayExt<GameObject*>(arr)) {
                if (!obj) continue;
                int id = obj->m_objectID;
                if (id == 142 || id == 1329) tryCollect(pl, obj);      // secret coin, user coin
            }
        }
    }

    // ---------- Layout Mode ----------
    bool isSaw(int id) {
        static int const ids[] = {88, 89, 98, 397, 398, 399, 675, 676, 677, 678, 679, 740, 741, 742};
        return std::find(std::begin(ids), std::end(ids), id) != std::end(ids);
    }
    bool isOrb(int id) {
        static int const ids[] = {36, 84, 141, 1022, 1330, 1333, 1704, 1751};
        return std::find(std::begin(ids), std::end(ids), id) != std::end(ids);
    }

    // Effect triggers that Layout Mode removes: colour, pulse, alpha, shake, background effects, particles,
    // camera effects, gradient. (Gameplay triggers like move / rotate / toggle / spawn stay, so layouts still work.)
    bool isEffectTrigger(int id) {
        static int const ids[] = {29, 30, 104, 105, 221, 717, 718, 743, 899, 900,      // colour triggers
                                  1006, 1007, 1520, 1585, 1818, 1819, 2065,              // pulse, alpha, shake, animate, bg effect, particle
                                  1913, 1916, 2015, 2062, 2068, 2903};                   // camera effects, gradient
        return std::find(std::begin(ids), std::end(ids), id) != std::end(ids);
    }

    // Layout Mode: objects with no hitbox (decoration) and effect triggers are never put in the level
    template <class O> bool layoutDrops(O* o) {
        if (!o) return false;
        if (o->m_objectType == GameObjectType::Decoration) return true;
        return isEffectTrigger(o->m_objectID);
    }

    // Layout Mode: objects that were set to "hidden" are shown (every name is probed)
    template <class O> void revealHidden(O* o) {
        if constexpr (requires { o->m_isHide = false; }) o->m_isHide = false;
        if constexpr (requires { o->m_isHidden = false; }) o->m_isHidden = false;
        if constexpr (requires { o->m_hide = false; }) o->m_hide = false;
    }

    // Layout Mode: the default background (background 1), no middleground
    template <class L> void layoutBackground(L* pl) {
        if constexpr (requires { pl->createBackground(1); }) pl->createBackground(1);
        if constexpr (requires { pl->m_middleground->setVisible(false); }) {
            if (pl->m_middleground) pl->m_middleground->setVisible(false);
        }
    }

    // Layout Mode, object by object:
    //  - decoration and objects without a hitbox are hidden (only the layout is left)
    //  - objects the creator hid become visible
    //  - saws stop spinning, orbs stop pulsing to the music
    template <class O> void layoutify(O* o, bool on) {
        if (!o) return;
        bool noHitbox = (o->m_objectType == GameObjectType::Decoration);
        if constexpr (requires { static_cast<bool>(o->m_isNoTouch); }) {
            if (o->m_isNoTouch) noHitbox = true;
        }
        if (noHitbox) {
            o->setVisible(!on);
            return;
        }
        if (!on) return;

        // hidden gameplay objects appear
        if constexpr (requires { o->m_isHide = false; }) {
            if (o->m_isHide) { o->m_isHide = false; o->setVisible(true); o->setOpacity(255); }
        }

        int id = o->m_objectID;
        if (isSaw(id)) {                       // saws don't move
            o->stopAllActions();
            if constexpr (requires { o->m_rotationSpeed = 0.f; }) o->m_rotationSpeed = 0.f;
            if constexpr (requires { o->m_rotateSpeed = 0.f; }) o->m_rotateSpeed = 0.f;
        }
        if (isOrb(id)) {                       // orbs don't pulse to the music
            if constexpr (requires { o->m_useAudioScale = false; }) o->m_useAudioScale = false;
            if constexpr (requires { o->m_hasAudioScale = false; }) o->m_hasAudioScale = false;
        }
    }

    template <class L> void layoutPass(L* pl, bool on) {
        if constexpr (requires { pl->m_objects; }) {
            auto arr = pl->m_objects;
            if (!arr) return;
            for (auto obj : CCArrayExt<GameObject*>(arr)) layoutify(obj, on);
        }
    }

    Extra snapshot(PlayLayer* pl) {
        Extra e;
        PlayerObject* ps[2] = {pl->m_player1, pl->m_player2};
        for (int i = 0; i < 2; ++i) {
            if (!ps[i]) continue;
            e.yVel[i] = readYVel(ps[i]);
            e.rot[i] = ps[i]->getRotation();
        }
        return e;
    }

    // ---------- Frame Extrapolation ----------
    // The game only moves things on physics steps. Between two steps we show where things WILL be (using the
    // speed measured over the last steps), and put everything back before the next update, so physics never
    // sees the shifted positions. Only the picture is smoother.
    int    s_exLastProgress = 0;
    float  s_exAcc = 0.f;                         // time we have shown beyond the last physics step
    float  s_exStep = 1.f / 240.f;                // measured length of one physics step
    float  s_exSumDt = 0.f;
    int    s_exSumSteps = 0, s_exFrames = 0;
    bool   s_exHave = false, s_exApplied = false;
    CCPoint s_exLastP[2], s_exVelP[2], s_exAppliedP[2];
    CCPoint s_exLastL, s_exVelL, s_exAppliedL;

    template <class L> CCNode* gameLayerOf(L* pl) {
        if constexpr (requires { static_cast<CCNode*>(pl->m_gameLayer); }) return static_cast<CCNode*>(pl->m_gameLayer);
        else return nullptr;
    }

    float len(CCPoint const& p) { return std::sqrt(p.x * p.x + p.y * p.y); }

    void drawCheatDot(CCNode* node, bool cheating) {
        auto d = static_cast<CCDrawNode*>(node);
        d->clear();
        d->drawDot(CCPoint(0.f, 0.f), 5.f, cheating ? ccc4f(1.f, 0.15f, 0.15f, 1.f) : ccc4f(0.2f, 1.f, 0.3f, 1.f));
    }
}

namespace spry::levels {

void beforeInit(GJGameLevel* level) {
    if (!level) return;
    if (g_lvAutoLDM || g_levelLDM) writeLdm(level, true);       // Auto Low Detail / the LDM box
    if (g_lvNoShake) writeNoShake(level);                        // Auto Disable Shake
}

void afterInit(PlayLayer* pl) {
    if (!pl) return;
    s_killed = s_coinsDone = s_instantDone = false;
    s_clickDown = false; s_clickTimer = 0.f;
    s_lagFrames = 0;
    s_extras.clear();
    s_lastCheckpoints = 0;
    s_exHave = false; s_exApplied = false; s_exAcc = 0.f; s_exLastProgress = 0;

    if (g_lvForcePlat || g_lvAllPlatformer) forcePlatformer(pl, g_lvAllPlatformer);
    if (g_layoutMode) {
        layoutPass(pl, true);
        layoutBackground(pl);                  // default background
    }

    if (g_lvCheatDot) {                                           // Cheat Indicator: a dot, green = clean, red = cheating
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto dot = CCDrawNode::create();
        dot->setID("cheat-dot"_spr);
        dot->setPosition(CCPoint(win.width - 52.f, win.height - 12.f));
        s_lastCheat = isCheating();
        drawCheatDot(dot, s_lastCheat);
        pl->addChild(dot, 1000);
    }
}

void postUpdate(PlayLayer* pl, float dt) {
    if (!pl || !pl->m_player1) return;
    int progress = pl->m_gameState.m_currentProgress;

    if (g_lvAntiKick) clearAntiKick(pl);

    // Auto Kill At %: die at the percent you picked
    if (g_lvAutoKill && !s_killed && !pl->m_player1->m_isDead && g_killPercent < 100) {
        if (pl->getCurrentPercent() >= static_cast<float>(g_killPercent)) {
            s_killed = true;
            bool nc = g_noclip;                  // noclip would block it, so switch it off for this one kill
            g_noclip = false;
            pl->destroyPlayer(pl->m_player1, nullptr);
            g_noclip = nc;
        }
    }

    // Instant Complete
    if (g_lvInstant && !s_instantDone && progress > 8) {
        s_instantDone = true;
        pl->levelComplete();
    }

    // Auto Pick Up Coins
    if (g_lvAutoCoins && !s_coinsDone && progress > 4) {
        s_coinsDone = true;
        collectAllCoins(pl);
    }

    // Auto Clicker: while you hold, it taps at the clicks-per-second you set
    if (g_lvAutoClick && s_userHeld && bot::mode() != bot::Mode::Playing) {
        float half = 0.5f / static_cast<float>(std::max(1, g_clickCps));
        s_clickTimer += dt;
        while (s_clickTimer >= half) {
            s_clickTimer -= half;
            s_clickDown = !s_clickDown;
            s_autoInject = true;
            pl->handleButton(s_clickDown, 1, true);
            s_autoInject = false;
        }
    } else if (s_clickDown && g_lvAutoClick) {
        s_clickDown = false;
        s_clickTimer = 0.f;
    }

    // Practice Fix: remember velocity + rotation at every checkpoint
    if (g_lvPracticeFix) {
        size_t n = checkpointCount(pl);
        if (n > s_lastCheckpoints) {
            while (s_extras.size() < n) s_extras.push_back(snapshot(pl));
        } else if (n < s_lastCheckpoints) {
            s_extras.resize(n);
        }
        s_lastCheckpoints = n;
    }

    // Cheat Indicator
    if (g_lvCheatDot) {
        if (auto dot = pl->getChildByID("cheat-dot"_spr)) {
            bool now = isCheating();
            if (now != s_lastCheat) { s_lastCheat = now; drawCheatDot(dot, now); }
        }
    }
}

void onReset(PlayLayer* pl) {
    if (!pl) return;
    s_killed = s_coinsDone = s_instantDone = false;

    if (g_lvForcePlat || g_lvAllPlatformer) forcePlatformer(pl, g_lvAllPlatformer);
    if (g_lvRespawnFix) s_lagFrames = 12;
    s_exHave = false; s_exAcc = 0.f; s_exLastProgress = pl->m_gameState.m_currentProgress;

    // Practice Fix: put the remembered velocity + rotation back after a respawn from a checkpoint
    if (g_lvPracticeFix && inPractice(pl)) {
        size_t n = checkpointCount(pl);
        if (n > 0 && n <= s_extras.size()) {
            auto const& e = s_extras[n - 1];
            PlayerObject* ps[2] = {pl->m_player1, pl->m_player2};
            for (int i = 0; i < 2; ++i) {
                if (!ps[i]) continue;
                writeYVel(ps[i], e.yVel[i]);
                ps[i]->setRotation(e.rot[i]);
            }
        }
    }
}

// put everything back where the game left it (called right before the game updates)
void restoreExtrap(PlayLayer* pl) {
    if (!pl || !s_exApplied) return;
    s_exApplied = false;
    PlayerObject* ps[2] = {pl->m_player1, pl->m_player2};
    for (int i = 0; i < 2; ++i) {
        if (ps[i]) ps[i]->CCNode::setPosition(ps[i]->getPosition() - s_exAppliedP[i]);   // only the picture, not the physics position
    }
    if (auto gl = gameLayerOf(pl)) gl->setPosition(gl->getPosition() - s_exAppliedL);
}

// called right after the game updated: shift the picture forward by the time since the last step
void extrapolate(PlayLayer* pl, float dt) {
    if (!pl || !g_lvExtrap || !pl->m_player1) return;
    int progress = pl->m_gameState.m_currentProgress;
    int steps = progress - s_exLastProgress;
    if (steps < 0) { s_exHave = false; s_exAcc = 0.f; steps = 0; }     // respawn / restart
    s_exLastProgress = progress;

    // how long is one physics step? (measured, so it works for any TPS)
    s_exSumDt += dt;
    s_exSumSteps += steps;
    if (++s_exFrames >= 60) {
        if (s_exSumSteps > 0) {
            float st = s_exSumDt / static_cast<float>(s_exSumSteps);
            if (st > 0.001f && st < 0.034f) s_exStep = st;
        }
        s_exSumDt = 0.f; s_exSumSteps = 0; s_exFrames = 0;
    }
    s_exAcc = std::clamp(s_exAcc + dt - static_cast<float>(steps) * s_exStep, 0.f, s_exStep * 1.5f);

    PlayerObject* ps[2] = {pl->m_player1, pl->m_player2};
    CCNode* gl = gameLayerOf(pl);
    if (steps > 0) {                                                  // a physics step happened: measure the speed
        float span = static_cast<float>(steps) * s_exStep;
        for (int i = 0; i < 2; ++i) {
            if (!ps[i]) continue;
            CCPoint p = ps[i]->getPosition();
            if (s_exHave) {
                CCPoint d = p - s_exLastP[i];
                s_exVelP[i] = (len(d) / static_cast<float>(steps) < 120.f) ? CCPoint(d.x / span, d.y / span) : CCPoint(0.f, 0.f);
            }
            s_exLastP[i] = p;
        }
        if (gl) {
            CCPoint p = gl->getPosition();
            if (s_exHave) {
                CCPoint d = p - s_exLastL;
                s_exVelL = (len(d) / static_cast<float>(steps) < 120.f) ? CCPoint(d.x / span, d.y / span) : CCPoint(0.f, 0.f);
            }
            s_exLastL = p;
        }
        s_exHave = true;
    }

    float L = std::min(s_exAcc, s_exStep);
    if (!s_exHave || L <= 0.f) return;
    for (int i = 0; i < 2; ++i) {
        s_exAppliedP[i] = CCPoint(0.f, 0.f);
        if (!ps[i]) continue;
        s_exAppliedP[i] = CCPoint(s_exVelP[i].x * L, s_exVelP[i].y * L);
        ps[i]->CCNode::setPosition(ps[i]->getPosition() + s_exAppliedP[i]);
    }
    s_exAppliedL = CCPoint(0.f, 0.f);
    if (gl) {
        s_exAppliedL = CCPoint(s_exVelL.x * L, s_exVelL.y * L);
        gl->setPosition(gl->getPosition() + s_exAppliedL);
    }
    s_exApplied = true;
}

void onUserButton(bool down) { if (!s_autoInject) s_userHeld = down; }
bool autoInjecting() { return s_autoInject; }

bool duelClicks(GJBaseGameLayer* layer) {
    if (!g_lvDuelClicks || !layer || !layer->m_player2) return false;
    return twoPlayerMode(layer);
}

float adjustDt(float dt) {
    if (g_lvRespawnFix && s_lagFrames > 0) {
        --s_lagFrames;
        return std::min(dt, 1.f / 30.f);        // no catch-up burst right after a respawn
    }
    return dt;
}

void jumpHack(PlayerObject* p) {
    if (g_lvJump && p) makeJumpable(p);          // lets you jump in mid-air
}

void autoSong(GJGameLevel* level) {
    if (!g_lvAutoSong || !level) return;
    int id = level->m_songID;
    if (id <= 0) return;                          // official songs are already in the game
    auto mdm = MusicDownloadManager::sharedState();
    if (mdm && !mdm->isSongDownloaded(id)) mdm->downloadSong(id);
}

void applyLayoutMode() {
    if (auto pl = PlayLayer::get()) layoutPass(pl, g_layoutMode);
}

void applyLDM(bool on) {
    if (auto pl = PlayLayer::get()) {
        if (pl->m_level) writeLdm(pl->m_level, on);
    }
}

}

// ---------- Can Pause During Complete ----------
class $modify(SpryLevelsPlay, PlayLayer) {
    // Layout Mode: no decoration and no effect triggers get into the level at all; hidden objects are shown
    void addObject(GameObject* obj) {
        if (spry::g_layoutMode && obj && layoutDrops(obj)) return;
        PlayLayer::addObject(obj);
        if (spry::g_layoutMode && obj) revealHidden(obj);
    }

    void pauseGame(bool unfocused) {
        bool was = hasCompleted(this);
        if (spry::g_lvPauseComplete && was) setCompleted(this, false);     // the game thinks the level isn't finished
        PlayLayer::pauseGame(unfocused);
        if (spry::g_lvPauseComplete && was) setCompleted(this, true);
    }
};

// ---------- Layout Mode: objects that come on screen get the layout treatment too ----------
class $modify(SpryLevelsObject, GameObject) {
    void activateObject() {
        GameObject::activateObject();
        if (spry::g_layoutMode) layoutify(this, true);
    }
};
