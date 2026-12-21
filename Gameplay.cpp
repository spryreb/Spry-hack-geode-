#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "Common.hpp"
#include "Bot.hpp"
#include "Cosmetics.hpp"
#include "Levels.hpp"
#include "Sounds.hpp"

using namespace geode::prelude;

static int s_frame = 1;                 // position in the 1..12 frame cycle
static int s_counts[7] = {0, 0, 0, 0, 0, 0, 0};
static float s_hue = 0.f;               // rainbow icons

// Stock icon pieces we hid for a custom PNG. We un-hide them at the start of every game update
// (before the game runs its own logic), and hide them again at the end of the update. That way the
// game always sees its own visibility state, so modes WITHOUT a custom PNG are never left invisible.
static std::vector<std::pair<Ref<CCNode>, bool>> s_hidden;

static void restoreStockIcons() {
    for (auto& entry : s_hidden) {
        if (entry.first) entry.first->setVisible(entry.second);
    }
    s_hidden.clear();
}

// While a dash orb is held the custom PNG spins. The field is probed at compile time, so if the game
// version has no such field the spin is simply off (it never breaks the build).
template <class P>
static bool playerDashing(P* p) {
    if constexpr (requires { p->m_isDashing; }) return static_cast<bool>(p->m_isDashing);
    else return false;
}
static float s_spin[2] = {0.f, 0.f};     // current extra spin angle of each custom icon

// Smooth Editor Trail: the editor playtest trail is drawn more precisely (probed the same way)
template <class P>
static void smoothTrail(P* p) {
    if (!p) return;
    if constexpr (requires { p->m_regularTrail->setFastMode(false); }) {
        if (p->m_regularTrail) p->m_regularTrail->setFastMode(false);
    }
}

// "Auto Safe Mode is on" banner shown when you enter a level, with the names of the active hacks under it
static void buildSafeModeNotice(CCNode* parent) {
    auto win = CCDirector::sharedDirector()->getWinSize();
    auto root = CCNodeRGBA::create();
    root->setCascadeOpacityEnabled(true);

    auto title = CCLabelBMFont::create("Auto Safe Mode is on", "bigFont.fnt");
    title->setScale(0.55f);
    title->setColor(ccColor3B{120, 255, 120});
    title->setPosition(CCPoint(win.width / 2.f, win.height - 26.f));
    root->addChild(title);

    auto names = spry::activeHackNames();
    std::string text;
    for (size_t i = 0; i < names.size(); ++i) text += (i ? ", " : "") + names[i];
    if (text.empty()) text = "No hacks active";
    auto sub = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    sub->limitLabelWidth(win.width * 0.8f, 0.4f, 0.15f);
    sub->setColor(ccColor3B{255, 255, 255});
    sub->setPosition(CCPoint(win.width / 2.f, win.height - 46.f));
    root->addChild(sub);

    spry::bobAll(root);
    root->runAction(CCSequence::create(CCDelayTime::create(4.f), CCFadeOut::create(0.6f), CCRemoveSelf::create(), nullptr));
    parent->addChild(root, 1001);
}

// Layers for the custom icon: Default is on top of everything. L1..L4 spread across the z-range the
// level objects really use, so a lower layer = more of the level is drawn in front of the icon.
static int layerZ(CCNode* objectLayer, int layer) {
    if (layer <= 0) return 1000;
    int zmin = 0, zmax = 0;
    bool any = false;
    if (auto kids = objectLayer->getChildren()) {
        for (auto k : CCArrayExt<CCNode*>(kids)) {
            if (k->getTag() == 9191) continue;          // our own icon sprites
            int z = k->getZOrder();
            if (!any) { zmin = zmax = z; any = true; }
            else { zmin = std::min(zmin, z); zmax = std::max(zmax, z); }
        }
    }
    return zmax - (zmax - zmin) * layer / 5;
}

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

static int  s_tick = 0;                  // 0 / 1: which physics tick of the step we are in (for the bot)
static bool s_keyDown[2] = {false, false};

