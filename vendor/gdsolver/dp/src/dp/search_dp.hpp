#pragma once
#include <random>

#include "dp/reset.hpp"
#include "dp/clearance.hpp"
#include "dp/refwatch.hpp"
#include "dp/search_census.hpp"
#include "dp/port_audit.hpp"
#include "dp/cap_audit.hpp"
#include "dp/model.hpp"
#include "dp/trigevent_camera.hpp"
#include "dp/worldkey.hpp"
#include "dp/state_serial.hpp"
#include "dp/place_table.hpp"
#include "dp/trigshadow_live.hpp"
#include "dp/cam_y_search.hpp"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <fstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include <optional>
namespace dp {

inline double g_stagePrepS = 0;
inline long long g_stagePrepGroups = 0;

inline void supplyPlaceMovers(const GroupEnv& env, int gframe, int grev) {
    if (gframe != 0) reachHit(reachc::noplaceturned_calls);
    const std::vector<const Obj*>& near = env.near;
    const std::vector<const Obj*>& ports = env.ports;
    const std::vector<const Obj*>& pads = env.pads;
    const std::vector<const Obj*>& orbs = env.orbs;
    const std::vector<const Obj*>& slps = env.slps;
    static const std::vector<const Obj*> noSpds;
    const std::vector<const Obj*>& spds = g_noPlaceFormula ? env.spds : noSpds;
    std::vector<Obj*> done;
    for (const std::vector<const Obj*>* lp : {&near, &ports, &pads, &orbs, &slps, &spds})
        for (const Obj* oc : *lp) {
            if (!oc || !oc->dynObj || std::find(done.begin(), done.end(), const_cast<Obj*>(oc)) != done.end()) continue;
            if (g_shadowAreaYUid != -1 && shadowAreaYWants(oc->uid, oc->type)) const_cast<Obj*>(oc)->ayT = -1;
            double sx, sy, spx, spy;
            if (!g_trigLive.valueAt(oc->uid, sx, sy, spx, spy)) {

                if (!gframe && oc->oriented && oc->type == 2 && oc->radius <= 0.0) {
                    float qx = 1.f, qy = 1.f, px = 1.f, py = 1.f;
                    if (g_trigLive.ownScaleAt(oc->uid, qx, qy, px, py)) { Obj* oo = const_cast<Obj*>(oc); oo->sclX = qx; oo->sclY = qy; oo->sclPX = px; oo->sclPY = py; oo->sclT = g_trigLive.lastT; }
                }
                continue;
            }
            Obj* o = const_cast<Obj*>(oc);
            done.push_back(o);
            if (!(t_sqDyn && t_sqDyn->sqTouch(o))) g_sqForeign.store(true, std::memory_order_relaxed);

            if (!gframe && sy < 0.0 && std::fabs(o->cy + o->hh) < 0.02 && (!g_noPlaceFormula || sy + o->hh < 0.02)) { ++g_trigLive.supGround; continue; }
            double fx = sx, fy = sy, fpx = spx, fpy = spy, olx = o->cx, oly = o->cy;
            if (gframe) { reachHit(reachc::noplaceturned_movers); reachFirstTurned(g_trigLive.lastT, gframe, o->uid, env.x); toFrame(gframe, sx, sy, fx, fy); toFrame(gframe, spx, spy, fpx, fpy); fromFrame(gframe, o->cx, o->cy, olx, oly); }
            g_trigLive.dbgFrame = gframe; g_trigLive.dbgRev = grev;
            g_trigLive.supplyNote(o->uid, o->cx, o->cy, o->dcx, o->dcy, fx, fy, fx - fpx, fy - fpy, olx, oly, sx, sy);
            o->cx = fx; o->cy = fy; o->dcx = fx - fpx; o->dcy = fy - fpy;

            o->pcy = (float)fpy;
            if (g_shadowAreaYUid != -1 && shadowAreaYWants(o->uid, o->type) && !gframe) {
                double bx = 0, by = 0, cxA = 0; const gdtrig::AreaDef* ad = nullptr;
                if (g_trigLive.areaYAt(o->uid, bx, by, cxA, ad)) { o->ayBx = bx; o->ayBy = by; o->ayCx = cxA; o->ayArea = ad->uid; o->ayDef = ad; o->ayT = g_trigLive.lastT; }
                else o->ayT = -1;
            }

            { float qx = 1.f, qy = 1.f, px = 1.f, py = 1.f; if (g_trigLive.scaleAt(o->uid, qx, qy, px, py)) { if (gframe & 1) { std::swap(qx, qy); std::swap(px, py); } o->sclX = qx; o->sclY = qy; o->sclPX = px; o->sclPY = py; o->sclT = g_trigLive.lastT; } }

            if (!gframe && (o->oriented || (g_padRotSup && lp == &pads && std::fabs(o->rot) < 1e-9) || (g_portalRotSup && lp == &ports && o->uhw > 0.0f)) && (lp == &ports || lp == &pads || lp == &orbs)) {
                double rdeg = 0.0;
                if (g_trigLive.rotAt(o->uid, rdeg)) { o->rotSup = rdeg; o->rotT = g_trigLive.lastT; }
            }
        }
}
inline bool snappedSupplyPlace(int uid, double hh, double& x, double& y, double& px, double& py) {
    if (!g_trigLive.supplyOn()) return false;
    double sx, sy, spx, spy;
    if (!g_trigLive.valueAt(uid, sx, sy, spx, spy)) return false;
    if (sy < 0.0 && sy + hh < 0.02) return false;
    x = sx; y = sy; px = spx; py = spy;
    return true;
}

inline void shadowAreaYPlace(ShadowThread& T, const StepCtx& K, const State& s) {
    const auto t0 = std::chrono::steady_clock::now();
    if (K.sgen == 0 || T.ayGen != K.sgen || T.ayGenT != K.t) {
        T.ayObjs.clear();
        if (K.near) for (const Obj* o : *K.near) {
            if (!o || o->ayT != K.t || !o->ayDef || !shadowAreaYWants(o->uid, o->type)) continue;
            const long long ix = shadowIdxOf(T, o->uid);
            if (ix >= 0 && g_shBase.mover[(size_t)ix]) T.ayObjs.emplace_back(o, ix);
        }
        T.ayGen = K.sgen; T.ayGenT = K.t;
    }
    if (T.ayObjs.empty()) return;
    AreaYStats& St = g_areaYStats;
    St.calls.fetch_add(1, std::memory_order_relaxed);
    const gdtrig::TrigShadow& Z = *g_trigLive.curSh();
    for (const auto& oi : T.ayObjs) {
        const Obj* o = oi.first;
        gdcol::GObj& G = T.world[(size_t)oi.second];
        const gdtrig::AreaDef& def = *(const gdtrig::AreaDef*)o->ayDef;
        const float cxf = (float)o->ayCx;
        auto placeFor = [&](float cy, float& px, float& py) {
            float dx = 0, dy = 0; double nx = o->ayBx, ny = o->ayBy;
            if (Z.areaYDisp(def, cxf, cy, o->ayBx, o->ayBy, dx, dy)) { nx += (double)dx; ny += (double)dy; }
            px = (float)nx; py = (float)ny;
        };
        float ax, ay;
        placeFor(s.y, ax, ay);
        {
            float zx, zy; placeFor(0.0f, zx, zy);
            const float gx = (float)o->cx, gy = (float)o->cy;
            if (gx == ax && gy == ay) St.ctlSameY.fetch_add(1, std::memory_order_relaxed);
            else if (gx == zx && gy == zy) St.ctlSame0.fetch_add(1, std::memory_order_relaxed);
            else St.ctlNeither.fetch_add(1, std::memory_order_relaxed);
        }
        St.placed.fetch_add(1, std::memory_order_relaxed);
        if (ax != (float)o->cx || ay != (float)o->cy) St.moved.fetch_add(1, std::memory_order_relaxed);
        if (G.cx != ax || G.cy != ay) {
            G.cx = ax; G.cy = ay; G.rx = ax - G.rw * 0.5f; G.ry = ay - G.rh * 0.5f;
            T.sh.moverMoved((size_t)oi.second);
        }
    }
    T.ayDirty = true;
    St.ns.fetch_add((long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(), std::memory_order_relaxed);
}

struct SupOnSt {
    long long gen = -1; bool supOn = false; size_t n = 0, pages = 0;
    std::vector<int> slot;
    std::vector<uint32_t> page, start, list;
    gdtrig::CowPages<gdtrig::ObjState>::Watch wCur, wPre;
    std::vector<uint8_t> dirty;
};
inline void supplyOnSync(SupOnMirror& m, const std::vector<int>& uids, std::vector<uint32_t>& changed) {
    TrigLive& T = g_trigLive;
    changed.clear();
    if (!m.st) m.st = std::make_shared<SupOnSt>();
    SupOnSt& st = *static_cast<SupOnSt*>(m.st.get());
    const bool supOn = T.supplyOn();
    const size_t n = uids.size();
    const size_t pages = T.curSh() ? T.curSh()->objs.pageCount() : 0;
    if (m.v.size() != n || st.gen != T.supGen || st.n != n || st.supOn != supOn || st.pages != pages) {
        st.gen = T.supGen; st.n = n; st.supOn = supOn; st.pages = pages;
        m.v.assign(n, 3);
        st.wCur.clear(); st.wPre.clear();
        st.slot.assign(n, -1);
        std::vector<std::pair<uint32_t, uint32_t>> pj;
        for (size_t j = 0; j < n; ++j) {
            const auto it = T.supSlot.find(uids[j]);
            if (it == T.supSlot.end()) continue;
            st.slot[j] = it->second;
            const int ix = T.supObj[(size_t)it->second];
            if (ix >= 0 && T.curSh()) pj.emplace_back((uint32_t)T.curSh()->objs.pageOf((size_t)ix), (uint32_t)j);
        }
        std::sort(pj.begin(), pj.end());
        st.page.clear(); st.start.clear(); st.list.clear();
        for (const auto& e : pj) {
            if (st.page.empty() || st.page.back() != e.first) { st.page.push_back(e.first); st.start.push_back((uint32_t)st.list.size()); }
            st.list.push_back(e.second);
        }
        st.start.push_back((uint32_t)st.list.size());
    }
    auto tri = [&](size_t j) -> uint8_t {
        if (!supOn) return 2;
        const int sl = st.slot[j];
        if (sl < 0) return 2;
        TrigLive::SupVal v;
        return T.supVal((size_t)sl, v) ? (uint8_t)(v.pon ? 1 : 0) : (uint8_t)2;
    };
    auto setj = [&](size_t j) { const uint8_t nv = tri(j); if (m.v[j] != nv) { m.v[j] = nv; changed.push_back((uint32_t)j); } };
    if (!supOn || !T.curSh() || T.preObjs().pageCount() != pages) {
        for (size_t j = 0; j < n; ++j) setj(j);
        st.wCur.clear(); st.wPre.clear();
        return;
    }
    st.dirty.assign(st.page.size(), 0);
    st.wCur.sync(T.curSh()->objs, st.page, [&](size_t k) { st.dirty[k] = 1; });
    st.wPre.sync(T.preObjs(), st.page, [&](size_t k) { st.dirty[k] = 1; });
    for (size_t k = 0; k < st.page.size(); ++k)
        if (st.dirty[k]) for (uint32_t q = st.start[k]; q < st.start[k + 1]; ++q) setj((size_t)st.list[q]);
    static const bool check = std::getenv("K1CHECK") != nullptr;
    if (check) {
        for (size_t j = 0; j < n; ++j) {
            int so = 0; const bool h = supplyOnHookFn(uids[j], so);
            const uint8_t want = h ? (uint8_t)(so ? 1 : 0) : (uint8_t)2;
            if (m.v[j] == 3 ? want != 2 && st.slot[j] >= 0 && false : m.v[j] != want) {
                std::printf("k1check: supplyOnSync MISMATCH uid=%d mirror=%d hook=%d\n", uids[j], (int)m.v[j], (int)want);
                std::fflush(stdout);
                std::abort();
            }
        }
    }
}

inline void supObsGroup(const GroupEnv& env, const Dynamics& dyn, double wLo, double wHi) {
    const std::vector<const Obj*>* lists[5] = {&env.near, &env.ports, &env.pads, &env.orbs, &env.slps};
    const double margin[5] = {40.0, 60.0, 40.0, 50.0, 60.0};
    SupObsStat& S = g_supObsStat;
    std::vector<const Obj*> done;
    for (int li = 0; li < 5; ++li)
        for (const Obj* oc : *lists[li]) {
            if (!oc || !oc->dynObj || std::find(done.begin(), done.end(), oc) != done.end()) continue;
            double sx, sy, spx, spy;
            if (!g_trigLive.valueAt(oc->uid, sx, sy, spx, spy)) continue;
            if (sy < 0.0 && std::fabs(oc->cy + oc->hh) < 0.02) continue;
            done.push_back(oc);
            ++S.placed;
            if (sx < wLo - margin[li] || sx > wHi + margin[li]) { ++S.outWin; ++S.outWinBy[li]; }
            const std::ptrdiff_t i = dyn.objs.empty() ? -1 : (oc - &dyn.objs[0]);
            if (i < 0 || (size_t)i >= dyn.objs.size() || (size_t)i >= dyn.samples.size() || dyn.samples[(size_t)i].empty()) { ++S.noRow; continue; }
            const DynSample& r0 = dyn.samples[(size_t)i][0];
            const double dw = std::fabs(oc->hw - (double)r0.hw), dh = std::fabs(oc->hh - (double)r0.hh);
            float qx = 1.f, qy = 1.f;
            const bool scaled = g_trigLive.scaleAt(oc->uid, qx, qy) && (std::fabs(qx - 1.f) > 1e-6f || std::fabs(qy - 1.f) > 1e-6f);
            if (dw <= 1e-3 && dh <= 1e-3) { ++S.sizeLoad; if (scaled) ++S.scaledButLoad; continue; }
            ++S.sizeDiff;
            if (std::max(dw, dh) > S.maxDiff) { S.maxDiff = std::max(dw, dh); S.maxDiffUid = oc->uid; }
            if (!scaled) { ++S.sizeDiffUnscaled; continue; }
            ++S.sizeDiffScaled;
            if (std::fabs(oc->hw - (double)r0.hw * qx) <= 1e-3 && std::fabs(oc->hh - (double)r0.hh * qy) <= 1e-3) ++S.sizeScaledMatch;
        }
}

inline const char* layerProfHeader() {
    return "groups\tparents\tdup_leaders\tdup_followers\tsetup\tstep\tdedupe\tcap\tgc\tmem\trest\ts_autotrig\ts_groupkeys\ts_rottrig\ts_preprest\tp_seek\tp_apply\tp_near\tp_windows\tp_touch\tp_veto"
           "\tkid_thread\tstep_wall\tsupply\tsh_group\tsh_prekey\tsh_stepnow\tsh_copyfeed\tsh_table\tsh_step\tsh_rest\tsh_endlayer\tsh_drop";
}
inline int layerProfTotals(double* o) {
    int n = 0;
    o[n++] = (double)g_ppGroups; o[n++] = (double)g_ppParents; o[n++] = (double)g_dupBatchLeaders; o[n++] = (double)g_dupBatchFollowers;
    for (int i = 0; i < 7; ++i) o[n++] = g_ppMain[i] * 1e3;
    for (int i = 0; i < 10; ++i) o[n++] = g_ppSub[i] * 1e3;
    o[n++] = (double)g_ppKidNs.load(std::memory_order_relaxed) * 1e-6; o[n++] = (double)g_ppStepNs * 1e-6; o[n++] = (double)g_ppSupplyNs * 1e-6;
    o[n++] = g_trigLive.grpTotalMs; o[n++] = g_trigLive.grpPre; o[n++] = g_trigLive.grpStepNow;
    o[n++] = g_trigLive.nowCopyMs; o[n++] = g_trigLive.nowFillMs; o[n++] = g_trigLive.nowStepMs; o[n++] = g_trigLive.nowTailMs;
    o[n++] = g_trigLive.grpEndLayerMs; o[n++] = g_trigLive.grpClearMs;
    return n;
}
inline void rolloutGroupShadow(long long t, float dx, const State& s, double x) {
    if (g_trigLive.supplyOn()) {

        double wxw = std::nan("");
        if ((int)s.frame & 1) { double X = 0.0, Y = 0.0; fromFrame((int)s.frame, 0.0, (double)s.y, X, Y); wxw = X; }
        g_trigLive.gin = TrigLive::GroupIn{}; g_trigLive.gin.camTouch = camTouchOf(s) != 0; g_trigLive.gin.evg = s.evgate; g_trigLive.gin.btn = s.trigBtn & (uint32_t)s.trig.word(0);
        g_trigLive.group(t, dx, s.trig.word(0), (int)s.frame, (int)s.rev, 0, 0, x, s.fireB, s.frame == 0 ? (double)s.y : std::nan(""), wxw);
    }
}
inline void rolloutPlaceShadow(const GroupEnv& env, int gframe, int grev) {
    if (g_trigLive.supplyOn()) supplyPlaceMovers(env, gframe, grev);
}
inline const std::vector<int>& tpEventsAt(long long t) { return g_trigLive.tpFiresAt(t); }
inline bool tpEventsSupplyOn() { return g_trigLive.supplyOn(); }
inline bool pcSpawnUidOf(int uid) { return g_trigLive.base && g_trigLive.base->isPcSpawn(uid); }
inline bool tpEventsModelled(int uid) { return g_trigLive.base && g_trigLive.base->modelled(uid); }
inline bool supBoxPlace(int uid, double& x, double& y, bool& on) {
    if (!g_trigLive.supplyOn()) return false;
    double px, py;
    if (!g_trigLive.valueAt(uid, x, y, px, py)) return false;
    bool o = true;
    on = g_trigLive.onAt(uid, o) ? o : true;
    return true;
}
inline const bool g_tpEventsHooksInstalled = [] { g_tpEventsHook = &tpEventsAt; g_tpEventsSupplyOnHook = &tpEventsSupplyOn; g_pcSpawnUidHook = &pcSpawnUidOf; g_tpEventsModelledHook = &tpEventsModelled; g_supBoxPlaceHook = &supBoxPlace; return true; }();
inline const std::vector<int>& gravEventsAt(long long t) { return g_trigLive.gravFiresAt(t); }

inline std::shared_ptr<const std::vector<int>> areaYHazards() {
    static std::mutex mu; static long long gen = -1; static std::shared_ptr<const std::vector<int>> v;
    std::lock_guard<std::mutex> lk(mu);
    if (g_trigLive.curSh() && (gen != g_trigLive.supGen || !v)) {
        auto nv = std::make_shared<std::vector<int>>();
        for (const int uid : g_trigLive.supplyUids) {
            const auto it = g_shBase.idx.find(uid);
            if (it == g_shBase.idx.end() || g_shBase.objs[(size_t)it->second].type != 2) continue;
            if (g_trigLive.areaYAreaOf(uid) >= 0) nv->push_back(uid);
        }
        v = nv; gen = g_trigLive.supGen;
    }
    return v ? v : std::make_shared<const std::vector<int>>();
}
inline void supplyHitsOf(double x0, double x1, SupHits& out) {
    if (!g_trigLive.supplyOn()) return;
    g_trigLive.supplyHits(x0, x1, out);

    if (g_shadowAreaYUid != -1) {
        const auto ayH = areaYHazards();
        for (const int uid : *ayH) {
            if (g_shadowAreaYUid != -2 && uid != g_shadowAreaYUid) continue;
            double bx = 0, by = 0, cxA = 0; const gdtrig::AreaDef* d = nullptr;
            if (!g_trigLive.areaYAt(uid, bx, by, cxA, d)) continue;
            bool have = false;
            for (const auto& h : out) if (h.first == uid) { have = true; break; }
            const double reach = 2.0 * std::fabs(d->moveDist);

            if (!have && !(bx + reach < x0 || bx - reach > x1)) out.emplace_back(uid, std::min(std::max(0.5 * (x0 + x1), bx - reach), bx + reach));
        }
    }
}
inline const bool g_rolloutSupplyHooksInstalled = [] { g_rolloutGroupHook = &rolloutGroupShadow; g_rolloutPlaceHook = &rolloutPlaceShadow; g_supplyHitsHook = &supplyHitsOf; g_gravEventsHook = &gravEventsAt; return true; }();

struct DupObs {
    enum { kParts = 7 };
    enum { kKeyParts = 6 };
    struct Row { uint64_t dup, ctx; long long parents; uint64_t part[kParts]; uint64_t kp[kKeyParts]; };
    std::vector<Row> rows;
    long long keyDiff[kKeyParts] = {}, repeatsNoOldInput = 0;
    long long t = -1, groups = 0, dupKeys = 0, pairKeys = 0, repeats = 0, repeatParents = 0, differ = 0, parentsAll = 0, noShadow = 0;
    long long partDiff[kParts] = {}, differShown = 0;
    static std::FILE* file() { static std::FILE* const f = [] { const char* e = std::getenv("DUPOBS_OUT"); return (e && *e) ? std::fopen(e, "a") : nullptr; }(); return f; }
    static bool on() { return file() != nullptr; }
    void flush() {
        if (rows.empty()) return;
        std::unordered_map<uint64_t, size_t> sp;
        std::unordered_map<uint64_t, size_t> sd;
        long long rep = 0, repPar = 0, dif = 0, par = 0;
        for (size_t ri = 0; ri < rows.size(); ++ri) {
            const Row& r = rows[ri];
            par += r.parents;
            const uint64_t pk = gdtrig::Hash2::mixA(r.dup, r.ctx);
            const auto di = sd.find(r.dup);
            const auto pi = sp.find(pk);
            if (pi != sp.end()) {
                ++rep; repPar += r.parents;
                bool oldSame = true;
                for (int k = 0; k < kKeyParts; ++k) if (r.kp[k] != rows[pi->second].kp[k]) { ++keyDiff[k]; if (k <= 2) oldSame = false; }
                if (oldSame) ++repeatsNoOldInput;
            }
            else if (di != sd.end()) {
                ++dif;
                unsigned mask = 0;
                for (int k = 0; k < kParts; ++k) if (r.part[k] != rows[di->second].part[k]) { ++partDiff[k]; mask |= 1u << k; }
                if (differShown++ < 40) std::fprintf(file(), "# differ t=%lld parts=%02x parents=%lld (first group's %lld)\n", t, mask, r.parents, rows[di->second].parents);
            }
            if (pi == sp.end()) sp.emplace(pk, ri);
            if (di == sd.end()) sd.emplace(r.dup, ri);
        }
        std::fprintf(file(), "%lld %zu %zu %zu %lld %lld %lld\n", t, rows.size(), sd.size(), sp.size(), rep, repPar, dif);
        groups += (long long)rows.size(); dupKeys += (long long)sd.size(); pairKeys += (long long)sp.size(); repeats += rep; repeatParents += repPar; differ += dif; parentsAll += par;
        rows.clear();
    }
    uint64_t kpNow[kKeyParts] = {};
    void keyParts(const TouchMask& gtrig, int gFire, const uint16_t* gFireB, float lockAt, uint64_t xcS, uint64_t fireS, int xc) {
        gdtrig::Hash2 a, b;
        for (int k = 0; k < (kTouchBits + 63) / 64; ++k) a.add(gtrig.word(k));
        b.add((uint64_t)(uint32_t)gFire); for (int i = 0; i < kTouchBits; ++i) if (gtrig.test(i)) b.add((uint64_t)gFireB[i]);
        uint32_t lb; std::memcpy(&lb, &lockAt, 4);
        kpNow[0] = a.a; kpNow[1] = b.a; kpNow[2] = lb; kpNow[3] = xcS; kpNow[4] = fireS; kpNow[5] = (uint64_t)(uint32_t)xc;
    }
    void group(const GroupEnv& env, int gframe, int grev, float gdx, double wLo, double wHi, long long tt, size_t parents) {
        if (tt != t) { flush(); t = tt; }
        if (!g_trigLive.supplyOn() || !g_trigLive.curSh()) { ++noShadow; return; }
        gdtrig::Hash2 d;
        d.addH(g_trigLive.curSh()->contentHash()); d.addH(g_trigLive.curSh()->trackHash());
        d.addD(env.x); d.addD(wLo); d.addD(wHi); d.addF(gdx); d.add((uint64_t)(uint32_t)gframe | ((uint64_t)(uint32_t)grev << 32));
        gdtrig::Hash2 pc[kParts];
        pc[0].addD(env.x); pc[0].addD(env.xPrev); pc[0].addF(env.dxF);
        const std::vector<const Obj*>* lists[7] = {&env.near, &env.ports, &env.pads, &env.orbs, &env.slps, &env.spds, &env.nearSolid};
        for (const auto* lp : lists) {
            pc[1].add(0x4c00 + (uint64_t)lp->size());
            for (const Obj* o : *lp) {
                pc[1].add((uint64_t)(uintptr_t)o);
                if (!o || !o->dynObj) continue;
                gdtrig::Hash2& c = pc[2];
                c.addD(o->cx); c.addD(o->cy); c.addD(o->hw); c.addD(o->hh); c.addD(o->radius); c.addD(o->rot); c.addD(o->sy0); c.addD(o->sy1); c.addD(o->ohw); c.addD(o->ohh); c.addD(o->rc); c.addD(o->rs);
                c.addD(o->gcx); c.addD(o->gcy); c.addD(o->bhw); c.addD(o->bhh); c.addD(o->bc); c.addD(o->bs); c.addD(o->dcx); c.addD(o->dcy); c.addD(o->dhh); c.addF(o->pcy); c.addF2(o->sclX, o->sclY); c.addF2(o->sclPX, o->sclPY);
                c.add((uint64_t)o->oriented | ((uint64_t)o->obbOk << 8) | ((uint64_t)o->hasGc << 16) | ((uint64_t)o->rotTurned << 24) | ((uint64_t)o->recOn << 32) | ((uint64_t)o->onPrev << 40) | ((uint64_t)o->onNew << 48) | ((uint64_t)o->slope << 56));
            }
        }
        pc[3].add(0x4d00 + (uint64_t)env.trigs.size());
        for (const auto& tb : env.trigs) { pc[3].add((uint64_t)(uintptr_t)tb.first); for (int k = 0; k < (kTouchBits + 63) / 64; ++k) pc[3].add(tb.second.word(k)); }
        pc[4].add(0x4e00 + (uint64_t)env.coinLive.size()); pc[4].add(0x4f00 + (uint64_t)env.fol.size());
        pc[5].add(0x5000 + (uint64_t)g_autoTrig.size()); for (const AutoTrig& a : g_autoTrig) pc[5].add((uint64_t)(uint32_t)a.fireT);
        pc[6].add(0x5100); for (int u : g_trigLive.tpFiresAt(tt)) pc[6].add((uint64_t)(uint32_t)u);
        pc[6].add(0x5200); for (int u : g_trigLive.gravFiresAt(tt)) pc[6].add((uint64_t)(uint32_t)u);
        Row row{};
        gdtrig::Hash2 c;
        for (int k = 0; k < kParts; ++k) { row.part[k] = pc[k].a ^ (pc[k].b * 0x9e3779b97f4a7c15ULL); c.add(row.part[k]); }
        row.dup = d.a ^ (d.b * 0x9e3779b97f4a7c15ULL); row.ctx = c.a ^ (c.b * 0x9e3779b97f4a7c15ULL); row.parents = (long long)parents;
        for (int k = 0; k < kKeyParts; ++k) row.kp[k] = kpNow[k];
        rows.push_back(row);
    }
    ~DupObs() {
        if (!on()) return;
        flush();
        std::fprintf(file(), "# total: groups %lld (parents %lld), distinct dup %lld, distinct (dup, ctx) %lld, repeats %lld (parents %lld), same dup with another ctx %lld, groups without a shadow timeline %lld\n",
                     groups, parentsAll, dupKeys, pairKeys, repeats, repeatParents, differ, noShadow);
        std::fprintf(file(), "# the parts that differed in those: x %lld, objects %lld, placement %lld, touch boxes %lld, coin / follow sizes %lld, auto fire ticks %lld, shadow events %lld\n",
                     partDiff[0], partDiff[1], partDiff[2], partDiff[3], partDiff[4], partDiff[5], partDiff[6]);
        std::fprintf(file(), "# what told a repeat from the first group with its (dup, ctx): touch mask %lld, fire ticks %lld, lock offset %lld, own-crossing signature %lld, fire signature %lld, x part %lld; repeats with the first group's mask, fire ticks and lock offset %lld\n",
                     keyDiff[0], keyDiff[1], keyDiff[2], keyDiff[3], keyDiff[4], keyDiff[5], repeatsNoOldInput);
        std::fflush(file());
    }
};
inline DupObs g_dupObs;

struct CoinCountReq {
    int item;
    int need;
    int coinIdx;
};

struct CoinOnGate {
    int coinIdx;

    std::vector<std::pair<TouchMask, double>> ons;
};

struct Slots { int hi = -1; int lo = -1; };

struct CellMap {
    std::vector<uint64_t> keys;
    std::vector<Slots> vals;
    std::vector<uint32_t> touched;
    size_t mask = 0;
    void ensure(size_t want) {
        size_t n = 1024;
        while (n < want * 4) n <<= 1;
        if (n <= keys.size()) return;
        keys.assign(n, 0);
        vals.assign(n, Slots{});
        mask = n - 1;
    }
    void clear() {
        for (uint32_t i : touched) keys[i] = 0;
        touched.clear();
    }

    size_t size() const { return touched.size(); }
    size_t bucket_count() const { return keys.size(); }
    Slots& at(uint64_t k) {
        size_t i = (size_t)(k * 0x9E3779B97F4A7C15ull) & mask;
        for (;;) {
            if (keys[i] == k) return vals[i];
            if (keys[i] == 0) {
                keys[i] = k;
                vals[i] = Slots{};
                touched.push_back((uint32_t)i);
                return vals[i];
            }
            i = (i + 1) & mask;
        }
    }
};

struct KeyRec {
    uint64_t key;
    uint32_t aOrd;
    uint32_t bOrd;
    uint32_t hiIdx, loIdx;
    float hiVy, loVy;
    uint8_t bWasHi;
};
struct ShardMap {
    std::vector<uint64_t> keys;
    std::vector<uint32_t> vals;
    std::vector<uint32_t> touched;
    std::vector<KeyRec> recs;
    uint32_t goalOrd = kNone;
    uint16_t goalTight = 0xffff;
    size_t mask = 0;
    void ensure(size_t want) {
        size_t n = 1024;
        while (n < want * 4) n <<= 1;
        if (n <= keys.size()) return;
        keys.assign(n, 0);
        vals.assign(n, kNone);
        mask = n - 1;
    }
    void clear() {
        for (uint32_t i : touched) keys[i] = 0;
        touched.clear();
        recs.clear();
        goalOrd = kNone;
        goalTight = 0xffff;
    }

    void grow() {
        const size_t n = keys.size() ? keys.size() * 2 : 1024;
        std::vector<uint64_t> ok;
        ok.swap(keys);
        std::vector<uint32_t> ov;
        ov.swap(vals);
        keys.assign(n, 0);
        vals.assign(n, (uint32_t)kNone);
        mask = n - 1;
        touched.clear();
        for (size_t i = 0; i < ok.size(); ++i) {
            if (!ok[i]) continue;
            size_t j = (size_t)(ok[i] * 0x9E3779B97F4A7C15ull) & mask;
            while (keys[j]) j = (j + 1) & mask;
            keys[j] = ok[i];
            vals[j] = ov[i];
            touched.push_back((uint32_t)j);
        }
    }
    uint32_t& at(uint64_t k) {
        if ((touched.size() + 1) * 4 > keys.size()) grow();
        size_t i = (size_t)(k * 0x9E3779B97F4A7C15ull) & mask;
        for (;;) {
            if (keys[i] == k) return vals[i];
            if (keys[i] == 0) {
                keys[i] = k;
                vals[i] = kNone;
                touched.push_back((uint32_t)i);
                return vals[i];
            }
            i = (i + 1) & mask;
        }
    }
};

struct Child {
    State s{};
    uint64_t key = 0;
    uint8_t dead = 0;
    uint8_t deadKind = 0;
    uint8_t valid = 0;
    const char* why = "";
    const Obj* obj = nullptr;
    int rotUid = -1;
    int8_t rotF0 = -1, rotNf = -1;
};

struct PlanEdge {
    long long press;
    int level;
};

inline int g_planPrevHeld = -1;

inline long long g_needSizeT = -1;
inline int g_needSizeMini = 0;

inline double g_needSpeedX = -1.0;
inline int g_needSpeedCode = 0;
inline bool g_needSpeedNot = false;

inline double g_needGmodX = -1.0;
inline double g_needGmodVal = 1.0;
inline bool g_needGmodNot = false;
inline int planPrevHeld(const State& init) {
    return g_planPrevHeld >= 0 ? g_planPrevHeld : (int)init.held;
}

inline std::vector<PlanEdge> planEdges(const std::vector<uint8_t>& lvl,
                                       const std::vector<uint8_t>& modeAt, long long t0,
                                       int prevHeld, uint8_t initMode) {
    std::vector<PlanEdge> out;
    int prev = prevHeld;
    for (size_t i = 0; i < lvl.size(); ++i) {
        if (lvl[i] == prev) continue;
        const long long effect = t0 + (long long)i + 1;
        auto latOf = [](uint8_t m) { return (m == 1 || m == 3) ? 2 : 1; };
        auto modeAtTick = [&](long long j) -> uint8_t {
            if (j < 0) return initMode;
            if ((size_t)j >= modeAt.size()) return modeAt.empty() ? initMode : modeAt.back();
            return modeAt[(size_t)j];
        };

        const int lat0 = latOf(modeAtTick((long long)i - 1));
        const int lat = latOf(modeAtTick((long long)i - lat0));
        out.push_back(PlanEdge{effect - lat, (int)lvl[i]});
        prev = lvl[i];
    }
    return out;
}

inline std::atomic<long long> g_ladderBestT{-1};
inline std::atomic<bool> g_ladderStop{false};

struct MovRingBox { double x0, x1, y0, y1; bool anywhere; };
struct MovRingBoxes {
    const void* dyn = nullptr; size_t n = 0; const void* rows0 = nullptr; uint64_t gen = 0; std::vector<MovRingBox> box; size_t anywhere = 0;

    static constexpr double kCell = 64.0;
    static constexpr size_t kWideCells = 64;
    double gridHalf = 0.0, gx0 = 0.0;
    std::vector<std::vector<uint32_t>> cell;
    std::vector<uint32_t> wide;
    bool gridOn = false;
    void buildGrid(double hmax) {
        gridHalf = hmax; gridOn = false; cell.clear(); wide.clear();
        if (box.empty() || !(hmax >= 0.0) || !std::isfinite(hmax)) return;
        double lo = 0.0, hi = 0.0; bool any = false;
        for (const MovRingBox& b : box) {
            if (!std::isfinite(b.x0) || !std::isfinite(b.x1)) continue;
            if (!any) { lo = b.x0 - hmax; hi = b.x1 + hmax; any = true; }
            else { lo = std::min(lo, b.x0 - hmax); hi = std::max(hi, b.x1 + hmax); }
        }
        if (!any) return;
        gx0 = lo;
        const double span = (hi - lo) / kCell;
        if (!(span >= 0.0) || span > 4.0e6) return;
        cell.assign((size_t)span + 2, {});
        for (uint32_t i = 0; i < (uint32_t)box.size(); ++i) {
            const MovRingBox& b = box[i];
            if (!std::isfinite(b.x0) || !std::isfinite(b.x1)) { wide.push_back(i); continue; }
            const long long c0 = (long long)std::floor((b.x0 - hmax - gx0) / kCell), c1 = (long long)std::floor((b.x1 + hmax - gx0) / kCell);
            if (c1 < c0 || (size_t)(c1 - c0) >= kWideCells || c0 < 0 || (size_t)c1 >= cell.size()) { wide.push_back(i); continue; }
            for (long long c = c0; c <= c1; ++c) cell[(size_t)c].push_back(i);
        }
        gridOn = true;
    }
    static bool hit(const MovRingBox& b, double x, double y, double half) { return x >= b.x0 - half && x <= b.x1 + half && y >= b.y0 - half && y <= b.y1 + half; }

    bool anyIn(double x, double y, double half) const {
        if (!gridOn || !(half <= gridHalf) || !std::isfinite(x)) {
            for (const MovRingBox& b : box) if (hit(b, x, y, half)) return true;
            return false;
        }
        for (const uint32_t i : wide) if (hit(box[i], x, y, half)) return true;
        const double cf = std::floor((x - gx0) / kCell);
        if (cf < 0.0 || cf >= (double)cell.size()) return false;
        for (const uint32_t i : cell[(size_t)cf]) if (hit(box[i], x, y, half)) return true;
        return false;
    }
};
inline std::mutex g_movRingMu;
inline std::vector<std::unique_ptr<MovRingBoxes>> g_movRings;
inline const MovRingBoxes& heldRingBoxesOf(const Dynamics& D) {
    std::lock_guard<std::mutex> lk(g_movRingMu);
    const void* rows0 = D.samples.empty() ? nullptr : (const void*)D.samples[0].rows().data();
    if (!g_movRings.empty() && g_movRings.front()->gen != g_shCallGen) g_movRings.clear();
    for (const auto& p : g_movRings) if (p->dyn == &D && p->n == D.objs.size() && p->rows0 == rows0) return *p;
    auto m = std::make_unique<MovRingBoxes>();
    m->dyn = &D; m->n = D.objs.size(); m->rows0 = rows0; m->gen = g_shCallGen;
    for (size_t i = 0; i < D.objs.size() && i < D.bucket.size(); ++i) {
        if (D.bucket[i] != Dynamics::ORB) continue;
        const Obj& o = D.objs[i];
        MovRingBox b{(double)o.cx - o.hw, (double)o.cx + o.hw, (double)o.cy - o.hh, (double)o.cy + o.hh, false};
        const bool rows = i < D.samples.size() && !D.samples[i].rows().empty();
        if (rows)
            for (const DynSample& r : D.samples[i].rows()) {
                b.x0 = std::min(b.x0, (double)r.cx - r.hw); b.x1 = std::max(b.x1, (double)r.cx + r.hw);
                b.y0 = std::min(b.y0, (double)r.cy - r.hh); b.y1 = std::max(b.y1, (double)r.cy + r.hh);
            }
        else { b.anywhere = true; ++m->anywhere; }
        m->box.push_back(b);
    }
    m->buildGrid(std::max({kWaveHalf, kWaveHalfMini, kSpiderHalf, kSpiderHalfMini, kMiniHalf, kCubeHalf}));
    std::printf("heldring: %zu moving ring(s) (%zu without rows) for the held-jump test\n", m->box.size(), m->anywhere);
    g_movRings.push_back(std::move(m));
    return *g_movRings.back();
}

template <class C>
struct CurrentRules {
    double goalX;
    bool coinOn;
    uint32_t coinAll;
    const C& c;

    bool reached(const State& s) const {
        return s.frame == 0 && (double)s.xAbs >= goalX
               && (!coinOn || s.coins == (uint8_t)coinAll);
    }

    bool prefer(uint16_t cand, uint16_t held) const { return roomierRoute(cand, held); }

    double score(const State& s) const {
        return (coinOn ? 1e7 * popCount32((uint32_t)s.coins) : 0.0) + progressOf(s).x;
    }

    const State& pick(const std::vector<State>& v) const {
        size_t best = 0;
        if (coinOn) {
            int most = -1;
            for (size_t i = 0; i < v.size(); ++i) {
                const int c = popCount32((uint32_t)v[i].coins);
                if (c > most) { most = c; best = i; }
            }
        }
        return v[best];
    }

    bool bandClass() const { return coinOn; }

    uint64_t winCell(const State& s) const {
        auto& L = c.L;
        auto& coinPruneOk = c.coinPruneOk;
        if (!coinOn || g_coinWinY <= 0.0 || s.frame != 0) return 0;
        for (size_t ci = 0; ci < L.coins.size() && ci < 8; ++ci) {
            if (!coinPruneOk[ci] || ((s.coins >> ci) & 1u)) continue;
            const double cx = L.coins[ci].cx;
            if ((double)s.xAbs < cx - g_coinWinLen || (double)s.xAbs > cx + L.coins[ci].hw)
                continue;
            const int64_t yb = (int64_t)std::floor((double)s.y / g_coinWinY);
            const int64_t vb = (int64_t)std::floor((double)s.vy / g_coinWinVy);
            return (((uint64_t)(ci + 1) << 40) ^ ((uint64_t)(yb & 0xfffff) << 16)
                    ^ (uint64_t)(vb & 0xffff)) * 0xBF58476D1CE4E5B9ull;
        }
        return 0;
    }

    bool rejoinOk(const State* rjS) const {
        auto& tapGive = c.tapGive;
        auto& tapGateBits = c.tapGateBits;
        auto& gatedMask = c.gatedMask;
        const bool rjWindow = rjS && (rjS->taps & 0x80) && !(rjS->taps & 0x40)
                              && !(rjS->trig & tapGateBits);
        const bool rjOwed = rjS && gatedMask && (rjS->trig & tapGateBits)
                            && (rjS->coins & gatedMask) != gatedMask;
        return !coinOn || !tapGive.bit || !(rjWindow || rjOwed);
    }

    uint64_t keyBits(const State& s) const { return coinKeyBits(s); }

    uint64_t classBits(const State& s) const { return (uint64_t)s.coins << 40; }

    void init(State& s) const {
        if (!coinOn) return;
        s.coins = (uint8_t)((uint32_t)g_coinMaskSeed & coinAll);
        if (s.coins)
            std::printf("coins: starting with 0x%x already collected\n", (unsigned)s.coins);
        const uint8_t skip = (uint8_t)((uint32_t)g_coinSkip & coinAll);
        if (skip) {
            s.coins |= skip;
            std::printf("coins: 0x%x not a goal this run (--coinskip)\n", (unsigned)skip);
        }
    }

    bool needsAfterStep() const { return coinOn; }

    void afterStep(const State& s, Child& kid, int input, const StepCtx& K, int gframe, long long t,
                   bool& dead) const {
        static const std::vector<CoinLive> kNoCoins;
        const std::vector<CoinLive>& coinLive = K.coins ? *K.coins : kNoCoins;
        auto& L = c.L;
        auto& passedOn = c.passedOn;
        auto& tapGive = c.tapGive;
        auto& tapGateBits = c.tapGateBits;
        auto& gatedMask = c.gatedMask;
        auto& tapMissX = c.tapMissX;
        auto& tapMissY = c.tapMissY;
        auto& coinGate = c.coinGate;
        auto& tapSole = c.tapSole;
        auto& coinEnable = c.coinEnable;
        auto& coinReq = c.coinReq;
        auto& coinPruneOk = c.coinPruneOk;

        if (coinOn && !dead && kid.s.frame == gframe) {
            const double ph =
                hazardHalfFor(kid.s.mode, kid.s.mini != 0);
            const double px = (double)kid.s.xAbs, py = (double)kid.s.y;

            for (const CoinLive& lc : coinLive) {
                const uint8_t bit = (uint8_t)(1u << lc.bit);
                if (kid.s.coins & bit) continue;

                if (g_coinDbgT >= 0 && gframe == 0 && px > g_coinProbeMaxX)
                    g_coinProbeMaxX = px;
                if (g_coinDbgT >= 0 && gframe == 0
                    && std::fabs(px - lc.cx) <= lc.hw + ph) {
                    ++g_coinSeen[lc.bit];
                    const double dy = std::fabs(py - lc.cy);
                    double& best = g_coinNearDy[lc.bit];
                    if (best < 0.0 || dy < best) {
                        best = dy;
                        g_coinNearX[lc.bit] = px;
                        g_coinNearY[lc.bit] = py;
                        g_coinNearT[lc.bit] = (long long)t;
                    }
                }

                const double mx = std::min(kCoinMargin, (lc.hw + ph) * 0.25);
                const double my = std::min(kCoinMargin, (lc.hh + ph) * 0.25);
                if (std::fabs(px - lc.cx) <= lc.hw + ph - mx
                    && std::fabs(py - lc.cy) <= lc.hh + ph - my) {

                    if (g_coinDbgT >= 0 && !g_coinSaid[lc.bit]) {
                        g_coinSaid[lc.bit] = 1;

                        std::printf("coincollect: t=%lld coin=%d player=(%.3f,%.3f)"
                                    " vy=%.4f mode=%d mini=%d frame=%d"
                                    " live=(%.3f,%.3f) |dx|=%.3f |dy|=%.3f"
                                    " bound=(%.3f,%.3f)\n",
                                    (long long)t, lc.bit, px, py,
                                    (double)kid.s.vy, (int)kid.s.mode,
                                    (int)kid.s.mini, gframe, lc.cx, lc.cy,
                                    std::fabs(px - lc.cx), std::fabs(py - lc.cy),
                                    lc.hw + ph - mx, lc.hh + ph - my);
                    }
                    kid.s.coins |= bit;
                }
            }

            if (!dead && gatedMask
                && ((kid.s.trig & tapGateBits) || (kid.s.taps & 0x40))) {
                double wx = 0.0, wy = 0.0;
                fromFrame(gframe, (double)kid.s.xAbs, (double)kid.s.y, wx, wy);
                for (size_t ci = 0; ci < L.coins.size(); ++ci) {
                    if (!((gatedMask >> ci) & 1) || (kid.s.coins & (uint8_t)(1u << ci)))
                        continue;
                    if (passedOn(kid.s, gframe, tapGive.closeChan, wx, wy,
                                 tapMissX[ci], tapMissY[ci])) {
                        dead = true;
                        break;
                    }
                }
            }

            for (size_t gi = 0; gframe == 0 && gi < coinGate.size(); ++gi) {
                const CoinOnGate& G = coinGate[gi];
                if (kid.s.coins & (uint8_t)(1u << G.coinIdx)) continue;
                bool liveNow = false;
                for (const CoinLive& lc : coinLive)
                    if (lc.bit == G.coinIdx) { liveNow = true; break; }
                if (liveNow) continue;
                bool canStill = false;
                for (const auto& on : G.ons)
                    if ((kid.s.trig & on.first) || px <= on.second) {
                        canStill = true;
                        break;
                    }
                if (!canStill) { dead = true; break; }
            }

            if (!dead && tapSole && (kid.s.taps & 0x40)
                && !(kid.s.trig & tapGateBits))
                for (size_t ci = 0; ci < L.coins.size(); ++ci) {
                    if (!coinEnable[ci] || (coinEnable[ci] & ~tapGateBits)) continue;
                    if (kid.s.coins & (uint8_t)(1u << ci)) continue;
                    dead = true;
                    break;
                }

            for (size_t ri = 0; gframe == 0 && ri < coinReq.size(); ++ri) {
                const CoinCountReq& R = coinReq[ri];
                if (kid.s.coins & (uint8_t)(1u << R.coinIdx)) continue;
                int have = 0, ahead = 0;
                for (const auto& ib : g_itemBase)
                    if (ib.first == R.item) have += ib.second;
                for (size_t ii = 0; ii < g_collect.size() && ii < 16; ++ii) {
                    if (g_collect[ii].item != R.item) continue;
                    if (kid.s.items & (uint16_t)(1u << ii)) ++have;
                    else if (g_collect[ii].cx > px) ++ahead;
                }
                if (have + ahead < R.need) { dead = true; break; }
            }

            for (size_t ci = 0; !dead && gframe == 0 && ci < L.coins.size(); ++ci) {
                if (!coinPruneOk[ci]) continue;
                if (kid.s.coins & (uint8_t)(1u << ci)) continue;
                const Obj& oc = L.coins[ci];

                if (px > oc.cx + oc.hw + ph) { dead = true; break; }
            }
        }
    }
};

struct SearchResult {
    enum Kind : uint8_t { Solved, Partial, NoPlan, Declined };
    Kind kind = NoPlan;
    long long t = -1;
    double x = -1.0;
    State goal{};
    bool deterministic = true;

    std::vector<uint8_t> inputs;

    std::vector<State> lastLayer;
};

struct LayerWork {
    std::vector<State> cur, nxt;
    CellMap seen;
    std::vector<ShardMap> shards;
    std::vector<uint64_t> kidKeys;

    std::vector<uint8_t> kidFlag;

    std::vector<uint8_t> evKind;
    std::vector<uint32_t> evRec;
    std::vector<Child> kids;
    std::vector<ClearSample> clearKids;
    std::vector<size_t> gidx;
    std::vector<uint8_t> kidMoot;

    size_t gcNext = g_gcNodes > 0 ? g_gcNodes : (size_t)-1;
    long long nBornPrev = 0, nDiedPrev = 0;
    size_t prevAlive = 0;

    explicit LayerWork(const State& root) { cur.push_back(root); }
};

struct SearchArena {
    std::vector<Node> arena;
    std::vector<uint8_t> arenaMode;
    std::vector<uint8_t> arenaLossy;
    explicit SearchArena(bool checkWanted, bool lossyWanted = false) {
        arena.push_back(Node{0});
        if (checkWanted) arenaMode.push_back(0);
        if (lossyWanted) arenaLossy.push_back(0);
    }
};

inline void lossyStatPrint() {
    if (!g_lossyStat) return;
    std::printf("lossystat: firstCapT=%lld lastCapT=%lld capLayers=%lld", g_lossy.firstCapT, g_lossy.lastCapT, g_lossy.capLayers);
    const std::vector<LossyStat::Row>& v = g_lossy.tail;
    if (!v.empty()) {
        const size_t n = v.size();
        for (size_t back : {(size_t)0, (size_t)9, (size_t)49, (size_t)99, (size_t)255}) {
            if (back >= n) break;
            const LossyStat::Row& r = v[n - 1 - back];
            std::printf(" end-%zu(t=%lld alive=%zu lossy=%zu pre=%zu)", back, r.t, r.alive, r.lossy, r.pre);
        }

        for (size_t w : {(size_t)10, (size_t)50, (size_t)255}) {
            const size_t m = std::min(w, n);
            size_t thinned = 0;
            double ratio = 0.0;
            for (size_t k = 0; k < m; ++k) {
                const LossyStat::Row& r = v[n - 1 - k];
                if (r.pre > r.alive) ++thinned;
                ratio += r.alive ? (double)r.pre / (double)r.alive : 1.0;
            }
            std::printf(" win%zu(thinned=%zu/%zu pre/alive=%.2f)", w, thinned, m, ratio / (double)m);
        }
    }
    std::printf("\n");
}

inline void planFromArena(const std::vector<Node>& arena, const State& goal,
                          std::vector<uint8_t>& inputs) {
    inputs.clear();
    for (uint32_t i = goal.parent; i != 0; i = arena[i].parent()) inputs.push_back(arena[i].action());
    std::reverse(inputs.begin(), inputs.end());
}

inline const std::vector<Node>* g_probeArena = nullptr;

struct ProbeArenaScope { const std::vector<Node>* prev; explicit ProbeArenaScope(const std::vector<Node>* a) : prev(g_probeArena) { g_probeArena = a; } ~ProbeArenaScope() { g_probeArena = prev; } };
inline void probeDumpLineage(const State& s, int input, long long t, int why, int uid) {
    static const char* path = std::getenv("GD07_LINEAGE_LOG");
    static std::mutex mu; static int nDump = 0; static std::set<long long> bucket;
    if (!path || !g_probeArena) return;
    std::lock_guard<std::mutex> lk(mu);
    if (nDump >= 60 || !bucket.insert(t / 40 + (long long)why * 100000000LL).second) return;
    std::vector<uint8_t> in;
    const bool inSearch = g_probeArena->size() > s.parent && g_probeArena->size() > 1;
    if (inSearch) for (uint32_t i = s.parent; i != 0 && i < g_probeArena->size(); i = (*g_probeArena)[i].parent()) in.push_back((*g_probeArena)[i].action());
    std::reverse(in.begin(), in.end()); in.push_back((uint8_t)input);
    const long long t0 = t - (long long)(in.size() - 1);
    if (std::FILE* f = std::fopen(path, "a")) {
        std::fprintf(f, "# dump %d t %lld t0 %lld mode %d frame %d x %.3f y %.3f why %d uid %d n %zu parent %u arena %zu\n", nDump, t, t0, (int)s.mode, (int)s.frame, (double)s.xAbs, (double)s.y, why, uid, in.size(), (unsigned)s.parent, g_probeArena->size());
        uint8_t prev = 0;
        for (size_t k = 0; k < in.size(); ++k) { if (in[k] != prev) { std::fprintf(f, "input=%lld,%d\n", t0 + (long long)k, (int)in[k]); prev = in[k]; } }
        std::fprintf(f, "# end %d\n", nDump); std::fclose(f);
    }
    ++nDump;
}

struct AutoFireState {
    int fireT = -1;
    double fireX = 0.0;
    int fireSpreadT = 0;
    double lockLastX = 0.0;
};

struct LayerWorldRange { uint32_t a0, a1; uint64_t key; };
struct LadderPrefixSnap {
    long long T = -1;
    std::vector<State> cur;
    TrigLive::SavedLayer tl;
    std::vector<LayerWorldRange> wr;
    std::vector<uint64_t> objRefs;
    gdcol::SlDiffRun sl;
    gdcol::SlDiffRun sl2;
    size_t arenaSize = 0, arenaModeSize = 0;
    size_t gcNext = 0;
    long long nBornPrev = 0, nDiedPrev = 0;
    size_t prevAlive = 0;
    long long bestT = 0;
    double bestX = 0;
    State goalState{};
    State bestAnyS{};
    double bestAnyX = -1e18;
    long long bestAnyT = -1;
    bool haveAny = false;
    State physS{};
    long long physT = -1;
    bool havePhys = false;
    long long lyPhysPrev = 0, lyPrunePrev = 0;
    bool solved = false;
    size_t maxAlive = 0;
    long long capDropped = 0, capHits = 0, cellCuts = 0, cellSpared = 0, cellTwinsKept = 0;
    SearchCensus census;
    TwinStats twin;
    long long workStates = 0;
    std::vector<AutoFireState> autoFire;
    std::vector<RotTrig> rotTrig;
    std::vector<std::vector<double>> carry;
    std::vector<uint8_t> carryOn;
    long long gfireGroups = 0, gfireSpread = 0, gfireSum = 0;
    int gfireMax = 0;
    int groupXSplitMax = 0;
    long long rjJoinT = -1;
    uint32_t rjOldNode = 0xffffffffu;
    size_t layerXSize = 0;

    size_t bytes() const {
        size_t n = sizeof(*this) + cur.capacity() * sizeof(State) + objRefs.capacity() * sizeof(uint64_t) + sl.bytes() + sl2.bytes()
                   + autoFire.capacity() * sizeof(AutoFireState) + rotTrig.capacity() * sizeof(RotTrig)
                   + carry.capacity() * sizeof(std::vector<double>) + carryOn.capacity()
                   + g_trigLive.savedBytes(tl) + wr.capacity() * sizeof(LayerWorldRange);
        for (const std::vector<double>& c : carry) n += c.capacity() * sizeof(double);
        return n;
    }
};
struct LadderPrefixCache {
    bool active = false;
    long long t0 = -1;
    std::vector<double> layerX;
    std::vector<LadderPrefixSnap> snaps;
    std::vector<Node> arena;
    std::vector<uint8_t> arenaMode;
    bool usable = false;
    int resume = -1;
    long long resumedFrom = -1;

    size_t maxMiB = 1024;
    bool capSaid = false;
};
inline LadderPrefixCache g_lpc;
inline int g_ladderPrefixEvery = 64;
inline size_t g_ladderPrefixMaxSnaps = 64;

template <class E, class Rules>
inline int searchLayers(E& e, const Rules& rules, SearchResult& out) {
    auto& t0 = e.in.t0;
    auto& dbgLayers = e.in.dbgLayers;
    auto& init = e.in.init;
    auto& horizon = e.in.horizon;
    auto& planCut = e.in.planCut;
    auto& goalX = e.in.goalX;
    auto& tEnd = e.in.tEnd;
    LayerWork work(init);
    auto& cur = work.cur;
    auto& nxt = work.nxt;

    std::vector<uint32_t> rideNodes;
    const bool lossyOn = g_lossyStat;
    SearchArena store(e.in.checkWanted, lossyOn);
    auto& arena = store.arena; ProbeArenaScope probeScope(&store.arena);
    auto& checkWanted = e.in.checkWanted;
    auto& arenaMode = store.arenaMode;
    auto& arenaLossy = store.arenaLossy;

    using WorldRange = LayerWorldRange;
    std::vector<WorldRange> wrPrev, wrCur;
    long long wrT = -2;

    size_t wrA0 = 0; bool wrOpen = false; uint64_t wrOpenKey = 0;
    auto wrClose = [&]() {
        if (wrOpen && arena.size() > wrA0) wrCur.push_back(WorldRange{(uint32_t)wrA0, (uint32_t)arena.size(), wrOpenKey});
        wrOpen = false;
    };
    g_lossy = LossyStat{};
    auto& seen = work.seen;
    auto& shards = work.shards;
    auto& kidKeys = work.kidKeys;
    auto& kidFlag = work.kidFlag;
    auto& evKind = work.evKind;
    auto& evRec = work.evRec;
    auto& model = e.in.model;
    auto& kids = work.kids;
    auto& clearKids = work.clearKids;
    auto& gidx = work.gidx;
    auto& kParallelMin = e.in.kParallelMin;
    auto& pool = e.in.pool;
    auto& bestT = e.outcome.bestT;
    auto& bestX = e.outcome.bestX;
    auto& goalState = e.outcome.goalState;
    auto& solved = e.outcome.solved;
    auto& maxAlive = e.outcome.maxAlive;
    auto& capDropped = e.outcome.capDropped;
    auto& capHits = e.outcome.capHits;
    auto& cellCuts = e.outcome.cellCuts;
    auto& cellSpared = e.outcome.cellSpared;
    auto& cellTwinsKept = e.outcome.cellTwinsKept;
    auto& census = e.outcome.census;
    auto& twin = e.outcome.twin;
    auto& kidMoot = work.kidMoot;
    auto& gcNext = work.gcNext;
    auto& nBornPrev = work.nBornPrev;
    auto& nDiedPrev = work.nDiedPrev;
    auto& prevAlive = work.prevAlive;
    auto& curDxF = e.in.curDxF;
    auto& ppMark = e.in.ppMark;
    if (g_layerProf.on()) g_layerProf.beginSearch(layerProfHeader());
    if (g_stateCross) stateCrossPrepare();

    const bool lpOn = g_lpc.active && !checkWanted && !g_refWatch && g_searchCensus == 0
                      && g_bandPath.empty() && !lossyOn;
    long long tStart = t0 + 1;
    g_lpc.resumedFrom = -1;
    const long long lpWork0 = g_outcome.workStates;
    if (lpOn && g_lpc.usable && g_lpc.t0 == t0 && g_lpc.resume >= 0
        && (size_t)g_lpc.resume < g_lpc.snaps.size()
        && g_lpc.snaps[(size_t)g_lpc.resume].autoFire.size() == g_autoTrig.size()) {
        LadderPrefixSnap S = g_lpc.snaps[(size_t)g_lpc.resume];
        cur = S.cur;
        for (size_t i = 0; i < cur.size(); ++i) {
            const uint64_t* r = &S.objRefs[i * 12];
            State& s = cur[i];
            s.snapObj = model.decodeObj(r[0]);
            s.usedOrb = model.decodeObj(r[1]);
            s.snapObj2 = model.decodeObj(r[2]);
            s.usedOrb2 = model.decodeObj(r[3]);
            for (int k = 0; k < 4; ++k) s.usedPad[k] = model.decodeObj(r[4 + k]);
            for (int k = 0; k < 4; ++k) s.usedPad2[k] = model.decodeObj(r[8 + k]);

            gdcol::ShadowLite b;
            s.slRef = (gdcol::g_slStore && S.sl.get(i, b) && (b.flags & gdcol::kSlValid)) ? gdcol::g_slStore->put(b) : 0;

            s.slRef2 = (gdcol::g_slStore && S.sl2.get(i, b) && (b.flags & gdcol::kSlValid)) ? gdcol::g_slStore->put(b) : 0;
        }
        g_lpc.arena.resize(S.arenaSize);
        arena.swap(g_lpc.arena);
        g_lpc.arenaMode.resize(S.arenaModeSize);
        arenaMode.swap(g_lpc.arenaMode);
        if (S.tl.have) {
            g_trigLive.restoreLayer(S.tl);
            wrPrev.clear(); wrCur = S.wr; wrT = S.T; wrOpen = false;
        }
        work.gcNext = S.gcNext;
        nBornPrev = S.nBornPrev;
        nDiedPrev = S.nDiedPrev;
        prevAlive = S.prevAlive;
        bestT = S.bestT;
        bestX = S.bestX;
        goalState = S.goalState;
        solved = S.solved;
        maxAlive = S.maxAlive;
        capDropped = S.capDropped;
        capHits = S.capHits;
        cellCuts = S.cellCuts;
        cellSpared = S.cellSpared;
        cellTwinsKept = S.cellTwinsKept;
        census = S.census;
        twin = S.twin;
        g_outcome.workStates = lpWork0 + S.workStates;
        for (size_t i = 0; i < g_autoTrig.size(); ++i) {
            AutoTrig& A = g_autoTrig[i];
            const AutoFireState& F = S.autoFire[i];
            A.fireT = F.fireT;
            A.fireX = F.fireX;
            A.fireSpreadT = F.fireSpreadT;
            A.lockLastX = F.lockLastX;
        }
        g_rotTrig = S.rotTrig;
        for (int f = 0; f < 4; ++f)
            if (S.carryOn[(size_t)f]) model.loadWorld(f, S.carry[(size_t)f], S.T);
        g_gfireGroups = S.gfireGroups;
        g_gfireSpread = S.gfireSpread;
        g_gfireSum = S.gfireSum;
        g_gfireMax = S.gfireMax;
        g_groupXSplitMax = S.groupXSplitMax;
        g_rjJoinT = S.rjJoinT;
        g_rjOldNode = S.rjOldNode;
        g_lpc.layerX.resize(S.layerXSize);
        g_lpc.snaps.resize((size_t)g_lpc.resume + 1);
        tStart = S.T + 1;
        g_lpc.resumedFrom = S.T;
        std::printf("ladderprefix: attempt resumes after t=%lld (%lld layers not searched again)\n",
                    S.T, S.T - t0);
    } else if (lpOn) {
        g_lpc.layerX.clear();
        g_lpc.snaps.clear();
    }
    g_lpc.usable = false;
    g_lpc.arena.clear();
    g_lpc.arenaMode.clear();
    g_lpc.t0 = t0;
    bool lpBound = capHits > 0;

    State bestAnyS{};
    double bestAnyX = -1e18;
    long long bestAnyT = -1;
    bool haveAny = false;
    State physS{};
    long long physT = -1;
    bool havePhys = false;
    long long lyPhysPrev = 0, lyPrunePrev = 0;
    if (g_partialPhys && g_lpc.resumedFrom >= 0 && g_lpc.resume >= 0 && (size_t)g_lpc.resume < g_lpc.snaps.size()) {
        const LadderPrefixSnap& R = g_lpc.snaps[(size_t)g_lpc.resume];
        physS = R.physS; physT = R.physT; havePhys = R.havePhys; lyPhysPrev = R.lyPhysPrev; lyPrunePrev = R.lyPrunePrev;
    }

    if (g_partialByX && g_lpc.resumedFrom >= 0 && g_lpc.resume >= 0 && (size_t)g_lpc.resume < g_lpc.snaps.size()) {
        const LadderPrefixSnap& R = g_lpc.snaps[(size_t)g_lpc.resume];
        bestAnyS = R.bestAnyS; bestAnyX = R.bestAnyX; bestAnyT = R.bestAnyT; haveAny = R.haveAny;
    }
    for (long long t = tStart; t <= tEnd && !solved; ++t) {
        if (lpOn) g_lpc.layerX.push_back(bestX);
        ppMark(6);
        static const long long kMemLayers = std::getenv("DP_MEMSTAGE_LAYERS") ? std::atoll(std::getenv("DP_MEMSTAGE_LAYERS")) : 40;
        g_memMarkWin = g_memMark && t - tStart < kMemLayers;
        if (g_memMark && g_pageDedup && t - tStart < kMemLayers && (t - tStart) % 4 == 3) { char pb[160]; std::snprintf(pb, sizeof pb, "pagededup t=%lld layers=%lld layerEnd: seen=%lld replaced=%lld; at the step: seen=%lld replaced=%lld; ms(layerEnd)=%.1f", t, g_trigLive.pdLayers, g_trigLive.pdSeen, g_trigLive.pdRep, g_trigLive.pdStepSeen.load(), g_trigLive.pdStepRep.load(), g_trigLive.pdMs); g_memMark(pb); }
        if (g_memMark && t - tStart < kMemLayers && (t - tStart) % 4 == 3) {
            double pdf, och, mnp, psm, fdf[8] = {}; size_t ns; g_trigLive.pageDiag(pdf, och, mnp, ns, 16, &psm, fdf);
            { char cb[420]; g_trigLive.memCensus(cb, sizeof cb); g_memMark(cb); }
            char pb[420]; std::snprintf(pb, sizeof pb, "pagediag t=%lld lines=%zu pairs=%zu pagesHeld/line=%.1f pagesNotShared/pair=%.1f objsDiffer/pair=%.1f minPages/pair=%.1f of %zu pages; objs differing per pair in: areaStamp %.0f lastTrig %.0f areaScale %.0f ownScale %.0f areaMove %.0f blind %.0f anyByte %.0f", t, g_trigLive.cur.size(), ns, psm, pdf, och, mnp, g_trigLive.init.pageCount(), fdf[0], fdf[1], fdf[2], fdf[3], fdf[4], fdf[5], fdf[6]); g_memMark(pb);
        }
        if (g_memMark && t - tStart < kMemLayers) { char mb[200]; std::snprintf(mb, sizeof mb, "search layer t=%lld alive=%zu groups-so-far=%lld shadow-lines cur=%zu prev=%zu batchViews=%zu objCount=%zu sizeof(ObjState)=%zu shadowEst=%zuMiB", t, cur.size(), g_ppGroups, g_trigLive.cur.size(), g_trigLive.prev.size(), g_trigLive.batchViews.size(), (size_t)g_trigLive.objCount, sizeof(gdtrig::ObjState), g_trigLive.shadowBytesEstimate() >> 20); g_memMark(mb); }
        if (g_layerProf.f) { double lpT[LayerProf::kMax]; const int lpN = layerProfTotals(lpT); g_layerProf.top(t, bestX, cur.size(), lpT, lpN); }
        nxt.clear();

        if (g_refWatch && g_refLostAt < 0) {
            if (t == t0 + 1) {

                g_refParent = cur.empty() ? -1 : 0;
            }
            if (g_refParent < 0 && t == t0 + 1) {

                std::printf("refwatch: the reference is not in the FIRST "
                            "frontier (t=%lld) -- wrong trace or wrong anchor, "
                            "not a search result\n", t - 1);
                g_refWatch = false;
            }
            if (t == t0 + 1)
                std::printf("refwatch: armed rows=%zu t0=%lld parent=%d "
                            "frontier=%zu\n",
                            g_refRows.size(), t0, g_refParent, cur.size());
            for (int a = 0; a < 2; ++a) {
                g_refKidFate[a] = -1;
                g_refKidWhy[a] = "";
                g_refKidKey[a] = 0;
            }
        }

        if (g_phaseProf) g_ppSubLast = std::chrono::steady_clock::now();

        model.fireAutoTriggers(cur, t);
        if (g_stateCross) stateCrossSyncFire();
        ppStretch(0);
        ppSubMark(0);

        struct GKey : GroupKey {
            uint16_t xc;
            bool operator==(const GKey& o) const {
                return GroupKey::operator==(o) && xc == o.xc;
            }
        };
        const bool sigOld = g_groupFire || g_stateCross;
        const double lockFrom = (gdev::g_lockXKey && g_trigLive.on) ? g_trigLive.lockXFrom() : std::numeric_limits<double>::infinity();

        const auto evOrderSig = [&](const State& s) -> uint64_t { return (s.evKey && gdev::g_evOrderBreak != 2 ? gdtrig::wkMix(0x4556474fULL, g_trigLive.evOrderDigest(s.evgate, t)) : 0) ^ (tapKeyBits(s) ? gdtrig::wkMix(0x54415347ULL, tapKeyBits(s)) : 0); };
        std::vector<uint64_t> curSig((sigOld || gdev::evChainOn() || lockFrom < std::numeric_limits<double>::infinity()) ? cur.size() : 0);
        for (size_t i = 0; i < curSig.size(); ++i)
            curSig[i] = (sigOld ? (groupFireSig(cur[i], t) ^ (g_stateCross ? xcSig(cur[i], t) : 0)) : 0) ^ (gdev::g_evOrderKey ? evOrderSig(cur[i]) : evSig(cur[i])) ^ btnSig(cur[i]);
        if (gdcol::g_keyObs && !curSig.empty()) {
            std::unordered_set<uint64_t> with, without; long long nb = 0;
            for (size_t i = 0; i < cur.size(); ++i) {
                const uint64_t b = btnSig(cur[i]), tw = gdtrig::wkMix(0x1ULL, cur[i].trig.word(0));
                if (b) ++nb;
                with.insert(tw ^ curSig[i]); without.insert(tw ^ curSig[i] ^ b);
            }
            ++g_btnObsLayers; g_btnObsStates += (long long)cur.size(); g_btnObsWith += nb; g_btnObsExtra += (long long)with.size() - (long long)without.size();
            if (with.size() != without.size()) ++g_btnObsLayersSplit;
        }
        const bool crossPend = gdev::g_crossPendKey && g_trigLive.crossOn();
        std::vector<uint8_t> pendOwn(crossPend ? cur.size() : 0, 0);
        if (crossPend) {
            if (curSig.empty()) curSig.assign(cur.size(), 0);
            for (size_t i = 0; i < cur.size(); ++i)
                if ((int)cur[i].frame == 0 && !cur[i].rev) { const uint64_t ps = crossPendSig(g_trigLive.crossCount(crossPendBefore(cur[i])), g_trigLive.crossCount((double)cur[i].xAbs)); curSig[i] ^= ps; pendOwn[i] = ps != 0; }
        }
        std::vector<uint8_t> lockOwn(lockFrom < std::numeric_limits<double>::infinity() ? cur.size() : 0, 0);
        for (size_t i = 0; i < lockOwn.size(); ++i) {
            const uint64_t ls = lockXSig((float)cur[i].xAbs, cur[i].dx > 0.f ? cur[i].dx : curDxF, lockFrom);
            if (!ls) continue;
            if (gdev::g_lockXKeyParts & 1) curSig[i] ^= ls;
            lockOwn[i] = (gdev::g_lockXKeyParts & 2) ? 1 : 0;
        }
        auto sigOf = [&](size_t i) -> uint64_t { return curSig.empty() ? 0 : curSig[i]; };

        std::vector<uint16_t> curXc;

        bool xsplitHere = cur.size() > 1;
        for (size_t i = 0; xsplitHere && i < cur.size(); ++i)
            if (model.progress(cur[i]).frame != 0 || model.progress(cur[i]).rev != 0) xsplitHere = false;
        if (xsplitHere) {
            curXc.assign(cur.size(), 0);
            std::vector<GKey> bases;
            std::vector<std::vector<size_t>> members;
            for (size_t i = 0; i < cur.size(); ++i) {
                const State& s = cur[i];
                const GKey b{model.groupKey(s, curDxF, sigOf(i)), 0};
                const size_t j = (size_t)(std::find(bases.begin(), bases.end(), b) - bases.begin());
                if (j == bases.size()) {
                    bases.push_back(b);
                    members.emplace_back();
                }
                members[j].push_back(i);
            }
            bool split = false;
            for (size_t j = 0; j < members.size(); ++j) {
                std::vector<size_t>& m = members[j];
                const double gap = 2.0 * kGroupWinMargin + std::fabs((double)bases[j].dx);
                std::sort(m.begin(), m.end(), [&](size_t a, size_t b) {
                    const double xa = model.progress(cur[a]).x, xb = model.progress(cur[b]).x;
                    return xa < xb || (xa == xb && a < b);
                });
                uint16_t c = 0;
                for (size_t k = 1; k < m.size(); ++k) {
                    if (model.progress(cur[m[k]]).x - model.progress(cur[m[k - 1]]).x > gap
                        && c < 0xFFFF)
                        ++c;
                    curXc[m[k]] = c;
                }
                if (c > 0) split = true;
                if ((int)c + 1 > g_groupXSplitMax) g_groupXSplitMax = (int)c + 1;
            }
            if (split) ++g_groupXSplitLayers;
        }

        struct XcPart { uint16_t part; uint32_t q0, q1; };
        std::vector<XcPart> xcTab;
        bool crossHere = g_trigLive.crossOn() && !cur.empty();
        for (size_t i = 0; crossHere && i < cur.size(); ++i)
            if ((int)cur[i].frame != 0 || cur[i].rev) crossHere = false;
        if (crossHere) {
            const bool had = !curXc.empty();
            if (!had) curXc.assign(cur.size(), 0);
            for (size_t i = 0; i < cur.size(); ++i) {
                const State& s = cur[i];
                const double x0 = (double)s.xAbs, x1 = x0 + (double)((s.dx > 0.f) ? s.dx : curDxF);
                const XcPart p{had ? curXc[i] : (uint16_t)0, g_trigLive.crossCount(x0), g_trigLive.crossCount(x1)};
                size_t j = 0;
                for (; j < xcTab.size(); ++j) if (xcTab[j].part == p.part && xcTab[j].q0 == p.q0 && xcTab[j].q1 == p.q1) break;
                if (j == xcTab.size()) {
                    if (xcTab.size() >= 0xFFFF) { j = 0; }
                    else xcTab.push_back(p);
                }
                curXc[i] = (uint16_t)j;
            }
        }
        auto xcOf = [&](size_t i) -> uint16_t { return curXc.empty() ? 0 : curXc[i]; };
        std::vector<GKey> groupDx;
        std::vector<uint32_t> groupOf(cur.size());
        std::vector<size_t> groupFirst;
        for (size_t i = 0; i < cur.size(); ++i) {
            const State& s = cur[i];
            const GKey k{model.groupKey(s, curDxF, sigOf(i)), xcOf(i)};
            const size_t j = (size_t)(std::find(groupDx.begin(), groupDx.end(), k) - groupDx.begin());
            if (j == groupDx.size()) {
                groupDx.push_back(k);
                groupFirst.push_back(i);
            }
            groupOf[i] = (uint32_t)j;
        }
        if (g_groupCensus && !cur.empty()) {
            static constexpr int kN = 11;
            static const char* const nm[kN] = {"dx", "touch mask", "frame", "rev", "camTouch", "xc (x part + crossing counts)", "sig: fire (groupFireSig)", "sig: statecross (xcSig)", "sig: events (evSig)", "sig: crossPend", "sig: lockX"};
            static struct Acc { long long layers = 0, states = 0, groups = 0, ones = 0, fullMiss = 0, more[kN] = {}, distinct[kN] = {};
                void print() const { std::printf("groupcensus: layers %lld, states %lld, groups %lld (of one state %lld; the census's own full count differs on %lld layers); more groups made by each part (groups - groups without it) [distinct values of the part summed]:", layers, states, groups, ones, fullMiss);
                    for (int k = 0; k < kN; ++k) std::printf(" %s %lld [%lld];", nm[k], more[k], distinct[k]); std::printf("\n"); std::fflush(stdout); }
                ~Acc() { if (layers) print(); } } acc;
            std::vector<std::array<uint64_t, kN>> v(cur.size());
            for (size_t i = 0; i < cur.size(); ++i) {
                const State& s = cur[i];
                const GroupKey g = model.groupKey(s, curDxF, 0);
                uint32_t dxb; std::memcpy(&dxb, &g.dx, 4);
                uint64_t tm = 0; for (int q = 0; q < (kTouchBits + 63) / 64; ++q) tm = TrigLive::crossMix(tm, g.trig.word(q));
                const uint64_t fire = sigOld ? groupFireSig(s, t) : 0, xs = (sigOld && g_stateCross) ? xcSig(s, t) : 0, ev = evSig(s);
                uint64_t pend = 0; if (crossPend && (int)s.frame == 0 && !s.rev) pend = crossPendSig(g_trigLive.crossCount(crossPendBefore(s)), g_trigLive.crossCount((double)s.xAbs));
                uint64_t lk = 0; if (!lockOwn.empty() && (gdev::g_lockXKeyParts & 1)) lk = lockXSig((float)s.xAbs, s.dx > 0.f ? s.dx : curDxF, lockFrom);
                v[i] = {dxb, tm, g.frame, g.rev, g.camTouch, xcOf(i), fire, xs, ev, pend, lk};
            }
            const auto count = [&](int skip) { std::unordered_set<uint64_t> u; for (const auto& a2 : v) { uint64_t h = 0x9e3779b97f4a7c15ULL; for (int k = 0; k < kN; ++k) if (k != skip) h = TrigLive::crossMix(h, a2[(size_t)k] + (uint64_t)k * 0x100000001b3ULL); u.insert(h); } return (long long)u.size(); };
            const long long full = count(-1);
            ++acc.layers; acc.states += (long long)cur.size(); acc.groups += (long long)groupDx.size(); acc.fullMiss += full != (long long)groupDx.size();
            { std::vector<int> sz(groupDx.size(), 0); for (size_t i = 0; i < cur.size(); ++i) ++sz[groupOf[i]]; for (int z : sz) acc.ones += z == 1; }
            for (int k = 0; k < kN; ++k) { acc.more[k] += full - count(k); std::unordered_set<uint64_t> d; for (const auto& a2 : v) d.insert(a2[(size_t)k]); acc.distinct[k] += (long long)d.size(); }
            if ((acc.layers % 1000) == 0) acc.print();
        }
        std::vector<uint64_t> ownEvg;
        if (gdev::g_evCanonCheck) { ownEvg.reserve(cur.size()); for (const State& s : cur) ownEvg.push_back(s.evgate); }
        if ((gdev::g_evCanon || gdev::g_evOrderKey) && gdev::evChainOn())
            for (size_t i = 0; i < cur.size(); ++i) cur[i].evgate = cur[groupFirst[groupOf[i]]].evgate;

        wrClose();
        if (wrT != (long long)t) {
            if (wrT == (long long)t - 1) wrPrev.swap(wrCur); else wrPrev.clear();
            wrCur.clear();
            wrT = (long long)t;
        }
        std::vector<TrigLive::GroupIn> gIn(groupDx.size());
        ppStretch(1);
        std::vector<int> gPart(groupDx.size(), 0);
        std::vector<uint64_t> gStore(groupDx.size(), 0);
        if (g_trigLive.on) {
            for (size_t j = 0; j < groupDx.size(); ++j) {
                const GKey& gk = groupDx[j];
                TrigLive::GroupIn& in = gIn[j];
                gPart[j] = crossHere ? (int)xcTab[gk.xc].part : (int)gk.xc;
                if (crossHere) { in.cross = true; in.cross0 = xcTab[gk.xc].q0; in.cross1 = xcTab[gk.xc].q1; }
                in.btn = cur[groupFirst[j]].trigBtn & (uint32_t)cur[groupFirst[j]].trig.word(0);
                in.evg = cur[groupFirst[j]].evgate;
                in.own = (!lockOwn.empty() && lockOwn[groupFirst[j]] != 0) || crossPend;
                in.camTouch = gk.camTouch != 0;
                const uint32_t node = cur[groupFirst[j]].parent;
                const auto wi = std::upper_bound(wrPrev.begin(), wrPrev.end(), node, [](uint32_t n, const WorldRange& r) { return n < r.a1; });
                if (wi != wrPrev.end() && node >= wi->a0) { in.hasWorld = true; in.world = wi->key; }
            }
            if (!ownEvg.empty()) g_trigLive.evcLockCensus(cur, groupOf, groupDx.size(), arena, (long long)t);
            if (!ownEvg.empty() && g_trigLive.crossOn()) {
                std::set<std::pair<uint32_t, uint64_t>> pairs;
                for (size_t i = 0; i < cur.size(); ++i) pairs.insert({groupOf[i], (int)cur[i].frame == 0 && !cur[i].rev ? crossPendSig(g_trigLive.crossCount(crossPendBefore(cur[i])), g_trigLive.crossCount((double)cur[i].xAbs)) : 0});
                g_trigLive.evcPendBase += (long long)groupDx.size(); g_trigLive.evcPendGroups += (long long)pairs.size();
            }
            if (!ownEvg.empty()) {
                std::unordered_set<uint64_t> seen;
                for (size_t i = 0; i < cur.size(); ++i) {
                    const uint32_t j = groupOf[i], node = cur[i].parent;
                    const auto wi = std::upper_bound(wrPrev.begin(), wrPrev.end(), node, [](uint32_t n, const WorldRange& r) { return n < r.a1; });
                    if (wi == wrPrev.end() || node < wi->a0) { ++g_trigLive.evcNoWorld; continue; }
                    uint64_t own = ownEvg[i], pk = cur[i].evKey; { std::lock_guard<std::mutex> lk(gdev::g_evOwnMu); const auto oc = gdev::g_evOwnChain.find(cur[i].evKey); if ((gdev::g_evCanon || gdev::g_evOrderKey) && oc != gdev::g_evOwnChain.end()) own = oc->second;  const auto op = gdev::g_evOwnParent.find(cur[i].evKey); if (op != gdev::g_evOwnParent.end()) pk = op->second; }
                    if (!seen.insert(gdev::evMix(gdev::evMix(gdev::evMix(j, own), wi->key), cur[i].evKey)).second) continue;
                    bool sat = false;
                    for (const gdtrig::TogTap& tp : gdtrig::g_togTable.taps) if (tp.chain && tp.slot >= 0 && cur[i].tapN[tp.slot] >= tp.cap) sat = true;
                    uint32_t edges = 0;
                    for (int k = 0; k < 8; ++k) edges += cur[i].tapN[k];
                    gIn[j].alts.push_back({own, wi->key, sat, edges, std::memcmp(cur[i].tapN, cur[groupFirst[j]].tapN, sizeof cur[i].tapN) != 0, cur[i].action != cur[groupFirst[j]].action, cur[i].evKey, pk});
                    std::memcpy(gIn[j].alts.back().tn, cur[i].tapN, sizeof cur[i].tapN); std::memcpy(gIn[j].alts.back().ta, cur[i].tapAge, sizeof cur[i].tapAge);
                }
            }

            for (size_t j = 0; crossHere && j < groupDx.size(); ++j) {
                if (gIn[j].cross0 == gIn[j].cross1) continue;
                for (size_t m = 0; m < groupDx.size() && !gIn[j].salt; ++m)
                    if (m != j && gIn[m].cross1 == gIn[j].cross1 && gPart[m] == gPart[j] && static_cast<const GroupKey&>(groupDx[m]) == static_cast<const GroupKey&>(groupDx[j])
                        && (gIn[m].cross0 == gIn[m].cross1 || m < j))
                        gIn[j].salt = true;
            }
            for (size_t j = 0; j < groupDx.size(); ++j) {
                const GKey& gk = groupDx[j];
                gStore[j] = TrigLive::storeKeyOf(TrigLive::keyOf(gk.dx, gk.trig.word(0), (int)gk.frame, (int)gk.rev, gk.fsig, gPart[j]), gIn[j]);
            }
        }

        if (g_layerProf.f) {
            auto distinct = [](std::vector<uint64_t>& v) { std::sort(v.begin(), v.end()); return (double)(std::unique(v.begin(), v.end()) - v.begin()); };
            std::vector<uint64_t> a, b, c, d, e2;
            for (const GKey& g : groupDx) {
                uint32_t dxb; std::memcpy(&dxb, &g.dx, 4); a.push_back(dxb);
                uint64_t tw = 0; for (int k = 0; k < (kTouchBits + 63) / 64; ++k) tw = tw * 0x9e3779b97f4a7c15ULL + g.trig.word(k); b.push_back(tw);
                c.push_back((uint64_t)(uint32_t)g.frame | ((uint64_t)(uint32_t)g.rev << 32)); d.push_back(g.fsig); e2.push_back(g.xc);
            }
            double* ex = g_layerProf.ex;
            ex[0] = (double)groupDx.size(); ex[1] = distinct(a); ex[2] = distinct(b); ex[3] = distinct(c); ex[4] = distinct(d); ex[5] = distinct(e2);
            std::vector<uint64_t> fs, xs;
            for (size_t i = 0; i < cur.size(); ++i) { if (g_groupFire) fs.push_back(groupFireSig(cur[i], t)); if (g_stateCross) xs.push_back(xcSig(cur[i], t)); }
            ex[6] = fs.empty() ? 0.0 : distinct(fs); ex[7] = xs.empty() ? 0.0 : distinct(xs);

            if (ex[6] >= 2.0) {
                const size_t nb = std::min<size_t>(g_touchMoveTicks.size(), (size_t)kTouchBits);
                std::string row;
                for (size_t b = 0; b < nb; ++b) {
                    const long long win = g_touchMoveTicks[b];
                    if (win <= 0) continue;
                    std::vector<uint64_t> tk;
                    double xEarly = 0.0, xLate = 0.0; long long tEarly = -1, tLate = -1;
                    for (size_t i = 0; i < cur.size(); ++i) if (cur[i].trig.test(b) && t - (long long)cur[i].fireB[b] < win) {
                        const long long f = (long long)cur[i].fireB[b];
                        tk.push_back((uint64_t)f);
                        if (tEarly < 0 || f < tEarly) { tEarly = f; xEarly = (double)cur[i].xAbs; }
                        if (f > tLate) { tLate = f; xLate = (double)cur[i].xAbs; }
                    }
                    if (tk.size() < 2) continue;
                    const size_t live = tk.size();
                    const double nd = distinct(tk);
                    if (nd < 2.0) continue;
                    char buf[200];
                    std::snprintf(buf, sizeof buf, "\tb%zu:uid%d:live%zu:n%.0f:lo%llu:hi%llu:win%lld:xe%.1f:xl%.1f", b, b < g_touch.size() ? g_touch[b].uid : -1, live, nd, (unsigned long long)tk.front(),
                                  (unsigned long long)*std::max_element(tk.begin(), tk.begin() + (std::ptrdiff_t)nd), win, xEarly, xLate);
                    row += buf;
                }
                if (!row.empty()) std::fprintf(g_layerProf.f, "#fs\t%lld\t%lld%s\n", g_layerProf.search, (long long)t, row.c_str());

                {
                    Dynamics& D0 = model.levelOf(0).dyn;
                    static std::unordered_map<int, size_t> uidAt; static long long uidAtSearch = -1;
                    if (uidAtSearch != g_layerProf.search) { uidAt.clear(); for (size_t i = 0; i < D0.objs.size(); ++i) uidAt.emplace(D0.objs[i].uid, i); uidAtSearch = g_layerProf.search; }
                    const double step = std::max(2.4, std::fabs((double)curDxF));
                    int cls[kTouchBits]; for (int& c : cls) c = -1;
                    std::string frow;
                    for (size_t b = 0; b < nb && b < g_touch.size(); ++b) {
                        const long long win = g_touchMoveTicks[b];
                        if (win <= 0) continue;
                        long long remain = -1;
                        for (size_t i = 0; i < cur.size(); ++i) if (cur[i].trig.test(b) && t - (long long)cur[i].fireB[b] < win) remain = std::max(remain, win - (t - (long long)cur[i].fireB[b]));
                        if (remain < 0) continue;
                        const TouchTrig& tb = g_touch[b];
                        const double farLo = bestX - 200.0, farHi = bestX + 200.0 + step * (double)remain;
                        int known = 0, far = 0, near = 0;
                        auto see = [&](int uid, double off) {
                            const auto it = uidAt.find(uid);
                            if (it == uidAt.end()) return;
                            const Obj& o = D0.objs[it->second];
                            const double e = std::max(o.hw, o.radius) + off;
                            ++known;
                            if (o.cx + e >= farLo && o.cx - e <= farHi) ++far;
                            if (o.cx + e >= bestX - 110.0 && o.cx - e <= bestX + 110.0) ++near;
                        };
                        for (const TrigCtl& c : tb.ctl) see(c.uid, std::fabs((double)c.dx));
                        for (const TouchTrig::TogEv& e : tb.togEv) see(e.uid, 0.0);
                        cls[b] = (!tb.trigTog.empty() || !tb.spawnsRoots.empty() || tb.countAct) ? 4 : near > 0 ? 3 : far > 0 ? 2 : known > 0 ? 1 : 0;
                        char buf[96]; std::snprintf(buf, sizeof buf, "\tb%zu:c%d:o%d:far%d:near%d", b, cls[b], known, far, near); frow += buf;
                    }
                    auto sigLess = [&](const State& s, int upTo) -> uint64_t {
                        uint64_t k = 0;
                        for (size_t b = 0; b < nb; ++b) {
                            if (!s.trig.test(b) || cls[b] <= upTo) continue;
                            const long long moving = g_touchMoveTicks[b];
                            if (moving <= 0 || t - (long long)s.fireB[b] >= moving) continue;
                            uint64_t h = ((uint64_t)(b + 1) << 32) ^ (uint64_t)s.fireB[b];
                            h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull; h = (h ^ (h >> 27)) * 0x94D049BB133111EBull; k ^= h ^ (h >> 31);
                        }
                        return k;
                    };
                    size_t gN[3] = {0, 0, 0}; bool turned = false;
                    const int upTo[3] = {1, 2, 9};
                    for (int v = 0; v < 3; ++v) {
                        std::vector<GKey> ks;
                        for (size_t i = 0; i < cur.size(); ++i) {
                            if (v == 0 && model.progress(cur[i]).frame != 0) turned = true;
                            const GKey k{model.groupKey(cur[i], curDxF, sigLess(cur[i], upTo[v]) ^ (g_stateCross ? xcSig(cur[i], t) : 0)), xcOf(i)};
                            if (std::find(ks.begin(), ks.end(), k) == ks.end()) ks.push_back(k);
                        }
                        gN[v] = ks.size();
                    }
                    std::fprintf(g_layerProf.f, "#fr\t%lld\t%lld\t%zu\t%zu\t%zu\t%zu\t%s%s\n", g_layerProf.search, (long long)t, groupDx.size(), gN[0], gN[1], gN[2], turned ? "f1" : "f0", frow.c_str());
                }
            }
        }

        if (g_worldTree.on && !cur.empty()) {
            std::unordered_map<uint64_t, long long> perWorld;
            std::unordered_set<uint64_t> pairs;
            std::unordered_map<uint64_t, std::unordered_set<size_t>> groupsOfWorld;
            for (size_t i = 0; i < cur.size(); ++i) {
                const GKey k{model.groupKey(cur[i], curDxF, sigOf(i)), xcOf(i)};
                const size_t j = (size_t)(std::find(groupDx.begin(), groupDx.end(), k) - groupDx.begin());
                const uint64_t wk = worldKeyOf(cur[i], false, true);
                ++perWorld[wk];
                pairs.insert(wk * 0x9E3779B97F4A7C15ull ^ (uint64_t)(j + 1) * 0xC2B2AE3D27D4EB4Full);
                groupsOfWorld[wk].insert(j);
            }
            auto& B = g_worldTree.b[(long long)t / 2000];
            ++B.layers; B.states += (long long)cur.size(); B.g += (long long)groupDx.size(); B.w += (long long)perWorld.size(); B.p += (long long)pairs.size();
            for (const auto& kv : perWorld) B.maxStatesPerWorld = std::max(B.maxStatesPerWorld, kv.second);
            for (const auto& kv : groupsOfWorld) B.maxGroupsPerWorld = std::max(B.maxGroupsPerWorld, (long long)kv.second.size());
        }

        uint32_t emitNode = 0;
        auto emit = [&](State s, const State& from, uint8_t action, uint64_t k) {
            auto finish = [&](State& stored) {
                arena.push_back(Node{from.parent | ((uint32_t)action << 31)});
                emitNode = (uint32_t)(arena.size() - 1);
                if (checkWanted) arenaMode.push_back(s.mode);
                if (lossyOn) { const uint8_t lf = arenaLossy[from.parent]; arenaLossy.push_back(lf); }
                s.parent = (uint32_t)(arena.size() - 1);
                s.action = action;
                stored = s;

                if (rules.reached(s) && (!solved || rules.prefer(s.tight, goalState.tight))) {
                    solved = true;
                    goalState = s;
                }
            };
            Slots& sl = seen.at(k);

            auto hsSig = [](const State& x) -> uint32_t {
                return (uint32_t)(x.gdHS & 3) | ((uint32_t)(x.gdAux & 6) << 1) | (x.dual ? ((uint32_t)(x.gdHS2 & 3) | ((uint32_t)((x.gdAux >> 4) & 6) << 1)) << 4 : 0u);
            };
            if (sl.hi < 0) {
                nxt.push_back(State{});
                sl.hi = sl.lo = (int)nxt.size() - 1;
                finish(nxt.back());
                if (g_hsMergeAudit) ++g_hsMergeStored;
            } else if (s.vy > nxt[(size_t)sl.hi].vy + 1e-9) {
                if (gdcol::g_keyObs && sl.hi != sl.lo) noteDroppedPrev(nxt[(size_t)sl.hi], s);
                if (g_hsMergeAudit && sl.hi != sl.lo) {
                    ++g_hsMergeReplaced;
                    const uint32_t gone = hsSig(nxt[(size_t)sl.hi]);
                    if (gone != hsSig(s) && gone != hsSig(nxt[(size_t)sl.lo])) ++g_hsMergeReplacedDistinct;
                }
                if (sl.hi == sl.lo) {
                    nxt.push_back(State{});
                    sl.hi = (int)nxt.size() - 1;
                }
                finish(nxt[(size_t)sl.hi]);
            } else if (s.vy < nxt[(size_t)sl.lo].vy - 1e-9) {
                if (gdcol::g_keyObs && sl.hi != sl.lo) noteDroppedPrev(nxt[(size_t)sl.lo], s);
                if (g_hsMergeAudit && sl.hi != sl.lo) {
                    ++g_hsMergeReplaced;
                    const uint32_t gone = hsSig(nxt[(size_t)sl.lo]);
                    if (gone != hsSig(s) && gone != hsSig(nxt[(size_t)sl.hi])) ++g_hsMergeReplacedDistinct;
                }
                if (sl.hi == sl.lo) {
                    nxt.push_back(State{});
                    sl.lo = (int)nxt.size() - 1;
                }
                finish(nxt[(size_t)sl.lo]);
            } else if (g_hsMergeAudit || gdcol::g_keyObs) {
                if (gdcol::g_keyObs) { noteDroppedPrev(s, nxt[(size_t)sl.hi]); if (sl.lo != sl.hi) noteDroppedPrev(s, nxt[(size_t)sl.lo]); }
                if (g_hsMergeAudit) {
                ++g_hsMergeDropped;
                const uint32_t me = hsSig(s);
                if (me != hsSig(nxt[(size_t)sl.hi]) && me != hsSig(nxt[(size_t)sl.lo])) ++g_hsMergeDroppedDistinct;
                }
            }
        };

        long long nBorn = 0, nDied = 0;
        long long lyPhys = 0, lyPrune = 0;

        auto notePhys = [&](const State& from, uint8_t kind) {
            if (kind == kDeathPrune) { ++lyPrune; return; }
            ++lyPhys;
            if (!havePhys || physT != t || from.xAbs > physS.xAbs) { physS = from; physT = t; havePhys = true; }
        };

        long long qfLost = 0, qfKeys = 0;
        auto qfoldAccount = [&](size_t before) {
            auto qs = [](const State& s) {
                return ((uint64_t)(uint32_t)s.rotSpent << 32) | ((uint64_t)s.rotChan << 16)
                       | (uint64_t)s.rotRev;
            };
            auto add = [](std::vector<uint64_t>& v, uint64_t q) {
                if (std::find(v.begin(), v.end(), q) == v.end()) v.push_back(q);
            };
            std::unordered_map<uint64_t, std::vector<uint64_t>> alive, kept;
            for (size_t i = 0; i < kids.size(); ++i)
                if (kidFlag[i] == 2) add(alive[kidKeys[i]], qs(kids[i].s));
            for (size_t j = before; j < nxt.size(); ++j)
                add(kept[modelKeyOf(nxt[j], (long long)t) ^ rules.keyBits(nxt[j])], qs(nxt[j]));
            for (const auto& [k, a] : alive) {
                const auto it = kept.find(k);
                long long lost = 0;
                for (uint64_t q : a)
                    if (it == kept.end()
                        || std::find(it->second.begin(), it->second.end(), q)
                               == it->second.end())
                        ++lost;
                if (lost) { qfLost += lost; ++qfKeys; }
            }
        };

        static const bool ffOn = std::getenv("FOLLOWFMERGE") != nullptr;
        long long ffAlive = 0, ffKeys = 0, ffMixed = 0, ffLost = 0, ffWMixed = 0, ffWLost = 0; double ffSpread = 0.0, ffWSpread = 0.0;
        auto followAccount = [&](size_t before) {
            auto fs = [](const State& s) {
                uint32_t a = 0, b = 0;
                if (s.followOk & 1) a = (uint32_t)followKeyBin(s, 0) + 1;
                if (s.followOk & 2) b = (uint32_t)followKeyBin(s, 1) + 1;
                return ((uint64_t)a << 32) | (uint64_t)b;
            };
            struct Cell { std::vector<uint64_t> v; float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f}; bool win = false; };
            std::unordered_map<uint64_t, Cell> alive;
            std::unordered_map<uint64_t, std::vector<uint64_t>> kept;
            for (size_t i = 0; i < kids.size(); ++i) {
                if (kidFlag[i] != 2 || !kids[i].s.followOk) continue;
                ++ffAlive;
                Cell& c = alive[kidKeys[i]];
                for (int sl = 0, own = -1; sl < 2; ++sl) if (followKeyWindow(kids[i].s, sl, own)) c.win = true;
                const uint64_t q = fs(kids[i].s);
                if (std::find(c.v.begin(), c.v.end(), q) == c.v.end()) c.v.push_back(q);
                for (int sl = 0; sl < 2; ++sl)
                    if (kids[i].s.followOk & (1u << sl)) { c.lo[sl] = std::min(c.lo[sl], kids[i].s.followF[sl]); c.hi[sl] = std::max(c.hi[sl], kids[i].s.followF[sl]); }
            }
            for (size_t j = before; j < nxt.size(); ++j) {
                if (!nxt[j].followOk) continue;
                std::vector<uint64_t>& v = kept[modelKeyOf(nxt[j], (long long)t) ^ rules.keyBits(nxt[j])];
                const uint64_t q = fs(nxt[j]);
                if (std::find(v.begin(), v.end(), q) == v.end()) v.push_back(q);
            }
            for (const auto& [k, c] : alive) {
                ++ffKeys;
                if (c.v.size() < 2) continue;
                ++ffMixed;
                if (c.win) ++ffWMixed;
                const auto it = kept.find(k);
                for (uint64_t q : c.v)
                    if (it == kept.end() || std::find(it->second.begin(), it->second.end(), q) == it->second.end()) { ++ffLost; if (c.win) ++ffWLost; }
                for (int sl = 0; sl < 2; ++sl)
                    if (c.hi[sl] >= c.lo[sl]) { ffSpread = std::max(ffSpread, (double)c.hi[sl] - (double)c.lo[sl]); if (c.win) ffWSpread = std::max(ffWSpread, (double)c.hi[sl] - (double)c.lo[sl]); }
            }
        };
        ppStretch(2);
        const bool qfHere = (g_qfoldLo >= 0 && t >= g_qfoldLo && t <= g_qfoldHi);
        ppSubMark(1);
        if (g_trigLive.take && g_trigLive.supplyOn()) {
            std::vector<uint64_t> aks; aks.reserve(groupDx.size());
            for (const auto& gk : groupDx) aks.push_back(TrigLive::keyOf(gk.dx, gk.trig.word(0), (int)gk.frame, (int)gk.rev, gk.fsig, gPart[(size_t)(&gk - groupDx.data())]));
            g_trigLive.announce((long long)t, aks, gIn);
        }
        ppStretch(3);

        struct DupG { bool live = false, buffered = false, readTicks = false; uint64_t ka = 0, kb = 0; TrigLive::View view; CamYGroup camY; std::vector<size_t> gidx; std::vector<Child> kids; std::vector<uint64_t> keys; std::vector<uint8_t> flags; };

        std::chrono::steady_clock::time_point ppDropT0;
        struct PpDropEnd { std::chrono::steady_clock::time_point* t0; ~PpDropEnd() { if (g_phaseProf) g_ppPreCopy[5] += std::chrono::duration<double>(std::chrono::steady_clock::now() - *t0).count(); } } ppDropEnd{&ppDropT0};
        std::vector<DupG> dupG;
        struct PpDropStart { std::chrono::steady_clock::time_point* t0; ~PpDropStart() { if (g_phaseProf) *t0 = std::chrono::steady_clock::now(); } } ppDropStart{&ppDropT0};
        std::unordered_map<uint64_t, std::vector<uint32_t>> dupByKey;
        struct GStat { double lo = 1e18, hi = -1e18; int fire = -1, fireMin = 0x7fffffff; uint16_t fb[kTouchBits] = {}; float lockOff = 1e30f, d2lo = 0.f, d2hi = 0.f; size_t rep = (size_t)-1; std::vector<size_t> members; };
        std::vector<GStat> gs;
        bool dupOneFrame = true;

        const bool dupHere = g_trigLive.on && g_trigLive.supplyOn() && groupDx.size() > 1 && !g_needTrig && !(dbgLayers > 0 && t - t0 <= dbgLayers) && !g_refWatch && !g_clearProbe
                             && !g_portAudit && !qfHere && g_searchCensus <= 0 && !g_placeObs.on && g_trigLive.checkEvery == 0 && !(g_rotWatchLo >= 0 && t >= g_rotWatchLo && t <= g_rotWatchHi)
                             && !DupObs::on();
        g_trigLive.shareSteps = dupHere;
        std::chrono::steady_clock::time_point ppPreLast;
        const auto ppPre = [&](int k) { if (!g_phaseProf) return; const auto n = std::chrono::steady_clock::now(); if (k >= 0) g_ppPre[k] += std::chrono::duration<double>(n - ppPreLast).count(); ppPreLast = n; };
        if (dupHere) {
            ++g_dupBatchLayers;
            ppPre(-1);

            gs.assign(groupDx.size(), GStat{});
            for (size_t ci = 0; ci < cur.size(); ++ci) {
                const State& s = cur[ci];
                GStat& G = gs[groupOf[ci]];
                if (G.rep == (size_t)-1) G.rep = ci;
                G.members.push_back(ci);
                G.lo = std::min(G.lo, (double)s.xAbs); G.hi = std::max(G.hi, (double)s.xAbs);
                G.fire = std::max(G.fire, (int)s.trigT); G.fireMin = std::min(G.fireMin, (int)s.trigT);
                for (int b = 0; b < kTouchBits; ++b) if (s.fireB[b] > G.fb[b]) G.fb[b] = s.fireB[b];
                if (s.lockOff < G.lockOff) G.lockOff = s.lockOff;
                const float d2 = p2Dx(s);
                G.d2lo = std::min(G.d2lo, d2); G.d2hi = std::max(G.d2hi, d2);
                if ((int)s.frame != (int)cur[0].frame || (int)s.rev != (int)cur[0].rev) dupOneFrame = false;
            }
            ppPre(0);
            dupG.resize(groupDx.size());
            std::unordered_map<const gdtrig::TrigShadow*, std::pair<gdtrig::Hash2, gdtrig::Hash2>> dupHashOf;
            std::unordered_map<const gdtrig::CowPages<gdtrig::ObjState>*, gdtrig::Hash2> dupPreHashOf;

            const bool gpar = g_groupPar && pool && g_threads > 1 && g_trigLive.batchAllowed() && !g_groupCensus;
            std::vector<CamYGroup> gpCam;
            if (gpar) {
                gpCam.resize(groupDx.size());
                g_trigLive.batchBegin();
                for (size_t gi = 0; gi < groupDx.size(); ++gi) {
                    const GKey& gk = groupDx[gi];
                    GStat& G = gs[gi];
                    if (G.lockOff > 1e29f) G.lockOff = 0.f;
                    const double sdx2 = (int)gk.rev ? -(double)gk.dx : (double)gk.dx;
                    const double x2 = ((int)gk.rev ? G.lo : G.hi) + sdx2;
                    g_trigLive.gin = gIn[gi];
                    g_trigLive.group(t, gk.dx, gk.trig.word(0), (int)gk.frame, (int)gk.rev, gk.fsig, gPart[gi], x2, G.fb);
                    if (g_camy) gpCam[gi] = g_trigLive.camYOfLast();
                }
                g_trigLive.batchRun(pool.get());
                for (const auto& h : g_trigLive.batchHash) dupHashOf.emplace(h.first, h.second);
                for (const auto& h : g_trigLive.batchPreHash) dupPreHashOf.emplace(reinterpret_cast<const gdtrig::CowPages<gdtrig::ObjState>*>(h.first), h.second);
            }
            const bool gparRan = gpar && g_trigLive.batchViews.size() == groupDx.size();
            for (size_t gi = 0; gi < groupDx.size(); ++gi) {
                const GKey& gk = groupDx[gi];
                GStat& G = gs[gi];
                if (G.lockOff > 1e29f) G.lockOff = 0.f;
                const int gf = (int)gk.frame, gr = (int)gk.rev;
                const double sdx2 = gr ? -(double)gk.dx : (double)gk.dx;
                const double x2 = (gr ? G.lo : G.hi) + sdx2;
                const double wLo2 = gr ? (G.lo + sdx2) : G.lo, wHi2 = gr ? G.hi : (G.hi + sdx2);
                if (!gpar) {
                g_trigLive.gin = gIn[gi];
                g_trigLive.group(t, gk.dx, gk.trig.word(0), gf, gr, gk.fsig, gPart[gi], x2, G.fb);
                }
                DupG& D = dupG[gi];
                D.view = gparRan ? g_trigLive.batchViews[gi] : g_trigLive.view();
                if (g_camy) D.camY = gpar ? gpCam[gi] : g_trigLive.camYOfLast();
                ppPre(1); ++g_ppPreGroups;
                if (!D.view.cur) continue;
                gdtrig::Hash2 h;
                auto hc = dupHashOf.find(D.view.cur.get());
                if (hc == dupHashOf.end()) { ++g_ppPreHashed; hc = dupHashOf.emplace(D.view.cur.get(), std::make_pair(D.view.cur->contentHash(), D.view.cur->trackHash())).first; }
                h.addH(hc->second.first); h.addH(hc->second.second);
                if (g_groupCensus && G.rep != (size_t)-1) {
                    struct EvRow { uint64_t k0, k1, k2, ca, cb, sup; };
                    static struct Ev { std::vector<EvRow> layer; long long t = LLONG_MIN, layers = 0, groups = 0, cls[3] = {}, beyond[3] = {}, sameC[3] = {}, sameS[3] = {}, sameB[3] = {}, multi[3] = {}, allC[3] = {}, allS[3] = {};
                        void tally() { if (layer.empty()) return; ++layers; groups += (long long)layer.size();
                            for (int k = 0; k < 3; ++k) { std::unordered_map<uint64_t, std::vector<size_t>> by; for (size_t i = 0; i < layer.size(); ++i) by[k == 2 ? layer[i].k2 : k ? layer[i].k1 : layer[i].k0].push_back(i);
                                cls[k] += (long long)by.size();
                                for (const auto& kv : by) { if (kv.second.size() < 2) continue; ++multi[k]; const EvRow& f0 = layer[kv.second[0]]; bool ac = true, as = true;
                                    for (size_t j = 1; j < kv.second.size(); ++j) { const EvRow& e = layer[kv.second[j]]; const bool c = e.ca == f0.ca && e.cb == f0.cb, s = e.sup == f0.sup; ++beyond[k]; sameC[k] += c; sameS[k] += s; sameB[k] += c && s; ac = ac && c; as = as && s; }
                                    allC[k] += ac; allS[k] += as; } }
                            layer.clear(); }
                        void print() const { std::printf("evcensus: layers %lld, groups %lld", layers, groups); for (int k = 0; k < 3; ++k) std::printf("; %s: classes %lld, classes of 2+ %lld (all one timeline %lld, all one supply %lld), groups beyond a class's first %lld: same timeline %lld, same supply %lld, both %lld", k == 2 ? "K2 (in order; the step kept while its window is open or its effect depends on it)" : k ? "K1 (events in order, no steps)" : "K0 (no events)", cls[k], multi[k], allC[k], allS[k], beyond[k], sameC[k], sameS[k], sameB[k]); std::printf("\n"); std::fflush(stdout); }
                        ~Ev() { tally(); if (layers) print(); } } evc;
                    if (t != evc.t) { evc.tally(); evc.t = t; if (evc.layers && (evc.layers % 1000) == 0) evc.print(); }
                    const State& s = cur[G.rep];
                    const GroupKey gkk = model.groupKey(s, curDxF, 0);
                    uint32_t dxb; std::memcpy(&dxb, &gkk.dx, 4);
                    uint64_t k0 = TrigLive::crossMix(0x4b30ULL, dxb); for (int q = 0; q < (kTouchBits + 63) / 64; ++q) k0 = TrigLive::crossMix(k0, gkk.trig.word(q));
                    for (const uint64_t v : {(uint64_t)gkk.frame, (uint64_t)gkk.rev, (uint64_t)gkk.camTouch, (uint64_t)gk.xc, sigOld ? groupFireSig(s, t) : 0, (sigOld && g_stateCross) ? xcSig(s, t) : 0}) k0 = TrigLive::crossMix(k0, v);
                    static std::unordered_map<uint64_t, uint64_t> orderMemo;
                    auto om = orderMemo.find(s.evgate);
                    if (om == orderMemo.end()) {
                        std::vector<int> seq;
                        { std::lock_guard<std::mutex> lk(gdev::g_evChainMu); std::vector<const gdev::EvNode*> ns; for (uint64_t d = s.evgate; d;) { const auto it = gdev::g_evChain.find(d); if (it == gdev::g_evChain.end()) break; ns.push_back(&it->second); d = it->second.prev; }
                          for (size_t i = ns.size(); i-- > 0;) for (const int e : ns[i]->events) if (!gdev::isTapTok(e)) seq.push_back(e); }
                        uint64_t o = 0x4b31ULL; for (const int e : seq) o = TrigLive::crossMix(o, (uint64_t)(uint32_t)e);
                        om = orderMemo.emplace(s.evgate, o).first;
                    }
                    uint64_t o2 = 0x4b32ULL;
                    {   std::vector<std::pair<long long, int>> seq2;
                        { std::lock_guard<std::mutex> lk(gdev::g_evChainMu); std::vector<const gdev::EvNode*> ns; for (uint64_t d = s.evgate; d;) { const auto it = gdev::g_evChain.find(d); if (it == gdev::g_evChain.end()) break; ns.push_back(&it->second); d = it->second.prev; }
                          for (size_t i = ns.size(); i-- > 0;) for (const int e : ns[i]->events) if (!gdev::isTapTok(e)) seq2.push_back({ns[i]->step, e}); }
                        for (const auto& pr : seq2) { const auto w = g_trigLive.evTicks.find(pr.second); const bool keep = w == g_trigLive.evTicks.end() || w->second < 0 || (long long)t - pr.first <= w->second + 1;
                            o2 = TrigLive::crossMix(o2, (uint64_t)(uint32_t)pr.second); if (keep) o2 = TrigLive::crossMix(o2, (uint64_t)pr.first); } }
                    evc.layer.push_back({k0, TrigLive::crossMix(k0, om->second), TrigLive::crossMix(k0, o2), hc->second.first.a ^ (hc->second.second.a * 0x9e3779b97f4a7c15ULL), hc->second.first.b ^ (hc->second.second.b * 0xc2b2ae3d27d4eb4fULL), g_trigLive.supHashOfCurrent()});
                }
                if (g_worldMerge && !gparRan) g_trigLive.mergeWorld(D.view.pendIdx, hc->second.first, hc->second.second);
                ppPre(2);

                if (D.view.preP) {
                    auto pc = dupPreHashOf.find(D.view.preP.get());
                    if (pc == dupPreHashOf.end()) pc = dupPreHashOf.emplace(D.view.preP.get(), gdtrig::TrigShadow::objsHash(*D.view.preP)).first;
                    h.addH(pc->second);
                } else h.addH(gdtrig::TrigShadow::objsHash(D.view.pre));
                ppPre(3);
                h.addD(x2); h.addD(G.lo); h.addD(G.hi); h.addD(wLo2); h.addD(wHi2); h.addF(gk.dx); h.addF2(G.d2lo, G.d2hi); h.add((uint64_t)(uint32_t)gf | ((uint64_t)(uint32_t)gr << 32));
                for (int k = 0; k < (kTouchBits + 63) / 64; ++k) h.add(gk.trig.word(k));
                h.addF(G.lockOff + (float)sdx2);

                {
                    Dynamics& dyn0 = model.levelOf(0).dyn;

                    const int why = !g_trigLive.supplyAll ? 1 : gf != 0 ? 2 : D.view.cur->anyBlind() ? 3 : g_trigLive.supGround > 0 ? 5 : g_trigLive.unsupMovers(dyn0.objs) > 0 ? 4 : 0;
                    if (why) ++g_dupBatchFireKeyed[why];
                    if (why == 4 || why == 2) {
                        if (why == 4 && (dyn0.tickTrackGen != g_trigLive.supGen || dyn0.tickTrack.size() != dyn0.objs.size()))
                            dyn0.setTickTrack([](int uid) { return !g_trigLive.hasSlot(uid); }, g_trigLive.supGen);
                        D.readTicks = true;
                        h.add(0x6674 + (uint64_t)why);
                    } else if (why) {
                        h.add(0x6672 + (uint64_t)(uint32_t)G.fire);
                        for (int b = 0; b < kTouchBits; ++b) h.add((uint64_t)G.fb[b]);
                    }
                }
                h.add(0x7470 + (uint64_t)D.view.tp.size()); for (int u : D.view.tp) h.add((uint64_t)(uint32_t)u);
                h.add(0x6772 + (uint64_t)D.view.grav.size()); for (int u : D.view.grav) h.add((uint64_t)(uint32_t)u);
                ppPre(4);
                {
                    AutoOwnGuard ao;
                    g_autoOwnT0 = t0;
                    if (gf == 0 && !gr) {
                        if (g_stateCross && G.rep != (size_t)-1) autoOwnApplyCross(ao, G.hi, (double)gk.dx, t, cur[G.rep]);
                        else autoOwnApply(ao, G.hi, (double)gk.dx, t);
                    }
                    h.add(0x616f + (uint64_t)ao.saved.size());
                    for (const auto& p : ao.saved) { h.add((uint64_t)p.first); h.add((uint64_t)(uint32_t)g_autoTrig[p.first].fireT); }
                }
                D.ka = h.a; D.kb = h.b; D.live = true;
                dupByKey[h.a ^ (h.b * 0x9e3779b97f4a7c15ULL)].push_back((uint32_t)gi);
                ppPre(5);
            }
        }
        ppStretch(4);
        for (const auto& gkey : groupDx) {
        const size_t dupGi = (size_t)(&gkey - groupDx.data());
        wrClose();
        if (g_trigLive.on) { wrA0 = arena.size(); wrOpen = true; wrOpenKey = gStore[dupGi]; }
        const bool dupBuf = dupHere && dupG[dupGi].buffered;
        const bool dupSkip = dupBuf && !g_dupBatchCheck;
        if (g_phaseProf) g_ppSubLast = std::chrono::steady_clock::now();
        const float gdx = gkey.dx;
        const TouchMask gtrig = gkey.trig;
        const int gframe = (int)gkey.frame;
        const int grev = (int)gkey.rev;

        double gLo = 1e18, gHi = -1e18;
        int gFire = -1;
        int gFireMin = 0x7fffffff;

        uint16_t gFireB[kTouchBits] = {};

        float gLockOff = 1e30f;
        size_t gRep = (size_t)-1;
        if (dupHere) {
            const GStat& G = gs[dupGi];
            gLo = G.lo; gHi = G.hi; gFire = G.fire; gFireMin = G.fireMin; gLockOff = G.lockOff; gRep = G.rep;
            for (int b = 0; b < kTouchBits; ++b) gFireB[b] = G.fb[b];
        } else
        for (size_t ci = 0; ci < cur.size(); ++ci) {
            const State& s = cur[ci];

            if (!model.inGroup(gkey, s, curDxF) || sigOf(ci) != gkey.fsig || xcOf(ci) != gkey.xc)
                continue;
            if (gRep == (size_t)-1) gRep = ci;

            gLo = std::min(gLo, (double)s.xAbs);
            gHi = std::max(gHi, (double)s.xAbs);
            gFire = std::max(gFire, (int)s.trigT);
            gFireMin = std::min(gFireMin, (int)s.trigT);

            for (int b = 0; b < kTouchBits; ++b)
                if (s.fireB[b] > gFireB[b]) gFireB[b] = s.fireB[b];
            if (s.lockOff < gLockOff) gLockOff = s.lockOff;
        }
        if (gLockOff > 1e29f) gLockOff = 0.f;

        float gD2Lo = 0.f, gD2Hi = 0.f;
        if (dupHere) { gD2Lo = gs[dupGi].d2lo; gD2Hi = gs[dupGi].d2hi; }
        else
        for (size_t ci = 0; ci < cur.size(); ++ci) {
            const State& s = cur[ci];
            if (!model.inGroup(gkey, s, curDxF) || sigOf(ci) != gkey.fsig || xcOf(ci) != gkey.xc)
                continue;
            const float d2 = p2Dx(s);
            gD2Lo = std::min(gD2Lo, d2);
            gD2Hi = std::max(gD2Hi, d2);
        }

        if (gFire >= 0) {
            ++g_gfireGroups;
            if (gFireMin < gFire) {
                ++g_gfireSpread;
                const int d = gFire - gFireMin;
                g_gfireSum += d;
                if (d > g_gfireMax) g_gfireMax = d;
            }
        }

        if (g_needTrig) {
            bool missed = false;
            for (size_t b = 0; b < g_touch.size() && !missed; ++b)
                if ((g_needTrig & ~gtrig) & touchBit(b))

                    missed = (grev) ? gHi < g_touch[b].cx - g_touch[b].hw - 40.0
                                                     : gLo > g_touch[b].cx + g_touch[b].hw + 40.0;
            if (missed) continue;
        }
        const double xPrev = gHi;

        const double sdx = grev ? -(double)gdx : (double)gdx;
        const double x = (grev ? gLo : gHi) + sdx;
        const float dxUsed = (float)sdx;
        const double wLo = grev ? (gLo + sdx) : gLo;
        const double wHi = grev ? gHi : (gHi + sdx);
        if (g_layerXStat) g_layerXStatData.add(t, x, gdx, gframe, grev, gtrig.any(), gHi - gLo);
        ppStretch(5);
        if (dupHere) g_trigLive.activate(dupG[dupGi].view, (long long)t);
        else if (g_trigLive.on) { g_trigLive.gin = gIn[dupGi]; g_trigLive.group(t, gdx, gtrig.word(0), gframe, grev, gkey.fsig, gPart[dupGi], x, gFireB); }

        std::optional<TrigLive::View> ownView;
        if (g_supView && g_trigLive.on) ownView = g_trigLive.view();
        const TrigLive::ViewScope viewScope(ownView ? &*ownView : nullptr, (long long)t);
        const CamYGroup camyG = g_camy ? (dupHere ? dupG[dupGi].camY : g_trigLive.camYOfLast()) : CamYGroup{};
        ppStretch(6);
        ppSubMark(1);

        model.fireRotTriggers(gframe, grev, gLo, gHi, wLo, wHi, t);

        AutoOwnGuard autoOwn;
        g_autoOwnT0 = t0;
        if (gframe == 0 && !grev) {
            if (g_stateCross && gRep != (size_t)-1) autoOwnApplyCross(autoOwn, gHi, (double)gdx, t, cur[gRep]);
            else autoOwnApply(autoOwn, gHi, (double)gdx, t);
        }
        ppStretch(7);
        ppSubMark(2);
        GroupEnv env;
        double pLo = wLo, pHi = wHi;
        p2Widen(pLo, pHi, gD2Lo, gD2Hi);

        FireReadSet dupRd;
        const bool dupRead = dupHere && !dupBuf && dupG[dupGi].live && dupG[dupGi].readTicks;
        if (dupRead) { dupRd.everyObject = gframe != 0; model.levelOf(gframe).dyn.fireSink = &dupRd; }
        if (!dupSkip) {
        const auto stagePrep0 = std::chrono::steady_clock::now();
        model.prepare(env, gframe, gtrig, gFire, gFireB, gLockOff + (float)sdx, x, xPrev, dxUsed,
                      pLo, pHi, t);
        g_stagePrepS += std::chrono::duration<double>(std::chrono::steady_clock::now() - stagePrep0).count(); ++g_stagePrepGroups;
        }
        if (dupRead) {
            model.levelOf(gframe).dyn.fireSink = nullptr;
            ++g_dupBatchRead[dupRd.all.load(std::memory_order_relaxed) ? 0 : (dupRd.count() || dupRd.scalar.load(std::memory_order_relaxed)) ? 1 : 2];
        }
        ppStretch(8);
        ppSubMark(3);
        const std::vector<const Obj*>& near = env.near;
        const std::vector<const Obj*>& ports = env.ports;
        const std::vector<const Obj*>& pads = env.pads;
        const std::vector<const Obj*>& orbs = env.orbs;
        const std::vector<const Obj*>& slps = env.slps;
        const std::vector<std::pair<const TouchTrig*, TouchMask>>& trigs = env.trigs;
        if (g_trigLive.on && g_trigLive.checkEvery > 0) {
            g_trigLive.markSnap(t);
            if (g_trigLive.snapping()) {
                const auto s0 = std::chrono::steady_clock::now();
                for (const std::vector<const Obj*>* lp : {&near, &ports, &pads, &orbs, &slps})
                    for (const Obj* o : *lp) {
                        if (!o || !o->dynObj) continue;
                        double wx = o->cx, wy = o->cy;
                        if (gframe) fromFrame(gframe, o->cx, o->cy, wx, wy);
                        g_trigLive.snapObj(o->uid, wx, wy);
                    }
                g_trigLive.modelSnapMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s0).count();
            }
        }
        const long long dupGround0 = g_trigLive.supGround;
        const auto lpSup0 = g_phaseProf ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        if (!dupSkip && g_trigLive.supplyOn()) supplyPlaceMovers(env, gframe, grev);
        ppStretch(9);

        const bool dupGroundHere = g_trigLive.supGround != dupGround0;
        if (g_phaseProf) g_ppSupplyNs += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - lpSup0).count();
        if (g_supObs && !dupSkip && gframe == 0 && g_trigLive.supplyOn()) supObsGroup(env, model.levelOf(0).dyn, pLo, pHi);
        seen.ensure(cur.size() * 2 + 64);
        seen.clear();
        (void)x; (void)xPrev;
        const StepCtx K = dupSkip ? StepCtx{} : env.ctx();
        ppStretch(10);
        ppMark(0);

        gidx.clear();
        if (dupHere && dupOneFrame) gidx = gs[dupGi].members;
        else
        for (size_t i = 0; i < cur.size(); ++i)
            if (((cur[i].dx > 0.f) ? cur[i].dx : curDxF) == gdx
                && cur[i].trig == gtrig && sigOf(i) == gkey.fsig

                && (curXc.empty()
                    || ((((int)cur[i].frame == gframe && (int)cur[i].rev == grev))
                            ? curXc[i] == gkey.xc
                            : gkey.xc == 0)))
                gidx.push_back(i);
        if (g_phaseProf) { ++g_ppGroups; g_ppParents += (long long)gidx.size(); }
        if (g_placeObs.on) g_placeObs.group(env, gframe, (long long)t, gdx, grev, gkey.fsig, (int)gkey.xc, x, cur, gidx);
        if (g_trigLive.on) { g_trigLive.parents((long long)gidx.size()); g_trigLive.members(arena, cur, gidx, gdx); }
        if (DupObs::on()) {
            g_dupObs.keyParts(gtrig, gFire, gFireB, gLockOff + (float)sdx, (g_stateCross && gRep != (size_t)-1) ? xcSig(cur[gRep], t) : 0, gRep != (size_t)-1 ? groupFireSig(cur[gRep], t) : 0, (int)gkey.xc);
            g_dupObs.group(env, gframe, grev, gdx, wLo, wHi, (long long)t, gidx.size());
        }

        const size_t dupOwn = gidx.size();
        std::vector<std::pair<uint32_t, size_t>> dupSeg;
        if (dupHere && !dupBuf && dupG[dupGi].live) {
            const auto fi = dupByKey.find(dupG[dupGi].ka ^ (dupG[dupGi].kb * 0x9e3779b97f4a7c15ULL));
            if (fi != dupByKey.end())
                for (uint32_t hj : fi->second) {
                    DupG& H = dupG[hj];
                    if ((size_t)hj <= dupGi || H.buffered || H.ka != dupG[dupGi].ka || H.kb != dupG[dupGi].kb) continue;
                    if (dupRead || dupGroundHere) {
                        const GStat& A = gs[dupGi]; const GStat& B = gs[hj];
                        bool same = true;
                        if (dupGroundHere || dupRd.all.load(std::memory_order_relaxed)) { same = A.fire == B.fire; for (int b = 0; b < kTouchBits && same; ++b) same = A.fb[b] == B.fb[b]; }
                        else {
                            if (dupRd.scalar.load(std::memory_order_relaxed)) same = A.fire == B.fire;
                            for (int b = 0; b < kTouchBits && same; ++b) if (dupRd.test((size_t)b)) same = A.fb[b] == B.fb[b];
                        }
                        if (!same) { ++g_dupBatchRead[3]; continue; }
                    }
                    const GKey& hk = groupDx[hj];
                    const size_t at = gidx.size();
                    if (dupOneFrame) gidx.insert(gidx.end(), gs[hj].members.begin(), gs[hj].members.end());
                    else
                    for (size_t i = 0; i < cur.size(); ++i)
                        if (((cur[i].dx > 0.f) ? cur[i].dx : curDxF) == hk.dx && cur[i].trig == hk.trig && sigOf(i) == hk.fsig
                            && (curXc.empty() || ((((int)cur[i].frame == (int)hk.frame && (int)cur[i].rev == (int)hk.rev)) ? curXc[i] == hk.xc : hk.xc == 0)))
                            gidx.push_back(i);
                    H.buffered = true;
                    H.gidx.assign(gidx.begin() + (std::ptrdiff_t)at, gidx.end());
                    dupSeg.push_back({hj, at});
                    ++g_dupBatchFollowers; g_dupBatchParents += (long long)(gidx.size() - at);
                }
            if (!dupSeg.empty()) ++g_dupBatchLeaders;
        }

        std::vector<const CamYGroup*> kidCam;
        if (g_camy && !dupSeg.empty()) {
            kidCam.assign(gidx.size(), &camyG);
            for (size_t k = 0; k < dupSeg.size(); ++k) {
                const size_t a = dupSeg[k].second, b = k + 1 < dupSeg.size() ? dupSeg[k + 1].second : gidx.size();
                for (size_t j = a; j < b; ++j) kidCam[j] = &dupG[dupSeg[k].first].camY;
            }
        }

        kids.assign(gidx.size() * 2, Child{});
        kidKeys.assign(gidx.size() * 2, 0);
        kidFlag.assign(gidx.size() * 2, 0);
        const bool dbgHere = (dbgLayers > 0 && t - t0 <= dbgLayers);
        const bool orbsEmpty = orbs.empty();

        bool groupPressTrig = false;
        for (const auto& tb : trigs)
            if (tb.first->tap || tb.first->press) { groupPressTrig = true; break; }

        const bool twinOn = !dbgHere && !g_refWatch
                            && !g_clearProbe && !qfHere && g_coinDbgT < 0 && !g_airPress
                            && false
                            && !(g_rotWatchLo >= 0 && t >= g_rotWatchLo && t <= g_rotWatchHi);
        kidMoot.assign(twinOn ? gidx.size() : 0, 0);

        auto pressMoot = [&](const State& s) -> bool {
            if (s.dual || s.grounded || s.onSlope) return false;
            if (s.mode != 0 && s.mode != 2 && s.mode != 5 && s.mode != 6) return false;
            if ((int)s.frame != gframe || (int)s.rev != grev) return false;
            if (s.ringHold || s.pressSpent || s.rHover || s.dashing || s.ogLinger || s.holdDead)
                return false;

            if ((int)s.flipT + 1 < kFlipGraceTicks) return false;
            if (nearPressBox(s)) return false;
            if (model.pressMatters(s)) return false;

            for (const std::vector<Fixup>* fv : {&g_fixupKills, &g_fixupDeltas}) {
                const float lo = s.xAbs - 8.f;
                const auto it = std::lower_bound(
                    fv->begin(), fv->end(), lo,
                    [](const Fixup& f, float xx) { return f.x < xx; });
                if (it != fv->end() && it->x <= s.xAbs + 8.f) return false;
            }
            const double px = (double)s.xAbs, py = (double)s.y;
            const double rx = 60.0 + 2.0 * std::fabs((double)K.dxF);
            const double ry = 60.0 + std::fabs((double)s.vy);
            auto within = [&](const std::vector<const Obj*>& v) {
                for (const Obj* o : v)
                    if (std::fabs(o->cx - px) <= o->hw + rx && std::fabs(o->cy - py) <= o->hh + ry)
                        return true;
                return false;
            };

            for (const Obj* o : pads)
                if (o->type == 10 && std::fabs(o->cx - px) <= o->hw + rx
                    && std::fabs(o->cy - py) <= o->hh + ry)
                    return false;
            return !within(orbs) && !within(ports) && !within(slps);
        };

        const int gridNow = gridAtX(bestX);

        auto landingNear = [&](const State& s) -> bool {
            constexpr double n = 8.0, g = 0.958;
            const double px = (double)s.xAbs, vy = (double)s.vy;
            const double foot = (double)s.y - 15.0;
            const double lb = foot - 0.5 * g * n * n - std::max(0.0, -vy) * n;
            const double ub = foot + std::max(0.0, vy) * n + 1.0;
            const double rx = 15.0 + n * std::fabs((double)K.dxF);
            auto hit = [&](const std::vector<const Obj*>& v, bool solidOnly) {
                for (const Obj* o : v) {
                    if (solidOnly && o->type != 0) continue;
                    const double top = o->cy + o->hh;
                    if (top >= lb && top <= ub && std::fabs(o->cx - px) <= o->hw + rx) return true;
                }
                return false;
            };
            return hit(near, true) || hit(slps, false);
        };

        double orbMaxHw = 0.0;
        for (const Obj& o : model.levelOf(gframe).orbs) orbMaxHw = std::max(orbMaxHw, (double)o.hw);

        const MovRingBoxes& movRings = heldRingBoxesOf(model.levelOf(gframe).dyn);
        auto heldRingInReach = [&](const State& s) -> bool {
            const Level& LV = model.levelOf(gframe);
            if (LV.orbs.empty() && movRings.box.empty()) return false;
            const double g = s.flip ? -kCubeG : kCubeG, vt = std::fabs(kCubeTerm), half = playerHalf(s.mode, s.mini != 0);
            double x = (double)s.xAbs, y = (double)s.y, vy = (double)s.vy;
            const double dx = (double)K.dxF;
            if (dx == 0.0) return false;
            if (movRings.anywhere > 0) return true;
            while (y >= 0.0 && y <= LV.maxY) {
                vy = std::max(-vt, std::min(vt, vy + g));
                y += 0.225 * vy;
                x += dx;
                auto it = std::lower_bound(LV.orbs.begin(), LV.orbs.end(), x - orbMaxHw - half, [](const Obj& o, double xx) { return o.cx < xx; });
                for (; it != LV.orbs.end() && it->cx - it->hw - half <= x; ++it)
                    if (std::fabs(it->cx - x) <= it->hw + half && std::fabs(it->cy - y) <= it->hh + half) return true;
                if (movRings.anyIn(x, y, half)) return true;
            }
            return false;
        };

        auto ringNear = [&](const State& s) -> bool {
            const Level& LV = model.levelOf(gframe);
            if (LV.orbs.empty() && movRings.box.empty()) return false;
            const double g = s.flip ? -kCubeG : kCubeG, vt = std::fabs(kCubeTerm), half = playerHalf(s.mode, s.mini != 0);
            double x = (double)s.xAbs, y = (double)s.y, vy = (double)s.vy;
            const double dx = (double)K.dxF;
            if (dx == 0.0) return false;
            if (movRings.anywhere > 0) return true;
            for (int n = 0; n < 10 && y >= 0.0 && y <= LV.maxY; ++n) {
                vy = std::max(-vt, std::min(vt, vy + g));
                y += 0.225 * vy;
                x += dx;
                auto it = std::lower_bound(LV.orbs.begin(), LV.orbs.end(), x - orbMaxHw - half, [](const Obj& o, double xx) { return o.cx < xx; });
                for (; it != LV.orbs.end() && it->cx - it->hw - half <= x; ++it)
                    if (std::fabs(it->cx - x) <= it->hw + half && std::fabs(it->cy - y) <= it->hh + half) return true;
                if (movRings.anyIn(x, y, half)) return true;
            }
            return false;
        };

        auto gridOf = [&](const State& s, bool count = false) -> int {
            if (gridNow > 1 && (K.t % gridNow) != 0) {
                if (g_gridGroundPress && ((s.grounded && (!g_gridGroundPressCube || s.mode == 0)) || (s.mode == 0 && landingNear(s)))) return 1;
                if (g_gridRingPress && ringNear(s)) { if (count) g_gridRingFreed.fetch_add(1, std::memory_order_relaxed); return 1; }
            }
            return gridNow;
        };

        auto airPruned = [&](const State& s, bool edgeLocked, int forcedIn) -> bool {

            return forcedIn < 0 && s.mode == 0 && !s.grounded && orbsEmpty
                   && !s.dashing && !(s.dual && s.dashing2)
                   && !nearPressBox(s) && !nearCtrlHoldBox((double)s.xAbs)
                   && !(g_airPress && landingNear(s))
                   && !nearHoldTap((double)s.xAbs)
                   && !(edgeLocked && s.action == 1);
        };

        auto heldRide = [&](const State& s) -> bool {
            if (s.mode != 0 || s.grounded || s.action != 1) return false;
            const int gridS = gridOf(s);
            return airPruned(s, model.edgeLocked(s, gridS, K.t), mustPressAt((long long)K.t)) && heldRingInReach(s);
        };
        auto stepKidAt = [&](size_t i, bool mayTwin) {
            const State& s = cur[gidx[i >> 1]];
            const int input = (int)(i & 1);
            const bool ppK = g_phaseProf;
            auto ppT = ppK ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point();
            auto ppSeg = [&](int k) {
                if (!ppK) return;
                const auto n = std::chrono::steady_clock::now();
                g_ppKidSeg[k].fetch_add((long long)std::chrono::duration_cast<std::chrono::nanoseconds>(n - ppT).count(), std::memory_order_relaxed);
                ppT = n;
            };

            const int gridS = gridOf(s, true);

            const bool edgeLocked = model.edgeLocked(s, gridS, K.t);
            const int forcedIn = mustPressAt((long long)K.t);
            if (forcedIn >= 0 && input != forcedIn) return;
            if (forcedIn < 0 && edgeLocked && input != (int)s.action) return;

            if (input == 1 && airPruned(s, edgeLocked, forcedIn)
                && !(s.action == 1 && heldRingInReach(s)))
                return;

            if (!model.inputAllowed(s, input, gridS, K.t))
                return;

            if (input == 1 && forcedIn < 0 && mayTwin && twinOn && pressMoot(s)) {
                if (!g_twinAudit) {
                    kidFlag[i] = 3;
                    return;
                }
                kidMoot[i >> 1] = 1;
            }
            Child& kid = kids[i];
            bool dead = false;

            RotNote rot;
            if (g_camy) camyChildBegin();
            ppSeg(0);
            if (ppK) g_ppKidStepped.fetch_add(1, std::memory_order_relaxed);
            kid.s = model.advance(s, input, K, dead, &rot);
            ppSeg(1);
            if (g_camy) camyChild(s, kid.s, (long long)t, kidCam.empty() ? camyG : *kidCam[i >> 1], (float)g_maxPlayY);
            if (rot.set) {
                kid.rotUid = rot.uid;
                kid.rotF0 = rot.f0;
                kid.rotNf = rot.nf;
            }

            model.noteInput(s, kid.s, input);

            if (g_worldKey) kid.s.dxHist = dp::gdtrig::dxHistStep(s.dxHist, s.dx, kid.s.dx, (double)s.xAbs, (double)kid.s.xAbs, (long long)t);

            togWorldStep(s, kid.s, input, (long long)t);

            if (g_stateCross && !dead) stateCrossNote(kid.s, s, t);

            model.fireGates(kid.s, s.action, input, K, gframe, t, dead);
            rules.afterStep(s, kid, input, K, gframe, t, dead);

            if (!dead && t == g_needSizeT && (int)kid.s.mini != g_needSizeMini)
                DIE_AS(kDeathRule, "size/required", nullptr);

            if (!dead && g_needSpeedX >= 0.0 && (double)s.xAbs < g_needSpeedX && (double)kid.s.xAbs >= g_needSpeedX
                && ((int)speedCodeForDx((double)kid.s.dx) == g_needSpeedCode) == g_needSpeedNot)
                DIE_AS(kDeathRule, "speed/required", nullptr);

            if (!dead && g_needGmodX >= 0.0 && (double)s.xAbs < g_needGmodX && (double)kid.s.xAbs >= g_needGmodX) {
                const double gmNow = gravModOfCh(crossXOf((double)kid.s.xAbs, g_tpBack ? kid.s.tpBack : 0), g_gravTouch ? kid.s.gravTouch : 0, !g_rotQ.empty() ? (int)kid.s.rotChan : -1, kid.s.rev != 0, (uint32_t)kid.s.trig.word(0));
                if ((std::fabs(gmNow - g_needGmodVal) < 0.005) == g_needGmodNot) DIE_AS(kDeathRule, "gmod/required", nullptr);
            }

            if (!dead && !g_deadBands.empty()) {
                const double dbx = (kid.s.frame == s.frame) ? (double)kid.s.xAbs
                                                              : (double)advanceX(s.xAbs, ((s.dx > 0.f) ? s.dx : K.dxF) * (s.rev ? -1.f : 1.f));
                double dbX = dbx, dbY = (double)s.y;
                if (s.frame & 3) fromFrame((int)s.frame, dbx, (double)s.y, dbX, dbY);
                for (const auto& db : g_deadBands) {
                    if (dbX < db.x0 || dbX > db.x1 || dbY < db.y0 || dbY > db.y1) continue;
                    const bool hit = (db.mode == -1) || (db.mode >= 0 && (int)s.mode != db.mode) || (db.mode <= -2 && (int)s.mode == -2 - db.mode);
                    if (hit) { DIE_AS(kDeathPhysics, "deadband", nullptr); break; }
                }
            }

            if (!dead && kid.s.tight < 0xffff
                && tightHere(near, (double)kid.s.xAbs, (double)kid.s.y,
                             playerHalf(kid.s.mode, kid.s.mini != 0), kTightPx))
                ++kid.s.tight;

            if (!dead && (g_waveTidy > 0.0 || g_waveToggle > 0) && kid.s.mode == 4 && kid.s.frame == 0) {
                int add = 0;
                if (g_waveTidy > 0.0) {
                    const double half = playerHalf(kid.s.mode, kid.s.mini != 0);
                    const double off = waveOffCentre(near, (double)kid.s.xAbs, (double)kid.s.y, half,
                                                     (double)kid.s.bandFloor, (double)kid.s.bandCeil,
                                                     kid.s.mini ? kWaveClampMini : kWaveClamp);
                    add += (int)(g_waveTidy * off * off);
                }
                if (g_waveToggle > 0 && (int)s.action != input) add += g_waveToggle;
                kid.s.tight = (uint16_t)std::min(0xffff, (int)kid.s.tight + add);
            }
            kid.dead = dead ? 1 : 0;
            kid.deadKind = dead ? g_deadKind : 0;
            kid.valid = 1;

            ppSeg(2);
            if (!dead) kid.key = modelKeyOf(kid.s, (long long)t) ^ rules.keyBits(kid.s);
            ppSeg(3);

            if (!dead && g_fireBCheck) {
                for (int b = 0; b < kTouchBits; ++b) {
                    const bool bit = kid.s.trig.test(b);
                    const bool has = kid.s.fireB[b] != 0;
                    if (bit && !has) ++g_fireBNoTick;
                    if (!bit && has) ++g_fireBNoBit;

                    if (bit && has && g_touchFireT[b] >= 0
                        && (int)kid.s.fireB[b] < g_touchFireT[b]
                        && !init.trig.test(b))
                        ++g_fireBTooEarly;
                }
            }

            kidKeys[i] = kid.key;
            kidFlag[i] = dead ? 1 : 2;
            if (dbgHere || g_refWatch) { kid.why = g_deadWhy; kid.obj = g_deadObj; }
            ppSeg(4);
        };
        auto stepKid = [&](size_t i) {
            if (!g_phaseProf) { stepKidAt(i, true); return; }
            const auto k0 = std::chrono::steady_clock::now();
            stepKidAt(i, true);
            g_ppKidNs.fetch_add((long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - k0).count(),
                                std::memory_order_relaxed);
        };

        const auto pf0 = g_phaseProf ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point();
        if (dupSkip) {
            const DupG& B = dupG[dupGi];
            kids = B.kids; kidKeys = B.keys; kidFlag = B.flags;
        } else if (pool && !dbgHere && kids.size() >= kParallelMin)
            pool->parallelFor(kids.size(), stepKid);
        else {
            for (size_t i = 0; i < kids.size(); ++i) stepKid(i);
            if (g_phaseProf) ++g_ppSerialGroups;
        }
        if (dupBuf && g_dupBatchCheck) {
            const DupG& B = dupG[dupGi];
            bool same = B.kids.size() == kids.size() && B.gidx == gidx;

            const stser::Stats keepStats = stser::g_serialStats;
            std::vector<uint8_t> ra, rb;
            size_t bad = (size_t)-1; int badWhy = 0;
            for (size_t i = 0; same && i < kids.size(); ++i) {
                if (B.flags[i] != kidFlag[i]) { same = false; bad = i; badWhy = 1; break; }
                if (kidFlag[i] != 2) continue;
                if (B.keys[i] != kidKeys[i]) { same = false; bad = i; badWhy = 2; break; }
                ra.clear(); rb.clear(); stser::serializeState(B.kids[i].s, ra); stser::serializeState(kids[i].s, rb);
                if (ra != rb) { same = false; bad = i; badWhy = 3; break; }
                if (g_camy) {
                    const State& x = B.kids[i].s; const State& y = kids[i].s;
                    if (std::memcmp(&x.camY, &y.camY, sizeof x.camY) || x.camPortal != y.camPortal || std::memcmp(&x.camTwStart, &y.camTwStart, sizeof x.camTwStart)
                        || std::memcmp(&x.camDy, &y.camDy, sizeof x.camDy) || std::memcmp(&x.camTan, &y.camTan, sizeof x.camTan)) { same = false; bad = i; badWhy = 4; break; }
                }
            }
            stser::g_serialStats = keepStats;
            ++g_dupBatchChecked;
            if (!same && ++g_dupBatchMismatch <= 20) {
                std::printf("dupbatch: MISMATCH at t=%lld: a follower's own children are not the ones its leader's tick made (group %zu of %zu, %zu parents)\n", (long long)t, dupGi, groupDx.size(), gidx.size());
                if (bad == (size_t)-1) std::printf("dupbatch:   the two passes do not hold the same parents (%zu / %zu children)\n", B.kids.size(), kids.size());
                else {
                    const State& x = B.kids[bad].s; const State& y = kids[bad].s; const State& par = cur[gidx[bad >> 1]];
                    std::printf("dupbatch:   child %zu (parent %zu, input %d; parent x %.4f y %.4f vy %.4f mode %d): %s; flags leader's %d own %d, keys %016llx / %016llx\n", bad, bad >> 1, (int)(bad & 1), (double)par.xAbs, (double)par.y,
                                (double)par.vy, (int)par.mode, badWhy == 1 ? "the flag" : badWhy == 2 ? "the dedupe key" : badWhy == 3 ? "the record" : "a camera field", (int)B.flags[bad], (int)kidFlag[bad],
                                (unsigned long long)B.keys[bad], (unsigned long long)kidKeys[bad]);
                    if (B.flags[bad] == 2 && kidFlag[bad] == 2) {
                        ra.clear(); rb.clear(); stser::serializeState(x, ra); stser::serializeState(y, rb); stser::g_serialStats = keepStats;
                        std::vector<std::pair<uint32_t, uint32_t>> sa, sb;
                        stser::fieldSlices(ra, sa); stser::fieldSlices(rb, sb);
                        const auto& fl = stser::fields();
                        int shown = 0;
                        for (size_t k = 0; k < fl.size() && k < sa.size() && k < sb.size() && shown < 12; ++k) {
                            const bool eq = sa[k].second == sb[k].second && sa[k].first + sa[k].second <= ra.size() && sb[k].first + sb[k].second <= rb.size()
                                            && !std::memcmp(ra.data() + sa[k].first, rb.data() + sb[k].first, sa[k].second);
                            if (eq) continue;
                            ++shown;
                            std::printf("dupbatch:     field %s (%c): leader's pass", fl[k].name, fl[k].kind);
                            for (uint32_t b = 0; b < sa[k].second && b < 16 && sa[k].first + b < ra.size(); ++b) std::printf(" %02x", ra[sa[k].first + b]);
                            std::printf(" | own");
                            for (uint32_t b = 0; b < sb[k].second && b < 16 && sb[k].first + b < rb.size(); ++b) std::printf(" %02x", rb[sb[k].first + b]);
                            if (fl[k].kind == 'f' && sa[k].second == 4 && sb[k].second == 4) { float fa, fb; std::memcpy(&fa, ra.data() + sa[k].first, 4); std::memcpy(&fb, rb.data() + sb[k].first, 4); std::printf("  (%.6f | %.6f)", (double)fa, (double)fb); }
                            std::printf("\n");
                        }
                        if (g_camy) std::printf("dupbatch:     camera: leader's pass camY %.4f portal %d start %.4f | own camY %.4f portal %d start %.4f\n", (double)x.camY, (int)x.camPortal, (double)x.camTwStart, (double)y.camY, (int)y.camPortal, (double)y.camTwStart);
                    }
                }
            }
        }
        if (!dupSeg.empty()) {
            for (size_t k = 0; k < dupSeg.size(); ++k) {
                DupG& H = dupG[dupSeg[k].first];
                const size_t a = dupSeg[k].second * 2, b = (k + 1 < dupSeg.size() ? dupSeg[k + 1].second : gidx.size()) * 2;
                H.kids.assign(kids.begin() + (std::ptrdiff_t)a, kids.begin() + (std::ptrdiff_t)b);
                H.keys.assign(kidKeys.begin() + (std::ptrdiff_t)a, kidKeys.begin() + (std::ptrdiff_t)b);
                H.flags.assign(kidFlag.begin() + (std::ptrdiff_t)a, kidFlag.begin() + (std::ptrdiff_t)b);
            }
            kids.resize(dupOwn * 2); kidKeys.resize(dupOwn * 2); kidFlag.resize(dupOwn * 2); gidx.resize(dupOwn);
        }
        if (g_phaseProf)
            g_ppStepNs += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - pf0).count();

