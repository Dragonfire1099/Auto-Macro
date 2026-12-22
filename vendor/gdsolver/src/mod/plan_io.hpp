#pragma once

#include "mod/speedgate.hpp"
#include "mod/plan_edges.hpp"
#include "mod/human_veto.hpp"

namespace p1 {

namespace levelslice {
enum Phase {
    Off = 0,
    Sliced,
    Verifying,
    Whole,
    RefFlight,

};
inline int g_phase = Off;
inline void reset();
inline bool maybeSlice(GJBaseGameLayer* l);
inline bool takeCarry(std::vector<InputCmd>& out);
inline bool takeLight(std::vector<InputCmd>& out);
inline bool onVerifyDeath(long long dt, float deathX);
inline bool maybeCheckWall();
inline bool onGiveUp(const char* reason);
inline std::string summary();
inline size_t heldBytes();
}

struct PreludeAttempt {
    std::vector<InputCmd> in;
    long long until = -1;
};
inline std::vector<PreludeAttempt> g_prelude;
inline std::vector<InputCmd> g_finalInputs;
inline long long g_preludePendingAttempt = -1;
inline bool g_preludeResetPending = false;
inline long long g_preludeResets = 0;

inline bool g_solveMemHeld = false;
namespace dpsolve {
inline void releaseSolveMemory(const char* where);
inline void memCensus(const char* where);
inline void printWallSiteCounts();
}

inline void clearPlanExtras();

inline void resetSessionState() {
    g_solveMemHeld = false;
    g_prelude.clear();
    g_finalInputs.clear();
    g_preludeResetPending = false;
    g_preludeResets = 0;
    g_started = false; g_sessionOver = false; g_uiSession = false;
    g_attempt = 0; g_finishedAttempts = 0;
    g_nextInput = 0; g_nextToggle = 0;

    g_serveWait = false; g_serveReset = false; g_switchPending = false;
    clearPlanExtras();
    g_frame = 0; g_tick = 0; g_traceLines = 0; g_gameFrame = 0;
    g_endzoneBurn = false;
    g_endzoneLockStart = {};
    g_secRenderWas = -1;
    g_secRealtimeWas = -1;
    speedgate::reset();
    g_paused = false; g_stepTicks = 0; g_realtimeOverride = false;
    g_dpShowSolution = false;

    g_dpSolving = false;
    watchSpeedSet(WATCH_SPEED_1X); g_visRefresh = false;
    g_pauseAtXFired = false;
    g_ckpt = nullptr; g_ckptTick = -1; g_headHeld = 0;

    g_btnDown = false;
    g_btnDown2 = false;
    g_practiceOn = false; g_restoreDone = false; g_restorePending = false;
    g_restoreLoopDone = false;
    solver::g_log.clear();
    orbtrace::reset();
    padtrace::reset();

    orbtrace::g_lines = 0;

    deadstat::g_total = deadstat::g_dead = deadstat::g_streak = 0;
    deadstat::g_maxStreak = deadstat::g_episodes = 0;

    touchseed::reset();
    touchfire::reset();
    effectfire::reset();
    portalseed::reset();
    padseed::reset();
    ringseed::reset();

    grouptrace::g_on = false;
    grouptrace::reset();

    secsolve::reset();

    g_hudIter = 0;
    g_hudFixups = 0; g_hudFixupCap = 0;
    g_hudVerifiedX = 0.f; g_hudAnchorX = 0.f;
    g_hudAnchorT = 0;
    g_hudPhase.clear();
    solver::g_levelMaxX = 0;
    solver::g_prevTickX = -1e9f;
    solver::g_totalAttempts = 0;
    solver::g_lastDeathTick = 0; solver::g_lastGroundGap = 0;
    solver::g_injThisAttempt = 0; solver::g_injAtDeath = 0;
    solver::g_restoreTickDbg = -1;
    solver::g_pois.clear(); solver::g_poisBuilt = false;

    solver::g_coins.clear();
    solver::g_coinPickupTick.clear();
    solver::g_coinGdTick.clear();
    solver::g_coinGdUnmatched = 0;
    solver::g_coinMissFired = false;
    solver::g_coinMissIdx = -1;
    solver::g_endTriggers = 0;
    solver::g_endTriggerFiredTick = -1;
    solver::g_hasRotGameplay = false;
    solver::g_itemCounts.clear();
    solver::g_coinGates.clear();
    solver::g_coinNoMiss.clear();
    solver::g_coinLogLines = 0;
    route::clear();

    itermap::clear();
    levelslice::reset();

    takeover::resetState();

    g_resetMarkLayer = nullptr;
    g_resetMarkPc = -1;
    g_resetsSkipped = 0;

    itermap::g_actCensusState = itermap::ActCensus{};

    probe::reset(); g_probeRequest = 0;
    g_blockedAch = 0; g_blockedStat = 0; g_blockedCoin = 0; g_blockedProgress = 0;
    g_blockedSend = 0; g_blockedSave = 0; g_rolloverSkipped = 0;
    g_progressRestores = 0;
    g_soundWhileSolving = 0;
    g_soundBlockedWhileSolving = 0;
    g_secSongSeeksSkipped = 0;
    g_silenceReasserts = 0;
    notify::g_forced = 0;
    if (g_trace.is_open()) g_trace.close();
    if (g_dump.is_open()) g_dump.close();
}

inline std::vector<std::string> g_planWarnings;
inline void warnPlan(const std::string& text) { writeResult(text); g_planWarnings.push_back(text); }

inline std::string currentPlatform() {
#if defined(GEODE_IS_WINDOWS)
    return "windows";
#elif defined(GEODE_IS_ANDROID)
    return "android";
#else
    return "other";
#endif
}

inline std::string currentPlanHeader() {
    return planHeader(currentPlatform(), std::to_string((long long)GEODE_COMP_GD_VERSION), Mod::get()->getVersion().toVString())
           + (humanveto::calls > 0 ? " humanveto=" + std::to_string(humanveto::calls) : std::string());
}

inline std::vector<std::pair<long long, long long>> g_planHuman;
inline long long g_planHumanVeto = 0;
inline void appendHumanLine(const std::string& path, const std::vector<std::pair<long long, long long>>& ranges) {
    if (ranges.empty()) return;
    std::ofstream f(path, std::ios::app);
    if (!f) return;
    f << "# human=";
    for (size_t i = 0; i < ranges.size(); ++i) f << (i ? "," : "") << ranges[i].first << ".." << ranges[i].second;
    f << "\n";
}
inline bool loadInputsFile(const std::string& path, std::vector<InputCmd>& out, bool keepPrelude = false, int initialMask = 0) {
    std::ifstream f(path);
    if (!f) return false;
    out.clear();
    g_planHuman.clear();
    g_planHumanVeto = 0;
    std::vector<PreludeAttempt> blocks;
    std::string line;
    bool first = true;
    int prevMask = initialMask;
    while (std::getline(f, line)) {

        if (first) {
            first = false;
            if (line.size() >= 3 && (unsigned char)line[0] == 0xEF
                && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
                line.erase(0, 3);
        }
        if (line.rfind("# platform=", 0) == 0) {
            const size_t hv = line.find(" humanveto=");
            if (hv != std::string::npos) g_planHumanVeto = atoll(line.c_str() + hv + 11);
            std::string pl, gdv, mv;
            if (parsePlanHeader(line, pl, gdv, mv) && pl != currentPlatform())
                warnPlan("plan: " + path + " was solved on " + pl + " (gd=" + gdv + ", mod=" + mv + ") and this is " + currentPlatform() + ": the camera shake and anything else that draws from the C library's rand() differ, so the replay may leave the line it was solved on (replayed anyway)");
            continue;
        }
        if (line.rfind("# human=", 0) == 0) {
            const char* q = line.c_str() + 8;
            long long a = 0, b = 0;
            int n = 0;
            while (sscanf(q, "%lld..%lld%n", &a, &b, &n) == 2) {
                g_planHuman.push_back({a, b});
                q += n;
                if (*q == ',') ++q;
            }
            continue;
        }
        if (line.rfind("attempt=", 0) == 0) {
            blocks.emplace_back();
            prevMask = 0;
            continue;
        }
        if (line.rfind("until=", 0) == 0) {
            if (!blocks.empty()) blocks.back().until = atoll(line.c_str() + 6);
            continue;
        }
        if (line.rfind("input=", 0) != 0) continue;
        int t = 0, d = 0;
        if (sscanf(line.c_str() + 6, "%d,%d", &t, &d) == 2) {

            if (d & ~3) {
                writeResult("plan: " + path + " holds buttons this version does not drive (input="
                            + std::to_string(t) + "," + std::to_string(d) + ") - not loaded");
                out.clear();
                return false;
            }
            pushInputMask(blocks.empty() ? out : blocks.back().in, t, d, prevMask);
        }
    }
    if (!blocks.empty()) {

        out = blocks.back().in;
        blocks.pop_back();
        if (!keepPrelude) {
            g_prelude = blocks;
            g_finalInputs = out;
        }
    } else if (!keepPrelude) {
        g_prelude.clear();
        g_finalInputs.clear();
    }
    return !out.empty();
}

inline bool writeInputsFile(const std::string& path, const std::vector<InputCmd>& plan) {
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << currentPlanHeader() << "\n";
    writeInputLines(f, plan);
    return true;
}

inline bool writeAttemptSequence(const std::string& path, const std::vector<PreludeAttempt>& prelude,
                                 const std::vector<InputCmd>& clearing, const std::string& lineage = "", const std::string& note = "") {
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << currentPlanHeader() << "\n";
    if (!note.empty()) f << "# " << note << "\n";
    int n = 0;
    auto block = [&](const std::vector<InputCmd>& in, long long until) {
        f << "attempt=" << ++n << "\n";
        if (!lineage.empty()) f << "# lineage=" << lineage << "\n";
        if (until >= 0) f << "until=" << until << "\n";
        writeInputLines(f, in);
    };
    for (const PreludeAttempt& p : prelude) block(p.in, p.until);
    block(clearing, -1);
    return true;
}

inline std::string solvedWithPath(const std::string& solutionPath) { return solutionPath + ".ver"; }
inline void writeSolvedWith(const std::string& solutionPath, const std::string& version) {
    std::ofstream f(solvedWithPath(solutionPath), std::ios::trunc);
    if (f) f << version << "\n";
}
inline std::string readSolvedWith(const std::string& solutionPath) {
    std::ifstream f(solvedWithPath(solutionPath));
    std::string v;
    if (f) std::getline(f, v);
    while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back();
    return v;
}

struct InjectSpec {
    long long tick = -1;
    bool hasX = false, hasY = false, hasVy = false, hasRot = false, fix = false;
    double x = 0, y = 0, vy = 0, rot = 0;
    bool hasP2 = false, hasRot2 = false;
    double x2 = 0, y2 = 0, rot2 = 0;
};
inline std::vector<InjectSpec> g_injects;
inline size_t g_injectNext = 0;
inline long long g_stopAt = -1;
inline bool g_stopFired = false;
inline void clearPlanExtras() {
    g_injects.clear();
    g_injectNext = 0;
    g_stopAt = -1;
    g_stopFired = false;
}

inline void loadPlanExtras(const std::string& path) {

    g_injects.clear();
    g_injectNext = 0;
    g_stopAt = -1;
    std::ifstream f(path);
    if (!f) return;
    std::string line;
    bool first = true;
    while (std::getline(f, line)) {
        if (first) {
            first = false;
            if (line.size() >= 3 && (unsigned char)line[0] == 0xEF
                && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
                line.erase(0, 3);
        }
        if (line.rfind("stopat=", 0) == 0) {
            g_stopAt = std::atoll(line.c_str() + 7);
            continue;
        }
        if (line.rfind("inject=", 0) != 0) continue;
        InjectSpec s;
        const char* p = line.c_str() + 7;
        s.tick = std::atoll(p);

        size_t pos = line.find(',', 7);
        while (pos != std::string::npos) {
            size_t next = line.find(',', pos + 1);
            std::string kv = line.substr(pos + 1,
                next == std::string::npos ? std::string::npos : next - pos - 1);
            auto eq = kv.find('=');
            if (eq != std::string::npos) {
                auto key = kv.substr(0, eq);
                double val = std::atof(kv.c_str() + eq + 1);
                if (key == "x")  { s.hasX = true;  s.x = val; }
                else if (key == "y")  { s.hasY = true;  s.y = val; }
                else if (key == "vy") { s.hasVy = true; s.vy = val; }
                else if (key == "rot") { s.hasRot = true; s.rot = val; }
                else if (key == "fix") { s.fix = val != 0.0; }
                else if (key == "x2") { s.hasP2 = true; s.x2 = val; }
                else if (key == "y2") { s.hasP2 = true; s.y2 = val; }
                else if (key == "rot2") { s.hasRot2 = true; s.rot2 = val; }
            }
            pos = next;
        }
        if (s.tick >= 0 && (s.hasX || s.hasY || s.hasVy || s.hasRot || s.fix || s.hasP2 || s.hasRot2)) g_injects.push_back(s);
    }
    std::sort(g_injects.begin(), g_injects.end(),
              [](const InjectSpec& a, const InjectSpec& b) { return a.tick < b.tick; });
}

}