// ---- Keystrokes: two outlined squares, P1 and P2. Idle = white outline, empty inside.
// Pressed = glows white inside and the outline turns black. ----
static void drawKey(CCNode* key, bool down) {
    auto box = static_cast<CCDrawNode*>(key->getChildByTag(1));
    auto lbl = static_cast<CCLabelBMFont*>(key->getChildByTag(2));
    if (!box || !lbl) return;
    constexpr float S = 34.f;
    auto square = [](float half) {
        return std::array<CCPoint, 4>{CCPoint(-half, -half), CCPoint(half, -half), CCPoint(half, half), CCPoint(-half, half)};
    };
    box->clear();
    if (down) {
        for (float extra : {10.f, 6.f, 3.f}) {            // soft white glow around the square
            auto g = square(S / 2.f + extra);
            box->drawPolygon(g.data(), 4, ccc4f(1.f, 1.f, 1.f, 0.14f), 0.f, ccc4f(1.f, 1.f, 1.f, 0.f));
        }
        auto p = square(S / 2.f);
        box->drawPolygon(p.data(), 4, ccc4f(1.f, 1.f, 1.f, 1.f), 2.f, ccc4f(0.f, 0.f, 0.f, 1.f));
        lbl->setColor(ccColor3B{0, 0, 0});
    } else {
        auto p = square(S / 2.f);
        box->drawPolygon(p.data(), 4, ccc4f(0.f, 0.f, 0.f, 0.f), 2.f, ccc4f(1.f, 1.f, 1.f, 1.f));
        lbl->setColor(ccColor3B{255, 255, 255});
    }
}

static void setKey(PlayLayer* pl, int idx, bool down) {
    s_keyDown[idx] = down;
    if (auto root = pl->getChildByID("keystrokes"_spr)) {
        if (auto key = root->getChildByTag(10 + idx)) drawKey(key, down);
    }
}

static void buildKeystrokes(CCNode* parent) {
    auto win = CCDirector::sharedDirector()->getWinSize();
    auto root = CCNode::create();
    root->setID("keystrokes"_spr);
    for (int i = 0; i < 2; ++i) {
        auto key = CCNode::create();
        key->setTag(10 + i);
        auto box = CCDrawNode::create();
        box->setTag(1);
        key->addChild(box);
        auto lbl = CCLabelBMFont::create(i == 0 ? "P1" : "P2", "bigFont.fnt");
        lbl->setTag(2);
        lbl->setScale(0.5f);
        key->addChild(lbl);
        CCPoint p = spry::keyPos(i);
        key->setPosition(CCPoint(p.x * win.width, p.y * win.height));
        drawKey(key, false);
        root->addChild(key);
    }
    spry::bobAll(root);
    parent->addChild(root, 1000);
}

// The line a replay follows: drawn in the level while a bot plays, from the path that was recorded.
// Small orange dots mark where the bot clicks.
static void buildTrajectory(PlayLayer* pl) {
    auto const& path = spry::bot::playPath();
    if (path.size() < 2 || !pl->m_player1 || !pl->m_objectLayer) return;

    auto par = pl->m_player1->getParent();
    auto conv = [&](float x, float y) -> CCPoint {
        CCPoint p(x, y);
        if (!par || par == pl->m_objectLayer) return p;
        return pl->m_objectLayer->convertToNodeSpace(par->convertToWorldSpace(p));
    };

    auto node = CCDrawNode::create();
    node->setID("trajectory"_spr);
    for (size_t i = 1; i < path.size(); ++i) {
        node->drawSegment(conv(path[i - 1].x, path[i - 1].y), conv(path[i].x, path[i].y), 1.0f, ccc4f(0.25f, 0.9f, 1.f, 0.9f));
    }
    node->drawDot(conv(path.front().x, path.front().y), 3.f, ccc4f(0.3f, 1.f, 0.3f, 1.f));    // start
    node->drawDot(conv(path.back().x, path.back().y), 3.f, ccc4f(1.f, 0.3f, 0.3f, 1.f));      // end

    for (auto const& in : spry::bot::playInputs()) {                                         // click markers
        if (!in.down) continue;
        auto it = std::lower_bound(path.begin(), path.end(), in.frame,
                                   [](spry::bot::PathPoint const& p, int f) { return p.frame < f; });
        if (it == path.end()) it = path.end() - 1;
        node->drawDot(conv(it->x, it->y), 2.5f, ccc4f(1.f, 0.65f, 0.15f, 1.f));
    }
    pl->m_objectLayer->addChild(node, 900);
}

