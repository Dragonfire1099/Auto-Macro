#pragma once

#include <chrono>
#include <Geode/Geode.hpp>

#include "mod/config.hpp"
#include "mod/fxcensus.hpp"
#include "mod/session_hotkeys.hpp"
#include "mod/takeover.hpp"

namespace p1 {
namespace takeoverbtn {

constexpr int kTag = 0x51D90;
constexpr float kBtnW = 92.f, kBtnH = 26.f, kGap = 5.f, kMargin = 14.f, kTopFrac = 0.59f, kFarGap = 16.f, kTopFrac2 = 0.40f;

inline bool wanted() {
    if (g_takeoverBtn <= 0) return false;
    if (g_takeoverBtn >= 2) return true;
    return workerTag() == "local";
}

inline int wantedMode() {
    if (!g_started || g_sessionOver) return 0;
    if (takeover::personDriving()) return 2;
    if (g_takeSolveReq) return 0;
    if (takeover::keyOnly() && takeover::approaching()) return 1;
    if (g_uiSession && showingSolve()) return 1;
    return 0;
}

class Buttons : public cocos2d::CCLayer {
public:
    int m_mode = 0;

    static Buttons* create(int mode) {
        auto* p = new Buttons();
        if (p && p->init(mode)) {
            p->autorelease();
            return p;
        }
        delete p;
        return nullptr;
    }

    bool init(int mode) {
        using namespace cocos2d;
        if (!CCLayer::init()) return false;
        m_mode = mode;
        this->setTag(kTag);
        this->setID("takeover-buttons"_spr);
        this->setZOrder(1 << 20);
        const auto win = CCDirector::sharedDirector()->getWinSize();
        const float x = win.width - kMargin - kBtnW;
        if (mode == 1) {
            add(0, "Takeover", x, win.height * (1.f - kTopFrac) - kBtnH);
        } else {
            float top = win.height * (1.f - kTopFrac2) - kBtnH;
            add(1, "Replay", x, top);
            add(3, takeover::g_fromSolve ? "Hand back" : "End", x, top - (kBtnH + kGap));

            if (takeover::g_fromSolve) add(4, "Abandon", x, top - 2.f * (kBtnH + kGap) - kFarGap);
        }
        this->scheduleUpdate();
        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchEnabled(true);
        return true;
    }

    void registerWithTouchDispatcher() override {
        cocos2d::CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -600, true);
    }

    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent*) override {
        if (!isVisible() || blockedByMenu()) return false;
        const auto p = this->convertTouchToNodeSpace(touch);
        for (int i = 0; i < 5; ++i) {
            auto* bg = m_bg[i];
            if (!bg || !bg->isVisible() || !bg->boundingBox().containsPoint(p)) continue;
            geode::log::info("takeover buttons: touch claimed by button {}", i);
            act(i);
            return true;
        }
        if (!g_testKeys.empty()) geode::log::info("takeover buttons: touch not on a button (goes to the game)");
        return false;
    }
    void ccTouchMoved(cocos2d::CCTouch*, cocos2d::CCEvent*) override {}
    void ccTouchEnded(cocos2d::CCTouch*, cocos2d::CCEvent*) override {}
    void ccTouchCancelled(cocos2d::CCTouch*, cocos2d::CCEvent*) override {}

private:
    cocos2d::CCLayerColor* m_bg[5] = {};
    cocos2d::CCLabelBMFont* m_label[5] = {};
    std::chrono::steady_clock::time_point m_armedAt{};
    bool m_armed = false;
    static constexpr double kConfirmS = 2.0;

    void add(int i, const char* text, float x, float y) {
        using namespace cocos2d;
        auto* bg = CCLayerColor::create({0, 0, 0, 150}, kBtnW, kBtnH);
        bg->setPosition({x, y});
        auto* lbl = CCLabelBMFont::create(text, "bigFont.fnt");
        lbl->limitLabelWidth(kBtnW - 8.f, 0.45f, 0.1f);
        lbl->setPosition({kBtnW / 2.f, kBtnH / 2.f});
        bg->addChild(lbl);
        this->addChild(bg);
        m_bg[i] = bg;
        m_label[i] = lbl;
    }

    bool blockedByMenu() {
        auto* pl = PlayLayer::get();
        return pl && (pl->getChildByType<PauseLayer>(0) != nullptr || (pl->getParent() && pl->getParent()->getChildByType<PauseLayer>(0) != nullptr));
    }

    void act(int i) {
        if (i == 0) { g_btnTk = true; geode::log::info("takeover buttons: Takeover pressed"); }
        else if (i == 1) { g_btnF7 = true; geode::log::info("takeover buttons: Replay pressed"); }
        else if (i == 4) {
            const auto now = std::chrono::steady_clock::now();
            if (m_armed && std::chrono::duration<double>(now - m_armedAt).count() < kConfirmS) {
                m_armed = false;
                setAbandonText("Abandon");
                g_btnF9 = true;
                geode::log::info("takeover buttons: Abandon confirmed (F9)");
            } else {
                m_armed = true;
                m_armedAt = now;
                setAbandonText("Tap again to abandon");
                geode::log::info("takeover buttons: Abandon asked - a second tap within {:.0f} s confirms", kConfirmS);
            }
        }
        else { g_btnTk = true; geode::log::info("takeover buttons: Hand back / End pressed (F8)"); }
    }

    void setAbandonText(const char* t) {
        if (!m_label[4]) return;
        m_label[4]->setString(t);
        m_label[4]->limitLabelWidth(kBtnW - 8.f, 0.45f, 0.1f);
        if (m_bg[4]) m_bg[4]->setColor(m_armed ? cocos2d::ccColor3B{150, 30, 30} : cocos2d::ccColor3B{0, 0, 0});
    }

public:

    void update(float) override {
        if (m_armed && std::chrono::duration<double>(std::chrono::steady_clock::now() - m_armedAt).count() >= kConfirmS) {
            m_armed = false;
            setAbandonText("Abandon");
        }
    }
};

inline void testTap(int which) {
    using namespace cocos2d;
    auto* view = CCEGLView::sharedOpenGLView();
    if (!view) return;
    const auto win = CCDirector::sharedDirector()->getWinSize();
    float dx = win.width - kMargin - kBtnW / 2.f, dy = win.height * (takeover::personDriving() ? kTopFrac2 : kTopFrac) + kBtnH / 2.f + (float)which * (kBtnH + kGap);
    if (which == 2) dy += kFarGap;
    if (which == 3) { dx = win.width / 2.f; dy = win.height / 2.f; }
    const auto vp = view->getViewPortRect();
    float x = dx * view->getScaleX() + vp.origin.x, y = dy * view->getScaleY() + vp.origin.y;
    int id = 7;
    geode::log::info("testkeys: touch {} at design ({:.0f}, {:.0f} from the top)", which, dx, dy);
    view->handleTouchesBegin(1, &id, &x, &y, 0.0);
    view->handleTouchesEnd(1, &id, &x, &y, 0.0);
}

inline void tick() {
    if (!g_testTapHook) g_testTapHook = &testTap;
    auto* pl = PlayLayer::get();
    cocos2d::CCNode* scene = pl ? pl->getParent() : nullptr;
    if (!scene) return;
    auto* cur = static_cast<Buttons*>(scene->getChildByTag(kTag));
    const int want = wanted() ? wantedMode() : 0;
    if (cur && cur->m_mode == want) return;
    if (cur) cur->removeFromParent();
    if (want == 0) return;
    if (auto* b = Buttons::create(want)) {
        scene->addChild(b);
        geode::log::info("takeover buttons: shown (mode {})", want);
    }
}

}
}
