#pragma once

#include "dp/tickrate.hpp"
#include "dp/fixup.hpp"
#include "dp/shadow_state.hpp"
#include "dp/field_check.hpp"
#include <atomic>

struct TpCensus { std::atomic<long long> pass{0}, event{0}, dist{0}, eventOnly{0}, distOnly{0}; };
inline TpCensus g_tpCensus;

inline std::mutex g_tpExMu;
inline std::vector<std::array<double, 3>> g_tpEx;
#include "dp/selfshadow_dual.hpp"
#include "dp/trigevent_togstate.hpp"
#include "dp/game_event.hpp"

#ifndef _WIN32
#include <unistd.h>
#endif
#include <ctime>
#include <atomic>
#include <cstring>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <map>
#include <mutex>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace dp {

inline bool tpTouchMeets(const TpTouchBox& b, double x, double y, double ph) {
    if (!(std::fabs(x - b.cx) <= b.hw + ph && std::fabs(y - b.cy) <= b.hh + ph)) return false;
    return !b.turned || squareMeetsTurnedBox(x, y, ph, b.cx, b.cy, b.thw, b.thh, b.trot);
}

inline std::string g_shadowSeedFile;
inline thread_local float t_shDt = 0.25f;
inline thread_local double t_shSec = (1.0 / 60.0) / kSubstepsPerFrame;
inline std::atomic<uint64_t> g_shadowGroupGen{0};
struct ShModelDeath { long long n = 0, t = 0; double x = 0, y = 0; int mode = 0, mini = 0; };
inline std::map<std::string, ShModelDeath> g_shModelDeaths;
inline std::string g_shObjPath;

inline uint32_t shadowModesOf(const char* s) {
    static const char* names[8] = {"cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing"};
    uint32_t m = 0;
    std::string a(s);
    size_t p = 0;
    while (p <= a.size()) {
        size_t q = a.find(',', p);
        if (q == std::string::npos) q = a.size();
        const std::string w = a.substr(p, q - p);
        for (int k = 0; k < 8; ++k) if (w == names[k] || w == std::to_string(k)) m |= 1u << k;
        if (w == "all") m = 0xff;
        p = q + 1;
    }
    return m;
}

inline const std::vector<int>& (*g_tpEventsHook)(long long) = nullptr;
inline bool (*g_tpEventsSupplyOnHook)() = nullptr;
inline bool (*g_pcSpawnUidHook)(int) = nullptr;
inline bool g_tpEventsSupplyOn() { return g_tpEventsSupplyOnHook && g_tpEventsSupplyOnHook(); }
inline bool (*g_supBoxPlaceHook)(int uid, double& x, double& y, bool& on) = nullptr;
inline bool (*g_tpEventsModelledHook)(int) = nullptr;

template <class T> inline bool tpSpawnedByShadow(const T& tt) { return tt.spawned && g_tpEventsSupplyOn() && g_tpEventsModelledHook && g_tpEventsModelledHook(tt.uid); }
inline const std::vector<int>& (*g_gravEventsHook)(long long) = nullptr;
struct ShadowFollowStats { std::atomic<long long> checked{0}, planDiff{0}, stateDiff{0}, printed{0}, active{0}, placedObjs{0}, entries{0}, farObjs{0}; };
inline ShadowFollowStats g_shFollow;

struct ShadowDeathNote { long long t = -1; int why = 0, uid = -1; };
inline thread_local ShadowDeathNote g_shDeathNote;
struct ShadowStepStats {
    std::atomic<long long> eligible{0}, stepped{0}, seededFile{0}, seededModel{0}, declinedOther{0}, declinedTeleport{0}, declinedMini{0}, declinedInexact{0}, declinedSlope{0}, declinedSeedCheck{0},
        declinedWarp{0}, declinedDual{0}, declinedFrame{0}, declinedRev{0}, declinedPlat{0}, tpBridged{0}, tpEvFired{0}, tpEvMiss{0}, gravEvSeen{0}, gravEvUnmodelled{0}, gravEvNoBox{0}, gravEvApplied{0}, gravEvOrderRisk{0}, deaths{0}, modelOnlyDeaths{0}, shadowOnlyDeaths{0}, modeDiff{0}, flipDiff{0}, sizeDiff{0}, gravBridged{0}, overflow{0}, ambiguous{0}, ns{0},
        supTouchRan{0}, supTouchDiff{0}, supFolPlaced{0}, supFolFar{0}, supFolNonMover{0}, supFolSlope{0}, supFolMoved{0},
        supTpBackRan{0}, supTpBackDiff{0}, supGravRan{0}, supGravDiff{0}, supGateRefused{0}, supTpTouch{0}, supFixDelta{0}, supFixKill{0}, initCalls{0}, initRebuilds{0}, initNs{0}, buildNs{0}, threadBuilds{0}, threadBuildNs{0}, supCtrlRan{0}, supCtrlDiff{0}, seenTpBack{0}, seenGravTouch{0}, seenTpTouch{0}, seenPcRel{0}, seenPcTouch{0}, seenCtrlT{0};
    std::atomic<long long> modelOnlyByKind[3] = {};
    std::atomic<long long> dualSeededModel{0}, dualStepped{0};
    std::atomic<long long> seedPrevGiven{0}, seedPrevNone{0};

    static constexpr int kDeclineSites = 2400;
    std::atomic<long long> declineSite[kDeclineSites] = {};
    std::atomic<long long> notModeOn[9] = {};
    std::atomic<long long> eligCause[4] = {};
};
inline ShadowStepStats g_shStats;

inline std::atomic<long long> g_shUnsup[8];
inline const char* const kShUnsupName[8] = {"nobase", "frame", "revdual", "dualoff", "framebad", "revmismatch", "rotslot", "platform"};

inline std::atomic<long long> g_shRevTouchFires{0};
inline std::atomic<long long> g_shRevCrossFires{0};

struct ShProbeCensus {
    long long eligible = 0, stepped = 0, probes = 0;
    long long declineSite[ShadowStepStats::kDeclineSites] = {};
    long long notModeOn[9] = {};
    long long eligCause[4] = {};
};
inline ShProbeCensus g_shProbe;
struct ShProbeScope {
    long long eligible, stepped;
    std::vector<long long> site;
    long long notModeOn[9], eligCause[4];
    ShProbeScope() : eligible(g_shStats.eligible.load()), stepped(g_shStats.stepped.load()), site((size_t)ShadowStepStats::kDeclineSites) {
        for (int l = 0; l < ShadowStepStats::kDeclineSites; ++l) site[(size_t)l] = g_shStats.declineSite[l].load();
        for (int m = 0; m < 9; ++m) notModeOn[m] = g_shStats.notModeOn[m].load();
        for (int k = 0; k < 4; ++k) eligCause[k] = g_shStats.eligCause[k].load();
    }
    ~ShProbeScope() {
        auto move = [](std::atomic<long long>& a, long long before, long long& into) { const long long d = a.load() - before; if (d) { into += d; a -= d; } };
        ++g_shProbe.probes;
        move(g_shStats.eligible, eligible, g_shProbe.eligible);
        move(g_shStats.stepped, stepped, g_shProbe.stepped);
        for (int l = 0; l < ShadowStepStats::kDeclineSites; ++l) move(g_shStats.declineSite[l], site[(size_t)l], g_shProbe.declineSite[l]);
        for (int m = 0; m < 9; ++m) move(g_shStats.notModeOn[m], notModeOn[m], g_shProbe.notModeOn[m]);
        for (int k = 0; k < 4; ++k) move(g_shStats.eligCause[k], eligCause[k], g_shProbe.eligCause[k]);
    }
};

struct ShadowColStats {
    std::atomic<long long> n{0}, snapUidDiff{0}, snapDistDiff{0}, onSlopeVsOn{0}, onSlopeVsWas{0}, onSlopeTicks{0}, slopeTDiff{0}, slopeTRide{0}, groundDiff{0}, printed{0}, ownSnap{0}, ownMiss{0}, seedSlope{0}, seedSlopeMiss{0}, seedForce{0}, seedRing{0}, seedSnap{0};
    std::atomic<long long> slopeTDelta[9] = {};
};
inline ShadowColStats g_shCol;

struct ShadowSDiff {
    std::atomic<long long> n{0}, dual{0}, rev{0}, frame{0}, rotChan{0}, mode{0}, flip{0}, mini{0}, mdead{0}, eligC{0}, eligS{0}, eligDiff{0}, eligCnotS{0}, eligSnotC{0};
};
inline ShadowSDiff g_shSd;

struct ShadowSDiff2 {
    std::atomic<long long> trigBaseInvalid{0}, trigBaseDiff{0}, seedChecks{0}, seedDecl{0}, seedDead{0}, seedPos{0}, seedMode{0}, seedFlip{0}, seedVy{0}, seed2Decl{0}, seedSkipped{0},
        rotHolds{0}, rotOk{0}, rotFailDual{0}, rotFailFrame{0}, rotFailSlots{0}, rotFailSide{0}, rotFailUp{0}, rotFailLeft{0};
};
inline ShadowSDiff2 g_shSd2;

inline std::atomic<long long> g_shPlaceChecks{0}, g_shPlaceCheckDiff{0};

struct ShadowBase {
    bool ok = false, tried = false;
    std::vector<gdcol::GObj> objs;
    std::unordered_map<int, size_t> idx;
    std::vector<uint8_t> mover;
    std::vector<uint8_t> bigSec;
    std::vector<int> moverUids;
    std::vector<uint8_t> tmpl;
    std::vector<uint8_t> clean;
    std::map<int, std::pair<bool, float>> portalFree;

    bool seedHave = false;
    long long seedT = -1;
    std::vector<uint8_t> seedImg;
    float seedX = 0.f;
    bool seedHasSlots = false;
    std::map<size_t, int> seedSlots;
    std::vector<int> seedArr;
    FlatSet<int> seedNow, seedUsed;
    std::string seedHold;
    int seedPress = 0, seedRelease = 0;
    bool lyHave = false, lyFree = false, lyDual = false, ly310 = false, ly312 = false, ly418 = false;
    float ly308 = 0.f, lyW764 = 0.f, lyZoom = 1.f, lyFlip = 0.f, lyMin = 0.f, lyMax = 0.f;
    float lyCeil = 0.f;
    std::string seedSnap2;
};
inline ShadowBase g_shBase;

namespace shstep {
inline std::vector<std::string> split(const std::string& s, char d) {
    std::vector<std::string> v;
    std::string cur;
    for (char ch : s) { if (ch == d) { v.push_back(cur); cur.clear(); } else cur += ch; }
    v.push_back(cur);
    return v;
}
inline std::vector<uint8_t> unhex(const std::string& h) {
    std::vector<uint8_t> b;
    auto hv = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
    for (size_t i = 0; i + 1 < h.size(); i += 2) b.push_back((uint8_t)(hv(h[i]) * 16 + hv(h[i + 1])));
    return b;
}
}

inline std::string shadowDirOf(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? "" : path.substr(0, slash + 1);
}

inline bool shadowLoadObjectsFrom(std::istream& f, const std::string& fbPath, std::vector<gdcol::GObj>& objs, std::map<int, std::pair<bool, float>>& portalFree) {
    using gdcol::GObj;
    std::string line;

    auto getRow = [&](std::string& s) { if (!std::getline(f, s)) return false; if (!s.empty() && s.back() == '\r') s.pop_back(); return true; };
    getRow(line);
    const auto hdr = shstep::split(line, ',');
    std::map<std::string, size_t> col;
    for (size_t i = 0; i < hdr.size(); ++i) col[hdr[i]] = i;
    auto num = [&](const std::vector<std::string>& v, const char* n, double d = 0) { auto it = col.find(n); return it == col.end() || it->second >= v.size() || v[it->second].empty() ? d : std::stod(v[it->second]); };

    std::vector<std::string> rows;
    int maxUid = -1;
    {
        const auto iu = col.find("uid");
        while (getRow(line)) {
            rows.push_back(line);
            if (iu == col.end()) continue;
            const auto v = shstep::split(line, ',');
            if (iu->second < v.size()) maxUid = std::max(maxUid, std::atoi(v[iu->second].c_str()));
        }
    }
    for (const std::string& row : rows) {
        if (isAnticheatSpikeRow(row, maxUid)) continue;
        const auto v = shstep::split(row, ',');
        if (v.size() < 8) continue;
        GObj o;
        o.objectId = (int)num(v, "id");
        o.type = (int)num(v, "type");
        const double cx = num(v, "cx"), cy = num(v, "cy"), w = num(v, "w"), h = num(v, "h");
        o.uid = (int)num(v, "uid", -1);
        o.cx = (float)cx; o.cy = (float)cy; o.cx0 = o.cx; o.cy0 = o.cy; o.prevCx = o.cx; o.prevCy = o.cy;
        o.realDx = num(v, "posx", o.cx) - o.cx; o.realDy = num(v, "posy", o.cy) - o.cy;
        o.spiderSecX = (int)num(v, "spidersecx", -2); o.spiderSecY = (int)num(v, "spidersecy", -2);
        o.spiderFixedSlot = (int)num(v, "spiderfixedslot", -1);
        o.spiderUiDetached = num(v, "spideruidetached") != 0;
        o.rw = (float)w; o.rh = (float)h; o.rx = (float)num(v, "rectx", cx - w / 2); o.ry = (float)num(v, "recty", cy - h / 2);
        o.radius = (float)num(v, "radius");
        o.scaleX = (float)num(v, "scx", 1);
        o.scaleY = (float)num(v, "scy", 1);
        o.slopeDir = (int)num(v, "sdir");
        o.slopeUphill = num(v, "sup") != 0;
        o.slopeHazard = num(v, "shz") != 0;
        o.spiderSlopeLockX = num(v, "slopelockx") != 0;
        o.spiderSlopeCachedOffset = num(v, "slopecachedoffset", num(v, "slopenoboxoffset")) != 0;
        o.spiderSlopeBoxDx = (float)num(v, "slopeboxdx"); o.spiderSlopeBoxDy = (float)num(v, "slopeboxdy");
        o.passable = num(v, "nocol") != 0;
        o.oriented = num(v, "rot") != 0;
        o.spiderOuterOb = (int8_t)num(v, "outerob", -1);
        o.flipY = num(v, "flipy") != 0;
        o.multiAct = num(v, "multiact") != 0;
        o.claim = num(v, "claim") != 0;
        o.touchTrig = num(v, "touch") != 0; o.chan = (int)num(v, "chan");
        if (o.objectId == 2900) {
            o.rotMv = (int)num(v, "mvdir"); o.rotGnd = (int)num(v, "gnddir");
            for (const RotQEntry& qe : g_rotQ) if (qe.uid == o.uid && qe.id == 2900) { o.rotSwch = (qe.swarm && qe.swch >= 0 && qe.swch <= 15) ? qe.swch : -1; break; }
            o.rotEdit = num(v, "editvel") != 0; o.rotOvr = num(v, "ovrvel") != 0; o.rotDont = num(v, "dontslide") != 0;
            o.rotVmx = (float)num(v, "vmodx"); o.rotVmy = (float)num(v, "vmody");
        }
        o.extCol = num(v, "extcol") != 0;
        o.flipX = num(v, "flipx") != 0;
        o.reverse = num(v, "rev") != 0;
        o.groupCount = (int)num(v, "groups");
        o.rot = (float)num(v, "rot"); o.w0 = (float)num(v, "w0"); o.h0 = (float)num(v, "h0");
        o.sy0 = num(v, "sy0"); o.sy1 = num(v, "sy1");
        o.tpEx = (float)num(v, "tpex"); o.tpEy = (float)num(v, "tpey"); o.tpY = (float)num(v, "tpy");
        o.tpRX = (float)num(v, "tprx"); o.tpRY = (float)num(v, "tpry");
        o.tpGrav = (int)num(v, "tpg"); o.tpKeepX = num(v, "tpix") != 0; o.tpKeepY = num(v, "tpiy") != 0; o.tpSave = num(v, "tpsave") != 0;
        o.tpFm = (int)num(v, "tpfm"); o.tpF = (float)num(v, "tpf");
        o.tpAng = (float)num(v, "tpang"); o.tpRmod = (float)num(v, "tprmod"); o.tpRmin = (float)num(v, "tprmin"); o.tpRmax = (float)num(v, "tprmax");
        portalFree[o.uid] = {num(v, "free") != 0, (float)cy};
        objs.push_back(o);
    }
    if (g_tpRotKeepX) {
        for (GObj& o : objs) {
            if (o.objectId != 3022 || o.tpKeepX) continue;
            for (const GObj& r : objs)
                if (r.objectId == 2900 && std::fabs((double)r.cx - (double)o.cx) < 0.5) { o.tpKeepX = true; break; }
        }
    }
    {
        std::ifstream fb(fbPath);
        std::string fl;
        std::getline(fb, fl);
        std::map<int, GObj*> byUid;
        for (auto& o : objs) byUid[o.uid] = &o;
        while (std::getline(fb, fl)) {
            const auto v = shstep::split(fl, ',');
            if (v.size() < 17) continue;
            auto it = byUid.find(std::atoi(v[0].c_str()));
            if (it == byUid.end()) continue;
            GObj& o = *it->second;
            o.fbForce = (float)std::atof(v[11].c_str()); o.fbMin = (float)std::atof(v[12].c_str()); o.fbMax = (float)std::atof(v[13].c_str());
            o.fbRelative = std::atoi(v[14].c_str()) != 0; o.fbRange = std::atoi(v[15].c_str()) != 0; o.fbId = std::atoi(v[16].c_str());
        }
    }
    std::map<int, std::pair<float, float>> ratio;
    for (auto& o : objs) {
        if (o.w0 <= 0 || o.h0 <= 0) continue;
        if (std::fmod(std::fabs(o.rot), 90.0f) == 0.0f) {
            const bool odd = std::fmod(std::fabs(o.rot), 180.0f) != 0.0f;
            ratio[o.objectId] = {(odd ? o.rh : o.rw) / (o.w0 * o.scaleX), (odd ? o.rw : o.rh) / (o.h0 * o.scaleY)};
        }
    }
    for (auto& o : objs) {
        if (!o.oriented || std::fmod(std::fabs(o.rot), 90.0f) == 0.0f) continue;

        const bool illCond = std::fabs(std::cos(2.0f * o.rot * 0.017453292f)) < 0.25f;
        const bool gcHaz = o.type == 2;
        if ((illCond || gcHaz) && g_obb.count(o.uid)) {
            const auto ob = g_obb.find(o.uid);
            o.hasGc = true;
            for (int q = 0; q < 8; ++q) o.gc[q] = ob->second.g[q];
            o.gcx = o.cx; o.gcy = o.cy;
            o.bw = std::hypot(o.gc[2] - o.gc[0], o.gc[3] - o.gc[1]);
            o.bh = std::hypot(o.gc[6] - o.gc[0], o.gc[7] - o.gc[1]);
            continue;
        }
        auto it = ratio.find(o.objectId);
        if (it != ratio.end()) { o.bw = it->second.first * o.w0 * o.scaleX; o.bh = it->second.second * o.h0 * o.scaleY; }
        else {
            const auto ob = g_obb.find(o.uid);
            if (ob != g_obb.end()) {
                o.hasGc = true;
                for (int q = 0; q < 8; ++q) o.gc[q] = ob->second.g[q];
                o.gcx = o.cx; o.gcy = o.cy;
            }
        }
    }
    return true;
}

inline void shadowReadSeed(ShadowBase& B, const std::string& path) {
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "tick") B.seedT = std::atoll(v.c_str());
        else if (k == "press") B.seedPress = std::atoi(v.c_str());
        else if (k == "release") B.seedRelease = std::atoi(v.c_str());
        else if (k == "snap2") B.seedSnap2 = v;
        else if (k == "snap") {
            const auto parts = shstep::split(v, ';');
            if (parts.size() < 5) continue;
            B.seedImg = shstep::unhex(parts[0]);
            { std::istringstream is(parts[1]); std::string tok; while (is >> tok) { const auto fs = shstep::split(tok, ':'); if (fs.size() >= 4) B.seedArr.push_back(std::atoi(fs[0].c_str())); } }
            { std::istringstream is(parts[2]); int u; while (is >> u) B.seedUsed.insert(u); }
            { std::istringstream is(parts[3]); int u; while (is >> u) B.seedNow.insert(u); }
            B.seedHold = parts[4];
            if (parts.size() > 5) {
                B.seedHasSlots = true;
                std::istringstream is(parts[5]); std::string tok;
                while (is >> tok) { const auto fs = shstep::split(tok, ':'); if (fs.size() == 2) { const int u = std::atoi(fs[1].c_str()); if (u >= 0) B.seedSlots[(size_t)std::strtoull(fs[0].c_str(), nullptr, 16)] = u; } }
            }
        } else if (k == "layer") {
            const auto p = shstep::split(v, ',');
            if (p.size() >= 11) {
                B.lyHave = true;
                B.lyFree = std::atoi(p[0].c_str()) != 0; B.lyDual = std::atoi(p[1].c_str()) != 0; B.ly310 = std::atoi(p[2].c_str()) != 0; B.ly312 = std::atoi(p[3].c_str()) != 0;
                B.ly308 = (float)std::atof(p[4].c_str()); B.lyW764 = (float)std::atof(p[5].c_str()); B.lyZoom = (float)std::atof(p[6].c_str()); B.ly418 = std::atoi(p[7].c_str()) != 0;
                B.lyFlip = (float)std::atof(p[8].c_str()); B.lyMin = (float)std::atof(p[9].c_str()); B.lyMax = (float)std::atof(p[10].c_str());
                if (p.size() >= 12) B.lyCeil = (float)std::atof(p[11].c_str());
            }
        }
    }
    B.seedHave = B.seedT >= 0 && B.seedImg.size() >= 0xc80;
    if (B.seedHave) std::memcpy(&B.seedX, B.seedImg.data() + gdcol::po::PosX, 4);
}

inline std::string g_shBaseKey;
inline uint64_t g_shBaseGen = 0;
inline thread_local std::vector<int> t_evPreFire;
inline thread_local std::vector<int> t_evPreFire2;
inline thread_local std::vector<int> t_tailPreFire, t_tailFired;
inline uint64_t g_shCallGen = 0;

inline void shadowStepInit(const char* objrectsPath, const Level& L) {
    if (g_shGpUid.empty()) {
        for (const Obj& o : L.portals) if (o.gpBit >= 0) g_shGpUid.push_back({(int)o.gpBit, o.uid});
        for (const Obj& o : L.dyn.objs) if (o.gpBit >= 0) g_shGpUid.push_back({(int)o.gpBit, o.uid});
    }
    const auto initT0 = std::chrono::steady_clock::now();
    struct InitTimer { std::chrono::steady_clock::time_point t0; ~InitTimer() { ++g_shStats.initCalls; g_shStats.initNs += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); } } initTimer{initT0};
    ++g_shCallGen;
    const bool inproc = !g_levelCsv.empty();

    std::string fbPath = g_forceIdsPath;
    if (!inproc && fbPath.empty()) {
        const std::string p = objrectsPath;
        const size_t slash = p.find_last_of("/\\");
        const std::string base = slash == std::string::npos ? p : p.substr(slash + 1);
        fbPath = shadowDirOf(objrectsPath) + (base.compare(0, 8, "objrects") == 0 ? "forceblocks" + base.substr(8) : std::string("forceblocks.txt"));
    }

    std::vector<int> cand;
    for (const Obj& o : L.dyn.objs) cand.push_back(o.uid);
    std::vector<int> candBox;
    for (const ArmBox& b : g_armBoxes) if (!b.live.empty() || b.sup) candBox.push_back(b.uid);
    candBox.push_back(-1);
    for (const FlipHeadBox& b : g_flipHeadBoxes) if (!b.live.empty() || b.sup) candBox.push_back(b.uid);
    for (const FlipHeadBox& b : g_nojumpBoxes) if (!b.live.empty() || b.sup) candBox.push_back(b.uid);
    candBox.push_back(-1);
    for (const SlideBox& b : g_slideBoxes) if (!b.live.empty() || b.sup) candBox.push_back(b.uid);
    candBox.push_back(-1);
    if (g_forceBoxOn) for (const ForceBox& b : g_forceBoxes) if (!b.onT.empty() || !b.live.empty()) candBox.push_back(b.uid);
    candBox.push_back(-1);
    for (const PressRing& r : g_pressRings) if (r.shadowMover()) candBox.push_back(r.uid);
    std::string key;
    {
        uint64_t h = 1469598103934665603ULL;
        auto mix = [&](const void* p, size_t n) { const uint8_t* b = static_cast<const uint8_t*>(p); for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ULL; } };

        auto mixFile = [&](const std::string& path) {
            std::ifstream f(path, std::ios::binary);
            const std::string b = f ? std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()) : std::string();
            const long long n = f.is_open() ? (long long)b.size() : -1;
            mix(&n, sizeof n);
            mix(b.data(), b.size());
        };
        if (inproc) mix(g_levelCsv.data(), g_levelCsv.size());
        else mixFile(objrectsPath);
        mixFile(fbPath);
        mixFile(g_shadowSeedFile);

        const int settings[4] = {g_dynamicLevelHeight, g_platformerMode, g_hsP22, g_enablePlayerSqueeze};
        mix(settings, sizeof settings);
        mix(cand.data(), cand.size() * sizeof(int));
        mix(candBox.data(), candBox.size() * sizeof(int));
        const size_t followCellCount = g_followCellStickyUids.size();
        mix(&followCellCount, sizeof followCellCount);
        mix(g_followCellStickyUids.data(), followCellCount * sizeof(int));
        key = (inproc ? std::string("csv:") + std::to_string(g_levelCsv.size()) : std::string("file:") + objrectsPath) + "|fb:" + fbPath + "|seed:" + g_shadowSeedFile
              + "|h:" + std::to_string(h);
        if (!g_uiUids.empty()) { uint64_t u = g_uiUids.size(); for (const int id : g_uiUids) u += (uint64_t)(uint32_t)id * 0x9E3779B97F4A7C15ull; key += "|ui:" + std::to_string(u); }
    }
    if (g_shBase.tried && key == g_shBaseKey) return;
    ++g_shStats.initRebuilds;
    const auto buildT0 = std::chrono::steady_clock::now();
    struct BuildTimer { std::chrono::steady_clock::time_point t0; ~BuildTimer() { g_shStats.buildNs += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); } } buildTimer{buildT0};
    g_shBase = ShadowBase{};
    g_shBaseKey = key;
    ++g_shBaseGen;
    ShadowBase& B = g_shBase;
    B.tried = true;
    g_shObjPath = objrectsPath;
    bool read = false;
    if (inproc) { std::istringstream in(g_levelCsv); read = shadowLoadObjectsFrom(in, fbPath, B.objs, B.portalFree); }
    else {
        std::ifstream f(objrectsPath);
        read = static_cast<bool>(f) && shadowLoadObjectsFrom(f, fbPath, B.objs, B.portalFree);
    }
    if (!read) { std::printf("shadowstep: cannot read %s: the shadow is off\n", inproc ? "the in-process level table" : objrectsPath); return; }
    if (!g_uiUids.empty()) {
        const size_t had = B.objs.size();
        B.objs.erase(std::remove_if(B.objs.begin(), B.objs.end(), [](const auto& o) { return g_uiUids.count(o.uid) > 0; }), B.objs.end());
        std::printf("uiobjects: %zu object(s) left out of the shadow's world\n", had - B.objs.size());
    }
    for (size_t i = 0; i < B.objs.size(); ++i) B.idx[B.objs[i].uid] = i;
    B.mover.assign(B.objs.size(), 0);
    B.bigSec.assign(B.objs.size(), 0);
    for (const auto& m : g_bigSecObjs) { auto it = B.idx.find(m.first); if (it != B.idx.end()) B.bigSec[it->second] = 1; }
    for (const auto& m : g_bigSecDyn) { auto it = B.idx.find(m.first); if (it != B.idx.end()) B.bigSec[it->second] = 1; }
    for (const Obj& o : L.dyn.objs) {
        auto it = B.idx.find(o.uid);
        if (it == B.idx.end() || B.mover[it->second]) continue;
        B.mover[it->second] = 1;
        B.moverUids.push_back(o.uid);
    }

    auto addBox = [&](int uid, size_t nLive, bool sup = false) {
        auto it = B.idx.find(uid);
        if ((nLive == 0 && !sup) || it == B.idx.end() || B.mover[it->second]) return;
        B.mover[it->second] = 1;
        B.moverUids.push_back(uid);
    };
    for (const ArmBox& b : g_armBoxes) addBox(b.uid, b.live.size(), b.sup);
    for (const FlipHeadBox& b : g_flipHeadBoxes) addBox(b.uid, b.live.size(), b.sup);
    for (const FlipHeadBox& b : g_nojumpBoxes) addBox(b.uid, b.live.size(), b.sup);
    for (const SlideBox& b : g_slideBoxes) addBox(b.uid, b.live.size(), b.sup);

    if (g_forceBoxOn) for (const ForceBox& b : g_forceBoxes) addBox(b.uid, !b.live.empty() ? b.live.size() : b.onT.size());

    {
        size_t nNew = 0, nRows = 0;
        for (const PressRing& r : g_pressRings) {
            if (!r.shadowMover()) continue;
            const size_t before = B.moverUids.size();
            addBox(r.uid, 1);
            if (B.moverUids.size() != before) { ++nNew; if (r.liveT.size() > 1) ++nRows; }
        }
        if (nNew) std::printf("shadowstep: %zu toggle ring(s) of %zu are movers of the world (placed every tick: %zu from recording rows, %zu from the supply or where they were loaded)\n", nNew, g_pressRings.size(), nRows, nNew - nRows);
    }

    if (g_shadowSupply) {
        for (const FollowY& f : g_followYs) for (const auto& m : f.objs) addBox(m.first, 1);
        for (const auto& m : g_followSecObjs) addBox(m.first, 1);
        for (const auto& m : g_bigSecObjs) addBox(m.first, 1);
        for (const auto& m : g_bigSecDyn) addBox(m.first, 1);
    }

    std::map<std::pair<int, int>, int> firstMovingSlot;
    for (size_t i = 0; i < B.objs.size(); ++i) if (B.mover[i]) {
        auto& o = B.objs[i];
        if (o.spiderFixedSlot >= 0) {
            auto [it, inserted] = firstMovingSlot.try_emplace(std::make_pair(o.spiderSecX, o.spiderSecY), o.spiderFixedSlot);
            if (!inserted) it->second = std::min(it->second, o.spiderFixedSlot);
        }

        if (!std::binary_search(g_followCellStickyUids.begin(), g_followCellStickyUids.end(), o.uid)) {

            if (o.spiderOuterOb == 0) o.spiderOuterOb = -1;
            o.spiderSecX = o.spiderSecY = -2;
        }
        o.spiderFixedSlot = -1;
    }

    if (!firstMovingSlot.empty()) for (auto& o : B.objs) if (o.spiderFixedSlot >= 0) {
        auto it = firstMovingSlot.find({o.spiderSecX, o.spiderSecY});
        if (it != firstMovingSlot.end() && it->second < o.spiderFixedSlot) o.spiderFixedSlot = -1;
    }
    if (!g_shadowSeedFile.empty()) shadowReadSeed(B, g_shadowSeedFile);

    B.clean.resize(gdcol::tmpl::kImageBytes);
    {
        auto hv = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
        for (size_t i = 0; i < gdcol::tmpl::kImageBytes; ++i) B.clean[i] = (uint8_t)(hv(gdcol::tmpl::kImageHex[2 * i]) * 16 + hv(gdcol::tmpl::kImageHex[2 * i + 1]));
    }
    B.tmpl = B.seedHave ? B.seedImg : B.clean;

    if (!B.seedHave && B.tmpl.size() > 0xc48) B.tmpl[0xc48] = g_enablePlayerSqueeze ? 0 : 1;
    if (!gdcol::g_slStore) gdcol::g_slStore = new gdcol::SlStore();
    B.ok = true;
    std::printf("shadowstep: modes 0x%02x, %zu objects, %zu movers, seed %s\n", (unsigned)g_shadowStepModes, B.objs.size(), B.moverUids.size(),
                B.seedHave ? ("tick " + std::to_string(B.seedT)).c_str() : "none");
}

struct TailMemo {
    bool valid = false;
    State s{};
    long long t = 0, genT = 0;
    uint64_t gen = 0;
    gdcol::Mem img, atButtons;
    gdcol::SelfShadow::StepPoint ptButtons;
    FlatSet<int> usedRings, now;
    std::vector<int> arr;
    bool holding[4] = {false, false, false, false};
    bool dashOn = false, dashFirstDone = false, speedDirty = false;
    float dashRot = 0.f, dashElapsed = 0.f, dashSpinRate = 0.f, pendingSpeed = 1.f;
    double layerTime = 0.0;
    int frameSteps = 0, prevFrameSteps = 0;
    long long curTickNow = 0;
    uint32_t rng = 0;
    std::vector<uint32_t> actIdx;
    gdcol::ShadowLite sl{};
    gdcol::ShadowLayer own{};
    gdcol::SelfOut outT;
    bool exact = false, seededM = false, cntInexact = false, cntSeedFile = false, cntGrav = false;
};

struct ShadowThread {
    bool built = false;
    std::vector<gdcol::GObj> world;
    gdcol::SelfShadow sh;
    gdcol::SlWorld W;
    uint64_t gen = ~0ull;
    long long genT = -1;
    int genFr = -1;
    bool frameBad = false;
    std::vector<uint8_t> seen;
    std::vector<uint8_t> recOffOnly;

    std::vector<uint32_t> seenList, liveList;
    std::vector<std::pair<uint32_t, bool>> hazForced;
    std::vector<std::pair<uint32_t, bool>> formForced;
    bool liveAll = true;
    gdcol::SelfOut outs[3];
    gdcol::SelfOut& out(int k) { outs[k].reset(); return outs[k]; }
    gdcol::SelfOut outs2[3];
    gdcol::SelfOut& out2(int k) { outs2[k].reset(); return outs2[k]; }
    TailMemo memo;
    std::vector<std::pair<uint32_t, uint8_t>> undo;
    gdcol::DualShadow ds;
    bool dualSlotClean = false;
    uint64_t tapGen = ~0ull;
    std::vector<std::pair<uint32_t, uint32_t>> tapItems;
    bool ayDirty = false;
    uint64_t ayGen = ~0ull; long long ayGenT = -1; std::vector<std::pair<const Obj*, long long>> ayObjs;
};
inline void areaYStatsPrint() {
    if (g_hazRandomUnknown) std::printf("hazrandomunknown: %lld hazard passes left out past the record's end (t=%lld)\n", g_hazRandomSkipped.load(), g_groupsEndT);
    if (g_supSizePastRec) std::printf("supsizepastrec: %lld placements past the record's end (t=%lld) took the timeline's size\n", g_supSizePastRecPlaced.load(), g_groupsEndT);
    if (g_shadowAreaYUid == -1) return;
    std::printf("shadowareay: %s: %lld calls, %lld movers placed again (%lld at a place other than the group's); control: the group's place = the state's y %lld, = y 0 %lld, neither %lld; %.3f ms\n",
                g_shadowAreaYUid == -2 ? "auto" : std::to_string(g_shadowAreaYUid).c_str(), g_areaYStats.calls.load(), g_areaYStats.placed.load(), g_areaYStats.moved.load(),
                g_areaYStats.ctlSameY.load(), g_areaYStats.ctlSame0.load(), g_areaYStats.ctlNeither.load(), (double)g_areaYStats.ns.load() * 1e-6);
}

