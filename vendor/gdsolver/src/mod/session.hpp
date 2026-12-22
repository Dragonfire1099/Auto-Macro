#pragma once

#include "mod/gd_compat.hpp"
#include "mod/dp_bridge.hpp"
#include "mod/plan_io.hpp"
#include "mod/updater.hpp"
#include "mod/resume_store.hpp"
#include "mod/callverify.hpp"
#include "mod/hwwatch.hpp"
#include "mod/profsample.hpp"
#include "mod/record_gate.hpp"

namespace p1 {

inline void resetSecsolveSession();

inline void addTrigShadowArgs() {
    if (g_cfg.dpKeyframes && std::find(g_cfg.dpArgs.begin(), g_cfg.dpArgs.end(), std::string("--keyframes")) == g_cfg.dpArgs.end()) {
        g_cfg.dpArgs.push_back("--keyframes");
        g_cfg.dpArgs.push_back("@DATA@/keyframes.txt");
    }
    if (!g_cfg.shadowOn()) return;
    const bool spelled = std::find(g_cfg.dpArgs.begin(), g_cfg.dpArgs.end(), std::string("--trigshadowlive")) != g_cfg.dpArgs.end();
    if (spelled) return;
    static const char* const kTrigShadowArgs[] = {"--trigshadowlive", "@DATA@,@DATA@", "--trigshadowevents", "--trigshadowopts", "all,cammodel=@DATA@/levelstr.lvl,scale=@DATA@/levelstr.lvl,camlock,screen,settings", "--trigshadowworld", "--trigsupply-all", "--trigsupplytake", "--trigsupplycam", "--trigsupplyarea", "--camyband"};
    g_cfg.dpArgs.insert(g_cfg.dpArgs.begin(), std::begin(kTrigShadowArgs), std::end(kTrigShadowArgs));
}

inline void uiSessionBase(int levelId) {
    resumestore::g_active = false;
    resumestore::g_resumed = false;
    resetSessionState();
    resetSecsolveSession();
    humanveto::assistedPlan = false;
    humanveto::called.clear();
    humanveto::forced.clear();
    humanveto::calls = 0;
    g_cfg = Config{};
    g_cfg.enabled = true;
    g_cfg.levelId = levelId;
    g_cfg.quitWhenDone = false;
    g_cfg.noTrace = true;
    g_cfg.cbs = 0; g_cfg.cos = 1;
    g_cfg.blockInput = true;
    g_cfg.delaySec = 0.f;
}

inline std::string uiSolutionPath(int levelId, bool coins) {
    return std::string(DATA_DIR) + "/solution_lv" + std::to_string(levelId)
           + (coins ? "_coins.txt" : "_dp.txt");
}

inline std::string resumeSettingsText() {
    return "coins=" + std::to_string(g_uiCoins ? 1 : 0)
           + ";glitch=" + std::to_string(g_uiGlitchMode) + ";sec=" + std::to_string(g_uiSecSolve ? 1 : 0)
           + ";search=" + std::to_string(g_uiSearch);
}
inline std::string resumeKeyFor(int levelId) {
    return resumestore::keyText(levelId, resumestore::g_uiLevelHash, Mod::get()->getVersion().toVString(), resumeSettingsText());
}

inline bool uiConfigureSession(int levelId) {
    if (g_uiMode == UI_MODE_SOLVE) {

        uiSessionBase(levelId);
        g_cfg.dpSolve = true;
        addTrigShadowArgs();

        resumestore::g_active = resumestore::g_uiLevelHash != 0;
        if (resumestore::g_active) {
            resumestore::g_key = resumeKeyFor(levelId);
            if (resumestore::g_uiContinue) {
                long long deathT = -1;
                std::string why;
                if (resumestore::find(levelId, resumestore::g_key, deathT, why) == resumestore::Found::Usable) {
                    g_cfg.dpSeedPlan = resumestore::planFile(levelId);
                    resumestore::g_resumed = true;
                    log::info("panel: solve lv{} goes on from the saved partial solution (deepest death t={})", levelId, deathT);
                }
            }
        }
        resumestore::g_uiContinue = false;

        g_humanPin = -1;

        if (!g_uiSeedPlan.empty() && g_uiHumanPin <= 0) {
            std::ifstream sf(g_uiSeedPlan);
            std::string sl;
            int inputs = 0;
            while (sf && std::getline(sf, sl)) {
                const size_t p = sl.find_first_not_of(" \t\r");
                if (p != std::string::npos && sl[p] != '#') ++inputs;
            }
            if (inputs == 0) {
                log::info("panel: solve lv{}: the takeover's plan {} has no inputs - not a seed, the solve starts as usual", levelId, g_uiSeedPlan);
                g_uiSeedPlan.clear();
            }
        }
        if (!g_uiSeedPlan.empty()) {
            g_cfg.dpSeedPlan = g_uiSeedPlan;
            resumestore::g_resumed = true;
            g_humanPin = g_uiHumanPin;
            log::info("panel: solve lv{} goes on from a takeover's plan {} (pinned at t={})", levelId, g_uiSeedPlan, g_humanPin);
            g_uiSeedPlan.clear();
        } else {
            g_humanRanges.clear();
        }
        g_uiHumanPin = -1;

        if (g_overlayHidden) {
            g_overlayHidden = false;
            log::info("panel: overlays shown again for the solve (F1 had hidden them)");
        }
        grouptrace::g_on = true;

        g_cfg.fastdt = 1.f / 60.f;
        g_cfg.fastloops = 1800;

        g_cfg.frameBudgetMs = 30.0;

        secsolve::g_sliceMs = 20;

        g_renderOff = true;
        g_realtimeOverride = false;

        g_cfg.skipRender = true;

        g_cfg.maxAttempts = 1000000;

        if (g_uiCoins) {
            g_cfg.coinRoute = true;
            g_cfg.coinMode = true;
            g_cfg.coinFiles = true;
        }

        if (g_uiGlitch) {
            g_cfg.glitchDeco = true;
        }

        if (g_uiGlitchMode >= UI_GLITCH_WAVE) {
            g_cfg.wavePulse = kWavePulseDefault;
            g_cfg.waveTidy = kWaveTidyDefault;
            g_cfg.waveToggle = kWaveToggleDefault;
        }

        if (!g_uiSecSolve) g_cfg.dpSecAuto = false;

#ifdef GEODE_IS_WINDOWS
        if (Mod::get()->getSettingValue<bool>("solve-veto-boxes")) {
            g_cfg.humanVeto = 1;
            log::info("panel: solve lv{} with the veto boxes on (setting solve-veto-boxes)", levelId);
        }
#endif

        g_cfg.dpSearch = uiSearchCfg(g_uiSearch);
        log::info("panel: solve lv{} in-process{}{}{}{}, search {}", levelId,
                  g_uiCoins ? " with coins" : "", g_uiGlitch ? " avoiding glitches" : "",
                  g_uiGlitchMode >= UI_GLITCH_WAVE ? " (wave behaviour)" : "",
                  g_uiSecSolve ? "" : ", no section search", g_cfg.dpSearch);
    } else {

        const bool fromSolve = !g_uiTakeoverPlan.empty();
        const std::string name = fromSolve ? g_uiTakeoverPlan : uiSolutionPath(levelId, g_uiCoins);
        std::vector<InputCmd> plan;
        if (!loadInputsFile(name, plan) && !fromSolve) {

            log::info("panel: no solution file for lv{} ({}) -> normal play", levelId, name);
            notify::show(g_uiCoins ? "gdsolver: no coin solution file for this level - "
                                     "choose Solve with Coins on"
                                   : "gdsolver: no solution file for this level - "
                                     "choose Solve",
                         NotificationIcon::Warning, 4.f);
            return false;
        }
        uiSessionBase(levelId);
        loadInputsFile(name, plan);
        g_cfg.inputs = std::move(plan);
        g_cfg.maxAttempts = 1;
        g_humanPin = -1;
        g_humanRanges.clear();
        humanveto::assistedPlan =!g_planHuman.empty() || g_planHumanVeto > 0;
        if (g_planHumanVeto > 0)
            warnPlan("plan: " + name + " was solved with a person's veto boxes in force (" + std::to_string(g_planHumanVeto) + " call(s)): it is not a solution the solver found alone");
        if (!g_planHuman.empty()) {
            std::string r;
            for (const auto& pr : g_planHuman) r += (r.empty() ? "" : ", ") + std::to_string(pr.first) + ".." + std::to_string(pr.second);
            warnPlan("plan: " + name + " has parts a person played (ticks " + r + "): it is not a solution the solver found alone");
            notify::show("gdsolver: includes human input", NotificationIcon::Warning, 5.f);
        }
        if (fromSolve) {
            g_cfg.maxAttempts = 1000000;
            g_cfg.takeoverKey = true;

            g_renderOff = false;
            g_realtimeOverride = false;
            g_visResetPending = false;
            g_cfg.takeoverWait = 0.0;
            g_logTakeLayer = true;
            takeover::g_fromSolve = true;
            g_uiTakeoverPlan.clear();
            log::info("panel: takeover from a solve, lv{} replays {} ({} inputs) armed for the key", levelId, name, g_cfg.inputs.size());
        }

        if (g_uiCoins) {
            g_cfg.coinMode = true;
            g_cfg.coinFiles = true;
        }
        g_replayStep = g_replayStepCfg >= 0 ? g_replayStepCfg : (g_uiReplayStep ? 60 : 0);
        log::info("panel: replay lv{} from {}{}", levelId, name, g_replayStep > 0 ? ", fixed replay step 1/" + std::to_string(g_replayStep) + " s" : std::string());
    }
    openFiles();
    stallwatch::start();
    updateWindowTitle();
    writeResult("session_start (panel)", true);
    dpsolve::memCensus("session start");

    writeResult(g_cfg.researchCapture
        ? "session: research capture on (per-attempt band/groups/recorder-input copies are kept)"
        : "session: research capture off (per-attempt band/groups/recorder-input copies are not kept)");
    g_started = true;
    g_uiSession = true;
    g_forceCleanStart = true;
    solver::g_solveStart = std::chrono::steady_clock::now();
    return true;
}

inline void endSession(const std::string& why);
inline void (*g_anchorSweepHook)() = nullptr;
inline void (*g_payloadAtHook)() = nullptr;

inline std::string (*g_cpFlightSummary)() = nullptr;

inline bool g_secReqPending = false;
inline long long g_secReqStart = -1;
inline double g_secReqTarget = 0.0;
inline long long g_secReqHorizon = -1;
inline long long g_secReqCap = -1;

inline long long g_secReqDepth = -1;

inline int g_secReqCoin = -1;

inline long long g_secReqSpineUntil = -1;

inline bool g_secReqForceCp = false;
inline bool g_secCpRedo = false;

inline bool g_secReqForceWsnap = false;

struct SecLastReq {
    long long start = -1, depth = -1, horizon = -1, cap = -1;
    double target = 0.0;
    int coin = -1;
};
inline SecLastReq g_secLastReq;

inline int g_secReqState = 0, g_secReqSize = -1;
inline int g_secState = 0;

inline bool g_secReqRung = false;
inline bool g_secRung = false;
inline long long g_secPin = -1;

inline long long g_secPinWall = -1;

inline int g_secSavePractice = -1, g_secSaveCkpt = -1, g_secSaveFastloops = 1;
inline int g_secSaveTargetDepth = 0;
inline long long g_secSaveMaxAttempts = 0;

inline int g_secRungPrefixFails = 0;
inline long long g_secRungFailAttempt = -1;
constexpr int kSecRungPrefixTries = 2;

struct SecSettings {
    bool valid = false;
    long long startTick = -1;
    double targetX = 0.0;
    int targetDepth = 0;
    int horizon = 300;
    size_t cap = 100;
    bool log = false;
    int snapMode = 0;
    int verifyEvery = 0;
};
inline SecSettings g_secSettings;
inline void captureSecsolveSettings() {
    g_secSettings = {true, secsolve::g_startTick, secsolve::g_targetX, secsolve::g_targetDepth,
                     secsolve::g_horizon, secsolve::g_cap, secsolve::g_log, secsolve::g_snapMode,
                     secsolve::g_verifyEvery};
}

inline void resetSecsolveSession() {
    if (g_secRung) secsolve::g_targetDepth = g_secSaveTargetDepth;
    if (g_secSettings.valid) {
        secsolve::g_startTick = g_secSettings.startTick;
        secsolve::g_targetX = g_secSettings.targetX;
        secsolve::g_targetDepth = g_secSettings.targetDepth;
        secsolve::g_horizon = g_secSettings.horizon;
        secsolve::g_cap = g_secSettings.cap;
        secsolve::g_log = g_secSettings.log;
        secsolve::g_snapMode = g_secSettings.snapMode;
        secsolve::g_verifyEvery = g_secSettings.verifyEvery;
        g_secSettings.valid = false;
    }
    g_secReqPending = false;
    g_secReqRung = false;
    g_secRung = false;
    g_secPin = -1;
    g_secPinWall = -1;
    g_secReqCoin = -1;
    g_secReqDepth = -1;
    g_secReqSpineUntil = -1;
    g_secReqForceCp = false;
    g_secCpRedo = false;
    g_secReqForceWsnap = false;
    secsolve::g_wsnapForce = false;
    secsolve::g_wsnapHeld = 0;
    g_secLastReq = SecLastReq{};
    secsolve::g_spineUntil = -1;
    if (g_secState) {
        secsolve::g_forceP1Size = -1;
        secsolve::g_keepP1Size = -1;
    }
    g_secReqState = 0;
    g_secReqSize = -1;
    g_secState = 0;
}

inline std::string g_swapReq;
inline std::chrono::steady_clock::time_point g_swapT0;
inline bool g_swapTiming = false;

template <class T>
inline bool cfgNum(const std::string& key, const std::string& val, T& out) {
    auto r = geode::utils::numFromString<T>(val);
    if (!r) {
        writeResult("cfg: " + key + "=" + val + " is not a number - ignored");
        return false;
    }
    out = r.unwrap();
    return true;
}

template <class T>
inline T cfgNumOr(const std::string& key, const std::string& val, T fallback) {
    T v{};
    return cfgNum(key, val, v) ? v : fallback;
}

inline void pollCommandFileImpl(const std::string& cmd) {
    if (cmd == "pause") { g_paused = true; log::info("phase2: paused at tick {}", g_tick); }
    else if (cmd == "resume") { g_paused = false; log::info("phase2: resumed"); }

    else if (cmd.rfind("swaplevel ", 0) == 0) {
        g_swapReq = cmd.substr(10);
        g_swapT0 = std::chrono::steady_clock::now();
        g_swapTiming = true;
        writeResult("swaplevel: requested " + g_swapReq);
    }

    else if (cmd == "switch") {
        if (!g_serveMode) {
            writeResult("switch: refused - only a serve-mode session can switch levels");
            return;
        }
        g_switchPending = true;
        writeResult("switch: leaving level=" + std::to_string(g_cfg.levelId));
        endSession("level_switch");
        return;
    }
    else if (cmd == "rerun") {

        std::vector<InputCmd> plan;

        loadPlanExtras(std::string(DATA_DIR) + "/plan_in.txt");
        bool haveInputs = loadInputsFile(std::string(DATA_DIR) + "/plan_in.txt", plan);
        bool haveExtras = !g_injects.empty() || g_stopAt >= 0;
        if (haveInputs || haveExtras) {
            std::sort(plan.begin(), plan.end(),
                      [](const InputCmd& a, const InputCmd& b) { return a.step < b.step; });
            g_cfg.inputs = std::move(plan);
            g_serveWait = false;
            g_paused = false;
            writeResult("serve: loaded " + std::to_string(g_cfg.inputs.size())
                + " inputs (attempt " + std::to_string(g_attempt) + ")"
                + (haveExtras ? " inject=" + std::to_string(g_injects.size())
                              + " stopat=" + std::to_string(g_stopAt) : ""));

            if (g_dump.is_open()) {
                g_dump.close();
                g_dump.open(std::string(DATA_DIR) + "/dump.csv", std::ios::trunc);
                g_dump.precision(9);
                g_dump << "frame,attempt,tick,x,y,yvel,rot,mode,upsideDown,onGround,"
                          "onGround2,dead,speed,gravityMod,platXVel,vsize,gy1,gy2,"
                          "dual,p2y,p2vy,p2up,p2ground,p2dead,pmin,pmax,"
                          "snapuid,snapdist,camscale,gframe,ctrlOff,camx,camy,"
                          "p2ground2,p2mode,p2vsize,p2x,rotch,rotidx,rotrev,firedw,"
                          "bandst,bandmode,camoffy,freemode,bandforce,p2rot,p2ctrlOff,b728,boost,revoff,revcar";
                if (g_cfg.dumpP2Dir) g_dump << ",p2left,p2turn,p1left";
                if (g_cfg.dumpRide) g_dump << ",onSlope,slopeUnder,slopeUid,slopeStart,totalTime,spiderStamp,b985,b986,dashing2,dashRing2,dashing1,dashWord,b985_2,b986_2,p2gmod,otspeed,p2onSlope,p2slopeUnder,p2slopeUid,p2slopeStart,p2totalTime,item1,cnt1,item2,cnt2";
                g_dump << '\n';
            }
            if (g_trace.is_open()) {
                g_trace.close();
                g_trace.open(std::string(DATA_DIR) + "/trace.csv", std::ios::trunc);
                g_trace << "frame,attempt,tick,event,a,b,c\n";
            }

            g_serveReset = true;
        } else {
            writeResult("serve: FAILED to load plan_in.txt");
        }
    }

    else if (cmd.rfind("seekfrom ", 0) == 0) {
        long long cp = -1, t = -1;
        std::istringstream ss(cmd.substr(9));
        if (ss >> cp >> t && cp >= 0 && t >= 0) {
            itermap::seekToTick(t);
            itermap::g_seekFromCp = cp;
            itermap::g_seekRestart = true;
        } else {
            writeResult("seekfrom: usage: seekfrom <cp tick> <target>");
        }
        return;
    }

    else if (cmd.rfind("seek ", 0) == 0) {
        long long t = -1;
        if (cfgNum("seek", cmd.substr(5), t)) itermap::seekToTick(t);
        return;
    }
    else if (cmd.rfind("step ", 0) == 0) {
        if (cfgNum("step", cmd.substr(5), g_stepTicks))
            log::info("phase2: stepping {} ticks", g_stepTicks);
    }
    else if (cmd == "quit") {
        writeResult("user quit via cmd");
        endSession("user_quit");
        return;
    }

    else if (cmd == "leave") {
        writeResult("user left the level via cmd");
        endSession("user_quit_hotkey");
        return;
    }

    else if (cmd == "takeoverend") {
        if (takeover::armed()) takeover::endByKey();
        else writeResult("takeoverend: this session has no takeover");
        return;
    }

    else if (cmd == "takeovernow") {
        takeover::takeNow("the command");
        return;
    }

    else if (cmd.rfind("takeoverkey ", 0) == 0) {
        long long k = -1;
        if (cfgNum("takeoverkey", cmd.substr(12), k) && k > 0) {
            if (auto* d = cocos2d::CCDirector::sharedDirector()->getKeyboardDispatcher()) {
#ifdef GDSOLVER_GEODE6

                for (const bool down : {true, false}) {
                    geode::KeyboardInputData data((cocos2d::enumKeyCodes)k,
                        down ? geode::KeyboardInputData::Action::Press : geode::KeyboardInputData::Action::Release,
                        geode::KeyboardInputData::Native{0, 0}, 0.0, geode::KeyboardModifier::None);
                    if (geode::KeyboardInputEvent((cocos2d::enumKeyCodes)k).send(data) == geode::ListenerResult::Stop) continue;
                    d->dispatchKeyboardMSG((cocos2d::enumKeyCodes)k, down, false, 0.0);
                }
#else
                d->dispatchKeyboardMSG((cocos2d::enumKeyCodes)k, true, false, 0.0);
                d->dispatchKeyboardMSG((cocos2d::enumKeyCodes)k, false, false, 0.0);
#endif
            }
        }
        return;
    }

    else if (cmd == "takeoverreset") {
        if (takeover::resetByReplayKey()) {

            if (auto* pl = PlayLayer::get()) pl->resetLevel();
        } else {
            writeResult("takeoverreset: nothing to leave (only a takeover begun by the key can be)");
        }
        return;
    }
    else if (cmd == "diag") {
        std::string s = "diag: lastDeath=" + std::to_string(solver::g_lastDeathTick)
            + " groundGap=" + std::to_string(solver::g_lastGroundGap)
            + " injAtDeath=" + std::to_string(solver::g_injAtDeath)
            + " planSize=" + std::to_string(g_cfg.inputs.size())
            + " nextInputIdx=" + std::to_string(g_nextInput)
            + " restoreTick=" + std::to_string(solver::g_restoreTickDbg);
        writeResult(s);

        std::string tr = "traj:";
        long long d = solver::g_lastDeathTick;
        for (long long t = std::max(1LL, d - 90); t <= d && t < (long long)solver::g_log.size(); t += 6) {
            tr += " " + std::to_string(t) + ":(" + std::to_string((int)solver::g_log[t].x)
                + "," + std::to_string((int)solver::g_log[t].y)
                + (solver::g_log[t].grounded ? ",G)" : ")");
        }
        writeResult(tr);
        return;
    }
    else if (cmd.rfind("secsolve", 0) == 0 || cmd.rfind("secrung", 0) == 0) {

        const bool rung = cmd.rfind("secrung", 0) == 0;
        const std::string what = rung ? "secrung" : "secsolve";
        long long st = -1, hz = -1, cp = -1;
        double tx = 0.0;
        {
            std::istringstream ss(cmd.substr(what.size()));
            ss >> st >> tx;
            if (!(ss >> hz)) hz = -1;
            if (!(ss >> cp)) cp = -1;
        }
        if (st <= 0 || tx <= 0.0) {
            writeResult(what + " cmd: usage: " + what + " <startTick> <targetX> [horizon] [cap]");
            return;
        }
        if (!g_started || g_sessionOver || !g_cfg.dpSolve) {
            writeResult(what + " cmd: refused - no in-process solve session (dpsolve) is open");
            return;
        }
        g_secReqStart = st;
        g_secReqTarget = tx;
        g_secReqHorizon = hz;
        g_secReqCap = cp;
        g_secReqDepth = -1;
        g_secReqRung = rung;
        g_secReqPending = true;
        writeResult(what + " cmd: queued start=" + std::to_string(st)
            + " target=" + std::to_string(tx)
            + " - takes over at the next idle frame boundary");
        return;
    }
    else if (cmd == "call") {
        writeResult(callverify::run(std::string(DATA_DIR) + "/call_in.txt", std::string(DATA_DIR) + "/call_out.txt"));
        return;
    }
    else if (cmd == "status") {
        auto* pl = PlayLayer::get();
        writeResult("status: attempt=" + std::to_string(g_attempt)
            + " tick=" + std::to_string(g_tick)
            + " x=" + (pl && pl->m_player1 ? std::to_string(pl->m_player1->getPositionX()) : "?")
            + " dead=" + (pl && pl->m_player1 ? std::to_string(pl->m_player1->m_isDead) : "?"));
        return;
    }
    writeResult("cmd_ack: " + cmd + " tick=" + std::to_string(g_tick));
}

inline bool loadDpCfg(const std::string& key, const std::string& val) {
    if (key == "callverify") { callverify::g_on = (val == "1"); return true; }
    if (key == "dpdeepestbyx") { g_cfg.dpDeepestByX = (val == "1"); return true; }
    if (key == "dpfineadapt") { g_cfg.dpFineAdapt = (val == "1"); return true; }
    if (key == "dpshadowstep") { g_cfg.dpShadowStep = (val == "0") ? std::string() : val; return true; }
    if (key == "dpcamfloor") { g_cfg.dpCamFloor = (val == "1"); return true; }
    if (key == "dpevraised") { g_cfg.dpEvRaised = (val == "1"); return true; }
    if (key == "dpevpre") { g_cfg.dpEvPre = (val == "1"); return true; }
    if (key == "xtrackcampos") { g_cfg.xtrackCamPos = (val == "1"); return true; }
    if (key == "dpselftest") g_cfg.dpSelfTest = (val == "1");
    else if (key == "dpsolve") {
        g_cfg.dpSolve = (val == "1");

        if (g_cfg.dpSolve) grouptrace::g_on = true;
    }
    else if (key == "dphorizon") cfgNum(key, val, g_cfg.dpHorizon);
    else if (key == "dpstephorizon") cfgNum(key, val, g_cfg.dpStepHorizon);
    else if (key == "dphorizongrow") cfgNum(key, val, g_cfg.dpHorizonGrow);
    else if (key == "dphorizonmax") cfgNum(key, val, g_cfg.dpHorizonMax);
    else if (key == "dphorizonphys") g_cfg.dpHorizonPhys = (val == "1");
    else if (key == "humanveto") cfgNum(key, val, g_cfg.humanVeto);
    else if (key == "humanvetofile") g_cfg.humanVetoFile = val;
    else if (key == "dpretirestall") cfgNum(key, val, g_cfg.dpRetireStall);
    else if (key == "dpseed") cfgNum(key, val, g_cfg.dpSeed);
    else if (key == "dpsearch") {
        if (val == "dp" || val == "beam" || val == "montecarlo") g_cfg.dpSearch = val;
        else writeResult("cfg: dpsearch=" + val + " is not dp, beam or montecarlo - ignored (dp)");
    }
    else if (key == "dpfastvetoall") g_cfg.dpFastVetoAll = (val == "1");
    else if (key == "dprejoinfull") g_cfg.dpRejoinFull = (val == "1");
    else if (key == "offboardfree") g_cfg.offBoardFree = (val == "1");
    else if (key == "offboardband") g_cfg.offBoardBand = (val == "1");
    else if (key == "offboardstand") g_cfg.offBoardStand = (val == "1");
    else if (key == "dpmaxiters") cfgNum(key, val, g_cfg.dpMaxIters);
    else if (key == "dpcapenvrepeat") cfgNum(key, val, g_cfg.dpCapEnvRepeat);
    else if (key == "dpmissedportalrepeat") cfgNum(key, val, g_cfg.dpMissedPortalRepeat);
    else if (key == "coinmissrev") g_cfg.coinMissRev = (val == "1");
    else if (key == "coinmisspost") g_cfg.coinMissPost = (val == "1");
    else if (key == "coinmissearly") g_cfg.coinMissEarly = (val == "1");
    else if (key == "coinoverdepth") g_cfg.coinOverDepth = (val == "1");
    else if (key == "coinapproachoff") g_cfg.coinApproachOff = (val == "1");
    else if (key == "coinapproachreach") g_cfg.coinApproachReach = (val == "1");
    else if (key == "routeprereq") g_cfg.routePrereq = (val == "1");
    else if (key == "routeprereqafter") g_cfg.routePrereqAfter = std::max(0, std::atoi(val.c_str()));
    else if (key == "coinmissmove") g_cfg.coinMissMove = (val == "1");
    else if (key == "groupsretime") g_cfg.groupsRetime = (val == "1");
    else if (key == "dpsecauto") g_cfg.dpSecAuto = (val == "1");
    else if (key == "dpsecstall") cfgNum(key, val, g_cfg.dpSecStall);
    else if (key == "dpsecnorec") cfgNum(key, val, g_cfg.dpSecNoRec);
    else if (key == "dpsecmargin") cfgNum(key, val, g_cfg.dpSecMargin);
    else if (key == "dpsecchain") g_cfg.dpSecChain = (val == "1");
    else if (key == "secredoreach") g_cfg.secRedoReach = (val == "1");
    else if (key == "seccpfallback") g_cfg.secCpFallback = (val == "1");
    else if (key == "secthrow") {

        const size_t at = val.find('@');
        const std::string kind = val.substr(0, at);
        g_cfg.secThrowKind = kind == "length" ? 1 : kind == "alloc" ? 2 : kind == "both" ? 3 : 0;
        g_cfg.secThrowDepth = at == std::string::npos ? 0 : std::atoi(val.c_str() + at + 1);
        if (g_cfg.secThrowDepth <= 0) g_cfg.secThrowKind = 0;
    }
    else if (key == "dpsecchainspan") cfgNum(key, val, g_cfg.dpSecChainSpan);
    else if (key == "dpsecpinback") cfgNum(key, val, g_cfg.dpSecPinBack);
    else if (key == "dpsecstateprice") cfgNum(key, val, g_cfg.dpSecStatePrice);
    else if (key == "dpseccallprice") cfgNum(key, val, g_cfg.dpSecCallPrice);
    else if (key == "dpseccap") cfgNum(key, val, g_cfg.dpSecCap);
    else if (key == "dpseccaptiers") cfgNum(key, val, g_cfg.dpSecCapTiers);
    else if (key == "dpsecstate") g_cfg.dpSecState = (val == "1");
    else if (key == "dpneedspeed") g_cfg.dpNeedSpeed = (val == "1");
    else if (key == "dpneedgmod") g_cfg.dpNeedGmod = (val == "1");
    else if (key == "orbalias3643") solver::g_aliasOrb3643 = (val == "1");
    else if (key == "dpsecsolved") g_cfg.dpSecSolved = (val == "1");
    else if (key == "dpsecrecaway") g_cfg.dpSecRecAway = (val == "1");
    else if (key == "dpsecreuse") g_cfg.dpSecReuse = (val == "1");
    else if (key == "dpsecrent") g_cfg.dpSecRent = (val == "1");
    else if (key == "dpsecboxwait") g_cfg.dpSecBoxWait = (val == "1");
    else if (key == "dpsecrungprior") cfgNum(key, val, g_cfg.dpSecRungPrior);
    else if (key == "dpsecwallbudget") cfgNum(key, val, g_cfg.dpSecWallBudget);
    else if (key == "dpsecexhaustskip") cfgNum(key, val, g_cfg.dpSecExhaustSkip);
    else if (key == "dpunseenfirst") g_cfg.dpUnseenFirst = (val == "1");
    else if (key == "dpseedpickups") g_cfg.dpSeedPickups = (val == "1");
    else if (key == "dpseedrings") g_cfg.dpSeedRings = (val == "1");
        else if (key == "dumpp2dir") g_cfg.dumpP2Dir = (val == "1");
        else if (key == "dumpride") g_cfg.dumpRide = (val == "1");
    else if (key == "obbnolatch") g_cfg.obbNoLatch = (val == "1");
    else if (key == "exportdigits") cfgNum(key, val, solver::g_exportDigits);
    else if (key == "dpseccoinrung") g_cfg.dpSecCoinRung = (val == "1");
    else if (key == "dpendtrigclear") g_cfg.dpEndTrigClear = (val == "1");
    else if (key == "slice") g_cfg.slice = (val == "1");
    else if (key == "slicemin") cfgNum(key, val, g_cfg.sliceMin);
    else if (key == "sliceaddbacks") cfgNum(key, val, g_cfg.sliceAddBacks);
    else if (key == "stagecuts") g_cfg.stageCuts = val;
    else if (key == "stagecutcheck") cfgNum(key, val, g_cfg.stageCutCheck);
    else if (key == "stagecutwindow") cfgNum(key, val, g_cfg.stageCutWindow);
    else if (key == "stageauto") cfgNum(key, val, g_cfg.stageAuto);
    else if (key == "stageautoobjs") cfgNum(key, val, g_cfg.stageAutoObjs);
    else if (key == "stageautometric") cfgNum(key, val, g_cfg.stageAutoMetric);
    else if (key == "stageautogate") cfgNum(key, val, g_cfg.stageAutoGate);
    else if (key == "stagebreak") cfgNum(key, val, g_cfg.stageBreak);
    else if (key == "slicegiveupcopy") g_cfg.sliceGiveUpCopy = (val == "1");
    else if (key == "slicecount") g_cfg.sliceCount = (val == "1");
    else if (key == "slicenoposition") g_cfg.sliceNoPosition = (val == "1");
    else if (key == "sliceverifyrec") g_cfg.sliceVerifyRec = (val == "1");
    else if (key == "sliceverifybreak") cfgNum(key, val, g_cfg.sliceVerifyBreak);
    else if (key == "dpseedplan") g_cfg.dpSeedPlan = val;
    else if (key == "dpshow") cfgNum(key, val, g_cfg.dpShow);
    else if (key == "dpcoinwin") g_cfg.dpCoinWin = (val == "0") ? std::string() : val;
    else if (key == "glitchavoid") {
        const bool on = (val == "1");
        g_cfg.glitchDeco = on;
    }
    else if (key == "avoidwave") {
        const bool on = (val == "1");
        g_cfg.wavePulse = on ? kWavePulseDefault : 0;
        g_cfg.waveTidy = on ? kWaveTidyDefault : 0.0;
        g_cfg.waveToggle = on ? kWaveToggleDefault : 0;
    }
    else if (key == "wavepulse") cfgNum(key, val, g_cfg.wavePulse);
    else if (key == "wavetidy") cfgNum(key, val, g_cfg.waveTidy);
    else if (key == "wavetoggle") cfgNum(key, val, g_cfg.waveToggle);
    else if (key == "glitchdeco") g_cfg.glitchDeco = (val == "1");
    else if (key == "dpbandtrack") g_cfg.dpBandTrack = (val == "1");
    else if (key == "dprotseed") {
        g_cfg.dpRotSeed = val == "A" ? 1 : val == "E" ? 2 : val == "F" ? 3 : val == "S" ? 4 : val == "T" ? 5 : 0;
        if (g_cfg.dpRotSeed == 0 && val != "off" && val != "0")
            writeResult("cfg: dprotseed=" + val + " is not one of off|A|E|F|S|T - left off");
    }
    else if (key == "dprotseedanchor") g_cfg.dpRotSeedAnchor = (val != "0");
    else if (key == "dprotseedhead") g_cfg.dpRotSeedHead = (val == "1");
    else if (key == "dpsnapshot") g_cfg.dpSnapshot = (val == "1");
    else if (key == "dpcheck") g_cfg.dpCheck = (val == "1");
    else if (key == "dpcheckobs") g_cfg.dpCheckObs = (val == "1");
    else if (key == "dpcheckfirst") g_cfg.dpCheckFirst = (val == "1");
    else if (key == "dpcontenthorizon") cfgNum(key, val, g_cfg.dpContentHorizon);
    else if (key == "dpcapladder") cfgNum(key, val, g_cfg.dpCapLadder);
    else if (key == "dpsigcheck") cfgNum(key, val, g_cfg.dpSigCheck);
    else if (key == "gtrollcheck") cfgNum(key, val, g_cfg.gtRollCheck);
    else if (key == "gtdeathrow") cfgNum(key, val, g_cfg.gtDeathRow);
    else if (key == "gtrestrow") cfgNum(key, val, g_cfg.gtRestRow);
    else if (key == "gteps") cfgNum(key, val, g_cfg.gtEps);
    else if (key == "recenteredfire") cfgNum(key, val, g_cfg.recEnteredFire);
        else if (key == "touchenteredeffect") cfgNum(key, val, g_cfg.touchEnteredEffect);
    else if (key == "windowguard") cfgNum(key, val, g_cfg.windowGuard);
    else if (key == "dpplainbeside") cfgNum(key, val, g_cfg.dpPlainBeside);
    else if (key == "dpinputgrid") cfgNum(key, val, g_cfg.dpInputGrid);
    else if (key == "dpphaseprof") g_cfg.dpPhaseProf = (val == "1");
    else if (key == "memcensus") g_cfg.memCensus = (val == "1");
    else if (key == "dpmodelreanchor") g_cfg.dpModelReanchor = std::atoi(val.c_str());
    else if (key == "dpmrhorizon") g_cfg.dpMrHorizon = std::atoi(val.c_str());
    else if (key == "dpfinecap") g_cfg.dpFineCap = std::atoi(val.c_str());
    else if (key == "dpspentorb") {}
    else if (key == "dpwatchfired") {
        g_cfg.dpWatchFired.clear();
        size_t p = 0;
        while (p <= val.size()) {
            const size_t q = val.find(',', p);
            const std::string tok = val.substr(p, q == std::string::npos ? std::string::npos : q - p);
            if (!tok.empty()) g_cfg.dpWatchFired.push_back(std::atoi(tok.c_str()));
            if (q == std::string::npos) break;
            p = q + 1;
        }
    }
    else if (key == "dpfingerprint") g_cfg.dpFingerprint = (val == "1");
    else if (key == "dptouchseednow") g_cfg.dpTouchSeedNow = (val == "1");
    else if (key == "dparg" || key == "trigshadow" || key == "dpkeyframes") {
        if (key == "dparg") g_cfg.dpArgs.push_back(val);
        else if (key == "dpkeyframes") g_cfg.dpKeyframes = (val == "1");
        else g_cfg.trigShadow = (val == "1");
    }
    else return false;
    return true;
}

#ifndef GEODE_IS_WINDOWS

inline bool windowsOnlyDiagnosticKey(const std::string& key) {
    static const char* const kKeys[] = {"ctupd", "ctraw", "btraw", "rectcache", "hwwatch"};
    for (const char* k : kKeys)
        if (key == k) {
            geode::log::warn("cfg {} is a diagnostic of the Windows build and is ignored on Android", key);
            return true;
        }
    return false;
}
#endif
inline bool loadTraceCfg(const std::string& key, const std::string& val) {
#ifndef GEODE_IS_WINDOWS
    if (windowsOnlyDiagnosticKey(key)) return true;
#endif
    if (key == "presstrace") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_pressT0 = a;
                g_pressT1 = b;
            }
        }
        return true;
    }
    if (key == "rngfresh") {
        g_rngFresh = (val == "1");
        return true;
    }
    if (key == "rngfix") {
        g_rngFix = (val != "0");
        return true;
    }
    if (key == "rngearly") {

        g_rngEarlySeed = rngEarlyParse(val);
        return true;
    }
    if (key == "attemptprelude") {
        g_attemptPrelude = std::atoi(val.c_str());
        g_attemptPreludeCfg = g_attemptPrelude;
        return true;
    }
    if (key == "attemptpreludeauto") {
        g_attemptPreludeAuto = (val != "0");
        return true;
    }
    if (key == "attemptone") {
        g_attemptOne = (val == "1");
        return true;
    }
    if (key == "attemptcount") {
        long long k = -1;
        g_attemptCount = (cfgNum(key, val, k) && k >= 0) ? k : -1;
        return true;
    }
    if (key == "rotdbg") {
        const auto c = val.find(',');
        if (c != std::string::npos) { g_rotDbg0 = std::atoll(val.c_str()); g_rotDbg1 = std::atoll(val.c_str() + c + 1); }
        return true;
    }
    if (key == "replaystepdt") {
        g_replayStepDiagDt = (float)std::atof(val.c_str());
        return true;
    }
    if (key == "replaystep") {
        g_replayStep = std::max(0, std::atoi(val.c_str()));
        g_replayStepCfg = g_replayStep;
        return true;
    }
    if (key == "stopfollowers") {
        g_stopFollowers = val != "0";
        return true;
    }
    if (key == "vtscale") {
        g_vtScale = val != "0";
        return true;
    }
    if (key == "nodedbg") {
        const auto c = val.find(',');
        if (c != std::string::npos) { g_nodeDbg0 = std::atoll(val.c_str()); g_nodeDbg1 = std::atoll(val.c_str() + c + 1); }
        return true;
    }
    if (key == "camrand") {
        g_camRand = val != "0";
        return true;
    }
    if (key == "vtime") {
        g_vtime = (float)std::atof(val.c_str());
        return true;
    }
    if (key == "attemptauto") {
        g_attemptAuto = (val != "0");
        return true;
    }
    if (key == "itemlog") {
        g_itemLog = (val != "0");
        return true;
    }
    if (key == "rngseed") {
        auto c = val.find(',');
        long long a = 0, b = 0;
        if (c != std::string::npos && cfgNum(key, val.substr(0, c), a)
            && cfgNum(key, val.substr(c + 1), b)) {
            g_rngSeedSet = true;
            g_rngSeedEE0 = a;
            g_rngSeedEF8 = b;
        }
        return true;
    }
    if (key == "areatrace") {

        std::vector<long long> v;
        std::stringstream ss(val);
        for (std::string item; std::getline(ss, item, ',');) {
            long long n = 0;
            if (!cfgNum(key, item, n)) return true;
            v.push_back(n);
        }
        if (v.size() >= 3) {
            g_areaT0 = v[0];
            g_areaT1 = v[1];
            g_areaUids.clear();
            for (size_t i = 2; i < v.size(); ++i) g_areaUids.push_back((int)v[i]);
        }
        return true;
    }
    if (key == "postcol") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_cfg.postColT0 = a;
                g_cfg.postColT1 = b;
            }
        }
        return true;
    }
    if (key == "ctupd") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_cfg.ctUpdT0 = a;
                g_cfg.ctUpdT1 = b;
            }
        }
        return true;
    }
    if (key == "payloadat") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_cfg.payloadAtT0 = a;
                g_cfg.payloadAtT1 = b;
            }
        }
        return true;
    }
    if (key == "anchorsweep") { long long a = 0; if (cfgNum(key, val, a)) g_cfg.anchorSweep = a; return true; }
    if (key == "anchorsweepfrom") { long long a = 1; if (cfgNum(key, val, a) && a >= 1) g_cfg.anchorSweepFrom = a; return true; }
    if (key == "rcuid") { g_cfg.rcUid = (int)std::strtol(val.c_str(), nullptr, 0); return true; }
    if (key == "hwmodules") { hwwatch::g_anyModule = (val == "1"); return true; }
    if (key == "hwdepth") { hwwatch::g_depth = std::strtoll(val.c_str(), nullptr, 0); return true; }
    if (key == "hwderef") { hwwatch::g_deref = std::strtoll(val.c_str(), nullptr, 0); return true; }
    if (key == "hwfrom") { hwwatch::g_from = std::strtoll(val.c_str(), nullptr, 0); return true; }
    if (key == "hwuid") { hwwatch::g_uid = std::strtoll(val.c_str(), nullptr, 0); return true; }
    if (key == "hwabs") { hwwatch::g_absRva = std::strtoll(val.c_str(), nullptr, 0); return true; }
    if (key == "hwto") { hwwatch::g_to = std::strtoll(val.c_str(), nullptr, 0); return true; }
    if (key == "hwwatch") {
        g_cfg.hwWatch = std::strtoll(val.c_str(), nullptr, 0);
        hwwatch::g_off = g_cfg.hwWatch;
        return true;
    }
    if (key == "rectcache") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) { g_cfg.rcT0 = a; g_cfg.rcT1 = b; }
        }
        return true;
    }
    if (key == "ctraw") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_cfg.ctRawT0 = a;
                g_cfg.ctRawT1 = b;
            }
        }
        return true;
    }
    if (key == "btraw") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_cfg.btRawT0 = a;
                g_cfg.btRawT1 = b;
            }
        }
        return true;
    }
    if (key == "sticktrace") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_stickT0 = a;
                g_stickT1 = b;
            }
        }
        return true;
    }
    if (key == "slopetrace") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            long long a = 0, b = -1;
            if (cfgNum(key, val.substr(0, c), a) && cfgNum(key, val.substr(c + 1), b)) {
                g_slopeT0 = a;
                g_slopeT1 = b;
            }
        }
        return true;
    }
    return false;
}