        if (twinOn) {
            auto airborne = [&](size_t a) {
                const Child& k = kids[a];
                return kidFlag[a] == 2 && !k.s.grounded && !k.s.onSlope;
            };
            std::vector<size_t> redo;
            for (size_t j = 0; j < gidx.size(); ++j) {
                const size_t a = 2 * j, b = a + 1;
                const State& p = cur[gidx[j]];
                const int m = p.mode < 8 ? p.mode : 0;

                auto pressedFrom = [&](const Child& rel) {
                    Child k = rel;
                    k.s.action = 1;
                    if (g_minPulse > 1 || g_wavePulse > 1)
                        k.s.edgeAge = (p.action != 1)
                                          ? 0 : (uint8_t)std::min(254, (int)p.edgeAge + 1);
                    if (g_heldAll) {
                        k.s.held = 1;
                        k.s.jumpBuf = 1;
                        k.key = modelKeyOf(k.s, (long long)t) ^ rules.keyBits(k.s);
                    }
                    return k;
                };
                if (g_twinAudit) {
                    if (!kidMoot[j] || !airborne(a)) continue;
                    ++twin.predicted;
                    ++twin.byMode[m];
                    const int fa = kidFlag[a], fb = kidFlag[b];
                    bool ok = fa == fb;
                    if (ok && fa == 2) {
                        if (g_heldAll) {
                            const Child pk = pressedFrom(kids[a]);
                            ok = pk.key == kidKeys[b] && pk.s.vy == kids[b].s.vy
                                 && pk.s.y == kids[b].s.y && pk.s.trig == kids[b].s.trig
                                 && pk.s.held == kids[b].s.held
                                 && pk.s.jumpBuf == kids[b].s.jumpBuf;
                        } else {
                            ok = kidKeys[a] == kidKeys[b] && kids[a].s.vy == kids[b].s.vy
                                 && kids[a].s.trig == kids[b].s.trig;
                        }
                    }
                    if (!ok)
                        twin.violation(t, p, fa, fb, kids[a].s, kids[b].s, kidKeys[a],
                                       kidKeys[b]);
                } else if (kidFlag[b] == 3) {
                    if (!airborne(a)) {
                        kidFlag[b] = 0;
                        redo.push_back(b);
                        continue;
                    }
                    kids[b] = pressedFrom(kids[a]);
                    kidKeys[b] = g_heldAll ? kids[b].key : kidKeys[a];
                    kidFlag[b] = kidFlag[a];
                    ++twin.skipped;
                    ++twin.byMode[m];
                }
            }
            if (!redo.empty()) {
                auto stepRedo = [&](size_t k) { stepKidAt(redo[k], false); };
                if (pool && redo.size() >= kParallelMin)
                    pool->parallelFor(redo.size(), stepRedo);
                else
                    for (size_t k = 0; k < redo.size(); ++k) stepRedo(k);
            }
        }
        ppMark(1);

