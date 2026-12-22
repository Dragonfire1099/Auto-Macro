
#pragma once
#include "dp/tickrate.hpp"
#include "dp/buttons.hpp"
#include "dp/collide.hpp"
#include "dp/collide_tmpl.gen.hpp"
#include "dp/ever_payload.hpp"
#include "dp/upd.hpp"

#include <mutex>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <unordered_map>

namespace dp {
namespace gdcol {

inline std::atomic<long long> g_seedPrevFresh{0};

struct SsProf { bool on = std::getenv("SSPROF") != nullptr; };
inline SsProf& ssProf() { static SsProf p; return p; }
struct SsTl { long long ns[24] = {}; long long cnt[16] = {}; };
struct SsReg { std::mutex m; std::vector<SsTl*> all; };
inline SsReg& ssReg() { static SsReg r; return r; }
inline SsTl& ssTl() {
    static thread_local SsTl* t = [] { SsTl* p = new SsTl(); SsReg& r = ssReg(); std::lock_guard<std::mutex> lk(r.m); r.all.push_back(p); return p; }();
    return *t;
}

inline SsTl ssSum() { SsTl s; SsReg& r = ssReg(); std::lock_guard<std::mutex> lk(r.m); for (const SsTl* p : r.all) { for (int k = 0; k < 24; ++k) s.ns[k] += p->ns[k]; for (int k = 0; k < 16; ++k) s.cnt[k] += p->cnt[k]; } return s; }
struct SsMark {
    bool on; std::chrono::steady_clock::time_point last;
    SsMark() : on(ssProf().on) { if (on) last = std::chrono::steady_clock::now(); }
    void operator()(int k) { if (!on) return; const auto n = std::chrono::steady_clock::now(); ssTl().ns[k] += (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(n - last).count(); last = n; }
};

inline void ctxReset(Ctx& c) {
    c.L = Layer{};
    c.objs = nullptr;
    c.lkWorld = nullptr; c.lkIndex = nullptr; c.lkObjs = nullptr; c.lkStamp = nullptr; c.lkPos = nullptr; c.lkGen = 0;
    c.died = false;
    c.touched.clear();
    c.why = 0; c.curUid = -1; c.whyUid = -1;
    c.unsupported = 0;
    c.unsupportedBy.clear();
    c.tpLog.clear();
    c.forceSeen.clear();
    c.topDict.clear(); c.botDict.clear();
    c.gateIn = nullptr; c.gateNow.clear();
    c.everIn = nullptr; c.everRule = nullptr; c.everRuleCtx = nullptr; c.everBase = nullptr; c.everNow.clear();
    c.bornFired = false; c.bornY = 0; c.bornVy = 0;
    c.ringsTouched.clear();
    c.hsKnown = false;
    c.ringJump = nullptr; c.slopeRotation = nullptr; c.stopDash = nullptr; c.dashRot = nullptr; c.restartDashSpin = nullptr; c.spiderJump = nullptr;
    c.p22 = true; c.primeWords = false;
    c.usedRings = nullptr;
    c.fired.clear(); c.everGuess = false; c.gameEvents = nullptr;
    c.rotApply = false; c.rotSpent = nullptr; c.rotFired.clear();
    c.actLog = nullptr;
    c.dualH = nullptr;
}

struct SelfIn {
    uint8_t press1 = 0, release1 = 0;
    float dt = 0.25f;
    long long tick = 0;
    int ctrl = 0;
    int ctrl2 = 0;
    int ctrlLate = 0;
    int hasGrav = 0; float gravMod = 1.0f;
    int tpSpawn = 0;
    int ctrlAfter = 0;
    int tpEndUid = -1;
    int tpLateUid = -1;
    int tpUid = -1;
    int head = -1, end = -1;
    bool rotApply = false;
    const std::vector<int>* rotSpent = nullptr;
    bool recordGameEvents = false;
};

struct SelfOut {
    bool ran = false;
    bool died = false;
    int ret = 0;
    int why = 0, whyUid = -1;
    int unsupported = 0;
    std::map<int, int> unsupportedBy;
    std::vector<TpEvt> tps;
    bool everGuess = false;
std::vector<std::pair<int, int>> fired;
    std::vector<int> rotFired;
    std::vector<gdev::EvTok> gameEvents;

    void reset() { ran = false; died = false; ret = 0; why = 0; whyUid = -1; unsupported = 0; unsupportedBy.clear(); tps.clear(); fired.clear(); rotFired.clear(); gameEvents.clear(); everGuess = false; }
};

class SelfShadow {
public:
    Mem img;
    Layer L;
    bool platformerLevel = false;
    bool platformerNoted = false;
    bool dynHeight = false;
    bool p22 = true;
    std::vector<GObj>* world = nullptr;
    RingTouches rt;
    FlatSet<int> usedRings;
    std::vector<int> fireOrder;
    bool holding[4] = {false, false, false, false};
    FlatSet<int> gate, ever;

    struct EverRule { bool on = false; bool rev = false; float lo = 0.0f, hi = 0.0f; const void* w = nullptr; bool (*says)(const void* w, float lo, float hi, bool rev, int uid) = nullptr; };
    EverRule everRule;
    static bool everRuleSays(const void* r, int uid) { const EverRule& e = *static_cast<const EverRule*>(r); return e.says(e.w, e.lo, e.hi, e.rev, uid); }
    double layerTime = 0.0;
    double stepSeconds = (1.0 / 60.0) / kSubstepsPerFrame;
    int frameLen = 4;
    int frameEndMod = 0;
    std::function<void(long long)> worldPhase;
    bool speedDirty = false;
    float pendingSpeed = 1.0f;