inline std::vector<std::string> g_dpCfgSeen;

inline std::string dpConfigLine() {
    std::string line = "dpconfig:";
    for (const std::string& s : g_dpCfgSeen) line += " " + s;
    std::string sig = "-";
    const std::string pkg = geode::Mod::get()->getPackagePath().string();
    std::ifstream f(pkg, std::ios::binary);
    if (f) {
        uint64_t h = 1469598103934665603ULL;
        size_t n = 0;
        char buf[65536];
        while (f.read(buf, sizeof(buf)) || f.gcount()) {
            const size_t got = (size_t)f.gcount();
            n += got;
            for (size_t i = 0; i < got; ++i) {
                h ^= (uint8_t)buf[i];
                h *= 1099511628211ULL;
            }
        }
        char b[48];
        snprintf(b, sizeof(b), "%zu/%08x", n, (unsigned)(h & 0xffffffffULL));
        sig = b;
    }
    return line + " package=" + sig;
}

namespace effcfg { inline std::string modCfg(); inline void snapshotGlobals(); inline void restoreGlobals(); }
inline std::string g_cfgDefaults;

inline bool testInstrumentAvailable(const std::string& key) {
    if (kTestInstruments) return true;
    writeResult("cfg: " + key + " is a test instrument and this build does not carry them; ignored", false);
    return false;
}