inline long long shadowIdxOf(const ShadowThread& T, int uid) {
    if (!T.W.idxOfUid.empty()) return (uid >= 0 && (size_t)uid < T.W.idxOfUid.size()) ? (long long)T.W.idxOfUid[(size_t)uid] : -1;
    const auto it = g_shBase.idx.find(uid);
    return it == g_shBase.idx.end() ? -1 : (long long)it->second;
}

inline void shadowMemoSave(ShadowThread& T, const State& s, long long t, const gdcol::ShadowLite& sl, const gdcol::ShadowLayer& own, const gdcol::SelfOut& outT) {
    TailMemo& M = T.memo;
    const gdcol::SelfShadow& sh = T.sh;
    static_assert(std::is_trivially_copyable<State>::value, "the memo's key is the State's bytes");
    std::memcpy(static_cast<void*>(&M.s), &s, sizeof(State)); M.t = t; M.gen = T.gen; M.genT = T.genT;
    M.img.b = sh.img.b; M.ptButtons = sh.ptButtons; if (sh.keepImages) M.atButtons.b = sh.atButtons.b;
    M.usedRings = sh.usedRings; M.now = sh.rt.now; M.arr = sh.rt.arr;
    for (int k = 0; k < 4; ++k) M.holding[k] = sh.holding[k];
    M.dashOn = sh.dashOn; M.dashFirstDone = sh.dashFirstDone; M.speedDirty = sh.speedDirty;
    M.dashRot = sh.dashRot; M.dashElapsed = sh.dashElapsed; M.dashSpinRate = sh.dashSpinRate; M.pendingSpeed = sh.pendingSpeed;
    M.layerTime = sh.layerTime; M.frameSteps = sh.frameSteps; M.prevFrameSteps = sh.prevFrameSteps; M.curTickNow = sh.curTickNow; M.rng = sh.rng;
    M.actIdx = T.W.actIdx;
    std::memcpy(static_cast<void*>(&M.sl), &sl, sizeof sl);
    M.own = own;
    M.outT = outT;
    T.undo.clear();
    M.valid = true;
}
inline void shadowMemoRestore(ShadowThread& T, gdcol::ShadowLite& sl, gdcol::ShadowLayer& own, gdcol::SelfOut& outT) {
    TailMemo& M = T.memo;
    gdcol::SelfShadow& sh = T.sh;
    for (auto it = T.undo.rbegin(); it != T.undo.rend(); ++it) { T.world[it->first].activated = it->second != 0; if (it->second) T.W.noteTrue(it->first); }
    if (!T.undo.empty()) sh.activatedChanged();
    T.undo.clear();
    sh.img.b = M.img.b;
    sh.ptButtons = M.ptButtons; if (sh.keepImages) sh.atButtons.b = M.atButtons.b;
    sh.usedRings = M.usedRings; sh.rt.now = M.now; sh.rt.arr = M.arr;
    for (int k = 0; k < 4; ++k) sh.holding[k] = M.holding[k];
    sh.dashOn = M.dashOn; sh.dashFirstDone = M.dashFirstDone; sh.speedDirty = M.speedDirty;
    sh.dashRot = M.dashRot; sh.dashElapsed = M.dashElapsed; sh.dashSpinRate = M.dashSpinRate; sh.pendingSpeed = M.pendingSpeed;
    sh.layerTime = M.layerTime; sh.frameSteps = M.frameSteps; sh.prevFrameSteps = M.prevFrameSteps; sh.curTickNow = M.curTickNow; sh.rng = M.rng;
    T.W.actIdx = M.actIdx;
    std::memcpy(static_cast<void*>(&sl), &M.sl, sizeof sl);
    own = M.own;
    outT = M.outT;
}
inline thread_local bool t_shAlt = false;
inline ShadowThread& shadowThreadOf(std::unique_ptr<ShadowThread>& P, uint64_t& baseGen, uint64_t& callGen);
inline ShadowThread& shadowThread() {
    static thread_local std::unique_ptr<ShadowThread> P, PA;
    static thread_local uint64_t baseGen = 0, callGen = 0, baseGenA = 0, callGenA = 0;
    return t_shAlt ? shadowThreadOf(PA, baseGenA, callGenA) : shadowThreadOf(P, baseGen, callGen);
}
inline ShadowThread& shadowThreadOf(std::unique_ptr<ShadowThread>& P, uint64_t& baseGen, uint64_t& callGen) {

    if (!P || baseGen != g_shBaseGen || callGen != g_shCallGen) { P = std::make_unique<ShadowThread>(); baseGen = g_shBaseGen; }
    ShadowThread& T = *P;
    if (callGen != g_shCallGen) { callGen = g_shCallGen; T.memo.valid = false; }
    {
        static const bool dbg = std::getenv("SHSTEP_DEBUG") != nullptr;
        T.sh.keepImages = dbg || !g_shadowQuietDumpPath.empty();
    }
    { static const bool noMemo = std::getenv("SHSTEP_NOMEMO") != nullptr; if (noMemo) T.memo.valid = false; }
    if (!T.built) {
        const auto tb0 = std::chrono::steady_clock::now();
        const ShadowBase& B = g_shBase;
        T.world = B.objs;
        T.formForced.clear();
        T.sh.world = &T.world;
        T.sh.index();
        T.sh.setMovers(B.moverUids, true);
        T.sh.dynHeight = g_dynamicLevelHeight != 0;
        T.sh.platformerLevel = g_platformerMode != 0;
        T.sh.p22 = g_hsP22 != 0;
        T.sh.seedSkipInactive = true;
        T.sh.prepareNeighbourhood();
        T.sh.setNbReuse(std::getenv("SHSTEP_NONB") == nullptr);
        T.sh.actUndo = &T.undo;
        T.W.build(&T.world, B.mover, B.seedArr);
        T.W.lazyEver = true;
        T.W.trackActivated();
        if (T.W.trackAct) T.sh.actTrue = &T.W.actTrueLog;
        T.seen.assign(T.world.size(), 0);
        T.recOffOnly.assign(T.world.size(), 0);
        T.built = true;
        ++g_shStats.threadBuilds;
        g_shStats.threadBuildNs += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - tb0).count();
    }
    return T;
}

inline bool shadowSetMoverCentre(gdcol::GObj& o, const gdcol::GObj& base, double x, double y) {
    const float cx = (float)x, cy = (float)y;
    const double dx = base.realDx + (x - cx), dy = base.realDy + (y - cy);
    const bool moved = o.cx != cx || o.cy != cy || o.realDx != dx || o.realDy != dy;
    o.cx = cx; o.cy = cy; o.realDx = dx; o.realDy = dy;
    return moved;
}

inline void shadowParkMover(ShadowThread& T, const ShadowBase& B, uint32_t i) {
    gdcol::GObj& G = T.world[i];
    const gdcol::GObj& B0 = B.objs[i];
    G.inactive = true;
    G.farHold = false;
    shadowSetMoverCentre(G, B0, B0.cx, B0.cy); G.prevCx = B0.prevCx; G.prevCy = B0.prevCy;
    G.rx = B0.rx; G.ry = B0.ry; G.rw = B0.rw; G.rh = B0.rh;
    G.rot = B0.rot; G.oriented = B0.oriented; G.bw = B0.bw; G.bh = B0.bh;
}

inline void shadowPlaceMovers(ShadowThread& T, const StepCtx& K, int fr = 0) {
    const uint64_t g = K.sgen;
    if (g != 0 && g == T.gen && K.t == T.genT && fr == T.genFr && !(g_shadowSupply && K.fol && !K.fol->empty())) return;
    T.gen = g; T.genT = K.t; T.genFr = fr;
    T.frameBad = false;
    const ShadowBase& B = g_shBase;

    const bool hadMovers = !T.W.moverIdx.empty(), wasLiveAll = T.liveAll;
    if (T.liveAll) for (uint32_t i : T.W.moverIdx) T.seen[i] = 0;
    else for (uint32_t i : T.seenList) T.seen[i] = 0;
    T.seenList.clear();
    const std::vector<const Obj*>* lists[6] = {K.near, K.ports, K.pads, K.orbs, K.slopes, K.speeds};
    for (const auto* lp : lists) {
        if (!lp) continue;
        for (const Obj* o : *lp) {
            if (!o || !o->dynObj) continue;
            const long long ix = shadowIdxOf(T, o->uid);
            if (ix < 0 || !B.mover[(size_t)ix] || T.seen[(size_t)ix]) continue;
            const size_t i = (size_t)ix;
            T.seen[i] = 1;
            T.seenList.push_back((uint32_t)i);
            gdcol::GObj& G = T.world[i];

            const double pdx = o->dcx;
            const double pcyOwn = !std::isnan(o->pcy) ? (double)o->pcy : o->cy - o->dcy;
            double wcx = o->cx, wcy = o->cy, wpx = o->cx - pdx, wpy = pcyOwn;
            double whw = o->hw, whh = o->hh;
            if (fr) {
                fromFrame(fr, o->cx, o->cy, wcx, wcy);
                fromFrame(fr, o->cx - pdx, pcyOwn, wpx, wpy);
                if (fr & 1) std::swap(whw, whh);

            }
            const bool moved = shadowSetMoverCentre(G, B.objs[i], wcx, wcy);
            G.prevCx = (float)wpx; G.prevCy = (float)wpy;
            G.rw = (float)(2.0 * whw); G.rh = (float)(2.0 * whh);
            G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;
            if (o->oriented) {
                G.rot = (float)(o->rot - 90.0 * (double)fr);
                if (fr == 0 && o->rotT == (long long)K.t) G.rot = (float)o->rotSup;
                G.oriented = true;
                G.bw = (float)(2.0 * o->ohw); G.bh = (float)(2.0 * o->ohh);
                if (B.objs[i].hasGc && B.objs[i].bw > 0.0f && B.objs[i].bh > 0.0f) {
                    G.bw = B.objs[i].bw; G.bh = B.objs[i].bh; }

                if (gdev::g_objrectsStartScale && o->type == 2 && o->radius <= 0.0 && fr == 0 && o->sclT == (long long)K.t && o->sclX > 0.0f && o->sclY > 0.0f) {
                    G.bw *= o->sclX; G.bh *= o->sclY;
                }
                G.hasGc = false;
                if (g_portalRotSup && fr == 0 && o->rotT == (long long)K.t && (o->type == 3 || o->type == 4 || o->type == 5 || o->type == 6 || o->type == 16 || o->type == 17 || o->type == 18 || o->type == 19 || o->type == 26 || o->type == 27 || o->type == 33 || o->type == 41 || o->type == 42)) {
                    if (o->sclT == (long long)K.t && o->sclX > 0.0f && o->sclY > 0.0f) { G.bw *= o->sclX; G.bh *= o->sclY; }
                    const double thp = (double)G.rot * 3.14159265358979 / 180.0, ccp = std::fabs(std::cos(thp)), ssp = std::fabs(std::sin(thp));
                    const double ahwp = 0.5 * ((double)G.bw * ccp + (double)G.bh * ssp), ahhp = 0.5 * ((double)G.bw * ssp + (double)G.bh * ccp);
                    G.rw = (float)(2.0 * ahwp); G.rh = (float)(2.0 * ahhp); G.rx = G.cx - (float)ahwp; G.ry = G.cy - (float)ahhp;
                }
                if (g_orbRotSup && fr == 0 && o->rotTurned && o->rotT == (long long)K.t && o->ohw > 0.0 && o->ohh > 0.0) {
                    const double th = o->rotSup * 3.14159265358979 / 180.0, cc = std::fabs(std::cos(th)), ss = std::fabs(std::sin(th));
                    const double ahw = o->ohw * cc + o->ohh * ss, ahh = o->ohw * ss + o->ohh * cc;
                    const double om = std::fabs(std::fmod(o->rotSup, 90.0));
                    G.oriented = om > 0.5 && om < 89.5;
                    G.rw = (float)(2.0 * ahw); G.rh = (float)(2.0 * ahh); G.rx = G.cx - (float)ahw; G.ry = G.cy - (float)ahh;
                }
            } else if (o->obbOk && o->radius <= 0.0) {
                double wbc = o->bc, wbs = o->bs;
                if (fr) fromFrame(fr, o->bc, o->bs, wbc, wbs);
                G.rot = (float)(-std::atan2(wbs, wbc) * (180.0 / 3.14159265358979));
                G.oriented = true;
                G.bw = (float)(2.0 * o->bhw); G.bh = (float)(2.0 * o->bhh);
                G.hasGc = false;
            } else if (g_portalRotSup && fr == 0 && o->uhw > 0.0f && o->rotT == (long long)K.t && std::fabs(o->rotSup) > 0.01) {
                const double th = o->rotSup * 3.14159265358979 / 180.0, cc = std::fabs(std::cos(th)), ss = std::fabs(std::sin(th));
                const double ahw = (double)o->uhw * cc + (double)o->uhh * ss, ahh = (double)o->uhw * ss + (double)o->uhh * cc;
                G.rot = (float)o->rotSup; G.oriented = true; G.bw = (float)(2.0 * o->uhw); G.bh = (float)(2.0 * o->uhh); G.hasGc = false;
                G.rw = (float)(2.0 * ahw); G.rh = (float)(2.0 * ahh); G.rx = G.cx - (float)ahw; G.ry = G.cy - (float)ahh;
            } else if (g_padRotSup && fr == 0 && o->rotT == (long long)K.t && std::fabs(o->rotSup) > 0.01 && std::fabs(o->rot) < 1e-9 && (o->type == 8 || o->type == 9 || o->type == 10 || o->type == 0x22)) {
                const double th = o->rotSup * 3.14159265358979 / 180.0, cc = std::fabs(std::cos(th)), ss = std::fabs(std::sin(th));
                const double ahw = whw * cc + whh * ss, ahh = whw * ss + whh * cc;
                G.rot = (float)o->rotSup; G.oriented = true; G.bw = (float)(2.0 * whw); G.bh = (float)(2.0 * whh); G.hasGc = false;
                G.rw = (float)(2.0 * ahw); G.rh = (float)(2.0 * ahh); G.rx = G.cx - (float)ahw; G.ry = G.cy - (float)ahh;
            } else {

                const gdcol::GObj& B0 = B.objs[i];
                G.rot = B0.rot; G.oriented = B0.oriented; G.bw = B0.bw; G.bh = B0.bh;
                G.hasGc = B0.hasGc;
                if (B0.hasGc) { for (int q = 0; q < 8; ++q) G.gc[q] = B0.gc[q]; G.gcx = B0.gcx; G.gcy = B0.gcy; }
                if (o->rotTurned && !o->oriented) { G.oriented = false; G.hasGc = false; }
            }

            const bool pastRec = g_supSizePastRec && !G.oriented && o->sclT == (long long)K.t && g_groupsEndT >= 0 && (long long)K.t > g_groupsEndT
                                 && B.objs[i].rw > 0.0f && B.objs[i].rh > 0.0f && o->sclX > 0.0f && o->sclY > 0.0f;
            if (pastRec) {
                float sx = o->sclX, sy = o->sclY;
                if (fr & 1) std::swap(sx, sy);
                const float w = B.objs[i].rw * sx, h = B.objs[i].rh * sy;
                if (G.rw != w || G.rh != h) {
                    G.rw = w; G.rh = h;
                    G.rx = G.cx - w * 0.5f; G.ry = G.cy - h * 0.5f;
                    T.sh.moverMoved(i);
                    g_supSizePastRecPlaced.fetch_add(1, std::memory_order_relaxed);
                }
            } else if (!G.oriented && o->radius <= 0.0 && o->sclT == (long long)K.t) {
                const gdcol::GObj& B2 = B.objs[i];
                if (B2.rw > 0.0f && B2.rh > 0.0f && std::fabs(G.rw - B2.rw) < 1e-3f && std::fabs(G.rh - B2.rh) < 1e-3f) {
                    float sx = o->sclPX, sy = o->sclPY;
                    if (fr & 1) std::swap(sx, sy);
                    if (sx > 0.0f && sy > 0.0f && (sx != 1.0f || sy != 1.0f)) {
                        G.rw = B2.rw * sx; G.rh = B2.rh * sy;
                        G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;
                        T.sh.moverMoved(i);
                    }
                }
            }
            {

                const gdcol::GObj& B1 = B.objs[i];
                const float s0x = G.scaleX, s0y = G.scaleY;
                G.scaleX = B1.scaleX; G.scaleY = B1.scaleY;
                if (pastRec && B1.radius > 0.0f) {
                    float rx = o->sclX, ry = o->sclY;
                    if (fr & 1) std::swap(rx, ry);
                    G.scaleX = B1.scaleX * rx; G.scaleY = B1.scaleY * ry;
                } else if (B1.radius > 0.0f && B1.w0 > 0.0f && B1.h0 > 0.0f && G.rw > 0.0f && G.rh > 0.0f && B1.scaleX > 0.0f && B1.scaleX == B1.scaleY) {
                    const double th = (o->rot - 90.0 * (double)fr) * (3.14159265358979 / 180.0);
                    const double cc = std::fabs(std::cos(th)), ss = std::fabs(std::sin(th));
                    const double aw = cc * (double)B1.w0 + ss * (double)B1.h0, ah = ss * (double)B1.w0 + cc * (double)B1.h0;
                    const double sw = (double)G.rw / aw, sh = (double)G.rh / ah;
                    const double q = sw / (double)B1.scaleX;

                    if (std::fabs(B1.w0 - B1.h0) > 0.5f && std::fabs(sw - sh) <= 2e-3 * sw && q > 0.2 && q < 5.0 && std::fabs(q - 1.0) > 2e-4) { G.scaleX = (float)sw; G.scaleY = (float)sw; }
                    else if (o->sclT == (long long)K.t) { float rx = o->sclX, ry = o->sclY; if (fr & 1) std::swap(rx, ry); G.scaleX = B1.scaleX * rx; G.scaleY = B1.scaleY * ry; }
                }
                if (G.scaleX != s0x || G.scaleY != s0y) T.sh.moverMoved(i);
            }
            G.farHold = false;

            G.inactive = (o->onNew != 0) || (o->recOn == 0);
            T.recOffOnly[i] = (o->onNew == 0 && o->recOn == 0) ? 1 : 0;
            {
                static int fu = -1; static long long ft = -1; static double fcy = 0, fpcy = 0; static bool fr = false;
                if (!fr) { fr = true; if (const char* e = std::getenv("SHSTEP_FORCEMOVE")) std::sscanf(e, "%d,%lld,%lf,%lf", &fu, &ft, &fcy, &fpcy); }
                if (fu >= 0 && o->uid == fu && K.t == ft) { G.cy = (float)fcy; G.realDy = B.objs[i].realDy + (fcy - G.cy); G.prevCy = (float)fpcy; G.ry = G.cy - G.rh * 0.5f; T.sh.moverMoved(i); }
            }
            if (moved) T.sh.moverMoved(i);
        }
    }

    auto placeBox = [&](int uid, const std::vector<ModRow>& live, double bcx, double bcy, double hw, double hh, bool on, bool sup = false) {
        const long long ix = shadowIdxOf(T, uid);
        if (ix < 0 || !B.mover[(size_t)ix] || T.seen[(size_t)ix]) return;
        const size_t i = (size_t)ix;
        double bx = bcx, by = bcy;
        if (!live.empty()) {
            size_t lo = 0, hi = live.size();
            while (lo < hi) { const size_t m = lo + (hi - lo) / 2; if (live[m].t <= (int)K.t) lo = m + 1; else hi = m; }
            if (lo > 0) { bx = (double)live[lo - 1].cx; by = (double)live[lo - 1].cy; }
        } else if (sup && fr == 0 && g_supBoxPlaceHook) {
            double sx, sy; bool son = true;
            if (g_supBoxPlaceHook(uid, sx, sy, son)) { bx = sx; by = sy; if (!son) on = false; }
        }
        T.seen[i] = 1;
        T.seenList.push_back((uint32_t)i);
        gdcol::GObj& G = T.world[i];
        if (!live.empty()) {
            size_t lo = 0, hi = live.size();
            while (lo < hi) { const size_t m = lo + (hi - lo) / 2; if (live[m].t <= (int)K.t) lo = m + 1; else hi = m; }
            if (lo > 0 && live[lo - 1].on == 0) on = false;
        }
        const bool moved = shadowSetMoverCentre(G, B.objs[i], bx, by);
        G.prevCx = G.cx; G.prevCy = G.cy;
        G.rw = (float)(2.0 * hw); G.rh = (float)(2.0 * hh);
        G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;
        G.inactive = !on;
        G.farHold = false;
        if (moved) T.sh.moverMoved(i);
    };
    for (const ArmBox& b : g_armBoxes) placeBox(b.uid, b.live, b.cx, b.cy, b.hw, b.hh, true, b.sup);
    for (const FlipHeadBox& b : g_flipHeadBoxes) placeBox(b.uid, b.live, b.cx, b.cy, b.hw, b.hh, true, b.sup);
    for (const FlipHeadBox& b : g_nojumpBoxes) placeBox(b.uid, b.live, b.cx, b.cy, b.hw, b.hh, true, b.sup);
    for (const SlideBox& b : g_slideBoxes) placeBox(b.uid, b.live, b.cx, b.cy, b.hw, b.hh, true, b.sup);
    if (g_forceBoxOn) {
        static const std::vector<ModRow> kNoRows;
        for (const ForceBox& b : g_forceBoxes) {
            if (!b.live.empty()) placeBox(b.uid, b.live, b.cx, b.cy, b.hw, b.hh, forceBoxOnAt(b, K.t));
            else if (!b.onT.empty()) placeBox(b.uid, kNoRows, b.cx, b.cy, b.hw, b.hh, forceBoxOnAt(b, K.t));
        }
    }
    {
        static const std::vector<ModRow> kNoRingRows;
        for (const PressRing& r : g_pressRings) {
            if (!r.shadowMover()) continue;
            double bx = r.cx, by = r.cy; bool on = true;
            const long k = r.liveT.size() > 1 ? pressRingRow(r, (long long)K.t) : -1;
            double rhw = r.hw, rhh = r.hh;
            if (k >= 0) { bx = (double)r.liveX[(size_t)k]; by = (double)r.liveY[(size_t)k]; on = r.liveOn[(size_t)k] != 0;

                if (g_ringLiveSize && (size_t)k < r.liveHw.size() && r.liveHw[(size_t)k] > 0.0f && r.liveHh[(size_t)k] > 0.0f) { rhw = (double)r.liveHw[(size_t)k]; rhh = (double)r.liveHh[(size_t)k]; } }
            placeBox(r.uid, kNoRingRows, bx, by, rhw, rhh, on, r.liveT.size() <= 1 && r.sup != 0);
            if (g_shadowRingObb && fr == 0) {
                const long long ix = shadowIdxOf(T, r.uid);
                if (ix >= 0 && T.seen[(size_t)ix] && B.mover[(size_t)ix]) {
                    gdcol::GObj& G = T.world[(size_t)ix];
                    const gdcol::GObj& B0 = B.objs[(size_t)ix];
                    const double rrot = (k >= 0 && (size_t)k < r.liveRot.size()) ? (double)r.liveRot[(size_t)k] : 90.0;
                    const double om = std::fabs(std::fmod(rrot, 90.0));
                    if (k >= 0 && om > 0.5 && om < 89.5) { G.rot = (float)rrot; G.oriented = true; G.bw = 0.0f; G.bh = 0.0f; G.hasGc = false; }
                    else { G.rot = B0.rot; G.oriented = B0.oriented; G.bw = B0.bw; G.bh = B0.bh; G.hasGc = B0.hasGc; if (B0.hasGc) { for (int q = 0; q < 8; ++q) G.gc[q] = B0.gc[q]; G.gcx = B0.gcx; G.gcy = B0.gcy; } }
                }
            }
        }
    }

    static const bool check = std::getenv("SHPLACE_CHECK") != nullptr;
    if (T.liveAll) {
        for (uint32_t i : T.W.moverIdx) if (!T.seen[i]) shadowParkMover(T, B, i);
        T.liveAll = false;
    } else {
        for (uint32_t i : T.liveList) if (!T.seen[i]) shadowParkMover(T, B, i);
        if (check) {
            long long bad = 0;
            for (uint32_t i : T.W.moverIdx) if (!T.seen[i] && (!T.world[i].inactive || T.world[i].farHold)) { ++bad; shadowParkMover(T, B, i); }
            if (bad) T.sh.worldChanged();
            ++g_shPlaceChecks;
            g_shPlaceCheckDiff += bad;
        }
    }
    if (hadMovers) { if (wasLiveAll) T.sh.worldChanged(); else T.sh.moversTouched(T.seenList, T.liveList); }
    T.liveList.assign(T.seenList.begin(), T.seenList.end());
}

inline void shadowAreaYPlace(ShadowThread& T, const StepCtx& K, const State& s);

inline bool snappedSupplyPlace(int uid, double hh, double& x, double& y, double& px, double& py);

inline void shadowApplyCountForms(ShadowThread& T, const State& s) {
    const ShadowBase& B = g_shBase;
    bool did = false, switched = false;
    for (size_t i = T.formForced.size(); i-- > 0;) { T.world[T.formForced[i].first].inactive = T.formForced[i].second; switched = true; }
    T.formForced.clear();
    for (const gdtrig::CountForm& f : gdtrig::g_countForms) {
        if (s.tapN[f.slot] < f.thresh) continue;
        const int steps = s.tapAge[f.slot] + gdtrig::countFormMoveLat();
        for (const gdtrig::TapMove& m : f.moves) {
            const double now = gdtrig::countFormShare(m, steps), prev = gdtrig::countFormShare(m, steps - 1);
            if (now == 0.0 && prev == 0.0) continue;
            for (int uid : m.uids) {
                const long long ix = shadowIdxOf(T, uid);
                if (ix < 0 || !B.mover[(size_t)ix] || !T.seen[(size_t)ix]) continue;
                gdcol::GObj& G = T.world[(size_t)ix];
                G.cx += (float)(m.dx * now); G.cy += (float)(m.dy * now); G.prevCx += (float)(m.dx * prev); G.prevCy += (float)(m.dy * prev);
                G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;
                T.sh.moverMoved((size_t)ix);
                did = true;
            }
        }
        if (s.tapAge[f.slot] + gdtrig::countFormTogLat() > 0)
            for (const bool on : {true, false})
                for (int uid : on ? f.onUids : f.offUids) {
                    const long long ix = shadowIdxOf(T, uid);
                    if (ix < 0 || T.world[(size_t)ix].inactive == !on) continue;
                    T.formForced.emplace_back((uint32_t)ix, T.world[(size_t)ix].inactive);
                    T.world[(size_t)ix].inactive = !on;
                    switched = true;
                    if (B.mover[(size_t)ix]) did = true;
                }
    }
    if (switched) T.sh.worldChanged();
    if (did) T.gen = 0;
}

inline void shadowApplyHazRandom(ShadowThread& T, long long t) {
    bool switched = false;
    for (size_t i = T.hazForced.size(); i-- > 0;) { T.world[T.hazForced[i].first].inactive = T.hazForced[i].second; switched = true; }
    T.hazForced.clear();
    if (t > g_groupsEndT)
        for (int uid : g_hazRandomUids) {
            const long long ix = shadowIdxOf(T, uid);
            if (ix < 0) continue;
            gdcol::GObj& G = T.world[(size_t)ix];
            if (G.type != 2 || G.inactive) continue;
            T.hazForced.emplace_back((uint32_t)ix, G.inactive);
            G.inactive = true;
            switched = true;
            g_hazRandomSkipped.fetch_add(1, std::memory_order_relaxed);
        }
    if (switched) { T.sh.worldChanged(); T.gen = 0; }
}
inline void shadowApplyTapMoves(ShadowThread& T, const State& s) {
    if (!gdtrig::g_countForms.empty()) shadowApplyCountForms(T, s);
    if (gdtrig::g_tapMoves.empty()) return;
    static const int lat = std::getenv("TAPMOVE_LAT") ? std::atoi(std::getenv("TAPMOVE_LAT")) : 0;
    const ShadowBase& B = g_shBase;
    bool did = false;
    for (const gdtrig::TapMove& m : gdtrig::g_tapMoves) {
        const gdtrig::TogTap* tp = nullptr;
        for (const gdtrig::TogTap& t : gdtrig::g_togTable.taps) if (t.uid == m.tapUid && t.narrow && t.slot >= 0) { tp = &t; break; }
        if (!tp) continue;
        const int n = s.tapN[tp->slot];
        if (n <= 0) continue;
        const int D = (int)std::lround(m.dur * kTicksPerSecond);
        auto cum = [&](int steps) -> double {
            if (steps <= 0) return 0.0;
            if (D <= 0) return 1.0;
            return (double)gdtrig::eased((float)std::min(1.0, (double)(steps - 1) / (double)D), m.kind, (float)m.rate);
        };
        int inWin = 0; double now = 0.0, prev = 0.0;
        for (int i = 0; i < 32; ++i) if ((s.tapWin >> i) & 1u) { ++inWin; now += cum(i + 1 + lat); prev += cum(i + lat); }
        const int done = std::max(0, n - inWin);
        now += (double)done; prev += (double)done;
        const double ddx = m.dx * now, ddy = m.dy * now, pdx = m.dx * prev, pdy = m.dy * prev;
        if (ddx == 0.0 && ddy == 0.0 && pdx == 0.0 && pdy == 0.0) continue;
        for (int uid : m.uids) {
            const long long ix = shadowIdxOf(T, uid);
            if (ix < 0 || !B.mover[(size_t)ix] || !T.seen[(size_t)ix]) continue;
            gdtrig::g_tapMoveApplied.fetch_add(1, std::memory_order_relaxed);
            gdcol::GObj& G = T.world[(size_t)ix];
            const double realX = G.realX() + ddx, realY = G.realY() + ddy;
            G.cx += (float)ddx; G.cy += (float)ddy; G.prevCx += (float)pdx; G.prevCy += (float)pdy;
            G.realDx = realX - G.cx; G.realDy = realY - G.cy;
            G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;

            if ((double)s.xAbs > gdev::g_tapPastX[tp->slot] && (double)G.cx + 0.5 * (double)std::max(G.rw, G.rh) + kCubeHalf > (double)s.xAbs) gdtrig::g_tapMoveUnsound.fetch_add(1, std::memory_order_relaxed);
            T.sh.moverMoved((size_t)ix);
            did = true;
        }
    }
    if (did) T.gen = 0;
}

struct TapMoverGate { uint32_t index; bool inactive, farHold; };
inline void shadowApplyTapGates(ShadowThread& T, const State& s, int edgeInput, std::vector<TapMoverGate>* temporary = nullptr) {
    const gdtrig::TogTable& TT = gdtrig::g_togTable;
    if (TT.objs.empty()) return;
    if (T.tapGen != gdtrig::g_togTableGen) {
        T.tapItems.clear();
        for (size_t k = 0; k < TT.objs.size(); ++k) {
            const long long ix = shadowIdxOf(T, TT.objs[k].uid);
            if (ix >= 0) T.tapItems.emplace_back((uint32_t)ix, (uint32_t)k);
        }
        T.tapGen = gdtrig::g_togTableGen;
    }
    if (T.tapItems.empty()) return;
    gdtrig::TogBits tog = s.tog;
    if (edgeInput >= 0 && !TT.taps.empty()) {

        uint64_t xg = 0;
        const double px = crossXOf((double)s.xAbs, s.tpBack);
        gdtrig::togStep(TT, tog, xg, px, px, (int)s.action, edgeInput);
    }
    bool changed = false, forcedMover = false;
    for (const auto& it : T.tapItems) {
        bool on = true;
        for (int b : TT.objs[it.second].idx) if (!gdtrig::togGroupOn(TT, tog, b)) { on = false; break; }
        gdcol::GObj& G = T.world[it.first];
        if (g_shBase.mover[it.first]) {
            if (!on) {
                if (!G.inactive || G.farHold) {
                    if (temporary) temporary->push_back({it.first, G.inactive, G.farHold});
                    G.inactive = true; G.farHold = false; changed = true;
                }
                forcedMover = true;
            } else if (g_tapMoverOn && G.type == 2 && G.inactive && T.seen[it.first] && T.recOffOnly[it.first] && g_tapRandomUids.count(G.uid) == 0
                       && std::binary_search(TT.tapClean.begin(), TT.tapClean.end(), G.uid)) {

                if (temporary) temporary->push_back({it.first, G.inactive, G.farHold});
                G.inactive = false; changed = true; forcedMover = true;
            }
        } else if (G.inactive == on) { G.inactive = !on; changed = true; }
    }
    if (changed) T.sh.worldChanged();
    if (forcedMover && !temporary) T.gen = ~0ull;
}

inline void shadowRestoreTapMovers(ShadowThread& T, const std::vector<TapMoverGate>& temporary) {
    for (const auto& old : temporary) {
        auto& G = T.world[old.index];
        G.inactive = old.inactive; G.farHold = old.farHold;
    }
    if (!temporary.empty()) T.sh.worldChanged();
}

inline int shadowModeOf(const gdcol::Mem& P) {
    using namespace gdcol;
    if (P.u8(po::ModeShip)) return 1;
    if (P.u8(po::ModeBall)) return 2;
    if (P.u8(po::ModeUfo)) return 3;
    if (P.u8(po::ModeWave)) return 4;
    if (P.u8(po::ModeRobot)) return 5;
    if (P.u8(po::ModeSpider)) return 6;
    if (P.u8(po::ModeSwing)) return 7;
    return 0;
}

inline float shadowZoomAt(const State& s, long long t, float& target) {
    if (g_zoomTrigs.empty()) { target = g_shBase.seedHave && g_shBase.lyHave ? g_shBase.lyZoom : 1.0f; return target; }
    const double x = (double)s.xAbs;
    const float z = (float)camScaleAt(x, s.dx > 0.f ? (double)s.dx : 1.0, t);
    target = z;
    for (const ZoomTrig& zt : g_zoomTrigs) { if (zt.cx > x) break; target = (float)zt.target; }
    return z;
}

struct ShadowLayerObs { long long t = -1; float mn = 0.f, mx = 0.f; };
inline thread_local ShadowLayerObs g_shadowLayerObs;

inline bool g_tpTrigJumpNext = false;

