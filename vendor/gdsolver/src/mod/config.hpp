#pragma once

#include "mod/prelude.hpp"
#include "mod/plan_edges.hpp"
#include "mod/rng_early.hpp"
#include "mod/attempt_verdict.hpp"
#include <memory>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace p1 {

inline std::string g_dataDirStorage;
inline const char* DATA_DIR = "";
inline bool g_dataDirResolved = false;

inline void resolveDataDir() {
    if (g_dataDirResolved) return;
    g_dataDirResolved = true;

    g_dataDirStorage = std::filesystem::path(Mod::get()->getSaveDir().string()).lexically_normal().generic_string();
    if (auto arg = Mod::get()->getLaunchArgument("data-root"); arg && !arg->empty()) {
        std::filesystem::path requested(*arg);

        if (requested.is_absolute()) {
            g_dataDirStorage = requested.lexically_normal().generic_string();
        } else {
            log::error("gdsolver: ignoring non-absolute data-root '{}'", *arg);
        }
    }
    DATA_DIR = g_dataDirStorage.c_str();
    std::error_code ec;
    std::filesystem::create_directories(g_dataDirStorage, ec);
    log::info("gdsolver: data root = {}", DATA_DIR);
}

inline std::string workerTag() {
    std::string d = g_dataDirStorage;
    auto p = d.find("worker-");
    if (p == std::string::npos) return "local";
    auto e = d.find_first_of("/\\", p);
    return d.substr(p, e == std::string::npos ? std::string::npos : e - p);
}

inline void updateWindowTitle();

inline bool g_psnapPlayerWritten = false;

struct ToggleCmd { int step; std::string mode; };

constexpr int kWavePulseDefault = 12;

constexpr double kWaveTidyDefault = 8.0;
constexpr int kWaveToggleDefault = 4;

struct Config {
    bool enabled = false;
    int levelId = 1;

    std::string levelFile;

    std::string uiShow;

    std::string uiResume;

    int replayPanel = 1;
    long long replayPanelSpan = 4800;

    long long replayPanelPlans = 8;
    float replayPanelSpeed = 1.f;

    bool levelFileMain = false;
    int maxAttempts = 1;
    float delaySec = 2.f;
    bool quitWhenDone = true;
    long long leaveAt = -1;
    int fps = 0;
    int cbs = -1;
    int cos = -1;
    float framedt = 0;
    bool blockInput = false;

    bool progressBlock = true;

    bool netBlock = true;
    bool saveBlock = true;
    bool memAudit = true;
    bool netTest = false;

    bool saveTest = false;
    float fastdt = 0;
    int fastloops = 1;

    double frameBudgetMs = 0.0;
    bool skipRender = false;
    bool noTrace = false;
    bool hsTrace = false;
    long long ctRawT0 = 1, ctRawT1 = 0;
    long long rcT0 = 1, rcT1 = 0;
    int rcUid = -1;
    long long hwWatch = 0;
    bool ctRawP2 = false;

    long long payloadAtT0 = 1, payloadAtT1 = 0;

    long long anchorSweep = 0;

    long long anchorSweepFrom = 1;
    long long postColT0 = 1, postColT1 = 0;
    long long ctUpdT0 = 1, ctUpdT1 = 0;
    long long btRawT0 = 1, btRawT1 = 0;
    bool btRawP2 = false;
    bool btSlots = false;
    bool ctTrace = false;
    bool stopDump = false;
    bool trigExt = false;
    bool follow = false;
    bool areaOrder = false;
    bool areaVar = false;
    bool areaDump = false;
    bool trigFireY = false;
    int trigFireStack = 0;
    bool trigFire = false;

    bool dpSelfTest = false;

    bool dpSolve = false;

    int dpHorizon = 0;

    int dpStepHorizon = 3000;

    int dpStepHorizonLong = 6500;

    int dpHorizonGrow = 200;

    int dpHorizonMax = 0;

    bool dpHorizonPhys = false;

    int humanVeto = 0;

    std::string humanVetoFile;

    int dpHorizonGrowMin = 60000;

    int dpRetireStall = 3;

    long long dpSeed = 0;

    std::string dpSearch = "dp";

    bool dpFastVetoAll = false;

    bool dpRejoinFull = false;

    bool offBoardFree = true;

    bool offBoardBand = true;

    bool offBoardStand = true;

    int dpMaxIters = 200;

    int dpCapEnvRepeat = 3;

    int dpMissedPortalRepeat = 3;

    int dpCapTiers = 1;