    struct StepPoint { bool ok = false; float posX = 0.f, posY = 0.f, left = 1e30f; uint64_t flipStamp = 0; };
    static StepPoint pointOf(const Mem& m) {
        StepPoint p;
        if (m.b.size() < 0xc80) return p;
        p.ok = true; p.posX = m.f32(po::PosX); p.posY = m.f32(po::PosY); p.left = playerLeftOf(m); p.flipStamp = m.get<uint64_t>(0x828);
        return p;
    }
    static float playerWidthOf(const Mem& m) {
        return m.u8(0x368) ? plainPlayerRectSize(m, m.f32(0x394), m.f32(0x398)).first : m.f32(0x360);
    }

    static float playerLeftOf(const Mem& m) {
        if (m.b.size() < 0xc80) return 1e30f;
        return m.f32(po::PosX) - playerWidthOf(m) * 0.5f;
    }
    StepPoint ptButtons, ptEntry;
    bool keepImages = false;
    Mem atButtons, atEntry, atExit;

    float dashRot = 0.0f, dashElapsed = 0.0f, dashSpinRate = 0.0f;
    bool dashOn = false, dashFirstDone = false;
    static float dashRate(const Mem& P) {
        if (P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing) || P.u8(po::ModeRobot) || P.u8(po::ModeSpider)) return 0.0f;

        const bool neg = (P.u8(po::Upside) != 0) != (P.u8(po::Sideways) != 0);
        return (neg ? -960.0f : 960.0f) * P.f32(0xb8c);
    }
    void restartDashAction(const Mem& P) {
        dashOn = true; dashFirstDone = false;
        dashRot = dashElapsed = 0.0f; dashSpinRate = dashRate(P);
    }
    void bindDashRestart(Ctx& c) {
        g_self() = this;
        c.restartDashSpin = [](Ctx& cc) { g_self()->restartDashAction(cc.P); };
    }
    int frameSteps = 0, prevFrameSteps = 4;
    std::map<int, std::vector<int>> tpExit;
    long long curTickNow = 0;
    std::set<int> act2;
    bool p2Phase = false;
    DualHooks* dualH = nullptr;
    uint32_t rng = 0; bool rngOn = false;

    SelfShadow() : img(0xc80) {}

    void doTeleport(int uid, bool spawnFired, SelfOut& out) {
        Mem& P = img;
        const long long curTick = curTickNow;

            auto it = uidIndex.find(uid);
            if (it != uidIndex.end()) {
                Ctx ct(P);
                ct.L = L; ct.objs = world; ct.p22 = p22; ct.hsKnown = true; ct.usedRings = &usedRings; ct.fireOrder = &fireOrder;
                bindDashRestart(ct);
                GObj trg = (*world)[it->second];

                const auto ex = tpExit.find(uid);
                if (ex != tpExit.end() && ex->second.size() == 1) {
                    const auto mi = uidIndex.find(ex->second[0]);
                    if (mi != uidIndex.end()) { trg.tpEx = (*world)[mi->second].cx; trg.tpEy = (*world)[mi->second].cy; }
                } else if (rngOn && ex != tpExit.end() && ex->second.size() > 1) {
                    rng = rng * 0x343fdu + 0x269ec3u;
                    const float f = (float)((rng >> 16) & 0x7fff) / 32767.0f;
                    size_t k = f == 1.0f ? 0 : (size_t)((float)ex->second.size() * f);
                    if (k >= ex->second.size()) k = 0;
                    const auto mi = uidIndex.find(ex->second[k]);
                    static const bool rngDebug = std::getenv("ST_RNGDEBUG") != nullptr;
                    if (rngDebug) std::fprintf(stderr, "pick tick %lld trigger %d rng %08x -> k %zu of %zu uid %d\n", curTick, uid, (unsigned)rng, k, ex->second.size(), ex->second[k]);
                    if (mi != uidIndex.end()) { trg.tpEx = (*world)[mi->second].cx; trg.tpEy = (*world)[mi->second].cy; }
                }
                const float a00 = P.f32(0xa00), a04 = P.f32(0xa04);
                teleportPortal(ct, &trg);
                if (spawnFired) { P.f32(0xa00, a00); P.f32(0xa04, a04); }
                addUnsupported(out, ct);
            }
    }

    void pcStopJump() {
        Mem& P = img;
        if (P.u8(0xa33) != 0) return;
        P.u8(0x98d, 0); P.u8(0x98e, 0); P.u8(0x9a4, 1);
        if (P.u8(0x9ec)) { Ctx ct(P); ct.L = L; ct.objs = world; ct.dashRot = &dashRot; upd::stopDashing(ct); dashOn = false; }
    }

    void setSpeed(float s) { pendingSpeed = s; speedDirty = true; }

    bool seedSkipInactive = false;

    float seedTurnX = 0.0f;
    int seedChan = 0;
    void seedMemory(bool teleportedAfterPass = false) {
        ever.clear(); gate.clear();
        everRule.on = false;
        if (!world) return;
        float rx, ry, rw, rh;
        playerRect(img, rx, ry, rw, rh);

        const bool revSeed = img.u8(po::Leftward) && !img.u8(po::Sideways);
        for (const GObj& o : *world) {
            if (o.type == 0 || o.type == 2 || o.type == 7 || o.type == 0x15 || o.type == 0x19 || o.type == 0x27) continue;
            if (seedSkipInactive && o.inactive) continue;

            if (g_everPayloadOn) { if (revSeed ? (o.rx > rx + rw) : (o.rx + o.rw < rx)) continue; }
            if (revSeed) { if (o.rx > rx + rw) { ever.insert(o.uid); continue; } }
            else
            if (o.rx + o.rw < rx) { if (seedTurnX <= 0.0f || o.rx + o.rw < seedTurnX) ever.insert(o.uid); continue; }
            const bool now = o.rx <= rx + rw && rx <= o.rx + o.rw && o.ry <= ry + rh && ry <= o.ry + o.rh;
            if (!now) continue;
            if (g_objChanGate && seedChan != 0 && o.chan != 0 && o.chan != seedChan) continue;
            if (teleportedAfterPass) continue;

            const bool oriented = o.radius <= 0.0f && objRotatedBox(o);
            if (oriented && !rotAskOverlap(2, img, o)) continue;

            const float qx = img.f32(po::PrevX) - rw * 0.5f, qy = img.f32(po::PrevY) - rh * 0.5f;
            if (!(o.rx <= qx + rw && qx <= o.rx + o.rw && o.ry <= qy + rh && qy <= o.ry + o.rh)) { ++g_seedPrevFresh; continue; }
            if (oriented && !obbOverlap(makeObb(img.f32(po::PrevX), img.f32(po::PrevY), rw, rh, -img.f32(0x38) * 0.017453292f), objObb(o))) continue;
            ever.insert(o.uid); gate.insert(o.uid);
        }
    }
    void index() {
        uidIndex.clear();
        if (world) for (size_t i = 0; i < world->size(); ++i) uidIndex[(*world)[i].uid] = i;
        uidOnce.clear();
        if (world) { uidOnce.reserve(world->size()); for (size_t i = 0; i < world->size(); ++i) { auto r = uidOnce.emplace((*world)[i].uid, (long long)i); if (!r.second) r.first->second = -1; } }
        nb.built = false;
        sgrid = spider::Grid();
    }

