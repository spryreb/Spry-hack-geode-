#include "Sounds.hpp"
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include <algorithm>
#include <filesystem>

using namespace geode::prelude;

namespace spry::sounds {
namespace {
    std::string slotName(int s) { return s == PRESS ? "press" : "release"; }
    std::string fileKey(int s) { return "click-file-" + slotName(s); }
    std::string nameKey(int s) { return "click-name-" + slotName(s); }

    std::filesystem::path saveDir() { return std::filesystem::path(Mod::get()->getSaveDir().string()); }

    int s_state[2] = {-1, -1};     // -1 = not checked yet, 0 = no sound, 1 = has a sound

    std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }
}

bool has(int slot) {
    if (slot < 0 || slot > 1) return false;
    if (s_state[slot] < 0) {
        auto f = Mod::get()->getSavedValue<std::string>(fileKey(slot), "");
        std::error_code ec;
        s_state[slot] = (!f.empty() && std::filesystem::exists(saveDir() / f, ec)) ? 1 : 0;
    }
    return s_state[slot] == 1;
}

std::string fileName(int slot) {
    if (!has(slot)) return "";
    return Mod::get()->getSavedValue<std::string>(nameKey(slot), "");
}

void clear(int slot) {
    if (slot < 0 || slot > 1) return;
    auto f = Mod::get()->getSavedValue<std::string>(fileKey(slot), "");
    if (!f.empty()) {
        std::error_code ec;
        std::filesystem::remove(saveDir() / f, ec);
    }
    Mod::get()->setSavedValue<std::string>(fileKey(slot), "");
    Mod::get()->setSavedValue<std::string>(nameKey(slot), "");
    s_state[slot] = 0;
}

void pick(int slot, std::function<void(std::string, bool)> done) {
    geode::utils::file::FilePickOptions opts;
    geode::async::spawn(
        geode::utils::file::pick(geode::utils::file::PickMode::OpenFile, opts),
        [slot, done](geode::utils::file::PickResult result) {
            if (!result.isOk()) {
                done("Couldn't open the file picker.", false);
                return;
            }
            auto picked = result.unwrap();
            if (!picked) {
                done("Cancelled.", false);
                return;
            }
            std::filesystem::path src(picked->string());      // through a string: works with any path type
            std::string ext = lower(src.extension().string());
            static char const* ok[] = {".ogg", ".mp3", ".wav", ".mp4", ".m4a", ".flac", ".aac"};
            if (std::find(std::begin(ok), std::end(ok), ext) == std::end(ok)) {
                done("Pick an .ogg, .mp3, .wav, .m4a or .mp4 file.", false);
                return;
            }

            std::error_code ec;
            std::filesystem::create_directories(saveDir(), ec);
            clear(slot);                                                // remove the old one first
            std::string copyName = "click-" + slotName(slot) + ext;
            std::filesystem::copy_file(src, saveDir() / copyName, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec) {
                done("Couldn't copy that file: " + ec.message(), false);
                return;
            }
            Mod::get()->setSavedValue<std::string>(fileKey(slot), copyName);
            Mod::get()->setSavedValue<std::string>(nameKey(slot), src.filename().string());
            s_state[slot] = 1;
            done("Sound saved: " + src.filename().string(), true);
        });
}

void play(int slot) {
    if (!has(slot)) return;
    auto f = Mod::get()->getSavedValue<std::string>(fileKey(slot), "");
    FMODAudioEngine::sharedEngine()->playEffect((saveDir() / f).string());
}

}