        if (g_searchCensus > 0)
            for (size_t j = 0; j < gidx.size(); ++j)
                census.siblings(cur[gidx[j]], kidFlag[2 * j], kidFlag[2 * j + 1], kids[2 * j].s,
                                kids[2 * j + 1].s, kidKeys[2 * j], kidKeys[2 * j + 1],
                                (long long)t);

        if (g_rotWatchLo >= 0 && t >= g_rotWatchLo && t <= g_rotWatchHi) {
            struct RW { int uid, f0, nf; size_t n; };
            std::vector<RW> rws;
            size_t nk = 0;
            for (const Child& k : kids) {
                if (!k.valid) continue;
                ++nk;
                if (k.rotNf < 0) continue;
                bool found = false;
                for (RW& r : rws)
                    if (r.uid == k.rotUid && r.f0 == k.rotF0 && r.nf == k.rotNf) { ++r.n; found = true; break; }
                if (!found) rws.push_back(RW{k.rotUid, (int)k.rotF0, (int)k.rotNf, 1});
            }
            for (const RW& r : rws)
                std::printf("rotwatch: t=%lld gdx=%.4f uid=%d f0=%d nf=%d kids=%zu/%zu\n",
                            (long long)t, (double)gdx, r.uid, r.f0, r.nf, r.n, nk);
        }

