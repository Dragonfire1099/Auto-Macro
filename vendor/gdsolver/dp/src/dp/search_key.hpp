#pragma once
#include "dp/thread_pool.hpp"
#include "dp/worldkey.hpp"
#include <bit>

namespace dp {

constexpr uint64_t kKeyBoost2 = 0x7B7D159C79E2A32Full;

constexpr uint64_t kKeyBoost = 0xA0761D6478BD642Full;

inline std::vector<double> g_topAhead;
inline std::vector<double> g_topAheadDyn;

inline double g_shipYq = 0.5;
inline double g_shipVq = 2.5;

inline double g_cubeYq = 2.0;
inline double g_cubeVq = 10.0;

inline double g_dualFreeQ = 0.125;

inline constexpr double kDefKeyXq = 4.0;
inline double g_keyXq = kDefKeyXq;
inline double g_keyXqFly = kDefKeyXq;

inline uint8_t gdUpOf(const State& s) {
    return (s.frame == 3) ? (uint8_t)!s.flip : s.flip;
}

inline bool nearPressBox(const State& s) {
    if (g_pressWin.empty() || s.frame != 0) return false;
    const double x = (double)s.xAbs;
    for (const PressWin& w : g_pressWin)
        if (x >= w.lo && x <= w.hi && !s.trig.test(w.bit)) return true;
    return false;
}

inline uint64_t pressKey(const State& s) {
    if (g_pressWin.empty() || s.frame != 0) return 0;
    const double x = (double)s.xAbs;
    uint64_t k = 0;
    for (const PressWin& w : g_pressWin) {
        if (x < w.lo || x > w.hi) continue;
        if (s.trig.test(w.bit)) k ^= 0x5851F42D4C957F2Dull * (uint64_t)(w.bit + 1);
        else if (s.action) k ^= 0xE7037ED1A0B428DBull * (uint64_t)(w.bit + 1);
    }
    return k;
}

inline bool bandClamps(const State& s) {
    auto m = [](int k) { return k == 1 || k == 2 || k == 3 || k == 4 || k == 6 || k == 7; };
    return m(s.mode) || (s.dual && m(s.mode2));
}

inline uint64_t coinKeyBits(const State& s) {
    return s.coins ? ((uint64_t)s.coins * 0x2545F4914F6CDD1Dull) : 0;
}

inline uint64_t tapKeyBits(const State& s) {
    uint64_t n = 0, a = 0, down = 0;
    for (int i = 0; i < 8; ++i) {
        if ((double)s.xAbs > gdev::g_tapPastX[i]) continue;
        n |= (uint64_t)s.tapN[i] << (8 * i); a |= (uint64_t)s.tapAge[i] << (8 * i);
        down |= (uint64_t)(s.tapDown & (1u << i));
    }
    const uint32_t w = (s.tapWin != 0 && gdev::tapNearXY((double)s.xAbs, (double)s.y)) ? s.tapWin : 0;
    const uint64_t h = (n | a | w) == 0 ? 0 : gdtrig::wkMix(gdtrig::wkMix(n, a), (uint64_t)w + 1);
    return down ? gdtrig::wkMix(h, 0x54415044ULL + down) : h;
}

inline int32_t revOffBucket(float r) { return (int32_t)std::lround((double)r * 4.0); }

inline bool followKeyWindow(const State& s, int sl, int& own) {
    if (!(s.followOk & (1u << sl))) return false;
    own = followOwner(sl, (double)s.xAbs);
    if (own < 0) return false;
    const FollowY& f = g_followYs[(size_t)own];
    return !f.boxYh.empty() && (gdev::g_levelMayGoBack || (double)s.xAbs <= f.boxPastX);
}

inline int32_t followKeyBin(const State& s, int sl) { return (int32_t)std::lround((double)s.followF[sl] * ((s.mode == 1 || s.mode == 3) ? g_shipYq : g_cubeYq)); }
inline uint64_t followKeyBits(const State& s) {
    uint64_t h = 0;
    for (int sl = 0; sl < kFollowYSlots; ++sl) {
        int own = -1;
        if (!followKeyWindow(s, sl, own)) continue;
        const FollowY& f = g_followYs[(size_t)own];
        h = gdtrig::wkMix(h + (uint64_t)(sl + 1), (uint64_t)(uint32_t)followKeyBin(s, sl) + 1);
    }
    return h;
}
inline uint64_t modelKeyOf(const State& s, long long t) {

    const bool flying = (s.mode == 1 || s.mode == 3);
    const double ys = flying ? g_shipYq : g_cubeYq;
    const double vs = flying ? g_shipVq : g_cubeVq;
    const int32_t yq = (int32_t)std::lround(s.y * ys);
    const int32_t vq = (int32_t)std::lround(s.vy * vs);

    const bool flyX = (s.mode == 1 || s.mode == 3 || s.mode == 4 || s.mode == 7);
    const int32_t xq = (int32_t)std::lround(s.xAbs * (flyX ? g_keyXqFly : g_keyXq));
    uint64_t k = ((uint64_t)(uint32_t)yq << 32) ^ ((uint64_t)(uint32_t)xq << 18)
           ^ ((uint32_t)vq << 6)
           ^ ((uint64_t)s.mini << 5)

           ^ ((uint64_t)s.ringHold << 4)

           ^ ((s.pressSpent != s.ringHold)
                  ? ((uint64_t)s.pressSpent * 0x9E3779B97F4A7C15ull) : 0)

           ^ (s.dual ? ((uint64_t)(uint32_t)(int32_t)std::lround(
                            s.y2 * (s.freeHalf ? ys * g_dualFreeQ : ys)) << 40)
                     : 0)
           ^ (s.dual ? ((uint64_t)(uint32_t)(int32_t)std::lround(
                            s.vy2 * (s.freeHalf ? vs * g_dualFreeQ : vs)) << 24)
                     : 0)
           ^ ((uint64_t)s.dual << 7) ^ ((uint64_t)s.flip2 << 6)
           ^ ((uint64_t)s.mode << 3) ^ ((uint64_t)s.flip << 2)

           ^ ((s.dual && s.mode2 != s.mode)
                  ? ((uint64_t)s.mode2 * 0xFF51AFD7ED558CCDull) : 0)

           ^ ((s.dual && s.mini2 != s.mini)
                  ? ((uint64_t)s.mini2 * 0xC4CEB9FE1A85EC53ull) : 0)

           ^ (bandClamps(s) ? ((uint64_t)(uint32_t)(int32_t)std::lround(s.bandFloor) << 46)
                            : 0)

           ^ ((s.bandBranch & kBandAnchorA) ? 0x5851F42D4C957F2Dull : 0ull)

           ^ (((s.bandBranch & (kBandAnchorA | kBandHeldPortal)) == (kBandAnchorA | kBandHeldPortal)) ? ((uint64_t)std::bit_cast<uint32_t>(s.bandRefY) + 1ull) * 0xD6E8FEB86659FD93ull : 0ull)
           ^ (((s.bandBranch & 3) == 1 && bandClamps(s))
                  ? ((uint64_t)(uint32_t)(int32_t)std::lround(
                        kBandRetracted
                        - (kBandRetracted - ((double)s.bandCeil
                                             - (double)s.bandFloor))
                          * bandProgress(s.bandAnim))
                     * 0x9E3779B97F4A7C15ull)
                  : 0)

           ^ ((uint64_t)s.rHover << 56)

           ^ ((uint64_t)s.dashing << 54)
           ^ ((uint64_t)((s.rHover || s.dashing) ? s.action : 0) << 55)

           ^ ((s.dual && s.dashing2)
                  ? (0x5B2E7A1D93C4F086ull ^ ((uint64_t)s.action << 31)) : 0)

           ^ ((s.dual && s.action2 == 3) ? 0x6E3B95C1A7D204F8ull : 0)

           ^ ((s.dual && (s.mode2 == 1 || s.mode2 == 3) && !(s.mode == 1 || s.mode == 3))
                  ? (0x3C79AC492BA7B653ull ^ ((uint64_t)s.action << 29)
                     ^ ((uint64_t)(s.action2 >= 2 ? (s.action2 == 3 ? 0 : s.action) : s.action2) << 30))
                  : 0)

           ^ (s.revOff != 0.f
                  ? ((uint64_t)(uint32_t)revOffBucket(s.revOff) * 0xA24BAED4963EE407ull)
                  : 0)

           ^ ((s.dual && s.dx2 != 0.f)
                  ? ((uint64_t)(uint32_t)(int32_t)std::lround((double)s.dx2 * 4.0)
                     * 0xD6E8FEB86659FD93ull)
                  : 0)

           ^ ((s.dual && s.rev2) ? 0x8F3A91C27D5E6B41ull : 0)

           ^ pressKey(s)

           ^ ((g_airPress && s.mode == 0 && s.jumpBuf) ? 0x6C62272E07BB0142ull : 0)

           ^ (s.onSlope ? ((uint64_t)s.slopeT << 47) : 0)
           ^ ((s.dual && s.onSlope2) ? ((uint64_t)s.slopeT2 << 12) : 0)

           ^ ((s.onSlope && s.rideLanded) ? 0xD1B54A32D192ED03ull : 0)
           ^ ((s.dual && s.onSlope2 && s.rideLanded2)
                  ? 0xA24BAED4963EE407ull : 0)

           ^ (s.pFlap ? 0x9E3779B97F4A7C15ull : 0)

           ^ (s.pSpiderTap ? 0xC2B2AE3D27D4EB4Full : 0)

           ^ (s.pNoTerm ? 0x94D049BB133111EBull : 0)

           ^ (s.boost ? kKeyBoost : 0)

           ^ ((s.dual && s.boost2) ? kKeyBoost2 : 0)

           ^ ((s.a1cLatch & 1u) ? 0x6A09E667F3BCC909ull : 0)
           ^ ((s.dual && (s.a1cLatch & 2u)) ? 0xBB67AE8584CAA73Bull : 0)

           ^ ((uint64_t)(s.ball728 & 3u) * 0xA54FF53A5F1D36F1ull)
           ^ (s.dual ? (uint64_t)((s.ball728 >> 2) & 3u) * 0x510E527FADE682D1ull : 0)

           ^ ((s.seatT > 0) ? 0x3C6EF372FE94F82Bull : 0)

           ^ (s.pExitVy != 0.f
                  ? (uint64_t)(int64_t)((double)s.pExitVy * 1000.0)
                        * 0xD6E8FEB86659FD93ull
                  : 0)

           ^ (s.onSlope ? ((uint64_t)(uint32_t)s.slopeUid0 * 0x9E3779B1ull)
                        : 0)

           ^ (s.onSlope ? ((uint64_t)(uint32_t)s.slopeUidNow * 0x85EBCA77ull)
                        : 0)

           ^ ((uint64_t)s.fgArm * 0xBF58476D1CE4E5B9ull)

           ^ (s.ogLinger ? 0x3C6EF372FE94F82Bull : 0)

           ^ (s.holdDead ? 0x1F83D9ABFB41BD6Bull : 0)

           ^ ((g_ringSlots && g_ringSlotsKey) ? (((uint64_t)(s.gdHS & 3) | ((uint64_t)(s.gdAux & 6) << 1)) + 1) * 0xD6E8FEB86659FD93ull : 0)
           ^ ((g_ringSlots && g_ringSlotsKey && s.dual) ? (((uint64_t)(s.gdHS2 & 3) | ((uint64_t)((s.gdAux >> 4) & 6) << 1)) + 1) * 0xA24BAED4963EE407ull : 0)

           ^ ((s.armT < kArmTicks) ? 0xFF51AFD7ED558CCDull : 0)

           ^ ((s.armT == 0) ? 0x2545F4914F6CDD1Dull : 0)

           ^ ((s.slideT < kArmTicks) ? ((uint64_t)(s.slideT + 1) * 0xC13FA9A902A6328Full) : 0)

           ^ ((s.spiderJumpT < spiderJumpGraceTicks())
                  ? ((uint64_t)(s.spiderJumpT + 1) * 0x94D049BB133111EBull) : 0)

           ^ (s.items ? ((uint64_t)popCount32(s.items) * 0xD1B54A32D192ED03ull) : 0)

           ^ (s.taps ? ((uint64_t)s.taps * 0x9FB21C651E98DF25ull) : 0)

           ^ (s.tapsX[0] ? ((uint64_t)s.tapsX[0] * 0xA24BAED4963EE407ull) : 0)
           ^ (s.tapsX[1] ? ((uint64_t)s.tapsX[1] * 0x9FB21C651E98DF25ull * 3) : 0)
           ^ (s.tapsX[2] ? ((uint64_t)s.tapsX[2] * 0xD1B54A32D192ED03ull * 5) : 0)

           ^ (s.frameChg ? 0x27D4EB2F165667C5ull : 0)

           ^ (s.ceilT ? (0x165667B19E3779F9ull
                         * (uint64_t)(s.ceilT | ((uint32_t)s.ceilM4 << 8)))
                      : 0)

           ^ ((s.dual || s.mode == 1 || s.mode == 3 || s.mode == 4
               || s.mode == 7)
                  ? ((uint64_t)s.held << 1) : 0)
           ^ s.grounded;

    if (s.portalLatch.word(0))
        k ^= s.portalLatch.word(0) * 0xFF51AFD7ED558CCDull;
    if (s.portalLatch2.word(0))
        k ^= s.portalLatch2.word(0) * 0xC4CEB9FE1A85EC53ull;
    for (int w = 1; w < GravLatch::kWords; ++w) {
        const unsigned r = (unsigned)(7 * w);
        if (const uint64_t v = s.portalLatch.word(w))
            k ^= ((v * 0xFF51AFD7ED558CCDull) << r) | ((v * 0xFF51AFD7ED558CCDull) >> (64 - r));
        if (const uint64_t v = s.portalLatch2.word(w))
            k ^= ((v * 0xC4CEB9FE1A85EC53ull) << r) | ((v * 0xC4CEB9FE1A85EC53ull) >> (64 - r));
    }

    if (!g_rotTouchBoxes.empty()) { const uint64_t rot = s.trig.word(0) >> kTouchBits; if (rot) k ^= (rot + 1) * 0x9E3779B97F4A7C15ull; }
    if (s.trig) {

        const size_t n = std::min<size_t>(g_touchMoveTicks.size(),
                                          (size_t)kTouchBits);
        for (size_t b = 0; b < n; ++b) {
            if (!s.trig.test(b)) continue;
            const long long moving = g_touchMoveTicks[b];
            if (moving <= 0) continue;
            if (t - (long long)s.fireB[b] >= moving) continue;

            if (g_keyCensus) ++g_keyCount[b];
            k ^= ((uint64_t)(s.fireB[b] >> 2) * 0x9E3779B97F4A7C15ull)
                 ^ ((uint64_t)(b + 1) * 0xBF58476D1CE4E5B9ull);
        }
    }

    if (s.ctrlT) k ^= 0x2545F4914F6CDD1Dull;
    if (s.ctrlT2) k ^= 0x7F4A7C15A3C9E1B5ull;
    if (s.action && nearCtrlHoldBox((double)s.xAbs)) k ^= 0x9FB21C651E98DF25ull;

    if (s.gravTouch) k ^= (uint64_t)s.gravTouch * 0xD6E8FEB86659FD93ull;
    if (s.gravTouch2) k ^= (uint64_t)s.gravTouch2 * 0x9E3779B97F4A7C15ull;

    if (s.tpTouch) k ^= (uint64_t)s.tpTouch * 0x94D049BB133111EBull;

    if (s.tpBack) k ^= (uint64_t)s.tpBack * 0xC2B2AE3D27D4EB4Full;

    if (s.pcRel) k ^= 0x6C8E9CF570932BD5ull;
    if (s.pcTouch) k ^= (uint64_t)s.pcTouch * 0xA24BAED4963EE407ull;

    if (s.revFired) k ^= (uint64_t)s.revFired * 0x9E3779B97F4A7C15ull;

    k ^= gdcol::slKeyBitsOf(s.slRef);

    if (s.tog.w[0] | s.tog.w[1] | s.xgate) k ^= gdtrig::wkMix(gdtrig::wkMix(gdtrig::wkMix(0x57544b59ULL, s.tog.w[0]), s.tog.w[1]), s.xgate);
    if (s.evKey) k ^= gdtrig::wkMix(0x45564741ULL, s.evKey);
    if (const uint64_t tb = tapKeyBits(s)) k ^= gdtrig::wkMix(0x54415047ULL, tb);

    k ^= worldKeyOf(s, false, true);
    if (g_followKey) if (const uint64_t fb = followKeyBits(s)) k ^= gdtrig::wkMix(0x464f4c59ULL, fb);
    return k;
}
inline uint64_t keyOf(const State& s, long long t) { return modelKeyOf(s, t) ^ coinKeyBits(s); }

inline uint64_t layerStateFingerprint(const State& s, uint64_t key) {
    auto mix = [](uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; };
    uint32_t yb, vb;
    uint64_t xb = 0;
    std::memcpy(&yb, &s.y, 4);
    std::memcpy(&vb, &s.vy, 4);
    std::memcpy(&xb, &s.xAbs, sizeof s.xAbs < 8 ? sizeof s.xAbs : 8);
    uint64_t h = mix(key, yb);
    h = mix(h, vb); h = mix(h, xb); h = mix(h, s.bandAnim); h = mix(h, s.tight);
    const unsigned char* ps = (const unsigned char*)&s.portSeen;
    for (size_t b = 0; b < sizeof s.portSeen; ++b) h = mix(h, ps[b]);
    return h;
}

inline bool g_groupFire = false;

inline bool g_dupBatchCheck = false;
inline long long g_dupBatchLayers = 0, g_dupBatchLeaders = 0, g_dupBatchFollowers = 0, g_dupBatchParents = 0, g_dupBatchChecked = 0, g_dupBatchMismatch = 0;
inline long long g_dupBatchFireKeyed[6] = {};
inline long long g_dupBatchRead[4] = {};

inline int g_searchMethod = 0;
inline int g_beamWidth = 2000;
inline int g_mcRollouts = 300;
inline int g_mcWindow = 1000;
inline int g_mcToggles = 30;
inline long long g_mcSteps = 30000000;
inline double g_mcSafetyS = 600.0;
inline long long g_mcStall = 200000;
inline long long g_mcCall = -1;
inline long long g_searchSeed = 0;

inline bool g_witnessAuto = false;
inline bool g_rolloutFiresAuto = false;
constexpr double kGroupWinMargin = 80.0;
inline long long g_groupXSplitLayers = 0;
inline int g_groupXSplitMax = 0;
inline uint64_t groupFireSig(const State& s, long long t) {
    if (!g_groupFire || !s.trig) return 0;
    uint64_t k = 0;
    const size_t n = std::min<size_t>(g_touchMoveTicks.size(), (size_t)kTouchBits);
    for (size_t b = 0; b < n; ++b) {
        if (!s.trig.test(b)) continue;
        const long long moving = g_touchMoveTicks[b];
        if (moving <= 0 || t - (long long)s.fireB[b] >= moving) continue;
        uint64_t h = ((uint64_t)(b + 1) << 32) ^ (uint64_t)s.fireB[b];
        h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull;
        h = (h ^ (h >> 27)) * 0x94D049BB133111EBull;
        k ^= h ^ (h >> 31);
    }
    return k;
}

inline bool g_stateCross = true;
inline int g_crossMinLag = 3;
inline int g_crossLagUnit = 1;
inline std::vector<double> g_crossCx;
inline std::vector<uint8_t> g_crossMoves;
inline std::vector<int> g_crossFire;
inline std::atomic<long long> g_crossNoted{0}, g_crossOver{0};

inline bool g_crossCxHeads = false;

inline bool g_crossBehind = true;
inline std::vector<int> g_crossHead;
inline std::vector<double> g_crossRun;
inline void autoRunEnsure() {
    if (g_autoRun.size() == g_autoTrig.size()) return;
    g_autoRun.assign(g_autoTrig.size(), 0.0);
    for (size_t i = 0; i < g_autoTrig.size(); ++i)
        for (const TrigCtl& c : g_autoTrig[i].ctl)
            g_autoRun[i] = std::max(g_autoRun[i], c.durTicks + (double)c.spawnLag + c.lockTicks);
}
inline void stateCrossPrepare() {
    g_crossCx.resize(g_autoTrig.size());
    g_crossMoves.resize(g_autoTrig.size());
    g_crossFire.assign(g_autoTrig.size(), -1);
    for (size_t i = 0; i < g_autoTrig.size(); ++i) {
        g_crossCx[i] = g_autoTrig[i].cx;
        bool mv = false;
        for (const TrigCtl& c : g_autoTrig[i].ctl)
            if (std::fabs(c.dx) > 0.001f || std::fabs(c.dy) > 0.001f || c.lockTicks > 0.0 || c.tmode != 0 || c.orbit) {
                mv = true;
                break;
            }
        g_crossMoves[i] = mv ? 1 : 0;
    }
    autoRunEnsure();
    g_crossHead.assign(g_autoTrig.size(), -1);
    g_crossRun.assign(g_autoTrig.size(), 0.0);
    int head = -1;
    for (size_t i = 0; i < g_autoTrig.size(); ++i) {
        if (!g_crossMoves[i]) continue;
        if (!(g_crossCxHeads && head >= 0 && g_crossCx[(size_t)head] == g_crossCx[i])) head = (int)i;
        g_crossHead[i] = head;
        g_crossRun[(size_t)head] = std::max(g_crossRun[(size_t)head],
                                            g_autoRun[i] + (double)std::max(0, g_autoTrig[i].delay - g_autoTrig[(size_t)head].delay));
    }
}

inline void stateCrossSyncFire() {
    for (size_t i = 0; i < g_autoTrig.size() && i < g_crossFire.size(); ++i) g_crossFire[i] = g_autoTrig[i].fireT;
}

inline int xcOwn(const State& s, int k) {
    const size_t id = (size_t)s.xcId[k] - 1;
    return g_crossFire[id] + (int)s.xcLag[k] * g_crossLagUnit;
}

inline bool xcLive(const State& s, int k, long long t) {
    if (!s.xcId[k]) return false;
    const size_t id = (size_t)s.xcId[k] - 1;
    if (id >= g_crossRun.size() || id >= g_crossFire.size() || g_crossFire[id] < 0) return false;
    return (double)(t - (long long)xcOwn(s, k)) <= g_crossRun[id] + 2.0;
}

inline uint64_t lockXSig(float x, float dx, double from) {
    if ((double)x + 2.0 * (double)dx < from) return 0;
    const float before = x - dx;
    uint32_t a = 0, b = 0; std::memcpy(&a, &x, 4); std::memcpy(&b, &before, 4);
    return gdtrig::wkMix(0x4c4f434bULL, ((uint64_t)a << 32) | b);
}

inline uint64_t crossPendSig(uint32_t before, uint32_t now) { return before == now ? 0 : gdtrig::wkMix(0x5850454eULL, ((uint64_t)before << 32) | now); }

inline double crossPendBefore(const State& s) { return s.prevWX > -1e29f ? (double)s.prevWX : (double)s.xAbs - (double)(s.dx > 0.f ? s.dx : 0.f); }

inline uint64_t btnSig(const State& s) { const uint32_t b = s.trigBtn & (uint32_t)s.trig.word(0); return b ? gdtrig::wkMix(0x42544e47ULL, b) : 0; }

inline long long g_btnObsLayers = 0, g_btnObsStates = 0, g_btnObsWith = 0, g_btnObsExtra = 0, g_btnObsLayersSplit = 0;
inline uint64_t evSig(const State& s) { return (s.evKey ? gdtrig::wkMix(0x45564747ULL, s.evKey) : 0) ^ (tapKeyBits(s) ? gdtrig::wkMix(0x54415347ULL, tapKeyBits(s)) : 0); }

inline uint64_t xcSig(const State& s, long long t) {
    uint64_t k = s.xcOver ? 0x9E3779B97F4A7C15ull : 0;
    for (int j = 0; j < kCrossSlots; ++j) {
        if (!xcLive(s, j, t)) continue;
        uint64_t h = ((uint64_t)s.xcId[j] << 32) ^ (uint64_t)s.xcLag[j];
        h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull;
        h = (h ^ (h >> 27)) * 0x94D049BB133111EBull;
        k ^= h ^ (h >> 31);
    }
    return k;
}

inline void stateCrossNote(State& s, const State& from, long long t) {
    if (g_crossCx.empty() || (int)s.frame != 0 || s.rev || (int)from.frame != 0 || from.rev) return;
    const double x0 = (double)from.xAbs, x1 = (double)s.xAbs;
    if (!(x1 > x0)) return;
    size_t i = (size_t)(std::upper_bound(g_crossCx.begin(), g_crossCx.end(), x0) - g_crossCx.begin());
    for (; i < g_crossCx.size() && g_crossCx[i] <= x1; ++i) {
        const int fire = g_crossFire[i];
        if (fire < 0 || !g_crossMoves[i] || g_crossHead[i] != (int)i) continue;
        const int late = (int)t + g_autoTrig[i].delay - fire;
        if (late < g_crossMinLag) continue;
        const int lag = std::min(255, (late + g_crossLagUnit / 2) / g_crossLagUnit);
        int slot = -1;
        for (int k = 0; k < kCrossSlots && slot < 0; ++k)
            if (s.xcId[k] == (uint16_t)(i + 1)) slot = k;
        for (int k = 0; k < kCrossSlots && slot < 0; ++k)
            if (!xcLive(s, k, t)) slot = k;
        if (slot < 0) {
            const double mine = g_crossRun[i];
            double least = 1e300;
            int lk = -1;
            for (int k = 0; k < kCrossSlots; ++k) {
                const double left = g_crossRun[(size_t)s.xcId[k] - 1] - (double)(t - (long long)xcOwn(s, k));
                if (left < least) { least = left; lk = k; }
            }
            s.xcOver = 1;
            g_crossOver.fetch_add(1, std::memory_order_relaxed);
            if (mine > least) slot = lk; else continue;
        }
        s.xcId[slot] = (uint16_t)(i + 1);
        s.xcLag[slot] = (uint8_t)lag;
        g_crossNoted.fetch_add(1, std::memory_order_relaxed);
    }
}

inline void autoOwnApplyCross(AutoOwnGuard& G, double gx, double gdx, long long t, const State& rep) {
    if (!(gdx > 0.0)) return;
    autoRunEnsure();
    for (size_t i = 0; i < g_autoTrig.size(); ++i) {
        AutoTrig& A = g_autoTrig[i];
        if (A.fireT < 0) continue;
        int own = -1;
        int e = -1;
        const int hd = i < g_crossHead.size() ? g_crossHead[i] : -1;
        if (hd >= 0)
            for (int k = 0; k < kCrossSlots; ++k)
                if (rep.xcId[k] == (uint16_t)(hd + 1)) e = k;
        if (e >= 0) {
            own = A.fireT + (int)rep.xcLag[e] * g_crossLagUnit;
        } else if (rep.xcOver && gx >= A.cx) {
            const long long k = (long long)std::floor((gx - A.cx) / gdx);
            own = std::min((int)(t - 1 - k) + A.delay, A.fireT + A.fireSpreadT);
        } else if (g_crossBehind && gx < A.cx) {
            if (g_autoOwnT0 >= 0 && (long long)A.fireT <= g_autoOwnT0) continue;
            if (crossTurnedBack(A, gx, gdx, t)) continue;
            G.saved.push_back({i, A.fireT});
            A.fireT = -1;
            continue;
        } else {
            continue;
        }
        if (own <= A.fireT) continue;
        if ((double)(t - own) > g_autoRun[i] + 2.0) continue;
        if (g_trigDbgT >= 0 && t == g_trigDbgT)
            std::printf("autoown t=%lld gx=%.1f gdx=%.3f trig=%zu cx=%.1f fireT %d -> %d (%s) run=%.0f\n", t, gx, gdx, i, A.cx,
                        A.fireT, own, e >= 0 ? "own record" : "old reading", g_autoRun[i]);
        G.saved.push_back({i, A.fireT});
        A.fireT = own;
    }
}
}