// The frame counter list in the top-left, like the Jade-counter style: 1 at the top down to 9-12,
// a colored label on the left, the click count on the right in the same color, and a hollow orange
// ring around the count of every row that dings.
static void buildFrameCounter(CCNode* parent) {
    auto win = CCDirector::sharedDirector()->getWinSize();
    auto root = CCNode::create();
    root->setID("frame-counter"_spr);
    root->setPosition(CCPoint(4.f, win.height - 6.f));

    constexpr float ROW_H = 18.f;
    constexpr float TEXT_SCALE = 0.42f;
    constexpr float COUNT_X = 66.f;      // right edge of the numbers

    int mask = spry::dingMask();
    for (int idx = 0; idx < 7; ++idx) {
        float y = -10.f - static_cast<float>(idx) * ROW_H;
        ccColor3B col = spry::bucketColor(idx);

        std::string label = std::string(spry::bucketName(idx)) + ":";
        auto name = CCLabelBMFont::create(label.c_str(), "bigFont.fnt");
        name->setAnchorPoint(CCPoint(0.f, 0.5f));
        name->setScale(TEXT_SCALE);
        name->setColor(col);
        name->setPosition(CCPoint(0.f, y));
        root->addChild(name);

        auto cnt = CCLabelBMFont::create("0", "bigFont.fnt");
        cnt->setAnchorPoint(CCPoint(1.f, 0.5f));
        cnt->setScale(TEXT_SCALE);
        cnt->setColor(col);
        cnt->setPosition(CCPoint(COUNT_X, y));
        cnt->setTag(100 + idx);
        root->addChild(cnt);

        auto ring = CCDrawNode::create();
        spry::drawRing(ring, 8.f, 1.6f, spry::dingOrange());
        ring->setPosition(CCPoint(COUNT_X - 6.f, y));
        ring->setTag(200 + idx);
        ring->setVisible(((mask >> idx) & 1) != 0);
        root->addChild(ring);
        spry::bobNode(ring, idx);        // the ring goes up and down with its number
    }
    spry::bobAll(root);                  // all the text goes up and down
    parent->addChild(root, 1000);
}

