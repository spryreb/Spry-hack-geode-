#include <Geode/Geode.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include "Common.hpp"

using namespace geode::prelude;

// ================= Creator hacks (level editor) =================

// Marks the level as verified. The field name is probed at compile time, so a game version that names it
// differently just means the hack does nothing instead of breaking the build.
template <class L>
static void forceVerified(L* level) {
    if constexpr (requires { level->m_isVerified = true; }) level->m_isVerified = true;
    if constexpr (requires { level->m_isVerifiedRaw = true; }) level->m_isVerifiedRaw = true;
}

// Verify Hack: lets you press Share on a level that was never verified
class $modify(SpryEditLevel, EditLevelLayer) {
    void onShare(CCObject* sender) {
        if (spry::g_verifyHack && m_level) forceVerified(m_level);
        EditLevelLayer::onShare(sender);
    }
};

// No Zoom Limit: if the game clamped the zoom, put the zoom you asked for back
class $modify(SpryEditorUI, EditorUI) {
    void updateZoom(float zoom) {
        EditorUI::updateZoom(zoom);
        if (spry::g_noZoomLimit && zoom > 0.01f && zoom < 1000.f && m_editorLayer && m_editorLayer->m_objectLayer) {
            m_editorLayer->m_objectLayer->setScale(zoom);
        }
    }
};