inline gdcol::Layer shadowLayerFor(const gdcol::ShadowLayer& own, const State& s, long long t) {
    gdcol::Layer L;
    float zt = 1.0f;
    const float zoom = shadowZoomAt(s, t, zt);
    L.speedA = zoom; L.speedB = zt;
    L.scaleX = gdcol::tmpl::kScaleX; L.scaleY = gdcol::tmpl::kScaleY;
    L.ceilWord = g_maxPlayY < 1e17 ? (float)g_maxPlayY : g_shBase.lyCeil > 0.f ? g_shBase.lyCeil : gdcol::tmpl::kCeilWord;
    L.f1cf = g_fixRadiusCollision != 0;
    L.dynHeight = g_dynamicLevelHeight != 0;
    L.freeMode = own.freeMode;
    L.dual = own.dual; L.chan = (int)s.rotChan;
    L.flipAmt = own.flipKnown ? own.flipAmt : 0.0f;
    float mn = 0.f, mx = 0.f;
    if (own.band(zoom, 0.0f, false, mn, mx)) { L.minPortalY = mn; L.maxPortalY = mx; }
    else {

        float sbF = s.bandFloor, sbC = s.bandCeil;
        if ((s.bandBranch & kBandAnchorA) && g_anchorBandB.have && (double)s.xAbs >= g_anchorBandB.exitX) { sbF = g_anchorBandB.floorY; sbC = g_anchorBandB.ceilY; }
        const bool banded = sbF > 0.f && sbC < 1e8f;
        L.minPortalY = banded ? sbF : 90.0f;
        L.maxPortalY = banded ? sbC : 90.0f;

        if (banded && !g_zoomTrigs.empty() && (s.bandBranch & 3) != 1 && zoom > 0.0f && sbC > sbF) {
            float mn2 = 0.f, mx2 = 0.f;
            gdcol::ShadowLayer::bandB(0.5f * (sbF + sbC), sbC - sbF, zoom, 0.0f, mn2, mx2);
            L.minPortalY = mn2; L.maxPortalY = mx2;
        }

        if (!banded || flyBandFree(s.bandBranch)) L.freeMode = true;
    }

    const bool bandFrameOk = s.frame == 0 || (!s.dual && (s.frame == 1 || s.frame == 3));
    if (!L.freeMode && bandFrameOk) {
        double fl = 0.0, ce = 0.0;

        if (bandTrackRowAt(t - 1, fl, ce)) {
            const float stateH = L.maxPortalY - L.minPortalY;
            if (!(stateH > 0.f) || std::fabs((float)(ce - fl) - stateH) <= 0.5f) { L.minPortalY = (float)fl; L.maxPortalY = (float)ce; }
        }
    }
    g_shadowLayerObs = ShadowLayerObs{t, L.minPortalY, L.maxPortalY};
    L.w764 = own.w764Known ? own.w764 : L.maxPortalY;
    if (!L.freeMode && bandFrameOk) {
        double fl2 = 0.0, ce2 = 0.0;
        const float usedH = L.maxPortalY - L.minPortalY;
        if (bandTrackRowAt(t - 2, fl2, ce2) && (!(usedH > 0.f) || std::fabs((float)(ce2 - fl2) - usedH) <= 0.5f)) L.w764 = (float)ce2;
    }
    return L;
}

inline int shFrameOf(const State& s) { return (!s.dual && (s.frame == 1 || s.frame == 3)) ? (int)s.frame : 0; }
inline uint8_t shGdUp(int fr, uint8_t flip) { return (uint8_t)(fr == 3 ? !flip : (flip ? 1 : 0)); }
inline uint8_t shGdLeft(int fr, uint8_t rev) { return (uint8_t)(fr == 1 ? !rev : (rev ? 1 : 0)); }

inline std::atomic<long long> g_prevUnsoundCmp{0}, g_prevUnsoundDiff{0}, g_prevUnsoundNone{0};
inline uint64_t seedFreshSig(const State& s) {
    if (!g_shBase.ok || !(s.prevWX > -1e29f) || !(s.prevWY > -1e29f)) return 0;
    struct Idx { std::vector<uint32_t> byRx; float maxW = 0.f; };
    static const Idx ix = [] { Idx r; for (size_t i = 0; i < g_shBase.objs.size(); ++i) { if (i < g_shBase.mover.size() && g_shBase.mover[i]) continue; r.byRx.push_back((uint32_t)i); r.maxW = std::max(r.maxW, g_shBase.objs[i].rw); }
        std::sort(r.byRx.begin(), r.byRx.end(), [](uint32_t a, uint32_t b) { return g_shBase.objs[a].rx < g_shBase.objs[b].rx; }); return r; }();
    const int sfr = shFrameOf(s);
    double wX = s.xAbs, wY = s.y;
    if (sfr) fromFrame(sfr, (double)s.xAbs, (double)s.y, wX, wY);
    const double h = playerHalf(s.mode, s.mini != 0);
    const double lo = wX - h - ix.maxW - 1.0, hi = wX + h + 1.0;
    uint64_t sig = 0;
    size_t a = 0, b = ix.byRx.size();
    while (a < b) { const size_t m = a + (b - a) / 2; if ((double)g_shBase.objs[ix.byRx[m]].rx < lo) a = m + 1; else b = m; }
    for (size_t k = a; k < ix.byRx.size(); ++k) {
        const gdcol::GObj& o = g_shBase.objs[ix.byRx[k]];
        if ((double)o.rx > hi) break;
        if (o.type == 0 || o.type == 2 || o.type == 7 || o.type == 0x15 || o.type == 0x19 || o.type == 0x27) continue;
        const bool now = o.rx <= wX + h && wX - h <= o.rx + o.rw && o.ry <= wY + h && wY - h <= o.ry + o.rh;
        if (!now) continue;
        const double qx = (double)s.prevWX, qy = (double)s.prevWY;
        const bool before = o.rx <= qx + h && qx - h <= o.rx + o.rw && o.ry <= qy + h && qy - h <= o.ry + o.rh;
        if (!before) sig ^= (uint64_t)(uint32_t)o.uid * 0x9E3779B97F4A7C15ull + 1;
    }
    return sig;
}

inline void noteDroppedPrev(const State& lost, const State& kept) {
    if (!(lost.prevWY > -1e29f) || !(kept.prevWY > -1e29f)) { ++g_prevUnsoundNone; return; }
    ++g_prevUnsoundCmp;
    if (lost.prevWX == kept.prevWX && lost.prevWY == kept.prevWY) return;
    if (seedFreshSig(lost) != seedFreshSig(kept)) ++g_prevUnsoundDiff;
}
inline void shadowSeedFromModel(ShadowThread& T, const State& s, long long t, gdcol::ShadowLite& sl, bool second = false, bool movedAfterPass = false) {
    using namespace gdcol;
    SelfShadow& sh = T.sh;
    ContactShadow cs;
    ShadowIn in;
    const int sfr = shFrameOf(s);
    double wX = s.xAbs, wY = s.y;
    if (sfr) fromFrame(sfr, (double)s.xAbs, (double)s.y, wX, wY);
    const float gvy = sfr == 3 ? -s.vy : s.vy;
    in.x = (float)wX; in.y = (float)wY; in.vy = gvy; in.mode = s.mode; in.mini = s.mini != 0; in.flip = shGdUp(sfr, s.flip) != 0; in.grounded = s.grounded != 0;
    in.speed = shadowSpeedOf(s.dx > 0.f ? s.dx : 1.29825f);
    in.fixGrav = g_fixGravityBug != 0;
    cs.img.b = g_shBase.clean;

    cs.img.put<int64_t>(po::Cf, 0);
    cs.img.u8(po::G, in.grounded ? 1 : 0);
    cs.img.u8(po::G2, in.grounded ? 1 : 0);
    cs.img.u8(po::Boost, (!in.grounded && (in.flip ? gvy < 0.f : gvy > 0.f)) ? 1 : 0);
    cs.img.u8(po::WasOnSlope, 0); cs.img.u8(po::OnSlope, 0);
    for (size_t off : {(size_t)po::CollisionBottomUid, (size_t)po::CollisionTopUid, (size_t)po::PrevBottomUid, (size_t)po::PrevTopUid, (size_t)po::CollisionLeftUid, (size_t)po::CollisionRightUid}) cs.img.put<int32_t>(off, -1);
    for (size_t off : {(size_t)0x5e8, (size_t)0x5f0, (size_t)0x600, (size_t)0x608, (size_t)0x610, (size_t)0x618, (size_t)0x680, (size_t)0x890, (size_t)0x590, (size_t)0xa88}) cs.img.put<int64_t>(off, 0);
    cs.applyBody(in);
    Mem& P = cs.img;

    if (s.snapObj) { P.put<int64_t>(po::SnappedTo, (int64_t)s.snapObj->uid + 1); P.f64(po::SnapDist, (double)s.snapDist); }
    if (s.grounded) {
        const double half = playerHalf(in.mode, in.mini);
        const bool dn = !in.flip;
        const gdcol::GObj* best = nullptr; double bestGap = 0.35;
        for (const gdcol::GObj& g : T.world) {
            if (g.type != 0 || g.inactive || g.passable || g.radius > 0.f) continue;
            double gap;
            if (!sfr) {
                if (std::fabs(wX - (double)g.cx) >= (double)g.rw * 0.5 + half - 0.05) continue;
                const double face = dn ? (double)g.ry + (double)g.rh : (double)g.ry;
                gap = std::fabs((dn ? wY - half : wY + half) - face);

                if (g.prevCx != g.cx || g.prevCy != g.cy) {
                    if (std::fabs(wX - (double)g.prevCx) < (double)g.rw * 0.5 + half - 0.05) {
                        const double facePrev = dn ? (double)g.prevCy + (double)g.rh * 0.5 : (double)g.prevCy - (double)g.rh * 0.5;
                        gap = std::min(gap, std::fabs((dn ? wY - half : wY + half) - facePrev));
                    }
                }
            } else {
                if (std::fabs(wY - (double)g.cy) >= (double)g.rh * 0.5 + half - 0.05) continue;
                const double face = dn ? (double)g.rx + (double)g.rw : (double)g.rx;
                gap = std::fabs((dn ? wX - half : wX + half) - face);
                if (g.prevCx != g.cx || g.prevCy != g.cy) {
                    if (std::fabs(wY - (double)g.prevCy) < (double)g.rh * 0.5 + half - 0.05) {
                        const double facePrev = dn ? (double)g.prevCx + (double)g.rw * 0.5 : (double)g.prevCx - (double)g.rw * 0.5;
                        gap = std::min(gap, std::fabs((dn ? wX - half : wX + half) - facePrev));
                    }
                }
            }
            if (gap < bestGap) { bestGap = gap; best = &g; }
        }
        if (best) {
            P.put<int64_t>(po::GroundObj, (int64_t)best->uid + 1); P.u8(0x660, 1);
            if (!s.snapObj) { P.put<int64_t>(po::SnappedTo, (int64_t)best->uid + 1); P.f64(po::SnapDist, wX - (double)best->cx); }
            ++g_shCol.seedSnap;
        }
    }
    upd::updateTimeMod(P, in.speed);
    P.f32(po::PosX, (float)wX); P.f32(po::PosY, (float)wY);
    P.f32(po::PrevX, (float)wX); P.f32(po::PrevY, (float)wY);

    if (!second && s.prevWX > -1e29f && s.prevWY > -1e29f) { P.f32(po::PrevX, s.prevWX); P.f32(po::PrevY, s.prevWY); ++g_shStats.seedPrevGiven; }
    else ++g_shStats.seedPrevNone;
    P.f32(0xa00, (float)wX); P.f32(0xa04, (float)wY);
    P.f32(0xa98, (float)wX); P.f32(0xa9c, (float)wY);
    P.f64(po::Vy, (double)gvy);
    P.f32(0x38, s.rot);
    P.u8(po::Sideways, sfr ? 1 : 0);
    P.u8(po::Upside, shGdUp(sfr, s.flip));

    P.u8(0x95a, s.boost ? 1 : 0);
    P.u8(po::Leftward, shGdLeft(sfr, s.rev));

    if (!in.grounded && in.mode == 0) {
        runNormalRotation(P, false, 1.0f);
        if (!sfr) {
            const float mag = std::fabs(P.f32(0x728)) * s.rotGm;
            const bool neg = s.rotNeg != 0;
            if (mag != 0.0f) P.f32(0x728, neg ? -mag : mag);
        }

        if (!second && g_spinSeed && g_seedSpinKnown && t >= g_seedSpinT && t <= g_seedSpinT + 1) { P.f32(0x728, (float)g_seedSpin / 1000.0f); P.u8(0x730, g_seedSpin != 0 ? 1 : 0); }
    }

    if (in.mode == 2) { P.u8(0x730, 0); P.u8(0x731, 0); P.f32(0x728, 0.0f); P.u8(0x670, 0); }
    if (in.mode == 2 && s.rotStep > 0.0f) {
        const bool mi = s.mini != 0;
        const double dxr = s.dx > 0.f ? (double)s.dx : 1.29825;
        if (std::fabs((double)s.rotStep - ballRotRate(mi, false, dxr)) < 1e-3) runBallRotation(P, 1.0f);
        else if (std::fabs((double)s.rotStep - ballRotRate(mi, true, dxr)) < 1e-3) runBallRotation2(P);
        else {

            const double gr = ballRotRate(mi, false, dxr);
            const double f = (double)s.rotStep / gr;
            if (f > 1.0 + 1e-3 && f < 4.0) runBallRotation(P, (float)f);
        }
    }
    P.f32(0xb8c, (float)((!sfr && (!g_gravTrigs.empty() || s.gravTouch)) ? gravModOfCh(crossXOf((double)s.xAbs, g_tpBack ? s.tpBack : 0), g_gravTouch ? s.gravTouch : 0, !g_rotQ.empty() ? (int)s.rotChan : -1, s.rev != 0, (uint32_t)s.trig.word(0)) : 1.0));

    if (s.dual) P.u8(0xaa1, 1);

    P.i32(0xb80, s.slideT < kArmTicks ? kArmTicks - (int)s.slideT : 0);
    P.i32(0xb84, s.armT < kArmTicks ? kArmTicks - (int)s.armT : 0);
    {
        P.u8(0x562, g_reverseSync == 0 ? 0 : 1);
        { P.f64(0x9d8, (double)s.revOff); P.f64(0x9e0, (double)s.revCarry); }
    }

    const bool bufferedBall = !second && !g_swapBodies && g_seedHistT0 >= 0 && t == g_seedHistT0 && s.jumpBuf;
    P.u8(0x98d, (s.action && (in.mode != 2 || bufferedBall) && !s.holdDead) ? 1 : 0);
    { const uint8_t h = P.u8(0x98d); const uint8_t sv = (h && !s.pressSpent) ? 1 : 0; P.u8(0x98e, sv); P.u8(0x991, h); P.u8(0x992, sv); }
    P.u8(0x368, 1); P.u8(0x369, 1);
    if (s.dashing && !P.u8(po::Platformer)) {
        const double sl = (double)s.dashSlope;
        P.u8(0x9ec, 1);
        P.f64(0x578, sl); P.f64(0x570, std::fabs(sl)); P.f64(0x580, std::atan(sl) * 57.29577951308232);
    }
    sh.img = P;
    sh.fireOrder.clear(); sh.gate.clear(); sh.usedRings.clear(); sh.rt.arr.clear(); sh.rt.now.clear(); sh.ever.clear();
    for (int k = 1; k <= 3; ++k) sh.holding[k] = false;
    sh.holding[1] = s.action != 0;
    sh.dashOn = s.dashing; sh.dashFirstDone = false; sh.dashRot = 0.f; sh.dashElapsed = 0.f;

    sh.dashSpinRate = sh.dashOn ? gdcol::SelfShadow::dashRate(P) : 0.f;
    sh.speedDirty = false; sh.pendingSpeed = 1.0f;
    sh.frameSteps = (int)((t - 1) % 4) + 1; sh.prevFrameSteps = 4;
    if (g_shadowDashAge && sh.dashOn && !second && g_seedDashAgeKnown && t >= g_seedDashAgeT && t <= g_seedDashAgeT + 1) {
        const long long ts = t - g_seedDashAge;
        const long long hs = ts - (((ts - 1) % 4) + 4) % 4;
        const int heads = (int)((t - hs) / 4);
        if (heads >= 1) {
            sh.dashFirstDone = true;
            const float sched = (float)rawTimeWarpAt((double)s.xAbs, g_warpOffChan && !g_rotQ.empty() ? (int)s.rotChan : -1);
            for (int k = 1; k < heads; ++k) sh.dashElapsed += 0.0166667f * sched;
            sh.dashRot = sh.dashSpinRate * sh.dashElapsed;
        }
    }
    sh.layerTime = (double)t * sh.stepSeconds;
    sh.img.f64(po::Time, sh.layerTime);

    if (!second && s.flipT < kFlipGraceTicks)
        sh.img.f64(0x808, sh.layerTime + ((s.mode == 1 || s.mode == 3) ? sh.stepSeconds : 0.0) - (double)((int)s.flipT + 1) * sh.stepSeconds);

    const bool underSeed = !s.onSlope && s.ceilT > 0
                           && (second ? (g_seedUnderUid2 >= 0 && t >= g_seedUnderT2 && t <= g_seedUnderT2 + 1)
                                      : (g_seedUnderUid >= 0 && t >= g_seedUnderT && t <= g_seedUnderT + 1));
    if (s.onSlope || underSeed) {

        const int kRideAgeLag = (s.mode == 1 || s.mode == 3) ? 0 : 1;
        const int rideT = s.onSlope ? (int)s.slopeT : (int)s.ceilT - 1;
        const int rideUid = s.onSlope ? (int)s.slopeUidNow : (second ? g_seedUnderUid2 : g_seedUnderUid);

        auto markRide = [&]() {
            sh.img.u8(po::WasOnSlope, 1); sh.img.u8(po::OnSlope, 1);
            sh.img.f64(0x598, sh.layerTime - (double)(rideT + kRideAgeLag) * sh.stepSeconds);
        };
        if (!underSeed) markRide();
        if (rideUid >= 0 && (!second || g_seedSlope2)) {
            const long long wi = shadowIdxOf(T, rideUid);
            if (wi >= 0 && (size_t)wi < T.world.size()) {

                gdcol::Mem tmp = sh.img;
                tmp.u8(po::WasOnSlope, 0); tmp.u8(po::OnSlope, 0);
                gdcol::Ctx cc(tmp);
                cc.L = sh.L; cc.objs = &T.world; cc.primeWords = true;
                cc.slopeRotation = [](gdcol::Ctx& q, float d) { upd::updateSlopeRotation(q.P, d); };
                gdcol::collidedWithSlope(cc, t_shDt, &T.world[(size_t)wi], true);
                if (tmp.u8(po::OnSlope)) {
                    if (underSeed) markRide();
                    static const std::pair<size_t, size_t> kWords[] = {{0x688, 8}, {0x690, 4}, {0x694, 1}, {0x938, 8}, {0x940, 8}, {0x948, 8}, {0x950, 8}, {0x958, 1}, {0x959, 1}, {0x95b, 1},
                                                                       {0x9bc, 4}, {0x5f8, 4}, {0x5fc, 1}, {0x6a0, 4}, {0x680, 8}, {0x678, 8}, {0x5e8, 8}, {0xb44, 4}};
                    for (const auto& w : kWords) std::memcpy(sh.img.b.data() + w.first, tmp.b.data() + w.first, w.second);
                    ++g_shCol.seedSlope;
                    static const char* const envSeedDbgLogSw = std::getenv("SEEDDBG_LOG");
                    if (const char* sdl = envSeedDbgLogSw) if (std::FILE* lf = std::fopen(sdl, "a")) { std::fprintf(lf, "sw t %lld uid %d top %d w938 %.6f w940 %.6f w9bc %.6f w948 %.4f w958 %d w959 %d\n", t, (int)sh.img.i32(0x690), (int)sh.img.u8(0x95b), sh.img.f64(0x938), sh.img.f64(0x940), (double)sh.img.f32(0x9bc), sh.img.f64(0x948), (int)sh.img.u8(0x958), (int)sh.img.u8(0x959)); std::fclose(lf); }
                } else ++g_shCol.seedSlopeMiss;
            }
        }
    }
    if (s.mode == 5 && s.rHover > 0) {
        const double tw = timeWarpAt((double)s.xAbs, g_warpOffChan && !g_rotQ.empty() ? (int)s.rotChan : -1);
        const float dtS = (tw != 1.0) ? (float)(0.25 * (double)(float)tw) : 0.25f;
        const double inc = (double)((dtS * 0.9f) * 0.1f);
        const int spent = std::max(0, (int)robotHoverTicks(tw) - (int)s.rHover);
        double w = 0.0;
        for (int k = 0; k < spent; ++k) w += inc;
        sh.img.f64(0x838, w);
        sh.img.u8(0x9a4, 0);
    }

    const bool ringP2 = sh.p2Phase;
    if (!ringP2) {
    if (!T.W.actIdx.empty()) sh.activatedChanged();
    for (uint32_t i : T.W.actIdx) T.world[i].activated = false;
    T.W.actIdx.clear();
    }

    {
        const int fired[5] = {s.usedOrb ? s.usedOrb->uid : -1, s.usedOrbOld, s.usedOrbHist[0], s.usedOrbHist[1], s.usedOrbHist[2]};
        if (sh.fireOrder.empty()) for (int u : fired) if (u >= 0) sh.fireOrder.push_back(u);
        for (int u : fired) {
            const auto it = g_shBase.idx.find(u);
            if (u < 0 || it == g_shBase.idx.end() || T.world[it->second].multiAct) continue;
            if (ringP2) { sh.act2.insert(u); continue; }
            T.world[it->second].activated = true;
            T.W.noteTrue((uint32_t)it->second);
            T.W.actIdx.push_back((uint32_t)it->second);
        }
        if (!T.W.actIdx.empty()) sh.activatedChanged();
    }
    if (!second) {

        thread_local std::vector<uint32_t> fbIdx; thread_local uint64_t fbGen = ~0ull; thread_local size_t fbN = 0;
        if (fbGen != g_shBaseGen || fbN != T.world.size()) {
            fbIdx.clear(); fbGen = g_shBaseGen; fbN = T.world.size();
            for (size_t i = 0; i < T.world.size(); ++i) if (T.world[i].type == 0x28 && (T.world[i].objectId == 0x815 || T.world[i].objectId == 0xe3d)) fbIdx.push_back((uint32_t)i);
        }
        if (!fbIdx.empty()) {
            gdcol::Mem tmp = sh.img;
            tmp.i32(0xb90, 0); tmp.f32(0xb94, 0.f); tmp.f32(0xb98, 0.f);
            gdcol::Ctx cc(tmp);
            cc.L = sh.L; cc.objs = &T.world;
            std::vector<gdcol::GObj*> cand, solids, hazards;
            for (uint32_t i : fbIdx) cand.push_back(&T.world[i]);
            gdcol::collisionCheckObjects(cc, 0.25f, cand, solids, hazards);
            if (tmp.i32(0xb90) > 0) {
                std::memcpy(sh.img.b.data() + 0xb90, tmp.b.data() + 0xb90, 4);
                std::memcpy(sh.img.b.data() + 0xb94, tmp.b.data() + 0xb94, 8);
                std::memcpy(sh.img.b.data() + 0xba8, tmp.b.data() + 0xba8, 8);
                ++g_shCol.seedForce;
            }
        }
    }
    if (!second && !s.dual) {

        thread_local std::vector<uint32_t> rgIdx; thread_local uint64_t rgGen = ~0ull; thread_local size_t rgN = 0;
        if (rgGen != g_shBaseGen || rgN != T.world.size()) {
            rgIdx.clear(); rgGen = g_shBaseGen; rgN = T.world.size();
            for (size_t i = 0; i < T.world.size(); ++i) { const int ty = T.world[i].type; if (ty == 0xb || ty == 0xc || ty == 0xd || ty == 0x1d || ty == 0x20 || ty == 0x23 || ty == 0x24 || ty == 0x25 || ty == 0x26 || ty == 0x2b || ty == 0x2e) rgIdx.push_back((uint32_t)i); }
        }
        if (!rgIdx.empty()) {
            gdcol::Mem tmp = sh.img;
            tmp.u8(0x992, 0);
            gdcol::Ctx cc(tmp);
            cc.L = sh.L; cc.objs = &T.world;
            std::vector<gdcol::GObj*> cand, solids, hazards;
            for (uint32_t i : rgIdx) cand.push_back(&T.world[i]);
            gdcol::collisionCheckObjects(cc, 0.25f, cand, solids, hazards);
            for (int u : cc.ringsTouched) { sh.rt.touched(u); ++g_shCol.seedRing; }

            if (!(s.mode == 1 || s.mode == 3)) sh.rt.now.clear();
        }
    }
    static const char* const envSeedDbgLogP2 = std::getenv("SEEDDBG_LOG");
    if (second) if (const char* sdl = envSeedDbgLogP2) if (std::FILE* lf = std::fopen(sdl, "a")) { std::fprintf(lf, "p2seed t %lld mode %d y %.4f vy %.4f grounded %d snapObj %d snapDist %.4f flip %d G %d SnappedTo %lld Collided %lld\n", (long long)t, (int)s.mode, (double)s.y, (double)s.vy, (int)s.grounded, s.snapObj ? s.snapObj->uid : -1, (double)s.snapDist, (int)s.flip, (int)sh.img.u8(po::G), (long long)sh.img.get<int64_t>(po::SnappedTo), (long long)sh.img.get<int64_t>(po::Collided)); std::fclose(lf); }
    sh.platformerNoted = true;
    sh.seedTurnX = 0.0f;
    if (sh.img.u8(po::Sideways) && !second) {
        float best = 0.0f;
        for (size_t k = 0; k < g_rotQ.size() && k < 64; ++k) {
            const RotQEntry& e = g_rotQ[k];
            if (e.id != 2900 || e.rotIdx < 0 || e.chanOnly || !((s.rotSpent >> k) & 1ull)) continue;
            const RotTrig& r = g_rotTrig[(size_t)e.rotIdx];
            if (r.frame == (int)s.frame && (float)r.cx > best) best = (float)r.cx;
        }
        if (best > 0.0f) best = std::min(best, slPlayerLeft(sh.img));
        sh.seedTurnX = best;
    }
    sh.seedChan = sh.L.chan; sh.seedMemory((g_seedHistT0 >= 0 && t == g_seedHistT0 && s.spiderJumpT == 0 && !second) || ((s.tpSkip & 8) != 0 && !second) || (movedAfterPass && !second));

    const bool levelStart = t <= 1;
    if (levelStart) { sh.ever.clear(); sh.gate.clear(); }
    for (auto it = sh.ever.begin(); it != sh.ever.end();) {
        const long long wi = sh.worldIndexOf(*it);
        if (wi >= 0 && T.W.mover[(size_t)wi] && !sh.gate.count(*it)) it = sh.ever.erase(it); else ++it;
    }

    if (!levelStart) {
        const float left = slPlayerLeft(sh.img);
        for (const auto& pr : g_shGpUid) {
            if (!s.portalLatch.test(pr.first)) continue;
            const auto it = g_shBase.idx.find(pr.second);
            if (it == g_shBase.idx.end()) continue;
            const gdcol::GObj& G = (g_shBase.mover[it->second] && (it->second >= T.seen.size() || !T.seen[it->second])) ? g_shBase.objs[it->second] : T.world[it->second];
            if (G.rx + G.rw >= left) sh.ever.insert(pr.second);
        }
    }
    if (!levelStart && g_spentPadSeed) {
        const float left = slPlayerLeft(sh.img);
        for (int su : g_spentPad) {
            const auto it = g_shBase.idx.find(su);
            if (it == g_shBase.idx.end()) continue;
            const gdcol::GObj& G = (g_shBase.mover[it->second] && (it->second >= T.seen.size() || !T.seen[it->second])) ? g_shBase.objs[it->second] : T.world[it->second];
            if (G.multiAct) continue;
            if (G.rx + G.rw >= left) sh.ever.insert(su);
        }
    }
    sl = ShadowLite{};
    if (!levelStart && !(sh.img.u8(po::Sideways) && sh.seedTurnX <= 0.0f)) {
        sl.everW = (sh.img.u8(po::Sideways)) ? sh.seedTurnX : slPlayerLeft(sh.img); sl.flags2 |= kSlEverW;

        if (!sh.img.u8(po::Sideways) && sh.img.u8(po::Leftward)) { sl.everWr = slPlayerLeft(sh.img) + SelfShadow::playerWidthOf(sh.img); sl.flags3 |= kSl3EverRev; }
    }

    const bool fxApply = g_shadowSupply;
    if (fxApply && t_fixDelta) {
        setPosition(sh.img, sh.img.f32(po::PosX), s.y + t_fixDy);
        sh.img.f64(po::Vy, (double)(s.vy + t_fixDvy));
        if (t_fixG != 255) sh.img.u8(po::G, t_fixG ? 1 : 0);
        ++g_shStats.supFixDelta;
    }
    slPack(sh, T.W, sl);
    if (s.action) sl.flags2 |= kSlLastBtn;
    ShadowLayer own;
    own.heightKnown = false;

    own.freeMode = (s.bandBranch & kBandFreeKnown) && (s.bandBranch & kBandFree);
    own.dual = g_shadowDual && s.dual;
    slPackLayer(own, sl);
}

inline void shadowSeedFromFile(ShadowThread& T, const State& s, gdcol::ShadowLite& sl) {
    using namespace gdcol;
    const ShadowBase& B = g_shBase;
    SelfShadow& sh = T.sh;
    sh.img.b = B.seedImg;
    if (B.seedHasSlots)
        for (size_t off : {(size_t)0x5e8, (size_t)0x5f0, (size_t)0x600, (size_t)0x608, (size_t)0x610, (size_t)0x618, (size_t)0x680, (size_t)0x890}) {
            auto it = B.seedSlots.find(off);
            sh.img.put<int64_t>(off, it == B.seedSlots.end() ? 0 : (int64_t)it->second + 1);
        }
    sh.rt.arr = B.seedArr;
    sh.rt.now = B.seedNow;
    sh.usedRings = B.seedUsed;
    for (int k = 1; k <= 3; ++k) sh.holding[k] = B.seedHold.size() >= 3 && B.seedHold[(size_t)k - 1] == '1';
    sh.layerTime = sh.img.f64(po::Time) - sh.stepSeconds;
    sh.dashOn = false; sh.dashFirstDone = false; sh.dashRot = 0.f; sh.dashElapsed = 0.f; sh.dashSpinRate = 0.f;
    sh.speedDirty = false; sh.pendingSpeed = 1.0f;
    sh.frameSteps = 0; sh.prevFrameSteps = 4;
    sh.platformerNoted = true;
    if (!T.W.actIdx.empty()) sh.activatedChanged();
    for (uint32_t i : T.W.actIdx) T.world[i].activated = false;
    T.W.actIdx.clear();
    sh.seedTurnX = 0.0f; sh.seedMemory();
    sl = ShadowLite{};
    slSeedRule(sh, T.W, sl);
    ShadowLayer own;
    if (B.lyHave) {
        own.seed(B.lyFree, B.ly312, B.lyDual, B.ly310, B.ly308, B.lyW764, B.lyZoom, 0.0f, false, B.lyMin, B.lyMax);
        own.seedFlip(B.ly418, B.lyFlip);
    }
    sh.L = shadowLayerFor(own, s, B.seedT);
    SelfIn in; in.dt = t_shDt;
    in.tick = B.seedT;
    in.press1 = (uint8_t)B.seedPress;
    in.release1 = (uint8_t)B.seedRelease;
    SelfOut out;
    sh.stepHead(in, out);

    const bool fxApply = g_shadowSupply;
    if (fxApply && t_fixDelta) {
        setPosition(sh.img, sh.img.f32(po::PosX), s.y + t_fixDy);
        sh.img.f64(po::Vy, (double)(s.vy + t_fixDvy));
        if (t_fixG != 255) sh.img.u8(po::G, t_fixG ? 1 : 0);
        ++g_shStats.supFixDelta;
    }
    slPack(sh, T.W, sl);
    if (sh.holding[1]) sl.flags2 |= kSlLastBtn;
    slPackLayer(own, sl);
}