// ================= PlayLayer: frame counter, bot setup, rainbow icons, custom icons, noclip =================
class $modify(SpryPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        spry::levels::beforeInit(level);             // Auto Low Detail / Auto Disable Shake need to be set before loading
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        spry::levels::afterInit(this);               // Force Platformer, Cheat Indicator, Layout Mode ...
        s_frame = 1;
        s_hidden.clear();
        std::fill(std::begin(s_counts), std::end(s_counts), 0);
        spry::bot::onLevelStart(level);

        auto win = CCDirector::sharedDirector()->getWinSize();

        if (spry::frameCounterOn()) buildFrameCounter(this);
        s_keyDown[0] = s_keyDown[1] = false;
        if (spry::g_keystrokes) buildKeystrokes(this);

        auto mode = spry::bot::mode();
        if (mode != spry::bot::Mode::Idle) {
            auto tag = CCLabelBMFont::create(mode == spry::bot::Mode::Recording ? "REC" : "BOT", "bigFont.fnt");
            tag->setAnchorPoint({1.f, 1.f});
            tag->setPosition({win.width - 8.f, win.height - 8.f});
            tag->setScale(0.5f);
            tag->setColor(mode == spry::bot::Mode::Recording ? spry::BRIGHT_RED : ccColor3B{120, 255, 120});
            this->addChild(tag, 1000);
            spry::bobNode(tag, 3);
        }
        if (mode == spry::bot::Mode::Playing) buildTrajectory(this);     // the line the bot follows
        if (spry::g_autoSafe) buildSafeModeNotice(this);                 // "Auto Safe Mode is on" + the hack names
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

        spry::levels::extrapolate(this, dt);         // Frame Extrapolation (before the icon is placed so it moves too)
        this->applyCustomIcons();

        spry::levels::postUpdate(this, dt);          // Auto Kill, Auto Clicker, Instant Complete, Practice Fix ...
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
            // player 2 (duels) uses the SECOND icon of this gamemode if you picked one, otherwise your normal one
            if (cat >= 0 && i == 1 && spry::cosmetics::texture(cat + spry::cosmetics::COUNT)) cat += spry::cosmetics::COUNT;
            CCTexture2D* tex = cat >= 0 ? spry::cosmetics::texture(cat) : nullptr;
            if (!tex) {
                if (old) old->removeFromParent();
                continue;
            }
            auto lk = spry::cosmetics::look(cat);
            int z = layerZ(m_objectLayer, lk.layer);
            if (!old || old->getTexture() != tex) {
                if (old) old->removeFromParent();
                old = CCSprite::createWithTexture(tex);
                old->setID(id);
                old->setTag(9191);
                m_objectLayer->addChild(old, z);
            }
            if (old->getZOrder() != z) old->setZOrder(z);

            // crop
            CCRect rect = spry::cosmetics::cropRect(tex->getContentSize(), lk);
            if (!old->getTextureRect().equals(rect)) old->setTextureRect(rect);
            // hide ONLY the stock pieces of this player, and remember them so they get restored
            if (auto kids = p->getChildren()) {
                for (auto k : CCArrayExt<CCNode*>(kids)) {
                    if (k->isVisible()) {
                        s_hidden.push_back({Ref<CCNode>(k), true});
                        k->setVisible(false);
                    }
                }
            }
            auto cs = old->getContentSize();      // size of the cropped part
            float base = spry::cosmetics::targetSize(cat) / std::max(1.f, std::max(cs.width, cs.height)) * lk.scale;
            // spin while a dash orb is held; when it ends the spin finishes its turn instead of snapping
            float dt = CCDirector::sharedDirector()->getDeltaTime();
            float step = 900.f * dt;
            if (playerDashing(p)) s_spin[i] = std::fmod(s_spin[i] + step, 360.f);
            else if (s_spin[i] > 0.f) { s_spin[i] += step; if (s_spin[i] >= 360.f) s_spin[i] = 0.f; }

            bool flipped = spry::cosmetics::flipsUpsideDown(cat) && p->m_isUpsideDown;
            float angle = p->getRotation() + s_spin[i];
            float k = std::fabs(p->getScale());

            // where you dragged the image to (turns with the icon)
            float rad = angle * 3.14159265f / 180.f;
            float ox = lk.offX, oy = flipped ? -lk.offY : lk.offY;
            CCPoint off(ox * std::cos(rad) + oy * std::sin(rad), -ox * std::sin(rad) + oy * std::cos(rad));

            CCPoint world = p->getParent() ? p->getParent()->convertToWorldSpace(p->getPosition()) : p->getPosition();
            old->setPosition(m_objectLayer->convertToNodeSpace(world) + off * k);
            old->setRotation(angle);
            old->setScale(base * k);
            // upside down (gravity flipped): ship / ufo / robot / swing / spider are flipped by the game, so flip the PNG too
            old->setFlipY(flipped);
            old->setVisible(p->isVisible() && !p->m_isDead);
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        spry::bot::onReset(m_gameState.m_currentProgress);
        for (int i = 0; i < 2; ++i) setKey(this, i, false);
        spry::levels::onReset(this);
    }

    // The level finished: the replay is over, so the user's clicks work again
    void levelComplete() {
        PlayLayer::levelComplete();
        spry::bot::onLevelEnd();
        if (spry::g_autoSafe && spry::disableAllHacks()) {
            Notification::create("Auto Safe Mode: hacks turned off", NotificationIcon::Success)->show();
        }
    }

    // Noclip: survive spikes and walls
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (spry::g_noclip) return;
        if (spry::bot::mode() == spry::bot::Mode::Playing) return;     // the bot can't be killed: no spikes, no walls
        PlayLayer::destroyPlayer(player, object);
    }
};

// ================= Frame counter: count the click on its row, ding on circled rows =================
class $modify(SpryPlayer, PlayerObject) {
    bool pushButton(PlayerButton button) {
        auto pl = PlayLayer::get();
        bool isPlayer = pl && (this == pl->m_player1 || this == pl->m_player2);

        // while a replay runs the bot owns the controls: the user's taps do nothing
        if (isPlayer && spry::bot::blocksUser()) return false;

        if (isPlayer && button == PlayerButton::Jump) spry::levels::jumpHack(this);     // Jump Hack: mid-air jumps

        bool ret = PlayerObject::pushButton(button);

        if (isPlayer && button == PlayerButton::Jump && this == pl->m_player1) {
            spry::levels::onUserButton(true);
            spry::sounds::play(spry::sounds::PRESS);               // your custom first-click sound
        }

        if (isPlayer && button == PlayerButton::Jump && spry::g_keystrokes) {
            setKey(pl, this == pl->m_player1 ? 0 : 1, true);
        }

        if (pl && spry::frameCounterOn() && button == PlayerButton::Jump && this == pl->m_player1) {
            int idx = spry::frameBucket(s_frame);
            ++s_counts[idx];

            if (auto root = pl->getChildByID("frame-counter"_spr)) {
                if (auto lbl = static_cast<CCLabelBMFont*>(root->getChildByTag(100 + idx))) {
                    lbl->setString(std::to_string(s_counts[idx]).c_str());
                }
                if (auto dot = root->getChildByTag(200 + idx)) {
                    if (dot->isVisible()) {
                        dot->stopActionByTag(5);             // only stop the pulse, not the up/down bob
                        dot->setScale(1.8f);
                        auto pulse = CCScaleTo::create(0.2f, 1.f);
                        pulse->setTag(5);
                        dot->runAction(pulse);
                    }
                }
            }
            if (((spry::dingMask() >> idx) & 1) != 0) {
                FMODAudioEngine::sharedEngine()->playEffect("counter003.ogg");
            }
        }
        return ret;
    }

