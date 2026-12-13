#pragma once
#include "Common.hpp"

// The big round red "S" button. Tap = open the Spry menu, drag = move it (position is saved).
class SpryFab : public CCMenu {
protected:
    CCDrawNode* m_outer = nullptr;
    CCDrawNode* m_inner = nullptr;
    CCLabelBMFont* m_s = nullptr;
    int m_shown = -1;
    bool m_moved = false;
    CCPoint m_startLoc = CCPoint(0.f, 0.f);
    CCPoint m_grab = CCPoint(0.f, 0.f);

    bool init() override;
    void redraw();
    void applySavedPos();
    void savePos();
    void onTap(CCObject*);
    void update(float dt) override;
    bool ccTouchBegan(CCTouch* t, CCEvent* e) override;
    void ccTouchMoved(CCTouch* t, CCEvent* e) override;
    void ccTouchEnded(CCTouch* t, CCEvent* e) override;

public:
    static SpryFab* create();
    static void addTo(CCNode* parent);
};