    void setMovers(const std::vector<int>& uids, bool notifies) {
        moverUids = uids;
        moversKnown = true;
        moversNotify = notifies;
        nb.built = false;
        sgrid = spider::Grid();
    }

    SelfOut step(const SelfIn& in) {
        SelfOut out;
        if (!world) return out;
        stepHead(in, out);
        stepTail(in, out);
        return out;
    }

    spider::Grid sgrid;
    const spider::Grid* spiderGridFor() {
        if (!g_spiderGrid || !world || !moversKnown) return nullptr;
        if (!nb.built || nb.w != world || nb.n != world->size() || nb.dyn != dynHeight) buildIndex();
        if (!nb.ok) return nullptr;
        if (!sgrid.ok || sgrid.world != world || sgrid.n != world->size()) {
            std::vector<char> mv(world->size(), 0);
            for (int uid : moverUids) { auto it = uidIndex.find(uid); if (it != uidIndex.end()) mv[it->second] = 1; }
            spider::gridBuild(sgrid, *world, mv);
        }
        sgrid.liveGen = (nbReuse && moversNotify) ? &moverGen : nullptr;
        return &sgrid;
    }
    struct SpiderGridScope {
        explicit SpiderGridScope(const spider::Grid* g) { spider::gridPtr() = g; }
        ~SpiderGridScope() { spider::gridPtr() = nullptr; }
    };

    void stepHead(const SelfIn& in, SelfOut& out) {
        if (!world) return;
        SpiderGridScope sgs(spiderGridFor());
        SsMark sm;
        Mem& P = img;
        if (in.head >= 0 ? in.head != 0 : in.tick % frameLen == (frameEndMod + 1) % frameLen) {
            P.u8(0x98c, 0);
            if (!P.u8(0xa32)) { upd::setPlayerPosition(P, P.f32(0xa98), P.f32(0xa9c)); }
            if (frameSteps > 0) prevFrameSteps = frameSteps;
            frameSteps = 0;
            if (dashOn) {
                if (dashFirstDone) {
                    const float sched = (float)rawTimeWarpAt((double)P.f32(po::PosX));
                    dashElapsed += 0.0166667f * ((float)prevFrameSteps / 4.0f) * sched; dashRot = dashSpinRate * dashElapsed;
                }
                else dashFirstDone = true;
            }
        }
        ++frameSteps;
        layerTime += stepSeconds;
        P.f64(po::Time, layerTime);
        if (speedDirty) { upd::updateTimeMod(P, pendingSpeed); speedDirty = false; }
        sm(0);

        std::vector<GObj>& local = nbLocal;
        neighbourhood(P.f32(po::PosX), P.f32(po::PosY), true, local, nbLocalIdx);
        if (sm.on) { ssTl().cnt[0] += 1; ssTl().cnt[1] += (long long)local.size(); }
        sm(1);
        Ctx& cb = stepCtx(0);
        if (in.recordGameEvents) cb.gameEvents = &out.gameEvents;
        cb.L = L; cb.objs = &local; cb.p22 = p22; cb.hsKnown = true; cb.usedRings = &usedRings; cb.fireOrder = &fireOrder; cb.dashRot = &dashRot; cb.dualH = dualH;
        bindDashRestart(cb);
        actLog.clear(); cb.actLog = &actLog;
        ButtonsBody b; b.c = &cb; b.touch = &rt; b.usedRings = &usedRings;
        for (int k = 1; k <= 3; ++k) b.holding[k] = holding[k];
        if (!headHooksSet) {
            headHooks.updateJump = [this](Ctx& cc, float dt) { auto* s = cc.objs; cc.objs = world; upd::updateJump(cc, dt); cc.objs = s; };
            headHooks.spiderTestJump = [this](Ctx& cc, const GObj*) { auto* s = cc.objs; cc.objs = world; const bool r = spider::spiderTestJump(cc); cc.objs = s; return r; };
            headHooks.startDashing = [this](Ctx& cc, const GObj* ring) { upd::startDashing(cc, ring); restartDashAction(cc.P); };
            headHooks.stopDashing = [this](Ctx& cc) { upd::stopDashing(cc); dashOn = false; };

            headHooks.teleportPlayer = [this](Ctx& cc, const GObj* ring) { GObj o = *ring; teleportPortal(cc, &o); };
            headHooksSet = true;
        }
        const ButtonsHooks& hk = headHooks;
        curTickNow = in.tick;
        g_tpExitTick = (long long)in.tick;
        sm(2);
        if (platformerLevel && !platformerNoted) { platformerNoted = true; out.unsupportedBy[4010] += 1; ++out.unsupported; }
        if (in.hasGrav) P.f32(0xb8c, in.gravMod);
        if (in.tpUid >= 0) doTeleport(in.tpUid, in.tpSpawn != 0, out);
        if (!in.ctrlLate) {
            if (in.ctrl == 1) disablePlayerControls(b, hk);
            else if (in.ctrl == 2) enablePlayerControls(b, hk);
        }
        int edgeBucket = 3;
        if (sm.on) {
            sm(2);
            ssTl().cnt[4] += in.press1 ? 1 : 0; ssTl().cnt[5] += in.release1 ? 1 : 0; ssTl().cnt[6] += (in.press1 && !rt.arr.empty()) ? 1 : 0;
            const bool spiderM = P.u8(po::ModeSpider) != 0, ballM = P.u8(po::ModeBall) != 0;
            if (in.press1) { edgeBucket = spiderM ? 22 : ballM ? 23 : 20; ssTl().cnt[spiderM ? 7 : ballM ? 8 : 9] += 1; }
            else if (in.release1) edgeBucket = 21;
        }
        applyEdges(b, in.press1, in.release1, hk);
        sm(edgeBucket);
        for (int k = 1; k <= 3; ++k) holding[k] = b.holding[k];
        addUnsupported(out, cb);
        writeBack(local, nbLocalIdx);
        rt.reset();

        P.put<int32_t>(0x5e0, P.i32(0x5d0));
        P.put<int32_t>(0x5e4, P.i32(0x5d4));
        P.put<int64_t>(0x5d0, -1);
        P.put<int64_t>(0x5d8, -1);
        ptButtons = pointOf(P);
        if (keepImages) atButtons = P;
        sm(4);
    }