        if (g_refWatch && g_refParent >= 0) {
            for (size_t i = 0; i < kids.size(); ++i) {
                if ((int)gidx[i >> 1] != g_refParent) continue;
                const int a = (int)(i & 1);
                if (g_refKidFate[a] == 2) continue;
                g_refKidFate[a] = (int)kidFlag[i];
                g_refKidWhy[a] = kids[i].why ? kids[i].why : "";
                g_refKidKey[a] = kidKeys[i];
                g_refKidState[a] = kids[i].s;
            }
        }

        if (g_portAudit) {

            for (auto& pp : g_portAuditPending) {
                if (pp.done) continue;
                if (pp.t < t - 1) { pp.done = true; ++g_portAuditStats.expired; continue; }
                if (pp.t != t - 1) continue;
                if (!((((pp.a.dx > 0.f) ? pp.a.dx : curDxF) == gdx) && pp.a.trig == gtrig)) continue;
                portAuditStepPair(pp, [&](const State& s, int input, State& out, uint64_t& key) -> int {
                    if (!model.inputAllowed(s, input, gridNow, K.t)) return -1;
                    bool dead = false;
                    RotNote rot;
                    out = model.advance(s, input, K, dead, &rot);
                    model.noteInput(s, out, input);
                    if (dead) return 0;
                    key = modelKeyOf(out, (long long)t) ^ rules.keyBits(out);
                    return 1;
                });
            }
            g_portAuditPending.erase(std::remove_if(g_portAuditPending.begin(), g_portAuditPending.end(), [](const PortAuditPair& p) { return p.done; }), g_portAuditPending.end());

            long long alive = 0, shared = 0;
            const auto prs = portAuditFind(kids, &alive, &shared);
            g_portAuditStats.kids += alive;
            g_portAuditStats.keyShared += shared;
            g_portAuditStats.pairs += (long long)prs.size();
            for (const auto& pr : prs)
                if (portSeenReal(kids[pr.first].s) || portSeenReal(kids[pr.second].s)) ++g_portAuditStats.pairsReal;
            if (!prs.empty()) ++g_portAuditStats.layers;
            static long long auditLayerT = -1;
            static int auditTaken = 0;
            if (auditLayerT != t) { auditLayerT = t; auditTaken = 0; }
            for (const auto& pr : prs) {
                if (auditTaken >= g_portAuditSample) break;
                PortAuditPair np;
                np.a = kids[pr.first].s;
                np.b = kids[pr.second].s;
                np.t = t;
                g_portAuditPending.push_back(np);
                ++auditTaken;
                ++g_portAuditStats.sampled;
            }
        }
        if (g_clearProbe) {
            clearKids.clear();
            for (size_t i = 0; i < kids.size(); ++i) {
                if (kidFlag[i] != 2) continue;
                const State& c = kids[i].s;

                if (c.frame != 0) { ++g_clear.framesSkipped; continue; }
                const double px = (double)c.xAbs, py = (double)c.y;
                ClearSample cs;
                cs.key = kidKeys[i];
                cs.vy = c.vy;
                cs.solid = solidClearance(near, px, py,
                                          playerHalf(c.mode, c.mini != 0),
                                          &g_clear.slopesSkipped);
                cs.haz = hazardClearance(near, px, py,
                                         hazardHalfFor(c.mode, c.mini),
                                         c.mode, c.mini);
                cs.mode = c.mode;
                cs.goal = (uint8_t)(c.frame == 0 && px >= goalX ? 1 : 0);
                clearKids.push_back(cs);
            }
            g_clear.addLayer(clearKids);
        }

