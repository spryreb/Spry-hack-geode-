#pragma once
#include "Common.hpp"

// Random enter / exit effects for the menus: buttons fly in and out, spin, drop, burst, and sometimes explode.
namespace spry::fx {
    // Makes the pieces of a popup (everything in the button menu + the other labels / plates) come in.
    void playEnter(CCNode* mainLayer, CCNode* buttonMenu, CCNode* bg);

    // Makes them leave (fly out, spin, fall, explode ...). Returns how long it takes, in seconds.
    float playExit(CCNode* mainLayer, CCNode* buttonMenu, CCNode* bg);

    // true now and then, so the main menu keeps its original "flip in" look as one of the random choices
    bool pickClassic();
}