    void stepTail(const SelfIn& in, SelfOut& out) {
        if (!world) return;
        SpiderGridScope sgs(spiderGridFor());
        SsMark sm;
        Mem& P = img;
        if (worldPhase) worldPhase(in.tick);

        Ctx& cu = stepCtx(1);
        if (in.recordGameEvents) cu.gameEvents = &out.gameEvents;
        cu.L = L; cu.objs = world; cu.p22 = p22; cu.hsKnown = true; cu.usedRings = &usedRings; cu.fireOrder = &fireOrder;
        sm(5);
        upd::playerUpdate(cu, in.dt, [](Ctx& cc, float d) { upd::updateJump(cc, d); });
        sm(6);
        addUnsupported(out, cu);
        ptEntry = pointOf(P);
        if (keepImages) atEntry = P;
        sm(7);
        if (P.u8(0x9c8)) { out.ran = true; out.died = true; atExit = P; return; }

        std::vector<GObj>& objs = nbPass;
        neighbourhood(P.f32(po::PosX), P.f32(po::PosY), false, objs, nbPassIdx);
        if (sm.on) { ssTl().cnt[2] += 1; ssTl().cnt[3] += (long long)objs.size(); }
        const size_t nCand = objs.size();
        for (size_t off : {(size_t)po::SlopeObj, (size_t)po::SlopeObjB, (size_t)po::Collided, (size_t)po::GroundObj, (size_t)po::LeftObj, (size_t)po::RightObj, (size_t)po::Cf, (size_t)po::Cd0, (size_t)po::SnappedTo}) {
            const int uid = (int)P.get<int64_t>(off) - 1;
            if (uid < 0) continue;
            if (nb.ok) {
                auto it = uidIndex.find(uid);
                if (it == uidIndex.end() || nb.stamp[1][it->second] == nb.gen[1]) continue;
                objs.push_back((*world)[it->second]); nbPassIdx.push_back((uint32_t)it->second); nb.stamp[1][it->second] = nb.gen[1]; nb.pos[1][it->second] = (uint32_t)(objs.size() - 1);
                continue;
            }
            bool have = false;
            for (const GObj& o : objs) if (o.uid == uid) { have = true; break; }
            if (have) continue;
            auto it = uidIndex.find(uid);
            if (it != uidIndex.end()) objs.push_back((*world)[it->second]);
        }
        sm(8);
        std::vector<GObj*>& cand = nbCand;
        cand.resize(nCand);
        { GObj* const o0 = objs.data(); GObj** const c0 = cand.data(); for (size_t i = 0; i < nCand; ++i) c0[i] = o0 + i; }
        Ctx& cp = stepCtx(2);
        if (in.recordGameEvents) cp.gameEvents = &out.gameEvents;
        cp.objs = &objs; cp.L = L;
        if (nb.ok) { cp.lkWorld = &uidOnce; cp.lkIndex = [](const void* m, int u) -> long long { const auto& M = *(const std::unordered_map<int, long long>*)m; const auto it = M.find(u); return it == M.end() ? -1 : it->second; }; cp.lkObjs = &objs; cp.lkStamp = nb.stamp[1].data(); cp.lkPos = nb.pos[1].data(); cp.lkGen = nb.gen[1]; }
        cp.spiderJump = [](Ctx& cc) { return spider::spiderTestJump(cc); };
        cp.slopeRotation = [](Ctx& cc, float d) { upd::updateSlopeRotation(cc.P, d); };
        cp.dashRot = &dashRot;
        cp.stopDash = [](Ctx& cc) { SelfShadow& S = *g_self(); upd::stopDashing(cc); S.dashOn = false; };
        bindDashRestart(cp);
        cp.ringJump = [](Ctx& cc, GObj* o) {
            SelfShadow& S = *g_self();
            S.rt.touched(o->uid);
            S.passRings.insert(o->uid);
            ButtonsBody b; b.c = &cc; b.touch = &S.rt; b.usedRings = &S.usedRings;
            ButtonsHooks hk;
            hk.updateJump = [&](Ctx& c2, float dt) { auto* sv = c2.objs; c2.objs = S.world; upd::updateJump(c2, dt); c2.objs = sv; };
            hk.spiderTestJump = [&](Ctx& c2, const GObj*) { return spider::spiderTestJump(c2); };
            hk.startDashing = [&](Ctx& c2, const GObj* ring) { upd::startDashing(c2, ring); S.restartDashAction(c2.P); };
            hk.stopDashing = [&](Ctx& c2) { upd::stopDashing(c2); S.dashOn = false; };
            hk.teleportPlayer = [&](Ctx& c2, const GObj* ring) { GObj og = *ring; teleportPortal(c2, &og); };
            return ringJump(b, o, hk);
        };
        passRings.clear();
        spider::worldOverride() = world;
        cp.gateIn = &gate; cp.everIn = &ever; if (g_everPayloadOn) cp.everBase = p2Phase ? &g_everPayloadSet2 : &g_everPayloadSet;    if (everRule.on) { cp.everRule = &SelfShadow::everRuleSays; cp.everRuleCtx = &everRule; }
        cp.hsKnown = true; cp.p22 = p22; cp.usedRings = &usedRings; cp.fireOrder = &fireOrder; cp.dualH = dualH;
        cp.rotApply = in.rotApply; cp.rotSpent = in.rotSpent;
        actLog.clear(); cp.actLog = &actLog;
        sm(9);
        out.ret = checkCollisions(cp, in.dt, false, cand);
        sm(10);
        spider::worldOverride() = nullptr;
        gate.swap(cp.gateNow);
        ever.insert(cp.everNow.begin(), cp.everNow.end());
        for (int uid : cp.ringsTouched) if (!passRings.count(uid)) rt.touched(uid);
        out.fired = cp.fired;
        out.rotFired = cp.rotFired;
    out.everGuess = cp.everGuess;
        for (const auto& f : cp.fired) {
            if (f.first != 0x14 + 1000) continue;
            auto it = uidIndex.find(f.second);
            if (it == uidIndex.end()) continue;
            const int id = (*world)[it->second].objectId;
            if (id == 200) setSpeed(0.7f); else if (id == 201) setSpeed(0.9f); else if (id == 202) setSpeed(1.1f); else if (id == 203) setSpeed(1.3f); else if (id == 1334) setSpeed(1.6f);
        }
        out.died = cp.died; out.why = cp.why; out.whyUid = cp.whyUid;
        addUnsupported(out, cp);
        sm(11);
        writeBack(objs, nbPassIdx);
        if (in.ctrlLate && in.ctrl) {
            Ctx cl(P);
            cl.L = L; cl.objs = world; cl.p22 = p22; cl.hsKnown = true; cl.usedRings = &usedRings; cl.fireOrder = &fireOrder;
            ButtonsBody bl; bl.c = &cl; bl.touch = &rt; bl.usedRings = &usedRings;
            for (int k = 1; k <= 3; ++k) bl.holding[k] = holding[k];
            ButtonsHooks hl;
            hl.stopDashing = [&](Ctx& c3) { upd::stopDashing(c3); dashOn = false; };
            if (in.ctrl == 1) disablePlayerControls(bl, hl); else enablePlayerControls(bl, hl);
            for (int k = 1; k <= 3; ++k) holding[k] = bl.holding[k];
        }
        atExit = P;
        sm(12);
        if (in.tpLateUid >= 0) doTeleport(in.tpLateUid, false, out);
        if (in.ctrlAfter) {
            Ctx cl(P);
            cl.L = L; cl.objs = world; cl.p22 = p22; cl.hsKnown = true; cl.usedRings = &usedRings; cl.fireOrder = &fireOrder;
            ButtonsBody bl; bl.c = &cl; bl.touch = &rt; bl.usedRings = &usedRings;
            for (int k = 1; k <= 3; ++k) bl.holding[k] = holding[k];
            ButtonsHooks hl;
            hl.stopDashing = [&](Ctx& c3) { upd::stopDashing(c3); dashOn = false; };
            if (in.ctrlAfter == 1) disablePlayerControls(bl, hl); else enablePlayerControls(bl, hl);
            for (int k = 1; k <= 3; ++k) holding[k] = bl.holding[k];
        }

        {
            float f = (float)stepSeconds + P.f32(0xae0);
            P.f32(0xae0, f);
            if (0.01f <= f) {
                P.f32(0xae0, f - 0.01f);
                P.i32(0xac4, P.i32(0xac4) + 1);
            }
        }
        P.f32(0xa10, P.f32(0x38));
        upd::updateRotation(P, in.dt);
        P.f32(0xa00, P.f32(po::PosX));
        P.f32(0xa04, P.f32(po::PosY));
        if (in.end >= 0 ? in.end != 0 : in.tick % frameLen == frameEndMod) {
            P.f32(0xa98, P.f32(po::PosX));
            P.f32(0xa9c, P.f32(po::PosY));
        }
        if (in.tpEndUid >= 0) doTeleport(in.tpEndUid, true, out);
        out.ran = true;
        sm(13);
    }