    int dpBandWin = 0;

    int dpSecTierFirst = 1;

    int dpSecMaxBack = 0;

    bool coinMissRev = false;

    bool coinMissMove = true;

    bool groupsRetime = true;

    bool coinMissPost = true;

    bool coinMissEarly = true;

    bool coinOverDepth = true;

    bool coinApproachOff = true;

    bool coinApproachReach = true;

    bool routePrereq = true;

    int routePrereqAfter = 10;

    bool dpSecAuto = true;
    int dpSecStall = 0;

    int dpSecNoRec = 0;
    int dpSecMargin = 54;

    int dpSecCap = 100;
    int dpSecCapTiers = 2;

    bool dpSecState = true;

    bool dpNeedSpeed = true;

    bool dpSpeedFirst = true;

    bool dpNeedGmod = true;

    bool dpDeepestByX = false;

    bool dpSecChain = true;

    bool secRedoReach = true;

    bool secCpFallback = false;

    int secThrowKind = 0;
    int secThrowDepth = 0;

    int dpSecChainSpan = 30;

    int dpSecPinBack = 60;

    int dpLearnResets = 1;

    bool secDriftWhere = false;

    double dpSecStatePrice = 1.75;
    double dpSecCallPrice = 950000.0;

    bool dpSecSolved = false;

    bool dpSecRecAway = true;

    bool dpSecReuse = true;

    bool dpSecRent = true;

    bool dpSecBoxWait = true;
    int dpSecRungPrior = 15;

    double dpSecWallBudget = 0.0;

    int dpSecExhaustSkip = 0;

    bool dpUnseenFirst = false;

    bool dpSeedPickups = true;

    bool dumpP2Dir = false;

    bool dumpRide = false;
    bool dpSeedRings = true;

    bool obbNoLatch = true;

    bool dpSecCoinRung = true;

    bool dpEndTrigClear = true;

    bool slice = true;

    int sliceMin = -1;

    int sliceAddBacks = 2;

    bool sliceGiveUpCopy = true;

    std::string stageCuts;

    int stageCutCheck = 2;
    int stageCutWindow = 3000;

    int stageBreak = 0;

    int stageAuto = 0;
    int stageAutoObjs = 0;
    int stageAutoMetric = 0;

    int stageAutoGate = 42000;

    bool sliceCount = false;

    bool sliceNoPosition = false;

    bool sliceNoTouch = true;

    bool sliceTriggers = true;

    bool sliceAliasGroups = true;

    bool sliceCoveredHaz = false;

    bool sliceUids = true;

    bool sliceDrop = true;

    bool sliceDropSeed = true;

    int sliceDropMode = 3;

    std::string sliceDropProtect;

    bool sliceKeepGroups = true;

    bool sliceVerifyRec = false;

    int sliceVerifyBreak = 0;

    bool sliceFirstRef = true;

    std::string dpSeedPlan;

    int dpShow = -1;

    std::string dpCoinWin = "60,2,700";

    bool glitchDeco = false;

    int wavePulse = 0;

    double waveTidy = 0.0;
    int waveToggle = 0;

    bool dpBandTrack = true;

    bool dpPin = false;

    bool dpTap = false;

    bool dpSwitch = false;

    long long dpRlBound = 1500;

    bool dpRlSpread0 = false;

    bool dpStateCross = true;

    bool dpAreaAdd = true;

    bool dpCrossCx = false;

    bool dpCrossBehind = true;

    bool dpPortalObbMode = true;

    long long dpCrossMinLag = 1;

    bool dpWideFirst = true;

    int dpRotSeed = 5;

    bool dpRotSeedAnchor = true;

    bool dpRotSeedHead = false;

    bool dpSnapshot = false;

    bool researchCapture = false;

    bool dpCheck = false;

    bool dpCheckObs = false;

    bool dpCheckFirst = false;

    int dpContentHorizon = 2;

    int dpCapLadder = 125;

    int dpPlainBeside = -1;

    int dpSigCheck = 0;

    int gtRollCheck = 0;

    bool gtQuietAudit = false;

    int gtRestRow = 1;

    float gtEps = 0.05f;

    int recEnteredFire = 0;

    bool dpKeyframes = false;

    int touchEnteredEffect = 1;

    int gtDeathRow = 1;

    int windowGuard = 0;

    int dpInputGrid = 2;

    bool dpPhaseProf = false;

    bool memCensus = false;

    std::vector<int> dpWatchFired;

    int dpModelReanchor = 3;

    int dpMrHorizon = 0;

