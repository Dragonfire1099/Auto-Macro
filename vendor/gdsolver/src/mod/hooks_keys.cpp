// Keyboard support for Geometry Dash 2.209.
//
// Geode 6 normally delivers keybind events through CCKeyboardDispatcher. Older builds
// do not install that hook through forward compatibility on 2.209, so keybinds such as
// F1, F2, and the replay controls would not reach listeners.
//
// This mod provides the dispatcher hook for 2.209 builds where Geode 6 is not active.
// The hook posts one KeyboardInputEvent and stops dispatch when a listener handles it.
// It is disabled for 2.2081 and Geode 6 builds to avoid delivering each key twice.
#include "mod/playlayer_helpers.hpp"

#if GEODE_COMP_GD_VERSION >= 22090 && !defined(GDSOLVER_GEODE6)

#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/utils/Keyboard.hpp>

class $modify(KeybindDispatcher, cocos2d::CCKeyboardDispatcher) {
    GDSOLVER_HOOK_GUARD()
    bool dispatchKeyboardMSG(cocos2d::enumKeyCodes key, bool down, bool repeat, double timestamp) {
        using geode::KeyboardInputData;
        using geode::KeyboardModifier;
        // A key is the window's own callback delivering it, so none should arrive while another application has
        // the foreground. If one does, this says so (once per press, not per repeat); the hotkeys refuse it either
        // way (session_hotkeys.hpp, hotkeysFocused), and the game still gets it as it always did.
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