inline int shadowDualLoad(ShadowThread& T, const State& s, long long t, bool atAnchor, gdcol::ShadowLite& sl2) {
    using namespace gdcol;
    DualShadow& ds = T.ds;
    SelfShadow& sh = T.sh;
    ds.sh = &sh;
    sh.dualH = nullptr;
    ds.twoPlayer = g_twoPlayer != 0;

    ds.ghost2 = g_twoPlayer != 0 && g_ghostOn;
    {
        const uint8_t sq = g_enablePlayerSqueeze ? 0 : 1;
        if (ds.tmpl.size() > 0xc48) ds.tmpl[0xc48] = sq;
        if (ds.two.img.b.size() > 0xc48) ds.two.img.b[0xc48] = sq;
    }
    {
        PlayerSlot& p = ds.two;

        if (T.dualSlotClean && !ds.everBorn && p.img.b.size() == ds.tmpl.size()) {
            std::memcpy(p.img.b.data() + 0x9d8, ds.tmpl.data() + 0x9d8, 16);
            static const bool check = std::getenv("ST_DUALCHECK") != nullptr;
            if (check && (p.img.b != ds.tmpl || !p.rt.arr.empty() || !p.rt.now.empty() || !p.usedRings.empty() || !p.gate.empty() || !p.ever.empty() || !p.atButtons.b.empty() || !p.atEntry.b.empty() || !p.atExit.b.empty() || p.ptButtons.ok || p.ptEntry.ok)) {
                std::fprintf(stderr, "ST_DUALCHECK: player 2's slot is not the template at t=%lld\n", t);
                std::abort();
            }
        } else p.img.b.assign(ds.tmpl.begin(), ds.tmpl.end());
        T.dualSlotClean = true;
        p.rt.arr.clear(); p.rt.now.clear();
        p.usedRings.clear(); p.gate.clear(); p.ever.clear(); p.everRule = SelfShadow::EverRule{};
        p.fireOrder.clear();
        for (int k = 0; k < 4; ++k) p.holding[k] = false;
        p.dashRot = 0.0f; p.dashElapsed = 0.0f; p.dashSpinRate = 0.0f;
        p.dashOn = false; p.dashFirstDone = false;
        p.speedDirty = false; p.pendingSpeed = 1.0f;
        p.atButtons.b.clear(); p.atEntry.b.clear(); p.atExit.b.clear(); p.ptButtons = {}; p.ptEntry = {};
    }
    ds.active = false; ds.everBorn = false; ds.born = false; ds.ended = false;
    sh.act2.clear(); sh.p2Phase = false;
    if (!s.dual) return 0;
    sl2 = ShadowLite{};
    int how = -1;
    const ShadowLite* p = slOf(s.slRef2);
    if (p && (p->flags & kSlValid) && !(p->flags & (kSlOverflow | kSlAmbiguous))) {
        std::memcpy(static_cast<void*>(&sl2), p, sizeof sl2);
        swapPlayer(sh, ds.two);
        slUnpackKeepFire(sl2, g_shBase.tmpl, T.W, sh, (float)s.xAbs - 600.0f, false);
        for (int i = 0; i < sl2.nAct; ++i) sh.act2.insert(sl2.act[i]);
        swapPlayer(sh, ds.two);
        how = 1;
    } else if (atAnchor && !g_shBase.seedSnap2.empty()) {
        const auto parts = shstep::split(g_shBase.seedSnap2, ';');
        if (parts.size() >= 5) {
            swapPlayer(sh, ds.two);
            sh.img.b = shstep::unhex(parts[0]);
            sh.rt.arr.clear(); sh.rt.now.clear(); sh.usedRings.clear();
            { std::istringstream is(parts[1]); std::string tok; while (is >> tok) { const auto fs = shstep::split(tok, ':'); if (fs.size() >= 4) sh.rt.arr.push_back(std::atoi(fs[0].c_str())); } }
            { std::istringstream is(parts[2]); int u; while (is >> u) sh.usedRings.insert(u); }
            { std::istringstream is(parts[3]); int u; while (is >> u) sh.rt.now.insert(u); }
            for (int k = 1; k <= 3; ++k) sh.holding[k] = parts[4].size() >= 3 && parts[4][(size_t)k - 1] == '1';
            std::map<size_t, int> slots;
            if (parts.size() > 5) { std::istringstream is(parts[5]); std::string tok; while (is >> tok) { const auto fs = shstep::split(tok, ':'); if (fs.size() == 2) { const int u = std::atoi(fs[1].c_str()); if (u >= 0) slots[(size_t)std::strtoull(fs[0].c_str(), nullptr, 16)] = u; } } }
            for (size_t off : {(size_t)0x5e8, (size_t)0x5f0, (size_t)0x600, (size_t)0x608, (size_t)0x610, (size_t)0x618, (size_t)0x680, (size_t)0x890}) { auto it = slots.find(off); sh.img.put<int64_t>(off, it == slots.end() ? 0 : (int64_t)it->second + 1); }
            sh.dashOn = false; sh.dashFirstDone = false; sh.dashRot = 0.f; sh.dashElapsed = 0.f; sh.dashSpinRate = 0.f; sh.speedDirty = false; sh.pendingSpeed = 1.0f;
            sh.seedTurnX = 0.0f; sh.seedMemory();
            sl2.everW = slPlayerLeft(sh.img); sl2.flags2 |= kSlEverW;

            if (sh.img.u8(po::Leftward) != 0 && !sh.img.u8(po::Sideways)) {
                sl2.everWr = slPlayerLeft(sh.img) + SelfShadow::playerWidthOf(sh.img);
                sl2.flags3 |= kSl3EverRev;
            } else { sl2.everWr = 0.0f; sl2.flags3 = (uint8_t)(sl2.flags3 & ~kSl3EverRev); }
            {
                const ShadowBase& B = g_shBase;
                ShadowLayer own;
                if (B.lyHave) { own.seed(B.lyFree, B.ly312, B.lyDual, B.ly310, B.ly308, B.lyW764, B.lyZoom, 0.0f, false, B.lyMin, B.lyMax); own.seedFlip(B.ly418, B.lyFlip); }
                sh.L = shadowLayerFor(own, s, B.seedT);
                sh.layerTime = sh.img.f64(po::Time) - sh.stepSeconds;
                sh.frameSteps = 0; sh.prevFrameSteps = 4;
                SelfIn in; in.dt = t_shDt;
                in.tick = B.seedT;
                in.press1 = (uint8_t)B.seedPress;
                in.release1 = (uint8_t)B.seedRelease;
                SelfOut out;
                sh.stepHead(in, out);
            }
            swapPlayer(sh, ds.two);
            how = 2;
        }
    }
    if (how < 0) {
        State s2 = s;
        swapHalves(s2);
        if (s.frame == 0 && s.dx2 != 0.f) s2.xAbs = s.xAbs + s.dx2;
        if (s.frame == 0) s2.rev = s.rev2;
        const double lt = sh.layerTime; const int fs = sh.frameSteps, pf = sh.prevFrameSteps;
        swapPlayer(sh, ds.two);
        shadowSeedFromModel(T, s2, t, sl2, true);
        if (s.frame == 0) sh.img.u8(po::Leftward, s.rev2 ? 1 : 0);
        if (s.frame == 0 && s.rev2) {
            sl2.everWr = slPlayerLeft(sh.img) + SelfShadow::playerWidthOf(sh.img);
            sl2.flags3 |= kSl3EverRev;
        }
        swapPlayer(sh, ds.two);
        sh.layerTime = lt; sh.frameSteps = fs; sh.prevFrameSteps = pf;
        how = 3;
    }
    if (how != 3 && ds.two.fireOrder.empty()) {
        const int fired2[5] = {s.usedOrb2 ? s.usedOrb2->uid : -1, s.usedOrbOld2, s.usedOrbHist2[0], s.usedOrbHist2[1], s.usedOrbHist2[2]};
        for (int u : fired2) if (u >= 0) ds.two.fireOrder.push_back(u);
    }
    {
        const double x2 = crossXOf((double)s.xAbs, g_tpBack ? s.tpBack : 0);
        double v2 = gravMod2At(x2);
        if (g_seedGmod2Known) {
            bool crossed = false; double m = 1.0;
            for (const auto& g : g_gravTrigs2) { if (g.cx > x2) break; if (g.cx > g_seedGmod2X) { m = g.mod; crossed = true; } }
            v2 = crossed ? m : (double)g_seedGmod2Milli / 1000.0;
        }
        if (g_dualGravTouch && g_gravTouch && s.gravTouch2 && s.gravTouch2 <= g_gravTouchBoxes.size()) {
            const GravTouchBox& tb = g_gravTouchBoxes[(size_t)s.gravTouch2 - 1];
            if (tb.uid >= 0 && tb.ringUid < 0) {
                double last2 = -1e300;
                for (const auto& g : g_gravTrigs2) { if (g.cx > x2) break; last2 = g.cx; }
                if (last2 < tb.cx - tb.hw) v2 = tb.mod;
            }
        }
        ds.two.img.f32(0xb8c, (float)v2);
    }
    if (g_fixGravityBug != 0) ds.two.img.u8(0x561, 1);
    ds.active = true; ds.everBorn = true;
    return how;
}

struct ShadowProf {
    bool on = std::getenv("SHSTEP_PROF") != nullptr;
};
inline ShadowProf g_shProf;
struct ShProfTl { long long ns[10] = {}; };
struct ShProfReg { std::mutex m; std::vector<ShProfTl*> all; };
inline ShProfReg& shProfReg() { static ShProfReg r; return r; }
inline ShProfTl& shProfTl() {
    static thread_local ShProfTl* t = [] { ShProfTl* p = new ShProfTl(); ShProfReg& r = shProfReg(); std::lock_guard<std::mutex> lk(r.m); r.all.push_back(p); return p; }();
    return *t;
}
inline ShProfTl shProfSum() { ShProfTl s; ShProfReg& r = shProfReg(); std::lock_guard<std::mutex> lk(r.m); for (const ShProfTl* p : r.all) for (int k = 0; k < 10; ++k) s.ns[k] += p->ns[k]; return s; }
struct ShadowProfMark {
    bool on;
    std::chrono::steady_clock::time_point last;
    explicit ShadowProfMark(bool o) : on(o) { if (on) last = std::chrono::steady_clock::now(); }
    void operator()(int k) {
        if (!on) return;
        const auto n = std::chrono::steady_clock::now();
        shProfTl().ns[k] += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(n - last).count();
        last = n;
    }
};

inline int ctrlEdgeOf(bool wasOff, bool nowOff) { return nowOff == wasOff ? 0 : (nowOff ? 1 : 2); }

inline int shadowTpBackIdx(int uid) {
    const int i = tpBackObjIdx(uid);
    if (i >= 0) return i;
    for (const TpTrig& t : g_tpTrigs) if (t.uid == uid) return t.backIdx;
    return -1;
}

inline FILE* shDebugOut() {
    static FILE* f = [] { const char* p = std::getenv("SHSTEP_DEBUG_FILE"); FILE* h = p ? std::fopen(p, "a") : nullptr; if (h) std::setvbuf(h, nullptr, _IONBF, 0); return h ? h : stderr; }();
    return f;
}

inline bool shDebugAt(long long t) {
    static const std::pair<long long, long long> r = [] { long long lo = -1, hi = -2; if (const char* e = std::getenv("SHSTEP_DEBUG")) std::sscanf(e, "%lld,%lld", &lo, &hi); return std::make_pair(lo, hi); }();
    return t >= r.first && t <= r.second;
}

inline bool tpWalkReversed(uint16_t rotRev, int chan) {
    if (g_rotQueue && !g_rotQ.empty()) { const int sl = g_rotChanWide ? rotSlotOf(chan) : (chan & 15); return sl >= 0 && ((rotRev >> sl) & 1u) != 0; }
    for (const RotTrig& r : g_rotTrig)
        if (r.gndDir == 2 || r.gndDir == 3) return true;
    return false;
}

inline thread_local bool t_shMemoHit = false;

struct ShadowRotHold {
    bool valid = false;
    long long t = 0;
    uint64_t bits = 0;
    float x = 0, y = 0;
    double vy = 0;
    uint8_t up = 0, left = 0, side = 0, grounded = 0, mini = 0, boost = 0, dashing = 0;
    int mode = 0;
    float rot = 0, dx = 0;
    float rotStep = 0;
    float dashSlope = 0;
};

inline float shBallStakeOf(const gdcol::Mem& P) {
    const float w = P.f32(0x728);
    if (w == 0.0f) return 0.0f;
    return std::fabs(w * (P.u8(0x670) ? P.f32(0x72c) : 1.0f)) / kTicksPerSecondF;
}
inline thread_local ShadowRotHold t_shRotHold;

struct ShadowTrigBand { bool valid = false; float f = 0.f, c = 0.f; };
inline thread_local ShadowTrigBand t_shTrigBand;

inline void portalStateDerive(const State& s, const ShadowThread& T, const gdcol::SelfShadow& sh, State& d, long long tickForDbg = -1) {
    const gdcol::Mem& P = sh.img;
    const int a = P.i32(0xb84), g = P.i32(0xb88);
    d.armT = a > 0 ? (uint8_t)std::max(0, kArmTicks - a) : (uint8_t)kArmTicks;
    d.fgArm = g > 0 ? (uint8_t)kArmTicks : (uint8_t)0;

    {
        const int b = P.i32(0xb80);
        if (b > 0) d.slideT = (uint8_t)std::max(0, kArmTicks - b);
        else if (d.slideT < (uint8_t)kArmTicks) d.slideT = (uint8_t)kArmTicks;
    }
    GravLatch L = s.portalLatch;
    for (const auto& pr : g_shGpUid) for (const auto& fr : T.outs[1].fired) if (fr.first >= 1000 && fr.second == pr.second) L.set(pr.first);

    if (g_slopeDbg && tickForDbg >= 0)
        for (const auto& pr : g_shGpUid) for (const auto& fr : T.outs[1].fired)
            if ((fr.first >= 1000 || s.portalLatch.test(pr.first)) && fr.second == pr.second)
                std::printf("gplatch half=0 t=%lld uid=%d bit=%d spent=%d mask=%s\n", tickForDbg, pr.second, pr.first, fr.first >= 1000 ? 0 : 1, gravLatchHex(s.portalLatch).c_str());
    d.portalLatch = L;
}

inline uint8_t bandTimerDerive(const State& s, const gdcol::ShadowLayer& L) {
    uint8_t a = g_staticCamCol ? bandAnimStep(s.bandAnim) : s.bandAnim;
    if (L.animEvent) a = bandAnimStart(L.animIn);
    return a;
}

inline void portalDeriveClocks(const State& s, const State& c, uint8_t& flipT, uint8_t& modeT) {
    flipT = (gdUpOf(c) != gdUpOf(s)) ? 0 : (uint8_t)std::min<int>(kFlipGraceTicks, (int)s.flipT + 1);
    modeT = (c.mode != s.mode) ? 0 : (uint8_t)std::min<int>(kFlipGraceTicks, (int)s.modeT + 1);
}

inline const Obj* shadowObjByUid(int uid, int frame = 0) {

    static std::mutex mu; static const Level* lvC[4] = {nullptr, nullptr, nullptr, nullptr}; static unsigned long long lvG[4] = {0, 0, 0, 0}; static std::unordered_map<int, const Obj*> map[4];
    std::lock_guard<std::mutex> lk(mu);
    const int f = frame & 3;
    const Level* lv = levelOfFrame(f);
    if (!lv) return nullptr;
    if (lv != lvC[f] || lvG[f] != g_levelGen) {
        lvC[f] = lv; lvG[f] = g_levelGen; map[f].clear();
        const std::vector<Obj>* ls[8] = {&lv->objs, &lv->portals, &lv->pads, &lv->orbs, &lv->speeds, &lv->slopes, &lv->coins, &lv->dyn.objs};
        for (const auto* v : ls) for (const Obj& o : *v) map[f].emplace(o.uid, &o);
    }
    const auto it = map[f].find(uid);
    return it == map[f].end() ? nullptr : it->second;
}

inline void eventsOfPass(const gdcol::SelfShadow& sh, const std::vector<std::pair<int, int>>& fired, std::vector<gdev::EvTok>& out, const std::vector<int>* fire2 = nullptr, bool dash1 = true, bool dash2 = true) {
    out.clear();
    gdev::eventsOfFired(fired, out);
    bool* dashNow = &dash1;
    const auto ring = [&](int uid) {
        const Obj* ro = shadowObjByUid(uid);
        gdev::eventsOfRing(uid, ro ? (int)ro->type : -1, *dashNow, out);
    };
    if (g_shadowRingRefire) {
        const std::vector<int>& L = gdcol::t_ringLog;
        for (size_t i = 0; i < L.size(); ++i) if (std::find(L.begin(), L.begin() + (std::ptrdiff_t)i, L[i]) == L.begin() + (std::ptrdiff_t)i) ring(L[i]);
        return;
    }
    const std::vector<int>& F = sh.fireOrder;
    size_t added = 0;
    for (; added < F.size(); ++added) if (!t_evPreFire.empty() && F[added] == t_evPreFire[0]) break;
    for (size_t i = added; i-- > 0;) ring(F[i]);
    dashNow = &dash2;
    if (fire2) {
        const std::vector<int>& F2 = *fire2;
        size_t added2 = 0;
        for (; added2 < F2.size(); ++added2) if (!t_evPreFire2.empty() && F2[added2] == t_evPreFire2[0]) break;
        for (size_t i = added2; i-- > 0;) ring(F2[i]);
    }
}

inline void collisionEventsDerive(const State& s, const State& c, const gdcol::Mem& P, const ShadowThread& T, State& d);
inline void collisionEventsDerive2(const State& s, const State& c, const gdcol::Mem& P, State& d);
inline void inputHsDerive(const State& c, const gdcol::Mem& P, bool second, State& d);
inline void staleDerive(const State& s, const State& c, const gdcol::SelfShadow& sh, State& d);

