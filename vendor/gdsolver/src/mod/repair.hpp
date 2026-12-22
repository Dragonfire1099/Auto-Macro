#pragma once
#include "mod/tickrate.hpp"
#include "mod/tickrate_read.hpp"
#include "mod/human_veto.hpp"
#include <chrono>
#include <ctime>
#include <mutex>
#include <map>
#include <set>
#include <sstream>
#include <thread>
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
#include <xmmintrin.h>
#endif
#include "dp/band_rows.hpp"

#include "mod/session.hpp"

namespace p1 {

struct AnchorRow {
    bool valid = false;
    float x = 0.f, y = 0.f, vy = 0.f;
    int mode = 0;
    int onGround = 0, onGround2 = 0;
    int flip = 0;
    int mini = 0;
    int dual = 0;
    float y2 = 0.f, v2 = 0.f;

    float x2 = 0.f;

    int f2 = 0, g2 = 0, g2b = 0;

    int m2 = -1, mini2 = -1;

    int dashing = 0;
    float dashSlope = 0.f;

    int dashing2 = 0;
    int dashRing2 = -1;

    float rot = 0.f;
    float rot2 = 0.f;
    float speed = 0.f;

    float gmod = 1.f;

    float revOff = 0.f, revCarry = 0.f;

    float xmax = 0.f;
    int gframe = 0;

    float camL = 0.f, camW = 0.f;
    int snapUid = -1;
    float snapDist = 0.f;
    float pmin = 0.f, pmax = 0.f;

    int bandCam = -1;

    int freeMode = 0;

    int boost = 0;

    int ctrlOff = 0;

    int ctrlOff2 = -1;

    int b985 = 0, b986 = 0, b985_2 = -1, b986_2 = -1;
    int btn2 = -1;

    int gmod2Milli = -1;

    int ball728 = 0;

    long long spinMilli = 0;

    int rotCh = -1, rotRev = -1;

    int everN = -1;

    int rng32 = 0;

    int coins = 0;

    int item1 = -1, cnt1 = 0, item2 = -1, cnt2 = 0;

    int onSlope = 0, slopeUnder = 0, slopeUid = -1;
    double slopeStart = 0.0, totalTime = 0.0;

    int onSlope2 = -1, slopeUnder2 = -1, slopeUid2 = -1;
    double slopeStart2 = 0.0, totalTime2 = 0.0;

    double spiderStamp = 0.0;
};

inline float g_maxPlayYLive = 0.f;

inline AnchorRow g_spawnRow;

namespace anchors {

inline std::vector<AnchorRow> g_live;
inline std::vector<AnchorRow> g_dead;
inline std::vector<AnchorRow> g_deepest;
inline std::vector<std::vector<solver::CoinPos>> g_deepestCoinPos;

inline std::vector<int> g_everLive, g_everDead, g_everDeepest;

inline std::vector<EnhancedGameObject*> g_enhSt, g_enhDy;
inline std::vector<float> g_enhStX;
inline std::vector<uint8_t> g_enhStSeen, g_enhDySeen;
inline const void* g_enhLayer = nullptr;
inline unsigned g_enhCount = 0;
inline long long g_enhScans = 0, g_enhNs = 0, g_enhFirstFound = 0, g_enhTick = 0;
inline bool g_enhFirstOfAttempt = true;
constexpr float kEnhWindow = 600.0f;
constexpr long long kEnhFullEvery = 512;
inline void enhForget() { std::fill(g_enhStSeen.begin(), g_enhStSeen.end(), (uint8_t)0); std::fill(g_enhDySeen.begin(), g_enhDySeen.end(), (uint8_t)0); g_enhFirstOfAttempt = true; }
inline void enhRead(EnhancedGameObject* e, uint8_t& seen) {
    const uint8_t f = (uint8_t)((e->m_activatedByPlayer1 ? 1 : 0) | (e->m_activatedByPlayer2 ? 2 : 0));
    const uint8_t fresh = (uint8_t)(f & ~seen);
    if (!fresh) return;
    seen |= f;
    const int uid = e->m_uniqueID;
    if (fresh & 1) g_everLive.push_back(uid);
    if (fresh & 2) g_everLive.push_back(-(uid + 1));
}

inline void scanActivated(GJBaseGameLayer* l) {
    if (!l || !l->m_objects || !l->m_player1) return;
    const auto t0 = std::chrono::steady_clock::now();
    const unsigned n = l->m_objects->count();
    if (g_enhLayer != l || g_enhCount != n || (g_enhSt.empty() && g_enhDy.empty())) {
        g_enhSt.clear(); g_enhDy.clear(); g_enhStX.clear(); g_enhLayer = l; g_enhCount = n;
        std::vector<std::pair<float, EnhancedGameObject*>> st;
        for (unsigned i = 0; i < n; ++i) {
            auto* o = static_cast<GameObject*>(l->m_objects->objectAtIndex(i));
            if (!o) continue;
            if (!(o->m_classType == GameObjectClassType::Effect || o->m_classType == GameObjectClassType::Animated || o->m_classType == GameObjectClassType::Enhanced)) continue;
            const int ty = (int)o->m_objectType;
            if (ty == 0 || ty == 2 || ty == 7 || ty == 0x15 || ty == 0x19 || ty == 0x27) continue;
            auto* e = static_cast<EnhancedGameObject*>(o);
            if (o->m_groupCount > 0 || o->m_hasGroupParent || o->m_hasAreaParent) g_enhDy.push_back(e);
            else st.emplace_back(o->m_startPosition.x, e);
        }
        std::stable_sort(st.begin(), st.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& s : st) { g_enhStX.push_back(s.first); g_enhSt.push_back(s.second); }
        g_enhStSeen.assign(g_enhSt.size(), 0);
        g_enhDySeen.assign(g_enhDy.size(), 0);
        g_enhFirstOfAttempt = true;
    }
    const size_t before = g_everLive.size();
    const bool full = g_enhFirstOfAttempt || g_enhTick % kEnhFullEvery == 0;
    if (full) {
        for (size_t i = 0; i < g_enhSt.size(); ++i) enhRead(g_enhSt[i], g_enhStSeen[i]);
    } else {
        float xs[2] = {l->m_player1->getPositionX(), l->m_player2 ? l->m_player2->getPositionX() : l->m_player1->getPositionX()};
        for (int b = 0; b < 2; ++b) {
            if (b == 1 && std::fabs(xs[1] - xs[0]) < 1.0f) break;
            size_t i = (size_t)(std::lower_bound(g_enhStX.begin(), g_enhStX.end(), xs[b] - kEnhWindow) - g_enhStX.begin());
            for (; i < g_enhSt.size() && g_enhStX[i] <= xs[b] + kEnhWindow; ++i) enhRead(g_enhSt[i], g_enhStSeen[i]);
        }
    }
    for (size_t i = 0; i < g_enhDy.size(); ++i) enhRead(g_enhDy[i], g_enhDySeen[i]);
    if (g_enhFirstOfAttempt && before > 0) {
        const std::unordered_set<int> seeded(g_everLive.begin(), g_everLive.begin() + (std::ptrdiff_t)before);
        size_t w = before;
        for (size_t i = before; i < g_everLive.size(); ++i)
            if (!seeded.count(g_everLive[i])) g_everLive[w++] = g_everLive[i];
        g_everLive.resize(w);
    }
    if (g_enhFirstOfAttempt) { g_enhFirstFound += (long long)(g_everLive.size() - before); g_enhFirstOfAttempt = false; }
    ++g_enhScans;
    g_enhNs += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
}

inline const std::vector<AnchorRow>* g_src = &g_dead;

struct Seeds {
    std::unordered_map<int, int> pads;
    std::vector<std::pair<int, int>> rings;
    std::unordered_map<int, int> touch;
    std::unordered_map<int, int> portal, portal2;
    std::unordered_map<int, int> touchFire;
    std::vector<std::pair<int, int>> rings2;
    std::vector<std::pair<int, int>> fires;
    std::vector<std::pair<int, int>> events;
    std::unordered_map<int, int> effectFire;
};
inline Seeds g_seedsDead;
inline Seeds g_seedsDeepest;

inline const Seeds& seeds() { return g_src == &g_deepest ? g_seedsDeepest : g_seedsDead; }

inline long long g_deadSerial = -1;
inline long long g_deepestSerial = -1;
inline long long serial() { return g_src == &g_deepest ? g_deepestSerial : g_deadSerial; }

struct ProvLink { long long from; long long src; };
inline std::unordered_map<long long, ProvLink> g_provChain;

inline long long provOrigin(long long s, long long t) {
    for (int guard = 0; guard < 256; ++guard) {
        const auto it = g_provChain.find(s);
        if (it == g_provChain.end() || t > it->second.from) return s;
        s = it->second.src;
    }
    return s;
}

inline void onAttemptStart() {
    if (g_enhScans > 0) {
        char b[256];
        std::snprintf(b, sizeof b, "everscan: %lld scans, %.2f us each, %zu objects read (%zu moving), first scan found %lld", g_enhScans, (double)g_enhNs / 1000.0 / (double)g_enhScans, g_enhSt.size() + g_enhDy.size(), g_enhDy.size(), g_enhFirstFound);
        writeResult(b);
    }
    g_enhScans = 0; g_enhNs = 0; g_enhFirstFound = 0;
    g_live.clear(); g_everLive.clear(); enhForget();
}
inline void reset() {
    g_live.clear();
    g_dead.clear();
    g_deepest.clear();
    g_everLive.clear(); g_everDead.clear(); g_everDeepest.clear(); enhForget(); g_enhSt.clear(); g_enhDy.clear(); g_enhStX.clear(); g_enhLayer = nullptr;
    g_deepestCoinPos.clear();
    g_src = &g_dead;
    g_seedsDead = Seeds{};
    g_seedsDeepest = Seeds{};
    g_deadSerial = -1;
    g_deepestSerial = -1;
    g_provChain.clear();
}

inline size_t heldBytes() {
    size_t n = (g_live.capacity() + g_dead.capacity() + g_deepest.capacity()) * sizeof(AnchorRow);
    for (const auto& v : g_deepestCoinPos) n += v.capacity() * sizeof(solver::CoinPos);
    return n + g_deepestCoinPos.capacity() * sizeof(std::vector<solver::CoinPos>);
}

inline void release() {
    reset();
    { decltype(g_live) e; g_live.swap(e); }
    { decltype(g_dead) e; g_dead.swap(e); }
    { decltype(g_deepest) e; g_deepest.swap(e); }
    { decltype(g_deepestCoinPos) e; g_deepestCoinPos.swap(e); }
    { std::vector<int> e; g_everLive.swap(e); } { std::vector<int> e; g_everDead.swap(e); } { std::vector<int> e; g_everDeepest.swap(e); }
    { decltype(g_provChain) e; g_provChain.swap(e); }
}

inline void bank() {
    g_dead.swap(g_live);
    g_live.clear();
    g_everDead.swap(g_everLive);
    g_everLive.clear(); enhForget();
    g_seedsDead = Seeds{padseed::g_first, ringseed::g_fired, touchseed::g_first,
                        portalseed::g_first, portalseed::g_first2, touchfire::g_first, ringseed::g_fired2, ringseed::g_all, ringseed::g_events, effectfire::g_first};
    g_deadSerial = g_attemptSerial;
}

inline void keepAsDeepest() {
    g_deepest = g_dead;
    g_everDeepest = g_everDead;
    g_deepestCoinPos = solver::g_coinPosLog;
    route::g_onTickDeepest = route::g_onTick;
    g_seedsDeepest = g_seedsDead;
    g_deepestSerial = g_deadSerial;
}

inline void ladderOn(bool useDeepest) { g_src = useDeepest ? &g_deepest : &g_dead; }

inline const AnchorRow* row(long long t) {
    const std::vector<AnchorRow>& v = *g_src;
    if (t < 0 || (size_t)t >= v.size()) return nullptr;
    const AnchorRow& r = v[(size_t)t];
    return r.valid ? &r : nullptr;
}

inline long long depth() { return (long long)g_src->size(); }

inline void slopeTrace(GJBaseGameLayer* l, long long t) {
    if (!l || !l->m_player1 || t < g_slopeT0 || t > g_slopeT1) return;
    auto const* pb = reinterpret_cast<uint8_t const*>(l->m_player1);
    auto* ramp = *reinterpret_cast<GameObject* const*>(pb + gdoff::kPlayerCurrentSlope);
    const double st = *reinterpret_cast<double const*>(pb + gdoff::kPlayerSlopeStartTime);
    const double tt = *reinterpret_cast<double const*>(pb + gdoff::kPlayerTotalTime);
    char b[256];

    snprintf(b, sizeof(b),
             "slprec: att=%d t=%lld onslp=%d under=%d uid=%d slpst=%.6f ttime=%.6f age=%.3f "
             "og=%d y=%.4f vy=%.4f",
             g_attempt, t, pb[gdoff::kPlayerOnSlope] ? 1 : 0, pb[gdoff::kPlayerUpsideDownSlope] ? 1 : 0,
             ramp ? ramp->m_uniqueID : -1, st, tt,
             (tt - st) * tickrate::kTicksPerSecond, l->m_player1->m_isOnGround ? 1 : 0,
             (double)l->m_player1->getPositionY(), (double)l->m_player1->m_yVelocity);
    writeResult(b);
}

inline void record(GJBaseGameLayer* l, long long t) {
    if (!l || !l->m_player1 || t < 0) return;
    if (t > 400000) return;
    if ((size_t)t >= g_live.size()) g_live.resize((size_t)t + 1);
    AnchorRow& r = g_live[(size_t)t];
    auto* p = l->m_player1;
    const auto pos = p->getPosition();
    r.valid = true;
    r.x = pos.x;
    r.y = pos.y;
    r.vy = (float)p->m_yVelocity;
    r.mode = modeIdx(p);
    r.onGround = p->m_isOnGround ? 1 : 0;
    r.onGround2 = p->m_isOnGround2 ? 1 : 0;
    r.flip = p->m_isUpsideDown ? 1 : 0;
    r.mini = (p->m_vehicleSize < 0.9f) ? 1 : 0;
    r.dual = l->m_gameState.m_isDualMode ? 1 : 0;
    r.y2 = (r.dual && l->m_player2) ? l->m_player2->getPositionY() : 0.f;
    r.x2 = (r.dual && l->m_player2) ? l->m_player2->getPositionX() : 0.f;
    r.v2 = (r.dual && l->m_player2) ? (float)l->m_player2->m_yVelocity : 0.f;
    r.f2 = (r.dual && l->m_player2 && l->m_player2->m_isUpsideDown) ? 1 : 0;
    r.g2 = (r.dual && l->m_player2 && l->m_player2->m_isOnGround) ? 1 : 0;
    r.g2b = (r.dual && l->m_player2 && l->m_player2->m_isOnGround2) ? 1 : 0;
    r.m2 = (r.dual && l->m_player2) ? modeIdx(l->m_player2) : -1;
    r.mini2 = (r.dual && l->m_player2)
                  ? ((l->m_player2->m_vehicleSize < 0.9f) ? 1 : 0) : -1;
    r.dashing = p->m_isDashing ? 1 : 0;

    r.dashSlope = 0.f;
    if (r.dashing && p->m_dashRing)
        r.dashSlope = (float)p->m_dashY;

    if (r.dual && l->m_player2 && l->m_player2->m_isDashing) {
        r.dashing2 = 1;
        r.dashRing2 = l->m_player2->m_dashRing
                          ? reinterpret_cast<GameObject*>(l->m_player2->m_dashRing)->m_uniqueID
                          : -1;
    }
    r.rot = p->getRotation();
    r.rot2 = (r.dual && l->m_player2) ? l->m_player2->getRotation() : 0.f;
    r.speed = (float)p->m_playerSpeed;
    r.gmod = (float)p->m_gravityMod;
    r.revOff = (float)p->m_maybeReverseSpeed;
    r.revCarry = (float)p->m_maybeReverseAcceleration;
    r.xmax =(t > 0 && g_live[(size_t)t - 1].valid) ? std::max(g_live[(size_t)t - 1].xmax, r.x) : r.x;
    r.gframe = g_gameFrame;
    {
        const float zoom = *reinterpret_cast<const float*>(reinterpret_cast<const char*>(l) + gdoff::kLayerCameraZoom);
        if (l->m_objectLayer && zoom > 0.f) {
            r.camL = -l->m_objectLayer->getPositionX() / zoom;
#ifdef GEODE_IS_WINDOWS
            if (g_cfg.xtrackCamPos) r.camL = *reinterpret_cast<const float*>(reinterpret_cast<const char*>(l) + 0x410);
#endif
            r.camW = cocos2d::CCDirector::sharedDirector()->getWinSize().width / zoom;
        }
    }
    r.snapUid = p->m_objectSnappedTo ? p->m_objectSnappedTo->m_uniqueID : -1;
    r.snapDist = p->m_snapDistance;
    r.pmin = l->getMinPortalY();
    r.pmax = l->getMaxPortalY();
    r.bandCam = (*reinterpret_cast<const float*>(reinterpret_cast<const char*>(l)
                                                 + gdoff::kLayerUnkPoint17Y) != 0.f
                 && !*(reinterpret_cast<uint8_t const*>(l) + gdoff::kLayerUnkBool1)) ? 1 : 0;
    r.freeMode = *(reinterpret_cast<uint8_t const*>(l) + gdoff::kLayerFreeMode) ? 1 : 0;

    r.boost = *(reinterpret_cast<uint8_t const*>(p) + gdoff::kPlayerAccelerating) ? 1 : 0;
    if (g_cfg.histRng) r.rng32 = (int)(int32_t)(uint32_t)(*reinterpret_cast<const long long*>(reinterpret_cast<const unsigned char*>(geode::base::get()) + gdoff::kSeedTriggerRva) & 0xffffffffLL);
    if (g_cfg.everPayload) { g_enhTick = t; scanActivated(l); r.everN = (int)g_everLive.size(); }
    r.ctrlOff = p->m_controlsDisabled ? 1 : 0;
    r.ctrlOff2 = (r.dual && l->m_player2) ? (l->m_player2->m_controlsDisabled ? 1 : 0) : -1;

    r.b985 = *(reinterpret_cast<uint8_t const*>(p) + gdoff::kPlayerJumpBuffered) ? 1 : 0;
    r.b986 = *(reinterpret_cast<uint8_t const*>(p) + gdoff::kPlayerStateRingJump) ? 1 : 0;
    r.ball728 = *(reinterpret_cast<uint8_t const*>(p) + gdoff::kPlayerBallStake) ? 1 : 0;
    r.spinMilli = std::llround((double)*reinterpret_cast<float const*>(reinterpret_cast<uint8_t const*>(p) + gdoff::kPlayerRotationSpeed) * 1000.0);
    {

        auto const* lb = reinterpret_cast<char const*>(l);
        const int ch = *reinterpret_cast<int const*>(lb + gdoff::kLayerCurrentChannel);
        auto const& rv = *reinterpret_cast<std::unordered_map<int, bool> const*>(lb + gdoff::kLayerSpawnChannel1);
        auto const ri = rv.find(ch);
        r.rotCh = (ch >= 0 && ch <= 15) ? ch : -1;
        r.rotRev = ri == rv.end() ? -1 : (int)ri->second;
    }
    r.btn2 = (l->m_levelSettings && l->m_levelSettings->m_twoPlayerMode) ? (g_btnDown2 ? 1 : 0) : -1;
    if (r.dual && l->m_player2) {
        auto const* q = reinterpret_cast<uint8_t const*>(l->m_player2);
        r.b985_2 = q[gdoff::kPlayerJumpBuffered] ? 1 : 0;
        r.b986_2 = q[gdoff::kPlayerStateRingJump] ? 1 : 0;
        r.gmod2Milli = (int)std::llround((double)*reinterpret_cast<float const*>(q + gdoff::kPlayerGravityMod) * 1000.0);

        r.onSlope2 = q[gdoff::kPlayerOnSlope] ? 1 : 0;
        r.slopeUnder2 = q[gdoff::kPlayerUpsideDownSlope] ? 1 : 0;
        auto* ramp2 = *reinterpret_cast<GameObject* const*>(q + gdoff::kPlayerCurrentSlope);
        r.slopeUid2 = ramp2 ? ramp2->m_uniqueID : -1;
        r.slopeStart2 = *reinterpret_cast<double const*>(q + gdoff::kPlayerSlopeStartTime);
        r.totalTime2 = *reinterpret_cast<double const*>(q + gdoff::kPlayerTotalTime);
    } else {
        r.b985_2 = r.b986_2 = -1;
        r.gmod2Milli = -1;
        r.onSlope2 = r.slopeUnder2 = r.slopeUid2 = -1;
        r.slopeStart2 = r.totalTime2 = 0.0;
    }

    {
        auto const* pb = reinterpret_cast<uint8_t const*>(p);
        r.onSlope = pb[gdoff::kPlayerOnSlope] ? 1 : 0;
        r.slopeUnder = pb[gdoff::kPlayerUpsideDownSlope] ? 1 : 0;
        auto* ramp = *reinterpret_cast<GameObject* const*>(pb + gdoff::kPlayerCurrentSlope);
        r.slopeUid = ramp ? ramp->m_uniqueID : -1;
        r.slopeStart = *reinterpret_cast<double const*>(pb + gdoff::kPlayerSlopeStartTime);
        r.totalTime = *reinterpret_cast<double const*>(pb + gdoff::kPlayerTotalTime);
        r.spiderStamp = *reinterpret_cast<double const*>(pb + gdoff::kPlayerLastSpiderFlipTime);
    }

    g_maxPlayYLive = *reinterpret_cast<float const*>(
        reinterpret_cast<char const*>(l) + gdoff::kLayerMaxGameplayY);
    r.coins = 0;
    r.item1 = r.item2 = -1;
    r.cnt1 = r.cnt2 = 0;
    if (g_cfg.coinRoute || g_cfg.worldGates) {
        if (g_cfg.coinRoute)
            for (size_t i = 0; i < solver::g_coinGdTick.size() && i < 8; ++i)
                if (solver::g_coinGdTick[i] >= 0 && solver::g_coinGdTick[i] <= t)
                    r.coins |= 1 << i;

        int n = 0;
        for (const auto& kv : solver::g_itemCounts) {
            if (n == 0) { r.item1 = kv.first; r.cnt1 = kv.second; }
            else if (n == 1) { r.item2 = kv.first; r.cnt2 = kv.second; }
            else break;
            ++n;
        }
    }
    if (t == 1 && !g_spawnRow.valid) g_spawnRow = r;
}

}

}
#include "mod/cp_flight.hpp"
#include "mod/seek_cp.hpp"
namespace p1 {

struct RotObj { int uid; double cx, cy; };
inline std::vector<RotObj> g_rotObjs;

struct TouchTog { int uid; double cx, cy, hw, hh; bool viaTouched = false; };
inline std::vector<TouchTog> g_touchToggles;

inline std::vector<TouchTog> g_touchBoxes;

inline std::vector<TouchTog> g_touchPickups;

inline std::unordered_set<int> g_touchRingUids;

inline void loadRotObjs(const std::string& csv) {
    g_rotObjs.clear();
    g_touchToggles.clear();
    g_touchBoxes.clear();
    g_touchPickups.clear();
    g_touchRingUids.clear();
    std::istringstream in(csv);
    std::string line;
    std::getline(in, line);

    while (std::getline(in, line)) {
        const bool rot = line.rfind("2900,", 0) == 0;
        const bool tog = line.rfind("1049,", 0) == 0;
        {

            double f[44] = {};
            int col = 0;
            size_t p = 0;
            while (p <= line.size() && col < 44) {
                size_t q = line.find(',', p);
                if (q == std::string::npos) q = line.size();
                f[col] = std::atof(line.substr(p, q - p).c_str());
                p = q + 1;
                ++col;
            }
            if (col == 44 && (int)f[43] == 1 && (int)f[7] > 0)
                g_touchBoxes.push_back({(int)f[7], f[2], f[3], f[4] * 0.5, f[5] * 0.5, (int)f[1] == 20 || (int)f[1] == 45});
            if (col == 44 && line.rfind("1594,", 0) == 0 && (int)f[43] == 1 && (int)f[7] > 0)
                g_touchRingUids.insert((int)f[7]);
            if (col == 44 && (int)f[1] == 30 && (int)f[7] > 0)
                g_touchPickups.push_back({(int)f[7], f[2], f[3], f[4] * 0.5, f[5] * 0.5});
        }
        if (!rot && !tog) continue;
        RotObj o{};
        double w = 0.0, h = 0.0;
        int touch = 0;
        int col = 0;
        size_t p = 0;
        while (p <= line.size() && col < 44) {
            size_t q = line.find(',', p);
            if (q == std::string::npos) q = line.size();
            const std::string f = line.substr(p, q - p);
            if (col == 2) o.cx = std::atof(f.c_str());
            else if (col == 3) o.cy = std::atof(f.c_str());
            else if (col == 4) w = std::atof(f.c_str());
            else if (col == 5) h = std::atof(f.c_str());
            else if (col == 7) o.uid = std::atoi(f.c_str());
            else if (col == 43) touch = std::atoi(f.c_str());
            p = q + 1;
            ++col;
        }
        if (o.uid <= 0) continue;
        if (rot) g_rotObjs.push_back(o);
        else if (touch == 1) g_touchToggles.push_back({o.uid, o.cx, o.cy, w * 0.5, h * 0.5, true});
    }
}

inline bool touchNeverFired(const TouchTog& T, const std::unordered_map<int, int>& fired, long long t0) {
    if (!T.viaTouched) return false;
    const auto it = fired.find(T.uid);
    return it == fired.end() || it->second < 0 || (long long)it->second > t0;
}

struct TeeStat { int effect = 0, differ = 0, never = 0, firstUid = -1; long long firstRows = -1, firstEffect = -1;
    void note(int uid, long long rows, long long eff) { ++effect; if (rows != eff) { ++differ; if (rows < 0) ++never; if (firstUid < 0) { firstUid = uid; firstRows = rows; firstEffect = eff; } } }
    void print(const char* site, long long t0, int boxes) const {
        if (!effect && !g_cfg.touchEnteredEffect) return;
        geode::log::info("touchenteredeffect: site={} t0={} boxes={} effect-dated={} differ={} rows-never-overlap={} first uid={} rows={} effect={} (flag {})", site, t0, boxes, effect, differ, never, firstUid, firstRows, firstEffect, g_cfg.touchEnteredEffect ? "on" : "off");
    } };
inline long long teeRowsDate(const TouchTog& T, long long t0) {
    for (long long t = 1; t <= t0; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r) continue;
        const double half = (r->mode == 4) ? (r->mini ? 2.0 : 5.0) : (r->mode == 6) ? (r->mini ? 8.1 : 13.5) : (r->mini ? 9.0 : 15.0);
        if (std::fabs((double)r->x - T.cx) < T.hw + half && std::fabs((double)r->y - T.cy) < T.hh + half) return t;
    }
    return -1;
}

inline std::string touchEnteredArg(long long t0) {
    std::string out;
    TeeStat tee; int teeBoxes = 0;
    for (const TouchTog& T : g_touchBoxes) {

        if (g_touchRingUids.count(T.uid)) {
            for (const auto& f : anchors::seeds().rings)
                if (f.first == T.uid && f.second >= 0 && f.second < t0) {
                    if (!out.empty()) out += ",";
                    out += std::to_string(T.uid) + ":" + std::to_string(f.second + 1);
                    break;
                }
            continue;
        }
        if (touchNeverFired(T, anchors::seeds().touchFire, t0)) continue;
        ++teeBoxes;

        if (g_cfg.touchEnteredEffect) {
            const auto ef = anchors::seeds().effectFire.find(T.uid);
            if (ef != anchors::seeds().effectFire.end() && ef->second >= 0) {
                if ((long long)ef->second + 1 <= t0) {
                    if (!out.empty()) out += ",";
                    out += std::to_string(T.uid) + ":" + std::to_string(ef->second + 1);
                    tee.note(T.uid, teeRowsDate(T, t0), (long long)ef->second + 1);
                }
                continue;
            }
        }
        for (long long t = 1; t <= t0; ++t) {
            const AnchorRow* r = anchors::row(t);
            if (!r) continue;
            const double half = (r->mode == 4) ? (r->mini ? 2.0 : 5.0)
                              : (r->mode == 6) ? (r->mini ? 8.1 : 13.5)
                                               : (r->mini ? 9.0 : 15.0);
            if (std::fabs((double)r->x - T.cx) < T.hw + half
                && std::fabs((double)r->y - T.cy) < T.hh + half) {
                if (!out.empty()) out += ",";
                out += std::to_string(T.uid);

                out += ":" + std::to_string(t);
                break;
            }
        }
    }
    tee.print("touchentered", t0, teeBoxes);
    return out.empty() ? std::string("-") : out;
}

inline std::string touchEnteredRows(const std::vector<AnchorRow>& v,
                                    const std::unordered_map<int, int>* fired = nullptr,
                                    const std::vector<std::pair<int, int>>* rings = nullptr,
                                    const std::unordered_map<int, int>* effect = nullptr) {
    std::string out;
    TeeStat teeRows;
    for (const TouchTog& T : g_touchBoxes) {
        bool found = false;
        if (rings && g_touchRingUids.count(T.uid)) {
            for (const auto& f : *rings)
                if (f.first == T.uid && f.second >= 0) {
                    if (!out.empty()) out += ",";
                    out += std::to_string(T.uid) + ":" + std::to_string(f.second + 1);
                    break;
                }
            continue;
        }
        if (fired && touchNeverFired(T, *fired, (long long)v.size())) continue;
        if (g_cfg.touchEnteredEffect && effect) {
            const auto ef = effect->find(T.uid);
            if (ef != effect->end() && ef->second >= 0) {
                if (!out.empty()) out += ",";
                out += std::to_string(T.uid) + ":" + std::to_string(ef->second + 1);
                long long rowsDate = -1;
                for (size_t tt = 1; tt < v.size() && rowsDate < 0; ++tt) {
                    const AnchorRow& rr = v[tt];
                    if (!rr.valid) continue;
                    const double hf = (rr.mode == 4) ? (rr.mini ? 2.0 : 5.0) : (rr.mode == 6) ? (rr.mini ? 8.1 : 13.5) : (rr.mini ? 9.0 : 15.0);
                    if (std::fabs((double)rr.x - T.cx) < T.hw + hf && std::fabs((double)rr.y - T.cy) < T.hh + hf) rowsDate = (long long)tt;
                }
                teeRows.note(T.uid, rowsDate, (long long)ef->second + 1);
                continue;
            }
        }
        for (size_t t = 1; t < v.size(); ++t) {
            const AnchorRow& r = v[t];
            if (!r.valid) continue;
            const double half = (r.mode == 4) ? (r.mini ? 2.0 : 5.0)
                              : (r.mode == 6) ? (r.mini ? 8.1 : 13.5)
                                               : (r.mini ? 9.0 : 15.0);
            if (std::fabs((double)r.x - T.cx) < T.hw + half
                && std::fabs((double)r.y - T.cy) < T.hh + half) {
                if (!out.empty()) out += ",";
                out += std::to_string(T.uid) + ":" + std::to_string(t);
                found = true;
                break;
            }
        }
        if (!found && fired && g_cfg.recEnteredFire) {
            const auto it = fired->find(T.uid);
            if (it != fired->end() && it->second >= 0) {
                if (!out.empty()) out += ",";
                out += std::to_string(T.uid) + ":" + std::to_string(it->second);
            }
        }
    }
    teeRows.print("touchenteredrows", (long long)v.size(), 0);
    return out.empty() ? std::string("-") : out;
}

inline std::string recTouchArg() {
    std::vector<std::pair<int, int>> out;
    TeeStat teeRec;
    for (const auto& kv : anchors::seeds().touchFire) {
        int date = -1;
        for (const TouchTog& T : g_touchBoxes) {
            if (T.uid != kv.first) continue;
            const long long n = anchors::depth();
            for (long long t = 1; t < n && date < 0; ++t) {
                const AnchorRow* r = anchors::row(t);
                if (!r) continue;
                const double half = (r->mode == 4) ? (r->mini ? 2.0 : 5.0)
                                  : (r->mode == 6) ? (r->mini ? 8.1 : 13.5)
                                                   : (r->mini ? 9.0 : 15.0);
                if (std::fabs((double)r->x - T.cx) < T.hw + half
                    && std::fabs((double)r->y - T.cy) < T.hh + half)
                    date = (int)t;
            }
            break;
        }

        if (g_cfg.touchEnteredEffect) {
            const auto ef = anchors::seeds().effectFire.find(kv.first);
            if (ef != anchors::seeds().effectFire.end() && ef->second >= 0) { teeRec.note(kv.first, date, (long long)ef->second + 1); date = ef->second + 1; }
        }
        if (date < 0 && kv.second >= 0) date = kv.second + 1;
        out.emplace_back(kv.first, date);
    }
    std::sort(out.begin(), out.end());
    std::string s;
    for (const auto& e : out)
        s += (s.empty() ? "" : ",") + std::to_string(e.first) + ":" + std::to_string(e.second);
    teeRec.print("rectouch", -1, (int)out.size());
    return s.empty() ? std::string("-") : s;
}

inline std::string spentPadArg(long long t0) {
    std::vector<int> uids;
    for (const auto& kv : anchors::seeds().pads)
        if (kv.second < t0) uids.push_back(kv.first);
    std::sort(uids.begin(), uids.end());
    std::string out;
    for (const int u : uids) out += (out.empty() ? "" : ",") + std::to_string(u);
    return out;
}

inline std::string spentOrbArg(long long t0) {
    std::string out;
    for (const auto& f : anchors::seeds().rings)
        if (f.second < t0) out += (out.empty() ? "" : ",") + std::to_string(f.first);
    return out;
}

inline std::string spentOrb2Arg(long long t0) {
    std::string out;
    for (const auto& f : anchors::seeds().rings2)
        if (f.second < t0) out += (out.empty() ? "" : ",") + std::to_string(f.first);
    return out;
}

inline std::string evPreArg(long long t0) {
    std::string out;
    for (const auto& f : anchors::seeds().fires)
        if (f.second < t0) out += (out.empty() ? "" : ",") + std::to_string(f.first) + ":" + std::to_string(f.second);
    return out;
}

inline std::string evRaisedArg(long long t0) {
    std::string out;
    for (const auto& f : anchors::seeds().events)
        if (f.second < t0) out += (out.empty() ? "" : ",") + std::to_string(f.first) + ":" + std::to_string(f.second);
    return out;
}

namespace dpsolve { inline void xtrackBtnNote(long long t0, const char* src, const std::string& path); }

inline std::string xtrackArg(long long t0) {
    const char* src = (anchors::g_src == &anchors::g_deepest) ? "deep" : "dead";
    const std::string path = std::string(DATA_DIR) + "/dp_xtrack_" + src + "_"
                             + std::to_string(t0) + ".txt";

    bool cam = true;
    for (long long t = 1; t <= t0; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (r && r->camW <= 0.f) { cam = false; break; }
    }

    const bool coll = std::find(g_cfg.dpArgs.begin(), g_cfg.dpArgs.end(), std::string("--collevent")) != g_cfg.dpArgs.end();
    std::string body = cam ? "tick,x,rotch,camL,camW,y,gframe,btn,mode" : "tick,x,rotch,y,gframe,btn,mode";

    bool two = false;
    for (long long t = 1; t <= t0 && !two; ++t) { const AnchorRow* r = anchors::row(t); two = r && r->btn2 >= 0; }
    if (two) body += ",btn2";
    body += coll ? ",prot,pmini\n" : "\n";
    long long n = 0;
    char b[224];
    for (long long t = 1; t <= t0; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r) continue;
        if (cam) snprintf(b, sizeof(b), "%lld,%.4f,%d,%.4f,%.4f,%.4f,%d,%d,%d\n", t, (double)r->x, r->rotCh, (double)r->camL, (double)r->camW, (double)r->y, r->gframe, r->b985 != 0 ? 1 : 0, r->mode);
        else snprintf(b, sizeof(b), "%lld,%.4f,%d,%.4f,%d,%d,%d\n", t, (double)r->x, r->rotCh, (double)r->y, r->gframe, r->b985 != 0 ? 1 : 0, r->mode);
        body += b;
        if (two) { body.pop_back(); body += "," + std::to_string(r->btn2) + "\n"; }
        if (coll) { body.pop_back(); snprintf(b, sizeof(b), ",%.4f,%d\n", (double)r->rot, r->mini); body += b; }
        ++n;
    }
    if (n == 0) return "";
    dpsolve::xtrackBtnNote(t0, src, path);
    const std::string tmp = path + ".tmp" + std::to_string(
        (unsigned long long)std::hash<std::thread::id>{}(std::this_thread::get_id()));
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f << body;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return std::filesystem::exists(path) ? path : "";
    }
    return path;
}

inline std::string camtrackArg() {
    const std::vector<AnchorRow>& v = anchors::g_deepest.size() > 2 ? anchors::g_deepest : *anchors::g_src;
    const std::string path = std::string(DATA_DIR) + "/dp_camtrack_" + std::to_string((long long)anchors::g_deepestSerial) + "_"
                             + std::to_string(v.size()) + ".txt";
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) return path;
    std::string body = "tick,x,camL,camW\n";
    long long n = 0;
    char b[128];
    for (size_t t = 1; t < v.size(); ++t) {
        const AnchorRow& r = v[t];
        if (!r.valid || r.camW <= 0.f) continue;
        snprintf(b, sizeof(b), "%zu,%.4f,%.4f,%.4f\n", t, (double)r.x, (double)r.camL, (double)r.camW);
        body += b;
        ++n;
    }
    if (n == 0) return "";
    const std::string tmp = path + ".tmp" + std::to_string(
        (unsigned long long)std::hash<std::thread::id>{}(std::this_thread::get_id()));
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f << body;
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return std::filesystem::exists(path) ? path : "";
    }
    return path;
}

inline std::string touchSeedArg(long long t0) {
    std::string out;

    std::vector<const TouchTog*> list;
    for (const TouchTog& T : g_touchToggles) list.push_back(&T);
    if (g_cfg.dpSeedPickups)
        for (const TouchTog& T : g_touchPickups) list.push_back(&T);
    for (const TouchTog* TP : list) {
        const TouchTog& T = *TP;
        if (touchNeverFired(T, anchors::seeds().touchFire, t0)) continue;
        for (long long t = 1; t <= t0; ++t) {
            const AnchorRow* r = anchors::row(t);
            if (!r || r->gframe != 0) continue;
            const AnchorRow* pr = anchors::row(t - 1);
            const double half = (r->mode == 4) ? (r->mini ? 2.0 : 5.0)
                              : (r->mode == 6) ? (r->mini ? 8.1 : 13.5)
                                               : (r->mini ? 9.0 : 15.0);
            const bool inX = std::fabs((double)r->x - T.cx) < T.hw + half;

            const bool inY = std::fabs((double)r->y - T.cy) < T.hh + half
                             || (!g_cfg.dpTouchSeedNow && pr
                                 && std::fabs((double)pr->y - T.cy) < T.hh + half);
            if (inX && inY) {
                if (!out.empty()) out += ",";
                out += std::to_string(T.uid) + ":" + std::to_string(t);
                break;
            }
        }
    }

    if (g_cfg.dpSeedRings) {
        std::unordered_set<int> seen;
        for (const auto& f : anchors::seeds().rings) {
            if (f.second >= t0 || !g_touchRingUids.count(f.first) || !seen.insert(f.first).second) continue;
            if (!out.empty()) out += ",";
            out += std::to_string(f.first) + ":" + std::to_string(f.second);
        }
    }
    return out;
}

inline std::string spentRotArg(long long t0) {
    if (g_rotObjs.empty()) return "";
    struct Pt { int uid; double cx, cy; };
    std::vector<Pt> pts;
    {

        const std::string path = std::string(DATA_DIR) + "/rotgameplay.txt";
        std::ifstream f(path);
        if (!f) {
            log::warn("spentrot: {} missing -- no 2900 can be witnessed, none marked", path);
            return "";
        }
        std::string line;
        std::getline(f, line);
        while (std::getline(f, line)) {
            std::vector<std::string> c;
            std::stringstream ss(line);
            for (std::string v; std::getline(ss, v, ',');) c.push_back(v);
            if (c.size() < 14 || c[1] != "2900" || c[12] != "0") continue;
            pts.push_back({std::atoi(c[0].c_str()), std::atof(c[2].c_str()),
                           std::atof(c[3].c_str())});
        }
    }
    std::set<int> spent;
    int pf = -1;
    for (long long t = 1; t <= t0; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r) continue;
        if (pf >= 0 && r->gframe != pf)
            for (const Pt& p : pts) {
                const double d = (pf & 1) ? std::fabs(p.cy - (double)r->y)
                                          : std::fabs(p.cx - (double)r->x);
                if (d <= 2.0) spent.insert(p.uid);
            }
        pf = r->gframe;
    }
    std::string s;
    for (int uid : spent) {
        if (!s.empty()) s += ",";
        s += std::to_string(uid);
    }
    return s;
}

namespace dpsolve {

constexpr int kBackOff = 6;

constexpr int kRungs[] = {24, 96, 240, 600, 1500, 3600, 7200, 14400, 28800};

constexpr long long kCap = 2000;
constexpr double kYq = 0.25, kVq = 1.0;
constexpr const char* kThreads = "8";

constexpr long long kFineCap = 50000;
constexpr double kFineYq = 2.0, kFineVq = 10.0;
constexpr long long kFineLead = 200;
constexpr int kFineTriesPerLadder = 4;

constexpr long long kCapTiers[] = {16000, 40000};
constexpr double kTierYq = 0.5, kTierVq = 2.5;
inline int g_capTier = 0;
inline bool g_capEnvNow = false;

inline std::string g_ladderAnswers;
inline std::string g_exhaustedAnswers;

inline bool g_searchNoted = false;

inline std::atomic<bool> g_running{false};
inline std::atomic<bool> g_finished{false};

inline std::atomic<int> g_generation{0};
inline int g_resultGeneration = -1;

inline bool jobInFlight() { return g_running.load() && !g_finished.load(); }

inline GJBaseGameLayer* g_pendingLayer = nullptr;
inline int g_rc = -1;
inline std::string g_planPath;
inline std::string g_tailPath;
inline std::chrono::steady_clock::time_point g_t0;
inline std::string g_csv;

inline std::string g_csvSig;
inline std::string bytesSig(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (const char c : s) {
        h ^= (uint8_t)c;
        h *= 1099511628211ULL;
    }
    char out[48];
    snprintf(out, sizeof(out), "%zu/%08x", s.size(), (unsigned)(h & 0xffffffffULL));
    return out;
}
inline int g_horizon = 0;
inline bool g_argsLogged = false;
inline std::string g_argsLast;

inline bool g_ckFlying = false;
inline bool g_ckInstalled = false;
inline unsigned long long g_ckCall = 0;
inline size_t g_ckIndex = 0;
inline long long g_ckT0 = -1;
inline long long g_ckEnd = -1;
inline std::vector<InputCmd> g_ckPlan;

inline std::vector<InputCmd> g_ckBase;
inline size_t g_ckFlights = 0, g_ckPassed = 0, g_ckDeaths = 0;

struct CkDeath {
    bool ready = false;
    unsigned long long call = 0;
    size_t index = 0;
    long long t0 = 0, end = 0, deathT = 0;
    float deathX = 0.f;
    std::vector<InputCmd> plan;
    std::vector<AnchorRow> rows;
};
inline std::mutex g_ckMx;
inline CkDeath g_ckDeath;

inline std::set<long long> g_ckDeaf;

struct CkObs {
    bool have = false;
    size_t index = 0;
    long long t0 = -1, end = -1, deathT = -1;
    std::vector<InputCmd> plan;
    double atSec = 0.0;
    bool compared = false, same = false;
};
inline CkObs g_ckObs;
inline size_t g_ckObsSkipped = 0;

inline bool g_ckInner = false;

inline int g_iter = 0;
inline std::vector<InputCmd> g_plan;
inline std::vector<InputCmd> g_best;

inline std::vector<InputCmd> g_flownPlan;

inline void xtrackBtnNote(long long t0, const char* src, const std::string& path) {
    static std::set<std::string> said;
    const std::vector<InputCmd>& pl = (anchors::g_src == &anchors::g_deepest) ? g_best : (g_flownPlan.empty() ? g_plan : g_flownPlan);
    if (pl.empty() || !said.insert(path).second) return;
    long long rows = 0, bad = 0, first = -1;
    size_t pi = 0;
    int lvl = 0;
    for (long long t = 1; t <= t0; ++t) {
        const AnchorRow* r = anchors::row(t);
        while (pi < pl.size() && pl[pi].step <= t - 1) { if (!pl[pi].p2) lvl = pl[pi].down ? 1 : 0; ++pi; }
        if (!r) continue;
        ++rows;
        if ((r->b985 != 0 ? 1 : 0) != lvl) { ++bad; if (first < 0) first = t; }
    }
    char nb[220];
    snprintf(nb, sizeof(nb), "xtrack: %s t0=%lld btn column against the plan the flight was flown with: %lld rows, %lld differ (first t=%lld)", src, t0, rows, bad, first);
    writeResult(nb);
}
inline long long g_bestDeath = -1;
inline int g_curBackoff = kBackOff;
inline bool g_lastTailSolved = false;

inline bool g_planClaimsGoal = false;
inline int g_followSolved = 0;

inline long long g_followPeak = -1;
inline int g_followForced = 0;
inline long long g_lastDeath = -1;
inline float g_lastDeathX = 0.f;

inline bool g_coinMissPending = false;
inline bool g_lastDeathCoinMiss = false;

inline bool g_coinMissPostPending = false;

inline int g_postMissCoin = -1;

inline int g_routeNeedUid = -1;
inline int g_routeNeedDeath = -1;

inline uint32_t g_routeEngaged = 0;
inline int g_routeRounds[8] = {0, 0, 0, 0, 0, 0, 0, 0};
inline bool routeEngaged(size_t ci) {
    return g_cfg.routePrereqAfter <= 0 || (ci < 32 && ((g_routeEngaged >> ci) & 1));
}

inline long long g_postMissCrossT = -1;
inline long long firstFinalCrossing(const std::vector<AnchorRow>& rows,
                                    const std::vector<solver::CoinPos>& track, long long upto) {
    if (track.empty()) return -1;
    const solver::CoinPos fin = track.back();
    if (!fin.on) return -1;
    size_t k = 0;
    float px = 0.f;
    bool have = false;
    for (size_t i = 0; i < rows.size() && (long long)i < upto; ++i) {
        while (k + 1 < track.size() && track[k + 1].t <= (long long)i) ++k;
        const AnchorRow& r = rows[i];
        if (!r.valid) { have = false; continue; }
        const bool atFinal = track[k].t <= (long long)i && track[k].on && track[k].x == fin.x
                             && track[k].y == fin.y;
        if (have && atFinal && (px - fin.x) * (r.x - fin.x) <= 0.f && px != r.x) return (long long)i;
        px = r.x;
        have = true;
    }
    return -1;
}

inline int g_postCoins = 0;

inline long long g_postCoinT[8] = {-1, -1, -1, -1, -1, -1, -1, -1};

inline long long g_lastDeathPhys = -1;

inline double g_coinMarginNow = 0.0;
constexpr double kCoinMarginStep = 2.0, kCoinMarginMax = 8.0;

inline std::map<long long, int> g_deathRuns;

inline std::string g_wallKeyLast;

inline bool g_wallAgain = false;
inline std::map<std::string, int> g_deathRunsKey;
inline std::string g_wallGroupsLast = "-";

constexpr int kPhantomAfter = 4;
constexpr double kPhantomDx = 4.0;
constexpr double kPhantomDy = 10.0;

constexpr int kPhantomMaxBands = 64;
inline std::map<long long, int> g_phantomHits;

inline std::map<long long, int> g_phantomScale;

constexpr int kPhantomScaleMax = 2;
inline std::vector<std::string> g_phantomBands;
inline const bool g_phantomBandsShown = (humanveto::loopBands = &g_phantomBands, true);

inline std::vector<std::string> g_humanBands;
inline void loadHumanVeto() {
    g_humanBands.clear();
    if (!g_cfg.humanVeto) return;
    for (const std::string& raw : humanveto::readLines()) {
        humanveto::Box bx;
        bool content = false;
        if (humanveto::parseLine(raw, bx, &content)) g_humanBands.push_back(humanveto::trim(raw));
        else if (content) writeResult("dpsolve:   [humanveto] ignoring a line that is not a box: " + humanveto::trim(raw));
    }
}

inline long long humanVetoEntry(long long dt, std::string& which) {
    if (!g_cfg.humanVeto || dt < 3) return -1;
    std::vector<humanveto::Box> fresh;
    std::vector<std::string> freshLines, all;
    for (const std::string& raw : humanveto::readLines()) {
        humanveto::Box bx;
        if (!humanveto::parseLine(raw, bx)) continue;
        const std::string ln = humanveto::trim(raw);

        if (std::find(humanveto::called.begin(), humanveto::called.end(), ln) == humanveto::called.end()) all.push_back(ln);
        fresh.push_back(bx);
        freshLines.push_back(ln);
    }
    if (fresh.empty()) return -1;
    long long firstT = -1, lastT = -1, nRows = 0;
    float minX = 1e30f, maxX = -1e30f;
    for (long long t = 1; t < dt; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r) continue;
        if (firstT < 0) firstT = t;
        lastT = t; ++nRows; minX = std::min(minX, r->x); maxX = std::max(maxX, r->x);
        for (size_t i = 0; i < fresh.size(); ++i) {
            const humanveto::Box& b = fresh[i];

            if (r->x >= b.x0 - 20.0 && r->x <= b.x1 && r->y >= b.y0 && r->y <= b.y1) { which = freshLines[i]; return t; }
        }
    }
    if (!all.empty()) {
        char nb[300];
        snprintf(nb, sizeof(nb), "dpsolve:   [humanveto] %zu box(es) not on the path GD recorded for this round (%lld rows, t=%lld..%lld, x %.0f..%.0f, wall t=%lld)",
                 all.size(), nRows, firstT, lastT, (double)minX, (double)maxX, dt);
        writeResult(nb);
        for (const std::string& l : all) humanveto::called.push_back(l);
    }
    return -1;
}

inline std::vector<std::pair<float, float>> g_voidLow;
inline bool g_voidLowRead = false;

inline long long g_voidDt = -1, g_voidT0 = -1;
inline float g_voidX0 = 0.f;
inline void voidDeeper(const char* how);
inline bool g_phantomLifted = false;

inline int g_killVetoIter = -1;
inline bool g_stop = false;

inline bool g_haveNewPlan = false;
inline long long g_anchorT = -1;

inline bool g_phaseLabelsLive = false;
inline float g_anchorX = 0.f;

inline bool g_showRequest = false;

enum RecordKind { RecNone = 0, RecBootstrap = 1, RecDeep = 2, RecProbe = 3 };
inline int g_recordKind = RecNone;
inline bool g_recordRequest = false;

inline long long g_bootKillerQuiet = 0;
inline bool g_deepActive = false;

inline bool g_bootSpawnOnly = false;

inline bool g_recordAttempt = false;
inline long long g_deepDoneAt = -1;
inline long long g_deepStartTick = 0;
inline std::string g_groupsBootPath;

inline bool startBootstrapRecord();

inline void addFirstStart(std::vector<std::string>& a);
inline bool g_coldRestarted = false;
inline int g_escalations = 0;

inline bool g_waveRelaxed = false;
inline float g_waveRelaxedX = -1.f;
constexpr float kWaveRelaxSpan = 900.f;

inline bool glitchSoftenable() {
    return g_cfg.wavePulse > 1 && !g_waveRelaxed;
}

inline std::string planFnv(const std::vector<InputCmd>& p);
inline std::string fileSig(const std::string& path);

inline std::unordered_map<std::string, std::string> g_sigKnown;
inline bool copyRecording(const std::string& src, const std::string& dst);

inline std::string num(double v) {
    char b[40];
    snprintf(b, sizeof(b), "%.9g", v);
    return b;
}

inline std::string g_fixupPath;

inline std::unordered_set<long long> g_spentAnchors;

inline long long g_learnResetWall = -1;
inline int g_learnResets = 0;

inline unsigned long long g_needTrigDropped = 0;

inline unsigned long long g_needTrigSuspect = 0;
inline int g_stallRuns = 0;
inline bool g_needUnseen = false;
inline int g_horizonFull = 0;
inline int g_horizonNow = 0;

inline bool g_triedWholeLevel = false;

inline bool g_wideStarted = false;
inline bool g_wideNow = false;

inline std::string g_prevFlownFnv;

inline bool g_roundRepeated = false;
inline int g_wallRepeats = 0;
inline long long g_prevFlownDeath = -1;

inline std::set<std::pair<std::string, long long>> g_flownDeaths;

constexpr long long kAutoCreep = 30;
inline float g_bestDeathX = 0.f;

inline bool g_bestIsSky = false;
inline std::vector<InputCmd> g_preSkyPlan;
inline long long g_preSkyDeath = -1;
inline std::string g_preSkyKey;
inline float g_preSkyX = 0.f;
inline std::string g_skyBanKey;
inline long long g_autoWall = -1;
inline int g_autoWallRounds = 0;
inline long long g_autoHead = -1;
inline int g_autoNoRec = 0;
inline int g_autoRecNow = 0;
inline long long g_autoTriedWall = -1;
inline int g_autoTries = 0;
inline long long g_autoLastT0 = -1;

inline int g_autoCapTier = 0;
inline bool g_autoLastDrawn = false;
inline bool g_autoLastFound = true;
inline bool g_autoLastCapBound = false;
inline bool g_autoPinOut = false;
inline int g_autoChain = 0;

inline bool g_autoRecordThenRung = false;

inline std::string g_autoRecordWhy;

inline double workDpState() { return g_cfg.dpSecStatePrice; }
inline double workDpCall() { return g_cfg.dpSecCallPrice; }
constexpr double kWorkRecTick = 1500.0;
constexpr double kWorkReplayTick = 80.0;
constexpr double kWorkSecStep = 300.0;
constexpr double kWorkSecStepCp = 1100.0;
inline double g_autoWallWork = 0.0;
inline double g_autoRoundWork = 0.0;

inline double g_autoRungWork = 0.0;
inline int g_autoRungN = 0;

inline double g_secEpisodeWork = 0.0;
inline long long g_secEpisodeReach = -1;
inline int g_secEpisodeRungs = 0;
inline int g_secEpisodeMisses = 0;
inline int g_secSkipped = 0;
inline double g_secSkippedWork = 0.0;
inline double autoRungEstimate() {
    return g_autoRungN > 0 ? g_autoRungWork / g_autoRungN : 1e6 * (double)g_cfg.dpSecRungPrior;
}

inline long long g_coinWall = -1;
inline int g_coinWallCoin = -1;
inline std::vector<InputCmd> g_coinWallPlan;
inline long long rungWall() {
    return (g_cfg.dpSecCoinRung && g_cfg.coinRoute && g_coinWall >= 0) ? g_coinWall : g_bestDeath;
}

inline std::string g_bestKey;
inline long long g_rankSeq = 0;
inline std::string g_coinWallKey;
inline std::string g_curDeathKey;
inline std::string g_autoKey, g_autoTriedKey, g_nsKey, g_laneKey, g_secEpisodeKey;
inline std::string rungKey() {
    return (g_cfg.dpSecCoinRung && g_cfg.coinRoute && g_coinWall >= 0) ? g_coinWallKey : g_bestKey;
}
inline void setRankBest() { g_bestKey = "rank" + std::to_string(++g_rankSeq); }

inline std::string wallDeathKey() {
    const std::string k = rungKey();
    if (k.rfind("coin", 0) == 0) { const size_t c = k.find(':'); return c == std::string::npos ? std::string() : k.substr(c + 1); }
    return k;
}
inline bool wallSame(const std::string& a, const std::string& b, long long tickA, long long tickB) {
    if (a.empty() || a != b) return false;
    return a.rfind("norec", 0) != 0 || tickA == tickB;
}

inline std::map<std::string, std::pair<long long, long long>> g_wallSiteCounts;
inline std::string g_wallSiteLineLast;

inline void printWallSiteLine() {
    static const char* const kShort[] = {"autoSync", "autoLevel", "speedArm sameWall", "speedArm laneFirst", "speedArm nsWall", "episode start",
                                         "autoNoteRecord", "autoNoRec", "recAway", "secsolved at wall", "coin wall"};
    std::string s = "dpsolve:   [wallkey2] sites";
    for (const char* n : kShort) {
        const auto it = g_wallSiteCounts.find(n);
        s += std::string(" ") + n + "=" + std::to_string(it == g_wallSiteCounts.end() ? 0LL : it->second.first) + "/"
             + std::to_string(it == g_wallSiteCounts.end() ? 0LL : it->second.second);
    }
    if (s == g_wallSiteLineLast) return;
    g_wallSiteLineLast = s;
    writeResult(s);
}
inline void printWallSiteCounts() {
    static const char* const kSites[] = {"autoSync", "autoLevel", "speedArm sameWall", "speedArm laneFirst", "speedArm nsWall", "episode start",
                                         "autoNoteRecord", "autoNoRec", "recAway", "secsolved at wall", "coin wall"};
    g_wallSiteLineLast.clear();
    for (const char* s : kSites) {
        const auto it = g_wallSiteCounts.find(s);
        char b[160];
        snprintf(b, sizeof(b), "dpsolve:   [wallkey2] site %-18s passed %lld times, old tick window and key disagreed %lld times", s,
                 it == g_wallSiteCounts.end() ? 0LL : it->second.first, it == g_wallSiteCounts.end() ? 0LL : it->second.second);
        writeResult(b);
    }
    g_wallSiteCounts.clear();
}
inline void wallDiff(const char* site, bool oldSays, bool keySays, long long t) {
    {
        auto& c = g_wallSiteCounts[site];
        ++c.first;
        if (oldSays != keySays) ++c.second;
    }
    static int shown = 0;
    static std::string last;
    if (oldSays == keySays || shown > 300) return;
    char b[200];
    snprintf(b, sizeof(b), "dpsolve:   [wallkey2] DIFF %s: the old tick window says %d, the key says %d (wall t=%lld)", site, (int)oldSays, (int)keySays, t);
    if (last == b) return;
    last = b; ++shown;
    writeResult(b);
}

inline bool deathAtWall(long long deathTick, const char* site) {
    const long long wall = rungWall();
    const bool oldSays = wall >= 0 && deathTick >= wall - kAutoCreep;
    const bool nowSays = wall >= 0 && (deathTick >= wall || wallSame(g_curDeathKey, wallDeathKey(), deathTick, wall));
    wallDiff(site, oldSays, nowSays, wall);
    return nowSays;
}

inline bool autoSync() {
    const long long wall = rungWall();
    const bool sameOld = !(g_autoWall < 0 || wall < g_autoWall || wall >= g_autoWall + kAutoCreep);
    const bool sameNow = g_autoWall >= 0 && wallSame(rungKey(), g_autoKey, wall, g_autoWall);
    wallDiff("autoSync", sameOld, sameNow, wall);
    if (!sameNow) {
        g_autoWall = wall;
        g_autoKey = rungKey();
        g_autoWallRounds = 0;
        g_autoWallWork = 0.0;
        g_autoHead = -1;
        g_autoNoRec = 0;
        return true;
    }
    return false;
}

inline void autoRungDone(long long headTick, long long steps, bool onSnap, bool found,
                         bool capBound) {
    const double work = kWorkReplayTick * (double)std::max(0LL, headTick)
                        + (onSnap ? kWorkSecStep : kWorkSecStepCp) * (double)steps;
    g_autoRungWork += work;
    ++g_autoRungN;
    g_secEpisodeWork += work;
    ++g_secEpisodeRungs;
    g_autoLastFound = found;
    g_secEpisodeMisses = found ? 0 : g_secEpisodeMisses + 1;
    g_autoLastCapBound = capBound;
    g_autoRoundWork = 0.0;

    g_autoWallWork = 0.0;
    g_autoWallRounds = 0;
}

inline bool secRungPrefixFailed(long long died, float x, const char* how) {
    if (!g_secRung || !secsolve::g_on || g_ckpt) return false;
    if (g_secRungFailAttempt == (long long)g_attempt) return false;
    g_secRungFailAttempt = (long long)g_attempt;
    ++g_secRungPrefixFails;
    char b[256];
    snprintf(b, sizeof(b), "secrung: the prefix %s at t=%lld x=%.1f, before the head t=%d (try %d of "
             "%d)", how, died, (double)x, g_cfg.checkpointAt, g_secRungPrefixFails,
             kSecRungPrefixTries);
    writeResult(b);
    if (g_secRungPrefixFails < kSecRungPrefixTries) return false;
    const int head = g_cfg.checkpointAt;
    g_secRung = false;
    if (g_secState) {
        secsolve::g_forceP1Size = -1;
        secsolve::g_keepP1Size = -1;
        g_secState = 0;
    }
    secsolve::g_on = false;
    secsolve::g_rungCoin = -1;
    g_cfg.practiceAt = g_secSavePractice;
    g_cfg.checkpointAt = g_secSaveCkpt;
    g_cfg.fastloops = g_secSaveFastloops;
    g_cfg.maxAttempts = g_secSaveMaxAttempts;
    secsolve::g_targetDepth = g_secSaveTargetDepth;
    g_plan = g_cfg.inputs;

    autoRungDone(std::max(0LL, died), 0, false, true, false);
    g_ckptTick = -1;
    g_headHeld = 0;
    g_practiceOn = false;
    g_stop = false;
    g_paused = false;
    g_forceCleanStart = true;
    g_hudPhase = "secrung: abandoned - the prefix does not reach the head";
    snprintf(b, sizeof(b), "secrung: abandoned - the prefix did not reach the head t=%d in %d tries; "
             "the loop carries on from the deepest plan", head, kSecRungPrefixTries);
    writeResult(b);
    secRenderRelease();
    return true;
}

constexpr int kStallToUnseen = 2;
constexpr int kStallToShorten = 3;

constexpr int kHorizonShort = 3000;

inline int stepH() {
    if (g_cfg.dpStepHorizon <= 0 || g_cfg.dpStepHorizonLong <= g_cfg.dpStepHorizon) return g_cfg.dpStepHorizon;
    if (g_horizonFull < g_cfg.dpHorizonGrowMin) return g_cfg.dpStepHorizon;
    for (const std::string& s : g_dpCfgSeen)
        if (s.rfind("dpstephorizon=", 0) == 0) return g_cfg.dpStepHorizon;
    return g_cfg.dpStepHorizonLong;
}
inline int horizonDefault() { return g_cfg.dpStepHorizon > 0 ? stepH() : g_horizonFull; }
inline int horizonShort() { return g_cfg.dpStepHorizon > 0 ? stepH() : kHorizonShort; }

inline std::vector<float> g_newGimmickX;
inline bool g_horizonFullAsked = false;
inline double g_startX = 0.0;
constexpr double kContentBack = 300.0;
constexpr double kContentPxPerTick = 1.0;

inline bool isGeometryTrigger(int id) {
    switch (id) {
        case 901: case 1346: case 1347: case 1814:
        case 1049: case 1268: case 1616:
        case 1815: case 1595: case 1611: case 1811:
        case 1817: case 1912: case 2066: case 2068:
        case 2900: case 1935: case 1917: case 1932:
        case 1934:
            return true;
        default:
            return id >= 3006 && id <= 3033;
    }
}
inline bool isNewGimmick(int id, int type) {
    if (type == 7 || id < 286) return false;
    switch (type) {
        case 25:
        case 23: case 24: case 26: case 27: case 33: case 41:

        case 28:
        case 29: case 32: case 34: case 35: case 36:
        case 37: case 38: case 43: case 44: case 46:
        case 39: case 40: case 45:
            return true;
        case 20:
            return isGeometryTrigger(id);
        default:
            return false;
    }
}

inline int horizonFor(double x0) {
    if (g_cfg.dpContentHorizon <= 0 || g_horizonNow != g_horizonFull || g_horizonFullAsked
        || std::isnan(x0))
        return g_horizonNow;
    if (g_cfg.dpContentHorizon == 2 && g_iter > 0) return g_horizonNow;
    auto it = std::lower_bound(g_newGimmickX.begin(), g_newGimmickX.end(),
                               (float)(x0 - kContentBack));
    if (it == g_newGimmickX.end()) return g_horizonFull;
    const double dx = std::max(0.0, (double)*it - x0);
    const long long h = (long long)(dx / kContentPxPerTick) + horizonShort();
    return (int)std::min<long long>(h, g_horizonFull);
}

constexpr float kOffBoard = 1200.f;

constexpr int kOffBoardTicks = 2;

constexpr float kOffBoardTpDy = 100.f;

inline int groundedOf(const AnchorRow& r);

inline long long offBoardTick(long long upTo, float& xAt) {
    bool armed = false;
    long long outT = -1;
    float outX = 0.f;
    bool haveY = false;
    float lastY = 0.f;
    bool haveBand = false;
    float lastLo = 0.f, lastHi = 0.f;
    bool lastFree = false;
    long long pendT = -1;
    float pendX = 0.f;
    for (long long t = 1; t <= upTo; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r) continue;
        if (pendT >= 0) {
            if (r->pmax > r->pmin && !r->freeMode && r->y >= r->pmin && r->y <= r->pmax && groundedOf(*r)) {
                pendT = -1;
                armed = true;
                outT = -1;
            } else {
                lastY = r->y;
                haveY = true;
                continue;
            }
        }
        if (haveY && std::fabs(r->y - lastY) > kOffBoardTpDy) {
            armed = false;
            outT = -1;
        }
        lastY = r->y;
        haveY = true;
        if (g_cfg.offBoardBand) {
            const bool bandOk = r->pmax > r->pmin;
            if (haveBand && bandOk && !r->freeMode && !lastFree
                && (std::fabs(r->pmin - lastLo) > kOffBoardTpDy
                    || std::fabs(r->pmax - lastHi) > kOffBoardTpDy)) {
                armed = false;
                outT = -1;
            }
            haveBand = bandOk;
            lastLo = r->pmin;
            lastHi = r->pmax;
            lastFree = r->freeMode != 0;
        }
        if (r->pmax <= r->pmin) { outT = -1; continue; }
        if (g_cfg.offBoardFree && r->freeMode) { outT = -1; continue; }
        if (!armed) {
            if (r->y < r->pmin || r->y > r->pmax) continue;
            armed = true;
        }
        if (r->y < r->pmin - kOffBoard || r->y > r->pmax + kOffBoard) {
            if (outT < 0) { outT = t; outX = r->x; }
            if (t - outT + 1 >= kOffBoardTicks) {
                if (!g_cfg.offBoardStand) {
                    xAt = outX;
                    return outT;
                }
                pendT = outT;
                pendX = outX;
            }
        } else {
            outT = -1;
        }
    }
    if (pendT >= 0) xAt = pendX;
    return pendT;
}

inline std::string g_groupsPath;
inline long long g_groupsDepth = -1;

inline long long g_groupsSerial = -1;

inline std::string g_groupsTouchArg;

inline std::string recProvArg() {

    const long long rec = g_groupsSerial, anc = anchors::serial();
    if (g_cfg.recProvChain && rec >= 0 && anc >= 0 && rec != anc && g_groupsDepth >= 0) {
        std::vector<long long> ticks;
        for (long long s : {rec, anc})
            for (int guard = 0; guard < 256; ++guard) {
                const auto it = anchors::g_provChain.find(s);
                if (it == anchors::g_provChain.end()) break;
                ticks.push_back(it->second.from);
                s = it->second.src;
            }
        std::sort(ticks.begin(), ticks.end());
        long long agree = -1;
        long long lo = 0;
        for (const long long T : ticks) {
            if (T < lo) continue;
            if (anchors::provOrigin(rec, T) != anchors::provOrigin(anc, T)) break;
            agree = T;
            lo = T + 1;
        }
        if (agree == (ticks.empty() ? -1 : ticks.back()) && agree >= 0
            && anchors::provOrigin(rec, agree + 1) == anchors::provOrigin(anc, agree + 1))
            agree = g_groupsDepth;
        if (agree >= 0) {
            const long long reach = std::min(agree, g_groupsDepth);
            return std::to_string(rec) + "," + std::to_string(rec) + "," + std::to_string(reach);
        }
    }
    return std::to_string(rec) + "," + std::to_string(anc) + "," + std::to_string(g_groupsDepth);
}

inline std::map<std::string, std::string> g_trailGroupsBySig;
inline std::set<std::string> g_trailGroupsNamed;
inline int g_trailGroupsIter = -1;
inline long long g_trailGroupsRemoved = 0, g_trailGroupsRemovedBytes = 0;

inline void trailGroupsPrune() {
    const std::string dir = std::string(DATA_DIR) + "/";
    std::error_code ec;
    for (auto it = g_trailGroupsBySig.begin(); it != g_trailGroupsBySig.end();) {
        if (g_trailGroupsNamed.count(it->first)) { ++it; continue; }
        const std::string p = dir + it->second;
        const auto sz = std::filesystem::file_size(p, ec);
        if (!ec && std::filesystem::remove(p, ec) && !ec) {
            ++g_trailGroupsRemoved;
            g_trailGroupsRemovedBytes += (long long)sz;
        }
        g_sigKnown.erase(p);
        it = g_trailGroupsBySig.erase(it);
    }
}

inline std::string trailGroupsKeep(int iter, const std::string& src, const std::string& sig, const std::string& name) {
    if (iter != g_trailGroupsIter) {
        trailGroupsPrune();
        g_trailGroupsIter = iter;
        g_trailGroupsNamed.clear();
    }
    const auto it = g_trailGroupsBySig.find(sig);
    if (it != g_trailGroupsBySig.end()) {
        g_trailGroupsNamed.insert(sig);
        return it->second;
    }
    const std::string dst = std::string(DATA_DIR) + "/" + name;
    std::error_code ec;
    std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return "copy-failed";
    if (sig == "-") return name;
    g_trailGroupsBySig[sig] = name;
    g_trailGroupsNamed.insert(sig);
    g_sigKnown[dst] = sig;
    return name;
}

inline bool g_fixinPending = false;

inline std::string g_solveGroupsSig;

inline std::vector<float> g_groupsX;

inline std::vector<float> g_groupsDeepX;
inline std::vector<float> g_groupsBootX;
inline int g_retimeLeftOut = 0;
constexpr float kRetimeTolX = 2.f;

inline long long clockPart(const std::vector<float>& a, const std::vector<float>& b) {
    const size_t n = std::min(a.size(), b.size());
    for (size_t t = 0; t < n; ++t)
        if (!std::isnan(a[t]) && !std::isnan(b[t]) && std::fabs(a[t] - b[t]) > kRetimeTolX)
            return (long long)t;
    return -1;
}

inline std::string g_groupsDeepPath;

inline std::string dpArgExpanded(const std::string& s) {
    std::string r = s;
    for (size_t p = r.find("@DATA@"); p != std::string::npos; p = r.find("@DATA@", p + std::strlen(DATA_DIR)))
        r.replace(p, 6, DATA_DIR);
    return r;
}
inline bool rotQueueRequested() {
    for (const std::string& s : g_cfg.dpArgs)
        if (s == "--rotqueue") return true;
    return false;
}

struct RotQE {
    int ch = 0, uid = 0;
    double px = 0.0, py = 0.0;
    int swarm = 0, swch = -1, chanOnly = 0, gnddir = -1, id = 0;

    int touch = 0;
    double hw = 0.0, hh = 0.0;

    int skip = 0;
};
inline std::vector<RotQE> g_rotQOrder;
inline std::set<int> g_rotSurvivors;

inline void rotSeedLevelReset() {
    g_rotQOrder.clear();
    g_rotSurvivors.clear();
}

inline bool rotQOrderReady() {
    if (!g_rotQOrder.empty()) return true;
    std::stringstream ss(dpbridge::outcome().rotQOrder);
    for (std::string item; std::getline(ss, item, ';');) {
        RotQE e;
        const int nf = std::sscanf(item.c_str(), "%d,%d,%lf,%lf,%d,%d,%d,%d,%d,%d,%lf,%lf,%d", &e.ch, &e.uid, &e.px,
                                   &e.py, &e.swarm, &e.swch, &e.chanOnly, &e.gnddir, &e.id, &e.touch, &e.hw, &e.hh, &e.skip);
        if (nf == 9) { e.touch = 0; e.hw = e.hh = 0.0; }
        if (nf < 13) e.skip = 0;
        if ((nf == 9 || nf == 12 || nf == 13) && e.ch >= 0 && e.ch <= 15)
            g_rotQOrder.push_back(e);
    }
    return !g_rotQOrder.empty();
}

namespace rotseed {

inline bool visible(const RotQE& e) { return e.id == 2900 && !e.chanOnly; }

inline bool passed(int gframe, double x, double y, const RotQE& e, bool rev) {
    const bool vertical = (gframe & 1) != 0;
    const double ref = vertical ? y : x;
    const double p = vertical ? e.py : e.px;
    return rev ? (ref <= p) : (p <= ref);
}

inline bool near2(const RotQE& e, const AnchorRow& r) {
    return std::min(std::fabs(e.px - (double)r.x), std::fabs(e.py - (double)r.y)) <= 2.0;
}

inline std::vector<std::vector<const RotQE*>> byChannel() {
    std::vector<std::vector<const RotQE*>> v(16);
    for (const RotQE& e : g_rotQOrder) v[(size_t)e.ch].push_back(&e);
    return v;
}

struct Chain {
    std::string fail;
    bool underivable = false;
    int chan = 0;
    bool rev[16] = {};
    int ptr[16] = {};
    std::vector<int> spent;
    std::string prov;
    std::vector<std::pair<long long, int>> skipped;
    std::vector<std::pair<long long, int>> timeline;
};

inline Chain walk(const std::vector<AnchorRow>& v, long long tEnd,
                  const std::vector<std::vector<const RotQE*>>& q) {
    Chain w;
    w.timeline.push_back({0, 0});
    int pg = -1;
    for (long long t = 0; t < (long long)v.size() && t <= tEnd; ++t) {
        const AnchorRow& r = v[(size_t)t];
        if (!r.valid) continue;
        if (pg >= 0 && r.gframe != pg) {
            const std::vector<const RotQE*>& lst = q[(size_t)w.chan];
            int k = w.ptr[w.chan];
            std::vector<int> sk;
            while (k < (int)lst.size() && (!visible(*lst[(size_t)k]) || (lst[(size_t)k]->skip && !near2(*lst[(size_t)k], r)))) {
                if (lst[(size_t)k]->skip) { ++k; continue; }
                if (lst[(size_t)k]->swarm) {
                    w.fail = "channel " + std::to_string(w.chan) + " switched by unseen uid "
                             + std::to_string(lst[(size_t)k]->uid) + " before t="
                             + std::to_string(t);
                    return w;
                }
                sk.push_back(lst[(size_t)k]->uid);
                ++k;
            }
            if (k >= (int)lst.size() || !near2(*lst[(size_t)k], r)) {
                w.fail = "gframe change at t=" + std::to_string(t) + " is not channel "
                         + std::to_string(w.chan) + "'s next visible entry";
                w.underivable = true;
                return w;
            }
            const RotQE& e = *lst[(size_t)k];
            for (int u : sk) {
                w.skipped.push_back({t, u});
                w.spent.push_back(u);
            }
            w.spent.push_back(e.uid);
            w.prov += (w.prov.empty() ? "" : ",") + std::to_string(t) + ":" + std::to_string(e.uid);
            w.ptr[w.chan] = k + 1;
            if (e.swarm && e.swch >= 0 && e.swch <= 15) {
                w.chan = e.swch;
                w.rev[e.swch] = (unsigned)(e.gnddir - 2) < 2u;
                w.timeline.push_back({t, w.chan});
            }
        }
        pg = r.gframe;
    }
    return w;
}

struct Crossing { long long t; int uid; bool ctrlChanged; };

inline std::vector<Crossing> crossings2899(const std::vector<AnchorRow>& v) {
    std::vector<long long> chg;
    const AnchorRow* prev = nullptr;
    for (long long t = 0; t < (long long)v.size(); ++t) {
        const AnchorRow& r = v[(size_t)t];
        if (!r.valid) continue;
        if (prev && r.ctrlOff != prev->ctrlOff) chg.push_back(t);
        prev = &r;
    }
    std::vector<Crossing> out;
    prev = nullptr;
    for (long long t = 0; t < (long long)v.size(); ++t) {
        const AnchorRow& r = v[(size_t)t];
        if (!r.valid) continue;
        if (prev) {
            const bool vertical = (prev->gframe & 1) != 0;
            const double c0 = vertical ? prev->y : prev->x;
            const double c1 = vertical ? r.y : r.x;
            for (const RotQE& e : g_rotQOrder) {
                if (e.id != 2899) continue;
                const double p = vertical ? e.py : e.px;
                if (c0 != c1 && (c0 - p) * (c1 - p) <= 0.0) {
                    bool changed = false;
                    for (long long c : chg)
                        if (c >= t - 1 && c <= t + 1) { changed = true; break; }
                    out.push_back({t, e.uid, changed});
                }
            }
        }
        prev = &r;
    }
    return out;
}

struct Seed { std::string cls, why, prov, seed; };

inline bool reverses(const std::vector<AnchorRow>& v, long long t, int gframe) {
    if (t < 1 || t + 1 >= (long long)v.size()) return false;
    const AnchorRow& a = v[(size_t)(t - 1)];
    const AnchorRow& b = v[(size_t)t];
    const AnchorRow& c = v[(size_t)(t + 1)];
    if (!a.valid || !b.valid || !c.valid) return false;
    const bool vertical = (gframe & 1) != 0;
    const double d0 = vertical ? (double)b.y - (double)a.y : (double)b.x - (double)a.x;
    const double d1 = vertical ? (double)c.y - (double)b.y : (double)c.x - (double)b.x;
    return d0 * d1 < 0.0;
}

inline bool g_preButton = false;

inline Seed seedSim(const std::vector<AnchorRow>& v, long long t0, bool touchSeed = false) {
    Seed s;
    const auto q = byChannel();
    int chan = 0;
    bool rev[16] = {};
    int ptr[16] = {};
    std::vector<int> spent;
    std::unordered_set<int> spentSet;
    int pg = -1;
    for (long long t = 0; t < (long long)v.size() && t <= t0; ++t) {
        const AnchorRow& r = v[(size_t)t];
        if (!r.valid) continue;
        const bool acted = pg >= 0 && (r.gframe != pg || reverses(v, t, r.gframe));
        auto walk = [&](double px, double py, int turned0 = 0) {
            int axis = turned0 ? r.gframe : (pg < 0 ? r.gframe : pg);
            int turned = turned0;
            for (int guard = 0; guard < 64; ++guard) {
                const std::vector<const RotQE*>& lst = q[(size_t)chan];
                if (ptr[chan] >= (int)lst.size()) break;
                const RotQE& e = *lst[(size_t)ptr[chan]];
                if (e.skip) { ++ptr[chan]; continue; }
                if (spentSet.count(e.uid)) { ++ptr[chan]; continue; }
                if (!passed(axis, px, py, e, rev[chan])) break;
                ++ptr[chan];
                spent.push_back(e.uid);
                spentSet.insert(e.uid);
                if (visible(e) && !(acted && turned == 0)) continue;

                if (e.id == 2900 && e.swarm == 1 && e.swch >= 0 && e.swch <= 15 && (r.rotCh < 0 || r.rotCh == e.swch)) {
                    chan = e.swch;
                    rev[chan] = (unsigned)(e.gnddir - 2) < 2u;
                }
                if (visible(e)) {
                    ++turned;
                    axis = r.gframe;
                    s.prov += (s.prov.empty() ? "" : ",") + std::to_string(t) + ":"
                              + std::to_string(e.uid);
                }
            }
            return turned;
        };
        int touchTurned = 0;

        {
            const double half = (r.mode == 4) ? (r.mini ? 2.0 : 5.0) : (r.mode == 6) ? (r.mini ? 8.1 : 13.5) : (r.mini ? 9.0 : 15.0);
            for (const RotQE& e : g_rotQOrder) {
                if (!e.skip || !e.touch || e.id != 2900 || spentSet.count(e.uid)) continue;
                if (std::fabs((double)r.x - e.px) > e.hw + half + 1e-4 || std::fabs((double)r.y - e.py) > e.hh + half + 1e-4) continue;
                spent.push_back(e.uid);
                spentSet.insert(e.uid);
                if (e.swarm == 1 && e.swch >= 0 && e.swch <= 15 && (r.rotCh < 0 || r.rotCh == e.swch)) {
                    chan = e.swch;
                    rev[chan] = (unsigned)(e.gnddir - 2) < 2u;
                }
                if (visible(e) && pg >= 0 && r.gframe != pg) {
                    ++touchTurned;
                    s.prov += (s.prov.empty() ? "" : ",") + std::to_string(t) + ":" + std::to_string(e.uid) + "(touch)";
                }
            }
        }
        if (touchSeed && touchTurned == 0 && pg >= 0 && r.gframe != pg) {
            const double half = (r.mode == 4) ? (r.mini ? 2.0 : 5.0)
                              : (r.mode == 6) ? (r.mini ? 8.1 : 13.5)
                                               : (r.mini ? 9.0 : 15.0);
            for (const RotQE& e : g_rotQOrder) {
                if (!e.touch || e.skip || !visible(e) || spentSet.count(e.uid)) continue;
                if (std::fabs((double)r.x - e.px) > e.hw + half + 1e-4 || std::fabs((double)r.y - e.py) > e.hh + half + 1e-4) continue;
                spent.push_back(e.uid);
                spentSet.insert(e.uid);
                const std::vector<const RotQE*>& lst = q[(size_t)e.ch];
                if (ptr[e.ch] < (int)lst.size() && lst[(size_t)ptr[e.ch]]->uid == e.uid) ++ptr[e.ch];
                if (e.swarm == 1 && e.swch >= 0 && e.swch <= 15 && (r.rotCh < 0 || r.rotCh == e.swch)) {
                    chan = e.swch;
                    rev[chan] = (unsigned)(e.gnddir - 2) < 2u;
                }
                ++touchTurned;
                s.prov += (s.prov.empty() ? "" : ",") + std::to_string(t) + ":" + std::to_string(e.uid) + "(touch)";
                break;
            }
        }
        int turned = walk(r.x, r.y, touchTurned);
        if (g_preButton && pg >= 0 && r.gframe != pg && turned == 0 && t >= 2
            && v[(size_t)(t - 1)].valid && v[(size_t)(t - 2)].valid) {
            const AnchorRow& a = v[(size_t)(t - 2)];
            const AnchorRow& b = v[(size_t)(t - 1)];
            turned = walk(2.0 * b.x - a.x, 2.0 * b.y - a.y);
            if (turned) s.prov += "(pre)";
        }
        if (pg >= 0 && r.gframe != pg && turned == 0) {
            s.cls = "underivable";
            s.why = "S t=" + std::to_string(t) + " the recording turns and the walk fired nothing";
            return s;
        }
        if (r.rotCh >= 0 && r.rotCh != chan) {
            chan = r.rotCh;
            if (r.rotRev == 0 || r.rotRev == 1) rev[chan] = r.rotRev == 1;
        }
        pg = r.gframe;
    }
    unsigned mask = 0;
    for (int c = 0; c <= 15; ++c) if (rev[c]) mask |= 1u << c;
    char head[32];
    std::snprintf(head, sizeof head, "%d,%x", chan, mask);
    s.seed = head;
    for (int u : spent) s.seed += "," + std::to_string(u);
    s.cls = "exact";
    return s;
}

inline Seed seedFor(const std::vector<AnchorRow>& v, long long t0, int level) {
    Seed s;
    if (!rotQOrderReady()) {
        s.cls = "unavailable";
        s.why = "dp has not handed back the queue order";
        return s;
    }
    if (level >= 4) return seedSim(v, t0, level >= 5);
    const auto q = byChannel();
    const Chain w = walk(v, t0, q);
    s.prov = w.prov;
    if (!w.fail.empty()) {
        s.cls = w.underivable ? "underivable" : "ambiguous";
        s.why = w.fail;
        return s;
    }
    const AnchorRow* last = nullptr;
    for (long long t = std::min<long long>(t0, (long long)v.size() - 1); t >= 0; --t)
        if (v[(size_t)t].valid) { last = &v[(size_t)t]; break; }
    if (!last) {
        s.cls = "underivable";
        s.why = "no recorded row at or before t0";
        return s;
    }
    const std::vector<const RotQE*>& act = q[(size_t)w.chan];
    for (int k = w.ptr[w.chan]; k < (int)act.size(); ++k)
        if (!act[(size_t)k]->skip && passed(last->gframe, last->x, last->y, *act[(size_t)k], w.rev[w.chan])) {
            s.cls = "ambiguous";
            s.why = "C2 active channel " + std::to_string(w.chan) + " uid "
                    + std::to_string(act[(size_t)k]->uid) + " passed";
            return s;
        }
    const std::vector<Crossing> cr = level >= 2 ? crossings2899(v) : std::vector<Crossing>{};
    auto activeAt = [&](long long t) {
        int c = 0;
        for (const auto& p : w.timeline) if (p.first <= t) c = p.second;
        return c;
    };
    for (const auto& sk : w.skipped) {
        bool seen = false;
        for (const Crossing& c : cr)
            if (c.uid == sk.second && c.t <= sk.first && c.ctrlChanged) { seen = true; break; }
        if (!seen) {
            s.cls = "ambiguous";
            s.why = "C1 uid " + std::to_string(sk.second) + " passed over unseen before t="
                    + std::to_string(sk.first);
            return s;
        }
    }
    for (int c = 0; c <= 15; ++c) {
        if (c == w.chan) continue;
        const std::vector<const RotQE*>& lst = q[(size_t)c];
        for (int k = w.ptr[c]; k < (int)lst.size(); ++k) {
            const RotQE& e = *lst[(size_t)k];
            if (e.skip || !passed(last->gframe, last->x, last->y, e, w.rev[c])) continue;
            bool ok = false;
            if (visible(e)) {
                int pg = -1;
                for (long long t = 0; t < (long long)v.size() && !ok; ++t) {
                    const AnchorRow& r = v[(size_t)t];
                    if (!r.valid) continue;
                    if (t > t0 && pg >= 0 && r.gframe != pg && near2(e, r)) ok = true;
                    pg = r.gframe;
                }
            }
            if (!ok && level >= 2 && e.id == 2899)
                for (const Crossing& x : cr)
                    if (x.uid == e.uid && x.t <= t0 && !x.ctrlChanged && activeAt(x.t) != c) {
                        ok = true;
                        break;
                    }
            if (!ok && level >= 3 && g_rotSurvivors.count(e.uid)) ok = true;
            if (!ok) {
                s.cls = "ambiguous";
                s.why = "C2 channel " + std::to_string(c) + " uid " + std::to_string(e.uid)
                        + " passed, no witness";
                return s;
            }
        }
    }
    unsigned rev = 0;
    for (int c = 0; c <= 15; ++c) if (w.rev[c]) rev |= 1u << c;
    char head[32];
    std::snprintf(head, sizeof head, "%d,%x", w.chan, rev);
    s.seed = head;
    for (int u : w.spent) s.seed += "," + std::to_string(u);
    s.cls = "exact";
    return s;
}

inline void fold(const std::vector<AnchorRow>& v) {
    if (!rotQOrderReady()) {
        writeResult("dpsolve:   [rotseed] fold skipped - dp has not handed back the queue order");
        return;
    }
    const auto q = byChannel();
    int chan = 0;
    bool rev[16] = {};
    int ptr[16] = {};
    std::map<int, long long> first;
    std::string added;
    int pg = -1;
    for (long long t = 0; t < (long long)v.size(); ++t) {
        const AnchorRow& r = v[(size_t)t];
        if (!r.valid) continue;
        if (pg >= 0 && r.gframe != pg) {
            const std::vector<const RotQE*>& lst = q[(size_t)chan];
            int k = ptr[chan];
            while (k < (int)lst.size() && ((!visible(*lst[(size_t)k]) && !lst[(size_t)k]->swarm) || (lst[(size_t)k]->skip && !near2(*lst[(size_t)k], r)))) ++k;
            if (k >= (int)lst.size() || !visible(*lst[(size_t)k]) || !near2(*lst[(size_t)k], r)) break;
            const RotQE& e = *lst[(size_t)k];
            ptr[chan] = k + 1;
            if (first.count(e.uid) && g_rotSurvivors.insert(e.uid).second)
                added += (added.empty() ? "" : ",") + std::to_string(e.uid);
            if (e.swarm && e.swch >= 0 && e.swch <= 15) {
                chan = e.swch;
                rev[chan] = (unsigned)(e.gnddir - 2) < 2u;
            }
        }
        pg = r.gframe;
        for (int c = 0; c <= 15; ++c) {
            if (c == chan) continue;
            const std::vector<const RotQE*>& lst = q[(size_t)c];
            for (int k = ptr[c]; k < (int)lst.size(); ++k)
                if (!first.count(lst[(size_t)k]->uid)
                    && passed(r.gframe, r.x, r.y, *lst[(size_t)k], rev[c]))
                    first[lst[(size_t)k]->uid] = t;
        }
    }
    writeResult("dpsolve:   [rotseed] fold rows=" + std::to_string(v.size()) + " added="
                + (added.empty() ? std::string("-") : added) + " survivors="
                + std::to_string(g_rotSurvivors.size()));
}

}

inline bool rotSeedArgs(long long t0, std::vector<std::string>& a, const char* site) {
    if (g_cfg.dpRotSeed <= 0 || t0 <= 0) return false;
    const std::vector<AnchorRow>& v = *anchors::g_src;
    rotseed::g_preButton = true;
    const rotseed::Seed s = rotseed::seedFor(v, t0, g_cfg.dpRotSeed);
    const AnchorRow* r0 = anchors::row(t0);

    const bool withheld = std::string(site) == "anchor" && !g_cfg.dpRotSeedAnchor;
    const char* queue = s.cls != "exact" ? "none" : withheld ? "withheld" : "given";
    char head[256];
    std::snprintf(head, sizeof head, "rotseed: site=%s t0=%lld level=%c class=%s rows=%zu x0=%.3f y0=%.3f",
                  site, t0, " AEFST"[g_cfg.dpRotSeed], s.cls.c_str(), v.size(),
                  r0 ? (double)r0->x : -1.0, r0 ? (double)r0->y : -1.0);
    writeResult(std::string(head) + " why=" + (s.why.empty() ? "-" : s.why)
                + " provenance=" + (s.prov.empty() ? "-" : s.prov)
                + " seed=" + (s.seed.empty() ? "-" : s.seed) + " queue=" + queue);
    if (s.cls != "exact" || withheld) return false;
    a.push_back("--rotqueue");
    a.push_back("--startrotq");
    a.push_back(s.seed);
    return true;
}

inline void logRotSeedRead(long long t0, const char* site) {
    const dpbridge::SolveOutcome o = dpbridge::outcome();
    writeResult(std::string("rotseed-read: site=") + site + " t0=" + std::to_string(t0)
                + " startrotq spent=" + std::to_string(o.startRotHit) + "/"
                + std::to_string(o.startRotGiven)
                + (o.startRotMiss.empty() ? "" : " NOT IN THE QUEUE: " + o.startRotMiss));
}

inline std::string pinRowsText(const std::vector<AnchorRow>& v) {
    std::string out;
    std::vector<size_t> run;
    auto flush = [&]() {
        if (run.size() >= 3)
            for (const size_t tt : run)
                out += std::to_string(tt) + "," + std::to_string((double)v[tt].x) + "," + std::to_string((double)v[tt].y) + "\n";
        run.clear();
    };
    auto valid = [&](size_t t) { return t < v.size() && v[t].valid; };
    for (size_t t = 1; t < v.size(); ++t) {
        const bool same = valid(t) && ((valid(t - 1) && std::fabs(v[t].x - v[t - 1].x) < 1e-3f)
                                       || (valid(t + 1) && std::fabs(v[t].x - v[t + 1].x) < 1e-3f));
        if (same) run.push_back(t);
        else flush();
    }
    flush();
    return out;
}

inline std::string g_bootPinRows;

inline std::string g_switchTablePath;
inline int g_switchTableBody = 2;
inline long long g_probeDepth = 0;
inline int g_probeBody = 0;

inline void addWorldArgs(std::vector<std::string>& a);

inline bool bootAutoRequested() {
    bool on = true;
    for (const std::string& s : g_cfg.dpArgs) {
        if (s == "--bootauto") on = true;
        if (s == "--no-bootauto") on = false;
    }
    return on;
}

inline bool camFloorFreshNext() {
#ifdef GEODE_IS_WINDOWS
    auto* pl = PlayLayer::get();
    if (!pl || g_resetMarkLayer != static_cast<const void*>(pl) || g_resetMarkPc != g_pcCalls) return false;
    const char* l = reinterpret_cast<const char*>(static_cast<GJBaseGameLayer*>(pl));
    return l[0x332a] != 0 && l[0x3328] == 0;
#else
    return false;
#endif
}

inline void addWorldArgs(std::vector<std::string>& a) {
    std::error_code ec;
    if (g_cfg.dpCamFloor) {
        a.push_back("--camfloorgd");
        if (camFloorFreshNext()) a.push_back("--camfloorfresh");
    }

    long long bootPart = -1, deepPart = -1;
    if (g_cfg.groupsRetime) {
        bootPart = clockPart(g_groupsBootX, g_groupsX);
        deepPart = clockPart(g_groupsDeepX, g_groupsX);
        const int out = (bootPart >= 0 ? 1 : 0) | (deepPart >= 0 ? 2 : 0);
        if (out != g_retimeLeftOut) {
            g_retimeLeftOut = out;
            char b[224];
            snprintf(b, sizeof(b), "dpsolve:   moving geometry: layers on another clock than the "
                     "live record - bootstrap %s (t=%lld), deep %s (t=%lld)",
                     bootPart >= 0 ? "left out" : "kept", bootPart,
                     deepPart >= 0 ? "left out" : "kept", deepPart);
            writeResult(b);
        }
    }
    if (!g_groupsBootPath.empty() && bootPart < 0
        && std::filesystem::exists(g_groupsBootPath, ec)) {
        a.push_back("--groups");
        a.push_back(g_groupsBootPath);
    }
    if (!g_groupsDeepPath.empty() && deepPart < 0
        && std::filesystem::exists(g_groupsDeepPath, ec)) {
        a.push_back("--groups");
        a.push_back(g_groupsDeepPath);
    }
    if (bootAutoRequested()) {
        if (!g_groupsBootPath.empty() && bootPart >= 0 && std::filesystem::exists(g_groupsBootPath, ec)) {
            a.push_back("--groupsauto");
            a.push_back(g_groupsBootPath);
        }
        if (!g_groupsDeepPath.empty() && deepPart >= 0 && std::filesystem::exists(g_groupsDeepPath, ec)) {
            a.push_back("--groupsauto");
            a.push_back(g_groupsDeepPath);
        }
    }
    if (!g_groupsPath.empty()
        && std::filesystem::exists(g_groupsPath, ec)) {
        a.push_back("--groups");
        a.push_back(g_groupsPath);

        a.push_back("--groupholddeath");
    }

    {
        const std::string bp = std::string(DATA_DIR) + "/dp_band.txt";
        std::ofstream bf(bp, std::ios::trunc);

        auto bandMode = [](const AnchorRow* a) {
            auto m = [](int k) { return k == 1 || k == 2 || k == 3 || k == 4 || k == 6 || k == 7; };
            return a && (m(a->mode) || m(a->m2) || a->dual);
        };

        std::vector<dp::BandSample> samples;
        const long long n = anchors::depth();
        for (long long t = 1; t < n; ++t) {
            const AnchorRow* r = anchors::row(t);

            if (!r) continue;
            dp::BandSample s;
            s.t = t;
            s.written = bandMode(r) || bandMode(anchors::row(t - 1)) || bandMode(anchors::row(t + 1));
            s.pmin = r->pmin;
            s.pmax = r->pmax;
            s.cam = r->bandCam;
            samples.push_back(s);
        }
        long long rows = 0;
        bf << dp::bandRows(samples, &rows);
        bf.close();

        if (rows > 0 && g_cfg.dpBandTrack) {
            a.push_back("--bandtrack");
            a.push_back(bp);

            a.push_back("--bandtrackend");
            a.push_back(std::to_string(n - 1));
        }
    }

    const long long n = anchors::depth();

    std::string openWin;
    auto windows = [&](bool second) {
        std::string wins;
        long long t0 = -1, last = -1;
        float x0 = 0.f;
        for (long long t = 1; t < n; ++t) {
            const AnchorRow* r = anchors::row(t);
            if (!r) continue;
            last = t;
            const bool off = second ? r->ctrlOff2 == 1 : r->ctrlOff != 0;
            if (off && t0 < 0) { t0 = t; x0 = r->x; }
            if (!off && t0 >= 0) {
                wins += (wins.empty() ? "" : ",") + std::to_string(t0) + ":"
                        + std::to_string(t - 1);
                t0 = -1;
            }
        }
        if (t0 >= 0) {
            wins += (wins.empty() ? "" : ",") + std::to_string(t0) + ":"
                    + std::to_string(last);
            if (!second) openWin = std::to_string(t0) + ":" + std::to_string((double)x0);
        }
        return wins;
    };

    if (g_cfg.dpPin) {
        const std::string rowsTxt = (n > 1) ? pinRowsText(*anchors::g_src) : g_bootPinRows;
        if (!rowsTxt.empty()) {
            const std::string pp = std::string(DATA_DIR) + "/dp_pin.txt";
            std::ofstream pf(pp, std::ios::trunc);
            pf << rowsTxt;
            pf.close();
            a.push_back("--pinrows");
            a.push_back(pp);
        }
    }
    if (g_cfg.dpRlSpread0) a.push_back("--rlspread0");
    a.push_back(g_cfg.dpStateCross ? "--statecross" : "--no-statecross");

    a.push_back(g_cfg.dpAreaAdd ? "--areaadd" : "--no-areaadd");
    a.push_back(g_cfg.dpCrossCx ? "--crosscx" : "--no-crosscx");
    a.push_back(g_cfg.dpCrossBehind ? "--crossbehind" : "--no-crossbehind");
    a.push_back(g_cfg.dpPortalObbMode ? "--portalobbmode" : "--no-portalobbmode");
    a.push_back("--crossminlag");
    a.push_back(std::to_string(std::max<long long>(1, g_cfg.dpCrossMinLag)));
    a.push_back("--rlbound");
    a.push_back(std::to_string(g_cfg.dpRlBound));

    if (!g_cfg.dpShadowStep.empty()) a.push_back("--shadowstep=" + g_cfg.dpShadowStep);

    if (g_cfg.dpSwitch && !g_switchTablePath.empty()) {
        a.push_back("--p2switch");
        a.push_back("--switchtab");
        a.push_back(g_switchTablePath);
        const int swBody = g_switchTableBody;
        std::string pre;
        bool down = false;
        for (const InputCmd& c : g_plan) {
            if ((swBody == 2) != c.p2) continue;
            if (c.down && !down) { if (!pre.empty()) pre += ","; pre += std::to_string(c.step); }
            down = c.down;
        }
        if (!pre.empty()) { a.push_back("--switchpre"); a.push_back(pre); }
    }
    if (g_cfg.dpTap) {
        a.push_back("--p2tappress");

        if (g_bestDeath >= 0 && g_bestDeathX > 0.f) {
            a.push_back("--p2holdx");
            a.push_back(std::to_string((double)g_bestDeathX + 100.0));
        }
    }
    const std::string wins = windows(false), wins2 = windows(true);
    if (!wins.empty()) {
        a.push_back("--ctrlwin");
        a.push_back(wins);
    }
    if (!openWin.empty()) {
        a.push_back("--ctrlwinopen");
        a.push_back(openWin);
    }
    if (!wins2.empty()) {
        a.push_back("--ctrlwin2");
        a.push_back(wins2);
    }

    const std::string lset = std::string(DATA_DIR) + "/levelsettings.txt";
    if (std::filesystem::exists(lset, ec)) {
        a.push_back("--levelsettings"); a.push_back(lset);
    }
    const std::string lflags = std::string(DATA_DIR) + "/levelflags.txt";

    if (solver::g_levelFlagsWritten && std::filesystem::exists(lflags, ec)) {
        a.push_back("--levelflags"); a.push_back(lflags);
    } else {
        writeResult("dpsolve: levelflags unknown - not given to this call (the solver keeps its defaults)");
    }
    const std::string trig = std::string(DATA_DIR) + "/triggers.txt";
    const std::string grp = std::string(DATA_DIR) + "/objgroups.txt";
    const std::string obb = std::string(DATA_DIR) + "/obb.txt";
    if (std::filesystem::exists(trig, ec) && std::filesystem::exists(grp, ec)) {
        a.push_back("--triggers"); a.push_back(trig);
        a.push_back("--objgroups"); a.push_back(grp);

        if (g_needUnseen) a.push_back("--needtrig-unseen");

        for (int b = 0; b < 64; ++b)
            if (g_needTrigDropped & (1ull << b)) {
                a.push_back("--needtrig-skip");
                a.push_back(std::to_string(b));
            }

        if (g_cfg.routePrereq && g_routeNeedUid >= 0) {
            a.push_back("--needtrig-uid");
            a.push_back(std::to_string(g_routeNeedUid));
        }
    }
    if (std::filesystem::exists(obb, ec)) { a.push_back("--obb"); a.push_back(obb); }

    const std::string fids = std::string(DATA_DIR) + "/forceblocks.txt";
    if (std::filesystem::exists(fids, ec)) { a.push_back("--forceids"); a.push_back(fids); }

    const std::string areas = std::string(DATA_DIR) + "/areas.txt";
    if (std::filesystem::exists(areas, ec)) { a.push_back("--areas"); a.push_back(areas); }

    if (rotQueueRequested() || g_cfg.dpRotSeed > 0) {
        const std::string rotq = std::string(DATA_DIR) + "/rotgameplay.txt";
        if (std::filesystem::exists(rotq, ec)) {
            a.push_back("--rotgameplay"); a.push_back(rotq);
        }
    }

    if (g_maxPlayYLive > 0.f) {
        a.push_back("--maxplayy");
        a.push_back(num(g_maxPlayYLive));
    }
}

inline std::string snapFile(const std::string& path) {
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) return "";
    std::string sig = fileSig(path);
    for (char& c : sig) if (c == '/') c = '_';
    const std::filesystem::path src(path);
    const std::string name = "snaps/" + src.stem().string() + "_" + sig + src.extension().string();
    const std::filesystem::path dst = std::filesystem::path(DATA_DIR) / name;
    std::filesystem::create_directories(dst.parent_path(), ec);
    if (!std::filesystem::exists(dst, ec))
        std::filesystem::copy_file(src, dst, std::filesystem::copy_options::skip_existing, ec);
    return ec ? "" : name;
}

inline constexpr const char* kFileArgs[] = {
    "--groups", "--fixups", "--bandtrack", "--rejoinwatch", "--replay",
    "--triggers", "--objgroups", "--obb", "--levelsettings", "--rotgameplay",
    "--forceids", "--xtrack", "--camtrack", "--items", "--areas", "--start-state", "--groupsauto", "--xtrackwalk", "--levelflags"};
inline bool isFileArg(const std::string& s) {
    for (const char* f : kFileArgs)
        if (s == f) return true;
    return false;
}

inline void adoptCoinGates() {
    if (!g_cfg.coinRoute) return;
    std::vector<solver::CoinGate> v;
    std::stringstream ss(dpbridge::outcome().coinGates);
    for (std::string item; std::getline(ss, item, ';');) {
        solver::CoinGate g;
        int miss = 0;
        if (std::sscanf(item.c_str(), "%d,%d,%lf,%lf,%d,%d,%d,%d,%lf,%lf", &g.uid, &g.chan,
                        &g.x, &g.y, &g.dir, &g.item, &g.need, &miss, &g.mx, &g.my) == 10) {
            g.miss = miss != 0;
            v.push_back(g);
        }
    }
    solver::g_coinGates.swap(v);

    std::vector<int> nm;
    std::stringstream sn(dpbridge::outcome().coinNoPrune);
    for (std::string item; std::getline(sn, item, ';');)
        if (!item.empty()) nm.push_back(std::atoi(item.c_str()));
    solver::g_coinNoMiss.swap(nm);
}

inline void logTrigWindow(const char* tag) {
    const dpbridge::SolveOutcome o = dpbridge::outcome();
    if (o.trigWinTouch < 0 && o.trigTotal == 0) return;

    char cov[128] = "";
    if (o.trigDroppedAhead > 0 && o.deepX > o.trigMaxKeptX)
        std::snprintf(cov, sizeof cov,
                      "  UNCOVERED past x=%.0f (%lld relevant boxes AHEAD not "
                      "loaded, deepest x=%.0f)",
                      o.trigMaxKeptX, o.trigDroppedAhead, o.deepX);
    char b[448];
    std::snprintf(b, sizeof b,
                  "dpsolve:   [trigwin] %s win=%d total=%lld relevant=%lld "
                  "kept=%lld dropBehind=%lld dropAhead=%lld maxKeptX=%.0f "
                  "map=%016llx%s",
                  tag, o.trigWinTouch, o.trigTotal, o.trigRelevantN, o.trigKept,
                  o.trigDroppedBehind, o.trigDroppedAhead, o.trigMaxKeptX,
                  o.trigMapSig, cov);
    writeResult(b);
}

inline int g_plainBesideMode = 0;
inline int timedSolve(const std::string& csv, const std::vector<std::string>& a,
                      const char* kind) {
    const auto c0 = std::chrono::steady_clock::now();

    static constexpr const char* kStart = "starting the search (loading inputs)";
    const bool isResim = std::strcmp(kind, "resim") == 0;
    phase::Scope ph(isResim ? "replaying the plan through the model (resim)" : kStart, g_anchorT, g_iter);

    struct StartWatch {
        std::atomic<bool> stop{false};
        std::thread th;
        explicit StartWatch(bool on, phase::Id id) {
            if (!on) return;
            th = std::thread([this, id] {
                while (!stop.load(std::memory_order_acquire)) {
                    if (dpbridge::progress().running) { phase::endId(id); return; }
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }
            });
        }
        ~StartWatch() {
            stop.store(true, std::memory_order_release);
            if (th.joinable()) th.join();
        }
    } startWatch(!isResim, ph.id());
    dpbridge::plainBeside(g_plainBesideMode);
    {
        std::unordered_map<std::string, std::string> hints;
        for (size_t i = 0; i + 1 < a.size(); ++i)
            if (isFileArg(a[i])) {
                const auto k = g_sigKnown.find(a[i + 1]);
                if (k != g_sigKnown.end()) hints[a[i + 1]] = k->second;
            }
        dpbridge::setFileSigHints(hints);
    }
    std::vector<std::string> aa;
    const std::vector<std::string>* av = &a;
    if (tickrate::kTicksPerSecondI != tickrate::kDefaultTicksPerSecond && std::find(a.begin(), a.end(), "--tickrate") == a.end()) {
        aa = a;
        aa.push_back("--tickrate");
        aa.push_back(std::to_string(tickrate::kTicksPerSecondI));
        av = &aa;
    }
    if (g_cfg.dpSigCheck) {
        if (av == &a) aa = a;
        aa.push_back("--groupsigcheck");
        aa.push_back("--levelcachecheck");
        av = &aa;
    }
    const int rc = dpbridge::solveInProcess(csv, *av);
    dpbridge::setFileSigHints({});
    {
        const std::string lad = dpbridge::outcome().ladder;
        if (!lad.empty()) writeResult(std::string("dpsolve:   [ladder] ") + kind + " " + lad);
        const std::string cam = dpbridge::outcome().camy;
        if (!cam.empty()) writeResult(std::string("dpsolve:   [camy] ") + kind + " " + cam);
        const std::string mix = dpbridge::outcome().mixed;
        if (!mix.empty()) writeResult(std::string("touchretimemixed: ") + kind + " " + mix);
        const std::string shs = dpbridge::outcome().shstep;
        if (!shs.empty()) writeResult(std::string("dpsolve:   [shadowstep] ") + kind + " " + shs);
    }
    if (g_plainBesideMode == 2) {
        const std::string c = dpbridge::besideCheckTaken();
        if (!c.empty()) writeResult(std::string("dpsolve:   [beside] ") + kind + ": " + c);
    }
    if (g_cfg.dpPhaseProf) {
        const std::vector<double> m = dpbridge::prepMarks();
        auto at = [&](size_t k) { return k < m.size() ? m[k] : -1.0; };
        char b[224];
        snprintf(b, sizeof(b), "dpcall: %s %.3f s (prep: args %.3f groups %.3f objpos %.3f "
                 "touch %.3f level %.3f tables %.3f)", kind,
                 std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count(),
                 at(0), at(1), at(5), at(2), at(3), at(4));
        writeResult(b);

        const std::string st = dpbridge::callStages();
        if (!st.empty()) writeResult(std::string("dpsolve:   [stages] ") + kind + " " + st);
    }
    return rc;
}

inline void logSolverArgs(const std::vector<std::string>& a) {
    std::string line = "dpsolve: solver args:";
    for (const std::string& s : a) line += " " + s;
    if (!g_argsLogged || line != g_argsLast) {
        g_argsLogged = true;
        g_argsLast = line;

        writeResult("dpsolve:   [call] att=" + std::to_string(g_attempt));
        writeResult(line);
    }

    char fb[64];
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
    std::snprintf(fb, sizeof fb, "dpsolve: fpenv mxcsr=0x%04x",
                  (unsigned)_mm_getcsr());
#elif defined(__aarch64__)
    unsigned long long fpcr = 0;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    std::snprintf(fb, sizeof fb, "dpsolve: fpenv fpcr=0x%08llx", fpcr);
#endif
    writeResult(fb);

    std::string sig = "dpsolve: input sig";
    for (size_t i = 0; i + 1 < a.size(); ++i)
        if (isFileArg(a[i]))
            sig += " " + a[i].substr(2) + "=" + fileSig(a[i + 1]);

    sig += " level=" + (g_csvSig.empty() ? std::string("-") : g_csvSig);
    writeResult(sig);

    if (g_cfg.dpSnapshot) {
        std::string snap = "dpsolve: input snap";
        for (size_t i = 0; i + 1 < a.size(); ++i)
            if (isFileArg(a[i])) {
                const std::string n = snapFile(a[i + 1]);
                snap += " " + a[i].substr(2) + "=" + (n.empty() ? "-" : n);
            }

        std::string lvl = "-";
        if (!g_csvSig.empty()) {
            std::string tag = g_csvSig;
            for (char& c : tag) if (c == '/') c = '_';
            const std::string name = "snaps/objrects_" + tag + ".txt";
            const std::filesystem::path dst = std::filesystem::path(DATA_DIR) / name;
            std::error_code ec;
            std::filesystem::create_directories(dst.parent_path(), ec);
            if (std::filesystem::exists(dst, ec)) {
                lvl = name;
            } else {
                std::ofstream f(dst, std::ios::binary | std::ios::trunc);
                f.write(g_csv.data(), (std::streamsize)g_csv.size());
                f.close();
                if (f) lvl = name;
                else std::filesystem::remove(dst, ec);
            }
        }
        snap += " level=" + lvl;
        writeResult(snap);

        bool shadowOn = false;
        for (const std::string& x : a)
            if (x == "--trigshadowlive") shadowOn = true;
        if (shadowOn) {
            std::string ss = "dpsolve: shadow snap";
            std::vector<const char*> shadowFiles = {"trigext.txt", "areatargets.txt", "stopdump.txt", "areaeffect.txt", "areaedit.txt", "levelstr.lvl", "multi.txt"};
            if (std::find(a.begin(), a.end(), std::string("--collevent")) != a.end()) shadowFiles.push_back("collblocks.txt");
            for (const char* f : shadowFiles) {
                const std::string n = snapFile((std::filesystem::path(DATA_DIR) / f).string());
                ss += std::string(" ") + std::string(f, std::strrchr(f, '.')) + "=" + (n.empty() ? "-" : n);
            }
            writeResult(ss);
        }
    }
}

inline long long g_rjAfterTick = -1;

inline bool g_rjTailJoined = false;
inline bool g_rjOldIsJoin = false;

inline bool g_rjKeepTarget = false;
inline std::string rejoinTracePath() { return std::string(DATA_DIR) + "/dp_rejoin.trace.csv"; }
inline std::vector<std::string> baseArgs(const std::string& out,
                                         double x0 = std::numeric_limits<double>::quiet_NaN()) {
    const bool tiered = g_capTier > 0;
    std::vector<std::string> a{"--out", out,
                               "--horizon", std::to_string(horizonFor(x0)),
                               "--cap", std::to_string(tiered ? kCapTiers[g_capTier - 1] : kCap),
                               "--shipyq", num(tiered ? kTierYq : kYq),
                               "--shipvq", num(tiered ? kTierVq : kVq),
                               "--threads", kThreads};

    if (tickrate::kTicksPerSecondI != tickrate::kDefaultTicksPerSecond) { a.push_back("--tickrate"); a.push_back(std::to_string(tickrate::kTicksPerSecondI)); }
    if (g_cfg.dpPhaseProf) a.push_back("--phaseprof");
    if (g_capEnvNow) a.push_back("--capenvelope");

    a.push_back("--groupfire");

    std::string search = g_cfg.dpSearch;
    if (search == "montecarlo" && g_cfg.coinRoute) {
        if (!g_searchNoted) {
            g_searchNoted = true;
            writeResult("search: warning - Monte Carlo cannot follow a coin route; the layer DP answers every call of this solve");
        }
        search = "dp";
    } else if (search != "dp" && !g_searchNoted) {
        g_searchNoted = true;
        writeResult("search: the calls of this solve are answered by " + search
                    + " (cfg dpsearch); a call it cannot follow is answered by the layer DP, and the solver says why on a `search:` line");
    }
    if (search != "dp") {
        a.push_back("--search");
        a.push_back(search);
    }

    if (g_cfg.dpCapLadder > 0 && !tiered && !g_wideNow) {
        a.push_back("--capladder");
        a.push_back(std::to_string(g_cfg.dpCapLadder));
        if (g_wallAgain) a.push_back("--wallagain");

    }

    std::error_code ec;
    if (!g_fixupPath.empty() && std::filesystem::exists(g_fixupPath, ec)) {
        a.push_back("--fixups");
        a.push_back(g_fixupPath);
    }

    for (const std::string& band : g_phantomBands) {
        a.push_back("--deadband");
        a.push_back(band);
    }

    if (g_cfg.humanVeto) {
        loadHumanVeto();
        for (const std::string& band : g_humanBands) {
            a.push_back("--deadband");
            a.push_back(band);
        }
        if (!g_humanBands.empty()) {
            ++humanveto::calls;
            writeResult("dpsolve:   [humanveto] " + std::to_string(g_humanBands.size()) + " box(es) in force for this call (call " + std::to_string(humanveto::calls) + ") - this run is not a cold result");
        }
    }

    if (g_cfg.glitchDeco) a.push_back("--glitchdeco");

    if (!g_waveRelaxed) {
        if (g_cfg.wavePulse > 1) {
            a.push_back("--wavepulse");
            a.push_back(std::to_string(g_cfg.wavePulse));
        }
    }

    if (g_cfg.dpHorizonGrow >= 100 && g_horizonFull >= g_cfg.dpHorizonGrowMin) a.push_back("--ladderovercapstop");

    if (g_cfg.waveTidy > 0.0) {
        a.push_back("--wavetidy");
        a.push_back(num(g_cfg.waveTidy));
    }
    if (g_cfg.waveToggle > 0) {
        a.push_back("--wavetoggle");
        a.push_back(std::to_string(g_cfg.waveToggle));
    }
    addWorldArgs(a);

    if (g_rjAfterTick >= 0
        && std::filesystem::exists(rejoinTracePath(), ec)) {
        a.push_back("--rejoinwatch");
        a.push_back(rejoinTracePath());
        a.push_back("--rejoinafter");
        a.push_back(std::to_string(g_rjAfterTick));
        a.push_back("--rejoinuse");
        if (g_cfg.dpRejoinFull) a.push_back("--rejoinfull");
    }

    if (g_cfg.coinRoute) a.push_back("--coins");

    if (g_cfg.coinRoute && !g_cfg.dpCoinWin.empty()) {
        a.push_back("--coinwin");
        a.push_back(g_cfg.dpCoinWin);
    }

    if (g_cfg.worldGates && !g_cfg.coinRoute) a.push_back("--worldgates");

    if (!g_skyBanKey.empty()) { a.push_back("--skyprune"); a.push_back("--partialphys"); }

    if (g_cfg.coinRoute || g_cfg.worldGates) {
        const std::string ip = std::string(DATA_DIR) + "/items.txt";
        if (std::filesystem::exists(ip, ec)) {
            a.push_back("--items");
            a.push_back(ip);
        }
    }
    if (g_cfg.coinRoute) {

        if (g_coinMarginNow > 0.0) {
            a.push_back("--coinmargin");
            a.push_back(num(g_coinMarginNow));
        }
    }

    if (g_cfg.dpInputGrid > 1) {
        a.push_back("--inputgrid");
        a.push_back(std::to_string(g_cfg.dpInputGrid));
    }
    for (const std::string& s : g_cfg.dpArgs) a.push_back(dpArgExpanded(s));

    if (g_capTier > 0 || g_coldRestarted) {
        bool grid = g_cfg.dpInputGrid > 1;
        for (const std::string& s : g_cfg.dpArgs) grid = grid || s == "--inputgrid";
        if (grid) {
            a.push_back("--gridmap");
            a.push_back("-1e9:1");
        }
    }

    return a;
}

inline int groundedOf(const AnchorRow& r) {
    const bool flying = (r.mode == 1 || r.mode == 3 || r.mode == 4);
    if (flying)
        return (r.onGround && r.onGround2 && std::fabs(r.vy) < 0.01f) ? 1 : 0;
    return (r.onGround || r.vy == 0.f) ? 1 : 0;
}

inline int groundedOf2(const AnchorRow& r) {
    if (!r.dual) return 0;
    const bool flying = (r.mode == 1 || r.mode == 3 || r.mode == 4);
    if (flying)
        return (r.g2 && r.g2b && std::fabs(r.v2) < 0.01f) ? 1 : 0;
    return (r.g2 || r.v2 == 0.f) ? 1 : 0;
}

constexpr int kRobotHoverTicks = 67;

inline int robotHoverLeft(long long t0) {
    const AnchorRow* cur = anchors::row(t0);
    if (!cur || cur->mode != 5 || cur->onGround) return 0;

    const float vp = cur->flip ? -cur->vy : cur->vy;
    if (vp < 0.f) return 0;
    long long j = t0;
    for (int i = 0; i <= kRobotHoverTicks; ++i) {
        const AnchorRow* prev = anchors::row(j - 1);
        if (!prev || prev->onGround || prev->vy != cur->vy) break;
        --j;
    }

    if (j == t0) {
        const AnchorRow* next = anchors::row(t0 + 1);
        const bool startsHere = next && !next->onGround && next->vy == cur->vy;
        return startsHere ? kRobotHoverTicks : 0;
    }
    const long long left = kRobotHoverTicks - (t0 - j);
    return left > 0 ? (int)left : 0;
}

inline int heldBefore(const std::vector<InputCmd>& plan, long long t0) {
    int held = 0;
    for (const InputCmd& c : plan) {
        if (c.step >= t0) break;
        if (!c.p2) held = c.down ? 1 : 0;
    }
    return held;
}

inline int maskBefore(const std::vector<InputCmd>& plan, long long t0) {
    int mask = 0;
    for (const InputCmd& c : plan) {
        if (c.step >= t0) break;
        const int bit = c.p2 ? 2 : 1;
        mask = c.down ? (mask | bit) : (mask & ~bit);
    }
    return mask;
}

inline int swingPendingAt(const std::vector<InputCmd>& plan, long long t0) {
    int prev = 0, last = 0;
    long long lastStep = -1;
    for (const InputCmd& c : plan) {
        if (c.step >= t0) break;
        if (c.p2) continue;
        prev = last;
        last = c.down ? 1 : 0;
        lastStep = c.step;
    }
    return (lastStep == t0 - 1 && last == 1 && prev == 0) ? 1 : 0;
}

inline void addStartGmod(std::vector<std::string>& a, const AnchorRow* r) {
    if (!r || !r->valid) return;
    a.push_back("--startgmod");
    a.push_back(num(r->gmod));

    if (r->xmax > r->x + 0.5f) {
        a.push_back("--startxhi");
        a.push_back(num(r->xmax));
    }
}

inline void addStartRev(std::vector<std::string>& a, const AnchorRow* r) {
    if (!r || !r->valid || (r->revOff == 0.f && r->revCarry == 0.f)) return;
    a.push_back("--startrev");
    a.push_back(num(r->revOff) + "," + num(r->revCarry));
}

inline void addStartP2dx(std::vector<std::string>& a, const AnchorRow* r) {
    if (!r || !r->dual) return;
    const float d = r->x2 - r->x;
    if (std::fabs(d) <= 0.01f) return;
    a.push_back("--startp2dx");
    a.push_back(num(d));
}

inline int robotHoverLeft2(long long t0) {
    const AnchorRow* cur = anchors::row(t0);
    if (!cur || !cur->dual || cur->m2 != 5 || cur->g2) return 0;
    const float vp = cur->f2 ? -cur->v2 : cur->v2;
    if (vp < 0.f) return 0;
    long long j = t0;
    for (int i = 0; i <= kRobotHoverTicks; ++i) {
        const AnchorRow* prev = anchors::row(j - 1);
        if (!prev || !prev->dual || prev->m2 != 5 || prev->g2 || prev->v2 != cur->v2) break;
        --j;
    }
    if (j == t0) {
        const AnchorRow* next = anchors::row(t0 + 1);
        return (next && next->dual && next->m2 == 5 && !next->g2 && next->v2 == cur->v2) ? kRobotHoverTicks : 0;
    }
    const long long left = kRobotHoverTicks - (t0 - j);
    return left > 0 ? (int)left : 0;
}

inline void addStartRHover2(std::vector<std::string>& a, long long t0) {
    if (!g_cfg.histSeed2) return;
    const int h = robotHoverLeft2(t0);
    if (h > 0) { a.push_back("--startrhover2"); a.push_back(std::to_string(h)); }
}

inline void addStartP2left(std::vector<std::string>& a, const AnchorRow* r, const AnchorRow* prev) {
    if (!r || !r->dual || !prev || !prev->valid || !prev->dual) return;
    if (r->x2 - prev->x2 < -0.5f) { a.push_back("--startp2left"); a.push_back("1"); }
}

inline void addStartAct2(std::vector<std::string>& a, const AnchorRow* r, const std::vector<InputCmd>& plan, long long t0) {
    if (!r || !r->dual || !solver::g_levelTwoPlayer) return;
    int held = 0;
    for (const InputCmd& c : plan) {
        if ((long long)c.step >= t0) break;
        if (c.p2) held = c.down ? 1 : 0;
    }
    a.push_back("--startact2");
    a.push_back(std::to_string(held));
}

inline std::string startArg(long long t0, const AnchorRow& r, int held, int swingPending = 0) {

    int gf = r.gframe, rv = 0, flip = r.flip;
    if (gf == 2) {
        gf = 0;
        rv = 1;

        if (g_cfg.anchorFrame2Dir)
            if (const AnchorRow* prev = anchors::row(t0 - 1))
                if ((double)r.x - (double)prev->x > 1e-6) rv = 0;
    }
    else if (gf == 3) { flip = 1 - flip; }

    if (rv == 0 && !(g_cfg.anchorFrame2Dir && r.gframe == 2)) {
        const AnchorRow* prev = anchors::row(t0 - 1);
        if (prev) {
            const double d = (r.gframe % 2 == 1) ? (r.y - prev->y) : (r.x - prev->x);
            const double fwd = (r.gframe == 0 || r.gframe == 3) ? 1.0 : -1.0;
            if (d * fwd < -1e-6) rv = 1;
        }
    }
    std::string s = std::to_string(t0);
    s += "," + num(r.x) + "," + num(r.y) + "," + num(r.vy);
    s += "," + std::to_string(r.mode) + "," + std::to_string(groundedOf(r));
    s += "," + std::to_string(held) + "," + std::to_string(flip)
       + "," + std::to_string(r.mini) + "," + std::to_string(r.dual);
    s += "," + num(r.y2) + "," + num(r.v2) + "," + std::to_string(r.f2)
       + "," + std::to_string(groundedOf2(r)) + "," + num(r.speed);

    const int hover = r.dashing ? 0
                    : (r.mode == 7 && swingPending) ? 1 : robotHoverLeft(t0);
    s += "," + std::to_string(hover) + "," + std::to_string(r.dashing)
       + "," + num(r.dashSlope);
    s += "," + std::to_string(r.snapUid) + "," + num(r.snapDist);
    s += "," + std::to_string(gf) + "," + std::to_string(rv);

    int rotNeg = 0;
    if (const AnchorRow* prev = anchors::row(t0 - 1))
        if (r.rot - prev->rot < 0.f) rotNeg = 1;
    s += "," + num(r.rot) + "," + std::to_string(rotNeg);

    s += "," + std::to_string(r.boost);

    s += "," + std::to_string(r.m2) + "," + std::to_string(r.mini2);

    {
        double step = 0.0;
        if (const AnchorRow* prev = anchors::row(t0 - 1))
            step = std::fabs(std::remainder((double)r.rot - (double)prev->rot, 360.0));

        int flipT = -1;
        if (r.gframe == 0) {
            for (int k = 0; k < 24; ++k) {
                const AnchorRow* p = anchors::row(t0 - k - 1);
                if (!p || !p->valid) break;
                if (p->flip != r.flip) { flipT = k; break; }
            }
        }
        s += "," + std::to_string(flipT) + ",-1," + num(step);
    }

    if (r.dual) {
        double d2 = 0.0;
        if (const AnchorRow* prev = anchors::row(t0 - 1))
            if (prev->dual) d2 = std::remainder((double)r.rot2 - (double)prev->rot2, 360.0);
        s += "," + num(r.rot2) + "," + std::to_string(d2 < 0.0 ? 1 : 0) + "," + num(std::fabs(d2));
    }
    return s;
}

inline std::string anchorPayload(long long t0) {
    std::string body;
    for (const auto& kv : anchors::seeds().touch) {
        if (kv.second > t0) continue;
        if (!body.empty()) body += ",";
        body += std::to_string(kv.first) + ":" + std::to_string(kv.second);
    }
    if (body.empty()) return std::string();
    return "owns=touch;touch=" + body;
}

inline std::string portalPayload(long long t0) {
    auto spent = [&](const std::unordered_map<int, int>& seeds) {
        std::vector<int> uids;
        for (const auto& kv : seeds)
            if (kv.second < t0) uids.push_back(kv.first);
        std::sort(uids.begin(), uids.end());
        std::string out;
        for (const int u : uids) out += (out.empty() ? "" : ",") + std::to_string(u);
        return out;
    };
    const std::string p1 = spent(anchors::seeds().portal);
    const std::string p2 = spent(anchors::seeds().portal2);
    if (p1.empty() && p2.empty()) return std::string();
    return "owns=portal;portal=" + p1 + ";portal2=" + p2;
}

inline long long dashAgeAt(long long t0) {
    const AnchorRow* r = anchors::row(t0);
    if (!r || !r->valid || !r->dashing) return -1;
    long long age = 0;
    for (long long t = t0 - 1; t >= 0; --t, ++age) {
        const AnchorRow* q = anchors::row(t);
        if (!q || !q->valid || !q->dashing) break;
    }
    return age;
}

inline std::string histSlope2Words(const AnchorRow& r, long long t0) {
    long long age = -1;
    int landed = -1;
    if (r.onSlope2 > 0) {
        const double rs = r.totalTime2 - r.slopeStart2;
        age = std::clamp<long long>(std::llround(rs * tickrate::kTicksPerSecond), 0, 255);
        landed = 0;
        for (long long t = t0; t >= 0; --t) {
            const AnchorRow* q = anchors::row(t);
            if (!q || q->onSlope2 <= 0 || q->slopeStart2 != r.slopeStart2) break;
            if (groundedOf2(*q)) { landed = 1; break; }
        }
    }
    return ",slopeOn2:" + std::to_string(r.onSlope2)
         + ",slopeUnder2:" + std::to_string(r.slopeUnder2)
         + ",slopeUid2:" + std::to_string(r.slopeUid2)
         + ",slopeAge2:" + std::to_string(age)
         + ",slopeLanded2:" + std::to_string(landed);
}
inline std::string histPayload(long long t0) {
    const AnchorRow* r = anchors::row(t0);
    if (!r || !r->valid) return std::string();
    const int ps = (r->b985 && !r->b986) ? 1 : 0;
    const int ps2 = (r->b985_2 > 0 && r->b986_2 == 0) ? 1 : 0;

    const double since = r->totalTime - r->spiderStamp;
    const long long age = (since >= 0.0) ? std::llround(since * tickrate::kTicksPerSecond) : -1;
    std::string s = std::string("owns=hist;hist=") + (g_cfg.histRide ? (g_cfg.histSeed2 ? (g_cfg.histSlope2 ? (g_cfg.histCtrl ? (g_cfg.histRng ? "13|25" : "12|24") : "11|22") : "10|17") : g_cfg.histBall728 ? "7|14" : "6|13") : "3|4")
         + "|pressSpent:" + std::to_string(ps)
         + ",pressSpent2:" + std::to_string(ps2)
         + ",freeMode:" + std::to_string(r->freeMode)
         + ",spiderJumpT:" + std::to_string(std::min<long long>(age, 255));
    if (!g_cfg.histRide) return s;
    long long slopeAge = -1;
    int landed = -1;
    if (r->onSlope) {
        const double rs = r->totalTime - r->slopeStart;
        slopeAge = std::clamp<long long>(std::llround(rs * tickrate::kTicksPerSecond), 0, 255);

        landed = 0;
        for (long long t = t0; t >= 0; --t) {
            const AnchorRow* q = anchors::row(t);
            if (!q || !q->onSlope || q->slopeStart != r->slopeStart) break;
            if (groundedOf(*q)) { landed = 1; break; }
        }
    }
    return s + ",slopeOn:" + std::to_string(r->onSlope)
         + ",slopeUnder:" + std::to_string(r->slopeUnder)
         + ",slopeUid:" + std::to_string(r->slopeUid)
         + ",slopeAge:" + std::to_string(slopeAge)
         + ",slopeLanded:" + std::to_string(landed)
         + ",dashing2:" + std::to_string(r->dashing2)
         + ",dashRing2:" + std::to_string(r->dashRing2)
         + ",jumpBuf:" + std::to_string(r->b985)
         + ",jumpBuf2:" + std::to_string(r->b985_2)

         + (g_cfg.histBall728 ? ",ball728:" + std::to_string(r->ball728) : g_cfg.histSeed2 ? std::string(",ball728:-1") : std::string())

         + (g_cfg.histSeed2 ? ",spin:" + std::to_string(r->spinMilli) : std::string())

         + (g_cfg.histSeed2 ? ",dashAge:" + std::to_string(dashAgeAt(t0)) : std::string())

         + (g_cfg.histSeed2 ? ",gmod2:" + std::to_string(r->gmod2Milli) : std::string())

         + (g_cfg.histSeed2 && g_cfg.histSlope2 ? histSlope2Words(*r, t0) : std::string())

         + (g_cfg.histSeed2 && g_cfg.histSlope2 && g_cfg.histCtrl ? ",ctrlOff:" + std::to_string(r->ctrlOff) + ",ctrlOff2:" + std::to_string(r->ctrlOff2) : std::string())

         + (g_cfg.histSeed2 && g_cfg.histSlope2 && g_cfg.histCtrl && g_cfg.histRng ? ",rng:" + std::to_string(r->rng32) : std::string());
}

inline int edgeAgeAt(long long t0) {
    const std::vector<InputCmd>& p = g_flownPlan.empty() ? g_plan : g_flownPlan;
    bool down = false;
    long long lastEdge = -1;
    for (const InputCmd& c : p) {
        if (c.step >= t0) break;
        if (c.p2) continue;
        if (c.down != down) { down = c.down; lastEdge = c.step; }
    }
    return lastEdge < 0 ? -1 : (int)std::max<long long>(0, t0 - lastEdge - 1);
}

inline std::string everPayload(long long t0) {
    const AnchorRow* r = anchors::row(t0);
    if (!r || !r->valid || r->everN < 0) return std::string();
    const std::vector<int>& log = anchors::g_src == &anchors::g_live ? anchors::g_everLive : anchors::g_src == &anchors::g_deepest ? anchors::g_everDeepest : anchors::g_everDead;
    const size_t n = std::min<size_t>((size_t)r->everN, log.size());
    std::string a, b;
    for (size_t i = 0; i < n; ++i) {
        if (log[i] >= 0) a += (a.empty() ? "" : ",") + std::to_string(log[i]);
        else b += (b.empty() ? "" : ",") + std::to_string(-(log[i] + 1));
    }
    return "owns=ever;ever=" + (a.empty() ? std::string("-1") : a) + ";ever2=" + (b.empty() ? std::string("-1") : b);
}

inline std::string anchorPayloadAll(long long t0) {
    std::string out;
    auto add = [&](const std::string& s) {
        if (s.empty()) return;
        out += (out.empty() ? "" : ";") + s;
    };
    add(g_cfg.touchPayload ? anchorPayload(t0) : std::string());
    add(g_cfg.portalPayload ? portalPayload(t0) : std::string());
    add(histPayload(t0));
    if (g_cfg.everPayload) {

        const std::string ev = everPayload(t0);
        if (!ev.empty() && out.size() + ev.size() > 24000) writeResult("everpayload: " + std::to_string(ev.size()) + " + " + std::to_string(out.size()) + " characters over 24,000 at tick " + std::to_string(t0) + ": not sent (dp guesses the gate's once-objects)");
        else add(ev);
    }
    return out;
}

inline void payloadAtDump() {
    std::ofstream f(std::string(DATA_DIR) + "/payloadat.txt", std::ios::trunc);

    const std::vector<AnchorRow>* const savedSrc = anchors::g_src;
    anchors::g_src = &anchors::g_live;
    struct Restore { const std::vector<AnchorRow>* s; ~Restore() { anchors::g_src = s; } } restore{savedSrc};
    for (long long t = g_cfg.payloadAtT0; t <= g_cfg.payloadAtT1; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r || !r->valid) { f << "t=" << t << " no row\n"; continue; }
        std::vector<std::string> a;
        addStartP2left(a, r, anchors::row(t - 1));
        addStartRHover2(a, t);
        std::string extra;
        for (const std::string& x : a) extra += " " + x;
        f << "t=" << t << " start=" << startArg(t, *r, heldBefore(g_plan, t)) << " payload=" << anchorPayloadAll(t) << " histseed2=" << (g_cfg.histSeed2 ? 1 : 0) << " args:" << extra << "\n";
    }
}

inline const bool g_payloadAtInit = (g_payloadAtHook = &payloadAtDump, true);

constexpr long long kFixupWindow = 400;

constexpr double kDivergeEps = 0.3;

constexpr double kNoopEps = 0.05;

constexpr double kForkX = 5.0;
inline bool g_fixupVerdictOnly = false;
constexpr int kFixupPasses = 4;

constexpr int kFixupCap = 2000;

inline std::string g_fixupNoopPath;
inline int g_fixupCount = 0;
inline int g_fixupNoop = 0;

inline long long g_modeMismatchT = -1;
inline int g_modeMismatchGd = -1;

struct TraceRow {
    bool valid = false;
    double x = 0, y = 0, vy = 0, y2 = 0, vy2 = 0;
    int mode = 0, grounded = 0, dual = 0, act = -1;

    int flip = -1, mini = -1;

    double dx = 0.0, slopem = 0.0, bandf = 0.0, bandc = 0.0;
    int onslope = -1, slopet = -1, nearorb = -1;
    std::string clamp, clampuid;

    int frame = -1;

    int fxblk = -1;

    int act2 = -1;

    bool classOk = false;
};

inline std::string g_traceClassMissing;

inline bool loadTrace(const std::string& path, std::map<long long, TraceRow>& out) {
    std::ifstream f(path);
    if (!f) return false;
    out.clear();
    auto split = [](const std::string& s) {
        std::vector<std::string> v;
        size_t p = 0;
        while (true) {
            size_t q = s.find(',', p);
            v.push_back(s.substr(p, q == std::string::npos ? q : q - p));
            if (q == std::string::npos) break;
            p = q + 1;
        }
        return v;
    };
    std::string line;
    if (!std::getline(f, line)) return false;
    if (!line.empty() && (unsigned char)line[0] == 0xEF) line.erase(0, 3);
    std::map<std::string, size_t> col;
    {
        const std::vector<std::string> h = split(line);
        for (size_t i = 0; i < h.size(); ++i) col[h[i]] = i;
    }

    static const char* kRepair[] = {
        "tick", "x", "y", "vy", "mode", "grounded", "dual", "y2", "vy2", "act",
    };
    static const char* kClass[] = {
        "flip", "mini", "dx", "onslope", "slopem", "slopet", "nearorb",
        "clamp", "clampuid", "bandf", "bandc",
    };
    std::string missing;
    for (const char* n : kRepair)
        if (!col.count(n)) missing += (missing.empty() ? "" : ",") + std::string(n);
    if (!missing.empty()) {
        char msg[320];
        snprintf(msg, sizeof(msg),
                 "dpsolve:   [fixup] REFUSED %s - the trace has %zu columns and is "
                 "missing what a RECORD needs: %s.",
                 path.c_str(), col.size(), missing.c_str());
        writeResult(msg);
        return false;
    }
    g_traceClassMissing.clear();
    for (const char* n : kClass)
        if (!col.count(n))
            g_traceClassMissing += (g_traceClassMissing.empty() ? "" : ",")
                                   + std::string(n);
    if (!g_traceClassMissing.empty()) {

        char msg[320];
        snprintf(msg, sizeof(msg),
                 "dpsolve:   [fixup] %s cannot be classified - missing: %s. "
                 "Repair continues; the family is reported as unavailable.",
                 path.c_str(), g_traceClassMissing.c_str());
        writeResult(msg);
    }

    size_t maxRepair = 0, maxClass = 0;
    for (const char* n : kRepair) {
        auto it = col.find(n);
        if (it != col.end()) maxRepair = std::max(maxRepair, it->second);
    }
    for (const char* n : kClass) {
        auto it = col.find(n);
        if (it != col.end()) maxClass = std::max(maxClass, it->second);
    }

    auto num = [&](const std::vector<std::string>& c, const char* n,
                   double def = 0.0) {
        auto it = col.find(n);
        if (it == col.end() || it->second >= c.size()) return def;
        return std::atof(c[it->second].c_str());
    };
    auto integer = [&](const std::vector<std::string>& c, const char* n,
                       int def = 0) {
        auto it = col.find(n);
        if (it == col.end() || it->second >= c.size()) return def;
        return std::atoi(c[it->second].c_str());
    };
    auto text = [&](const std::vector<std::string>& c, const char* n) {
        auto it = col.find(n);
        if (it == col.end() || it->second >= c.size()) return std::string();
        return c[it->second];
    };
    while (std::getline(f, line)) {
        if (line.empty() || !isdigit((unsigned char)line[0])) continue;
        const std::vector<std::string> c = split(line);

        if (c.size() <= maxRepair) continue;
        TraceRow r;
        r.valid = true;
        r.classOk = (c.size() > maxClass);
        const long long t = (long long)num(c, "tick");
        r.x = num(c, "x");
        r.y = num(c, "y");
        r.vy = num(c, "vy");
        r.mode = integer(c, "mode");
        r.grounded = integer(c, "grounded");
        r.dual = integer(c, "dual");
        r.y2 = num(c, "y2");
        r.vy2 = num(c, "vy2");
        const std::string a = text(c, "act");
        r.act = (a == "0" || a == "1") ? std::atoi(a.c_str()) : -1;

        r.mini = integer(c, "mini", -1);
        r.flip = integer(c, "flip", -1);

        r.dx = num(c, "dx");
        r.onslope = integer(c, "onslope");
        r.slopem = num(c, "slopem");
        r.slopet = integer(c, "slopet");
        r.nearorb = integer(c, "nearorb");
        r.clamp = text(c, "clamp");
        r.clampuid = text(c, "clampuid");
        r.frame = integer(c, "frame", -1);
        r.fxblk = integer(c, "fxblk", -1);
        r.act2 = integer(c, "act2", -1);
        r.bandf = num(c, "bandf");
        r.bandc = num(c, "bandc");
        out[t] = r;
    }
    return !out.empty();
}

struct FixupKey {
    double x = 0, y = 0, vy = 0, y2 = 0, vy2 = 0;
    int in = 0, mode = 0, mini = 0, flip = 0, g = 0, kill = 0, dual = 0;
    int in2 = -1;
};

inline bool parseFixupKey(const std::string& line, FixupKey& k,
                          double* dyOut = nullptr, double* dvOut = nullptr) {
    double dy, dvy;
    int g2;
    if (std::sscanf(line.c_str(),
                    "x=%lf,in=%d,mode=%d,mini=%d,flip=%d,g=%d,"
                    "y=%lf,vy=%lf,dy=%lf,dvy=%lf,g2=%d,kill=%d",
                    &k.x, &k.in, &k.mode, &k.mini, &k.flip, &k.g, &k.y, &k.vy,
                    &dy, &dvy, &g2, &k.kill) < 12)
        return false;
    if (dyOut) *dyOut = dy;
    if (dvOut) *dvOut = dvy;
    const size_t p = line.find(",dual2=");
    if (p != std::string::npos) {
        double d1, d2;
        int gg;
        if (std::sscanf(line.c_str() + p, ",dual2=%lf,%lf,%lf,%lf,%d",
                        &k.y2, &k.vy2, &d1, &d2, &gg) == 5)
            k.dual = 1;
    }
    const size_t q = line.find(",in2=");
    if (q != std::string::npos) {
        int v = -1;
        if (std::sscanf(line.c_str() + q, ",in2=%d", &v) == 1 && (v == 0 || v == 1)) k.in2 = v;
    }
    return true;
}

inline bool sameTransition(const FixupKey& a, const FixupKey& b) {
    if (a.in != b.in || a.kill != b.kill || a.mode != b.mode || a.mini != b.mini
        || a.flip != b.flip || a.g != b.g || a.dual != b.dual)
        return false;
    if (a.in2 >= 0 && b.in2 >= 0 && a.in2 != b.in2) return false;
    if (std::fabs(a.x - b.x) > 1.2 || std::fabs(a.y - b.y) > 4.0
        || std::fabs(a.vy - b.vy) > 1.0)
        return false;
    if (a.dual && (std::fabs(a.y2 - b.y2) > 4.0 || std::fabs(a.vy2 - b.vy2) > 1.0))
        return false;
    return true;
}

inline bool fixupOnFile(const std::string& path, const FixupKey& k,
                        double dyG, double dvG) {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        FixupKey o;
        double dy = 0, dvy = 0;
        if (parseFixupKey(line, o, &dy, &dvy) && sameTransition(o, k)
            && std::fabs(dy - dyG) < 0.2 && std::fabs(dvy - dvG) < 0.2)
            return true;
    }
    return false;
}

enum FixupWrite {
    FixupReal,
    FixupMark,
    FixupCapped,
    FixupNoTrace,
    FixupNoRow,
    FixupHalfPair,
    FixupNoInput,
    FixupOnFile,
    FixupIoError,

    FixupBlockedDyn,
};
inline const char* fixupWhy(int w) {
    switch (w) {

        case FixupReal:     return "it went on file";
        case FixupMark:     return "it was already right, so only a mark went on file";
        case FixupCapped:   return "the record budget is spent";
        case FixupNoTrace:  return "the resim has no row for one side of it";
        case FixupNoRow:    return "the game's recording has no row for one side of it";
        case FixupHalfPair: return "a dual with only one body observed";
        case FixupNoInput:  return "the resim did not record the input";
        case FixupOnFile:   return "a record already covers this state";
        case FixupBlockedDyn:
            return "a record matches but the solver applies none next to moving geometry";
        default:            return "it could not be written";
    }
}

inline bool fixKillWorldOn() {
    bool on = false;
    for (const std::string& a : g_cfg.dpArgs) {
        if (a == "--fixkillworld") on = true;
        else if (a == "--no-fixkillworld") on = false;
    }
    return on;
}
inline int writeFixup(long long t, int kill, const std::map<long long, TraceRow>& m,
                      bool revive = false, bool sameDeath = false) {
    if (g_fixupCount >= kFixupCap) return FixupCapped;
    auto mPrev = m.find(t - 1), mCur = m.find(t);
    if (mPrev == m.end() || mCur == m.end()) return FixupNoTrace;
    const AnchorRow* gPrev = anchors::row(t - 1);
    const AnchorRow* gCur = anchors::row(t);

    if (!gPrev || (!gCur && kill == 0)) return FixupNoRow;

    const bool dual = (mPrev->second.dual != 0);
    if (dual && !(gPrev->dual && mCur->second.dual && (!gCur || gCur->dual))) return FixupHalfPair;
    const int act = mCur->second.act;
    if (act < 0) return FixupNoInput;

    const double dyG = gCur ? gCur->y - gPrev->y : 0.0;
    const double dvG = gCur ? gCur->vy - gPrev->vy : 0.0;

    const bool flying = (mPrev->second.mode == 1 || mPrev->second.mode == 3
                         || mPrev->second.mode == 4);
    const int g2 = (flying || !gCur) ? 255 : (gCur->onGround ? 1 : 0);

    const double eDy = dyG - (mCur->second.y - mPrev->second.y);
    const double eDvy = dvG - (mCur->second.vy - mPrev->second.vy);

    const double eDy2 = dual ? (gCur ? gCur->y2 - gPrev->y2 : 0.0)
                                   - (mCur->second.y2 - mPrev->second.y2) : 0.0;
    const double eDvy2 = dual ? (gCur ? gCur->v2 - gPrev->v2 : 0.0)
                                   - (mCur->second.vy2 - mPrev->second.vy2) : 0.0;
    const bool noop = (kill == 0 && !revive && std::fabs(eDy) < kNoopEps
                       && std::fabs(eDvy) < kNoopEps
                       && std::fabs(eDy2) < kNoopEps
                       && std::fabs(eDvy2) < kNoopEps);

    const int keyFlip = mPrev->second.flip >= 0 ? mPrev->second.flip : gPrev->flip;
    const int keyMini = mPrev->second.mini >= 0 ? mPrev->second.mini : gPrev->mini;
    FixupKey key;
    key.x = mPrev->second.x;
    key.y = mPrev->second.y;
    key.vy = mPrev->second.vy;
    key.in = act;
    key.mode = mPrev->second.mode;
    key.mini = keyMini;
    key.flip = keyFlip;
    key.g = mPrev->second.grounded;
    key.kill = kill;
    key.dual = dual ? 1 : 0;
    key.y2 = mPrev->second.y2;
    key.vy2 = mPrev->second.vy2;
    key.in2 = (dual && solver::g_levelTwoPlayer && mCur->second.act2 >= 0) ? mCur->second.act2 : -1;

    if (fixupOnFile(g_fixupPath, key, dyG, dvG)
        || (!revive && fixupOnFile(g_fixupNoopPath, key, dyG, dvG)))
        return mCur->second.fxblk >= 0 ? FixupBlockedDyn : FixupOnFile;
    char dual2[160] = "";
    if (dual) {

        int n2 = snprintf(dual2, sizeof(dual2), ",dual2=%.4f,%.4f,%.4f,%.4f,%d",
                          mPrev->second.y2, mPrev->second.vy2,
                          gCur ? gCur->y2 - gPrev->y2 : 0.0, gCur ? gCur->v2 - gPrev->v2 : 0.0,
                          (flying || !gCur) ? 255 : (gCur->g2 ? 1 : 0));

        if (key.in2 >= 0 && n2 > 0 && n2 < (int)sizeof(dual2) - 12) snprintf(dual2 + n2, sizeof(dual2) - (size_t)n2, ",in2=%d", key.in2);
    }

    char killer[32] = "";
    if (kill && fixKillWorldOn() && solver::g_killUid >= 0 && std::llabs(solver::g_killTick - t) <= 1)
        snprintf(killer, sizeof(killer), ",kuid=%d", solver::g_killUid);
    char line[700];
    snprintf(line, sizeof(line),
             "x=%.4f,in=%d,mode=%d,mini=%d,flip=%d,g=%d,y=%.4f,vy=%.4f,"
             "dy=%.4f,dvy=%.4f,g2=%d,kill=%d,edy=%.4f,edvy=%.4f%s%s",
             mPrev->second.x, act, mPrev->second.mode, keyMini, keyFlip,
             mPrev->second.grounded, mPrev->second.y, mPrev->second.vy,
             dyG, dvG, g2, kill, eDy, eDvy, dual2, killer);
    {
        std::ofstream f(noop ? g_fixupNoopPath : g_fixupPath, std::ios::app);
        if (!f) return FixupIoError;
        f << line << "\n";
    }

    char b[800];

    char e2[48] = "";

    if (dual) snprintf(e2, sizeof(e2), " edy2=%.3f edvy2=%.3f", eDy2, eDvy2);
    if (noop) {
        ++g_fixupNoop;
        snprintf(b, sizeof(b), "dpsolve:   [fixup] t=%lld already right (edy=%.3f edvy=%.3f%s) "
                 "- marked only (%d)", t, eDy, eDvy, e2, g_fixupNoop);
    } else {
        ++g_fixupCount;

        itermap::addFixup(g_iter, t, (float)mPrev->second.x, (float)mPrev->second.y, kill != 0,
                          sameDeath);

        char gd[192] = "";
        snprintf(gd, sizeof(gd), " gdg=%d gdm=%d gdgo=%d gdmo=%d"
                 " gdsnap=%d gdsnapd=%.2f mframe=%d gdframe=%d gdslp=%d/%d/%d",
                 gPrev->onGround, gPrev->mode,
                 gCur ? gCur->onGround : -1, gCur ? gCur->mode : -1,
                 gCur ? gCur->snapUid : -1, gCur ? gCur->snapDist : 0.f,
                 mPrev->second.frame, gPrev->gframe,
                 gPrev->onSlope, gCur ? gCur->onSlope : -1, gCur ? gCur->slopeUid : -1);

        char md[224] = "";
        const bool rowsClassifiable =
            mPrev->second.classOk && (mCur == m.end() || mCur->second.classOk);
        if (!g_traceClassMissing.empty() || !rowsClassifiable) {

            snprintf(md, sizeof(md), " mfam=unavailable(%s)",
                     !g_traceClassMissing.empty() ? g_traceClassMissing.c_str()
                                                  : "row short of them");
        } else {
            const TraceRow& p = mPrev->second;
            const TraceRow* nx = (mCur != m.end()) ? &mCur->second : nullptr;

            snprintf(md, sizeof(md),
                     " mg=%d my=%.3f mmini=%d mdx=%.4f mslope=%d/%.4f/%d"
                     " mclamp=%s mcuid=%s morb=%d mband=%.3f/%.3f",
                     p.grounded, p.y, p.mini, p.dx, p.onslope, p.slopem, p.slopet,
                     nx && !nx->clamp.empty() ? nx->clamp.c_str() : "-",
                     nx && !nx->clampuid.empty() ? nx->clampuid.c_str() : "-",
                     nx ? nx->nearorb : -1, p.bandf, p.bandc);
        }
        snprintf(b, sizeof(b), "dpsolve:   [fixup] t=%lld x=%.1f mode=%d in=%d "
                 "dy=%.3f dvy=%.3f kill=%d edy=%.3f edvy=%.3f%s%s%s%s%s (%d total)",
                 t, mPrev->second.x, mPrev->second.mode, act, dyG, dvG, kill,
                 eDy, eDvy, e2, gd, md, revive ? " revive" : "",
                 sameDeath ? " same-death" : "", g_fixupCount);

        if (gPrev && mPrev->second.mode != gPrev->mode && (g_modeMismatchT < 0 || t < g_modeMismatchT)) {
            g_modeMismatchT = t;
            g_modeMismatchGd = gPrev->mode;
        }
    }
    writeResult(b);

    const bool physAgrees =
        std::fabs(eDy) < kNoopEps && std::fabs(eDvy) < kNoopEps
        && (!dual || (std::fabs(eDy2) < kNoopEps && std::fabs(eDvy2) < kNoopEps));

    if (!noop && kill != 0 && physAgrees && g_lastTailSolved && !g_phantomLifted
        && g_killVetoIter != g_iter && !g_ckInner) {
        g_killVetoIter = g_iter;
        const long long site = (long long)std::floor((double)g_lastDeathX / 8.0);
        const int n = ++g_phantomHits[site];
        char kb[224];
        snprintf(kb, sizeof(kb), "dpsolve:   [veto] t=%lld is kill-only (the "
                 "physics agrees) - counting it twice at x=%.0f (%d/%d)",
                 t, (double)g_lastDeathX, n, kPhantomAfter);
        writeResult(kb);
    }
    return noop ? FixupMark : FixupReal;
}

inline long long g_verifyDivT = -1;
inline void autoNoteRecord(long long t, long long deathTick) {
    if (g_verifyDivT < 0 || t < g_verifyDivT) g_verifyDivT = t;
    ++g_autoRecNow;
    if (deathAtWall(deathTick, "autoNoteRecord")
        && (g_autoHead < 0 || t < g_autoHead))
        g_autoHead = t;
}

inline void keepRecorderInputs(const std::vector<std::string>& a, long long t0, long long deathTick) {
    std::error_code ec;
    const std::string dir = std::string(DATA_DIR) + "/";
    std::string planSig = "-", bandSig = "-", bandCopy = "-", groupsLine;
    std::string fixSig = "-", fixCopy = "-";
    int k = 0;
    for (size_t i = 0; i + 1 < a.size(); ++i) {
        if (a[i] == "--replay") {
            planSig = fileSig(a[i + 1]);
        } else if (a[i] == "--fixups") {

            fixSig = fileSig(a[i + 1]);
            char fp[256];
            snprintf(fp, sizeof(fp), "dp_fixin_fixups_it%d_t%lld.txt", g_iter, deathTick);
            std::filesystem::copy_file(a[i + 1], dir + fp,
                                       std::filesystem::copy_options::overwrite_existing, ec);
            fixCopy = ec ? std::string("copy-failed") : std::string(fp);
        } else if (a[i] == "--bandtrack") {
            bandSig = fileSig(a[i + 1]);
            char bp[256];
            snprintf(bp, sizeof(bp), "dp_fixin_band_it%d_t%lld.txt", g_iter, deathTick);
            std::filesystem::copy_file(a[i + 1], dir + bp,
                                       std::filesystem::copy_options::overwrite_existing, ec);
            bandCopy = ec ? std::string("copy-failed") : std::string(bp);
        } else if (a[i] == "--groups") {
            const std::string gs = fileSig(a[i + 1]);
            char gp[256];
            snprintf(gp, sizeof(gp), "dp_fixin_groups_it%d_t%lld_%d.txt", g_iter, deathTick, k);
            const std::string copy = trailGroupsKeep(g_iter, a[i + 1], gs, gp);
            groupsLine += (groupsLine.empty() ? "" : ";") + gs + "=" + copy;
            ++k;
        }
    }
    char mp[256];
    snprintf(mp, sizeof(mp), "dp_attempt_it%d_t%lld.txt", g_iter, deathTick);
    char solveBand[256];
    snprintf(solveBand, sizeof(solveBand), "%sdp_band_it%d_t%lld.txt", dir.c_str(), g_iter, deathTick);
    {
        std::ofstream mf(dir + mp, std::ios::trunc);
        mf << "iteration " << g_iter << "\n"
           << "death_tick " << deathTick << "\n"
           << "plan " << planSig << "\n"
           << "solve_band " << fileSig(solveBand) << "\n"
           << "solve_groups " << (g_solveGroupsSig.empty() ? "-" : g_solveGroupsSig) << "\n"
           << "fixup_band " << bandSig << " " << bandCopy << "\n"
           << "fixup_groups " << (groupsLine.empty() ? "-" : groupsLine) << "\n"
           << "fixup_records " << fixSig << " " << fixCopy << "\n"
           << "coverage " << t0 << " " << deathTick << "\n";
    }
    char b[384];
    snprintf(b, sizeof(b), "dpsolve:   [fixin] it=%d band=%s groups=%s fixups=%s coverage=%lld..%lld",
             g_iter, bandSig.c_str(), groupsLine.empty() ? "-" : groupsLine.c_str(),
             fixSig.c_str(), t0, deathTick);
    writeResult(b);

    trailGroupsPrune();
    snprintf(b, sizeof(b), "dpsolve:   [trail] it=%d groups copies on file %zu, removed so far %lld (%.1f MB)",
             g_iter, g_trailGroupsBySig.size(), g_trailGroupsRemoved, (double)g_trailGroupsRemovedBytes / (1024.0 * 1024.0));
    writeResult(b);
}

inline std::vector<std::string> buildResimArgs(long long t0, const std::string& startArgStr, const std::string& band,
                                                   const std::string& planPath, bool& rotQ) {
    const std::string base = std::string(DATA_DIR) + "/dp_fixup";
    std::vector<std::string> a{"--replay", planPath, "--start", startArgStr,
                               "--out", base,
                               "--cap", std::to_string(kCap),
                               "--shipyq", num(kYq), "--shipvq", num(kVq),
                               "--threads", kThreads};
    addStartP2dx(a, anchors::row(t0));
    addStartP2left(a, anchors::row(t0), anchors::row(t0 - 1));
    addStartRHover2(a, t0);
    addStartGmod(a, anchors::row(t0));
    addStartRev(a, anchors::row(t0));
    if (!band.empty()) { a.push_back("--startband"); a.push_back(band); }
    {

        const std::string ap = anchorPayloadAll(t0);
        if (!ap.empty()) { a.push_back("--anchor-state"); a.push_back(ap); }

        a.push_back(g_cfg.histRide ? "--anchorride" : "--no-anchorride");
        if (g_cfg.histBall728) a.push_back("--ballstakeseed");
        if (g_cfg.histSeed2) { a.push_back("--spinseed"); a.push_back("--shadowdashage"); }
        if (g_cfg.histSeed2 && g_cfg.histSlope2) a.push_back("--seedslope2");
    }
    rotQ = false;
    {

        const std::string sr = spentRotArg(t0);
        if (!sr.empty()) { a.push_back("--spentrot"); a.push_back(sr); }

        if (!g_rotObjs.empty()) a.push_back("--trigraw");

        rotQ = rotSeedArgs(t0, a, "resim");

        {
            a.push_back("--rotqtoggle");
            const std::string ts = touchSeedArg(t0);
            if (!ts.empty()) { a.push_back("--touchseed"); a.push_back(ts); }
        }

        {
            a.push_back("--touchentered");
            a.push_back(touchEnteredArg(t0));
        }

        {
            a.push_back("--rectouch");
            a.push_back(recTouchArg());
        }

        {
            a.push_back("--recprov");
            a.push_back(recProvArg());
        }

        if (!g_groupsTouchArg.empty()) {
            a.push_back("--rectouchentered");
            a.push_back(g_groupsTouchArg);
        }

        {
            const std::string sp = spentPadArg(t0);
            if (!sp.empty()) { a.push_back("--spentpad"); a.push_back(sp); }
        }

        {
            const std::string so = spentOrbArg(t0);
            if (!so.empty()) { a.push_back("--spentorb"); a.push_back(so); }
            const std::string so2 = spentOrb2Arg(t0);
            if (!so2.empty()) { a.push_back("--spentorb2"); a.push_back(so2); }
        }

        if (g_cfg.dpEvPre) {
            const std::string ep = evPreArg(t0);
            if (!ep.empty()) { a.push_back("--evpre"); a.push_back(ep); }
        }
        if (g_cfg.dpEvRaised) {
            const std::string er = evRaisedArg(t0);
            if (!er.empty()) { a.push_back("--evraised"); a.push_back(er); }
        }

        {
            const std::string xt = xtrackArg(t0);
            if (!xt.empty()) { a.push_back("--xtrack"); a.push_back(xt); }
            { const std::string ct = camtrackArg(); if (!ct.empty()) { a.push_back("--camtrack"); a.push_back(ct); } }
        }
    }
    std::error_code ec;
    if (std::filesystem::exists(g_fixupPath, ec)) {
        a.push_back("--fixups");
        a.push_back(g_fixupPath);
    }
    addWorldArgs(a);

    if (g_cfg.coinRoute || g_cfg.worldGates) {
        a.push_back(g_cfg.coinRoute ? "--coins" : "--worldgates");
        const std::string ip = std::string(DATA_DIR) + "/items.txt";
        if (std::filesystem::exists(ip, ec)) {
            a.push_back("--items");
            a.push_back(ip);
        }
    }
    for (const std::string& s : g_cfg.dpArgs) a.push_back(dpArgExpanded(s));
    return a;
}

inline void anchorSweepDump() {
    const long long K = g_cfg.anchorSweep;
    if (K <= 0) return;
    const std::vector<AnchorRow>* const savedSrc = anchors::g_src;

    const bool banked = anchors::g_live.empty() && !anchors::g_dead.empty();
    anchors::g_src = banked ? &anchors::g_dead : &anchors::g_live;
    struct Restore { const std::vector<AnchorRow>* s; ~Restore() { anchors::g_src = s; } } restore{savedSrc};
    const long long last = (long long)anchors::g_src->size();
    if (last < 2) return;

    {
        std::ifstream cf(std::string(DATA_DIR) + "/objrects.txt", std::ios::binary);
        std::stringstream ss; ss << cf.rdbuf();
        if (!ss.str().empty()) { loadRotObjs(ss.str()); rotSeedLevelReset(); }
        if (!banked) {
            anchors::g_seedsDead = anchors::Seeds{padseed::g_first, ringseed::g_fired, touchseed::g_first, portalseed::g_first, portalseed::g_first2, touchfire::g_first, ringseed::g_fired2, ringseed::g_all, ringseed::g_events, effectfire::g_first};
            anchors::g_deadSerial = g_attemptSerial;
        }
    }
    std::ofstream f(std::string(DATA_DIR) + "/anchors_sweep.txt", std::ios::trunc | std::ios::binary);
    long long written = 0;
    for (long long t0 = g_cfg.anchorSweepFrom; t0 < last; t0 += K) {
        const AnchorRow* r = anchors::row(t0);
        if (!r || !r->valid) continue;
        const std::string arg = startArg(t0, *r, heldBefore(g_cfg.inputs, t0), swingPendingAt(g_cfg.inputs, t0));
        std::string band;
        if (r->pmax > r->pmin) band = num(r->pmin) + "," + num(r->pmax);
        bool rotQ = false;
        const std::vector<std::string> a = buildResimArgs(t0, arg, band, "@PLAN@", rotQ);
        f << "== t0 " << t0 << " args " << a.size() << "\n";
        for (const std::string& x : a) f << x << "\n";
        ++written;
    }
    writeResult("anchorsweep: " + std::to_string(written) + " anchors written to anchors_sweep.txt (every " + std::to_string(K) + " ticks, rows 1.." + std::to_string(last - 1) + ")");
}

inline const bool g_anchorSweepInit = (g_anchorSweepHook = &anchorSweepDump, true);

inline int fixupPass(long long t0, const std::string& startArgStr, const std::string& band,
                     long long deathTick) {
    const std::string base = std::string(DATA_DIR) + "/dp_fixup";
    bool rotQ = false;
    std::error_code ec;
    std::vector<std::string> a = buildResimArgs(t0, startArgStr, band, g_planPath, rotQ);
    std::filesystem::remove(base + ".trace.csv", ec);
    if (g_fixinPending) {
        g_fixinPending = false;
        keepRecorderInputs(a, t0, deathTick);
    }
    logSolverArgs(a);
    timedSolve(g_csv, a, "resim");
    logTrigWindow("resim");
    if (rotQ) logRotSeedRead(t0, "resim");
    const long long modelDied = dpbridge::outcome().replayDiedT;
    std::map<long long, TraceRow> m;
    if (!loadTrace(base + ".trace.csv", m)) {
        writeResult("dpsolve:   [fixup] the resim wrote no trace - skipping");
        return 0;
    }

    if (m.find(t0) == m.end()) {
        if (const AnchorRow* a = anchors::row(t0)) {
            TraceRow r;
            r.valid = true;
            r.x = a->x;
            r.y = a->y;
            r.vy = a->vy;
            r.mode = a->mode;
            r.grounded = groundedOf(*a);
            r.dual = a->dual;
            r.y2 = a->y2;
            r.vy2 = a->v2;
            r.act = -1;

            r.mini = a->mini;
            r.flip = (a->gframe == 3) ? 1 - a->flip : a->flip;
            m[t0] = r;
        }
    }
    int made = 0;
    int real = 0;
    int skipped = 0;
    long long lastCommon = -1;
    for (auto it = m.begin(); it != m.end(); ++it) {
        const long long t = it->first;

        if (t > deathTick) break;
        const AnchorRow* gr = anchors::row(t);
        if (!gr) continue;
        lastCommon = t;
        const double dy = it->second.y - gr->y;
        const double dv = it->second.vy - gr->vy;

        const bool pair = (it->second.dual != 0 && gr->dual != 0);
        const double dy2 = pair ? it->second.y2 - gr->y2 : 0.0;
        const double dv2 = pair ? it->second.vy2 - gr->v2 : 0.0;
        if (std::fabs(dy) <= kDivergeEps && std::fabs(dv) <= kDivergeEps
            && std::fabs(dy2) <= kDivergeEps && std::fabs(dv2) <= kDivergeEps) continue;
        if (std::fabs(it->second.x - gr->x) > kForkX) {
            char b[200];
            snprintf(b, sizeof(b), "dpsolve:   [fixup] t=%lld is an x fork (%.1f px) - "
                     "not a transition a delta can carry", t, it->second.x - gr->x);
            writeResult(b);
            return made;
        }
        const int w = writeFixup(t, 0, m);

        if (w == FixupBlockedDyn && g_roundRepeated) {
            char b[360];
            snprintf(b, sizeof(b), "dpsolve:   [fixup] t=%lld x=%.1f y=%.1f differs (dy=%.3f "
                     "dvy=%.3f), a record matches, but the solver applies none next to moving "
                     "uid %d - a model wall, not a record; nothing past it is recorded (plan %s)",
                     t, it->second.x, it->second.y, dy, dv, it->second.fxblk,
                     g_prevFlownFnv.empty() ? "-" : g_prevFlownFnv.c_str());
            writeResult(b);
            break;
        }
        if (w == FixupReal || w == FixupMark) {
            ++made;
            if (w == FixupReal) ++real, autoNoteRecord(t, deathTick);

            break;
        }

        if (++skipped <= 3) {
            char b[240];
            snprintf(b, sizeof(b), "dpsolve:   [fixup] t=%lld differs (dy=%.3f dvy=%.3f) but %s "
                     "- looking further", t, dy, dv, fixupWhy(w));
            writeResult(b);
        }
    }

    bool agreedAtDeath = false;
    double gapY = -1.0, gapVy = -1.0;

    double gapY2 = -1.0, gapVy2 = -1.0;
    {
        auto mp = m.find(deathTick - 1);
        const AnchorRow* gp = anchors::row(deathTick - 1);
        if (mp != m.end() && gp) {
            gapY = std::fabs(mp->second.y - gp->y);
            gapVy = std::fabs(mp->second.vy - gp->vy);
            agreedAtDeath = gapY <= kDivergeEps && gapVy <= kDivergeEps;
            if (mp->second.dual != 0 && gp->dual != 0) {
                gapY2 = std::fabs(mp->second.y2 - gp->y2);
                gapVy2 = std::fabs(mp->second.vy2 - gp->v2);
                if (agreedAtDeath)
                    agreedAtDeath = gapY2 <= kDivergeEps && gapVy2 <= kDivergeEps;
            }
        }
    }

    int verdictWhy = -1;
    if (real == 0) {
        if (modelDied >= 0 && modelDied < deathTick && anchors::row(modelDied + 1)) {

            verdictWhy = writeFixup(modelDied, 0, m, true);
            if (verdictWhy == FixupReal) ++real, ++made, autoNoteRecord(modelDied, deathTick);
        } else if ((modelDied < 0 || modelDied > deathTick) && agreedAtDeath
                   && anchors::row(deathTick - 1) && m.find(deathTick) != m.end()) {

            if (!g_lastDeathCoinMiss) {
                const int madeBefore = made;
                verdictWhy = writeFixup(deathTick, 1, m, false,
                                        modelDied == deathTick + 1);
                if (verdictWhy == FixupReal) {
                    ++real, ++made, autoNoteRecord(deathTick, deathTick);

                    if (madeBefore == 0) {
                        g_fixupVerdictOnly = true;
                        char vb[200];
                        snprintf(vb, sizeof(vb), "dpsolve:   [fixup] verdict-only: the kill record at "
                                 "t=%lld is the pass's only record (ticks t0..t-1 equal GD's, model "
                                 "died t=%lld) - no further pass",
                                 deathTick, modelDied);
                        writeResult(vb);
                    }
                }
            }
        }
    }

    if (real == 0) {
        char b[280];
        char p2[64] = "";
        if (gapY2 >= 0.0) snprintf(p2, sizeof(p2), " (p2 %.2f/%.2f)", gapY2, gapVy2);
        snprintf(b, sizeof(b), "dpsolve:   [fixup] nothing recordable: GD died t=%lld, model died "
                 "t=%lld, apart there by %.2f/%.2f%s, compared to t=%lld, marks %d, skipped %d, "
                 "trace %lld..%lld",
                 deathTick, modelDied, gapY, gapVy, p2, lastCommon, made, skipped,
                 m.empty() ? -1 : m.begin()->first, m.empty() ? -1 : m.rbegin()->first);
        writeResult(b);

        const long long vt = (verdictWhy >= 0 && modelDied >= 0 && modelDied < deathTick)
                                 ? modelDied : deathTick;
        auto vp = m.find(vt - 1);
        char c[320];
        if (verdictWhy < 0)

            snprintf(c, sizeof(c), "dpsolve:   [fixup] no verdict record was attempted: "
                     "model died %s, agreed=%d, GD row at model death+1=%d, GD row at t-1=%d, "
                     "model row at t=%d",
                     modelDied < 0 ? "not at all"
                                   : modelDied < deathTick ? "first"
                                   : modelDied > deathTick ? "later" : "on the same tick",
                     agreedAtDeath ? 1 : 0,
                     (modelDied >= 0 && anchors::row(modelDied + 1)) ? 1 : 0,
                     anchors::row(deathTick - 1) ? 1 : 0,
                     m.find(deathTick) != m.end() ? 1 : 0);
        else if (vp == m.end())
            snprintf(c, sizeof(c), "dpsolve:   [fixup] the verdict record at t=%lld was refused: "
                     "%s", vt, fixupWhy(verdictWhy));
        else
            snprintf(c, sizeof(c), "dpsolve:   [fixup] the verdict record at t=%lld was refused: "
                     "%s (key x=%.4f y=%.4f vy=%.4f in=%d mode=%d mini=%d flip=%d g=%d dual=%d)",
                     vt, fixupWhy(verdictWhy), vp->second.x, vp->second.y, vp->second.vy,
                     m.count(vt) ? m.at(vt).act : -1, vp->second.mode, vp->second.mini,
                     vp->second.flip, vp->second.grounded, vp->second.dual);
        writeResult(c);
    }
    return made;
}

inline void recordFixups(long long deathTick) {
    g_verifyDivT = -1;
    if (deathTick < 2 || g_fixupCount >= kFixupCap) return;
    phase::Scope ph("recording what the model got wrong (fixup recorder)", deathTick, g_iter);

    const std::vector<AnchorRow>* saved = anchors::g_src;
    anchors::ladderOn(false);
    struct Restore {
        const std::vector<AnchorRow>* s;
        ~Restore() { anchors::g_src = s; }
    } restore{saved};
    long long t0 = deathTick - kFixupWindow;
    if (t0 < 1) t0 = 1;

    if (g_secPin > 0 && g_secPin < deathTick && t0 < g_secPin) t0 = g_secPin;
    while (t0 < deathTick && !anchors::row(t0)) ++t0;
    const AnchorRow* r = anchors::row(t0);
    if (!r) {
        writeResult("dpsolve:   [fixup] no recorded state near the anchor - skipping");
        return;
    }

    const std::string arg = startArg(t0, *r, heldBefore(g_plan, t0),
                                     swingPendingAt(g_plan, t0));
    std::string band;
    if (r->pmax > r->pmin) band = num(r->pmin) + "," + num(r->pmax);

    const auto fxT0 = std::chrono::steady_clock::now();

    autoSync();
    g_autoRecNow = 0;
    int passes = 0;
    int passesSkipped = 0;

    g_fixinPending = g_cfg.researchCapture;
    for (int pass = 1; pass <= kFixupPasses; ++pass) {

        ++passes;
        g_fixupVerdictOnly = false;
        if (fixupPass(t0, arg, band, deathTick) == 0) break;
        if (g_fixupVerdictOnly) {

            ++passesSkipped;
            break;
        }
    }
    g_fixupVerdictOnly = false;
    if (deathAtWall(deathTick, "autoNoRec"))
        g_autoNoRec = (g_autoRecNow == 0) ? g_autoNoRec + 1 : 0;

    g_autoRoundWork += kWorkRecTick * (double)(passes + passesSkipped) * (double)std::max(0LL, deathTick - t0);
    {
        const double ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - fxT0).count();
        char b[160];
        snprintf(b, sizeof(b), "dpsolve:   [fixup] recorder: %d pass(es) in %.0f ms "
                 "(anchor t=%lld, death t=%lld)", passes, ms, t0, deathTick);
        writeResult(b);
    }
}

struct AutoWindow {
    long long t0 = -1;
    long long depth = 0;
    long long horizon = 0;
    std::string from;
    bool pastMax = false;
};

constexpr long long kAutoFirstBack = 200;
constexpr long long kAutoDoubleUpTo = 800;
inline long long autoBack(int level) {
    long long back = kAutoFirstBack;
    for (int i = 0; i < level; ++i)
        back = back < kAutoDoubleUpTo ? back * 2 : back + kAutoDoubleUpTo;
    return back;
}
inline bool autoWindow(AutoWindow& w, int level) {
    const long long wall = rungWall();
    if (wall < 0 || level < 0) return false;
    long long t0 = wall - autoBack(level);
    w.from = std::to_string(autoBack(level)) + " ticks before the death";
    if (g_autoHead > 0 && g_autoHead - 20 < t0) {
        t0 = g_autoHead - 20;
        w.from = "the head of the fixups";
    }

    if (level > 0 && g_autoLastT0 > 0 && t0 >= g_autoLastT0) {
        t0 = g_autoLastT0 - (autoBack(level) - autoBack(level - 1));
        w.from = std::to_string(autoBack(level) - autoBack(level - 1))
                 + " ticks before the last window";
    }
    if (level == 0) {
        if (t0 < wall - kFixupWindow) t0 = wall - kFixupWindow;
        if (g_secPin > t0 && g_secPin <= wall - 100) {
            t0 = g_secPin;
            w.from = "the pin";
        } else if (g_cfg.dpSecPinBack >= 0 && g_secPin > 0 && g_secPin < wall
                   && g_secPin - g_cfg.dpSecPinBack > t0) {

            t0 = g_secPin - g_cfg.dpSecPinBack;
            w.from = "just before the pin";
        }
    }
    if (t0 < 1) {
        t0 = 1;
        w.from = "the start of the level";
    }

    if (g_cfg.dpSecMaxBack > 0 && wall - t0 > g_cfg.dpSecMaxBack) {
        w.pastMax = true;
        return false;
    }
    if (t0 >= wall - 50) return false;
    w.t0 = t0;
    long long margin = g_cfg.dpSecMargin;
    if (g_cfg.dpSecChain && level == 0 && g_autoChain > 0) margin <<= std::min(g_autoChain, 3);
    w.depth = (wall - t0) + margin;
    w.horizon = w.depth + 50;
    return true;
}

inline AutoWindow g_autoLastWin;
inline bool autoCapRetry() {
    const bool sameWall = g_autoTriedWall >= 0 && rungWall() >= g_autoTriedWall
                          && rungWall() < g_autoTriedWall + kAutoCreep;
    return g_cfg.dpSecCapTiers > 0 && sameWall && g_autoLastDrawn && !g_autoLastFound
           && g_autoLastCapBound && g_autoCapTier < g_cfg.dpSecCapTiers;
}

inline int autoLevel() {
    const bool sameWallOld = g_autoTriedWall >= 0 && rungWall() >= g_autoTriedWall
                             && rungWall() < g_autoTriedWall + kAutoCreep;

    const bool sameWall = (g_autoTriedWall >= 0 && wallSame(rungKey(), g_autoTriedKey, rungWall(), g_autoTriedWall))
                          || (g_cfg.repeatGrow && g_roundRepeated && sameWallOld);
    wallDiff("autoLevel", sameWallOld, sameWall, rungWall());
    if (!sameWall) return 0;
    if (autoCapRetry()) return g_autoTries - 1;
    return (g_autoLastT0 >= 0 && g_autoLastT0 <= 1) ? -1 : g_autoTries;
}
inline bool autoTried() { return autoLevel() < 0; }

constexpr long long kStateReach = 4000;
constexpr long long kStatePad = 100;
constexpr long long kStatePast = 200;
inline long long g_swWall = -1;
inline int g_swPhase = 0;
inline long long g_swEvent = -1;
inline int g_swSize = -1;
inline int g_swTier = 0;
inline AutoWindow g_swWin;

inline int g_reqSize = -1;
inline long long g_reqFrom = -1;
inline long long g_reqUntil = -1;

inline int g_needSize = -1;
inline long long g_needSizeT = -1;
inline long long g_needSizeFrom = -1;
inline long long g_needSizeUntil = -1;
inline bool g_needSizeRung = false;

constexpr long long kSpeedReach = 14000;
constexpr long long kSpeedLead = 100;
constexpr long long kGmodLead = 1000;
constexpr int kSpeedTries = 6;
constexpr long long kSpeedPast = 2500;
constexpr double kSpeedCross = 30.0;
constexpr double kSpeedTakePartial = 3000.0;
constexpr double kDeepByXMargin = 100.0;
constexpr double kLaneMargin = 1000.0;
inline long long g_nsWall = -1;
inline std::vector<long long> g_nsChanges;
inline std::vector<char> g_nsKind;
inline bool g_needKindGmod = false;
inline double g_needGmodVal = 1.0;
inline size_t g_nsNext = 0;
inline double g_needSpeedMul = 0.0;
inline double g_needSpeedX = -1.0;
inline long long g_needSpeedFrom = -1;
inline long long g_needSpeedUntil = -1;
inline bool g_needSpeedRung = false;
inline double g_speedLockX = -1.0;

inline long long g_laneWall = -1;
inline bool g_laneFirstSaid = false;
inline long long g_nsPinSaved = -1;

struct RetiredBest {
    bool active = false;
    std::vector<InputCmd> plan;
    long long t = -1;
    float x = 0.f;
    float branchX = -1.f;
    int stall = 0;
};
inline RetiredBest g_retired;

inline std::string g_restorePlanPath;

inline bool speedArm(const char* why) {
    if (!g_cfg.dpNeedSpeed) return false;
    const long long wall = rungWall();
    if (wall < 0 || g_bestDeath < 0) return false;
    if (g_cfg.dpSecCoinRung && g_cfg.coinRoute && g_coinWall >= 0) return false;

    if (g_cfg.dpSecState) {
        const bool sameWallOld = g_autoTriedWall >= 0 && wall >= g_autoTriedWall && wall < g_autoTriedWall + kAutoCreep;
        const bool sameWall = g_autoTriedWall >= 0 && wallSame(rungKey(), g_autoTriedKey, wall, g_autoTriedWall);
        wallDiff("speedArm sameWall", sameWallOld, sameWall, wall);

        const bool laneFirstOld = g_cfg.dpSpeedFirst && g_laneWall >= 0 && wall >= g_laneWall && wall < g_laneWall + kAutoCreep;
        const bool laneFirst = g_cfg.dpSpeedFirst && g_laneWall >= 0 && wallSame(rungKey(), g_laneKey, wall, g_laneWall);
        wallDiff("speedArm laneFirst", laneFirstOld, laneFirst, wall);
        if (laneFirst) {
            if (!g_laneFirstSaid) {
                g_laneFirstSaid = true;
                char lb[260];
                snprintf(lb, sizeof(lb), "dpsolve:   [secspeed] a flight in another speed lane died short of the deepest plan at "
                         "this wall (t=%lld): the speed question goes ahead of the size probe (cfg dpspeedfirst)", wall);
                writeResult(lb);
            }
        } else if (!sameWall || g_swWall != g_autoTriedWall || g_swPhase != 3) {
            return false;
        }
    }
    const std::vector<AnchorRow>& v = anchors::g_deepest;
    auto at = [&](long long t) -> const AnchorRow* {
        return (t >= 0 && (size_t)t < v.size() && v[(size_t)t].valid) ? &v[(size_t)t] : nullptr;
    };
    const long long h = std::max(2LL, g_bestDeath - kSpeedLead);
    const AnchorRow* head = at(h);
    const bool nsSameOld = !(g_nsWall < 0 || wall < g_nsWall || wall >= g_nsWall + kAutoCreep);
    const bool nsSameNow = g_nsWall >= 0 && wallSame(rungKey(), g_nsKey, wall, g_nsWall);
    wallDiff("speedArm nsWall", nsSameOld, nsSameNow, wall);
    if (!nsSameNow) {
        g_nsWall = wall;
        g_nsKey = rungKey();
        g_nsChanges.clear();
        g_nsKind.clear();
        g_nsNext = 0;
        g_needSpeedMul = 0.0;
        g_needSpeedRung = false;
        g_needKindGmod = false;
        if (head && head->speed > 0.5f) {
            const long long lo = std::max(2LL, h - kSpeedReach);
            for (long long t = h; t > lo && (int)g_nsChanges.size() < kSpeedTries; --t) {
                const AnchorRow* r = at(t);
                const AnchorRow* p = at(t - 1);
                if (r && p && r->speed > 0.5f && p->speed > 0.5f && std::fabs(r->speed - p->speed) > 0.05f
                    && (double)r->x > g_speedLockX)
                    { g_nsChanges.push_back(t); g_nsKind.push_back(0); }
            }

            if (g_cfg.dpNeedGmod) {
                std::vector<std::pair<long long, char>> all;
                for (size_t i = 0; i < g_nsChanges.size(); ++i) all.push_back({g_nsChanges[i], g_nsKind[i]});
                int ng = 0;
                for (long long t = h; t > lo && ng < kSpeedTries; --t) {
                    const AnchorRow* r = at(t);
                    const AnchorRow* p = at(t - 1);
                    if (r && p && std::fabs(r->gmod - p->gmod) > 0.005f && std::fabs(head->gmod - p->gmod) > 0.005f && (double)r->x > g_speedLockX) { all.push_back({t, 1}); ++ng; }
                }
                if (ng > 0) {
                    std::sort(all.begin(), all.end(), [](const std::pair<long long, char>& a, const std::pair<long long, char>& b) { return a.second != b.second ? a.second > b.second : a.first > b.first; });
                    g_nsChanges.clear(); g_nsKind.clear();
                    for (const auto& e : all) { g_nsChanges.push_back(e.first); g_nsKind.push_back(e.second); }
                    char gb[220];
                    snprintf(gb, sizeof(gb), "dpsolve:   [secspeed] cfg dpneedgmod: %d gravity-factor change(s) before the wall t=%lld (factor %.2f at x=%.0f) join the speed changes", ng, wall, (double)head->gmod, (double)head->x);
                    writeResult(gb);
                }
            }
        }
    }
    if (!head || head->speed < 0.5f || g_nsNext >= g_nsChanges.size()) return false;
    const size_t evIdx = g_nsNext;
    const long long ev = g_nsChanges[g_nsNext++];
    const AnchorRow* before = at(ev - 1);
    g_needKindGmod = evIdx < g_nsKind.size() && g_nsKind[evIdx] == 1;
    g_needGmodVal = (double)head->gmod;
    g_needSpeedMul = head->speed;
    g_needSpeedX = head->x;
    g_needSpeedFrom = ev;
    g_needSpeedUntil = wall + g_cfg.dpSecMargin;
    g_needSpeedRung = true;
    char b[420];
    snprintf(b, sizeof(b), "dpsolve:   [secspeed] %s at the wall t=%lld: player 1 runs at %.1fx at x=%.0f; its speed "
             "change number %d back is at t=%lld (%.1fx -> %.1fx), %lld ticks before the wall - the ladder tries an "
             "anchor just before it once, first, with no crossing of x=%.0f at %.1fx (dp --needspeed)",
             why, wall, (double)head->speed, (double)head->x, (int)g_nsNext, ev,
             before ? (double)before->speed : 0.0, (double)(at(ev) ? at(ev)->speed : 0.f), wall - ev,
             (double)head->x, (double)head->speed);
    if (g_needKindGmod) {
        snprintf(b, sizeof(b), "dpsolve:   [secspeed] %s at the wall t=%lld: player 1 carries gravity factor %.2f at x=%.0f; its change number %d back is at t=%lld (%.2f -> %.2f), %lld ticks before the wall - the ladder tries an anchor just before it once, first, with no crossing of x=%.0f at factor %.2f (dp --needgmod)",
                 why, wall, (double)head->gmod, (double)head->x, (int)g_nsNext, ev, before ? (double)before->gmod : 0.0, (double)(at(ev) ? at(ev)->gmod : 0.f), wall - ev, (double)head->x, (double)head->gmod);
    }
    writeResult(b);

    if (g_secPin > 0) {
        g_nsPinSaved = g_secPin;
        g_secPin = g_humanPin;
    }
    return true;
}

inline void stateQueue(const AutoWindow& w, int cap, int kind, int size) {
    g_secReqStart = w.t0;
    g_secReqTarget = 0.0;
    g_secReqDepth = w.depth;
    g_secReqHorizon = w.horizon;
    g_secReqCap = cap;
    g_secReqRung = true;
    g_secReqCoin = -1;
    g_secReqState = kind;
    g_secReqSize = size;
    g_secReqPending = true;
    g_paused = true;
    if (secsolve::g_snapMode == 0 && secsolve::g_verifyEvery == 0) {
        secsolve::g_snapMode = 2;
        secsolve::g_verifyEvery = 20;
    }
}

inline bool stateReqActive() {
    if (g_reqSize < 0) return false;
    if (g_bestDeath > g_reqUntil) {
        char b[160];
        snprintf(b, sizeof(b), "dpsolve:   [secstate] past t=%lld - player 1's size is free again",
                 g_reqUntil);
        writeResult(b);
        g_reqSize = -1;
        g_reqFrom = g_reqUntil = -1;
        return false;
    }
    return true;
}

inline bool stateFire(const char* why) {
    if (solver::g_levelTwoPlayer) return false;
    if (g_swWall != g_autoTriedWall) {
        g_swWall = g_autoTriedWall;
        g_swPhase = 0;
        g_swTier = 0;
        g_swEvent = -1;
        g_swSize = -1;
    }
    const long long wall = rungWall();
    char b[320];
    if (g_swPhase == 0) {
        g_swPhase = 3;
        if (stateReqActive()) {
            snprintf(b, sizeof(b), "dpsolve:   [secstate] the run keeps player 1 %s until past t=%lld "
                     "- this wall's windows keep it too, and the size is not questioned",
                     g_reqSize ? "mini" : "normal", g_reqUntil);
            writeResult(b);
            return false;
        }
        g_swWin = g_autoLastWin;
        const std::vector<AnchorRow>& v = anchors::g_deepest;
        auto at = [&](long long t) -> const AnchorRow* {
            return (t >= 0 && (size_t)t < v.size() && v[(size_t)t].valid) ? &v[(size_t)t] : nullptr;
        };
        const AnchorRow* head = at(g_swWin.t0);
        if (!head) return false;
        const long long lo = std::max(1LL, g_swWin.t0 - kStateReach);
        for (long long t = g_swWin.t0; t > lo; --t) {
            const AnchorRow* r = at(t);
            const AnchorRow* p = at(t - 1);
            if (r && p && r->mini != p->mini) { g_swEvent = t; break; }
        }
        if (g_swEvent < 0) return false;
        g_swSize = head->mini ? 0 : 1;
        g_swPhase = 1;
        stateQueue(g_swWin, g_cfg.dpSecCap, 1, g_swSize);
        snprintf(b, sizeof(b), "dpsolve:   [secstate] %s at the wall t=%lld: player 1 turned %s at "
                 "t=%lld, %lld ticks before the first window - that window again from t=%lld at %s "
                 "size, to ask whether the size is what stops it (a probe; nothing is spliced)",
                 why, wall, head->mini ? "mini" : "normal", g_swEvent, g_swWin.t0 - g_swEvent,
                 g_swWin.t0, g_swSize ? "mini" : "normal");
        writeResult(b);
        return true;
    }
    if (g_swPhase == 2) {
        if (g_swTier > g_cfg.dpSecCapTiers) {
            g_swPhase = 3;
            writeResult("dpsolve:   [secstate] the windows that keep the size found nothing - the "
                        "ladder carries on");
            return false;
        }
        AutoWindow w;
        w.t0 = std::max(1LL, g_swEvent - kStatePad);
        w.depth = std::min(g_swEvent + kStatePast, wall + g_cfg.dpSecMargin) - w.t0;
        w.horizon = w.depth + 50;
        w.from = "before the size change";
        const int cap = g_cfg.dpSecCap << g_swTier;
        ++g_swTier;
        stateQueue(w, cap, 2, g_swSize);
        snprintf(b, sizeof(b), "dpsolve:   [secstate] %s at the wall t=%lld - a section solve from "
                 "t=%lld (%lld ticks before player 1's size changed at t=%lld) that keeps it %s, "
                 "alive to t=%lld (depth %lld), cap %d; the model plans on from there",
                 why, wall, w.t0, g_swEvent - w.t0, g_swEvent, g_swSize ? "mini" : "normal",
                 w.t0 + w.depth, w.depth, cap);
        writeResult(b);
        return true;
    }
    return false;
}

inline void stateAdopt(const std::vector<InputCmd>& plan, long long end, float x) {
    char b[200];
    snprintf(b, sizeof(b), "dpsolve:   [secstate] the kept window's splice replaces the deepest plan: "
             "the depth to beat goes %lld -> %lld", g_bestDeath, end);
    writeResult(b);
    g_best = plan;
    g_bestDeath = end;
    setRankBest();
    g_bestDeathX = x;
    g_spentAnchors.clear();

    g_reqSize = g_swSize;
    g_reqFrom = std::max(1LL, g_swEvent - kStatePad);
    g_reqUntil = g_swWall + g_cfg.dpSecMargin;
}

inline void stateRungDone(int kind, bool found) {
    if (kind == 1) {
        g_swPhase = found ? 2 : 3;
        if (found) {
            g_needSize = g_swSize;
            g_needSizeT = g_swWin.t0;
            g_needSizeFrom = g_swEvent;
            g_needSizeUntil = g_swWall + g_cfg.dpSecMargin;
            g_needSizeRung = true;
            char b[240];
            snprintf(b, sizeof(b), "dpsolve:   [secstate] the ladder's searches that begin before t=%lld "
                     "now need player 1 %s there (dp --needsize), from an anchor before t=%lld first",
                     g_needSizeT, g_needSize ? "mini" : "normal", g_needSizeFrom);
            writeResult(b);
        }
        writeResult(found ? "dpsolve:   [secstate] the probe crossed the wall at the other size - "
                            "the next windows begin before the size change and keep it"
                          : "dpsolve:   [secstate] the probe did not cross at the other size "
                            "either - the ladder carries on");
    } else if (kind == 2 && found) {
        g_swPhase = 3;
    }
}

inline void logSecEnter(const char* why, long long level, const AutoWindow& w, int cap, bool coinRung, bool retry) {
    int kind = -1, killerId = -1, killerUid = -1;
    long long dTick = -1;
    float dX = 0.f;

    secsolve::g_humanSecBands.clear();
    if (g_cfg.humanVeto) {
        for (const humanveto::Box& hb : humanveto::read()) secsolve::g_humanSecBands.push_back({hb.x0, hb.x1, hb.mode, hb.y0, hb.y1});
        if (!secsolve::g_humanSecBands.empty()) {
            ++humanveto::calls;
            writeResult("secsolve:   [humanveto] " + std::to_string(secsolve::g_humanSecBands.size()) + " box(es) in force for this section solve - this run is not a cold result");
        }
    }
    {
        std::lock_guard<std::mutex> lk(itermap::g_mu);
        if (!itermap::g_deaths.empty()) {
            const auto& d = itermap::g_deaths.back();
            kind = d.kind;
            dTick = d.tick;
            dX = d.x;
            killerId = d.killerId;
            killerUid = d.killerUid;
        }
    }
    char b[640];
    snprintf(b, sizeof(b),
             "secsolve-enter: why=\"%s\" it=%d wall t=%lld best t=%lld x=%.1f last t=%lld phys=%lld lastdeath t=%lld x=%.1f kind=%s killer=%d/uid %d "
             "stall=%d wallrounds=%d norec=%d head=%lld pin=%lld ladderlevel=%lld window t0=%lld depth=%lld horizon=%lld cap=%d coin=%d retry=%d",
             why, g_iter, (long long)rungWall(), g_bestDeath, (double)g_bestDeathX, g_lastDeath, g_lastDeathPhys, dTick, (double)dX,
             kind < 0 ? "-" : itermap::kindName(kind), killerId, killerUid, g_stallRuns, g_autoWallRounds, g_autoNoRec, (long long)g_autoHead,
             (long long)g_secPin, level, (long long)w.t0, (long long)w.depth, (long long)w.horizon, cap, coinRung ? 1 : 0, retry ? 1 : 0);
    writeResult(b);
    geode::log::info("{}", b);
}

inline bool autoFire(const char* why) {
    if (solver::g_levelTwoPlayer) return false;
    const bool coinRung = g_cfg.dpSecCoinRung && g_cfg.coinRoute && g_coinWall >= 0
                          && !g_coinWallPlan.empty();

    if (!g_cfg.dpSecAuto || g_secReqPending || (g_bestDeath < 0 && !coinRung) || rungWall() < 0)
        return false;

    {
        const bool pinOut = std::strcmp(why, "every rung past the pin is spent") == 0;
        const long long reach = std::max(g_secEpisodeReach, g_secPin);
        const bool epiNewOld = g_secEpisodeReach < 0 || (!pinOut && rungWall() > reach + kAutoCreep);
        const bool epiNewNow = g_secEpisodeReach < 0 || (!pinOut && rungWall() > reach && !wallSame(rungKey(), g_secEpisodeKey, rungWall(), g_secEpisodeReach));
        wallDiff("episode start", epiNewOld, epiNewNow, rungWall());
        if (epiNewNow) {
            g_secEpisodeWork = 0.0;
            g_secEpisodeRungs = 0;
            g_secEpisodeMisses = 0;
        }
        if (rungWall() >= reach) g_secEpisodeKey = rungKey();
        g_secEpisodeReach = std::max(reach, rungWall());
        if (g_cfg.dpSecExhaustSkip > 0 && g_secEpisodeMisses >= g_cfg.dpSecExhaustSkip) {
            ++g_secSkipped;
            char eb[256];
            snprintf(eb, sizeof(eb), "dpsolve:   [secauto] %d section-solve rungs in a row found nothing at this wall (since t=%lld) - the fixup loop carries on (cfg dpsecexhaustskip; %d refused so far)",
                     g_secEpisodeMisses, g_secEpisodeReach, g_secSkipped);
            writeResult(eb);
            return false;
        }
        if (g_cfg.dpSecWallBudget > 0.0 && g_secEpisodeWork >= g_cfg.dpSecWallBudget * 1e6) {
            char eb[256];
            snprintf(eb, sizeof(eb), "dpsolve:   [secauto] the section-solve budget of this wall is spent "
                     "(%.1f of %.1f s-equiv over %d rungs since t=%lld) - the fixup loop carries on "
                     "(cfg dpsecwallbudget)", g_secEpisodeWork / 1e6, g_cfg.dpSecWallBudget,
                     g_secEpisodeRungs, g_secEpisodeReach);
            writeResult(eb);
            return false;
        }
    }
    const bool retry = autoCapRetry();
    const int level = autoLevel();
    if (level < 0) return false;

    if (g_cfg.dpSecState && !retry && level >= 1 && !coinRung && stateFire(why)) return true;
    if (!retry && g_cfg.dpSecCapTiers > 0 && level > 0 && g_autoLastDrawn && !g_autoLastFound
        && !g_autoLastCapBound && g_autoCapTier < g_cfg.dpSecCapTiers)
        writeResult("dpsolve:   [secauto] the last window's cap never bound (nothing capped, or "
                    "the checkpoint path's clamp) - a larger cap would search it the same way; "
                    "the next window instead (cfg dpseccaptiers)");

    if (level == 0 && !retry)
        g_autoChain = (g_secPin > 0 && rungWall() > g_secPin
                       && rungWall() - g_secPin <= (long long)g_cfg.dpSecChainSpan)
                          ? g_autoChain + 1 : 0;
    if (level == 0 && !retry) {
        g_autoTriedWall = rungWall();
        g_autoTriedKey = rungKey();
        g_autoLastT0 = -1;
    }
    g_autoTries = level + 1;
    g_autoCapTier = retry ? g_autoCapTier + 1 : 0;
    AutoWindow w;
    char b[320];
    if (retry) {
        w = g_autoLastWin;
    } else if (!autoWindow(w, level)) {
        g_autoLastDrawn = false;

        if (rungWall() - autoBack(level) < 1 || w.pastMax) g_autoLastT0 = 1;
        if (w.pastMax)
            snprintf(b, sizeof(b), "dpsolve:   [secauto] %s at t=%lld, but the next window would "
                     "begin more than %d ticks back (cfg dpsecmaxback) - this wall's windows are "
                     "spent", why, rungWall(), g_cfg.dpSecMaxBack);
        else
            snprintf(b, sizeof(b), "dpsolve:   [secauto] %s at t=%lld, but no window fits before "
                     "the death - the loop carries on", why, g_bestDeath);
        writeResult(b);
        return false;
    }
    g_autoLastT0 = w.t0;
    g_autoLastWin = w;
    g_autoLastDrawn = true;
    const int cap = g_cfg.dpSecCap << g_autoCapTier;
    g_secReqStart = w.t0;
    g_secReqTarget = 0.0;
    g_secReqDepth = w.depth;
    g_secReqHorizon = w.horizon;
    g_secReqCap = cap;
    g_secReqRung = true;
    g_secReqCoin = coinRung ? g_coinWallCoin : -1;

    const bool keepReq = g_cfg.dpSecState && !coinRung && stateReqActive() && w.t0 >= g_reqFrom;
    if (keepReq) {
        g_secReqState = 3;
        g_secReqSize = g_reqSize;
    }

    g_secReqSpineUntil = (!coinRung && !keepReq) ? g_bestDeath : -1;
    g_secReqPending = true;
    g_paused = true;

    if (secsolve::g_snapMode == 0 && secsolve::g_verifyEvery == 0) {
        secsolve::g_snapMode = 2;
        secsolve::g_verifyEvery = 20;
    }
    snprintf(b, sizeof(b), "dpsolve:   [secauto] %s at the wall t=%lld x=%.1f (rounds %d, "
             "no-record %d, head %lld, try %d) - a section solve from t=%lld (%s), alive to "
             "t=%lld (depth %lld), horizon %lld cap %d", why, rungWall(),
             (double)(rungWall() == g_bestDeath ? g_bestDeathX : 0.f),
             g_autoWallRounds, g_autoNoRec, g_autoHead, level + 1, w.t0, w.from.c_str(),
             w.t0 + w.depth, w.depth, w.horizon, cap);
    writeResult(b);
    logSecEnter(why, level, w, cap, coinRung, retry);
    if (retry) {
        snprintf(b, sizeof(b), "dpsolve:   [secauto] the same window again (cfg dpseccaptiers): at "
                 "cap %d it found nothing", g_cfg.dpSecCap << (g_autoCapTier - 1));
        writeResult(b);
    }
    if (keepReq) {
        snprintf(b, sizeof(b), "dpsolve:   [secstate] ...keeping player 1 %s (the run needs it until "
                 "past t=%lld)", g_reqSize ? "mini" : "normal", g_reqUntil);
        writeResult(b);
    }

    if (g_cfg.coinRoute) {
        auto coinsAt = [](const std::vector<AnchorRow>& v, long long t) -> int {
            for (long long k = std::min<long long>(t, (long long)v.size() - 1); k >= 0; --k)
                if (v[(size_t)k].valid) return v[(size_t)k].coins;
            return -1;
        };
        const int bestCoins = coinsAt(anchors::g_deepest, g_bestDeath - 1);
        const int ladCoins = coinsAt(anchors::g_dead, g_lastDeathPhys - 1);
        int next = -1;
        for (size_t i = 0; i < solver::g_coins.size() && i < 8; ++i)
            if (ladCoins < 0 || !((ladCoins >> i) & 1)) { next = (int)i; break; }
        snprintf(b, sizeof(b), "dpsolve:   [secauto] coins: the rung's plan (deepest, died t=%lld) "
                 "had 0x%x; the ladder's plan died t=%lld (ranked t=%lld) with 0x%x; first coin it "
                 "lacks: %d", g_bestDeath, bestCoins < 0 ? 0 : bestCoins, g_lastDeathPhys,
                 g_lastDeath, ladCoins < 0 ? 0 : ladCoins, next);
        writeResult(b);
    }
    if (g_cfg.dpSecChain && g_autoChain > 0)
        writeResult("dpsolve:   [secauto] wall " + std::to_string(g_autoChain)
                    + " in a row right behind the pin - margin "
                    + std::to_string((w.t0 + w.depth) - rungWall()) + " ticks");
    return true;
}

inline bool ckLearn(int& learnt) {
    learnt = 0;
    CkDeath d;
    {
        std::lock_guard<std::mutex> g(g_ckMx);
        if (!g_ckDeath.ready) return false;
        d = std::move(g_ckDeath);
        g_ckDeath = CkDeath{};
    }

    dpbridge::cancelSearch(false);
    const int before = g_fixupCount;

    writeInputsFile(g_planPath, d.plan);
    std::vector<InputCmd> ownPlan;
    ownPlan.swap(g_plan);
    g_plan = d.plan;
    anchors::g_dead.swap(d.rows);
    g_ckInner = true;
    recordFixups(d.deathT);
    g_ckInner = false;
    anchors::g_dead.swap(d.rows);
    g_plan.swap(ownPlan);
    learnt = g_fixupCount - before;
    char b[256];
    snprintf(b, sizeof(b), "dpsolve:   [check] checkpoint #%zu (t0=%lld..%lld) died at t=%lld "
             "x=%.1f: %d new record(s) - solving it again; this death is passed from now on",
             d.index, d.t0, d.end, d.deathT, (double)d.deathX, learnt);
    writeResult(b);

    {
        std::lock_guard<std::mutex> g(g_ckMx);
        g_ckDeaf.insert(d.deathT);
    }
    return true;
}

constexpr int kCkRetriesPerRung = 64;

struct ModePortal {
    double x;
    int mode;
};
inline std::vector<ModePortal> g_modePortals;
inline bool g_triedMissedPortal = false;

inline std::string g_forcePortalBand;
inline long long g_forceAnchorT = -1;

inline void loadModePortals(const std::string& csv) {
    g_modePortals.clear();
    std::istringstream in(csv);
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        const size_t p1 = line.find(',');
        if (p1 == std::string::npos) continue;
        const size_t p2 = line.find(',', p1 + 1);
        if (p2 == std::string::npos) continue;
        int mode = -1;
        switch (std::atoi(line.c_str() + p1 + 1)) {
            case 6:  mode = g_cfg.dpMissedPortalRepeat > 0 ? 0 : -1; break;
            case 5:  mode = 1; break;
            case 16: mode = 2; break;
            case 19: mode = 3; break;
            case 26: mode = 4; break;
            case 27: mode = 5; break;
            case 33: mode = 6; break;
            case 41: mode = 7; break;
            default: break;
        }
        if (mode < 0) continue;
        g_modePortals.push_back({std::atof(line.c_str() + p2 + 1), mode});
    }
    std::sort(g_modePortals.begin(), g_modePortals.end(),
              [](const ModePortal& a, const ModePortal& b) { return a.x < b.x; });
}

constexpr long long kPortalSettle = 30;

inline double g_missedPortalX = 0.0;
inline int g_missedPortalMode = -1;

inline long long missedPortalTick() {
    if (g_modePortals.empty() || !anchors::g_src) return -1;
    const long long end = (long long)anchors::g_src->size();
    size_t idx = 0;
    long long best = -1, crossT = -1;
    int wantMode = -1;
    double crossX = 0.0;
    for (long long t = 1; t < end; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r) continue;
        if (crossT >= 0 && t >= crossT + kPortalSettle) {
            if (r->mode != wantMode) {
                best = crossT;
                g_missedPortalX = crossX;
                g_missedPortalMode = wantMode;
            }
            crossT = -1;
        }
        while (idx < g_modePortals.size() && (double)r->x >= g_modePortals[idx].x) {
            crossT = t;
            wantMode = g_modePortals[idx].mode;
            crossX = g_modePortals[idx].x;
            ++idx;
        }
    }
    return best;
}

inline long long missedPortalAtMismatch() {
    if (g_modeMismatchT < 0 || g_modePortals.empty() || !anchors::g_src) return -1;
    const long long end = (long long)anchors::g_src->size();
    size_t idx = 0;
    for (long long t = 1; t < end; ++t) {
        const AnchorRow* r = anchors::row(t);
        if (!r) continue;
        while (idx < g_modePortals.size() && (double)r->x >= g_modePortals[idx].x) {
            if (t >= g_modeMismatchT) {
                if (g_modePortals[idx].mode != g_modeMismatchGd) return -1;
                g_missedPortalX = g_modePortals[idx].x;
                g_missedPortalMode = g_modePortals[idx].mode;
                return t;
            }
            ++idx;
        }
    }
    return -1;
}

inline std::vector<std::string> g_mrArgs;
inline dpbridge::SolveOutcome g_mrOutcome;
inline long long g_mrAnchorT = -1;

inline bool runLadder(long long dt) {

    {
        std::string boxLine;
        const long long e = humanVetoEntry(dt, boxLine);
        int again = 0;
        for (const auto& f : humanveto::forced) if (f.first == boxLine && std::llabs(f.second - e) <= 100) ++again;
        if (e > 0 && e <= dt && again >= 2)
            writeResult("dpsolve:   [humanveto] the box " + boxLine + " was forced twice already at about t=" + std::to_string(e) + ": an ordinary wall now");
        if (e > 0 && e <= dt && again < 2) {
            const long long at = std::max(2LL, e - 48);
            if (at < e - kBackOff) {
                humanveto::forced.push_back({boxLine, e});

                dt = e + 60;
                g_forceAnchorT = at;
                g_spentAnchors.clear();
                if (g_bestDeath > e) {
                    std::vector<InputCmd> cut;
                    for (const InputCmd& c : g_best) { if (c.step >= e) break; cut.push_back(c); }
                    g_best.swap(cut);
                    g_bestDeath = e;
                    const AnchorRow* br = anchors::row(e);
                    g_bestDeathX = br ? br->x : g_bestDeathX;
                }
                writeResult("dpsolve:   [humanveto] the box " + boxLine + " is on ground the flown path crossed (it enters at t=" + std::to_string(e)
                            + "): the round is re-solved from before it (anchor t=" + std::to_string(at) + ")");
            }
        }
    }
    std::vector<int> rungs;

    size_t nForced = 0;
    if (g_forceAnchorT > 0 && g_forceAnchorT < dt - kBackOff) {
        rungs.push_back((int)(dt - g_forceAnchorT));
        g_spentAnchors.erase(g_forceAnchorT);
        nForced = 1;
    }
    const bool portalForced = nForced == 1;
    g_ladderAnswers = "wall=" + std::to_string(dt) + (portalForced ? " forced" : "");
    size_t sizeRung = (size_t)-1;
    bool sizeTaken = false;
    g_forceAnchorT = -1;

    if (g_needSize >= 0 && g_bestDeath > g_needSizeUntil) {
        writeResult("dpsolve:   [secstate] past t=" + std::to_string(g_needSizeUntil)
                    + " - the searches no longer need a size");
        g_needSize = -1;
        g_needSizeRung = false;
    }
    if (g_needSize >= 0 && g_needSizeRung) {
        g_needSizeRung = false;
        const long long at = std::max(2LL, g_needSizeFrom - kStatePad);
        if (at < dt - kBackOff) {
            rungs.insert(rungs.begin() + (std::ptrdiff_t)nForced, (int)(dt - at));
            g_spentAnchors.erase(at);
            sizeRung = nForced;
            ++nForced;
        }
    }

    size_t speedRung = (size_t)-1;
    bool speedTaken = false;
    if (g_needSpeedMul > 0.0 && g_bestDeath > g_needSpeedUntil) {
        writeResult("dpsolve:   [secspeed] past t=" + std::to_string(g_needSpeedUntil)
                    + " - the searches no longer need another speed");
        g_needSpeedMul = 0.0;
        g_needSpeedRung = false;
    }
    if (g_needSpeedMul > 0.0 && g_needSpeedRung) {
        g_needSpeedRung = false;

        const long long at = std::max(2LL, g_needSpeedFrom - (g_needKindGmod ? kGmodLead : kStatePad));
        if (at < dt - kBackOff) {
            rungs.insert(rungs.begin() + (std::ptrdiff_t)nForced, (int)(dt - at));
            g_spentAnchors.erase(at);
            speedRung = nForced;
            ++nForced;
        }
    }

    const std::string forceBand = g_forcePortalBand;
    g_forcePortalBand.clear();
    rungs.push_back(g_curBackoff);
    for (int r : kRungs) if (r >= g_curBackoff) rungs.push_back(r);

    if (g_secPin > 0 && dt - g_secPin >= 2) {
        const int pb = (int)(dt - g_secPin);
        auto at = std::lower_bound(rungs.begin() + (std::ptrdiff_t)nForced, rungs.end(), pb);
        if (at == rungs.end() || *at != pb) rungs.insert(at, pb);
    }

    std::vector<InputCmd> tail;
    long long chosenT = -1;
    int chosenBackoff = 0;
    bool solvedTail = false;
    bool tailClaimsGoal = false;
    size_t ckRung = (size_t)-1;
    int ckRetries = 0;
    int fineTries = 0;
    int pinReleases = 0;

    struct DoomedAsk {
        bool valid = false;
        long long t0 = -1;
        double work = 0.0;
        int fine = 0;
        std::string tailFp;
        long long capHits = 0, workStates = 0;
        int verdict = 0;
    };
    DoomedAsk lastAsk;
    long long retriedT0 = -1;
    const bool rungDupCheck = [] { const char* e = std::getenv("GDSOLVER_RUNGDUP_CHECK"); return e && *e && *e != '0'; }();

    for (size_t rungIdx = 0; rungIdx < rungs.size(); ++rungIdx) {
        const int bo = rungs[rungIdx];
        const long long t0 = dt - bo;
        if (t0 < 2) {
            writeResult("dpsolve:   ladder exhausted: backoff " + std::to_string(bo)
                        + " reaches before the start of the run");
            break;
        }

        const bool restartScale = (dt > 200 && t0 < dt / 2);
        if (g_spentAnchors.count(t0)) {
            writeResult("dpsolve:   anchor t=" + std::to_string(t0)
                        + " has already been tried and led nowhere - skipping this rung");
            continue;
        }

        if (g_secPin > 0 && t0 < g_secPin) {
            writeResult("dpsolve:   anchor t=" + std::to_string(t0)
                        + " is before the section solve pinned at t="
                        + std::to_string(g_secPin) + " - skipping this rung");
            continue;
        }
        const AnchorRow* r = anchors::row(t0);
        if (!r) {
            writeResult("dpsolve:   no recorded state for t=" + std::to_string(t0)
                        + " - skipping this rung");
            continue;
        }

        float offX = 0.f;
        const bool offBoard = offBoardTick(t0, offX) >= 0;
        if (offBoard) {
            writeResult("dpsolve:   anchor t=" + std::to_string(t0) + " y="
                        + std::to_string((int)r->y) + " is off the board (band "
                        + std::to_string((int)r->pmin) + ".."
                        + std::to_string((int)r->pmax) + ") - skipping this rung");
            continue;
        }
        if (lastAsk.valid && lastAsk.t0 == t0 && !rungDupCheck) {
            g_autoRoundWork += lastAsk.work;
            if (lastAsk.fine > 0 && fineTries < kFineTriesPerLadder) ++fineTries;
            writeResult("dpsolve:   [rungdup] anchor t=" + std::to_string(t0) + " was the search just before this one (rung "
                        + std::to_string(bo) + " ticks back, named twice): its answer stands, not run again (work "
                        + std::to_string(lastAsk.work) + ", fine retries " + std::to_string(lastAsk.fine) + " counted again)");
            g_ladderAnswers += ";" + std::to_string(t0) + "=again";
            continue;
        }
        const int held = heldBefore(g_plan, t0);
        const std::string arg = startArg(t0, *r, held,
                                         swingPendingAt(g_plan, t0));
        std::vector<std::string> a = baseArgs(g_tailPath, (double)r->x);

        if (g_cfg.dpBandWin > 0) {
            for (size_t bi = 0; bi + 1 < a.size(); ++bi) {
                if (a[bi] != "--bandtrackend") continue;
                const long long lim = (long long)t0 + g_cfg.dpBandWin;
                if (lim < std::atoll(a[bi + 1].c_str())) {
                    char bb[200];
                    snprintf(bb, sizeof(bb), "dpsolve:   [bandwin] anchor t=%lld: the recorded band is read to t=%lld, not to t=%s (cfg dpbandwin=%d)",
                             (long long)t0, lim, a[bi + 1].c_str(), g_cfg.dpBandWin);
                    writeResult(bb);
                    a[bi + 1] = std::to_string(lim);
                }
            }
        }

        if (rungIdx == 0 && portalForced && !forceBand.empty()) {
            a.push_back("--deadband");
            a.push_back(forceBand);
        }

        if (g_needSize >= 0 && t0 < g_needSizeT) {
            a.push_back("--needsize");
            a.push_back(std::to_string(g_needSizeT) + ":" + std::to_string(g_needSize));
        }

        if (g_needSpeedMul > 0.0 && (double)r->x < g_needSpeedX) {
            if (g_needKindGmod) {
                a.push_back("--needgmod");
                a.push_back(num(g_needSpeedX) + ":!" + num(g_needGmodVal));
            } else {
                a.push_back("--needspeed");
                a.push_back(num(g_needSpeedX) + ":!" + num(g_needSpeedMul));
            }
            if (rungIdx == speedRung) {
                const long long need = (dt - t0) + kSpeedPast;
                if (need > (long long)horizonFor((double)r->x)) {
                    a.push_back("--horizon");
                    a.push_back(std::to_string(need));
                }
            }
        }
        bool rotQ = false;
        {
            const std::string sr = spentRotArg(t0);
            if (!sr.empty()) { a.push_back("--spentrot"); a.push_back(sr); }

            if (!g_rotObjs.empty()) a.push_back("--trigraw");

            rotQ = rotSeedArgs(t0, a, "anchor");

            {
                a.push_back("--rotqtoggle");
                const std::string ts = touchSeedArg(t0);
                if (!ts.empty()) { a.push_back("--touchseed"); a.push_back(ts); }
            }

            {
                a.push_back("--touchentered");
                a.push_back(touchEnteredArg(t0));
            }

            {
                a.push_back("--rectouch");
                a.push_back(recTouchArg());
            }

            {
                a.push_back("--recprov");
                a.push_back(recProvArg());
            }

            if (!g_groupsTouchArg.empty()) {
                a.push_back("--rectouchentered");
                a.push_back(g_groupsTouchArg);
            }

            {
                const std::string sp = spentPadArg(t0);
                if (!sp.empty()) { a.push_back("--spentpad"); a.push_back(sp); }
            }

            {
                const std::string so = spentOrbArg(t0);
                if (!so.empty()) { a.push_back("--spentorb"); a.push_back(so); }
                const std::string so2 = spentOrb2Arg(t0);
                if (!so2.empty()) { a.push_back("--spentorb2"); a.push_back(so2); }
            }
            if (g_cfg.dpEvPre) {
                const std::string ep = evPreArg(t0);
                if (!ep.empty()) { a.push_back("--evpre"); a.push_back(ep); }
            }
            if (g_cfg.dpEvRaised) {
                const std::string er = evRaisedArg(t0);
                if (!er.empty()) { a.push_back("--evraised"); a.push_back(er); }
            }

            {
                const std::string xt = xtrackArg(t0);
                if (!xt.empty()) { a.push_back("--xtrack"); a.push_back(xt); }
                { const std::string ct = camtrackArg(); if (!ct.empty()) { a.push_back("--camtrack"); a.push_back(ct); } }
            }
        }
        a.push_back("--start");
        a.push_back(arg);

        if (g_cfg.wavePulse > 1 && !g_waveRelaxed) {
            const int ea = edgeAgeAt(t0);
            if (ea >= 0) { a.push_back("--startedge"); a.push_back(std::to_string(ea)); }
        }
        addStartP2dx(a, r);
        addStartP2left(a, r, anchors::row(t0 - 1));
        addStartRHover2(a, t0);
        addStartAct2(a, r, g_plan, t0);
        addStartGmod(a, r);
        addStartRev(a, r);

        const std::string coinMask = g_cfg.coinRoute ? std::to_string(r->coins) : "";
        if (!coinMask.empty()) { a.push_back("--coinmask"); a.push_back(coinMask); }

        std::string itemBase;
        if ((g_cfg.coinRoute || g_cfg.worldGates) && r->item1 >= 0) {
            itemBase = std::to_string(r->item1) + ":" + std::to_string(r->cnt1);
            if (r->item2 >= 0)
                itemBase += "," + std::to_string(r->item2) + ":"
                          + std::to_string(r->cnt2);
            a.push_back("--itembase");
            a.push_back(itemBase);
        }

        const std::string ap = anchorPayloadAll(t0);
        if (!ap.empty()) { a.push_back("--anchor-state"); a.push_back(ap); }
        a.push_back(g_cfg.histRide ? "--anchorride" : "--no-anchorride");
        if (g_cfg.histBall728) a.push_back("--ballstakeseed");
        if (g_cfg.histSeed2) { a.push_back("--spinseed"); a.push_back("--shadowdashage"); }
        if (g_cfg.histSeed2 && g_cfg.histSlope2) a.push_back("--seedslope2");
        std::string band;
        if (r->pmax > r->pmin) {
            band = num(r->pmin) + "," + num(r->pmax);
            a.push_back("--startband");
            a.push_back(band);
        }

        writeResult("dpsolve:   [anchor] att=" + std::to_string(g_attempt)
                    + " --start " + arg
                    + (band.empty() ? "  (band guessed from x)" : "  --startband " + band)
                    + (ap.empty() ? "" : "  --anchor-state " + ap)
                    + (coinMask.empty() ? "" : "  --coinmask " + coinMask)
                    + (itemBase.empty() ? "" : "  --itembase " + itemBase));
        std::error_code ec;
        std::filesystem::remove(g_tailPath, ec);
        logSolverArgs(a);
        const DoomedAsk priorAsk = lastAsk;
        lastAsk.valid = false;
        const double work0 = g_autoRoundWork;
        const int fine0 = fineTries;
        const int rc = timedSolve(g_csv, a, "anchor");
        logTrigWindow("anchor");
        adoptCoinGates();
        if (rotQ) logRotSeedRead(t0, "anchor");
        if (g_cfg.dpSnapshot) {
            const std::string n = snapFile(g_tailPath);
            writeResult("dpsolve: output snap t0=" + std::to_string(t0) + " tail="
                        + (n.empty() ? std::string("-") : n + " " + fileSig(g_tailPath)));
        }
        dpbridge::SolveOutcome o = dpbridge::outcome();

        g_autoRoundWork += workDpCall() + workDpState() * (double)o.workStates;
        if (g_cfg.dpSecRent)
            writeResult("dpsolve:   [work] t0=" + std::to_string(t0) + " states="
                        + std::to_string(o.workStates));

        if (o.verdict == dpbridge::OutcomeCancelled) {
            int learnt = 0;
            if (!ckLearn(learnt)) {
                writeResult("dpsolve:   [check] the search was cancelled with no refuted "
                            "checkpoint waiting (the session is ending) - leaving the job");
                return false;
            }
            if (ckRung != rungIdx) { ckRung = rungIdx; ckRetries = 0; }
            if (++ckRetries <= kCkRetriesPerRung) {
                retriedT0 = t0;
                --rungIdx;
                continue;
            }
            writeResult("dpsolve:   [check] this rung was cancelled "
                        + std::to_string(kCkRetriesPerRung)
                        + " times - treating it as doomed and backing off");
            continue;
        }

        g_rjTailJoined = o.rejoinT >= 0;
        if (o.rejoinT >= 0) {
            char jb[224];
            if (o.rejoinBadT >= 0)
                snprintf(jb, sizeof(jb), "dpsolve:   [rejoin] joined the plan that last died at "
                         "t=%lld (its walk leaves the old one at t=%lld: %s)", o.rejoinT,
                         o.rejoinBadT, o.rejoinBadWhy ? o.rejoinBadWhy : "?");
            else
                snprintf(jb, sizeof(jb), "dpsolve:   [rejoin] joined the plan that last died at "
                         "t=%lld", o.rejoinT);
            writeResult(jb);
        }
        if (o.rejoinRefusedT >= 0) {
            char jr[224];
            snprintf(jr, sizeof(jr), "dpsolve:   [rejoin] refused the join at t=%lld: its walk died at t=%lld, %lld ticks past the join - "
                     "searched again without it (%lld refused in this call)", o.rejoinRefusedT, o.rejoinRefusedDieT,
                     o.rejoinRefusedDieT - o.rejoinRefusedT, o.rejoinRefusedN);
            writeResult(jr);
        }
        if (o.rejoinShortT >= 0) {
            char js[224];
            snprintf(js, sizeof(js), "dpsolve:   [rejoin] not joined at t=%lld: the old plan's inputs end at t=%lld, short of the goal and of this "
                     "call's end (%lld layers)", o.rejoinShortT, o.rejoinShortEndT, o.rejoinShortN);
            writeResult(js);
        }
        std::vector<InputCmd> cand;
        loadInputsFile(g_tailPath, cand, true, maskBefore(g_plan, t0));

        const bool haveFile = std::filesystem::exists(g_tailPath, ec);

        const bool forcedRung = (rungIdx < nForced);

        bool usable = haveFile
            && (o.verdict == dpbridge::OutcomeSolved
                || (forcedRung && o.verdict == dpbridge::OutcomePartial
                    && o.deepT > 0 && !cand.empty())
                || (!restartScale && o.verdict == dpbridge::OutcomePartial
                    && o.deepT > dt)

                || (restartScale && o.verdict == dpbridge::OutcomePartial
                    && o.deepT > 0 && o.deepX > (double)g_hudVerifiedX + 40.0));

        if (rungIdx == speedRung) {
            usable = haveFile && !cand.empty()
                     && (o.verdict == dpbridge::OutcomeSolved
                         || (o.verdict == dpbridge::OutcomePartial && o.deepX > g_needSpeedX + kSpeedTakePartial));

            char sb[300];
            snprintf(sb, sizeof(sb), "dpsolve:   [secspeed] the search from t=%lld (x=%.0f), no crossing of x=%.0f at "
                     "%.1fx: %s to t=%lld x=%.0f - %s", t0, (double)r->x, g_needSpeedX, g_needSpeedMul,
                     o.verdict == dpbridge::OutcomeSolved ? "SOLVED" : (o.verdict == dpbridge::OutcomePartial
                                                                           ? "PARTIAL" : "FAILED"),
                     o.deepT, o.deepX,
                     usable ? "taken" : "no route at another speed from this change");
            writeResult(sb);

            if (!usable && g_secPin < 0 && g_nsPinSaved > 0) g_secPin = g_nsPinSaved;
            g_nsPinSaved = -1;
        }

        char b[448];
        char deep[64] = "";
        if (o.deepT >= 0) snprintf(deep, sizeof(deep), " t=%lld x=%.0f", o.deepT, o.deepX);

        char rd[128] = "";
        if (o.resimDead > 0)

            snprintf(rd, sizeof(rd),
                     " resimdie=%lld@%lld/%s who=%d@(%.1f,%.1f)f%d/0x%08llx",
                     o.resimDead, o.resimFirst, o.resimWhy ? o.resimWhy : "?",
                     o.resimUid, o.resimObjX, o.resimObjY, o.resimFrame,
                     o.resimTrig);
        else if (o.resimDead == 0)

            snprintf(rd, sizeof(rd), " resimdie=0");
        else
            snprintf(rd, sizeof(rd), " resimdie=?");

        const std::string tailFp = cand.empty() ? std::string("0/-")
                                                : planFnv(cand);
        snprintf(b, sizeof(b),
                 "dpsolve:   [%s%s] rc=%d inputs=%zu capHits=%lld tail=%s%s%s",
                 o.verdict == dpbridge::OutcomeSolved ? "SOLVED"
                     : (o.verdict == dpbridge::OutcomePartial ? "PARTIAL" : "FAILED"),
                 deep, rc, cand.size(), o.capHits, tailFp.c_str(), rd,
                 usable ? "" : (!haveFile ? " - no tail written"
                              : (restartScale ? " - doomed, and this far back only a complete "
                                                "route is worth the prefix"
                                              : " - doomed, backing off")));
        writeResult(b);
        g_ladderAnswers += ";" + std::to_string(t0) + "=" + std::to_string((int)o.verdict) + "/" + std::to_string(o.deepT) + "/"
                           + std::to_string(o.capHits) + "/" + std::to_string(o.workStates) + "/" + tailFp;

        const unsigned long long stuckBoxes =
            o.needTrigMask & o.needTrigPassed & ~g_needTrigDropped;

        if (!usable && stuckBoxes && o.deepT <= 0 && g_secPin > 0
            && g_secPin < t0 && pinReleases < 8) {
            ++pinReleases;
            g_needTrigDropped |= stuckBoxes;
            snprintf(b, sizeof(b), "dpsolve:   the frontier was empty before tick 1 on a box this "
                     "anchor has already passed (mask 0x%llx), and the pin at t=%lld keeps every "
                     "rung past it - released, asking this rung again", stuckBoxes,
                     (long long)g_secPin);
            writeResult(b);
            retriedT0 = t0;
            --rungIdx;
            continue;
        }
        if (!usable && stuckBoxes && o.deepT <= 0 && !(g_needTrigSuspect & stuckBoxes)) {
            g_needTrigSuspect |= stuckBoxes;
            snprintf(b, sizeof(b), "dpsolve:   the frontier was empty before tick 1: the search "
                     "was told to enter a box this anchor has already passed (mask 0x%llx) - "
                     "noted, released only if the run stops getting anywhere", stuckBoxes);
            writeResult(b);
        }

        const unsigned long long aheadBoxes =
            o.needTrigMask & ~o.needTrigPassed & ~g_needTrigDropped & ~g_needTrigSuspect;
        if (!usable && aheadBoxes && o.deepT > 0) {
            g_needTrigSuspect |= aheadBoxes;
            snprintf(b, sizeof(b), "dpsolve:   a doomed rung was still being asked for boxes "
                     "ahead of it (mask 0x%llx) - noted, released only if the run stops getting "
                     "anywhere", aheadBoxes);
            writeResult(b);
        }

        if (!usable && haveFile && o.verdict == dpbridge::OutcomePartial
            && o.capHits == 0 && o.deepT > t0 && fineTries < kFineTriesPerLadder) {
            const AnchorRow* dr = anchors::row(dt);
            if (!dr) dr = anchors::row(dt - 1);
            const bool flying = dr && (dr->mode == 1 || dr->mode == 3);
            if (flying) {
                ++fineTries;
                const long long h = (dt - t0) + kFineLead;

                const long long fCeil = (long long)(g_cfg.dpFineCap > 0 ? g_cfg.dpFineCap : kFineCap);
                long long fCap = g_cfg.dpFineAdapt ? std::min<long long>(kCap, fCeil) : fCeil;
                for (;;) {
                std::vector<std::string> fa = a;
                for (const std::string& s : {std::string("--cap"), std::to_string(fCap),
                                             std::string("--shipyq"), num(kFineYq),
                                             std::string("--shipvq"), num(kFineVq),
                                             std::string("--inputgrid"), std::string("1"),
                                             std::string("--capladder"), std::string("0"),
                                             std::string("--horizon"), std::to_string(h)})
                    fa.push_back(s);
                std::filesystem::remove(g_tailPath, ec);
                const int frc = timedSolve(g_csv, fa, "fine");
                const dpbridge::SolveOutcome of = dpbridge::outcome();
                std::vector<InputCmd> fc;
                loadInputsFile(g_tailPath, fc, true, maskBefore(g_plan, t0));
                const bool fHave = std::filesystem::exists(g_tailPath, ec);

                const bool fUsable = fHave
                    && (of.verdict == dpbridge::OutcomeSolved
                        || (of.verdict == dpbridge::OutcomePartial && of.deepT > dt + 20));
                char fb[256];
                snprintf(fb, sizeof(fb),
                         "dpsolve:   [fine] t0=%lld horizon=%lld rc=%d %s t=%lld x=%.0f "
                         "capHits=%lld inputs=%zu%s", t0, h, frc,
                         of.verdict == dpbridge::OutcomeSolved
                             ? (of.horizonCut ? "SOLVED(horizon)" : "SOLVED")
                             : (of.verdict == dpbridge::OutcomePartial ? "PARTIAL" : "FAILED"),
                         of.deepT, of.deepX, of.capHits, fc.size(),
                         fUsable ? " - taken" : " - doomed too");
                writeResult(fb);
                if (g_cfg.dpFineAdapt) {
                    char fa2[96];
                    snprintf(fa2, sizeof(fa2), "dpsolve:   [fine] cap=%lld of %lld", fCap, fCeil);
                    writeResult(fa2);
                }
                if (fUsable) {
                    o = of;
                    cand = std::move(fc);
                    usable = true;
                    break;
                }
                if (!g_cfg.dpFineAdapt || of.capHits == 0 || fCap >= fCeil) break;
                fCap = std::min<long long>(fCap * 2, fCeil);
                }
            }
        }
        if (!usable) {
            if (retriedT0 != t0) {
                lastAsk.valid = true;
                lastAsk.t0 = t0;
                lastAsk.work = g_autoRoundWork - work0;
                lastAsk.fine = fineTries - fine0;
                lastAsk.tailFp = tailFp;
                lastAsk.capHits = o.capHits;
                lastAsk.workStates = o.workStates;
                lastAsk.verdict = (int)o.verdict;
                if (rungDupCheck && priorAsk.valid && priorAsk.t0 == t0) {
                    const bool same = priorAsk.tailFp == lastAsk.tailFp && priorAsk.capHits == lastAsk.capHits
                                      && priorAsk.workStates == lastAsk.workStates && priorAsk.verdict == lastAsk.verdict
                                      && priorAsk.fine == lastAsk.fine;
                    writeResult(std::string("dpsolve:   [rungdup-check] anchor t=") + std::to_string(t0) + " asked again: "
                                + (same ? "SAME" : "DIFFERENT") + " (tail " + priorAsk.tailFp + " / " + lastAsk.tailFp
                                + ", capHits " + std::to_string(priorAsk.capHits) + " / " + std::to_string(lastAsk.capHits)
                                + ", states " + std::to_string(priorAsk.workStates) + " / " + std::to_string(lastAsk.workStates)
                                + ", verdict " + std::to_string(priorAsk.verdict) + " / " + std::to_string(lastAsk.verdict)
                                + ", fine " + std::to_string(priorAsk.fine) + " / " + std::to_string(lastAsk.fine) + ")");
                }
            }
            continue;
        }
        tail = std::move(cand);
        chosenT = t0;
        chosenBackoff = bo;

        if (rungIdx == sizeRung && g_swPhase == 2) {
            g_swPhase = 3;
            sizeTaken = true;
            writeResult("dpsolve:   [secstate] the search from before the size change gave a plan at "
                        "the size the wall needs - no kept windows at this wall");
        }

        if (rungIdx == speedRung) speedTaken = true;

        g_mrArgs = a;
        g_mrOutcome = o;
        g_mrAnchorT = t0;

        {
            char tp[512];
            snprintf(tp, sizeof(tp), "%s/dp_tail_it%d_a%lld.txt", DATA_DIR,
                     g_iter, (long long)t0);
            writeInputsFile(tp, tail);
        }
        solvedTail = (o.verdict == dpbridge::OutcomeSolved);
        tailClaimsGoal = solvedTail && !o.horizonCut;

        if (rungIdx < nForced) g_followForced = 6;
        break;
    }
    if (chosenT < 0) {

        if (g_secPin > 0) {
            if (g_cfg.dpSecAuto && dt > g_secPin && !autoTried()) {
                writeResult("dpsolve:   every rung past the pin at t=" + std::to_string(g_secPin)
                            + " is spent - the pin stays, this wall goes to a section solve");
                g_autoPinOut = true;
            } else {
                writeResult("dpsolve:   every rung is before the pin at t="
                            + std::to_string(g_secPin) + " - dropping the pin");
                g_secPin = g_humanPin;
            }
        }
        return false;
    }

    std::vector<InputCmd> next;
    for (const InputCmd& c : g_plan) {
        if (c.step >= chosenT) break;
        next.push_back(c);
    }
    const size_t nPrefix = next.size();
    next.insert(next.end(), tail.begin(), tail.end());
    g_plan.swap(next);
    g_curBackoff = chosenBackoff;
    g_lastTailSolved = solvedTail;

    g_planClaimsGoal = tailClaimsGoal;
    g_anchorT = chosenT;
    g_anchorX = anchors::row(chosenT) ? anchors::row(chosenT)->x : 0.f;
    char b[224];
    snprintf(b, sizeof(b), "dpsolve:   re-anchored at t=%lld (backoff %d): %zu kept + %zu new "
             "= %zu inputs", chosenT, chosenBackoff, nPrefix, tail.size(), g_plan.size());
    writeResult(b);

    if (sizeTaken || speedTaken) {
        snprintf(b, sizeof(b), "dpsolve:   [%s] the plan from before the %s change replaces the "
                 "deepest plan: the depth to beat goes %lld -> %lld", sizeTaken ? "secstate" : "secspeed",
                 sizeTaken ? "size" : "speed", g_bestDeath, chosenT);
        writeResult(b);

        if (speedTaken && !sizeTaken && g_cfg.dpNeedSpeed && !g_retired.active && g_bestDeath >= 0) {
            g_retired = RetiredBest{true, g_best, g_bestDeath, g_bestDeathX, -1.f, 0};
            snprintf(b, sizeof(b), "dpsolve:   [secspeed] the plan GD flew to t=%lld x=%.0f is kept: flown again if the "
                     "switched plan is still short of it after %d rounds without getting 100 px farther",
                     g_bestDeath, (double)g_bestDeathX, g_cfg.dpRetireStall);
            writeResult(b);
        }
        g_best = g_plan;
        g_bestDeath = chosenT;
        setRankBest();
        g_bestDeathX = g_anchorX;
        g_spentAnchors.clear();
    }
    return true;
}

inline void modelReanchor() {
    static constexpr int kMrRungs[] = {6, 24, 96, 240};
    std::error_code ec;
    const std::string dir = std::string(DATA_DIR) + "/";
    const std::string planF = dir + "dp_mr_plan.txt";
    const std::string replayOut = dir + "dp_mr_replay";
    long long anchorT = g_mrAnchorT;
    auto withArg = [](std::vector<std::string> a, const std::string& flag, const std::string& v) {
        for (size_t i = 0; i + 1 < a.size(); ++i)
            if (a[i] == flag) { a[i + 1] = v; return a; }
        a.push_back(flag);
        a.push_back(v);
        return a;
    };
    char b[384];
    for (int it = 1; it <= g_cfg.dpModelReanchor; ++it) {
        const dpbridge::SolveOutcome& o = g_mrOutcome;
        const bool usableVerdict = o.verdict == dpbridge::OutcomeSolved
                                || o.verdict == dpbridge::OutcomePartial;
        if (!usableVerdict || o.resimDead <= 0 || o.resimFirst <= anchorT) return;
        const long long tm = o.resimFirst;
        if (o.resimKind != 0) {
            snprintf(b, sizeof(b), "dpsolve:   [mr] the walk dies at t=%lld of %s, not physics (kind %d) "
                     "- left to the game", tm, o.resimWhy ? o.resimWhy : "?", o.resimKind);
            writeResult(b);
            return;
        }

        if (o.verdict == dpbridge::OutcomePartial && tm + kMrRungs[0] >= o.deepT) return;
        snprintf(b, sizeof(b), "dpsolve:   [mr] round %d: the walk from t=%lld dies at t=%lld (%s, uid %d) "
                 "- %s reached t=%lld", it, anchorT, tm, o.resimWhy ? o.resimWhy : "?", o.resimUid,
                 o.verdict == dpbridge::OutcomeSolved ? "SOLVED" : "PARTIAL", o.deepT);
        writeResult(b);
        if (!writeInputsFile(planF, g_plan)) {
            writeResult("dpsolve:   [mr] could not write " + planF + " - stopping");
            return;
        }
        bool advanced = false;

        long long tm2 = tm;
        bool retargeted = false;
        for (size_t ri = 0; ri < std::size(kMrRungs); ++ri) {
            const int bo = kMrRungs[ri];
            const long long ts = tm2 - bo;
            if (ts <= anchorT) break;
            const std::string stateF = dir + "dp_mr_it" + std::to_string(g_iter) + "_r"
                                     + std::to_string(it) + "_t" + std::to_string(ts) + ".state";
            std::vector<std::string> ra = withArg(g_mrArgs, "--out", replayOut);
            ra.push_back("--replay");
            ra.push_back(planF);
            ra.push_back("--dumpstate");
            ra.push_back(std::to_string(ts) + ":" + stateF);
            std::filesystem::remove(stateF, ec);
            const int rrc = timedSolve(g_csv, ra, "mrdump");
            const dpbridge::SolveOutcome ro = dpbridge::outcome();
            if (ro.dumpT != ts || ro.dumpStart.empty() || !std::filesystem::exists(stateF, ec)) {
                const bool retarget = !retargeted && ro.replayDiedT > anchorT && ro.replayDiedT <= ts;
                snprintf(b, sizeof(b), "dpsolve:   [mr]   t=%lld: the replay wrote no state (rc=%d, it "
                         "died at t=%lld) - %s", ts, rrc, ro.replayDiedT,
                         retarget ? "the rungs count from the replay's death" : "next rung");
                writeResult(b);
                if (retarget) {
                    retargeted = true;
                    tm2 = ro.replayDiedT;
                    ri = (size_t)-1;
                }
                continue;
            }
            std::vector<std::string> sa = withArg(g_mrArgs, "--start", ro.dumpStart);
            sa = withArg(sa, "--start-state", stateF);

            if (std::filesystem::exists(replayOut + ".trace.csv", ec)) sa = withArg(sa, "--xtrackwalk", replayOut + ".trace.csv");

            if (g_cfg.dpMrHorizon > 0) sa = withArg(sa, "--horizon", std::to_string((tm2 - ts) + (long long)g_cfg.dpMrHorizon));
            std::filesystem::remove(g_tailPath, ec);
            logSolverArgs(sa);
            const int src = timedSolve(g_csv, sa, "mranchor");
            const dpbridge::SolveOutcome so = dpbridge::outcome();
            std::vector<InputCmd> tail;
            const bool have = std::filesystem::exists(g_tailPath, ec)
                           && loadInputsFile(g_tailPath, tail, true, maskBefore(g_plan, ts));
            const long long newDeath = so.resimDead > 0 ? so.resimFirst
                                                       : std::numeric_limits<long long>::max();
            const bool applied = so.startStateT == ts;
            const bool usable = have && applied && newDeath > tm2
                && (so.verdict == dpbridge::OutcomeSolved
                    || (so.verdict == dpbridge::OutcomePartial && so.deepT > tm2));
            snprintf(b, sizeof(b), "dpsolve:   [mr]   t=%lld (rung %d, replay died t=%lld): rc=%d %s t=%lld "
                     "walk %s%s%s", ts, bo, ro.replayDiedT, src,
                     so.verdict == dpbridge::OutcomeSolved
                         ? (so.horizonCut ? "SOLVED(horizon)" : "SOLVED")
                         : (so.verdict == dpbridge::OutcomePartial ? "PARTIAL" : "FAILED"),
                     so.deepT,
                     so.resimDead > 0 ? ("dies t=" + std::to_string(so.resimFirst)).c_str() : "clean",
                     applied ? "" : " (STATE NOT APPLIED)",
                     usable ? " - taken" : "");
            writeResult(b);
            if (!usable) continue;
            std::vector<InputCmd> next;
            for (const InputCmd& c : g_plan) {
                if (c.step >= ts) break;
                next.push_back(c);
            }
            const size_t nPrefix = next.size();
            next.insert(next.end(), tail.begin(), tail.end());
            g_plan.swap(next);
            g_lastTailSolved = so.verdict == dpbridge::OutcomeSolved;
            g_planClaimsGoal = g_lastTailSolved && !so.horizonCut;
            {
                char tp[512];
                snprintf(tp, sizeof(tp), "%s/dp_tail_it%d_mr%lld.txt", DATA_DIR, g_iter, ts);
                writeInputsFile(tp, tail);
            }
            snprintf(b, sizeof(b), "dpsolve:   [mr] re-anchored on the model at t=%lld: %zu kept + %zu new "
                     "= %zu inputs", ts, nPrefix, tail.size(), g_plan.size());
            writeResult(b);
            g_mrArgs = sa;
            g_mrOutcome = so;
            anchorT = ts;
            advanced = true;
            break;
        }
        if (!advanced) {
            writeResult("dpsolve:   [mr] no rung got past t=" + std::to_string(tm2)
                        + " - the plan goes to the game as it is");
            return;
        }
    }
}

inline std::string planFnv(const std::vector<InputCmd>& p) {
    uint64_t h = 1469598103934665603ULL;
    for (const InputCmd& c : p) {

        const uint64_t v = (uint64_t)c.step * 2u + (uint64_t)(c.down ? 1 : 0) + (c.p2 ? (1ULL << 40) : 0ULL);
        for (int i = 0; i < 8; ++i) {
            h ^= (uint8_t)(v >> (i * 8));
            h *= 1099511628211ULL;
        }
    }
    char out[48];
    snprintf(out, sizeof(out), "%zu/%08x", p.size(),
             (unsigned)(h & 0xffffffffULL));
    return out;
}

enum JobKind { JobFirstSolve = 0, JobLadder = 1, JobSeedPlan = 2, JobRestorePlan = 3 };

inline void reapOrphanedJob(int gen) {
    if (!g_running.load() || !g_finished.load() || g_resultGeneration != gen) return;
    const bool live = g_started && !g_sessionOver;
    if (live && gen == g_generation.load()) return;
    g_running = false;
    g_finished = false;
    writeResult("dpsolve: a job finished after its session ended - its result dropped (gen "
                + std::to_string(gen) + ", now " + std::to_string(g_generation.load()) + ")");

    if (!live) releaseSolveMemory("job end");
    else dpbridge::releaseCaches();
    memCensus("job reaped");
}

inline void spawn(int kind, long long arg, const char* phase) {
    g_running = true;
    g_finished = false;
    g_rc = -1;
    g_haveNewPlan = false;
    g_ladderAnswers.clear();

    g_ckFlying = false;
    g_ckInstalled = false;
    g_ckCall = 0;
    g_ckIndex = 0;
    g_ckT0 = -1;
    g_ckEnd = -1;
    g_ckPlan.clear();
    g_ckBase = g_plan;
    g_ckFlights = g_ckPassed = g_ckDeaths = 0;
    g_ckObs = CkObs{};
    g_ckObsSkipped = 0;
    {
        std::lock_guard<std::mutex> g(g_ckMx);
        g_ckDeath = CkDeath{};
        g_ckDeaf.clear();
    }
    dpbridge::cancelSearch(false);    g_t0 = std::chrono::steady_clock::now();
    g_dpSolving = true;

    g_paused = true;
    g_hudPhase = phase;
    const int gen = g_generation.load();
    std::thread([kind, arg, gen]() {
        bool ok = false;
        try {
            if (kind == JobFirstSolve) {

                if (!solver::g_levelFlagsWritten) {
                    constexpr auto kLimit = std::chrono::seconds(10);
                    const auto from = std::chrono::steady_clock::now();
                    while (!solver::g_levelFlagsWritten && gen == g_generation.load()
                           && std::chrono::steady_clock::now() - from < kLimit)
                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from).count();
                    writeResult(solver::g_levelFlagsWritten
                                    ? "dpsolve: levelflags wait " + std::to_string(ms) + " ms"
                                    : "dpsolve: levelflags wait gave up after " + std::to_string(ms)
                                          + " ms - the level flags are unknown to this solve");
                }

                bool cancelledOut = false;
                bool fromFlight = false;
                for (int tries = 0;; ++tries) {
                    std::error_code ec;
                    std::filesystem::remove(g_planPath, ec);

                    std::vector<std::string> a0 = baseArgs(g_planPath, g_startX);
                    addFirstStart(a0);
                    if (g_cfg.dpRotSeedHead && g_cfg.dpRotSeed > 0 && !rotQueueRequested()) {
                        a0.insert(a0.end(), {"--rotqueue", "--startrotq", "0,0"});
                        writeResult("dpsolve: rotseed: site=head queue=given seed=0,0 (cfg dprotseedhead)");
                    }
                    logSolverArgs(a0);
                    g_rc = timedSolve(g_csv, a0, "first");
                    g_autoRoundWork += workDpCall()
                                       + workDpState() * (double)dpbridge::outcome().workStates;
                    logTrigWindow("head");
                    adoptCoinGates();
                    if (dpbridge::outcome().verdict != dpbridge::OutcomeCancelled) break;

                    if (g_cfg.dpCheckFirst) {
                        CkDeath d;
                        {
                            std::lock_guard<std::mutex> g(g_ckMx);
                            if (g_ckDeath.ready) {
                                d = std::move(g_ckDeath);
                                g_ckDeath = CkDeath{};
                            }
                        }
                        dpbridge::cancelSearch(false);
                        if (d.ready) {
                            g_plan = d.plan;
                            writeInputsFile(g_planPath, g_plan);
                            fromFlight = true;
                            char fb[240];
                            snprintf(fb, sizeof(fb), "dpsolve:   [checkfirst] the first solve "
                                     "stopped at its flight's death t=%lld (checkpoint #%zu, "
                                     "t0=%lld..%lld) - that flight is the first plan", d.deathT,
                                     d.index, d.t0, d.end);
                            writeResult(fb);
                            break;
                        }
                    }
                    int learnt = 0;
                    if (!ckLearn(learnt) || tries + 1 >= kCkRetriesPerRung) {
                        writeResult("dpsolve:   [check] the first solve was cancelled and is not "
                                    "being retried");
                        cancelledOut = true;
                        break;
                    }
                }

                if (!fromFlight && !cancelledOut) {
                    loadInputsFile(g_planPath, g_plan);
                    std::error_code fe;
                    ok = std::filesystem::exists(g_planPath, fe);
                } else {
                    ok = fromFlight;
                }

                g_planClaimsGoal = !fromFlight && ok
                                   && dpbridge::outcome().verdict == dpbridge::OutcomeSolved
                                   && !dpbridge::outcome().horizonCut;
            } else if (kind == JobSeedPlan) {
                g_rc = 0;
                ok = loadInputsFile(g_cfg.dpSeedPlan, g_plan, true);

                g_planClaimsGoal = ok;
            } else if (kind == JobRestorePlan) {
                g_rc = 0;
                ok = loadInputsFile(g_restorePlanPath, g_plan, true);
                g_planClaimsGoal = false;
            } else {

                const bool flown = g_lastDeath >= 0;
                writeInputsFile(g_planPath, flown ? g_flownPlan : g_plan);

                {
                    char fb[128];
                    snprintf(fb, sizeof(fb), "dpsolve:   [resim] it=%d plan=%s",
                             g_iter,
                             planFnv(flown ? g_flownPlan : g_plan).c_str());
                    writeResult(fb);
                }

                const int fixBefore = g_fixupCount;

                recordFixups(g_lastDeathPhys >= 0 ? g_lastDeathPhys : g_lastDeath);

                {
                    std::vector<std::pair<long long, int>> fe;
                    for (const InputCmd& c : (flown ? g_flownPlan : g_plan))
                        fe.emplace_back((long long)c.step, c.down ? 1 : 0);
                    writeResult(dpbridge::runVerified(
                        fe, g_lastDeathPhys >= 0 ? g_lastDeathPhys : g_lastDeath,
                        (double)g_lastDeathX, false, g_verifyDivT));
                }

                const bool rankedAway = g_lastDeathPhys >= 0 && g_lastDeathPhys != g_lastDeath;
                if (g_fixupCount > fixBefore && rankedAway)
                    writeResult("dpsolve:   the model learnt something past the coin this death was "
                                "ranked at - the ladder keeps its rung");

                const bool wallCapped = g_cfg.dpLearnResets >= 0
                                        && g_learnResetWall == g_bestDeath
                                        && g_learnResets >= g_cfg.dpLearnResets;
                if (g_fixupCount > fixBefore && !rankedAway && wallCapped) {
                    char lb[200];
                    snprintf(lb, sizeof(lb), "dpsolve:   the model learnt something again at the "
                             "wall t=%lld (%d reset%s there already) - the ladder keeps its rung",
                             g_bestDeath, g_learnResets, g_learnResets == 1 ? "" : "s");
                    writeResult(lb);
                }
                if (g_fixupCount > fixBefore && !rankedAway && !wallCapped) {

                    if (g_learnResetWall != g_bestDeath) g_learnResets = 0;
                    g_learnResetWall = g_bestDeath;
                    ++g_learnResets;
                    g_spentAnchors.clear();
                    g_curBackoff = kBackOff;
                    writeResult("dpsolve:   the model learnt something - every anchor is worth "
                                "another look, starting from the shallowest");
                }

                AutoWindow aw;
                if (g_autoRecordThenRung && autoWindow(aw, autoLevel())) {
                    ok = false;
                } else {
                    g_autoRecordThenRung = false;
                    ok = runLadder(arg);

                    if (ok && g_cfg.dpModelReanchor > 0) modelReanchor();
                }
            }
        } catch (...) {
            ok = false;
        }
        g_haveNewPlan = ok;
        g_resultGeneration = gen;
        g_finished = true;

        Loader::get()->queueInMainThread([gen] { reapOrphanedJob(gen); });
    }).detach();
}

inline bool spawnIsModelDefault(const AnchorRow& r) {
    return std::fabs(r.x) < 0.01f && std::fabs(r.y - 105.f) < 0.01f && r.mode == 0
        && r.flip == 0 && r.mini == 0 && r.dual == 0 && r.gframe == 0
        && std::fabs(r.speed - 0.9f) < 1e-3f;
}

inline std::string g_firstStart, g_firstBand;

inline void prepareFirstStart() {
    g_firstStart.clear();
    g_firstBand.clear();
    const AnchorRow& r = g_spawnRow;
    if (!r.valid || spawnIsModelDefault(r)) return;
    g_firstStart = startArg(1, r, 0);
    if (r.pmax > r.pmin) g_firstBand = num(r.pmin) + "," + num(r.pmax);
    char b[400];
    snprintf(b, sizeof(b), "dpsolve:   [spawn] GD starts the player at x=%.3f y=%.3f mode=%d "
             "mini=%d flip=%d dual=%d speed=%.3f frame=%d, not where the model does (a 1x cube "
             "at 0,105) - the first solve starts from GD's tick 1: --start %s%s%s",
             (double)r.x, (double)r.y, r.mode, r.mini, r.flip, r.dual, (double)r.speed, r.gframe,
             g_firstStart.c_str(), g_firstBand.empty() ? "" : " --startband ",
             g_firstBand.c_str());
    writeResult(b);
}

inline void addFirstStart(std::vector<std::string>& a) {
    if (g_firstStart.empty()) return;
    a.push_back("--start");
    a.push_back(g_firstStart);
    if (!g_firstBand.empty()) {
        a.push_back("--startband");
        a.push_back(g_firstBand);
    }
}

inline void beginFirstAttempt() {
    prepareFirstStart();
    if (resumestore::g_resumed)
        writeResult("resumed: this solve goes on from the partial solution a stopped one saved (" + g_cfg.dpSeedPlan
                    + ") - an explicit resume of the same lineage, not a cold solve");
    if (!g_cfg.dpSeedPlan.empty()) {
        writeResult("dpsolve: seeding the plan from " + g_cfg.dpSeedPlan
                    + " instead of solving for it - the game still verifies it for real");
        spawn(JobSeedPlan, 0, "verifying a seeded plan before searching from where it lands");
    } else {
        spawn(JobFirstSolve, 0, "the level is held still until the plan is ready");
    }
}

inline bool refuseIfPlatformer(GJBaseGameLayer* l) {
    bool plat = l->m_isPlatformer;
    if (auto* pl = PlayLayer::get())
        if (pl->m_level && pl->m_level->isPlatformer()) plat = true;
    if (!plat) return false;
    if (g_sessionOver) return true;
    const char* note =
        "gdsolver: this is a PLATFORMER level - not solving it";
    writeResult("dpsolve: refusing - a platformer has steering and no forced "
                "scroll, so \"the input at tick t\" does not describe the run. "
                "The solver is not wrong here, it does not apply. Nothing was "
                "searched and no plan was produced.");
    notify::show(note, NotificationIcon::Error, 6.f);
    g_paused = true;
    endSession("platformer_unsupported");
    return true;
}

inline std::string cfgDiffLine(const std::string& defs, const std::string& now) {
    auto split = [](const std::string& s) {
        std::vector<std::pair<std::string, std::string>> v;
        std::istringstream in(s);
        for (std::string tok; in >> tok;) {
            const size_t eq = tok.find('=');
            v.emplace_back(tok.substr(0, eq), eq == std::string::npos ? "" : tok.substr(eq + 1));
        }
        return v;
    };
    std::map<std::string, std::string> d;
    for (auto& kv : split(defs)) d.insert(std::move(kv));
    std::string out;
    for (const auto& [k, v] : split(now)) {
        const auto it = d.find(k);
        if (it != d.end() && it->second == v) continue;
        if (!out.empty()) out += ' ';
        out += k + "=" + v + "(" + (it == d.end() ? std::string("?") : it->second) + ")";
    }
    return out.empty() ? "-" : out;
}

inline void start(GJBaseGameLayer* l) {
    if (!l) return;
    if (refuseIfPlatformer(l)) return;

    if (!g_cfgRemoved.empty()) {
        for (const auto& m : g_cfgRemoved) writeResult("cfg: " + m);
        writeResult("dpsolve: refused - autorun.cfg names " + std::to_string(g_cfgRemoved.size())
                    + " removed key(s)");
        g_paused = true;
        endSession("removed_cfg");
        return;
    }

    ++g_generation;
    if (g_running.load()) {

        g_pendingLayer = l;
        g_paused = true;
        writeResult("dpsolve: start queued behind a job still running");
        return;
    }
    g_pendingLayer = nullptr;

    if (levelslice::maybeSlice(l)) return;
    std::vector<InputCmd> carried;

    if (levelslice::takeLight(carried)) {
        std::sort(carried.begin(), carried.end(),
                  [](const InputCmd& a, const InputCmd& c) { return a.step < c.step; });
        g_plan = std::move(carried);
        g_cfg.inputs = g_plan;
        g_paused = false;
        writeResult("dpsolve: " + std::string(levelslice::g_phase == levelslice::Verifying
                                                  ? "check flight on the level itself"
                                                  : levelslice::g_phase == levelslice::RefFlight
                                                        ? "first-attempt flight on a fresh copy"
                                                        : "back on the copy, where the loop was")
                    + " (" + std::to_string(g_plan.size()) + " inputs, round "
                    + std::to_string(g_iter) + ")");
        return;
    }

    const bool carry = levelslice::takeCarry(carried);

    if (!carry) captureSecsolveSettings();

    if (!carry) {
        std::string why;
        if (!dpbridge::runBegin(g_cfg.levelId, (unsigned long long)g_cfg.dpSeed, why)) {
            writeResult("dprun: refused - " + why);
            g_paused = true;
            endSession("run_carryover");
            return;
        }
        writeResult("dprun: begin level=" + std::to_string(g_cfg.levelId) + " seed="
                    + std::to_string(g_cfg.dpSeed));

        {
            std::error_code ec;
            try {
                for (const auto& e : std::filesystem::directory_iterator(DATA_DIR, ec))
                    if (e.path().filename().string().rfind("dp_camtrack_", 0) == 0) std::filesystem::remove(e.path(), ec);
            } catch (const std::exception&) {}
        }

        if (!g_cfg.areaVar) {
            std::error_code ec;
            std::filesystem::remove(std::filesystem::path(DATA_DIR) / "areavar.txt", ec);
        }

        if (std::find(g_cfg.dpArgs.begin(), g_cfg.dpArgs.end(), std::string("--collevent")) == g_cfg.dpArgs.end()) {
            std::error_code ec;
            std::filesystem::remove(std::filesystem::path(DATA_DIR) / "collblocks.txt", ec);
        }
    }

    if (solver::g_objRectsLayer == l && !solver::g_objRectsText.empty()) {
        g_csv = std::move(solver::g_objRectsText);
        solver::forgetObjRectsText();
    } else {
        g_csv = solver::objRectsText(l);
    }
    g_csvSig = bytesSig(g_csv);

    {
        const dpbridge::LevelStats st = dpbridge::statsFromCsv(g_csv);
        if (!st.unsupported.empty()) {
            writeResult("dpsolve: unsupported level - " + st.unsupported
                        + ". Nothing was searched and no plan was produced.");
            notify::show("gdsolver: unsupported level - " + st.unsupported,
                         NotificationIcon::Error, 6.f);
            g_paused = true;
            endSession("unsupported_level");
            return;
        }
    }
    loadModePortals(g_csv);
    loadRotObjs(g_csv);
    rotSeedLevelReset();
    if (g_cfg.dpRotSeed > 0 && rotQueueRequested()) {
        writeResult("dpsolve: cfg dprotseed REFUSED - cfg dparg=--rotqueue already runs the "
                    "queue on every call; dprotseed is off for this session");
        g_cfg.dpRotSeed = 0;
    }
    g_triedMissedPortal = false;
    g_modeMismatchT = -1; g_modeMismatchGd = -1;
    g_forceAnchorT = -1;

    dpbridge::checkSubscribe(g_cfg.dpCheck);
    dpbridge::cancelSearch(false);

    g_plainBesideMode = g_cfg.dpPlainBeside >= 0 ? g_cfg.dpPlainBeside : 0;
    if (g_plainBesideMode == 3)
        writeResult("dpsolve: solving under the gamble (dpplainbeside=3): the plain search is "
                    "taken as soon as it will do, so this run is not reproducible");
    g_planPath = std::string(DATA_DIR) + "/dp_plan.txt";
    g_tailPath = std::string(DATA_DIR) + "/dp_tail.txt";

    g_fixupPath = std::string(DATA_DIR) + "/dp_fixups.txt";
    g_fixupNoopPath = std::string(DATA_DIR) + "/dp_fixups_noop.txt";
    g_groupsPath = std::string(DATA_DIR) + "/dp_groups.txt";
    g_groupsDeepPath = std::string(DATA_DIR) + "/dp_groups_deep.txt";
    g_groupsBootPath = std::string(DATA_DIR) + "/dp_groups_boot.txt";

    if (!carry) {
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(DATA_DIR, ec)) {
            const std::string n = e.path().filename().string();
            if (n.rfind("dp_died_it", 0) == 0 || n.rfind("dp_tail_it", 0) == 0
                || n.rfind("dp_band_it", 0) == 0 || n.rfind("dp_groups_it", 0) == 0
                || n.rfind("dp_fixin_", 0) == 0 || n.rfind("dp_attempt_it", 0) == 0)
                std::filesystem::remove(e.path(), ec);
        }
    }
    {
        std::error_code ec;

        if (!carry) {
            std::filesystem::remove(g_fixupPath, ec);
            std::filesystem::remove(g_fixupNoopPath, ec);
        }

        std::filesystem::remove(g_groupsPath, ec);
        std::filesystem::remove(g_groupsDeepPath, ec);
        std::filesystem::remove(g_groupsBootPath, ec);
    g_sigKnown.clear();

        std::filesystem::remove(std::string(DATA_DIR) + "/grouptrace_last.txt", ec);
    }
    if (!carry) {
        g_fixupCount = 0;
        g_fixupNoop = 0;
    }
    g_groupsDepth = -1;
    g_groupsSerial = -1;
    g_groupsTouchArg.clear();
    g_trailGroupsBySig.clear();
    g_trailGroupsNamed.clear();
    g_trailGroupsIter = -1;
    g_trailGroupsRemoved = g_trailGroupsRemovedBytes = 0;
    g_fixinPending = false;
    g_solveGroupsSig.clear();
    g_groupsX.clear();
    g_coinWall = -1;
    g_coinWallCoin = -1;
    g_coinWallPlan.clear();
    g_groupsDeepX.clear();
    g_groupsBootX.clear();
    g_retimeLeftOut = 0;
    g_deepActive = false;
    g_bootSpawnOnly = false;
    g_bootPinRows.clear();
    g_switchTablePath.clear();
    g_probeBody = 0;
    g_probeDepth = 0;
    g_recordAttempt = false;
    g_deepDoneAt = -1;
    g_recordKind = RecNone;
    g_recordRequest = false;
    g_coldRestarted = false;
    g_waveRelaxed = false;
    g_waveRelaxedX = -1.f;
    g_escalations = 0;
    g_capTier = 0;
    g_capEnvNow = false;
    g_ladderAnswers.clear();
    g_exhaustedAnswers.clear();
    g_searchNoted = false;
    g_needTrigDropped = 0;
    g_needTrigSuspect = 0;
    g_spentAnchors.clear();
    g_learnResetWall = -1;
    g_learnResets = 0;

    if (!carry) {
        g_phantomHits.clear();
        g_phantomScale.clear();
        g_phantomBands.clear();
        g_phantomLifted = false;
    }
    g_voidLowRead = false;
    g_voidLow.clear();
    g_voidDt = -1;
    g_voidT0 = -1;
    g_voidX0 = 0.f;
    g_killVetoIter = -1;
    g_forcePortalBand.clear();
    g_cfg.noDeath = false;

    g_horizonFull = g_cfg.dpHorizon;
    if (g_horizonFull <= 0) {
        g_horizonFull = (int)(solver::g_levelMaxX) + 2000;
        if (g_horizonFull < 3000) g_horizonFull = 3000;
    }
    g_horizon = g_horizonFull;

    g_horizonNow = g_horizonFull;

    g_horizonFullAsked = false;
    g_newGimmickX.clear();
    g_startX = 0.0;
    if (l && l->m_player1) g_startX = l->m_player1->getPositionX();
    if (l && l->m_objects) {
        for (unsigned i = 0; i < l->m_objects->count(); ++i) {
            auto* o = static_cast<GameObject*>(l->m_objects->objectAtIndex(i));
            if (o && isNewGimmick(o->m_objectID, (int)o->m_objectType))
                g_newGimmickX.push_back((float)o->m_positionX);
        }
        std::sort(g_newGimmickX.begin(), g_newGimmickX.end());
    }
    if (g_cfg.dpContentHorizon) {
        char hb[200];
        snprintf(hb, sizeof(hb), "dpsolve:   [content] %zu objects newer than 1.7 (first at x=%.0f) "
                 "- the first solve plans %d ticks of %d", g_newGimmickX.size(),
                 g_newGimmickX.empty() ? -1.0 : (double)g_newGimmickX.front(),
                 horizonFor(g_startX), g_horizonFull);
        writeResult(hb);
    }
    g_wallRepeats = 0;
    g_triedWholeLevel = false;
    g_wideStarted = false;
    g_wideNow = false;
    g_prevFlownFnv.clear();
    g_prevFlownDeath = -1;
    g_roundRepeated = false;
    g_flownDeaths.clear();
    g_rjAfterTick = -1;
    g_rjTailJoined = false;
    g_rjOldIsJoin = false;
    g_rjKeepTarget = false;
    {
        std::error_code ec;
        std::filesystem::remove(rejoinTracePath(), ec);
    }
    g_stallRuns = 0;
    g_needUnseen = false;
    if (!carry) g_iter = 0;
    g_plan.clear();

    g_best.clear();
    g_flownPlan.clear();
    g_bestDeath = -1;
    g_bestDeathX = 0.f;
    g_bestIsSky = false; g_preSkyPlan.clear(); g_preSkyDeath = -1; g_preSkyKey.clear(); g_preSkyX = 0.f; g_skyBanKey.clear();
    g_bestKey.clear(); g_coinWallKey.clear(); g_curDeathKey.clear();
    g_autoKey.clear(); g_autoTriedKey.clear(); g_nsKey.clear(); g_laneKey.clear(); g_secEpisodeKey.clear();

    g_secPin = g_humanPin;
    g_secPinWall = -1;
    g_secRung = false;
    g_autoWall = -1;
    g_autoWallRounds = 0;
    g_autoWallWork = 0.0;
    g_autoRoundWork = 0.0;
    g_secEpisodeWork = 0.0;
    g_secEpisodeReach = -1;
    g_secEpisodeRungs = 0;
    g_secEpisodeMisses = 0;
    g_secSkipped = 0;
    g_autoRungWork = 0.0;
    g_autoRungN = 0;
    g_autoHead = -1;
    g_autoNoRec = 0;
    g_autoRecNow = 0;
    g_autoTriedWall = -1;
    g_autoTries = 0;
    g_autoLastT0 = -1;
    g_autoCapTier = 0;
    g_autoLastDrawn = false;
    g_autoLastWin = AutoWindow{};
    g_autoLastFound = true;
    g_autoLastCapBound = false;
    g_autoPinOut = false;
    g_autoChain = 0;
    g_autoRecordThenRung = false;
    g_autoRecordWhy.clear();
    g_swWall = -1;
    g_swPhase = 0;
    g_swEvent = -1;
    g_swSize = -1;
    g_swTier = 0;
    g_swWin = AutoWindow{};
    g_reqSize = -1;
    g_reqFrom = -1;
    g_reqUntil = -1;
    g_needSize = -1;
    g_needSizeT = g_needSizeFrom = g_needSizeUntil = -1;
    g_needSizeRung = false;
    g_nsWall = -1;
    g_nsChanges.clear();
    g_nsKind.clear();
    g_needKindGmod = false;
    g_nsNext = 0;
    g_needSpeedMul = 0.0;
    g_needSpeedX = -1.0;
    g_needSpeedFrom = g_needSpeedUntil = -1;
    g_needSpeedRung = false;
    g_speedLockX = -1.0;
    g_laneWall = -1;
    g_laneFirstSaid = false;
    g_nsPinSaved = -1;
    g_retired = RetiredBest{};
    g_lastDeath = -1;
    g_coinMissPending = false;
    g_lastDeathCoinMiss = false;
    g_coinMissPostPending = false;
    g_postMissCoin = -1;
    g_postCoins = 0;
    for (long long& t : g_postCoinT) t = -1;
    g_routeNeedUid = -1;
    g_routeNeedDeath = -1;
    g_routeEngaged = 0;
    for (int& n : g_routeRounds) n = 0;
    route::g_onTickDeepest.assign(route::g_prereq.size(), -1);
    g_lastDeathPhys = -1;
    if (!carry) g_coinMarginNow = 0.0;
    g_planClaimsGoal = false;
    g_deathRuns.clear();
    g_deathRunsKey.clear();
    g_wallKeyLast.clear();
    g_wallAgain = false;
    g_wallGroupsLast = "-";
    g_curBackoff = kBackOff;
    g_lastTailSolved = false;
    g_followSolved = 0;
    g_followPeak = -1;
    g_followForced = 0;
    g_anchorT = -1;
    g_phaseLabelsLive = true;
    g_lastDeathX = 0.f;

    g_stop = false;
    g_showRequest = false;
    g_dpShowSolution = false;
    g_psnapPlayerWritten = false;

    g_maxPlayYLive = 0.f;
    g_argsLogged = false;
    g_argsLast.clear();
    anchors::reset();
    cpflight::reset();
    g_solveMemHeld = true;
    if (!carry) cpflight::resetCounts();
    g_cpFlightSummary = &cpflight::summary;
    g_spawnRow = AnchorRow{};
    t285Mark("dpsolve start(): the Solve's own start begins");
    writeResult("dpsolve: " + std::string(carry ? "resume" : "start") + " level="
                + std::to_string(g_cfg.levelId)
                + " csv=" + std::to_string(g_csv.size()) + " bytes horizon="
                + std::to_string(g_horizon));

    {
        const std::string eff = effcfg::modCfg();
        writeResult("cfgeff: " + eff);
        writeResult("cfgdiff: " + (g_cfgDefaults.empty()
                                       ? std::string("(no autorun.cfg was read, no defaults to compare)")
                                       : cfgDiffLine(g_cfgDefaults, eff)));
        writeResult("dpdefaults: " + dpbridge::defaultsProfile());
    }
    {
        const std::string note = tickrate::refresh();
        if (secsolve::g_dt == 1.0 / tickrate::kDefaultTicksPerSecond) secsolve::g_dt = 1.0 / tickrate::kTicksPerSecond;
        writeResult("tickrate: " + std::to_string(tickrate::kTicksPerSecondI) + " steps a second");
        if (!note.empty()) { writeResult(note); geode::log::warn("{}", note); }
    }

    if (carry) {
        std::sort(carried.begin(), carried.end(),
                  [](const InputCmd& a, const InputCmd& c) { return a.step < c.step; });
        g_plan = std::move(carried);
        g_cfg.inputs = g_plan;
        g_paused = false;
        writeResult("dpsolve: resume - flying the carried plan (" + std::to_string(g_plan.size())
                    + " inputs) after " + std::to_string(g_iter) + " rounds, "
                    + std::to_string(g_fixupCount) + " fixups kept");
        return;
    }

    if (solver::g_layerWasReset) solver::writeLevelFlags(l);

    if (!startBootstrapRecord())
        beginFirstAttempt();
}

inline std::string fileSigScan(const std::string& path);
inline std::string fileSig(const std::string& path) {
    const auto known = g_sigKnown.find(path);
    if (known != g_sigKnown.end()) {
        if (g_cfg.dpSigCheck) {
            const std::string scan = fileSigScan(path);
            if (scan != known->second) {
                writeResult("dpsolve:   [sigcheck] MISMATCH " + path + " known=" + known->second +
                            " scan=" + scan);
                return scan;
            }
        }
        return known->second;
    }
    return fileSigScan(path);
}
inline std::string fileSigScan(const std::string& path) {
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) return "-";
    std::ifstream f(path, std::ios::binary);
    if (!f) return "-";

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
    char out[48];
    snprintf(out, sizeof(out), "%zu/%08x", n, (unsigned)(h & 0xffffffffULL));
    return out;
}

inline bool copyRecording(const std::string& src, const std::string& dst) {
    g_sigKnown.erase(dst);
    std::ifstream in(src, std::ios::binary);
    if (!in) return false;
    std::ofstream out(dst, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    uint64_t h = 1469598103934665603ULL;
    size_t n = 0;
    std::vector<char> buf(1 << 20);
    while (in.read(buf.data(), (std::streamsize)buf.size()) || in.gcount()) {
        const size_t got = (size_t)in.gcount();
        n += got;
        for (size_t i = 0; i < got; ++i) {
            h ^= (uint8_t)buf[i];
            h *= 1099511628211ULL;
        }
        out.write(buf.data(), (std::streamsize)got);
        if (!out) return false;
    }
    out.close();
    if (!out) return false;
    char sig[48];
    snprintf(sig, sizeof(sig), "%zu/%08x", n, (unsigned)(h & 0xffffffffULL));
    g_sigKnown[dst] = sig;
    return true;
}

inline void logFingerprint(long long dt, double deathX) {
    if (!g_cfg.dpFingerprint) return;

    const std::string ph = planFnv(g_plan);

    const std::vector<AnchorRow>* savedSrc = anchors::g_src;
    anchors::ladderOn(false);
    const AnchorRow* r1 = anchors::row(1);
    anchors::g_src = savedSrc;
    char band[48] = "-";
    if (r1) snprintf(band, sizeof(band), "%.1f,%.1f", (double)r1->pmin, (double)r1->pmax);
    char b[384];
    snprintf(b, sizeof(b),
             "dpsolve:   [fp] it=%d plan=%s att=%d t=%lld x=%.3f band1=%s "
             "fix=%d/%s horizon=%d backoff=%d live=%s deep=%s",
             g_iter, ph.c_str(), g_attempt,
             dt, deathX, band, g_fixupCount, fileSig(g_fixupPath).c_str(),
             g_horizonNow, g_curBackoff, fileSig(g_groupsPath).c_str(),
             fileSig(g_groupsDeepPath).c_str());
    writeResult(b);
    geode::log::info("{}", b);
    memCensus("round");

    {
        char pp[512];
        snprintf(pp, sizeof(pp), "%s/dp_died_it%d_t%lld.txt", DATA_DIR,
                 g_iter, dt);
        writeInputsFile(pp, g_plan);
    }

    {

        std::error_code ec;
        const std::string bandSrc = std::string(DATA_DIR) + "/dp_band.txt";
        if (g_cfg.researchCapture) {
            char bp[512];
            snprintf(bp, sizeof(bp), "%s/dp_band_it%d_t%lld.txt", DATA_DIR, g_iter, dt);
            if (std::filesystem::exists(bandSrc, ec))
                std::filesystem::copy_file(bandSrc, bp,
                                           std::filesystem::copy_options::overwrite_existing, ec);
        }
        const std::string gs = fileSig(g_groupsPath);
        g_solveGroupsSig = gs;

        if (g_cfg.researchCapture && !g_groupsPath.empty()
            && std::filesystem::exists(g_groupsPath, ec)) {
            char gp[256];
            snprintf(gp, sizeof(gp), "dp_groups_it%d_t%lld.txt", g_iter, dt);
            trailGroupsKeep(g_iter, g_groupsPath, gs, gp);
        }
        char b2[256];
        snprintf(b2, sizeof(b2), "dpsolve:   [inputs] it=%d band=%s groups=%s capture=%s", g_iter,
                 fileSig(bandSrc).c_str(), gs.c_str(), g_cfg.researchCapture ? "on" : "off");
        writeResult(b2);
    }
}

inline void releaseSolveMemory(const char* where) {
    if (jobInFlight()) {
        writeResult(std::string("dpsolve: memory kept at ") + where + " - a search is still running");
        return;
    }
    g_solveMemHeld = false;

    auto mb = [](size_t n) { return (double)n / (1024.0 * 1024.0); };
    const int before = postmortem::privateMB();
    const size_t a0 = anchors::heldBytes(), s0 = secsolve::nodeTableBytes(), c0 = dpbridge::cacheBytes();
    anchors::release();
    cpflight::reset();
    const bool sec = !secsolve::inFlight();
    if (sec) secsolve::freeNodeTables();
    const bool core = dpbridge::releaseCaches();
    char b[320];
    snprintf(b, sizeof(b), "dpsolve: memory released at %s - private %d -> %d MB; held anchor rows %.1f -> %.1f, "
             "section tables %.1f -> %.1f%s, solver caches %.1f -> %.1f MB%s", where, before,
             postmortem::privateMB(), mb(a0), mb(anchors::heldBytes()), mb(s0), mb(secsolve::nodeTableBytes()),
             sec ? "" : " (kept: in flight)", mb(c0), mb(dpbridge::cacheBytes()),
             core ? "" : " (kept: a search beside the ladder)");
    writeResult(b);
}

inline void memCensus(const char* where) {
    if (!g_cfg.memCensus) return;
    auto mb = [](size_t n) { return (double)n / (1024.0 * 1024.0); };
    const cpflight::Held cf = cpflight::held();
    size_t seekBytes = 0;
    for (const auto& kv : seekcp::g_cps) if (kv.second) seekBytes += cpflight::recBytes(*kv.second);
    int gdcp = -1;
    if (auto* pl = PlayLayer::get())
        if (pl->m_checkpointArray) gdcp = (int)pl->m_checkpointArray->count();
    char dp[32] = "busy", dpg[32] = "busy";
    if (!jobInFlight()) {
        snprintf(dp, sizeof(dp), "%.1f", mb(dpbridge::cacheBytes()));
        snprintf(dpg, sizeof(dpg), "%.1f", mb(dpbridge::groupCacheBytes()));
    }
    const std::time_t now = std::time(nullptr);
    char clock[16] = "?";
    if (const std::tm* tm = std::localtime(&now)) std::strftime(clock, sizeof(clock), "%H:%M:%S", tm);
    char b[400];
    snprintf(b, sizeof(b),
             "memcensus: %s %s priv=%d ws=%d it=%d | anchors=%.1f cpf=%d/%zu/%.1f seekcp=%zu/%.1f sec=%.1f "
             "map=%.1f log=%.1f csv=%.1f slice=%.1f gt=%.1f dp=%s dpgroups=%s gdcp=%d",
             where, clock, postmortem::privateMB(), postmortem::workingSetMB(), g_iter,
             mb(anchors::heldBytes()), cf.sets, cf.recs, mb(cf.bytes), seekcp::g_cps.size(), mb(seekBytes),
             mb(secsolve::nodeTableBytes()), mb(itermap::heldBytes()),
             mb(solver::g_log.capacity() * sizeof(solver::TickInfo)), mb(g_csv.capacity()),
             mb(levelslice::heldBytes()), mb(grouptrace::g_objs.capacity() * sizeof(grouptrace::Tracked)), dp, dpg,
             gdcp);
    writeResult(b);
    log::info("{}", b);
}

inline void giveUp(const char* reason, const char* sessionWhy) {
    if (g_sessionOver) return;

    if (levelslice::onGiveUp(reason)) return;
    double lvl = 0.0;
    if (auto* pl = PlayLayer::get()) lvl = pl->m_levelLength;
    const double pct = (lvl > 1.0) ? (double)g_hudVerifiedX / lvl * 100.0 : 0.0;
    char note[224];
    snprintf(note, sizeof(note),
             "gdsolver: could not solve lv%d - stopped at %.0f%% (x %.0f) after %d round%s",
             g_cfg.levelId, pct, (double)g_hudVerifiedX, g_iter, g_iter == 1 ? "" : "s");
    writeResult(std::string("dpsolve: giving up - ") + reason + " | " + note);

    if (itermap::save(g_cfg.levelId, false))
        writeResult("dpsolve: itermap saved -> " + itermap::pathFor(g_cfg.levelId));
    notify::show(note, NotificationIcon::Error, 6.f);

    g_paused = true;
    endSession(sessionWhy);
}

inline bool skyKill() {
    return g_cfg.skyDeath && g_maxPlayYLive > 0.f && solver::g_killUid < 0 && solver::g_killPy >= g_maxPlayYLive - 1.f;
}
inline void harvestGroups(bool fresh = true) {
    if (!grouptrace::g_on || g_groupsPath.empty()) return;
    const grouptrace::Roll r = grouptrace::g_lastRoll;
    if (r.rows <= 0) return;

    if (fresh && skyKill() && !g_skyBanKey.empty()) {
        writeResult("dpsolve:   [skydeath] moving geometry: this run ended at GD's ceiling - its record is not kept");
        return;
    }
    const std::vector<AnchorRow>& v = anchors::g_dead;
    long long partT = -1;
    float xKept = 0.f, xNow = 0.f;
    if (r.depth <= g_groupsDepth) {
        if (!g_cfg.groupsRetime || !fresh || g_groupsX.empty()) return;
        const size_t n = std::min({v.size(), g_groupsX.size(), (size_t)std::max(0LL, r.depth)});
        for (size_t t = 0; t < n && partT < 0; ++t)
            if (v[t].valid && !std::isnan(g_groupsX[t])
                && std::fabs(v[t].x - g_groupsX[t]) > kRetimeTolX) {
                partT = (long long)t;
                xKept = g_groupsX[t];
                xNow = v[t].x;
            }
        if (partT < 0) return;
    }
    if (!copyRecording(std::string(DATA_DIR) + "/grouptrace_last.txt", g_groupsPath)) return;
    g_groupsDepth = r.depth;
    g_groupsSerial = g_attemptSerial;
    g_groupsTouchArg = fresh ? touchEnteredRows(v, &anchors::g_seedsDead.touchFire, &anchors::g_seedsDead.rings, &anchors::g_seedsDead.effectFire)
                             : std::string();
    if (g_cfg.groupsRetime) {
        g_groupsX.assign(v.size(), std::numeric_limits<float>::quiet_NaN());
        if (fresh)
            for (size_t t = 0; t < v.size(); ++t)
                if (v[t].valid) g_groupsX[t] = v[t].x;
    }
    char b[256];
    if (partT >= 0)
        snprintf(b, sizeof(b), "dpsolve:   moving geometry: kept this run's record (%lld rows, "
                 "depth t=%lld) over a deeper one on another clock - they part at t=%lld "
                 "(x %.1f there, %.1f here)", r.rows, r.depth, partT, xKept, xNow);
    else
        snprintf(b, sizeof(b), "dpsolve:   moving geometry: kept this run's record "
                 "(%lld rows, depth t=%lld)", r.rows, r.depth);
    writeResult(b);
}

inline void checkPhantom(long long dt, double deathX, bool wedged = false,
                         bool force = false) {

    if ((!g_lastTailSolved && !wedged) || g_phantomLifted) return;
    const long long site = (long long)std::floor(deathX / 8.0);

    const int n = (g_phantomHits[site] += (force ? kPhantomAfter : 1));
    if (n < kPhantomAfter) return;
    if ((int)g_phantomBands.size() >= kPhantomMaxBands) return;

    const std::vector<AnchorRow>* savedSrc = anchors::g_src;
    anchors::ladderOn(false);
    const AnchorRow* r = anchors::row(dt);
    anchors::g_src = savedSrc;
    if (!r) return;

    g_phantomHits[site] = 0;
    char band[96];

    const long long scaleKey = site * 16 + r->mode;
    const int scale = g_phantomScale[scaleKey];
    const double pdx = kPhantomDx * (double)(1 << scale);
    const double pdy = kPhantomDy * (double)(1 << scale);
    snprintf(band, sizeof(band), "%.1f,%.1f,%d,%.1f,%.1f",
             (double)r->x - pdx, (double)r->x + pdx,
             -2 - r->mode,
             (double)r->y - pdy, (double)r->y + pdy);

    for (const std::string& prev : g_phantomBands)
        if (prev == band) {

            if (g_phantomScale[scaleKey] < kPhantomScaleMax)
                ++g_phantomScale[scaleKey];
            return;
        }
    g_phantomBands.emplace_back(band);

    itermap::addVeto(g_iter, (float)((double)r->x - pdx), (float)((double)r->x + pdx));
    char b[224];
    snprintf(b, sizeof(b), "dpsolve:   [veto] a SOLVED tail died in the game %d times at t=%lld "
             "(x=%.0f) - dropping the box: --deadband %s [%d]",
             n, dt, (double)r->x, band, (int)g_phantomBands.size());
    writeResult(b);

    g_triedMissedPortal = false;
}

constexpr double kVoidLow = 200.0;
constexpr double kVoidTop = 300.0;
constexpr long long kVoidTicks = 1200;

inline bool voidLowIn(double x0, double x1) {
    if (!g_voidLowRead) {
        g_voidLowRead = true;
        g_voidLow.clear();

        std::istringstream f(g_csv);
        std::string line;
        int cType = -1, cCx = -1, cCy = -1, cW = -1, cH = -1;
        if (std::getline(f, line)) {
            std::stringstream hs(line);
            std::string col;
            for (int i = 0; std::getline(hs, col, ','); ++i) {
                if (col == "type") cType = i;
                else if (col == "cx") cCx = i;
                else if (col == "cy") cCy = i;
                else if (col == "w") cW = i;
                else if (col == "h") cH = i;
            }
        }
        if (cType < 0 || cCx < 0 || cCy < 0 || cW < 0 || cH < 0) return true;
        while (std::getline(f, line)) {
            std::vector<std::string> v;
            std::stringstream ls(line);
            std::string cell;
            while (std::getline(ls, cell, ',')) v.push_back(cell);
            const int need = std::max({cType, cCx, cCy, cW, cH});
            if ((int)v.size() <= need || v[cType] == "7" || v[cType] == "20") continue;
            const double cx = std::atof(v[cCx].c_str()), cy = std::atof(v[cCy].c_str());
            const double w = std::atof(v[cW].c_str()), h = std::atof(v[cH].c_str());
            if (cy - h / 2 < kVoidTop) g_voidLow.emplace_back((float)(cx - w / 2), (float)(cx + w / 2));
        }
        std::sort(g_voidLow.begin(), g_voidLow.end());
    }
    for (const auto& s : g_voidLow) {
        if (s.first > x1) break;
        if (s.second >= x0) return true;
    }
    return false;
}
inline void checkVoidRun(long long dt, double deathX) {
    if (!g_cfg.voidBand) return;
    if (solver::g_killUid < 0 || std::llabs(solver::g_killTick - dt) > 1
        || std::fabs((double)solver::g_killX - deathX) > 100.0 || solver::g_killY >= kVoidTop)
        return;
    const std::vector<AnchorRow>* savedSrc = anchors::g_src;
    anchors::ladderOn(false);
    long long t = dt;
    double x0 = deathX;
    if (!anchors::row(t)) --t;
    for (; t >= 1; --t) {
        const AnchorRow* r = anchors::row(t);
        if (!r || !r->valid || !(r->y > 0.f && r->y < kVoidLow)) break;
        x0 = r->x;
    }
    anchors::g_src = savedSrc;
    const long long t0 = t + 1, n = dt - t;
    if (n < kVoidTicks || voidLowIn(x0, deathX - 40.0)) return;
    char band[96];
    snprintf(band, sizeof(band), "%.1f,%.1f,-1,-1000.0,%.1f", x0, deathX + 1.0, kVoidTop);
    for (const std::string& prev : g_phantomBands)
        if (prev == band) return;
    g_phantomBands.emplace_back(band);
    char b[256];
    snprintf(b, sizeof(b), "dpsolve:   [voidband] the death at t=%lld (x=%.0f) ends %lld ticks over empty "
             "floor from t=%lld (x=%.0f), killer uid %d - closing it: --deadband %s",
             dt, deathX, n, t0, x0, solver::g_killUid, band);
    writeResult(b);

    g_voidDt = dt;
    g_voidT0 = t0;
    g_voidX0 = (float)x0;
    if (g_bestDeath >= dt - 1 && t0 < g_bestDeath) voidDeeper("was");
}

inline void voidDeeper(const char* how) {
    char b[200];
    snprintf(b, sizeof(b), "dpsolve:   [voidband] the deepest plan %s that run - the depth to beat goes "
             "%lld -> %lld", how, g_bestDeath, g_voidT0);
    writeResult(b);
    g_bestDeath = g_voidT0;
    setRankBest();
    g_bestDeathX = g_voidX0;
}

inline bool liftPhantomVetoes(const char* where) {
    if (g_phantomBands.empty() || g_phantomLifted) return false;
    char b[192];
    snprintf(b, sizeof(b), "dpsolve:   [veto] out of anchors at %s - giving all %d boxes back for "
             "one last attempt (no more vetoes after this)", where, (int)g_phantomBands.size());
    writeResult(b);
    g_phantomBands.clear();
    g_phantomLifted = true;
    return true;
}

inline void ckTick(long long t) {
    if (!g_ckFlying) return;
    if (dpbridge::checkCall() != g_ckCall) {

        g_ckFlying = false;
        g_paused = true;
        writeResult("dpsolve:   [check] the call that published this checkpoint has returned - "
                    "dropping the flight");
        return;
    }
    if (t < g_ckEnd) return;
    g_ckFlying = false;
    g_paused = true;
    ++g_ckPassed;
    if (!dpbridge::passCheckpoint(g_ckCall, g_ckIndex))
        writeResult("dpsolve:   [check] a passed checkpoint was refused by the search");
}

inline void ckOnDeath(long long dt, float deathX) {
    if (!g_cfg.dpCheck || !g_ckFlying) return;
    g_ckFlying = false;
    g_paused = true;
    char b[256];
    if (dpbridge::checkCall() != g_ckCall) {
        writeResult("dpsolve:   [check] died on a checkpoint whose call has returned - ignored");
        return;
    }
    bool deaf = false;
    {
        std::lock_guard<std::mutex> g(g_ckMx);
        deaf = g_ckDeaf.count(dt) != 0;
    }
    if (dt >= g_ckEnd || deaf) {
        snprintf(b, sizeof(b), "dpsolve:   [check] checkpoint #%zu (t0=%lld..%lld) died at t=%lld "
                 "- passed (%s)", g_ckIndex, g_ckT0, g_ckEnd, dt,
                 deaf ? "this job already learnt from this death" : "its inputs had run out");
        writeResult(b);
        ++g_ckPassed;
        if (!dpbridge::passCheckpoint(g_ckCall, g_ckIndex))
            writeResult("dpsolve:   [check] a passed checkpoint was refused by the search");
        return;
    }
    ++g_ckDeaths;

    if (g_cfg.dpCheckObs) {
        if (!g_ckObs.have) {
            g_ckObs.have = true;
            g_ckObs.index = g_ckIndex;
            g_ckObs.t0 = g_ckT0;
            g_ckObs.end = g_ckEnd;
            g_ckObs.deathT = dt;
            g_ckObs.plan = g_ckPlan;
            g_ckObs.atSec = std::chrono::duration<double>(
                std::chrono::steady_clock::now() - g_t0).count();
            snprintf(b, sizeof(b), "dpsolve:   [checkobs] checkpoint #%zu (t0=%lld..%lld) died at "
                     "t=%lld x=%.1f, %.1f s into the job - kept; the search goes on", g_ckIndex,
                     g_ckT0, g_ckEnd, dt, (double)deathX, g_ckObs.atSec);
            writeResult(b);
        }
        if (!dpbridge::passCheckpoint(g_ckCall, g_ckIndex))
            writeResult("dpsolve:   [check] a passed checkpoint was refused by the search");
        return;
    }
    {

        std::lock_guard<std::mutex> g(g_ckMx);
        g_ckDeath = CkDeath{};
        g_ckDeath.ready = true;
        g_ckDeath.call = g_ckCall;
        g_ckDeath.index = g_ckIndex;
        g_ckDeath.t0 = g_ckT0;
        g_ckDeath.end = g_ckEnd;
        g_ckDeath.deathT = dt;
        g_ckDeath.deathX = deathX;
        g_ckDeath.plan = g_ckPlan;
        g_ckDeath.rows.swap(anchors::g_live);
    }
    dpbridge::cancelSearch(true);
}

inline bool g_ckAbandonJob = false;
inline bool ckClearedDuringJob() {
    if (!g_cfg.dpCheck || !g_ckFlying) return false;
    g_ckFlying = false;
    g_ckAbandonJob = true;
    char b[192];
    snprintf(b, sizeof(b), "dpsolve:   [check] checkpoint #%zu (t0=%lld..%lld) cleared the level - "
             "abandoning the search in flight", g_ckIndex, g_ckT0, g_ckEnd);
    writeResult(b);
    dpbridge::cancelSearch(true);
    return true;
}

inline void ckConsider() {
    if (!g_cfg.dpCheck || g_ckFlying) return;
    if (!g_running.load() || g_finished.load()) return;
    if (g_stop || g_sessionOver || !g_started || g_deepActive || g_dpShowSolution) return;
    auto* pl = PlayLayer::get();
    if (!pl) return;
    dpbridge::SolveCheckpoint cp;

    if (g_cfg.dpCheckObs && g_ckObs.have) {
        while (dpbridge::nextCheckpoint(cp)) {
            ++g_ckObsSkipped;
            if (!dpbridge::passCheckpoint(cp.call, cp.index))
                writeResult("dpsolve:   [check] a passed checkpoint was refused by the search");
        }
        return;
    }
    if (!dpbridge::nextCheckpoint(cp)) return;

    std::vector<InputCmd> plan;
    for (const InputCmd& c : g_ckBase) {
        if (c.step >= cp.t0) break;
        plan.push_back(c);
    }
    for (const std::pair<long long, int>& e : cp.edges)
        plan.push_back(InputCmd{(int)e.first, e.second != 0});
    std::sort(plan.begin(), plan.end(),
              [](const InputCmd& a, const InputCmd& c) { return a.step < c.step; });
    g_ckCall = cp.call;
    g_ckIndex = cp.index;
    g_ckT0 = cp.t0;
    g_ckEnd = cp.tick;
    g_ckPlan = plan;
    g_ckFlying = true;
    g_ckInstalled = true;
    ++g_ckFlights;
    g_cfg.inputs = plan;
    g_paused = false;
    pl->resetLevel();
}

inline void ckObsCompare(double jobSec) {
    char b[360];
    if (!g_ckObs.have) {
        snprintf(b, sizeof(b), "dpsolve:   [checkobs] job %.1f s: no flight died (%zu flown)",
                 jobSec, g_ckFlights);
        writeResult(b);
        return;
    }
    const long long T = g_ckObs.deathT;
    auto upTo = [](const std::vector<InputCmd>& p, long long last) {
        std::vector<std::pair<int, int>> v;
        for (const InputCmd& c : p)
            if (c.step <= last) v.push_back({c.step, c.down ? 1 : 0});
        std::sort(v.begin(), v.end());
        return v;
    };
    const auto fl = upTo(g_ckObs.plan, T), pl = upTo(g_plan, T);
    const bool sameLe = fl == pl;
    const bool sameLt = upTo(g_ckObs.plan, T - 1) == upTo(g_plan, T - 1);
    long long firstDiff = -1;
    if (!sameLe) {
        size_t i = 0;
        while (i < fl.size() && i < pl.size() && fl[i] == pl[i]) ++i;
        const long long a = i < fl.size() ? fl[i].first : LLONG_MAX;
        const long long c = i < pl.size() ? pl[i].first : LLONG_MAX;
        firstDiff = std::min(a, c);
    }
    g_ckObs.compared = true;
    g_ckObs.same = sameLt;
    snprintf(b, sizeof(b), "dpsolve:   [checkobs] job %.1f s; flight #%zu (t0=%lld) died %.1f s in at "
             "t=%lld; the job's plan %s the flight's inputs up to it (through t-1: %s, first "
             "difference t=%lld; %zu flown, %zu passed unflown)", jobSec, g_ckObs.index,
             g_ckObs.t0, g_ckObs.atSec, T, sameLe ? "shares" : "does not share",
             sameLt ? "same" : "different", firstDiff, g_ckFlights, g_ckObsSkipped);
    writeResult(b);
}

inline void mapTail(const std::vector<AnchorRow>& rows, int iter, int kind, long long p0,
                    long long p1) {
    if (p0 < 0) p0 = 0;
    if (p1 > 400000) p1 = 400000;
    if (p1 >= (long long)rows.size()) p1 = (long long)rows.size() - 1;
    if (p1 <= p0) return;

    const long long room = (long long)itermap::kPathMaxPts - 2;
    const long long step = std::max<long long>(itermap::kPathStep, (p1 - p0 + room - 1) / room);
    itermap::beginPath(iter, kind);
    long long last = -1;
    for (long long k = p0; k <= p1; k += step)
        if (rows[(size_t)k].valid) {
            itermap::addPathPoint(rows[(size_t)k].x, rows[(size_t)k].y);
            last = k;
        }
    for (long long k = p1; k > last; --k)
        if (rows[(size_t)k].valid) {
            itermap::addPathPoint(rows[(size_t)k].x, rows[(size_t)k].y);
            break;
        }
    itermap::endPath();
}

inline void mapClear(long long t, bool byFlight) {
    mapTail(anchors::g_live, g_iter + 1, itermap::KindDeeper, byFlight ? g_ckT0 : g_anchorT, t);
}

inline bool coinApproach(const std::vector<AnchorRow>& rows,
                         const std::vector<std::vector<solver::CoinPos>>& track, size_t ci,
                         long long upto, long long& t, float& x, double& d) {
    const auto& c = solver::g_coins[ci];
    const std::vector<solver::CoinPos>* lg =
        (ci < track.size() && !track[ci].empty()) ? &track[ci] : nullptr;
    t = -1;
    d = 1e18;

    long long tOff = -1;
    float xOff = 0.f;
    double dOff = 1e18;

    const double reach = (c.hw > 0.f ? (double)c.hw : 20.0) + 15.0;
    long long tReach = -1, lastIn = -2;
    float xReach = 0.f;
    double dReach = 1e18;
    size_t k = 0;
    for (size_t i = 0; i < rows.size() && (long long)i < upto; ++i) {
        double cx = c.x, cy = c.y;
        bool off = false;
        if (lg) {
            while (k + 1 < lg->size() && (*lg)[k + 1].t <= (long long)i) ++k;
            if ((*lg)[k].t > (long long)i) continue;
            off = !(*lg)[k].on;
            if (off && !g_cfg.coinApproachOff) continue;
            cx = (*lg)[k].x;
            cy = (*lg)[k].y;
        }
        const AnchorRow& r = rows[i];
        if (!r.valid) continue;
        const double e = std::max(std::fabs((double)r.x - cx), std::fabs((double)r.y - cy));
        if (off) {
            if (e <= dOff) { dOff = e; tOff = (long long)i; xOff = r.x; }
            if (g_cfg.coinApproachReach && e <= reach) {
                if ((long long)i > lastIn + 1 || e <= dReach) {
                    dReach = e; tReach = (long long)i; xReach = r.x;
                }
                lastIn = (long long)i;
            }
        } else if (e <= d) {
            d = e; t = (long long)i; x = r.x;
        }
    }

    if (g_cfg.coinApproachOff && tOff > t) { t = tOff; x = xOff; d = dOff; }

    if (g_cfg.coinApproachReach && tReach > t) { t = tReach; x = xReach; d = dReach; }
    return t > 0;
}

inline bool coinApproachRoute(const std::vector<AnchorRow>& rows,
                              const std::vector<std::vector<solver::CoinPos>>& track,
                              const std::vector<long long>& onTick, size_t ci, long long upto,
                              long long& t, float& x, double& d, int& need) {
    need = -1;
    const bool ok = coinApproach(rows, track, ci, upto, t, x, d);
    if (!g_cfg.routePrereq || !route::g_built || !routeEngaged(ci)) return ok;
    const std::vector<size_t> miss = route::unmet((int)ci, onTick, ok ? t : -1);
    if (miss.empty()) return ok;
    long long bt = -1;
    float bx = 0.f;
    double bd = 1e18;
    int bu = -1;
    for (const size_t k : miss) {
        const route::Prereq& p = route::g_prereq[k];
        long long kt = -1;
        float kx = 0.f;
        double kd = 1e18;
        for (size_t i = 0; i < rows.size() && (long long)i < upto; ++i) {
            const AnchorRow& r = rows[i];
            if (!r.valid) continue;
            const double ex = std::max(std::fabs((double)r.x - p.bx) - p.bhw, 0.0);
            const double ey = std::max(std::fabs((double)r.y - p.by) - p.bhh, 0.0);
            const double e = std::max(ex, ey);
            if (e < kd) { kd = e; kt = (long long)i; kx = r.x; }
        }

        if (kt > 0 && (bt < 0 || kt < bt)) { bt = kt; bx = kx; bd = kd; bu = p.boxUid; }
    }
    if (bt <= 0) return ok;
    t = bt;
    x = bx;
    d = bd;
    need = bu;
    return true;
}

inline bool routeEngage(size_t ci, const char* why) {
    if (ci >= 32 || routeEngaged(ci)) return false;
    g_routeEngaged |= 1u << ci;
    writeResult("dpsolve:   [route] coin " + std::to_string(ci) + ": " + why
                + " - its prerequisites rank from here (cfg routeprereqafter)");
    if (g_bestDeath < 0) return false;
    int had = 0;
    for (auto it = anchors::g_deepest.rbegin(); it != anchors::g_deepest.rend(); ++it)
        if (it->valid) { had = it->coins; break; }
    if (ci < 8 && (had & (1 << ci))) return false;
    long long t0;
    float x0 = 0.f;
    double d0;
    int need = -1;
    if (!coinApproachRoute(anchors::g_deepest, anchors::g_deepestCoinPos, route::g_onTickDeepest, ci,
                           g_bestDeath + 1, t0, x0, d0, need)
        || need < 0 || t0 >= g_bestDeath)
        return false;
    char b[224];
    snprintf(b, sizeof(b), "dpsolve:   [route] the deepest plan never opened box uid %d - its wall "
             "moves to the box: best %lld -> %lld", need, g_bestDeath, t0);
    writeResult(b);
    g_bestDeath = t0;
    setRankBest();
    g_bestDeathX = x0;
    g_routeNeedUid = need;
    return true;
}

inline bool fileCoinMissPost(long long& dt, float& deathX) {
    if (!g_cfg.coinMissPost) return false;
    long long bestT = -1;
    float bestX = 0.f;
    double bestD = 0.0;
    size_t bestC = 0;
    int bestNeed = -1;
    for (size_t i = 0; i < solver::g_coins.size() && i < solver::g_coinGdTick.size(); ++i) {
        if (solver::g_coinGdTick[i] >= 0) continue;
        long long ct;
        float cx = 0.f;
        double cd;
        int need = -1;
        if (coinApproachRoute(anchors::g_live, solver::g_coinPosLog, route::g_onTick, i, dt, ct, cx,
                              cd, need)
            && (bestT < 0 || ct < bestT)) {
            bestT = ct;
            bestX = cx;
            bestD = cd;
            bestC = i;
            bestNeed = need;
        }
    }
    if (bestT <= 0) return false;
    g_routeNeedDeath = bestNeed;
    g_postCoins |= 1 << bestC;
    if (bestC < 8 && (g_postCoinT[bestC] < 0 || bestT < g_postCoinT[bestC]))
        g_postCoinT[bestC] = bestT;
    const long long wasBest = g_bestDeath;
    if (g_bestDeath >= 0) {
        int had = 0;
        for (auto it = anchors::g_deepest.rbegin(); it != anchors::g_deepest.rend(); ++it)
            if (it->valid) { had = it->coins; break; }
        long long it0;
        float ix = 0.f;
        double id;
        int ineed = -1;
        if (!(had & (1 << bestC))
            && coinApproachRoute(anchors::g_deepest, anchors::g_deepestCoinPos, route::g_onTickDeepest,
                                 bestC, g_bestDeath + 1, it0, ix, id, ineed)
            && it0 < g_bestDeath) {
            g_bestDeath = it0;
            setRankBest();

            if (ineed >= 0) g_routeNeedUid = ineed;
        }
    }
    char b[288];
    if (bestNeed >= 0)
        snprintf(b, sizeof(b), "dpsolve:   [route] coinmisspost: coin %zu (uid %d) missed, and the box "
                 "that has to open it first (uid %d) was not - filed at the closest approach to the "
                 "box t=%lld x=%.0f, %.1f px away, not at t=%lld (cfg routeprereq)", bestC,
                 solver::g_coins[bestC].uid, bestNeed, bestT, (double)bestX, bestD, dt);
    else
        snprintf(b, sizeof(b), "dpsolve:   [coin] coinmisspost: coin %zu (uid %d) missed - closest "
                 "approach t=%lld x=%.0f, %.1f px away; filed there, not at t=%lld", bestC,
                 solver::g_coins[bestC].uid, bestT, (double)bestX, bestD, dt);
    writeResult(b);
    if (g_bestDeath != wasBest) {
        snprintf(b, sizeof(b), "dpsolve:   [coin] the deepest plan never had it either - ranked at "
                 "its own closest approach: best %lld -> %lld", wasBest, g_bestDeath);
        writeResult(b);
    }
    dt = bestT;
    deathX = bestX;
    g_coinMissPostPending = true;
    g_postMissCoin = (int)bestC;
    g_postMissCrossT = bestC < solver::g_coinPosLog.size()
                           ? firstFinalCrossing(anchors::g_live, solver::g_coinPosLog[bestC], dt) : -1;
    return true;
}

inline bool scoreByPostCoins(long long& dt, float& deathX) {
    if (!g_cfg.coinMissPost || !g_postCoins) return false;
    long long bestT = -1;
    float bestX = 0.f;
    size_t bestC = 0;
    int bestNeed = -1;
    for (size_t i = 0; i < solver::g_coins.size() && i < solver::g_coinGdTick.size(); ++i) {
        if (!(g_postCoins & (1 << i)) || solver::g_coinGdTick[i] >= 0) continue;
        if (i < 8 && dt <= g_postCoinT[i]) continue;
        long long ct;
        float cx = 0.f;
        double cd;
        int need = -1;
        if (coinApproachRoute(anchors::g_live, solver::g_coinPosLog, route::g_onTick, i, dt, ct, cx,
                              cd, need)
            && (bestT < 0 || ct < bestT)) {
            bestT = ct;
            bestX = cx;
            bestC = i;
            bestNeed = need;
        }
    }
    if (bestT <= 0 || bestT >= dt) return false;
    g_routeNeedDeath = bestNeed;
    char b[256];
    if (bestNeed >= 0)
        snprintf(b, sizeof(b), "dpsolve:   [route] died at t=%lld without coin %zu, and without the "
                 "box that opens it (uid %d) - ranked at its closest approach to the box t=%lld "
                 "x=%.0f (cfg routeprereq)", dt, bestC, bestNeed, bestT, (double)bestX);
    else
        snprintf(b, sizeof(b), "dpsolve:   [coin] died at t=%lld without coin %zu (a clear has missed "
                 "it) - ranked at its closest approach t=%lld x=%.0f", dt, bestC, bestT,
                 (double)bestX);
    writeResult(b);
    dt = bestT;
    deathX = bestX;
    return true;
}

inline void fileCoinMissEarly(long long dt) {
    if (!g_cfg.coinMissEarly || !g_cfg.coinMissPost || !g_cfg.routePrereq || !route::g_built
        || solver::g_hasRotGameplay)
        return;
    for (size_t i = 0; i < solver::g_coins.size() && i < solver::g_coinGdTick.size() && i < 8; ++i) {
        if (solver::g_coinGdTick[i] >= 0 || (g_postCoins & (1 << i))) continue;
        long long passT = -1;
        int boxUid = -1;
        for (const size_t k : route::unmet((int)i, route::g_onTick, -1)) {
            const route::Prereq& p = route::g_prereq[k];
            const float edge = p.bx + p.bhw + 15.f;
            for (size_t r = 0; r < anchors::g_live.size() && (long long)r < dt; ++r) {
                const AnchorRow& row = anchors::g_live[r];
                if (row.valid && row.x > edge) {
                    if (passT < 0 || (long long)r < passT) { passT = (long long)r; boxUid = p.boxUid; }
                    break;
                }
            }
        }
        if (passT < 0) continue;
        g_postCoins |= 1 << i;
        if (g_postCoinT[i] < 0 || passT < g_postCoinT[i]) g_postCoinT[i] = passT;
        char b[224];
        snprintf(b, sizeof(b), "dpsolve:   [route] coinmissearly: coin %zu (uid %d) cannot come on any "
                 "more - its box (uid %d) was passed unopened at t=%lld; ranked as a missed coin from "
                 "here (cfg coinmissearly)", i, solver::g_coins[i].uid, boxUid, passT);
        writeResult(b);
        routeEngage(i, "its box was passed unopened");
        if (g_bestDeath < 0) continue;
        int had = 0;
        for (auto it = anchors::g_deepest.rbegin(); it != anchors::g_deepest.rend(); ++it)
            if (it->valid) { had = it->coins; break; }
        if (had & (1 << i)) continue;
        long long it0;
        float ix = 0.f;
        double id;
        int ineed = -1;
        if (coinApproachRoute(anchors::g_deepest, anchors::g_deepestCoinPos, route::g_onTickDeepest, i,
                              g_bestDeath + 1, it0, ix, id, ineed)
            && it0 < g_bestDeath) {
            snprintf(b, sizeof(b), "dpsolve:   [coin] the deepest plan never had coin %zu either - "
                     "ranked at its own closest approach: best %lld -> %lld", i, g_bestDeath, it0);
            writeResult(b);
            g_bestDeath = it0;
            setRankBest();
            if (ineed >= 0) g_routeNeedUid = ineed;
        }
    }
}

inline bool wideFirstSolve(const char* why) {
    if (!g_cfg.dpWideFirst || g_wideStarted || g_secReqPending) return false;
    g_wideStarted = true;
    g_wideNow = true;
    g_horizonNow = g_horizonFull;
    g_horizonFullAsked = true;
    g_curBackoff = kBackOff;
    g_stallRuns = 0;
    anchors::ladderOn(false);
    writeResult(std::string("dpsolve:   [wide] ") + why + " - solving the level again from the start in one search at the plain cap, before the section solve (cfg dpwidefirst)");
    spawn(JobFirstSolve, 0, "solving again from the start at the plain cap");
    return true;
}

inline void onDeath(long long dt, float deathX) {
    g_wideNow = false;

    const AttemptVerdict verdict = verdictFor(g_verdict, g_attempt);
    g_verdict = AttemptVerdict{};
    const bool stallEnd = endIsStall(verdict.kind);
    const bool overlongEnd = endIsOverlong(verdict.kind);
    const bool zombieBefore = g_prevAttemptWasZombie;
    g_prevAttemptWasZombie = endPutDownByGuard(verdict.kind);

    const bool coinMissPost = g_coinMissPostPending;
    g_coinMissPostPending = false;
    const bool coinMiss = g_coinMissPending || coinMissPost;
    g_coinMissPending = false;

    const bool flownClaimedGoal = g_planClaimsGoal;

    if (!g_cfg.dpSolve || g_dpShowSolution || g_stop || g_sessionOver) return;

    if (g_pendingLayer) return;

    if (cpflight::g_probeFlying) {
        writeResult(cpflight::probeCapture(dt, deathX, "died"));
        g_paused = true;
        return;
    }
    if (cpflight::g_controlFlying) {
        writeResult(cpflight::controlEnd(dt, deathX, "died"));
        g_paused = true;
        return;
    }

    if (g_running.load()) {
        ckOnDeath(dt, deathX);
        return;
    }

    if (levelslice::onVerifyDeath(dt, deathX)) return;

    if (levelslice::maybeCheckWall()) return;

    if (g_cfg.dpCheckObs && g_ckObs.compared) {
        g_ckObs.compared = false;
        char ob[200];
        snprintf(ob, sizeof(ob), "dpsolve:   [checkobs] the job's plan died at t=%lld; its flight "
                 "at t=%lld - %s (inputs through t-1 %s)", dt, g_ckObs.deathT,
                 dt == g_ckObs.deathT ? "the same tick" : "a different tick",
                 g_ckObs.same ? "same" : "different");
        writeResult(ob);
    }

    const long long physDt = dt;
    const float physX = deathX;

    if (g_attemptPreludeAuto && g_attemptAutoKeeps && attemptPinActive() && !g_preludeWatchDone) {
        if (g_preludeAutoOn) {
            if (physDt <= 2) {
                g_attemptPrelude = g_attemptPreludeCfg; g_preludeAutoOn = false; g_preludeHave = false; g_preludeKept.clear(); g_preludeWatchDone = true;
                writeResult("attemptprelude: automatic switch undone: the level still dies on tick " + std::to_string((long long)physDt) + " with the first attempt's kept items put back");
            } else {
                g_preludeWatchDone = true;
            }
        } else if (physDt <= 2) {
            if (++g_preludeTinyDeaths >= 2 && g_attemptPrelude == 0) {
                g_attemptPrelude = 1; g_preludeAutoOn = true; g_preludeHave = false; g_preludeKept.clear();
                writeResult("attemptprelude: on by itself: the level's first two deaths were on tick " + std::to_string((long long)physDt) + " or earlier under the attempt pin; every attempt now starts as the second of a session whose first attempt was empty (the kept items the first attempt left are put back at every transfer)");
            }
        } else {
            g_preludeWatchDone = true;
        }
    }

    const int filedNeed = g_routeNeedDeath;
    g_routeNeedDeath = -1;

    if (g_cfg.routePrereq && g_cfg.routePrereqAfter > 0 && route::g_built)
        for (size_t i = 0; i < solver::g_coins.size() && i < 8; ++i) {
            if (!(g_postCoins & (1 << i)) || routeEngaged(i)) continue;
            if (i < solver::g_coinGdTick.size() && solver::g_coinGdTick[i] >= 0) continue;
            if (++g_routeRounds[i] < g_cfg.routePrereqAfter) continue;
            bool has = false;
            for (const route::Prereq& p : route::g_prereq) has = has || p.coin == (int)i;
            if (!has) continue;
            routeEngage(i, ("still missing " + std::to_string(g_routeRounds[i])
                            + " rounds after its filing").c_str());
        }
    if (!coinMiss) fileCoinMissEarly(dt);
    const bool postScored = !coinMiss && scoreByPostCoins(dt, deathX);
    const int deathNeed = coinMissPost ? filedNeed : (postScored ? g_routeNeedDeath : -1);
    g_routeNeedDeath = -1;

    const bool voidOld = anchors::g_live.size() < 50 && anchors::g_dead.size() >= 500
                         && dt < 600 && g_lastDeath > 3000;
    const bool voidAttempt = isVoidAttempt(verdict.kind, zombieBefore, g_lastDeath);
    if (voidOld != voidAttempt) {
        char vd[256];
        snprintf(vd, sizeof(vd), "dpsolve:   [verdict] void attempt: the old size rule says %d, the guards' verdict (previous attempt put down by a guard %d, this end %d) says %d (t=%lld, %zu rows)",
                 (int)voidOld, (int)zombieBefore, (int)verdict.kind, (int)voidAttempt, dt, (size_t)anchors::g_live.size());
        writeResult(vd);
    }
    if (voidAttempt) {
        char vb[192];
        snprintf(vb, sizeof(vb), "dpsolve:   void attempt (t=%lld, %zu rows recorded) - "
                 "scored as a repeat of the last real death (t=%lld)",
                 dt, (size_t)anchors::g_live.size(), (long long)g_lastDeath);
        writeResult(vb);
        anchors::g_live.clear();
        cpflight::g_live.reset();
        dt = g_lastDeath;
        deathX = g_lastDeathX;
    } else {
        anchors::bank();

        if (cpflight::on()) {
            cpflight::bank(physDt, physX,
                           grouptrace::g_lastRoll.rows > 0 && grouptrace::g_lastRoll.depth >= 0);
            cpflight::queueProbe();
        }
        if (g_cfg.dpRotSeed == 3) rotseed::fold(anchors::g_dead);
    }
    harvestGroups(!voidAttempt);
    ++g_iter;

    {

        const std::vector<AnchorRow>* savedSrcOb = anchors::g_src;
        anchors::ladderOn(false);
        float offX = 0.f;
        const long long offT = offBoardTick(dt, offX);
        anchors::g_src = savedSrcOb;
        if (offT > 0 && offT < dt) {
            char ob[224];
            snprintf(ob, sizeof(ob), "dpsolve:   left the playfield at t=%lld x=%.0f - crediting "
                     "the death there, not at t=%lld x=%.0f", offT, (double)offX, dt,
                     (double)deathX);
            writeResult(ob);
            dt = offT;
            deathX = offX;
        }
    }
    bool wasWedged = false;

    int wkMode = -1, wkFlip = 0, wkMini = 0, wkDual = 0;
    float wkX = 0.f;

    {

        const std::vector<AnchorRow>* savedSrc = anchors::g_src;
        anchors::ladderOn(false);

        long long d0 = std::min(dt, 400000LL);
        while (d0 > 1 && !anchors::row(d0)) --d0;
        const AnchorRow* rd = anchors::row(d0);
        if (rd) {
            wkMode = rd->mode; wkFlip = rd->flip; wkMini = rd->mini; wkDual = rd->dual; wkX = rd->x;
            long long k = d0;
            while (k > 1) {
                const AnchorRow* rk = anchors::row(k - 1);
                if (!rk || std::fabs(rk->x - rd->x) > 0.5f
                    || std::fabs(rk->y - rd->y) > 0.5f)
                    break;
                --k;
            }

            const bool wedgeOld = dt - k >= 900;
            const bool wedgeNow = stallEnd;
            if (wedgeOld != wedgeNow) {
                char vd[256];
                snprintf(vd, sizeof(vd), "dpsolve:   [verdict] wedge: the old rule (>= 900 still rows: %lld) says %d, the guard's verdict (%d, since t=%lld) says %d",
                         dt - k, (int)wedgeOld, (int)verdict.kind, (long long)verdict.sinceTick, (int)wedgeNow);
                writeResult(vd);
            }
            if (wedgeNow) {
                char wb[224];
                snprintf(wb, sizeof(wb), "dpsolve:   wedged since t=%lld (x=%.0f, %lld still "
                         "ticks) - crediting the death there, not at t=%lld", k,
                         (double)rd->x, dt - k, dt);
                writeResult(wb);
                dt = k;
                deathX = rd->x;
                wasWedged = true;
            }
        }
        anchors::g_src = savedSrc;
    }

    long long wedgeT = 30000;
    if (g_cfg.stallBound)
        if (auto* plw = PlayLayer::get())
            wedgeT = std::max<long long>(30000, (long long)(0.75 * (double)std::max<long long>(
                                         40000, (long long)((double)plw->m_levelLength / 0.9) + 4000)));

    const bool overlongOld = dt > wedgeT;
    if (overlongOld != overlongEnd) {
        char vd[224];
        snprintf(vd, sizeof(vd), "dpsolve:   [verdict] overlong: the old rule (death t=%lld > wedgeT %lld) says %d, the guard's verdict (%d) says %d",
                 dt, wedgeT, (int)overlongOld, (int)verdict.kind, (int)overlongEnd);
        writeResult(vd);
    }
    if (overlongEnd) wasWedged = true;

    g_hudIter = g_iter;
    if (deathX > g_hudVerifiedX) g_hudVerifiedX = deathX;
    char b[256];
    snprintf(b, sizeof(b), "dpsolve: iter %d: death t=%lld x=%.1f (best t=%lld)",
             g_iter, dt, (double)deathX, g_bestDeath);
    writeResult(b);

    if (g_waveRelaxed && g_waveRelaxedX >= 0.f && deathX > g_waveRelaxedX + kWaveRelaxSpan) {
        g_waveRelaxed = false;
        g_waveRelaxedX = -1.f;
        writeResult("dpsolve:   past that stretch - Avoid glitches is back as chosen");
    }

    g_flownPlan = g_plan;
    logFingerprint(dt, deathX);

    std::error_code ec;
    const std::string pt = g_planPath + ".trace.csv", tt = g_tailPath + ".trace.csv";
    const bool hp = std::filesystem::exists(pt, ec), ht = std::filesystem::exists(tt, ec);
    std::string src;
    if (hp && ht)
        src = std::filesystem::last_write_time(tt, ec) > std::filesystem::last_write_time(pt, ec)
              ? tt : pt;
    else if (hp) src = pt;
    else if (ht) src = tt;

    const bool keepTarget = src.empty() && g_rjKeepTarget && g_rjAfterTick >= 0;
    g_rjKeepTarget = false;
    if (keepTarget) {

    } else if (!src.empty()
        && std::filesystem::copy_file(src, rejoinTracePath(),
                                      std::filesystem::copy_options::overwrite_existing, ec))
        g_rjAfterTick = dt;
    else
        g_rjAfterTick = -1;

    if (coinMissPost || postScored) {
        g_rjAfterTick = -1;
        writeResult("dpsolve:   [rejoin] off for this death - it is ranked at a missed coin, and "
                    "the old path past it is the one that missed it");
    }

    writeResult("dpsolve:   [rejoin] trace <- "
                + std::string(keepTarget ? "kept (the splice's source plan)"
                              : src.empty() ? "none" : (src == tt ? "tail" : "plan"))
                + " " + (g_rjAfterTick >= 0 ? fileSig(rejoinTracePath()) : std::string("-")));
    if (!keepTarget)
        g_rjOldIsJoin = g_rjTailJoined;
    if (g_rjOldIsJoin)
        writeResult("dpsolve:   [rejoin] the plan that died was itself a join - the next "
                    "searches do not join it");

    const bool wkHaveKill = solver::g_killAttempt == g_attempt && solver::g_killAttempt >= 0;
    std::string wallKey;
    {
        char kk[96];
        if (wasWedged) {
            snprintf(kk, sizeof(kk), "guard%d", (int)verdict.kind);
        } else {

            const bool wkSelf = g_cfg.wallKeySelf && wkHaveKill && !solver::g_killSelf.empty();
            const bool wkSelfCoin = wkSelf && solver::g_killSelf.rfind("coin", 0) == 0;
            int sect = 0;
            if (!wkHaveKill || solver::g_killUid < 0 || (wkSelf && !wkSelfCoin))
                for (const ModePortal& mp : g_modePortals) if ((double)wkX >= mp.x) ++sect;
            if (!wkHaveKill) snprintf(kk, sizeof(kk), "norec/m%df%dz%dd%d/s%d", wkMode, wkFlip, wkMini, wkDual, sect);
            else if (wkSelfCoin) snprintf(kk, sizeof(kk), "self/%s/m%df%dz%dd%d", solver::g_killSelf.c_str(), wkMode, wkFlip, wkMini, wkDual);
            else if (wkSelf) snprintf(kk, sizeof(kk), "self/%s/m%df%dz%dd%d/s%d", solver::g_killSelf.c_str(), wkMode, wkFlip, wkMini, wkDual, sect);
            else if (solver::g_killUid < 0) snprintf(kk, sizeof(kk), "none/m%df%dz%dd%d/s%d", wkMode, wkFlip, wkMini, wkDual, sect);
            else snprintf(kk, sizeof(kk), "u%d/m%df%dz%dd%d", solver::g_killUid, wkMode, wkFlip, wkMini, wkDual);
        }
        wallKey = kk;
    }
    g_curDeathKey = wallKey;
    const bool wkKeyed = wallKey.rfind("norec", 0) != 0;
    const bool wkHaveLast = g_lastDeath >= 0 && !g_wallKeyLast.empty();
    const bool wkSameAsLast = wkHaveLast && wkKeyed && wallKey == g_wallKeyLast;
    const int sameDeathsOld = ++g_deathRuns[dt / 4];
    const int sameDeaths = wkKeyed ? ++g_deathRunsKey[wallKey] : 1;
    if (sameDeathsOld != sameDeaths) {
        char vd[256];
        snprintf(vd, sizeof(vd), "dpsolve:   [wallkey2] DIFF deaths at this wall: the old tick-bucket count (dt/4) says %d, the key's count says %d (t=%lld key=%s)",
                 sameDeathsOld, sameDeaths, (long long)dt, wallKey.c_str());
        writeResult(vd);
    }
    if (g_cfg.dpCapEnvRepeat > 0 && !g_capEnvNow && sameDeaths >= g_cfg.dpCapEnvRepeat) {
        g_capEnvNow = true;
        char eb[200];
        snprintf(eb, sizeof(eb), "dpsolve:   [capenv] the same wall %d times (t=%lld) - the searches keep each class's "
                 "extremes first from here (--capenvelope), until the run is deeper", sameDeaths, (long long)dt);
        writeResult(eb);
    }

    if (g_cfg.dpMissedPortalRepeat > 0 && !g_triedMissedPortal && sameDeaths >= g_cfg.dpMissedPortalRepeat) {
        anchors::ladderOn(false);

        const long long mt = missedPortalAtMismatch();
        if (mt > 0) {
            g_triedMissedPortal = true;
            g_forceAnchorT = mt - kPortalSettle;
            char fb[96];
            snprintf(fb, sizeof(fb), "%.1f,%.1f,%d,-1e18,1e18",
                     g_missedPortalX + 45.0, g_missedPortalX + 75.0, g_missedPortalMode);
            g_forcePortalBand = fb;
            char mb[256];
            snprintf(mb, sizeof(mb), "dpsolve:   [portalretry] the same wall %d times (t=%lld) - a [fixup] record at t=%lld has the model in another mode than GD (%d); the next ladder goes back to the mode portal at "
                     "t=%lld and forces the crossing (--deadband %s)", sameDeaths, (long long)dt, g_modeMismatchT, g_modeMismatchGd, mt, fb);
            writeResult(mb);
        } else if (sameDeaths == g_cfg.dpMissedPortalRepeat) {
            char mb[200];
            snprintf(mb, sizeof(mb), "dpsolve:   [portalretry] the same wall %d times (t=%lld) - not fired: %s", sameDeaths, (long long)dt,
                     g_modeMismatchT < 0 ? "no [fixup] record at this wall has the model in another mode than GD" : "the first mode portal after the mismatch does not set GD's mode");
            writeResult(mb);
        }
    }

    bool repeatSame = false;
    {
        const std::string fnv = planFnv(g_plan);
        repeatSame = fnv == g_prevFlownFnv && dt == g_prevFlownDeath;
        g_prevFlownFnv = fnv;
        g_prevFlownDeath = dt;
        if (g_cfg.dpFastVetoAll && !repeatSame && !g_flownDeaths.emplace(fnv, dt).second) {
            repeatSame = true;
            writeResult("dpsolve:   [veto] this plan already died on this tick in an earlier round - "
                        "a deterministic repeat, not new evidence");
        } else if (repeatSame) {
            writeResult("dpsolve:   [veto] the same plan died on the same tick as the round before - "
                        "a deterministic repeat, not new evidence");
        }
        g_roundRepeated = repeatSame;
    }

    if (sameDeaths >= 8 && !repeatSame) {
        char r8[200];
        snprintf(r8, sizeof(r8), "dpsolve:   [repeat8] the same wall %d times (t=%lld key=%s) and the plan is not a repeat of an earlier one: %s",
                 sameDeaths, (long long)dt, wallKey.c_str(), g_cfg.repeatOnly ? "cfg repeatonly: not forced" : "the count forces the phantom check, repeatSame would not");
        writeResult(r8);
    }
    if (coinMiss) {

        if (!coinMissPost && g_coinMarginNow < kCoinMarginMax) {
            g_coinMarginNow = std::min(kCoinMarginMax,
                                       g_coinMarginNow + kCoinMarginStep);
            char cb[176];
            snprintf(cb, sizeof(cb), "dpsolve:   [coin] the game refused a coin the plan claimed "
                     "- asking for %.0f px inside it from here on", g_coinMarginNow);
            writeResult(cb);
        }
        writeResult(coinMissPost
                        ? "dpsolve:   [coin] a clear short of a coin, filed at the closest approach"
                          " to it - a death for the ladder, not for the kill fixups or the veto"
                        : "dpsolve:   [coin] ended at a missed coin - a death for the ladder and the "
                          "fixups, but not for the phantom veto");
    }
    else {
        checkPhantom(postScored ? physDt : dt, postScored ? (double)physX : (double)deathX,
                     wasWedged || (!g_cfg.repeatOnly && sameDeaths >= 8),
                     (!g_cfg.repeatOnly && sameDeaths >= 8) || repeatSame);
        checkVoidRun(dt, (double)deathX);
    }

    if (wasWedged && !g_triedMissedPortal) {
        anchors::ladderOn(false);
        const long long mt = missedPortalTick();
        if (mt > 0) {
            g_triedMissedPortal = true;
            g_forceAnchorT = mt - kPortalSettle;
            char fb[96];
            snprintf(fb, sizeof(fb), "%.1f,%.1f,%d,-1e18,1e18",
                     g_missedPortalX + 45.0, g_missedPortalX + 75.0, g_missedPortalMode);
            g_forcePortalBand = fb;
            char mb[256];
            snprintf(mb, sizeof(mb), "dpsolve:   the wedge names it - the run crossed a mode "
                     "portal at t=%lld in the wrong mode; going back there and forcing the "
                     "crossing (--deadband %s)", mt, fb);
            writeResult(mb);
        }
    }
    if (g_iter > g_cfg.dpMaxIters) {
        writeResult("dpsolve: iteration budget exhausted (" + std::to_string(g_cfg.dpMaxIters)
                    + ") - stopping");
        g_stop = true;
        g_hudPhase = "gave up: out of iterations";
        giveUp("it ran out of repair rounds", "dpsolve_budget");
        return;
    }

    int coinOver = -1;
    if (g_cfg.coinOverDepth && g_cfg.coinMissPost && g_postCoins && g_bestDeath >= 0
        && !wasWedged && !voidAttempt && dt <= g_bestDeath) {
        int had = 0;
        for (auto it = anchors::g_deepest.rbegin(); it != anchors::g_deepest.rend(); ++it)
            if (it->valid) { had = it->coins; break; }
        int got = 0;
        for (size_t i = 0; i < solver::g_coins.size() && i < solver::g_coinGdTick.size() && i < 8; ++i)
            if (solver::g_coinGdTick[i] >= 0) got |= 1 << i;
        const int more = got & ~had & g_postCoins;
        if ((got & had) == had && more)
            for (int i = 0; i < 8; ++i)
                if ((more >> i) & 1) { coinOver = i; break; }
        if (coinOver >= 0) {
            char cb[224];
            snprintf(cb, sizeof(cb), "dpsolve:   [coin] took coin %d (GD t=%lld), which the deepest "
                     "plan (0x%x, ranked t=%lld) never had - this plan (0x%x, died t=%lld) replaces it "
                     "(cfg coinoverdepth)", coinOver, (long long)solver::g_coinGdTick[(size_t)coinOver],
                     had, g_bestDeath, got, dt);
            writeResult(cb);
        }
    }

    const bool voidCredit = g_cfg.voidBand && g_cfg.voidCredit && wasWedged && g_voidDt == dt && g_voidT0 > g_bestDeath;

    int laneDir = 0;
    bool laneByX = false;
    if ((g_cfg.dpNeedSpeed || g_cfg.dpDeepestByX) && !wasWedged && g_bestDeath >= 0 && g_bestDeathX > 0.f) {
        const double xr = std::min((double)deathX, (double)g_bestDeathX) - 100.0;

        const double xEnd = std::min((double)deathX, (double)g_bestDeathX) + 1.0;
        float speedNew = 0.f, speedOld = 0.f;
        auto laneAt = [&](const std::vector<AnchorRow>& v, float& speed) -> bool {
            bool on = false;
            float hi = 0.f;
            for (size_t k = 2; k < v.size(); ++k) {
                if (!v[k].valid) continue;
                if (!on) {
                    if ((double)v[k].x < xr) continue;
                    on = true;
                    speed = v[k].speed;
                }
                if ((double)v[k].x > xEnd) break;
                if (v[k].gframe != 0 || v[k].x < hi - 30.f) return false;
                hi = std::max(hi, v[k].x);
            }
            return on;
        };
        const bool laneOk = laneAt(anchors::g_dead, speedNew) && laneAt(anchors::g_deepest, speedOld);
        const float sNew = laneOk ? speedNew : 0.f, sOld = laneOk ? speedOld : 0.f;
        if (g_cfg.dpNeedSpeed && sNew > 0.5f && sOld > 0.5f && std::fabs(sNew - sOld) > 0.05f) {

            if ((double)deathX > (double)g_bestDeathX + kLaneMargin) laneDir = 1;
            else if ((double)deathX < (double)g_bestDeathX - kLaneMargin) laneDir = -1;
            if (laneDir < 0 && g_cfg.dpSpeedFirst && rungWall() != g_laneWall) {
                g_laneWall = rungWall();
                g_laneKey = rungKey();
                g_laneFirstSaid = false;
            }
            char sb2[300];
            snprintf(sb2, sizeof(sb2), "dpsolve:   [secspeed] this flight was at %.1fx at x=%.0f and the deepest plan at %.1fx: "
                     "t=%lld x=%.0f against t=%lld x=%.0f - ranked by x, %s", (double)sNew, xr, (double)sOld, dt,
                     (double)deathX, g_bestDeath, (double)g_bestDeathX,
                     laneDir > 0 ? "deeper" : (laneDir < 0 ? "not deeper" : "level"));
            writeResult(sb2);
        }

        if (g_cfg.dpDeepestByX && laneDir == 0 && laneOk) {
            if ((double)deathX > (double)g_bestDeathX + kDeepByXMargin) laneDir = 1;
            else if ((double)deathX < (double)g_bestDeathX - kDeepByXMargin) laneDir = -1;
            if (laneDir != 0) {
                laneByX = true;
                char sb4[280];
                snprintf(sb4, sizeof(sb4), "dpsolve:   [deepbyx] t=%lld x=%.0f against the deepest plan t=%lld x=%.0f (comparable from x=%.0f): ranked by x, %s",
                         dt, (double)deathX, g_bestDeath, (double)g_bestDeathX, xr, laneDir > 0 ? "deeper" : "not deeper");
                writeResult(sb4);
            }
        }
    }
    const bool tickDeeper = laneDir == 0 ? dt > g_bestDeath : laneDir > 0;

    const bool skyHere = !wasWedged && skyKill() && std::llabs(solver::g_killTick - dt) <= 1;

    const bool skyRepeat = skyHere && g_bestIsSky && g_bestDeath >= 0 && wallKey == g_bestKey;
    if (skyRepeat && g_skyBanKey != wallKey) {
        g_skyBanKey = wallKey;
        writeResult("dpsolve:   [skydeath] the deepest plan died at GD's ceiling again (key " + wallKey + ") - ceiling deaths with this key no longer rank");
    }
    const bool skyDeath = skyHere && !g_skyBanKey.empty() && wallKey == g_skyBanKey;
    if (skyDeath) {
        char sb3[200];
        snprintf(sb3, sizeof(sb3), "dpsolve:   [skydeath] GD's ceiling killed it at t=%lld (py=%.1f, max gameplay y %.0f) - not a depth", dt, (double)solver::g_killPy, (double)g_maxPlayYLive);
        writeResult(sb3);
    }
    const bool deeper = (tickDeeper || coinOver >= 0 || voidCredit) && (!wasWedged || voidCredit) && !skyDeath;
    long long useT = dt;

    int outcome = itermap::KindRewind;

    const bool repeatCreep = g_cfg.repeatGrow && deeper && repeatSame && g_bestDeath >= 0;
    const bool creep = (g_bestDeath >= 0 && wallSame(wallKey, g_bestKey, dt, g_bestDeath)) || repeatCreep;
    if (deeper && creep) {
        const int before = g_curBackoff;
        g_curBackoff = std::min(g_curBackoff * 4, 3600);
        char cb[256];
        snprintf(cb, sizeof(cb), "dpsolve:   [wallkey] t=%lld is deeper than the best (t=%lld) but has the wall's own key (%s): the same wall creeping, not progress - backoff %d -> %d, nothing given back",
                 (long long)dt, (long long)g_bestDeath, wallKey.c_str(), before, g_curBackoff);
        writeResult(cb);
        if (repeatCreep) writeResult("dpsolve:   [repeatgrow] the same plan died on the same tick as the round before (a deterministic repeat): counted as the same wall (cfg repeatgrow)");
    }
    if (deeper) {

        if (!creep) g_stallRuns = 0;

        if (g_capTier != 0 && !creep) {
            writeResult("dpsolve:   deeper - back to the cheap search");
            g_capTier = 0;
        }
        if (g_capEnvNow && !creep) {
            writeResult("dpsolve:   [capenv] deeper - back to the plain cap");
            g_capEnvNow = false;
        }
        if (g_horizonNow != horizonDefault() && !creep) {
            if (horizonDefault() == g_horizonFull)
                snprintf(b, sizeof(b), "dpsolve:   deeper at t=%lld - back to planning the whole "
                         "level (%d ticks)", dt, g_horizonFull);
            else
                snprintf(b, sizeof(b), "dpsolve:   deeper at t=%lld - back to planning %d ticks "
                         "at a time", dt, horizonDefault());
            writeResult(b);
            g_horizonNow = horizonDefault();
        }
        if (!creep) g_triedWholeLevel = false;

        if (laneDir > 0 && !laneByX) {
            g_speedLockX = std::max(g_speedLockX, (double)g_bestDeathX);
            g_needSpeedMul = 0.0;
            g_needSpeedRung = false;
            writeResult("dpsolve:   [secspeed] crossed the old wall (x=" + std::to_string((long long)g_bestDeathX)
                        + ") in another lane: the speed changes up to there are not asked again");
        }
        if (skyHere && !g_bestIsSky) { g_preSkyPlan = g_best; g_preSkyDeath = g_bestDeath; g_preSkyKey = g_bestKey; g_preSkyX = g_bestDeathX; }
        g_bestIsSky = skyHere;
        g_bestDeath = dt;
        g_bestKey = wallKey;
        g_bestDeathX = deathX;
        if (g_voidDt == dt) voidDeeper("is");

        if (g_cfg.routePrereq && g_routeNeedUid != deathNeed) {
            snprintf(b, sizeof(b), deathNeed >= 0
                         ? "dpsolve:   [route] the wall is the box uid %d - searches that start before "
                           "it have to enter it"
                         : "dpsolve:   [route] the wall no longer waits on a box (was uid %d)",
                     deathNeed >= 0 ? deathNeed : g_routeNeedUid);
            writeResult(b);
        }
        g_routeNeedUid = deathNeed;
        g_best = g_plan;

        if (resumestore::g_active && !resumestore::save(g_cfg.levelId, resumestore::g_key, g_best, dt))
            log::warn("resume: could not save the partial solution of lv{}", g_cfg.levelId);
        if (!creep) g_spentAnchors.clear();

        if (!creep) {
            g_triedMissedPortal = false;
            g_modeMismatchT = -1; g_modeMismatchGd = -1;
        }

        if (!creep) g_escalations = 0;
        anchors::keepAsDeepest();
        cpflight::keepAsDeepest();
        anchors::ladderOn(false);
        if (!creep) {
            g_curBackoff = kBackOff;
            g_followSolved = 0;
            g_followPeak = -1;
            g_followForced = 0;
        }
        outcome = itermap::KindDeeper;
    } else if (g_lastTailSolved && !skyDeath
               && (dt > std::max(g_lastDeath, g_followPeak) || g_followSolved < 4)) {

        const long long ref = std::max(g_lastDeath, g_followPeak);
        outcome = itermap::KindFollow;
        if (dt > g_lastDeath && dt <= ref) {
            snprintf(b, sizeof(b), "dpsolve:   t=%lld is above the last death (t=%lld) but not "
                     "above this wall's follow peak (t=%lld) - a repeat, not progress", dt,
                     g_lastDeath, ref);
            writeResult(b);
        }

        g_followSolved = (dt > ref && !creep) ? 0 : g_followSolved + 1;
        g_followPeak = std::max(g_followPeak, dt);
        snprintf(b, sizeof(b), "dpsolve:   regression to t=%lld on a solved branch - following "
                 "it (%d/4, best %lld)", dt, g_followSolved, g_bestDeath);
        writeResult(b);
        anchors::ladderOn(false);
        g_curBackoff = creep ? std::min(g_curBackoff * 4, 3600) : kBackOff;
    } else if (g_followForced > 0 && (dt > g_lastDeath || g_followForced > 1)) {

        outcome = itermap::KindForced;
        if (dt <= g_lastDeath) --g_followForced;
        snprintf(b, sizeof(b), "dpsolve:   %s t=%lld on the forced route - "
                 "following it (%d left, best %lld)",
                 dt > g_lastDeath ? "progress to" : "regression to",
                 dt, g_followForced, g_bestDeath);
        writeResult(b);
        anchors::ladderOn(false);
        g_curBackoff = kBackOff;
    } else {

        if (g_anchorT > 0) g_spentAnchors.insert(g_anchorT);
        if (g_bestDeath >= 0) g_plan = g_best;
        anchors::ladderOn(true);
        g_curBackoff = std::min(g_curBackoff * 4, 3600);
        useT = g_bestDeath;
        snprintf(b, sizeof(b), "dpsolve:   no improvement (best %lld) - rewound to the deepest "
                 "plan (t=%lld), backoff %d", g_bestDeath, g_bestDeath, g_curBackoff);
        writeResult(b);
        ++g_stallRuns;

        if (g_stallRuns >= kStallToUnseen && !g_needUnseen) {
            g_needUnseen = true;
            writeResult("dpsolve:   stuck - from here the search must also enter the doors "
                        "whose effect it has not seen");
        }
        if (g_stallRuns >= kStallToShorten && g_horizonNow == g_horizonFull
            && horizonShort() != g_horizonFull) {

            g_horizonNow = horizonShort();
            snprintf(b, sizeof(b), "dpsolve:   %d rounds without progress - planning %d ticks "
                     "at a time so the game checks each step", g_stallRuns, horizonShort());
            writeResult(b);
        }

    }

    if (wasWedged) outcome = itermap::KindWedge;
    {

        const std::vector<AnchorRow>* savedSrcIm = anchors::g_src;
        anchors::ladderOn(false);
        float dy = 0.f;
        for (long long k = std::min(dt, 400000LL); k > 0 && k > dt - 8; --k)
            if (const AnchorRow* r = anchors::row(k)) { dy = r->y; break; }

        mapTail(*anchors::g_src, g_iter, outcome, g_anchorT, dt);
        anchors::g_src = savedSrcIm;
        itermap::addDeath(g_iter, dt, deathX, dy, outcome, g_anchorT, g_anchorX, g_curBackoff);
    }

    if (g_cfg.dpStepHorizon > 0) {

        const long long ranDt = (g_cfg.dpHorizonPhys && !wasWedged) ? physDt : dt;
        const long long ran = ranDt - std::max<long long>(0, g_anchorT);

        const bool sameWallOld = (outcome != itermap::KindDeeper) && g_lastDeath >= 0
                                 && std::llabs(dt - g_lastDeath) <= 8;
        const bool sameWall = (outcome != itermap::KindDeeper || creep) && wkSameAsLast;
        if (sameWall != sameWallOld) {
            char vd[256];
            snprintf(vd, sizeof(vd), "dpsolve:   [wallkey2] DIFF same wall as the last stop: the old test (within 8 ticks) says %d, the key says %d (t=%lld last t=%lld key=%s last=%s)",
                     (int)sameWallOld, (int)sameWall, (long long)dt, (long long)g_lastDeath, wallKey.c_str(), wkHaveLast ? g_wallKeyLast.c_str() : "-");
            writeResult(vd);
        }
        g_wallRepeats = sameWall ? g_wallRepeats + 1 : 0;
        const int stepNow = stepH();
        int want = (ran < stepNow && g_wallRepeats < 2) ? stepNow : g_horizonFull;

        if (g_cfg.dpHorizonGrow >= 100 && g_horizonFull >= g_cfg.dpHorizonGrowMin && want == g_horizonFull && g_wallRepeats < 2) {
            long long grown = std::max<long long>(stepNow, ran * g_cfg.dpHorizonGrow / 100);
            if (g_cfg.dpHorizonMax > 0) grown = std::min<long long>(grown, std::max(g_cfg.dpHorizonMax, stepNow));
            want = (int)std::min<long long>(g_horizonFull, grown);
        }

        g_horizonFullAsked = g_wallRepeats >= 2;
        if (want != g_horizonNow) {
            snprintf(b, sizeof(b), "dpsolve:   the game ended the plan %lld ticks past its anchor "
                     "- planning %d ticks next", ran, want);
            writeResult(b);
            g_horizonNow = want;
        }
    }

    {
        const bool haveKill = wkHaveKill;
        const std::string& key = wallKey;
        const bool haveLast = wkHaveLast;
        const bool keySame = wkSameAsLast;
        const bool near8 = g_lastDeath >= 0 && std::llabs(dt - g_lastDeath) <= 8;
        const bool creep30 = g_lastDeath >= 0 && std::llabs(dt - g_lastDeath) <= kAutoCreep;
        const bool diff = haveLast && (keySame != near8 || keySame != creep30);

        const std::string grp = (haveKill && !solver::g_killGroups.empty() && !wasWedged) ? solver::g_killGroups : std::string("-");
        bool grpShare = false;
        if (haveLast && grp != "-" && g_wallGroupsLast != "-") {
            size_t p = 0;
            while (p < grp.size() && !grpShare) {
                size_t q = grp.find(',', p); if (q == std::string::npos) q = grp.size();
                const std::string tok = "," + grp.substr(p, q - p) + ",";
                grpShare = ("," + g_wallGroupsLast + ",").find(tok) != std::string::npos;
                p = q + 1;
            }
        }
        char wk[420];
        snprintf(wk, sizeof(wk), "dpsolve:   [wallkey]%s t=%lld key=%s prev=%s (t=%lld) same=%d | near8=%d creep30=%d bucket=%d | grp=%s prevgrp=%s grpshare=%d ox=%.0f oy=%.0f",
                 diff ? " DIFF" : "", (long long)dt, key.c_str(), haveLast ? g_wallKeyLast.c_str() : "-",
                 (long long)g_lastDeath, (int)keySame, (int)near8, (int)creep30, sameDeaths,
                 grp.c_str(), haveLast ? g_wallGroupsLast.c_str() : "-", (int)grpShare, (double)(haveKill ? solver::g_killX : 0.f), (double)(haveKill ? solver::g_killY : 0.f));
        writeResult(wk);
        g_wallKeyLast = key;
        g_wallAgain = keySame;
        g_wallGroupsLast = grp;
        printWallSiteLine();
    }
    g_lastDeath = dt;
    g_lastDeathX = deathX;

    g_lastDeathPhys = postScored ? physDt : dt;
    g_lastDeathCoinMiss = coinMiss;

    if (g_cfg.dpSecCoinRung && g_cfg.coinRoute) {
        if (g_coinWallCoin >= 0 && (size_t)g_coinWallCoin < solver::g_coinGdTick.size()
            && solver::g_coinGdTick[(size_t)g_coinWallCoin] >= 0) {
            writeResult("dpsolve:   [secauto] coin " + std::to_string(g_coinWallCoin)
                        + " taken - its wall (t=" + std::to_string(g_coinWall) + ") is down");
            g_coinWall = -1;
            g_coinWallCoin = -1;
            g_coinWallKey.clear();
            g_coinWallPlan.clear();
        }

        const int wallCoin = solver::g_coinMissIdx >= 0 ? solver::g_coinMissIdx
                             : (coinMissPost ? g_postMissCoin : -1);

        const long long wallT = (solver::g_coinMissIdx < 0 && coinMissPost && g_postMissCrossT > 0)
                                    ? g_postMissCrossT : physDt;

        if (coinMiss && wallCoin >= 0 && deathNeed < 0) {
            const std::string newCoinKey = "coin" + std::to_string(wallCoin) + ":" + wallKey;
            wallDiff("coin wall", !(g_coinWallCoin != wallCoin || std::llabs(g_coinWall - wallT) > kAutoCreep), !(g_coinWallCoin != wallCoin || g_coinWallKey != newCoinKey), wallT);
            if (g_coinWallCoin != wallCoin || g_coinWallKey != newCoinKey)
                writeResult("dpsolve:   [secauto] coin wall: coin " + std::to_string(wallCoin)
                            + (solver::g_coinMissIdx >= 0 ? " cut" : " missed (clear refused)")
                            + " at t=" + std::to_string(wallT)
                            + (wallT != physDt ? " (its first crossing; ranked at t="
                                                     + std::to_string(physDt) + ")" : ""));
            g_coinWall = wallT;
            g_coinWallCoin = wallCoin;
            g_coinWallKey = newCoinKey;
            g_coinWallPlan = g_plan;
        } else if (coinMiss && wallCoin >= 0 && deathNeed >= 0 && g_coinWall >= 0) {
            writeResult("dpsolve:   [route] coin wall (coin " + std::to_string(g_coinWallCoin)
                        + " at t=" + std::to_string(g_coinWall) + ") set aside - the wall is the box"
                        " uid " + std::to_string(deathNeed));
            g_coinWall = -1;
            g_coinWallCoin = -1;
            g_coinWallKey.clear();
            g_coinWallPlan.clear();
        }
    }

    if (skyRepeat && !wasWedged) {
        g_bestIsSky = false;
        if (g_preSkyDeath >= 0 && !g_preSkyPlan.empty()) {
            writeResult("dpsolve:   [skydeath] the deepest slot goes back to the plan the ceiling flight replaced (t=" + std::to_string(g_preSkyDeath) + ")");
            g_restorePlanPath = std::string(DATA_DIR) + "/dp_restore_plan.txt";
            writeInputsFile(g_restorePlanPath, g_preSkyPlan);
            g_plan = g_preSkyPlan;
            g_best = g_preSkyPlan;
            g_bestDeath = -1;
            g_bestKey.clear();
            g_bestDeathX = 0.f;
            g_preSkyPlan.clear(); g_preSkyDeath = -1;
            g_spentAnchors.clear();
            g_stallRuns = 0;
            g_curBackoff = kBackOff;
            anchors::ladderOn(false);
            spawn(JobRestorePlan, 0, "flying the plan a ceiling flight replaced");
            return;
        }
        if (g_cfg.skyDeathKeep) {
            writeResult("dpsolve:   [skydeath] the ceiling flight was the run's first death and no plan is behind it: the deepest slot keeps it, for the section solve (cfg skydeathkeep)");
        } else {
            writeResult("dpsolve:   [skydeath] the ceiling flight was the run's first death: the deepest slot is emptied");
            g_best.clear();
            g_bestDeath = -1;
            g_bestKey.clear();
            g_bestDeathX = 0.f;
        }
    }

    if (g_retired.active && !wasWedged) {
        if ((float)deathX > g_retired.branchX + 100.f) { g_retired.branchX = deathX; g_retired.stall = 0; }
        else ++g_retired.stall;
        if ((double)deathX > (double)g_retired.x + kSpeedCross) {
            snprintf(b, sizeof(b), "dpsolve:   [secspeed] the switched plan reached x=%.0f, past the kept plan's x=%.0f "
                     "(t=%lld): the kept plan is let go", (double)deathX, (double)g_retired.x, g_retired.t);
            writeResult(b);
            g_retired = RetiredBest{};
        } else if (g_retired.stall >= g_cfg.dpRetireStall && (double)g_retired.branchX < (double)g_retired.x - kLaneMargin) {
            snprintf(b, sizeof(b), "dpsolve:   [secspeed] the switched plan stands at x=%.0f after %d rounds, short of the "
                     "plan it replaced (x=%.0f, t=%lld): that plan is flown again", (double)g_retired.branchX,
                     g_retired.stall, (double)g_retired.x, g_retired.t);
            writeResult(b);
            g_restorePlanPath = std::string(DATA_DIR) + "/dp_restore_plan.txt";
            writeInputsFile(g_restorePlanPath, g_retired.plan);
            g_plan = g_retired.plan;
            g_best = g_retired.plan;
            g_bestDeath = -1;
            g_bestKey.clear();
            g_bestDeathX = 0.f;
            g_spentAnchors.clear();
            g_stallRuns = 0;
            g_nsNext = g_nsChanges.size();
            g_needSpeedMul = 0.0;
            g_needSpeedRung = false;
            g_retired = RetiredBest{};
            anchors::ladderOn(false);
            g_curBackoff = kBackOff;
            spawn(JobRestorePlan, 0, "flying the plan a speed switch replaced");
            return;
        }
    }

    if (g_cfg.dpSecAuto) {

        const double roundWork = g_autoRoundWork + kWorkReplayTick * (double)std::max(0LL, dt);
        g_autoRoundWork = 0.0;

        if (!autoSync()) g_autoWallWork += roundWork;
        ++g_autoWallRounds;
        char why[128] = "";
        if (g_cfg.dpSecNoRec > 0 && g_autoNoRec >= g_cfg.dpSecNoRec)
            snprintf(why, sizeof(why), "the recorder wrote nothing for %d deaths", g_autoNoRec);
        else if (g_cfg.dpSecStall > 0 && g_autoWallRounds >= g_cfg.dpSecStall)
            snprintf(why, sizeof(why), "%d rounds", g_autoWallRounds);
        else if (g_cfg.dpSecRent && g_autoWallWork >= autoRungEstimate())
            snprintf(why, sizeof(why), "%.1f s-equiv of work spent (a rung is ~%.1f, %d measured)",
                     g_autoWallWork / 1e6, autoRungEstimate() / 1e6, g_autoRungN);

        if (why[0] && g_cfg.dpSecBoxWait && g_cfg.routePrereq && deathNeed >= 0) {
            writeResult(std::string("dpsolve:   [secauto] ") + why + " - no section solve: the wall is "
                        "the box uid " + std::to_string(deathNeed) + " (cfg dpsecboxwait)");
            why[0] = 0;
        }
        if (why[0] && wideFirstSolve(why)) return;

        if (why[0] && g_cfg.dpUnseenFirst && !g_needUnseen && !g_secReqPending) {
            g_needUnseen = true;
            writeResult(std::string("dpsolve:   [secauto] ") + why + " - the doors the search has "
                        "not entered first, then the rung (cfg dpunseenfirst)");
            why[0] = 0;
        }

        if (why[0] && g_cfg.dpNeedSpeed && !g_secReqPending && speedArm(why)) why[0] = 0;

        const bool awayOld = g_lastDeathPhys >= 0 && g_lastDeathPhys + kAutoCreep < rungWall();
        const bool awayNow = g_lastDeathPhys >= 0 && g_lastDeathPhys < rungWall() && !wallSame(wallKey, wallDeathKey(), g_lastDeathPhys, rungWall());
        if (why[0] && g_cfg.dpSecRecAway && !g_secReqPending) wallDiff("recAway", awayOld, awayNow, rungWall());
        if (why[0] && g_cfg.dpSecRecAway && !g_secReqPending && awayNow) {
            g_autoRecordThenRung = true;
            g_autoRecordWhy = why;
            writeResult(std::string("dpsolve:   [secauto] ") + why + " at the wall t="
                        + std::to_string(rungWall()) + ", but this round died at t="
                        + std::to_string(g_lastDeathPhys)
                        + " - recording it first, then the rung (cfg dpsecrecaway)");
            why[0] = 0;
        }
        if (why[0] && autoFire(why)) return;

        const bool solvedAtOld = dt >= g_bestDeath - kAutoCreep;
        const bool solvedAtNow = dt >= g_bestDeath || wallSame(wallKey, g_bestKey, dt, g_bestDeath);
        if (g_cfg.dpSecSolved && flownClaimedGoal && !coinMiss && !g_secReqPending) wallDiff("secsolved at wall", solvedAtOld, solvedAtNow, g_bestDeath);
        if (g_cfg.dpSecSolved && flownClaimedGoal && !coinMiss && !g_secReqPending
            && solvedAtNow && !autoTried()) {
            g_autoRecordThenRung = true;
            g_autoRecordWhy.clear();
            writeResult("dpsolve:   [secauto] a plan that reached the end died at t="
                        + std::to_string(dt) + " - recording, then a section solve");
        }
    }

    spawn(JobLadder, useT, "learning where the model was wrong, then re-solving");
}

constexpr long long kDeepRefire = 300;

inline bool levelHasMovingParts() {
    return grouptrace::g_on && !grouptrace::g_objs.empty();
}

inline bool levelNeedsBootstrap() {
    if (!levelHasMovingParts()) return false;
    if (!grouptrace::g_bootGate) return true;
    return grouptrace::g_nonQuiet > 0 || grouptrace::g_areaMovers > 0;
}
inline std::string bootstrapKey() { return std::to_string(g_cfg.levelId) + ":" + std::to_string(g_csv.size()) + ":" + std::to_string(std::hash<std::string>{}(g_csv)); }
inline bool startBootstrapRecord() {
    if (levelHasMovingParts() && !levelNeedsBootstrap()) {
        char b[200];
        snprintf(b, sizeof(b), "dpsolve: bootstrap record skipped (bootstrapgate): %zu tracked objects, all smartQuiet, and no Area mover trigger",
                 grouptrace::g_objs.size());
        writeResult(b);
    }
    const bool spawnOnly = !levelNeedsBootstrap() && solver::g_levelTwoPlayer;
    if (!levelNeedsBootstrap() && !spawnOnly) return false;
    if (g_bootSkip && !spawnOnly && resumestore::g_resumed && g_bootDiscarded.count(bootstrapKey())) {
        writeResult("dpsolve: bootstrap record skipped (bootskip): the last one on this level took no samples and was discarded, and a pass with no inputs would end the same way");
        return false;
    }
    g_bootSpawnOnly = spawnOnly;
    g_bootKillerQuiet = 0;
    g_recordKind = RecBootstrap;
    g_deepActive = true;
    g_cfg.noDeath = true;
    g_cfg.inputs.clear();
    g_recordRequest = true;
    g_hudPhase = spawnOnly ? "taking the game's starting row of a two-player level" : "watching the level run itself, to see what moves";
    writeResult(spawnOnly ? "dpsolve: taking the starting row of a two-player level (no inputs, nodeath) before solving"
                          : "dpsolve: recording what the level does on its own (no inputs, nodeath) before solving");
    return true;
}

inline bool startDeepRecord() {
    if (!levelHasMovingParts() || g_deepActive) return false;
    if (g_bestDeath < 0) return false;
    if (g_deepDoneAt >= 0 && (g_bestDeath - g_deepDoneAt) < kDeepRefire) return false;
    g_deepDoneAt = g_bestDeath;
    g_recordKind = RecDeep;
    g_deepActive = true;
    g_deepStartTick = 0;
    g_cfg.noDeath = true;
    g_cfg.inputs = g_best;
    g_hudPhase = "recording the moving geometry to the end of the level";
    char b[192];
    snprintf(b, sizeof(b), "dpsolve: no anchor left - re-recording the moving geometry with "
             "nodeath over the deepest plan (t=%lld)", g_bestDeath);
    writeResult(b);
    g_recordRequest = true;
    return true;
}

constexpr long long kSwitchSpacing = 600, kSwitchFirst = 100;
inline std::string probeGroupsPath(int body) { return std::string(DATA_DIR) + "/dp_probe_b" + std::to_string(body) + ".txt"; }

inline bool startSwitchProbe(int body) {
    if (g_probeDepth < kSwitchFirst + 4 * kSwitchSpacing) return false;
    g_probeBody = body;
    g_recordKind = RecProbe;
    g_deepActive = true;
    g_cfg.noDeath = true;
    g_cfg.inputs.clear();
    for (long long t = kSwitchFirst; t + 40 < g_probeDepth; t += kSwitchSpacing) {
        g_cfg.inputs.push_back(InputCmd{(int)t, true, body == 2});
        g_cfg.inputs.push_back(InputCmd{(int)t + 2, false, body == 2});
    }
    g_recordRequest = true;
    g_hudPhase = "pressing each button on its own, to see what it moves";
    writeResult(std::string("dpsolve: switch probe: body ") + std::to_string(body) + " presses every " + std::to_string(kSwitchSpacing) + " ticks (nodeath)");
    return true;
}

struct SwProbeRow { long long t; double cx, cy, w, h, rot; int on; };
inline bool readGroupsFile(const std::string& path, std::unordered_map<int, std::vector<SwProbeRow>>& out) {
    std::ifstream f(path);
    if (!f) return false;
    std::string ln;
    while (std::getline(f, ln)) {
        if (ln.empty() || ln[0] == 't' || ln[0] == 'i') continue;
        long long t;
        int uid, on;
        double cx, cy, w, h, rot;
        if (std::sscanf(ln.c_str(), "%lld,%d,%lf,%lf,%lf,%lf,%d,%lf", &t, &uid, &cx, &cy, &w, &h, &on, &rot) == 8) out[uid].push_back({t, cx, cy, w, h, rot, on});
    }
    for (auto& kv : out)
        std::stable_sort(kv.second.begin(), kv.second.end(), [](const SwProbeRow& a, const SwProbeRow& b) { return a.t < b.t; });
    return !out.empty();
}
inline SwProbeRow swRowAt(const std::vector<SwProbeRow>& v, long long t) {
    size_t lo = 0, hi = v.size();
    while (lo < hi) {
        const size_t m = (lo + hi) / 2;
        if (v[m].t <= t) lo = m + 1;
        else hi = m;
    }
    return lo == 0 ? v.front() : v[lo - 1];
}
inline bool swDiffers(const SwProbeRow& a, const SwProbeRow& b) {
    return std::fabs(a.cx - b.cx) > 5e-4 || std::fabs(a.cy - b.cy) > 5e-4 || std::fabs(a.w - b.w) > 5e-4 || std::fabs(a.h - b.h) > 5e-4
           || std::fabs(a.rot - b.rot) > 5e-4 || a.on != b.on;
}

inline int swTableFor(int body, const std::unordered_map<int, std::vector<SwProbeRow>>& base,
                      const std::unordered_map<int, std::vector<SwProbeRow>>& probe, std::string& out) {
    std::vector<long long> taus;
    for (long long t = kSwitchFirst; t + 40 < g_probeDepth; t += kSwitchSpacing) taus.push_back(t);

    std::vector<std::vector<int>> moved(taus.size());
    for (const auto& kv : probe) {
        const auto bi = base.find(kv.first);
        const std::vector<SwProbeRow>& bl = bi != base.end() ? bi->second : kv.second;
        for (size_t k = 0; k < taus.size(); ++k)
            for (long long t = taus[k] + 1; t <= taus[k] + 12; ++t)
                if (swDiffers(swRowAt(kv.second, t), swRowAt(bl, t))) { moved[k].push_back(kv.first); break; }
    }

    size_t maxMoved = 0;
    for (const auto& m : moved) maxMoved = std::max(maxMoved, m.size());
    size_t a = 0;
    while (a + 1 < taus.size() && (moved[a].empty() || moved[a].size() * 2 < maxMoved)) ++a;
    if (a + 1 >= taus.size() || moved[a].empty() || moved[a + 1].empty()) return 0;
    std::vector<int> uids = moved[a];
    for (const int u : moved[a + 1]) if (std::find(uids.begin(), uids.end(), u) == uids.end()) uids.push_back(u);
    std::sort(uids.begin(), uids.end());
    char b[256];
    out = "switch 1\nbody " + std::to_string(body) + "\ntend " + std::to_string(g_probeDepth) + "\n";
    for (const int u : uids) {
        const std::vector<SwProbeRow>& pl = probe.at(u);
        const auto bi = base.find(u);
        const std::vector<SwProbeRow>& bl = bi != base.end() ? bi->second : pl;
        const SwProbeRow r0 = bl.front();
        snprintf(b, sizeof b, "r %d %.3f %.3f %.3f %.3f %d %.3f\n", u, r0.cx, r0.cy, r0.w, r0.h, r0.on, r0.rot);
        out += b;
        for (size_t i = 1; i < bl.size(); ++i) {
            snprintf(b, sizeof b, "b %d %lld %.3f %.3f %.3f %.3f %d %.3f\n", u, bl[i].t, bl[i].cx, bl[i].cy, bl[i].w, bl[i].h, bl[i].on, bl[i].rot);
            out += b;
        }
        for (int k = 1; k <= 2; ++k) {
            const long long tau = taus[a + (size_t)k - 1];
            const long long nxt = k == 1 ? taus[a + 1] : tau + kSwitchSpacing - 200;
            std::vector<long long> ticks{tau};
            for (const SwProbeRow& r : pl) if (r.t > tau && r.t < nxt) ticks.push_back(r.t);
            for (const SwProbeRow& r : bl) if (r.t > tau && r.t < nxt) ticks.push_back(r.t);
            std::sort(ticks.begin(), ticks.end());
            ticks.erase(std::unique(ticks.begin(), ticks.end()), ticks.end());
            for (const long long t : ticks) {
                const SwProbeRow x = swRowAt(pl, t), y = swRowAt(bl, t);
                snprintf(b, sizeof b, "c %d %d %lld %.3f %.3f %.3f %.3f %.3f %d\n", u, k, t - tau, x.cx - y.cx, x.cy - y.cy, x.w - y.w, x.h - y.h,
                         x.rot - y.rot, x.on != y.on ? 1 : 0);
                out += b;
            }
        }
    }
    return (int)uids.size();
}

inline void buildSwitchTable() {
    std::unordered_map<int, std::vector<SwProbeRow>> base;
    if (!readGroupsFile(g_groupsBootPath, base)) return;
    std::string best;
    int bestN = 0, bestBody = 0;
    for (int body = 1; body <= 2; ++body) {
        std::unordered_map<int, std::vector<SwProbeRow>> probe;
        if (!readGroupsFile(probeGroupsPath(body), probe)) continue;
        std::string text;
        const int n = swTableFor(body, base, probe, text);
        writeResult("dpsolve: switch probe: body " + std::to_string(body) + "'s presses move " + std::to_string(n) + " object(s)");
        if (n > bestN) { bestN = n; best = text; bestBody = body; }
    }
    if (bestN == 0) return;
    const std::string path = std::string(DATA_DIR) + "/dp_switch.txt";
    std::ofstream f(path, std::ios::trunc);
    f << best;
    f.close();
    g_switchTablePath = path;
    g_switchTableBody = bestBody;
    writeResult("dpsolve: switch table written: body " + std::to_string(bestBody) + ", " + std::to_string(bestN) + " object(s) (" + path + ")");
}

inline void finishSwitchProbe(const char* why) {
    const int body = g_probeBody;
    g_probeBody = 0;
    const grouptrace::Roll r = grouptrace::g_lastRoll;
    char b[200];
    const bool ok = r.rows >= 100 && copyRecording(std::string(DATA_DIR) + "/grouptrace_last.txt", probeGroupsPath(body));
    snprintf(b, sizeof b, "dpsolve:   switch probe body %d (%s): %lld samples to t=%lld - %s", body, why, r.rows, r.depth, ok ? "kept" : "discarded");
    writeResult(b);
    if (body == 1 && startSwitchProbe(2)) return;
    buildSwitchTable();
    beginFirstAttempt();
}

inline void finishDeepRecord(const char* why) {
    if (!g_deepActive) return;
    const int kind = g_recordKind;
    g_deepActive = false;
    g_recordKind = RecNone;
    g_cfg.noDeath = false;
    if (kind == RecProbe) {
        finishSwitchProbe(why);
        return;
    }
    if (kind == RecBootstrap && g_bootKillerQuiet > 0) {
        writeResult("dpsolve:   bootstrap record: " + std::to_string(g_bootKillerQuiet) + " swallowed killer line(s) not written");
        g_bootKillerQuiet = 0;
    }
    if (kind == RecBootstrap && g_bootSpawnOnly) {
        g_bootSpawnOnly = false;
        writeResult(std::string("dpsolve:   spawn row of a two-player level (") + why + ")");
        beginFirstAttempt();
        return;
    }

    if (kind == RecBootstrap && g_bootClose && std::strcmp(why, "reached the end") != 0) {
        grouptrace::g_deathRowsT = -1;
        grouptrace::g_deathRows.clear();
        const grouptrace::Roll rc = grouptrace::roll(g_tick);
        writeResult("gt_last: attempt=" + std::to_string(g_attempt) + " rows=" + std::to_string(rc.rows) + " depth=" + std::to_string(rc.depth) + " end=" + std::to_string((long long)g_tick) + " (closed by the pass's end, cfg bootclose: " + why + ")");
    }
    const grouptrace::Roll r = grouptrace::g_lastRoll;
    const std::string dst = (kind == RecBootstrap) ? g_groupsBootPath : g_groupsDeepPath;
    const char* what = (kind == RecBootstrap) ? "bootstrap record" : "deep record";
    char b[240];

    if (r.rows >= 100) {
        const bool copied = copyRecording(std::string(DATA_DIR) + "/grouptrace_last.txt", dst);
        snprintf(b, sizeof(b), "dpsolve:   %s (%s): %lld samples to t=%lld - %s",
                 what, why, r.rows, r.depth, copied ? "adopted" : "COPY FAILED");

        if (copied && g_cfg.groupsRetime) {
            std::vector<float>& x = (kind == RecBootstrap) ? g_groupsBootX : g_groupsDeepX;
            x.assign(anchors::g_live.size(), std::numeric_limits<float>::quiet_NaN());
            for (size_t t = 0; t < anchors::g_live.size(); ++t)
                if (anchors::g_live[t].valid) x[t] = anchors::g_live[t].x;
        }
    } else {
        snprintf(b, sizeof(b), "dpsolve:   %s (%s): only %lld samples - discarded",
                 what, why, r.rows);
        if (kind == RecBootstrap) g_bootDiscarded.insert(bootstrapKey());
    }
    writeResult(b);
    if (kind == RecBootstrap && g_cfg.dpPin) {

        g_bootPinRows = pinRowsText(anchors::g_live);
        writeResult("dpsolve:   pinned ticks of the bootstrap pass: "
                    + std::to_string((long long)std::count(g_bootPinRows.begin(), g_bootPinRows.end(), '\n')));
    }
    if (kind == RecBootstrap && g_cfg.dpSwitch && solver::g_levelTwoPlayer && r.rows >= 100) {

        g_probeDepth = r.depth;
        if (startSwitchProbe(1)) return;
    }
    if (kind == RecBootstrap) {

        beginFirstAttempt();
        return;
    }

    g_plan = g_best;
    anchors::ladderOn(true);
    g_curBackoff = kBackOff;
    spawn(JobLadder, g_bestDeath, "re-solving against the recorded geometry");
}

inline bool sameLadderAgain() {
    std::string now;
    now.swap(g_ladderAnswers);
    if (now.empty()) return false;
    const bool same = now == g_exhaustedAnswers;
    g_exhaustedAnswers = now;
    if (!same || g_capEnvNow || g_cfg.dpCapEnvRepeat <= 0) return false;
    g_capEnvNow = true;
    const size_t asks = (size_t)std::count(now.begin(), now.end(), ';');
    writeResult("dpsolve:   [capenv] the ladder found no anchor and its " + std::to_string(asks) + " searches answered what the ladder before "
                "it answered (" + now.substr(0, now.find(';')) + ") - the step in between changed nothing, so the searches keep each "
                "class's extremes first from here (--capenvelope), until the run is deeper");
    g_curBackoff = kBackOff;
    spawn(JobLadder, g_bestDeath >= 0 ? g_bestDeath : g_lastDeath, "re-solving with each class's extremes kept first");
    return true;
}

inline bool escalate() {

    if (glitchSoftenable()) {
        const char* what;
        g_waveRelaxed = true;
        what = "the wave behaviour (button floor) is dropped for this stretch";
        notify::show("gdsolver: no route kept the wave's behaviour - continuing with Avoid glitches only",
                     NotificationIcon::Warning, 6.f);
        g_waveRelaxedX = g_hudVerifiedX;
        writeResult(std::string("dpsolve:   no anchor - ") + what);
        g_curBackoff = kBackOff;
        if (g_iter == 0) spawn(JobFirstSolve, 0, "solving the start again with less of Avoid glitches");
        else spawn(JobLadder, g_bestDeath >= 0 ? g_bestDeath : g_lastDeath,
                   "re-solving with less of Avoid glitches");
        return true;
    }
    ++g_escalations;
    if (g_escalations > 12) return false;

    bool routeMoved = false;
    if (g_cfg.routePrereq && route::g_built)
        for (size_t i = 0; i < solver::g_coins.size() && i < 8 && !routeMoved; ++i) {
            if (!(g_postCoins & (1 << i)) || routeEngaged(i)) continue;
            if (i < solver::g_coinGdTick.size() && solver::g_coinGdTick[i] >= 0) continue;
            routeMoved = routeEngage(i, "the ladder found no anchor");
        }
    if (routeMoved) {

    } else if (wideFirstSolve("the ladder found no anchor")) {
        return true;
    } else if (g_cfg.dpSecFirst && autoFire("the ladder found no anchor")) {

        --g_escalations;
        return true;
    } else if (!g_needUnseen) {
        g_needUnseen = true;
        writeResult("dpsolve:   no anchor - trying again with the doors the search has not "
                    "entered");
    } else if (g_cfg.dpStepHorizon <= 0 && g_horizonNow == g_horizonFull) {
        g_horizonNow = kHorizonShort;
        char b[192];
        snprintf(b, sizeof(b), "dpsolve:   no anchor - trying again in %d-tick steps, so the "
                 "game checks each one", kHorizonShort);
        writeResult(b);
    } else if (g_cfg.dpStepHorizon > 0 && g_horizonNow != g_horizonFull && !g_triedWholeLevel) {

        g_triedWholeLevel = true;
        g_horizonNow = g_horizonFull;
        g_horizonFullAsked = true;
        char b[192];
        snprintf(b, sizeof(b), "dpsolve:   no anchor - trying again planning the whole level "
                 "(%d ticks)", g_horizonFull);
        writeResult(b);
    } else if (g_needTrigSuspect & ~g_needTrigDropped) {

        const unsigned long long rel = g_needTrigSuspect & ~g_needTrigDropped;
        g_needTrigDropped |= rel;
        char b[192];
        snprintf(b, sizeof(b), "dpsolve:   no anchor - releasing the doors it cannot reach "
                 "from here (mask 0x%llx)", rel);
        writeResult(b);
    } else if (startDeepRecord()) {
        return true;
    } else if (!g_triedMissedPortal) {

        g_triedMissedPortal = true;
        const long long mt = missedPortalTick();
        if (mt <= 0) {
            writeResult("dpsolve:   no anchor - the run took every mode portal it crossed, so "
                        "the route is not the thing that is wrong");
        } else {
            g_forceAnchorT = mt - kPortalSettle;

            char fb[96];
            snprintf(fb, sizeof(fb), "%.1f,%.1f,%d,-1e18,1e18",
                     g_missedPortalX + 45.0, g_missedPortalX + 75.0, g_missedPortalMode);
            g_forcePortalBand = fb;
            char b[256];
            snprintf(b, sizeof(b), "dpsolve:   no anchor - it crossed a mode portal at t=%lld "
                     "and came out in the wrong mode; going back there and forcing the "
                     "crossing (--deadband %s)", mt, fb);
            writeResult(b);
        }
    } else if (g_cfg.dpSecTierFirst > 0 && g_capTier < (int)(sizeof(kCapTiers) / sizeof(kCapTiers[0]))
               && autoFire("the ladder found no anchor")) {

        --g_escalations;
        return true;
    } else if (g_cfg.dpCapTiers > 0
               && g_capTier < (int)(sizeof(kCapTiers) / sizeof(kCapTiers[0]))) {

        ++g_capTier;
        char b[192];
        snprintf(b, sizeof(b), "dpsolve:   no anchor - trying again with room for %lld states "
                 "on a coarser grid", kCapTiers[g_capTier - 1]);
        writeResult(b);
    } else if (!g_coldRestarted) {

        g_coldRestarted = true;
        if (g_cfg.dpCapTiers <= 0)
            writeResult("dpsolve:   (the capacity tiers were skipped - cfg dpcaptiers=0)");
        writeResult("dpsolve:   no anchor - solving the level again from the start, with what "
                    "this run has learnt");
        g_horizonNow = g_horizonFull;
        g_horizonFullAsked = true;
        g_curBackoff = kBackOff;
        g_stallRuns = 0;
        anchors::ladderOn(false);

        spawn(JobFirstSolve, 0, "solving again from the start");
        return true;
    } else if (liftPhantomVetoes("no solvable anchor")) {

    } else {
        return false;
    }

    g_curBackoff = kBackOff;
    spawn(JobLadder, g_bestDeath >= 0 ? g_bestDeath : g_lastDeath,
          "re-solving with more of the search turned on");
    return true;
}

inline bool wantsShow() {
    if (!g_cfg.dpSolve || g_dpShowSolution) return false;
    return (g_cfg.dpShow >= 0) ? (g_cfg.dpShow == 1) : g_uiSession;
}

inline bool takesOverClear() {

    if (g_cfg.dpSolve && !g_dpShowSolution
        && (cpflight::g_from >= 0 || cpflight::g_probeFlying || cpflight::g_controlFlying))
        return true;
    return g_recordAttempt || g_deepActive || wantsShow()
           || (g_cfg.dpSolve && !g_dpShowSolution
               && (levelslice::g_phase == levelslice::Sliced
                   || levelslice::g_phase == levelslice::RefFlight));
}

inline void tidyPlayerModes() {
    if (!g_psnapPlayerWritten) return;
    auto* pl = PlayLayer::get();
    if (!pl) return;
    for (PlayerObject* p : {pl->m_player1, pl->m_player2}) {
        if (!p) continue;
        p->m_isShip = true;   p->toggleFlyMode(false, true);
        p->m_isBird = true;   p->toggleBirdMode(false, true);
        p->m_isBall = true;   p->toggleRollMode(false, true);
        p->m_isDart = true;   p->toggleDartMode(false, true);
        p->m_isRobot = true;  p->toggleRobotMode(false, true);
        p->m_isSpider = true; p->toggleSpiderMode(false, true);
        p->m_isSwing = true;  p->toggleSwingMode(false, true);
    }
    writeResult("dpsolve: the players' modes tidied before the showing (a snapshot had written "
                "their flags)");
}

inline bool onCleared() {

    {
        std::vector<std::pair<long long, int>> fe;
        for (const InputCmd& c : g_plan) fe.emplace_back((long long)c.step, c.down ? 1 : 0);
        writeResult(dpbridge::runVerified(fe, -1, (double)g_hudVerifiedX, true, -1));
    }
    if (!wantsShow()) return false;
    g_dpShowSolution = true;
    g_showRequest = true;
    writeResult("dpsolve: cleared after " + std::to_string(g_iter)
                + " repair rounds - replaying the solution at "
                + std::to_string((int)WATCH_SPEEDS[WATCH_SPEED_8X]) + "x");
    return true;
}

inline bool g_secRefused2PSaid = false;
inline void refuseSecsolveOnTwoPlayer() {
    if (!solver::g_levelTwoPlayer) return;
    if (!secsolve::g_on && !g_secReqPending) return;
    secsolve::g_on = false;
    g_secReqPending = false;
    if (!g_secRefused2PSaid) {
        g_secRefused2PSaid = true;
        writeResult("dpsolve:   [secsolve] refused: a two-player level is solved by the loop's two-body search, not by the section solver");
    }
}

inline void poll() {
    refuseSecsolveOnTwoPlayer();

    if (!g_running.load() && g_pendingLayer) {
        GJBaseGameLayer* l = g_pendingLayer;
        g_pendingLayer = nullptr;
        if (g_started && !g_sessionOver && g_cfg.dpSolve && PlayLayer::get() == l) start(l);
        else
            writeResult(std::string("dpsolve: a queued start was dropped (started=")
                        + (g_started ? "1" : "0") + " over=" + (g_sessionOver ? "1" : "0")
                        + " solve=" + (g_cfg.dpSolve ? "1" : "0") + " sameLayer="
                        + (PlayLayer::get() == l ? "1" : "0") + ")");
    }

    if (g_recordRequest) {
        g_recordRequest = false;
        g_paused = false;
        if (auto* pl = PlayLayer::get()) pl->resetLevel();
        return;
    }
    if (g_deepActive && g_bootSpawnOnly && g_tick >= 3) {
        finishDeepRecord("the spawn row is taken");
        return;
    }
    if (g_deepActive && g_horizon > 0 && g_tick > (long long)g_horizon * 2) {
        finishDeepRecord("did not reach the end");
        return;
    }

    if (g_deepActive) {
        static long long lastMoveTick = 0;
        static double lastMoveX = -1e18;
        double px = 0.0;
        if (auto* pl = PlayLayer::get())
            if (pl->m_player1) px = pl->m_player1->getPositionX();
        if (std::fabs(px - lastMoveX) > 1.0) { lastMoveX = px; lastMoveTick = g_tick; }
        if (px < -50.0) {
            finishDeepRecord("fell off the board");
            return;
        }
        if (g_tick - lastMoveTick > 3600) {
            finishDeepRecord("stopped getting anywhere");
            return;
        }
    }

    if (g_showRequest) {
        g_showRequest = false;
        g_paused = false;
        clearManualPause();
        watchSpeedSet(WATCH_SPEED_8X);
        g_hudPhase = "replaying the solution";
        g_cfg.maxAttempts = g_finishedAttempts + 1;
        tidyPlayerModes();

        if (!renderingOn()) {
            renderTogglePress();
        } else {
            g_realtimeOverride = true;
            if (auto* pl = PlayLayer::get()) pl->resetLevel();
        }
        notify::show("gdsolver: solved - replaying the solution",
                     NotificationIcon::Success, 4.f);
        return;
    }

    if (g_secReqPending && (!g_started || g_sessionOver)) g_secReqPending = false;

    if (g_secReqPending && g_cfg.dpSolve && !g_dpShowSolution && !g_stop) {
        g_stop = true;
        writeResult("secsolve handoff: the repair loop stops after the solve in flight");
    }
    if (g_secReqPending && g_cfg.dpSolve && !g_dpShowSolution
        && !g_running.load() && !g_deepActive) {
        g_secReqPending = false;
        if (g_bestDeath >= 0 && g_secReqStart >= g_bestDeath) {
            writeResult("secsolve handoff: refused - start t=" + std::to_string(g_secReqStart)
                        + " is past the verified depth t=" + std::to_string(g_bestDeath));
            return;
        }
        g_stop = true;
        if (g_bestDeath < 0)
            writeResult("secsolve handoff: no verified plan yet - the prefix run is inputless");

        const bool coinRung = g_secReqRung && g_secReqCoin >= 0 && !g_coinWallPlan.empty();
        std::vector<InputCmd>& rungSrc = coinRung ? g_coinWallPlan : g_best;
        std::sort(rungSrc.begin(), rungSrc.end(),
                  [](const InputCmd& a, const InputCmd& c) { return a.step < c.step; });
        g_cfg.inputs = rungSrc;

        {
            const std::string pp = std::string(DATA_DIR) + "/secsolve_prefix.txt";
            if (writeInputsFile(pp, rungSrc))
                writeResult("secsolve handoff: prefix written to " + pp);
        }

        g_secRung = g_secReqRung;
        g_secReqRung = false;

        g_secPinWall = coinRung ? g_coinWall : g_bestDeath;

        secsolve::g_rungCoin = coinRung ? g_secReqCoin : -1;
        g_secReqCoin = -1;

        g_secState = g_secRung ? g_secReqState : 0;
        if (g_secState == 1) secsolve::g_forceP1Size = g_secReqSize;
        if (g_secState == 2 || g_secState == 3) secsolve::g_keepP1Size = g_secReqSize;

        if (g_secState == 2) g_secPinWall = -1;
        g_secReqState = 0;
        g_secReqSize = -1;
        g_secSavePractice = g_cfg.practiceAt;
        g_secSaveCkpt = g_cfg.checkpointAt;
        g_secSaveFastloops = g_cfg.fastloops;
        g_secSaveMaxAttempts = g_cfg.maxAttempts;
        g_cfg.practiceAt = (int)std::max(1LL, g_secReqStart - 100);
        g_cfg.checkpointAt = (int)g_secReqStart;

        g_cfg.fastloops = 1;

        if (!g_secRung) g_cfg.maxAttempts = g_finishedAttempts + 5;

        g_secRungPrefixFails = 0;
        g_secRungFailAttempt = -1;
        secsolve::g_on = true;
        secsolve::g_done = false;
        secsolve::g_startTick = g_secReqStart;
        secsolve::g_targetX = g_secReqTarget;

        g_secSaveTargetDepth = secsolve::g_targetDepth;
        if (g_secReqDepth > 0) secsolve::g_targetDepth = (int)g_secReqDepth;
        if (g_secReqHorizon > 0) secsolve::g_horizon = (int)g_secReqHorizon;
        if (g_secReqCap > 0) secsolve::g_cap = (size_t)g_secReqCap;

        g_secLastReq = {g_secReqStart, g_secReqDepth, g_secReqHorizon, g_secReqCap, g_secReqTarget,
                        secsolve::g_rungCoin};
        secsolve::g_spineUntil = g_secRung ? g_secReqSpineUntil : -1;
        g_secReqSpineUntil = -1;
        g_secCpRedo = g_secRung && g_secReqForceCp;
        secsolve::g_wsnapForce = g_secRung && g_secReqForceWsnap;
        if (g_secReqForceWsnap) {
            g_secReqForceWsnap = false;
            writeResult("secrung: this window again with its wsnap set - the plain snapshot search "
                        "found nothing (cfg secwsnapgate)");
        }
        if (g_secReqForceCp) {
            g_secReqForceCp = false;
            secsolve::g_snapMode = 0;
            secsolve::g_verifyEvery = 0;
            writeResult("secrung: this window again on checkpoints - the player snapshot parted "
                        "from the game in it");
        }
        secsolve::g_log = true;

        char hb[256];
        snprintf(hb, sizeof(hb),
                 "%s handoff: loop %s after iter %d - replaying %zu inputs to "
                 "t=%lld, then solving to x=%.1f depth=%d (horizon=%d cap=%zu)",
                 g_secRung ? "secrung" : "secsolve",
                 g_secRung ? "suspended" : "stopped",
                 g_iter, g_cfg.inputs.size(), (long long)g_secReqStart,
                 secsolve::g_targetX, secsolve::g_targetDepth, secsolve::g_horizon,
                 secsolve::g_cap);
        writeResult(hb);
        g_hudPhase = "secsolve: replaying to the section head";
        g_paused = false;
        secRenderHold();
        if (auto* pl = PlayLayer::get()) pl->resetLevel();
        return;
    }

    ckConsider();

    if (cpflight::g_probeQueued.rec) {
        if (g_running.load() && !g_finished.load() && !g_cfg.dpCheck && !g_stop && !g_sessionOver
            && g_started && !g_deepActive && !g_dpShowSolution && !cpflight::g_probeFlying) {
            cpflight::g_pending = std::move(cpflight::g_probeQueued);
            g_paused = false;
        }
        cpflight::g_probeQueued = cpflight::Choice{};
    }
    if (!g_running.load() || !g_finished.load()) return;

    if (cpflight::g_probeFlying || cpflight::g_pending.probe || cpflight::g_controlPending
        || cpflight::g_controlFlying)
        return;
    g_running = false;
    g_finished = false;

    const bool hadFlight = g_ckInstalled;
    g_ckFlying = false;
    g_ckInstalled = false;
    if (g_cfg.dpCheck) {
        char cb[160];
        snprintf(cb, sizeof(cb), "dpsolve:   [check] this job: %zu flight(s), %zu passed, "
                 "%zu refuted", g_ckFlights, g_ckPassed, g_ckDeaths);
        writeResult(cb);

        if (g_cfg.dpCheckFirst) {
            g_cfg.dpCheck = false;
            dpbridge::checkSubscribe(false);
            writeResult("dpsolve:   [checkfirst] the first solve is over - no more checkpoint "
                        "flights this run");
        }
    }

    if (g_ckAbandonJob) {
        g_ckAbandonJob = false;
        writeResult("dpsolve:   [check] the job was abandoned for a checkpoint clear - its result "
                    "is discarded");
        return;
    }
    if (g_resultGeneration != g_generation.load()
        || !g_started || g_sessionOver || !g_cfg.dpSolve) {

        writeResult("dpsolve: discarded a stale result from a session that already ended (gen "
                    + std::to_string(g_resultGeneration) + " != "
                    + std::to_string(g_generation.load()) + ")");
        return;
    }
    const double sec = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - g_t0).count();
    char b[256];

    char rcs[24] = "";
    if (g_iter == 0) snprintf(rcs, sizeof(rcs), " rc=%d", g_rc);
    snprintf(b, sizeof(b), "dpsolve: done in %.1fs, %zu inputs%s%s",
             sec, g_plan.size(), rcs,
             !g_haveNewPlan ? " (NO PLAN)"
                            : g_plan.empty() ? " (a plan that never presses - flying it)" : "");
    writeResult(b);
    g_dpSolving = false;

    if (!g_haveNewPlan) {
        if (hadFlight) g_cfg.inputs = g_plan;
        g_paused = false;

        if (g_autoPinOut) {
            g_autoPinOut = false;

            if (g_cfg.dpNeedSpeed && !g_secReqPending && speedArm("every rung past the pin is spent")) {
                g_curBackoff = kBackOff;
                spawn(JobLadder, g_bestDeath >= 0 ? g_bestDeath : g_lastDeath,
                      "asking whether the speed stops the wall");
                return;
            }
            if (autoFire("every rung past the pin is spent")) return;
            writeResult("dpsolve:   no section solve for this wall - dropping the pin at t="
                        + std::to_string(g_secPin));
            g_secPin = g_humanPin;
        }

        if (g_autoRecordThenRung) {
            g_autoRecordThenRung = false;
            const std::string why = g_autoRecordWhy.empty() ? std::string("a plan that reached the end died")
                                                            : g_autoRecordWhy;
            g_autoRecordWhy.clear();
            if (autoFire(why.c_str())) return;
            if (g_secReqPending) return;
        }

        if (g_iter > 0 && sameLadderAgain()) return;

        if ((g_iter > 0 || glitchSoftenable()) && escalate())
            return;

        if (g_iter > 0 && g_cfg.dpSecAuto && autoFire("no anchor on this prefix can be solved"))
            return;
        g_stop = true;
        const char* why = g_iter == 0 ? "the model cannot leave the start of this level"
                                      : "no anchor on this prefix can be solved";
        g_hudPhase = why;
        if (g_humanPin > 0 && g_uiSession && !g_cfg.takeoverKey) {

            g_paused = true;
            g_hudPhase = "STUCK - the solver finds nothing past your stretch. F8: take over again, F9: leave";
            writeResult(std::string("dpsolve: stuck past the person's stretch (pinned at t=") + std::to_string((long long)g_humanPin) + "): " + why + " - the takeover key is offered");
            notify::show("gdsolver: stuck past your part - F8 takes over again, F9 leaves", NotificationIcon::Warning, 8.f);
            return;
        }
        giveUp(why, "dpsolve_stuck");
        return;
    }
    std::sort(g_plan.begin(), g_plan.end(),
              [](const InputCmd& a, const InputCmd& c) { return a.step < c.step; });
    g_cfg.inputs = g_plan;
    if (g_cfg.dpCheck && g_cfg.dpCheckObs) ckObsCompare(sec);
    g_paused = false;

    g_hudPhase = g_iter == 0 ? "verifying the first plan in the game"
                             : "verifying the repaired plan in the game";
    g_hudAnchorT = g_anchorT;
    g_hudAnchorX = g_anchorX;

    if (auto* pl = PlayLayer::get())
        if (!cpflight::requestStart(g_cfg.inputs)) pl->resetLevel();
    if (g_iter == 0) {

        char note[192];
        snprintf(note, sizeof(note), "gdsolver: first plan in %.0fs (%zu inputs) - now testing "
                 "it in the game", sec, g_plan.size());
        notify::show(note, NotificationIcon::Info, 4.f);
    }
}

}

}
