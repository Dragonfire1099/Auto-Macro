#pragma once

#include "dp/slopes.hpp"
#include "dp/guard_hit.hpp"
#include "dp/bornseat.hpp"
#include "dp/cam_y_obs.hpp"

namespace dp {

inline float dashSlopeOf(const Obj* ob, int frame);
inline bool touchOwnOn(const TouchTrig& T, long long t, const State* st = nullptr);

inline thread_local int g_vyWriter = 0;

inline thread_local int g_vyWrites = 0;

inline long long g_vyWatchT = -1;

#define VYSET(x) (::dp::g_vyWriter = __LINE__, ++::dp::g_vyWrites, (x))

inline thread_local int g_yWriter = 0;

inline thread_local int g_yWrites = 0;

inline thread_local int g_impulseSite = 0;

inline thread_local int g_impTrail[8] = {};

inline thread_local int g_impCount = 0;

#define IMPULSE() (::dp::g_impTrail[::dp::g_impCount & 7] = __LINE__, ++::dp::g_impCount, ::dp::g_impulseSite = __LINE__, true)

#define YSET(x) (::dp::g_yWriter = __LINE__, ++::dp::g_yWrites, (x))

inline long long g_vyWatchT2 = -1;

struct CoinLive {
    double cx, cy, hw, hh;
    int bit;
};

struct StepCtx {
    double x, xPrev;
    float dxF;
    long long t;

    const std::vector<const Obj*>* near;
    const std::vector<const Obj*>* ports;
    const std::vector<const Obj*>* pads;
    const std::vector<const Obj*>* orbs;
    const std::vector<const Obj*>* slopes;
    const std::vector<const Obj*>* speeds;

    const gdapprox::ShipParams* SP;
    const gdapprox::ShipParams* SPmini;
    const gdapprox::UfoParams* UP;
    const gdapprox::UfoParams* UPmini;

    const std::vector<std::pair<const TouchTrig*, TouchMask>>* trigs = nullptr;

    const std::vector<CoinLive>* coins = nullptr;

    const SlopeVetoIndex* veto = nullptr;

    const std::vector<const Obj*>* nearSolid = nullptr;

    const std::vector<FollowRef>* fol = nullptr;

    const std::vector<const Obj*>* nearRect = nullptr;
    const std::vector<const Obj*>* slopesRect = nullptr;

