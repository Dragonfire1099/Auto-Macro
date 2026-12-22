#pragma once

#include "mod/fxcensus.hpp"

namespace p1 {

namespace deadstat {
inline long long g_total = 0;
inline long long g_dead = 0;
inline long long g_streak = 0;
inline long long g_maxStreak = 0;
inline long long g_episodes = 0;
inline void tick(bool dead) {
    ++g_total;
    if (dead) {
        ++g_dead;
        if (++g_streak > g_maxStreak) g_maxStreak = g_streak;
    } else {
        if (g_streak > 0) ++g_episodes;
        g_streak = 0;
    }
}
}

inline int g_probeRequest = 0;

#include "solver/sweep.hpp"

inline void endSession(const std::string& why);

inline void clearManualPause();

inline bool manualPaused();
inline bool manualStepPending();

namespace replaypanel {
inline void toggle();
inline bool wanted();

inline bool owns();
inline void keyPause();
inline void keyStep(int ticks);
inline void keySeek(long long ticks);
inline void keySpeed(int dir);
}

enum class Key {
    Overlay, Pause, Step1, Step10, Render, Hitboxes, Replay, Quit, Itermap,
    Faster, Slower, SeekBack, SeekForward, TakeoverEnd, ReplayPanel, Veto, PanelFollow, Count
};

inline bool g_keyDown[(size_t)Key::Count] = {};

inline const char* const kKeySettings[(size_t)Key::Count] = {
    "key-overlay", "key-pause", "key-step1", "key-step10", "key-render", "key-hitboxes",
    "key-replay", "key-quit", "key-itermap", "key-faster", "key-slower",
    "key-seek-back", "key-seek-forward", "key-takeover-end", "key-replaypanel", "key-veto", "key-panelfollow"
};

inline bool keyHeld(Key k) { return g_keyDown[(size_t)k]; }

inline std::chrono::steady_clock::time_point g_keyEdgeAt[(size_t)Key::Count] = {};
inline bool g_keyEdge[(size_t)Key::Count] = {};

inline bool g_btnTk = false, g_btnF7 = false, g_btnF9 = false;
inline void (*g_testTapHook)(int) = nullptr;
inline bool keyEdge(Key k) {
    if (g_latchOff) return false;
    bool& e = g_keyEdge[(size_t)k];
    if (!e) return false;
    e = false;
    return std::chrono::steady_clock::now() - g_keyEdgeAt[(size_t)k] < std::chrono::seconds(2);
}

inline bool hotkeysFocused() {
#ifdef GEODE_IS_WINDOWS
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
#else
    return true;
#endif
}

inline int g_keysRefused = 0;
inline int g_keysRefusedTotal = 0;

inline void syncHotkeyFocus() {
    static bool s_had = true;
    const bool now = hotkeysFocused();
    int held = 0;
    if (!now) {
        for (size_t i = 0; i < (size_t)Key::Count; ++i) {
            if (g_keyDown[i]) ++held;
            g_keyDown[i] = false;
        }
    }
    if (now != s_had) {
        if (now) log::info("hotkeys: the game window has the foreground again");
        else log::info("hotkeys: the game window lost the foreground; {} held key(s) released", held);
        s_had = now;
    }
    static std::chrono::steady_clock::time_point s_reported;
    const auto t = std::chrono::steady_clock::now();
    if (g_keysRefused > 0 && t - s_reported >= std::chrono::seconds(1)) {
        log::info("hotkeys: {} key press(es) refused, another window has the foreground (total {})",
                  g_keysRefused, g_keysRefusedTotal);
        g_keysRefused = 0;
        s_reported = t;
    }
}

inline std::string keyName(Key k) {
    auto binds = Mod::get()->getSettingValue<std::vector<Keybind>>(kKeySettings[(size_t)k]);
    return binds.empty() ? "(unbound)" : binds.front().toString();
}

inline void ensureHotkeyListeners() {
    static bool s_installed = false;
    if (s_installed) return;
    s_installed = true;
    for (size_t i = 0; i < (size_t)Key::Count; ++i) {
        listenForKeybindSettingPresses(kKeySettings[i],
            [i](Keybind const&, bool down, bool repeat, double) {

                if (down && !hotkeysFocused()) {
                    ++g_keysRefused;
                    ++g_keysRefusedTotal;
                    return;
                }
                if (i == (size_t)Key::TakeoverEnd) log::info("hotkey raw: takeover key {}{} focused={} held-before={}", down ? "down" : "up", repeat ? " (repeat)" : "", hotkeysFocused(), g_keyDown[i]);
                if (down && !g_keyDown[i]) { g_keyEdge[i] = true; g_keyEdgeAt[i] = std::chrono::steady_clock::now(); }
                g_keyDown[i] = down;
            });
    }
}

inline void pollProbeHotkeys() {
    ensureHotkeyListeners();
    syncHotkeyFocus();

    static bool s_f1Down = false;
    bool f1 = keyHeld(Key::Overlay);
    if (f1 && !s_f1Down) {
        if (solvingNow() && !g_overlayHidden) {
            log::info("hotkey: F1 ignored (solving)");
        } else {
            g_overlayHidden = !g_overlayHidden;
            log::info("hotkey: F1 -> overlay {}", g_overlayHidden ? "hidden" : "shown");
        }
    }
    s_f1Down = f1;

    static bool s_f2Down = false;
    bool f2 = keyHeld(Key::Pause);
    if (f2 && !s_f2Down) {
        if (replaypanel::owns()) replaypanel::keyPause();
        else g_probeRequest = 2;
    }
    s_f2Down = f2;

    auto stepKey = [](Key k, int req, bool& down,
                      std::chrono::steady_clock::time_point& since,
                      std::chrono::steady_clock::time_point& last) {

        auto deliver = [req] {
            if (replaypanel::owns()) replaypanel::keyStep(req == 3 ? 1 : 10);
            else g_probeRequest = req;
        };
        constexpr auto kRepeatAfter = std::chrono::milliseconds(500);
        constexpr auto kRepeatEvery = std::chrono::milliseconds(100);
        const bool now = keyHeld(k);
        const auto t = std::chrono::steady_clock::now();
        if (now && !down) {
            deliver();
            since = t;
            last = t;
        } else if (now && t - since >= kRepeatAfter && t - last >= kRepeatEvery) {
            deliver();
            last = t;
        }
        down = now;
    };
    static bool s_f3Down = false, s_f4Down = false;
    static std::chrono::steady_clock::time_point s_f3Since, s_f3Last, s_f4Since, s_f4Last;
    stepKey(Key::Step1, 3, s_f3Down, s_f3Since, s_f3Last);
    stepKey(Key::Step10, 4, s_f4Down, s_f4Since, s_f4Last);

    static bool s_f6Down = false;
    bool f6 = keyHeld(Key::Hitboxes);
    if (f6 && !s_f6Down) g_probeRequest = 6;
    s_f6Down = f6;

    static bool s_f10Down = false;

    static bool s_f10Synth = false, s_f10Armed = false;
    static size_t s_f10Next = 0;
    static std::chrono::steady_clock::time_point s_f10T0;
    {
        const bool showing = g_started && (!solveSession() || g_dpShowSolution);
        const auto now = std::chrono::steady_clock::now();
        if (!showing) s_f10Armed = false;
        else if (!s_f10Armed) { s_f10Armed = true; s_f10Next = 0; s_f10T0 = now; }
        const bool was = s_f10Synth;
        s_f10Synth = false;
        if (s_f10Armed && !was && s_f10Next < itermap::g_f10Auto.size()
            && std::chrono::duration<double>(now - s_f10T0).count() >= itermap::g_f10Auto[s_f10Next]) {
            s_f10Synth = true;
            ++s_f10Next;
        }
    }
    bool f10 = keyHeld(Key::Itermap) || s_f10Synth;
    if (f10 && !s_f10Down) {
        int lv = g_cfg.levelId;
        if (lv <= 0)
            if (auto* pl = PlayLayer::get())
                if (pl->m_level) lv = pl->m_level->m_levelID.value();
        itermap::toggle(lv);
        log::info("hotkey: F10 -> iteration map {}", itermap::mapWanted() ? "on" : "off");
    }
    s_f10Down = f10;

    static bool s_panelDown = false;
    const bool panelKey = keyHeld(Key::ReplayPanel);
    if (panelKey && !s_panelDown) {
        replaypanel::toggle();
        log::info("hotkey: replay panel key");
    }
    s_panelDown = panelKey;
}

inline bool renderingOn() {
    if (g_renderOff) return false;
    return !(g_started && !g_sessionOver && g_cfg.skipRender && !g_realtimeOverride);
}

inline int g_secRenderWas = -1;
inline bool g_secScreenWasOn = false;
inline int g_secRealtimeWas = -1;
inline void secRenderHold() {
    if (g_secRenderWas >= 0) return;
    g_secScreenWasOn = renderingOn();
    g_secRenderWas = g_renderOff ? 1 : 0;
    g_renderOff = true;
    g_secRealtimeWas = -1;
    if (g_cfg.fastdt > 0) {
        g_secRealtimeWas = g_realtimeOverride ? 1 : 0;
        g_realtimeOverride = false;

        g_visResetPending = false;
    }
    log::info("secsolve: screen and visibility off until the section solve ends (screen was {}, "
              "speed was {})", g_secScreenWasOn ? "on" : "off",
              g_secRealtimeWas == 1 ? "real time, now the fast loop" : "the fast loop's");
}
inline void secRenderRelease() {
    if (g_secRenderWas < 0) return;
    g_renderOff = g_secRenderWas != 0;
    g_secRenderWas = -1;
    if (g_secScreenWasOn) g_visResetPending = true;
    else if (g_secRealtimeWas == 1) g_realtimeOverride = true;
    g_secRealtimeWas = -1;
    log::info("secsolve: hold lifted after the reset (screen {})",
              g_secScreenWasOn ? "back after one more reset" : "stays as it was");
}

inline void renderTogglePress() {
        const bool hasFast = g_cfg.fastdt > 0;
        if (g_secRenderWas >= 0) {

            log::info("hotkey: F5 ignored - a section solve is running, the screen comes back "
                      "when it ends");
            return;
        }
        if (renderingOn()) {

            g_renderOff = true;
            if (hasFast) g_realtimeOverride = false;
        } else {
            g_renderOff = false;
            if (hasFast && !g_realtimeOverride && !g_visResetPending) {

                g_visResetPending = true;
                g_visRefresh = true;
                if (g_watchPurge) purgeDanglingActions();
            }
        }
        log::info("hotkey: F5 -> render {}", renderingOn() ? "ON" : "OFF");

        writeResult(fxCensus("render-toggle"));
}

inline int g_tapSkipPolls = 0;
inline void injectTap(Key k) {
    const size_t i = (size_t)k;
    g_keyEdge[i] = true; g_keyEdgeAt[i] = std::chrono::steady_clock::now();
    g_keyDown[i] = true;
    g_keyDown[i] = false;
    log::info("testkeys: a tap of the takeover key injected (down and up, no poll between)");
}
inline void pollHotkeys() {
    if (g_tapSkipPolls > 0) { --g_tapSkipPolls; return; }
    ensureHotkeyListeners();
    syncHotkeyFocus();

    static bool s_f5Down = false, s_f9Down = false;
    bool f5 = keyHeld(Key::Render);
    if (f5 && !s_f5Down && solveSession()) renderTogglePress();
    s_f5Down = f5;

    static bool s_tkDown = false;
    static bool s_tapAfter = false;

    bool synthTk = false, synthF9 = false, synthF7 = false;
    if (!g_testKeys.empty()) {
        static std::chrono::steady_clock::time_point s_t0 = std::chrono::steady_clock::now();
        static size_t s_next = 0;
        static bool s_pulsed = false;
        const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - s_t0).count();
        if (s_pulsed) s_pulsed = false;
        else if (s_next < g_testKeys.size() && el >= g_testKeys[s_next].first) {
            const int k = g_testKeys[s_next++].second;
            synthTk = k == 8; synthF9 = k == 9; synthF7 = k == 7;
            if (k == 110) injectTap(Key::TakeoverEnd);
            else if (k == 111) { s_tapAfter = true; g_tapSkipPolls = 5; }
            else if (k == 112) {
                if (auto* fe = FMODAudioEngine::sharedEngine()) if (auto* grp = fe->m_backgroundMusicChannel) { int n = 0; grp->getNumChannels(&n); for (int i = 0; i < n; ++i) { FMOD::Channel* ch = nullptr; if (grp->getChannel(i, &ch) == FMOD_OK && ch) ch->setPaused(true); } log::info("testkeys: {} channel(s) of the music group paused (as GD does at a death)", n); }
            }
            else if (k >= 300 && k <= 303) { if (g_testTapHook) g_testTapHook(k - 300); }
            else if (k == 113) { if (auto* pl = PlayLayer::get()) { log::info("testkeys: Escape (pauseGame(false))"); pl->pauseGame(false); } }
            if (k == 100) g_testBtn = 1; else if (k == 101) g_testBtn = 2; else if (k == 200) g_testShot = true; else if (k == 201) g_testClear = true;
            else if (k == 102 || k == 103) { watchSpeedStep(k == 102 ? +1 : -1); log::info("hotkey: (test) {} -> {:g}x", k == 102 ? "faster" : "slower", g_watchSpeed); }
            s_pulsed = true;
            log::info("testkeys: key F{} at {:.1f} s", k, el);
        }
    }

