#include "Decorator.hpp"
#include <random>
#include <sstream>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <set>
#include <map>
#include <array>
#include <cmath>
#include <cstdlib>

// ============================================================================
//  Auto Decorate v2
//  - reads the level's real block layout
//  - traces every exposed block face with glowing edge lines
//  - grows crystals / teeth / drips out of those faces
//  - fills the empty space around the blocks with themed details
//  - adds particle emitters
//  Every object it adds is no-touch + editor layer 8, so it can never hurt
//  gameplay, and running it again replaces the old decoration.
// ============================================================================

namespace spry {
namespace {

// ---------------------------------------------------------------- themes
struct Col { int r, g, b; float op; bool blend; };
enum Slot { EDGE = 0, EDGE2, BODY, HI, GLOW, SPARK, FBODY, FEDGE, SLOTS };

struct Theme {
    Col bg, ground, line;
    Col ch[SLOTS];
};

Theme themeFor(Style s) {
    Theme t{};
    switch (s) {
        case Style::Neon:
            t.bg = {8, 6, 28, 1.f, false};  t.ground = {10, 10, 40, 1.f, false};  t.line = {0, 255, 255, 1.f, false};
            t.ch[EDGE]  = {0, 240, 255, 0.95f, false};
            t.ch[EDGE2] = {255, 0, 200, 0.95f, false};
            t.ch[BODY]  = {20, 10, 70, 0.55f, false};
            t.ch[HI]    = {150, 90, 255, 0.85f, false};
            t.ch[GLOW]  = {0, 200, 255, 0.20f, true};
            t.ch[SPARK] = {255, 255, 255, 0.90f, true};
            t.ch[FBODY] = {40, 20, 110, 0.28f, false};
            t.ch[FEDGE] = {0, 170, 220, 0.38f, false};
            break;
        case Style::Horror:
            t.bg = {12, 0, 0, 1.f, false};  t.ground = {30, 0, 0, 1.f, false};  t.line = {150, 0, 0, 1.f, false};
            t.ch[EDGE]  = {190, 15, 15, 0.90f, false};
            t.ch[EDGE2] = {110, 0, 0, 0.90f, false};
            t.ch[BODY]  = {45, 5, 5, 0.70f, false};
            t.ch[HI]    = {230, 60, 50, 0.70f, false};
            t.ch[GLOW]  = {255, 20, 20, 0.18f, true};
            t.ch[SPARK] = {255, 120, 100, 0.70f, true};
            t.ch[FBODY] = {35, 0, 0, 0.30f, false};
            t.ch[FEDGE] = {120, 0, 0, 0.40f, false};
            break;
        default:
            t.bg = {18, 22, 30, 1.f, false};  t.ground = {30, 36, 48, 1.f, false};  t.line = {255, 255, 255, 1.f, false};
            t.ch[EDGE]  = {235, 240, 250, 0.90f, false};
            t.ch[EDGE2] = {0, 150, 255, 0.95f, false};
            t.ch[BODY]  = {45, 55, 72, 0.60f, false};
            t.ch[HI]    = {120, 190, 255, 0.80f, false};
            t.ch[GLOW]  = {0, 150, 255, 0.18f, true};
            t.ch[SPARK] = {255, 255, 255, 0.80f, true};
            t.ch[FBODY] = {55, 65, 82, 0.30f, false};
            t.ch[FEDGE] = {90, 110, 140, 0.40f, false};
            break;
    }
    return t;
}

// ---------------------------------------------------------------- helpers
std::vector<std::string> split(std::string const& s, char d) {
    std::vector<std::string> out;
    std::string cur;
    std::istringstream ss(s);
    while (std::getline(ss, cur, d)) out.push_back(cur);
    return out;
}

std::string backupKey(GJGameLevel* level) {
    return "backup-" + std::string(level->m_levelName);
}

inline long long K(int cx, int cy) {
    return (static_cast<long long>(cx + 200000) << 32) | static_cast<unsigned int>(cy + 200000);
}
inline int cellOf(float v) { return static_cast<int>(std::floor(v / 30.f)); }

struct Ob {
    int id = 0;
    float x = 0, y = 0, rot = 0, sx = 1, sy = 1;
    bool grouped = false;
    bool special = false;   // portals, orbs, pads, triggers, coins... (key 36)
    bool oldDeco = false;   // made by a previous Auto Decorate run
    std::vector<int> chans;
};

Ob parseOb(std::string const& seg) {
    Ob o;
    auto p = split(seg, ',');
    float sc = 1.f;
    bool hasX = false, hasY = false;
    int editorLayer = 0;
    bool noTouch = false;
    for (size_t i = 0; i + 1 < p.size(); i += 2) {
        int k = std::atoi(p[i].c_str());
        std::string const& v = p[i + 1];
        switch (k) {
            case 1:   o.id = std::atoi(v.c_str()); break;
            case 2:   o.x = std::strtof(v.c_str(), nullptr); break;
            case 3:   o.y = std::strtof(v.c_str(), nullptr); break;
            case 6:   o.rot = std::strtof(v.c_str(), nullptr); break;
            case 20:  editorLayer = std::atoi(v.c_str()); break;
            case 21: case 22: case 23: o.chans.push_back(std::atoi(v.c_str())); break;
            case 32:  sc = std::strtof(v.c_str(), nullptr); break;
            case 36:  if (v == "1") o.special = true; break;
            case 57:  o.grouped = true; break;
            case 121: if (v == "1") noTouch = true; break;
            case 128: o.sx = std::strtof(v.c_str(), nullptr); hasX = true; break;
            case 129: o.sy = std::strtof(v.c_str(), nullptr); hasY = true; break;
            default: break;
        }
    }
    if (!hasX) o.sx = sc;
    if (!hasY) o.sy = sc;
    o.oldDeco = (editorLayer == 8 && noTouch);
    return o;
}

void bboxOf(Ob const& o, float& l, float& r, float& b, float& t) {
    float w = 30.f * std::fabs(o.sx), h = 30.f * std::fabs(o.sy);
    float rot = std::fabs(o.rot);
    float rem = std::fmod(rot, 90.f);
    bool ortho = rem < 2.f || rem > 88.f;
    if (ortho) {
        int q = static_cast<int>(std::lround(rot / 90.f));
        if (q % 2 == 1) std::swap(w, h);
    } else {
        float m = std::max(w, h);
        w = m; h = m;
    }
    l = o.x - w / 2; r = o.x + w / 2; b = o.y - h / 2; t = o.y + h / 2;
}

struct Cell {
    int cx = 0, cy = 0;
    float l = 0, r = 0, b = 0, t = 0;
    bool anchor = false;      // static (not moved by a group), safe to decorate
};

struct Run {
    int dir;                  // 0 = top face, 1 = bottom face, 2 = left face, 3 = right face
    float a0, a1;             // extent along the face
    float pos;                // coordinate of the face
};

struct Spacer {
    float d;
    std::unordered_set<long long> used;
    explicit Spacer(float dd) : d(dd) {}
    bool take(float x, float y) {
        long long k = K(static_cast<int>(std::floor(x / d)), static_cast<int>(std::floor(y / d)));
        if (used.count(k)) return false;
        used.insert(k);
        return true;
    }
};

// (distance, angle) -> offset, angle measured clockwise from "up" like Geometry Dash rotation
inline void vec(float angDeg, float h, float& dx, float& dy) {
    float t = angDeg * 3.14159265f / 180.f;
    dx = h * std::sin(t);
    dy = h * std::cos(t);
}

// ---------------------------------------------------------------- particles
enum PartIdx {
    P_MAX = 0, P_DUR = 1, P_LIFE = 2, P_LIFEV = 3, P_EMIT = 4, P_ANG = 5, P_ANGV = 6, P_SPD = 7, P_SPDV = 8,
    P_PVX = 9, P_PVY = 10, P_GRX = 11, P_GRY = 12,
    P_SSIZE = 17, P_SSIZEV = 18,
    P_SR = 21, P_SG = 23, P_SB = 25, P_SA = 27,
    P_ESIZE = 29, P_ESIZEV = 30,
    P_ER = 33, P_EG = 35, P_EB = 37, P_EA = 39,
    P_FADEIN = 41, P_FADEOUT = 43, P_ADD = 53
};

std::string particleString(Style s, int variant) {
    std::array<double, 71> v{};
    v[P_MAX] = 24;  v[P_DUR] = -1;  v[P_LIFE] = 3.0;  v[P_LIFEV] = 1.0;  v[P_EMIT] = 8;
    v[P_ANG] = 90;  v[P_ANGV] = 35; v[P_SPD] = 18;    v[P_SPDV] = 8;
    v[P_PVX] = 45;  v[P_PVY] = 12;  v[P_GRX] = 0;     v[P_GRY] = 0;
    v[P_SSIZE] = 5; v[P_SSIZEV] = 2; v[P_ESIZE] = 0;  v[P_ESIZEV] = 0;
    v[P_SR] = v[P_SG] = v[P_SB] = v[P_SA] = 1;
    v[P_ER] = v[P_EG] = v[P_EB] = 1;  v[P_EA] = 0;
    v[P_ADD] = 1;
    switch (s) {
        case Style::Neon:                       // bright rising sparks
            v[P_SSIZE] = 6; v[P_SSIZEV] = 3; v[P_SPD] = 22; v[P_EMIT] = 9;
            break;
        case Style::Horror:                     // slow embers / ash
            v[P_LIFE] = 4.5; v[P_SPD] = 10; v[P_SPDV] = 5; v[P_SSIZE] = 4; v[P_EMIT] = 5;
            v[P_ANGV] = 50; v[P_GRY] = 2;
            break;
        default:                                // faint clean dust
            v[P_SSIZE] = 3; v[P_SSIZEV] = 1; v[P_SPD] = 9; v[P_EMIT] = 5; v[P_SA] = 0.7;
            break;
    }
    if (variant == 1) {                          // wide ambient cloud for empty space
        v[P_PVX] = 110; v[P_PVY] = 80; v[P_SPD] = 6; v[P_SPDV] = 4; v[P_ANGV] = 180; v[P_MAX] = 30;
        v[P_LIFE] = 5; v[P_EMIT] = 6;
    }
    std::string out;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += 'a';
        out += fmt::format("{:g}", v[i]);
    }
    return out;
}

// ---------------------------------------------------------------- object builder
struct Builder {
    std::string out;
    int count = 0;
    int particles = 0;

