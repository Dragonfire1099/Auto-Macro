#pragma once
#include <cstdlib>
#include <atomic>
#include "dp/modifiers.hpp"
#include <cstdarg>
#include <cstdio>
#include <map>
#include <vector>
#include <mutex>
#include <string>
#include <unordered_set>

namespace dp {

struct ListOnce {
    bool full = false;
    std::mutex m;
    std::unordered_set<uint64_t> seen;
    std::map<std::string, long long> held;
    long long heldAll = 0;
    std::string part;
};
inline ListOnce g_listOnce;
inline void lputs(const char* s, size_t n) {
    if (g_listOnce.full) { std::fwrite(s, 1, n, stdout); return; }
    std::lock_guard<std::mutex> lk(g_listOnce.m);
    ListOnce& L = g_listOnce;
    size_t i = 0;
    while (i < n) {
        size_t e = i;
        while (e < n && s[e] != '\n') ++e;
        if (e == n) { L.part.append(s + i, n - i); break; }
        const char* line = s + i; size_t len = e + 1 - i;
        if (!L.part.empty()) { L.part.append(line, len); line = L.part.data(); len = L.part.size(); }
        uint64_t h = 1469598103934665603ULL;
        for (size_t k = 0; k < len; ++k) { h ^= (unsigned char)line[k]; h *= 1099511628211ULL; }
        if (L.seen.size() > 4000000) L.seen.clear();
        if (L.seen.insert(h).second) std::fwrite(line, 1, len, stdout);
        else {
            size_t a = 0; while (a < len && (line[a] == ' ' || line[a] == '\t')) ++a;
            size_t b = a; while (b < len && line[b] != ':' && line[b] != ' ' && line[b] != '\n' && b - a < 24) ++b;
            ++L.held[std::string(line + a, b - a)];
            ++L.heldAll;
        }
        L.part.clear();
        i = e + 1;
    }
}
inline int lprintf(const char* fmt, ...) {
    char sb[2048];
    std::string big;
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsnprintf(sb, sizeof sb, fmt, ap);
    va_end(ap);
    if (n <= 0) return n;
    const char* text = sb;
    if ((size_t)n >= sizeof sb) {
        big.resize((size_t)n + 1);
        va_start(ap, fmt);
        std::vsnprintf(&big[0], big.size(), fmt, ap);
        va_end(ap);
        text = big.c_str();
    }
    lputs(text, (size_t)n);
    return n;
}
inline void lprintfNote() {
    std::lock_guard<std::mutex> lk(g_listOnce.m);
    ListOnce& L = g_listOnce;
    if (!L.part.empty()) { std::fwrite(L.part.data(), 1, L.part.size(), stdout); L.part.clear(); }
    if (!L.heldAll) return;
    std::string s;
    for (const auto& kv : L.held) { s += ' '; s += kv.first; s += ' '; s += std::to_string(kv.second); }
    std::printf("listonce: %lld lines of the load's listings were printed by an earlier call of this process and are not repeated (--listfull prints them):%s\n", L.heldAll, s.c_str());
    L.held.clear();
    L.heldAll = 0;
}

constexpr double kFloorY = 105.0;

constexpr double kGroundY = kFloorY - 15.0;
constexpr double kCubeHalf = 15.0;

constexpr double kMiniHalf = 9.0;

constexpr double kMiniImpulse = 0.800;
constexpr int kRobotHoverTicks = 67;

inline bool g_inRecon = false;
inline long long g_dieRecon = 0;

inline std::vector<std::pair<const char*, long long>> g_dieReconWhy;

inline long long g_resimDead = 0;

inline bool g_vetoPhys = false;
constexpr int kResimLadderMax = 4;
constexpr long long kResimLadderRungs[] = {6, 24, 96, 240};

inline bool g_resimLadderPartial = false;

inline long long g_resimLadderBound = 1500;

inline bool g_resimLadderSpread0 = false;

inline bool g_resimLadderHold = false;

inline constexpr int kNoCollideId = 1910;

inline bool g_verdictInfo = false;
inline float g_resimPX = 0.f;

inline const char* g_resimWhy = nullptr;

inline long long g_trigDbgT = -1;

inline long long g_coinDbgT = -1;

inline unsigned char g_coinSaid[8] = {0, 0, 0, 0, 0, 0, 0, 0};

inline unsigned char g_itemSaid[16] = {};

inline double g_coinNearDy[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
inline double g_coinNearX[8] = {};
inline double g_coinNearY[8] = {};
inline long long g_coinNearT[8] = {};

inline long long g_coinSeen[8] = {};
inline double g_coinProbeMaxX = -1e18;

inline long long g_gfireGroups = 0;
inline long long g_gfireSpread = 0;
inline long long g_gfireSum = 0;
inline int g_gfireMax = 0;
inline int g_resimUid = -1;
inline float g_resimObjX = 0.f, g_resimObjY = 0.f;
inline TouchMask g_resimTrig{};

inline int g_resimFrame = -1;
inline long long g_resimTicks = 0;
inline int g_resimFirst = -1;
inline int g_resimLast = -1;
inline void noteReconDeath(const char* why) {
    ++g_dieRecon;
    for (auto& e : g_dieReconWhy)
        if (e.first == why || (e.first && why && !std::strcmp(e.first, why))) {
            ++e.second;
            return;
        }
    g_dieReconWhy.emplace_back(why, 1LL);
}

inline int g_hazDbgUid = -1;

inline bool g_gravToggle = true;

inline bool g_teleportTrig = true;

inline bool g_wideScan = true;
constexpr double kWideScanHw = 40.0;

inline double g_startP2dx = 0.0;

inline bool g_tpPush = true;
inline constexpr int kRecEndExtendTicks = 2;

inline bool g_touchOwnOff = true;

inline bool g_touchVisited = false;

inline const bool g_groupCensus = std::getenv("DP_GROUPCENSUS") != nullptr;
inline bool g_noStepMemo = true;

inline bool g_preShare = true;

inline bool g_worldMerge = true;
inline bool g_worldMergeCheck = false;

inline bool g_prevOwn = false;

inline bool g_replayKeep = true, g_replayKeepCheck = false;
inline long long g_ladderSerial = 0, g_ladderSerials = 0;

inline bool g_supView = false;
inline bool g_groupPar = true;

inline bool g_padRotSup = false;

inline bool g_portalRotSup = false;

inline bool g_rotSpawnTouch = false;

inline bool g_orbRotSup = false;

inline bool g_supplyRings = false;

inline bool g_recCollChain = false;

inline bool g_orbChainOnRec = false;

inline bool g_behindOrb = false;
inline bool g_groupParCheck = false;
inline bool g_groupParBreak = false;

inline const bool g_wmNoCam = std::getenv("DP_WMNOCAM") != nullptr;

inline const bool g_wmNoEvg = std::getenv("DP_WMNOEVG") != nullptr;
inline int g_nanSlopeDropped = 0;

inline bool g_noColOneWay = true;

inline bool g_noColStatic = true;

inline bool g_rotBoost = true;

inline bool g_capHoldClass = false;

inline bool g_capBoxClass = false;

inline bool g_ringChainHop = false;

inline bool g_tpRotKeepX = false;

inline bool g_capHoldPair = false;

inline uint32_t g_shadowStepModes = 0;
inline bool g_shadowSupply = true;

inline bool g_supSizePastRec = false;
inline std::atomic<long long> g_supSizePastRecPlaced{0};

inline bool g_bigSecFrame = false;

inline bool g_tapMoverOn = true;
inline std::unordered_set<int> g_tapRandomUids;

inline bool g_tslGroupSig = true;

inline bool g_shadowLoadCache = true;

inline bool g_tslKeepLayers = true;
inline unsigned long long g_groupLayersGen = 0;

inline bool g_hazRandomUnknown = false;

inline bool g_recLeadsMove = true;

inline bool g_anchorToggleMove = true;
inline int g_anchorTogN = 0;
inline bool g_anchorTogCount = false;
inline std::unordered_set<int> g_hazRandomUids;
inline std::atomic<long long> g_hazRandomSkipped{0};
inline int g_shadowAreaYUid = -1;
inline bool shadowAreaYWants(int uid, int type) { return g_shadowAreaYUid == -2 ? type == 2 : (g_shadowAreaYUid >= 0 && uid == g_shadowAreaYUid); }
struct AreaYStats {
    std::atomic<long long> calls{0};
    std::atomic<long long> placed{0};
    std::atomic<long long> moved{0};
    std::atomic<long long> ctlSameY{0};
    std::atomic<long long> ctlSame0{0};
    std::atomic<long long> ctlNeither{0};
    std::atomic<long long> ns{0};
    void reset() { calls = 0; placed = 0; moved = 0; ctlSameY = 0; ctlSame0 = 0; ctlNeither = 0; ns = 0; }
};
inline AreaYStats g_areaYStats;

inline bool g_shadowSpiderJump = false;

inline bool g_shadowDual = true;

inline bool g_ballStakeSeed = false;

inline bool g_fixKillWorld = false;

inline bool g_rotQ64 = true;

inline bool g_touchReArm = true;

inline bool g_traceHold = false;

inline bool g_sameTickEdge = false;

inline bool g_tapTrialShRing = false;

inline bool g_slopeOffLag = false;

inline thread_local bool t_sameTickRefreshNow = false;

inline bool g_hsShadow = true;

inline bool g_ringSlots = true;

inline bool g_ringSlotsKey = true;

inline bool g_holdRecBox = true;

inline bool g_hsMergeAudit = false;
inline std::atomic<long long> g_hsMergeDropped{0}, g_hsMergeDroppedDistinct{0}, g_hsMergeReplaced{0}, g_hsMergeReplacedDistinct{0}, g_hsMergeStored{0};
inline int g_hsP22 = 1;

inline int g_spawnBySource = -1;

inline bool g_traceContact = false;

inline bool g_partialByX = false;

inline bool g_partialPhys = false;

inline bool g_skyPrune = false;

inline bool g_ladderByX = false;

inline bool g_ladderLevelCache = false;

inline bool g_shadowColDerive = false;

inline bool g_shadowSDiff = false;

inline double g_shadowSeedTol = 0.01;

inline std::string g_shadowColDumpPath;

inline std::string g_shadowQuietDumpPath;

inline bool g_shadowRotBook = false;
inline thread_local bool t_rotBookOn = false;
inline thread_local uint64_t t_rotBookBits = 0;

inline bool g_spinSeed = false;
inline bool g_seedSpinKnown = false;
inline int g_seedSpin = 0;
inline long long g_seedSpinT = -1;
inline long long g_seedHistT0 = -1;

inline bool g_seedGmod2Known = false;
inline int g_seedGmod2Milli = -1;
inline double g_seedGmod2X = 0.0;

inline bool g_seedSlope2 = false;

inline bool g_shadowDashAge = false;

inline bool g_noPlaceFormula = true;

inline bool g_xlockCover = true;

inline bool g_camBoundCover = false;

inline bool g_p2GravBoth = true;

inline bool g_dualGravTouch = false;

inline std::vector<long long> g_dynPosDumpT;

inline double g_obbDumpLo = 0.0, g_obbDumpHi = -1.0;

inline bool g_scaledObb = false;

inline bool g_ringLiveSize = true;

inline bool g_shadowRingObb = false;

inline bool g_shadowAreaXy0 = false;

inline bool g_shadowFollowTrig = true;

inline bool g_shadowRandom = false;

inline bool g_shadowParticleNoDraw = false;

inline bool g_shadowRingRefire = true;

inline bool g_supplyOnRec = true;

inline bool g_touchPlayerObb = true;

inline bool g_tpTouchObb = false;

inline bool g_tapNarrowGate = false;

inline bool g_touchQuiet = false;

inline bool g_supplyCentre = false;

inline bool g_shadowTimeCover = false;

inline bool g_shadowCamFire = false;
inline bool g_seedDashAgeKnown = false;
inline int g_seedDashAge = -1;
inline long long g_seedDashAgeT = -1;

inline int g_seedUnderUid = -1;
inline long long g_seedUnderT = -1;

inline int g_seedUnderUid2 = -1;
inline long long g_seedUnderT2 = -1;
inline std::vector<std::pair<int, int>> g_shGpUid;
inline int g_startP2Left = 0;

inline int g_startRHover2 = 0;

inline bool padPlayerRotMode(uint8_t mode) {
    return mode == 0 || mode == 1 || mode == 4;
}

constexpr double kSpiderGScale = 0.6;
constexpr double kSpiderHalf = 13.5;
constexpr double kSpiderHalfMini = 8.1;

constexpr double kSpiderSearchHalfX = 14.5;
constexpr double kSpiderSearchHalfXMini = 8.7;

constexpr double kWaveClamp = 10.0;
constexpr double kWaveClampMini = 6.0;

constexpr int kFlipGraceTicks = 25;

constexpr int kSpiderJumpGraceTicks = 10;
inline int spiderJumpGraceTicks() {
    return kSpiderJumpGraceTicks + 1;
}

constexpr int kArmTicks = 2;
constexpr double kWaveHalf = 5.0;

constexpr double kWaveHalfMini = 2.0;

constexpr double kWaveHazHalfMini = 3.0;

constexpr double kWaveContactHalfMini = 3.0;

constexpr double kMiniContactHalf = 7.5;
constexpr double kRadToDeg = 57.29577951308232;

constexpr double kWaveSlopeDxR = 3.072;
constexpr double kWaveSlopeDxL = 4.068;
constexpr double kWaveSlopeDy = 4.0;

constexpr double kWaveSlopeMiniScale = 0.700;
constexpr double kWaveSlopeDxRMini = kWaveSlopeDxR * kWaveSlopeMiniScale;
constexpr double kWaveSlopeDxLMini = kWaveSlopeDxL * kWaveSlopeMiniScale;
constexpr double kWaveSlopeDyMini = kWaveSlopeDy * kWaveSlopeMiniScale;
constexpr double kShipHalf = 15.0;

constexpr double kHazHalf = 15.0;
constexpr double kHazMargin = 0.0;
inline bool objLocksX(int id) {
    switch (id) {
    case 22: case 23: case 24: case 25: case 26: case 27: case 28: case 29: case 30: case 31:
    case 32: case 33: case 34: case 55: case 56: case 57: case 58: case 59: case 105:
    case 200: case 201: case 202: case 203: case 744: case 899: case 900: case 901: case 915:
    case 1006: case 1007: case 1049: case 1268: case 1334: case 1346: case 1347: case 1616:
    case 1812: case 1814: case 1815: case 1912: case 1913: case 1914: case 1915: case 1916:
    case 1917: case 1934: case 1935: case 2015: case 2062: case 2067: case 2068: case 2900:
    case 2901: case 2925: case 2999: case 3023: case 3024: case 3029: case 3030: case 3031:
    case 3602: case 3603: case 3604: case 3605: case 3606: case 3607: case 3608: case 3609:
    case 3612: case 3613: case 3640: case 3660: case 3661: case 3662:
        return true;
    default:
        return id >= 3006 && id <= 3021;
    }
}

inline double kLandTol = 10.0;

inline bool g_shadowRotProbe = false;

inline bool g_layerXStat = false;
struct LayerXStat {
    struct Row { double x; float dx; int frame, rev; bool trig; double spread; };
    std::vector<Row> rows;
    long long lastT = -1, layers = 0, multiGroup = 0, multiX = 0, spreadLayers = 0, byDx = 0, byFrameRev = 0, byTrig = 0, groups = 0;
    double maxSpread = 0.0;
    long long distinctSum = 0, distinctMax = 0;
    std::vector<long long> multiXat;
    void flush() {
        if (rows.empty()) return;
        ++layers; groups += (long long)rows.size();
        if (rows.size() > 1) ++multiGroup;
        bool mx = false, dx = false, fr = false, tr = false, sp = false;
        for (size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].spread > 1e-3) sp = true;
            if (rows[i].spread > maxSpread) maxSpread = rows[i].spread;
            for (size_t j = i + 1; j < rows.size(); ++j)
                if (std::fabs(rows[i].x - rows[j].x) > 1e-3) {
                    mx = true;
                    if (rows[i].dx != rows[j].dx) dx = true;
                    if (rows[i].frame != rows[j].frame || rows[i].rev != rows[j].rev) fr = true;
                    if (rows[i].trig != rows[j].trig) tr = true;
                }
        }
        if (sp) ++spreadLayers;
        {
            std::vector<double> xs;
            for (const Row& r : rows) xs.push_back(r.x);
            std::sort(xs.begin(), xs.end());
            long long d = 0;
            for (size_t i = 0; i < xs.size(); ++i) if (i == 0 || xs[i] - xs[i - 1] > 1e-3) ++d;
            distinctSum += d;
            if (d > distinctMax) distinctMax = d;
        }
        if (mx) { ++multiX; if (dx) ++byDx; if (fr) ++byFrameRev; if (tr) ++byTrig; if (multiXat.size() < 8) multiXat.push_back(lastT); }
        rows.clear();
        if (layers % 1000 == 0) print();
    }
    void add(long long t, double x, float dx, int frame, int rev, bool trig, double spread) {
        if (t != lastT) { flush(); lastT = t; }
        rows.push_back({x, dx, frame, rev, trig, spread});
    }
    void print() {
        if (!layers) return;
        std::printf("layerxstat: layers %lld groups %lld multigroup-layers %lld multiX-layers %lld (dx %lld frame/rev %lld trig %lld) spread>1e-3 layers %lld max spread %.4f distinctX/layer mean %.2f max %lld first multiX ticks:", layers, groups, multiGroup, multiX, byDx, byFrameRev, byTrig, spreadLayers, maxSpread, (double)distinctSum / (double)layers, distinctMax);
        for (long long t : multiXat) std::printf(" %lld", t);
        std::printf("\n");
        std::fflush(stdout);
    }
    ~LayerXStat() { flush(); print(); }
};
inline LayerXStat g_layerXStatData;

inline double kStickGap = 4.034;

inline double kRotPerpWin = 150.0;
inline double kStepDepth = 3.15;

inline bool g_coinRoute = false;

inline bool g_worldGates = false;

inline bool gatesModelled() { return g_coinRoute || g_worldGates; }

inline double kCoinMargin = 0.0;

inline std::atomic<int> g_countSaid[kTouchBits] = {};

inline int g_coinMaskSeed = 0;

inline int g_coinSkip = 0;

inline std::vector<std::pair<int, int>> g_itemBase;

constexpr double kFlyBandBelow = 165.0;
constexpr double kFlyBandAbove = 135.0;

}