    int dpFineCap = 50000;

    bool dpFineAdapt = false;

    bool dpTouchSeedNow = true;

    bool dpFingerprint = true;

    std::string dpShadowStep = "all";

    bool dpCamFloor = false;

    bool xtrackCamPos = false;

    bool trigShadow = true;

    bool dpEvPre = true;

    bool dpEvRaised = true;

    bool shadowOn() const { return trigShadow && (dpSolve || anchorSweep > 0); }
    std::vector<std::string> dpArgs;
    bool dumpEarly = false;

    bool endTrace = false;

    bool orbTrace = false;
    float orbTraceX = 0;

    bool subRingSpent = false;

    bool padTrace = false;

    bool touchPayload = false;

    bool portalPayload = true;

    bool anchorFrame2Dir = true;

    bool histRide = true;

    bool histBall728 = false;

    bool histSeed2 = true;

    bool histSlope2 = true;

    bool histCtrl = true;

    bool histRng = false;

    bool rngTrace = false;

    bool everPayload = true;

    bool snapTrace = false;

    bool snapNodeSync = true;
    bool snapNodeLog = false;

    bool resetLog = false;

    bool resetDump = false;
    std::vector<int> resetDumpUids;

    int persistWorld = -1;

    std::string persistItems;

    bool voidBand = true;

    bool wallKeySelf = true;

    bool repeatOnly = false;

    bool repeatGrow = false;

    bool stallFixed = false;

    bool stallProofCheck = false;

    bool stallProof = true;

    bool voidCredit = true;

    bool dpSecFirst = false;

    bool skyDeath = true;

    bool skyDeathKeep = false;

    bool stallBound = true;

    bool recProvChain = false;

    bool cpFollowSection = true;
    bool hitboxTrace = false;

    bool hbState = false;

    bool killerSite = false;

    bool fieldProbe = false;

    int watchUid = 0;

    long long hbFrom = 0, hbTo = 0;

    bool standTrace = false;
    bool noDeath = false;

    int noDeathCode = 0;

    int practiceAt = -1;
    int checkpointAt = -1;
    int restoreAt = -1;

    std::vector<int> snapAt;

    int snapVerify = 0;

    int cpFlight = 600;

    bool cpFlightProbe = false;

    bool cpFlightProbeCarry = false;

    bool cpFlightGaps = false;

    bool cpDisabled = true;

    bool cpFollowFloats = true;

    bool cpRotNode = true;

    bool cpPersistGuard = true;

    int cpCarryParts = 2;

    bool cpVisAfter = false;
    int cpActivation = 0;

    int cpFlightObj = -1;

    int cpFlightObjFrom = -1, cpFlightObjTo = -1;

    int cpFlightProbeAt = -1;

    bool cpFlightLayerDiff = false;

    bool cpFlightCarryLog = false;

    std::string cpFlightNodeWatch = "-";

    long long roboDbg0 = -1, roboDbg1 = -1;

    int restoreLoop = 0;

    bool restoreLoopKeep = false;

    int restoreLoopHold = 0;

    bool restoreLoopCycle = false;

    bool restoreLoopClearQ = false;
    bool restoreLoopDrain = false;

    int restoreLoopHeapMB = 0;

    int restoreLoopDrainAt = 0;

    bool oobTest = false;

    double vyTest = 0.0;
    bool vyTestOn = false;

    bool coinFiles = false;
    bool coinMode = false;

    bool coinRoute = false;

    bool worldGates = true;

    bool coinWatch = false;

    bool areaEnv = false;

    std::string music = "continuous";

    long long takeoverAt = -1;
    float takeoverX = 0.f;
    double takeoverWait = 1.0;

    bool takeoverKey = false;
    std::vector<InputCmd> inputs;
    std::vector<ToggleCmd> toggles;

};

inline Config g_cfg;
inline bool g_started = false;

inline bool g_uiSession = false;

namespace suite {

inline std::vector<int> g_levels;
inline size_t g_at = 0;

inline bool g_advance = false;
inline int g_waited = 0;
inline int g_settle = 0;

inline bool active() { return !g_levels.empty(); }
inline bool hasNext() { return active() && g_at + 1 < g_levels.size(); }
inline int current() { return g_at < g_levels.size() ? g_levels[g_at] : 0; }

inline std::string g_levelDir;
inline bool g_levelDirChecked = false;

inline std::string g_planDir;

inline std::string g_cfgDir;

}

inline bool g_forceCleanStart = false;

inline bool botDriving() { return g_started; }

