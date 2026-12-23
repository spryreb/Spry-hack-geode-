#pragma once
#include "Common.hpp"
#include <string>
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

    // one point of the line the player drew while recording
    struct PathPoint {
        int   frame;
        float x;
        float y;
    };

    struct Data {
        std::string levelKey;
        std::string levelName;
        std::vector<Input> inputs;
        std::vector<PathPoint> path;
        int lastFrame = 0;
        std::string customName;   // the name the user typed before pressing Record ("" = use the level name)
    };

    // one entry of the replay list
    struct Meta {
        int id = 0;
        std::string name;
        std::string levelName;
        int clicks = 0;
        int frames = 0;
    };

    Mode mode();

    // ----- menu actions (return a status message) -----
    std::string armRecord(std::string const& name = "");   // next level you play gets recorded (with this name)
    std::string done();        // stop recording (saves it as a new replay) / stop playback
    std::string armPlay();     // next level you open replays the SELECTED replay

    // ----- the replay list -----
    std::vector<Meta> list();                    // every saved replay, newest first
    int  selected();                             // id of the picked replay (0 = none)
    void select(int id);
    std::string remove(int id);                  // delete a replay
    std::vector<PathPoint> pathOf(int id);       // the line that replay drew

    bool hasLast();
    std::string summary();     // one-line text
    std::string details();     // longer text

    // ----- used by the game hooks -----
    void onLevelStart(GJGameLevel* level);
    std::string lastLevelName();                 // the last level you opened (pre-fills the replay name)
    void onReset(int frame);
    void recordButton(int frame, bool down, int button, bool p1, int tick);
    void recordPos(int frame, float x, float y);   // called every frame while recording (player 1)
    bool popDue(int frame, int tick, Input& out);
    bool blocksUser();         // true while a replay is running: real clicks are ignored
    void onLevelEnd();         // level finished: the replay is over, clicks work again
    bool injecting();
    void setInjecting(bool v);

    // where the recorded player was at a given physics step (smoothly between the saved points)
    bool pathAt(int frame, float& x, float& y);

    // the replay that is playing right now (for drawing its line in the level)
    std::vector<PathPoint> const& playPath();
    std::vector<Input> const& playInputs();
}