    // ch = main colour channel, ch2 = detail channel (-1 = none)
    void obj(int id, float x, float y, int ch, int ch2, float sx, float sy,
             float rot = 0.f, bool flipY = false, int z = -1) {
        out += fmt::format("1,{},2,{:.2f},3,{:.2f},20,8,21,{}", id, x, y, ch);
        if (ch2 >= 0) out += fmt::format(",22,{}", ch2);
        out += fmt::format(",24,{},121,1,96,1,103,1", z);
        if (std::fabs(sx - 1.f) > 0.001f) out += fmt::format(",128,{:.3f}", sx);
        if (std::fabs(sy - 1.f) > 0.001f) out += fmt::format(",129,{:.3f}", sy);
        if (std::fabs(rot) > 0.01f) out += fmt::format(",6,{:.2f}", rot);
        if (flipY) out += ",5,1";
        out += ';';
        ++count;
    }

    void particle(float x, float y, int ch, std::string const& data, int z = -1) {
        out += fmt::format("1,2065,2,{:.2f},3,{:.2f},20,8,21,{},24,{},121,1,145,{},146,1,103,1;", x, y, ch, z, data);
        ++count;
        ++particles;
    }

    void colorTrigger(float x, float y, int target, Col c) {
        out += fmt::format("1,899,2,{:.2f},3,{:.2f},7,{},8,{},9,{},10,0,23,{},35,{:.2f}", x, y, c.r, c.g, c.b, target, c.op);
        if (c.blend) out += ",17,1";
        out += ",20,8,121,1;";
    }
};

// crystal: two spikes base-to-base (elongated gem), optional bright inner facet
void gem(Builder& b, float cx, float cy, float ang, float sx, float sy,
         int body, int edge, int hi, int z = -1) {
    for (int sign = 1; sign >= -1; sign -= 2) {
        float dx, dy;
        vec(ang, 15.f * sy * sign, dx, dy);
        b.obj(8, cx + dx, cy + dy, edge, body, sx, sy, ang, sign < 0, z);
        if (hi >= 0 && sy > 0.9f) {
            b.obj(8, cx + dx * 0.8f, cy + dy * 0.8f, hi, -1, sx * 0.42f, sy * 0.8f, ang, sign < 0, z);
        }
    }
}

bool isHazardId(int id) {
    return id == 8 || id == 9 || id == 39 || id == 61 || id == 103;
}

} // namespace

