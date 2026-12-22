#pragma once

#include "mod/tickrate.hpp"
#include "mod/repair.hpp"

using namespace p1;

inline bool fastModeActive() {
    return g_cfg.fastdt > 0 && !g_realtimeOverride;
}

inline int stopFollowerActions(GJBaseGameLayer* l) {
    if (!l || !l->m_objects) return 0;
    int n = 0;
    auto stop = [&n](CCSpritePlus* o) {
        if (!o || !o->m_hasFollower || !o->m_followers) return;
        for (auto* f : geode::cocos::CCArrayExt<cocos2d::CCObject*>(o->m_followers)) {
            if (auto* node = typeinfo_cast<cocos2d::CCNode*>(f)) {
                node->stopAllActions();
                ++n;
            }
        }
    };
    for (auto* obj : geode::cocos::CCArrayExt<cocos2d::CCObject*>(l->m_objects)) stop(typeinfo_cast<GameObject*>(obj));
    stop(l->m_player1);
    stop(l->m_player2);
    return n;
}

namespace p1 {
inline void clearManualPause() {
    probe::g_pause = false;
    probe::g_step = 0;
}

inline bool manualPaused() { return probe::g_pause; }

inline bool manualStepPending() { return probe::g_step > 0; }
}

namespace audio {

constexpr float kPitchMax = 4.f;

inline bool  g_silenced = false;
inline bool  g_musicPaused = false;
inline bool  g_pausedForSpeed = false;
inline float g_pitch = 1.f;

inline bool  g_reasserted = false;

inline bool  g_followTick = false;

inline bool effectsMuted() { return itermap::seeking(); }

inline bool silent() {
    if (g_cfg.music == "mute") return true;

    if (g_secSearching) return true;
    if (g_dpShowSolution) return false;
    if (g_cfg.dpSolve) return !renderingOn() || fastModeActive();
    return solvingNow();
}

inline unsigned songOffsetMs() {
    auto* pl = PlayLayer::get();
    if (!pl || !pl->m_levelSettings) return 0;
    const double s = (double)pl->m_levelSettings->m_songOffset;
    return s > 0.0 ? (unsigned)std::llround(s * 1000.0) : 0u;
}
inline unsigned songPosMs() { return (unsigned)((double)g_tick * (1000.0 / tickrate::kTicksPerSecond)) + songOffsetMs(); }

inline FMOD::ChannelGroup* musicGroup() {
    auto* fe = FMODAudioEngine::sharedEngine();
    return fe ? fe->m_backgroundMusicChannel : nullptr;
}

inline bool pausedIs(FMOD::ChannelGroup* grp, bool want) {
    bool cur = !want;
    grp->getPaused(&cur);
    return cur == want;
}
inline bool pitchIs(FMOD::ChannelGroup* grp, float want) {
    float cur = want + 1.f;
    grp->getPitch(&cur);
    return cur == want;
}

inline float g_savedVolume = -1.f;

inline float g_savedMusicVol = -1.f;
inline float g_savedSfxVol = -1.f;

inline void hushVolumes() {
    auto* fe = FMODAudioEngine::sharedEngine();
    if (!fe) return;
    if (g_savedMusicVol < 0.f) g_savedMusicVol = fe->getBackgroundMusicVolume();
    if (g_savedSfxVol < 0.f) g_savedSfxVol = fe->getEffectsVolume();
    fe->setBackgroundMusicVolume(0.f);
    fe->setEffectsVolume(0.f);
}

inline void restoreVolumes() {
    if (g_savedMusicVol < 0.f && g_savedSfxVol < 0.f) return;
    if (auto* fe = FMODAudioEngine::sharedEngine()) {
        if (g_savedMusicVol >= 0.f) fe->setBackgroundMusicVolume(g_savedMusicVol);
        if (g_savedSfxVol >= 0.f) fe->setEffectsVolume(g_savedSfxVol);
    }
    g_savedMusicVol = -1.f;
    g_savedSfxVol = -1.f;
}

inline bool g_musicHeld = false;
inline std::string g_heldPath;
inline bool g_practiceSong = false;
inline bool g_heldLoop = false;
inline float g_heldFade = 0.f;
inline int g_heldChannel = 0;

inline int g_seekMusicCalls = 0;
inline void noteSeekMusic(const char* what, const std::string& path) {
    if (++g_seekMusicCalls <= 4) log::info("audio: {} during a seek: {}", what, path.c_str());
}

inline void holdMusic(const std::string& path, bool loop, float fade, int channel) {
    g_musicHeld = true;
    g_heldPath = path;
    g_heldLoop = loop;
    g_heldFade = fade;
    g_heldChannel = channel;
}

inline void muteForSeek() {
    auto* grp = musicGroup();
    if (!grp) return;
    if (g_savedVolume < 0.f) {
        float v = 1.f;
        grp->getVolume(&v);
        g_savedVolume = v;
    }
    grp->setVolume(0.f);
}

inline void unmuteAfterSeek() {
    if (g_savedVolume < 0.f) return;
    if (auto* grp = musicGroup()) grp->setVolume(g_savedVolume);
    g_savedVolume = -1.f;
}

inline void hushNow() {
    auto* grp = musicGroup();
    if (!grp) return;
    if (g_savedVolume < 0.f) {
        float v = 1.f;
        grp->getVolume(&v);
        g_savedVolume = v;
    }
    grp->setVolume(0.f);
    grp->setPaused(true);
    g_musicPaused = true;
    g_pausedForSpeed = true;
}

inline bool g_seekChannels = false;
inline void unpauseChannels(FMOD::ChannelGroup* grp) {
    int n = 0;
    if (!grp || grp->getNumChannels(&n) != FMOD_OK) return;
    for (int i = 0; i < n; ++i) {
        FMOD::Channel* ch = nullptr;
        if (grp->getChannel(i, &ch) == FMOD_OK && ch) ch->setPaused(false);
    }
}
inline int playingChannels(FMOD::ChannelGroup* grp) {
    int n = 0, playing = 0;
    if (!grp || grp->getNumChannels(&n) != FMOD_OK) return 0;
    for (int i = 0; i < n; ++i) {
        FMOD::Channel* ch = nullptr;
        bool p = false;
        if (grp->getChannel(i, &ch) == FMOD_OK && ch && ch->isPlaying(&p) == FMOD_OK && p) ++playing;
    }
    return playing;
}

inline void neutral() {
    unmuteAfterSeek();
    restoreVolumes();

    g_musicHeld = false;
    if (auto* grp = musicGroup()) {
        if (g_pitch != 1.f) grp->setPitch(1.f);
        if (g_musicPaused) grp->setPaused(false);
    }
    g_pitch = 1.f;
    g_musicPaused = false;
    g_pausedForSpeed = false;
    g_silenced = false;
}

inline void sync() {
    auto* fe = FMODAudioEngine::sharedEngine();
    if (!fe) return;

    static bool s_seekWas = false;
    const bool seekNow = itermap::seeking();
    if (seekNow && !s_seekWas) g_seekMusicCalls = 0;
    const bool seekEnded = !seekNow && s_seekWas;
    s_seekWas = seekNow;
    if (!g_started || g_sessionOver) { neutral(); return; }
    if (silent()) {
        if (!g_silenced) {
            g_silenced = true;
            g_musicPaused = false;
            g_pitch = 1.f;
            fe->stopAllMusic(false);
            fe->stopAllEffects();
            log::info("audio: silent ({})", solvingNow() ? "solving"
                                          : (g_cfg.dpSolve ? "solve session" : "music=mute"));
        }

        hushVolumes();
        ++g_silenceReasserts;
        return;
    }
    restoreVolumes();
    g_silenced = false;

    if (itermap::seeking()) muteForSeek();
    auto* grp = fe->m_backgroundMusicChannel;
    if (!grp) return;
    if (g_t285) {
        static std::chrono::steady_clock::time_point s_prev{};
        const auto nowT = std::chrono::steady_clock::now();
        if (nowT - s_prev >= std::chrono::seconds(1)) {
            s_prev = nowT;
            float vol = -1.f;
            grp->getVolume(&vol);
            log::info("T290 fmod: playing channels={} paused={} volume={:.2f} songMs={} tick={} dead={} practiceSong={}", playingChannels(grp), pausedIs(grp, true), vol,
                      (int)fe->getMusicTimeMS(0), (long long)g_tick,
                      PlayLayer::get() ? (int)(PlayLayer::get()->m_player1 && PlayLayer::get()->m_player1->m_isDead) : -1, g_practiceSong);
        }
    }

    const bool gameStopped = g_paused || probe::g_pause;

    if (itermap::seeking()) {
        muteForSeek();
        grp->setPaused(true);
        g_seekChannels = true;
        if (!g_musicPaused) {
            g_musicPaused = true;
            g_pausedForSpeed = !gameStopped;
            log::info("audio: music held for the seek");
        }
        return;
    }
    const bool tooFast = g_watchSpeed > kPitchMax;
    const bool wantPaused = gameStopped || tooFast;
    if (wantPaused != g_musicPaused) {
        g_musicPaused = wantPaused;
        g_reasserted = false;
        if (wantPaused) {
            grp->setPaused(true);

            g_pausedForSpeed = !gameStopped;
            log::info("audio: music paused ({})",
                      gameStopped ? "the game is stopped"
                                  : (itermap::seeking() ? "seeking"
                                                        : "above the pitch ceiling"));
        } else if (g_pausedForSpeed) {

            g_pausedForSpeed = false;
            fe->setMusicTimeMS(songPosMs(), false, 0);
            grp->setPaused(false);
            if (g_seekChannels) unpauseChannels(grp);
            g_seekChannels = false;
            log::info("audio: music resumed, seeked to {}ms (tick {}, song offset {}ms)",
                      songPosMs(), (long long)g_tick, songOffsetMs());
        } else {
            grp->setPaused(false);

            if (g_seekChannels) unpauseChannels(grp);
            g_seekChannels = false;
            log::info("audio: music resumed");
        }
    } else if (wantPaused && !pausedIs(grp, true)) {

        grp->setPaused(true);
        if (!g_reasserted) {
            g_reasserted = true;
            log::info("audio: the song came back unpaused (GD restarted it) - pause re-asserted");
        }
    }

    if (g_followTick && !wantPaused && !g_musicHeld && !itermap::seeking() && !g_paused) {
        auto* pl = PlayLayer::get();
        if (pl && pl->m_player1 && !pl->m_player1->m_isDead && !pl->m_playerDied) {
            int n = 0, freed = 0;
            float aud = -1.f;
            if (grp->getNumChannels(&n) == FMOD_OK) {
                for (int i = 0; i < n; ++i) {
                    FMOD::Channel* ch = nullptr;
                    bool p = false;
                    if (grp->getChannel(i, &ch) == FMOD_OK && ch && ch->getPaused(&p) == FMOD_OK && p) {
                        ch->getAudibility(&aud);
                        ch->setPaused(false);
                        ++freed;
                    }
                }
            }
            static int s_said = 0;
            if (freed && ++s_said <= 40) log::info("audio: {} paused channel(s) of the music group let go in a person's run (audibility was {:.2f}, practice {}, tick {})", freed, (double)aud, (int)pl->m_isPracticeMode, (long long)g_tick);
        }
    }

    {
        static unsigned long long s_extSince = 0;
        static bool s_extLogged = false;
        const bool ext = !wantPaused && !g_musicHeld && !itermap::seeking() && !g_paused && pausedIs(grp, true);
        if (!ext) { s_extSince = 0; s_extLogged = false; }
        else {
            const auto nowMs = (unsigned long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
            if (!s_extSince) s_extSince = nowMs;
            bool pauseMenu = false;
            if (auto* sc = cocos2d::CCDirector::sharedDirector()->getRunningScene()) {
                for (auto* node : sc->getChildrenExt()) if (geode::cast::typeinfo_cast<PauseLayer*>(node)) pauseMenu = true;
            }
            bool focused = true;
#ifdef GEODE_IS_WINDOWS
            { DWORD pid = 0; HWND fg = GetForegroundWindow(); if (fg) GetWindowThreadProcessId(fg, &pid); focused = fg && pid == GetCurrentProcessId(); }
#endif
            auto* pl = PlayLayer::get();
            if (!s_extLogged) {
                s_extLogged = true;
                log::info("audio: the song is paused on the group and the mod did not ask for it (pause menu {}, window focused {}, practice {}, dead {}, takeover live {}, practice song {}, song at {} ms)", pauseMenu, focused,
                          pl ? (int)pl->m_isPracticeMode : -1, pl && pl->m_player1 ? (int)pl->m_player1->m_isDead : -1, (int)takeover::g_live, g_practiceSong, (int)fe->getMusicTimeMS(0));
            }
            if (nowMs - s_extSince > 700 && !pauseMenu && focused) {
                grp->setPaused(false);
                s_extSince = 0;
                s_extLogged = false;
                log::info("audio: the song put back playing (nobody the mod knows paused it)");
            }
        }
    }

    if (!wantPaused && !pitchIs(grp, g_watchSpeed)) {
        if (g_watchSpeed != g_pitch) {
            g_reasserted = false;
            log::info("audio: pitch {:g}x (follows the spectating speed)", (double)g_watchSpeed);
        } else if (!g_reasserted) {
            g_reasserted = true;
            log::info("audio: the song came back at pitch 1 (GD restarted it) - {:g}x re-applied",
                      (double)g_watchSpeed);
        }
        g_pitch = g_watchSpeed;
        grp->setPitch(g_watchSpeed);
    }

    const bool inPractice = PlayLayer::get() && PlayLayer::get()->m_isPracticeMode;
    if (g_followTick && !g_practiceSong && !inPractice && !wantPaused && !itermap::seeking() && !g_musicHeld) {
        const int want = (int)songPosMs();
        const int at = (int)fe->getMusicTimeMS(0);
        const bool none = playingChannels(grp) == 0;
        if (none || std::abs(at - want) > 400) {
            if (none) {
                if (auto* pl = PlayLayer::get()) pl->startMusic();
            }
            fe->setMusicTimeMS((unsigned)want, false, 0);
            static int s_said = 0;
            if (++s_said <= 20)
                log::info("audio: the song was at {}ms with the level at {}ms{} - put back (a person's run)", at, want, none ? " (it had ended; started again)" : "");
        }
    }

    bool startedHeld = false;
    if (!itermap::seeking() && g_musicHeld) {
        g_musicHeld = false;
        startedHeld = true;
        fe->playMusic(g_heldPath, g_heldLoop, g_heldFade, g_heldChannel);
        fe->setMusicTimeMS(songPosMs(), false, 0);
        g_musicPaused = false;
        g_pausedForSpeed = false;
        log::info("audio: the held song started at {}ms (tick {}, song offset {}ms)",
                  songPosMs(), (long long)g_tick, songOffsetMs());
    }

    if (seekEnded && !wantPaused && !startedHeld && playingChannels(fe->m_backgroundMusicChannel) == 0) {
        if (auto* pl = PlayLayer::get()) {
            pl->startMusic();
            fe->setMusicTimeMS(songPosMs(), false, 0);
            log::info("audio: no song after the seek - started it at {}ms (tick {}, song offset {}ms)", songPosMs(),
                      (long long)g_tick, songOffsetMs());
        }
    }

    if (!itermap::seeking()) unmuteAfterSeek();

    if (seekEnded) {
        auto* g = fe->m_backgroundMusicChannel;
        bool playing = false, paused = false;
        float vol = -1.f;
        int nch = -1;
        if (g) {
            g->isPlaying(&playing);
            g->getPaused(&paused);
            g->getVolume(&vol);
            g->getNumChannels(&nch);
        }
        float aud = -1.f;
        if (g) g->getAudibility(&aud);
        log::info("audio: after the seek: music group playing={} paused={} volume={:.2f} audibility={:.2f} "
                  "channels={} engine music volume={:.2f} ({} music call(s) during the seek)", playing,
                  paused, vol, aud, nch, fe->getBackgroundMusicVolume(), g_seekMusicCalls);

        for (int i = 0; g && i < nch && i < 4; ++i) {
            FMOD::Channel* ch = nullptr;
            if (g->getChannel(i, &ch) != FMOD_OK || !ch) continue;
            bool cp = false, cpz = false;
            float cv = -1.f, ca = -1.f;
            unsigned pos = 0;
            ch->isPlaying(&cp);
            ch->getPaused(&cpz);
            ch->getVolume(&cv);
            ch->getAudibility(&ca);
            ch->getPosition(&pos, FMOD_TIMEUNIT_MS);
            log::info("audio:   channel {}: playing={} paused={} volume={:.2f} audibility={:.2f} at {}ms", i,
                      cp, cpz, cv, ca, pos);
        }
    }
}

}
