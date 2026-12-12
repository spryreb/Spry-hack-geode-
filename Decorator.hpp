#pragma once
#include "Common.hpp"

namespace spry {
    enum class Style { Neon = 0, Horror = 1, Modern = 2 };

    inline char const* styleName(Style s) {
        switch (s) {
            case Style::Neon: return "Neon";
            case Style::Horror: return "Horror";
            default: return "Modern";
        }
    }

    struct DecoResult {
        bool ok;
        std::string message;
    };

    // Adds decoration objects + colour triggers to an editor (local) level.
    DecoResult decorate(GJGameLevel* level, Style style);
    // Restores the level as it was right before the last decorate.
    DecoResult undoDecorate(GJGameLevel* level);
}