struct StaleBooks { decltype(State::revOff) revOff{}; decltype(State::spiderJumpT) spiderJumpT{}; decltype(State::rHover) rHover{}; };
template <class Out> inline void staleDeriveTo(const State& s, const State& c, const gdcol::SelfShadow& sh, Out& d);
inline void probeDumpLineage(const State& s, int input, long long t, int why, int uid);
inline thread_local bool t_gravLateRe = false;
inline State shadowAdvanceImpl(const State& s, int input, const StepCtx& K, bool& dead, int input2) {

    if (g_gravLate && g_gravTouch && g_gravEventsHook && !t_gravLateRe && s.frame == 0 && !s.dual && g_tpEventsSupplyOn())
    {

        size_t last = 0;
        for (const int guid : g_gravEventsHook((long long)K.t)) {
            if (guid >= 0) continue;
            for (size_t bi = 0; bi < g_gravTouchBoxes.size(); ++bi) if (g_gravTouchBoxes[bi].uid == -guid - 1) { last = bi + 1; break; }
        }
        if (last && s.gravTouch != (uint8_t)last) {
            State s2 = s;
            s2.gravTouch = (uint8_t)last;
            t_gravLateRe = true;
            State r = shadowAdvanceImpl(s2, input, K, dead, input2);
            t_gravLateRe = false;
            return r;
        }
    }    using namespace gdcol;
    t_shMemoHit = false;
    t_bodyFiredOut.valid = false;
    t_shRotHold.valid = false;
    t_shTrigBand.valid = false;
    t_rotBookOn = false; t_rotBookBits = 0;
    ShadowProfMark pm(g_shProf.on);

    const int in2e = !g_twoPlayer ? -1 : g_ghostOn ? ghostLevelAt((long long)K.t) : input2 >= 0 ? input2 : g_p2ReplayLvl.empty() ? -1 : secondLevelAt((long long)K.t);
    {
        t_trigBefore.valid = true; t_trigBefore.trig = s.trig; t_trigBefore.trigT = s.trigT; std::memcpy(t_trigBefore.fireB, s.fireB, sizeof(s.fireB)); t_trigBefore.preY = (double)s.y;
    }
    {

        const bool wave = s.mode == 4;
        auto gateFor = [&](bool half2, int in, bool& g) {
            g = false;
            if (g_stopJump && s.pcRel && in) in = 0;
            if (!wave && ctrlBodyInputOffAt(K.t, half2)) { in = 0; g = true; }
            if (!wave && !half2 && g_rotTrig.empty() && ctrlTrigInputOff(K.t, K.x, K.xPrev)) { in = 0; g = true; }
            if (!wave && !half2 && s.frame == 0 && !s.rev && ctrlWinXInputOff(K.t, K.xPrev)) { in = 0; g = true; }
            if (wave && !half2 && s.frame == 0 && !s.rev && ctrlWinXOffNow(K.t, K.x)) { in = 0; g = true; }
            if (wave && ctrlOffNowAt(K.t, half2, K.x)) { in = 0; g = true; }
            uint8_t ctrlTNow = s.ctrlT;
            if (wave && !half2 && !g_rotTrig.empty() && s.frame == 0 && !s.dual) { const int cr = ctrlChanCrossed(K.xPrev, K.x, (int)s.rotChan, s.rev != 0); if (cr >= 0) ctrlTNow = (uint8_t)cr; }
            if (g_ctrlWinRelease && ctrlTNow && !half2 && !s.dual && g_seedHistT0 >= 0 && (long long)K.t <= g_ctrlTrigFrom && ctrlWinReleasedAt((long long)K.t, g_seedHistT0)) { ctrlTNow = 0; g_ctrlWinReleasedN.fetch_add(1, std::memory_order_relaxed); }
            if (ctrlTNow && !half2) { in = 0; g = true; }
            if (g_ctrlCrossDual && half2 && s.ctrlT2) { in = 0; g = true; }
            return in;
        };
        bool g1 = false, g2 = false;
        const int in1 = gateFor(false, input, g1);
        int inLast = in1; bool gLast = g1;
        if (s.dual && g_shadowDual) {
            const int r2 = gateFor(true, in2e >= 0 ? in2e : input, g2);
            if (in2e < 0) { inLast = r2; gLast = g2; }
            t_ctrlGateP2 = g2;
        }
        t_ctrlGateP1 = g1; t_ctrlGateNow = gLast; t_inputEff = inLast; t_inputEffValid = true;
        t_ctrlLoopRan = !g_ctrlTouchBoxes.empty() && s.frame == 0; t_ctrlBoxApplied = false; t_ctrlPreBox = s.ctrlT;
        { t_gravLoopRan = g_gravTouch && !g_gravTouchBoxes.empty() && s.frame == 0 && (!s.dual || g_dualGravTouch); t_gravBoxApplied = 0; t_gravPreBox = s.gravTouch; t_gravEvent = 0; }
    }
    State c = s;
    {
        double pwx = (double)s.xAbs, pwy = (double)s.y;
        if (const int pf = shFrameOf(s)) fromFrame(pf, (double)s.xAbs, (double)s.y, pwx, pwy);
        c.prevWX = (float)pwx; c.prevWY = (float)pwy;
    }

    {
        t_fixIn2 = -1; t_fixKill = false; t_fixDelta = false; g_fxBlockedUid = -1;
        if (!g_fixups.empty() && !s.dual) {
            const Obj* dyn = nearDynObjectPtr(s, K);
            if (!dyn) { State fc = s; bool fd = false; applyFixup(s, input, fc, fd, true, &K); }
            else if (findFixup(g_fixupKills, s, input) || findFixup(g_fixupDeltas, s, input)) g_fxBlockedUid = dyn->uid;
            if (g_fxWatchT >= 0 && K.t >= g_fxWatchT - 1 && K.t <= g_fxWatchT + 1)
                std::fprintf(stderr, "fxshadow: Kt=%lld xAbs=%.4f y=%.4f vy=%.4f in=%d mode=%d flip=%d g=%d nearDyn=%d kill=%d delta=%d\n", (long long)K.t, (double)s.xAbs, (double)s.y, (double)s.vy, input, (int)s.mode, (int)s.flip, (int)s.grounded, dyn ? 1 : 0, (int)t_fixKill, (int)t_fixDelta);
        }
    }

    pm(0);
    auto unsupported = [&](int kind) {
        ++g_shUnsup[kind];
        static std::atomic<unsigned> told{0};
        if (!(told.fetch_or(1u << kind) & (1u << kind))) std::printf("shadowstep: UNSUPPORTED state (%s) at t=%lld: this branch ends here (no old tick to hand it to)\n", kShUnsupName[kind], (long long)K.t);
        if (shDebugAt(K.t)) std::fprintf(shDebugOut(), "shstep t=%lld UNSUPPORTED (%s)\n", K.t, kShUnsupName[kind]);
        c.slRef = 0; c.slRef2 = 0; dead = true;
        return c;
    };
    if (!g_shBase.ok) return unsupported(0);
    ++g_shStats.eligible;
    if (g_shadowSDiff) {
        ShadowSDiff& Q = g_shSd;
        ++Q.n;
        if (s.dual != c.dual) ++Q.dual;
        if (s.rev != c.rev) ++Q.rev;
        if (s.frame != c.frame) ++Q.frame;
        if (s.rotChan != c.rotChan) ++Q.rotChan;
        if (s.mode != c.mode) ++Q.mode;
        if (s.flip != c.flip) ++Q.flip;
        if (s.mini != c.mini) ++Q.mini;
        const bool dualOnQ = g_shadowDual;
        auto declOf = [&](uint8_t dual, uint8_t rev, uint8_t frame) {
            const bool revD = (s.rev || rev) && (s.dual || dual);
            const bool frameStepQ = s.frame != 0 && s.frame == frame && (s.frame == 1 || s.frame == 3) && !s.dual && !dual;
            const bool frameD = (s.frame != 0 || frame != 0) && !frameStepQ;
            return ((s.dual || dual) && !dualOnQ) || frameD || revD || g_platformerMode;
        };
        const bool dC = declOf(c.dual, c.rev, c.frame), dS = declOf(s.dual, s.rev, s.frame);
        if (dC) ++Q.eligC;
        if (dS) ++Q.eligS;
        if (dC != dS) { ++Q.eligDiff; if (dC) ++Q.eligCnotS; else ++Q.eligSnotC; }
    }

    const uint8_t cDual = s.dual, cRev = s.rev, cFrame = s.frame;
    const int cRotChan = (int)s.rotChan;
    const bool dualOn = g_shadowDual;
    const bool revDecl = (s.rev || cRev) && (s.dual || cDual);

    const bool frameStep = s.frame != 0 && s.frame == cFrame && (s.frame == 1 || s.frame == 3) && !s.dual && !cDual;
    const bool frameDecl = (s.frame != 0 || cFrame != 0) && !frameStep;
    if (((s.dual || cDual) && !dualOn) || frameDecl || revDecl || g_platformerMode)
        return unsupported(((s.dual || cDual) && !dualOn) ? 3 : frameDecl ? 1 : revDecl ? 2 : 7);

    const int fr = frameStep ? (int)s.frame : 0;
    auto gdUp = [&](uint8_t flip) -> uint8_t { return shGdUp(fr, flip); };
    auto gdLeft = [&](uint8_t rev) -> uint8_t { return shGdLeft(fr, rev); };
    auto toWorld = [&](double u, double v, double& X, double& Y) { if (fr) fromFrame(fr, u, v, X, Y); else { X = u; Y = v; } };
    auto toFrameXY = [&](double X, double Y, double& u, double& v) { if (fr) toFrame(fr, X, Y, u, v); else { u = X; v = Y; } };

    const double twNow = timeWarpAt((double)s.xAbs, g_warpOffChan && !g_rotQ.empty() ? (int)s.rotChan : -1);
    t_shDt = (twNow != 1.0) ? (float)(0.25 * (double)(float)twNow) : 0.25f;
    t_shSec = (twNow != 1.0) ? ((1.0 / 60.0) * (double)(float)twNow) / kSubstepsPerFrame : (1.0 / 60.0) / kSubstepsPerFrame;
    const auto t0c = std::chrono::steady_clock::now();
    ShadowThread& T = shadowThread();
    SelfShadow& sh = T.sh;
    sh.stepSeconds = t_shSec;
    if (g_shadowAreaYUid != -1 && fr && T.ayDirty) { T.gen = 0; T.ayDirty = false; }
    shadowPlaceMovers(T, K, fr);
    if (g_shadowAreaYUid != -1 && !fr) shadowAreaYPlace(T, K, s);
    shadowApplyTapMoves(T, s);
    if (g_hazRandomUnknown) shadowApplyHazRandom(T, (long long)K.t);
    static const char* const shDbgUid = std::getenv("SHDBG_UID");
    if (const char* ue = shDbgUid) if (shDebugAt(K.t)) { const int u = std::atoi(ue); const long long ix = shadowIdxOf(T, u); if (ix >= 0) std::fprintf(shDebugOut(), "shstep t=%lld mover uid %d: act %d type %d rx %.3f rw %.3f cx %.4f cy %.4f prevCy %.4f ry %.4f rh %.2f inactive %d\n", K.t, u, (int)T.world[(size_t)ix].activated, (int)T.world[(size_t)ix].type, (double)T.world[(size_t)ix].rx, (double)T.world[(size_t)ix].rw, (double)T.world[(size_t)ix].cx, (double)T.world[(size_t)ix].cy, (double)T.world[(size_t)ix].prevCy, (double)T.world[(size_t)ix].ry, (double)T.world[(size_t)ix].rh, (int)T.world[(size_t)ix].inactive); }
    if (const char* ue2 = shDbgUid) if (shDebugAt(K.t)) { const int u2 = std::atoi(ue2); for (const std::vector<const Obj*>* lp : {K.near, K.ports, K.pads, K.orbs, K.slopes, K.speeds}) { if (!lp) continue; for (const Obj* o : *lp) if (o && o->uid == u2) std::fprintf(shDebugOut(), "shstep t=%lld model Obj uid %d: dyn %d recOn %d onNew %d onPrev %d cx %.3f cy %.3f hw %.3f hh %.3f\n", K.t, u2, (int)o->dynObj, (int)o->recOn, (int)o->onNew, (int)o->onPrev, (double)o->cx, (double)o->cy, (double)o->hw, (double)o->hh); } }
    if (fr && T.frameBad) return unsupported(4);

    if (s.snapObj) {
        const long long ix = shadowIdxOf(T, s.snapObj->uid);
        if (ix >= 0 && g_shBase.mover[(size_t)ix]) {
            gdcol::GObj& G = T.world[(size_t)ix];
            const double pdx = s.snapObj->dcx;
            double wcx = s.snapObj->cx, wcy = s.snapObj->cy, wpx = s.snapObj->cx - pdx, wpy = s.snapObj->cy - s.snapObj->dcy;
            if (fr) { fromFrame(fr, s.snapObj->cx, s.snapObj->cy, wcx, wcy); fromFrame(fr, s.snapObj->cx - pdx, s.snapObj->cy - s.snapObj->dcy, wpx, wpy); }
            if (g_noPlaceFormula && !fr) snappedSupplyPlace(s.snapObj->uid, (double)s.snapObj->hh, wcx, wcy, wpx, wpy);
            if (shadowSetMoverCentre(G, g_shBase.objs[(size_t)ix], wcx, wcy)) {
                G.prevCx = (float)wpx; G.prevCy = (float)wpy;
                G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;
                T.sh.moverMoved((size_t)ix);
                T.gen = 0;
            }
        }
    }

    if (!fr) {
        auto rideBox = [&](int uid, bool fresh) {
            const long long ix = shadowIdxOf(T, uid);
            if (ix < 0 || !g_shBase.mover[(size_t)ix]) return;
            gdcol::GObj& G = T.world[(size_t)ix];
            const bool moved = fresh && shadowSetMoverCentre(G, g_shBase.objs[(size_t)ix], s.xAbs, s.y);
            if (!moved && G.inactive == !fresh) return;
            G.prevCx = G.cx; G.prevCy = G.cy;
            G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;
            G.inactive = !fresh;
            T.sh.worldChanged();
            T.sh.moverMoved((size_t)ix);
            T.gen = 0;
        };
        for (const FlipHeadBox& b : g_flipHeadBoxes) if (rideStage(b, (int)K.t + 1) == 1) rideBox(b.uid, s.fgArm == (uint8_t)kArmTicks);
        for (const FlipHeadBox& b : g_nojumpBoxes) if (rideStage(b, (int)K.t + 1) == 1) rideBox(b.uid, true);
        for (const ArmBox& b : g_armBoxes) if (rideStage(b, (int)K.t + 1) == 1) rideBox(b.uid, s.armT == 0);
    }

    float folNew[kFollowYSlots] = {s.followF[0], s.followF[1]}; uint8_t folOk = s.followOk; bool folPlan = false;

    {
        static thread_local std::vector<FollowPlaced> plan;
        followPassPlan(s, K, false, folNew, folOk, plan);
        folPlan = true;
        t_followPlaced = plan;
        t_followFNew[0] = folNew[0]; t_followFNew[1] = folNew[1]; t_followOkNew = folOk;

        static const bool followDump = std::getenv("FOLLOWDUMP") != nullptr;
        if (followDump) for (const FollowPlaced& fp : plan) if (fp.placed) std::fprintf(stderr, "followplaced %lld %d %.4f\n", (long long)K.t, fp.uid, fp.cy);
    }
    if (g_shadowSupply)
        for (const FollowPlaced& fp : t_followPlaced) {
            const long long ix = shadowIdxOf(T, fp.uid);
            if (ix < 0 || !g_shBase.mover[(size_t)ix]) { ++g_shStats.supFolNonMover; continue; }
            gdcol::GObj& G = T.world[(size_t)ix];

            T.gen = 0;
            T.liveList.push_back((uint32_t)ix);
            if (fp.far && (fr || !g_shBase.bigSec[(size_t)ix])) {

                const bool placedInStickyCell = fp.placed && G.spiderSecX >= 0 && G.spiderSecY >= 0;
                if (fp.enabled && (placedInStickyCell || !T.seen[(size_t)ix])) {
                    const double fy = placedInStickyCell ? fp.cy : fp.windowY;
                    double x = fp.cx, y = fy;
                    if (fr) fromFrame(fr, fp.cx, fy, x, y);
                    const float cx = (float)x, cy = (float)y;
                    G.rx += cx - G.cx; G.ry += cy - G.cy;
                    shadowSetMoverCentre(G, g_shBase.objs[(size_t)ix], x, y);
                    G.prevCx = G.cx; G.prevCy = G.cy;
                }
                G.inactive = true; G.farHold = fp.enabled;
                T.sh.moverWritten((size_t)ix); ++g_shStats.supFolFar; continue;
            }
            G.farHold = false;
            if (fp.slope) ++g_shStats.supFolSlope;
            if (fr) {
                double wcx, wcy, wpx, wpy;
                fromFrame(fr, fp.cx, fp.cy, wcx, wcy); fromFrame(fr, fp.cx, fp.cy - fp.dcy, wpx, wpy);
                const bool mv = shadowSetMoverCentre(G, g_shBase.objs[(size_t)ix], wcx, wcy);
                G.prevCx = (float)wpx; G.prevCy = (float)wpy;
                G.rx = G.cx - G.rw * 0.5f; G.ry = G.cy - G.rh * 0.5f;
                G.inactive = !fp.enabled;
                T.sh.moverWritten((size_t)ix);
                if (mv) ++g_shStats.supFolMoved;
                ++g_shStats.supFolPlaced;
                continue;
            }
            const float cy = (float)fp.cy;
            const double dy = g_shBase.objs[(size_t)ix].realDy + (fp.cy - cy);
            const bool moved = G.cy != cy || G.realDy != dy;
            G.cy = cy; G.realDy = dy; G.prevCy = (float)(fp.cy - fp.dcy); G.ry = cy - G.rh * 0.5f;
            G.inactive = !fp.enabled;
            T.sh.moverWritten((size_t)ix);
            if (moved) ++g_shStats.supFolMoved;
            ++g_shStats.supFolPlaced;
        }
    pm(1);
    const bool lat2 = s.mode == 1 || s.mode == 3;

    const bool btn = input != 0;
    if (g_shadowSupply && t_inputEffValid && (t_inputEff != 0) != (input != 0)) ++g_shStats.supGateRefused;

    const bool tapAfterHead = lat2 && btn != (s.action != 0) && !gdtrig::g_togTable.objs.empty();
    std::vector<TapMoverGate> tapBeforeHead;
    shadowApplyTapGates(T, s, lat2 && !tapAfterHead ? input : -1, tapAfterHead ? &tapBeforeHead : nullptr);

    TailMemo& M = T.memo;
    const bool hit = false;
    if (!hit) M.valid = false;
    t_shMemoHit = hit;

    alignas(ShadowLite) unsigned char sl2Raw[sizeof(ShadowLite)];
    ShadowLite& sl2 = *reinterpret_cast<ShadowLite*>(sl2Raw);
    int dualHow = 0;
    if (dualOn) {
        dualHow = shadowDualLoad(T, s, K.t - 1, g_shBase.seedHave && K.t == g_shBase.seedT + 1 && std::fabs(s.xAbs - g_shBase.seedX) < 50.0f, sl2);
        if (dualHow == 3) ++g_shStats.dualSeededModel;
        T.ds.unlinkOpt = unlinkTrigAt((int)s.frame, (double)s.xAbs, (double)s.y);
        T.ds.unlink = dualUnlinkedAt((int)s.frame, (double)s.xAbs, (double)s.y);
    }
    pm(8);

    alignas(ShadowLite) unsigned char slRaw[sizeof(ShadowLite)];
    const ShadowLite* const slStored = slOf(s.slRef);
    ShadowLite& sl = slStored ? *static_cast<ShadowLite*>(std::memcpy(slRaw, slStored, sizeof(ShadowLite))) : *new (slRaw) ShadowLite();
    ShadowLayer own;
    bool exact = false, seededM = false;
    SelfIn inT; inT.dt = t_shDt;
    inT.tick = K.t - 1;
    static const bool dumpGameEvents = [] { const char* e = std::getenv("EVDUMP"); return e && e[0]; }();
    inT.recordGameEvents = dumpGameEvents || gdev::evAnyListened();
    SelfOut& outT = T.outs[1];
    auto appendGameEvents = [&](const SelfOut& out) {
        outT.gameEvents.insert(outT.gameEvents.end(), out.gameEvents.begin(), out.gameEvents.end());
    };

    static thread_local std::vector<int> t_rotSpentUids;
    if (!g_rotQ.empty()) {
        t_rotSpentUids.clear();

        for (size_t k = 0; k < g_rotQ.size() && k < 64; ++k) if (((s.rotSpent >> k) & 1ull) || g_rotQ[k].chanOnly) t_rotSpentUids.push_back(g_rotQ[k].uid);

        if (g_shadowRotBook) for (int su : g_spentRot) t_rotSpentUids.push_back(su);
        inT.rotApply = true; inT.rotSpent = &t_rotSpentUids;
    }

    const bool ctrlOn = g_shadowSupply && !s.dual && !cDual && g_rotTrig.empty() && cFrame == 0;

    const bool dualCtrl = dualOn && s.dual && cDual;
    const bool ctrlOld = !ctrlOn && ((!s.dual && !cDual) || dualCtrl);
    bool ctrlAny = ctrlOn || ctrlOld;
    bool ctrlBit = false;
    bool ctrlBit2 = dualCtrl && (dualHow == 1) && (sl2.flags2 & kSlCtrlOff);
    auto ctrlWant = [&](double x, bool prev, bool touch) { if (ctrlOld) return dualCtrl ? t_ctrlGateP1 : t_ctrlGateNow; const int st = ctrlTrigStateAt(x); if (st == -1 && prev && !touch && !t_ctrlGateNow) return false; return touch || st == 1 || (st == -1 && prev); };
    if (hit) {
        shadowMemoRestore(T, sl, own, outT);
        exact = M.exact; seededM = M.seededM;
        ctrlBit = (ctrlOn || ctrlOld) && exact && (sl.flags2 & kSlCtrlOff);
        if (ctrlOld && ctrlBit) ctrlAny = true;
        if (M.cntInexact) ++g_shStats.declinedInexact;
        if (M.cntSeedFile) ++g_shStats.seededFile;
        if (M.cntGrav) ++g_shStats.gravBridged;
        ++g_shStats.stepped;
        pm(2);
    } else {
    bool cntInexact = false, cntSeedFile = false, cntGrav = false;

    sh.atButtons.b.clear(); sh.atEntry.b.clear(); sh.atExit.b.clear(); sh.ptButtons = {}; sh.ptEntry = {};
    exact = (sl.flags & kSlValid) && !(sl.flags & (kSlOverflow | kSlAmbiguous));
    ctrlBit = (ctrlOn || ctrlOld) && exact && (sl.flags2 & kSlCtrlOff);
    if (ctrlOld && ctrlBit) ctrlAny = true;

    if (!exact) {
        if ((sl.flags & kSlValid) && (sl.flags & (kSlOverflow | kSlAmbiguous))) { ++g_shStats.declinedInexact; cntInexact = true; }
        if (g_shBase.seedHave && K.t == g_shBase.seedT + 1 && std::fabs(s.xAbs - g_shBase.seedX) < 50.0f) {
            shadowSeedFromFile(T, s, sl);
            ++g_shStats.seededFile; cntSeedFile = true;
        } else {
            shadowSeedFromModel(T, s, K.t - 1, sl);
            seededM = true;
        }
    }
    slUnpack(sl, g_shBase.tmpl, T.W, sh, (float)s.xAbs - 600.0f);
    slUnpackLayer(sl, own);
    if (dualOn && T.ds.active) t_evPreFire2.assign(T.ds.two.fireOrder.begin(), T.ds.two.fireOrder.end()); else t_evPreFire2.clear();
    t_evPreFire.assign(sh.fireOrder.begin(), sh.fireOrder.end());
    gdcol::t_ringLogOf = g_shadowRingRefire ? &sh.fireOrder : nullptr; gdcol::t_ringLog.clear();

    const bool revMismatch = exact && ((sh.img.u8(po::Leftward) ? 1 : 0) != gdLeft(s.rev)
        || ((sh.img.u8(po::Sideways) ? 1 : 0) != (fr ? 1 : 0) || (sh.img.u8(po::Upside) ? 1 : 0) != gdUp(s.flip)));
    if (revMismatch && !s.dual) {

        const bool frameTurned = (sh.img.u8(po::Sideways) ? 1 : 0) != (fr ? 1 : 0) || (sh.img.u8(po::Upside) ? 1 : 0) != gdUp(s.flip);
        const gdcol::ShadowLite carried = sl;
        shadowSeedFromModel(T, s, K.t - 1, sl, false, frameTurned);
        if (gdcol::g_shadowRevKeepEver && !frameTurned && (carried.flags & gdcol::kSlValid) && !(carried.flags & (gdcol::kSlOverflow | gdcol::kSlAmbiguous))) {

            std::vector<int32_t> merged(carried.ever, carried.ever + carried.nEver);
            for (int i = 0; i < sl.nEver; ++i) if (std::find(merged.begin(), merged.end(), sl.ever[i]) == merged.end()) merged.push_back(sl.ever[i]);
            if ((int)merged.size() <= gdcol::kSlEverMax) {
                for (size_t i = 0; i < merged.size(); ++i) sl.ever[i] = merged[i];
                sl.nEver = (uint8_t)merged.size();
                sl.everW = carried.everW; sl.everWr = carried.everWr;
                sl.flags2 = (uint8_t)((sl.flags2 & ~(gdcol::kSlEverW | gdcol::kSlSeedMovers)) | (carried.flags2 & (gdcol::kSlEverW | gdcol::kSlSeedMovers)));
                sl.flags3 = (uint8_t)((sl.flags3 & ~gdcol::kSl3EverRev) | (carried.flags3 & gdcol::kSl3EverRev));
                sl.seedId0 = carried.seedId0; sl.seedId1 = carried.seedId1;
                sl.everDropId0 = carried.everDropId0; sl.everDropId1 = carried.everDropId1;
            }
        }
        seededM = true; exact = false;
        slUnpack(sl, g_shBase.tmpl, T.W, sh, (float)s.xAbs - 600.0f);
        t_evPreFire.assign(sh.fireOrder.begin(), sh.fireOrder.end());
        gdcol::t_ringLog.clear();

    } else if (revMismatch) {
        shadowRestoreTapMovers(T, tapBeforeHead);
        return unsupported(5);
    }

    if (!fr && (!g_gravTrigs.empty() || s.gravTouch)) {
        const float gm = (float)gravModOfCh(crossXOf((double)s.xAbs, g_tpBack ? s.tpBack : 0), g_gravTouch ? s.gravTouch : 0, !g_rotQ.empty() ? (int)s.rotChan : -1, s.rev != 0, (uint32_t)s.trig.word(0));
        if (sh.img.f32(0xb8c) != gm) { sh.img.f32(0xb8c, gm); ++g_shStats.gravBridged; cntGrav = true; }
    }
    pm(2);

    own.advanceFlip((float)sh.stepSeconds);
    sh.L = shadowLayerFor(own, s, K.t);

    const bool headPending = exact ? (sl.flags2 & kSlHeadPending) != 0 : (seededM && lat2);
    const bool lastBtn = sh.holding[1];
    outT.reset();
    if (headPending) {
        SelfIn inP; inP.dt = t_shDt;
        inP.tick = K.t - 1;
        inP.recordGameEvents = inT.recordGameEvents;
        if (lat2) { inP.press1 = (btn && !lastBtn) ? 1 : 0; inP.release1 = (!btn && lastBtn) ? 1 : 0; }
        if (lat2 && ctrlAny) { const bool w = ctrlWant((double)s.xAbs, ctrlBit, s.ctrlT != 0); inP.ctrl = ctrlEdgeOf(ctrlBit, w); ctrlBit = w; }
        if (lat2 && dualCtrl) { const bool w2 = t_ctrlGateP2; inP.ctrl2 = ctrlEdgeOf(ctrlBit2, w2); ctrlBit2 = w2; }
        T.ds.own2 = dualOn && in2e >= 0;
        if (T.ds.own2) { const bool b2 = in2e > 0, l2 = T.ds.two.holding[1]; T.ds.press2 = (lat2 && b2 && !l2) ? 1 : 0; T.ds.release2 = (lat2 && !b2 && l2) ? 1 : 0; }
        SelfOut& outP = T.out(0);
        if (dualOn) { SelfOut& o2 = T.out2(0); T.ds.head(inP, outP, o2); } else
        sh.stepHead(inP, outP);
        if (inT.recordGameEvents) { appendGameEvents(outP); if (dualOn) appendGameEvents(T.outs2[0]); }
    }

    if (g_pcSpawn && !s.dual && !cDual && !fr && g_tpEventsHook && g_tpEventsSupplyOn())
        for (const int u : g_tpEventsHook((long long)K.t)) { if (g_pcSpawnUidHook && g_pcSpawnUidHook(u < 0 ? -u - 1 : u)) { sh.pcStopJump(); c.pcRel = 1; g_pcSpawnFiredN.fetch_add(1, std::memory_order_relaxed); break; } }
    if (tapAfterHead) {
        shadowRestoreTapMovers(T, tapBeforeHead);
        shadowApplyTapGates(T, s, input);
    }
    outT.reset();
    t_tailPreFire.assign(sh.fireOrder.begin(), sh.fireOrder.end()); t_tailFired.clear();
    if (dualOn) {
        SelfOut& o2 = T.out2(1);
        T.ds.tail(inT, outT, o2);
        for (const auto& f : o2.fired) outT.fired.push_back(f);
        if (inT.recordGameEvents) appendGameEvents(o2);
        if (T.ds.active || T.ds.ended) ++g_shStats.dualStepped;
    } else
    sh.stepTail(inT, outT);
    {
        const std::vector<int>& F = sh.fireOrder; size_t added = 0;
        for (; added < F.size(); ++added) if (!t_tailPreFire.empty() && F[added] == t_tailPreFire[0]) break;
        t_tailFired.assign(F.begin(), F.begin() + (std::ptrdiff_t)added);
    }
    ++g_shStats.stepped;

    }

    bool tpAfterExit = false;
    bool tpJumpNow = false; double tpJumpFrom = 0.0;
    if (!fr && !outT.died && g_teleportTrig && !g_tpTrigs.empty()) {
        const uint8_t back0 = g_tpBack ? s.tpBack : 0;
        const double xp = crossXOf(crossBaseX(s), back0), xn = crossXOf((double)sh.atExit.f32(po::PosX), back0);
        for (const TpTrig& tt : g_tpTrigs) {
            if (tt.cx > xn) break;
            if (tt.cx <= xp) continue;

            if (tpSpawnedByShadow(tt)) continue;
            if (!g_rotQ.empty() && (int)cRotChan != tt.chan) continue;
            if (sh.worldIndexOf(tt.uid) < 0) continue;
            const float tpX0 = sh.img.f32(po::PosX);
            sh.doTeleport(tt.uid, false, outT);
            tpAfterExit = true;
            if (g_tpTrigJumpNext && !tpJumpNow && sh.img.f32(po::PosX) > tpX0 + 1.0f) { tpJumpNow = true; tpJumpFrom = (double)tpX0; }
            sh.img.f32(0xa00, sh.img.f32(po::PosX));
            sh.img.f32(0xa04, sh.img.f32(po::PosY));
            if (inT.tick % sh.frameLen == sh.frameEndMod) { sh.img.f32(0xa98, sh.img.f32(po::PosX)); sh.img.f32(0xa9c, sh.img.f32(po::PosY)); }
            ++g_shStats.tpBridged;
        }
    }

    if (!fr && !outT.died && g_teleportTrig && g_tpEventsHook && g_tpEventsSupplyOn()) {
        for (const int tuid : g_tpEventsHook((long long)K.t)) {
            if (g_pcSpawn && (tuid < 0 || (g_pcSpawnUidHook && g_pcSpawnUidHook(tuid)))) continue;
            bool onQueue = false;
            for (const TpTrig& tt : g_tpTrigs) onQueue = onQueue || (tt.uid == tuid && !tpSpawnedByShadow(tt));
            if (onQueue) continue;
            if (sh.worldIndexOf(tuid) < 0) { ++g_shStats.tpEvMiss; continue; }
            sh.doTeleport(tuid, false, outT);
            tpAfterExit = true;
            sh.img.f32(0xa00, sh.img.f32(po::PosX));
            sh.img.f32(0xa04, sh.img.f32(po::PosY));
            if (inT.tick % sh.frameLen == sh.frameEndMod) { sh.img.f32(0xa98, sh.img.f32(po::PosX)); sh.img.f32(0xa9c, sh.img.f32(po::PosY)); }
            ++g_shStats.tpEvFired;
        }
    }

    if (!fr && s.rev && cRev && !s.dual && !cDual && !outT.died && g_teleportTrig && !g_tpTrigs.empty() && tpWalkReversed(s.rotRev, cRotChan)) {
        const double xp = (double)s.xAbs, xn = (double)sh.atExit.f32(po::PosX);
        for (size_t ti = g_tpTrigs.size(); ti-- > 0;) {
            const TpTrig& tt = g_tpTrigs[ti];
            if (tt.cx < xn) break;
            if (tt.cx >= xp) continue;
            if (!g_rotQ.empty() && (int)cRotChan != tt.chan) continue;
            if (sh.worldIndexOf(tt.uid) < 0) continue;
            sh.doTeleport(tt.uid, false, outT);
            tpAfterExit = true;
            sh.img.f32(0xa00, sh.img.f32(po::PosX));
            sh.img.f32(0xa04, sh.img.f32(po::PosY));
            if (inT.tick % sh.frameLen == sh.frameEndMod) { sh.img.f32(0xa98, sh.img.f32(po::PosX)); sh.img.f32(0xa9c, sh.img.f32(po::PosY)); }
            ++g_shStats.tpBridged;
        }
    }

    size_t tpTouchIdx = 0;
    if (!outT.died && g_shadowSupply && g_tpTouch && g_teleportTrig && !g_tpTouchBoxes.empty() && !s.dual && !cDual && cFrame == 0 && !s.rev && !cRev) {
        const Mem& Pb = sh.atExit.b.size() >= 0xc80 ? sh.atExit : sh.img;
        const double bx = (double)Pb.f32(po::PosX), byFree = (double)(sh.ptEntry.ok ? sh.ptEntry.posY : Pb.f32(po::PosY));
        const int bm = shadowModeOf(Pb);
        const bool bmini = Pb.f32(0x9f8) != 1.0f;
        const double ph = (bm == 4 && bmini) ? kWaveContactHalfMini : playerHalf(bm, bmini);
        for (size_t i = 0; i < g_tpTouchBoxes.size(); ++i) {
            const TpTouchBox& b = g_tpTouchBoxes[i];
            if (!b.event && i + 1 != (size_t)s.tpTouch && tpTouchMeets(b, bx, byFree, ph) && sh.worldIndexOf(b.t.uid) >= 0) { tpTouchIdx = i + 1; break; }
        }
        if (!tpTouchIdx && t_tpEvent && t_tpEvent <= g_tpTouchBoxes.size() && sh.worldIndexOf(g_tpTouchBoxes[t_tpEvent - 1].t.uid) >= 0) tpTouchIdx = t_tpEvent;
        if (tpTouchIdx) {
            sh.doTeleport(g_tpTouchBoxes[tpTouchIdx - 1].t.uid, false, outT);
            tpAfterExit = true;
            sh.img.f32(0xa00, sh.img.f32(po::PosX));
            sh.img.f32(0xa04, sh.img.f32(po::PosY));
            if (inT.tick % sh.frameLen == sh.frameEndMod) { sh.img.f32(0xa98, sh.img.f32(po::PosX)); sh.img.f32(0xa9c, sh.img.f32(po::PosY)); }
            ++g_shStats.tpBridged;
            ++g_shStats.supTpTouch;
        }
    }
    {
        static long long dbgLo = -1, dbgHi = -2;
        static bool dbgRead = false;
        if (!dbgRead) { dbgRead = true; if (const char* e = std::getenv("SHSTEP_DEBUG")) std::sscanf(e, "%lld,%lld", &dbgLo, &dbgHi); }
        if (K.t >= dbgLo && K.t <= dbgHi) {
            std::fprintf(shDebugOut(), "shstep t=%lld rot %.4f entry x %.4f y %.4f vy %.4f up %d | exit y %.4f vy %.4f up %d fired:", K.t, (double)sh.atEntry.f32(0x38), sh.atEntry.f32(po::PosX), sh.atEntry.f32(po::PosY), sh.atEntry.f64(po::Vy), (int)sh.atEntry.u8(po::Upside), sh.atExit.f32(po::PosY), sh.atExit.f64(po::Vy), (int)sh.atExit.u8(po::Upside));
            for (const auto& f : outT.fired) {
                const long long wi = sh.worldIndexOf(f.second);
                const gdcol::GObj* o = wi >= 0 ? &T.world[(size_t)wi] : nullptr;
                std::fprintf(shDebugOut(), " %d:%d%s(%.3f,%.3f %.1fx%.1f%s%s)", f.first % 1000, f.second, f.first >= 1000 ? "*" : "", o ? o->cx : 0.f, o ? o->cy : 0.f, o ? o->rw : 0.f, o ? o->rh : 0.f, (wi >= 0 && g_shBase.mover[(size_t)wi]) ? " mover" : "", (o && o->inactive) ? " off" : "");
            }
            std::fprintf(shDebugOut(), " | ground (uid+1; img = end of this tick, entry = at the pass): img gnd %lld 660 %d coll %lld G %d slope %lld | entry gnd %lld 660 %d coll %lld G %d | exit gnd %lld 660 %d",
                         (long long)sh.img.get<int64_t>(po::GroundObj), (int)sh.img.u8(0x660), (long long)sh.img.get<int64_t>(po::Collided), (int)sh.img.u8(po::G), (long long)sh.img.get<int64_t>(po::SlopeObj),
                         (long long)sh.atEntry.get<int64_t>(po::GroundObj), (int)sh.atEntry.u8(0x660), (long long)sh.atEntry.get<int64_t>(po::Collided), (int)sh.atEntry.u8(po::G),
                         (long long)sh.atExit.get<int64_t>(po::GroundObj), (int)sh.atExit.u8(0x660));
            std::fprintf(shDebugOut(), " | plat vel img 630 %.4f 638 %.4f 628 %.4f a24 %d | entry 630 %.4f 638 %.4f 628 %.4f a24 %d", sh.img.f64(0x630), sh.img.f64(0x638), sh.img.f64(0x628), (int)sh.img.u8(0xa24), sh.atEntry.f64(0x630), sh.atEntry.f64(0x638), sh.atEntry.f64(0x628), (int)sh.atEntry.u8(0xa24));
            std::fprintf(shDebugOut(), " | hit-head b7c img %d entry %d exit %d | b88 img %d entry %d exit %d | H98d img %d entry %d exit %d | S98e img %d entry %d", sh.img.i32(0xb7c), sh.atEntry.i32(0xb7c), sh.atExit.i32(0xb7c), sh.img.i32(0xb88), sh.atEntry.i32(0xb88), sh.atExit.i32(0xb88), (int)sh.img.u8(0x98d), (int)sh.atEntry.u8(0x98d), (int)sh.atExit.u8(0x98d), (int)sh.img.u8(0x98e), (int)sh.atEntry.u8(0x98e));
            std::fprintf(stderr, " | ctrlbit %d gateNow %d effIn %d rawIn %d | ever %zu gate %zu | died %d why %d uid %d a32 %d 9c8 %d speed %.3f x7c0 %.4f | b80 %d b84 %d slideT %d armT %d seeded %d ab8 %.3f\n", (int)ctrlBit, (int)t_ctrlGateNow, t_inputEffValid ? t_inputEff : -1, input, sh.ever.size(), sh.gate.size(), (int)outT.died, outT.why, outT.whyUid, (int)sh.atEntry.u8(0xa32), (int)sh.atExit.u8(0x9c8), sh.atEntry.f32(0x9fc), sh.atEntry.f64(0x7c0),
                         sh.atEntry.i32(0xb80), sh.atEntry.i32(0xb84), (int)s.slideT, (int)s.armT, exact ? 0 : 1, sh.atEntry.f32(0xab8));
        }
    }
    pm(3);
    if (g_shadowRotProbe) {
        for (const auto& f : outT.fired) {
            if (f.first % 1000 != 0x14) continue;
            const long long wi = sh.worldIndexOf(f.second);
            const gdcol::GObj* o = wi >= 0 ? &T.world[(size_t)wi] : nullptr;
            if (!o || o->objectId != 2900 || !o->touchTrig) continue;
            int qk = -1;
            for (size_t k = 0; k < g_rotQ.size() && k < 64; ++k) if (g_rotQ[k].uid == f.second) { qk = (int)k; break; }
            const int spent = qk >= 0 ? (int)((s.rotSpent >> qk) & 1ull) : -1;
            std::fprintf(shDebugOut(), "shrotprobe t=%lld uid=%d fresh=%d spent=%d frame=%d entry x %.4f y %.4f exit x %.4f y %.4f trig %.3f,%.3f %.1fx%.1f\n", K.t, f.second, f.first >= 1000 ? 1 : 0, spent, (int)s.frame,
                         sh.ptEntry.posX, sh.ptEntry.posY, sh.atExit.f32(po::PosX), sh.atExit.f32(po::PosY), o->cx, o->cy, o->rw, o->rh);
        }
    }
    {
        static const char* const tsmtDbg2 = std::getenv("TSMT_DBG");
        if (tsmtDbg2) {
            long long a = 0, b = 0; std::sscanf(tsmtDbg2, "%lld,%lld", &a, &b);
            if (K.t >= a && K.t <= b)
                for (const auto& f : outT.fired) {
                    if (f.first % 1000 != 0x14 && f.first % 1000 != 0x2d) continue;
                    const long long wi = sh.worldIndexOf(f.second);
                    if (wi < 0 || !T.world[(size_t)wi].touchTrig) continue;
                    std::fprintf(stderr, "shtouch t=%lld uid=%d fresh=%d entry y %.4f exit y %.4f x %.4f\n", (long long)K.t, f.second, f.first >= 1000 ? 1 : 0,
                                 sh.ptEntry.ok ? (double)sh.ptEntry.posY : -1.0, sh.atExit.b.size() >= 0xc80 ? (double)sh.atExit.f32(po::PosY) : -1.0, (double)sh.img.f32(po::PosX));
                }
        }
    }

    bool holdPending = false;
    uint64_t holdBits = 0;
    if (!outT.rotFired.empty()) {
        const Mem& X = sh.atExit.b.size() >= 0xc80 ? sh.atExit : sh.img;
        bool slots = true;
        for (int u : outT.rotFired) {
            int qk = -1;
            for (size_t k = 0; k < g_rotQ.size() && k < 64; ++k) if (g_rotQ[k].uid == u) { qk = (int)k; break; }
            if (qk < 0) slots = false; else holdBits |= 1ull << qk;
        }
        if (g_shadowRotProbe)
            for (int u : outT.rotFired)
                std::fprintf(shDebugOut(), "shrotapply t=%lld uid=%d slots=%d exit x %.4f y %.4f vy %.4f up %d left %d side %d grounded %d died %d\n", K.t, u, slots ? 1 : 0, X.f32(po::PosX), X.f32(po::PosY), X.f64(po::Vy),
                             (int)X.u8(po::Upside), (int)X.u8(po::Leftward), (int)X.u8(po::Sideways), (int)X.u8(po::G), (int)outT.died);
        if (!slots && !outT.died) { slTrackActivated(sh, T.W); return unsupported(6); }
        if (!outT.died) holdPending = true;
    }

    bool dbPortal = false, dbDualOn = false, dbFree = false; float dbY = 0.0f; int dbTy = 0;

    const bool holdA = g_bandHoldPortal && (s.bandBranch & kBandAnchorA) && g_anchorBandB.have && (double)s.xAbs < g_anchorBandB.exitX && !s.dual && s.frame == 0;
    for (const auto& f : outT.fired) {
        if (f.first < 1000) continue;
        const int ty = f.first - 1000;
        const auto pf = g_shBase.portalFree.find(f.second);
        const bool fr = pf != g_shBase.portalFree.end() && pf->second.first;
        const float sy = pf != g_shBase.portalFree.end() ? pf->second.second : 0.0f;
        if (ty == 5 || ty == 6 || ty == 0x10 || ty == 0x13 || ty == 0x1a || ty == 0x1b || ty == 0x21 || ty == 0x29) { own.modePortal(ty, f.second, sy, fr, false, holdA); dbPortal = true; dbDualOn = false; dbFree = fr; dbY = sy; dbTy = ty; }
        else if ((ty == 0xe || ty == 0xf) && !sh.L.f317c) own.mirrorPortal(ty == 0xe, false);
        else if (ty == 0x17 || ty == 0x18) { own.dualPortal(ty == 0x17, sy, fr, false, ShadowLayer::modeTypeOf(sh.img)); if (ty == 0x17) { dbPortal = true; dbDualOn = true; dbFree = fr; dbY = sy; } }
    }
    {
        float mn = 0.f, mx = 0.f;
        own.w764Known = own.band(sh.L.speedA, 0.0f, false, mn, mx);
        if (own.w764Known) own.w764 = mx;
    }

    bool trigBand = false;
    if ((!g_zoomTrigs.empty() || !g_camFrees.empty()) && sh.img.b.size() >= 0xc80) {
        double x0 = 0.0, y0 = 0.0;
        fromFrame((int)s.frame, (double)s.xAbs, (double)s.y, x0, y0);
        const double x1 = (double)sh.img.f32(po::PosX);
        for (const CamFree& cf : g_camFrees) if (cf.cx > x0 && cf.cx <= x1) { own.freeModeTrigger(cf.free != 0); trigBand = true; }
        for (const ZoomTrig& zt : g_zoomTrigs) if (zt.cx > x0 && zt.cx <= x1 && !holdA) { own.zoomTrigger(ShadowLayer::modeTypeOf(sh.img)); trigBand = true; }
        if (trigBand) ++g_camyObs.trigRewrites;
    }
    if (trigBand && own.animEvent && own.animIn && own.heightKnown) {
        c.bandFloor = own.centre - own.height * 0.5f; c.bandCeil = own.centre + own.height * 0.5f; c.bandOffY = 0.f;
        t_shTrigBand.valid = true; t_shTrigBand.f = c.bandFloor; t_shTrigBand.c = c.bandCeil;
    }
    auto writeBody = [&](const Mem& P) {
        { double u, v; toFrameXY((double)P.f32(po::PosX), (double)P.f32(po::PosY), u, v); c.xAbs = (float)u; c.y = (float)v; }
        c.vy = fr == 3 ? -(float)P.f64(po::Vy) : (float)P.f64(po::Vy);
        const int m = shadowModeOf(P);
        if (m != (int)c.mode) ++g_shStats.modeDiff;
        c.mode = (uint8_t)m;
        const uint8_t up = gdUp(P.u8(po::Upside) ? 1 : 0);
        if (up != c.flip) ++g_shStats.flipDiff;
        c.flip = up;
        const uint8_t mi = P.f32(0x9f8) != 1.0f ? 1 : 0;
        if (mi != c.mini) ++g_shStats.sizeDiff;
        c.mini = mi;
        c.grounded = P.u8(po::G) ? 1 : 0;
        c.rot = P.f32(0x38);
        if (m == 2) c.rotStep = shBallStakeOf(P);

        if (fr == 0 && m == 0 && !c.grounded && P.u8(0x730)) {
            const float w = P.f32(0x728);
            if (w != 0.0f) {
                const float plain = 180.0f / (mi ? 0.33333334f : 0.43333334f);
                c.rotNeg = w < 0.0f ? 1 : 0;
                c.rotGm = std::fabs(w) == plain ? 1.0f : std::fabs(w) / plain;
            }
        }
        if ((P.u8(po::Leftward) ? 1 : 0) != gdLeft(s.rev)) c.rev = gdLeft(P.u8(po::Leftward) ? 1 : 0);

        c.boost = P.u8(0x95a) ? 1 : 0;
        c.dashing = P.u8(0x9ec) ? 1 : 0;

        if (c.dashing) c.dashSlope = (float)P.f64(0x578);

        c.dx = dxForSpeedMul((double)(sh.speedDirty ? sh.pendingSpeed : P.f32(0x9fc)));
    };

    auto writeBody2 = [&](const Mem& P, const gdcol::RingTouches* rings = nullptr) {
        if (!dualOn) return;
        c.dual = T.ds.active ? 1 : 0;
        if (!T.ds.active) return;
        c.y2 = P.f32(po::PosY);
        c.vy2 = (float)P.f64(po::Vy);
        c.mode2 = (uint8_t)shadowModeOf(P);
        c.flip2 = P.u8(po::Upside) ? 1 : 0;
        c.mini2 = P.f32(0x9f8) != 1.0f ? 1 : 0;
        c.grounded2 = P.u8(po::G) ? 1 : 0;
        c.rot2 = P.f32(0x38);

        if (c.mode2 == 2) c.rotStep2 = shBallStakeOf(P);
        if (P.u8(0x9ec)) c.dashSlope2 = (float)P.f64(0x578);
        c.dashing2 = P.u8(0x9ec) ? 1 : 0;

        c.boost2 = P.u8(0x95a) ? 1 : 0;

        if (c.boost2 && rings && rings->arr.empty() && gdcol::upd::exemptionClearedNext(P)) c.boost2 = 0;
        if (cFrame == 0) {
            c.rev2 = P.u8(po::Leftward) ? 1 : 0;
            c.dx2 = P.f32(po::PosX) - c.xAbs;
        }
    };

    if (outT.died) {
        g_shDeathNote = {(long long)K.t, outT.why, outT.whyUid};
        slTrackActivated(sh, T.W);
        ++g_shStats.deaths;
        ++g_shStats.shadowOnlyDeaths;
        writeBody(sh.atExit.b.size() >= 0xc80 ? sh.atExit : sh.img);
        writeBody2(T.ds.two.atExit.b.size() >= 0xc80 ? T.ds.two.atExit : T.ds.two.img);
        c.slRef = 0; c.slRef2 = 0;
        dead = true;

        if (g_skyPrune)
            g_deadKind = (g_maxPlayY < 1e17 && outT.whyUid < 0 && (double)(sh.atExit.b.size() >= 0xc80 ? sh.atExit : sh.img).f32(po::PosY) >= g_maxPlayY - 1.0) ? kDeathPrune : kDeathPhysics;
        g_shStats.ns += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0c).count();
        return c;
    }

    const SelfOut* headOut = nullptr;
    if (!lat2) {
        const bool last = sh.holding[1];
        SelfIn inH; inH.dt = t_shDt;
        inH.tick = K.t;
        inH.recordGameEvents = inT.recordGameEvents;
        inH.press1 = (btn && !last) ? 1 : 0;
        inH.release1 = (!btn && last) ? 1 : 0;
        if (t_sameTickRefreshNow && btn && last) { inH.release1 = 1; inH.press1 = 1; }
        if (ctrlAny) {

            bool touchOff = s.ctrlT != 0;
            if (ctrlOn && !g_ctrlTouchBoxes.empty() && s.frame == 0 && sh.atExit.b.size() >= 0xc80) {
                const gdcol::Mem& X = sh.atExit;
                const bool miX = X.f32(0x9f8) != 1.0f;
                const int moX = shadowModeOf(X);
                const double phX = (moX == 4 && miX) ? kWaveContactHalfMini : playerHalf((uint8_t)moX, miX);
                const double bxX = (double)X.f32(po::PosX), byX = sh.ptEntry.ok ? (double)sh.ptEntry.posY : (double)X.f32(po::PosY);
                for (const CtrlTouchBox& b : g_ctrlTouchBoxes) {
                    if (b.holdOff && btn) continue;
                    bool over;
                    if (b.turned) {
                        const float x4[4] = {b.g[0], b.g[2], b.g[4], b.g[6]}, y4[4] = {b.g[1], b.g[3], b.g[5], b.g[7]};
                        over = gdcol::obbOverlap(gdcol::makeObb((float)bxX, (float)byX, (float)(2.0 * phX), (float)(2.0 * phX), -s.rot * 0.017453292f), gdcol::obbFromCorners(x4, y4));
                    } else over = std::fabs(bxX - b.cx) <= b.hw + phX && std::fabs(byX - b.cy) <= b.hh + phX;
                    if (over) touchOff = b.on != 0;
                }
            }
            bool w = ctrlWant((double)sh.atExit.f32(po::PosX), ctrlBit, touchOff);

            if (ctrlOld && !w && !dualCtrl && !s.dual && !cDual && s.mode != 4 && ctrlBodyInputOffAt(K.t + 1, false)) w = true;
            inH.ctrl = ctrlEdgeOf(ctrlBit, w); ctrlBit = w;
        }
        if (dualCtrl) { const bool w2 = t_ctrlGateP2; inH.ctrl2 = ctrlEdgeOf(ctrlBit2, w2); ctrlBit2 = w2; }
        T.ds.own2 = dualOn && in2e >= 0;
        if (T.ds.own2) { const bool b2 = in2e > 0, l2 = T.ds.two.holding[1]; T.ds.press2 = (b2 && !l2) ? 1 : 0; T.ds.release2 = (!b2 && l2) ? 1 : 0; }
        SelfOut& outH = T.out(2);
        if (dualOn) { SelfOut& o2 = T.out2(2); T.ds.head(inH, outH, o2); } else
        sh.stepHead(inH, outH);
        if (inH.recordGameEvents) { appendGameEvents(outH); if (dualOn) appendGameEvents(T.outs2[2]); }
        headOut = &outH;
    }
    pm(4);

    double cWX = c.xAbs, cWY = c.y;
    toWorld((double)c.xAbs, (double)c.y, cWX, cWY);
    if (seededM) {
        const Mem& P = sh.img;

        const long long tSeed = K.t - 1;

        bool ringAtAnchor = false;
        if (K.orbs && fr == 0)
            for (const Obj* o : *K.orbs) {
                if (!o) continue;
                const bool atA = std::fabs((double)s.xAbs - o->cx) < 15.0 + o->hw && std::fabs((double)s.y - o->cy) < 15.0 + o->hh;
                const bool atS = std::fabs(cWX - o->cx) < 15.0 + o->hw && std::fabs(cWY - o->cy) < 15.0 + o->hh;
                if (atA && !atS) { ringAtAnchor = true; break; }
            }

        bool forceFired = false;
        for (const auto& f : outT.fired) if (f.first % 1000 == 40) { forceFired = true; break; }
        const bool seedComplete = !forceFired && g_seedHistT0 >= 0 && g_seedSpinKnown && tSeed >= g_seedHistT0 && tSeed <= g_seedHistT0 + 1
            && !s.dual && !cDual
            && s.mode <= 2 && !s.onSlope && !s.dashing && !s.gravTouch && !ringAtAnchor && s.touchRing[0] < 0 && s.touchRing[1] < 0 && s.touchRing[2] < 0 && s.touchRing[3] < 0
            && (std::isnan(g_startGmod) || std::fabs(g_startGmod - 1.0) < 1e-6);
        if (shDebugAt(K.t)) std::fprintf(shDebugOut(), "shstep t=%lld seedcheck: complete=%d (flag %d mirror %d histT0 %lld spinKnown %d rev %d/%d dual %d/%d fr %d smode %d onSlope %d boost %d gmod %.3f dashing %d touchRing %d,%d,%d,%d ringAtAnchor %d gravTouch %d usedOrb %d/%d old %d spiderJumpT %d tpArrive %d tpFromX %.2f) mdead %d dx %.4f dy %.4f dvy %.4f mode sh %d old %d up sh %d old %d\n", K.t, (int)seedComplete, 1, 1, g_seedHistT0, (int)g_seedSpinKnown, (int)s.rev, (int)c.rev, (int)s.dual, (int)c.dual, (int)fr, (int)s.mode, (int)s.onSlope, (int)s.boost, g_startGmod, (int)s.dashing, (int)s.touchRing[0], (int)s.touchRing[1], (int)s.touchRing[2], (int)s.touchRing[3], (int)ringAtAnchor, (int)s.gravTouch, s.usedOrb ? (int)s.usedOrb->uid : -1, s.usedOrb ? (int)s.usedOrb->type : -1, (int)s.usedOrbOld, (int)s.spiderJumpT, (int)s.tpArrive, (double)s.tpFromX, 0, (double)P.f32(po::PosX) - cWX, (double)P.f32(po::PosY) - cWY, P.f64(po::Vy) - (double)c.vy, shadowModeOf(P), (int)c.mode, gdUp(P.u8(po::Upside) ? 1 : 0), (int)c.flip);
        static const char* const envSeedDbgLog = std::getenv("SEEDDBG_LOG");
        if (const char* sdl = envSeedDbgLog) {
            unsigned fb = 0;
            if (forceFired) fb |= 1u << 1;
            if (g_seedHistT0 < 0) fb |= 1u << 3;
            if (!g_seedSpinKnown) fb |= 1u << 4;
            if (g_seedHistT0 >= 0 && tSeed < g_seedHistT0) fb |= 1u << 5;
            if (g_seedHistT0 >= 0 && tSeed > g_seedHistT0 + 1) fb |= 1u << 6;
            if (s.dual || cDual) fb |= 1u << 8;
            if (s.mode > 2) fb |= 1u << 9;
            if (s.onSlope) fb |= 1u << 10;
            if (s.dashing) fb |= 1u << 11;
            if (s.gravTouch) fb |= 1u << 12;
            if (ringAtAnchor) fb |= 1u << 13;
            if (s.touchRing[0] >= 0 || s.touchRing[1] >= 0 || s.touchRing[2] >= 0 || s.touchRing[3] >= 0) fb |= 1u << 14;
            if (!(std::isnan(g_startGmod) || std::fabs(g_startGmod - 1.0) < 1e-6)) fb |= 1u << 15;
            if (std::FILE* lf = std::fopen(sdl, "a")) {
                std::fprintf(lf, "t %lld dt %lld fb %u smode %d cmode %d shmode %d mdead %d dx %.4f dy %.4f dvy %.4f flip %d/%d grounded %d/%d onslope %d dash %d\n", (long long)K.t, g_seedHistT0 >= 0 ? (long long)(tSeed - g_seedHistT0) : -999LL, fb, (int)s.mode, (int)c.mode, shadowModeOf(P), 0,
                             (double)P.f32(po::PosX) - cWX, (double)P.f32(po::PosY) - cWY, P.f64(po::Vy) - (double)c.vy, (int)(gdUp(P.u8(po::Upside) ? 1 : 0)), (int)c.flip, (int)(P.u8(po::G) ? 1 : 0), (int)c.grounded, (int)s.onSlope, (int)s.dashing);
                std::fprintf(lf, "abs t %lld shx %.4f shy %.4f shvy %.4f ox %.4f oy %.4f ovy %.4f\n", (long long)K.t, (double)P.f32(po::PosX), (double)P.f32(po::PosY), P.f64(po::Vy), cWX, cWY, (double)c.vy);
                std::fprintf(lf, "st t %lld onSlope %d slopeT %d slopeM %.4f uid0 %d uidNow %d stick %d rideLanded %d seatT %d\n", (long long)K.t, (int)s.onSlope, (int)s.slopeT, (double)s.slopeM, (int)s.slopeUid0, (int)s.slopeUidNow, (int)s.stickSlope, (int)s.rideLanded, (int)s.seatT);
                if (s.mode == 5) std::fprintf(lf, "rb t %lld w838 %.5f b98d %d b98e %d b9a4 %d b985 %d b986 %d ba24 %d b99c %d sRH %d sAct %d cRH %d cAct %d\n", (long long)K.t, P.f64(0x838), (int)P.u8(0x98d), (int)P.u8(0x98e), (int)P.u8(0x9a4), (int)P.u8(0x985), (int)P.u8(0x986), (int)P.u8(0xa24), (int)P.u8(0x99c), (int)s.rHover, (int)s.action, (int)c.rHover, (int)c.action);
                std::fclose(lf);
            }
        }
        const bool sdPos = !seedComplete && (std::fabs((double)P.f32(po::PosX) - cWX) > g_shadowSeedTol || std::fabs((double)P.f32(po::PosY) - cWY) > g_shadowSeedTol);
        const bool sdMode = shadowModeOf(P) != (int)c.mode;
        const bool sdFlip = !seedComplete && gdUp(P.u8(po::Upside) ? 1 : 0) != c.flip;
        const bool sdVy = !seedComplete && fr == 0 && std::fabs(P.f64(po::Vy) - (double)c.vy) > g_shadowSeedTol;
        if (g_shadowSDiff) { ++g_shSd2.seedChecks; if (sdPos) ++g_shSd2.seedPos; if (sdMode) ++g_shSd2.seedMode; if (sdFlip) ++g_shSd2.seedFlip; if (sdVy) ++g_shSd2.seedVy; if (sdPos || sdMode || sdFlip || sdVy) ++g_shSd2.seedDecl; }
        if (sdPos || sdMode || sdFlip || sdVy) ++g_shSd2.seedSkipped;
        ++g_shStats.seededModel;
    }

    if (dualOn && T.ds.active) {
        if (!s.dual) sl2 = ShadowLite{};
        swapPlayer(sh, T.ds.two);
        slPack(sh, T.W, sl2);
        {
            sl2.nAct = 0;
            for (int u : sh.act2) { if (sl2.nAct >= gdcol::g_slActCap) { sl2.flags |= kSlOverflow; break; } sl2.act[sl2.nAct++] = u; }
        }
        sl2.flags2 = (uint8_t)((sl2.flags2 & ~kSlCtrlOff) | (dualCtrl && ctrlBit2 ? kSlCtrlOff : 0));
        swapPlayer(sh, T.ds.two);
        if (sl2.flags & kSlOverflow) ++g_shStats.overflow;
        c.slRef2 = g_slStore->put(sl2);
    } else c.slRef2 = 0;

    const bool fxApply = g_shadowSupply;
    if (fxApply && t_fixDelta) {
        setPosition(sh.img, sh.img.f32(po::PosX), s.y + t_fixDy);
        sh.img.f64(po::Vy, (double)(s.vy + t_fixDvy));
        if (t_fixG != 255) sh.img.u8(po::G, t_fixG ? 1 : 0);
        ++g_shStats.supFixDelta;
    }

    bool tpOrbMoved = false;
    {
        uint64_t pre = 0;
        { const int wi = slWordIndex(0x828); if (wi >= 0) { uint32_t w2[2] = {sl.w[wi], sl.w[wi + 1]}; std::memcpy(&pre, w2, 8); } }
        bool orb = false;
        for (const auto& f : outT.fired) if (f.first == 43) orb = true;
        tpOrbMoved = orb && sh.img.get<uint64_t>(0x828) != pre;
    }

    bool spiderPass = (sl.flags2 & kSlSpiderPass) != 0, spiderEarly = (sl.flags2 & kSlSpiderEarly) != 0;
    if (g_shadowSpiderJump || fcheck::g_on) {
        uint64_t pre = 0;
        { const int wi = slWordIndex(0x828); if (wi >= 0) { uint32_t w2[2] = {sl.w[wi], sl.w[wi + 1]}; std::memcpy(&pre, w2, 8); } }
        const bool okE = sh.ptEntry.ok, okX = sh.atExit.b.size() >= 0xc80;
        const uint64_t en = okE ? sh.ptEntry.flipStamp : pre, ex = okX ? sh.atExit.get<uint64_t>(0x828) : en, endStamp = sh.img.get<uint64_t>(0x828);
        if (en != pre) { const bool pend = exact ? (sl.flags2 & kSlHeadPending) != 0 : (seededM && lat2); spiderPass = !pend; spiderEarly = pend; }
        if (ex != en) { spiderPass = true; spiderEarly = false; }
        if (endStamp != ex) { spiderPass = false; spiderEarly = false; }
        if (!lat2) spiderEarly = false;
    }
    bool teleFresh = false;
    for (const auto& f : outT.fired) if (f.first == 1000 + 0x1c) teleFresh = true;
    slPack(sh, T.W, sl, teleFresh);
    sl.flags2 = (uint8_t)((sl.flags2 & ~(kSlLastBtn | kSlHeadPending | kSlCtrlOff)) | (btn ? kSlLastBtn : 0) | (lat2 ? kSlHeadPending : 0) | (ctrlAny && ctrlBit ? kSlCtrlOff : 0));
    if (g_shadowSpiderJump || fcheck::g_on) sl.flags2 = (uint8_t)((sl.flags2 & ~(kSlSpiderPass | kSlSpiderEarly)) | (spiderPass ? kSlSpiderPass : 0) | (spiderEarly ? kSlSpiderEarly : 0));
    slPackLayer(own, sl);
    if (sl.flags & kSlOverflow) ++g_shStats.overflow;
    if (sl.flags & kSlAmbiguous) ++g_shStats.ambiguous;
    pm(5);
    c.slRef = g_slStore->put(sl);
    pm(6);

    const bool supTouch = g_shadowSupply && t_trigBefore.valid && K.trigs && !K.trigs->empty();
    auto sameTouch = [](const State& a, const State& b) { return a.trig == b.trig && a.trigT == b.trigT && a.trigBtn == b.trigBtn && std::memcmp(a.fireB, b.fireB, sizeof(a.fireB)) == 0; };
    auto supplyTouch = [&](State& d, double preY) {
        d.trig = t_trigBefore.trig;
        d.trigT = t_trigBefore.trigT;
        std::memcpy(d.fireB, t_trigBefore.fireB, sizeof(d.fireB));

        static thread_local std::vector<int> bodyFired;
        static thread_local const ShadowThread* knownT = nullptr;
        bodyFired.clear();
        { const std::vector<int>& F = sh.fireOrder; size_t added = 0; for (; added < F.size(); ++added) if (!t_evPreFire.empty() && F[added] == t_evPreFire[0]) break; bodyFired.assign(F.begin(), F.begin() + (std::ptrdiff_t)added); }
        knownT = &T;
        t_bodyRingFired = &bodyFired; t_bodyRingTail = &t_tailFired;
        d.trigBtn = s.trigBtn;
        t_bodyRingKnown = [](int uid) { return knownT && shadowIdxOf(*knownT, uid) >= 0; };
        markTouched(d, K, preY, s.action != 0, input != 0 && s.action == 0, &s, input != 0);
        t_bodyRingFired = nullptr; t_bodyRingKnown = nullptr; t_bodyRingTail = nullptr;
        static const char* const tsmtDbg = std::getenv("TSMT_DBG");    if (const char* e = tsmtDbg) { long long a = 0, b = 0; std::sscanf(e, "%lld,%lld", &a, &b); if (K.t >= a && K.t <= b) for (const auto& tp : *K.trigs) for (size_t bi = 0; bi < (size_t)kTouchBits; ++bi) if (tp.second.test(bi) && d.trig.test(bi) && !t_trigBefore.trig.test(bi)) std::fprintf(stderr, "supplyTouchSet t=%lld uid=%d bit=%zu\n", (long long)K.t, tp.first->uid, bi); }
        if (const char* e = tsmtDbg) { long long a = 0, b = 0; std::sscanf(e, "%lld,%lld", &a, &b); if (K.t >= a && K.t <= b) std::fprintf(stderr, "supplyTouch t=%lld x=%.4f y=%.4f preY=%.4f entry y=%.4f img y=%.4f exit y=%.4f bits %llx -> %llx\n", (long long)K.t, (double)d.xAbs, (double)d.y, preY, sh.ptEntry.ok ? (double)sh.ptEntry.posY : -1.0, sh.img.b.size() >= 0xc80 ? (double)sh.img.f32(po::PosY) : -1.0, sh.atExit.b.size() >= 0xc80 ? (double)sh.atExit.f32(po::PosY) : -1.0, (unsigned long long)t_trigBefore.trig.word(0), (unsigned long long)d.trig.word(0)); }
    };

    if (g_shadowSupply) {
        if (c.tpBack != s.tpBack) ++g_shStats.seenTpBack;
        if (c.gravTouch != s.gravTouch) ++g_shStats.seenGravTouch;
        if (c.tpTouch != s.tpTouch) ++g_shStats.seenTpTouch;
        if (c.pcRel != s.pcRel) ++g_shStats.seenPcRel;
        if (c.pcTouch != s.pcTouch) ++g_shStats.seenPcTouch;
        if (c.ctrlT != s.ctrlT) ++g_shStats.seenCtrlT;
    }

    uint8_t tpBackNew = c.tpBack;
    if (g_shadowSupply && g_tpBack) {
        tpBackNew = s.tpBack;
        for (const gdcol::TpEvt& e : outT.tps) if (e.xAfter < e.xBefore) tpBackNew = tpBackAfter(tpBackNew, shadowTpBackIdx(e.uid));
        if (headOut) for (const gdcol::TpEvt& e : headOut->tps) if (e.xAfter < e.xBefore) tpBackNew = tpBackAfter(tpBackNew, shadowTpBackIdx(e.uid));
        if (tpBackNew != s.tpBack || c.tpBack != s.tpBack) {
            ++g_shStats.supTpBackRan;
            if (tpBackNew != c.tpBack) ++g_shStats.supTpBackDiff;
        }
        c.tpBack = tpBackNew;
    }

    const bool supGrav = g_shadowSupply && t_gravLoopRan;
    auto gravBoxAt = [&](double bx, double byFree, int mode, bool mini, const TouchMask& trigIn, bool forP2 = false) -> uint8_t {
        const double ph = (mode == 4 && mini) ? kWaveContactHalfMini : playerHalf(mode, mini);
        uint8_t hit = 0;
        for (size_t i = 0; i < g_gravTouchBoxes.size(); ++i) {
            const GravTouchBox& b = g_gravTouchBoxes[i];
            if (forP2 ? !((b.gpl == 0 && g_p2GravBoth) || (b.gpl & 2)) : (b.gpl & 2)) continue;
            bool dead825 = false;
            for (const int ob : b.offBits) if (trigIn.test((size_t)ob)) { dead825 = true; break; }
            if (!dead825 && b.uid >= 0 && b.ringUid < 0 && std::fabs(bx - b.cx) <= b.hw + ph && std::fabs(byFree - b.cy) <= b.hh + ph) hit = (uint8_t)(i + 1);
        }
        return hit;
    };
    if (g_shadowSDiff && !t_trigBefore.valid) { ++g_shSd2.trigBaseInvalid; if (!(c.trig == s.trig)) ++g_shSd2.trigBaseDiff; }
    const TouchMask gravTrig = t_trigBefore.valid ? t_trigBefore.trig : s.trig;

    const uint8_t gravBase = (t_gravBoxApplied && c.gravTouch == t_gravBoxApplied) ? t_gravPreBox : c.gravTouch;

    const bool supCtrl = g_shadowSupply && t_ctrlLoopRan;
    auto ctrlBoxAt = [&](double bx, double byFree, int mode, bool mini, bool in) -> int {
        const double ph = (mode == 4 && mini) ? kWaveContactHalfMini : playerHalf(mode, mini);
        int hit = -1;
        for (const CtrlTouchBox& b : g_ctrlTouchBoxes) {
            if (b.holdOff && in) continue;
            if (b.turned) {

                const float x4[4] = {b.g[0], b.g[2], b.g[4], b.g[6]}, y4[4] = {b.g[1], b.g[3], b.g[5], b.g[7]};
                const gdcol::Obb body = gdcol::makeObb((float)bx, (float)byFree, (float)(2.0 * ph), (float)(2.0 * ph), -s.rot * 0.017453292f);
                if (gdcol::obbOverlap(body, gdcol::obbFromCorners(x4, y4))) hit = (int)b.on;
                continue;
            }
            if (std::fabs(bx - b.cx) <= b.hw + ph && std::fabs(byFree - b.cy) <= b.hh + ph) hit = (int)b.on;
        }
        return hit;
    };
    const uint8_t ctrlBase = t_ctrlBoxApplied ? t_ctrlPreBox : c.ctrlT;

    static const bool tpCensusOn = std::getenv("DP_TPLOG") != nullptr;
    if (tpCensusOn && sh.atExit.b.size() >= 0xc80) {
        const bool tpDist = std::fabs((double)sh.img.f32(po::PosX) - (double)sh.atExit.f32(po::PosX)) > 20.0
                            || std::fabs((double)sh.img.f32(po::PosY) - (double)sh.atExit.f32(po::PosY)) > 20.0;
        ++g_tpCensus.pass;
        if (tpAfterExit) ++g_tpCensus.event;
        if (tpDist) ++g_tpCensus.dist;
        if (tpAfterExit && !tpDist) ++g_tpCensus.eventOnly;
        if (!tpAfterExit && tpDist) {
            ++g_tpCensus.distOnly;
            std::lock_guard<std::mutex> lk(g_tpExMu);
            if (g_tpEx.size() < 40) g_tpEx.push_back({(double)K.t, (double)sh.img.f32(po::PosX) - (double)sh.atExit.f32(po::PosX), (double)sh.img.f32(po::PosY) - (double)sh.atExit.f32(po::PosY)});
        }
    }
    if (!tpAfterExit && sh.atExit.b.size() >= 0xc80
        && (std::fabs((double)sh.img.f32(po::PosX) - (double)sh.atExit.f32(po::PosX)) > 20.0
            || std::fabs((double)sh.img.f32(po::PosY) - (double)sh.atExit.f32(po::PosY)) > 20.0))
        tpAfterExit = true;    TrigBefore modelW;
    if (supTouch) { modelW.trig = c.trig; modelW.trigT = c.trigT; std::memcpy(modelW.fireB, c.fireB, sizeof(c.fireB)); }
    if (holdPending) {
        const Mem& P = sh.img;
        ShadowRotHold& H = t_shRotHold;
        H.valid = true; H.t = K.t; H.bits = holdBits;
        H.x = P.f32(po::PosX); H.y = P.f32(po::PosY); H.vy = P.f64(po::Vy);
        H.up = P.u8(po::Upside) ? 1 : 0; H.left = P.u8(po::Leftward) ? 1 : 0; H.side = P.u8(po::Sideways) ? 1 : 0;
        H.grounded = P.u8(po::G) ? 1 : 0; H.mini = P.f32(0x9f8) != 1.0f ? 1 : 0; H.boost = P.u8(0x95a) ? 1 : 0; H.dashing = P.u8(0x9ec) ? 1 : 0; H.dashSlope = (float)P.f64(0x578);
        H.mode = shadowModeOf(P); H.rot = P.f32(0x38); H.rotStep = shBallStakeOf(P);
        H.dx = (float)dxForSpeedMul((double)(sh.speedDirty ? sh.pendingSpeed : P.f32(0x9fc)));
    }
    {
    if (g_shadowColDerive && fr == 0 && !s.dual && !c.dual) {
        const Mem& P = sh.img;
        ShadowColStats& Q = g_shCol;
        ++Q.n;
        const int64_t sn = P.get<int64_t>(po::SnappedTo);
        const int dUid = sn > 0 ? (int)(sn - 1) : -1;
        const int oUid = c.snapObj ? c.snapObj->uid : -1;
        bool bad = false;
        if (dUid != oUid) { ++Q.snapUidDiff; bad = true; }
        else if (oUid >= 0 && std::fabs(P.f64(po::SnapDist) - (double)c.snapDist) > 1e-3) { ++Q.snapDistDiff; bad = true; }
        const uint8_t pOn = P.u8(po::OnSlope) ? 1 : 0, pWas = P.u8(po::WasOnSlope) ? 1 : 0;
        if (pOn || c.onSlope) ++Q.onSlopeTicks;
        if (pOn != (c.onSlope ? 1 : 0)) ++Q.onSlopeVsOn;
        if (pWas != (c.onSlope ? 1 : 0)) ++Q.onSlopeVsWas;
        if (pOn && c.onSlope) {
            ++Q.slopeTRide;
            const double ticks = (P.f64(po::Time) - P.f64(0x598)) / t_shSec;
            int dT = (int)std::lround(std::min(24.0, ticks)) - (int)c.slopeT;
            if (dT != 0) ++Q.slopeTDiff;
            static const char* const envColSlopeT = std::getenv("COLDERIVE_SLOPET");
            if (envColSlopeT && Q.printed.fetch_add(1) < 60) std::fprintf(stderr, "colslopet t=%lld raw %.4f old %d prevOld %d prevOn %d\n", (long long)K.t, ticks, (int)c.slopeT, (int)s.slopeT, (int)s.onSlope);
            ++Q.slopeTDelta[dT < -4 || dT > 4 ? 8 : dT + 4];
        }
        const int pg = (int)P.get<int32_t>(po::CollisionBottomUid);
        if (c.groundUid >= 0 && pg != c.groundUid) ++Q.groundDiff;
        const bool nulledNow = s.snapObj && !c.snapObj && dUid >= 0;
        static const char* const envColFired = std::getenv("COLDERIVE_FIRED");
        if (nulledNow && envColFired && Q.printed.fetch_add(1) < 40) {
            std::fprintf(stderr, "colnull t=%lld mode %d->%d grounded %d->%d flip %d->%d fired:", (long long)K.t, (int)s.mode, (int)c.mode, (int)s.grounded, (int)c.grounded, (int)s.flip, (int)c.flip);
            for (const auto& f : outT.fired) std::fprintf(stderr, " %d/%d", f.first, f.second);
            std::fprintf(stderr, "\n");
        }
        if (bad && !envColFired && Q.printed.fetch_add(1) < 12) std::fprintf(stderr, "colderive t=%lld snap uid derived %d old %d (dist %.4f / %.4f) onSlope P %d/%d old %d slopeT old %d\n", (long long)K.t, dUid, oUid, P.f64(po::SnapDist), (double)c.snapDist, (int)pOn, (int)pWas, (int)c.onSlope, (int)c.slopeT);
    }
    writeBody(sh.img);
    if (!g_shadowQuietDumpPath.empty() && sh.img.b.size() >= 0xc80) {
        static std::FILE* qf = [] {
            std::string p = g_shadowQuietDumpPath;
            const size_t pp = p.find("%p");
            if (pp != std::string::npos) p.replace(pp, 2, std::to_string((long long)
#ifdef _WIN32
                GetCurrentProcessId()
#else
                getpid()
#endif
            ));
            std::FILE* f = std::fopen(p.c_str(), "wb");
            const size_t sl = p.find_last_of("/\\");
            const std::string fp = pp != std::string::npos ? (sl == std::string::npos ? std::string("quiet.fields") : p.substr(0, sl + 1) + "quiet.fields") : g_shadowQuietDumpPath + ".fields";
            if (std::FILE* nf = std::fopen(fp.c_str(), "w")) { for (const auto& fl : stser::fields()) std::fprintf(nf, "%s\n", fl.name); std::fclose(nf); }
            return f; }();
        if (qf) {
            uint8_t rec[128] = {};
            const int64_t tt = K.t;
            std::memcpy(rec, &tt, 8);
            std::vector<uint8_t> sa, ca, za;
            stser::serializeState(s, sa); stser::serializeState(c, ca);
            static const State zero{};
            stser::serializeState(zero, za);
            std::vector<std::pair<uint32_t, uint32_t>> ss, cs, zs;
            stser::fieldSlices(sa, ss); stser::fieldSlices(ca, cs); stser::fieldSlices(za, zs);
            for (size_t k = 0; k < ss.size() && k < 192; ++k) {
                if (ss[k].second != cs[k].second || std::memcmp(sa.data() + ss[k].first, ca.data() + cs[k].first, ss[k].second) != 0) rec[8 + k / 8] |= (uint8_t)(1u << (k % 8));
                if (ss[k].second != zs[k].second || std::memcmp(sa.data() + ss[k].first, za.data() + zs[k].first, ss[k].second) != 0) rec[32 + k / 8] |= (uint8_t)(1u << (k % 8));
            }
            rec[56] = outT.died ? 1 : 0; rec[57] = 0; rec[58] = (s.dual || c.dual) ? 1 : 0; rec[59] = (s.frame != 0 || c.frame != 0) ? 1 : 0;
            rec[60] = input ? 1 : 0; rec[61] = s.held; rec[62] = s.mode; rec[63] = c.mode;
            rec[64] = (uint8_t)std::min<size_t>(outT.fired.size(), 255);
            for (size_t i = 0; i < 8 && i < outT.fired.size(); ++i) { const int16_t ty = (int16_t)outT.fired[i].first; std::memcpy(rec + 66 + 2 * i, &ty, 2); }
            const bool haveB = sh.atEntry.b.size() >= 0xc80;
            const Mem& A = sh.img; const Mem& B = haveB ? sh.atEntry : sh.img;
            auto sel = [&](const Mem& M, uint8_t* o) { o[0] = M.u8(po::G); o[1] = M.u8(po::OnSlope); o[2] = M.u8(po::WasOnSlope); o[3] = M.u8(po::Upside); o[4] = M.u8(0x9ec); o[5] = (uint8_t)shadowModeOf(M); o[6] = M.f32(0x9f8) != 1.0f ? 1 : 0; };
            sel(B, rec + 82); sel(A, rec + 89);
            const int32_t sb = (int32_t)B.get<int64_t>(po::SnappedTo), sa2 = (int32_t)A.get<int64_t>(po::SnappedTo), pb = B.get<int32_t>(0x690), pa = A.get<int32_t>(0x690);
            std::memcpy(rec + 96, &sb, 4); std::memcpy(rec + 100, &sa2, 4); std::memcpy(rec + 104, &pb, 4); std::memcpy(rec + 108, &pa, 4);
            const int32_t cu[4] = {A.get<int32_t>(0x5d0), A.get<int32_t>(0x5d4), A.get<int32_t>(0x5d8), A.get<int32_t>(0x5dc)};
            std::memcpy(rec + 112, cu, 16);
            std::fwrite(rec, 1, 128, qf);
            for (size_t k = 0; k < ss.size(); ++k) {
                uint32_t h = 2166136261u;
                for (uint32_t b = 0; b < ss[k].second; ++b) { h ^= sa[ss[k].first + b]; h *= 16777619u; }
                std::fwrite(&h, 4, 1, qf);
            }
        }
    }
    if (!g_shadowColDumpPath.empty() && fr == 0 && !s.dual && !c.dual && sh.img.b.size() >= 0xc80) {
        static std::FILE* df = std::fopen(g_shadowColDumpPath.c_str(), "wb");
        if (df) {
            const int64_t tt = K.t;
            std::fwrite(&tt, 8, 1, df);
            std::fwrite(&c.slopeM, 4, 1, df);
            const int32_t i4[4] = {c.slopeUid0, c.slopeUidNow, c.stickSlope, c.groundUid};
            std::fwrite(i4, 4, 4, df);
            const uint8_t u1[12] = {c.rideLanded, c.seatT, c.seatSpd, c.ceilT, c.ceilM4, c.ceilLatch, c.ceilMode, c.ceilPin, c.stickFb, c.hitG, c.freeHalf, c.grounded};
            std::fwrite(u1, 1, 12, df);
            std::fwrite(sh.img.b.data(), 1, 0xc80, df);
        }
    }
    if (fr == 0 && !s.dual && !c.dual) {
        const Mem& P = sh.img;
        const int64_t sn = P.get<int64_t>(po::SnappedTo);
        const int dUid = sn > 0 ? (int)(sn - 1) : -1;
        const int oUid = c.snapObj ? c.snapObj->uid : -1;
        static const char* const envSnapDbgLog = std::getenv("SNAPDBG_LOG");
        if (const char* sl = envSnapDbgLog) if (std::FILE* lf = std::fopen(sl, "a")) { std::fprintf(lf, "%lld %d %d %.4f %.4f %d\n", K.t, oUid, dUid, (double)c.snapDist, P.f64(po::SnapDist), (int)(c.snapObj != nullptr)); std::fclose(lf); }
        if (dUid != oUid) {
            const Obj* hit = nullptr;
            if (dUid >= 0) {
                if (K.near) for (const Obj* o : *K.near) if (o->uid == dUid) { hit = o; break; }
                if (!hit && K.slopes) for (const Obj* o : *K.slopes) if (o->uid == dUid) { hit = o; break; }
                if (!hit) hit = shadowObjByUid(dUid);
            }
            if (dUid < 0) { c.snapObj = nullptr; c.snapDist = 0.f; ++g_shCol.ownSnap; }
            else if (hit) { c.snapObj = hit; c.snapDist = (float)P.f64(po::SnapDist); ++g_shCol.ownSnap; }
            else ++g_shCol.ownMiss;
        } else if (oUid >= 0) c.snapDist = (float)P.f64(po::SnapDist);
        c.onSlope = P.u8(po::OnSlope) ? 1 : 0;
        if (c.onSlope) {
            const double raw = (P.f64(po::Time) - P.f64(0x598)) / t_shSec;
            c.slopeT = (uint8_t)std::min(24L, std::max(0L, std::lround(raw) - 1));
        }
    }
    }
    if ((fr != 0 || s.dual || c.dual)) {
        auto snapFrom = [&](const Mem& Pb, const Obj*& obj, float& dist) {
            const int64_t sn = Pb.get<int64_t>(po::SnappedTo);
            const int dUid = sn > 0 ? (int)(sn - 1) : -1;
            const int oUid = obj ? obj->uid : -1;
            if (dUid != oUid) {
                const Obj* hit = nullptr;
                if (dUid >= 0) {
                    if (K.near) for (const Obj* o : *K.near) if (o->uid == dUid) { hit = o; break; }
                    if (!hit && K.slopes) for (const Obj* o : *K.slopes) if (o->uid == dUid) { hit = o; break; }
                    if (!hit) hit = shadowObjByUid(dUid, fr);
                }
                if (dUid < 0) { obj = nullptr; dist = 0.f; } else if (hit) { obj = hit; dist = (float)Pb.f64(po::SnapDist); }
            } else if (oUid >= 0) dist = (float)Pb.f64(po::SnapDist);
        };
        snapFrom(sh.img, c.snapObj, c.snapDist);
        if (T.ds.active && T.ds.two.img.b.size() >= 0xc80) snapFrom(T.ds.two.img, c.snapObj2, c.snapDist2);
    }
    if (supTouch) {

        double supPreY = sh.ptEntry.ok ? (double)sh.ptEntry.posY : (double)c.y;

        bool orbFinal = false;
        if (fr == 0 && !c.dual && sh.img.b.size() >= 0xc80 && sh.atExit.b.size() >= 0xc80 && (std::fabs((double)sh.img.f32(po::PosY) - (double)sh.atExit.f32(po::PosY)) > 0.0005 || std::fabs((double)sh.img.f32(po::PosX) - (double)sh.atExit.f32(po::PosX)) > 0.0005))
            for (const auto& f : outT.fired) if (f.first == 43) { orbFinal = true; break; }
        if (orbFinal) {
            State b2 = c;
            b2.xAbs = sh.img.f32(po::PosX);
            b2.y = sh.img.f32(po::PosY);
            supplyTouch(b2, supPreY);
        }
        if (tpAfterExit && sh.atExit.b.size() >= 0xc80) {

            State b = c;
            b.xAbs = sh.atExit.f32(po::PosX);
            b.y = sh.atExit.f32(po::PosY);
            supplyTouch(b, supPreY);
            c.trig = b.trig;
            c.trigT = b.trigT;
            std::memcpy(c.fireB, b.fireB, sizeof(c.fireB));
        } else
            supplyTouch(c, supPreY);        ++g_shStats.supTouchRan;
        if (!(c.trig == modelW.trig) || c.trigT != modelW.trigT || std::memcmp(c.fireB, modelW.fireB, sizeof(c.fireB)) != 0) ++g_shStats.supTouchDiff;
    }
    writeBody2(T.ds.two.img, &T.ds.two.rt);
    if (g_camy && dbPortal) ++g_camyObs.shPortalNew;
    const bool bandHeld = holdA && dbPortal && !fr && !c.dual && !dbDualOn && (c.bandBranch & kBandAnchorA) && (double)c.xAbs < g_anchorBandB.exitX && (dbFree || bandHeightFor(dbTy) > 0.0);
    if (bandHeld && !dbFree) { c.bandRefY = dbY; c.bandBranch |= kBandHeldPortal; }
    if (dbPortal && !bandHeld) c.bandBranch &= (uint8_t)~(kBandAnchorA | kBandHeldPortal);

    if (own.freeMode != ((c.bandBranch & kBandFreeKnown) && (c.bandBranch & kBandFree)))
        c.bandBranch = (uint8_t)((c.bandBranch & ~kBandFree) | kBandFreeKnown | (own.freeMode ? kBandFree : 0));

    if ((c.bandBranch & kBandAnchorA) && g_anchorBandB.have && (double)c.xAbs >= g_anchorBandB.exitX) {
        c.bandFloor = g_anchorBandB.floorY; c.bandCeil = g_anchorBandB.ceilY; c.bandOffY = 0.f;
        if (c.bandBranch & kBandHeldPortal) { const FlyBand hb = heldExitBand(c.bandRefY, (int)c.mode); c.bandFloor = (float)hb.floorY; c.bandCeil = (float)hb.ceilY; }
        c.bandBranch &= (uint8_t)~(kBandAnchorA | kBandHeldPortal);
        ++g_camyObs.anchorExits;
    }

    if (dbPortal && !bandHeld && !dbFree && !fr && (c.dual || (!dbDualOn && bandHeightFor(dbTy) > 0.0))) {
        if (dbDualOn || !c.dual) c.bandRefY = dbY;
        const double H = c.dual ? std::max(bandHeightDual(c.mode), bandHeightDual(c.mode2)) : bandHeightFor(dbTy);
        const FlyBand nb = bandFor((double)c.bandRefY, H);
        c.bandFloor = (float)nb.floorY;
                    c.bandOffY = 0.f;
        c.bandCeil = (float)nb.ceilY;

        if (g_bandTrackEnd >= 0 && K.t > g_bandTrackEnd) c.bandBranch |= kBandPastEnd;
        if (g_camy) { c.camPortal = 1; c.camTwStart = c.camY; ++g_camyObs.shEnter; g_camyEv = CamyPortalEv{true, false, c.dual != 0, false, (long long)K.t, (int)c.mode, (float)dbY}; }
    } else if (g_camy && dbPortal && !fr) {
        c.camPortal = 0; ++g_camyObs.shLeave; g_camyEv = CamyPortalEv{true, true, c.dual != 0, dbFree, (long long)K.t, (int)c.mode, (float)dbY};
    }
    if (supCtrl) {
        const int hit = ctrlBoxAt((double)c.xAbs, sh.ptEntry.ok ? (double)sh.ptEntry.posY : (double)c.y, c.mode, c.mini != 0, t_inputEffValid ? t_inputEff != 0 : input != 0);
        uint8_t nc = (uint8_t)(hit >= 0 ? hit : ctrlBase);
        if (nc)
            for (const CtrlTrig& ct : g_ctrlTrigs)
                if (!ct.gated && ct.v == -1 && ct.cx > (double)s.xAbs && ct.cx <= (double)c.xAbs) { nc = 0; break; }
        ++g_shStats.supCtrlRan;
        if (nc != c.ctrlT) ++g_shStats.supCtrlDiff;
        c.ctrlT = nc;
    }

    ctrlCrossedApply(c, s, dead);
    if (c.frame != 0) { c.ctrlT = 0; c.ctrlT2 = 0; }
    if (tpTouchIdx) c.tpTouch = (uint8_t)tpTouchIdx;
    if (supGrav) {
        const uint8_t hit = gravBoxAt((double)c.xAbs, sh.ptEntry.ok ? (double)sh.ptEntry.posY : (double)c.y, c.mode, c.mini != 0, gravTrig);

        uint8_t evFire = 0;
        if (g_gravEventsHook && g_tpEventsSupplyOn())
            for (const int guid : g_gravEventsHook((long long)K.t)) {
                if (guid < 0) continue;
                ++g_shStats.gravEvSeen;
                bool crossing = false;
                for (const GravTrig& gt : g_gravTrigs) crossing = crossing || gt.uid == guid;
                if (crossing) continue;
                size_t bi = 0;
                for (; bi < g_gravTouchBoxes.size(); ++bi) if (g_gravTouchBoxes[bi].uid == guid) break;
                if (bi == g_gravTouchBoxes.size()) { ++g_shStats.gravEvNoBox; continue; }
                evFire = (uint8_t)(bi + 1);
                ++g_shStats.gravEvUnmodelled;
                const double bx = g_gravTouchBoxes[bi].cx, fx = (double)c.xAbs;
                for (const GravTrig& gt : g_gravTrigs) if (gt.cx > std::min(bx, fx) && gt.cx <= std::max(bx, fx)) { ++g_shStats.gravEvOrderRisk; break; }
            }
        const uint8_t ng = t_gravEvent ? t_gravEvent : (evFire ? evFire : (hit ? hit : gravBase));
        if (evFire && !t_gravEvent) ++g_shStats.gravEvApplied;
        ++g_shStats.supGravRan;
        if (ng != c.gravTouch) ++g_shStats.supGravDiff;
        c.gravTouch = ng;
        if (g_dualGravTouch && s.dual) {
            const uint8_t hit2 = gravBoxAt((double)c.xAbs, sh.ptEntry.ok ? (double)sh.ptEntry.posY : (double)c.y, c.mode, c.mini != 0, gravTrig, true);
            if (hit2) c.gravTouch2 = hit2;
        }
    }

    if (g_reverseTrig && !g_revTrigs.empty() && !outT.died && !dead && c.frame == 0 && s.frame == 0 && !c.dual && !s.dual && (g_rotQ.empty() || cRotChan == 0)) {
        if (!(s.rotRev & 1u)) {
            const uint8_t back0 = g_tpBack ? s.tpBack : 0;
            const double xp = crossXOf(crossBaseX(s), back0), xn = crossXOf(crossBaseX(c), back0);
            for (const RevTrig& t : g_revTrigs) {
                if (t.cx > xn) break;
                if (t.cx <= xp) continue;
                c.rev = (uint8_t)!c.rev;
                if (g_tpBack) c.tpBack = tpBackAfter(c.tpBack, t.backIdx);
                ++g_shRevCrossFires;
            }
        } else {
            const double xp = (double)s.xAbs, xn = (double)c.xAbs;
            for (size_t i = g_revTrigs.size(); i-- > 0;) {
                const RevTrig& t = g_revTrigs[i];
                if (t.cx < xn) break;
                if (t.cx >= xp) continue;
                c.rev = (uint8_t)!c.rev;
                ++g_shRevCrossFires;
            }
        }
    }

    if (g_reverseTrig && !g_revTouchBoxes.empty() && !outT.died && !dead && c.frame == 0 && !c.dual && !s.dual) {
        const int fired = revTouchApply(c, sh.ptEntry.ok ? (double)sh.ptEntry.posY : (double)c.y);
        if (fired) g_shRevTouchFires += fired;
    }

    if (g_lockBox >= 0 && s.trig.test(g_lockBox)
        && (double)((long long)K.t - (long long)s.fireB[g_lockBox] - 1) <= g_lockTicks)
        c.lockOff = s.lockOff + (float)((double)c.xAbs - (double)s.xAbs);
    pm(7);
    dead = (fxApply && t_fixKill);
    if (dead) ++g_shStats.supFixKill;
    if (shDebugAt(K.t)) std::fprintf(shDebugOut(), "shstep t=%lld OUT c.x %.4f c.y %.4f c.vy %.4f c.mini %d c.flip %d c.rev %d c.rot %.3f sh9f8 %.2f decl-ok\n", K.t, (double)c.xAbs, (double)c.y, (double)c.vy, (int)c.mini, (int)c.flip, (int)c.rev, (double)c.rot, (double)sh.img.f32(0x9f8));
    if (shDebugAt(K.t) && (T.ds.active || T.ds.ended)) { std::fprintf(shDebugOut(), "shstep t=%lld P1 rect w %.3f h %.3f 9f8 %.3f pos %.4f %.4f | P2 rect w %.3f 9f8 %.3f pos %.4f %.4f\n", K.t, (double)sh.img.f32(0x360), (double)sh.img.f32(0x364), (double)sh.img.f32(0x9f8), (double)sh.img.f32(po::PosX), (double)sh.img.f32(po::PosY), (double)T.ds.two.img.f32(0x360), (double)T.ds.two.img.f32(0x9f8), (double)T.ds.two.img.f32(po::PosX), (double)T.ds.two.img.f32(po::PosY)); std::fprintf(shDebugOut(), "shstep t=%lld P2 active %d ended %d fired:", K.t, (int)T.ds.active, (int)T.ds.ended); for (const auto& f : T.outs[1].fired) std::fprintf(shDebugOut(), " %d:%d%s", f.first >= 1000 ? f.first - 1000 : f.first, f.second, f.first >= 1000 ? "*" : ""); std::fprintf(shDebugOut(), "\n"); }
    g_shStats.ns += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0c).count();
    struct AfterClock {
        bool on; std::chrono::steady_clock::time_point t0;
        explicit AfterClock(bool o) : on(o) { if (on) t0 = std::chrono::steady_clock::now(); }
        ~AfterClock() { if (on) shProfTl().ns[9] += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); }
    } afterClock(g_shProf.on);
    if (!c.dual) c.a1cLatch = (uint8_t)((sh.img.u8(gdcol::po::Boost) ? 1 : 0) | (c.a1cLatch & 2));
    if (c.dual && T.ds.active) {
        const std::vector<int>& F2 = T.ds.two.fireOrder;
        const int v0 = F2.empty() ? -1 : F2[0];
        if (v0 < 0) c.usedOrb2 = nullptr;
        else if (!(c.usedOrb2 && c.usedOrb2->uid == v0)) {
            const Obj* f = nullptr;
            if (K.orbs) for (const Obj* ob : *K.orbs) if (ob && ob->uid == v0) { f = ob; break; }
            c.usedOrb2 = f;
        }
        c.usedOrbOld2 = F2.size() > 1 ? F2[1] : -1;
        for (int k = 0; k < 3; ++k) c.usedOrbHist2[k] = F2.size() > (size_t)(2 + k) ? F2[(size_t)(2 + k)] : -1;
    }
    {
        const std::vector<int>& F = sh.fireOrder;
        const int u0 = F.empty() ? -1 : F[0];
        if (u0 < 0) c.usedOrb = nullptr;
        else if (!(c.usedOrb && c.usedOrb->uid == u0)) {
            const Obj* f = nullptr;
            if (K.orbs) for (const Obj* ob : *K.orbs) if (ob && ob->uid == u0) { f = ob; break; }
            c.usedOrb = f;
        }
        c.usedOrbOld = F.size() > 1 ? F[1] : -1;
        for (int k = 0; k < 3; ++k) c.usedOrbHist[k] = F.size() > (size_t)(2 + k) ? F[(size_t)(2 + k)] : -1;

        if (K.trigs && u0 >= 0 && u0 != (s.usedOrb ? s.usedOrb->uid : -1) && u0 != s.usedOrbOld && u0 != s.usedOrbHist[0] && u0 != s.usedOrbHist[1] && u0 != s.usedOrbHist[2]) {
            for (const auto& tb : *K.trigs) {
                const TouchTrig* T = tb.first;
                if (!T->spawnRing || T->uid != u0 || (c.trig & tb.second)) continue;
                c.trig |= tb.second;
                c.trigT = (int32_t)K.t;
                const int b = touchBitIndex(tb.second);
                if (g_touchFireT[b] < 0) g_touchFireT[b] = (int)K.t;
                c.fireB[b] = (uint16_t)K.t;
                if (b < 32) { if (std::find(t_tailFired.begin(), t_tailFired.end(), u0) == t_tailFired.end()) c.trigBtn |= (1u << b); else c.trigBtn &= ~(1u << b); }
            }
        }
    }    {
        c.held = input ? 1 : 0;
        c.jumpBuf = input ? 1 : 0;
        c.holdDead = (input && !sh.img.u8(0x98d)) ? 1 : 0;
    }
    {
        const std::vector<int>& F = sh.fireOrder; size_t added = 0;
        for (; added < F.size(); ++added) if (!t_evPreFire.empty() && F[added] == t_evPreFire[0]) break;
        t_bodyFiredOut.uids.assign(F.begin(), F.begin() + (std::ptrdiff_t)added);
        t_bodyFiredOut.valid = true;
    }
    if (folPlan) { if (!dead) followTouchStart(s, K, c, folNew, folOk); c.followF[0] = folNew[0]; c.followF[1] = folNew[1]; c.followOk = folOk; }
    portalDeriveClocks(s, c, c.flipT, c.modeT);
    portalStateDerive(s, T, sh, c, K.t);
    if (!s.dual && !c.dual) c.revOff = (float)sh.img.f64(0x9d8);
    if (!s.dual && !c.dual) {
        StaleBooks dd;
        staleDeriveTo(s, c, sh, dd);
        c.rHover = dd.rHover;
        if (g_shadowSpiderJump) c.spiderJumpT = dd.spiderJumpT;
    }
    if (g_hsShadow) {
        State dd = c; inputHsDerive(c, sh.img, false, dd); c.gdHS = dd.gdHS; c.gdAux = dd.gdAux;
        if (s.dual && c.dual && T.ds.active && T.ds.two.img.b.size() >= 0xc80) { inputHsDerive(c, T.ds.two.img, true, dd); c.gdHS2 = dd.gdHS2; c.gdAux = dd.gdAux; }
    }
    if (c.frame == 0) {
        State dd = c; collisionEventsDerive(s, c, sh.img, T, dd); c.rideLanded = dd.rideLanded; c.ceilT = dd.ceilT; c.ceilM4 = dd.ceilM4;
        if (s.dual && c.dual && T.ds.active && T.ds.two.img.b.size() >= 0xc80) { collisionEventsDerive2(s, c, T.ds.two.img, dd); c.rideLanded2 = dd.rideLanded2; }
    }
    c.tpSkip = (uint8_t)((c.tpSkip & ~8) | (tpOrbMoved ? 8 : 0));
    if (g_tpTrigJumpNext) {
        c.tpSkip = (uint8_t)(c.tpSkip & ~4);
        if (tpJumpNow && c.frame == 0 && !c.dual && !c.rev) { c.tpSkip |= 4; c.tpFromX = (float)tpJumpFrom; }
    }
    c.bandAnim = bandTimerDerive(s, own);
    {
        static std::FILE* const ff = [] { const char* e = std::getenv("P9DUMPF"); return e && e[0] ? std::fopen(e, "w") : nullptr; }();
        if (ff) { std::fprintf(ff, "%lld", K.t); for (const auto& f : outT.fired) if (f.first >= 1000) std::fprintf(ff, ",%d:%d", f.second, f.first - 1000); std::fprintf(ff, "\n"); }
        }
    {
        static std::FILE* const ef = [] {
            const char* e = std::getenv("EVDUMP");
            if (!e || !e[0]) return static_cast<std::FILE*>(nullptr);
            std::string nm = e;
            const size_t k = nm.find("%p");
            if (k != std::string::npos) nm.replace(k, 2, std::to_string(
#ifdef _WIN32
                (int)GetCurrentProcessId()
#else
                (int)getpid()
#endif
            ));
            return std::fopen(nm.c_str(), "w");
        }();
        static thread_local std::vector<gdev::EvTok> evToks;
        if (ef || gdev::evAnyListened()) eventsOfPass(sh, outT.fired, evToks, (dualOn && (T.ds.active || T.ds.ended)) ? &T.ds.two.fireOrder : nullptr, s.dashing != 0, s.dashing2 != 0);
        if (ef || gdev::evAnyListened())
            for (const gdev::EvTok& t : outT.gameEvents) if (t.ev == gdev::kSpiderTeleport || t.ev == gdev::kGravityInverted || t.ev == gdev::kGravityRestored) evToks.push_back(t);
        const bool evSolo = !s.dual && !c.dual;
        if (gdev::evChainOn() && (evSolo || gdev::evAnyListened())) {
            std::vector<int> evs;
            if (gdev::evAnyListened()) for (const gdev::EvTok& t : evToks) if (gdev::evHeardAt(t.ev, (double)c.xAbs)) evs.push_back(t.ev);
            const size_t nGameEv = evs.size();
            c.collOn = s.collOn;
            if (evSolo && gdev::g_collFed && gdev::g_collLook && c.frame == 0) {
                const uint8_t was = (uint8_t)(s.collOn & ~gdev::kCollUnknown);
                const uint8_t now = gdev::g_collLook((double)c.xAbs, (double)c.y, gdev::collHalf(c.mini ? 0.6 : 1.0, (double)c.rot), was);
                if (!(now & gdev::kCollUnknown)) {
                    if (!(s.collOn & gdev::kCollUnknown))
                        for (size_t sl = 0; sl < gdev::g_collIds.size(); ++sl) if ((now ^ was) & (1u << sl)) evs.push_back(gdev::kCollTok + 2 * (int)sl + ((now >> sl) & 1));
                    c.collOn = now;
                }
            }
            if (evSolo && !gdev::g_orbTokUids.empty() && t_bodyFiredOut.valid) {
                const std::vector<int>& bf = t_bodyFiredOut.uids;
                for (size_t i = bf.size(); i-- > 0;) {
                    const auto oi = std::lower_bound(gdev::g_orbTokUids.begin(), gdev::g_orbTokUids.end(), bf[i]);
                    if (oi == gdev::g_orbTokUids.end() || *oi != bf[i]) continue;
                    bool boxed = false;
                    if (K.trigs) for (const auto& tb : *K.trigs) if (tb.first->uid == bf[i]) { boxed = true; break; }
                    if (boxed) continue;
                    const bool button = std::find(t_tailFired.begin(), t_tailFired.end(), bf[i]) == t_tailFired.end();
                    evs.push_back(gdev::kOrbTok + 4 * (int)(oi - gdev::g_orbTokUids.begin()) + (button ? 1 : 0) + (pressLatTwo(s.mode) ? 2 : 0));
                    ++gdev::g_orbTokMade;
                    if (gdev::g_orbDbgUid >= 0) gdev::orbDbgOnce("token", bf[i], (long long)K.t, button ? 1 : 0);
                }
            }
            if (evSolo && !gdev::g_pickTokUids.empty()) {
                for (const auto& f : outT.fired) {
                    if (f.first < 1000 || (f.first % 1000 != 0x14 && f.first % 1000 != 0x2d)) continue;
                    const auto pi = std::lower_bound(gdev::g_pickTokUids.begin(), gdev::g_pickTokUids.end(), f.second);
                    if (pi == gdev::g_pickTokUids.end() || *pi != f.second) continue;
                    bool boxed = false;
                    if (K.trigs) for (const auto& tb : *K.trigs) if (tb.first->uid == f.second) { boxed = true; break; }
                    if (boxed) continue;
                    evs.push_back(gdev::kPickTok + (int)(pi - gdev::g_pickTokUids.begin()));
                    ++gdev::g_pickTokMade;
                }
            }
            const size_t nKeyEv = evs.size();
            if (evSolo && gdev::g_tapFed) {
                const int edge = (input && !s.action) ? 1 : (!input && s.action) ? 2 : 0;
                c.tapWin = (s.tapWin << 1) & gdev::g_tapWinMask;
                std::memcpy(c.tapN, s.tapN, sizeof c.tapN);
                std::memcpy(c.tapAge, s.tapAge, sizeof c.tapAge);
                c.tapDown = s.tapDown;
                const auto& taps = gdtrig::g_togTable.taps;
                for (const gdtrig::TogTap& tp : taps)
                    if (tp.chain && !tp.perPress && tp.slot >= 0 && c.tapN[tp.slot] >= tp.cap && c.tapAge[tp.slot] < tp.sat) ++c.tapAge[tp.slot];
                const ButtonEdges be = g_tapByPlayer ? buttonEdges(input, (int)s.action, (long long)K.t) : ButtonEdges{};
                if (g_tapByPlayer ? (be.press | be.release) != 0 : edge != 0) {
                    const double px = crossXOf((double)s.xAbs, s.tpBack);
                    for (size_t k = 0; k < taps.size(); ++k) {
                        const gdtrig::TogTap& tp = taps[k];
                        const int ed = g_tapByPlayer ? tapEdgeOf(be, tp.by, tp.thold != 0) : edge;
                        if (!ed || !tp.chain || !(px >= tp.cx) || px >= tp.stopCx || (ed == 2 && !tp.thold)) continue;
                        if (!tp.narrow) evs.push_back(gdev::kTapTok + 4 * (int)k + ed);
                        if (tp.perPress) c.tapWin |= 1u;
                        if (tp.slot >= 0 && c.tapN[tp.slot] < tp.cap) ++c.tapN[tp.slot];
                        if (!tp.narrow) gdev::tapEdgeNote(c.tapDown, tp.slot, ed);
                    }
                }
            }
            if (!evs.empty()) c.evgate = gdev::evChainAdd(s.evgate, (long long)K.t, evs);
            if (nKeyEv) c.evKey = gdev::evDigest(s.evKey, (long long)K.t, std::vector<int>(evs.begin(), evs.begin() + (long)nKeyEv));
            if (gdev::g_evCanonCheck && nKeyEv) {
                uint64_t po = s.evgate; { std::lock_guard<std::mutex> lk(gdev::g_evOwnMu); const auto it = gdev::g_evOwnChain.find(s.evKey); if (it != gdev::g_evOwnChain.end()) po = it->second; }
                const uint64_t full = gdev::evChainAdd(po, (long long)K.t, evs);
                std::lock_guard<std::mutex> lk(gdev::g_evOwnMu); gdev::g_evOwnChain.emplace(c.evKey, full); gdev::g_evOwnParent.emplace(c.evKey, s.evKey);
            }
        }
        if (ef) {
            std::string line;
            char buf[48];
            for (const gdev::EvTok& t : evToks) { std::snprintf(buf, sizeof buf, ",%d:%d:%d", t.ev, t.uid, t.type); line += buf; }
            if (c.evgate) { std::snprintf(buf, sizeof buf, ";%016llx", (unsigned long long)c.evgate); line += buf; }
            std::fprintf(ef, "%lld%s\n", K.t, line.c_str());
        }
    }
    if (!c.dual) { c.revCarry = (float)sh.img.f64(0x9e0); }
    fcheck::applyFamilies({s, c, K.t, &sh, &T, input, &own, nullptr}, c);

    for (const GpHandoff& h : g_gpHandoff)
        if (K.xPrev < h.x && K.x >= h.x) {
            c.portalLatch &= ~GravLatch::bit(h.bit);
            c.portalLatch2 &= ~GravLatch::bit(h.bit);
        }
    t_rotBookOn = true; t_rotBookBits = holdPending ? holdBits : 0;
    return c;
}

