#pragma once
#include "Common.hpp"
#include <functional>
#include <string>

// Custom click sounds: one sound for pressing, one for letting go. Any .ogg / .mp3 / .wav / .m4a / .mp4.
namespace spry::sounds {
    constexpr int PRESS = 0;
    constexpr int RELEASE = 1;

    bool has(int slot);
    std::string fileName(int slot);                                   // the name of the file the user picked
    void pick(int slot, std::function<void(std::string, bool)> done); // opens the file picker
    void clear(int slot);
    void play(int slot);                                              // does nothing if no sound is set
}
