
#include "mod/playlayer_helpers.hpp"
#include <Geode/modify/UILayer.hpp>
#ifdef GDSOLVER_GEODE6
#include <Geode/utils/Keyboard.hpp>
#endif

class $modify(UILayer) {
    GDSOLVER_HOOK_GUARD()

    void toggleMenuVisibility(bool visible) {
        rngFixEarly();
        UILayer::toggleMenuVisibility(visible);
    }

#ifndef GDSOLVER_GEODE6

    bool handleAction(int action, bool down, double timestamp) {
        constexpr int kActionDeleteCheckpoint = 10008;
        if ((action == (int)cocos2d::enumKeyCodes::KEY_X || action == kActionDeleteCheckpoint)
            && takeover::personDriving()) {
            static bool s_down = false;
            if (down && !s_down) takeover::removeByKey(PlayLayer::get());
            s_down = down;
            return true;
        }
        return UILayer::handleAction(action, down, timestamp);
    }
#endif

    void onDeleteCheck(cocos2d::CCObject* sender) {
        if (takeover::personDriving()) {
            takeover::removeByKey(PlayLayer::get());
            return;
        }
        UILayer::onDeleteCheck(sender);
    }
};

#ifdef GDSOLVER_GEODE6

$execute {
    if (!gdsolver::exeguard::allowed()) return;
    geode::KeyboardInputEvent().listen([](geode::KeyboardInputData& data) {
        if (data.key != cocos2d::enumKeyCodes::KEY_X || !takeover::personDriving())
            return geode::ListenerResult::Propagate;
        if (data.action == geode::KeyboardInputData::Action::Press) takeover::removeByKey(PlayLayer::get());
        return geode::ListenerResult::Stop;
    }).leak();
}
#endif
