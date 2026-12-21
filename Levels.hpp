#pragma once
#include "Common.hpp"

// Everything the Levels tab hacks do while a level is open (implemented in Levels.cpp).
namespace spry::levels {
    void beforeInit(GJGameLevel* level);       // just before a level loads
    void afterInit(PlayLayer* pl);             // right after it loaded
    void postUpdate(PlayLayer* pl, float dt);  // every frame
    void onReset(PlayLayer* pl);               // every respawn / restart
    void extrapolate(PlayLayer* pl, float dt); // Frame Extrapolation: show where things will be between steps
    void restoreExtrap(PlayLayer* pl);         // ... and put them back before the game updates
    void onUserButton(bool down);              // your real finger / key
    bool autoInjecting();                      // true while the Auto Clicker is pressing
    bool duelClicks(GJBaseGameLayer* layer);   // should a click also press the other player?
    float adjustDt(float dt);                  // Respawn Lag Fix
    void jumpHack(PlayerObject* p);            // Jump Hack, called right before a press
    void autoSong(GJGameLevel* level);         // Auto Song Download
    void applyLayoutMode();                    // apply the Layout Mode box to the open level
    void applyLDM(bool on);                    // apply the LDM box to the open level
}