    long long worldIndexOf(int uid) const { auto it = uidIndex.find(uid); return it == uidIndex.end() ? -1 : (long long)it->second; }

private:

    std::unique_ptr<Ctx> ctxs[3];
    ButtonsHooks headHooks;
    bool headHooksSet = false;
    Ctx& stepCtx(int k) {
        if (!ctxs[k] || &ctxs[k]->P != &img) ctxs[k].reset(new Ctx(img));
        else ctxReset(*ctxs[k]);
        return *ctxs[k];
    }
    std::unordered_map<int, size_t> uidIndex;
    std::unordered_map<int, long long> uidOnce;
    std::set<int> passRings;
    static SelfShadow*& g_self() { static thread_local SelfShadow* s = nullptr; return s; }

    void setActivated(size_t i, bool v) {
        GObj& w = (*world)[i];
        if (actUndo && w.activated != v) actUndo->emplace_back((uint32_t)i, (uint8_t)w.activated);
        if (v && actTrue) actTrue->push_back((uint32_t)i);
        w.activated = v;
    }
    void writeBack(const std::vector<GObj>& v, const std::vector<uint32_t>& idx) {
        if (p2Phase) {
            for (const GObj* p : actLog) {
                if (p < v.data() || p >= v.data() + v.size() || !p->activated) continue;
                if (p->type != 0x15) { act2.insert(p->uid); continue; }
                auto it = uidIndex.find(p->uid);
                if (it != uidIndex.end()) { setActivated(it->second, true); activatedChangedAt((uint32_t)it->second); }
            }
            actLog.clear();
            return;
        }
        bool logged = nb.ok && idx.size() == v.size();
        for (const GObj* p : actLog) if (p < v.data() || p >= v.data() + v.size()) { logged = false; break; }
        if (logged) {
            for (const GObj* p : actLog) {
                const size_t i = (size_t)(p - v.data());
                const GObj& o = v[i];
                if ((*world)[idx[i]].uid == o.uid) { setActivated(idx[i], o.activated); activatedChangedAt(idx[i]); continue; }
                auto it = uidIndex.find(o.uid);
                if (it != uidIndex.end()) { setActivated(it->second, o.activated); activatedChangedAt((uint32_t)it->second); }
            }
            actLog.clear();
            return;
        }
        actLog.clear();
        activatedChanged();
        for (size_t i = 0; i < v.size(); ++i) {
            const GObj& o = v[i];
            if (i < idx.size() && (*world)[idx[i]].uid == o.uid) { setActivated(idx[i], o.activated); continue; }
            auto it = uidIndex.find(o.uid);
            if (it != uidIndex.end()) setActivated(it->second, o.activated);
        }
    }