inline void shadowRotFinish(State& c, uint64_t spentBefore) {
    if (t_shTrigBand.valid) {
        t_shTrigBand.valid = false;
        c.bandFloor = t_shTrigBand.f; c.bandCeil = t_shTrigBand.c; c.bandOffY = 0.f;
    }
    ShadowRotHold& H = t_shRotHold;
    if (!H.valid) return;
    H.valid = false;
    const int frC = (int)c.frame;
    const uint64_t newly = c.rotSpent & ~spentBefore;
    const bool ok = !c.dual && (frC == 0 || frC == 1 || frC == 3) && newly == H.bits && H.side == (frC ? 1 : 0) && H.up == shGdUp(frC, c.flip) && H.left == shGdLeft(frC, c.rev);
    if (g_shadowSDiff) {
        ++g_shSd2.rotHolds;
        if (ok) ++g_shSd2.rotOk;
        else if (c.dual) ++g_shSd2.rotFailDual;
        else if (!(frC == 0 || frC == 1 || frC == 3)) ++g_shSd2.rotFailFrame;
        else if (newly != H.bits) ++g_shSd2.rotFailSlots;
        else if (H.side != (frC ? 1 : 0)) ++g_shSd2.rotFailSide;
        else if (H.up != shGdUp(frC, c.flip)) ++g_shSd2.rotFailUp;
        else ++g_shSd2.rotFailLeft;
    }
    if (g_shadowRotProbe) std::fprintf(shDebugOut(), "shrotfinish t=%lld accept=%d frame %d spent %llx/%llx\n", H.t, ok ? 1 : 0, frC, (unsigned long long)newly, (unsigned long long)H.bits);
    if (!ok) { c.slRef = 0; c.slRef2 = 0; ++g_shStats.declinedFrame; return; }
    double u = (double)H.x, v = (double)H.y;
    if (frC) toFrame(frC, (double)H.x, (double)H.y, u, v);
    c.xAbs = (float)u; c.y = (float)v;
    c.vy = frC == 3 ? -(float)H.vy : (float)H.vy;
    if (H.mode != (int)c.mode) ++g_shStats.modeDiff;
    c.mode = (uint8_t)H.mode;
    c.mini = H.mini;
    c.grounded = H.grounded;
    c.rot = H.rot;
    if (H.mode == 2) c.rotStep = H.rotStep;
    c.boost = H.boost;
    c.dashing = H.dashing;
    if (H.dashing) c.dashSlope = H.dashSlope;
    c.dx = H.dx;
}