    bool releaseButton(PlayerButton button) {
        auto pl = PlayLayer::get();
        bool isPlayer = pl && (this == pl->m_player1 || this == pl->m_player2);

        if (isPlayer && spry::bot::blocksUser()) return false;   // can't let go of the bot's hold either

        bool ret = PlayerObject::releaseButton(button);

        if (isPlayer && button == PlayerButton::Jump && this == pl->m_player1) {
            spry::levels::onUserButton(false);
            spry::sounds::play(spry::sounds::RELEASE);             // your custom release sound
        }

        if (isPlayer && button == PlayerButton::Jump && spry::g_keystrokes) {
            setKey(pl, this == pl->m_player1 ? 0 : 1, false);
        }
        return ret;
    }
};

// ================= Bot: record + replay inputs =================
class $modify(SpryBase, GJBaseGameLayer) {
    void update(float dt) {
        // give the game back its real icon visibility before it runs (see s_hidden above)
        if (static_cast<GJBaseGameLayer*>(this) == static_cast<GJBaseGameLayer*>(PlayLayer::get())) {
            restoreStockIcons();
            spry::levels::restoreExtrap(PlayLayer::get());      // Frame Extrapolation: the game must see the real positions
        }
        if (static_cast<GJBaseGameLayer*>(this) == static_cast<GJBaseGameLayer*>(PlayLayer::get())) {
            dt = spry::levels::adjustDt(dt);         // Respawn Lag Fix
        }
        if (spry::g_smoothTrails) {
            if (auto ed = LevelEditorLayer::get()) {
                if (static_cast<GJBaseGameLayer*>(ed) == this) {
                    smoothTrail(m_player1);
                    smoothTrail(m_player2);
                }
            }
        }
        GJBaseGameLayer::update(dt);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer* self = this;
        GJBaseGameLayer* pl = PlayLayer::get();
        s_tick = isHalfTick ? 1 : 0;       // remember which tick this is, so clicks land on the exact same one
        if (self == pl && m_player1) {
            int frame0 = m_gameState.m_currentProgress;
            if (spry::bot::mode() == spry::bot::Mode::Recording) {
                // the line is recorded at the START of each physics step ...
                spry::bot::recordPos(frame0, m_player1->getPositionX(), m_player1->getPositionY());
            } else if (spry::bot::mode() == spry::bot::Mode::Playing) {
                // ... and the bot puts the player back on that exact line at the start of the same step
                float lx, ly;
                if (spry::bot::pathAt(frame0, lx, ly)) m_player1->setPosition(CCPoint(lx, ly));
            }
        }
        if (self == pl && spry::bot::mode() == spry::bot::Mode::Playing) {
            spry::bot::Input in;
            int frame = m_gameState.m_currentProgress;
            while (spry::bot::popDue(frame, s_tick, in)) {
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
                spry::bot::recordButton(m_gameState.m_currentProgress, down, button, isPlayer1, s_tick);
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        // Duel Clicks: a click on either side presses BOTH players
        if (self == pl && spry::levels::duelClicks(this)) {
            GJBaseGameLayer::handleButton(down, button, !isPlayer1);
        }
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
        if (spry::g_perfBoost) {                  // Performance Boost: big particle systems are drawn every other frame
            static unsigned s_pf = 0;
            ++s_pf;
            if (this->getParticleCount() > 60 && (s_pf & 1u)) return;
        }
        CCParticleSystemQuad::draw();
    }
};