inline bool loadCfgKeys1(const std::string& key, const std::string& val) {
    if (key == "enabled") g_cfg.enabled = (val == "1");
    else if (key == "level") cfgNum(key, val, g_cfg.levelId);

    else if (key == "levels") {
        suite::g_levels.clear();
        size_t i = 0;
        while (i < val.size()) {
            size_t j = val.find(',', i);
            if (j == std::string::npos) j = val.size();
            const std::string one = val.substr(i, j - i);
            if (!one.empty()) {
                int lv = 0;
                if (cfgNum(key, one, lv) && lv > 0) suite::g_levels.push_back(lv);
            }
            i = j + 1;
        }
        if (suite::g_at >= suite::g_levels.size()) suite::g_at = 0;
        if (suite::active()) g_cfg.levelId = suite::current();
    }
    else if (key == "levelfile") g_cfg.levelFile = val;
    else if (key == "attempts") cfgNum(key, val, g_cfg.maxAttempts);
    else if (key == "delay") cfgNum(key, val, g_cfg.delaySec);
    else if (key == "quitwhendone") g_cfg.quitWhenDone = (val == "1");
    else if (key == "leaveat") cfgNum(key, val, g_cfg.leaveAt);
    else if (key == "fps") cfgNum(key, val, g_cfg.fps);
    else if (key == "cbs") cfgNum(key, val, g_cfg.cbs);
    else if (key == "cos") cfgNum(key, val, g_cfg.cos);
    else if (key == "framedt") cfgNum(key, val, g_cfg.framedt);
    else if (key == "slowmo") g_slowmo = std::max(1.f, cfgNumOr(key, val, g_slowmo));
    else if (key == "blockinput") g_cfg.blockInput = (val == "1");
    else if (key == "progblock") g_cfg.progressBlock = (val == "1");
    else if (key == "fastdt") cfgNum(key, val, g_cfg.fastdt);
    else if (key == "fastloops") cfgNum(key, val, g_cfg.fastloops);
    else if (key == "skiprender") g_cfg.skipRender = (val == "1");

    else if (key == "watchspeed") {
        int idx = g_watchIdx;
        if (cfgNum(key, val, idx)) watchSpeedSet(idx);
    }
    else if (key == "watchat") cfgNum(key, val, g_watchAtTick);
    else if (key == "watchatx") cfgNum(key, val, g_watchAtX);
    else if (key == "watchback") cfgNum(key, val, g_watchBackTicks);
    else if (key == "watchafter") cfgNum(key, val, g_watchAfterSec);
    else if (key == "watchcycle") cfgNum(key, val, g_watchCycleSec);
    else if (key == "fxsweep") g_fxSweep = (val == "1");
    else if (key == "visrefresh") g_visRefreshOn = (val == "1");
    else if (key == "watchpurge") g_watchPurge = (val == "1");
    else if (key == "endpurge") g_endPurge = (val == "1");
    else if (key == "endburn") g_endzoneBurnOn = (val == "1");
    else if (key == "syncprobe") g_syncProbe = (val == "1");
    else if (key == "endprof") g_endProf = (val == "1");

    else if (key == "itermap") itermap::g_mapPref = (val == "1") ? 1 : 0;
    else if (key == "trigtrace") g_trigTrace = (val == "1");

    else if (key == "gatetrace") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            if (cfgNum(key, val.substr(0, c), solver::g_gateX0)
                && cfgNum(key, val.substr(c + 1), solver::g_gateX1))
                solver::g_gateTrace = true;
        }
    }
    else if (key == "gatestride")
        solver::g_gateStride = std::max(1LL, cfgNumOr(key, val, solver::g_gateStride));
    else if (key == "servemode") g_serveMode = (val == "1");
    else if (key == "serverearm") g_serveRearm = (val == "1");

    else if (key == "colprobe") {
        std::vector<std::string> f;
        size_t p = 0;
        while (true) {
            auto c = val.find(',', p);
            f.push_back(val.substr(p, c == std::string::npos ? c : c - p));
            if (c == std::string::npos) break;
            p = c + 1;
        }
        if (f.size() == 5
            && cfgNum(key, f[0], solver::g_cpT) && cfgNum(key, f[1], solver::g_cpY0)
            && cfgNum(key, f[2], solver::g_cpYStep) && cfgNum(key, f[3], solver::g_cpVy)
            && cfgNum(key, f[4], solver::g_cpN)) {
            solver::g_colProbe = true;
        }
    }
    else if (key == "gatetick") {
        auto c = val.find(',');
        if (c != std::string::npos) {
            cfgNum(key, val.substr(0, c), solver::g_gateT0);
            cfgNum(key, val.substr(c + 1), solver::g_gateT1);
        }
    }
    else if (key == "lagms") cfgNum(key, val, g_lagMs);
    else if (key == "lagat") cfgNum(key, val, g_lagAtTick);

    else if (key == "speedgate") speedgate::g_gate = (val == "1");
    else if (key == "deathfx") g_deathFx = (val == "1");
    else if (key == "hud") g_hudOn = (val == "1");
    else if (key == "retryafter") cfgNum(key, val, g_retryAfterSec);
    else if (key == "notrace") g_cfg.noTrace = (val == "1");
    else if (key == "hstrace") g_cfg.hsTrace = (val == "1");
    else if (key == "ctrace") g_cfg.ctTrace = (val == "1");
    else if (key == "trigfire") g_cfg.trigFire = (val == "1");
    else if (key == "trigfirestack") cfgNum(key, val, g_cfg.trigFireStack);
    else if (key == "trigfirey") g_cfg.trigFireY = (val == "1");
    else if (key == "areadump") g_cfg.areaDump = (val == "1");
    else if (key == "follow") g_cfg.follow = (val == "1");
    else if (key == "areaorder") g_cfg.areaOrder = (val == "1");
    else if (key == "areavar") g_cfg.areaVar = (val == "1");
    else if (key == "stopdump") g_cfg.stopDump = (val == "1");
    else if (key == "trigext") g_cfg.trigExt = (val == "1");
    else if (key == "ctrawp2") g_cfg.ctRawP2 = (val == "1");
    else if (key == "btrawp2") g_cfg.btRawP2 = (val == "1");
    else if (key == "btslots") g_cfg.btSlots = (val == "1");

    else if (key == "hitboxes") {
        hitbox::g_mode = std::clamp(cfgNumOr(key, val, hitbox::g_mode), 0, 2);
        hitbox::apply();
    }
    else if (key == "dumpearly") g_cfg.dumpEarly = (val == "1");
    else if (key == "endtrace") g_cfg.endTrace = (val == "1");
    else return false;
    return true;
}