    if (g_t285) {
        static std::chrono::steady_clock::time_point s_prev{};
        static double s_maxGap = 0.0;
        const auto nowT = std::chrono::steady_clock::now();
        if (s_prev.time_since_epoch().count() != 0) {
            const double g = std::chrono::duration<double, std::milli>(nowT - s_prev).count();
            if (g > s_maxGap && g > 100.0) { s_maxGap = g; log::info("hotkey poll: {:.0f} ms since the last poll (longest so far)", g); }
        }
        s_prev = nowT;
    }
    const bool edgeTk = keyEdge(Key::TakeoverEnd);
    const bool btnTk = g_btnTk;
    g_btnTk = false;
    const bool tk = keyHeld(Key::TakeoverEnd) || synthTk || edgeTk || btnTk;
    if (edgeTk && !keyHeld(Key::TakeoverEnd) && !s_tkDown) log::info("hotkey: takeover key tap caught by the press latch (it was already up at this poll)");

    if (tk && !s_tkDown)
        log::info("hotkey: takeover key pressed: armed={} uiSession={} solveSession={} showingSolve={} setting takeover-in-solve={} request pending={} fromSolve={} live={} sessionOver={} done={} keyOnly={} started={} takeNow={}",
                  takeover::armed(), g_uiSession, solveSession(), showingSolve(), Mod::get()->getSettingValue<bool>("takeover-in-solve"), g_takeSolveReq,
                  takeover::g_fromSolve, takeover::g_live, g_sessionOver, takeover::g_done, takeover::keyOnly(), g_started, takeover::g_takeNow);