inline bool g_botAttempt = false;
inline long long g_heldFromPc = 0;
inline bool recordsHeld() { return g_started || g_botAttempt; }

inline bool progressBlockActive() { return recordsHeld() && g_cfg.progressBlock; }

#ifdef GDSOLVER_TEST_INSTRUMENTS
inline constexpr bool kTestInstruments = true;
#else
inline constexpr bool kTestInstruments = false;
#endif

inline int g_netCatchTestOnly = 0;

inline bool g_netTraceTestOnly = false;

inline bool g_deathTestTestOnly = false;

inline int g_heapPhaseTestOnly = 0;

inline bool g_phaseFileTestOnly = false;

inline bool netBlockActive() { return g_netCatchTestOnly == 1 || (recordsHeld() && g_cfg.netBlock); }

inline bool g_quitDriving = false;

inline bool g_quitProgress = false;
inline bool timeBlockActive() { return progressBlockActive() || g_quitProgress; }

inline long long g_blockedAch = 0, g_blockedStat = 0, g_blockedCoin = 0;

inline long long g_blockedProgress = 0;

inline long long g_blockedSend = 0, g_blockedSave = 0;

inline long long g_rolloverSkipped = 0;

struct LevelProgress {
    int attempts = -1, jumps = -1, clicks = -1;
    int normalPercent = -1, practicePercent = -1;
    int newNormalPercent2 = -1, orbCompletion = -1;

    int practiceAttempts = -1;
    bool valid = false;
};

inline LevelProgress sampleProgress(GJGameLevel* lv) {
    LevelProgress p;
    if (!lv) return p;
    p.attempts = lv->m_attempts.value();
    p.jumps = lv->m_jumps.value();
    p.clicks = lv->m_clicks.value();
    p.normalPercent = lv->m_normalPercent.value();
    p.practicePercent = lv->m_practicePercent;
    p.newNormalPercent2 = lv->m_newNormalPercent2.value();
    p.orbCompletion = lv->m_orbCompletion.value();
#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22090
    p.practiceAttempts = *reinterpret_cast<const int*>(reinterpret_cast<const char*>(lv) + gdoff::kLevelPracticeAttempts);
#elif GEODE_COMP_GD_VERSION >= 22090
    p.practiceAttempts = lv->m_practiceAttempts;
#endif
    p.valid = true;
    return p;
}

inline std::string progressDiff(const LevelProgress& a, const LevelProgress& b) {
    if (!a.valid || !b.valid) return "unavailable";
    std::string s;
    auto one = [&](const char* name, int x, int y) {
        if (x != y) s += std::string(s.empty() ? "" : " ") + name + "="
                       + std::to_string(x) + "->" + std::to_string(y);
    };
    one("attempts", a.attempts, b.attempts);
    one("jumps", a.jumps, b.jumps);
    one("clicks", a.clicks, b.clicks);
    one("normal%", a.normalPercent, b.normalPercent);
    one("practice%", a.practicePercent, b.practicePercent);
    one("newNormal%2", a.newNormalPercent2, b.newNormalPercent2);
    one("orbs", a.orbCompletion, b.orbCompletion);
    one("practiceAttempts", a.practiceAttempts, b.practiceAttempts);
    return s.empty() ? "none" : s;
}

inline LevelProgress g_progressAtStart;
inline GJGameLevel* g_progressLevel = nullptr;

inline long long g_progressRestores = 0;

inline void restoreProgress() {
    if (!progressBlockActive()) return;
    if (!g_progressLevel || !g_progressAtStart.valid) return;
    const LevelProgress now = sampleProgress(g_progressLevel);
    if (!now.valid) return;
    const LevelProgress& w = g_progressAtStart;
    if (now.attempts == w.attempts && now.jumps == w.jumps && now.clicks == w.clicks
        && now.normalPercent == w.normalPercent && now.practicePercent == w.practicePercent
        && now.newNormalPercent2 == w.newNormalPercent2
        && now.orbCompletion == w.orbCompletion
        && now.practiceAttempts == w.practiceAttempts)
        return;
    ++g_progressRestores;
    g_progressLevel->m_attempts = w.attempts;
    g_progressLevel->m_jumps = w.jumps;
    g_progressLevel->m_clicks = w.clicks;
    g_progressLevel->m_normalPercent = w.normalPercent;
    g_progressLevel->m_practicePercent = w.practicePercent;
    g_progressLevel->m_newNormalPercent2 = w.newNormalPercent2;
    g_progressLevel->m_orbCompletion = w.orbCompletion;
#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22090
    if (w.practiceAttempts >= 0)
        *reinterpret_cast<int*>(reinterpret_cast<char*>(g_progressLevel) + gdoff::kLevelPracticeAttempts) = w.practiceAttempts;
#elif GEODE_COMP_GD_VERSION >= 22090
    if (w.practiceAttempts >= 0) g_progressLevel->m_practiceAttempts = w.practiceAttempts;
#endif
}