inline bool loadCfgKeys2(const std::string& key, const std::string& val) {
    if (key == "orbtrace") g_cfg.orbTrace = (val == "1");
    else if (key == "orbtracex") cfgNum(key, val, g_cfg.orbTraceX);
    else if (key == "subringspent") g_cfg.subRingSpent = (val == "1");
    else if (key == "padtrace") g_cfg.padTrace = (val == "1");

    else if (key == "touchpayload" || key == "portalpayload" || key == "capture"
             || key == "histride" || key == "anchorframe2dir" || key == "histball728" || key == "histseed2" || key == "histslope2" || key == "histctrl" || key == "everpayload" || key == "rngtrace" || key == "histrng")
        (key == "touchpayload" ? g_cfg.touchPayload
         : key == "portalpayload" ? g_cfg.portalPayload
         : key == "histride" ? g_cfg.histRide
         : key == "histball728" ? g_cfg.histBall728
         : key == "histseed2" ? g_cfg.histSeed2
         : key == "histslope2" ? g_cfg.histSlope2
         : key == "histctrl" ? g_cfg.histCtrl
         : key == "everpayload" ? g_cfg.everPayload
         : key == "rngtrace" ? g_cfg.rngTrace
         : key == "histrng" ? g_cfg.histRng
         : key == "anchorframe2dir" ? g_cfg.anchorFrame2Dir
         : g_cfg.researchCapture)
            = (val == "1");
    else if (key == "snaptrace") g_cfg.snapTrace = (val == "1");

    else if (key == "hitboxtrace" || key == "hbstate" || key == "fieldprobe"
             || key == "killersite" || key == "dppin" || key == "dptap" || key == "dpswitch"
             || key == "dprlspread0" || key == "dpstatecross"
             || key == "dpareaadd" || key == "dpcrosscx" || key == "dpcrossbehind" || key == "dpportalobbmode" || key == "dpwidefirst")
        (key == "hitboxtrace" ? g_cfg.hitboxTrace
         : key == "hbstate" ? g_cfg.hbState
         : key == "fieldprobe" ? g_cfg.fieldProbe
         : key == "dppin" ? g_cfg.dpPin
         : key == "dptap" ? g_cfg.dpTap
         : key == "dpswitch" ? g_cfg.dpSwitch
         : key == "dprlspread0" ? g_cfg.dpRlSpread0
         : key == "dpstatecross" ? g_cfg.dpStateCross
         : key == "dpareaadd" ? g_cfg.dpAreaAdd
         : key == "dpcrosscx" ? g_cfg.dpCrossCx
         : key == "dpcrossbehind" ? g_cfg.dpCrossBehind
         : key == "dpportalobbmode" ? g_cfg.dpPortalObbMode
         : key == "dpwidefirst" ? g_cfg.dpWideFirst
         : g_cfg.killerSite) = (val == "1");

    else if (key == "hbfrom" || key == "dprlbound" || key == "dpcrossminlag")
        (key == "hbfrom" ? g_cfg.hbFrom : key == "dpcrossminlag" ? g_cfg.dpCrossMinLag : g_cfg.dpRlBound) = std::atoll(val.c_str());
    else if (key == "hbto") g_cfg.hbTo = std::atoll(val.c_str());
    else if (key == "watchuid") g_cfg.watchUid = std::atoi(val.c_str());
    else if (key == "standtrace") g_cfg.standTrace = (val == "1");

    else if (key == "grouptrace") grouptrace::g_on = (val == "1");
    else if (key == "wtrace") grouptrace::g_wtOn = (val == "1");
    else if (key == "wscale") grouptrace::g_wsOn = (val == "1");
    else if (key == "gtscaleoff") grouptrace::g_soOn = (val == "1");
    else if (key == "wtlast") grouptrace::g_wtLast = (val == "1");

    else if (key == "grouptraceall") grouptrace::g_all = (val == "1");
    else if (key == "switchoverlay") g_switchOverlay = (val == "0" ? 0 : val == "2" ? 2 : 1);
    else if (key == "takeoverbtn") g_takeoverBtn = (val == "0" ? 0 : val == "2" ? 2 : 1);
    else if (key == "bootclose") g_bootClose = (val == "1");
    else if (key == "bootskip") g_bootSkip = (val == "1");
    else if (key == "bootstrapgate") grouptrace::g_bootGate = (val != "0");
    else if (key == "grouptracksmart") grouptrace::g_smart = (val == "4" ? 4 : val == "3" ? 3 : val == "2" ? 2 : val == "1" ? 1 : 0);
    else if (key == "groupstride")
        grouptrace::g_stride = std::max(1LL, cfgNumOr(key, val, grouptrace::g_stride));

    else if (key == "nodeath") g_cfg.noDeath = ((g_cfg.noDeathCode = std::atoi(val.c_str())) == 1);
    else if (key == "clearance") clearance::g_on = (val == "1");
    else if (key == "practiceat") cfgNum(key, val, g_cfg.practiceAt);
    else if (key == "checkpointat") cfgNum(key, val, g_cfg.checkpointAt);
    else if (key == "restoreat") cfgNum(key, val, g_cfg.restoreAt);

    else if (key.rfind("restoreloop", 0) == 0) {
        if (key == "restoreloopkeep") g_cfg.restoreLoopKeep = (val == "1");
        else if (key == "restoreloophold") cfgNum(key, val, g_cfg.restoreLoopHold);
        else if (key == "restoreloopcycle") g_cfg.restoreLoopCycle = (val == "1");
        else if (key == "restoreloopclearq") g_cfg.restoreLoopClearQ = (val == "1");
        else if (key == "restoreloopdrain") g_cfg.restoreLoopDrain = (val == "1");
        else if (key == "restoreloopheap") cfgNum(key, val, g_cfg.restoreLoopHeapMB);
        else if (key == "restoreloopdrainat") cfgNum(key, val, g_cfg.restoreLoopDrainAt);
        else if (key == "restoreloop") cfgNum(key, val, g_cfg.restoreLoop);
    }
    else if (key == "oobtest") g_cfg.oobTest = (val == "1");
    else if (key == "vytest") { g_cfg.vyTest = std::atof(val.c_str());
                                g_cfg.vyTestOn = true; }
    else if (key == "snapverify") cfgNum(key, val, g_cfg.snapVerify);
    else if (key == "robodbg") {
        const size_t c = val.find(',');
        if (c != std::string::npos) {
            g_cfg.roboDbg0 = cfgNumOr<long long>(key, val.substr(0, c), -1);
            g_cfg.roboDbg1 = cfgNumOr<long long>(key, val.substr(c + 1), -1);
        } else {
            writeResult("cfg: robodbg=" + val + " wants t0,t1 - ignored");
        }
    }
    else if (key == "snapat") {
        g_cfg.snapAt.clear();
        std::stringstream ss(val);
        std::string tok;
        while (std::getline(ss, tok, ',')) {
            if (tok.empty()) continue;
            g_cfg.snapAt.push_back(std::atoi(tok.c_str()));
        }
        std::sort(g_cfg.snapAt.begin(), g_cfg.snapAt.end());
    }

    else if (key == "secsolve") secsolve::g_on = (val == "1");
    else if (key == "secstart") cfgNum(key, val, secsolve::g_startTick);
    else if (key == "sectarget") cfgNum(key, val, secsolve::g_targetX);
    else if (key == "sechorizon") cfgNum(key, val, secsolve::g_horizon);
    else if (key == "seccap") cfgNum(key, val, secsolve::g_cap);
    else if (key == "secverify") secsolve::g_verify = (val == "1");
    else if (key == "secspine") secsolve::g_spineOn = (val == "1");
    else if (key == "secdeadline") cfgNum(key, val, secsolve::g_deadlineSec);
    else if (key == "secspineoff") cfgNum(key, val, secsolve::g_spineOff);
    else if (key == "seclog") secsolve::g_log = (val == "1");
    else if (key == "secdt") cfgNum(key, val, secsolve::g_dt);
    else if (key == "secoff") cfgNum(key, val, secsolve::g_off);
    else if (key == "secpsnap") cfgNum(key, val, secsolve::g_snapCmp);
    else if (key == "secpsnapreps") cfgNum(key, val, secsolve::g_snapReps);
    else if (key == "secsnap") cfgNum(key, val, secsolve::g_snapMode);
    else if (key == "secrephase") cfgNum(key, val, secsolve::g_rephase);
    else if (key == "secworld") cfgNum(key, val, secsolve::g_worldDiff);
    else if (key == "secmaxmov") cfgNum(key, val, secsolve::g_maxMoving);
    else if (key == "secnokill") cfgNum(key, val, secsolve::g_killOverride);
    else if (key == "seckilllog") secsolve::g_killLog = (val == "1");
    else if (key == "secvis") secsolve::g_visRefresh = (val == "1");
    else if (key == "dpstephorizonlong") cfgNum(key, val, g_cfg.dpStepHorizonLong);
    else return false;
    return true;
}

