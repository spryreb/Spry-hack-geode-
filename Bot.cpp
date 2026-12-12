#include "Bot.hpp"
#include <sstream>
#include <algorithm>

namespace spry::bot {
namespace {
    Mode   g_mode = Mode::Idle;
    Data   g_cur;
    Data   g_last;
    bool   g_lastLoaded = false;
    size_t g_idx = 0;
    bool   g_inject = false;

    int clicks(Data const& d) {
        return static_cast<int>(std::count_if(d.inputs.begin(), d.inputs.end(), [](Input const& i) { return i.down; }));
    }

    void save(Data const& d) {
        std::ostringstream f;
        f << "SBOT1\n" << d.levelKey << '\n' << d.levelName << '\n';
        for (auto const& i : d.inputs) {
            f << i.frame << ' ' << (i.down ? 1 : 0) << ' ' << i.button << ' ' << (i.p1 ? 1 : 0) << '\n';
        }
        Mod::get()->setSavedValue<std::string>("last-bot", f.str());
    }

    void load() {
        if (g_lastLoaded) return;
        g_lastLoaded = true;
        auto text = Mod::get()->getSavedValue<std::string>("last-bot", "");
        if (text.empty()) return;
        std::istringstream f(text);
        std::string magic;
        std::getline(f, magic);
        if (magic != "SBOT1") return;
        Data d;
        std::getline(f, d.levelKey);
        std::getline(f, d.levelName);
        int fr, dn, bt, p1;
        while (f >> fr >> dn >> bt >> p1) {
            d.inputs.push_back({fr, dn != 0, bt, p1 != 0});
            d.lastFrame = std::max(d.lastFrame, fr);
        }
        g_last = std::move(d);
    }

    std::string keyFor(GJGameLevel* l) {
        return fmt::format("{}:{}", l->m_levelID.value(), std::string(l->m_levelName));
    }
}

Mode mode() { return g_mode; }
bool injecting() { return g_inject; }
void setInjecting(bool v) { g_inject = v; }

std::string armRecord() {
    g_cur = Data{};
    g_mode = Mode::Recording;
    return "Recording armed. Now play a level!";
}

std::string done() {
    if (g_mode == Mode::Recording) {
        g_mode = Mode::Idle;
        if (g_cur.inputs.empty()) return "Nothing was recorded.";
        g_last = g_cur;
        g_lastLoaded = true;
        save(g_last);
        return fmt::format("Saved your bot ({} clicks).", clicks(g_last));
    }
    if (g_mode == Mode::Playing) {
        g_mode = Mode::Idle;
        return "Playback stopped.";
    }
    return "Nothing to finish.";
}

std::string armPlay() {
    load();
    if (g_mode == Mode::Recording) return "Press Done before Play.";
    if (g_last.inputs.empty()) return "No recorded bot yet. Press Record first.";
    g_mode = Mode::Playing;
    g_idx = 0;
    return "Play armed. Now open the level!";
}

bool hasLast() {
    load();
    return !g_last.inputs.empty();
}

std::string summary() {
    if (!hasLast()) return "Last bot: none yet";
    return fmt::format("Last bot: {} ({} clicks)", g_last.levelName, clicks(g_last));
}

std::string details() {
    if (!hasLast()) return "You haven't recorded a bot yet.\n\nPress Record, play a level, then press Done.";
    return fmt::format("Level: {}\nClicks: {}\nLength: {} frames (~{:.1f}s)",
                       g_last.levelName, clicks(g_last), g_last.lastFrame, g_last.lastFrame / 240.f);
}

void onLevelStart(GJGameLevel* level) {
    if (!level) return;
    if (g_mode == Mode::Recording) {
        g_cur = Data{};
        g_cur.levelKey = keyFor(level);
        g_cur.levelName = std::string(level->m_levelName);
    } else if (g_mode == Mode::Playing) {
        if (g_last.levelKey == keyFor(level)) {
            g_idx = 0;
        } else {
            g_mode = Mode::Idle;
            Notification::create("That bot was recorded on a different level", NotificationIcon::Warning)->show();
        }
    }
}

void onReset(int frame) {
    if (g_mode == Mode::Recording) {
        std::erase_if(g_cur.inputs, [&](Input const& i) { return i.frame >= frame; });
    } else if (g_mode == Mode::Playing) {
        auto it = std::lower_bound(g_last.inputs.begin(), g_last.inputs.end(), frame,
                                   [](Input const& i, int f) { return i.frame < f; });
        g_idx = static_cast<size_t>(it - g_last.inputs.begin());
    }
}

void recordButton(int frame, bool down, int button, bool p1) {
    if (g_mode != Mode::Recording) return;
    g_cur.inputs.push_back({frame, down, button, p1});
    g_cur.lastFrame = std::max(g_cur.lastFrame, frame);
}

bool popDue(int frame, Input& out) {
    if (g_mode != Mode::Playing || g_idx >= g_last.inputs.size()) return false;
    if (g_last.inputs[g_idx].frame > frame) return false;
    out = g_last.inputs[g_idx++];
    return true;
}
}