inline long long g_bgBlocked = 0, g_resignBlocked = 0;
inline int g_attempt = 0;

inline long long g_attemptSerial = 0;
inline size_t g_nextInput = 0;

inline size_t g_nextInputAtStart = 0;
inline bool g_attemptFed = false;
inline long long g_frame = 0;
inline int g_traceLines = 0;
inline int g_finishedAttempts = 0;
inline bool g_sessionOver = false;

inline bool sessionRunning() { return g_started && !g_sessionOver; }

inline bool workerInputGate() { return g_cfg.blockInput && g_cfg.enabled && !g_sessionOver && workerTag() != "local"; }

inline void workerEventLine(const std::string& text) {
    const std::string d = g_dataDirStorage;
    const auto p = d.find("worker-");
    if (p == std::string::npos) return;
    const auto e = d.find_first_of("/\\", p);
    const std::string path = d.substr(0, e == std::string::npos ? d.size() : e) + "/worker_events.log";
    std::error_code ec;
    if (std::filesystem::exists(path, ec) && std::filesystem::file_size(path, ec) > (4u << 20))
        std::filesystem::rename(path, d.substr(0, e == std::string::npos ? d.size() : e) + "/worker_events.old", ec);
    const std::time_t now = std::time(nullptr);
    std::tm tmv{};
#ifdef GEODE_IS_WINDOWS
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    char ts[32];
    std::strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tmv);
    std::ofstream f(path, std::ios::app);
    if (f) f << ts << " level=" << g_cfg.levelId << " " << text << "\n";
}
inline bool g_attemptEndLogged = true;
inline long long g_attemptLogLines = 0;
inline void logAttemptEnd(int attempt, const char* how, long long tick, float x, float y, const char* extra) {
    if (workerTag() == "local") return;
    g_attemptEndLogged = true;
    if (++g_attemptLogLines > 1000 && g_attemptLogLines % 50) return;
    const std::string line = fmt::format("attempt {}: {} at tick {} x={:.1f} y={:.1f}{}", attempt, how, tick, x, y, extra);
    log::info("{}", line);
    workerEventLine(line);
}

inline cocos2d::CCRect peekObjectRect(GameObject* o) {
#if GEODE_COMP_GD_VERSION >= 22090
    if (!o->m_isObjectRectDirty) return o->m_objectRect;
    OBB2D* obb = o->m_orientedBox;
    unsigned char savedObb[sizeof(OBB2D)];
    if (obb) std::memcpy(savedObb, static_cast<void*>(obb), sizeof savedObb);
    const cocos2d::CCRect savedRect = o->m_objectRect;
    const bool savedRectDirty = o->m_isObjectRectDirty, savedObbDirty = o->m_isOrientedBoxDirty;
    const cocos2d::CCRect r = o->getObjectRect();
    o->m_objectRect = savedRect;
    o->m_isObjectRectDirty = savedRectDirty;
    o->m_isOrientedBoxDirty = savedObbDirty;
    if (obb) std::memcpy(static_cast<void*>(obb), savedObb, sizeof savedObb);
    return r;
#else
    return o->getObjectRect();
#endif
}

inline bool peekOrientedBoxCorners(GameObject* o, std::array<cocos2d::CCPoint, 4>& corners) {
#if GEODE_COMP_GD_VERSION >= 22090
    OBB2D* obb = o->m_orientedBox;
    unsigned char savedObb[sizeof(OBB2D)];
    if (obb) std::memcpy(savedObb, static_cast<void*>(obb), sizeof savedObb);
    const cocos2d::CCRect savedRect = o->m_objectRect;
    const bool savedRectDirty = o->m_isObjectRectDirty, savedObbDirty = o->m_isOrientedBoxDirty;
    OBB2D* got = o->getOrientedBox();
    const bool ok = got != nullptr;
    if (ok) corners = got->m_corners;
    o->m_objectRect = savedRect;
    o->m_isObjectRectDirty = savedRectDirty;
    o->m_isOrientedBoxDirty = savedObbDirty;
    if (obb) std::memcpy(static_cast<void*>(obb), savedObb, sizeof savedObb);
    return ok;
#else
    OBB2D* got = o->getOrientedBox();
    if (!got) return false;
    corners = got->m_corners;
    return true;
#endif
}
inline int g_workerInputDropped = 0;
inline void noteWorkerInputDrop(const char* what) {
    if (++g_workerInputDropped > 20) return;
    const std::string line = fmt::format("input: dropped {} (worker {}, the plan is driving; {} so far)", what, workerTag(), g_workerInputDropped);
    log::info("{}", line);
    workerEventLine(line);
}
inline bool saveBlockActive() { return (sessionRunning() || g_quitDriving) && g_cfg.saveBlock; }
inline size_t g_nextToggle = 0;
inline bool g_injecting = false;

