#include "Bot.hpp"
#include <sstream>
#include <iomanip>
#include <fstream>
#include <filesystem>
#include <algorithm>

namespace spry::bot {
namespace {
    constexpr int    MAX_REPLAYS = 30;
    constexpr int    PATH_STEP   = 2;        // one path point every 2 physics steps (the bot follows this line)
    constexpr size_t MAX_PATH    = 60000;

    Mode   g_mode = Mode::Idle;
    Data   g_cur;                            // what is being recorded
    Data   g_play;                           // the replay that is playing
    size_t g_idx = 0;
    bool   g_inject = false;

    std::vector<Meta> g_list;
    bool g_loaded = false;
    int  g_sel = 0;
    int  g_nextId = 1;

    std::string g_pendingName;               // the name typed in the "Name Your Replay" box

    Data g_cache;                            // last replay read for the preview
    int  g_cacheId = 0;

    int clicks(Data const& d) {
        return static_cast<int>(std::count_if(d.inputs.begin(), d.inputs.end(), [](Input const& i) { return i.down; }));
    }

    std::string clean(std::string s) {
        for (auto& ch : s) if (ch == '\t' || ch == '\n' || ch == '\r') ch = ' ';
        return s;
    }

    std::vector<std::string> split(std::string const& s, char sep) {
        std::vector<std::string> out;
        std::string cur;
        for (char c : s) {
            if (c == sep) { out.push_back(cur); cur.clear(); }
            else cur += c;
        }
        out.push_back(cur);
        return out;
    }

    std::string dataKey(int id) { return "bot-data-" + std::to_string(id); }

    std::string serialize(Data const& d) {
        std::ostringstream f;
        f << "SBOT4\n" << clean(d.levelKey) << '\n' << clean(d.levelName) << '\n';
        f << d.inputs.size() << '\n';
        for (auto const& i : d.inputs) {
            f << i.frame << ' ' << (i.down ? 1 : 0) << ' ' << i.button << ' ' << (i.p1 ? 1 : 0) << ' ' << i.half << '\n';
        }
        f << d.path.size() << '\n';
        int pf = 0, px = 0, py = 0;                    // the line is saved as small steps, so the file stays small
        for (auto const& p : d.path) {
            int ix = static_cast<int>(std::lround(p.x * 10.f));
            int iy = static_cast<int>(std::lround(p.y * 10.f));
            f << (p.frame - pf) << ' ' << (ix - px) << ' ' << (iy - py) << '\n';
            pf = p.frame; px = ix; py = iy;
        }
        return f.str();
    }

    bool parse(std::string const& text, Data& out) {
        std::istringstream f(text);
        std::string magic;
        std::getline(f, magic);
        Data d;
        if (magic == "SBOT3" || magic == "SBOT4") {
            bool delta = (magic == "SBOT4");
            std::getline(f, d.levelKey);
            std::getline(f, d.levelName);
            size_t n = 0;
            if (!(f >> n)) return false;
            for (size_t k = 0; k < n; ++k) {
                int fr, dn, bt, p1, hf;
                if (!(f >> fr >> dn >> bt >> p1 >> hf)) return false;
                d.inputs.push_back({fr, dn != 0, bt, p1 != 0, hf});
                d.lastFrame = std::max(d.lastFrame, fr);
            }
            size_t m = 0;
            if (f >> m) {
                int pf = 0, px = 0, py = 0;
                for (size_t k = 0; k < m; ++k) {
                    if (delta) {
                        int df, dx, dy;
                        if (!(f >> df >> dx >> dy)) break;
                        pf += df; px += dx; py += dy;
                        d.path.push_back({pf, static_cast<float>(px) / 10.f, static_cast<float>(py) / 10.f});
                    } else {
                        int fr; float x, y;
                        if (!(f >> fr >> x >> y)) break;
                        d.path.push_back({fr, x, y});
                    }
                }
            }
        } else if (magic == "SBOT1" || magic == "SBOT2") {       // old single-bot saves
            bool hasHalf = (magic == "SBOT2");
            std::getline(f, d.levelKey);
            std::getline(f, d.levelName);
            int fr, dn, bt, p1, hf = -1;
            while (f >> fr >> dn >> bt >> p1 && (!hasHalf || (f >> hf))) {
                d.inputs.push_back({fr, dn != 0, bt, p1 != 0, hasHalf ? hf : -1});
                d.lastFrame = std::max(d.lastFrame, fr);
            }
        } else {
            return false;
        }
        out = std::move(d);
        return true;
    }