    uint64_t sgen = 0;
};

inline thread_local const char* g_deadWhy = "";

inline thread_local const Obj* g_deadObj = nullptr;

inline std::atomic<long long> g_envKills{0};

inline thread_local uint8_t g_nearOrb = 0;

inline thread_local const char* g_clampWhy = "";

inline thread_local int g_clampUid = -1;

inline thread_local float g_clampCx = 0.f, g_clampCy = 0.f;

inline thread_local float g_deadCx = 0.f, g_deadCy = 0.f;

enum : uint8_t { kDeathPhysics = 0, kDeathRule = 1, kDeathPrune = 2 };

inline thread_local uint8_t g_deadKind = kDeathPhysics;

inline void ctrlCrossedApply(State& c, const State& s, bool dead) {
    if (dead || (g_ctrlTrigs.empty() && g_ctrlTrigs2.empty()) || c.frame != 0) return;
    if (g_ctrlCrossDual) {
        const int cr2 = ctrlChanCrossed2((double)s.xAbs, (double)c.xAbs, (int)s.rotChan, s.rev != 0);
        if (cr2 >= 0) c.ctrlT2 = (uint8_t)cr2;
    } else if (c.dual || s.dual) {
        return;
    }
    if (g_ctrlTrigs.empty()) return;
    const int cr = ctrlChanCrossed((double)s.xAbs, (double)c.xAbs, (int)s.rotChan, s.rev != 0);
    if (cr < 0) return;
    if (!g_rotTrig.empty()) c.ctrlT = (uint8_t)cr;
    else if (cr == 0 && !s.rev && !c.rev) c.ctrlT = 0;
}

inline bool spiderTargetGd(const StepCtx& K, double x, double fromY, bool flip,
                           double pHalf, double searchHalfX, double& outY,
                           bool worldFloor, bool* outHaz, bool rev, bool bandWall,
                           double bandLo, double bandHi, double hazStrip = 4.0,
                           bool* outSolid = nullptr, bool atFromOk = false) {
    const double fallbackAhead = atFromOk ? -0.5 : 0.5;
    const double gs = flip ? -1.0 : 1.0;

    const auto hazHalfX = [&](const Obj* o) {
        return o->type != 0 && o->radius > 0.0 ? o->radius : o->hw;
    };
    const auto hazHalfY = [&](const Obj* o) {
        return o->type != 0 && o->radius > 0.0 ? o->radius : o->hh;
    };
    const auto inReach = [&](const Obj* o) {
        const double hy = hazHalfY(o);
        if (flip ? o->cy - hy > fromY - pHalf + 2.0 : o->cy + hy < fromY + pHalf - 2.0)
            return false;
        return !(bandWall && (flip ? o->cy + hy < bandLo : o->cy - hy > bandHi));
    };
    constexpr int kN = 64;
    const Obj* strip[kN];
    const Obj* wide[kN];
    int nStrip = 0, nWide = 0;
    const Obj* haz = nullptr;
    const double s0 = rev ? x - pHalf - searchHalfX : x;
    const double s1 = rev ? x - pHalf : x + searchHalfX;
    const double w0 = x - pHalf, w1 = x + pHalf + 4.0;

    const auto* nearL = (K.nearRect) ? K.nearRect : K.near;
    const auto* slopesL = (K.slopesRect) ? K.slopesRect : K.slopes;
    for (const Obj* o : *nearL) {
        if (!inReach(o)) continue;

        if (g_spiderNoExtCol && o->extCol) continue;
        const double lo = o->cx - o->hw, hi = o->cx + o->hw;
        if (o->type != 0) {
            const double hx = hazHalfX(o);
            if (o->cx + hx < x - hazStrip || o->cx - hx > x + hazStrip) continue;
            if (!haz || (o->cy - haz->cy) * gs < 0.0) haz = o;
            continue;
        }
        if (!(hi < s0 || lo > s1)) { if (nStrip < kN) strip[nStrip++] = o; else guardHit("spider target: the strip candidates", kN, "a candidate surface was left out of the spider's teleport search"); }
        if (!(hi < w0 || lo > w1)) { if (nWide < kN) wide[nWide++] = o; else guardHit("spider target: the wide candidates", kN, "a candidate surface was left out of the spider's teleport search"); }
    }

    if (slopesL)
        for (const Obj* o : *slopesL) {
            if (!inReach(o)) continue;
            const double lo = o->cx - o->hw, hi = o->cx + o->hw;
            if (!(hi < s0 || lo > s1)) { if (nStrip < kN) strip[nStrip++] = o; else guardHit("spider target: the strip candidates", kN, "a candidate surface was left out of the spider's teleport search"); }
            if (!(hi < w0 || lo > w1)) { if (nWide < kN) wide[nWide++] = o; else guardHit("spider target: the wide candidates", kN, "a candidate surface was left out of the spider's teleport search"); }
        }

    bool pickedSolid = false;
    const auto pick = [&](const Obj* const* L, int n, double& y) {
        bool f = false;
        pickedSolid = false;
        for (int i = 0; i < n; ++i) {
            const Obj* o = L[i];
            double faceY = flip ? o->cy + o->hh : o->cy - o->hh;

            if (o->slope && o->hw > 0.0) {
                const bool ceilLike = o->slopeDir < 7 && ((0x6au >> o->slopeDir) & 1u);
                if (ceilLike != flip)
                    faceY = o->sy0 + (o->sy1 - o->sy0) * (x - (o->cx - o->hw)) / (2.0 * o->hw);
            }
            const double rest = faceY - gs * pHalf;
            if (g_slopeDbg)
                std::printf("spidertgt x=%.3f from=%.3f flip=%d uid=%d slope=%d dir=%d face=%.3f rest=%.3f\n",
                            x, fromY, (int)flip, o->uid, (int)o->slope, (int)o->slopeDir, faceY, rest);
            if ((rest - fromY) * gs < -10.0) continue;
            if (f && (rest - fromY) * gs >= (y - fromY) * gs) continue;
            if (rev ? o->cx + o->hw < x : o->cx - o->hw > x) {
                bool blocked = false;
                for (int j = 0; j < n && !blocked; ++j) {
                    const Obj* b = L[j];
                    if (b == o) continue;
                    blocked = !(x + pHalf < b->cx - b->hw || b->cx + b->hw < x - pHalf
                                || rest + pHalf < b->cy - b->hh + 2.0
                                || b->cy + b->hh - 2.0 < rest - pHalf);
                }
                if (blocked) continue;
            }
            y = rest;
            f = true;
        }
        pickedSolid = f;
        if (!f && flip && worldFloor && !bandWall) {
            const double rest = kGroundY + pHalf;
            if (fromY - rest > fallbackAhead) { y = rest; f = true; }
        }
        if (!f && bandWall) {
            const double rest = flip ? bandLo + pHalf : bandHi - pHalf;
            if (flip ? fromY - rest > fallbackAhead : rest - fromY > fallbackAhead) { y = rest; f = true; }

            else  y = rest; f = true;
        }
        return f;
    };
    const auto hazNearer = [&](bool f, double y) {
        return haz && (!f || (haz->cy - y) * gs < 0.0);
    };
    double y = 0.0;
    bool f = false, onHaz = false, solid = false;
    if (nStrip == 0 && haz) {
        if (nWide == 0) onHaz = true;
        else {
            f = pick(wide, nWide, y);
            solid = pickedSolid;
            onHaz = hazNearer(f, y);
        }
    } else {
        f = pick(strip, nStrip, y);
        solid = pickedSolid;
        if (hazNearer(f, y)) {
            double y2 = 0.0;
            const bool f2 = nWide ? pick(wide, nWide, y2) : false;
            if (nWide == 0 || hazNearer(f2, y2)) onHaz = true;
            else { y = y2; f = f2; solid = pickedSolid; }
        }
    }
    if (onHaz) { y = haz->cy; f = true; solid = false; }
    if (outHaz) *outHaz = f && onHaz;
    if (outSolid) *outSolid = f && solid;
    outY = y;
    return f;
}

inline bool spiderTargetY(const StepCtx& K, double x, double fromY, bool flip,
                          bool mini, double pHalf, double& outY,
                          bool worldFloor = true, bool* outHaz = nullptr,
                          int frame = 0, bool rev = false, bool bandWall = false,
                          double bandLo = 0.0, double bandHi = 1e9,
                          bool* outSolid = nullptr, bool atFromOk = false) {
    const double gs = flip ? -1.0 : 1.0;

    const double searchHalfX = mini ? kSpiderSearchHalfXMini : kSpiderSearchHalfX;

    if (frame % 2 == 0 && !mini)
        return spiderTargetGd(K, x, fromY, flip, pHalf, searchHalfX, outY, worldFloor,
                              outHaz, rev, bandWall, bandLo, bandHi, 4.0, outSolid, atFromOk);

    if (frame % 2 == 0 && mini)
        return spiderTargetGd(K, x, fromY, flip, pHalf, pHalf + 1.0, outY, worldFloor,
                              outHaz, rev, bandWall, bandLo, bandHi, 4.0 * 0.6, outSolid,
                              atFromOk);
    double bestY = 0.0;
    bool found = false, bestHaz = false, bestSolid = false;

    for (const Obj* o : *K.near) {
        const bool haz = (o->type != 0);
        if (haz && o->radius > 0.0) continue;
        const double halfX = haz ? pHalf : searchHalfX;

        if (frame % 2 != 0) {
            const double xF = x + (double)K.dxF;
            if (haz) {
                if (o->cx + o->hw < xF - 4.0 || o->cx - o->hw > xF + 4.0)
                    continue;
            } else {
                if (o->cx + o->hw < xF + pHalf
                    || o->cx - o->hw > xF + 2.0 * pHalf + 1.0)
                    continue;
            }
        } else if (true) {
            if (!mini && !rev) {
                if (haz) {
                    if (o->cx + o->hw < x - 4.0 || o->cx - o->hw > x + 4.0) continue;
                } else {
                    if (o->cx + o->hw < x || o->cx - o->hw > x + searchHalfX) continue;
                }
            } else if (std::fabs(x - o->cx) > o->hw + halfX) {
                continue;
            }
        } else {

            double bLo = x - 150.0, bHi = x + 150.0;
            if (startBandUsable()) {
                const double u0 = frameU(frame, 0.0, g_startBandFloor);
                const double u1 = frameU(frame, 0.0, g_startBandCeil);
                bLo = std::min(u0, u1); bHi = std::max(u0, u1);
            }
            if (o->cx + o->hw < bLo || o->cx - o->hw > bHi) continue;
        }

        if (g_slopeDbg && frame % 2 != 0)
            std::printf("spidertgt-turned x=%.3f dxF=%.4f from=%.3f flip=%d uid=%d haz=%d cx=%.3f hw=%.3f cy=%.3f hh=%.3f\n", x, (double)K.dxF, fromY, (int)flip, o->uid, (int)haz, o->cx, o->hw, o->cy, o->hh);
        const double face = flip ? (o->cy + o->hh) : (o->cy - o->hh);

        const double rest = haz ? o->cy : (face - gs * pHalf);
        if ((rest - fromY) * gs <= 0.5) continue;
        if (!found || (rest - fromY) * gs < (bestY - fromY) * gs) {
            bestY = rest;
            bestHaz = haz;
            bestSolid = !haz;
            found = true;
        }
    }
    if (outHaz) *outHaz = found && bestHaz;

    if (flip && worldFloor) {
        const double rest = kGroundY + pHalf;
        if (fromY - rest > 0.5 && (!found || rest > bestY)) {
            bestY = rest;
            bestSolid = false;
            found = true;
        }
    }

    if (bandWall && frame == 0) {
        const double rest = flip ? bandLo + pHalf : bandHi - pHalf;
        const bool ahead = flip ? (fromY - rest > 0.5) : (rest - fromY > 0.5);
        const bool beyond = found && (flip ? bestY < rest : bestY > rest);
        if (ahead && (!found || beyond)) {
            bestY = rest;
            bestSolid = false;
            found = true;
            if (outHaz) *outHaz = false;
        }
    }
    if (outSolid) *outSolid = found && bestSolid;
    outY = bestY;
    return found;
}

inline bool rotNearGroup(int gframe, double x, double xPrev, double wLo, double wHi) {
    const double lo = std::min(std::min(wLo, wHi), std::min(x, xPrev)) - 100.0, hi = std::max(std::max(wLo, wHi), std::max(x, xPrev)) + 100.0;
    for (const RotTrig& r : g_rotTrig) { const double ru = frameU(gframe, r.cx, r.cy); if (ru >= lo && ru <= hi) return true; }
    return false;
}
inline void seekOtherFrames(const Level* cur, int t, bool lazy = false) {
    if (g_rotTrig.empty()) return;
    for (int f = 0; f < 4; ++f) {
        Level* lv = levelOfFrame(f);
        if (!lv || lv == cur) continue;
        if (lazy && lv->dyn.lastT != t && lv->dyn.lastT != t - 1 && lv->dyn.lastT < t) lv->dyn.seek(t - 1);
        lv->dyn.seek(t);
    }
}

inline double crossBaseX(const State& s) {

    return ((s.tpSkip & 4)) ? (double)s.tpFromX : (double)s.xAbs;
}

inline int revTouchApply(State& c, double yFree) {
    int n = 0;
    const double ph = (c.mode == 4 && c.mini) ? kWaveContactHalfMini : playerHalf(c.mode, c.mini != 0);
    for (size_t i = 0; i < g_revTouchBoxes.size() && i < 16; ++i) {
        const RevTouchBox& b = g_revTouchBoxes[i];
        if (!(c.revFired & (uint16_t)(1u << i)) && std::fabs((double)c.xAbs - b.cx) <= b.hw + ph && std::fabs(yFree - b.cy) <= b.hh + ph) {
            c.revFired |= (uint16_t)(1u << i);
            c.rev = (uint8_t)!c.rev;
            ++n;
        }
    }
    return n;
}

inline bool rotTouchHitAt(const RotTrig& r, double wx, double wy, double pad, long long t) {
    if (!g_rotRecBox || !r.rec || r.rec->empty() || (*r.rec)[0].t > t) return rotTouchHit(r, wx, wy, pad);
    const std::vector<DynSample>& sm = *r.rec;
    size_t lo = 0, hi = sm.size();
    while (lo + 1 < hi) {
        const size_t md = (lo + hi) / 2;
        if (sm[md].t <= t) lo = md; else hi = md;
    }
    if (!sm[lo].on) return false;
    RotTrig at = r;
    at.cx = (double)sm[lo].cx; at.cy = (double)sm[lo].cy;
    return rotTouchHit(at, wx, wy, pad);
}

inline uint64_t rotOrbSpent(const State& s) {
    uint64_t m = 0;
    for (size_t k = 0; k < g_rotQ.size() && k < 64; ++k)
        for (const int b : g_rotQ[k].orbBoxes)
            if (s.trig.test(b)) { m |= (uint64_t)1 << k; break; }
    return m;
}

template <class Members>
inline std::unordered_map<int, std::vector<int>> rotSpawnOnly(const std::unordered_set<int>& spawnType, const std::unordered_map<int, TrigRow>& rows, const Members& members,
                                                             const std::vector<TouchTrig>& boxes) {
    std::unordered_set<int> spawned;
    for (const auto& kv : rows) {
        if (kv.second.id != 1268) continue;
        if (g_rotSpawnTouch && kv.second.touch == 1) continue;
        if (kv.second.target > 0) spawned.insert(kv.second.target);
        for (const auto& m : kv.second.remap) spawned.insert(m.second);
    }
    std::unordered_map<int, std::vector<int>> out;
    for (const int uid : spawnType) {
        std::unordered_set<int> own;
        for (const auto& g : members)
            if (std::find(g.second.begin(), g.second.end(), uid) != g.second.end()) own.insert((int)g.first);
        bool targeted = false;
        for (const int g : own) targeted = targeted || spawned.count(g) != 0;
        if (targeted) continue;
        std::vector<int>& orbs = out[uid];
        for (size_t b = 0; b < boxes.size() && b < (size_t)kTouchBits; ++b) {
            const auto o = rows.find(boxes[b].uid);
            if (o != rows.end() && ((o->second.id == 1594 && (o->second.actgrp == 1 || o->second.sponly == 1)) || (g_rotSpawnTouch && o->second.id == 1268 && o->second.touch == 1)) && own.count(o->second.target)) orbs.push_back((int)b);
        }
    }
    return out;
}

inline int applyRotation(State& c, double uPrev, double dxUsed, long long t,
                         int input = 0, bool wasGrounded = false,
                         double sPrevY = 0.0, bool havePrevY = false, bool freshPress = true) {
    if (g_rotTrig.empty()) return -1;

    const bool reTapPress = input == 1 && c.mode == 6 && wasGrounded;
    const int f0 = (int)c.frame;
    const int rev0 = (int)c.rev;
    int nf = -1;
    int nflip = -1;

    const double vColl = (reTapPress && havePrevY)
        ? sPrevY : (double)c.y;

    bool qFired = false;
    float qModY = 1.0f;
    uint8_t qOvr = 0;
    uint8_t qNoSlide = 0;

    const double cCrossX = crossBaseX(c);

    if (g_rotTouch && g_rotQueue && !g_rotQ.empty()) {
        double twx, twy;
        fromFrame(f0, cCrossX, (double)c.y, twx, twy);
        for (size_t k = 0; k < g_rotQ.size() && k < 64 && !qFired; ++k) {
            const RotQEntry& e = g_rotQ[k];
            if (e.id != 2900 || e.rotIdx < 0 || ((c.rotSpent >> k) & 1ull)) continue;
            const RotTrig& r = g_rotTrig[(size_t)e.rotIdx];
            if (g_rotTouchOff && g_rotQToggle && (size_t)k < g_rotQOff.size()) {
                int offNetT = popCount32((uint32_t)c.trig.word(0) & g_rotQOff[k]) - popCount32((uint32_t)c.trig.word(0) & g_rotQOn[k]);
                if (k < g_rotQAutoTog.size())
                    for (const RotQAutoTog& g : g_rotQAutoTog[k]) {
                        const long long F = g_autoTrig[(size_t)g.autoIdx].fireT;
                        if (F >= 0 && t >= F + (long long)std::llround(g.delay)) offNetT += g.on ? -1 : 1;
                    }
                if (offNetT > 0) continue;
            }

            bool orbSet = false;
            for (const int b : e.orbBoxes) orbSet = orbSet || c.trig.test(b);
            const bool hitK = !e.orbBoxes.empty() ? orbSet : (g_shadowRotBook && t_rotBookOn && !e.chanOnly) ? (((t_rotBookBits >> k) & 1ull) != 0) : rotTouchHitAt(r, twx, twy, playerHalf(c.mode, c.mini != 0), t);
            if (!hitK) continue;
            c.rotSpent |= (uint64_t)1 << k;
            if (e.swarm && rotSlotOf(e.swch) >= 0) {
                c.rotChan = (uint8_t)e.swch;
                if ((unsigned)(r.gndDir - 2) < 2u) c.rotRev |= (uint16_t)(1u << rotSlotOf(e.swch));
                else c.rotRev &= (uint16_t)~(1u << rotSlotOf(e.swch));
            }
            if (!e.chanOnly) {
                if (r.setRev >= 0) c.rev = (uint8_t)r.setRev;
                nf = r.frame;
                nflip = r.setFlip;
                qModY = r.vmodY;
                qOvr = r.ovrVel;
                qNoSlide = r.dontSlide;
                qFired = true;
            }
        }
    }
    if (g_rotQueue && !g_rotQ.empty() && !qFired) {
        double wx, wy;
        fromFrame(f0, cCrossX, (double)c.y, wx, wy);

        for (int guard = 0; guard < 64; ++guard) {
            const int ch = g_rotChanWide ? rotSlotOf((int)c.rotChan) : ((int)c.rotChan & 15);
            if (ch < 0) break;
            const int beg = g_rotQBeg[(size_t)ch], end = g_rotQEnd[(size_t)ch];
            if (end <= beg) break;
            const int done = popCount64(c.rotSpent & g_rotQChanMask[(size_t)ch]);
            int idx = beg + done;

            {
                idx = beg;
                while (idx < end && idx < 64 && (((c.rotSpent >> idx) & 1ull) || g_rotQ[(size_t)idx].skip)) ++idx;
            }
            if (idx >= end) break;
            const RotQEntry& e = g_rotQ[(size_t)idx];

            int offNet = 0;
            if (g_rotQToggle && (size_t)idx < g_rotQOff.size()) {
                offNet = popCount32((uint32_t)c.trig.word(0) & g_rotQOff[(size_t)idx])
                         - popCount32((uint32_t)c.trig.word(0) & g_rotQOn[(size_t)idx]);
                if ((size_t)idx < g_rotQAutoTog.size())
                    for (const RotQAutoTog& g : g_rotQAutoTog[(size_t)idx]) {
                        const long long F = g_autoTrig[(size_t)g.autoIdx].fireT;
                        if (F >= 0 && t >= F + (long long)std::llround(g.delay)) offNet += g.on ? -1 : 1;
                    }
            }
            if (e.rotIdx >= 0 && g_rotTrig[(size_t)e.rotIdx].touch && offNet <= 0) break;
            const bool rev = ((c.rotRev >> ch) & 1u) != 0;
            const bool vertical = (f0 & 1) != 0;
            const double ref = vertical ? wy : wx;
            const double p = vertical ? e.py : e.px;

            if (!rev) { if (ref < p) break; }
            else      { if (p < ref) break; }
            if (idx < 64) c.rotSpent |= (uint64_t)1 << idx;

            if (offNet > 0) continue;

            if (e.id == 2900 && e.swarm && rotSlotOf(e.swch) >= 0) {
                c.rotChan = (uint8_t)e.swch;
                const int gd = (e.rotIdx >= 0)
                    ? g_rotTrig[(size_t)e.rotIdx].gndDir : 0;
                if ((unsigned)(gd - 2) < 2u) c.rotRev |= (uint16_t)(1u << rotSlotOf(e.swch));
                else c.rotRev &= (uint16_t)~(1u << rotSlotOf(e.swch));
            }

            if (!e.chanOnly && e.rotIdx >= 0) {
                const RotTrig& r = g_rotTrig[(size_t)e.rotIdx];
                if (r.setRev >= 0) c.rev = (uint8_t)r.setRev;
                nf = r.frame;
                nflip = r.setFlip;
                qModY = r.vmodY;
                qOvr = r.ovrVel;
                qNoSlide = r.dontSlide;
                qFired = true;
                if (g_rotWatchLo >= 0) g_rotWatchUid = r.uid;

                break;
            }
        }
    }
    const bool qUsed = (g_rotQueue && !g_rotQ.empty());
    const RotTrig* best = nullptr;
    double bestDv = 1e18;
    float rotModY = 1.0f;
    uint8_t rotOvr = 0;
    uint8_t rotNoSlide = 0;
    bool toggleRev = false;
    for (const RotTrig& r : g_rotTrig) {
        if (qUsed) break;

        if (g_rotQToggle) {
            const size_t k = (size_t)(&r - g_rotTrig.data());
            if (k < g_rotTrigOff.size()
                && popCount32((uint32_t)c.trig.word(0) & g_rotTrigOff[k])
                   > popCount32((uint32_t)c.trig.word(0) & g_rotTrigOn[k]))
                continue;
        }

        const bool same = (r.setRev < 0) ? (r.frame == f0)
                                         : (r.frame == f0
                                            && r.setRev == (int)c.rev);
        const int shot = same ? r.revT : r.firedT;
        if (shot >= 0 && shot != (int)t) continue;
        const double ru = frameU(f0, r.cx, r.cy);

        bool touchHitR = false;
        if (g_rotTouch && r.touch) {
            double twx, twy;
            fromFrame(f0, cCrossX, (double)c.y, twx, twy);
            touchHitR = rotTouchHitAt(r, twx, twy, playerHalf(c.mode, c.mini != 0), t);
        }
        const bool crossed = touchHitR || (c.rev
            ? (uPrev > ru && cCrossX <= ru)
            : (uPrev < ru && cCrossX >= ru));
        if (!crossed) continue;

        double wxP, wyP;
        fromFrame(f0, cCrossX, vColl, wxP, wyP);
        if (r.cx > wxP + 30.0) continue;

        const double dv = std::fabs(vColl - frameV(f0, r.cx, r.cy));
        if (dv > kRotPerpWin) continue;
        if (same) { if (r.setRev < 0) toggleRev = true; continue; }

        if (dv < bestDv) {
            bestDv = dv;
            best = &r;
            if (g_rotWatchLo >= 0) g_rotWatchUid = r.uid;
            if (r.setRev >= 0) c.rev = (uint8_t)r.setRev;
            nf = r.frame;
            nflip = r.setFlip;
            rotModY = r.vmodY;
            rotOvr = r.ovrVel;
            rotNoSlide = r.dontSlide;
        }
    }
    if (qUsed) {

        if (!qFired) return -1;
        rotModY = qModY;
        rotOvr = qOvr;
        rotNoSlide = qNoSlide;
    } else if (toggleRev) {
        c.rev = (uint8_t)!c.rev;
    }
    if (nf < 0) return -1;

    if (nf == f0) {

        if (g_slopeDbg)
            std::printf("rot2900 t=%lld site=samefr uid=%d nf=%d f0=%d "
                        "nflip=%d flip=%d->%d vy=%.4f\n",
                        (long long)t, best ? best->uid : -1, nf, f0, nflip,
                        (int)c.flip, (nflip >= 0 ? nflip : (int)c.flip),
                        (double)c.vy);

        if (nflip >= 0 && (uint8_t)nflip != c.flip) {
            VYSET(c.vy) = (float)((double)c.vy * 0.5);

            if (c.mode == 5 && c.rHover > 1) c.rHover = 1;
        }
        if (nflip >= 0) c.flip = (uint8_t)nflip;
        return nf;
    }

    const bool reTap = reTapPress;
    if (reTap && havePrevY) YSET(c.y) = (float)sPrevY;
    double X, Y;
    fromFrame(f0, (double)c.xAbs, (double)c.y, X, Y);
    double nu, nv;
    toFrame(nf, X, Y, nu, nv);
    c.xAbs = (float)nu;
    YSET(c.y) = (float)nv;

    const int ef0 = (f0 + 2 * rev0) & 3;
    const int enf = (nf + 2 * (int)c.rev) & 3;
    if (((ef0 ^ enf) & 1) != 0) {
        double vyGd = (double)rotModY * std::fabs(dxUsed) / 0.25;
        if (rotOvr) vyGd = (double)rotModY;
        VYSET(c.vy) = (float)(vyGd * (enf == 3 ? -1.0 : 1.0));

        if (g_rotBoost) c.boost = rotNoSlide ? 0 : 1;
    }

    if ((uint8_t)nf != c.frame) c.frameChg = 1;
    c.frame = (uint8_t)nf;

    if (g_slopeDbg)
        std::printf("dashframe3 t=%lld nf=%d f0=%d dashing=%d usedOrb=%d type=%d slope=%.4f\n", (long long)t, nf, f0, (int)c.dashing,
                    c.usedOrb ? c.usedOrb->uid : -1, c.usedOrb ? (int)c.usedOrb->type : -1, (double)c.dashSlope);
    if (nf == 3 && f0 != 3 && c.dashing && c.usedOrb
        && (c.usedOrb->type == 37 || c.usedOrb->type == 38))
        c.dashSlope = dashSlopeOf(c.usedOrb, 3);

    if (g_slopeDbg)
        std::printf("rot2900 t=%lld site=newframe uid=%d nf=%d f0=%d "
                    "nflip=%d flip=%d->%d vy=%.4f\n",
                    (long long)t, best ? best->uid : -1, nf, f0, nflip,
                    (int)c.flip, (nflip >= 0 ? nflip : (int)c.flip),
                    (double)c.vy);
    if (nflip >= 0) c.flip = (uint8_t)nflip;

    c.snapObj = nullptr;
    c.snapDist = 0.f;
    c.onSlope = 0;
    c.slopeM = 0.f;

    if (c.usedOrb) {
        if (c.usedOrb->uid >= 0) {
            if (c.usedOrbOld >= 0 && c.usedOrbOld != c.usedOrb->uid) {
                c.usedOrbHist[2] = c.usedOrbHist[1];
                c.usedOrbHist[1] = c.usedOrbHist[0];
                c.usedOrbHist[0] = c.usedOrbOld;
            }
            c.usedOrbOld = c.usedOrb->uid;
        }
        c.usedOrb = nullptr;
    }
    for (int i = 0; i < 4; ++i) c.touchRing[i] = -1;
    c.touchRingT = 0;

    if (!(c.mode == 1 && !c.dual && (nf == 1 || nf == 3))) {
        c.bandFloor = 0.f;
        c.bandCeil = 1e9f;
        c.bandRefY = 0.f;
        c.bandBranch &= (uint8_t)~kBandHeldPortal;
    }

    if (reTap) {
        Level* nlv = levelOfFrame(nf);
        if (nlv) {
            const double pH = c.mini ? kSpiderHalfMini : kSpiderHalf;

            std::vector<const Obj*> nr;
            const double lo = (double)c.xAbs - 40.0, hi = (double)c.xAbs + 40.0;
            auto lb = std::lower_bound(
                nlv->objs.begin(), nlv->objs.end(), lo - 80.0,
                [](const Obj& o, double v) { return o.cx < v; });
            for (auto it = lb; it != nlv->objs.end() && it->cx <= hi + 80.0; ++it)
                nr.push_back(&*it);
            nlv->dyn.collect(Dynamics::NEAR, lo, hi, nr);
            StepCtx NK{};
            NK.near = &nr;
            NK.t = t;
            double bestY = 0.0;
            bool hazTgt = false;
            if (spiderTargetY(NK, (double)c.xAbs, (double)c.y, c.flip != 0,
                              c.mini != 0, pH, bestY, nf == 0, &hazTgt, nf,
                              c.rev != 0)
                && !hazTgt) {
                const double gs = c.flip ? -1.0 : 1.0;
                YSET(c.y) = (float)bestY;
                c.flip = c.flip ? 0 : 1;
                VYSET(c.vy) = (float)(1.0 * gs);
                c.spiderJumpT = 0;
                c.grounded = 1;
                c.snapObj = nullptr;
            }
        }
    }
    return nf;
}

inline bool flyEarlyRingType(int type) {

    return type == 11 || type == 12 || type == 13 || type == 29 || type == 35 || type == 32
        || (type == 37 || type == 38);
}

inline bool ringFiredBefore(const State& s, int uid, bool second = false) {
    if (uid < 0) return false;

    if (g_spentGlobal) {
        const std::vector<uint8_t>& m = second ? g_spentMap2 : g_spentMap1;
        if ((size_t)uid < m.size() && m[(size_t)uid]) return true;
    }
    for (int i = 0; i < 3; ++i)
        if (s.usedOrbHist[i] == uid) return true;
    return false;
}

enum : uint8_t { kHsH = 1, kHsS = 2, kHsHm = 4, kHsSm = 8, kHsRF = 16, kHsSlotA = 32, kHsSlotB = 64, kHsSlotC = 128 };

inline int hsEdge(const State& c) { return (c.gdHSb & kHsRF) ? 1 : 0; }

inline void noteRingFired(State& c, const Obj* ob) {
    if (g_histStatOn && ob) {
        ++g_hist.orbFired;
        if (std::find(g_histFired.begin(), g_histFired.end(), ob->uid) != g_histFired.end())
            ++g_hist.orbRefire;
        else
            g_histFired.push_back(ob->uid);
        if (c.usedOrb && c.usedOrb != ob && c.usedOrbOld >= 0 && c.usedOrbHist[2] >= 0)
            ++g_hist.orbDrop;
    }
    if (c.usedOrb && c.usedOrb != ob) {
        if (c.usedOrbOld >= 0) {
            c.usedOrbHist[2] = c.usedOrbHist[1];
            c.usedOrbHist[1] = c.usedOrbHist[0];
            c.usedOrbHist[0] = c.usedOrbOld;
        }
        c.usedOrbOld = c.usedOrb->uid;
    }
    c.usedOrb = ob;
}

inline void notePressRingFired(State& c, int uid, bool second = false) {
    if (uid < 0 || c.usedOrbOld == uid || ringFiredBefore(c, uid, second)) return;
    if (c.usedOrbOld >= 0) {
        c.usedOrbHist[2] = c.usedOrbHist[1];
        c.usedOrbHist[1] = c.usedOrbHist[0];
        c.usedOrbHist[0] = c.usedOrbOld;
    }
    c.usedOrbOld = uid;
}

inline int gdSectionCell(double v) { return v <= 0.0 ? 0 : (int)(v * 0.01); }

inline void solidOrderInto(const std::vector<const Obj*>& near, std::vector<const Obj*>& out) {
    out.assign(near.begin(), near.end());
    std::stable_sort(out.begin(), out.end(),
                     [](const Obj* a, const Obj* b) { return a->uid > b->uid; });
}

inline void revReflect(State& c, double objX, double xNow) {
    if (c.frame != 0 || g_reverseSync == 0) return;
    const double R = (double)c.revOff;
    c.revOff = (float)(R + 2.0 * (objX - (xNow + R)));
}

inline int touchRank(const State& s, int uid) {
    for (int i = 0; i < 4; ++i)
        if (s.touchRing[i] == uid && uid >= 0) return i;
    return 4;
}

inline const Obj* flyEarlyRing(const State& s, const StepCtx& K, double stepDx, bool foot = false) {
    (void)stepDx;
    const Obj* pick = nullptr;
    int pickRank = 4;
    for (const Obj* ob : *K.orbs) {

        if (!flyEarlyRingType(ob->type) && (foot || (ob->type != 46 && !(ob->type == 43))))
            continue;
        const bool reuse = ob->multiAct;
        if (!reuse && (ob == s.usedOrb || (ob->uid >= 0 && ob->uid == s.usedOrbOld))) continue;
        if (!reuse && ringFiredBefore(s, ob->uid)) continue;

        const int rk = touchRank(s, ob->uid);

        if ((ob->type == 37 || ob->type == 38)
            && (rk >= 4 || !((s.touchRingT >> rk) & 1)))
            continue;

        if (foot && (rk >= 4 || !((s.touchRingT >> rk) & 1))) continue;
        if (rk < pickRank) { pick = ob; pickRank = rk; }
    }
    return pick;
}

inline uint8_t robotHoverTicks(double tScale) {

    if (tScale == 1.0 || tScale <= 0.0) return (uint8_t)kRobotHoverTicks;
    const double inc = (double)(float)(0.225f * (float)tScale) * 0.1;
    const int n = (int)std::ceil(1.5 / inc - 1e-9);
    return (uint8_t)std::clamp(n, 1, 255);
}

inline double tpExitShift(int uid, long long t, bool yAxis) {
    if (!g_tpExitMove || g_tpExitMoves.empty()) return 0.0;
    const auto it = g_tpExitMoves.find(uid);
    if (it == g_tpExitMoves.end()) return 0.0;
    double d = 0.0;
    for (const TpExitMove& m : it->second) {
        const long long F = g_autoTrig[(size_t)m.a].fireT;
        if (F < 0 || t < F) continue;
        const double u = m.durT > 0.0 ? std::min(1.0, (double)(t - F) / m.durT) : 1.0;
        d += (double)(yAxis ? m.dy : m.dx) * gdEase(m.ease, m.erate, u);
    }
    return d;
}

inline double tpExitTurn(int uid, long long t) {
    if (!g_tpExitRot) return 0.0;
    const auto it = g_tpExitRots.find(uid);
    if (it == g_tpExitRots.end()) return 0.0;
    double turn = 0.0;
    for (const TpExitRot& r : it->second) {
        const long long F = g_autoTrig[(size_t)r.a].fireT;
        if (F < 0 || t <= F) continue;
        const double u = r.durT > 0.0 ? std::min(1.0, (double)(t - F) / r.durT) : 1.0;
        turn += r.total * gdEase(r.ease, r.erate, u);
    }
    return turn;
}

inline const bool kTpExitHookSet = (gdcol::g_tpExitShiftHook = &tpExitShift, gdcol::g_tpExitTurnHook = &tpExitTurn, true);

inline float dashSlopeOf(double rot, bool flipX, int frame) {

    const bool f3 = frame == 3;
    if (frame != 0 && !f3) return (float)std::tan(-rot * 3.14159265358979 / 180.0);
    float a0 = -((float)rot + (flipX ? 180.f : 0.f));
    if (f3) a0 += 90.f;
    float a = std::fmod(a0, 360.f);
    if (a > 180.f) a -= 360.f;
    else if (a < -180.f) a += 360.f;
    if (std::fabs(a) > 90.f) {
        a = (a > 0.f ? 180.f : -180.f) - a;
        if (a > 180.f) a -= 360.f;
        else if (a < -180.f) a += 360.f;
    }
    if (a > 70.f) a = 70.f;
    else if (a < -70.f) a = -70.f;
    const float r = a * 0.017453292f;
    return std::sin(r) / std::fabs(std::cos(r));
}

inline float dashSlopeOf(const Obj* ob, int frame) {
    return dashSlopeOf(ob->rot, ob->flipX != 0, frame);
}

inline float dashSlopeClamped(float slope, int frame) {
    if (frame != 0) return slope;
    const float lim = std::sin(70.f * 0.017453292f) / std::cos(70.f * 0.017453292f);
    return slope > lim ? lim : slope < -lim ? -lim : slope;
}

inline void applyFlyEarlyRing(State& c, const Obj* ob, float useDx) {
    if (ob->type == 46) {

        if (!(ob->tpKeep & 2)) c.y = (float)ob->tpEy;
        if (!(ob->tpKeep & 1)) {

            if (g_tpBack && ob->tpEx < (double)c.xAbs) c.tpBack = tpBackAfter(c.tpBack, tpBackObjIdx(ob->uid));

            if (ob->tpEx > (double)c.xAbs && c.frame == 0 && !c.dual && !c.rev
                && !(c.tpSkip & 4)) {
                c.tpSkip |= 4;
                c.tpFromX = c.xAbs;
            }
            c.xAbs = (float)ob->tpEx;
        }
        int wantUp = -1;
        if (ob->tpGrav == 1) wantUp = 0;
        else if (ob->tpGrav == 2) wantUp = 1;
        else if (ob->tpGrav == 3) wantUp = c.flip ? 0 : 1;
        if (wantUp >= 0 && c.flip != (uint8_t)wantUp) {
            c.flip = (uint8_t)wantUp;
            c.vy = c.vy * 0.5f;
            c.grounded = 0;
        }
        c.snapObj = nullptr;
        c.snapDist = 0.f;
        c.onSlope = 0;
        c.slopeM = 0.f;
        noteRingFired(c, ob);
        c.ringHold = 1;
        c.pressSpent = 1;
        c.action = 1;
        c.jumpBuf = 0;
        return;
    }
    if (ob->rev) { c.rev = c.rev ? 0 : 1; revReflect(c, ob->cx, (double)c.xAbs); }
    const double ms = (c.mini ? kMiniImpulse : 1.0) * ringScaleFor(useDx);
    if (ob->type == 37 || ob->type == 38) {

        c.dashing = 1;
        c.dashSlope = dashSlopeOf(ob, (int)c.frame);
        c.vy = 0.f;
        if (ob->type == 38) c.flip = c.flip ? 0 : 1;
    } else if (ob->type == 13) {
        const double gv = g_rawValues ? rawQ(kCubeJump * 0.8 * ms) * 0.5 : kOrbGravity * ms;
        c.flip = c.flip ? 0 : 1;
        c.vy = (float)(gv * (c.flip ? 1.0 : -1.0));
    } else if (ob->type == 32) {
        const double dv = (c.mode == 3) ? kRingDropUfo : kRingDropFly;
        if ((double)c.vy * (c.flip ? -1.0 : 1.0) >= 2.0) c.pNoTerm = 1;
        c.vy = (float)(c.flip ? dv : -dv);

        c.boost = 1;
    } else if (ob->type == 35 || ob->type == 29) {
        const bool green = (ob->type == 29);
        const double r = green ? ((c.mode == 1) ? kRingGreenShip : kRingGreen)
                         : (c.mode == 1) ? (c.mini ? kRingRedShipMini : kRingRedShip)
                                         : (c.mini ? kRingRedUfoMini : kRingRedUfo);
        if (green) c.flip = c.flip ? 0 : 1;
        const double ov = g_rawValues ? rawQ(kOrbYellow * r * ms) : kOrbYellow * r * ms;
        c.vy = (float)(c.flip ? -ov : ov);
        if (!green && true) c.boost = 1;
    } else {
        const double ratio = (ob->type == 12) ? pinkRingRatio(c.mode) : 1.0;
        const double ov = g_rawValues ? rawQ(kCubeJump * ratio * ms) : kOrbYellow * ratio * ms;
        c.vy = (float)(c.flip ? -ov : ov);
    }
    c.grounded = 0;
    c.rHover = 0;

    if (ob->type != 32) c.a1cLatch = (uint8_t)(c.a1cLatch | 1u);
    noteRingFired(c, ob);
    c.ringHold = 1;
    c.pressSpent = 1;

    c.action = 1;
    c.jumpBuf = 0;
}

inline bool applyFlySpiderRing(State& c, const Obj* ob, const StepCtx& K) {
    if (c.frame != 0) return false;
    const bool sfl = objFacingDown(*ob);
    double tgt = 0.0;
    if (!spiderTargetY(K, (double)c.xAbs, (double)c.y, sfl, c.mini != 0, playerHalf(c.mode, c.mini != 0), tgt,
                       true, nullptr, 0, c.rev != 0))
        return false;
    c.y = (float)tgt;
    c.flip = sfl ? 0 : 1;
    c.vy = (float)(sfl ? -1.0 : 1.0);
    c.spiderJumpT = 0;
    c.snapObj = nullptr;
    c.snapDist = 0.f;
    c.onSlope = 0;
    c.slopeM = 0.f;
    c.grounded = 0;
    c.rHover = 0;
    c.a1cLatch = (uint8_t)(c.a1cLatch | 1u);
    noteRingFired(c, ob);
    c.ringHold = 1;
    c.pressSpent = 1;
    c.action = 1;
    c.jumpBuf = 0;
    return true;
}

struct FollowPlaced { int uid; double cx, cy, dcy; bool far, slope; bool placed = false, enabled = true; double windowY = 0.0; };

inline thread_local std::vector<FollowPlaced> t_followPlaced;

inline thread_local bool t_gravLoopRan = false;

inline thread_local uint8_t t_gravPreBox = 0, t_gravBoxApplied = 0;

inline thread_local size_t t_tpEvent = 0;

inline thread_local uint8_t t_gravEvent = 0;

inline thread_local bool t_ctrlGateNow = false;

inline thread_local bool t_ctrlGateP2 = false;

inline thread_local bool t_ctrlGateP1 = false;

inline thread_local bool t_inputEffValid = false;

inline thread_local int t_inputEff = 0;

inline thread_local bool t_ctrlLoopRan = false;

inline thread_local uint8_t t_ctrlPreBox = 0;

inline thread_local bool t_ctrlBoxApplied = false;

inline bool pressLatTwo(uint8_t mode) { return mode == 1 || mode == 3; }

inline void followRecShift(const TouchTrig& T, long long t, double& bx, double& by) {
    if (!T.followRec || T.followRec->empty()) return;
    const std::vector<DynSample>& sm = *T.followRec;
    size_t lo = 0, hi = sm.size();
    while (lo + 1 < hi) {
        const size_t md = (lo + hi) / 2;
        if (sm[md].t <= t) lo = md; else hi = md;
    }
    if (sm[lo].t > t) return;
    bx += (double)sm[lo].cx - (double)sm.front().cx;
    by += (double)sm[lo].cy - (double)sm.front().cy;
}

inline thread_local float t_followFNew[kFollowYSlots] = {0.f, 0.f};
inline thread_local uint8_t t_followOkNew = 0;

inline bool followYBoxPlace(const TouchTrig& T, const float F[kFollowYSlots], uint8_t ok, double x, long long t, double& by) {
    if (T.followYCmd < 0 || (size_t)T.followYCmd >= g_followYs.size()) return false;
    const FollowY& f = g_followYs[(size_t)T.followYCmd];
    if (f.slot < 0 || f.slot >= kFollowYSlots || followOwner(f.slot, x) != T.followYCmd || !(ok & (1u << f.slot)) || f.tAct < 0 || t < f.tAct) return false;
    const double n = std::min((double)(t - f.tAct), std::floor(f.durTicks + 1.0));
    by = (double)F[f.slot] + (T.followYy0 - f.y0ref) * std::pow(1.0 - f.k, n);
    return true;
}

inline bool pressFreshFires(const TouchTrig& T, const State& par, long long t) {
    if (!T.press || T.offSwitch || T.spawnRing) return false;
    if (!pressLatTwo(par.mode)) return false;
    double bx = T.cx, by = T.cy;
    if (T.followIdx >= 0 && g_touchFollowObjs
        && (size_t)T.followIdx < g_touchFollowObjs->size()) {
        const Obj& fo = (*g_touchFollowObjs)[(size_t)T.followIdx];
        bx += (double)fo.cx - T.followX0;
        by += (double)fo.cy - T.followY0;
    }
    if (!followYBoxPlace(T, par.followF, par.followOk, (double)par.xAbs, t - 1, by)) followRecShift(T, t, bx, by);
    const double h0 = playerHalf(par.mode, par.mini != 0);
    if (!(std::fabs((double)par.xAbs - bx) < T.hw + h0 && std::fabs((double)par.y - by) < T.hh + h0))
        return false;
    return !(g_touchOwnOff && !T.ownTog.empty() && !touchOwnOn(T, t));
}

inline void followPassPlan(const State& s, const StepCtx& K, bool half2, float fNew[kFollowYSlots], uint8_t& okNew, std::vector<FollowPlaced>& out) {
    out.clear();
    fNew[0] = s.followF[0]; fNew[1] = s.followF[1];
    okNew = s.followOk;
    if (g_followYs.empty() && g_followSecObjs.empty() && g_bigSecObjs.empty() && g_bigSecDyn.empty()) return;
    double fac[kFollowYSlots] = {0.0, 0.0}, facPrev[kFollowYSlots] = {0.0, 0.0};
    int placeCmd[kFollowYSlots] = {-1, -1};
    for (int sl = 0; sl < kFollowYSlots; ++sl) {
        const int own = followOwner(sl, K.x);
        if (own < 0) continue;
        const FollowY& f = g_followYs[(size_t)own];
        const uint8_t bit = (uint8_t)(1u << sl);
        if (!f.touch && K.xPrev < f.cx) {
            fNew[sl] = (float)f.y0ref;
            okNew = (uint8_t)(okNew | bit);
            continue;
        }
        if (f.touch ? (s.followOwn[sl] != (uint8_t)(own + 1)) : !(s.followOk & bit)) continue;
        const long long n = f.touch ? (long long)s.followN[sl] + 1 : (f.tAct >= 0 ? K.t - f.tAct : -1);
        if (n < 0 || (double)n <= f.durTicks + 1.0) {
            const float p1y = half2 ? s.y2 : s.y;
            float d = (p1y + (float)f.offset - s.followF[sl]) * (float)f.k;
            if (f.maxStep > 0.0)
                d = std::max(-(float)f.maxStep, std::min((float)f.maxStep, d));
            fNew[sl] = (float)((double)s.followF[sl] + (double)d);
        }
        placeCmd[sl] = own;
        if (n >= 0) {

            const long long nEnd = (long long)std::floor(f.durTicks + 1.0);
            fac[sl] = std::pow(1.0 - f.k, (double)std::min<long long>(n, nEnd));
            facPrev[sl] = std::pow(1.0 - f.k, (double)std::min<long long>(n - 1, nEnd));
        }
    }
    if (!K.fol) return;
    const std::vector<const Obj*>* src[6] = {K.near, K.ports, K.pads, K.orbs, K.slopes, K.speeds};
    const bool secAll = g_dynamicLevelHeight;
    const double secX = K.x;
    for (const FollowRef& r : *K.fol) {
        if (!src[r.win]) continue;
        const bool bigDyn = r.cmd == kBigSecDynCmd;
        const bool big = r.cmd == kBigSecCmd || bigDyn;
        const int sl = (r.cmd == kFollowSecCmd || big) ? -1 : g_followYs[r.cmd].slot;
        const bool placed = sl >= 0 && placeCmd[sl] == (int)r.cmd;
        const Obj* orig = (*src[r.win])[r.idx];
        const bool enabled = orig->recOn != 0 && orig->onNew == 0;

        double plX = secX, plY = (double)s.y, obX = orig->cx, obY = orig->cy;
        if (g_bigSecFrame && (s.frame & 3) != 0) {
            fromFrame((int)(s.frame & 3), secX, (double)s.y, plX, plY);
            fromFrame((int)(s.frame & 3), (double)orig->cx, (double)orig->cy, obX, obY);
        }
        const double yFiled = bigDyn ? obY : r.y0;
        const bool farCell = big
            ? (std::abs(gdSectionCell(obX) - gdSectionCell(plX)) > 1
               || (g_dynamicLevelHeight
                   && std::abs(gdSectionCell(yFiled) - gdSectionCell(plY)) > 1))
            : secAll
            && (std::abs(gdSectionCell(obX) - gdSectionCell(plX)) > 1
                || std::abs(gdSectionCell(r.y0) - gdSectionCell(plY)) > 1);
        if (!placed && !farCell) {
            out.push_back({orig->uid, orig->cx, orig->cy, orig->dcy, false, orig->slope != 0, false, enabled, orig->cy});
            continue;
        }
        double cy = orig->cy, dcy = orig->dcy;
        if (placed) {
            const FollowY& f = g_followYs[r.cmd];
            const double y = (double)fNew[sl] + (r.y0 - f.y0ref) * fac[sl];
            const double yPrev = (double)s.followF[sl] + (r.y0 - f.y0ref) * facPrev[sl];
            cy = y;
            dcy = y - yPrev;
        }
        out.push_back({orig->uid, orig->cx, cy, dcy, farCell, orig->slope != 0, placed, enabled, orig->cy});
    }
}

inline void followTouchStart(const State& s, const StepCtx& K, State& n, float fNew[kFollowYSlots], uint8_t& okNew) {
    if (!g_followTouch) return;
    for (int sl = 0; sl < kFollowYSlots; ++sl) {
        const int own = followOwner(sl, K.x);
        if (own < 0) continue;
        const FollowY& f = g_followYs[(size_t)own];
        if (!f.touch) continue;
        if (s.followOwn[sl] == (uint8_t)(own + 1)) {
            n.followN[sl] = (uint16_t)std::min<int>(65535, (int)s.followN[sl] + 1);
            continue;
        }
        if ((n.frame & 3) != 0) continue;
        const double h0 = playerHalf(n.mode, n.mini != 0);
        if (std::fabs((double)n.xAbs - f.tcx) < f.thw + h0 && std::fabs((double)n.y - f.tcy) < f.thh + h0) {
            n.followOwn[sl] = (uint8_t)(own + 1);
            n.followN[sl] = 0;
            fNew[sl] = (float)f.y0ref;
            okNew = (uint8_t)(okNew | (1u << sl));
        }
    }
}

inline void swapHalves(State& s) {
    std::swap(s.halfPrev, s.halfPrev2);
    std::swap(s.y, s.y2);
    std::swap(s.vy, s.vy2);
    std::swap(s.slopeM, s.slopeM2);
    std::swap(s.snapDist, s.snapDist2);
    std::swap(s.grounded, s.grounded2);
    std::swap(s.flip, s.flip2);
    std::swap(s.ringHold, s.ringHold2);
    std::swap(s.pressSpent, s.pressSpent2);
    std::swap(s.gdHS, s.gdHS2);
    s.gdAux = (uint8_t)(((s.gdAux & 0x0F) << 4) | (s.gdAux >> 4));

    std::swap(s.slideT, s.slideT2);
    std::swap(s.rHover, s.rHover2);

    {
        std::swap(s.dashing, s.dashing2);
        std::swap(s.dashSlope, s.dashSlope2);
    }

    std::swap(s.boost, s.boost2);
    std::swap(s.onSlope, s.onSlope2);
    std::swap(s.slopeT, s.slopeT2);
    std::swap(s.rideLanded, s.rideLanded2);

    std::swap(s.seatT, s.seatT2);
    std::swap(s.mode, s.mode2);
    std::swap(s.mini, s.mini2);

    std::swap(s.slopeUid0, s.slopeUid02);
    std::swap(s.slopeUidNow, s.slopeUidNow2);
    std::swap(s.ceilT, s.ceilT2);
    std::swap(s.ceilM4, s.ceilM42);
    std::swap(s.snapObj, s.snapObj2);
    std::swap(s.usedOrb, s.usedOrb2);
    std::swap(s.usedOrbOld, s.usedOrbOld2);
    for (int i = 0; i < 3; ++i) std::swap(s.usedOrbHist[i], s.usedOrbHist2[i]);
    for (int i = 0; i < 2; ++i) std::swap(s.spdFired[i], s.spdFired2[i]);
    for (int i = 0; i < 2; ++i) std::swap(s.spdMore[i], s.spdMore2[i]);
    std::swap(s.holdDead, s.holdDead2);
    for (int i = 0; i < 3; ++i) std::swap(s.portSeen[i], s.portSeen2[i]);
    for (int i = 0; i < 4; ++i) std::swap(s.touchRing[i], s.touchRing2[i]);
    std::swap(s.touchRingT, s.touchRingT2);
    std::swap(s.portalLatch, s.portalLatch2);
    for (int i = 0; i < 4; ++i) std::swap(s.usedPad[i], s.usedPad2[i]);
    std::swap(s.hitG, s.hitG2);

    s.a1cLatch = (uint8_t)(((s.a1cLatch & 1u) << 1) | ((s.a1cLatch >> 1) & 1u));

    s.ball728 = (uint8_t)(((s.ball728 & 3u) << 2) | ((s.ball728 >> 2) & 3u));
    {
        std::swap(s.rot, s.rot2);
        std::swap(s.rotStep, s.rotStep2);
        std::swap(s.rotNeg, s.rotNeg2);
    }
    {
        std::swap(s.flipT, s.flipT2);
        std::swap(s.modeT, s.modeT2);
    }
}

inline bool touchOwnOn(const TouchTrig& T, long long t, const State* st) {
    int lastT = -1;
    double lastX = -1e18;
    uint8_t on = 1;
    for (const TouchTrig::OwnTog& e : T.ownTog) {
        const int ft = g_autoTrig[(size_t)e.autoIdx].fireT;
        if (ft < 0 || ft >= t) continue;
        if (ft > lastT || (ft == lastT && e.cx >= lastX)) {
            lastT = ft;
            lastX = e.cx;
            on = e.on;
        }
    }

    if (g_touchReArm && st && !on)
        for (const int rb : T.ringArm)
            if ((st->trig & touchBit(rb)) && (int)st->fireB[rb] > lastT && (long long)st->fireB[rb] < t) {
                on = 1;
                break;
            }
    return on != 0;
}

inline bool turnedSquareMeetsTurnedBox(double px, double py, double h, double pRotDeg, double cx, double cy, double hw, double hh, double rotDeg) {
    const double ta = -pRotDeg * 3.14159265358979 / 180.0, tb = -rotDeg * 3.14159265358979 / 180.0;
    const double ca = std::cos(ta), sa = std::sin(ta), cb = std::cos(tb), sb = std::sin(tb);
    const double dx = px - cx, dy = py - cy;
    const double axes[4][2] = {{ca, sa}, {-sa, ca}, {cb, sb}, {-sb, cb}};
    for (const auto& ax : axes) {
        const double d = std::fabs(dx * ax[0] + dy * ax[1]);
        const double rp = h * (std::fabs(ca * ax[0] + sa * ax[1]) + std::fabs(-sa * ax[0] + ca * ax[1]));
        const double rq = hw * std::fabs(cb * ax[0] + sb * ax[1]) + hh * std::fabs(-sb * ax[0] + cb * ax[1]);
        if (d > rp + rq) return false;
    }
    return true;
}
inline bool squareMeetsTurnedBox(double px, double py, double h, double cx, double cy, double hw, double hh,
                                 double rotDeg) {
    const double th = -rotDeg * 3.14159265358979 / 180.0;
    const double co = std::cos(th), si = std::sin(th);
    const double dx = px - cx, dy = py - cy;
    const double axes[4][2] = {{1.0, 0.0}, {0.0, 1.0}, {co, si}, {-si, co}};
    for (const auto& ax : axes) {
        const double d = std::fabs(dx * ax[0] + dy * ax[1]);
        const double rp = h * (std::fabs(ax[0]) + std::fabs(ax[1]));
        const double rq = hw * std::fabs(co * ax[0] + si * ax[1]) + hh * std::fabs(-si * ax[0] + co * ax[1]);
        if (d > rp + rq) return false;
    }
    return true;
}

inline thread_local const std::vector<int>* t_bodyRingFired = nullptr;
inline thread_local const std::vector<int>* t_bodyRingTail = nullptr;
inline thread_local bool (*t_bodyRingKnown)(int uid) = nullptr;

struct BodyFiredOut { bool valid = false; std::vector<int> uids; };
inline thread_local BodyFiredOut t_bodyFiredOut;

inline void markTouched(State& c, const StepCtx& K, double preY, bool btnHeld,
                        bool btnFresh = true, const State* par = nullptr, bool btnNow = false) {
    if (!g_rotTouchBoxes.empty() && c.frame == 0) {
        const double rh = playerHalf(c.mode, c.mini != 0);
        for (size_t r = 0; r < g_rotTouchBoxes.size(); ++r) {
            const int bit = kTouchBits + (int)r;
            if (c.trig.test(bit)) continue;
            const RotTouchBox& R = g_rotTouchBoxes[r];
            if (std::fabs((double)c.xAbs - R.cx) < R.hw + rh && (std::fabs((double)c.y - R.cy) < R.hh + rh || std::fabs(preY - R.cy) < R.hh + rh)) c.trig |= touchBit(bit);
        }
    }
    if (!K.trigs || K.trigs->empty()) return;
    const double half = playerHalf(c.mode, c.mini != 0);

    std::vector<int> offUids;
    if (g_rotTouchOff)
        for (size_t b2 = 0; b2 < g_touch.size() && b2 < (size_t)kTouchBits; ++b2)
            if (g_touch[b2].offSwitch && (c.trig & touchBit((int)b2)))
                offUids.insert(offUids.end(), g_touch[b2].offUids.begin(), g_touch[b2].offUids.end());
    for (const auto& tb : *K.trigs) {
        if (c.trig & tb.second) continue;
        const TouchTrig* T = tb.first;
        if (!offUids.empty() && std::find(offUids.begin(), offUids.end(), T->uid) != offUids.end()) continue;

        if (T->count >= 0 || T->tap) continue;

        const bool byBody = T->press && !T->spawnRing && t_bodyRingFired && t_bodyRingKnown && t_bodyRingKnown(T->uid);
        const bool bodyFire = byBody && std::find(t_bodyRingFired->begin(), t_bodyRingFired->end(), T->uid) != t_bodyRingFired->end();
        const bool freshFire = !byBody && btnFresh && par && pressFreshFires(*T, *par, K.t);

        long long fireAt = (freshFire || (bodyFire && par && pressLatTwo(par->mode))) ? K.t - 1 : K.t;

        const bool held = (!T->spawnRing)
                              ? (!pressLatTwo(c.mode) && (btnNow || btnHeld) && !(par && par->pressSpent))
                              : btnHeld;
        if (T->press && !T->offSwitch && !held && !freshFire && !bodyFire) continue;

        if (T->spawnRing
            && (!btnNow || c.pressSpent || !pressRingOnAt(T->uid, (long long)K.t - 1)))
            continue;

        bool offFresh = false;
        if (T->offSwitch && T->press && !byBody) {
            if (!btnFresh || !par) continue;
            const double h0 = playerHalf(par->mode, par->mini != 0);
            if (!(std::fabs((double)par->xAbs - T->cx) < T->hw + h0
                  && std::fabs((double)par->y - T->cy) < T->hh + h0))
                continue;
            if (pressLatTwo(par->mode)) {
                offFresh = true;
                fireAt = K.t - 1;
            }
        }

        if (g_p2Touch && c.dual) {
            const double half2 = playerHalf(c.mode2, c.mini2 != 0);

            const double x2 = (double)c.xAbs + ((c.frame == 0) ? (double)c.dx2 : 0.0);
            const bool p2in = std::fabs(x2 - T->cx) < T->hw + half2
                              && std::fabs((double)c.y2 - T->cy) < T->hh + half2;
            const bool p1in = std::fabs((double)c.xAbs - T->cx) < T->hw + half
                              && (std::fabs((double)c.y - T->cy) < T->hh + half
                                  || std::fabs(preY - T->cy) < T->hh + half);
            if (p2in)
                std::printf("p2touch: t=%lld box=0x%llx p1=%d p2=1\n",
                            (long long)K.t, (unsigned long long)tb.second.word(0),
                            p1in ? 1 : 0);
        }

        double bx = T->cx, by = T->cy;
        if (T->followIdx >= 0 && g_touchFollowObjs
            && (size_t)T->followIdx < g_touchFollowObjs->size()) {
            const Obj& fo = (*g_touchFollowObjs)[(size_t)T->followIdx];
            bx += (double)fo.cx - T->followX0;
            by += (double)fo.cy - T->followY0;
        }
        if (!followYBoxPlace(*T, t_followFNew, t_followOkNew, K.x, (long long)K.t, by)) followRecShift(*T, (long long)K.t, bx, by);

        const DynSample* rb = nullptr;
        if (T->recBox && c.frame == 0) {
            const std::vector<DynSample>& sm = *T->recBox;
            size_t lo = 0, hi = sm.size();
            while (lo + 1 < hi) {
                const size_t md = (lo + hi) / 2;
                if (sm[md].t <= K.t) lo = md; else hi = md;
            }
            if (sm[lo].t <= K.t) rb = &sm[lo];
        }
        bool p2In = false;

        if (c.dual) {
            const double half2 = playerHalf(c.mode2, c.mini2 != 0);
            const double x2 = (double)c.xAbs + ((c.frame == 0) ? (double)c.dx2 : 0.0);
            p2In = rb ? squareMeetsTurnedBox(x2, (double)c.y2, half2, rb->cx, rb->cy, T->hw, T->hh, rb->rot)
                 : T->obb ? squareMeetsTurnedBox(x2, (double)c.y2, half2, bx, by, T->obbHw, T->obbHh, T->obbRot)
                      : std::fabs(x2 - bx) < T->hw + half2 && std::fabs((double)c.y2 - by) < T->hh + half2;
        }

        const double yNow = (double)c.y;

        const bool waveObb = g_touchPlayerObb && c.mode == 4 && T->obb && !rb;
        const double hOuter = c.mini != 0 ? 3.0 : 5.0;

        const double playerRotForBox = par ? (double)par->rot : (double)c.rot;
        const bool rectGate = !T->obb || rb || waveObb
            || (std::fabs((double)c.xAbs - bx) < T->hw + half
                && (std::fabs(yNow - by) < T->hh + half || std::fabs(preY - by) < T->hh + half));
        const bool p1In = rectGate
            && (rb
            ? (squareMeetsTurnedBox((double)c.xAbs, yNow, half, rb->cx, rb->cy, T->hw, T->hh, rb->rot)
               || squareMeetsTurnedBox((double)c.xAbs, preY, half, rb->cx, rb->cy, T->hw, T->hh, rb->rot))
            : waveObb
            ? (turnedSquareMeetsTurnedBox((double)c.xAbs, yNow, hOuter, playerRotForBox, bx, by, T->obbHw, T->obbHh, T->obbRot)
               || turnedSquareMeetsTurnedBox((double)c.xAbs, preY, hOuter, playerRotForBox, bx, by, T->obbHw, T->obbHh, T->obbRot))
            : T->obb
            ? (squareMeetsTurnedBox((double)c.xAbs, yNow, half, bx, by, T->obbHw, T->obbHh, T->obbRot)
               || squareMeetsTurnedBox((double)c.xAbs, preY, half, bx, by, T->obbHw, T->obbHh, T->obbRot))
            : (std::fabs((double)c.xAbs - bx) < T->hw + half
               && (std::fabs(yNow - by) < T->hh + half || std::fabs(preY - by) < T->hh + half)));

        const bool parIn = btnFresh && par && T->press && !T->spawnRing && !rb && !T->obb
            && std::fabs((double)par->xAbs - bx) < T->hw + playerHalf(par->mode, par->mini != 0)
            && std::fabs((double)par->y - by) < T->hh + playerHalf(par->mode, par->mini != 0);
        if (byBody ? (bodyFire || p2In) : (freshFire || offFresh || p2In || p1In || parIn)) {

            if (g_touchOwnOff && !T->ownTog.empty() && !touchOwnOn(*T, K.t, &c)) continue;
            c.trig |= tb.second;
            c.trigT = (int32_t)fireAt;
            {

                const int b = touchBitIndex(tb.second);
                if (g_touchFireT[b] < 0) {
                    g_touchFireT[b] = (int)fireAt;

                    g_touchFireEntryOnly[b] = (!bodyFire && !freshFire && !offFresh && !p2In && !parIn && !rb && !T->obb
                        && !(std::fabs((double)c.xAbs - bx) < T->hw + half && std::fabs(yNow - by) < T->hh + half)) ? 1 : 0;
                }

                c.fireB[b] = (uint16_t)fireAt;
                {

                    const bool tailFire = bodyFire && t_bodyRingTail && std::find(t_bodyRingTail->begin(), t_bodyRingTail->end(), T->uid) != t_bodyRingTail->end();
                    const bool btnPhase = T->press && b < 32 && (T->spawnRing || (byBody ? (bodyFire && !tailFire) : btnFresh));
                    if (b < 32) { if (btnPhase) c.trigBtn |= (1u << b); else c.trigBtn &= ~(1u << b); }
                }

                if (g_touchCensus) {
                    const bool yHit = std::fabs((double)c.y - T->cy) < T->hh + half;
                    std::printf("tcensus: t=%lld box=%d uid=%d hit=%s mode=%d mini=%d "
                                "x=%.3f y=%.3f preY=%.3f vy=%.3f\n",
                                (long long)K.t, b, T->uid,
                                bodyFire ? "body" : (freshFire || offFresh) ? "fresh" : yHit ? "y" : "preY",
                                (int)c.mode, (int)c.mini, (double)c.xAbs, (double)c.y,
                                preY, (double)c.vy);
                }
            }
            if (g_slopeDbg)
                std::printf("trigfire t=%lld box(%.1f,%.1f) %.0fx%.0f "
                            "player(%.1f,%.1f) half=%.1f mask=0x%llx\n",
                            (long long)K.t, T->cx, T->cy, 2 * T->hw, 2 * T->hh,
                            (double)c.xAbs, (double)c.y, half,
                            (unsigned long long)c.trig.word(0));
        }
    }
}

#define DIE_AS(kind, why, obj) do { dead = true; g_deadKind = (kind); g_deadWhy = (why); \
    if (g_inRecon) noteReconDeath(why); \
    const Obj* dobj_ = (obj); g_deadObj = dobj_; \
    if (dobj_) { g_deadCx = (float)dobj_->cx; g_deadCy = (float)dobj_->cy; } \
    else { g_deadCx = g_deadCy = 0.f; } \
    } while (0)

}