inline bool g_btnDown = false;
inline bool g_btnDown2 = false;
inline std::chrono::steady_clock::time_point g_attemptStart;

namespace cpflight { struct Rec; }
namespace takeover {
inline bool armed() { return g_cfg.takeoverAt >= 0 || g_cfg.takeoverX > 0.f || g_cfg.takeoverKey; }

inline bool keyOnly() { return g_cfg.takeoverKey && g_cfg.takeoverAt < 0 && g_cfg.takeoverX <= 0.f; }
inline bool g_live = false;
inline bool g_fromSolve = false;
inline bool g_takeNow = false;

inline bool g_done = false;
inline bool g_restoring = false;
inline bool g_restorePending = false;
inline bool g_waiting = false;
inline std::chrono::steady_clock::time_point g_waitUntil{};

struct Cp {
    std::shared_ptr<cpflight::Rec> rec;
    std::vector<InputCmd> before;
    long long tick = -1;
    float x = 0.f, y = 0.f, vy = 0.f;
    int n = 0;
    int dumpAttempt = 0;
    int parent = 0;
    const char* source = "";

    const void* gdSrc = nullptr;
};
enum class TakeKind { Start, Now, Pending };
inline std::vector<Cp> g_cps;
inline int g_from = 0;
inline int g_nextN = 0;
inline bool g_cpWanted = false;

inline const void* g_wantedSrc = nullptr;

inline Cp g_pending;
inline bool g_hasPending = false;
inline const void* g_pendingSrc = nullptr;
inline bool g_commitPending = false;
inline long long g_T = -1;
inline std::vector<InputCmd> g_human;

inline std::vector<InputCmd> g_fullInputs;
inline std::vector<ToggleCmd> g_fullToggles;
inline int g_other = 0;
inline int g_attemptNo = 0;
inline int g_deaths = 0, g_restores = 0, g_missed = 0;
inline std::string g_dir;
inline bool g_written = false;
inline std::string g_endWhy;

inline bool approaching() { return armed() && !g_live && !g_done && g_started && !g_sessionOver; }

inline bool personDriving() { return g_live && g_started && !g_sessionOver; }

inline bool ownsLevel() { return armed() && !(keyOnly() && !g_live && !g_done); }

inline bool takesReset() { return g_live && !g_restoring && g_started && !g_sessionOver; }

inline bool stopsBatch() { return g_live && g_waiting; }
inline void resetState() {
    g_fromSolve = false;
    g_live = g_done = g_restoring = g_restorePending = g_waiting = g_cpWanted = g_takeNow = false;
    g_T = -1;
    g_cps.clear();
    g_pending = Cp{};
    g_hasPending = g_commitPending = false;
    g_pendingSrc = nullptr;
    g_wantedSrc = nullptr;
    g_from = g_nextN = 0;
    g_human.clear();
    g_other = g_attemptNo = g_deaths = g_restores = g_missed = 0;
    g_dir.clear();
    g_written = false;
    g_endWhy.clear();
}

inline void endByKey();
inline void keyPressed();
inline void takeNow(const char* by);
inline bool resetByReplayKey();
inline void dropGdCheckpoints(PlayLayer* pl);
}

inline bool g_paused = false;

inline bool g_serveMode = false;

inline bool g_dpSolving = false;

inline bool g_secSearching = false;
inline bool solvingNow() { return botDriving() && (g_serveMode || g_dpSolving || g_secSearching); }

inline bool solveSession() { return botDriving() && (g_serveMode || g_cfg.dpSolve); }

inline bool g_dpShowSolution = false;

inline bool showingSolve() { return solveSession() && !g_dpShowSolution; }
inline bool g_serveWait = false;
inline bool g_serveReset = false;