inline bool loadCfgKeys3(const std::string& key, const std::string& val, int& inputMask) {
    if (key == "secpos") psnap::g_keepSnapPos = (val == "1");
    else if (key == "secoverlay") cfgNum(key, val, secsolve::g_overlay);
    else if (key == "secmasklo") cfgNum(key, val, psnap::g_maskLo);
    else if (key == "secmaskhi") cfgNum(key, val, psnap::g_maskHi);
    else if (key == "secskipextras") psnap::g_skipExtras = (val == "1");
    else if (key == "secmemat") cfgNum(key, val, secsolve::g_memAt);
    else if (key == "secmaskexlo") cfgNum(key, val, psnap::g_maskExLo);
    else if (key == "secmaskexhi") cfgNum(key, val, psnap::g_maskExHi);
    else if (key == "secsnapobj") psnap::g_snapCollideObj = (val == "1");
    else if (key == "secwinshift") cfgNum(key, val, secsolve::g_winShift);
    else if (key == "seccollog") secsolve::g_colLog = (val == "1");
    else if (key == "secverifyevery") cfgNum(key, val, secsolve::g_verifyEvery);
    else if (key == "secverifytol") cfgNum(key, val, secsolve::g_verifyTol);
    else if (key == "secanchor") secsolve::g_anchor = (val == "1");
    else if (key == "secyq") cfgNum(key, val, secsolve::g_yq);
    else if (key == "secvq") cfgNum(key, val, secsolve::g_vq);

    else if (key == "secdeadband") {
        size_t pos = 0;
        while (pos < val.size()) {
            size_t semi = val.find(';', pos);
            if (semi == std::string::npos) semi = val.size();
            const std::string one = val.substr(pos, semi - pos);
            double x0 = 0, x1 = 0, y0 = -1e18, y1 = 1e18; int m = -1;
            const int n = std::sscanf(one.c_str(), "%lf,%lf,%d,%lf,%lf",
                                      &x0, &x1, &m, &y0, &y1);
            if (n >= 2)
                secsolve::g_secBands.push_back(
                    {x0, x1, n >= 3 ? m : -1,
                     n >= 4 ? y0 : -1e18, n >= 5 ? y1 : 1e18});
            pos = semi + 1;
        }
    }
    else if (key == "secxq") cfgNum(key, val, secsolve::g_xq);
    else if (key == "secjumpbuf") secsolve::g_jumpBuf = (val == "1");
    else if (key == "sectargety") cfgNum(key, val, secsolve::g_targetY);
    else if (key == "sectargetydir") cfgNum(key, val, secsolve::g_targetYDir);
    else if (key == "sectargetdepth") cfgNum(key, val, secsolve::g_targetDepth);
    else if (key == "secgrace") cfgNum(key, val, secsolve::g_grace);
    else if (key == "secmaxdoomed") cfgNum(key, val, secsolve::g_maxDoomed);
    else if (key == "secmaxy") cfgNum(key, val, secsolve::g_maxY);

    else if (key == "secslicems") cfgNum(key, val, secsolve::g_sliceMs);

    else if (key == "notifytest") notify::g_test = (val == "1");
    else if (key == "notifyfix") notify::g_fix = (val == "1");
    else if (key == "music") g_cfg.music = val;
    else if (key == "heapcheck") cfgNum(key, val, g_heapCheckEvery);

    if (key == "netblock") g_cfg.netBlock = (val == "1");
    else if (key == "saveblock") g_cfg.saveBlock = (val == "1");
    else if (key == "memaudit") g_cfg.memAudit = (val == "1");
    else if (key == "nettest") g_cfg.netTest = (val == "1");
    else if (key == "savetest") g_cfg.saveTest = (val == "1");

    else if (key == "netcatch_testonly") g_netCatchTestOnly = testInstrumentAvailable(key) ? ((val == "1") ? 1 : (val == "deathdata") ? 2 : 0) : 0;

    else if (key == "nettrace_testonly") g_netTraceTestOnly = testInstrumentAvailable(key) && (val == "1");

    else if (key == "deathtest_testonly") g_deathTestTestOnly = testInstrumentAvailable(key) && (val == "1");

    else if (key == "heapphase_testonly") g_heapPhaseTestOnly = testInstrumentAvailable(key) ? std::max(0, std::atoi(val.c_str())) : 0;
    else if (key == "phasefile_testonly") g_phaseFileTestOnly = testInstrumentAvailable(key) && (val == "1");

    if (key == "ckpttrace") solver::ckpttrace::g_on = (val == "1");

    else if (key == "pauseatx") cfgNum(key, val, g_pauseAtX);
    else if (key == "clearmargin") cfgNum(key, val, g_clearMargin);
    else if (key == "uisim") g_uiSession = (val == "1");

    else if (key == "uimode") cfgNum(key, val, g_uiMode);

    else if (key == "coins" || key == "coinroute" || key == "coinwatch" || key == "worldgates") {
        if (key == "coinroute") g_cfg.coinRoute = (val == "1");
        else if (key == "coinwatch") g_cfg.coinWatch = (val == "1");
        else if (key == "worldgates") g_cfg.worldGates = (val == "1");
        else g_cfg.coinMode = (val == "1");
        if (g_cfg.coinRoute) g_cfg.coinMode = true;
    }
    else if (key == "toggle") {
        auto comma = val.find(',');
        int at = 0;
        if (comma != std::string::npos && cfgNum(key, val.substr(0, comma), at)) {
            g_cfg.toggles.push_back({ at, val.substr(comma + 1) });
        }
    }
    else if (key == "planfile") {

        std::vector<InputCmd> p;
        if (loadInputsFile(val, p)) g_cfg.inputs = std::move(p);
        else writeResult("planfile: could not read " + val);
    }
    else if (key == "input") {
        auto comma = val.find(',');
        int at = 0;
        if (comma != std::string::npos && cfgNum(key, val.substr(0, comma), at)) {

            const int mask = atoi(val.c_str() + comma + 1);
            std::vector<InputCmd> edges;
            if (pushInputMask(edges, at, mask, inputMask))
                for (const InputCmd& e : edges) g_cfg.inputs.push_back(e);
            else
                writeResult("cfg: input=" + val + " holds buttons this version does not drive - not used");
        }
    }
    else return false;
    return true;
}

