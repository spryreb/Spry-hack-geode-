#include "Cosmetics.hpp"
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>

namespace spry::cosmetics {
namespace {
    std::map<int, CCTexture2D*> g_tex;
    std::map<int, bool> g_loaded;
    int g_stamp = 0;

    std::string saveKey(int c) { return "icon-" + std::to_string(c); }

    char const* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string b64enc(std::vector<unsigned char> const& d) {
        std::string out;
        out.reserve((d.size() + 2) / 3 * 4);
        size_t i = 0;
        while (i + 2 < d.size()) {
            unsigned v = (d[i] << 16) | (d[i + 1] << 8) | d[i + 2];
            out += B64[(v >> 18) & 63]; out += B64[(v >> 12) & 63]; out += B64[(v >> 6) & 63]; out += B64[v & 63];
            i += 3;
        }
        if (i + 1 == d.size()) {
            unsigned v = d[i] << 16;
            out += B64[(v >> 18) & 63]; out += B64[(v >> 12) & 63]; out += "==";
        } else if (i + 2 == d.size()) {
            unsigned v = (d[i] << 16) | (d[i + 1] << 8);
            out += B64[(v >> 18) & 63]; out += B64[(v >> 12) & 63]; out += B64[(v >> 6) & 63]; out += '=';
        }
        return out;
    }

    std::vector<unsigned char> b64dec(std::string const& s) {
        int rev[256];
        for (int i = 0; i < 256; ++i) rev[i] = -1;
        for (int i = 0; i < 64; ++i) rev[static_cast<unsigned char>(B64[i])] = i;
        std::vector<unsigned char> out;
        unsigned acc = 0;
        int bits = 0;
        for (unsigned char ch : s) {
            if (ch == '=') break;
            int v = rev[ch];
            if (v < 0) continue;
            acc = (acc << 6) | static_cast<unsigned>(v);
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                out.push_back(static_cast<unsigned char>((acc >> bits) & 0xFF));
            }
        }
        return out;
    }

    CCTexture2D* makeTexture(std::vector<unsigned char> const& bytes, int cat) {
        if (bytes.size() < 8) return nullptr;
        auto img = new CCImage();
        if (!img->initWithImageData(const_cast<unsigned char*>(bytes.data()), static_cast<int>(bytes.size()))) {
            img->release();
            return nullptr;
        }
        std::string key = "spry-icon-" + std::to_string(cat) + "-" + std::to_string(++g_stamp);
        auto tex = CCTextureCache::sharedTextureCache()->addUIImage(img, key.c_str());
        img->release();
        return tex;
    }

    // returns a message ("" = success)
    std::string setFromFile(int cat, std::string const& path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) return "Couldn't read that file.";
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (bytes.size() < 8 || bytes[0] != 0x89 || bytes[1] != 'P' || bytes[2] != 'N' || bytes[3] != 'G') {
            return "That isn't a PNG file.";
        }
        if (bytes.size() > 2500000) return "That PNG is too big (max 2.5 MB).";
        auto tex = makeTexture(bytes, cat);
        if (!tex) return "Couldn't load that PNG.";
        Mod::get()->setSavedValue<std::string>(saveKey(cat), b64enc(bytes));
        g_tex[cat] = tex;
        g_loaded[cat] = true;
        return "";
    }
}

CCTexture2D* texture(int cat) {
    if (cat < 0 || cat >= COUNT) return nullptr;
    if (!g_loaded[cat]) {                    // read the saved PNG only once
        g_loaded[cat] = true;
        auto saved = Mod::get()->getSavedValue<std::string>(saveKey(cat), "");
        if (!saved.empty()) g_tex[cat] = makeTexture(b64dec(saved), cat);
    }
    auto it = g_tex.find(cat);
    return it == g_tex.end() ? nullptr : it->second;
}

void clear(int cat) {
    if (cat < 0 || cat >= COUNT) return;
    Mod::get()->setSavedValue<std::string>(saveKey(cat), "");
    g_tex[cat] = nullptr;
    g_loaded[cat] = true;
}

int categoryOf(PlayerObject* p) {
    if (!p) return -1;
    if (p->m_isSpider) return -1;
    if (p->m_isShip) return 1;
    if (p->m_isBird) return 2;
    if (p->m_isBall) return 3;
    if (p->m_isDart) return 4;
    if (p->m_isRobot) return 5;
    if (p->m_isSwing) return 6;
    return 0;
}

void pickPng(int cat, std::function<void(std::string, bool)> done) {
    geode::utils::file::FilePickOptions opts;
    geode::async::spawn(
        geode::utils::file::pick(geode::utils::file::PickMode::OpenFile, opts),
        [cat, done](geode::utils::file::PickResult result) {
            if (!result.isOk()) {
                done("Couldn't open the file picker.", false);
                return;
            }
            auto picked = result.unwrap();
            if (!picked) {
                done("Cancelled.", false);
                return;
            }
            std::string path = picked->string();
            std::string err = setFromFile(cat, path);
            if (!err.empty()) {
                done(err, false);
                return;
            }
            done(std::string(name(cat)) + " PNG saved! It shows up in levels.", true);
        });
}
}