// ============================================================================
DecoResult decorate(GJGameLevel* level, Style style) {
    if (!level) return {false, "No level selected."};
    if (level->m_levelType != GJLevelType::Editor) {
        return {false, "Only your own editor levels can be decorated."};
    }

    std::string packed = level->m_levelString;
    if (packed.empty()) {
        return {false, "Level has no data yet. Open it in the editor and save it once."};
    }
    std::string raw = ZipUtils::decompressString(packed, false, 11);
    if (raw.empty()) return {false, "Couldn't read the level data."};

    auto segs = split(raw, ';');
    if (segs.size() < 2) return {false, "This level has no objects to decorate."};
    std::string header = segs[0];

    // ---------------------------------------------------------- 1. read the level
    std::vector<std::string> keep;      // original objects (anything from an older decorate run is dropped)
    std::vector<Ob> obs;
    std::set<int> usedCh;
    {   // channels already defined in the header
        size_t pos = 0;
        while ((pos = header.find("_6_", pos)) != std::string::npos) {
            usedCh.insert(std::atoi(header.c_str() + pos + 3));
            pos += 3;
        }
    }
    float maxY = 0.f, maxX = 0.f;
    for (size_t i = 1; i < segs.size(); ++i) {
        if (segs[i].empty()) continue;
        Ob o = parseOb(segs[i]);
        if (o.oldDeco) continue;
        for (int c : o.chans) usedCh.insert(c);
        maxY = std::max(maxY, o.y);
        maxX = std::max(maxX, o.x);
        keep.push_back(segs[i]);
        obs.push_back(std::move(o));
    }

    // pick colour channels nobody uses yet
    int chId[SLOTS];
    {
        int next = 800;
        for (int i = 0; i < SLOTS; ++i) {
            while (usedCh.count(next)) ++next;
            chId[i] = next;
            usedCh.insert(next);
            ++next;
        }
    }

    // ---------------------------------------------------------- 2. block map
    std::unordered_map<long long, Cell> cells;      // block-like, static or not
    std::unordered_set<long long> hazardCells;      // spikes, orbs, pads, portals, triggers: keep clear
    for (auto const& o : obs) {
        if (o.id == 914 || o.id == 2065) continue;  // text, particle objects
        float l, r, b, t;
        bboxOf(o, l, r, b, t);
        int x0 = cellOf(l + 1.f), x1 = cellOf(r - 1.f);
        int y0 = cellOf(b + 1.f), y1 = cellOf(t - 1.f);
        if (x1 < x0) x1 = x0;
        if (y1 < y0) y1 = y0;
        if ((x1 - x0) > 12 || (y1 - y0) > 12) continue;   // huge backdrop pieces

        if (o.special || isHazardId(o.id)) {
            for (int cx = x0; cx <= x1; ++cx)
                for (int cy = y0; cy <= y1; ++cy) hazardCells.insert(K(cx, cy));
            continue;
        }
        float w = r - l, h = t - b;
        if (w < 22.f || h < 22.f) continue;           // small deco bits are not "blocks"
        for (int cx = x0; cx <= x1; ++cx) {
            for (int cy = y0; cy <= y1; ++cy) {
                auto& c = cells[K(cx, cy)];
                if (c.l == 0 && c.r == 0 && c.b == 0 && c.t == 0) {
                    c.cx = cx; c.cy = cy; c.l = l; c.r = r; c.b = b; c.t = t;
                } else {
                    c.l = std::min(c.l, l); c.r = std::max(c.r, r);
                    c.b = std::min(c.b, b); c.t = std::max(c.t, t);
                }
                if (!o.grouped) c.anchor = true;
            }
        }
    }
    if (cells.size() < 3) {
        return {false, "Couldn't find any blocks to decorate around."};
    }

    auto has = [&](int cx, int cy) { return cells.count(K(cx, cy)) > 0; };

    // ---------------------------------------------------------- 3. exposed faces -> runs
    std::map<int, std::vector<int>> topRows, botRows, leftCols, rightCols;
    for (auto const& kv : cells) {
        Cell const& c = kv.second;
        if (!c.anchor) continue;
        if (!has(c.cx, c.cy + 1)) topRows[c.cy].push_back(c.cx);
        if (!has(c.cx, c.cy - 1)) botRows[c.cy].push_back(c.cx);
        if (!has(c.cx - 1, c.cy)) leftCols[c.cx].push_back(c.cy);
        if (!has(c.cx + 1, c.cy)) rightCols[c.cx].push_back(c.cy);
    }
    std::vector<Run> runs;
    auto buildRuns = [&](std::map<int, std::vector<int>>& m, int dir, bool horizontal) {
        for (auto& kv : m) {
            auto& v = kv.second;
            std::sort(v.begin(), v.end());
            size_t i = 0;
            while (i < v.size()) {
                size_t j = i;
                while (j + 1 < v.size() && v[j + 1] == v[j] + 1) ++j;
                float a0 = 1e9f, a1 = -1e9f, pos = 0.f;
                int n = 0;
                for (size_t k = i; k <= j; ++k) {
                    Cell const& c = horizontal ? cells.at(K(v[k], kv.first)) : cells.at(K(kv.first, v[k]));
                    if (horizontal) {
                        a0 = std::min(a0, c.l); a1 = std::max(a1, c.r);
                        pos += (dir == 0 ? c.t : c.b);
                    } else {
                        a0 = std::min(a0, c.b); a1 = std::max(a1, c.t);
                        pos += (dir == 3 ? c.r : c.l);
                    }
                    ++n;
                }
                runs.push_back({dir, a0, a1, pos / static_cast<float>(n)});
                i = j + 1;
            }
        }
    };
    buildRuns(topRows, 0, true);
    buildRuns(botRows, 1, true);
    buildRuns(leftCols, 2, false);
    buildRuns(rightCols, 3, false);

    // ---------------------------------------------------------- 4. build the decoration
    std::mt19937 rng(static_cast<unsigned>(std::hash<std::string>{}(std::string(level->m_levelName))) ^ 0x5eedu);
    auto rnd = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    auto chance = [&](float p) { return rnd(0.f, 1.f) < p; };

    Theme th = themeFor(style);
    Builder b;
    int stageEnd = 0;   // each stage gets its own object budget so none of them starves the others
    int strips = 0, clusters = 0, fillItems = 0;

    // colours: theme triggers at x = 0 (one for the level's own sky/ground/line, one per new channel)
    float ty = maxY + 120.f;
    b.colorTrigger(0, ty, 1000, th.bg);
    b.colorTrigger(0, ty + 30, 1001, th.ground);
    b.colorTrigger(0, ty + 60, 1002, th.line);
    for (int i = 0; i < SLOTS; ++i) b.colorTrigger(0, ty + 90 + 30.f * i, chId[i], th.ch[i]);

    std::shuffle(runs.begin(), runs.end(), rng);

    stageEnd = b.count + 1300;
    // --- 4a. glowing edge lines that follow every exposed block face
    {
        int idx = 0;
        for (auto const& r : runs) {
            if (b.count >= stageEnd) break;
            float len = r.a1 - r.a0;
            if (len < 20.f) continue;
            int e = chId[(idx++ % 2 == 0) ? EDGE : EDGE2];
            float mid = (r.a0 + r.a1) / 2.f;
            const float thick = 3.f;
            if (r.dir < 2) {
                float side = (r.dir == 0) ? 1.f : -1.f;
                b.obj(1, mid, r.pos + side * thick / 2.f, e, -1, len / 30.f, thick / 30.f, 0, false, -1);
                b.obj(1, mid, r.pos + side * 6.f, chId[GLOW], -1, len / 30.f, 0.38f, 0, false, -3);
            } else {
                float side = (r.dir == 3) ? 1.f : -1.f;
                b.obj(1, r.pos + side * thick / 2.f, mid, e, -1, thick / 30.f, len / 30.f, 0, false, -1);
                b.obj(1, r.pos + side * 6.f, mid, chId[GLOW], -1, 0.38f, len / 30.f, 0, false, -3);
            }
            ++strips;
        }
    }

    Spacer clusterSp(95.f);
    std::vector<std::pair<float, float>> emitters;     // where particle emitters could go

    // --- 4b. things that grow out of the faces
    stageEnd = b.count + 1500;
    for (auto const& r : runs) {
        if (b.count >= stageEnd) break;
        float len = r.a1 - r.a0;
        if (len < 28.f) continue;

        if (r.dir <= 1) {                              // top / bottom faces
            bool up = (r.dir == 0);
            float outward = up ? 0.f : 180.f;
            float n = (len < 60.f) ? (chance(0.35f) ? 1.f : 0.f) : std::floor(len / 150.f) + (chance(0.6f) ? 1.f : 0.f);
            for (int k = 0; k < static_cast<int>(n); ++k) {
                float x = rnd(r.a0 + 10.f, r.a1 - 10.f);
                if (!clusterSp.take(x, r.pos)) continue;
                ++clusters;
                if (up && chance(0.30f)) emitters.push_back({x, r.pos + 18.f});

                if (style == Style::Horror) {
                    // teeth + blood drips
                    if (up) {
                        int teeth = 2 + static_cast<int>(rnd(0.f, 2.99f));
                        for (int t = 0; t < teeth; ++t) {
                            float sy = rnd(0.5f, 1.3f), sx = sy * rnd(0.32f, 0.5f);
                            float ang = rnd(-22.f, 22.f);
                            float dx, dy;
                            vec(ang, 15.f * sy * 0.85f, dx, dy);
                            b.obj(8, x + (t - teeth / 2.f) * 9.f + dx, r.pos + dy, chId[EDGE], chId[BODY], sx, sy, ang, false, -1);
                        }
                    } else {
                        float L = rnd(0.7f, 2.6f);
                        b.obj(1, x, r.pos - L * 15.f, chId[EDGE], -1, 0.07f, L, 0, false, -1);
                        b.obj(1, x, r.pos - L * 30.f - 3.f, chId[HI], -1, 0.15f, 0.15f, 45, false, -1);
                        if (chance(0.5f)) b.obj(1, x + 7.f, r.pos - L * 8.f, chId[EDGE2], -1, 0.05f, L * 0.5f, 0, false, -1);
                    }
                } else if (style == Style::Modern) {
                    // antenna posts with a square cap + tiny base blocks
                    float L = rnd(0.8f, 2.6f);
                    float sgn = up ? 1.f : -1.f;
                    b.obj(1, x, r.pos + sgn * L * 15.f, chId[EDGE], -1, 0.05f, L, 0, false, -1);
                    b.obj(1, x, r.pos + sgn * (L * 30.f + 5.f), chId[EDGE2], -1, 0.22f, 0.22f, 0, false, -1);
                    if (chance(0.5f)) {
                        b.obj(1, x + 12.f, r.pos + sgn * 6.f, chId[HI], -1, 0.16f, 0.16f, 0, false, -1);
                        b.obj(1, x - 12.f, r.pos + sgn * 6.f, chId[HI], -1, 0.16f, 0.16f, 0, false, -1);
                    }
                } else {
                    // neon crystal cluster
                    int g = 3 + static_cast<int>(rnd(0.f, 2.99f));
                    float spread = rnd(55.f, 85.f);
                    for (int i = 0; i < g; ++i) {
                        float off = (i - (g - 1) / 2.f) / std::max(1.f, (g - 1) / 2.f);
                        float ang = outward + off * spread / 2.f + rnd(-6.f, 6.f);
                        float sy = rnd(0.55f, 1.5f) * (std::fabs(off) < 0.2f ? 1.25f : 1.f);
                        float sx = sy * rnd(0.28f, 0.4f);
                        float dx, dy;
                        vec(ang, 0.22f * 60.f * sy, dx, dy);
                        int edgeCh = chId[((i + k) % 2 == 0) ? EDGE : EDGE2];
                        gem(b, x + dx, r.pos + dy, ang, sx, sy, chId[BODY], edgeCh, chId[HI]);
                    }
                }
                // sparkles floating off the face
                for (int s = 0; s < 2; ++s) {
                    float dx, dy;
                    vec(outward + rnd(-60.f, 60.f), rnd(25.f, 90.f), dx, dy);
                    float sz = rnd(0.10f, 0.2f);
                    b.obj(1, x + dx, r.pos + dy, chId[SPARK], -1, sz, sz, 45, false, -1);
                }
            }
            // gem studs on the ends of the run (convex corners)
            if (len >= 60.f && chance(0.5f) && b.count < stageEnd) {
                for (int end = 0; end < 2; ++end) {
                    float cx = end == 0 ? r.a0 : r.a1;
                    b.obj(1, cx, r.pos + (up ? 3.f : -3.f), chId[HI], -1, 0.24f, 0.24f, 45, false, -1);
                    b.obj(1, cx, r.pos + (up ? 3.f : -3.f), chId[SPARK], -1, 0.10f, 0.10f, 45, false, -1);
                }
            }
        } else {                                       // left / right faces: smaller, rarer
            if (len < 60.f || !chance(0.45f)) continue;
            bool right = (r.dir == 3);
            float y = rnd(r.a0 + 12.f, r.a1 - 12.f);
            if (!clusterSp.take(r.pos, y)) continue;
            ++clusters;
            float ang = right ? 90.f : 270.f;
            if (style == Style::Horror) {
                float sy = rnd(0.5f, 1.1f), sx = sy * 0.4f;
                float dx, dy;
                vec(ang, 15.f * sy * 0.85f, dx, dy);
                b.obj(8, r.pos + dx, y + dy, chId[EDGE], chId[BODY], sx, sy, ang, false, -1);
            } else if (style == Style::Modern) {
                float L = rnd(0.5f, 1.4f);
                float sgn = right ? 1.f : -1.f;
                b.obj(1, r.pos + sgn * L * 15.f, y, chId[EDGE], -1, L, 0.05f, 0, false, -1);
                b.obj(1, r.pos + sgn * (L * 30.f + 5.f), y, chId[EDGE2], -1, 0.2f, 0.2f, 0, false, -1);
            } else {
                float sy = rnd(0.5f, 1.1f), sx = sy * rnd(0.3f, 0.4f);
                float dx, dy;
                vec(ang, 0.22f * 60.f * sy, dx, dy);
                gem(b, r.pos + dx, y + dy, ang, sx, sy, chId[BODY], chId[EDGE2], chId[HI]);
            }
        }
    }

    // ---------------------------------------------------------- 5. fill the empty space around the blocks
    // distance (in cells) from the nearest block, up to 9
    std::unordered_map<long long, int> dist;
    {
        size_t n = 0;
        size_t stride = cells.size() > 9000 ? 2 : 1;
        for (auto const& kv : cells) {
            if ((n++ % stride) != 0) continue;
            Cell const& c = kv.second;
            for (int dx = -9; dx <= 9; ++dx) {
                for (int dy = -9; dy <= 9; ++dy) {
                    int d = std::max(std::abs(dx), std::abs(dy));
                    auto key = K(c.cx + dx, c.cy + dy);
                    auto it = dist.find(key);
                    if (it == dist.end()) dist[key] = d;
                    else if (d < it->second) it->second = d;
                }
            }
        }
    }
    // keep clear of anything the player interacts with
    std::unordered_set<long long> clear;
    for (auto key : hazardCells) {
        int cx = static_cast<int>(key >> 32) - 200000;
        int cy = static_cast<int>(key & 0xffffffffu) - 200000;
        for (int dx = -2; dx <= 2; ++dx)
            for (int dy = -2; dy <= 2; ++dy) clear.insert(K(cx + dx, cy + dy));
    }

    std::vector<std::pair<int, int>> closeCand, farCand;
    for (auto const& kv : dist) {
        if (cells.count(kv.first) || clear.count(kv.first)) continue;
        int cx = static_cast<int>(kv.first >> 32) - 200000;
        int cy = static_cast<int>(kv.first & 0xffffffffu) - 200000;
        if (kv.second >= 2 && kv.second <= 6) closeCand.push_back({cx, cy});
        if (kv.second >= 5) farCand.push_back({cx, cy});
    }
    // sort first so the shuffle is the same for the same level
    std::sort(closeCand.begin(), closeCand.end());
    std::sort(farCand.begin(), farCand.end());
    std::shuffle(closeCand.begin(), closeCand.end(), rng);
    std::shuffle(farCand.begin(), farCand.end(), rng);

    // 5a. small themed details near the structure
    {
        Spacer sp(60.f);
        int limit = std::min<int>(650, static_cast<int>(closeCand.size() / 5) + 60);
        int fog = 0;
        stageEnd = b.count + 800;
        for (auto const& c : closeCand) {
            if (fillItems >= limit || b.count >= stageEnd) break;
            float x = c.first * 30.f + rnd(2.f, 28.f), y = c.second * 30.f + rnd(2.f, 28.f);
            if (!sp.take(x, y)) continue;
            ++fillItems;
            float roll = rnd(0.f, 1.f);
            if (style == Style::Neon) {
                if (roll < 0.55f) {
                    float s = rnd(0.14f, 0.30f);
                    b.obj(1, x, y, chId[chance(0.5f) ? FEDGE : HI], -1, s, s, 45, false, -3);
                } else if (roll < 0.80f) {                    // little plus sign
                    float L = rnd(0.35f, 0.6f);
                    b.obj(1, x, y, chId[FEDGE], -1, L, 0.05f, 0, false, -3);
                    b.obj(1, x, y, chId[FEDGE], -1, 0.05f, L, 0, false, -3);
                } else {
                    float sy = rnd(0.5f, 1.0f);
                    gem(b, x, y, rnd(-30.f, 30.f), sy * 0.35f, sy, chId[FBODY], chId[FEDGE], -1, -3);
                }
            } else if (style == Style::Horror) {
                if (roll < 0.55f) {                            // ash flecks
                    float s = rnd(0.08f, 0.2f);
                    b.obj(1, x, y, chId[FEDGE], -1, s, s, rnd(0.f, 90.f), false, -3);
                } else if (roll < 0.85f) {                     // thin cracks
                    float L = rnd(0.4f, 1.1f);
                    b.obj(1, x, y, chId[FEDGE], -1, 0.04f, L, rnd(-35.f, 35.f), false, -3);
                } else if (fog < 28) {                         // dark fog patch
                    ++fog;
                    b.obj(1, x, y, chId[FBODY], -1, rnd(2.f, 4.f), rnd(1.5f, 3.f), 0, false, -3);
                }
            } else {
                if (roll < 0.50f) {
                    float s = rnd(0.16f, 0.3f);
                    b.obj(1, x, y, chId[FEDGE], -1, s, s, 0, false, -3);
                } else if (roll < 0.80f) {
                    float L = rnd(0.4f, 1.0f);
                    b.obj(1, x, y, chId[FBODY], -1, L, 0.04f, 0, false, -3);
                } else {
                    float s = rnd(0.10f, 0.16f);
                    b.obj(1, x, y, chId[HI], -1, s, s, 45, false, -3);
                }
            }
            if (chance(0.06f)) emitters.push_back({x, y});
        }
    }

    // 5b. bigger feature pieces in the large open gaps
    {
        Spacer sp(220.f);
        int placed = 0;
        stageEnd = b.count + 500;
        for (auto const& c : farCand) {
            if (placed >= 36 || b.count >= stageEnd) break;
            float x = c.first * 30.f + 15.f, y = c.second * 30.f + 15.f;
            if (!sp.take(x, y)) continue;
            ++placed; ++fillItems;
            emitters.push_back({x, y});
            if (style == Style::Neon) {
                int n = 5 + static_cast<int>(rnd(0.f, 2.99f));
                float base = rnd(0.f, 360.f), sy0 = rnd(1.2f, 2.2f);
                for (int i = 0; i < n; ++i) {
                    float a = base + i * 360.f / n + rnd(-10.f, 10.f);
                    float sy = sy0 * rnd(0.7f, 1.15f), sx = sy * rnd(0.3f, 0.42f);
                    float dx, dy;
                    vec(a, 0.45f * 60.f * sy, dx, dy);
                    gem(b, x + dx, y + dy, a, sx, sy, chId[FBODY], chId[FEDGE], (i % 2 == 0) ? chId[HI] : -1, -3);
                }
                b.obj(1, x, y, chId[GLOW], -1, 1.5f, 1.5f, 45, false, -3);
            } else if (style == Style::Horror) {
                // a jagged dead tree / thorn burst
                int n = 4 + static_cast<int>(rnd(0.f, 3.99f));
                for (int i = 0; i < n; ++i) {
                    float a = rnd(-70.f, 70.f);
                    float sy = rnd(0.8f, 1.8f);
                    float dx, dy;
                    vec(a, 15.f * sy, dx, dy);
                    b.obj(8, x + dx, y - 40.f + dy, chId[FEDGE], chId[FBODY], sy * 0.3f, sy, a, false, -3);
                }
                b.obj(1, x, y, chId[GLOW], -1, 1.8f, 1.2f, 0, false, -3);
            } else {
                // geometric cluster: nested squares
                float s = rnd(0.5f, 1.0f);
                b.obj(1, x, y, chId[FEDGE], -1, s, s, 45, false, -3);
                b.obj(1, x, y, chId[FEDGE], -1, s * 0.6f, s * 0.6f, 45, false, -3);
                b.obj(1, x, y, chId[HI], -1, s * 0.2f, s * 0.2f, 45, false, -3);
                b.obj(1, x, y, chId[GLOW], -1, s * 1.6f, s * 1.6f, 45, false, -3);
            }
        }
    }

    // ---------------------------------------------------------- 6. particle emitters
    {
        std::shuffle(emitters.begin(), emitters.end(), rng);
        Spacer sp(260.f);
        int placed = 0;
        for (auto const& e : emitters) {
            if (placed >= 36) break;
            if (!sp.take(e.first, e.second)) continue;
            int variant = (placed % 3 == 2) ? 1 : 0;
            int ch = chId[(placed % 2 == 0) ? SPARK : HI];
            b.particle(e.first, e.second, ch, particleString(style, variant), -1);
            ++placed;
        }
    }

    if (b.count <= 8) {
        return {false, "Couldn't find room to decorate this level."};
    }

    // ---------------------------------------------------------- 7. write the level back
    std::string rebuilt = header + ";";
    for (auto const& s : keep) { rebuilt += s; rebuilt += ';'; }
    rebuilt += b.out;

    // keep a backup so Undo works
    Mod::get()->setSavedValue<std::string>(backupKey(level), packed);

    std::string compressed = ZipUtils::compressString(rebuilt, false, 9, 11);
    level->m_levelString = compressed;
    GameLevelManager::sharedState()->saveLevel(level);

    return {true, fmt::format("{}: {} objects, {} edge lines, {} crystals, {} particles.",
                              styleName(style), b.count, strips, clusters, b.particles)};
}

DecoResult undoDecorate(GJGameLevel* level) {
    if (!level) return {false, "No level selected."};
    auto key = backupKey(level);
    auto backup = Mod::get()->getSavedValue<std::string>(key, "");
    if (backup.empty()) return {false, "Nothing to undo for this level."};
    level->m_levelString = backup;
    GameLevelManager::sharedState()->saveLevel(level);
    Mod::get()->setSavedValue<std::string>(key, "");
    return {true, "Level restored."};
}
}