    // replays live in their own files (a long line is big), older ones are still read from the save value
    // The game's save-folder type is turned into a plain std::filesystem path through a string,
    // so this compiles no matter what exact path type the game library uses.
    std::filesystem::path botsDir() {
        return std::filesystem::path(Mod::get()->getSaveDir().string()) / "bots";
    }

    std::filesystem::path dataFile(int id) {
        return botsDir() / (std::to_string(id) + ".sbot");
    }

    bool writeData(int id, std::string const& text) {
        std::error_code ec;
        std::filesystem::create_directories(botsDir(), ec);
        std::ofstream f(dataFile(id), std::ios::binary);
        if (!f) return false;
        f << text;
        return static_cast<bool>(f);
    }

    bool loadData(int id, Data& out) {
        std::ifstream f(dataFile(id), std::ios::binary);
        if (f) {
            std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (!text.empty() && parse(text, out)) return true;
        }
        auto text = Mod::get()->getSavedValue<std::string>(dataKey(id), "");
        return !text.empty() && parse(text, out);
    }

    void eraseData(int id) {
        std::error_code ec;
        std::filesystem::remove(dataFile(id), ec);
        Mod::get()->setSavedValue<std::string>(dataKey(id), "");
    }

    void saveIndex() {
        std::ostringstream f;
        for (auto const& m : g_list) {
            f << m.id << '\t' << clean(m.name) << '\t' << clean(m.levelName) << '\t' << m.clicks << '\t' << m.frames << '\n';
        }
        auto mod = Mod::get();
        mod->setSavedValue<std::string>("bot-index", f.str());
        mod->setSavedValue<int>("bot-sel", g_sel);
        mod->setSavedValue<int>("bot-next-id", g_nextId);
    }

    // saves a finished recording as a new replay and picks it
    int addReplay(Data d) {
        while (d.path.size() > MAX_PATH) {               // keep the saved line small
            std::vector<PathPoint> thin;
            for (size_t i = 0; i < d.path.size(); i += 2) thin.push_back(d.path[i]);
            d.path.swap(thin);
        }
        Meta m;
        m.id = g_nextId++;
        m.levelName = d.levelName;
        if (!d.customName.empty()) m.name = d.customName;              // the name the user typed
        else m.name = fmt::format("{} #{}", d.levelName.empty() ? std::string("Replay") : d.levelName, m.id);
        m.clicks = clicks(d);
        m.frames = d.lastFrame;
        std::string text = serialize(d);
        if (!writeData(m.id, text)) Mod::get()->setSavedValue<std::string>(dataKey(m.id), text);   // no file access: keep it in the save
        g_list.insert(g_list.begin(), m);
        while (static_cast<int>(g_list.size()) > MAX_REPLAYS) {          // drop the oldest
            eraseData(g_list.back().id);
            g_list.pop_back();
        }
        g_sel = m.id;
        saveIndex();
        return m.id;
    }