inline void collisionEventsDerive(const State& s, const State& c, const gdcol::Mem& P, const ShadowThread& T, State& d) {
    using namespace gdcol;
    d.rideLanded = c.rideLanded; d.ceilT = c.ceilT; d.ceilM4 = c.ceilM4;
    const bool flippedNow = P.u8(po::Upside) != 0 || s.flip != 0 || c.flip != 0;
    const bool shOn = P.u8(po::OnSlope) != 0, shG = P.u8(po::G) != 0;
    bool press = false;
    double mc = 0.0;
    if (shOn) {
        const long long wi = shadowIdxOf(T, (int)P.get<int32_t>(0x690));
        if (wi >= 0) {
            const GObj& R = T.world[(size_t)wi];
            if (R.rw > 0.0f) {
                mc = (R.sy1 - R.sy0) / (double)R.rw;
                const bool isTop = R.slopeDir == 1 || R.slopeDir == 3 || R.slopeDir == 5 || R.slopeDir == 6;
                const double dirSign = (P.u8(po::Leftward) != 0) ? -1.0 : 1.0;

                press = !flippedNow && isTop && dirSign * mc < 0.0;
            }
        }
    }

    const uint8_t landed = (uint8_t)1;
    d.rideLanded = (shOn && !press) ? (s.onSlope ? s.rideLanded : landed) : s.rideLanded;
    if (press) {
        int v = std::min<int>((int)s.ceilT + 1, 200);
        if (s.onSlope && s.ceilT == 0) v = std::min<int>(std::max<int>(v, (int)s.slopeT + 1), 200);
        d.ceilT = (uint8_t)v;
        d.ceilM4 = (uint8_t)std::min<long>(255, std::lround(std::fabs(mc) * 4.0));
    } else if (s.ceilT > 0) {
        if (c.grounded && !s.grounded) { d.ceilT = s.ceilT; d.ceilM4 = s.ceilM4; }
        else { d.ceilT = 0; d.ceilM4 = 0; }
    } else { d.ceilT = s.ceilT; d.ceilM4 = s.ceilM4; }
}inline void collisionEventsDerive2(const State& s, const State& c, const gdcol::Mem& P, State& d) {
    using namespace gdcol;
    d.rideLanded2 = c.rideLanded2;
    const bool shOn = P.u8(po::OnSlope) != 0, shG = P.u8(po::G) != 0;
    if (shOn) d.rideLanded2 = s.onSlope2 ? s.rideLanded2 : (uint8_t)(shG ? 1 : 0);
    else d.rideLanded2 = s.rideLanded2;
}

inline void inputHsDerive(const State& c, const gdcol::Mem& P, bool second, State& d) {
    using namespace gdcol;
    const uint8_t hs = (uint8_t)((P.u8(0x98d) ? kHsH : 0) | (P.u8(0x98e) ? kHsS : 0));
    if (!second) { d.gdHS = (uint8_t)((c.gdHS & ~3) | hs); d.gdAux = (uint8_t)(c.gdAux & ~6); }
    else { d.gdHS2 = (uint8_t)((c.gdHS2 & ~3) | hs); d.gdAux = (uint8_t)(c.gdAux & ~(6 << 4)); }
}

inline void staleDerive(const State& s, const State& c, const gdcol::SelfShadow& sh, State& d) { staleDeriveTo(s, c, sh, d); }
template <class Out> inline void staleDeriveTo(const State& s, const State& c, const gdcol::SelfShadow& sh, Out& d) {
    using namespace gdcol;
    const Mem& P = sh.img;
    d.revOff = (float)P.f64(0x9d8);
    const double stamp = P.f64(0x828);
    if (stamp != 0.0) {
        const double age = (P.f64(po::Time) - stamp) / t_shSec;
        const ShadowLite* bl = (g_shadowSpiderJump || fcheck::g_on) ? slOf(c.slRef) : nullptr;
        const long ph = bl ? ((bl->flags2 & kSlSpiderPass) ? 1 : 0) - ((bl->flags2 & kSlSpiderEarly) ? 1 : 0) : 0;
        d.spiderJumpT = (uint8_t)std::min<long>(spiderJumpGraceTicks(), std::max<long>(0, std::lround(age) - ph));
    } else d.spiderJumpT = c.spiderJumpT;

    const bool hx = sh.atExit.b.size() >= 0xc80;
    const Mem& X = hx ? sh.atExit : P;
    const bool exitHover = X.u8(0x9a4) == 0 && X.u8(0x98d) && !X.u8(0x98e);
    const bool imgHover = P.u8(0x9a4) == 0 && P.u8(0x98d) && !P.u8(0x98e);
    if (c.mode == 5 && (exitHover || imgHover)) {
        const double tw = timeWarpAt((double)c.xAbs, g_warpOffChan && !g_rotQ.empty() ? (int)c.rotChan : -1);
        const float dtS = (tw != 1.0) ? (float)(0.25 * (double)(float)tw) : 0.25f;
        const double inc = (double)((dtS * 0.9f) * 0.1f);
        const double w = exitHover ? X.f64(0x838) : P.f64(0x838);
        d.rHover = (uint8_t)std::max(0, (int)robotHoverTicks(tw) - (int)std::lround(w / inc));
    } else d.rHover = c.mode == 5 ? (uint8_t)0 : c.rHover;
    (void)s;
}inline void registerCollisionFamily() {
    static bool done = false;
    if (done) return;
    done = true;

    fcheck::registerFamily("collision_carry", {"slopeM", "slopeUid0", "slopeUidNow", "rideLanded", "seatT", "seatSpd", "ceilT", "ceilM4", "ceilLatch", "ceilMode", "ceilPin", "stickFb", "stickSlope", "hitG", "freeHalf", "groundUid"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || cx.c.frame != 0 || cx.c.dual || cx.s.dual) return;
        d.slopeM = cx.s.slopeM; d.slopeUid0 = cx.s.slopeUid0; d.slopeUidNow = cx.s.slopeUidNow; d.rideLanded = cx.s.rideLanded; d.seatT = cx.s.seatT; d.seatSpd = cx.s.seatSpd;
        d.ceilT = cx.s.ceilT; d.ceilM4 = cx.s.ceilM4; d.ceilLatch = cx.s.ceilLatch; d.ceilMode = cx.s.ceilMode; d.ceilPin = cx.s.ceilPin; d.stickFb = cx.s.stickFb; d.stickSlope = cx.s.stickSlope;
        d.hitG = cx.s.hitG; d.freeHalf = cx.s.freeHalf; d.groundUid = cx.s.groundUid;
    });
    fcheck::registerFamily("collision_events", {"rideLanded", "ceilT", "ceilM4"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || !cx.thread || cx.c.frame != 0) return;
        const gdcol::SelfShadow& sh = *static_cast<const gdcol::SelfShadow*>(cx.shadow);
        collisionEventsDerive(cx.s, cx.c, sh.img, *static_cast<const ShadowThread*>(cx.thread), d);
    });

    fcheck::registerFamily("collision_events2", {"rideLanded2"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || !cx.thread || cx.c.frame != 0 || !cx.c.dual || !cx.s.dual) return;
        const ShadowThread& T = *static_cast<const ShadowThread*>(cx.thread);
        if (!T.ds.active || T.ds.two.img.b.size() < 0xc80) return;
        collisionEventsDerive2(cx.s, cx.c, T.ds.two.img, d);
    });
    fcheck::registerFamily("input_hs", {"gdHS", "gdHS2"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || !cx.thread || !g_hsShadow) return;
        const gdcol::SelfShadow& sh = *static_cast<const gdcol::SelfShadow*>(cx.shadow);
        State dd = cx.c;
        inputHsDerive(cx.c, sh.img, false, dd);
        if (cx.s.dual && cx.c.dual) {
            const ShadowThread& T = *static_cast<const ShadowThread*>(cx.thread);
            if (!T.ds.active || T.ds.two.img.b.size() < 0xc80) return;
            inputHsDerive(dd, T.ds.two.img, true, dd);
        }

        const uint8_t pend1 = (uint8_t)(((cx.c.gdAux & 2) ? kHsS : 0) | ((cx.c.gdAux & 4) ? kHsH : 0));
        const uint8_t pend2 = (uint8_t)((((cx.c.gdAux >> 4) & 2) ? kHsS : 0) | (((cx.c.gdAux >> 4) & 4) ? kHsH : 0));
        d.gdHS = (uint8_t)((cx.c.gdHS & ~3) | ((dd.gdHS & 3) | pend1));
        d.gdHS2 = (uint8_t)((cx.c.gdHS2 & ~3) | ((dd.gdHS2 & 3) | pend2));
    });
    fcheck::registerFamily("stale_books", {"revOff", "spiderJumpT", "rHover"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || cx.c.dual || cx.s.dual) return;
        staleDerive(cx.s, cx.c, *static_cast<const gdcol::SelfShadow*>(cx.shadow), d);
    });

    fcheck::Family* staleKey = fcheck::registerFamily("stale_revoff_key", {"revOff"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || cx.c.dual || cx.s.dual) return;
        staleDerive(cx.s, cx.c, *static_cast<const gdcol::SelfShadow*>(cx.shadow), d);
        if (revOffBucket(d.revOff) == revOffBucket(cx.c.revOff)) d.revOff = cx.c.revOff;
    });
    fcheck::declareExtraWrites(staleKey, {"spiderJumpT", "rHover"});

    fcheck::registerFamily("timer_laws", {"flipT", "modeT", "bandAnim"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || cx.c.dual || cx.s.dual) return;
        d.flipT = (gdUpOf(cx.c) != gdUpOf(cx.s)) ? 0 : (uint8_t)std::min<int>(kFlipGraceTicks, (int)cx.s.flipT + 1);
        d.modeT = (cx.c.mode != cx.s.mode) ? 0 : (uint8_t)std::min<int>(kFlipGraceTicks, (int)cx.s.modeT + 1);
        if (g_staticCamCol) d.bandAnim = bandAnimStep(cx.s.bandAnim);
    });
    fcheck::registerFamily("collision", {"snapObj", "snapDist", "onSlope", "slopeT"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || cx.c.frame != 0 || cx.c.dual || cx.s.dual) return;
        const gdcol::SelfShadow& sh = *static_cast<const gdcol::SelfShadow*>(cx.shadow);
        const gdcol::Mem& P = sh.img;
        using namespace gdcol;

        d.onSlope = P.u8(po::OnSlope) ? 1 : 0;
        if (d.onSlope) {
            const double raw = (P.f64(po::Time) - P.f64(0x598)) / t_shSec;
            d.slopeT = (uint8_t)std::min(24L, std::max(0L, std::lround(raw) - 1));
        }
    });
}

inline State shadowAdvance(const State& s, int input, const StepCtx& K, bool& dead, int input2 = -1) {
    static const bool chk = std::getenv("SHSTEP_MEMOCHECK") != nullptr;
    static const bool pure = std::getenv("SHSTEP_PURECHECK") != nullptr;
    if (pure) {
        bool d1 = false;
        State c1 = shadowAdvanceImpl(s, input, K, d1, input2);
        dead = d1;
        if ((uint64_t)(K.t * 2654435761ull + (uint64_t)(s.xAbs * 16.0)) % 7 != 0) return c1;
        t_shAlt = true;
        bool d2 = false;
        State c2 = shadowAdvanceImpl(s, input, K, d2, input2);
        t_shAlt = false;
        static std::atomic<long long> nChecked{0}, nBad{0};
        ++nChecked;
        State a = c1, b = c2;
        a.slRef = b.slRef = 0; a.slRef2 = b.slRef2 = 0;
        const unsigned char* pa = reinterpret_cast<const unsigned char*>(&a);
        const unsigned char* pb = reinterpret_cast<const unsigned char*>(&b);
        std::string diff;
        for (size_t i = 0; i < sizeof(State); ++i) if (pa[i] != pb[i]) diff += " S+" + std::to_string(i);
        const gdcol::ShadowLite* l1 = gdcol::slOf(c1.slRef); const gdcol::ShadowLite* l2 = gdcol::slOf(c2.slRef);
        if (l1 && l2) {
            const unsigned char* qa = reinterpret_cast<const unsigned char*>(l1);
            const unsigned char* qb = reinterpret_cast<const unsigned char*>(l2);
            for (size_t i = 0; i < sizeof(gdcol::ShadowLite); ++i) if (qa[i] != qb[i]) diff += " L+" + std::to_string(i);
        } else if ((l1 != nullptr) != (l2 != nullptr)) diff += " block";
        if (d1 != d2) diff += " dead";
        if (!diff.empty() && l1 && l2) {
            auto lst = [](const char* nm, const int32_t* v, int n) { std::string r = std::string(" ") + nm + "["; for (int i = 0; i < n; ++i) r += (i ? "," : "") + std::to_string(v[i]); return r + "]"; };
            diff += " |" + lst("gate1", l1->gate, l1->nGate) + lst("gate2", l2->gate, l2->nGate) + lst("ever1", l1->ever, l1->nEver) + lst("ever2", l2->ever, l2->nEver) + lst("act1", l1->act, l1->nAct) + lst("act2", l2->act, l2->nAct);
            {
                std::set<int> gd; for (int i = 0; i < l1->nGate; ++i) gd.insert(l1->gate[i]); for (int i = 0; i < l2->nGate; ++i) gd.insert(l2->gate[i]);
                for (int u : gd) {
                    const auto it = g_shBase.idx.find(u);
                    if (it == g_shBase.idx.end()) continue;
                    for (int alt = 0; alt < 2; ++alt) {
                        t_shAlt = alt != 0;
                        const gdcol::GObj& G = shadowThread().world[it->second];
                        char b[300]; std::snprintf(b, sizeof b, " | obj %d %s: cx %.3f cy %.3f rx %.3f ry %.3f rw %.2f rh %.2f rot %.3f inact %d act %d mover %d type %d", u, alt ? "alt" : "main", (double)G.cx, (double)G.cy, (double)G.rx, (double)G.ry, (double)G.rw, (double)G.rh, (double)G.rot, (int)G.inactive, (int)G.activated, (int)g_shBase.mover[it->second], (int)G.type);
                        diff += b;
                    }
                    t_shAlt = false;
                    { char b[160]; std::snprintf(b, sizeof b, " | obj %d base rot %.3f oriented %d bw %.2f bh %.2f", u, (double)g_shBase.objs[it->second].rot, (int)g_shBase.objs[it->second].oriented, (double)g_shBase.objs[it->second].bw, (double)g_shBase.objs[it->second].bh); diff += b; }
                }
            }
            diff += " xAbs " + std::to_string(c1.xAbs) + "/" + std::to_string(c2.xAbs) + " mode " + std::to_string((int)c1.mode) + "/" + std::to_string((int)c2.mode) + " flags " + std::to_string((int)l1->flags) + "/" + std::to_string((int)l2->flags);
        }
        if (!diff.empty()) {
            const long long nb = ++nBad;
            if (nb <= 60) std::fprintf(stderr, "SHSTEP_PURECHECK: t=%lld x=%.4f y=%.4f vy=%.4f mode %d input %d slRef %u (%lld of %lld):%s | y %.5f/%.5f vy %.5f/%.5f\n", K.t, (double)s.xAbs, (double)s.y, (double)s.vy, (int)s.mode, input, s.slRef, nb, nChecked.load(), diff.c_str(), (double)c1.y, (double)c2.y, (double)c1.vy, (double)c2.vy);
        }
        return c1;
    }
    if (!chk) return shadowAdvanceImpl(s, input, K, dead, input2);
    bool d1 = false;
    State c1 = shadowAdvanceImpl(s, input, K, d1, input2);
    dead = d1;
    if (!t_shMemoHit) return c1;
    shadowThread().memo.valid = false;
    bool d2 = false;
    State c2 = shadowAdvanceImpl(s, input, K, d2, input2);
    static std::atomic<long long> nChecked{0}, nBad{0};
    ++nChecked;
    State a = c1, b = c2;
    a.slRef = b.slRef = 0; a.slRef2 = b.slRef2 = 0;
    const unsigned char* pa = reinterpret_cast<const unsigned char*>(&a);
    const unsigned char* pb = reinterpret_cast<const unsigned char*>(&b);
    std::string diff;
    for (size_t i = 0; i < sizeof(State); ++i) if (pa[i] != pb[i]) diff += " S+" + std::to_string(i);
    const gdcol::ShadowLite* l1 = gdcol::slOf(c1.slRef); const gdcol::ShadowLite* l2 = gdcol::slOf(c2.slRef);
    if (l1 && l2) {
        const unsigned char* qa = reinterpret_cast<const unsigned char*>(l1);
        const unsigned char* qb = reinterpret_cast<const unsigned char*>(l2);
        for (size_t i = 0; i < sizeof(gdcol::ShadowLite); ++i) if (qa[i] != qb[i]) diff += " L+" + std::to_string(i);
    }
    if (l1 && l2 && !diff.empty()) diff += " flags " + std::to_string((int)l1->flags) + "/" + std::to_string((int)l2->flags) + " flags2 " + std::to_string((int)l1->flags2) + "/" + std::to_string((int)l2->flags2) + " pruneW " + std::to_string(l1->pruneW) + "/" + std::to_string(l2->pruneW) + " (hit/fresh)";
    if (d1 != d2) diff += " dead";
    if (!diff.empty()) {
        const long long nb = ++nBad;
        if (nb <= 40) std::fprintf(stderr, "SHSTEP_MEMOCHECK: memo hit differs from a fresh step at t=%lld x=%.4f y=%.4f mode %d input %d (%lld of %lld):%s\n", K.t, (double)s.xAbs, (double)s.y, (int)s.mode, input, nb, nChecked.load(), diff.c_str());
    }
    return c2;
}