inline bool g_serveRearm = false;

inline bool g_switchPending = false;

inline int g_hudIter = 0;

inline int g_hudFixups = 0, g_hudFixupCap = 0;
inline float g_hudVerifiedX = 0.f, g_hudAnchorX = 0.f;
inline long long g_hudAnchorT = 0;
inline std::string g_hudPhase;

inline float g_clearMargin = 400.f;

inline float g_pauseAtX = 0.f;

inline bool g_pauseAtXFired = false;

inline bool g_stallResetPending = false;

inline AttemptVerdict g_verdict;

inline bool g_prevAttemptWasZombie = false;

inline int g_lastBatchCalls = 0;

inline bool g_hudOn = true;

inline bool g_renderOff = false;

inline bool g_overlayHidden = false;

inline bool solvingNow();

constexpr float WATCH_SPEEDS[] = { 0.1f, 0.25f, 0.5f, 1.f, 2.f, 4.f, 8.f, 16.f };
constexpr int WATCH_SPEED_N = (int)(sizeof(WATCH_SPEEDS) / sizeof(WATCH_SPEEDS[0]));
constexpr int WATCH_SPEED_1X = 3;
constexpr int WATCH_SPEED_8X = 6;
constexpr float WATCH_SPEED_MAX = WATCH_SPEEDS[WATCH_SPEED_N - 1];
inline int g_watchIdx = WATCH_SPEED_1X;
inline float g_watchSpeed = 1.f;

inline void watchSpeedStep(int dir) {
    int n = g_watchIdx + dir;
    if (n < 0) n = 0;
    if (n > WATCH_SPEED_N - 1) n = WATCH_SPEED_N - 1;
    g_watchIdx = n;
    g_watchSpeed = WATCH_SPEEDS[n];
}
inline void watchSpeedSet(int idx) {
    if (idx < 0) idx = 0;
    if (idx > WATCH_SPEED_N - 1) idx = WATCH_SPEED_N - 1;
    g_watchIdx = idx;
    g_watchSpeed = WATCH_SPEEDS[idx];
}

inline float g_slowmo = 1.f;

inline float g_vtime = -1.f;
inline bool g_camRand = true;

inline bool g_vtScale = true;

inline bool g_stopFollowers = true;

inline int g_replayStep = 0;
inline float g_replayStepDiagDt = 0.f;
inline int g_replayStepCfg = -1;
inline long long g_nodeDbg0 = 0, g_nodeDbg1 = -1;
inline long long g_rotDbg0 = 0, g_rotDbg1 = -1;

inline bool g_visRefresh = false;

inline bool g_visRefreshOn = false;

inline bool g_visResetPending = false;

inline bool g_endzoneBurn = false;
inline std::chrono::steady_clock::time_point g_endzoneStart;

inline bool g_endzoneBurnOn = true;

inline std::chrono::steady_clock::time_point g_endzoneLockStart;

constexpr double ENDZONE_BURN_AFTER_SEC = 3.0;

constexpr float kEndFastScale = 120.f;

constexpr double ENDZONE_KILL_AFTER_SEC = 10.0;

inline bool g_syncProbe = false;

inline bool g_endProf = false;

inline bool g_trigTrace = false;

inline std::vector<std::string> g_cfgRemoved;

inline long long g_pressT0 = 0, g_pressT1 = -1;

inline long long g_stickT0 = 0, g_stickT1 = -1;
inline bool g_inPostCollP1 = false;

inline bool g_rngFresh = false;

inline bool g_rngSeedSet = false;
inline long long g_rngSeedEE0 = 0, g_rngSeedEF8 = 0;

inline bool g_rngFix = true;
constexpr long long kRngFixEE0 = 2531011, kRngFixEF8 = 0;

constexpr long long kRngFixE90 = 0;
constexpr size_t kRandomSeedOff = gdoff::kLayerRandomSeed;
inline long long g_rngDrawnInReset = 0;

