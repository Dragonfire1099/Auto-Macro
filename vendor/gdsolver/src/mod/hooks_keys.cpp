
#include "mod/playlayer_helpers.hpp"

#if GEODE_COMP_GD_VERSION >= 22090 && !defined(GDSOLVER_GEODE6)

#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/utils/Keyboard.hpp>

class $modify(KeybindDispatcher, cocos2d::CCKeyboardDispatcher) {
    GDSOLVER_HOOK_GUARD()
    bool dispatchKeyboardMSG(cocos2d::enumKeyCodes key, bool down, bool repeat, double timestamp) {
        using geode::KeyboardInputData;
        using geode::KeyboardModifier;

        if (down && !repeat && !hotkeysFocused())
            geode::log::info("hotkeys: key {} reached the dispatcher while another window has the foreground", (int)key);
        uint8_t mods = KeyboardModifier::None;
        if (this->getShiftKeyPressed()) mods |= KeyboardModifier::Shift;
        if (this->getControlKeyPressed()) mods |= KeyboardModifier::Control;
        if (this->getAltKeyPressed()) mods |= KeyboardModifier::Alt;
        if (this->getCommandKeyPressed()) mods |= KeyboardModifier::Super;
        KeyboardInputData data(key, down ? (repeat ? KeyboardInputData::Action::Repeat : KeyboardInputData::Action::Press)
                                         : KeyboardInputData::Action::Release,
                               KeyboardInputData::Native{0, 0}, timestamp, KeyboardModifier(mods));
        if (geode::KeyboardInputEvent(key).send(data) != geode::ListenerResult::Propagate) return true;
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};

#endif
