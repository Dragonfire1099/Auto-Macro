#pragma once
#include "dp/level_loader.hpp"
#include "dp/shadow_lite.hpp"
#include "dp/trigevent_world.hpp"

namespace dp {

struct XSlice {
    const std::vector<Obj>& v;
    size_t lo = 0;
    double maxHw = 0.0;

    std::vector<size_t> wide;
    double wideMaxHw = 0.0;
    explicit XSlice(const std::vector<Obj>& objs) : v(objs) {
        for (const Obj& o : objs) maxHw = std::max(maxHw, o.hw);
        for (size_t i = 0; i < objs.size(); ++i)
            if (objs[i].hw >= kWideScanHw) {
                wide.push_back(i);
                wideMaxHw = std::max(wideMaxHw, objs[i].hw);
            }
    }

    void seekTo(double x0) {
        const double lim = x0 - maxHw - 40.0;
        size_t a = 0, b = v.size();
        while (a < b) {
            const size_t m = (a + b) / 2;
            if (v[m].cx < lim) a = m + 1; else b = m;
        }
        lo = a;
    }

    template <class F>
    void forRange(double x0, double x1, F&& f) {
        const bool ws = g_wideScan;
        if (lo > 0 && v[lo - 1].cx + (ws ? kWideScanHw : v[lo - 1].hw) + 40 >= x0) {
            if (ws) {
                const double lim = x0 - kWideScanHw - 40.0;
                size_t a = 0, b = v.size();
                while (a < b) {
                    const size_t m = (a + b) / 2;
                    if (v[m].cx < lim) a = m + 1; else b = m;
                }
                lo = a;
            } else {
                seekTo(x0);
            }
        }
        while (lo < v.size() && v[lo].cx + v[lo].hw + 40 < x0) ++lo;
        size_t i = lo;
        for (; i < v.size(); ++i) {
            if (v[i].cx - v[i].hw > x1 + 40) break;
            f(v[i]);
        }
        if (!ws) return;

        for (size_t j = i + 1; j < v.size() && v[j].cx - kWideScanHw <= x1 + 40; ++j)
            if (v[j].hw < kWideScanHw && v[j].cx - v[j].hw <= x1 + 40) f(v[j]);
        if (wide.empty()) return;

        const auto mid = std::lower_bound(wide.begin(), wide.end(), lo);
        for (auto it = mid; it != wide.begin();) {
            --it;
            const Obj& o = v[*it];
            if (o.cx + wideMaxHw + 40 < x0) break;
            if (o.cx + o.hw + 40 >= x0 && o.cx - o.hw <= x1 + 40) f(o);
        }

        for (auto it = std::upper_bound(wide.begin(), wide.end(), i); it != wide.end(); ++it) {
            const Obj& o = v[*it];
            if (o.cx - wideMaxHw > x1 + 40) break;
            if (o.cx - o.hw <= x1 + 40 && o.cx + o.hw + 40 >= x0) f(o);
        }
    }
};

constexpr int kCrossSlots = 16;
struct State {
    float y, vy;
    uint8_t mode;
    uint8_t held;
    uint8_t grounded;
    uint8_t flip;
    float xAbs;
    const Obj* snapObj;
    float snapDist;

    float dx2 = 0.f;
    const Obj* usedOrb;

    uint8_t ringHold;

    uint8_t pressSpent;

    uint8_t onSlope;

    uint8_t slopeT = 0;

    uint8_t rideLanded = 0;

    uint8_t seatT = 0;

    int16_t prevC6q = 0;
    float slopeM;

    float lawSv = 0.f;

    float followF[kFollowYSlots] = {0.f, 0.f};
    uint8_t followOk = 0;

    float halfPrev = 0.f, halfPrev2 = 0.f;

    uint8_t followOwn[kFollowYSlots] = {0, 0};
    uint16_t followN[kFollowYSlots] = {0, 0};

    uint8_t tpArrive = 0;

    uint8_t ctrlT = 0;

    uint8_t ctrlT2 = 0;

    uint8_t rev2 = 0;

    uint8_t seatSpd = 0;

    uint8_t gravTouch = 0;

    uint8_t gravTouch2 = 0;

    uint8_t tpTouch = 0;

    uint8_t pcRel = 0;
    uint8_t pcTouch = 0;

    uint16_t revFired = 0;

    uint8_t flipT = 255;

    uint8_t armT = 255;

    uint8_t modeT = 255;

    uint8_t slideT = 255;

    uint8_t slideT2 = 255;

    uint8_t spiderJumpT = 255;

    float bandFloor = 0.f;
    float bandCeil = 1e9f;

    uint8_t bandAnim = 0;

    uint8_t bandBranch = 0;

    float bandRefY = 0.f;

    float dx;

    TouchMask trig{};
    int32_t trigT = -1;

    int32_t tpMarkA = -1;

    GravLatch portalLatch{};
    GravLatch portalLatch2{};

    uint16_t fireB[kTouchBits] = {};

    float lockOff = 0.f;

    float camTwStart = 0.f;

    uint64_t rotSpent = 0;

    uint8_t rotChan = 0;

    uint8_t tpSkip = 0;

    uint8_t ceilLatch = 0;

    uint8_t camPortal = 0;

    uint16_t rotRev = 0;

    uint8_t pFlap = 0;

    uint8_t pSpiderTap = 0;

    uint8_t pNoTerm = 0;

    uint8_t boost = 0;

    uint8_t ceilMode = 0;

    uint8_t tpBack = 0;

    float pExitVy = 0.f;