    if (tk && !s_tkDown && takeover::armed()) { t285Start("the takeover key in a replay armed for it (F8)"); takeover::keyPressed(); }

    else if (tk && !s_tkDown && g_uiSession && showingSolve() && !g_takeSolveReq) {
        if (Mod::get()->getSettingValue<bool>("takeover-in-solve")) {
            g_takeSolveReq = true;
            t285Start("the takeover key in a Solve (F8)");
            writeResult("takeover: the key in a solve - the solve is left for a replay of the verified plan at the next frame boundary the level can be replaced at");
            log::info("hotkey: takeover key in a solve");
            g_pendingToast = "takeover: entering at the next flight boundary";
        } else {
            log::info("hotkey: takeover key in a solve ignored - the setting takeover-in-solve is off");
            g_pendingToast = "takeover is off - turn on \"Take over a running solve\" in the mod's settings";
        }
    }
    s_tkDown = tk;
    {
        static std::chrono::steady_clock::time_point s_since{}, s_said{};
        const auto nowT = std::chrono::steady_clock::now();
        if (!takeover::g_takeNow) s_since = {};
        else {
            if (s_since.time_since_epoch().count() == 0) { s_since = nowT; s_said = nowT; }
            else if (nowT - s_said >= std::chrono::seconds(1)) {
                s_said = nowT;
                log::info("takeover: the key press has been pending {} ms: approaching={} armed={} done={} live={} started={} sessionOver={} secsearching={} afterUpdateCalls={}", (long long)std::chrono::duration_cast<std::chrono::milliseconds>(nowT - s_since).count(),
                          takeover::approaching(), takeover::armed(), takeover::g_done, takeover::g_live, g_started, g_sessionOver, g_secSearching, g_tkAfterCalls);
            }
        }
    }
    if (s_tapAfter) { s_tapAfter = false; injectTap(Key::TakeoverEnd); }

