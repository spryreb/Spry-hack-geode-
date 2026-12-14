#pragma once
#include "Common.hpp"
#include <vector>

namespace spry::bot {
    enum class Mode { Idle, Recording, Playing };

    struct Input {
        int  frame;   // physics step the input happened on
        bool down;    // true = press, false = release
        int  button;  // 1 = jump, 2 = left, 3 = right
        bool p1;      // player 1 or 2
        int  half = -1; // which physics tick of that step (0 / 1), -1 = unknown (old recordings)
    };

    struct Data {
        std::string levelKey;
        std::string levelName;
        std::vector<Input> inputs;
        int lastFrame = 0;
    };

    Mode mode();

    // ----- menu actions (return a status message) -----
    std::string armRecord();   // next level you play gets recorded
    std::string done();        // stop recording (saves it) / stop playback
    std::string armPlay();     // next level you open replays the last bot

    bool hasLast();
    std::string summary();     // one-line text for the bar
    std::string details();     // longer text shown when the bar is clicked

    // ----- used by the game hooks -----
    void onLevelStart(GJGameLevel* level);
    void onReset(int frame);
    void recordButton(int frame, bool down, int button, bool p1, int tick);
    bool popDue(int frame, int tick, Input& out);
    bool blocksUser();         // true while a replay is running: real clicks are ignored
    void onLevelEnd();         // level finished: the replay is over, clicks work again
    bool injecting();
    void setInjecting(bool v);
}