    float tpFromX = 0.f;

    int32_t slopeUid0 = -1;

    int32_t slopeUidNow = -1;

    uint8_t dual;

    uint8_t freeHalf = 0;

    uint8_t seatT2 = 0;

    uint8_t stickFb = 0;
    float y2, vy2, slopeM2, snapDist2;
    uint8_t grounded2, flip2, ringHold2, onSlope2;
    uint8_t pressSpent2 = 0;
    uint8_t slopeT2 = 0;
    uint8_t rideLanded2 = 0;

    uint8_t boost2 = 0;

    uint8_t mode2 = 0, ceilT2 = 0, ceilM42 = 0;

    uint8_t mini2 = 0;

    int32_t slopeUid02 = -1, slopeUidNow2 = -1;
    int32_t tpMarkB = -1;
    const Obj* snapObj2;
    const Obj* usedOrb2;
    const Obj* usedPad2[4];

    const Obj* usedPad[4];
    uint8_t mini;

    uint8_t rHover = 0;

    uint8_t dashing = 0;

    uint8_t action2 = 2;
    float dashSlope = 0.f;

    uint8_t frame = 0;

    uint8_t frameChg = 0;

    uint8_t ceilT = 0;
    uint8_t ceilM4 = 0;

    float rot = 0.f;

    float rotPrev = 1e9f;

    uint8_t rotNeg = 0;

    uint8_t ceilPin = 0;

    uint8_t fgArm = 0;

    uint8_t coins = 0;

    uint8_t taps = 0;

    uint16_t items = 0;

    uint32_t parent;
    uint8_t action;

    uint8_t latLock = 0;

    uint8_t rev = 0;

    uint16_t tight = 0;

    uint8_t jumpBuf = 0;

    float rotStep = 0.f;

    int32_t groundUid = -1;

    float rotGm = 1.f;

    int32_t usedOrbOld = -1, usedOrbOld2 = -1;

    uint8_t ogLinger = 0;

    uint8_t holdDead = 0, holdDead2 = 0;

    uint8_t jumpBuf2 = 0;

    int32_t usedOrbHist[3] = {-1, -1, -1}, usedOrbHist2[3] = {-1, -1, -1};

    int32_t portSeen[3] = {-1, -1, -1}, portSeen2[3] = {-1, -1, -1};

    int32_t touchRing[4] = {-1, -1, -1, -1}, touchRing2[4] = {-1, -1, -1, -1};
    uint8_t touchRingT = 0, touchRingT2 = 0;

    uint8_t edgeAge = 255;

    uint8_t rotBoost = 0;

    int32_t spdFired[2] = {-1, -1}, spdFired2[2] = {-1, -1};

    uint8_t hitG = 0, hitG2 = 0;

    uint8_t rotNeg2 = 0;

    uint8_t a1cLatch = 0;

    uint8_t dashing2 = 0;

    uint8_t flipT2 = 255, modeT2 = 255;

    uint8_t rHover2 = 0;

    uint8_t ball728 = 0;

    uint8_t dashNeg = 0;

    uint16_t dashF = 0;

    uint16_t dashAng = 0;
    float rot2 = 0.f, rotStep2 = 0.f;
    float dashSlope2 = 0.f;

    int32_t stickSlope = -1;

    int32_t spdMore[2] = {-1, -1}, spdMore2[2] = {-1, -1};

    float revOff = 0.f, revCarry = 0.f;

    float camY = -1.f;

    const struct SpdSpillNode* spdSpill = nullptr;

    uint16_t xcId[kCrossSlots] = {};
    uint8_t xcLag[kCrossSlots] = {};
    uint8_t xcOver = 0;

    uint8_t tapsX[3] = {0, 0, 0};

    uint8_t gdHS = 0, gdHSb = 0;

    uint8_t gdAux = 0;

    uint8_t gdHS2 = 0;

    uint32_t slRef = 0;

    uint32_t slRef2 = 0;

    uint64_t dxHist = 0;

    dp::gdtrig::TogBits tog;
    uint64_t xgate = 0;

    float camDy = -1e30f, camTan = -1e30f;

    float bandOffY = 0.f;

    uint64_t evgate = 0;

    uint64_t evKey = 0;
    uint8_t tapN[8] = {};
    uint8_t tapAge[8] = {};
    uint32_t tapWin = 0;

    float prevWX = -1e30f, prevWY = -1e30f;

    uint32_t trigBtn = 0;

    uint8_t collOn = 0;

    uint8_t tapDown = 0;
};

constexpr size_t kStateBytes =
    (680u +(size_t)(kTouchBits - 32) * sizeof(uint16_t)
          + (sizeof(TouchMask) - sizeof(uint32_t))
          + 2u * (sizeof(GravLatch) - sizeof(Bits<128>)) + 7u) / 8u * 8u + 8u + 8u + 16u + 8u + 8u + 8u + 8u + 8u + 8u + 8u + 8u + 8u + 8u;
static_assert(sizeof(State) == kStateBytes,
              "State changed size. If the new field ACCUMULATES over ticks, "
              "seed it in the --start anchor scan, print it in --seeddump, and "
              "run oneoff/py/seedcheck.py to zero before updating this. (This "
              "says nothing about globals -- those belong in reset.hpp.)");

struct Node {
    uint32_t packed;
    uint32_t parent() const { return packed & 0x7fffffffu; }
    uint8_t action() const { return (uint8_t)(packed >> 31); }
};

enum : uint32_t { kNone = 0xffffffffu };

inline int g_threads = 4;

}
