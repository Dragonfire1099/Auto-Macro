#pragma once
#include "dp/ever_payload.hpp"
#include "dp/object.hpp"
#include <atomic>
#include <unordered_set>

namespace dp {

struct DynSample;
struct RotTrig {
    double cx, cy;
    int frame;

    int firedT = -1;

    int revT = -1;

    int setFlip = -1;

    int setRev = -1;

    int uid = -1;

    float vmodY = 1.0f;

    uint8_t ovrVel = 0;

    uint8_t dontSlide = 0;

    double rawRot = 0.0;
    uint8_t flipX = 0;

    int gndDir = 0;

    uint8_t touch = 0;
    double hw = 15.0, hh = 15.0;

    const std::vector<DynSample>* rec = nullptr;
};
inline std::vector<RotTrig> g_rotTrig;

inline bool g_rotRecBox = false;

inline bool g_rotTouch = true;

inline bool rotTouchHit(const RotTrig& r, double wx, double wy, double pad = 0.0) {
    return r.touch && std::fabs(wx - r.cx) <= r.hw + pad && std::fabs(wy - r.cy) <= r.hh + pad;
}

inline long long g_rotWatchLo = -1, g_rotWatchHi = -1;
inline thread_local int g_rotWatchUid = -1;

inline long long g_qfoldLo = -1, g_qfoldHi = -1;

inline bool g_rotQToggle = false;

inline bool g_rotTouchOff = false;

inline std::vector<uint32_t> g_rotQOff, g_rotQOn, g_rotTrigOff, g_rotTrigOn;

struct RotQAutoTog { int autoIdx; uint8_t on; double delay; };
inline std::vector<std::vector<RotQAutoTog>> g_rotQAutoTog;

inline std::unordered_set<int> g_rotQUidSet;

inline std::string g_touchSeedArg;

inline bool g_touchCensus = false;

inline thread_local bool g_preBtnSet = false;
inline thread_local double g_preBtnY = 0.0;

struct RotQEntry {
    int uid = -1;

    int id = 0;
    int chan = 0;
    int ord = 0;
    double px = 0.0, py = 0.0;
    int swarm = 0;
    int swch = 0;