        if (g_worldKey) {
            std::vector<std::pair<uint64_t, uint64_t>> kh;
            kh.reserve(kids.size());
            for (const Child& kd : kids) if (kd.valid && !kd.dead) kh.emplace_back(kd.key, kd.s.dxHist);
            const dp::gdtrig::KeyCount kc = dp::gdtrig::countKeys(kh);
            auto& W = g_worldKeyStat;
            const long long gain = kc.kd - kc.k;
            ++W.candGroups; W.candK += kc.k; W.candKD += kc.kd; W.candMaxExtra = std::max(W.candMaxExtra, gain); if (gain > 0) ++W.candGroupsSplit;
            auto& B = W.cb[(long long)t / 2000];
            ++B.layers; B.k += kc.k; B.kd += kc.kd; B.maxExtra = std::max(B.maxExtra, gain);
        }

        if (g_camy) {
            std::vector<std::pair<uint64_t, float>> kc;
            kc.reserve(kids.size());
            for (const Child& kd : kids) if (kd.valid && !kd.dead && kd.s.camY > -0.5f) kc.emplace_back(kd.key, kd.s.camY);
            std::sort(kc.begin(), kc.end());
            long long keys = 0, mixed = 0, mixed05 = 0, kidsIn = 0, kidsIn05 = 0; float maxSp = 0.0f;
            for (size_t a = 0; a < kc.size();) {
                size_t b = a + 1;
                while (b < kc.size() && kc[b].first == kc[a].first) ++b;
                ++keys;
                const float sp = kc[b - 1].second - kc[a].second;
                if (sp > 1e-3f) { ++mixed; kidsIn += (long long)(b - a); if (sp > 0.5f) { ++mixed05; kidsIn05 += (long long)(b - a); } maxSp = std::max(maxSp, sp); }
                a = b;
            }
            {
                std::vector<std::pair<uint64_t, float>> sk;
                for (const Child& kd : kids) if (kd.valid && !kd.dead && kd.s.camPortal == 254 && kd.s.camTan > -1e29f && kd.s.camY > -0.5f) sk.emplace_back(kd.key, kd.s.camY);
                std::sort(sk.begin(), sk.end());
                long long sKeys = 0, m005 = 0, m025 = 0, m1 = 0; float maxS = 0.0f;
                for (size_t a = 0; a < sk.size();) {
                    size_t b2 = a + 1; while (b2 < sk.size() && sk[b2].first == sk[a].first) ++b2;
                    if (b2 - a >= 2) { ++sKeys; const float sp = sk[b2 - 1].second - sk[a].second; if (sp > 0.05f) ++m005; if (sp > 0.25f) ++m025; if (sp > 1.0f) ++m1; maxS = std::max(maxS, sp); }
                    a = b2;
                }
                g_camyObs.stChildren += (long long)sk.size(); g_camyObs.stKeys += sKeys; g_camyObs.stMixed005 += m005; g_camyObs.stMixed025 += m025; g_camyObs.stMixed1 += m1;
                const int sms = (int)std::min(1.0e6f, maxS * 1000.0f); if (sms > g_camyObs.stMaxMilli.load()) g_camyObs.stMaxMilli = sms;
            }
            ++g_camyObs.mxGroups; g_camyObs.mxKeys += keys; g_camyObs.mxMixed += mixed; g_camyObs.mxMixed05 += mixed05; g_camyObs.mxKids += kidsIn; g_camyObs.mxKids05 += kidsIn05;
            const int ms = (int)std::min(1.0e6f, maxSp * 1000.0f); if (ms > g_camyObs.mxMaxSpreadMilli.load()) g_camyObs.mxMaxSpreadMilli = ms;
        }

        if (gdcol::g_keyObs) {
            std::vector<std::pair<uint64_t, float>> kr;
            kr.reserve(kids.size());
            for (const Child& kd : kids) if (kd.valid && !kd.dead) kr.emplace_back(kd.key, kd.s.rot);
            std::sort(kr.begin(), kr.end());
            long long keys = 0, mixed = 0, mixedQ = 0, kidsQ = 0, byMode[3] = {0, 0, 0};
            std::vector<float> q;
            for (size_t a = 0; a < kr.size();) {
                size_t b = a + 1;
                while (b < kr.size() && kr[b].first == kr[a].first) ++b;
                ++keys;
                if (b - a >= 2 && kr[b - 1].second != kr[a].second) {
                    ++mixed;
                    q.clear();
                    for (size_t k = a; k < b; ++k) q.push_back(kr[k].second - 90.0f * std::floor(kr[k].second / 90.0f));
                    std::sort(q.begin(), q.end());
                    float gap = q.front() + 90.0f - q.back();
                    for (size_t k = 1; k < q.size(); ++k) gap = std::max(gap, q[k] - q[k - 1]);
                    if (90.0f - gap > 1e-3f) { ++mixedQ; kidsQ += (long long)(b - a); }
                }
                a = b;
            }
            for (const Child& kd : kids) if (kd.valid && !kd.dead) ++byMode[kd.s.mode == 0 ? 0 : kd.s.mode == 2 ? 1 : 2];
            ++g_rotKeyObs.groups; g_rotKeyObs.kids += (long long)kr.size(); g_rotKeyObs.keys += keys; g_rotKeyObs.mixed += mixed; g_rotKeyObs.mixedQ += mixedQ; g_rotKeyObs.kidsQ += kidsQ;
            for (int k = 0; k < 3; ++k) g_rotKeyObs.byMode[k] += byMode[k];
        }

        if (gdcol::g_keyObs) {
            std::vector<uint64_t> k0, k1, k2;
            long long up[3] = {0, 0, 0};
            for (const Child& kd : kids) {
                if (!kd.valid || kd.dead || !kd.s.dual) continue;
                const State& z = kd.s;
                int cls = -1;
                if (z.boost2) {
                    const int m = (int)z.mode2;
                    const bool flies = m == 1 || m == 3 || m == 4 || m == 7, reads = m == 1 || m == 3 || m == 7;
                    const double v = (double)z.vy2, f22 = z.mini2 ? 0.85f : 1.0f;
                    const bool inBand = !z.flip2 ? ((0.0 <= v && v < (double)(8.0f / (float)f22)) || (v <= 0.0 && (double)(-6.4f / (float)f22) < v))
                                                 : ((v <= 0.0 && (double)-(8.0f / (float)f22) < v) || (0.0 <= v && v < (double)-(-6.4f / (float)f22)));
                    cls = (flies && inBand) ? 1 : reads ? 0 : 2;
                    ++up[cls];
                }
                k0.push_back(kd.key);
                k1.push_back(cls >= 0 ? kd.key ^ kKeyBoost2 : kd.key);
                k2.push_back(cls == 1 ? kd.key ^ kKeyBoost2 : kd.key);
            }
            if (!k0.empty()) {
                auto distinct = [](std::vector<uint64_t>& v) { std::sort(v.begin(), v.end()); return (long long)(std::unique(v.begin(), v.end()) - v.begin()); };
                ++g_boost2Obs.groups; g_boost2Obs.dualKids += (long long)k0.size();
                for (int k = 0; k < 3; ++k) g_boost2Obs.up[k] += up[k];
                g_boost2Obs.keys += distinct(k0); g_boost2Obs.keysNoBit += distinct(k1); g_boost2Obs.keysCanon += distinct(k2);
            }
        }