    static void addUnsupported(SelfOut& o, const Ctx& c) {
        o.unsupported += c.unsupported;
        for (const auto& u : c.unsupportedBy) o.unsupportedBy[u.first] += u.second;
        o.tps.insert(o.tps.end(), c.tpLog.begin(), c.tpLog.end());
    }

    struct NbIndex {
        bool built = false, ok = false, dyn = false;
        const std::vector<GObj>* w = nullptr;
        size_t n = 0;
        std::unordered_map<uint64_t, std::vector<uint32_t>> cells, mcells;
        std::vector<uint32_t> flat, movers;
        std::vector<uint64_t> mkey;
        std::vector<char> isMover;
        std::vector<uint32_t> dirty;
        std::vector<char> isDirty;
        std::vector<uint32_t> stamp[2];
        uint32_t gen[2] = {0, 0};
        std::vector<uint32_t> pos[2];
    };
    NbIndex nb;
    std::vector<int> moverUids;
    bool moversKnown = false, moversNotify = false;
    std::vector<GObj> nbLocal, nbPass;
    std::vector<uint32_t> nbLocalIdx, nbPassIdx;
    std::vector<GObj*> nbCand;
    struct NbReuse { bool valid = false, needResync = false; int pcx = 0, pcy = 0; size_t base = 0; };
    std::vector<GObj*> actLog;
    NbReuse nbReuseAt[2];
    bool nbReuse = false;
    std::vector<uint32_t> patchPend[2];
    static constexpr size_t kPatchMax = 1024;

    static int cellOfD(double v, float s) { if (!(v > 0.0)) return 0; return (int)(v < 1e7 ? (double)s * v : (double)(s * 1e7f)); }
    static uint64_t cellKey(int cx, int cy) { return ((uint64_t)(uint32_t)cx << 32) | (uint64_t)(uint32_t)cy; }
    uint64_t keyOf(const GObj& o) const { return cellKey(cellOfD(o.realX(), tmpl::kScaleX), cellOfD(o.realY(), dynHeight ? 0.01f : 0.0f)); }
    void fileMover(uint32_t i, uint64_t k) {
        std::vector<uint32_t>& v = nb.mcells[k];
        const int u = (*world)[i].uid;
        v.insert(std::lower_bound(v.begin(), v.end(), u, [&](uint32_t a, int b) { return (*world)[a].uid < b; }), i);
        nb.mkey[i] = k;
    }
    void refileMover(uint32_t i) {
        const uint64_t k = keyOf((*world)[i]);
        if (k == nb.mkey[i]) return;
        std::vector<uint32_t>& v = nb.mcells[nb.mkey[i]];
        v.erase(std::find(v.begin(), v.end(), i));
        fileMover(i, k);
    }

    void buildIndex() {
        nb = NbIndex();
        nbReuseAt[0].valid = nbReuseAt[1].valid = false;
        nb.built = true; nb.w = world; nb.n = world ? world->size() : 0; nb.dyn = dynHeight;
        if (!world || !moversKnown) return;
        {
            std::vector<int> u; u.reserve(world->size());
            for (const GObj& o : *world) u.push_back(o.uid);
            std::sort(u.begin(), u.end());
            if (std::adjacent_find(u.begin(), u.end()) != u.end()) return;
        }
        nb.isMover.assign(world->size(), 0);
        nb.isDirty.assign(world->size(), 0);
        nb.mkey.assign(world->size(), 0);
        nb.stamp[0].assign(world->size(), 0);
        nb.stamp[1].assign(world->size(), 0);
        nb.pos[0].assign(world->size(), 0);
        nb.pos[1].assign(world->size(), 0);
        actDirty[0].clear(); actDirty[1].clear();
        for (int uid : moverUids) { auto it = uidIndex.find(uid); if (it != uidIndex.end()) nb.isMover[it->second] = 1; }
        for (size_t i = 0; i < world->size(); ++i) {
            const GObj& o = (*world)[i];
            if (o.extCol) { nb.flat.push_back((uint32_t)i); nb.isMover[i] = 0; continue; }
            if (nb.isMover[i]) { nb.movers.push_back((uint32_t)i); continue; }
            nb.cells[keyOf(o)].push_back((uint32_t)i);
        }
        auto byUid = [&](uint32_t a, uint32_t b) { return (*world)[a].uid < (*world)[b].uid; };
        for (auto& kv : nb.cells) std::sort(kv.second.begin(), kv.second.end(), byUid);
        std::sort(nb.flat.begin(), nb.flat.end(), byUid);
        for (uint32_t i : nb.movers) fileMover(i, keyOf((*world)[i]));
        nb.ok = true;
    }

public:

    void prepareNeighbourhood() { buildIndex(); }

