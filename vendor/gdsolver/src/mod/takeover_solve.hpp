#pragma once

#include "mod/level_slice.hpp"
#include "mod/switch_overlay.hpp"

namespace p1 {

inline void levelDeathDataWatch() {
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
    static GJGameLevel* s_lvl = nullptr;
    static std::string s_a, s_b, s_c;
    auto* pl = PlayLayer::get();
    if (!pl || !pl->m_level) { s_lvl = nullptr; return; }
    if (reinterpret_cast<const char*>(&pl->m_level) - reinterpret_cast<const char*>(pl) != 0x878) return;
    auto* p = reinterpret_cast<unsigned char*>(pl->m_level);
    auto& a = *reinterpret_cast<std::string*>(p + 0x6b8);
    auto& b = *reinterpret_cast<std::string*>(p + 0x6f8);
    auto& c = *reinterpret_cast<std::string*>(p + 0x798);
    if (pl->m_level != s_lvl) { s_lvl = pl->m_level; s_a = a; s_b = b; s_c = c; return; }
    if (a == s_a && b == s_b && c == s_c) return;
    const bool held = recordsHeld();
    char buf[460];
    std::snprintf(buf, sizeof buf, "level death data changed: k140 '%.40s'->'%.40s' k134 '%.40s'->'%.40s' k136 '%.40s'->'%.40s' | tick %lld started %d botAttempt %d takeoverLive %d fromSolve %d practice %d testMode %d dead %d | %s",
                  s_c.c_str(), c.c_str(), s_a.c_str(), a.c_str(), s_b.c_str(), b.c_str(), (long long)g_tick, (int)g_started, (int)g_botAttempt, (int)takeover::g_live, (int)takeover::g_fromSolve,
                  (int)pl->m_isPracticeMode, (int)pl->m_isTestMode, (int)(pl->m_player1 && pl->m_player1->m_isDead), held ? "held: put back" : "not held: left as the game wrote it");
    log::info("{}", buf);
    writeResult(buf);
    if (held) { a = s_a; b = s_b; c = s_c; }
    else { s_a = a; s_b = b; s_c = c; }
#elif GEODE_COMP_GD_VERSION >= 22090

    static GJGameLevel* s_lvl = nullptr;
    static std::string s_a, s_b, s_c;
    auto* pl = PlayLayer::get();
    if (!pl || !pl->m_level) { s_lvl = nullptr; return; }
    GJGameLevel* lv = pl->m_level;
    if (lv != s_lvl) { s_lvl = lv; s_a = lv->m_deathsPerPercent; s_b = lv->m_currentSessionAttempts; s_c = lv->m_deathMarkers; return; }
    if (lv->m_deathsPerPercent == s_a && lv->m_currentSessionAttempts == s_b && lv->m_deathMarkers == s_c) return;
    const bool held = recordsHeld();
    log::info("level death data changed: k134 '{:.40}'->'{:.40}' k136 '{:.40}'->'{:.40}' k140 '{:.40}'->'{:.40}' | tick {} takeoverLive {} practice {} | {}", s_a, lv->m_deathsPerPercent, s_b, lv->m_currentSessionAttempts, s_c, lv->m_deathMarkers,
              (long long)g_tick, (int)takeover::g_live, (int)pl->m_isPracticeMode, held ? "held: put back" : "not held: left as the game wrote it");
    if (held) { lv->m_deathsPerPercent = s_a; lv->m_currentSessionAttempts = s_b; lv->m_deathMarkers = s_c; }
    else { s_a = lv->m_deathsPerPercent; s_b = lv->m_currentSessionAttempts; s_c = lv->m_deathMarkers; }
#endif
}

inline void takeoverTestHooks() {
    levelDeathDataWatch();
    auto* pl = PlayLayer::get();
    if (!pl) return;
    if (g_t285) {
        static const void* s_pl = nullptr;
        if ((const void*)pl != s_pl) { s_pl = pl; t285Mark(("the first frame of a new layer (" + std::to_string(pl->m_objects ? (int)pl->m_objects->count() : -1) + " objects)").c_str()); }
    }
    if (g_testBtn && takeover::g_live && !takeover::g_waiting && !(pl->m_playerDied || (pl->m_player1 && pl->m_player1->m_isDead))) {
        const int b = g_testBtn;
        g_testBtn = 0;
        static_cast<GJBaseGameLayer*>(pl)->handleButton(b == 1, 1, true);
        log::info("testkeys: the jump button {} at tick {}", b == 1 ? "pressed" : "released", (long long)g_tick);
    }
    if (g_testClear && takeover::g_live && takeover::g_fromSolve) {
        g_testClear = false;
        log::info("testkeys: the level is completed at tick {} (a stand-in for a person's clear)", (long long)g_tick);
        pl->m_levelEndAnimationStarted = true;
        pl->levelComplete();
        return;
    }
    if (g_testShot) {
        g_testShot = false;
        auto* dir = cocos2d::CCDirector::sharedDirector();
        const auto sz = dir->getWinSize();
        if (auto* rt = cocos2d::CCRenderTexture::create((int)sz.width, (int)sz.height)) {
            rt->begin();
            dir->getRunningScene()->visit();
            rt->end();
            static int s_n = 0;
            const std::string path = std::string(DATA_DIR) + "/shot_" + std::to_string(++s_n) + ".png";
            bool ok = false;
            if (auto* img = rt->newCCImage(true)) { ok = img->saveToFile(path.c_str(), false); img->release(); }
            log::info("testkeys: screenshot {} -> {}", ok ? "saved" : "FAILED", path);
        }
    }
    audio::g_followTick = takeover::personDriving();
    if (takeover::personDriving()) {
        static int s_n = 0;
        if (++s_n % 120 == 0)
            if (auto* fe = FMODAudioEngine::sharedEngine()) {
                auto* grp = fe->m_backgroundMusicChannel;
                bool paused = false, playing = false;
                float vol = -1.f;
                if (grp) { grp->getPaused(&paused); grp->getVolume(&vol); }
                const int n = grp ? audio::playingChannels(grp) : -1;
                int chPaused = 0, chN = 0; float chAud = -1.f, chVol = -1.f; bool chMute = false;
                if (grp && grp->getNumChannels(&chN) == FMOD_OK) for (int i = 0; i < chN; ++i) { FMOD::Channel* ch = nullptr; bool p = false; if (grp->getChannel(i, &ch) == FMOD_OK && ch) { if (ch->getPaused(&p) == FMOD_OK && p) ++chPaused; ch->getAudibility(&chAud); ch->getVolume(&chVol); ch->getMute(&chMute); } }
                log::info("audio probe: channels {} (paused {}, last one: volume {:.2f} mute {} audibility {:.2f}), group audibility {:.2f}", chN, chPaused, (double)chVol, chMute, (double)chAud, [&]{ float a = -1.f; if (grp) grp->getAudibility(&a); return (double)a; }());
                log::info("audio probe: tick {} channels playing {} paused {} volume {:.2f} | silenced {} musicPaused {} | takeover waiting {} dead {} | song at {} ms, tick says {} ms, speed {:g}x", (long long)g_tick, n, paused, (double)vol, audio::g_silenced, audio::g_musicPaused, takeover::g_waiting,
                          (int)(pl->m_playerDied || (pl->m_player1 && pl->m_player1->m_isDead)), (int)fe->getMusicTimeMS(0), (int)audio::songPosMs(), (double)g_watchSpeed);
                (void)playing;
                log::info("{} | scene children {}", fxCensus("takeover"), pl->getParent() && pl->getParent()->getChildren() ? (int)pl->getParent()->getChildren()->count() : -1);
            }
    }
}

inline std::string g_takePlanFile;

inline void takeFromSolve() {
    if (!g_takeSolveReq) return;
    auto* pl = PlayLayer::get();
    if (!g_started || g_sessionOver || !pl || !g_uiSession) {
        g_takeSolveReq = false;
        return;
    }

    if (levelslice::g_swapQueued || levelslice::sceneBusy()) return;
    g_takeSolveReq = false;

    GJGameLevel* level = levelslice::g_orig ? levelslice::g_orig : pl->m_level;
    if (!level) {
        writeResult("takeover: no level to enter again - the solve goes on");
        return;
    }
    const std::string path = std::string(DATA_DIR) + "/takeover_plan_lv" + std::to_string(g_cfg.levelId) + ".txt";
    const std::vector<InputCmd> plan = dpsolve::g_best;
    if (!writeInputsFile(path, plan)) {
        writeResult("takeover: could not write " + path + " - the solve goes on");
        return;
    }
    writeResult("takeover: leaving the solve for a replay of the verified plan (" + std::to_string(plan.size()) + " inputs, deepest death t="
                + std::to_string((long long)dpsolve::g_bestDeath) + ") on the real level; the key takes the input over there");
    log::info("takeover: the layer in play has a level string of {} chars (type {}); the retained original's is {} chars", std::string(pl->m_level->m_levelString).size(), (int)pl->m_level->m_levelType, level ? std::string(level->m_levelString).size() : 0);
    log::info("takeover: leaving a solve: slice phase {} ({} = Off, 1 = Sliced, ...), the layer in play has {} objects, the level entered again is {} ({} objects){}", (int)levelslice::g_phase, 0, (int)pl->m_objects->count(), (void*)level, (int)level->m_objectCount, level == pl->m_level ? " [the layer in play IS the real level]" : " [the layer in play is a copy]");
    t285Mark("takeFromSolve: the plan is filed, the session about to end");
    endSession("takeover_from_solve");
    t285Mark("takeFromSolve: endSession done");
    g_takePlanFile = path;
    g_uiTakeoverPlan = path;
    g_uiMode = UI_MODE_REPLAY;
    g_uiArmedLevel = level;
    geode::Ref<GJGameLevel> keep(level);
    geode::Loader::get()->queueInMainThread([keep] {
        t285Mark("takeFromSolve: the queued scene change starts");
        switchoverlay::show("Switching level");   if (auto* oldLayer = PlayLayer::get()) oldLayer->pauseSchedulerAndActions();
        cocos2d::CCDirector::sharedDirector()->replaceScene(PlayLayer::scene(keep.data(), false));
    });
}

inline void takeToSolver(bool keepHuman) {
    if (!takeover::g_fromSolve || !g_started || g_sessionOver) return;
    auto* pl = PlayLayer::get();
    if (!pl || !pl->m_level) return;
    if (levelslice::g_swapQueued || levelslice::sceneBusy()) {
        writeResult("takeover: the scene is changing - press again in a moment");
        return;
    }
    GJGameLevel* level = pl->m_level;
    t285Mark("takeToSolver: entered");
    std::string seed;
    long long pin = -1;
    if (keepHuman && takeover::g_live) {
        const std::vector<InputCmd> plan = takeover::attemptPlan();
        seed = std::string(DATA_DIR) + "/takeover_seed_lv" + std::to_string(g_cfg.levelId) + ".txt";
        if (!writeInputsFile(seed, plan)) {
            writeResult("takeover: could not write " + seed + " - the takeover goes on");
            return;
        }
        pin = (long long)g_tick;
        const takeover::Cp* c = takeover::cpByN(takeover::g_from);
        const long long from = c ? c->tick : takeover::g_T;
        g_humanRanges.push_back({from, pin});
        const float x = pl->m_player1 ? pl->m_player1->getPositionX() : -1.f;
        takeover::writeAttempt("solver", g_tick, x);
        takeover::finish("the solver goes on");
        writeResult("takeover: the solver goes on from the plan so far (" + std::to_string(plan.size()) + " inputs), pinned at t=" + std::to_string(pin)
                    + "; the person's stretch is t=" + std::to_string(from) + ".." + std::to_string(pin));
    } else {
        seed = g_takePlanFile;
        if (!takeover::g_dir.empty()) {
            std::error_code ec;
            std::filesystem::remove_all(takeover::g_dir, ec);
            takeover::g_dir.clear();
        }
        writeResult("takeover: abandoned - the solver goes on from the plan it had verified before the takeover (" + seed + ")");
    }
    t285Mark("takeToSolver: the seed is filed, the session about to end");
    endSession("takeover_to_solver");
    t285Mark("takeToSolver: endSession done");
    g_uiSeedPlan = seed;
    g_uiHumanPin = pin;
    g_uiMode = UI_MODE_SOLVE;
    g_uiArmedLevel = level;
    geode::Ref<GJGameLevel> keep(level);
    geode::Loader::get()->queueInMainThread([keep] {
        t285Mark("takeToSolver: the queued scene change starts");
        switchoverlay::show("Switching level");   if (auto* oldLayer = PlayLayer::get()) oldLayer->pauseSchedulerAndActions();
        cocos2d::CCDirector::sharedDirector()->replaceScene(PlayLayer::scene(keep.data(), false));
    });
}
inline const bool kTakeToSolverRegistered = (g_takeToSolverHook = &takeToSolver, true);

inline void takeClear() {
    auto* pl = PlayLayer::get();
    if (!g_started || g_sessionOver || !pl || !pl->m_level) { endSession("level_complete"); return; }
    GJGameLevel* level = levelslice::g_orig ? levelslice::g_orig : pl->m_level;
    const std::vector<InputCmd> plan = takeover::attemptPlan();
    const std::string name = uiSolutionPath(g_cfg.levelId, g_uiCoins);
    std::error_code ec;
    if (std::filesystem::exists(name, ec)) {
        std::filesystem::remove(name + ".prev", ec);
        std::filesystem::rename(name, name + ".prev", ec);
        if (ec) writeResult("takeover: the earlier solution could not be kept as " + name + ".prev (" + ec.message() + ")");
    }
    if (!writeInputsFile(name, plan)) {
        std::filesystem::rename(name + ".prev", name, ec);
        writeResult("takeover: the clear could not be filed (" + name + ") - the level ends as a replay's does");
        endSession("level_complete");
        return;
    }
    std::vector<std::pair<long long, long long>> ranges = g_humanRanges;
    ranges.push_back({takeover::g_cps.empty() ? 0LL : (long long)takeover::g_cps.front().tick, (long long)g_tick});
    appendHumanLine(name, ranges);
    writeSolvedWith(name, Mod::get()->getVersion().toVString());
    writeResult("takeover: cleared by a person - solution saved -> " + name + " (" + std::to_string(plan.size()) + " inputs; person's stretch t=" + std::to_string(ranges.back().first) + ".." + std::to_string(ranges.back().second) + "); entering its replay");
    notify::show("gdsolver: solution saved", NotificationIcon::Success, 3.f);
    endSession("takeover_cleared");
    g_uiTakeoverPlan.clear();
    g_uiMode = UI_MODE_REPLAY;
    g_uiArmedLevel = level;
    geode::Ref<GJGameLevel> keep(level);
    geode::Loader::get()->queueInMainThread([keep] {
        switchoverlay::show("Switching level");   if (auto* oldLayer = PlayLayer::get()) oldLayer->pauseSchedulerAndActions();
        cocos2d::CCDirector::sharedDirector()->replaceScene(PlayLayer::scene(keep.data(), false));
    });
}
inline const bool kTakeClearRegistered = (g_takeClearHook = &takeClear, true);

}