    void ensureLoaded() {
        if (g_loaded) return;
        g_loaded = true;
        auto mod = Mod::get();
        g_sel = mod->getSavedValue<int>("bot-sel", 0);
        g_nextId = std::max(1, mod->getSavedValue<int>("bot-next-id", 1));

        std::istringstream f(mod->getSavedValue<std::string>("bot-index", ""));
        std::string line;
        while (std::getline(f, line)) {
            auto parts = split(line, '\t');
            if (parts.size() < 5) continue;
            Meta m;
            m.id = std::atoi(parts[0].c_str());
            m.name = parts[1];
            m.levelName = parts[2];
            m.clicks = std::atoi(parts[3].c_str());
            m.frames = std::atoi(parts[4].c_str());
            if (m.id > 0) g_list.push_back(m);
        }

        // the old single "last bot" becomes the first replay in the list
        if (g_list.empty()) {
            auto old = mod->getSavedValue<std::string>("last-bot", "");
            Data d;
            if (!old.empty() && parse(old, d) && !d.inputs.empty()) {
                addReplay(d);
                mod->setSavedValue<std::string>("last-bot", "");
            }
        }

        bool found = std::any_of(g_list.begin(), g_list.end(), [](Meta const& m) { return m.id == g_sel; });
        if (!found) g_sel = g_list.empty() ? 0 : g_list.front().id;
    }

    Meta const* metaOf(int id) {
        for (auto const& m : g_list) if (m.id == id) return &m;
        return nullptr;
    }

