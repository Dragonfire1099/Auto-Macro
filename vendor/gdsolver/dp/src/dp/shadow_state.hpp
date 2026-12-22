
#pragma once
#include "dp/selfshadow.hpp"
#include "dp/shadow_layer.hpp"
#include "dp/shadow_lite.hpp"
#include "dp/guard_hit.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <set>
#include <vector>

namespace dp {
namespace gdcol {

struct SlWorld {
    std::vector<GObj>* world = nullptr;
    std::vector<uint8_t> mover;
    std::vector<uint32_t> byRight;
    std::vector<float> rights;
    std::vector<uint32_t> byLeft;
    std::vector<float> lefts;

    std::vector<int32_t> idxOfUid;
    std::vector<uint32_t> actTmp;
    std::vector<int> dropTmp, actKeep;
    std::vector<int> seedMovers;
    std::vector<uint32_t> moverIdx;
    std::vector<uint32_t> actIdx;

    bool lazyEver = false;

    bool trackAct = false;
    std::vector<uint32_t> actCand, actTrueLog;
    std::vector<uint8_t> actCandFlag;
    void trackActivated() {
        trackAct = !idxOfUid.empty();
        actCand.clear(); actTrueLog.clear();
        actCandFlag.assign(trackAct ? world->size() : 0, 0);
    }
    void noteTrue(uint32_t i) {
        if (!trackAct || actCandFlag[i] || (!mover[i] && (*world)[i].type != 0x15)) return;
        actCandFlag[i] = 1;
        actCand.push_back(i);
    }

    static bool everRuleSays(const void* w, float lo, float hi, bool rev, int uid) {
        const SlWorld& W = *static_cast<const SlWorld*>(w);
        if (uid < 0 || (size_t)uid >= W.idxOfUid.size()) return false;
        const int32_t wi = W.idxOfUid[(size_t)uid];
        if (wi < 0 || W.mover[(size_t)wi] || !seedable((*W.world)[(size_t)wi])) return false;
        if (rev) return !g_everPayloadOn && (*W.world)[(size_t)wi].rx > hi;
        const float r = W.right((size_t)wi);
        if (g_everPayloadOn) return false;
        return !(r < lo) && r < hi;
    }

    static bool seedable(const GObj& o) { return !(o.type == 0 || o.type == 2 || o.type == 7 || o.type == 0x15 || o.type == 0x19 || o.type == 0x27); }
    float right(size_t i) const { const GObj& o = (*world)[i]; return o.rx + o.rw; }

    static bool ringType(int t) { return t == 0xb || t == 0xc || t == 0xd || t == 0x1d || t == 0x20 || t == 0x23 || t == 0x24 || t == 0x25 || t == 0x26 || t == 0x2b; }

    void build(std::vector<GObj>* w, const std::vector<uint8_t>& isMover, const std::vector<int>& extraAct = {}) {
        world = w;
        mover = isMover;
        mover.resize(w->size(), 0);
        byRight.clear(); rights.clear(); byLeft.clear(); lefts.clear(); actIdx.clear(); moverIdx.clear(); idxOfUid.clear();
        trackAct = false; actCand.clear(); actTrueLog.clear(); actCandFlag.clear();
        for (size_t i = 0; i < w->size(); ++i) if (mover[i]) moverIdx.push_back((uint32_t)i);
        for (size_t i = 0; i < w->size(); ++i)
            if (!mover[i] && seedable((*w)[i])) byRight.push_back((uint32_t)i);
        std::sort(byRight.begin(), byRight.end(), [&](uint32_t a, uint32_t b) { return right(a) < right(b) || (right(a) == right(b) && a < b); });
        for (uint32_t i : byRight) rights.push_back(right(i));

        {
            int mx = -1;
            bool ok = true;
            for (const GObj& o : *w) { if (o.uid < 0) { ok = false; break; } mx = std::max(mx, o.uid); }
            if (ok && mx >= 0 && (size_t)mx <= 4 * w->size() + 65536) {
                idxOfUid.assign((size_t)mx + 1, -1);
                for (size_t i = 0; i < w->size() && ok; ++i) {
                    int32_t& e = idxOfUid[(size_t)(*w)[i].uid];
                    if (e >= 0) ok = false; else e = (int32_t)i;
                }
                if (!ok) idxOfUid.clear();
            }
        }
        for (size_t i = 0; i < w->size(); ++i) {
            if (mover[i]) continue;
            const GObj& o = (*w)[i];
            if (o.type == 0x15 || ringType(o.type) || std::find(extraAct.begin(), extraAct.end(), o.uid) != extraAct.end()) byLeft.push_back((uint32_t)i);
        }
        std::sort(byLeft.begin(), byLeft.end(), [&](uint32_t a, uint32_t b) { return (*w)[a].rx < (*w)[b].rx || ((*w)[a].rx == (*w)[b].rx && a < b); });
        for (uint32_t i : byLeft) lefts.push_back((*w)[i].rx);
    }