    void setNbReuse(bool on) { nbReuse = on; worldChanged(); }
    void worldChanged() { nbReuseAt[0].valid = nbReuseAt[1].valid = false; ++moverGen; patchPend[0].clear(); patchPend[1].clear(); }

    void moverWritten(size_t i) {
        if (!nb.ok || i >= nb.isMover.size() || !nb.isMover[i]) { worldChanged(); return; }
        moverMoved(i);
    }
    void moversTouched(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
        if (!nb.ok) { worldChanged(); return; }
        for (const std::vector<uint32_t>* l : {&a, &b})
            for (uint32_t i : *l) {
                if (i >= nb.isMover.size() || !nb.isMover[i]) { worldChanged(); return; }
                moverMoved(i);
            }
    }
    uint64_t moverGen = 1;

    void activatedChanged() { nbReuseAt[0].needResync = nbReuseAt[1].needResync = true; actDirty[0].clear(); actDirty[1].clear(); }

    static constexpr size_t kActDirtyMax = 64;
    std::vector<uint32_t> actDirty[2];
    void activatedChangedAt(uint32_t i) {
        for (int b = 0; b < 2; ++b) {
            if (nbReuseAt[b].needResync) continue;
            if (actDirty[b].size() >= kActDirtyMax) { nbReuseAt[b].needResync = true; actDirty[b].clear(); continue; }
            actDirty[b].push_back(i);
        }
    }

    std::vector<std::pair<uint32_t, uint8_t>>* actUndo = nullptr;

    std::vector<uint32_t>* actTrue = nullptr;

    void moverMoved(size_t worldIdx) {
        ++moverGen;
        if (!nb.ok || worldIdx >= nb.isMover.size() || !nb.isMover[worldIdx] || nb.isDirty[worldIdx]) return;
        nb.isDirty[worldIdx] = 1;
        nb.dirty.push_back((uint32_t)worldIdx);
    }

private:

    void neighbourhood(float px, float py, bool forButtons, std::vector<GObj>& ordered, std::vector<uint32_t>& idx) {
        if (!nb.built || nb.w != world || nb.n != (world ? world->size() : 0) || nb.dyn != dynHeight) buildIndex();
        if (!nb.ok) {
            ordered.clear(); idx.clear();
            ordered = neighbourhoodScan(px, py, forButtons);
            return;
        }
        if (moversNotify) {
            if (!nb.dirty.empty()) {

                bool cellMoved = false;
                for (uint32_t i : nb.dirty) { nb.isDirty[i] = 0; const uint64_t before = nb.mkey[i]; refileMover(i); if (nb.mkey[i] != before) cellMoved = true; }
                if (cellMoved) worldChanged();
                else {
                    ++moverGen;
                    for (int b = 0; b < 2; ++b) {
                        if (!nbReuseAt[b].valid) { patchPend[b].clear(); continue; }
                        if (patchPend[b].size() + nb.dirty.size() > kPatchMax) { nbReuseAt[b].valid = false; patchPend[b].clear(); continue; }
                        patchPend[b].insert(patchPend[b].end(), nb.dirty.begin(), nb.dirty.end());
                    }
                }
                nb.dirty.clear();
            }
        } else {
            for (uint32_t i : nb.movers) refileMover(i);
        }
        const float sxs = tmpl::kScaleX, sys = dynHeight ? 0.01f : 0.0f;
        const int pcx = px > 0.0f ? (int)(px < 1e7f ? px * sxs : sxs * 1e7f) : 0, pcy = py > 0.0f ? (int)(py < 1e7f ? py * sys : sys * 1e7f) : 0;
        const std::vector<GObj>& W = *world;

        const int slot = &ordered == &nbPass ? 1 : 0;
        std::vector<uint32_t>& stamp = nb.stamp[slot];
        uint32_t& gen = nb.gen[slot];
        NbReuse* ru = nullptr;
        if (nbReuse && (moversNotify || nb.movers.empty()) && (&ordered == &nbLocal || &ordered == &nbPass)) ru = &nbReuseAt[slot];
        if (ru && ru->valid && ru->pcx == pcx && ru->pcy == pcy && ordered.size() >= ru->base && idx.size() >= ru->base) {
            if (ssProf().on) { ssTl().cnt[10] += 1; if (ru->needResync) ssTl().cnt[14] += 1; }
            for (size_t k = ru->base; k < idx.size(); ++k) stamp[idx[k]] = 0;
            ordered.resize(ru->base); idx.resize(ru->base);
            if (!patchPend[slot].empty()) {
                const std::vector<uint32_t>& pos = nb.pos[slot];
                for (uint32_t i : patchPend[slot]) if (stamp[i] == gen && pos[i] < ru->base && std::memcmp(&ordered[pos[i]], &W[i], sizeof(GObj)) != 0) ordered[pos[i]] = W[i];
                patchPend[slot].clear();
            }
            if (ru->needResync) {
                for (size_t k = 0; k < ru->base; ++k) ordered[k].activated = W[idx[k]].activated;
                ru->needResync = false;
            } else {
                const std::vector<uint32_t>& pos = nb.pos[slot];
                for (uint32_t i : actDirty[slot]) if (stamp[i] == gen && pos[i] < ru->base) ordered[pos[i]].activated = W[i].activated;
            }
            actDirty[slot].clear();
            if (nbReuseCheck()) {
                std::vector<GObj> fo; std::vector<uint32_t> fi;
                fillNeighbourhood(pcx, pcy, fo, fi);
                bool same = fi == idx && fo.size() == ordered.size();
                for (size_t k = 0; same && k < fo.size(); ++k) same = std::memcmp(&fo[k], &ordered[k], sizeof(GObj)) == 0;
                if (!same) { std::fprintf(stderr, "ST_NBREUSECHECK: the reused neighbourhood differs from a fresh one at (%f, %f) forButtons %d\n", px, py, (int)forButtons); std::abort(); }
            }
        } else {
            if (ssProf().on) { ssTl().cnt[11] += 1; ssTl().cnt[!ru ? 12 : 13] += 1; }
            ordered.clear(); idx.clear();
            fillNeighbourhood(pcx, pcy, ordered, idx);
            if (++gen == 0) { std::fill(stamp.begin(), stamp.end(), 0u); gen = 1; }
            { std::vector<uint32_t>& pos = nb.pos[slot]; uint32_t k = 0; for (uint32_t i : idx) { stamp[i] = gen; pos[i] = k++; } }
            actDirty[slot].clear();
            patchPend[slot].clear();
            if (ru) { ru->valid = true; ru->needResync = false; ru->pcx = pcx; ru->pcy = pcy; ru->base = idx.size(); }
        }
        if (forButtons) {
            for (int uid : rt.arr) {
                auto it = uidIndex.find(uid);
                if (it == uidIndex.end() || stamp[it->second] == gen) continue;
                ordered.push_back(W[it->second]); idx.push_back((uint32_t)it->second); stamp[it->second] = gen;
            }
        }
        if (p2Phase) for (GObj& o : ordered) if (o.type != 0x15) o.activated = act2.count(o.uid) != 0;
        if (nbCheck() && !p2Phase) {
            const std::vector<GObj> ref = neighbourhoodScan(px, py, forButtons);
            bool same = ref.size() == ordered.size();
            for (size_t k = 0; same && k < ref.size(); ++k) {
                const GObj &r = ref[k], &o = ordered[k];
                same = r.uid == o.uid && std::memcmp(&r.rx, &o.rx, sizeof(float) * 6) == 0
                    && std::memcmp(&r.prevCx, &o.prevCx, sizeof(float) * 5) == 0
                    && r.activated == o.activated && r.inactive == o.inactive && r.farHold == o.farHold && r.type == o.type;
            }
            if (!same) { std::fprintf(stderr, "ST_NBRCHECK: the index's neighbourhood differs from the scan at (%f, %f) forButtons %d: %zu vs %zu objects\n", px, py, (int)forButtons, ordered.size(), ref.size()); std::abort(); }
        }
    }
    static bool nbCheck() { static const bool on = std::getenv("ST_NBRCHECK") != nullptr; return on; }
    static bool nbReuseCheck() { static const bool on = std::getenv("ST_NBREUSECHECK") != nullptr; return on; }

