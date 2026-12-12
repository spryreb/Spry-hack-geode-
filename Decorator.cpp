#include "Decorator.hpp"
#include <random>
#include <sstream>
#include <algorithm>

namespace spry {
namespace {
    struct Palette { ccColor3B bg, ground, line, c1, c2, c3; };

    Palette paletteFor(Style s) {
        switch (s) {
            case Style::Neon:
                return { {8, 6, 28}, {10, 10, 40}, {0, 255, 255}, {0, 240, 255}, {255, 0, 200}, {140, 60, 255} };
            case Style::Horror:
                return { {12, 0, 0}, {30, 0, 0}, {150, 0, 0}, {150, 0, 0}, {45, 45, 45}, {190, 180, 160} };
            default:
                return { {18, 22, 30}, {30, 36, 48}, {255, 255, 255}, {235, 235, 240}, {0, 150, 255}, {55, 65, 82} };
        }
    }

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

    // Builds object strings. Every deco object is "no touch" (key 121) so it can't affect gameplay.
    struct Builder {
        std::string out;
        int count = 0;

        // ch = colour channel (1-3 are set by our colour triggers)
        void obj(int id, float x, float y, int ch, float sx, float sy, float rot = 0.f, bool flipY = false, int z = -3) {
            out += fmt::format("1,{},2,{},3,{},21,{},24,{},128,{},129,{},121,1", id, x, y, ch, z, sx, sy);
            if (rot != 0.f) out += fmt::format(",6,{}", rot);
            if (flipY) out += ",5,1";
            out += ';';
            ++count;
        }

        void colorTrigger(float x, float y, int target, ccColor3B c) {
            out += fmt::format("1,899,2,{},3,{},7,{},8,{},9,{},10,0,23,{};",
                               x, y, int(c.r), int(c.g), int(c.b), target);
        }
    };
}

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

    // find how big the level is
    float maxX = 0.f;
    auto segs = split(raw, ';');
    for (size_t i = 1; i < segs.size(); ++i) {
        auto parts = split(segs[i], ',');
        for (size_t j = 0; j + 1 < parts.size(); j += 2) {
            if (parts[j] == "2") maxX = std::max(maxX, std::strtof(parts[j + 1].c_str(), nullptr));
        }
    }
    float width = std::max(maxX + 150.f, 600.f);

    std::mt19937 rng(static_cast<unsigned>(std::hash<std::string>{}(std::string(level->m_levelName))));
    auto rnd = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    constexpr int CAP = 4000;

    auto p = paletteFor(style);
    Builder b;

    // colours (triggers sit at x=0 so they fire as soon as the level starts)
    b.colorTrigger(0, 345, 1000, p.bg);
    b.colorTrigger(0, 375, 1001, p.ground);
    b.colorTrigger(0, 405, 1002, p.line);
    b.colorTrigger(0, 435, 1, p.c1);
    b.colorTrigger(0, 465, 2, p.c2);
    b.colorTrigger(0, 495, 3, p.c3);

    float mid = width / 2.f;
    float lenScale = width / 30.f;

    if (style == Style::Neon) {
        b.obj(1, mid, 2, 1, lenScale, 0.08f);
        b.obj(1, mid, 8, 2, lenScale, 0.04f);
        b.obj(1, mid, 60, 3, lenScale, 0.03f);
        b.obj(1, mid, 240, 3, lenScale, 0.03f);
        int k = 0;
        for (float x = 90; x < width && b.count < CAP; x += rnd(160, 320)) {
            float s = rnd(2, 7);
            b.obj(1, x, 15 * s, 1 + (k++ % 2), 0.12f, s);
        }
        for (float x = 0; x < width && b.count < CAP; x += rnd(90, 200)) {
            float s = rnd(0.3f, 0.7f);
            b.obj(1, x, rnd(50, 270), 1 + static_cast<int>(rnd(0, 2.99f)), s, s, 45.f);
        }
    } else if (style == Style::Horror) {
        for (float x = 30; x < width && b.count < CAP; x += rnd(70, 130)) {
            float s = rnd(0.5f, 0.9f);
            b.obj(8, x, 15 * s, 1, s, s);                      // spikes along the floor
        }
        for (float x = 60; x < width && b.count < CAP; x += rnd(90, 200)) {
            float s = rnd(1, 5);
            b.obj(1, x, 300 - 15 * s, 1, 0.08f, s);            // blood drips
        }
        for (float x = 100; x < width && b.count < CAP; x += rnd(250, 500)) {
            b.obj(1, x, rnd(80, 200), 2, rnd(3, 6), rnd(5, 9)); // dark fog blocks
        }
        for (float x = 200; x < width && b.count < CAP; x += rnd(600, 900)) {
            float s = rnd(0.2f, 0.4f);
            b.obj(1, x, rnd(200, 270), 3, s, s, 45.f);         // bone shards
        }
    } else {
        b.obj(1, mid, 2, 2, lenScale, 0.07f);
        for (int i = 1; i <= 4; ++i) b.obj(1, mid, 60.f * i, 3, lenScale, 0.05f);
        for (float x = 75; x < width && b.count < CAP; x += 150) b.obj(1, x, 150, 3, 0.04f, 10.f);
        for (float x = 225; x < width && b.count < CAP; x += 300) {
            float y = 60.f * (1 + static_cast<int>(rnd(0, 3.99f)));
            b.obj(1, x, y, 2, 0.3f, 0.3f);
        }
    }

    if (raw.back() != ';') raw += ';';
    raw += b.out;

    // keep a backup so Undo works
    Mod::get()->setSavedValue<std::string>(backupKey(level), packed);

    std::string compressed = ZipUtils::compressString(raw, false, 9, 11);
    level->m_levelString = compressed;
    GameLevelManager::sharedState()->saveLevel(level);

    return {true, fmt::format("{} decoration added ({} objects).", styleName(style), b.count)};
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
