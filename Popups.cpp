#include "Popups.hpp"
#include "Bot.hpp"
#include <algorithm>

// helper: every popup gets the same red look
template <class T, class U>
static void redStyle(T* title, U* bg) {
    title->setColor(spry::BRIGHT_RED);
    bg->setColor(spry::PANEL_RED);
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

bool SpryMenu::init() {
    if (!Popup::init(290.f, 250.f)) return false;
    this->setTitle("Spry Hacks");
    redStyle(m_title, m_bgSprite);

    auto hacks = spry::makeRedButton("Hacks", 125.f, this, menu_selector(SpryMenu::onHacks));
    auto bot = spry::makeRedButton("Bot", 125.f, this, menu_selector(SpryMenu::onBot));
    auto cosmic = spry::makeRedButton("Cosmic", 125.f, this, menu_selector(SpryMenu::onCosmic));
    auto deco = spry::makeRedButton("Auto Decorate", 125.f, this, menu_selector(SpryMenu::onDecorate));
    m_buttonMenu->addChildAtPosition(hacks.item, Anchor::Center, {-67.f, 55.f});
    m_buttonMenu->addChildAtPosition(bot.item, Anchor::Center, {67.f, 55.f});
    m_buttonMenu->addChildAtPosition(cosmic.item, Anchor::Center, {-67.f, 15.f});
    m_buttonMenu->addChildAtPosition(deco.item, Anchor::Center, {67.f, 15.f});

    auto fc = spry::makeRedButton(spry::frameCounterText().c_str(), 259.f, this, menu_selector(SpryMenu::onFrameCounter));
    m_fcLabel = fc.label;
    m_buttonMenu->addChildAtPosition(fc.item, Anchor::Center, {0.f, -27.f});

    auto ding = spry::makeRedButton(spry::dingText().c_str(), 259.f, this, menu_selector(SpryMenu::onDing));
    m_dingLabel = ding.label;
    m_buttonMenu->addChildAtPosition(ding.item, Anchor::Center, {0.f, -67.f});

    return true;
}

void SpryMenu::onHacks(CCObject*)  { HacksPopup::create()->show(); }
void SpryMenu::onBot(CCObject*)    { BotPopup::create()->show(); }
void SpryMenu::onCosmic(CCObject*) { CosmicPopup::create()->show(); }
void SpryMenu::onDecorate(CCObject*) { AutoDecoratePopup::create(nullptr)->show(); }

void SpryMenu::onFrameCounter(CCObject*) {
    spry::setFrameCounter(!spry::frameCounterOn());
    m_fcLabel->setString(spry::frameCounterText().c_str());
}

void SpryMenu::onDing(CCObject*) {
    spry::setDingFrame((spry::dingFrame() + 1) % 11); // 0..10
    m_dingLabel->setString(spry::dingText().c_str());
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
    if (!Popup::init(280.f, 180.f)) return false;
    this->setTitle("Cosmic");
    redStyle(m_title, m_bgSprite);

    auto part = spry::makeRedButton(spry::onoff("No Particles", spry::g_noParticles).c_str(), 230.f, this, menu_selector(CosmicPopup::onParticles));
    m_partLabel = part.label;
    m_buttonMenu->addChildAtPosition(part.item, Anchor::Center, {0.f, 22.f});

    auto rb = spry::makeRedButton(spry::onoff("Rainbow Icons", spry::g_rainbow).c_str(), 230.f, this, menu_selector(CosmicPopup::onRainbow));
    m_rainbowLabel = rb.label;
    m_buttonMenu->addChildAtPosition(rb.item, Anchor::Center, {0.f, -22.f});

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