    bool f9 = keyHeld(Key::Quit) || synthF9 || g_btnF9;
    g_btnF9 = false;
    if (f9 && !s_f9Down && takeover::g_fromSolve && g_takeToSolverHook) {

        log::info("hotkey: F9 -> the takeover is abandoned, back to the solver");
        g_takeToSolverHook(false);
    } else if (f9 && !s_f9Down) {
        log::info("hotkey: F9 -> quit to the level screen");
        if (!g_sessionOver) {
            endSession("user_quit_hotkey");
        } else {
            Loader::get()->queueInMainThread([] {
                if (auto* pl = PlayLayer::get()) pl->onQuit();
            });
        }
    }
    s_f9Down = f9;

    static bool s_f7Down = false;
    bool f7 = keyHeld(Key::Replay) || synthF7 || g_btnF7;
    g_btnF7 = false;

    if (f7 && !s_f7Down && takeover::resetByReplayKey())
        log::info("hotkey: F7 -> takeover left, replay from the start");
    if (f7 && !s_f7Down && !takeover::ownsLevel()) {
        if (auto* pl = PlayLayer::get()) {
            if (g_sessionOver && !g_serveMode) {
                g_sessionOver = false;
                g_finishedAttempts = 0;
                writeResult("session_resume: F7 restarted the replay after the session ended");
            }
            ++g_cfg.maxAttempts;
            g_pauseAtXFired = false;
            g_paused = false;
            clearManualPause();

            itermap::dismissEndScreen();
            if (takeover::armed()) takeover::dropGdCheckpoints(pl);
            log::info("hotkey: F7 -> replay from the start");
            pl->resetLevel();
        }
    }
    s_f7Down = f7;