inline std::string shadowStepSummary() {
    const ShadowStepStats& S = g_shStats;
    char b[320];
    std::snprintf(b, sizeof(b), "eligible %lld stepped %lld teleport %lld mini %lld inexact %lld warp %lld other %lld (dual %lld frame %lld reverse %lld platformer %lld) slope %lld seedcheck %lld",
                  S.eligible.load(), S.stepped.load(), S.declinedTeleport.load(), S.declinedMini.load(), S.declinedInexact.load(), S.declinedWarp.load(), S.declinedOther.load(),
                  S.declinedDual.load(), S.declinedFrame.load(), S.declinedRev.load(), S.declinedPlat.load(), S.declinedSlope.load(), S.declinedSeedCheck.load());
    return b;
}
inline void shadowStepPrint() {
    fcheck::print();
    areaYStatsPrint();
    if (!g_shModelDeaths.empty()) {
        std::vector<std::pair<std::string, ShModelDeath>> v(g_shModelDeaths.begin(), g_shModelDeaths.end());
        std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second.n > b.second.n; });
        for (size_t i = 0; i < v.size() && i < 40; ++i)
            std::printf("shadowstep model-only death: %s x%lld first t=%lld x=%.2f y=%.2f mode %d mini %d\n", v[i].first.c_str(), v[i].second.n, v[i].second.t, v[i].second.x, v[i].second.y, v[i].second.mode, v[i].second.mini);
        if (const char* fp = std::getenv("SHSTEP_MODELDEATHS"); fp && fp[0] && std::strcmp(fp, "1") != 0) {
            if (FILE* fo = std::fopen(fp, "a")) {
                for (const auto& e : v)
                    std::fprintf(fo, "%s\t%s\t%lld\t%lld\t%.4f\t%.4f\t%d\t%d\n", g_shObjPath.c_str(), e.first.c_str(), e.second.n, e.second.t, e.second.x, e.second.y, e.second.mode, e.second.mini);
                std::fclose(fo);
            }
        }
    }
    {
        if (!g_shadowStepModes) return;
        const ShadowStepStats& S = g_shStats;
        std::printf("shadowstep: eligible %lld stepped %lld (%.2f us each) seeded file %lld model %lld; declined teleport %lld mini %lld inexact %lld warp %lld other %lld slope %lld seedcheck %lld; "
                    "deaths %lld (shadow only %lld), model-only deaths overridden %lld; mode / gravity / size taken from the shadow where the model differed %lld / %lld / %lld; "
                    "gravity bridged %lld, teleport triggers bridged %lld; overflow %lld ambiguous %lld\n",
                    S.eligible.load(), S.stepped.load(), S.stepped.load() ? (double)S.ns.load() / 1000.0 / (double)S.stepped.load() : 0.0, S.seededFile.load(), S.seededModel.load(),
                    S.declinedTeleport.load(), S.declinedMini.load(), S.declinedInexact.load(), S.declinedWarp.load(), S.declinedOther.load(), S.declinedSlope.load(), S.declinedSeedCheck.load(), S.deaths.load(), S.shadowOnlyDeaths.load(),
                    S.modelOnlyDeaths.load(), S.modeDiff.load(), S.flipDiff.load(), S.sizeDiff.load(), S.gravBridged.load(), S.tpBridged.load(), S.overflow.load(), S.ambiguous.load());
        if (S.seedPrevGiven.load() + S.seedPrevNone.load() > 0) std::printf("shadowstep: seeds from the model took the previous position %lld, had none %lld; objects the previous position left fresh %lld\n", S.seedPrevGiven.load(), S.seedPrevNone.load(), gdcol::g_seedPrevFresh.load());
        if (gdcol::g_keyObs && g_prevUnsoundCmp.load() + g_prevUnsoundNone.load() > 0) std::printf("shadowstep: KEYOBS dedupe dropped states compared %lld, with no previous position %lld; the previous position would have changed the seed's fresh set (rect test, static objects) for %lld\n", g_prevUnsoundCmp.load(), g_prevUnsoundNone.load(), g_prevUnsoundDiff.load());
        {
            long long nmo = 0, nsite = 0;
            for (int m = 0; m < 9; ++m) nmo += S.notModeOn[m].load();
            for (int l = 0; l < ShadowStepStats::kDeclineSites; ++l) nsite += S.declineSite[l].load();
            const long long ticks = S.eligible.load() + nmo;
            std::string line = "shadowstep: old-tick fallbacks: ticks " + std::to_string(ticks) + ", fallbacks " + std::to_string(nmo + nsite) + " (mode not on " + std::to_string(nmo) + ", declined " + std::to_string(nsite) + ")";
            const std::string stamp = "\t" + std::to_string((long long)std::time(nullptr)) + "\n";
            std::string rows = g_shObjPath + "\tticks\t" + std::to_string(ticks) + stamp + g_shObjPath + "\tstepped\t" + std::to_string(S.stepped.load()) + stamp;
            {
                const long long cs[4] = {S.eligCause[0].load(), S.eligCause[1].load(), S.eligCause[2].load(), S.eligCause[3].load()};
                static const char* const cn[4] = {"dual", "frame", "rev", "plat"};
                for (int k = 0; k < 4; ++k) if (cs[k]) { line += std::string(" elig-") + cn[k] + "=" + std::to_string(cs[k]); rows += g_shObjPath + "\teligcause:" + cn[k] + "\t" + std::to_string(cs[k]) + stamp; }
            }            for (int m = 0; m < 9; ++m) if (S.notModeOn[m].load()) { line += " notmodeon[" + std::to_string(m) + "]=" + std::to_string(S.notModeOn[m].load()); rows += g_shObjPath + "\tnotmodeon:" + std::to_string(m) + "\t" + std::to_string(S.notModeOn[m].load()) + stamp; }
            for (int k = 0; k < 8; ++k) if (g_shUnsup[k].load()) { line += std::string(" unsupported-") + kShUnsupName[k] + "=" + std::to_string(g_shUnsup[k].load()); rows += g_shObjPath + "\tunsup:" + kShUnsupName[k] + "\t" + std::to_string(g_shUnsup[k].load()) + stamp; }
            if (g_shRevTouchFires.load()) { line += " revtouch-fires=" + std::to_string(g_shRevTouchFires.load()); rows += g_shObjPath + "\trevtouch:fires\t" + std::to_string(g_shRevTouchFires.load()) + stamp; }
            if (g_shRevCrossFires.load()) { line += " revcross-fires=" + std::to_string(g_shRevCrossFires.load()); rows += g_shObjPath + "\trevcross:fires\t" + std::to_string(g_shRevCrossFires.load()) + stamp; }
            for (int l = 0; l < ShadowStepStats::kDeclineSites; ++l) if (S.declineSite[l].load()) { line += " L" + std::to_string(l) + "=" + std::to_string(S.declineSite[l].load()); rows += g_shObjPath + "\tsite:" + std::to_string(l) + "\t" + std::to_string(S.declineSite[l].load()) + stamp; }
            if (g_shProbe.probes) {
                const ShProbeCensus& P = g_shProbe;
                line += " | sametick probes " + std::to_string(P.probes) + " (eligible " + std::to_string(P.eligible) + " stepped " + std::to_string(P.stepped) + ")";
                rows += g_shObjPath + "\tprobe:probes\t" + std::to_string(P.probes) + stamp + g_shObjPath + "\tprobe:ticks\t" + std::to_string(P.eligible) + stamp + g_shObjPath + "\tprobe:stepped\t" + std::to_string(P.stepped) + stamp;
                for (int k = 0; k < 4; ++k) if (P.eligCause[k]) rows += g_shObjPath + "\tprobe:eligcause:" + std::string(k == 0 ? "dual" : k == 1 ? "frame" : k == 2 ? "rev" : "plat") + "\t" + std::to_string(P.eligCause[k]) + stamp;
                for (int m = 0; m < 9; ++m) if (P.notModeOn[m]) rows += g_shObjPath + "\tprobe:notmodeon:" + std::to_string(m) + "\t" + std::to_string(P.notModeOn[m]) + stamp;
                for (int l = 0; l < ShadowStepStats::kDeclineSites; ++l) if (P.declineSite[l]) rows += g_shObjPath + "\tprobe:site:" + std::to_string(l) + "\t" + std::to_string(P.declineSite[l]) + stamp;
            }            std::printf("%s\n", line.c_str());
            static const char* const declinesPath = std::getenv("SHSTEP_DECLINES");
            if (declinesPath && declinesPath[0])
                if (std::FILE* df = std::fopen(declinesPath, "ab")) { std::fwrite(rows.data(), 1, rows.size(), df); std::fclose(df); }
        }
        if (S.gravEvSeen.load()) std::printf("shadowstep: trigger-shadow Gravity fires %lld, placed by a box %lld (set gravTouch %lld, a crossing trigger between the box and the fire %lld), no box %lld\n", S.gravEvSeen.load(), S.gravEvUnmodelled.load(), S.gravEvApplied.load(), S.gravEvOrderRisk.load(), S.gravEvNoBox.load());
        if (S.tpEvFired.load() || S.tpEvMiss.load()) std::printf("shadowstep: trigger-shadow Teleport events applied %lld, not in the shadow's world %lld\n", S.tpEvFired.load(), S.tpEvMiss.load());
        if (g_shadowSDiff) {
            const ShadowSDiff& Q = g_shSd;
            std::printf("shadowsdiff: %lld eligible ticks; the old tick changed dual %lld rev %lld frame %lld rotChan %lld mode %lld flip %lld mini %lld, died %lld; the decline decision: from c %lld, from s %lld, differs %lld (c declines and s does not %lld, s declines and c does not %lld)\n",
                        Q.n.load(), Q.dual.load(), Q.rev.load(), Q.frame.load(), Q.rotChan.load(), Q.mode.load(), Q.flip.load(), Q.mini.load(), Q.mdead.load(), Q.eligC.load(), Q.eligS.load(), Q.eligDiff.load(), Q.eligCnotS.load(), Q.eligSnotC.load());
            if (const char* lp = std::getenv("GDSOLVER_SHSDIFF_LOG"))
                if (std::FILE* lf = std::fopen(lp, "a")) { std::fprintf(lf, "n %lld dual %lld rev %lld frame %lld rotchan %lld mode %lld flip %lld mini %lld mdead %lld eligC %lld eligS %lld diff %lld cnots %lld snotc %lld\n", Q.n.load(), Q.dual.load(), Q.rev.load(), Q.frame.load(), Q.rotChan.load(), Q.mode.load(), Q.flip.load(), Q.mini.load(), Q.mdead.load(), Q.eligC.load(), Q.eligS.load(), Q.eligDiff.load(), Q.eligCnotS.load(), Q.eligSnotC.load()); std::fclose(lf); }
        }
        if (g_shadowSDiff) {
            const ShadowSDiff2& R2 = g_shSd2;
            std::printf("shadowsdiff2: gravity-box touch base: old tick kept no words in %lld ticks, c.trig differs from s.trig in %lld; seed check ran %lld ticks, would decline %lld (old tick died %lld, position %lld, mode %lld, flip %lld, vy %lld; skipped by --shadowfromseed %lld); rot holds %lld, applied %lld (not applied: dual %lld frame %lld slots %lld side %lld up %lld left %lld)\n",
                        R2.trigBaseInvalid.load(), R2.trigBaseDiff.load(), R2.seedChecks.load(), R2.seedDecl.load(), R2.seedDead.load(), R2.seedPos.load(), R2.seedMode.load(), R2.seedFlip.load(), R2.seedVy.load(), R2.seedSkipped.load(), R2.rotHolds.load(), R2.rotOk.load(), R2.rotFailDual.load(), R2.rotFailFrame.load(), R2.rotFailSlots.load(), R2.rotFailSide.load(), R2.rotFailUp.load(), R2.rotFailLeft.load());
            if (const char* lp = std::getenv("GDSOLVER_SHSDIFF2_LOG"))
                if (std::FILE* lf = std::fopen(lp, "a")) { std::fprintf(lf, "tbinv %lld tbdiff %lld sc %lld sdecl %lld sdead %lld spos %lld smode %lld sflip %lld svy %lld sskip %lld rh %lld rok %lld rdual %lld rframe %lld rslots %lld rside %lld rup %lld rleft %lld\n", R2.trigBaseInvalid.load(), R2.trigBaseDiff.load(), R2.seedChecks.load(), R2.seedDecl.load(), R2.seedDead.load(), R2.seedPos.load(), R2.seedMode.load(), R2.seedFlip.load(), R2.seedVy.load(), R2.seedSkipped.load(), R2.rotHolds.load(), R2.rotOk.load(), R2.rotFailDual.load(), R2.rotFailFrame.load(), R2.rotFailSlots.load(), R2.rotFailSide.load(), R2.rotFailUp.load(), R2.rotFailLeft.load()); std::fclose(lf); }
        }
        {
            std::printf("shadowseedslope: ramp words taken from the scratch pass in %lld seeds, %lld seeds the ramp did not take\n", g_shCol.seedSlope.load(), g_shCol.seedSlopeMiss.load());
            if (const char* lp = std::getenv("GDSOLVER_SHSEEDSLOPE_LOG"))
                if (std::FILE* lf = std::fopen(lp, "a")) { std::fprintf(lf, "seedslope %lld miss %lld\n", g_shCol.seedSlope.load(), g_shCol.seedSlopeMiss.load()); std::fclose(lf); }
        }
        {
            std::printf("shadowcolown: snapObj taken from the pass in %lld ticks, %lld not in the old tick's window (left)\n", g_shCol.ownSnap.load(), g_shCol.ownMiss.load());
            if (const char* lp = std::getenv("GDSOLVER_SHCOWN_LOG"))
                if (std::FILE* lf = std::fopen(lp, "a")) { std::fprintf(lf, "ownsnap %lld ownmiss %lld\n", g_shCol.ownSnap.load(), g_shCol.ownMiss.load()); std::fclose(lf); }
        }
        if (g_shadowColDerive) {
            const ShadowColStats& Q = g_shCol;
            std::printf("shadowcolderive: %lld ticks compared; snapObj uid differs %lld, snapDist differs %lld (uid equal); on-slope ticks %lld: P.OnSlope vs State::onSlope differs %lld, P.WasOnSlope vs State::onSlope differs %lld; slopeT from the clock on %lld ride ticks: differs %lld (derived - old: -4..+3 %lld %lld %lld %lld %lld %lld %lld %lld, beyond %lld); groundUid (set ones) differs %lld\n",
                        Q.n.load(), Q.snapUidDiff.load(), Q.snapDistDiff.load(), Q.onSlopeTicks.load(), Q.onSlopeVsOn.load(), Q.onSlopeVsWas.load(), Q.slopeTRide.load(), Q.slopeTDiff.load(),
                        Q.slopeTDelta[0].load(), Q.slopeTDelta[1].load(), Q.slopeTDelta[2].load(), Q.slopeTDelta[3].load(), Q.slopeTDelta[4].load(), Q.slopeTDelta[5].load(), Q.slopeTDelta[6].load(), Q.slopeTDelta[7].load(), Q.slopeTDelta[8].load(), Q.groundDiff.load());
            if (const char* lp = std::getenv("GDSOLVER_SHCOL_LOG"))
                if (std::FILE* lf = std::fopen(lp, "a")) {
                    std::fprintf(lf, "n %lld snapuid %lld snapdist %lld slopeticks %lld vsOn %lld vsWas %lld rideticks %lld slopeT %lld d %lld %lld %lld %lld %lld %lld %lld %lld %lld ground %lld\n", Q.n.load(), Q.snapUidDiff.load(), Q.snapDistDiff.load(), Q.onSlopeTicks.load(), Q.onSlopeVsOn.load(), Q.onSlopeVsWas.load(), Q.slopeTRide.load(), Q.slopeTDiff.load(),
                                 Q.slopeTDelta[0].load(), Q.slopeTDelta[1].load(), Q.slopeTDelta[2].load(), Q.slopeTDelta[3].load(), Q.slopeTDelta[4].load(), Q.slopeTDelta[5].load(), Q.slopeTDelta[6].load(), Q.slopeTDelta[7].load(), Q.slopeTDelta[8].load(), Q.groundDiff.load());
                    std::fclose(lf);
                }
        }
        std::printf("shadowstep overflow by list: gate %lld used %lld arr %lld now %lld ever %lld act %lld (blocks packed with a list that ran out of room; caps %d %d %d %d %d %d)\n", gdcol::g_slOverBy[0].load(), gdcol::g_slOverBy[1].load(), gdcol::g_slOverBy[2].load(), gdcol::g_slOverBy[3].load(), gdcol::g_slOverBy[4].load(), gdcol::g_slOverBy[5].load(), gdcol::kSlGate, gdcol::kSlUsed, gdcol::kSlArr, gdcol::kSlNow, gdcol::kSlEverMax, gdcol::g_slActCap);
        std::printf("shadowstep declined: eligible %lld stepped %lld teleport %lld mini %lld inexact %lld warp %lld other %lld (dual %lld frame %lld reverse %lld platformer %lld) slope %lld seedcheck %lld\n",
                    S.eligible.load(), S.stepped.load(), S.declinedTeleport.load(), S.declinedMini.load(), S.declinedInexact.load(), S.declinedWarp.load(), S.declinedOther.load(),
                    S.declinedDual.load(), S.declinedFrame.load(), S.declinedRev.load(), S.declinedPlat.load(), S.declinedSlope.load(), S.declinedSeedCheck.load());

        if (const char* dp = std::getenv("GDSOLVER_SHDECL_LOG"))
            if (std::FILE* df = std::fopen(dp, "a")) {
                std::fprintf(df, "eligible %lld stepped %lld teleport %lld mini %lld inexact %lld warp %lld other %lld dual %lld frame %lld reverse %lld platformer %lld slope %lld seedcheck %lld\n",
                             S.eligible.load(), S.stepped.load(), S.declinedTeleport.load(), S.declinedMini.load(), S.declinedInexact.load(), S.declinedWarp.load(), S.declinedOther.load(),
                             S.declinedDual.load(), S.declinedFrame.load(), S.declinedRev.load(), S.declinedPlat.load(), S.declinedSlope.load(), S.declinedSeedCheck.load());
                std::fclose(df);
            }
        std::printf("shadowfollow: %lld ticks compared with the old tick's follow pass (%lld with a running command, %lld objects placed by one; %lld plan entries, %lld sent far), plan differs %lld, State fields differ %lld\n", g_shFollow.checked.load(), g_shFollow.active.load(), g_shFollow.placedObjs.load(), g_shFollow.entries.load(), g_shFollow.farObjs.load(), g_shFollow.planDiff.load(), g_shFollow.stateDiff.load());

        std::printf("shadowstep: model-only deaths by kind: physics %lld rule %lld prune %lld%s\n", S.modelOnlyByKind[0].load(), S.modelOnlyByKind[1].load(), S.modelOnlyByKind[2].load(),
                    "");
        if (g_ctrlWinRelease) std::printf("ctrlwinrelease: the carried controls flag was let go on %lld state step(s) of this call\n", g_ctrlWinReleasedN.load());
        if (g_pcSpawn) std::printf("pcspawn: %lld fire(s) made by the timeline (the last at step %lld), %lld reached a body in this call\n", (long long)gdtrig::g_pcSpawnShadowFiredN.load(), (long long)gdtrig::g_pcSpawnShadowFiredT.load(), g_pcSpawnFiredN.load());
        if (gdtrig::g_touchOwnOff) std::printf("touchownoff: %lld touch call(s) of a trigger whose own group is off were passed over\n", gdtrig::g_touchOwnOffSkipped.load());
        if (g_shadowSupply) {
            std::printf("shadowsupply: touch boxes run again %lld ticks, differ from the model's %lld; follow objects placed %lld sent away %lld not movers %lld slopes %lld moved %lld; tpBack rerun %lld differ %lld; gravTouch rerun %lld differ %lld gate refused %lld ctrlT rerun %lld differ %lld touch teleports %lld fixup deltas %lld kills %lld; model changed tpBack %lld gravTouch %lld tpTouch %lld pcRel %lld pcTouch %lld ctrlT %lld\n", S.supTouchRan.load(), S.supTouchDiff.load(), S.supFolPlaced.load(), S.supFolFar.load(), S.supFolNonMover.load(), S.supFolSlope.load(), S.supFolMoved.load(), S.supTpBackRan.load(), S.supTpBackDiff.load(), S.supGravRan.load(), S.supGravDiff.load(), S.supGateRefused.load(), S.supCtrlRan.load(), S.supCtrlDiff.load(), S.supTpTouch.load(), S.supFixDelta.load(), S.supFixKill.load(), S.seenTpBack.load(), S.seenGravTouch.load(), S.seenTpTouch.load(), S.seenPcRel.load(), S.seenPcTouch.load(), S.seenCtrlT.load());

            if (const char* lp = std::getenv("GDSOLVER_SHSUPPLY_LOG"))
                if (std::FILE* lf = std::fopen(lp, "a")) {
                    std::fprintf(lf, "ran %lld diff %lld folplaced %lld folfar %lld folnonmover %lld folslope %lld folmoved %lld; tpBack rerun %lld differ %lld; gravTouch rerun %lld differ %lld gate refused %lld ctrlT rerun %lld differ %lld touch teleports %lld fixup deltas %lld kills %lld; model changed tpBack %lld gravTouch %lld tpTouch %lld pcRel %lld pcTouch %lld ctrlT %lld\n", S.supTouchRan.load(), S.supTouchDiff.load(), S.supFolPlaced.load(), S.supFolFar.load(), S.supFolNonMover.load(), S.supFolSlope.load(), S.supFolMoved.load(), S.supTpBackRan.load(), S.supTpBackDiff.load(), S.supGravRan.load(), S.supGravDiff.load(), S.supGateRefused.load(), S.supCtrlRan.load(), S.supCtrlDiff.load(), S.supTpTouch.load(), S.supFixDelta.load(), S.supFixKill.load(), S.seenTpBack.load(), S.seenGravTouch.load(), S.seenTpTouch.load(), S.seenPcRel.load(), S.seenPcTouch.load(), S.seenCtrlT.load());
                    std::fclose(lf);
                }
        }
        if (g_shadowDual) std::printf("shadowstep dual: stepped %lld (ticks with player 2), player 2 seeded from the model %lld\n", S.dualStepped.load(), S.dualSeededModel.load());
        if (g_shPlaceChecks.load()) std::printf("shplace check: %lld placements compared with the sweep, %lld movers it would have switched off left on\n", g_shPlaceChecks.load(), g_shPlaceCheckDiff.load());
        std::printf("shadowstep init: %lld calls (%.1f ms in all), %lld base builds (%.1f ms), %lld thread worlds built (%.1f ms)\n", S.initCalls.load(), (double)S.initNs.load() / 1e6, S.initRebuilds.load(), (double)S.buildNs.load() / 1e6, S.threadBuilds.load(), (double)S.threadBuildNs.load() / 1e6);
        if (const gdcol::SlStore* st = gdcol::g_slStore)
            std::printf("shadowstep store: gc %lld, peak %llu slots (%.1f MiB), held now %.1f MiB, lost %lld, refused %lld\n", st->gcs(),
                        (unsigned long long)st->peakSlots(), (double)st->peakSlots() * sizeof(gdcol::ShadowLite) / 1048576.0, (double)st->heldBytes() / 1048576.0,
                        st->lost(), st->overflow());
        if (const long long nb = gdcol::SlDiffRun::s_blocks().load())
            std::printf("shadowstep saves: %lld blocks kept by --ladderprefix, %.1f words (of %zu) a block differ from their layer's first\n", nb,
                        (double)gdcol::SlDiffRun::s_words().load() / (double)nb, gdcol::SlDiffRun::kW);
        if (gdcol::ssProf().on) {
            const double n = (double)std::max<long long>(1, S.stepped.load());
            const gdcol::SsTl Q = gdcol::ssSum();
            static const char* names[20] = {"h.clock", "h.nbr", "h.ctx", "h.edges", "h.wb+img", "t.ctx", "t.update", "t.img", "t.nbr", "t.ctx2", "t.pass", "t.sets", "t.wb+img",
                                            "t.after", "-", "u.words", "u.rest", "p.words", "p.act+rest", "p.lists"};
            std::printf("SSPROF us/stepped tick:");
            for (int k = 0; k < 20; ++k) if (k != 14) std::printf(" %s %.3f", names[k], Q.ns[k] / n / 1000.0);
            std::printf(" | nbLocal avg %.1f (%lld calls) nbPass avg %.1f (%lld calls)\n", Q.cnt[0] ? (double)Q.cnt[1] / Q.cnt[0] : 0.0, Q.cnt[0], Q.cnt[2] ? (double)Q.cnt[3] / Q.cnt[2] : 0.0, Q.cnt[2]);
            std::printf("SSPROF neighbourhoods: %lld taken from the last call's copies (%lld of them read `activated` again), %lld copied afresh (%lld: reuse not allowed with unannounced movers, %lld: another cell or nothing kept)\n",
                        Q.cnt[10], Q.cnt[14], Q.cnt[11], Q.cnt[12], Q.cnt[13]);
            std::printf("SSPROF press by mode: spider %lld (%.1f us each), ball %lld (%.1f us each), other %lld (%.1f us each)\n", Q.cnt[7], Q.cnt[7] ? (double)Q.ns[22] / Q.cnt[7] / 1000.0 : 0.0,
                        Q.cnt[8], Q.cnt[8] ? (double)Q.ns[23] / Q.cnt[8] / 1000.0 : 0.0, Q.cnt[9], Q.cnt[9] ? (double)Q.ns[20] / Q.cnt[9] / 1000.0 : 0.0);
            std::printf("SSPROF edges: press %lld (%.1f us each, %lld with a touched ring), release %lld (%.1f us each), no edge %.3f us a tick\n", Q.cnt[4], Q.cnt[4] ? (double)(Q.ns[20] + Q.ns[22] + Q.ns[23]) / Q.cnt[4] / 1000.0 : 0.0, Q.cnt[6],
                        Q.cnt[5], Q.cnt[5] ? (double)Q.ns[21] / Q.cnt[5] / 1000.0 : 0.0, Q.ns[3] / n / 1000.0);
        }
        if (g_shProf.on) {
            const double n = (double)std::max<long long>(1, S.stepped.load());
            const ShProfTl Z = shProfSum();
            std::printf("shadowstep prof (us a stepped tick): model %.2f movers %.2f unpack %.2f tail %.2f head %.2f pack %.2f put %.2f supply %.2f dual %.2f after-the-clock %.2f\n", Z.ns[0] / n / 1000.0,
                        Z.ns[1] / n / 1000.0, Z.ns[2] / n / 1000.0, Z.ns[3] / n / 1000.0, Z.ns[4] / n / 1000.0, Z.ns[5] / n / 1000.0,
                        Z.ns[6] / n / 1000.0, Z.ns[7] / n / 1000.0, Z.ns[8] / n / 1000.0, Z.ns[9] / n / 1000.0);
        }
        std::fflush(stdout);
    }
}

inline const bool g_p9InputFamily = [] {
    fcheck::registerFamily("input", {"held", "jumpBuf", "pressSpent", "holdDead"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow) return;
        const gdcol::Mem& P = static_cast<const gdcol::SelfShadow*>(cx.shadow)->img;
        const uint8_t H = P.u8(0x98d), S = P.u8(0x98e);
        d.held = cx.input ? 1 : 0;
        d.jumpBuf = cx.input ? 1 : 0;
        d.holdDead = (cx.input && !H) ? 1 : 0;
        d.pressSpent = (H && !S) ? 1 : 0;

        if (cx.s.mode == 6 && cx.c.mode == 6 && cx.input && !H) d.pressSpent = 1;

        static std::FILE* const df = [] { const char* e = std::getenv("P9DUMP"); return e && e[0] ? std::fopen(e, "w") : nullptr; }();
        if (df) std::fprintf(df, "%lld,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", cx.t, cx.input, (int)cx.c.held, (int)cx.c.jumpBuf, (int)cx.c.holdDead, (int)cx.c.pressSpent, (int)cx.c.ringHold, (int)H, (int)S, (int)P.u8(0x991), (int)P.u8(0x992));
    });
    return true;
}();

inline const bool g_p9RingFamily = [] {
    fcheck::registerFamily("ring_pad_orb", {"touchRing", "a1cLatch", "usedOrb", "usedOrbOld", "usedOrbHist"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow) return;
        const gdcol::SelfShadow* sh = static_cast<const gdcol::SelfShadow*>(cx.shadow);
        {
            static thread_local Obj dummy;
            const std::vector<int>& F = sh->fireOrder;
            dummy.uid = F.empty() ? -1 : F[0];
            d.usedOrb = F.empty() ? nullptr : (cx.c.usedOrb && cx.c.usedOrb->uid == F[0] ? cx.c.usedOrb : shadowObjByUid(F[0]));
            d.usedOrbOld = F.size() > 1 ? F[1] : -1;
            for (int k = 0; k < 3; ++k) d.usedOrbHist[k] = F.size() > (size_t)(2 + k) ? F[(size_t)(2 + k)] : -1;
        }
        for (int i = 0; i < 4; ++i) d.touchRing[i] = i < (int)sh->rt.arr.size() ? sh->rt.arr[(size_t)i] : -1;
        d.a1cLatch = (uint8_t)((sh->img.u8(gdcol::po::Boost) ? 1 : 0) | (cx.c.a1cLatch & 2));
        {
            static std::FILE* const uf = [] { const char* e = std::getenv("P9DUMPU"); return e && e[0] ? std::fopen(e, "w") : nullptr; }();
            if (uf) {
                const State& cs = cx.c;
                const gdcol::ShadowLite* blk = gdcol::slOf(cs.slRef);
                std::fprintf(uf, "%lld,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", cx.t, cs.usedOrb ? cs.usedOrb->uid : -1, (int)cs.usedOrbOld, (int)cs.usedOrbHist[0], (int)cs.usedOrbHist[1], (int)cs.usedOrbHist[2],
                             cs.usedPad[0] ? cs.usedPad[0]->uid : -1, cs.usedPad[1] ? cs.usedPad[1]->uid : -1, cs.usedPad[2] ? cs.usedPad[2]->uid : -1, cs.usedPad[3] ? cs.usedPad[3]->uid : -1, blk ? (int)blk->nAct : -1);
                for (int i = 0; i < 8; ++i) std::fprintf(uf, ",%d", (blk && i < (int)blk->nAct) ? (int)blk->act[i] : -1);
                std::fprintf(uf, ",%d", blk ? (int)blk->nGate : -1);
                for (int i = 0; i < 12; ++i) std::fprintf(uf, ",%d", (blk && i < (int)blk->nGate) ? (int)blk->gate[i] : -1);
                { const gdcol::SelfShadow* shp = static_cast<const gdcol::SelfShadow*>(cx.shadow); for (int i = 0; i < 5; ++i) std::fprintf(uf, ",%d", (shp && i < (int)shp->fireOrder.size()) ? shp->fireOrder[(size_t)i] : -1); }
                std::fprintf(uf, "\n");
            }
        }        static std::FILE* const df = [] { const char* e = std::getenv("P9DUMPR"); return e && e[0] ? std::fopen(e, "w") : nullptr; }();
        if (df) std::fprintf(df, "%lld,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", cx.t, (int)cx.c.a1cLatch, (int)d.a1cLatch, cx.c.touchRing[0], cx.c.touchRing[1], cx.c.touchRing[2], cx.c.touchRing[3], d.touchRing[0], d.touchRing[1], d.touchRing[2], d.touchRing[3], (int)cx.c.mode);
    });
    return true;
}();

inline const bool g_p9PortalFamily = [] {
    fcheck::registerFamily("portal", {"flipT", "modeT", "halfPrev"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || cx.c.dual || cx.s.dual) return;
        portalDeriveClocks(cx.s, cx.c, d.flipT, d.modeT);
        d.halfPrev = (float)((cx.s.mode == 4 && cx.s.mini) ? kWaveContactHalfMini : playerHalf(cx.s.mode, cx.s.mini != 0));
    });
    return true;
}();

inline const bool g_p9PortalStateFamily = [] {
    fcheck::registerFamily("portal_state", {"armT", "fgArm", "portalLatch", "ball728"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || cx.c.dual || cx.s.dual) return;
        const gdcol::SelfShadow& sh = *static_cast<const gdcol::SelfShadow*>(cx.shadow);
        const gdcol::Mem& P = sh.img;
        portalStateDerive(cx.s, *static_cast<const ShadowThread*>(cx.thread), sh, d);
        if (cx.c.mode == 2) d.ball728 = (uint8_t)((cx.c.ball728 & ~3u) | (P.get<uint32_t>(0x728) == 0u ? 1u : 2u));
    });
    return true;
}();

inline const bool g_p9BandFamily = [] {
    fcheck::registerFamily("band_timer", {"bandAnim"}, [](const fcheck::Ctx& cx, State& d) {
        if (!cx.shadow || !cx.layer || cx.c.dual || cx.s.dual) return;
        d.bandAnim = bandTimerDerive(cx.s, *static_cast<const gdcol::ShadowLayer*>(cx.layer));
    });
    return true;
}();
}