    std::string keyFor(GJGameLevel* l) {
        return fmt::format("{}:{}", l->m_levelID.value(), std::string(l->m_levelName));
    }
}

Mode mode() { return g_mode; }
bool injecting() { return g_inject; }
void setInjecting(bool v) { g_inject = v; }

std::string armRecord(std::string const& name) {
    g_cur = Data{};
    g_pendingName = name;
    g_cur.customName = name;
    g_mode = Mode::Recording;
    if (name.empty()) return "Recording armed. Now play a level!";
    return fmt::format("Recording '{}'. Now play a level!", name);
}

std::string done() {
    if (g_mode == Mode::Recording) {
        ensureLoaded();
        g_mode = Mode::Idle;
        if (g_cur.inputs.empty()) return "Nothing was recorded.";
        int n = clicks(g_cur);
        bool hasLine = g_cur.path.size() >= 2;
        int id = addReplay(g_cur);
        g_cur = Data{};
        g_pendingName.clear();
        auto m = metaOf(id);
        return fmt::format("Saved '{}' ({} clicks{}).", m ? m->name : std::string("replay"), n, hasLine ? ", line recorded" : "");
    }
    if (g_mode == Mode::Playing) {
        g_mode = Mode::Idle;
        return "Playback stopped.";
    }
    return "Nothing to finish.";
}

std::string armPlay() {
    ensureLoaded();
    if (g_mode == Mode::Recording) return "Press Done before Play.";
    if (g_list.empty()) return "No recorded bot yet. Press Record first.";
    Data d;
    if (g_sel == 0 || !loadData(g_sel, d)) return "Pick a replay from the list first.";
    g_play = std::move(d);
    g_mode = Mode::Playing;
    g_idx = 0;
    auto m = metaOf(g_sel);
    return fmt::format("Play armed: {}. Now open the level!", m ? m->name : std::string("replay"));
}

std::vector<Meta> list() {
    ensureLoaded();
    return g_list;
}

int selected() {
    ensureLoaded();
    return g_sel;
}

void select(int id) {
    ensureLoaded();
    if (!metaOf(id)) return;
    g_sel = id;
    saveIndex();
}

std::string remove(int id) {
    ensureLoaded();
    auto m = metaOf(id);
    if (!m) return "Nothing selected.";
    std::string name = m->name;
    eraseData(id);
    g_list.erase(std::remove_if(g_list.begin(), g_list.end(), [id](Meta const& x) { return x.id == id; }), g_list.end());
    if (g_sel == id) g_sel = g_list.empty() ? 0 : g_list.front().id;
    if (g_cacheId == id) g_cacheId = 0;
    saveIndex();
    return fmt::format("Deleted '{}'.", name);
}

std::vector<PathPoint> pathOf(int id) {
    ensureLoaded();
    if (id <= 0) return {};
    if (id != g_cacheId) {
        Data d;
        if (!loadData(id, d)) return {};
        g_cache = std::move(d);
        g_cacheId = id;
    }
    return g_cache.path;
}

bool hasLast() {
    ensureLoaded();
    return !g_list.empty();
}

std::string summary() {
    ensureLoaded();
    auto m = metaOf(g_sel);
    if (!m) return "No replays yet";
    return fmt::format("{} ({} clicks)", m->name, m->clicks);
}

std::string details() {
    ensureLoaded();
    auto m = metaOf(g_sel);
    if (!m) return "You haven't recorded a bot yet.\n\nPress Record, play a level, then press Done.";
    return fmt::format("Level: {}\nClicks: {}\nLength: {} frames (~{:.1f}s)", m->levelName, m->clicks, m->frames, m->frames / 240.f);
}

std::string lastLevelName() {
    return Mod::get()->getSavedValue<std::string>("last-level-name", "");
}

void onLevelStart(GJGameLevel* level) {
    if (!level) return;
    Mod::get()->setSavedValue<std::string>("last-level-name", std::string(level->m_levelName));
    if (g_mode == Mode::Recording) {
        g_cur = Data{};
        g_cur.levelKey = keyFor(level);
        g_cur.levelName = std::string(level->m_levelName);
        g_cur.customName = g_pendingName;
    } else if (g_mode == Mode::Playing) {
        if (g_play.levelKey == keyFor(level)) {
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
        std::erase_if(g_cur.path, [&](PathPoint const& p) { return p.frame >= frame; });
    } else if (g_mode == Mode::Playing) {
        auto it = std::lower_bound(g_play.inputs.begin(), g_play.inputs.end(), frame,
                                   [](Input const& i, int f) { return i.frame < f; });
        g_idx = static_cast<size_t>(it - g_play.inputs.begin());
    }
}

void recordButton(int frame, bool down, int button, bool p1, int tick) {
    if (g_mode != Mode::Recording) return;
    g_cur.inputs.push_back({frame, down, button, p1, tick});
    g_cur.lastFrame = std::max(g_cur.lastFrame, frame);
}

void recordPos(int frame, float x, float y) {
    if (g_mode != Mode::Recording || g_cur.path.size() >= 20000) return;
    if (!g_cur.path.empty() && frame - g_cur.path.back().frame < PATH_STEP) return;
    g_cur.path.push_back({frame, x, y});
    g_cur.lastFrame = std::max(g_cur.lastFrame, frame);
}

// An input is due on the SAME physics tick it was recorded on (same step, same half-tick), so the
// replay clicks at exactly the moment the recording did. If that exact tick never comes (for example
// the TPS changed), it fires on the next step instead of being lost.
bool popDue(int frame, int tick, Input& out) {
    if (g_mode != Mode::Playing || g_idx >= g_play.inputs.size()) return false;
    auto const& n = g_play.inputs[g_idx];
    bool due = n.frame < frame || (n.frame == frame && (n.half < 0 || n.half == tick));
    if (!due) return false;
    out = n;
    ++g_idx;
    return true;
}

bool blocksUser() { return g_mode == Mode::Playing && !g_inject; }

void onLevelEnd() {
    if (g_mode == Mode::Playing) g_mode = Mode::Idle;
}

bool pathAt(int frame, float& x, float& y) {
    auto const& p = g_play.path;
    if (g_mode != Mode::Playing || p.size() < 2) return false;
    if (frame < p.front().frame || frame > p.back().frame) return false;
    auto it = std::lower_bound(p.begin(), p.end(), frame, [](PathPoint const& a, int f) { return a.frame < f; });
    if (it == p.begin()) { x = it->x; y = it->y; return true; }
    auto const& b = *it;
    auto const& a = *(it - 1);
    float t = (b.frame == a.frame) ? 0.f : static_cast<float>(frame - a.frame) / static_cast<float>(b.frame - a.frame);
    x = a.x + (b.x - a.x) * t;
    y = a.y + (b.y - a.y) * t;
    return true;
}

std::vector<PathPoint> const& playPath() { return g_play.path; }
std::vector<Input> const& playInputs() { return g_play.inputs; }
}