    static bool s_upDown = false, s_downDown = false;
    const bool kUp   = keyHeld(Key::Faster);
    const bool kDown = keyHeld(Key::Slower);
    int step = 0;
    if (kUp && !s_upDown) step = +1;
    if (kDown && !s_downDown) step = -1;
    s_upDown = kUp; s_downDown = kDown;

    if (step != 0) {
        if (replaypanel::owns()) {
            replaypanel::keySpeed(step);
        } else {
            watchSpeedStep(step);
            log::info("hotkey: {} -> {:g}x", step > 0 ? "faster" : "slower", g_watchSpeed);
        }
    }

    auto transportKey = [](Key k, int dir, bool& down, int& repeats,
                           std::chrono::steady_clock::time_point& since,
                           std::chrono::steady_clock::time_point& last) {
        const bool stopped = g_paused || manualPaused();

        const auto repeatAfter = std::chrono::milliseconds(stopped ? 500 : 400);
        const auto repeatEvery = std::chrono::milliseconds(stopped ? 100 : 140);
        const bool now = keyHeld(k);
        const auto t = std::chrono::steady_clock::now();
        const bool press = now && !down;
        const bool repeat = now && !press && t - since >= repeatAfter
                            && t - last >= repeatEvery;
        down = now;
        if (!press && !repeat) return;

        if (replaypanel::owns()) {
            if (press) { repeats = 0; since = t; }
            last = t;
            replaypanel::keySeek(dir * itermap::seekStep(press ? 0 : ++repeats));
            return;
        }
        if (showingSolve() || takeover::ownsLevel()) return;
        if (press) { repeats = 0; since = t; }
        last = t;
        if (stopped) {

            if (itermap::seeking() || manualStepPending()) return;
            if (dir > 0) g_probeRequest = 4;
            else         itermap::stepBack(10);
            return;
        }

        if (dir < 0 && itermap::g_seekRestart) return;
        itermap::seekBy(dir * itermap::seekStep(press ? 0 : ++repeats));
    };
    static bool s_rightDown = false, s_leftDown = false;
    static int s_rightRep = 0, s_leftRep = 0;
    static std::chrono::steady_clock::time_point s_rSince, s_rLast, s_lSince, s_lLast;
    transportKey(Key::SeekForward, +1, s_rightDown, s_rightRep, s_rSince, s_rLast);
    transportKey(Key::SeekBack,  -1, s_leftDown,  s_leftRep,  s_lSince, s_lLast);
}

inline void handleProbeRequest(GJBaseGameLayer* layer);

}
