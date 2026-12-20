#include <Geode/Geode.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include "Common.hpp"

using namespace geode::prelude;

// ================= Unlock All Icons =================
// While the hack is on, the game thinks every icon, colour, trail, death effect and so on is unlocked.
class $modify(SpryGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (spry::g_unlockAll) return true;
        return GameManager::isIconUnlocked(id, type);
    }

    bool isColorUnlocked(int id, UnlockType type) {
        if (spry::g_unlockAll) return true;
        return GameManager::isColorUnlocked(id, type);
    }
};

class $modify(SpryStatsManager, GameStatsManager) {
    bool isItemUnlocked(UnlockType type, int id) {
        if (spry::g_unlockAll) return true;
        return GameStatsManager::isItemUnlocked(type, id);
    }
};