        if (gdcol::g_keyObs) {
            std::vector<uint64_t> k0, k1, k2;
            long long up[3] = {0, 0, 0};
            for (const Child& kd : kids) {
                if (!kd.valid || kd.dead) continue;
                const State& z = kd.s;
                int cls = -1;
                if (z.boost) {
                    const int m = (int)z.mode;
                    const bool flies = m == 1 || m == 3 || m == 4 || m == 7, reads = m == 1 || m == 3 || m == 7;
                    const float f22 = z.mini ? 0.85f : 1.0f;
                    const double v = (double)z.vy;
                    const bool inBoth = (double)(-6.4f / f22) < v && v < (double)-(-6.4f / f22);
                    const bool noRing = z.touchRing[0] < 0 && z.touchRing[1] < 0 && z.touchRing[2] < 0 && z.touchRing[3] < 0;
                    cls = (flies && inBoth && !z.dashing && noRing) ? 1 : reads ? 0 : 2;
                    ++up[cls];
                }
                k0.push_back(kd.key);
                k1.push_back(cls >= 0 ? kd.key ^ kKeyBoost : kd.key);
                k2.push_back(cls == 1 ? kd.key ^ kKeyBoost : kd.key);
            }
            if (!k0.empty()) {
                auto distinct = [](std::vector<uint64_t>& v) { std::sort(v.begin(), v.end()); return (long long)(std::unique(v.begin(), v.end()) - v.begin()); };
                ++g_boost1Obs.groups; g_boost1Obs.kids += (long long)k0.size();
                for (int k = 0; k < 3; ++k) g_boost1Obs.up[k] += up[k];
                g_boost1Obs.keys += distinct(k0); g_boost1Obs.keysNoBit += distinct(k1); g_boost1Obs.keysCanon += distinct(k2);
            }
        }

        if (g_bandPair.on) {
            std::vector<std::tuple<uint64_t, long long, uint8_t>> bp;
            for (const Child& kd : kids) if (kd.valid && !kd.dead) bp.emplace_back(kd.key, std::llround(bandProgress(kd.s.bandAnim) * 1000000.0), kd.s.bandAnim);
            std::sort(bp.begin(), bp.end());
            long long d1 = 0, d2 = 0;
            for (size_t i = 0; i < bp.size(); ++i) {
                const bool newRaw = i == 0 || bp[i] != bp[i - 1];
                const bool newProg = i == 0 || std::get<0>(bp[i]) != std::get<0>(bp[i - 1]) || std::get<1>(bp[i]) != std::get<1>(bp[i - 1]);
                d2 += newRaw; d1 += newProg;
            }
            ++g_bandPair.groups; g_bandPair.kids += (long long)bp.size(); g_bandPair.d1 += d1; g_bandPair.d2 += d2;
            if (d2 > d1) { ++g_bandPair.groupsWithExtra; g_bandPair.maxExtra = std::max(g_bandPair.maxExtra, d2 - d1); }
        }

        if (g_worldTree.on) {
            std::vector<uint64_t> a, f;
            std::vector<std::pair<uint64_t, uint64_t>> pr;
            for (const Child& kd : kids) {
                if (!kd.valid || kd.dead) continue;
                const uint64_t w = worldKeyOf(kd.s, false, true);
                const uint64_t rest = kd.key ^ w;
                a.push_back(rest); pr.emplace_back(w, rest); f.push_back(rest ^ w);
            }
            std::sort(a.begin(), a.end()); a.erase(std::unique(a.begin(), a.end()), a.end());
            std::sort(pr.begin(), pr.end()); pr.erase(std::unique(pr.begin(), pr.end()), pr.end());
            std::sort(f.begin(), f.end()); f.erase(std::unique(f.begin(), f.end()), f.end());
            auto& W2 = g_worldTree;
            ++W2.cGroups; W2.cK += (long long)a.size(); W2.cKW += (long long)pr.size(); W2.cKF += (long long)f.size();
            if (pr.size() != f.size()) ++W2.cGroupsMismatch;
        }

        const size_t qfBefore = nxt.size();
        const bool parDedupe = pool && !dbgHere && g_threads > 1
                               && kids.size() >= 4096;
        if (parDedupe) {
            const size_t nsh = (size_t)g_threads;
            if (shards.size() < nsh) shards.resize(nsh);
            if (evKind.size() < kids.size()) {
                evKind.resize(kids.size(), 0);
                evRec.resize(kids.size(), 0);
            }
            pool->parallelTasks(nsh, [&](size_t si) {
                ShardMap& sm = shards[si];
                sm.clear();
                sm.ensure(kids.size() / nsh + 64);
                for (uint32_t i = 0; i < (uint32_t)kids.size(); ++i) {
                    if (kidFlag[i] != 2) continue;
                    const uint64_t k = kidKeys[i];
                    if ((size_t)((k * 0x9E3779B97F4A7C15ull) >> 32) % nsh != si)
                        continue;
                    const float vy = kids[i].s.vy;
                    uint32_t& ri = sm.at(k);
                    bool accepted = false;
                    if (ri == kNone) {
                        ri = (uint32_t)sm.recs.size();
                        sm.recs.push_back(KeyRec{k, i, kNone, i, i, vy, vy, 0});
                        evKind[i] = (uint8_t)(1 + si);
                        evRec[i] = ri;
                        accepted = true;
                    } else {
                        KeyRec& r = sm.recs[ri];

                        if ((double)vy > (double)r.hiVy + 1e-9) {
                            if (gdcol::g_keyObs && r.hiIdx != r.loIdx) noteDroppedPrev(kids[r.hiIdx].s, kids[i].s);
                            if (r.bOrd == kNone) {
                                r.bOrd = i;
                                r.bWasHi = 1;
                                evKind[i] = (uint8_t)(1 + si);
                                evRec[i] = ri;
                            }
                            r.hiIdx = i;
                            r.hiVy = vy;
                            accepted = true;
                        } else if ((double)vy < (double)r.loVy - 1e-9) {
                            if (gdcol::g_keyObs && r.hiIdx != r.loIdx) noteDroppedPrev(kids[r.loIdx].s, kids[i].s);
                            if (r.bOrd == kNone) {
                                r.bOrd = i;
                                r.bWasHi = 0;
                                evKind[i] = (uint8_t)(1 + si);
                                evRec[i] = ri;
                            }
                            r.loIdx = i;
                            r.loVy = vy;
                            accepted = true;
                        } else if (gdcol::g_keyObs) {
                            noteDroppedPrev(kids[i].s, kids[r.hiIdx].s);
                            if (r.loIdx != r.hiIdx) noteDroppedPrev(kids[i].s, kids[r.loIdx].s);
                        }
                    }

                    if (accepted && rules.reached(kids[i].s)
                        && (sm.goalOrd == kNone
                            || rules.prefer(kids[i].s.tight, sm.goalTight))) {
                        sm.goalOrd = i;
                        sm.goalTight = kids[i].s.tight;
                    }
                }
            });

            for (size_t i = 0; i < kids.size(); ++i) {
                if (!kidFlag[i]) continue;
                ++nBorn;
                if (kidFlag[i] == 1) { ++nDied; if (g_partialPhys) notePhys(cur[gidx[i >> 1]], kids[i].deadKind); }
            }

            for (uint32_t i = 0; i < (uint32_t)kids.size(); ++i) {
                if (!evKind[i]) continue;
                ShardMap& sm = shards[(size_t)evKind[i] - 1];
                const KeyRec& r = sm.recs[evRec[i]];
                evKind[i] = 0;
                uint32_t src;
                if (r.bOrd == kNone) src = r.hiIdx;
                else if (i == r.aOrd) src = r.bWasHi ? r.loIdx : r.hiIdx;
                else src = r.bWasHi ? r.hiIdx : r.loIdx;
                const State& from = cur[gidx[src >> 1]];
                const uint8_t action = (uint8_t)(src & 1);
                arena.push_back(Node{from.parent | ((uint32_t)action << 31)});
                if (checkWanted) arenaMode.push_back(kids[src].s.mode);
                if (lossyOn) { const uint8_t lf = arenaLossy[from.parent]; arenaLossy.push_back(lf); }
                nxt.push_back(kids[src].s);
                nxt.back().parent = (uint32_t)(arena.size() - 1);
                nxt.back().action = action;
                if (action == 1 && heldRide(from)) rideNodes.push_back(nxt.back().parent);
            }
            {

                uint32_t g = kNone;
                uint16_t gt = 0xffff;
                for (size_t si = 0; si < nsh; ++si) {
                    const uint32_t o = shards[si].goalOrd;
                    if (o == kNone) continue;
                    const uint16_t ot = shards[si].goalTight;
                    if (g == kNone || ot < gt || (ot == gt && o < g)) {
                        g = o;
                        gt = ot;
                    }
                }
                if (g != kNone && (!solved || rules.prefer(gt, goalState.tight))) {
                    const State& from = cur[gidx[g >> 1]];
                    const uint8_t action = (uint8_t)(g & 1);
                    arena.push_back(
                        Node{from.parent | ((uint32_t)action << 31)});
                    if (checkWanted) arenaMode.push_back(kids[g].s.mode);
                    if (lossyOn) { const uint8_t lf = arenaLossy[from.parent]; arenaLossy.push_back(lf); }
                    goalState = kids[g].s;
                    goalState.parent = (uint32_t)(arena.size() - 1);
                    goalState.action = action;
                    solved = true;
                }
            }
            if (qfHere) qfoldAccount(qfBefore); if (ffOn) followAccount(qfBefore);
            continue;
        }