inline long long g_rngEarlySeed = kRngEarlySeed;
inline bool g_inResetLevel = false;
inline void* g_resetLayer = nullptr;
inline bool g_rngEarlyPinned = false;
inline long long g_rngEarlyPins = 0, g_rngEarlyMissed = 0;
struct RngResetScope {
    RngResetScope(void* layer) { g_inResetLevel = true; g_resetLayer = layer; g_rngEarlyPinned = false; }
    ~RngResetScope() { g_inResetLevel = false; g_resetLayer = nullptr; }
};
inline void rngFixEarly() {
    if (!g_inResetLevel || g_rngEarlyPinned || g_rngEarlySeed == 0 || !g_rngFix || !g_resetLayer || !botDriving()) return;
    auto* base = reinterpret_cast<unsigned char*>(geode::base::get());
    auto& seed = *reinterpret_cast<long long*>(base + gdoff::kSeedTriggerRva);
    auto& kept = *reinterpret_cast<long long*>(reinterpret_cast<char*>(g_resetLayer) + kRandomSeedOff);
    seed = g_rngEarlySeed;
    kept = g_rngEarlySeed;
    g_rngEarlyPinned = true;
    ++g_rngEarlyPins;
}
inline void rngFixAfterReset(void* layer) {
    if (!botDriving() || !g_rngFix || !layer) return;
    if (g_rngEarlyPinned) g_rngEarlyPinned = false;
    else if (g_rngEarlySeed != 0) ++g_rngEarlyMissed;
    auto* base = reinterpret_cast<unsigned char*>(geode::base::get());
    auto& seed = *reinterpret_cast<long long*>(base + gdoff::kSeedTriggerRva);
    auto& kept = *reinterpret_cast<long long*>(reinterpret_cast<char*>(layer) + kRandomSeedOff);
    if (seed != kept) ++g_rngDrawnInReset;
    seed = kRngFixE90;
    kept = kRngFixE90;
}
inline void rngFixApply() {
    if (!botDriving() || !(g_rngFix || g_rngSeedSet)) return;
    auto* base = reinterpret_cast<unsigned char*>(geode::base::get());
    *reinterpret_cast<long long*>(base + gdoff::kSeedVarIndexRva) =
        g_rngSeedSet ? g_rngSeedEE0 : kRngFixEE0;
    *reinterpret_cast<long long*>(base + gdoff::kSeedVarTableRva) =
        g_rngSeedSet ? g_rngSeedEF8 : kRngFixEF8;
}

inline bool g_attemptOne = false;

inline long long g_attemptCount = -1;

inline bool g_attemptAuto = true;
inline long long g_attemptAutoCount = -1;

inline bool g_attemptAutoKeeps = false;

inline int g_attemptPrelude = 0;
inline int g_attemptPreludeCfg = 0;

inline bool g_attemptPreludeAuto = true;
inline bool g_preludeAutoOn = false;
inline bool g_preludeWatchDone = false;
inline int g_preludeTinyDeaths = 0;
inline bool g_preludeHave = false;
inline std::vector<std::pair<int, int>> g_preludeKept;
inline long long g_preludeRestores = 0;
inline long long g_attemptReadsPinned = 0;
inline long long g_attemptReadsSeen = 0;
inline long long g_persistTransfersSkipped = 0;

inline bool g_itemLog = false;
inline long long g_itemLogLines = 0;
inline bool attemptPinActive() { return botDriving() && (g_attemptOne || g_attemptAutoKeeps); }
inline long long g_areaT0 = 0, g_areaT1 = -1;
inline std::vector<int> g_areaUids;
inline std::vector<GameObject*> g_areaObjs;
inline cocos2d::CCArray* g_areaArr = nullptr;

inline long long g_slopeT0 = 0, g_slopeT1 = -1;

inline int g_lagMs = 0;

inline long long g_lagAtTick = -1;
inline bool g_lagFired = false;

inline long long g_visitSkips = 0;
inline long long g_visitDraws = 0;
inline long long g_pcCalls = 0;

inline const void* g_resetMarkLayer = nullptr;
inline long long g_resetMarkPc = -1;
inline long long g_resetsSkipped = 0;

inline bool g_watchPurge = true;

inline bool g_endPurge = false;

inline bool g_deathFx = false;
inline long long g_deathFxSkipped = 0;

inline long long g_soundWhileSolving = 0;

inline long long g_soundBlockedWhileSolving = 0;

inline long long g_secSongSeeksSkipped = 0;

inline long long g_silenceReasserts = 0;

inline double g_retryAfterSec = 0.0;
inline bool g_retryDone = false;
inline int g_stepTicks = 0;

inline void writeResult(const std::string& text, bool truncate = false);

struct ActionManagerTick : cocos2d::CCActionManager {
    using cocos2d::CCActionManager::update;
};

inline void notifyActionsPurged();

inline void purgeDanglingActions() {
    if (auto* d = cocos2d::CCDirector::sharedDirector())
        if (auto* am = d->getActionManager()) am->removeAllActions();

    notifyActionsPurged();
}

}

#include "mod/phase.hpp"