    void fillNeighbourhood(int pcx, int pcy, std::vector<GObj>& ordered, std::vector<uint32_t>& idx) {
        const std::vector<GObj>& W = *world;
        static const std::vector<uint32_t> none;
        for (int ix = std::max(0, pcx - 1); ix <= pcx + 1; ++ix)
            for (int iy = std::max(0, pcy - 1); iy <= pcy + 1; ++iy) {
                const uint64_t k = cellKey(ix, iy);
                auto si = nb.cells.find(k);
                auto mi = nb.mcells.find(k);
                const std::vector<uint32_t>& st = si != nb.cells.end() ? si->second : none;
                const std::vector<uint32_t>& mv = mi != nb.mcells.end() ? mi->second : none;
                if (mv.empty()) { idx.insert(idx.end(), st.begin(), st.end()); continue; }
                size_t a = 0, b = 0;
                while (a < st.size() || b < mv.size()) {
                    const bool takeStatic = b >= mv.size() || (a < st.size() && W[st[a]].uid < W[mv[b]].uid);
                    idx.push_back(takeStatic ? st[a++] : mv[b++]);
                }
            }
        idx.insert(idx.end(), nb.flat.begin(), nb.flat.end());
        ordered.reserve(idx.size() + 12);
        for (uint32_t i : idx) ordered.push_back(W[i]);
    }

    std::vector<GObj> neighbourhoodScan(float px, float py, bool forButtons) {
        auto cellOf = [](double v, float s) -> int { if (!(v > 0.0)) return 0; return (int)(v < 1e7 ? (double)s * v : (double)(s * 1e7f)); };
        const float sxs = tmpl::kScaleX, sys = dynHeight ? 0.01f : 0.0f;
        std::vector<GObj> ordered;
        const int pcx = px > 0.0f ? (int)(px < 1e7f ? px * sxs : sxs * 1e7f) : 0, pcy = py > 0.0f ? (int)(py < 1e7f ? py * sys : sys * 1e7f) : 0;
        std::vector<const GObj*> nearby;
        for (const GObj& o : *world) {
            if (o.extCol) continue;
            const int cx = cellOf(o.realX(), sxs), cy = cellOf(o.realY(), sys);
            if (cx >= pcx - 1 && cx <= pcx + 1 && cy >= pcy - 1 && cy <= pcy + 1) nearby.push_back(&o);
        }
        for (int ix = std::max(0, pcx - 1); ix <= pcx + 1; ++ix)
            for (int iy = std::max(0, pcy - 1); iy <= pcy + 1; ++iy) {
                std::vector<const GObj*> cell;
                for (const GObj* o : nearby) if (cellOf(o->realX(), sxs) == ix && cellOf(o->realY(), sys) == iy) cell.push_back(o);
                std::sort(cell.begin(), cell.end(), [](const GObj* a, const GObj* b) { return a->uid < b->uid; });
                for (const GObj* o : cell) ordered.push_back(*o);
            }
        std::vector<const GObj*> flat;
        for (const GObj& o : *world) if (o.extCol) flat.push_back(&o);
        std::sort(flat.begin(), flat.end(), [](const GObj* a, const GObj* b) { return a->uid < b->uid; });
        for (const GObj* o : flat) ordered.push_back(*o);
        if (forButtons) {
            for (int uid : rt.arr) {
                bool have = false;
                for (const GObj& o : ordered) if (o.uid == uid) { have = true; break; }
                if (have) continue;
                auto it = uidIndex.find(uid);
                if (it != uidIndex.end()) ordered.push_back((*world)[it->second]);
            }
        }
        return ordered;
    }
};

}
}