        for (size_t i = 0; i < kids.size(); ++i) {
            const Child& kid = kids[i];
            if (!kid.valid) continue;
            const State& s = cur[gidx[i >> 1]];
            const int input = (int)(i & 1);
            const State& c = kid.s;
            const bool dead = kid.dead != 0;
            ++nBorn;
            if (dead) { ++nDied; if (g_partialPhys) notePhys(s, kid.deadKind); }
            {
                if (dbgHere) {

                    char why[128] = "";
                    if (dead) {
                        if (kid.obj)
                            std::snprintf(why, sizeof why,
                                          " %s id=%d type=%d (%.0f,%.0f) %gx%g",
                                          kid.why, kid.obj->id,
                                          (int)kid.obj->type, kid.obj->cx,
                                          kid.obj->cy, kid.obj->hw * 2,
                                          kid.obj->hh * 2);
                        else
                            std::snprintf(why, sizeof why, " %s", kid.why);
                    }

                    char two[160] = "";
                    if (s.dual)
                        std::snprintf(two, sizeof two,
                                      " | p2 (%.3f,%.3f)->(%.3f,%.3f) flip2=%d "
                                      "g2=%d free=%d",
                                      (double)s.y2, (double)s.vy2,
                                      (double)c.y2, (double)c.vy2,
                                      (int)c.flip2, (int)c.grounded2,
                                      (int)c.freeHalf);
                    std::printf("dbg t=%lld in=%d: (%.3f,%.3f)->(%.3f,%.3f) "
                                "x=%.2f mode=%d flip=%d g=%d held=%d dead=%d%s%s\n",
                                t, input, (double)s.y, (double)s.vy, (double)c.y,
                                (double)c.vy, (double)c.xAbs, (int)c.mode,
                                (int)c.flip, (int)c.grounded, (int)s.held,
                                (int)dead, why, two);
                }
                if (!dead) {
                    emitNode = 0;
                    emit(c, s, (uint8_t)input, kid.key);
                    if (emitNode && input == 1 && heldRide(s)) rideNodes.push_back(emitNode);
                }
            }
        }
        if (qfHere) qfoldAccount(qfBefore); if (ffOn) followAccount(qfBefore);
        }

        if (!g_bandPath.empty()) {
            float ylo = 1e9f, yhi = -1e9f;
            double xr = 0;

            struct Cls { uint32_t k; int n; float lo, hi; };
            std::vector<Cls> cs;
            for (const State& s : nxt) {
                ylo = std::min(ylo, s.y);
                yhi = std::max(yhi, s.y);
                xr = std::max(xr, (double)s.xAbs);
                const uint32_t k = ((uint32_t)s.mode << 24)
                                   ^ ((uint32_t)s.mini << 20)
                                   ^ ((uint32_t)s.dual << 16)
                                   ^ (uint32_t)std::lround(s.dx * 1000.0);
                size_t j = 0;
                for (; j < cs.size(); ++j) if (cs[j].k == k) break;
                if (j == cs.size()) cs.push_back({k, 0, 1e9f, -1e9f});
                cs[j].n++;
                cs[j].lo = std::min(cs[j].lo, s.y);
                cs[j].hi = std::max(cs[j].hi, s.y);
            }
            if (!nxt.empty()) {
                BandRow b;
                b.t = t; b.alive = (int)nxt.size();
                b.ylo = ylo; b.yhi = yhi; b.x = (float)xr;

                b.merged = (int)std::max<long long>(
                    0, nBorn - nDied - (long long)nxt.size());
                char buf[64];
                for (const Cls& c : cs) {
                    std::snprintf(buf, sizeof buf, "%u.%u.%u.%u:%d:%.0f:%.0f",
                                  c.k >> 24, (c.k >> 20) & 0xf,
                                  (c.k >> 16) & 0xf, c.k & 0xffff, c.n,
                                  (double)c.lo, (double)c.hi);
                    if (!b.cls.empty()) b.cls += ';';
                    b.cls += buf;
                }
                g_bands.push_back(std::move(b));
            }
        }

        if (!g_touch.empty()) {
            TouchMask m{};
            for (const State& s : nxt) m |= s.trig;
            if (m & ~g_trigReported) {
                for (size_t b = 0; b < g_touch.size(); ++b)
                    if ((m & ~g_trigReported) & touchBit(b))
                        std::printf("triggers: box (%.0f,%.0f) entered at "
                                    "t=%lld\n", g_touch[b].cx, g_touch[b].cy, t);
                g_trigReported |= m;
            }
        }
        ppMark(2);

        bool refPreCap = false;
        State refCarried{};
        if (g_refWatch && g_refLostAt < 0) {
            const char* gate = nullptr;
            char detail[256];
            detail[0] = '\0';
            const auto it = g_refRows.find(t);

            int want = -1;
            if (it != g_refRows.end() && it->second.act >= 0
                && it->second.act < 2 && g_refKidFate[it->second.act] >= 1) {

                want = it->second.act;
            } else {
                for (int a = 0; a < 2 && it != g_refRows.end(); ++a)
                    if (g_refKidFate[a] >= 1 && refMatches(g_refKidState[a],
                                                           it->second))
                        want = a;
            }
            if (g_refParent < 0) {
                gate = "parent-gone";
            } else if (it == g_refRows.end()) {
                gate = "trace-ended";
            } else if (want < 0) {

                gate = "cannot-reproduce";
                snprintf(detail, sizeof(detail),
                         " ref y=%.4f vy=%.4f | kid0 y=%.4f vy=%.4f f=%d"
                         " | kid1 y=%.4f vy=%.4f f=%d",
                         it->second.y, it->second.vy,
                         (double)g_refKidState[0].y, (double)g_refKidState[0].vy,
                         g_refKidFate[0],
                         (double)g_refKidState[1].y, (double)g_refKidState[1].vy,
                         g_refKidFate[1]);
            } else if (g_refKidFate[want] == 2
                       && !refMatches(g_refKidState[want], it->second)) {

                gate = "cannot-reproduce";
                snprintf(detail, sizeof(detail),
                         " act=%d ref y=%.4f vy=%.4f flip=%d fr=%d | kid y=%.4f "
                         "vy=%.4f flip=%d fr=%d", want, it->second.y,
                         it->second.vy, it->second.flip, it->second.frame,
                         (double)g_refKidState[want].y,
                         (double)g_refKidState[want].vy,
                         (int)g_refKidState[want].flip,
                         (int)g_refKidState[want].frame);
            } else if (g_refKidFate[want] == 1) {
                gate = "kill";
                snprintf(detail, sizeof(detail), " rule=%s action=%d",
                         *g_refKidWhy[want] ? g_refKidWhy[want] : "(unnamed)",
                         want);
            } else {
                const int idx = refFindExact(nxt, g_refKidState[want]);
                if (idx >= 0) {
                    g_refParent = idx;
                    refPreCap = true;
                } else {

                    gate = "dedupe";
                    const int alt = refNearestInCell(nxt, g_refKidKey[want],
                                                     g_refKidState[want],
                                                     [t, &rules](const State& st) {
                                                         return modelKeyOf(st, (long long)t) ^ rules.keyBits(st);
                                                     });
                    int n = 0;
                    for (const State& s : nxt)
                        if ((modelKeyOf(s, (long long)t) ^ rules.keyBits(s)) == g_refKidKey[want]) ++n;

                    bool adopted = false;

                    for (size_t si = 0; si < nxt.size() && !adopted; ++si) {
                        if ((modelKeyOf(nxt[si], (long long)t) ^ rules.keyBits(nxt[si])) != g_refKidKey[want]) continue;
                        State a = nxt[si], b = g_refKidState[want];

                        std::string diff;
                        if (a.action != b.action) diff += " action";
                        if (std::memcmp(a.fireB, b.fireB, sizeof(a.fireB)) != 0) diff += " fireB";
                        if (a.trigT != b.trigT) diff += " trigT";
                        if (a.tight != b.tight) diff += " tight";
                        if (a.rot != b.rot || a.rotNeg != b.rotNeg || a.rotStep != b.rotStep
                            || a.rotBoost != b.rotBoost)
                            diff += " rot";
                        if (a.groundUid != b.groundUid) diff += " groundUid";
                        a.parent = b.parent = 0;
                        a.action = b.action = 0;
                        std::memcpy(a.fireB, b.fireB, sizeof(a.fireB));
                        a.trigT = b.trigT;
                        a.tight = b.tight;

                        const bool rotDiff = a.rot != b.rot || a.rotNeg != b.rotNeg
                                             || a.rotStep != b.rotStep || a.rotBoost != b.rotBoost;
                        a.rot = b.rot; a.rotNeg = b.rotNeg; a.rotStep = b.rotStep;
                        a.rotBoost = b.rotBoost;

                        const bool tieDiff = a.groundUid != b.groundUid;
                        a.groundUid = b.groundUid;
                        (void)rotDiff; (void)tieDiff;

                        if (g_refAdoptMem) {
                            if (a.jumpBuf != b.jumpBuf) diff += " jumpBuf";
                            if (a.usedOrb != b.usedOrb || a.usedOrb2 != b.usedOrb2
                                || a.usedOrbOld != b.usedOrbOld || a.usedOrbOld2 != b.usedOrbOld2
                                || std::memcmp(a.usedOrbHist, b.usedOrbHist, sizeof(a.usedOrbHist)) != 0
                                || std::memcmp(a.usedOrbHist2, b.usedOrbHist2, sizeof(a.usedOrbHist2)) != 0)
                                diff += " usedOrb";
                            a.jumpBuf = b.jumpBuf;
                            a.jumpBuf2 = b.jumpBuf2;
                            a.usedOrb = b.usedOrb; a.usedOrb2 = b.usedOrb2;
                            a.usedOrbOld = b.usedOrbOld; a.usedOrbOld2 = b.usedOrbOld2;
                            std::memcpy(a.usedOrbHist, b.usedOrbHist, sizeof(a.usedOrbHist));
                            std::memcpy(a.usedOrbHist2, b.usedOrbHist2, sizeof(a.usedOrbHist2));
                        }
                        if (g_refAdoptSl) {
                            for (int p = 0; p < 2; ++p) {
                                const gdcol::ShadowLite* x = gdcol::slOf(p ? nxt[si].slRef2 : nxt[si].slRef);
                                const gdcol::ShadowLite* y = gdcol::slOf(p ? g_refKidState[want].slRef2 : g_refKidState[want].slRef);
                                std::string nm;
                                if (x && y && slDiffBenign(*x, *y, nm)) {
                                    if (p) a.slRef2 = b.slRef2; else a.slRef = b.slRef;
                                    if (!nm.empty()) diff += std::string(" shadow") + (p ? "2:" : "1:") + nm;
                                }
                            }
                        }
                        if (std::memcmp(&a, &b, sizeof(State)) == 0 && !g_refAdopt) {
                            std::printf("refwatch: merge t=%lld the survivor differs only in:%s "
                                        "(--refadopt would carry on with it)\n", t, diff.c_str());
                        } else if (std::memcmp(&a, &b, sizeof(State)) == 0) {
                            std::printf("refwatch: ADOPT t=%lld a SUBSTITUTE from here, differing in:%s\n",
                                        t, diff.c_str());
                            if (g_refAdoptT < 0) g_refAdoptT = t;
                            for (const char* fld : {"action", "fireB", "trigT", "tight", "rot", "groundUid",
                                                    "jumpBuf", "usedOrb"})
                                if (diff.find(std::string(" ") + fld) != std::string::npos
                                    && g_refAdoptFields.find(fld) == std::string::npos)
                                    g_refAdoptFields += std::string(" ") + fld;
                            g_refParent = (int)si;
                            refPreCap = true;
                            gate = nullptr;
                            adopted = true;
                        } else {
                            const unsigned char* pa = reinterpret_cast<const unsigned char*>(&a);
                            const unsigned char* pb = reinterpret_cast<const unsigned char*>(&b);
                            std::printf("refwatch: cell-mate %zu trig 0x%llx/0x%llx differs at:", si,
                                        (unsigned long long)nxt[si].trig.word(0),
                                        (unsigned long long)g_refKidState[want].trig.word(0));
                            int nd = 0;
                            for (size_t o = 0; o < sizeof(State) && nd < 16; ++o)
                                if (pa[o] != pb[o]) { std::printf(" %zu", o); ++nd; }
                            std::printf("\n");

                            const gdcol::ShadowLite* sa1 = gdcol::slOf(nxt[si].slRef);
                            const gdcol::ShadowLite* sb1 = gdcol::slOf(g_refKidState[want].slRef);
                            if (sa1 && sb1) std::printf("refwatch: cell-mate %zu shadow(p1) differs:%s\n", si, slDiffNames(*sa1, *sb1).c_str());
                            else std::printf("refwatch: cell-mate %zu shadow(p1) block %s\n", si, (!sa1 && !sb1) ? "absent on both" : (!sa1 ? "absent on the survivor" : "absent on the reference"));
                            const gdcol::ShadowLite* sa2 = gdcol::slOf(nxt[si].slRef2);
                            const gdcol::ShadowLite* sb2 = gdcol::slOf(g_refKidState[want].slRef2);
                            if (sa2 && sb2) std::printf("refwatch: cell-mate %zu shadow(p2) differs:%s\n", si, slDiffNames(*sa2, *sb2).c_str());
                        }
                    }
                    if (adopted) {
                    } else if (alt < 0) {
                        snprintf(detail, sizeof(detail), " cell-gone");
                    } else {
                        g_refDriftY = std::fabs((double)nxt[(size_t)alt].y
                                                - (double)g_refKidState[want].y);
                        g_refDriftVy = std::fabs((double)nxt[(size_t)alt].vy
                                                 - (double)g_refKidState[want].vy);
                        snprintf(detail, sizeof(detail),
                                 " cell=%d action=%d ref y=%.4f vy=%.4f "
                                 "kept y=%.4f vy=%.4f", n, want,
                                 (double)g_refKidState[want].y,
                                 (double)g_refKidState[want].vy,
                                 (double)nxt[(size_t)alt].y,
                                 (double)nxt[(size_t)alt].vy);
                    }
                }
            }
            if (refPreCap) refCarried = nxt[(size_t)g_refParent];
            if (gate) {
                std::printf("refwatch: LOST t=%lld gate=%s%s "
                            "dy=%.3f dvy=%.3f alive=%zu\n",
                            t, gate, detail, g_refDriftY,
                            g_refDriftVy, nxt.size());
                g_refLostAt = t;
            }
        }
        maxAlive = std::max(maxAlive, nxt.size());
        const bool censusHere = g_searchCensus > 0 && ((t - t0) % g_searchCensus) == 0;
        if (g_searchCensus > 0 || g_censusLayersOn) census.layer(nxt, (long long)t, curDxF, nBorn, nDied, censusHere);

        const size_t capNow = capAtX(bestX);
        g_outcome.workStates += (long long)std::min(nxt.size(), capNow);
        const size_t qfPre = nxt.size();

        std::vector<uint32_t> cellPool;
        std::vector<uint32_t> cellOf;
        bool overCap = nxt.size() > capNow;

        const bool pairCells = g_capHoldPair;
        if (overCap && ((g_heldCellCap && g_heldAll) || pairCells)) {

            const size_t n = nxt.size();
            std::vector<std::pair<uint64_t, uint32_t>> ck(n);
            auto keyAt = [&](size_t i) {
                State s = nxt[i];
                if (pairCells) {
                    uint32_t yb, vyb;
                    static_assert(sizeof s.y == 4 && sizeof s.vy == 4, "float body");
                    std::memcpy(&yb, &s.y, 4);
                    std::memcpy(&vyb, &s.vy, 4);
                    const uint64_t k =
                        ((uint64_t)(arena[s.parent].parent() + 1) * 0x9E3779B97F4A7C15ull)
                        ^ ((((uint64_t)yb << 32) | vyb) * 0xBF58476D1CE4E5B9ull)
                        ^ (((uint64_t)s.grounded << 1 | (uint64_t)s.mode << 8 | (uint64_t)s.mini << 16
                            | (uint64_t)s.flip << 24 | (uint64_t)s.dual << 32) * 0x94D049BB133111EBull);
                    ck[i] = {k, (uint32_t)i};
                    return;
                }
                s.held = 0;
                s.jumpBuf = 0;
                ck[i] = {modelKeyOf(s, (long long)t) ^ rules.keyBits(s), (uint32_t)i};
            };
            if (pool && n >= 512) pool->parallelFor(n, keyAt);
            else for (size_t i = 0; i < n; ++i) keyAt(i);
            std::sort(ck.begin(), ck.end());
            cellOf.resize(n);
            for (size_t j = 0; j < n; ++j) {
                const uint32_t rep = (j > 0 && ck[j].first == ck[j - 1].first)
                                         ? cellOf[ck[j - 1].second] : ck[j].second;
                cellOf[ck[j].second] = rep;
                if (rep == ck[j].second) cellPool.push_back(rep);
            }
            std::sort(cellPool.begin(), cellPool.end());
            overCap = cellPool.size() > capNow;
            if (overCap) ++cellCuts;
            else ++cellSpared;
        }

        if (overCap && cellOf.empty() && !rideNodes.empty()) {
            const size_t n = nxt.size();
            auto bodyKey = [](const State& q) -> uint64_t {
                uint32_t xb, yb, vb;
                static_assert(sizeof q.xAbs == 4 && sizeof q.y == 4 && sizeof q.vy == 4, "float body");
                std::memcpy(&xb, &q.xAbs, 4); std::memcpy(&yb, &q.y, 4); std::memcpy(&vb, &q.vy, 4);
                return ((((uint64_t)yb << 32) | vb) * 0xBF58476D1CE4E5B9ull) ^ ((uint64_t)xb * 0x9E3779B97F4A7C15ull)
                       ^ (((uint64_t)q.mode | (uint64_t)q.mini << 8 | (uint64_t)q.flip << 16 | (uint64_t)q.dual << 24 | (uint64_t)q.frame << 32 | (uint64_t)q.grounded << 40) * 0x94D049BB133111EBull);
            };
            auto sameBody = [](const State& a, const State& b) {
                return a.xAbs == b.xAbs && a.y == b.y && a.vy == b.vy && a.mode == b.mode && a.mini == b.mini && a.flip == b.flip && a.dual == b.dual && a.frame == b.frame && a.grounded == b.grounded;
            };
            std::vector<uint8_t> isRide(n, 0);
            std::unordered_map<uint64_t, uint32_t> body;
            for (size_t i = 0; i < n; ++i) {
                isRide[i] = std::binary_search(rideNodes.begin(), rideNodes.end(), nxt[i].parent) ? 1 : 0;
                if (!isRide[i]) body.emplace(bodyKey(nxt[i]), (uint32_t)i);
            }
            cellOf.resize(n);
            for (size_t i = 0; i < n; ++i) {
                cellOf[i] = (uint32_t)i;
                if (isRide[i]) {
                    const auto it = body.find(bodyKey(nxt[i]));
                    if (it != body.end() && sameBody(nxt[it->second], nxt[i])) cellOf[i] = it->second;
                }
                if (cellOf[i] == (uint32_t)i) cellPool.push_back((uint32_t)i);
            }
            overCap = cellPool.size() > capNow;
            if (!overCap) { cellOf.clear(); cellPool.clear(); }
        }
        rideNodes.clear();
        const bool cellCap = !cellOf.empty();
        if (overCap) {
            ++capHits;
            if (e.outcome.capHitX0 < 0.0) e.outcome.capHitX0 = (double)bestX;

            if (g_lossy.firstCapT < 0) g_lossy.firstCapT = (long long)t;
            g_lossy.lastCapT = (long long)t;
            ++g_lossy.capLayers;
            if (!cellCap) capDropped += (long long)(nxt.size() - capNow);
            if (!g_bandPath.empty() && !g_bands.empty() && g_bands.back().t == t)
                g_bands.back().capdrop = (int)((cellCap ? cellPool.size() : nxt.size()) - capNow);

            const bool bandClass = rules.bandClass();
            auto coinWinCell = [&rules](const State& s) -> uint64_t { return rules.winCell(s); };

            auto holdOf = [](const State& s) -> uint64_t {
                const gdcol::ShadowLite* p = gdcol::slOf(s.slRef);
                return (p && (p->flags & gdcol::kSlValid)) ? (uint64_t)p->hold : 0;
            };
            auto classOf = [bandClass, &coinWinCell, &rules, &holdOf](const State& s) {
                return coinWinCell(s) ^ ((uint64_t)s.mode << 32) ^ ((uint64_t)s.mini << 24)
                       ^ ((uint64_t)s.flip << 16) ^ ((uint64_t)s.dual << 8)

                       ^ rules.classBits(s)

                       ^ ((bandClass && bandClamps(s)) ? ((uint64_t)(uint32_t)(int32_t)
                              std::lround((double)s.bandCeil) << 48) : 0)

                       ^ (bandClass ? (s.trig & g_actMask).word(0) * 0x94D049BB133111EBull
                                    : 0)

                       ^ (g_capBoxClass ? (s.trig & g_touchOffMask).word(0) * 0xD6E8FEB86659FD93ull : 0)
                       ^ (uint64_t)(uint32_t)std::lround(s.dx * 1000.0)

                       ^ ((uint64_t)s.dashing << 40)

                       ^ (g_capHoldClass ? (holdOf(s) << 44) : 0)

                       ^ ((uint64_t)(((s.taps >> 7) & 1u) | (((s.tapsX[0] >> 7) & 1u) << 1) | (((s.tapsX[1] >> 7) & 1u) << 2) | (((s.tapsX[2] >> 7) & 1u) << 3))
                          * 0xC2B2AE3D27D4EB4Full);
            };
            std::vector<uint64_t> cls;
            std::vector<std::vector<uint32_t>> byCls;
            const size_t popN = cellCap ? cellPool.size() : nxt.size();
            for (size_t p = 0; p < popN; ++p) {
                const uint32_t i = cellCap ? cellPool[p] : (uint32_t)p;
                const uint64_t k = classOf(nxt[i]);
                size_t j = 0;
                for (; j < cls.size(); ++j) if (cls[j] == k) break;
                if (j == cls.size()) { cls.push_back(k); byCls.push_back({}); }
                byCls[j].push_back(i);
            }

            std::vector<size_t> ord(byCls.size());
            for (size_t i = 0; i < ord.size(); ++i) ord[i] = i;
            std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) {
                return byCls[a].size() < byCls[b].size();
            });
            std::vector<uint32_t> keepIdx;
            keepIdx.reserve(capNow);
            size_t left = capNow;
            std::vector<uint8_t> clsThinned;
            if (lossyOn) clsThinned.assign(byCls.size(), 0);
            for (size_t n = 0; n < ord.size(); ++n) {
                const std::vector<uint32_t>& v = byCls[ord[n]];
                const size_t fair = left / (ord.size() - n);
                const size_t take = std::min(v.size(), fair);
                if (lossyOn && take < v.size()) clsThinned[ord[n]] = 1;
                if (take == v.size()) {
                    keepIdx.insert(keepIdx.end(), v.begin(), v.end());
                } else if (g_capEnvelope && take >= 3) {

                    auto lower = [&](uint32_t a, uint32_t b) {
                        if (nxt[a].y != nxt[b].y) return nxt[a].y < nxt[b].y;
                        if (nxt[a].vy != nxt[b].vy) return nxt[a].vy < nxt[b].vy;
                        return a < b;
                    };
                    size_t lo = 0, hi = 0;
                    for (size_t k = 1; k < v.size(); ++k) {
                        if (lower(v[k], v[lo])) lo = k;
                        if (lower(v[hi], v[k])) hi = k;
                    }
                    keepIdx.push_back(v[lo]);
                    keepIdx.push_back(v[hi]);
                    std::vector<uint32_t> rest;
                    rest.reserve(v.size() - 2);
                    for (size_t k = 0; k < v.size(); ++k)
                        if (k != lo && k != hi) rest.push_back(v[k]);
                    const double stride = (double)rest.size() / (double)(take - 2);
                    for (double i = 0; (size_t)i < rest.size(); i += stride)
                        keepIdx.push_back(rest[(size_t)i]);
                } else if (take > 0) {
                    const double stride = (double)v.size() / (double)take;
                    for (double i = 0; (size_t)i < v.size() && take > 0; i += stride)
                        keepIdx.push_back(v[(size_t)i]);
                }
                left -= std::min(left, take);
            }

            auto withTwins = [&](std::vector<uint32_t>& idx) {
                if (!cellCap) return;
                std::vector<uint8_t> pick(nxt.size(), 0);
                for (uint32_t i : idx) pick[i] = 1;
                idx.clear();
                if (g_heldCellTwins <= 0 || pairCells) {
                    for (uint32_t i = 0; i < (uint32_t)nxt.size(); ++i)
                        if (pick[cellOf[i]]) idx.push_back(i);
                    return;
                }

                std::vector<uint8_t> kept(nxt.size(), 0);
                std::vector<int> nOf(nxt.size(), 0);
                for (int pass = 0; pass < 3; ++pass)
                    for (uint32_t i = 0; i < (uint32_t)nxt.size(); ++i) {
                        const uint32_t r = cellOf[i];
                        if (!pick[r] || kept[i] || nOf[r] >= g_heldCellTwins) continue;
                        if (pass == 0 && i != r) continue;
                        if (pass == 1 && nxt[i].held == nxt[r].held) continue;
                        kept[i] = 1;
                        ++nOf[r];
                        idx.push_back(i);
                    }
                std::sort(idx.begin(), idx.end());
            };
            const size_t cellsKept = keepIdx.size();
            withTwins(keepIdx);
            if (cellCap) {
                capDropped += (long long)(nxt.size() - keepIdx.size());
                cellTwinsKept += (long long)(keepIdx.size() - cellsKept);
            }
            std::sort(keepIdx.begin(), keepIdx.end());
            if (lossyOn) {

                std::vector<int32_t> clsOfIdx(nxt.size(), -1);
                for (size_t c = 0; c < byCls.size(); ++c) for (uint32_t i : byCls[c]) clsOfIdx[i] = (int32_t)c;
                for (uint32_t i : keepIdx) {
                    const uint32_t rep = cellCap ? cellOf[i] : i;
                    const int32_t c = clsOfIdx[rep];
                    if (c >= 0 && clsThinned[(size_t)c]) arenaLossy[nxt[i].parent] = 1;
                }
            }
            if (g_capAudit) capAuditLayer(t, nxt, keepIdx);

            if (g_searchCensus > 0 || g_censusLayersOn) census.cap(nxt.size(), capNow, nDied);
            if (censusHere) {
                std::vector<uint32_t> altIdx;
                size_t leftA = capNow;
                for (size_t n = 0; n < ord.size(); ++n) {
                    std::vector<uint32_t> v = byCls[ord[n]];
                    std::sort(v.begin(), v.end(), [&](uint32_t a, uint32_t b) {
                        if (nxt[a].y != nxt[b].y) return nxt[a].y < nxt[b].y;
                        if (nxt[a].vy != nxt[b].vy) return nxt[a].vy < nxt[b].vy;
                        return a < b;
                    });
                    const size_t fair = leftA / (ord.size() - n);
                    const size_t take = std::min(v.size(), fair);
                    if (take == v.size()) {
                        altIdx.insert(altIdx.end(), v.begin(), v.end());
                    } else if (take > 0) {
                        const double stride = (double)v.size() / (double)take;
                        for (double i = 0; (size_t)i < v.size() && take > 0; i += stride)
                            altIdx.push_back(v[(size_t)i]);
                    }
                    leftA -= std::min(leftA, take);
                }
                withTwins(altIdx);
                census.coverage(nxt, keepIdx, altIdx, curDxF);
            }
            std::vector<State> kept;
            kept.reserve(keepIdx.size());
            for (uint32_t i : keepIdx) kept.push_back(nxt[i]);
            nxt.swap(kept);

            if (g_refWatch && g_refLostAt < 0 && refPreCap) {
                const int idx = refFindExact(nxt, refCarried);
                if (idx < 0) {
                    std::printf("refwatch: LOST t=%lld gate=cap alive=%zu "
                                "cap=%zu\n",
                                t, nxt.size(), capNow);
                    g_refLostAt = t;
                } else {
                    g_refParent = idx;
                }
            }
        }
        if (lossyOn && !nxt.empty()) {
            size_t nl = 0;
            for (const State& s : nxt) nl += arenaLossy[s.parent];
            if (g_lossy.tail.size() >= LossyStat::kTail) g_lossy.tail.erase(g_lossy.tail.begin());
            g_lossy.tail.push_back({(long long)t, nxt.size(), nl, qfPre});
        }

        if (cellCap) g_outcome.workStates += (long long)nxt.size() - (long long)std::min(qfPre, capNow);
        if (g_searchCensus > 0 || g_censusLayersOn) census.kept(nxt);

        if (g_clearProbe && solved) measureGoalDiversity(nxt, arena, goalX);
        if (g_rjOn) {
            if ((long long)t == g_rjAfter) {
                const auto rr = g_rjRows.find((long long)t);
                const int oi = rr == g_rjRows.end() ? -1 : refFind(nxt, rr->second);
                g_rjOldNode = oi >= 0 ? nxt[(size_t)oi].parent : 0xffffffffu;
                std::printf("rejoin: the old path is %s the frontier at its death tick %lld\n",
                            oi >= 0 ? "in" : "NOT in", (long long)t);
            }
            const long long tt = (long long)t;
            const int ji = rejoinLayer(nxt, tt, [&](const State& s) {
                if (g_rjOldNode == 0xffffffffu) return false;
                uint32_t n = s.parent;
                for (long long k = tt; k > g_rjAfter; --k) n = arena[n].parent();
                return n == g_rjOldNode;
            }, [&](const State& s, const RefRow& r) {
                return !g_rjFull || (r.haveKey && (modelKeyOf(s, tt) ^ rules.keyBits(s)) == r.key);
            });

            long long rjEndT = -1; double rjEndX = 0.0;
            const bool rjGoesOn = ji >= 0 && rejoinTailReaches(tt, (double)goalX, horizon > 0 ? (long long)t0 + (long long)horizon : 0, &rjEndT, &rjEndX);
            if (g_rjUse && ji >= 0 && !solved && !rjGoesOn) {
                if (g_rjCall.shortN++ == 0) { g_rjCall.shortT = tt; g_rjCall.shortEndT = rjEndT; }
                if (g_outcome.rejoinShortN++ == 0) {
                    g_outcome.rejoinShortT = tt; g_outcome.rejoinShortEndT = rjEndT;
                    std::printf("rejoin: NOT joined at t=%lld: the old plan's inputs end at t=%lld x=%.1f, short of the goal (x %.1f) and of this call's end\n",
                                tt, rjEndT, rjEndX, (double)goalX);
                }
            }

            const State* rjS = ji >= 0 ? &nxt[(size_t)ji] : nullptr;
            const bool rjCoins = rules.rejoinOk(rjS);
            if (g_rjUse && ji >= 0 && !solved && rjGoesOn && rjCoins) {
                solved = true;
                goalState = nxt[(size_t)ji];
                planCut = 0;
                g_rjJoinT = tt;
                g_outcome.rejoinT = tt;
                bestT = tt;
                std::printf("rejoin: JOINED the old plan at t=%lld (%lld ticks past its death), "
                            "stopping the search here\n", tt, tt - g_rjAfter);
                break;
            }
        }
        if (ffOn && ffMixed)
            std::printf("followfmerge: t=%lld alive=%lld keys=%lld mixed=%lld lost=%lld spread=%.3f wmixed=%lld wlost=%lld wspread=%.3f\n", (long long)t, ffAlive, ffKeys, ffMixed, ffLost, ffSpread, ffWMixed, ffWLost, ffWSpread);
        if (qfHere)
            std::printf("qfold: t=%lld frontier=%zu kept=%zu lostq=%lld keys=%lld\n",
                        (long long)t, qfPre, nxt.size(), qfLost, qfKeys);

        if ((g_waveTidy > 0.0 || g_waveToggle > 0)
            && std::any_of(nxt.begin(), nxt.end(), [](const State& s) { return s.mode == 4; }))
            std::stable_sort(nxt.begin(), nxt.end(),
                             [](const State& a, const State& b) { return a.tight < b.tight; });

        if (g_canonOrder && nxt.size() > 1) {
            if (g_canonShuffle) { std::mt19937 rng((uint32_t)g_canonShuffle * 2654435761u + (uint32_t)t); std::shuffle(nxt.begin(), nxt.end(), rng); }
            struct CK { uint64_t k; float y, vy; double x; uint32_t i; };
            std::vector<CK> ck(nxt.size());
            for (size_t i = 0; i < nxt.size(); ++i) ck[i] = {modelKeyOf(nxt[i], (long long)t) ^ rules.keyBits(nxt[i]), nxt[i].y, nxt[i].vy, (double)nxt[i].xAbs, (uint32_t)i};
            const bool yFirst = g_canonOrder == 2;
            std::stable_sort(ck.begin(), ck.end(), [yFirst, &nxt](const CK& a, const CK& b) {
                if (!yFirst && a.k != b.k) return a.k < b.k;
                if (a.y != b.y) return a.y < b.y;
                if (a.vy != b.vy) return a.vy < b.vy;
                if (a.x != b.x) return a.x < b.x;
                if (yFirst && a.k != b.k) return a.k < b.k;

                const State& sa = nxt[a.i]; const State& sb = nxt[b.i];
                if (sa.bandAnim != sb.bandAnim) return sa.bandAnim < sb.bandAnim;
                if (sa.tight != sb.tight) return sa.tight < sb.tight;
                const int c = std::memcmp(&sa.portSeen, &sb.portSeen, sizeof sa.portSeen);
                if (c != 0) return c < 0;
                return sa.parent < sb.parent;
            });
            std::vector<State> sorted;
            sorted.reserve(nxt.size());
            for (const CK& c : ck) sorted.push_back(nxt[c.i]);
            ++g_canonStat.layers;
            g_canonStat.states += (long long)sorted.size();
            for (size_t i = 1; i < ck.size(); ++i)
                if (ck[i].k == ck[i - 1].k && ck[i].y == ck[i - 1].y && ck[i].vy == ck[i - 1].vy && ck[i].x == ck[i - 1].x) {
                    ++g_canonStat.tiePairs;
                    if (std::memcmp(&sorted[i], &sorted[i - 1], sizeof(State)) != 0) ++g_canonStat.tieDiff;
                    { const unsigned char* pa = (const unsigned char*)&sorted[i]; const unsigned char* pb = (const unsigned char*)&sorted[i - 1];
                      for (size_t w = 0; w < sizeof(State) / 4 && w < 128; ++w) if (std::memcmp(pa + w * 4, pb + w * 4, 4) != 0) ++g_canonStat.wordDiff[w]; }
                }
            nxt.swap(sorted);
        }
        if (g_worldTable.on) { g_worldTable.withTog = true; g_worldTable.layer((long long)t, nxt, arena); }

        if (g_worldKey && !nxt.empty()) {
            std::vector<uint64_t> a, b;
            a.reserve(nxt.size()); b.reserve(nxt.size());
            for (const State& s : nxt) {
                const uint64_t mk = modelKeyOf(s, (long long)t) ^ rules.keyBits(s);
                a.push_back(mk);
                uint64_t h = mk ^ (s.dxHist + 0x9e3779b97f4a7c15ULL + (mk << 6) + (mk >> 2));
                b.push_back(h * 0xff51afd7ed558ccdULL);
            }
            std::sort(a.begin(), a.end()); a.erase(std::unique(a.begin(), a.end()), a.end());
            std::sort(b.begin(), b.end()); b.erase(std::unique(b.begin(), b.end()), b.end());
            auto& W = g_worldKeyStat;
            const long long gain = (long long)b.size() - (long long)a.size();
            ++W.layers; W.states += (long long)nxt.size(); W.k += (long long)a.size(); W.kd += (long long)b.size();
            W.maxExtra = std::max(W.maxExtra, gain); if (gain > 0) ++W.layersSplit;
            auto& B = W.b[(long long)t / 2000];
            ++B.layers; B.states += (long long)nxt.size(); B.k += (long long)a.size(); B.kd += (long long)b.size(); B.maxExtra = std::max(B.maxExtra, gain);
        }
        if (!g_layerDigestPath.empty()) {
            if (!g_layerDigestFile && layerDigestCall((long long)t0)) {
                static int ldSeq1 = 0;
                g_layerDigestFile = std::fopen(layerDigestName(g_layerDigestPath, (long long)t0, ldSeq1).c_str(), "w");
                if (g_layerDigestFile) std::fprintf(g_layerDigestFile, "# layerdigest v1: rung,t,n,sum,xor,ymin,ymax\n");
            }
            if (g_layerDigestFile) {
                if ((long long)t <= g_ldLastT) ++g_ldRung;
                g_ldLastT = (long long)t;
                auto mix = [](uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; };
                uint64_t sum = 0, xr = 0;
                float ymin = 1e30f, ymax = -1e30f;
                for (const State& s : nxt) {
                    const uint64_t h = layerStateFingerprint(s, modelKeyOf(s, (long long)t) ^ rules.keyBits(s));
                    sum += h; xr ^= h;
                    if (s.y < ymin) ymin = s.y;
                    if (s.y > ymax) ymax = s.y;
                }
                std::fprintf(g_layerDigestFile, "%lld,%lld,%zu,%016llx,%016llx,%.9g,%.9g\n", g_ldRung, (long long)t, nxt.size(), (unsigned long long)sum, (unsigned long long)xr, (double)ymin, (double)ymax);
                std::fflush(g_layerDigestFile);
            }
        }

        if (!g_layerDigest2Path.empty()) {
            if (!g_layerDigest2File && layerDigestCall((long long)t0)) {
                static int ldSeq2 = 0;
                g_layerDigest2Name = layerDigestName(g_layerDigest2Path, (long long)t0, ldSeq2);
                g_layerDigest2File = std::fopen(g_layerDigest2Name.c_str(), "w");
                if (g_layerDigest2File) { std::fprintf(g_layerDigest2File, "# layerdigest v2: rung,t,n,hashA,hashB\n"); stser::writeFieldsJson(g_layerDigest2Name + ".fields.json"); }
            }
            if (g_layerDigest2File) {
                if ((long long)t <= g_ld2LastT) ++g_ld2Rung;
                g_ld2LastT = (long long)t;
                std::vector<std::vector<uint8_t>> recs;
                stser::layerRecords(nxt, recs);
                const stser::Dig128 dg = stser::layerDigest(recs);
                std::fprintf(g_layerDigest2File, "%lld,%lld,%zu,%016llx,%016llx\n", g_ld2Rung, (long long)t, nxt.size(), (unsigned long long)dg.a, (unsigned long long)dg.b);
                std::fflush(g_layerDigest2File);
                if (std::find(g_layerBytes2T.begin(), g_layerBytes2T.end(), (long long)t) != g_layerBytes2T.end()) {
                    const std::string bp = g_layerDigest2Name + ".t" + std::to_string((long long)t) + ".r" + std::to_string(g_ld2Rung) + ".bin";
                    if (std::FILE* bf = std::fopen(bp.c_str(), "wb")) {
                        const uint32_t magic = 0x324c4447u, n = (uint32_t)recs.size();
                        const int64_t tt = (int64_t)t;
                        std::fwrite(&magic, 4, 1, bf); std::fwrite(&tt, 8, 1, bf); std::fwrite(&n, 4, 1, bf);
                        for (const auto& rc : recs) { const uint32_t len = (uint32_t)rc.size(); std::fwrite(&len, 4, 1, bf); std::fwrite(rc.data(), 1, rc.size(), bf); }
                        std::fclose(bf);
                    }
                }
            }
        }
        prevAlive = cur.size();
        cur.swap(nxt);

        if (gdcol::g_slStore) {
            const auto gc0 = g_phaseProf ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point();
            gdcol::g_slStore->gc(cur);
            if (g_phaseProf) g_ppSlGcNs += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - gc0).count();
        }
        nBornPrev = nBorn;
        nDiedPrev = nDied;
        lyPhysPrev = lyPhys; lyPrunePrev = lyPrune;

        double x = 0.0;
        for (const State& s : cur) x = std::max(x, (double)s.xAbs);
        if (!cur.empty()) { bestT = t; bestX = x; }
        if (g_partialByX)
            for (const State& s : cur)
                if ((double)s.xAbs > bestAnyX) { bestAnyX = (double)s.xAbs; bestAnyS = s; bestAnyT = t; haveAny = true; }
        if (cur.empty()) break;

        if (horizon > 0 && !solved && t - t0 >= horizon * 2) {
            solved = true;
            g_outcome.horizonCut = true;
            goalState = rules.pick(cur);
            planCut = t0 + horizon;
            break;
        }
        ppMark(3);

        if (g_gcNodes > 0 && !solved && arena.size() >= gcNext) {
            std::vector<bool> mark(arena.size(), false);
            mark[0] = true;
            auto markFrom = [&](const std::vector<State>& v) {
                for (const State& s : v)
                    for (uint32_t i = s.parent; i != 0 && !mark[i];
                         i = arena[i].parent())
                        mark[i] = true;
            };
            markFrom(cur);
            markFrom(nxt);
            if (haveAny) {
                std::vector<State> one(1, bestAnyS);
                markFrom(one);
            }
            if (havePhys) {
                std::vector<State> one(1, physS);
                markFrom(one);
            }
            size_t keep = 0;
            for (size_t i = 0; i < arena.size(); ++i) keep += mark[i];
            std::vector<uint32_t> remap(arena.size(), 0);
            std::vector<Node> na;
            na.reserve(keep);

            std::vector<uint8_t> nm, nl;
            if (checkWanted) nm.reserve(keep);
            if (lossyOn) nl.reserve(keep);
            for (size_t i = 0; i < arena.size(); ++i) {
                if (!mark[i]) continue;
                remap[i] = (uint32_t)na.size();

                na.push_back(Node{remap[arena[i].parent()]
                                  | ((uint32_t)arena[i].action() << 31)});
                if (checkWanted) nm.push_back(arenaMode[i]);
                if (lossyOn) nl.push_back(arenaLossy[i]);
            }

            const bool wrWas = wrOpen;
            wrClose();
            for (std::vector<WorldRange>* wv : {&wrPrev, &wrCur}) {
                size_t w = 0;
                for (const WorldRange& r : *wv) {
                    uint32_t first = 0, n = 0;
                    for (uint32_t i = r.a0; i < r.a1 && (size_t)i < arena.size(); ++i) if (mark[i]) { if (!n) first = remap[i]; ++n; }
                    if (n) (*wv)[w++] = WorldRange{first, first + n, r.key};
                }
                wv->resize(w);
            }
            const size_t before = arena.size();
            arena.swap(na);
            if (wrWas) { wrA0 = arena.size(); wrOpen = true; }
            na = std::vector<Node>();
            if (checkWanted) {
                arenaMode.swap(nm);
                nm = std::vector<uint8_t>();
            }
            if (lossyOn) arenaLossy.swap(nl);
            for (State& s : cur) s.parent = remap[s.parent];
            for (State& s : nxt) s.parent = remap[s.parent];
            if (haveAny) bestAnyS.parent = remap[bestAnyS.parent];
            if (havePhys) physS.parent = remap[physS.parent];
            if (g_rjOldNode != 0xffffffffu)
                g_rjOldNode = mark[g_rjOldNode] ? remap[g_rjOldNode] : 0xffffffffu;
            gcNext = std::max(g_gcNodes, arena.size() * 2);
            if (lpOn) g_lpc.snaps.clear();
            std::printf("gc t=%lld arena %zu -> %zu nodes (%.1f%% live)\n", t,
                        before, arena.size(),
                        100.0 * (double)arena.size() / (double)before);
            std::fflush(stdout);
        }
        ppMark(4);

        if (lpOn && !solved) {
            if (!lpBound && capHits > 0) lpBound = true;
            if (lpBound && g_ladderPrefixEvery > 0 && ((t - t0) % g_ladderPrefixEvery) == 0) {
                LadderPrefixSnap S;
                S.T = t;
                S.cur = cur;
                bool refsOk = true;
                S.objRefs.resize(cur.size() * 12);
                for (size_t i = 0; i < cur.size(); ++i) {
                    const State& s = cur[i];
                    uint64_t* r = &S.objRefs[i * 12];
                    r[0] = model.encodeObj(s.snapObj, refsOk);
                    r[1] = model.encodeObj(s.usedOrb, refsOk);
                    r[2] = model.encodeObj(s.snapObj2, refsOk);
                    r[3] = model.encodeObj(s.usedOrb2, refsOk);
                    for (int k = 0; k < 4; ++k) r[4 + k] = model.encodeObj(s.usedPad[k], refsOk);
                    for (int k = 0; k < 4; ++k) r[8 + k] = model.encodeObj(s.usedPad2[k], refsOk);
                }
                if (gdcol::g_slStore) {
                    for (size_t i = 0; i < cur.size(); ++i) S.sl.add(gdcol::slOf(cur[i].slRef));
                    S.sl.data.shrink_to_fit();
                    S.sl.at.shrink_to_fit();
                    for (size_t i = 0; i < cur.size(); ++i) S.sl2.add(gdcol::slOf(cur[i].slRef2));
                    S.sl2.data.shrink_to_fit();
                    S.sl2.at.shrink_to_fit();
                }
                S.arenaSize = arena.size();
                S.arenaModeSize = arenaMode.size();
                wrClose();
                if (wrT == (long long)t) { g_trigLive.saveLayer(S.tl, (long long)t); if (S.tl.have) S.wr = wrCur; }
                S.gcNext = work.gcNext;
                S.nBornPrev = nBornPrev;
                S.nDiedPrev = nDiedPrev;
                S.prevAlive = prevAlive;
                S.bestT = bestT;
                S.bestX = bestX;
                S.goalState = goalState;
                S.bestAnyS = bestAnyS; S.bestAnyX = bestAnyX; S.bestAnyT = bestAnyT; S.haveAny = haveAny;
                if (g_partialPhys) { S.physS = physS; S.physT = physT; S.havePhys = havePhys; S.lyPhysPrev = lyPhysPrev; S.lyPrunePrev = lyPrunePrev; }
                S.solved = solved;
                S.maxAlive = maxAlive;
                S.capDropped = capDropped;
                S.capHits = capHits;
                S.cellCuts = cellCuts;
                S.cellSpared = cellSpared;
                S.cellTwinsKept = cellTwinsKept;
                S.census = census;
                S.twin = twin;
                S.workStates = g_outcome.workStates - lpWork0;
                S.autoFire.resize(g_autoTrig.size());
                for (size_t i = 0; i < g_autoTrig.size(); ++i) {
                    const AutoTrig& A = g_autoTrig[i];
                    S.autoFire[i] = {A.fireT, A.fireX, A.fireSpreadT, A.lockLastX};
                }
                S.rotTrig = g_rotTrig;
                S.carry.assign(4, {});
                S.carryOn.assign(4, 0);
                for (int f = 0; f < 4; ++f)
                    if (model.frameBound(f)) {
                        model.saveWorld(f, S.carry[(size_t)f]);
                        S.carryOn[(size_t)f] = 1;
                    }
                S.gfireGroups = g_gfireGroups;
                S.gfireSpread = g_gfireSpread;
                S.gfireSum = g_gfireSum;
                S.gfireMax = g_gfireMax;
                S.groupXSplitMax = g_groupXSplitMax;
                S.rjJoinT = g_rjJoinT;
                S.rjOldNode = g_rjOldNode;
                S.layerXSize = g_lpc.layerX.size();
                if (refsOk) {
                    if (g_lpc.snaps.size() >= g_ladderPrefixMaxSnaps) g_lpc.snaps.erase(g_lpc.snaps.begin());
                    g_lpc.snaps.push_back(std::move(S));

                    const size_t capBytes = g_lpc.maxMiB * (size_t)1048576;
                    size_t held = 0;
                    for (const LadderPrefixSnap& q : g_lpc.snaps) held += q.bytes();
                    if (held > capBytes && g_lpc.snaps.size() > 1) {
                        size_t dropped = 0;
                        while (held > capBytes && g_lpc.snaps.size() > 1) {
                            held -= g_lpc.snaps.front().bytes();
                            g_lpc.snaps.erase(g_lpc.snaps.begin());
                            ++dropped;
                        }
                        if (!g_lpc.capSaid) {
                            g_lpc.capSaid = true;
                            std::printf("ladderprefix: the saves passed %zu MiB at t=%lld - the %zu oldest dropped "
                                        "(%zu kept, %zu MiB)\n",
                                        g_lpc.maxMiB, t, dropped, g_lpc.snaps.size(), held >> 20);
                        }
                    }
                }
            }
        }

        if (g_memLimitMiB > 0 && !solved && ((t & 127) == 0 || g_memGuardShadow) && t - t0 > 2) {

            size_t est = arena.capacity() * sizeof(Node) + arenaMode.capacity()
                               + (cur.capacity() + nxt.capacity()) * sizeof(State)
                               + seen.bucket_count() * 8 + seen.size() * 48;
            size_t shadowEst = 0;
            if (g_memGuardShadow && g_trigLive.on) { shadowEst = g_trigLive.shadowBytesEstimate(); est += shadowEst; }
            if (est > g_memLimitMiB * (size_t)1048576) {
                solved = true;
                goalState = rules.pick(cur);
                planCut = t0 + (t - t0) / 2;
                std::printf("MEMORY_LIMIT: est=%zuMiB arena=%zu alive=%zu "
                            "t=%lld x=%.0f -> plan cut at t=%lld "
                            "(half the searched depth)\n",
                            est >> 20, arena.size(), cur.size(), t, x,
                            planCut);
                if (g_memGuardShadow) std::printf("MEMORY_LIMIT: of it the trigger shadow's timelines %zuMiB (%zu + %zu lines)\n", shadowEst >> 20, g_trigLive.cur.size(), g_trigLive.prev.size());
                break;
            }
        }

        if (checkWanted && !solved && !cur.empty() && isCheckpointLayer(t - t0)) {
            std::vector<uint8_t> plvl, pmode;
            plvl.reserve((size_t)(t - t0));
            pmode.reserve((size_t)(t - t0));
            for (uint32_t i = cur.front().parent; i != 0; i = arena[i].parent()) {
                plvl.push_back(arena[i].action());
                pmode.push_back(arenaMode[i]);
            }
            std::reverse(plvl.begin(), plvl.end());
            std::reverse(pmode.begin(), pmode.end());
            SearchCheckpoints::Point p;
            p.t0 = t0;
            p.tick = t0 + (long long)plvl.size();
            for (const PlanEdge& e :
                 planEdges(plvl, pmode, t0, planPrevHeld(init), init.mode))
                p.edges.emplace_back(e.press, e.level);
            g_check.publish(std::move(p));
        }

        if (g_check.cancel.load(std::memory_order_relaxed)) {
            std::printf("CANCELLED: at t=%lld (search abandoned by the caller)\n", t);
            std::fflush(stdout);
            g_outcome.verdict = VerdictCancelled;
            g_outcome.cancelT = t;
            g_outcome.deepT = bestT;
            g_outcome.deepX = bestX;
            return 3;
        }

        if (g_ladderStop.load(std::memory_order_relaxed)) {
            std::printf("STOPPED: at t=%lld (the ladder took the plain search beside it)\n", t);
            std::fflush(stdout);
            g_outcome.verdict = VerdictCancelled;
            g_outcome.cancelT = t;
            g_outcome.deepT = bestT;
            g_outcome.deepX = bestX;
            return 3;
        }
        ppMark(5);

        g_progress.layer(t, x, cur.size());

        const bool crashed = prevAlive >= 8 && cur.size() * 4 <= prevAlive;
        if ((t % 500) == 0 || crashed
            || (cur.size() <= 64 && (t % 10) == 0)) {
            double ylo = 1e9, yhi = -1e9;

            int nm[8] = {0, 0, 0, 0, 0, 0, 0, 0};

            int nMini = 0;
            for (const State& s : cur) {
                ylo = std::min(ylo, (double)s.y);
                yhi = std::max(yhi, (double)s.y);
                if (s.mode < 8) ++nm[s.mode];
                if (s.mini) ++nMini;
            }

            double xlo = 1e18;
            std::vector<float> spds;
            for (const State& s : cur) {
                xlo = std::min(xlo, model.progress(s).x);
                const float d = (s.dx > 0.f) ? s.dx : curDxF;
                if (std::find(spds.begin(), spds.end(), d) == spds.end())
                    spds.push_back(d);
            }
            std::sort(spds.begin(), spds.end());
            char sp[64] = "";
            for (size_t i = 0, o = 0; i < spds.size() && o + 8 < sizeof sp; ++i)
                o += (size_t)std::snprintf(sp + o, sizeof sp - o, "%s%.2f",
                                           i ? "/" : "", (double)spds[i]);
            std::printf("t=%lld x=%.0f alive=%zu arena=%zu y=[%.0f,%.0f] "
                        "cbswrpg=%d/%d/%d/%d/%d/%d/%d/%d mini=%d dx=%s xlo=%.0f "
                        "born=%lld died=%lld merged=%lld\n",
                        t, x, cur.size(), arena.size(),
                        cur.empty() ? 0.0 : ylo, cur.empty() ? 0.0 : yhi,
                        nm[0], nm[1], nm[2], nm[3], nm[4], nm[5], nm[6], nm[7],
                        nMini, sp,
                        cur.empty() ? 0.0 : xlo, nBornPrev, nDiedPrev,
                        nBornPrev - nDiedPrev - (long long)cur.size());
            if (g_memStat) {

                std::vector<bool> mark(arena.size(), false);
                size_t reach = 0;
                for (const State& s : cur)
                    for (uint32_t i = s.parent; i != 0 && !mark[i];
                         i = arena[i].parent()) {
                        mark[i] = true;
                        ++reach;
                    }

                size_t nDual = 0, nMirror = 0;
                std::unordered_set<uint64_t> p1All, p1Mir, axes;
                for (const State& s : cur) {
                    if (!s.dual) continue;
                    ++nDual;
                    const bool flying = (s.mode == 1 || s.mode == 3);
                    const double ys = flying ? g_shipYq : g_cubeYq;
                    const double vs = flying ? g_shipVq : g_cubeVq;
                    const uint64_t c1 =
                        ((uint64_t)(uint32_t)(int32_t)std::lround(s.y * ys) << 32)
                        ^ (uint32_t)(int32_t)std::lround(s.vy * vs);
                    p1All.insert(c1);

                    if (s.flip2 != s.flip && !s.grounded && !s.grounded2
                        && std::fabs((double)s.vy + (double)s.vy2) < 0.05) {
                        ++nMirror;
                        p1Mir.insert(c1);

                        axes.insert((uint64_t)(int64_t)std::llround(
                            ((double)s.y + (double)s.y2)));
                    }
                }
                const double MiB = 1024.0 * 1024.0;
                std::printf(
                    "memstat t=%lld arena=%zu (%.0f MiB) reach=%zu (%.1f%%) "
                    "state=%zuB cur=%zu/%zu nxtcap=%zu seen=%zu/%zu\n",
                    t, arena.size(),
                    (double)(arena.size() * sizeof(Node)) / MiB, reach,
                    arena.empty() ? 0.0 : 100.0 * (double)reach / (double)arena.size(),
                    sizeof(State), cur.size(), cur.capacity(), nxt.capacity(),
                    seen.size(), seen.bucket_count());
                if (nDual)
                    std::printf(
                        "memstat-dual t=%lld dual=%zu p1cells=%zu product=%.1f "
                        "mirror=%zu (%.0f%%) p1mir=%zu axes=%zu\n",
                        t, nDual, p1All.size(),
                        (double)nDual / (double)p1All.size(), nMirror,
                        100.0 * (double)nMirror / (double)nDual, p1Mir.size(),
                        axes.size());
            }
            std::fflush(stdout);
        }
    }

    if (solved) {
        out.kind = SearchResult::Solved;
        out.goal = goalState;
    } else if (horizon > 0 && !nxt.empty()) {
        out.kind = SearchResult::Partial;
        out.goal = rules.pick(nxt);
        if (g_partialByX && haveAny) {
            double lastX = -1e18;
            for (const State& s : nxt) lastX = std::max(lastX, (double)s.xAbs);
            if (bestAnyX > lastX + 1.0) {
                std::printf("partialbyx: the last layer (t=%lld x=%.1f) is not the furthest; emitting the layer at t=%lld x=%.1f\n", bestT, lastX, bestAnyT, bestAnyX);
                out.goal = bestAnyS;
                bestT = bestAnyT;
                bestX = bestAnyX;
            }
        }

        if (g_partialPhys && havePhys && physT >= 0 && lyPrunePrev > 0 && lyPhysPrev == 0 && physT < bestT) {
            std::printf("partialphys: the last layer (t=%lld x=%.1f) ended by the out-of-play bound only (%lld children); emitting the parent of the latest physical death, t=%lld x=%.1f\n",
                        bestT, bestX, lyPrunePrev, physT, (double)physS.xAbs);
            out.goal = physS;
            bestT = physT;
            bestX = (double)physS.xAbs;
        }
    } else {
        out.kind = SearchResult::NoPlan;

        out.lastLayer.assign(nxt.begin(), nxt.begin() + (std::ptrdiff_t)std::min<size_t>(nxt.size(), 12));
    }
    out.t = bestT;
    out.x = bestX;
    if (out.kind != SearchResult::NoPlan) planFromArena(arena, out.goal, out.inputs);
    if (lpOn) {
        g_lpc.arena.swap(arena);
        g_lpc.arenaMode.swap(arenaMode);
        g_lpc.usable = true;
    }
    return -1;
}