    long long indexOf(const SelfShadow& sh, int uid) const {
        if (!idxOfUid.empty()) return (uid >= 0 && (size_t)uid < idxOfUid.size()) ? (long long)idxOfUid[(size_t)uid] : -1;
        return sh.worldIndexOf(uid);
    }
};

inline float slPlayerLeft(const Mem& m) {
    return SelfShadow::playerLeftOf(m);
}

inline bool slRuleSays(const ShadowLite& sl, const SlWorld& W, int uid, long long wi, bool second = false) {
    if (g_everPayloadOn && (second ? g_everPayloadSet2 : g_everPayloadSet).count(uid)) return true;
    if ((sl.flags3 & kSl3EverRev) && (sl.flags2 & kSlEverW)) {
        if (wi >= 0 && !W.mover[(size_t)wi] && !g_everPayloadOn && SlWorld::seedable((*W.world)[(size_t)wi]) && (*W.world)[(size_t)wi].rx > sl.everWr) return true;
    } else
    if (wi >= 0 && !W.mover[(size_t)wi] && (sl.flags2 & kSlEverW) && SlWorld::seedable((*W.world)[(size_t)wi]) && W.right((size_t)wi) < sl.everW && !g_everPayloadOn) return true;
    if (sl.flags2 & kSlSeedMovers) { const std::vector<int>* sm = seedLists().get(slSeedId(sl)); if (sm && std::binary_search(sm->begin(), sm->end(), uid)) return true; }
    return false;
}

template <size_t... I> inline void slPackWordsAt(const uint8_t* img, uint32_t* w, std::index_sequence<I...>) {
    (std::memcpy(w + kSlRangeStart<I>, img + kSlRangeLo<I>, kSlRangeBytes<I>), ...);
}
template <size_t... I> inline void slUnpackWordsAt(const uint32_t* w, uint8_t* img, std::index_sequence<I...>) {
    (std::memcpy(img + kSlRangeLo<I>, w + kSlRangeStart<I>, kSlRangeBytes<I>), ...);
}
inline void slPackWords(const Mem& img, ShadowLite& sl) {
    slPackWordsAt(img.b.data(), sl.w, std::make_index_sequence<kSlRangeCount>{});
}
inline void slUnpackWords(const ShadowLite& sl, const std::vector<uint8_t>& tmpl, Mem& img) {
    img.b = tmpl;
    slUnpackWordsAt(sl.w, img.b.data(), std::make_index_sequence<kSlRangeCount>{});
}

inline std::vector<uint32_t>& slTrackActivated(const SelfShadow& sh, SlWorld& W) {
    const Mem& img = sh.img;
    std::vector<uint32_t>& act = W.actTmp;
    act.clear();
    for (uint32_t i : W.actIdx) if ((*W.world)[i].activated) act.push_back(i);
    {
        const float xs[3] = {!sh.ptButtons.ok ? img.f32(po::PosX) : sh.ptButtons.posX, sh.atExit.b.empty() ? img.f32(po::PosX) : sh.atExit.f32(po::PosX), img.f32(po::PosX)};
        const float lo = std::min({xs[0], xs[1], xs[2]}) - 400.0f, hi = std::max({xs[0], xs[1], xs[2]}) + 400.0f;
        auto it = std::lower_bound(W.lefts.begin(), W.lefts.end(), lo - 2000.0f);
        for (size_t k = (size_t)(it - W.lefts.begin()); k < W.byLeft.size() && W.lefts[k] <= hi; ++k) {
            const uint32_t i = W.byLeft[k];
            const GObj& o = (*W.world)[i];
            if (o.activated && o.rx + o.rw >= lo && std::find(act.begin(), act.end(), i) == act.end()) act.push_back(i);
        }
        if (W.trackAct) {
            for (uint32_t i : W.actTrueLog) W.noteTrue(i);
            W.actTrueLog.clear();
            size_t keep = 0;
            for (size_t k = 0; k < W.actCand.size(); ++k) {
                const uint32_t i = W.actCand[k];
                if (!(*W.world)[i].activated) { W.actCandFlag[i] = 0; continue; }
                W.actCand[keep++] = i;
                if (std::find(act.begin(), act.end(), i) == act.end()) act.push_back(i);
            }
            W.actCand.resize(keep);
            static const bool check = std::getenv("ST_ACTCHECK") != nullptr;
            if (check)
                for (uint32_t i : W.moverIdx)
                    if ((*W.world)[i].activated && std::find(act.begin(), act.end(), i) == act.end()) { std::fprintf(stderr, "ST_ACTCHECK: mover %u (uid %d) activated, not in the tracked list\n", i, (*W.world)[i].uid); std::abort(); }
        } else
            for (uint32_t i : W.moverIdx)
                if ((*W.world)[i].activated && std::find(act.begin(), act.end(), i) == act.end()) act.push_back(i);
    }
    std::sort(act.begin(), act.end(), [&](uint32_t a, uint32_t b) { return (*W.world)[a].uid < (*W.world)[b].uid; });
    W.actIdx = act;
    return act;
}

inline std::atomic<long long> g_slOverBy[6] = {};

inline void slPack(const SelfShadow& sh, SlWorld& W, ShadowLite& sl, bool movedInPass = false) {
    SsMark sm;
    const Mem& img = sh.img;
    slPackWords(img, sl);
    sm(17);
    bool over = (sl.flags & kSlOverflow) != 0;
    auto put = [&](int32_t* dst, uint8_t& n, int cap, const auto& src, int which) {
        n = 0;
        for (int u : src) {
            if (n >= cap) { over = true; ++g_slOverBy[which]; break; }
            dst[n++] = u;
        }
    };
    {
        std::vector<int> keep;
        for (int u : sh.gate) {
            const long long wi = W.indexOf(sh, u);
            if (wi < 0 || (*W.world)[(size_t)wi].multiAct) keep.push_back(u);
        }
        put(sl.gate, sl.nGate, kSlGate, keep, 0);
    }
    put(sl.used, sl.nUsed, kSlUsed, sh.usedRings, 1);
    sl.nFired = 0;

    constexpr int kFiredCap = (int)(sizeof(sl.fired) / sizeof(sl.fired[0]));
    static_assert(kFireOrder <= kFiredCap, "the fired list of the shadow block is shorter than the fire order a body keeps");
    for (int u : sh.fireOrder) {
        if (sl.nFired >= kFiredCap) { guardHit("shadow block: the fired-ring list", kFiredCap, "a ring that fired is missing from the shadow block"); break; }
        sl.fired[sl.nFired++] = u;
    }
    put(sl.arr, sl.nArr, kSlArr, sh.rt.arr, 2);
    put(sl.now, sl.nNow, kSlNow, sh.rt.now, 3);

    const float pruneAt = slPlayerLeft(img) - g_slPruneMargin;
    auto keepOrPrune = [&](int uid, long long wi) -> bool {
        if (wi < 0 || W.mover[(size_t)wi]) return true;
        const float r = W.right((size_t)wi);
        if (!(r < pruneAt)) return true;
        if (!(sl.flags2 & kSlPruneW) || r > sl.pruneW) sl.pruneW = r;
        sl.flags2 |= kSlPruneW;
        (void)uid;
        return false;
    };

    const float reach = movedInPass ? std::min(slPlayerLeft(sh.atExit), slPlayerLeft(img))
                                    : std::min({sh.ptButtons.left, sh.ptEntry.left, slPlayerLeft(sh.atExit), slPlayerLeft(img)});

    auto dropLoad = [&](uint32_t id, std::vector<int>& drop, std::vector<int>& keepU) -> bool {
        drop.clear(); keepU.clear();
        if (id) { if (const std::vector<int>* d = actDropLists().get(id)) drop = *d; }
        bool changed = false;
        for (size_t k = 0; k < drop.size();) {
            const long long wi = W.indexOf(sh, drop[k]);
            if (wi < 0 || W.right((size_t)wi) < pruneAt) { ++k; continue; }
            if (!(W.right((size_t)wi) < reach)) sl.flags |= kSlAmbiguous;
            keepU.push_back(drop[k]);
            drop.erase(drop.begin() + (long long)k); changed = true;
        }
        return changed;
    };
    auto dropLeave = [&](std::vector<int>& drop, int u) -> bool {
        if (std::binary_search(drop.begin(), drop.end(), u)) return false;
        drop.insert(std::upper_bound(drop.begin(), drop.end(), u), u);
        return true;
    };
    auto dropStore = [&](const std::vector<int>& drop) -> uint32_t {
        if (drop.empty()) return 0;
        const uint32_t id = actDropLists().intern(drop);
        const std::vector<int>* got = actDropLists().get(id);
        if (!got || *got != drop) { over = true; return 0; }
        return id;
    };
    {
        std::vector<int>& drop = W.dropTmp; std::vector<int>& keepU = W.actKeep;
        bool changed = dropLoad(slEverDropId(sl), drop, keepU);
        for (int u : sh.ever) {
            const long long wi = W.indexOf(sh, u);
            if (slRuleSays(sl, W, u, wi, sh.p2Phase)) continue;
            if (wi >= 0 && W.mover[(size_t)wi]) {
                if (W.right((size_t)wi) < pruneAt) { if (dropLeave(drop, u)) changed = true; continue; }
            } else if (!keepOrPrune(u, wi)) continue;
            if (std::find(keepU.begin(), keepU.end(), u) == keepU.end()) keepU.push_back(u);
        }
        std::sort(keepU.begin(), keepU.end());
        sl.nEver = 0;
        for (int u : keepU) {
            if (sl.nEver >= kSlEverMax) { over = true; ++g_slOverBy[4]; break; }
            sl.ever[sl.nEver++] = u;
        }
        if (changed) slSetEverDropId(sl, dropStore(drop));
    }
    sm(19);

    std::vector<uint32_t>& act = slTrackActivated(sh, W);
    {
        std::vector<int>& drop = W.dropTmp; std::vector<int>& keepU = W.actKeep;
        bool changed = dropLoad(slDropId(sl), drop, keepU);
        for (uint32_t i : act) {
            const int u = (*W.world)[i].uid;
            if (W.mover[i] || (*W.world)[i].type == 0x15) {
                if (W.right((size_t)i) < pruneAt) { if (dropLeave(drop, u)) changed = true; continue; }
            } else if (!keepOrPrune(u, (long long)i)) continue;
            if (std::find(keepU.begin(), keepU.end(), u) == keepU.end()) keepU.push_back(u);
        }
        std::sort(keepU.begin(), keepU.end());
        sl.nAct = 0;
        for (int u : keepU) {
            if (sl.nAct >= g_slActCap) { over = true; ++g_slOverBy[5]; break; }
            sl.act[sl.nAct++] = u;
        }
        if (changed) slSetDropId(sl, dropStore(drop));
    }

    if (sl.flags2 & kSlPruneW) {

        const float mn = movedInPass ? std::min(slPlayerLeft(sh.atExit), slPlayerLeft(img))
                                     : std::min({sh.ptButtons.left, sh.ptEntry.left, slPlayerLeft(sh.atExit), slPlayerLeft(img)});
        if (mn <= sl.pruneW) sl.flags |= kSlAmbiguous;
    }
    uint8_t f = (uint8_t)(sl.flags & (kSlAmbiguous));
    f |= kSlValid;
    if (sh.dashOn) f |= kSlDashOn;
    if (sh.dashFirstDone) f |= kSlDashFirst;
    if (sh.speedDirty) f |= kSlSpeedDirty;
    if (sh.rngOn) f |= kSlRngOn;
    if (sh.platformerNoted) f |= kSlPlatNoted;
    if (over) f |= kSlOverflow;
    sl.flags = f;
    sl.hold = 0;
    for (int k = 1; k <= 3; ++k) if (sh.holding[k]) sl.hold |= (uint8_t)(1u << k);
    sl.dashRot = sh.dashRot; sl.dashElapsed = sh.dashElapsed; sl.dashSpinRate = sh.dashSpinRate; sl.pendingSpeed = sh.pendingSpeed;
    sl.rng = sh.rng;
    sl.layerTime = sh.layerTime;
    sl.frameSteps = (uint8_t)std::min(255, sh.frameSteps);
    sl.prevFrameSteps = (uint8_t)std::min(255, sh.prevFrameSteps);
    sm(18);
}

inline void slUnpack(const ShadowLite& sl, const std::vector<uint8_t>& tmpl, SlWorld& W, SelfShadow& sh, float matLo, bool withActivated = true) {
    SsMark sm;
    slUnpackWords(sl, tmpl, sh.img);
    sm(15);
    sh.gate.clear(); sh.usedRings.clear(); sh.rt.arr.clear(); sh.rt.now.clear(); sh.ever.clear();
    sh.fireOrder.clear();
    for (int i = 0; i < sl.nFired && i < 5; ++i) sh.fireOrder.push_back(sl.fired[i]);
    for (int i = 0; i < sl.nGate; ++i) sh.gate.insert(sl.gate[i]);
    for (int i = 0; i < sl.nUsed; ++i) sh.usedRings.insert(sl.used[i]);
    for (int i = 0; i < sl.nArr; ++i) sh.rt.arr.push_back(sl.arr[i]);
    for (int i = 0; i < sl.nNow; ++i) sh.rt.now.insert(sl.now[i]);
    for (int i = 0; i < sl.nEver; ++i) sh.ever.insert(sl.ever[i]);
    if (sl.flags2 & kSlSeedMovers) { if (const std::vector<int>* sm = seedLists().get(slSeedId(sl))) sh.ever.insert(sm->begin(), sm->end()); }
    sh.everRule.on = false; sh.everRule.rev = false;
    if ((sl.flags2 & kSlEverW) && (sl.flags3 & kSl3EverRev)) {
        if (W.lazyEver && !W.idxOfUid.empty()) {
            sh.everRule.on = true; sh.everRule.rev = true; sh.everRule.lo = matLo; sh.everRule.hi = sl.everWr; sh.everRule.w = &W; sh.everRule.says = &SlWorld::everRuleSays;
        } else if (!g_everPayloadOn) {
            for (size_t i = 0; i < W.world->size(); ++i) { const GObj& o = (*W.world)[i]; if (!W.mover[i] && SlWorld::seedable(o) && o.rx > sl.everWr) sh.ever.insert(o.uid); }
        }
    } else if ((sl.flags2 & kSlEverW) && W.lazyEver && !W.idxOfUid.empty()) {
        sh.everRule.on = true; sh.everRule.lo = matLo; sh.everRule.hi = sl.everW; sh.everRule.w = &W; sh.everRule.says = &SlWorld::everRuleSays;
    } else if (sl.flags2 & kSlEverW) {
        auto it = std::lower_bound(W.rights.begin(), W.rights.end(), matLo);
        for (size_t k = (size_t)(it - W.rights.begin()); k < W.byRight.size() && W.rights[k] < sl.everW; ++k) sh.ever.insert((*W.world)[W.byRight[k]].uid);
    }
    if (withActivated) for (uint32_t i : W.actIdx) { (*W.world)[i].activated = false; sh.activatedChangedAt(i); }
    if (withActivated) W.actIdx.clear();
    for (int i = 0; withActivated && i < sl.nAct; ++i) {
        const long long wi = W.indexOf(sh, sl.act[i]);
        if (wi < 0) continue;
        (*W.world)[(size_t)wi].activated = true;
        sh.activatedChangedAt((uint32_t)wi);
        W.noteTrue((uint32_t)wi);
        W.actIdx.push_back((uint32_t)wi);
    }
    for (int k = 1; k <= 3; ++k) sh.holding[k] = (sl.hold >> k) & 1;
    sh.dashOn = (sl.flags & kSlDashOn) != 0;
    sh.dashFirstDone = (sl.flags & kSlDashFirst) != 0;
    sh.speedDirty = (sl.flags & kSlSpeedDirty) != 0;
    sh.rngOn = (sl.flags & kSlRngOn) != 0;
    sh.platformerNoted = (sl.flags & kSlPlatNoted) != 0;
    sh.dashRot = sl.dashRot; sh.dashElapsed = sl.dashElapsed; sh.dashSpinRate = sl.dashSpinRate; sh.pendingSpeed = sl.pendingSpeed;
    sh.rng = sl.rng;
    sh.frameSteps = sl.frameSteps;
    sh.prevFrameSteps = sl.prevFrameSteps;
    sh.layerTime = sl.layerTime;
    sm(16);
}

inline void slSeedRule(const SelfShadow& sh, SlWorld& W, ShadowLite& sl) {
    const bool turned = sh.img.u8(po::Sideways);
    if (turned && sh.seedTurnX <= 0.0f) {
        sl.flags2 &= (uint8_t)~(kSlEverW | kSlSeedMovers); slSetSeedId(sl, 0); W.seedMovers.clear();
        return;
    }
    const float rx = turned ? sh.seedTurnX : slPlayerLeft(sh.img);

    const bool revSeed = !turned && sh.img.u8(po::Leftward) != 0;
    if (revSeed) { sl.everWr = rx + SelfShadow::playerWidthOf(sh.img); sl.flags3 |= kSl3EverRev; }
    else { sl.everWr = 0.0f; sl.flags3 = (uint8_t)(sl.flags3 & ~kSl3EverRev); }
    sl.everW = rx;
    sl.flags2 |= kSlEverW;
    W.seedMovers.clear();
    for (int u : sh.ever) {
        const long long wi = sh.worldIndexOf(u);
        if (wi >= 0 && W.mover[(size_t)wi] && (revSeed ? (*W.world)[(size_t)wi].rx > sl.everWr : W.right((size_t)wi) < rx)) W.seedMovers.push_back(u);
    }
    std::sort(W.seedMovers.begin(), W.seedMovers.end());
    if (!W.seedMovers.empty()) { sl.flags2 |= kSlSeedMovers; slSetSeedId(sl, seedLists().intern(W.seedMovers)); }
    else { sl.flags2 &= (uint8_t)~kSlSeedMovers; slSetSeedId(sl, 0); }
}

inline void slUnpackKeepFire(const ShadowLite& sl, const std::vector<uint8_t>& tmpl, SlWorld& W, SelfShadow& sh, float matLo, bool withActivated = true) {
    const std::vector<int> keep = sh.fireOrder;
    slUnpack(sl, tmpl, W, sh, matLo, withActivated);
    sh.fireOrder = keep;
}
inline void slPackLayer(const ShadowLayer& L, ShadowLite& sl) {
    uint8_t a = 0, b = kLyOn;
    if (L.freeMode) a |= kLyFree;
    if (L.noSnap) a |= kLyNoSnap;
    if (L.dual) a |= kLyDual;
    if (L.bandOn) a |= kLyBandOn;
    if (L.heightKnown) a |= kLyHeightKnown;
    if (L.lastPortalKnown) a |= kLyPortalKnown;
    if (L.w764Known) a |= kLyW764Known;
    if (L.flipped) a |= kLyFlipped;
    if (L.flipKnown) b |= kLyFlipKnown;
    if (L.flipTween) b |= kLyFlipTween;
    sl.ly = a; sl.ly2 = b;
    sl.lyCentre = L.centre; sl.lyHeight = L.height; sl.lyLastPortalY = L.lastPortalY; sl.lyW764 = L.w764;
    sl.lyFlipAmt = L.flipAmt; sl.lyFlipFrom = L.flipFrom; sl.lyFlipTo = L.flipTo; sl.lyFlipEl = L.flipEl;
    sl.lyLastMode = L.lastMode; sl.lyLastPortalUid = L.lastPortalUid;
}
inline void slUnpackLayer(const ShadowLite& sl, ShadowLayer& L) {
    L.freeMode = sl.ly & kLyFree; L.noSnap = sl.ly & kLyNoSnap; L.dual = sl.ly & kLyDual; L.bandOn = sl.ly & kLyBandOn;
    L.heightKnown = sl.ly & kLyHeightKnown; L.lastPortalKnown = sl.ly & kLyPortalKnown; L.w764Known = sl.ly & kLyW764Known; L.flipped = sl.ly & kLyFlipped;
    L.flipKnown = sl.ly2 & kLyFlipKnown; L.flipTween = sl.ly2 & kLyFlipTween;
    L.centre = sl.lyCentre; L.height = sl.lyHeight; L.lastPortalY = sl.lyLastPortalY; L.w764 = sl.lyW764;
    L.flipAmt = sl.lyFlipAmt; L.flipFrom = sl.lyFlipFrom; L.flipTo = sl.lyFlipTo; L.flipEl = sl.lyFlipEl;
    L.lastMode = sl.lyLastMode; L.lastPortalUid = sl.lyLastPortalUid;
}

}
}