inline void applySuitePlan() {
    if (!suite::g_planDir.empty() && suite::active()) {
        const std::string planPath = suite::g_planDir + "/solution_lv" + std::to_string(suite::current()) + "_dp.txt";
        std::vector<InputCmd> sp;
        if (loadInputsFile(planPath, sp)) {
            g_cfg.inputs = std::move(sp);
            writeResult("suiteplans: level=" + std::to_string(suite::current()) + " plan=" + planPath
                        + " inputs=" + std::to_string(g_cfg.inputs.size()));
        } else {
            g_cfg.inputs.clear();
            writeResult("suiteplans: could not read " + planPath + " - level " + std::to_string(suite::current()) + " plays no input");
        }
    }
}

inline void loadConfig(const std::string& file = "") {
    std::ifstream f(file.empty() ? std::string(DATA_DIR) + "/autorun.cfg" : file);
    if (!f.is_open()) return;
    if (g_cfgDefaults.empty()) {
        g_cfgDefaults = effcfg::modCfg();
        effcfg::snapshotGlobals();
    }
    g_cfgRemoved.clear();
    g_dpCfgSeen.clear();
    std::string line;
    int inputMask = 0;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        auto key = line.substr(0, eq);
        auto val = line.substr(eq + 1);
        if (key.rfind("dp", 0) == 0) g_dpCfgSeen.push_back(key + "=" + val);

        {
            static const char* const kRemovedCfg[][3] = {
                {"dpadaptivehorizon", "9cb6587", "7613353"},
                {"dpbandend", "9cb6587", "7613353"},
                {"dpctrlwin", "9cb6587", "7613353"},
                {"dpfastveto", "9cb6587", "7613353"},
                {"dpfixp2", "9cb6587", "7613353"},
                {"dphoverstrict", "9cb6587", "7613353"},
                {"dprejoinchain", "9cb6587", "7613353"},
                {"dprejoinuse", "9cb6587", "7613353"},
                {"dprejoinwatch", "9cb6587", "7613353"},
                {"dpswingpending", "9cb6587", "7613353"},
                {"histpayload", "9cb6587", "7613353"},

                {"dptouchentered", "36b14f7", "671e60d"},
                {"dptouchenteredtick", "36b14f7", "671e60d"},
                {"dpgroupholddeath", "36b14f7", "671e60d"},

                {"dpladderback", "ff5d7a4", "9aed903"},
                {"dpladderenv", "ff5d7a4", "f95fba6"},
                {"dpwalkgates", "ff5d7a4", "6cf416c"},
                {"dprotextend", "ff5d7a4", "d008ee2"},
                {"dpslideparts", "ff5d7a4", "d008ee2"},
                {"dpgroupfire", "ff5d7a4", "c6ddea5"},
                {"dprotqtoggle", "ff5d7a4", "856a833"},

                {"offboardtp", "96efcf7", "d008ee2"},
                {"dpxtrack", "96efcf7", "d008ee2"},
                {"portalpayloadlt", "96efcf7", "d008ee2"},
                {"dpanchorrotstep", "96efcf7", "d008ee2"},
                {"dpanchorrot2", "96efcf7", "d008ee2"},
                {"dpfixups", "96efcf7", "a6dd210"},
                {"dpworld", "96efcf7", "a6dd210"},
                {"dpgroups", "96efcf7", "a6dd210"},
                {"anchorboardarm", "96efcf7", "8c8c034"},
                {"headbandfresh", "96efcf7", "8c8c034"},
                {"needpinrelease", "96efcf7", "7c739a6"},
                {"rotseedpre", "96efcf7", "ff34af8"},
                {"dpspentpad", "96efcf7", "dfb5c64"},
                {"dpfineretry", "96efcf7", "27ac5dd"},
                {"anticheatpass", "96efcf7", "d55b964"},
                {"singlereset", "96efcf7", "0fee83c"},
                {"snapplayer", "96efcf7", "bd08fca"},

                {"dpwaveflipcap", "64ab3a1e", "e0dceb02"},
                {"dprampseatall", "64ab3a1e", "e0dceb02"},
                {"dpslopelagplain", "64ab3a1e", "e0dceb02"},
                {"dpwaveflipcapfloor", "64ab3a1e", "e0dceb02"},
                {"dpwaveflipceilup", "64ab3a1e", "e0dceb02"},
                {"dpwaveportalrotmini", "64ab3a1e", "e0dceb02"},
                {"dpballseatground", "64ab3a1e", "e0dceb02"},
                {"dpridesupgrace", "64ab3a1e", "e0dceb02"},
                {"dpdualbornlinked", "64ab3a1e", "e0dceb02"},
                {"dpoffboardkill", "64ab3a1e", "e0dceb02"},
                {"glitchportal", "64ab3a1e", "e0dceb02"},
                {"glitchwave", "64ab3a1e", "e0dceb02"},
                {"glitchembed", "64ab3a1e", "e0dceb02"},
                {"wavecentre", "64ab3a1e", "e0dceb02"},

                {"dppinx", "T220", "T220"},
                {"dpheadguard", "T220", "T220"},
                {"dpportalwalk", "T220", "T220"},
                {"dptopstop", "T220", "T220"},
                {"dpbirthrung", "T220", "T220"},

                {"dpincanchor", "015d01ae", "c3e61a20"},
            };
            bool removed = false;
            for (const auto& r : kRemovedCfg)
                if (key == r[0]) {

                    g_cfgRemoved.push_back(key + " was removed in " + std::string(r[1])
                                           + "; the behaviour is fixed (since "
                                           + std::string(r[2]) + ")");
                    removed = true;
                }
            if (removed) continue;
        }
        if (loadDpCfg(key, val)) continue;
        if (loadTraceCfg(key, val)) continue;

        if (key == "areaenv") { g_cfg.areaEnv = (val == "1"); continue; }
        if (key == "framebudgetms") { cfgNum(key, val, g_cfg.frameBudgetMs); continue; }
        if (key == "snapnodesync") { g_cfg.snapNodeSync = (val == "1"); continue; }
        if (key == "grouptracksmartaudit") { g_cfg.gtQuietAudit = (val == "1"); continue; }
        if (key == "snapnodelog") { g_cfg.snapNodeLog = (val == "1"); continue; }
        if (key == "resetlog") { g_cfg.resetLog = (val == "1"); continue; }
        if (key == "resetdump") { g_cfg.resetDump = (val == "1"); continue; }
        if (key == "resetdumpuids") {
            g_cfg.resetDumpUids.clear();
            size_t p = 0;
            while (p < val.size()) {
                size_t q = val.find(',', p);
                if (q == std::string::npos) q = val.size();
                const int u = std::atoi(val.substr(p, q - p).c_str());
                if (u > 0) g_cfg.resetDumpUids.push_back(u);
                p = q + 1;
            }
            continue;
        }
        if (key == "persistworld") { cfgNum(key, val, g_cfg.persistWorld); continue; }
        if (key == "persistitems") { g_cfg.persistItems = val; continue; }
        if (key == "voidband") { g_cfg.voidBand = (val == "1"); continue; }
        if (key == "voidcredit") { g_cfg.voidCredit = (val == "1"); continue; }
        if (key == "skydeath") { g_cfg.skyDeath = (val == "1"); continue; }
        if (key == "skydeathkeep") { g_cfg.skyDeathKeep = (val == "1"); continue; }
        if (key == "wallkeyself") { g_cfg.wallKeySelf = (val == "1"); continue; }
        if (key == "repeatonly") { g_cfg.repeatOnly = (val == "1"); continue; }
        if (key == "repeatgrow") { g_cfg.repeatGrow = (val == "1"); continue; }
        if (key == "stallfixed") { g_cfg.stallFixed = (val == "1"); continue; }
        if (key == "stallproofcheck") { g_cfg.stallProofCheck = (val == "1"); continue; }
        if (key == "stallproof") { g_cfg.stallProof = (val == "1"); continue; }
        if (key == "dpsecfirst") { g_cfg.dpSecFirst = (val == "1"); continue; }
        if (key == "stallbound") { g_cfg.stallBound = (val == "1"); continue; }
        if (key == "uishow") { g_cfg.uiShow = val; continue; }
        if (key == "uiresume") { g_cfg.uiResume = val; continue; }

        if (key == "f10auto") {
            itermap::g_f10Auto.clear();
            size_t p = 0;
            while (p < val.size()) {
                size_t q = val.find(',', p);
                if (q == std::string::npos) q = val.size();
                itermap::g_f10Auto.push_back(std::atof(val.substr(p, q - p).c_str()));
                p = q + 1;
            }
            continue;
        }

        if (key == "panelmouse") {
            itermap::g_panelMouseAuto.clear();
            size_t p = 0;
            while (p < val.size()) {
                size_t q = val.find(',', p);
                if (q == std::string::npos) q = val.size();
                const std::string e = val.substr(p, q - p);
                p = q + 1;
                const size_t c = e.find(':');
                if (c == std::string::npos) continue;
                const size_t d = e.find('-', c);
                itermap::g_panelMouseAuto.push_back(std::atof(e.substr(0, c).c_str()));
                itermap::g_panelMouseAuto.push_back(std::atof(e.substr(c + 1, d == std::string::npos ? std::string::npos : d - c - 1).c_str()));
                itermap::g_panelMouseAuto.push_back(d == std::string::npos ? -1.0 : std::atof(e.substr(d + 1).c_str()));
            }
            continue;
        }
        if (key == "dpspeedfirst") { g_cfg.dpSpeedFirst = (val == "1"); continue; }
        if (key == "replaypanel") { cfgNum(key, val, g_cfg.replayPanel); continue; }
        if (key == "replaypanelspan") { cfgNum(key, val, g_cfg.replayPanelSpan); continue; }
        if (key == "replaypanelplans") { cfgNum(key, val, g_cfg.replayPanelPlans); continue; }
        if (key == "replaypanelspeed") { cfgNum(key, val, g_cfg.replayPanelSpeed); continue; }
        if (key == "dphorizongrowmin") { cfgNum(key, val, g_cfg.dpHorizonGrowMin); continue; }
        if (key == "recprovchain") { g_cfg.recProvChain = (val == "1"); continue; }
        if (key == "cpfollowsection") { g_cfg.cpFollowSection = (val == "1"); continue; }
        if (key == "cpflight") { cfgNum(key, val, g_cfg.cpFlight); continue; }
        if (key == "cpflightprobe") { g_cfg.cpFlightProbe = (val == "1"); continue; }
        if (key == "cpflightprobecarry") { g_cfg.cpFlightProbeCarry = (val == "1"); continue; }
        if (key == "cpflightgaps") { g_cfg.cpFlightGaps = (val == "1"); continue; }
        if (key == "cpdisabled") { g_cfg.cpDisabled = (val == "1"); continue; }
        if (key == "cpfollowfloats") { g_cfg.cpFollowFloats = (val == "1"); continue; }
        if (key == "cprotnode") { g_cfg.cpRotNode = (val == "1"); continue; }
        if (key == "cppersistguard") { g_cfg.cpPersistGuard = (val == "1"); continue; }
        if (key == "cpcarryparts") { cfgNum(key, val, g_cfg.cpCarryParts); continue; }
        if (key == "cpflightobj") { cfgNum(key, val, g_cfg.cpFlightObj); continue; }
        if (key == "cpflightobjfrom") { cfgNum(key, val, g_cfg.cpFlightObjFrom); continue; }
        if (key == "cpflightobjto") { cfgNum(key, val, g_cfg.cpFlightObjTo); continue; }
        if (key == "takeover") { cfgNum(key, val, g_cfg.takeoverAt); continue; }
        if (key == "takeoverx") { cfgNum(key, val, g_cfg.takeoverX); continue; }
        if (key == "takeoverwait") { cfgNum(key, val, g_cfg.takeoverWait); continue; }
        if (key == "takeoverkey") { g_cfg.takeoverKey = (val == "1"); continue; }
        if (key == "testuimenu") { g_testUiMenu = (val == "1"); continue; }
        if (key == "updateauto") { updater::g_autoInstall = (val == "1"); continue; }
        if (key == "updateurl") { updater::g_urlOverride = val; continue; }
        if (key == "updatetest") { updater::g_testOverride = (val == "1" ? 1 : val == "0" ? 0 : -1); continue; }
        if (key == "testtiming") { g_t285 = (val == "1"); continue; }
        if (key == "latchoff") { g_latchOff = (val == "1"); continue; }
        if (key == "testpracticesync") { g_testPracticeSync = (val == "1"); continue; }
        if (key == "testsecresume") { g_testSecResumeS = atof(val.c_str()); continue; }
        if (key == "testtakeover") { if (val == "1") Mod::get()->setSettingValue<bool>("takeover-in-solve", true); continue; }
        if (key == "testkeys") {
            g_testKeys.clear();
            size_t p = 0;
            while (p < val.size()) {
                size_t e = val.find(',', p);
                if (e == std::string::npos) e = val.size();
                const std::string it = val.substr(p, e - p);
                const size_t c = it.find(':');
                if (c != std::string::npos && c + 2 <= it.size()) g_testKeys.push_back({atof(it.substr(0, c).c_str()), (it[c + 1] == 'P' ? 100 : it[c + 1] == 'R' ? 101 : it[c + 1] == 'S' ? 200 : it[c + 1] == 'C' ? 201 : it[c + 1] == 'U' ? 102 : it[c + 1] == 'D' ? 103 : atoi(it.c_str() + c + 2))});
                p = e + 1;
            }
            continue;
        }
        if (key == "cpflightprobeat") { cfgNum(key, val, g_cfg.cpFlightProbeAt); continue; }
        if (key == "cpflightlayerdiff") { g_cfg.cpFlightLayerDiff = (val == "1"); continue; }
        if (key == "cpflightcarrylog") { g_cfg.cpFlightCarryLog = (val == "1"); continue; }
        if (key == "cpflightnodewatch") { g_cfg.cpFlightNodeWatch = val; continue; }
        if (key == "slicenotouch") { g_cfg.sliceNoTouch = (val == "1"); continue; }
        if (key == "slicetriggers") { g_cfg.sliceTriggers = (val == "1"); continue; }
        if (key == "slicealiasgroups") { g_cfg.sliceAliasGroups = (val == "1"); continue; }
        if (key == "slicecoveredhaz") { g_cfg.sliceCoveredHaz = (val == "1"); continue; }
        if (key == "slicekeepgroups") { g_cfg.sliceKeepGroups = (val == "1"); continue; }
        if (key == "sliceuids") { g_cfg.sliceUids = (val == "1"); continue; }
        if (key == "slicedrop") { g_cfg.sliceDrop = (val == "1"); continue; }
        if (key == "slicedropseed") { g_cfg.sliceDropSeed = (val == "1"); continue; }
        if (key == "slicedropprotect") { g_cfg.sliceDropProtect = val; continue; }
        if (key == "slicedropmode") { g_cfg.sliceDropMode = std::max(0, std::min(3, atoi(val.c_str()))); continue; }
        if (key == "slicefirstref") { g_cfg.sliceFirstRef = (val == "1"); continue; }
        if (key == "dplearnresets") { cfgNum(key, val, g_cfg.dpLearnResets); continue; }
        if (key == "secsnapact") { psnap::g_snapAct = (val == "1"); continue; }
        if (key == "secsnapem") { psnap::g_snapEM = (val == "1"); continue; }
        if (key == "secsnapemfrom") { cfgNum(key, val, psnap::g_snapEMFrom); continue; }
        if (key == "secactkey") { psnap::g_actKey = (val == "1"); continue; }
        if (key == "seccpplayer") { secsolve::g_cpPlayer = (val == "1"); continue; }
        if (key == "seccpcheck") { psnap::g_cpCheck = (val == "1"); continue; }
        if (key == "seccover") { secsolve::g_cover = (val == "1"); continue; }
        if (key == "secsizefam") { secsolve::g_sizeFam = (val == "1"); continue; }
        if (key == "secp2key") { secsolve::g_p2Key = (val == "1"); continue; }
        if (key == "secforcesize") { cfgNum(key, val, secsolve::g_forceP1Size); continue; }
        if (key == "seckeepsize") { cfgNum(key, val, secsolve::g_keepP1Size); continue; }
        if (key == "secp2extras") { secsolve::g_p2Extras = (val == "1"); continue; }
        if (key == "secdriftwhere") { g_cfg.secDriftWhere = (val == "1"); continue; }
        if (key == "dpcaptiers") { cfgNum(key, val, g_cfg.dpCapTiers); continue; }
        if (key == "dpbandwin") { cfgNum(key, val, g_cfg.dpBandWin); continue; }
        if (key == "dpsectierfirst") { cfgNum(key, val, g_cfg.dpSecTierFirst); continue; }
        if (key == "dpsecmaxback") { cfgNum(key, val, g_cfg.dpSecMaxBack); continue; }
        if (key == "sectrail") { secsolve::g_trailClear = (val == "1"); continue; }
        if (key == "secgracefly") { cfgNum(key, val, secsolve::g_graceFly); continue; }
        if (key == "secleafmid") { secsolve::g_leafMid = (val == "1"); continue; }
        if (key == "secleaflife") { cfgNum(key, val, secsolve::g_leafLife); continue; }
        if (key == "secdrift") { secsolve::g_driftLog = (val == "1"); continue; }
        if (key == "seekvisevery") { cfgNum(key, val, itermap::g_seekVisEvery); continue; }
        if (key == "seekblind") { itermap::g_seekBlind = (val == "1"); continue; }
        if (key == "profsample") { itermap::g_profSample = (val == "1"); continue; }
        if (key == "sectionhooklazy") { itermap::g_sectionHookLazy = (val == "1"); continue; }
        if (key == "seekcp") { cfgNum(key, val, itermap::g_seekCpEvery); continue; }
        if (key == "seekcpfrom") { cfgNum(key, val, itermap::g_seekCpFrom); continue; }
        if (key == "seekcpto") { cfgNum(key, val, itermap::g_seekCpTo); continue; }
        if (key == "seekcpkeep") { itermap::g_seekCpKeep = (val == "1"); continue; }
        if (key == "latchat") { cfgNum(key, val, itermap::g_latchAt); continue; }
        if (key == "headcheck") { itermap::g_headCheck = (val == "1"); continue; }
        if (key == "regionat") { cfgNum(key, val, itermap::g_regionAt); continue; }
        if (key == "pauseattick") { cfgNum(key, val, itermap::g_pauseAtTick); continue; }
        if (key == "groupcheck") { itermap::g_groupCheck = (val == "1"); continue; }
        if (key == "actcensus") { itermap::g_actCensus = (val == "1"); continue; }
        if (key == "cpactivation") { cfgNum(key, val, g_cfg.cpActivation); continue; }
        if (key == "cpvisafter") { g_cfg.cpVisAfter = (val == "1"); continue; }
        if (key == "objwatch") {
            itermap::g_objWatch.clear();
            std::stringstream ss(val);
            for (std::string u; std::getline(ss, u, ',');)
                if (!u.empty()) itermap::g_objWatch.push_back(std::atoi(u.c_str()));
            continue;
        }
        if (key == "batchlog") {
            if (std::sscanf(val.c_str(), "%lld:%lld", &itermap::g_batchFrom, &itermap::g_batchTo) != 2)
                writeResult("cfg: batchlog=" + val + " is not from:to - ignored");
            continue;
        }
        if (key == "regionbox") {
            float* b = itermap::g_regionBox;
            if (std::sscanf(val.c_str(), "%f:%f:%f:%f", &b[0], &b[1], &b[2], &b[3]) != 4)
                writeResult("cfg: regionbox=" + val + " is not x0:y0:x1:y1 - ignored");
            continue;
        }
        if (key == "secbound") { secsolve::g_boundOn = (val == "1"); continue; }
        if (key == "secshaderskip") { secsolve::g_shaderSkip = (val == "1"); continue; }
        if (key == "secshadersig") { secsolve::g_shaderSig = (val == "1"); continue; }
        if (key == "seccoins") { secsolve::g_secCoins = (val == "1"); continue; }
        if (key == "secrungcoinoff") { secsolve::g_rungCoinOff = (val == "1"); continue; }
        if (key == "secbookfirst") { secsolve::g_bookFirst = (val == "1"); continue; }
        if (key == "secjbkeep") { secsolve::g_jbKeep = (val == "1"); continue; }
        if (key == "secheaddash") { secsolve::g_headDash = (val == "1"); continue; }
        if (key == "secheadaccel") { secsolve::g_headAccel = (val == "1"); continue; }

        if (key == "secsnapring") { psnap::g_snapRing = (val == "1"); continue; }
        if (key == "secgracedash") { secsolve::g_graceDash = (val == "1"); continue; }
        if (key == "secwsnapauto") { secsolve::g_wsnapAuto = (val == "1"); continue; }
        if (key == "secwsnapgate") { secsolve::g_wsnapGate = (val == "1"); continue; }
        if (key == "seclieskippsnap") { secsolve::g_lieSkipPsnap = (val == "1"); continue; }
        if (key == "secwsnapset") { cfgNum(key, val, secsolve::g_wsnapSet); continue; }
        if (key == "secwsnapany") { secsolve::g_wsnapAny = (val == "1"); continue; }
        if (key == "secwsnaplayer") { cfgNum(key, val, psnap::g_layerInput); continue; }
        if (key == "secwsnapgroups") {
            secsolve::g_wsnapGroups.clear();
            std::stringstream gs(val);
            for (std::string tok; std::getline(gs, tok, ',');)
                if (!tok.empty()) secsolve::g_wsnapGroups.push_back(std::atoi(tok.c_str()));
            continue;
        }
        if (key == "levelfiletype") { g_cfg.levelFileMain = (val == "main"); continue; }
        if (key == "leveldir") { suite::g_levelDir = val; continue; }
        if (key == "levelcfgdir") { suite::g_cfgDir = val; continue; }
        if (key == "suiteplans") { suite::g_planDir = val; continue; }
        if (loadCfgKeys1(key, val)) continue;
        if (loadCfgKeys2(key, val)) continue;
        if (loadCfgKeys3(key, val, inputMask)) continue;
    }
    addTrigShadowArgs();
    applySuitePlan();
    log::info("phase1 config: enabled={} level={} attempts={} inputs={}",
        g_cfg.enabled, g_cfg.levelId, g_cfg.maxAttempts, g_cfg.inputs.size());
}