    int chanOnly = 0;
    int rotIdx = -1;
    uint8_t skip = 0;
    std::vector<int> orbBoxes;
};
inline std::vector<RotQEntry> g_rotQ;

inline bool g_rotChanWide = false;
inline std::array<int16_t, 256> g_rotSlot = [] { std::array<int16_t, 256> a; a.fill(-1); for (int i = 0; i < 16; ++i) a[(size_t)i] = (int16_t)i; return a; }();
inline int rotSlotOf(int ch) { return (ch < 0 || ch > 255) ? -1 : g_rotChanWide ? (int)g_rotSlot[(size_t)ch] : (ch <= 15 ? ch : -1); }
inline std::array<int, 16> g_rotQBeg{};
inline std::array<int, 16> g_rotQEnd{};

inline std::array<uint64_t, 16> g_rotQChanMask{};

inline bool g_rotQueue = false;

inline bool g_rotQGdArray = false;

inline std::unordered_map<int, std::vector<int>> g_rotSpawnOnly;
inline bool g_rotQDirPlain = true;
inline std::unordered_set<int> g_rotSpawnType;
inline std::unordered_set<int> g_rotNotInArray;

struct CamTouchEnt { double cx = 0.0, cy = 0.0, hw = 15.0, hh = 15.0; bool seeded = false; };
inline std::vector<CamTouchEnt> g_camTouchEnts;
inline uint64_t g_camTouchNew = 0;
inline double g_camTouchSpan = 0.0;

inline int g_startRotChan = -1;
inline unsigned g_startRotRev = 0;
inline std::vector<int> g_startRotSpent;

inline int g_seedDump = -1;

inline int g_seedEvery = 0;

inline bool g_p2Touch = false;

inline std::string g_anchorState;

inline const char* const kAnchorKeys[] = {"owns", "touch", "portal", "portal2",
                                          "hist", "ever", "ever2"};

inline bool g_ownsHist = false;
inline const char* const kHistNames[] = {"pressSpent", "pressSpent2"};

inline std::array<const char*, 14> histNamesFor7(int version) {
    if (version == 7)
        return {"pressSpent", "pressSpent2", "freeMode", "spiderJumpT", "slopeOn",
                "slopeUnder", "slopeUid", "slopeAge", "slopeLanded", "dashing2", "dashRing2",
                "jumpBuf", "jumpBuf2", "ball728"};
    if (version == 6)
        return {"pressSpent", "pressSpent2", "freeMode", "spiderJumpT", "slopeOn",
                "slopeUnder", "slopeUid", "slopeAge", "slopeLanded", "dashing2", "dashRing2",
                "jumpBuf", "jumpBuf2", nullptr};
    if (version == 5)
        return {"pressSpent", "pressSpent2", "freeMode", "spiderJumpT", "slopeOn",
                "slopeUnder", "slopeUid", "slopeAge", "slopeLanded", "dashing2", "dashRing2",
                nullptr, nullptr, nullptr};
    if (version == 4)
        return {"pressSpent", "pressSpent2", "freeMode", "spiderJumpT", "slopeOn",
                "slopeUnder", "slopeUid", "slopeAge", "slopeLanded", nullptr, nullptr,
                nullptr, nullptr, nullptr};
    if (version == 3)
        return {"pressSpent", "pressSpent2", "freeMode", "spiderJumpT", nullptr,
                nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    if (version == 2)
        return {"pressSpent", "pressSpent2", "freeMode", nullptr, nullptr,
                nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    return {kHistNames[0], kHistNames[1], nullptr, nullptr, nullptr,
            nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
}

inline bool g_anchorRngKnown = false;
inline uint32_t g_anchorRng = 0;
inline std::vector<const char*> histNamesFor(int version) {
    if (version == 13) {
        std::vector<const char*> v = histNamesFor(12);
        v.push_back("rng");
        return v;
    }
    if (version == 12) {
        std::vector<const char*> v = histNamesFor(11);
        v.push_back("ctrlOff");
        v.push_back("ctrlOff2");
        return v;
    }
    if (version == 11) {
        const auto v7 = histNamesFor7(7);
        std::vector<const char*> v(v7.begin(), v7.end());
        v.push_back("spin");
        v.push_back("dashAge");
        v.push_back("gmod2");
        v.push_back("slopeOn2");
        v.push_back("slopeUnder2");
        v.push_back("slopeUid2");
        v.push_back("slopeAge2");
        v.push_back("slopeLanded2");
        return v;
    }
    if (version == 10) {
        const auto v7 = histNamesFor7(7);
        std::vector<const char*> v(v7.begin(), v7.end());
        v.push_back("spin");
        v.push_back("dashAge");
        v.push_back("gmod2");
        return v;
    }
    if (version == 9) {
        const auto v7 = histNamesFor7(7);
        std::vector<const char*> v(v7.begin(), v7.end());
        v.push_back("spin");
        v.push_back("dashAge");
        return v;
    }
    if (version == 8) {
        const auto v7 = histNamesFor7(7);
        std::vector<const char*> v(v7.begin(), v7.end());
        v.push_back("spin");
        return v;
    }
    const auto a = histNamesFor7(version);
    return std::vector<const char*>(a.begin(), a.end());
}

inline bool g_anchorRide = true;

inline bool g_ownsTouch = false;

inline bool g_ownsPortal = false;

inline bool parseAnchorState(const std::string& s,
                             std::vector<std::pair<std::string, std::string>>& out,
                             std::string& unknown) {
    size_t i = 0;
    while (i < s.size()) {
        size_t semi = s.find(';', i);
        if (semi == std::string::npos) semi = s.size();
        const std::string tok = s.substr(i, semi - i);
        i = semi + 1;
        if (tok.empty()) continue;
        const size_t eq = tok.find('=');
        if (eq == std::string::npos) { unknown = tok; return false; }
        const std::string k = tok.substr(0, eq);
        bool known = false;
        for (const char* kk : kAnchorKeys) if (k == kk) { known = true; break; }
        if (!known) { unknown = k; return false; }
        out.emplace_back(k, tok.substr(eq + 1));
    }
    return true;
}

inline std::vector<std::pair<int, int>> parseTouchPayload(const std::string& v) {
    std::vector<std::pair<int, int>> out;
    size_t i = 0;
    while (i < v.size()) {
        size_t comma = v.find(',', i);
        if (comma == std::string::npos) comma = v.size();
        const std::string tok = v.substr(i, comma - i);
        i = comma + 1;
        const size_t colon = tok.find(':');
        if (colon == std::string::npos) continue;
        out.emplace_back(std::atoi(tok.substr(0, colon).c_str()),
                         std::atoi(tok.substr(colon + 1).c_str()));
    }
    return out;
}

inline std::vector<int> parseUidList(const std::string& v) {
    std::vector<int> out;
    size_t i = 0;
    while (i < v.size()) {
        size_t comma = v.find(',', i);
        if (comma == std::string::npos) comma = v.size();
        const std::string tok = v.substr(i, comma - i);
        i = comma + 1;
        if (!tok.empty()) out.push_back(std::atoi(tok.c_str()));
    }
    return out;
}

inline int popCount32(uint32_t v) {
    int n = 0;
    while (v) { v &= v - 1; ++n; }
    return n;
}
inline int popCount64(uint64_t v) {
    int n = 0;
    while (v) { v &= v - 1; ++n; }
    return n;
}
inline int g_rotQChans = 0;

inline int rotQDirection(double rot, bool flipX) {
    const int r = ((int)rot) % 360;
    if (r == 0)                  return flipX ? 3 : 4;
    if (r == 180 || r == -180)   return flipX ? 4 : 3;
    if (r == 90 || r == -270)    return flipX ? 1 : 2;
    if (r == 270 || r == -90)    return flipX ? 2 : 1;
    return 4;
}

inline double rotQAxis(int dir, double px, double py) {
    switch (dir) {
        case 1:  return  py;
        case 2:  return -py;
        case 3:  return -px;
        default: return  px;
    }
}

inline void buildRotQueue() {
    g_rotQBeg.fill(0);
    g_rotQEnd.fill(0);
    g_rotQChans = 0;
    if (g_rotChanWide) {
        g_rotSlot.fill(-1);
        for (int i = 0; i < 16; ++i) g_rotSlot[(size_t)i] = (int16_t)i;
        bool used[16] = {};
        std::vector<int> high;
        auto note = [&](int c) { if (c < 0 || c > 255) return; if (c <= 15) used[c] = true; else if (std::find(high.begin(), high.end(), c) == high.end()) high.push_back(c); };
        for (const RotQEntry& e : g_rotQ) { note(e.chan); if (e.swarm && e.id == 2900) note(e.swch); }
        std::sort(high.begin(), high.end());
        int freeSlot = 0;
        for (int c : high) { while (freeSlot < 16 && used[freeSlot]) ++freeSlot; if (freeSlot >= 16) break; g_rotSlot[(size_t)c] = (int16_t)freeSlot; used[freeSlot] = true; }
    }
    if (g_rotQ.empty()) return;

    std::array<int, 17> dir{};
    dir.fill(0);
    std::vector<const RotQEntry*> byUid;
    byUid.reserve(g_rotQ.size());
    for (const RotQEntry& e : g_rotQ) byUid.push_back(&e);
    std::sort(byUid.begin(), byUid.end(),
              [](const RotQEntry* a, const RotQEntry* b) { return a->uid < b->uid; });
    for (const RotQEntry* e : byUid) {
        if (!e->swarm || rotSlotOf(e->swch) < 0) continue;
        if (e->skip) continue;
        if (g_rotQDirPlain && (g_rotSpawnType.count(e->uid) || g_rotNotInArray.count(e->uid))) continue;
        if (dir[(size_t)rotSlotOf(e->swch)]) continue;
        if (e->rotIdx < 0 || (size_t)e->rotIdx >= g_rotTrig.size()) continue;
        const RotTrig& rt = g_rotTrig[(size_t)e->rotIdx];
        dir[(size_t)rotSlotOf(e->swch)] = rotQDirection(rt.rawRot, rt.flipX != 0);
    }

    std::stable_sort(g_rotQ.begin(), g_rotQ.end(),
                     [](const RotQEntry& a, const RotQEntry& b) {
                         return a.chan < b.chan;
                     });
    size_t i = 0;
    while (i < g_rotQ.size()) {
        size_t j = i;
        const int ch = g_rotQ[i].chan;
        while (j < g_rotQ.size() && g_rotQ[j].chan == ch) ++j;
        const int chSlot = rotSlotOf(ch);
        const int d = (chSlot >= 0 && dir[(size_t)chSlot]) ? dir[(size_t)chSlot] : 4;
        std::sort(g_rotQ.begin() + (long long)i, g_rotQ.begin() + (long long)j,
                  [d](const RotQEntry& a, const RotQEntry& b) {
                      if (a.ord != b.ord) return a.ord < b.ord;
                      const int ka = (int)((float)a.ord
                                           + (float)rotQAxis(d, a.px, a.py));
                      const int kb = (int)((float)b.ord
                                           + (float)rotQAxis(d, b.px, b.py));
                      if (ka != kb) return ka < kb;
                      return a.uid < b.uid;
                  });
        if (chSlot >= 0) {
            g_rotQBeg[(size_t)chSlot] = (int)i;
            g_rotQEnd[(size_t)chSlot] = (int)j;

            uint64_t m = 0;
            for (size_t k = i; k < j && k < 64; ++k) m |= (uint64_t)1 << k;
            g_rotQChanMask[(size_t)chSlot] = m;
            ++g_rotQChans;
        }
        i = j;
    }
}

inline bool loadRotQueue(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::unordered_map<int, int> byUid;
    for (size_t k = 0; k < g_rotTrig.size(); ++k)
        byUid[g_rotTrig[k].uid] = (int)k;
    std::string line;
    std::getline(in, line);
    g_rotQ.clear();
    while (std::getline(in, line)) {
        RotQEntry e{};
        int sord = 0, sordd = 0, spx = 0, target = 0, chanChanged = 0;
        const int n = std::sscanf(
            line.c_str(), "%d,%d,%lf,%lf,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
            &e.uid, &e.id, &e.px, &e.py, &e.chan, &e.ord, &sord, &sordd, &spx,
            &target, &chanChanged, &e.swarm, &e.chanOnly, &e.swch);

        static const std::string kAbsent = ",-,-,-";
        const bool absent = line.size() >= kAbsent.size()
                            && line.compare(line.size() - kAbsent.size(),
                                            kAbsent.size(), kAbsent) == 0;
        if (n == 11 && absent) {
            e.swarm = 0;
            e.chanOnly = 0;
            e.swch = -1;
        } else if (n < 14) {
            continue;
        }
        const auto it = byUid.find(e.uid);
        e.rotIdx = (it == byUid.end()) ? -1 : it->second;
        e.skip = (g_rotQGdArray && g_rotNotInArray.count(e.uid)) ? 1 : 0;
        e.orbBoxes.clear();
        if (const auto so = g_rotSpawnOnly.find(e.uid); so != g_rotSpawnOnly.end()) { e.skip = 1; e.orbBoxes = so->second; }
        g_rotQ.push_back(e);
    }
    buildRotQueue();
    return true;
}

inline std::vector<int> g_spentRot;

inline std::vector<int> g_spentPad;

inline bool g_spentPadSeed = true;

inline std::vector<std::pair<long long, long long>> g_ctrlWin;

inline bool g_ctrlWinRelease = true;
inline std::atomic<long long> g_ctrlWinReleasedN{0};
inline bool ctrlOffAt(long long t) {
    for (const auto& w : g_ctrlWin)
        if (t >= w.first && t <= w.second) return true;
    return false;
}

inline bool g_ctrlWinLag = true;
inline bool ctrlInputOffAt(long long t, bool heldBefore) {
    (void)heldBefore;

    if (g_ctrlWinLag) return ctrlOffAt(t - 1);
    if (!ctrlOffAt(t)) return false;
    return !g_ctrlWinLag || ctrlOffAt(t - 1);
}

inline std::vector<std::pair<long long, long long>> g_ctrlWin2;
inline bool ctrlOff2At(long long t) {
    for (const auto& w : g_ctrlWin2)
        if (t >= w.first && t <= w.second) return true;
    return false;
}

inline bool ctrlWinReleasedAt(long long t, long long seedT) {
    if (g_ctrlWin.empty() || seedT < 0 || ctrlOffAt(t) || ctrlOffAt(t - 1)) return false;
    for (const auto& w : g_ctrlWin)
        if (w.second >= seedT && w.second < t - 1) return true;
    return false;
}
inline bool ctrlBodyInputOffAt(long long t, bool secondHalf) {
    if (!secondHalf) return !g_ctrlWin.empty() && ctrlInputOffAt(t, false);
    if (g_ctrlWinLag) return ctrlOff2At(t - 1);
    if (!ctrlOff2At(t)) return false;
    return !g_ctrlWinLag || ctrlOff2At(t - 1);
}

struct CtrlTrig {
    double cx;
    int8_t v;
    uint8_t gated;
    int chan = 0;
};
inline std::vector<CtrlTrig> g_ctrlTrigs;

inline int ctrlChanCrossed(double xp, double xn, int chan, bool back) {
    int r = -1;
    if (!back) {
        for (const CtrlTrig& t : g_ctrlTrigs) {
            if (t.cx > xn) break;
            if (t.cx <= xp || t.gated || t.chan != chan) continue;
            r = t.v == 1 ? 1 : 0;
        }
    } else {
        for (size_t i = g_ctrlTrigs.size(); i-- > 0;) {
            const CtrlTrig& t = g_ctrlTrigs[i];
            if (t.cx < xn) break;
            if (t.cx >= xp || t.gated || t.chan != chan) continue;
            r = t.v == 1 ? 1 : 0;
        }
    }
    return r;
}
inline long long g_ctrlTrigFrom = -1;

inline bool g_ctrlCrossDual = false;
struct CtrlTrig2 { double cx; int8_t v; uint8_t gated; int chan = 0; };
inline std::vector<CtrlTrig2> g_ctrlTrigs2;

inline int ctrlChanCrossed2(double xp, double xn, int chan, bool back) {
    int r = -1;
    if (!back) {
        for (const CtrlTrig2& t : g_ctrlTrigs2) {
            if (t.cx > xn) break;
            if (t.cx <= xp || t.gated || t.chan != chan) continue;
            r = t.v == 1 ? 1 : 0;
        }
    } else {
        for (size_t i = g_ctrlTrigs2.size(); i-- > 0;) {
            const CtrlTrig2& t = g_ctrlTrigs2[i];
            if (t.cx < xn) break;
            if (t.cx >= xp || t.gated || t.chan != chan) continue;
            r = t.v == 1 ? 1 : 0;
        }
    }
    return r;
}

inline int ctrlTrigStateAt(double x) {
    int st = 0;
    for (const CtrlTrig& t : g_ctrlTrigs) {
        if (t.cx > x) break;
        st = t.gated ? -1 : (t.v == 1 ? 1 : 0);
    }
    return st;
}
inline bool ctrlTrigInputOff(long long t, double x, double xPrev) {
    if (g_ctrlTrigs.empty() || t <= g_ctrlTrigFrom) return false;
    if (g_ctrlWinLag) return ctrlTrigStateAt(xPrev) == 1;
    return ctrlTrigStateAt(x) == 1 && (!g_ctrlWinLag || ctrlTrigStateAt(xPrev) == 1);
}
inline long long g_ctrlOpenT0 = -1;
inline double g_ctrlOpenX0 = 0.0;
inline double g_ctrlOpenEnd = std::nan("");
inline double ctrlOpenEndX() {
    if (!std::isnan(g_ctrlOpenEnd)) return g_ctrlOpenEnd;
    g_ctrlOpenEnd = -1e18;
    int raise = -1;
    for (size_t i = 0; i < g_ctrlTrigs.size(); ++i)
        if (g_ctrlTrigs[i].v == 1 && !g_ctrlTrigs[i].gated && g_ctrlTrigs[i].cx <= g_ctrlOpenX0 + 0.5) raise = (int)i;
    if (raise < 0) return g_ctrlOpenEnd;
    for (size_t i = (size_t)raise + 1; i < g_ctrlTrigs.size(); ++i)
        if (g_ctrlTrigs[i].v == -1 && !g_ctrlTrigs[i].gated && g_ctrlTrigs[i].chan == g_ctrlTrigs[(size_t)raise].chan
            && g_ctrlTrigs[i].cx > g_ctrlTrigs[(size_t)raise].cx) {
            g_ctrlOpenEnd = g_ctrlTrigs[i].cx;
            break;
        }
    return g_ctrlOpenEnd;
}

inline bool ctrlWinXInputOff(long long t, double xPrev) {

    if (g_ctrlOpenT0 < 0 || t - 1 < g_ctrlOpenT0) return false;
    const double e = ctrlOpenEndX();
    return e > -1e17 && xPrev < e;
}

inline bool ctrlWinXOffNow(long long t, double x) {
    if (g_ctrlOpenT0 < 0 || t < g_ctrlOpenT0) return false;
    const double e = ctrlOpenEndX();
    return e > -1e17 && x < e;
}
inline bool ctrlOffNowAt(long long t, bool secondHalf, double x) {
    if (secondHalf) {
        if (ctrlOff2At(t)) return true;
    } else if (!g_ctrlWin.empty() && ctrlOffAt(t)) {
        return true;
    }
    return !secondHalf && !g_ctrlTrigs.empty() && t > g_ctrlTrigFrom && g_rotTrig.empty()
           && ctrlTrigStateAt(x) == 1;
}

inline void toFrame(int f, double X, double Y, double& u, double& v) {
    switch (f & 3) {
        case 0:  u =  X; v =  Y; break;
        case 1:  u = -Y; v =  X; break;
        case 2:  u = -X; v = -Y; break;
        default: u =  Y; v = -X; break;
    }
}
inline void fromFrame(int f, double u, double v, double& X, double& Y) {
    switch (f & 3) {
        case 0:  X =  u; Y =  v; break;
        case 1:  X =  v; Y = -u; break;
        case 2:  X = -u; Y = -v; break;
        default: X = -v; Y =  u; break;
    }
}
struct UnlinkTrig {
    double cx;
    int8_t v;
};
inline std::vector<UnlinkTrig> g_unlinkTrigs;

inline int g_twoPlayer = 0;

inline bool g_ghostOn = false;
inline long long g_ghostBase = 0;
inline std::vector<uint8_t> g_ghostLvl;
inline bool g_swapBodies = false;
inline int g_bodyBit = 1;
inline int g_startAct2 = -1;

inline bool g_twoBodyCall = false;

inline bool g_levelHasDualOn = false;

inline bool g_twoBodyBirthMode = false;

struct PinRow {
    long long t;
    float x, y;
};
inline std::vector<PinRow> g_pinRows;
inline int ghostLevelAt(long long t) {
    const long long i = t - g_ghostBase;
    return (i >= 0 && i < (long long)g_ghostLvl.size()) ? (int)g_ghostLvl[(size_t)i] : 0;
}

inline bool g_p2Taps = false;

inline bool g_p2TapPress = false;
inline std::vector<std::pair<long long, int>> g_mustPress;
inline int mustPressAt(long long t) {
    if (g_mustPress.empty()) return -1;
    size_t lo = 0, hi = g_mustPress.size();
    while (lo < hi) {
        const size_t m = (lo + hi) / 2;
        if (g_mustPress[m].first < t) lo = m + 1;
        else hi = m;
    }
    return (lo < g_mustPress.size() && g_mustPress[lo].first == t) ? g_mustPress[lo].second : -1;
}
inline std::vector<uint8_t> g_p2ReplayLvl;
inline long long g_p2ReplayBase = 0;
inline int secondLevelAt(long long t) {
    if (g_ghostOn) return ghostLevelAt(t);
    const long long i = t - g_p2ReplayBase;
    return (i >= 0 && i < (long long)g_p2ReplayLvl.size()) ? (int)g_p2ReplayLvl[(size_t)i] : 0;
}

inline bool g_tapByPlayer = false;

inline ButtonEdges buttonEdges(int own, int ownPrev, long long t) {
    int a = own != 0, ap = ownPrev != 0, b = 0, bp = 0;
    if (g_twoPlayer) {
        if (g_swapBodies) { b = a; bp = ap; a = ghostLevelAt(t) != 0; ap = ghostLevelAt(t - 1) != 0; }
        else if (g_ghostOn && !g_twoBodyBirthMode) { b = ghostLevelAt(t) != 0; bp = ghostLevelAt(t - 1) != 0; }
        else if (!g_ghostOn && !g_p2ReplayLvl.empty()) { b = secondLevelAt(t) != 0; bp = secondLevelAt(t - 1) != 0; }
        else { b = a; bp = ap; }
    }
    ButtonEdges e;
    e.press = ((a && !ap) ? 1 : 0) | ((b && !bp) ? 2 : 0);
    e.release = ((!a && ap) ? 1 : 0) | ((!b && bp) ? 2 : 0);
    return e;
}

inline bool unlinkTrigAt(int frame, double u, double v) {
    if (g_unlinkTrigs.empty()) return false;
    double X = u, Y = v;
    if (frame & 3) fromFrame(frame, u, v, X, Y);
    int8_t st = -1;
    for (const UnlinkTrig& t : g_unlinkTrigs) {
        if (t.cx > X) break;
        st = t.v;
    }
    return st == 1;
}
inline bool dualUnlinkedAt(int frame, double u, double v) {
    if (g_twoPlayer) return true;
    return unlinkTrigAt(frame, u, v);
}

inline double frameU(int f, double X, double Y) {
    double u, v;
    toFrame(f, X, Y, u, v);
    return u;
}

inline double frameV(int f, double X, double Y) {
    double u, v;
    toFrame(f, X, Y, u, v);
    return v;
}

inline void turnObj(Obj& o, int f) {
    if ((f & 3) == 0) return;
    const double cx = o.cx, cy = o.cy;
    double u, v;
    toFrame(f, cx, cy, u, v);

    const double sxL = cx - o.hw, sxR = cx + o.hw;
    const double syL = o.sy0, syR = o.sy1;
    o.cx = u; o.cy = v;
    if (f & 1) std::swap(o.hw, o.hh);
    o.rot += 90.0 * (f & 3);
    if (o.slope) {
        double uL, vL, uR, vR;
        toFrame(f, sxL, syL, uL, vL);
        toFrame(f, sxR, syR, uR, vR);
        if (uL <= uR) { o.sy0 = vL; o.sy1 = vR; }
        else          { o.sy0 = vR; o.sy1 = vL; }
    }
    if (o.tpY != 0.0) {
        double tu, tv;
        toFrame(f, cx, o.tpY, tu, tv);
        o.tpY = tv;
    }

    if (o.tpEx != 0.0 || o.tpEy != 0.0) {
        double eu, ev;
        toFrame(f, o.tpEx, o.tpEy, eu, ev);
        o.tpEx = eu; o.tpEy = ev;
    }
}

}