template <class E, class Rules>
inline int searchBeam(E& e, const Rules& rules, SearchResult& out) {
    auto& t0 = e.in.t0;
    auto& horizon = e.in.horizon;
    auto& planCut = e.in.planCut;
    auto& tEnd = e.in.tEnd;
    LayerWork work(e.in.init);
    auto& cur = work.cur;
    auto& nxt = work.nxt;
    SearchArena store(e.in.checkWanted);
    auto& arena = store.arena; ProbeArenaScope probeScope(&store.arena);
    auto& checkWanted = e.in.checkWanted;
    auto& arenaMode = store.arenaMode;
    auto& model = e.in.model;
    auto& bestT = e.outcome.bestT;
    auto& bestX = e.outcome.bestX;
    auto& goalState = e.outcome.goalState;
    auto& solved = e.outcome.solved;
    auto& maxAlive = e.outcome.maxAlive;
    auto& capHits = e.outcome.capHits;
    auto& capDropped = e.outcome.capDropped;
    auto& prevAlive = work.prevAlive;
    auto& curDxF = e.in.curDxF;
    const size_t B = (size_t)std::max(1, g_beamWidth);
    std::printf("search: beam, width %zu\n", B);
    struct Cand {
        State s;
        uint8_t action;
        double score;
    };
    std::vector<Cand> cand;
    std::vector<size_t> order, rank;
    std::unordered_set<uint64_t> seenKeys;

    auto keep = [&](const Cand& c) -> State {
        arena.push_back(Node{c.s.parent | ((uint32_t)c.action << 31)});
        if (checkWanted) arenaMode.push_back(c.s.mode);
        State k = c.s;
        k.parent = (uint32_t)(arena.size() - 1);
        k.action = c.action;
        return k;
    };
    for (long long t = t0 + 1; t <= tEnd && !solved; ++t) {
        nxt.clear();
        cand.clear();
        seenKeys.clear();
        model.fireAutoTriggers(cur, t);
        order.resize(cur.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            const Progress pa = model.progress(cur[a]), pb = model.progress(cur[b]);
            return pa.frame != pb.frame ? pa.frame < pb.frame : pa.x < pb.x;
        });
        long long goalAt = -1;
        for (size_t oi : order) {
            const State& s = cur[oi];
            const int frame = (int)s.frame;
            const bool rev = s.rev != 0;

            const double sdx = rev ? -(double)((s.dx > 0.f) ? s.dx : curDxF)
                                   : (double)((s.dx > 0.f) ? s.dx : curDxF);
            const float dxUsed = (float)sdx;
            const double xPrev = (double)s.xAbs;
            const double x = (double)advanceX(s.xAbs, dxUsed);
            const double wLo = std::min(xPrev, x), wHi = std::max(xPrev, x);
            model.fireRotTriggers(frame, rev, xPrev, xPrev, wLo, wHi, t);
            GroupEnv env;
            double pLo = wLo, pHi = wHi;
            p2Widen(pLo, pHi, p2Dx(s), p2Dx(s));
            model.prepare(env, frame, s.trig, (int)s.trigT, s.fireB, s.lockOff + (float)sdx, x, xPrev,
                          dxUsed, pLo, pHi, t, GroupOpts{true, true, false});
            const StepCtx K = env.ctx();
            for (int input = 0; input < 2; ++input) {
                if (!model.inputAllowed(s, input, 1, t)) continue;
                Child kid;
                bool dead = false;
                kid.s = model.advance(s, input, K, dead, nullptr);
                model.noteInput(s, kid.s, input);
                togWorldStep(s, kid.s, input, (long long)t);
                model.fireGates(kid.s, s.action, input, K, frame, t, dead);
                rules.afterStep(s, kid, input, K, frame, t, dead);
                if (dead) continue;
                if (!seenKeys.insert(modelKeyOf(kid.s, t) ^ rules.keyBits(kid.s)).second) continue;
                kid.s.parent = s.parent;
                cand.push_back(Cand{kid.s, (uint8_t)input, rules.score(kid.s)});
                if (rules.reached(kid.s)
                    && (goalAt < 0 ? !solved || rules.prefer(kid.s.tight, goalState.tight)
                                   : rules.prefer(kid.s.tight, cand[(size_t)goalAt].s.tight)))
                    goalAt = (long long)cand.size() - 1;
            }
        }
        if (goalAt >= 0) {
            goalState = keep(cand[(size_t)goalAt]);
            solved = true;
        }

        rank.resize(cand.size());
        for (size_t i = 0; i < rank.size(); ++i) rank[i] = i;
        std::stable_sort(rank.begin(), rank.end(),
                         [&](size_t a, size_t b) { return cand[a].score > cand[b].score; });
        if (cand.size() > maxAlive) maxAlive = cand.size();
        if (cand.size() > B) {
            ++capHits;
            capDropped += (long long)(cand.size() - B);
            rank.resize(B);
        }
        std::sort(rank.begin(), rank.end());
        for (size_t i : rank) nxt.push_back(keep(cand[i]));
        prevAlive = cur.size();
        cur.swap(nxt);
        if (gdcol::g_slStore) gdcol::g_slStore->gc(cur);
        double xl = 0.0;
        for (const State& s : cur) xl = std::max(xl, model.progress(s).x);
        if (!cur.empty()) { bestT = t; bestX = xl; }
        if (cur.empty()) break;

        if (horizon > 0 && !solved && t - t0 >= horizon * 2) {
            solved = true;
            g_outcome.horizonCut = true;
            goalState = rules.pick(cur);
            planCut = t0 + horizon;
            break;
        }
        if (g_check.cancel.load(std::memory_order_relaxed)
            || g_ladderStop.load(std::memory_order_relaxed)) {
            std::printf("CANCELLED: at t=%lld (beam search abandoned by the caller)\n", t);
            std::fflush(stdout);
            g_outcome.verdict = VerdictCancelled;
            g_outcome.cancelT = t;
            g_outcome.deepT = bestT;
            g_outcome.deepX = bestX;
            return 3;
        }
    }
    if (solved) {
        out.kind = SearchResult::Solved;
        out.goal = goalState;
    } else if (horizon > 0 && !nxt.empty()) {
        out.kind = SearchResult::Partial;
        out.goal = rules.pick(nxt);
    } else {
        out.kind = SearchResult::NoPlan;

        out.lastLayer.assign(nxt.begin(), nxt.begin() + (std::ptrdiff_t)std::min<size_t>(nxt.size(), 12));
    }
    out.t = bestT;
    out.x = bestX;
    if (out.kind != SearchResult::NoPlan) planFromArena(arena, out.goal, out.inputs);
    return -1;
}

struct SearchRun {
    bool open = false;
    int level = -1;
    uint64_t seed = 0;
    long long verified = 0;
    long long own = 0;
    long long calls = 0;
    long long nondet = 0;
    long long lastT0 = -1;
    std::vector<std::pair<long long, int>> lastEdges;

    long long spliceT0 = -1;
    std::vector<std::pair<long long, int>> spliceEdges;
    long long viaSplice = 0;
};
inline SearchRun g_run;

inline bool runBegin(int level, uint64_t seed, std::string& why) {
    if (g_run.open) {
        why = "a run is still open (level " + std::to_string(g_run.level) + ", "
              + std::to_string(g_run.verified) + " flights reported) at the start of level "
              + std::to_string(level);
        return false;
    }
    g_run = SearchRun{};
    g_run.open = true;
    g_run.level = level;
    g_run.seed = seed;
    return true;
}

inline bool runNotePlanFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::vector<std::pair<long long, int>> e;
    std::string ln;
    while (std::getline(in, ln)) {
        long long press = 0;
        int level = 0;
        if (std::sscanf(ln.c_str(), "input=%lld,%d", &press, &level) == 2) e.emplace_back(press, level);
    }
    g_run.lastEdges = std::move(e);
    return true;
}

inline bool runFlewPlan(const std::vector<std::pair<long long, int>>& flown, long long t0,
                        const std::vector<std::pair<long long, int>>& edges) {
    if (t0 < 0) return false;
    using Edge = std::pair<long long, int>;
    auto byTick = [](const Edge& a, const Edge& b) { return a.first < b.first; };
    std::vector<Edge> fl(flown.begin(), flown.end()), em(edges.begin(), edges.end());
    std::stable_sort(fl.begin(), fl.end(), byTick);
    std::stable_sort(em.begin(), em.end(), byTick);
    long long cut = t0;
    if (!em.empty()) cut = std::min(cut, em.front().first);
    int start = 0;
    for (const Edge& e : fl)
        if (e.first < cut) start = e.second;
    auto changes = [&](const std::vector<Edge>& v) {
        std::vector<Edge> out;
        int lvl = start;
        for (const Edge& e : v) {
            if (e.first < cut || e.second == lvl) continue;
            lvl = e.second;
            out.push_back(e);
        }
        return out;
    };
    return changes(fl) == changes(em);
}
inline bool runOwnPlan(const std::vector<std::pair<long long, int>>& flown) {
    return runFlewPlan(flown, g_run.lastT0, g_run.lastEdges);
}

inline void runNoteSplice(const std::vector<std::pair<long long, int>>& edges, long long t0) {
    if (!g_run.open) return;
    g_run.spliceT0 = t0;
    g_run.spliceEdges = edges;
}

inline std::string runVerified(const std::vector<std::pair<long long, int>>& flown, long long deathT,
                               double x, bool cleared, long long divT) {
    if (!g_run.open) return "dprun: verified with no run open";
    const bool own = runOwnPlan(flown);
    const bool splice = !own && runFlewPlan(flown, g_run.spliceT0, g_run.spliceEdges);
    ++g_run.verified;
    if (own) ++g_run.own;
    if (splice) ++g_run.viaSplice;
    char b[240];
    std::snprintf(b, sizeof b,
                  "dprun: verified %s t=%lld x=%.1f diverged=%lld own=%d (%lld of %lld) nondet=%lld%s",
                  cleared ? "cleared" : "death", deathT, x, divT, own ? 1 : 0, g_run.own,
                  g_run.verified, g_run.nondet, splice ? " via=secsolve" : "");
    return b;
}
inline std::string runEnd() {
    if (!g_run.open) return "dprun: end (no run open)";
    const std::string s = "dprun: end level=" + std::to_string(g_run.level) + " flights="
                          + std::to_string(g_run.verified) + " own=" + std::to_string(g_run.own)
                          + " calls=" + std::to_string(g_run.calls)
                          + " nondet=" + std::to_string(g_run.nondet)
                          + (g_run.viaSplice ? " via-secsolve=" + std::to_string(g_run.viaSplice)
                                             : std::string());
    g_run = SearchRun{};
    return s;
}

inline uint64_t mcMix(uint64_t z) {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
template <class E, class Rules>
inline int searchMontecarlo(E& e, const Rules& rules, SearchResult& out) {
    auto& t0 = e.in.t0;
    auto& init = e.in.init;
    auto& tEnd = e.in.tEnd;
    SearchArena store(e.in.checkWanted);
    auto& arena = store.arena; ProbeArenaScope probeScope(&store.arena);
    auto& checkWanted = e.in.checkWanted;
    auto& arenaMode = store.arenaMode;
    auto& model = e.in.model;
    auto& bestT = e.outcome.bestT;
    auto& bestX = e.outcome.bestX;
    auto& goalState = e.outcome.goalState;
    auto& solved = e.outcome.solved;
    auto& curDxF = e.in.curDxF;
    auto& horizon = e.in.horizon;
    auto& planCut = e.in.planCut;

    const long long hzEnd = horizon > 0 ? t0 + horizon * 2 : -1;

    if (!g_rotTrig.empty() || !g_ctrlWin.empty() || (!g_ctrlWin2.empty())
        || init.frame != 0 || rules.needsAfterStep() || model.hasGates()) {
        std::printf("search: montecarlo declines (rotation=%zu control-windows=%zu frame=%d "
                    "coins=%d%s)\n", g_rotTrig.size(),
                    g_ctrlWin.size() + (g_ctrlWin2.size()), (int)init.frame,
                    rules.needsAfterStep() ? 1 : 0,
                    model.hasGates() && !rules.needsAfterStep() ? " gates=1" : "");
        out.kind = SearchResult::Declined;
        return -1;
    }
    const uint64_t seed = g_run.open ? g_run.seed : (uint64_t)g_searchSeed;
    const long long call = g_mcCall >= 0 ? g_mcCall : g_run.calls;
    std::mt19937_64 rng(mcMix(seed ^ mcMix((uint64_t)t0 ^ mcMix((uint64_t)call))));
    std::printf("search: montecarlo seed=%llu t0=%lld call=%lld rollouts=%d window=%d toggles=%d "
                "steps=%lld stall=%lld\n", (unsigned long long)seed, t0, call, g_mcRollouts,
                g_mcWindow, g_mcToggles, g_mcSteps, g_mcStall);
    using Clock = std::chrono::steady_clock;
    const auto mcStart = Clock::now();
    auto elapsedS = [&] { return std::chrono::duration<double>(Clock::now() - mcStart).count(); };
    auto latOf = [](uint8_t m) { return (m == 1 || m == 3) ? 2 : 1; };

    struct McNode {
        State s;
        int curIn = 0;
        int held = 0;
        int nfx = 0;
        long long fxT[4] = {0, 0, 0, 0};
        int fxV[4] = {0, 0, 0, 0};
        bool pressed = false;
    };
    long long steps = 0;
    auto press = [&](McNode& n, long long t) {
        n.held ^= 1;
        n.pressed = true;
        if (n.nfx < 4) {
            n.fxT[n.nfx] = t + latOf(n.s.mode);
            n.fxV[n.nfx] = n.held;
            ++n.nfx;
        }
    };

    auto stepTick = [&](McNode& n, long long t) -> bool {
        ++steps;
        n.pressed = false;
        int k2 = 0;
        for (int k = 0; k < n.nfx; ++k) {
            if (n.fxT[k] <= t) n.curIn = n.fxV[k];
            else { n.fxT[k2] = n.fxT[k]; n.fxV[k2] = n.fxV[k]; ++k2; }
        }
        n.nfx = k2;
        State& s = n.s;
        const float dxU = ((s.dx > 0.f) ? s.dx : curDxF) * (s.rev ? -1.f : 1.f);
        const double xPrev = (double)s.xAbs;
        const double x = (double)advanceX(s.xAbs, dxU);
        for (AutoTrig& A : g_autoTrig) {
            if (A.fireT >= 0) continue;
            if (xPrev < A.cx) break;
            A.fireT = (int)(t - 1) + A.delay;
            A.fireX = A.lockLastX = xPrev;
        }
        GroupEnv env;
        double pLo = x, pHi = x;
        p2Widen(pLo, pHi, p2Dx(s), p2Dx(s));
        model.prepare(env, (int)s.frame, s.trig, (int)s.trigT, s.fireB,
                      s.lockOff + (float)(x - xPrev), x, xPrev, dxU, pLo, pHi, t,
                      GroupOpts{false, false, false});
        const StepCtx K = env.ctx();
        g_nearOrb = 0;
        bool dead = false;
        State c = model.advance(s, n.curIn, K, dead, nullptr);
        c.action = (uint8_t)n.curIn;
        s = c;
        return dead;
    };

    auto walk = [&](const McNode& from, long long T, const std::vector<long long>& flips,
                    long long until, bool& goal, std::vector<McNode>* keep) -> long long {
        McNode n = from;
        size_t fi = 0;
        goal = false;
        model.forgetWorld((int)from.s.frame);
        while (fi < flips.size() && flips[fi] == T) { press(n, T); ++fi; }
        for (long long t = T + 1; t <= until; ++t) {
            if (stepTick(n, t)) return t - 1;
            while (fi < flips.size() && flips[fi] == t) { press(n, t); ++fi; }
            if (keep) keep->push_back(n);
            if (rules.reached(n.s) || (hzEnd > 0 && t >= hzEnd)) { goal = true; return t; }
        }
        return until;
    };
    std::vector<McNode> path;
    {
        McNode n0;
        n0.s = init;
        n0.curIn = (int)init.held;
        n0.held = (int)init.held;
        path.push_back(n0);
    }

    auto commit = [&](long long T, const std::vector<long long>& fl, long long upto) {
        McNode& head = path.back();
        std::vector<long long> rest;
        for (long long p : fl) {
            if (p == T) press(head, T);
            else rest.push_back(p);
        }
        bool g = false;
        const McNode start = head;
        walk(start, T, rest, upto, g, &path);
    };

    struct AutoInit { int fireT; double fireX, lockLastX; };
    std::vector<AutoInit> autoInit;
    for (const AutoTrig& A : g_autoTrig) autoInit.push_back({A.fireT, A.fireX, A.lockLastX});
    auto resetAuto = [&](long long T) {
        const size_t last = (size_t)(T - t0);
        for (size_t i = 0; i < g_autoTrig.size(); ++i) {
            AutoTrig& A = g_autoTrig[i];
            if (autoInit[i].fireT >= 0) {
                A.fireT = autoInit[i].fireT;
                A.fireX = autoInit[i].fireX;
                A.lockLastX = autoInit[i].lockLastX;
                continue;
            }
            size_t a = 1, b = last + 1;
            while (a < b) {
                const size_t mid = (a + b) / 2;
                if ((double)path[mid].s.xAbs < A.cx) a = mid + 1; else b = mid;
            }
            if (a <= last) {
                A.fireT = (int)(t0 + (long long)a) + A.delay;
                A.fireX = A.lockLastX = (double)path[a].s.xAbs;
            } else {
                A.fireT = -1;
            }
        }
    };

    constexpr int kMcLanes = 32;
    struct Lane {
        McNode n;
        size_t fi = 0;
        long long lived = 0, steps = 0;
        bool goal = false, done = false;
        int cls = 0;
    };
    struct LaneClass {
        std::vector<AutoInit> autoSt;
        std::vector<double> carry;
        bool hasCarry = false;
    };
    std::vector<Lane> lanes((size_t)kMcLanes);
    std::vector<std::vector<long long>> laneFlips((size_t)kMcLanes);
    auto saveAuto = [&](std::vector<AutoInit>& v) {
        v.resize(g_autoTrig.size());
        for (size_t i = 0; i < g_autoTrig.size(); ++i)
            v[i] = {g_autoTrig[i].fireT, g_autoTrig[i].fireX, g_autoTrig[i].lockLastX};
    };
    auto loadAuto = [&](const std::vector<AutoInit>& v) {
        for (size_t i = 0; i < g_autoTrig.size() && i < v.size(); ++i) {
            g_autoTrig[i].fireT = v[i].fireT;
            g_autoTrig[i].fireX = v[i].fireX;
            g_autoTrig[i].lockLastX = v[i].lockLastX;
        }
    };

    struct LanePre { float dxU = 0.f, lockAt = 0.f; double xPrev = 0.0, x = 0.0; };
    std::vector<LanePre> pre((size_t)kMcLanes);
    std::vector<LaneClass> cls, nxt;
    std::vector<int> act, rep, prevOf, kids;

    auto runLanes = [&](const McNode& from, long long T, long long until, size_t nl) {
        const int f = (int)from.s.frame;
        cls.assign(1, LaneClass{});
        resetAuto(T);
        saveAuto(cls[0].autoSt);
        for (size_t l = 0; l < nl; ++l) {
            Lane& L = lanes[l];
            L = Lane{};
            L.n = from;
            const std::vector<long long>& fl = laneFlips[l];
            while (L.fi < fl.size() && fl[L.fi] == T) { press(L.n, T); ++L.fi; }
        }

        model.forgetWorld(f);
        int held = -1;
        long long heldT = T;
        auto sameInputs = [&](size_t a, size_t b) {
            const State& sa = lanes[a].n.s;
            const State& sb = lanes[b].n.s;
            return pre[a].x == pre[b].x && pre[a].xPrev == pre[b].xPrev && pre[a].dxU == pre[b].dxU
                   && pre[a].lockAt == pre[b].lockAt && sa.frame == sb.frame && sa.trig == sb.trig
                   && sa.trigT == sb.trigT && !std::memcmp(sa.fireB, sb.fireB, sizeof sa.fireB);
        };
        for (long long t = T + 1; t <= until; ++t) {
            act.clear();
            for (size_t l = 0; l < nl; ++l)
                if (!lanes[l].done) act.push_back((int)l);
            if (act.empty()) break;

            for (int l : act) {
                Lane& L = lanes[(size_t)l];
                McNode& n = L.n;
                ++L.steps;
                n.pressed = false;
                int k2 = 0;
                for (int k = 0; k < n.nfx; ++k) {
                    if (n.fxT[k] <= t) n.curIn = n.fxV[k];
                    else { n.fxT[k2] = n.fxT[k]; n.fxV[k2] = n.fxV[k]; ++k2; }
                }
                n.nfx = k2;
                const State& s = n.s;
                LanePre& P = pre[(size_t)l];
                P.dxU = ((s.dx > 0.f) ? s.dx : curDxF) * (s.rev ? -1.f : 1.f);
                P.xPrev = (double)s.xAbs;
                P.x = (double)advanceX(s.xAbs, P.dxU);
                P.lockAt = s.lockOff + (float)(P.x - P.xPrev);
            }

            nxt.clear();
            rep.clear();
            prevOf.clear();
            for (int l : act) {
                Lane& L = lanes[(size_t)l];
                int c = 0;
                while (c < (int)rep.size()
                       && !(prevOf[(size_t)c] == L.cls && sameInputs((size_t)rep[(size_t)c], (size_t)l)))
                    ++c;
                if (c == (int)rep.size()) {
                    rep.push_back(l);
                    prevOf.push_back(L.cls);
                    nxt.emplace_back();
                }
                L.cls = c;
            }

            kids.assign(cls.size(), 0);
            for (int p : prevOf) ++kids[(size_t)p];
            if (held >= 0 && heldT == t - 1 && kids[(size_t)held] > 1 && !cls[(size_t)held].hasCarry) {
                model.saveWorld(f, cls[(size_t)held].carry);
                cls[(size_t)held].hasCarry = true;
            }
            for (size_t c = 0; c < rep.size(); ++c) {
                const int p = prevOf[c];
                const Lane& R = lanes[(size_t)rep[c]];
                const LanePre& P = pre[(size_t)rep[c]];
                if (!(held == p && heldT == t - 1)) {
                    if (cls[(size_t)p].hasCarry) model.loadWorld(f, cls[(size_t)p].carry, t - 1);
                    else model.forgetWorld(f);
                }
                loadAuto(cls[(size_t)p].autoSt);
                for (AutoTrig& A : g_autoTrig) {
                    if (A.fireT >= 0) continue;
                    if (P.xPrev < A.cx) break;
                    A.fireT = (int)(t - 1) + A.delay;
                    A.fireX = A.lockLastX = P.xPrev;
                }
                GroupEnv env;
                double pLo = P.x, pHi = P.x;
                p2Widen(pLo, pHi, p2Dx(R.n.s), p2Dx(R.n.s));
                model.prepare(env, (int)R.n.s.frame, R.n.s.trig, (int)R.n.s.trigT, R.n.s.fireB,
                              P.lockAt, P.x, P.xPrev, P.dxU, pLo, pHi, t,
                              GroupOpts{false, false, false});
                const StepCtx K = env.ctx();
                saveAuto(nxt[c].autoSt);
                held = (int)c;
                heldT = t;
                if (rep.size() > 1) {
                    model.saveWorld(f, nxt[c].carry);
                    nxt[c].hasCarry = true;
                }
                for (int l : act) {
                    Lane& L = lanes[(size_t)l];
                    if (L.cls != (int)c) continue;
                    g_nearOrb = 0;
                    bool dead = false;
                    State s2 = model.advance(L.n.s, L.n.curIn, K, dead, nullptr);
                    s2.action = (uint8_t)L.n.curIn;
                    L.n.s = s2;
                    if (dead) { L.done = true; L.lived = t - 1; continue; }
                    const std::vector<long long>& fl = laneFlips[(size_t)l];
                    while (L.fi < fl.size() && fl[L.fi] == t) { press(L.n, t); ++L.fi; }
                    if (rules.reached(L.n.s) || (hzEnd > 0 && t >= hzEnd)) {
                        L.done = true;
                        L.goal = true;
                        L.lived = t;
                    } else if (t == until) {
                        L.done = true;
                        L.lived = until;
                    }
                }
            }
            cls.swap(nxt);
        }
    };
    long long deepest = t0, back = 5, rounds = 0, rollouts = 0, backoffs = 0;

    long long gainAt = 0, maxGap = 0;
    bool reached = false, valve = false, stalled = false;
    std::vector<long long> flips, bestFlips, f2;

    auto stopAsked = [&] {
        return g_check.cancel.load(std::memory_order_relaxed)
               || g_ladderStop.load(std::memory_order_relaxed);
    };
    auto cancelled = [&] {
        const long long t = t0 + (long long)path.size() - 1;
        std::printf("CANCELLED: at t=%lld (montecarlo search abandoned by the caller)\n", t);
        std::fflush(stdout);
        g_outcome.verdict = VerdictCancelled;
        g_outcome.cancelT = t;
        g_outcome.deepT = t;
        g_outcome.deepX = (double)path.back().s.xAbs;
        return 3;
    };
    while (true) {
        if (stopAsked()) return cancelled();
        if (steps >= g_mcSteps) break;
        if (g_mcStall > 0 && rollouts - gainAt >= g_mcStall) { stalled = true; break; }
        if (elapsedS() > g_mcSafetyS) { valve = true; break; }
        ++rounds;
        const long long T = t0 + (long long)path.size() - 1;
        if (T >= tEnd) break;
        const McNode from = path.back();
        long long best = T;
        bool bestGoal = false;
        bestFlips.clear();
        const long long until = std::min(T + (long long)g_mcWindow, tEnd);
        std::uniform_int_distribution<long long> pick(T, until - 1);
        auto draw = [&](std::vector<long long>& out) {
            flips.clear();
            for (int k = 0; k < g_mcToggles; ++k) flips.push_back(pick(rng));
            std::sort(flips.begin(), flips.end());
            out.clear();
            for (size_t i = 0; i < flips.size();) {
                size_t j = i;
                while (j < flips.size() && flips[j] == flips[i]) ++j;
                if ((j - i) & 1) out.push_back(flips[i]);
                i = j;
            }
        };

        bool roundDone = false;
        for (int r0 = 0; r0 < g_mcRollouts && !roundDone; r0 += kMcLanes) {
            if (r0 > 0 && stopAsked()) return cancelled();
            const int nl = std::min(kMcLanes, g_mcRollouts - r0);
            const std::mt19937_64 rngAt = rng;
            const auto pickAt = pick;
            for (int l = 0; l < nl; ++l) draw(laneFlips[(size_t)l]);
            runLanes(from, T, until, (size_t)nl);
            for (int l = 0; l < nl; ++l) {
                const Lane& L = lanes[(size_t)l];
                ++rollouts;
                steps += L.steps;
                if (L.goal || L.lived > best) {
                    best = L.lived;
                    bestFlips = laneFlips[(size_t)l];
                    bestGoal = L.goal;
                }
                if (bestGoal || best - T > g_mcWindow / 2) {
                    rng = rngAt;
                    pick = pickAt;
                    for (int k = 0; k <= l; ++k) draw(f2);
                    roundDone = true;
                    break;
                }
            }
        }
        if (bestGoal) {
            resetAuto(T);
            commit(T, bestFlips, best);
            reached = true;
            maxGap = std::max(maxGap, rollouts - gainAt);
            break;
        }
        if (best - T >= 3) {
            const long long commitT = T + (best - T) / 3;
            resetAuto(T);
            commit(T, bestFlips, commitT);
            if (commitT > deepest) {
                deepest = commitT;
                back = 5;
                maxGap = std::max(maxGap, rollouts - gainAt);
                gainAt = rollouts;
            }
            continue;
        }
        ++backoffs;
        const long long keepT = std::max(t0, T - back);
        path.resize((size_t)(keepT - t0) + 1);
        back += (back > 100) ? 50 : 5;
        if (back > 20000) back = 5;
    }
    const long long lastT = t0 + (long long)path.size() - 1;
    resetAuto(lastT);
    if (!reached) maxGap = std::max(maxGap, rollouts - gainAt);
    std::printf("search: montecarlo %s at t=%lld x=%.1f in %.3fs rounds=%lld rollouts=%lld "
                "backoffs=%lld steps=%lld deepest=%lld maxgap=%lld%s\n",
                reached ? "SOLVED" : "GAVE UP", lastT, (double)path.back().s.xAbs, elapsedS(),
                rounds, rollouts, backoffs, steps, deepest, maxGap,
                valve ? " -- stopped by the wall-clock safety valve: NOT deterministic"
                      : stalled ? " -- stalled: no deeper commit in --mcstall rollouts" : "");

    uint32_t parent = init.parent;
    for (size_t k = 1; k < path.size(); ++k) {
        arena.push_back(Node{parent | ((uint32_t)(path[k].curIn & 1) << 31)});
        if (checkWanted) arenaMode.push_back(path[k].s.mode);
        parent = (uint32_t)(arena.size() - 1);
        path[k].s.parent = parent;
        path[k].s.action = (uint8_t)path[k].curIn;
    }
    out.deterministic = !valve;
    bestT = lastT;
    bestX = (double)path.back().s.xAbs;
    out.t = bestT;
    out.x = bestX;
    if (reached) {
        solved = true;
        goalState = path.back().s;
        out.kind = SearchResult::Solved;
        out.goal = goalState;
        if (!rules.reached(goalState)) {
            g_outcome.horizonCut = true;
            planCut = t0 + horizon;
            std::printf("search: montecarlo alive at t=%lld = t0 + 2 x horizon; the plan is cut "
                        "to t=%lld\n", lastT, planCut);
        }
    } else if (path.size() > 1) {
        out.kind = SearchResult::Partial;
        out.goal = path.back().s;
    } else {
        out.kind = SearchResult::NoPlan;
    }
    if (out.kind != SearchResult::NoPlan) planFromArena(arena, out.goal, out.inputs);
    return -1;
}

}