struct EndLap {
    const char* name;
    std::chrono::steady_clock::time_point t0, last;
    std::string s;
    explicit EndLap(const char* n) : name(n), t0(std::chrono::steady_clock::now()), last(t0) {}
    void lap(const char* what) {
        if (!g_endProf) return;
        const auto n = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(n - last).count();
        if (ms >= 0.5) { char b[64]; snprintf(b, sizeof(b), " %s=%.1f", what, ms); s += b; }
        last = n;
    }
    ~EndLap() {
        if (!g_endProf) return;
        char b[96];
        snprintf(b, sizeof(b), "endprof: %s total=%.1fms", name, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        writeResult(std::string(b) + s);
    }
};

inline void endSession(const std::string& why) {
    if (g_sessionOver) return;
    EndLap lap("endSession");

    g_secSaveFastloops = 1;
    if (g_cfg.payloadAtT1 >= g_cfg.payloadAtT0 && g_payloadAtHook) g_payloadAtHook();
    if (g_cfg.anchorSweep > 0 && g_anchorSweepHook) g_anchorSweepHook();
    resetSecsolveSession();

    writeResult(dpbridge::runEnd());
    lap.lap("runEnd");

    if (itermap::save(g_cfg.levelId, why == "level_complete"))
        writeResult("dpsolve: itermap saved -> " + itermap::pathFor(g_cfg.levelId));
    lap.lap("itermapSave");

    {
        const std::string s = levelslice::summary();
        if (!s.empty()) writeResult(s);
    }

    if (g_endPurge) purgeDanglingActions();

    writeResult("deathfx: suppressed=" + std::to_string(g_deathFxSkipped)
        + " circleWavesSwept=" + std::to_string(g_fxSwept));
    writeResult("deaths: p1=" + std::to_string(solver::g_deathsP1)
        + " p2=" + std::to_string(solver::g_deathsP2)
        + " other=" + std::to_string(solver::g_deathsOther));
    writeResult("anticheat: destroyPlayer calls with GD's anti-cheat spike="
        + std::to_string(solver::g_anticheatCalls) + " (counted, not logged per call)");
    solver::g_anticheatCalls = 0;
    if (g_cfg.dpSolve) dpsolve::printWallSiteCounts();
    solver::g_killTick = -1;
    solver::g_killUid = -1;
    solver::g_killSelf.clear();
    solver::g_selfKillWhy.clear();
    solver::g_killAttempt = -1;
    solver::g_killGroups.clear();
    solver::g_killX = solver::g_killY = solver::g_killPy = 0.f;
    writeResult("avswallowed: visit=" + std::to_string(g_visitAVs)
        + " updateVisibility=" + std::to_string(g_visAVs)
        + " rendertoggles=" + std::to_string(g_watchFlips)
        + " reentrantUpdates=" + std::to_string(g_reentrantUpdates));
    {
        char d[256];
        hookdepth::format(d, sizeof(d));
        writeResult(std::string("hookdepth:") + (d[0] ? d : " (all 1)"));
    }
    lap.lap("beforeCensus");
    writeResult(fxCensus("session_end"));
    lap.lap("fxCensus");

    writeResult("audio: soundWhileSolving=" + std::to_string(g_soundWhileSolving)
        + " blocked=" + std::to_string(g_soundBlockedWhileSolving) + " reasserts=" + std::to_string(g_silenceReasserts)
        + " notifyForced=" + std::to_string(notify::g_forced)
        + " secSongSeeksSkipped=" + std::to_string(g_secSongSeeksSkipped));

    writeResult("focus: blocked background=" + std::to_string(g_bgBlocked)
        + " resignActive=" + std::to_string(g_resignBlocked)
        + " unfocusPause=" + std::to_string(g_unfocusPauseBlocked));
    writeResult("blocked during this session: achievements=" + std::to_string(g_blockedAch)
        + " stats=" + std::to_string(g_blockedStat)
        + " coins=" + std::to_string(g_blockedCoin)
        + " progress=" + std::to_string(g_blockedProgress)
        + " send=" + std::to_string(g_blockedSend)
        + " saves=" + std::to_string(g_blockedSave)
        + " rollover=" + std::to_string(g_rolloverSkipped));

    writeResult("p2 activated trigger boxes: " + std::to_string(touchseed::g_p2)
        + " (p1: " + std::to_string((int)touchseed::g_first.size())
        + ", hook calls: " + std::to_string(touchseed::g_calls)
        + ") -- non-zero p2 means the model cannot fire a trigger this run did");

    {
        std::string m = "touchseed map:";
        bool first = true;
        for (const auto& kv : touchseed::g_first) {
            m += (first ? " " : ",") + std::to_string(kv.first) + ":"
               + std::to_string(kv.second);
            first = false;
        }
        writeResult(m);
    }

    {
        std::vector<std::pair<int, int>> v(touchfire::g_first.begin(), touchfire::g_first.end());
        std::sort(v.begin(), v.end());
        std::string m = "touchfire map (p1 " + std::to_string(v.size()) + ", p2 calls "
                        + std::to_string(touchfire::g_p2) + ", calls " + std::to_string(touchfire::g_calls) + "):";
        bool first = true;
        for (const auto& kv : v) {
            m += (first ? " " : ",") + std::to_string(kv.first) + ":" + std::to_string(kv.second);
            first = false;
        }
        writeResult(m);
    }

    {
        std::string m = "portalseed map:";
        bool first = true;
        for (const auto& kv : portalseed::g_first) {
            m += (first ? " " : ",") + std::to_string(kv.first) + ":"
               + std::to_string(kv.second);
            first = false;
        }
        writeResult(m);
        std::string m2 = "portalseed map2:";
        first = true;
        for (const auto& kv : portalseed::g_first2) {
            m2 += (first ? " " : ",") + std::to_string(kv.first) + ":"
                + std::to_string(kv.second);
            first = false;
        }
        writeResult(m2 + " (hook calls: "
                    + std::to_string(portalseed::g_calls) + ")");

        std::string m3 = "padseed map:";
        first = true;
        for (const auto& kv : padseed::g_first) {
            m3 += (first ? " " : ",") + std::to_string(kv.first) + ":"
                + std::to_string(kv.second);
            first = false;
        }
        writeResult(m3 + " (hook calls: " + std::to_string(padseed::g_calls) + ")");

        std::string m4 = "ringseed map:";
        first = true;
        for (const auto& f : ringseed::g_fired) {
            m4 += (first ? " " : ",") + std::to_string(f.first) + ":" + std::to_string(f.second);
            first = false;
        }
        writeResult(m4 + " (hook calls: " + std::to_string(ringseed::g_calls) + ")");

        std::string m5 = "ringseed map2:";
        first = true;
        for (const auto& f : ringseed::g_fired2) {
            m5 += (first ? " " : ",") + std::to_string(f.first) + ":" + std::to_string(f.second);
            first = false;
        }
        writeResult(m5);
    }

    if (areaenv::g_objects > 0 || areaenv::g_unenveloped > 0 || areaenv::solverKills() > 0)
        writeResult(areaenv::summary());
    lap.lap("counters");
    restoreProgress();
    lap.lap("restoreProgress");

    {

        const std::string progDiff = progressDiff(g_progressAtStart, sampleProgress(g_progressLevel));
        const std::string restored = std::to_string(g_progressRestores);
        lap.lap("progressDiff");
        auto audit = [progDiff, restored](const gate::memaudit::Snap* given) {
            EndLap al("endAudit");

            const bool haveBase = gate::memaudit::g_haveStart && gate::memaudit::g_start.valid;
            const gate::memaudit::Snap own = (!given && haveBase) ? gate::memaudit::take() : gate::memaudit::Snap();
            const gate::memaudit::Snap& snap = given ? *given : own;
            al.lap("snapshot");
            std::string rec = progDiff;
            const std::string a = gate::memaudit::levelRecordChanges(haveBase ? &snap : nullptr);
            if (!a.empty()) rec = (rec == "none" ? std::string() : rec + " ") + a;
            writeResult("level record changed: " + rec + " (restored " + restored + ")");
    log::info("session end: level record changed: {} (restored {})", rec, restored);

            gate::memaudit::report("session end", haveBase ? &snap : nullptr);
        };
        if (!g_cfg.quitWhenDone && !suite::active() && !g_serveMode) gate::memaudit::defer(audit);
        else audit(nullptr);
    }
    lap.lap("auditScheduled");

    if (g_rngFix) writeResult("rngfix: trigger seed drawn inside a reset " +
                              std::to_string(g_rngDrawnInReset) + " times; early pin written " + std::to_string(g_rngEarlyPins) + " times, missed " + std::to_string(g_rngEarlyMissed) + " (cfg rngearly " + (g_rngEarlySeed != 0 ? "on, seed " + std::to_string(g_rngEarlySeed) : std::string("off")) + ")");
    g_rngEarlyPins = 0; g_rngEarlyMissed = 0;
    g_rngDrawnInReset = 0;

    writeResult("singlereset: " + std::to_string(g_resetsSkipped) + " resets skipped (no physics since the last reset)");
    if (g_attemptOne)
        writeResult("attemptone: attempt count read as on attempt 1 " + std::to_string(g_attemptReadsPinned)
                    + " times, kept items not carried over " + std::to_string(g_persistTransfersSkipped)
                    + " times");
    else if (g_attemptCount >= 0 || g_attemptAutoCount >= 0)
        writeResult("attemptcount: attempt count read as "
                    + std::to_string(g_attemptCount >= 0 ? g_attemptCount : g_attemptAutoCount)
                    + (g_attemptCount >= 0 ? " " : " (attemptauto) ")
                    + std::to_string(g_attemptReadsPinned) + " times"
                    + (g_attemptAutoKeeps ? ", kept items not carried over " + std::to_string(g_persistTransfersSkipped) + " times" : std::string()));
    g_attemptReadsPinned = 0;
    g_persistTransfersSkipped = 0;
    g_itemLogLines = 0;
    g_attemptReadsSeen = 0;

    if (g_cpFlightSummary) writeResult(g_cpFlightSummary());
    if (itermap::g_actCensus) writeResult(itermap::actCensusLine());
    g_cpFlightSummary = nullptr;

    clearance::write(g_cfg.levelId);
    lap.lap("clearance");

    if (deadstat::g_total > 0) {
        char buf[224];
        snprintf(buf, sizeof(buf),
            "deadticks: total=%lld dead=%lld (%.2f%%) episodes=%lld "
            "meanStreak=%.1f maxStreak=%lld",
            deadstat::g_total, deadstat::g_dead,
            100.0 * deadstat::g_dead / deadstat::g_total, deadstat::g_episodes,
            deadstat::g_episodes ? (double)deadstat::g_dead / deadstat::g_episodes : 0.0,
            deadstat::g_maxStreak);
        writeResult(buf);
    }

    g_secRenderWas = -1;
    g_secRealtimeWas = -1;
    if (g_renderOff) {
        g_renderOff = false;
        writeResult("session_end: rendering restored (the solve had the screen off)");
    }
    g_realtimeOverride = true;
    watchSpeedSet(WATCH_SPEED_1X);

    dpbridge::checkSubscribe(false);

    lap.lap("toRender");
    dpbridge::cancelSearch(true);
    lap.lap("cancelSearch");

    if (g_solveMemHeld) dpsolve::releaseSolveMemory("session end");
    lap.lap("releaseMem");
    dpsolve::memCensus("session end");

    profsample::stopAndReport("session end");
    hwwatch::disarm(std::string(DATA_DIR));
    lap.lap("profAndHw");
    g_sessionOver = true;
    writeResult("session_end: " + why);
    flushAll();
    lap.lap("flushAll");
    if (grouptrace::g_wt.is_open()) grouptrace::g_wt.flush();
    if (grouptrace::g_ws.is_open()) grouptrace::g_ws.flush();
    if (grouptrace::g_so.is_open()) grouptrace::g_so.flush();

    if (g_trace.is_open()) g_trace.close();
    if (g_dump.is_open()) g_dump.close();
    lap.lap("closeFiles");

    if (why == "user_quit_hotkey") {
        Loader::get()->queueInMainThread([] {
            if (auto* pl = PlayLayer::get()) pl->onQuit();
        });
        return;
    }

    if (g_switchPending) {
        g_switchPending = false;
        suite::g_at = 0;
        suite::g_advance = true;
        suite::g_settle = 0;
        suite::g_waited = 0;
        Loader::get()->queueInMainThread([] {
            if (auto* pl = PlayLayer::get()) pl->onQuit();
        });
        return;
    }

    if (suite::hasNext()) {
        ++suite::g_at;
        suite::g_advance = true;
        suite::g_settle = 0;
        suite::g_waited = 0;
        writeResult("suite: next level=" + std::to_string(suite::current())
                    + " (" + std::to_string(suite::g_at + 1) + "/"
                    + std::to_string(suite::g_levels.size()) + ")");
        Loader::get()->queueInMainThread([] {
            if (auto* pl = PlayLayer::get()) pl->onQuit();
        });
        return;
    }

    if (suite::active())
        writeResult("suite: done " + std::to_string(suite::g_levels.size()) + " levels");
    if (g_cfg.quitWhenDone) {
        Loader::get()->queueInMainThread([] {
            gdcompat::exitGame();
        });
    }
}

}

#include "mod/cfg_effective.gen.hpp"
