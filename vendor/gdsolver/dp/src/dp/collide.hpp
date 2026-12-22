#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include "dp/flat_set.hpp"
#include <vector>
#include "dp/game_event.hpp"
#define GDCOL_DIED(c) do { (c).died = true; if (!(c).why) { (c).why = __LINE__; (c).whyUid = (c).curUid; } } while (0)
namespace dp {
namespace gdcol { inline bool g_objChanGate = false;

struct Mem {
    std::vector<uint8_t> b;
    explicit Mem(size_t n = 0xc80) : b(n, 0) {}
    template <class T> T get(size_t o) const { T v; std::memcpy(&v, b.data() + o, sizeof(T)); return v; }
    template <class T> void put(size_t o, T v) { std::memcpy(b.data() + o, &v, sizeof(T)); }
    uint8_t u8(size_t o) const { return b[o]; }
    void u8(size_t o, uint8_t v) { b[o] = v; }
    float f32(size_t o) const { return get<float>(o); }
    void f32(size_t o, float v) { put<float>(o, v); }
    double f64(size_t o) const { return get<double>(o); }
    void f64(size_t o, double v) { put<double>(o, v); }
    int32_t i32(size_t o) const { return get<int32_t>(o); }
    void i32(size_t o, int32_t v) { put<int32_t>(o, v); }
};

namespace po {
enum : size_t {
    PosX = 0x4c, PosY = 0x50,
    PrevX = 0x4d0, PrevY = 0x4d4,
    CollisionBottomUid = 0x5d0, CollisionTopUid = 0x5d4, CollisionLeftUid = 0x5d8, CollisionRightUid = 0x5dc,
    PrevBottomUid = 0x5e0, PrevTopUid = 0x5e4,
    SlopeObj = 0x5e8, SlopeObjB = 0x5f0, Collided = 0x600, GroundObj = 0x608, LeftObj = 0x610, RightObj = 0x618,
    Slope5fc = 0x5fc, NodeFlag671 = 0x671, Cf = 0x678, Cd0 = 0x680, Slope694 = 0x694,
    SnappedTo = 0x890, SnapDist = 0x840,
    CeilTopY = 0x960, FloorBottomY = 0x968, LeftX = 0x970, RightX = 0x978,
    Vy = 0x9a8, VyPrev = 0x9b0,
    OnSlope = 0x9b8, WasOnSlope = 0x9b9, OnSlopeUnder = 0x9c0,
    ModeShip = 0x9c1, ModeUfo = 0x9c2, ModeBall = 0x9c3, ModeWave = 0x9c4, ModeRobot = 0x9c5, ModeSpider = 0x9c6, Upside = 0x9c7, ModeSwing = 0x9cc,
    Sideways = 0x9cb, Leftward = 0x9ca, G = 0x9c9, G2 = 0xa14, Boost = 0xa24,
    Time = 0xaa8, Platformer = 0xb78,
};
}

inline constexpr int kTpRedirectDash = 8, kTpDashUsesEntryAngle = 16;

struct GObj {
    int uid = -1;
    int type = 0;
    float rx = 0, ry = 0, rw = 0, rh = 0;
    float cx = 0, cy = 0;
    double realDx = 0, realDy = 0; int spiderSecX = -2, spiderSecY = -2, spiderFixedSlot = -1;
    float prevCx = 0, prevCy = 0;
    float radius = 0;
    float scaleX = 1, scaleY = 1;
    int slopeDir = 0; float spiderSlopeBoxDx = 0, spiderSlopeBoxDy = 0;
    bool slopeUphill = false;
    bool slopeHazard = false; bool spiderSlopeLockX = false, spiderSlopeCachedOffset = false;
    bool inactive = false;
    bool farHold = false;
    bool activated = false;
    bool passable = false;
    bool oriented = false; int8_t spiderOuterOb = -1;
    bool b517 = false, b518 = false, b519 = false, b51a = false, b51b = false, b51c = false, b51d = false, b51e = false;
    int groupCount = 0;
    bool dynamic = false;
    bool flipY = false;
    bool reverse = false;
    bool multiAct = false;
    bool claim = false;
    bool extCol = false, spiderUiDetached = false;

    float cx0 = 0, cy0 = 0;
    float tpEx = 0, tpEy = 0, tpY = 0, tpRX = 0, tpRY = 0;
    int tpGrav = 0, tpFm = 0;
    float tpF = 0;
    float tpAng = 0, tpRmod = 0, tpRmin = 0, tpRmax = 0;
    bool tpKeepX = false, tpKeepY = false, tpSave = false;

    float fbForce = 0, fbMin = 0, fbMax = 0;
    bool fbRelative = false, fbRange = false, flipX = false;
    int fbId = 0;
    bool touchTrig = false; int rotMv = 0, rotGnd = 0; bool rotEdit = false, rotOvr = false, rotDont = false; float rotVmx = 0, rotVmy = 0;

    float bw = 0, bh = 0;
    bool hasGc = false;
    float gc[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    float gcx = 0, gcy = 0;
    float gscale = 1.0f;
    float rot = 0, w0 = 0, h0 = 0;
    float slopeAngle = 0;
    double sy0 = 0, sy1 = 0;
    int objectId = 0; int chan = 0, rotSwch = -1;
    bool operator<(const GObj& o) const { return uid < o.uid; }
    double realX() const { return (double)cx + realDx; } double realY() const { return (double)cy + realDy; }
};
struct Layer {
    bool freeMode = false;
    bool dual = false;
    bool f317c = false, f317e = false; int chan = 0;
    float scaleX = 0, scaleY = 0, ceilWord = 0;
    float w764 = 0;
    float maxPortalY = 0, minPortalY = 0;
    float speedA = 0, speedB = 0;
    bool betweenSteps = false;
    bool f1cf = false;
    float flipAmt = 0;
    bool dynHeight = false;
};

struct TpEvt { int uid; float xBefore, xAfter; };

inline thread_local const std::vector<int>* t_ringLogOf = nullptr;
inline thread_local std::vector<int> t_ringLog;

inline constexpr int kFireOrder = 5;
inline void noteFired(std::vector<int>* v, int uid) {
    if (!v || uid < 0) return;
    if (v == t_ringLogOf) t_ringLog.push_back(uid);
    if (!v->empty() && v->front() == uid) return;
    v->insert(v->begin(), uid);
    if ((int)v->size() > kFireOrder) v->resize((size_t)kFireOrder);
}
struct Ctx {
    Mem& P;
    Layer L;
    std::vector<GObj>* objs;
    bool died = false;
    std::vector<int> touched;
    int why = 0;
    int curUid = -1, whyUid = -1;
    int unsupported = 0;
    std::vector<TpEvt> tpLog;
    std::map<int, int> unsupportedBy;
    std::set<int> forceSeen;
    std::set<int> topDict, botDict;

    const FlatSet<int>* gateIn = nullptr;
    FlatSet<int> gateNow;
    const FlatSet<int>* everIn = nullptr; bool (*everRule)(const void*, int) = nullptr; const void* everRuleCtx = nullptr; const FlatSet<int>* everBase = nullptr;
    FlatSet<int> everNow;
    bool bornFired = false;
    float bornY = 0; double bornVy = 0;
    std::vector<int> ringsTouched;

    bool hsKnown = false;
    bool (*ringJump)(Ctx&, GObj*) = nullptr;
    void (*slopeRotation)(Ctx&, float) = nullptr;
    void (*stopDash)(Ctx&) = nullptr;
    float* dashRot = nullptr;
    void (*restartDashSpin)(Ctx&) = nullptr;
    bool (*spiderJump)(Ctx&) = nullptr;
    bool p22 = true;
    FlatSet<int>* usedRings = nullptr;
    std::vector<int>* fireOrder = nullptr; std::vector<gdev::EvTok>* gameEvents = nullptr;
    bool everGuess = false;
    std::vector<std::pair<int,int>> fired;
    explicit Ctx(Mem& p) : P(p) {}   std::vector<GObj*>* actLog = nullptr;   struct DualHooks* dualH = nullptr;   bool rotApply = false; bool primeWords = false; const std::vector<int>* rotSpent = nullptr; std::vector<int> rotFired;
    GObj* byUidScan(int uid) { for (auto& o : *objs) if (o.uid == uid) return &o; return nullptr; }   static bool byUidCheck() { static const bool on = std::getenv("ST_BYUIDCHECK") != nullptr; return on; }

    const void* lkWorld = nullptr; long long (*lkIndex)(const void*, int) = nullptr; const std::vector<GObj>* lkObjs = nullptr; const uint32_t* lkStamp = nullptr; const uint32_t* lkPos = nullptr; uint32_t lkGen = 0;
    GObj* byUid(int uid) { if (uid < 0 || !objs) return nullptr; if (lkIndex && objs == lkObjs) { long long p = lkIndex(lkWorld, uid); if (p >= 0 && lkPos) p = lkStamp[p] == lkGen ? (long long)lkPos[p] : -1; if (p >= 0 && (size_t)p < objs->size() && (*objs)[(size_t)p].uid == uid) { GObj* r = &(*objs)[(size_t)p]; if (byUidCheck() && byUidScan(uid) != r) { std::fprintf(stderr, "ST_BYUIDCHECK: the indexed object of uid %d is not the scan's\n", uid); std::abort(); } return r; } } return byUidScan(uid); }
};

inline bool mode(const Mem& P, size_t m) { return P.u8(m) != 0; }
inline double dirOf(const Mem& P) { return P.u8(po::Upside) ? -1.0 : 1.0; }

inline void setYVelocity(Mem& P, double v) {
    const double ip = (double)(int)v;
    if (v != ip) P.f64(po::Vy, std::round((v - ip) * 1000.0) / 1000.0 + ip);
    else P.f64(po::Vy, v);
}

inline bool slopeDbgOn(const Mem& P) {
    static double lo = 1.0, hi = 0.0;
    static const bool enabled = [] { if (const char* e = std::getenv("ST_SLOPEDBG")) { std::sscanf(e, "%lf,%lf", &lo, &hi); return true; } return false; }();
    if (!enabled) return false;
    const double x = (double)P.f32(po::PosX);
    return x >= lo && x <= hi;
}
inline FILE* slopeDbgOut() {
    static FILE* f = [] { const char* p = std::getenv("ST_SLOPEDBG_FILE"); FILE* h = p ? std::fopen(p, "a") : nullptr; if (h) std::setvbuf(h, nullptr, _IONBF, 0); return h ? h : stderr; }();
    return f;
}
inline void setPosition(Mem& P, float x, float y, int line = __builtin_LINE()) {
    if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg setPosition (collide.hpp or caller line %d): x %.4f -> %.4f, y %.4f -> %.4f\n", line, (double)P.f32(po::PosX), (double)x, (double)P.f32(po::PosY), (double)y);
    P.f32(po::PosX, x); P.f32(po::PosY, y);
    P.u8(0x368, 1);
    P.u8(0x369, 1);
}

inline std::pair<float, float> plainPlayerRectSize(const Mem& P, float fx, float fy) {
    const float sx = P.f32(0x488), sy = P.f32(0x48c); const bool mirrored = P.u8(0x36d) != 0;
    const float w = (P.f32(0x2fc) * (mirrored ? std::fabs(sx) : sx)) * fx, h = (P.f32(0x300) * (mirrored ? std::fabs(sy) : sy)) * fy;
    return P.u8(0x390) ? std::pair{h, w} : std::pair{w, h};
}

inline void refreshRect(Mem& P) {
    if (!P.u8(0x368)) return;
    const auto [w, h] = plainPlayerRectSize(P, P.f32(0x394), P.f32(0x398));
    P.f32(0x360, w); P.f32(0x364, h);
    P.f32(0x358, P.f32(po::PosX) - w * 0.5f); P.f32(0x35c, P.f32(po::PosY) - h * 0.5f);
    P.u8(0x368, 0);
}

inline void playerRect(Mem& P, float& rx, float& ry, float& rw, float& rh) {
    refreshRect(P);
    rw = P.f32(0x360); rh = P.f32(0x364);
    rx = P.f32(po::PosX) - rw * 0.5f; ry = P.f32(po::PosY) - rh * 0.5f;
}

inline bool levelFlipping(const Mem& P, const Layer& L) { return P.u8(0x7ec) != 0 && L.flipAmt != 0.0f && L.flipAmt != 1.0f; }

struct Ctx;
inline bool rectsIntersect(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh);
inline bool collidedWithObjectInternal(Ctx& c, float dt, GObj* O, const float* rectArg, bool noOverlap);
inline bool collidedWithObject(Ctx& c, float dt, GObj* O, const float* rectArg, bool noOverlap);
inline void runBallRotation(Mem& P, float f);
inline void runNormalRotation(Mem& P, bool force, float f);

inline void rotReset(Mem& P) {
    P.put<uint16_t>(0x730, 0);
    P.u8(0x670, 0);
    P.i32(0x728, 0);
}

inline void hitGround(Ctx& c, const GObj* o, bool p3) {
    (void)o;
    Mem& P = c.P;
    const double dir = dirOf(P);
    const double vy = P.f64(po::Vy);
    P.u8(0xb30, 0);
    if (P.u8(po::G2) == 0 && !p3 && P.u8(0x733) == 0 && !levelFlipping(P, c.L)) P.u8(0x908, P.u8(0x908) == 0 ? 1 : 0);

    if (!P.u8(po::ModeWave) && P.f32(0xc44) != 0.0f) P.f32(0xc44, 0.0f);
    P.f64(po::Vy, 0.0);
    P.u8(0xb21, 0);
    if (P.u8(0x5a0) == 0) P.u8(0x5a0, 1);
    P.u8(po::G2, 1);
    P.u8(0xa31, p3 ? 0 : 1);
    if (dir * vy <= 5.0) {
        P.f64(0xa18, P.f64(po::Time));
        P.u8(po::G, 1);
    }
    P.u8(0x7f0, 1);
    P.i32(0xae4, 2);
    if (!P.u8(po::ModeBall)) {
        if (P.u8(0x730) || P.u8(po::WasOnSlope)) rotReset(P);
    } else {
        if (P.u8(0x670) && !P.u8(po::OnSlope)) rotReset(P);
        if (P.u8(0x731)) rotReset(P);
        if (!P.u8(0x730) && !P.u8(0xa32) && !P.u8(0x9ec)) { rotReset(P); runBallRotation(P, 1.0f); }
    }

    P.f32(0xa34, P.f32(po::PosX));
    P.f32(0xa38, P.f32(po::PosY));
    if (!P.u8(po::ModeShip) && !P.u8(po::ModeUfo) && !P.u8(po::ModeWave) && !P.u8(po::ModeSwing) && P.u8(0x7eb)) {
        if (P.u8(0x931) == 0) {  }
        if (P.u8(0x980)) P.u8(0x980, 0);
        P.u8(0x981, 1);
    }
    P.u8(0x7eb, 0);
}

inline void hitGroundNoJump(Ctx& c, bool p3 = false) {
    Mem& P = c.P;
    const uint8_t g = P.u8(po::G), g2 = P.u8(po::G2);
    const double t = P.f64(0xa18);
    hitGround(c, nullptr, p3);
    P.f64(0xa18, t);
    P.u8(po::G2, g2);
    P.u8(po::G, g);
}

inline void updateCollide(Ctx& c, int kind, const GObj* o) {
    Mem& P = c.P;
    refreshRect(P);
    const float hw = P.f32(0x364) * 0.5f;
    const float hh = P.f32(0x360) * 0.5f;
    (void)hh;
    const bool flip = P.u8(po::Upside) != 0;
    const int uid = o ? o->uid : 0;
    const float y = P.f32(po::PosY);
    if (kind == 0) {
        const int s = flip ? -1 : 1;
        const double v = (double)((float)s * hw + y);
        double cur = P.f64(po::CeilTopY);
        double nv = v;
        if (cur != 0.0) { nv = cur; if (!flip) { if (v <= cur) nv = v; } else if (cur <= v) nv = v; }
        P.f64(po::CeilTopY, nv);
        if (uid == 0 || uid == P.i32(po::CollisionTopUid)) return;
        P.i32(po::CollisionTopUid, uid);
        c.topDict.insert(uid);
    } else if (kind == 1) {
        const int s = flip ? -1 : 1;
        const double v = (double)(y - (float)s * hw);
        double cur = P.f64(po::FloorBottomY);
        double nv = v;
        if (cur != 0.0) { nv = cur; if (!flip) { if (cur <= v) nv = v; } else if (v <= cur) nv = v; }
        P.f64(po::FloorBottomY, nv);
        if (uid == 0 || uid == P.i32(po::CollisionBottomUid)) return;
        P.i32(po::CollisionBottomUid, uid);
        c.botDict.insert(uid);
    }
}

inline GObj* objAt(Ctx& c, size_t off) { return c.byUid((int)c.P.get<int64_t>(off) - 1); }
inline void setObj(Ctx& c, size_t off, const GObj* o) { c.P.put<int64_t>(off, o ? (int64_t)o->uid + 1 : 0); }

inline void boostPlayer(Ctx& c, float v) {
    Mem& P = c.P;
    P.u8(po::Boost, 1);
    P.u8(po::G2, 0);
    P.u8(po::G, 0);
    P.u8(0x7eb, 1);
    P.u8(0x95a, 1);
    const double ip = (double)(int)v;
    double d = (double)v;
    if (d != ip) d = std::round((d - ip) * 1000.0) / 1000.0 + ip;
    P.f64(po::Vy, d);
    if (!P.u8(0x9ec)) {
        if (!P.u8(po::ModeShip) && !P.u8(po::ModeUfo) && !P.u8(po::ModeWave) && !P.u8(po::ModeSwing) && !P.u8(po::ModeBall) && !P.u8(po::ModeRobot)) {
            if (!P.u8(po::ModeSpider)) {
                P.u8(0x731, 0);
                P.u8(0x670, 0);
                const float k = P.f32(0x9f8) == 1.0f ? 0.8666667f : 0.6666667f;
                const int i = P.u8(po::Upside) ? 0xb4 : -0xb4;
                P.f32(0x728, (float)i / k);
                P.u8(0x730, 1);
            }
        }
    }
    P.f32(0xa34, P.f32(po::PosX));
    P.f32(0xa38, P.f32(po::PosY));
}

inline void playerFlipGravity(Ctx& c, uint8_t up, bool p3); inline void dualFlipSite(Ctx& c, uint8_t up0, bool p3, bool count = true); inline bool dualWillSwitch(Ctx& c, int type); inline bool dualPortalHook(Ctx& c, bool on); inline void playerRotateGameplay(Ctx& c, const GObj& o);
inline void didHitHead(Ctx& c) {
    Mem& P = c.P;
    if (0 < P.i32(0xb88)) {
        playerFlipGravity(c, P.u8(po::Upside) == 0 ? 1 : 0, true);
        P.f64(po::Vy, P.u8(po::Upside) ? 2.0 : -2.0);
        P.u8(po::Boost, 1);
        P.u8(po::G2, 0);
        if (0 < P.i32(0xb7c)) { P.u8(po::G, 0); P.put<uint16_t>(0x98d, 0); }
    }
}

inline void postCollision(Ctx& c, float dt, bool p3) {
    Mem& P = c.P;
    float fVar24 = dt * 4.0f;
    if (P.u8(0xc4e) == 0) fVar24 = p3 ? 0.5f : 1.0f;
    uint8_t cVar21 = P.u8(0xb09), cVar22 = P.u8(0xb08);
    if (cVar21 && cVar22) { if (!P.u8(0xb0a)) cVar21 = 0; else cVar22 = 0; }
    GObj* ground = objAt(c, po::GroundObj);
    if (ground && ground->inactive) { setObj(c, po::GroundObj, nullptr); ground = nullptr; }
    GObj* slopeObj = objAt(c, po::SlopeObj);
    if (slopeObj && slopeObj->inactive) setObj(c, po::SlopeObj, nullptr);
    if (ground) P.u8(0xb30, ground->b519 ? 1 : 0);
    if (P.u8(po::OnSlope) && P.get<int64_t>(po::Cd0) && !P.u8(0x9c0)) {
        GObj* d0 = objAt(c, po::Cd0);
        if (d0) P.u8(0xb30, d0->b519 ? 1 : 0);
    }
    const uint8_t cVar15 = (P.f64(po::CeilTopY) == 0.0 && P.f64(po::FloorBottomY) == 0.0) ? 0 : 1;
    if (P.u8(po::ModeWave) && P.u8(0xb41) && cVar15 == 0) P.u8(0x5a0, 0);
    P.u8(0xb41, cVar15);
    const bool flip = P.u8(po::Upside) != 0;
    if (P.u8(po::OnSlope) != P.u8(po::WasOnSlope) && P.u8(po::ModeWave)) P.u8(0x5a0, 0);

    if (P.u8(po::OnSlope) != P.u8(po::WasOnSlope) && P.u8(po::OnSlope) == 0) {
        P.f64(0xb58, P.f64(po::Time));
        const float v = P.f32(0x9bc);
        const double vy = P.f64(po::Vy);
        const bool is95b = P.u8(0x95b) != 0;
        bool bVar23;
        if (!flip) bVar23 = (v < 0.0f && (double)v < vy && is95b) || (0.0f < v && vy <= (double)v && (double)v != vy && !is95b);
        else bVar23 = !(((0.0f <= v) || (vy <= (double)v) || !is95b) && ((v <= 0.0f) || ((double)v <= vy) || is95b));
        const bool gate1 = P.u8(po::Boost) == 0 || P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing) || P.u8(po::ModeBall);
        if (gate1 && bVar23) {
            double dVar28 = P.f64(po::Time) - P.f64(0x598);
            double dVar27 = 1.0;
            if (dVar28 < 0.10000000149011612) {
                dVar28 *= 10.0;
                dVar27 = 0.4000000059604645;
                if (0.4000000059604645 <= dVar28) dVar27 = dVar28;
            }
            const float fVar29 = (float)((double)v * dVar27);
            bool lt, eq;
            if (!flip) {
                if (!is95b || !P.u8(0x694)) { eq = (double)fVar29 == vy; lt = (double)fVar29 < vy; }
                else { eq = vy == (double)fVar29; lt = vy < (double)fVar29; }
            } else {
                if (is95b || !P.u8(0x694)) { eq = vy == (double)fVar29; lt = vy < (double)fVar29; }
                else { eq = (double)fVar29 == vy; lt = (double)fVar29 < vy; }
            }
            if (!lt && !eq) boostPlayer(c, fVar29);
        } else {
            const bool cond = !flip ? (v <= 0.0f && v != 0.0f) : (0.0f < v);
            if (cond && P.u8(po::Boost) == 0 && P.u8(0x98d) == 0 && P.u8(0x98e) == 0 && P.u8(0x95b) == P.u8(po::Upside)) {
                P.u8(po::G2, 0);
                const int iVar5 = flip ? -1 : 1;
                double d = (double)iVar5 * -P.f64(0x940);
                if (d != (double)(int)d) d = std::round((d - (double)(int)d) * 1000.0) / 1000.0 + (double)(int)d;
                P.f64(po::Vy, d);
                P.u8(po::G, 0);
                if (!P.u8(0xa32) && !P.u8(0x9ec)) { rotReset(P); if (!P.u8(po::ModeBall)) runNormalRotation(P, false, 1.0f); else runBallRotation(P, 1.0f); }
            }
        }
        if (P.f64(0xb28) > 0.0 && ((cVar21 && P.u8(0xb63)) || (cVar22 && !P.u8(0xb63)))) {
            P.u8(0xb21, 0);
            P.f64(0xb28, 0.0);
            P.u8(0xb60, 1);
        }
        P.f64(0x940, 0.0);
        P.f32(0x9bc, 0.0f);
        P.f64(0x938, 0.0);
        P.put<int64_t>(po::Cd0, 0);
    }

    bool done = false;
    if (!(P.f64(po::CeilTopY) == 0.0 || P.f64(po::FloorBottomY) == 0.0 || P.u8(0xc48))) {
        const float fVar26 = P.u8(po::Platformer) ? 0.8f : 0.7f;
        float rx, ry, rw, rh;
        playerRect(P, rx, ry, rw, rh);
        bool bVar23 = false;
        const float fVar25 = (float)std::fabs(P.f64(po::CeilTopY) - P.f64(po::FloorBottomY));
        const float py = P.f32(po::PosY), pPrev = P.f32(po::PrevY);
        if (fVar25 == 0.0f) bVar23 = true;
        else if (!flip) { if (P.f64(po::CeilTopY) < (double)py && P.f64(po::CeilTopY) < (double)pPrev) bVar23 = true; }
        else if ((double)py < P.f64(po::CeilTopY) && (double)pPrev < P.f64(po::CeilTopY)) bVar23 = true;
        if (!(bVar23 || rh * fVar26 <= fVar25) && P.u8(0xc4c) == 0) {
            if (P.u8(0x7ed) == 0) GDCOL_DIED(c); else P.u8(0x98c, 1);
            done = true;
        }
    }
    if (P.u8(0xc4c) == 0) {
        for (int u : c.topDict) {
            if (c.botDict.count(u)) {
                if (P.u8(0x7ed) != 0) P.u8(0x98c, 1); else GDCOL_DIED(c);
                return;
            }
        }
    }
    if (done) return;

    {
        bool moved = false;
        GObj* g = objAt(c, po::GroundObj);
        const bool sw = P.u8(po::Sideways) != 0;
        if (g && P.get<int64_t>(po::SlopeObj) == 0 && !g->b518) {
            if (g->cx != g->prevCx || g->cy != g->prevCy) {
                const float was = sw ? g->prevCx : g->prevCy, now = sw ? g->cx : g->cy;
                if (!flip) { if (now < was) moved = true; }
                else if (was < now) moved = true;
            }
        }
        if (c.botDict.empty() || moved) {
            P.u8(0x660, 0);
            setObj(c, po::GroundObj, nullptr);
            if (g && moved) {
                float lim = (P.u8(po::Platformer) ? 10.0f : 5.0f) * dt;
                if (g->b51c) lim = dt * 20.0f;
                float px, py, pw, ph;
                playerRect(P, px, py, pw, ph);
                float tx = g->rx, ty = g->ry, tw = g->rw, th = g->rh;
                if (sw) tw += lim; else th += lim;
                bool near_;
                if (!flip) near_ = sw ? (px - (g->rx + g->rw)) < lim : (py - (g->ry + g->rh)) < lim;
                else { near_ = sw ? (g->rx - (px + pw)) < lim : (g->ry - (py + ph)) < lim; if (sw) tx -= lim; else ty -= lim; }
                bool inter = rectsIntersect(px, py, pw, ph, tx, ty, tw, th);
                GObj* landOn = g;
                if (!inter && P.get<int64_t>(po::Collided)) {
                    inter = true;
                    if (GObj* col = objAt(c, po::Collided)) landOn = col;
                }
                if (near_ && inter) { P.u8(0x660, 1); collidedWithObject(c, 0.0f, landOn, nullptr, false); }
            }
        }
        bool slopeMoved = false;
        GObj* s = objAt(c, po::SlopeObj);
        if (s && !s->b518) {
            if (s->cx != s->prevCx || s->cy != s->prevCy) {
                if (!flip) { if (s->cy < s->prevCy) slopeMoved = true; }
                else if (s->prevCy < s->cy) slopeMoved = true;
            }
        }
        if (c.botDict.empty() || slopeMoved) {
            P.u8(0x660, 0);
            setObj(c, po::SlopeObj, nullptr);
            if (slopeMoved) { P.u8(0x660, 1); ++c.unsupported; }
        }
    }
    {
        double dVar27 = P.f64(0x638);
        const double dVar28 = P.f64(0x630);
        if (dVar27 != 0.0 && P.i32(0xaec) < 1 && fVar24 * 0.5f < (float)std::fabs(dVar27 - dVar28)) {
            if (!flip) {
                if (5.0 < dVar27 && dVar28 < dVar27) {
                    if (20.0 <= dVar27) dVar27 = 20.0;
                    if (dVar27 <= -20.0) dVar27 = -20.0;
                    P.f64(0x638, dVar27);
                    if (P.f64(po::Vy) <= dVar27) { boostPlayer(c, (float)dVar27); setObj(c, po::SlopeObj, nullptr); setObj(c, po::GroundObj, nullptr); }
                    else { setObj(c, po::SlopeObj, nullptr); setObj(c, po::GroundObj, nullptr); }
                }
            } else if (dVar27 < -5.0 && dVar27 < dVar28) {
                if (20.0 <= dVar27) dVar27 = 20.0;
                if (dVar27 <= -20.0) dVar27 = -20.0;
                P.f64(0x638, dVar27);
                if (dVar27 <= P.f64(po::Vy)) boostPlayer(c, (float)dVar27);
                setObj(c, po::SlopeObj, nullptr);
                setObj(c, po::GroundObj, nullptr);
            }
        }
    }

    P.put<int64_t>(po::Collided, 0);
    const double c5 = P.f64(0x628);
    if (c5 != 0.0) P.f64(0xa28, P.f64(po::Time));
    if (P.f64(0x640) == 0.0 || c5 != 0.0) {
        P.f64(0x640, c5);
        P.u8(0x648, p3 ? 1 : 0);
    } else if (0.03333333507180214 <= P.f64(po::Time) - P.f64(0xa28)) {
        P.f64(0x640, 0.0);
    }
    P.f64(0x628, 0.0);
    P.f64(0x638, P.f64(0x630));
    P.f64(0x630, 0.0);
    P.f64(0x658, P.f64(0x650));
    P.f64(0x650, 0.0);
    P.f64(0xb38, 0.0);
    if (P.u8(po::G2)) P.u8(0xb18, 0);
    if (!P.u8(po::OnSlope) && !P.u8(po::WasOnSlope)) P.i32(0x690, 0);
    P.f64(po::VyPrev, P.f64(po::Vy));
    P.i32(0x9d0, P.i32(0x9d0) - 1);
}

inline bool slopeIsTop(int dir) { return dir == 1 || (((unsigned)(dir - 3)) & 0xfffffffcu) == 0 && dir != 4; }

inline double slopeYPos(const GObj& o, float x) {
    const float minX = o.rx, maxX = o.rx + o.rw, minY = o.ry, maxY = o.ry + o.rh;
    double d = (double)x, r;
    if ((double)minX < d) {
        d = (d - (double)maxX) * (double)(o.rh / o.rw);
        r = !o.slopeUphill ? (double)minY - d : d + (double)maxY;
    } else {
        d = ((double)minX - d) * (double)(o.rh / o.rw);
        r = !o.slopeUphill ? d + (double)maxY : (double)minY - d;
    }
    if (o.slopeHazard) r += slopeIsTop(o.slopeDir) ? -4.0 : 4.0;
    return r;
}

inline bool rectsIntersect(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {

    return !(ax + aw < bx || bx + bw < ax || ay + ah < by || by + bh < ay);
}

inline bool collidedWithObjectInternal(Ctx& c, float dt, GObj* O, const float* rectArg , bool noOverlap);
inline void collidedWithSlope(Ctx& c, float dt, GObj* o, bool forced);

inline void checkSnapJumpToObject(Ctx& c, const GObj* O) {
    Mem& P = c.P;
    if (!O) return;
    const GObj* S = objAt(c, po::SnappedTo);
    if (S && S->uid != O->uid && S->type == 0) {
        const bool flip = P.u8(po::Upside) != 0;
        const float fVar1 = P.f32(0x9fc);
        float fVar12 = 90.0f, fVar10 = 120.0f, fVar16 = 90.0f, fVar15 = 150.0f, fVar14 = 1.0f;
        const bool mini = P.f32(0x9f8) != 1.0f;
        if (fVar1 == 0.9f) { fVar12 = fVar16; if (mini) { fVar10 = 90.0f; fVar12 = fVar16; } }
        else if (fVar1 == 0.7f) { fVar16 = 60.0f; fVar15 = 120.0f; fVar10 = 90.0f; fVar12 = fVar16; }
        else if (fVar1 == 1.1f) { fVar10 = 150.0f; fVar16 = 120.0f; fVar15 = 195.0f; fVar14 = 2.0f; fVar12 = fVar16; if (mini) fVar10 = 90.0f; }
        else if (fVar1 == 1.3f) { fVar10 = 180.0f; fVar15 = 225.0f; fVar16 = 135.0f; fVar14 = 2.0f; fVar12 = fVar16; if (mini) fVar10 = 90.0f; }
        const float sx = S->cx, sy = S->cy, ox = O->cx, oy = O->cy;
        const float d = flip ? -1.0f : 1.0f;
        bool hit = false;
        if (!(fVar14 < std::fabs(ox - (sx + fVar10))) && !(fVar14 < std::fabs(oy - (d * 30.0f + sy)))) hit = true;
        else if (std::fabs(ox - (sx + fVar15)) <= fVar14 && std::fabs(oy - (sy - d * 30.0f)) <= fVar14) hit = true;
        else if (!(fVar14 < std::fabs(ox - (sx + fVar12))) && !(fVar14 < std::fabs(oy - (d * 60.0f + sy)))) hit = true;
        if (hit) {
            double dVar4 = (double)O->cx + P.f64(0x840);
            const double dVar11 = (double)P.f32(po::PosX);
            const double f14 = (double)fVar14;
            if (f14 < std::fabs(dVar4 - dVar11)) dVar4 = dVar4 <= dVar11 ? dVar11 - f14 : f14 + dVar11;
            setPosition(P, (float)dVar4, P.f32(po::PosY));
        }
    }
    setObj(c, po::SnappedTo, O);
    P.f64(0x840, (double)(P.f32(po::PosX) - O->cx));
}

inline bool preSlopeCollision(Ctx& c, float dt, GObj* o) {
    Mem& P = c.P;
    if (o->uid == P.i32(0x690)) return false;
    const float cx = o->rx, cy = o->ry, cw = o->rw, ch = o->rh;
    float px, py, pw, ph;
    playerRect(P, px, py, pw, ph);
    const int dir = o->slopeDir;
    bool bVar11 = false;
    float fVar14 = 0.0f;
    const bool bVar2 = dir == 2 || ((((unsigned)(dir - 3)) & 0xfffffffcu) == 0 && dir != 5);
    const bool bVar1 = dir < 7 && ((0x6au >> dir) & 1);
    float fVar15 = (!P.u8(po::Platformer) || (!P.u8(po::OnSlope) && !P.u8(po::WasOnSlope))) ? 0.0f : 5.0f;

    const float rampAdvance = P.u8(po::Sideways) ? o->cy - o->prevCy : o->cx - o->prevCx;
    float fVar12 = (float)((double)P.f32(0x9fc) * P.f64(0x7c0) * (double)dt);
    const float X = P.f32(po::PosX), Y = P.f32(po::PosY);
    auto strip = [&](float sx, int iVar3) {
        fVar14 = (float)iVar3;
        fVar15 = fVar14 + fVar15;
        const float fVar13 = ch - (fVar15 + fVar15);
        const float s[4] = {sx, fVar15 + cy, 1.0f, fVar13};
        bVar11 = true;
        if (rectsIntersect(px, py, pw, ph, s[0], s[1], s[2], s[3])) collidedWithObjectInternal(c, dt, o, s, false);
    };
    bool done = false;
    if (bVar2) {
        if (((P.u8(po::Leftward) == 0 || P.u8(po::Platformer)) || rampAdvance < fVar12) && X <= cx && cx != X) {
            strip(cx, (P.u8(po::Leftward) == 0 || P.u8(po::Platformer)) ? 0 : 1);
            done = true;
        }
    } else if ((P.u8(po::Leftward) != 0 || P.u8(po::Platformer)) || fVar12 < rampAdvance) {
        if (cx + cw < X) {
            strip((cw + cx) - 1.0f, (P.u8(po::Leftward) == 0 && !P.u8(po::Platformer)) ? 1 : 0);
            done = true;
        }
    }
    (void)done;
    float bx, by, bw, bh;
    const float ow = o->rw - (fVar14 + fVar14);
    bool take = false;
    if (bVar1) {
        bx = o->rx + fVar14; by = (o->ry + o->rh) - 1.0f; bw = ow; bh = 1.0f;
        take = (bh + by) <= Y;
    } else {
        bx = o->rx + fVar14; by = o->ry; bw = ow; bh = 1.0f;
        take = Y <= (bh + by);
    }
    if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg pre uid %d dir %d uphill %d bVar1 %d bVar2 %d X %.4f Y %.4f | player rect %.3f %.3f %.3f %.3f | ramp rect %.3f %.3f %.3f %.3f | strip %.3f %.3f %.3f %.3f take %d fVar14 %.1f advance %.4f\n", o->uid, dir, (int)o->slopeUphill, (int)bVar1, (int)bVar2, (double)X, (double)Y, (double)px, (double)py, (double)pw, (double)ph, (double)o->rx, (double)o->ry, (double)o->rw, (double)o->rh, (double)bx, (double)by, (double)bw, (double)bh, (int)take, (double)fVar14, (double)rampAdvance);
    if (take) {
        bVar11 = true;
        const float s[4] = {bx, by, bw, bh};
        if (rectsIntersect(px, py, pw, ph, s[0], s[1], s[2], s[3])) collidedWithObjectInternal(c, dt, o, s, false);
    } else if (!bVar11) {
        P.u8(po::NodeFlag671, 0);
        if (!P.u8(po::OnSlope)) {
            c.touched.push_back(o->uid);
            GObj* cf = objAt(c, po::Cf);
            bool set = true;
            if (cf) {
                const bool cfTop = cf->slopeUphill == false || slopeIsTop(cf->slopeDir);
                const bool oTop = o->slopeUphill == false || slopeIsTop(o->slopeDir);
                if (cfTop && oTop) {
                    if (o->cx <= cf->cx && cf->cx != o->cx) set = true;
                    else set = false;
                    if (set) {  }
                    else {

                        if (cf->slopeUphill == false || slopeIsTop(cf->slopeDir)) set = false;
                        else set = !(o->cx < cf->cx || o->cx == cf->cx);
                    }
                } else {
                    if (cf->slopeUphill == false || slopeIsTop(cf->slopeDir)) set = false;
                    else set = !(o->cx < cf->cx || o->cx == cf->cx);
                }
            }
            if (set) setObj(c, po::Cf, o);
        }
    }

    float ox, oy, ow2, oh;
    ox = o->rx; oy = o->ry; ow2 = o->rw; oh = o->rh;
    const bool inter = rectsIntersect(ox, oy, ow2, oh, px, py, pw, ph);
    return bVar11 ? true : !inter;
}

inline void collidedWithSlopeInternal(Ctx& c, float dt, GObj* o, bool forced, float turnDy = 0.0f) {
    Mem& P = c.P;
    if (!forced && preSlopeCollision(c, dt, o)) { if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg main uid %d: preSlopeCollision handled it\n", o->uid); return; }
    if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg main uid %d: entered, WasOnSlope %d OnSlope %d forced %d\n", o->uid, (int)P.u8(po::WasOnSlope), (int)P.u8(po::OnSlope), (int)forced);
    const bool flip = P.u8(po::Upside) != 0;
    float px, py, pw, ph;
    playerRect(P, px, py, pw, ph);
    const float sx = o->rx, sy = o->ry, sw = o->rw, sh = o->rh;
    bool bVar20 = !o->slopeUphill;
    bool bVar23;
    if (P.u8(po::Platformer) == 0) {
        if (P.u8(po::Leftward) == 0) bVar23 = false;
        else { bVar23 = true; bVar20 = o->slopeUphill; }
    } else bVar23 = false;
    const int dir = o->slopeDir;
    const bool cVar4 = slopeIsTop(dir);
    bool bVar21 = false, bVar19 = false;

    const bool sideways = P.u8(po::Sideways) != 0;
    const float rampAdvance = sideways ? o->cy - o->prevCy : o->cx - o->prevCx;
    const float rampAcross = sideways ? o->prevCx - o->cx : o->prevCy - o->cy;
    if ((double)P.f32(0x9fc) * P.f64(0x7c0) * (double)dt < (double)rampAdvance) {
        if (!flip) { if (bVar20) bVar21 = true; } else bVar21 = !bVar20;
        bVar19 = true;
        bVar20 = !bVar20;
    }
    const uint8_t cVar6s = P.u8(po::Upside);
    if (cVar6s != P.u8(po::Sideways)) bVar20 = !bVar20;
    if (P.u8(po::WasOnSlope)) {
        const int iVar15 = flip ? -1 : 1;
        if (0.0f < (float)iVar15 * P.f32(0x9bc) && bVar20 && (P.u8(0x95b) != 0) == cVar4 && P.u8(0x95b) == cVar6s) return;
    }
    float fVar28 = sh / (float)((double)sw / ((double)P.f32(0x9fc) * P.f64(0x7c0)));
    const float ratio = fVar28;
    if (P.u8(po::WasOnSlope)) {
        const int iVar15 = flip ? -1 : 1;
        if (0.0f < (float)iVar15 * P.f32(0x9bc) && (double)fVar28 < P.f64(0x940)) return;
    }
    {
        uint8_t bVar5 = bVar20 ? 1 : 0;
        if (P.u8(po::WasOnSlope)) bVar5 = (uint8_t)(bVar5 * 4);
        fVar28 = (float)bVar5;
    }

    float local_d4 = rampAcross;
    bool bVar17 = !flip ? (local_d4 > 0.0f) : (local_d4 < 0.0f);
    if (forced || bVar17) {
        local_d4 = std::fabs(local_d4);
        const float lim = P.u8(po::Platformer) ? 10.0f : 5.0f;
        if (lim * dt <= local_d4) local_d4 = lim * dt;
        fVar28 += local_d4;
    }
    float fVar29 = ph * 0.5f;
    float fVar24 = std::cos((float)P.f64(0x938));
    fVar29 = fVar29 / fVar24;
    const float X = P.f32(po::PosX), Y = P.f32(po::PosY);
    if (!flip) fVar24 = (Y - fVar29) - fVar28;
    else fVar24 = fVar29 + Y + fVar28;
    {
        const uint8_t cVar6 = P.u8(po::WasOnSlope);
        const bool inset = rectsIntersect(px, py, pw, ph, sx, sy + 1.0f, sw, sh - 2.0f);
        if (c.primeWords) {} else if (cVar6 == 0) { if (!inset) return; }
        else if (!flip) { if (sy + sh < fVar24) return; }
        else { if (fVar24 < sy) return; }
    }

    const float posX0 = X;
    float fVar29b = sy;
    float fVar25 = sy + sh;
    const float ang = std::atan(sh / sw);
    float fVar31 = (ph / std::cos(ang)) * 0.5f;
    fVar24 = 0.0f;
    bool bVar7;
    if (P.u8(po::WasOnSlope) == 0 || P.i32(0x690) == o->uid || (P.u8(0x95b) != 0) == cVar4) bVar7 = false;
    else { bVar7 = true; if (!P.u8(po::Platformer)) fVar24 = P.f32(0x9f8) * 20.0f; }
    const double dVar26 = slopeYPos(*o, X);
    float fVar30;
    bool bVar22s;
    bool local_157;
    if (!cVar4) {
        fVar25 = (ph * 0.5f + fVar25) - fVar24;
        fVar24 = ((float)dVar26 + fVar31) - fVar24;
        bVar22s = fVar25 <= fVar24;
        if (bVar22s) fVar24 = fVar25;
        fVar30 = fVar24;
        if (fVar24 <= fVar29b) fVar30 = fVar29b;
        local_157 = fVar24 <= fVar29b;
    } else {
        fVar29b = (fVar29b - ph * 0.5f) + fVar24;
        fVar24 = ((float)dVar26 - fVar31) + fVar24;
        fVar30 = fVar24;
        if (fVar24 <= fVar29b) fVar30 = fVar29b;
        bVar22s = fVar24 <= fVar29b;
        local_157 = fVar25 <= fVar30;
        if (local_157) fVar30 = fVar25;
    }
    uint8_t local_154 = 0;
    bool bVar22 = false;
    bool bVar18 = false, bVar3 = false;
    const bool flyMode = P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing);
    bool gotoKillCheck = false;
    const float posY0 = Y;
    if (flip == cVar4) {
        uint8_t cVar6;
        if (bVar7 || !bVar20 || P.u8(po::OnSlope)) {
            cVar6 = 0;
            if (!bVar20) { cVar6 = forced ? 1 : 0; if (bVar17) cVar6 = 1; }
        } else {
            bool toE3 = false;
            if (P.u8(po::Boost) == 0) {
                if (P.u8(po::ModeShip)) { if (P.u8(0x98d)) toE3 = true; }
            } else {
                if (P.u8(po::ModeShip)) { if (P.u8(0x98d)) toE3 = true; }
                else if (!P.u8(po::ModeUfo) && !P.u8(po::ModeWave)) {
                    if (!P.u8(po::ModeSwing)) toE3 = true;
                    else { if (P.u8(po::ModeShip) && P.u8(0x98d)) toE3 = true; }
                }
            }
            if (toE3) { cVar6 = 0; if (!bVar20) { cVar6 = forced ? 1 : 0; if (bVar17) cVar6 = 1; } }
            else cVar6 = 1;
        }
        if (!flip) {
            if (posY0 < fVar30) bVar17 = true;
            else if (cVar6 != 0 && posY0 < fVar30 + fVar28) {
                if (P.u8(po::ModeUfo)) { bVar17 = 0.0 < P.f64(po::Vy); if (bVar17) bVar17 = false; else bVar17 = true; }
                else bVar17 = true;
            } else bVar17 = false;
        } else {
            if (posY0 <= fVar30) {
                if (cVar6 == 0 || posY0 <= fVar30 - fVar28) bVar17 = false;
                else if (P.u8(po::ModeUfo)) { bVar17 = P.f64(po::Vy) < 0.0; if (bVar17) bVar17 = false; else bVar17 = true; }
                else bVar17 = true;
            } else bVar17 = true;
        }
        if (P.u8(0x98d) == 0 || !flyMode || (bVar20 && !P.u8(po::Platformer))) { bVar18 = false; bVar3 = false; }
        else { bVar18 = true; bVar3 = !(P.u8(po::Platformer) && bVar7); }
        if (bVar17) gotoKillCheck = true;
    } else {
        local_154 = 1;
        if (!bVar20) {
            if ((flyMode) && P.u8(0x98d) != 0) fVar28 = (float)(uint8_t)((P.u8(po::WasOnSlope) != 0) + 1);
        } else fVar28 = 0.0f;
        bool gate = !(bVar7 || ((flyMode && (bVar20 && !P.u8(po::Platformer))) || P.u8(0x9b8) != 0));

        bool contact;
        if (!flip) {
            if (fVar30 < posY0) contact = true;
            else if (gate) { const float f = fVar30 - fVar28; contact = !(posY0 < f) && posY0 != f; }
            else contact = false;
        } else {
            if (fVar30 <= posY0) {
                if (gate) { const float f = fVar30 + fVar28; contact = !(f < posY0) && posY0 != f; }
                else contact = false;
            } else contact = true;
        }
        bVar17 = contact;
        if (P.u8(0x98d) == 0 && !P.u8(po::Platformer) && (flyMode || P.u8(po::ModeBall)) && (bVar20 && P.u8(po::WasOnSlope))) {
            bVar3 = true;
            if (flyMode) bVar22 = bVar20;
        } else {
            bVar3 = false;
            if (P.u8(0x98d) == 0 && flyMode) bVar22 = bVar20;
        }
        if (bVar17) {
            const bool cubeLike = !c.primeWords && !P.u8(po::ModeShip) && !P.u8(po::ModeUfo) && !P.u8(po::ModeWave) && !P.u8(po::ModeSwing) && !P.u8(po::ModeBall)
                                  && !P.u8(po::Platformer) && P.i32(0xb84) < 1;
            if (cubeLike) {
                const double t = P.f64(po::Time);
                if ((P.f64(0x7e0) != 0.0 && t - P.f64(0x7e0) < 0.1) || (P.f64(0x808) != 0.0 && t - P.f64(0x808) < 0.1)) {
                    setPosition(P, X, fVar30);
                    double d = P.f64(po::Vy);
                    if (!flip) { if (-2.0 <= d) d = -2.0; } else if (d <= 2.0) d = 2.0;
                    setYVelocity(P, d);
                    P.u8(po::G, 0);
                    P.u8(po::G2, 0);
                    return;
                }
                float yy = posY0;
                bool b;
                if (!flip) { yy -= 2.0f; b = yy < fVar30; } else { yy += 2.0f; b = fVar30 < yy; }
                if (b || yy == fVar30) { P.u8(po::G, 0); P.u8(po::G2, 0); return; }
                if (P.u8(0xc4c)) { bVar18 = false; gotoKillCheck = true; }
                else { if (P.u8(0x7ed)) { P.u8(0x98c, 1); return; } GDCOL_DIED(c); return; }
            } else { bVar18 = false; gotoKillCheck = true; }
        } else bVar18 = false;
    }
    if (c.primeWords) { bVar17 = true; gotoKillCheck = false; } if (gotoKillCheck) {

        const bool hazard = o->slopeHazard;
        const bool B = (!bVar7 && (!P.u8(po::ModeWave) || 0 < P.i32(0xb80))) || P.u8(po::Platformer) || 0 < P.i32(0xb84);
        if (!((!hazard && B) || P.u8(0xc4c))) {
            if (P.u8(0x7ed)) { P.u8(0x98c, 1); return; }
            GDCOL_DIED(c);
            return;
        }
    }
    if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg main uid %d: flip %d top %d bVar20 %d bVar7 %d fVar24 %.4f fVar25 %.4f fVar29b %.4f fVar30 %.4f slopeY %.4f fVar28 %.4f posY0 %.4f contact %d kill %d bVar3 %d\n", o->uid, (int)flip, (int)cVar4, (int)bVar20, (int)bVar7, (double)fVar24, (double)fVar25, (double)fVar29b, (double)fVar30, dVar26, (double)fVar28, (double)posY0, (int)bVar17, (int)gotoKillCheck, (int)bVar3);

    const float offsetSnap = sideways ? (float)((double)fVar30 - turnDy) : fVar30;
    const uint8_t cVar6x = bVar22s ? 1 : 0;
    if (P.u8(po::WasOnSlope)) {
        const bool changed = P.f64(0x948) != (double)fVar30 && (!sideways || P.f64(0x950) != (double)offsetSnap);
        if (changed || (P.u8(po::Platformer) && std::fabs(P.f64(0xb00)) < 0.1)) {
            if (rampAcross != 0.0f && ((cVar6x && P.u8(0x958)) || (local_157 && P.u8(0x959))) && P.u8(0x9ec) == 0
                && (!P.u8(po::Platformer) || 0.1 < std::fabs(P.f64(0xb00))))
                bVar17 = false;
        } else bVar17 = false;
    }
    if (bVar20 && P.u8(po::ModeWave) && P.u8(0x98d) && cVar4 == flip) return;
    if (!bVar17) return;
    setObj(c, po::Cd0, o);
    P.f32(0x6a0, std::atan(sh / sw));
    P.put<int64_t>(po::Cf, P.get<int64_t>(po::Cd0));
    c.touched.push_back(o->uid);
    const float fAng = ang;
    P.f64(0x688, (double)(fVar31 - ph * 0.5f));
    P.u8(0x95b, cVar4 ? 1 : 0);
    P.f64(0x948, (double)fVar30);
    P.f64(0x950, (double)offsetSnap);
    P.i32(0x690, o->uid);
    P.u8(0x694, bVar20 ? 1 : 0);
    const double dVar26a = P.f64(0x938);
    P.u8(0x958, cVar6x);
    P.u8(0x959, local_157 ? 1 : 0);
    int iVar15 = flip ? -1 : 1;
    if (!bVar20) iVar15 = -iVar15;
    int iVar8 = -iVar15;
    if (!bVar19) iVar8 = iVar15;
    iVar15 = -iVar8;
    if (!bVar23) iVar15 = iVar8;
    iVar8 = iVar15;
    if (P.u8(po::Sideways)) iVar8 = -iVar15;
    P.f64(0x938, (double)((float)iVar8 * fAng * 57.29578f * 0.017453292f));
    setPosition(P, X, fVar30);
    P.u8(po::OnSlope, 1);
    if (P.u8(po::WasOnSlope) == 0) { P.f64(0x598, P.f64(po::Time)); P.f64(0x568, P.f64(po::Vy)); }
    P.u8(po::OnSlopeUnder, local_154);
    if (!bVar3) {
        double dVar27 = P.f64(po::Vy);
        if (local_154 == 0) {
            const float fv = (float)dVar27;
            hitGround(c, o, false);
            if (!flip) { if (5.0f < fv) setYVelocity(P, (double)fv); } else if (fv < -5.0f) setYVelocity(P, (double)fv);
            updateCollide(c, 1, o);
            setObj(c, po::SlopeObj, o);
            const float a2 = std::atan(sh / sw);
            P.f32(0x5f8, a2);
            uint8_t cv = o->slopeUphill ? 1 : 0;
            P.u8(0x5fc, cv);
            if (P.u8(po::Sideways)) { cv = cv == 0; P.u8(0x5fc, cv); }
            if (cv != 0 && 1.0f <= a2) P.i32(0xb44, 3);

            if (o->cx != o->prevCx || o->cy != o->prevCy) {
                const float cur = flip ? o->cx : o->cy, last = flip ? o->prevCx : o->prevCy;
                const bool lt = flip ? (last < cur) : (cur < last), eq = cur == last;
                if (!lt && !eq) P.f64(0x630, (double)((cur - last) / dt));
            }
        } else {
            if (!flip) { if (0.0 <= dVar27) dVar27 = 0.0; } else if (dVar27 <= 0.0) dVar27 = 0.0;
            setYVelocity(P, dVar27);
            P.u8(po::G, 0);
            P.u8(po::G2, 0);
            updateCollide(c, 0, o);
        }
    }
    if (bVar22) {
        if (!flip) { if (-2.0 < P.f64(po::Vy)) setYVelocity(P, -2.0); }
        else if (P.f64(po::Vy) <= 2.0 && P.f64(po::Vy) != 2.0) setYVelocity(P, 2.0);
    }
    if (bVar18) {
        int iv;
        bool skip = false;
        if (!flip) { if (2.0 <= P.f64(po::Vy)) skip = true; iv = 1; }
        else { if (P.f64(po::Vy) <= -2.0) skip = true; iv = -1; }
        if (!skip) setYVelocity(P, (double)((float)iv + (float)iv));
    }
    P.f64(0x940, (double)ratio);
    const int iVs = flip ? -1 : 1;

    const float q = 0.800000011920929f / fAng;
    const float m = (1.100000023841858f < q) ? 1.100000023841858f : q;
    const float r14 = ratio * 1.399999976158142f;
    float v = m * r14;
    if (bVar20 && !bVar21) v = v * -1.0f;
    const float gdLaunch = (float)iVs * v;
    P.f32(0x9bc, gdLaunch);
    if (P.u8(po::Platformer) && local_154 && P.u8(po::ModeUfo)) P.u8(0x98d, 0);
    const bool fb = P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing) || P.u8(po::ModeBall);
    if (!fb) { if (c.slopeRotation) c.slopeRotation(c, dt); }
    else {
        P.f32(0x9bc, gdLaunch * 0.75f);
        if (!P.u8(po::ModeBall)) { if (c.slopeRotation) c.slopeRotation(c, dt); }
        else if (dVar26a != P.f64(0x938)) {
            float f28 = 1.0f / std::cos((float)P.f64(0x938));
            if (2.0f < f28) f28 = (f28 - 1.0f) * 0.7f + 1.0f;
            rotReset(P);
            runBallRotation(P, f28);
        }
    }
}

inline void playerRectScaled(Mem& P, float s, float& rx, float& ry, float& rw, float& rh) {

    const auto [w, h] = plainPlayerRectSize(P, s, s);
    rx = P.f32(po::PosX) - w * 0.5f;
    ry = P.f32(po::PosY) - h * 0.5f;
    rw = w;
    rh = h;
}
inline void destroyBreakable(Ctx& c, GObj& o, bool platformerContact = false);

inline bool collidedWithObjectInternal(Ctx& c, float dt, GObj* Oarg, const float* rectArg, bool noOverlap) {
    Mem& P = c.P;
    const bool flip = P.u8(po::Upside) != 0;
    const GObj* O = rectArg ? nullptr : Oarg;
    float pr[4];
    playerRect(P, pr[0], pr[1], pr[2], pr[3]);
    float orc[4];
    if (rectArg) { orc[0] = rectArg[0]; orc[1] = rectArg[1]; orc[2] = rectArg[2]; orc[3] = rectArg[3]; }
    else { orc[0] = Oarg->rx; orc[1] = Oarg->ry; orc[2] = Oarg->rw; orc[3] = Oarg->rh; }
    const float ph = pr[3];
    const bool flyM = P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing);
    const bool flyBall = flyM || P.u8(po::ModeBall);
    float fVar30 = (!P.u8(po::Platformer) || P.u8(po::WasOnSlope) || P.u8(po::OnSlope)) ? 10.0f : 5.0f;
    double local_148 = (double)fVar30;
    if (0 < P.i32(0xaf8)) local_148 = 15.0;
    int iVar17 = flip ? -1 : 1;
    double dVar44 = (double)iVar17 * local_148;
    if (flyM && !P.u8(po::Platformer)) dVar44 = (double)((float)iVar17 * 6.0f);
    if (P.u8(po::WasOnSlope)) dVar44 = dVar44 + (double)iVar17 * P.f64(0x688);
    const bool passable = O ? O->passable : false;
    bool fastObj = false;
    bool bVar11 = false, bVar7 = false;
    float local_1a0 = 0.0f;

    if (Oarg && 0.0f < dt) {
        const GObj* Om = Oarg;

        const bool turnedFrame = P.u8(po::Sideways) != 0;
        const float curY = turnedFrame ? Om->cx : Om->cy, prevY = turnedFrame ? Om->prevCx : Om->prevCy;
        if (Om->cx != Om->prevCx || Om->cy != Om->prevCy) {
            bool toVel = false;
            if (!flip) {
                if (curY <= prevY) { if (!(prevY < curY) && curY != prevY) bVar7 = true; }
                else toVel = true;
            } else {
                if (prevY <= curY) { if (!(curY < prevY) && curY != prevY) bVar7 = true; }
                else toVel = true;
            }
            if (toVel) {
                local_1a0 = (curY - prevY) / dt;
                fastObj = 5.0 < (double)std::fabs(local_1a0);
                dVar44 = dVar44 + (double)iVar17 * (double)std::fabs(local_1a0);
                P.f64(0x630, (double)local_1a0);
                bVar11 = true;
            }
        }
    }
    const bool bVar29 = !((P.i32(0xb84) < 1 && !P.u8(po::Platformer) && P.i32(0xb88) < 1)) && !passable;
    const float fy = P.f32(po::PosY);

    const float jumpDelta = fy - P.f32(po::PrevY);
    iVar17 = flip ? -1 : 1;
    const double dVar41 = (double)(fy - ph * 0.5f * (float)iVar17) + dVar44;
    const double dVar36 = dVar41 - (double)jumpDelta;
    iVar17 = flip ? 1 : -1;
    const double dVar44h = (double)(fy - (float)iVar17 * ph * 0.5f) - dVar44;
    const double dVar33 = dVar44h - (double)jumpDelta;
    const float fMaxY = orc[1] + orc[3], fMinY = orc[1];
    const double dVar4 = (double)fMaxY;
    const double dVar42 = (double)fMinY;
    bool bVar12 = false;
    bool local_1c0 = true;
    const bool cVar24 = O && O->type == 0x15;
    const bool bVar8 = !(flyBall || P.u8(po::ModeRobot) || P.u8(po::ModeSpider));
    bool bVar6 = false, bVar9 = false, bVar10 = false;
    const GObj* Oc = O;
    bool platformerBreak = false;
    auto setPos = [&](float yy) { if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg setPos object uid %d type %d rect %.3f %.3f %.3f %.3f rectArg %d y %.4f -> %.4f\n", O ? O->uid : -1, O ? O->type : -1, (double)orc[0], (double)orc[1], (double)orc[2], (double)orc[3], rectArg ? 1 : 0, (double)P.f32(po::PosY), (double)yy); setPosition(P, P.f32(po::PosX), yy); };
    auto gflag = [&]() { return flip && flyM; };
    auto upd12d = [&](float v) {
        const double cur = P.f64(po::FloorBottomY);
        double nv = (double)v;
        if (cur != 0.0) { nv = cur; if (!flip) { if (cur <= (double)v) nv = (double)v; } else if ((double)v <= cur) nv = (double)v; }
        P.f64(po::FloorBottomY, nv);
    };
    auto upd300 = [&](float v) {
        const double cur = P.f64(po::CeilTopY);
        double nv = (double)v;
        if (cur != 0.0) { nv = cur; if (!flip) { if ((double)v <= cur) nv = (double)v; } else if (cur <= (double)v) nv = (double)v; }
        P.f64(po::CeilTopY, nv);
    };
    auto uidFloor = [&](int uid) { if (uid != 0 && uid != P.i32(po::CollisionBottomUid)) { P.i32(po::CollisionBottomUid, uid); c.botDict.insert(uid); } };
    auto uidCeil = [&](int uid) { if (uid != 0 && uid != P.i32(po::CollisionTopUid)) { P.i32(po::CollisionTopUid, uid); c.topDict.insert(uid); } };
    auto rememberObj = [&]() {
        if (Oc) {
            setObj(c, po::GroundObj, Oc);
            if (Oc->b51d) P.i32(0xaec, 2);
            if (Oc->b51e) P.i32(0xaf0, 2);
        }
    };
    auto tail = [&]() -> bool {
        if (bVar8 && 0 < P.i32(0xb7c) && P.u8(0x7e8)) P.u8(0x98d, 0);
        if (!flyM || !bVar11) { if (bVar12) didHitHead(c); }
        else if (bVar12) { setYVelocity(P, P.f64(0x630)); didHitHead(c); }
        if (platformerBreak) destroyBreakable(c, *Oarg, true);
        return true;
    };

    auto contact = [&](bool headBranch, bool b6) {
        if (bVar8) checkSnapJumpToObject(c, Oc);
        if (!bVar29 || b6) {
            const bool p3 = headBranch ? (!flip && flyM) : gflag();
            if (bVar12) hitGroundNoJump(c, p3); else hitGround(c, Oc, p3);
        } else P.f64(po::Vy, 0.0);
        const int uid = Oc ? Oc->uid : 0;
        if (!flip) {
            if (bVar12) { if (!cVar24 && !passable) { upd300(fMinY); uidCeil(uid); } }
            else { upd12d(fMaxY); uidFloor(uid); rememberObj(); P.f64(0x630, (double)local_1a0); }
        } else {
            if (!bVar12) { upd12d(fMinY); uidFloor(uid); rememberObj(); P.f64(0x630, (double)local_1a0); }
            else if (!cVar24 && !passable) { upd300(fMaxY); uidCeil(uid); }
        }
    };
    const bool waveSkip = P.u8(po::ModeWave) && P.i32(0xb80) < 1;
    bool result = false;
    bool resolved = false;
    if (!waveSkip) {
        if (!(P.u8(po::OnSlope) == 0 && P.u8(po::WasOnSlope) == 0 && c.touched.empty())) {

            const bool cVar25 = P.u8(po::OnSlope) || P.u8(po::WasOnSlope) || O == nullptr;
            std::set<int> touchedSorted(c.touched.begin(), c.touched.end());
            const int64_t cd0 = P.get<int64_t>(po::Cd0);
            for (int uid : touchedSorted) {
                GObj* q = c.byUid(uid);
                if (!q) continue;
                bool proceed = true;
                if (!cVar25 && (int64_t)q->uid + 1 != cd0) {
                    const float ox = O->cx;
                    if (P.u8(po::Sideways)) {

                        const float bw0 = (q->bw > 0.0f && q->bh > 0.0f) ? q->bw : q->w0;
                        const float mx0 = q->cx - bw0 * 0.5f;
                        proceed = (mx0 < ox) && (ox <= mx0 + bw0);
                    } else
                        proceed = (q->rx < ox) && (ox < q->rx + q->rw);
                }
                if (proceed) {

        const bool side = std::fabs(std::fmod(std::fabs(q->rot), 180.0f) - 90.0f) < 0.5f;
                    const float fw = side ? 1.1f : 1.2f, fh = side ? 1.2f : 1.1f;
                    const float qx = q->rx + q->rw * 0.5f - q->rw * fw * 0.5f, qw = q->rw * fw;
                    const float qy = q->ry + q->rh * 0.5f - q->rh * fh * 0.5f, qh = q->rh * fh;
                    if (rectsIntersect(orc[0], orc[1], orc[2], orc[3], qx, qy, qw, qh)
                        && rectsIntersect(pr[0], pr[1], pr[2], pr[3], qx, qy, qw, qh)) {
                        bVar10 = true;
                        const bool top = slopeIsTop(q->slopeDir);
                        float ex;
                        if (!q->slopeUphill) ex = top ? orc[0] : orc[0] + orc[2];
                        else ex = top ? orc[0] + orc[2] : orc[0];
                        const double dVar33x = slopeYPos(*q, ex);
                        const bool isCd0 = (int64_t)q->uid + 1 == cd0;
                        if (dVar4 <= dVar33x + 2.0 && (!top || isCd0)) bVar6 = true;
                        if (dVar33x - 2.0 <= dVar42 && (top || isCd0)) bVar9 = true;
                    }
                }
                if (bVar6 && bVar9) break;
            }
        }
        bool bVar5;
        if (!flip || (flyBall && !passable)) {
            bVar5 = true;
            if (flip) bVar12 = dVar4 <= dVar41 ? true : !(dVar36 < dVar4);
            else bVar12 = dVar42 < dVar41 ? !(dVar42 < dVar36) : true;
        } else {
            bVar5 = false;
            bVar12 = dVar4 <= dVar41 ? true : !(dVar36 < dVar4);
        }
        platformerBreak = bVar12 && cVar24 && P.u8(po::Platformer) && (flip ? jumpDelta < 0 : jumpDelta > 0) && !P.u8(0x996) && (noOverlap || rectsIntersect(orc[0], orc[1], orc[2], orc[3], pr[0] + 2.5f, pr[1], pr[2] - 5.0f, pr[3]));

        if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg foot uid %d: dVar44 %.4f dVar41(foot now) %.4f dVar36(foot prev) %.4f top %.4f bottom %.4f flip %d bVar5 %d bVar29 %d bVar12 %d bVar11 %d fastObj %d vy %.4f Was %d On %d bVar10 %d bVar6 %d -> enter %d\n", O ? O->uid : -1, dVar44, dVar41, dVar36, dVar4, dVar42, (int)flip, (int)bVar5, (int)bVar29, (int)bVar12, (int)bVar11, (int)fastObj, P.f64(po::Vy), (int)P.u8(po::WasOnSlope), (int)P.u8(po::OnSlope), (int)bVar10, (int)bVar6, (int)((bVar5 || bVar29) && !(dVar41 < dVar4 && dVar36 < dVar4)));
        bool footDone = false;
        if (bVar5 || bVar29) {
            double dVar39 = dVar36, dVar40 = dVar41;
            if (flip) { dVar39 = dVar33; dVar40 = dVar44h; }
            if (!(dVar40 < dVar4 && dVar39 < dVar4)) {
                if (!(flip && P.u8(po::ModeUfo) && cVar24 && !P.u8(po::Platformer))) {
                    dVar40 = P.f64(po::Vy);
                    if ((0.0 < dVar40 && P.u8(po::WasOnSlope) == 0 && !fastObj) || (bVar10 && bVar6)) {
                        if (!flip) {
                            if (!bVar12 && bVar11) {
                                setPos((float)((double)(ph * 0.5f) + dVar4));
                                hitGround(c, Oc, gflag());
                                upd12d(fMaxY);
                                uidFloor(Oc ? Oc->uid : 0);
                                rememberObj();
                                P.f64(0x630, (double)local_1a0);
                                setYVelocity(P, dVar40);
                                double nv = P.f64(po::Vy);
                                if (P.f64(po::Vy) <= P.f64(0x630)) nv = P.f64(0x630);
                                setYVelocity(P, nv);
                            }
                        } else if (bVar12 && bVar7) {
                            setPos((float)((double)(ph * 0.5f) + dVar4));
                            hitGroundNoJump(c);
                            if (!cVar24 && !passable) { upd300(fMaxY); uidCeil(Oc ? Oc->uid : 0); }
                            setYVelocity(P, (double)(float)dVar40);
                            double nv = P.f64(po::Vy);
                            if (nv <= P.f64(0x630) + 1.0) nv = P.f64(0x630) + 1.0;
                            setYVelocity(P, nv);
                            didHitHead(c); if (platformerBreak) destroyBreakable(c, *Oarg, true);
                        }
                        footDone = true;
                    } else {
                        setPos((float)((double)(ph * 0.5f) + dVar4));
                        contact(false, bVar5);
                        result = tail();
                        resolved = true;
                    }
                } else {
                    float rx, ry, rw, rh;
                    playerRectScaled(P, 0.3f, rx, ry, rw, rh);
                    if (rectsIntersect(orc[0], orc[1], orc[2], orc[3], rx, ry, rw, rh)) { destroyBreakable(c, *Oarg); resolved = true; result = true; }
                    else footDone = true;
                }
            }
        }
        if (footDone) local_1c0 = false;

        if (!resolved && local_1c0) {
            bool b6;
            bool skipHead = false;
            if (!flip && (!flyBall || passable)) {
                b6 = false;
                if (!bVar29) skipHead = true;
            } else b6 = true;
            if (!skipHead) {
                double hn = dVar44h, hp = dVar33;
                if (flip) { hn = dVar41; hp = dVar36; }
                const int uid16 = Oc ? Oc->uid : 0;
                bool go = false;
                if (hn <= dVar42 || hp <= dVar42) go = true;
                else if (!flip) { if (uid16 == P.i32(po::PrevTopUid)) go = true; }
                else if (uid16 == P.i32(po::PrevBottomUid)) go = true;
                if (go) {
                    bool brokeBlock = false;
                    if (!flip && P.u8(po::ModeUfo) && cVar24 && !P.u8(po::Platformer) && (hn <= dVar42 || hp <= dVar42 || uid16 == P.i32(po::PrevTopUid))) {
                        float rx, ry, rw, rh;
                        playerRectScaled(P, 0.3f, rx, ry, rw, rh);
                        if (rectsIntersect(orc[0], orc[1], orc[2], orc[3], rx, ry, rw, rh)) { destroyBreakable(c, *Oarg); resolved = true; result = true; brokeBlock = true; }
                        else local_1c0 = false;
                    }
                    if (!brokeBlock && !(local_1c0 == false && !flip && P.u8(po::ModeUfo) && cVar24)) {
                        const double vy = P.f64(po::Vy);
                        if (((0.0 <= vy) || P.u8(po::WasOnSlope) || fastObj) && (!bVar10 || !bVar9)) {
                            setPos((float)(dVar42 - (double)(ph * 0.5f)));
                            contact(true, b6);
                            result = tail();
                            resolved = true;
                        } else {
                            if (!flip) {
                                if (bVar12 && bVar7) {
                                    const double vy0 = P.f64(po::Vy);
                                    setPos((float)(dVar42 - (double)(ph * 0.5f)));
                                    hitGroundNoJump(c);
                                    if (!cVar24 && !passable) { upd300(fMinY); uidCeil(Oc ? Oc->uid : 0); }
                                    setYVelocity(P, vy0);
                                    double nv = P.f64(po::Vy);
                                    if (P.f64(0x630) - 1.0 <= nv) nv = P.f64(0x630) - 1.0;
                                    setYVelocity(P, nv);
                                    didHitHead(c); if (platformerBreak) destroyBreakable(c, *Oarg, true);
                                }
                            } else if (!bVar12 && bVar11) {
                                const double vy0 = P.f64(po::Vy);
                                setPos((float)(dVar42 - (double)(ph * 0.5f)));
                                hitGround(c, Oc, false);
                                upd12d(fMinY); uidFloor(Oc ? Oc->uid : 0); rememberObj();
                                P.f64(0x630, (double)local_1a0);
                                setYVelocity(P, vy0);
                                double nv = P.f64(po::Vy);
                                if (P.f64(0x630) <= nv) nv = P.f64(0x630);
                                setYVelocity(P, nv);
                            }
                            local_1c0 = false;
                        }
                    }
                }
            }
        }
    }
    if (resolved) return result;

    if (local_1c0 && !P.u8(po::Platformer) && !passable) {
        float rx, ry, rw, rh;
        playerRectScaled(P, 0.3f, rx, ry, rw, rh);
        if (rectsIntersect(orc[0], orc[1], orc[2], orc[3], rx, ry, rw, rh)) {
            if (!bVar12 || P.f64(0x808) == 0.0 || 0.10000000149011612 <= P.f64(po::Time) - P.f64(0x808)) {
                if (P.u8(po::ModeSpider)) {
                    const float f30 = orc[0] + orc[2];
                    const float f31 = rx + rw;

                    if (f30 < f31 && P.f64(0x828) != 0.0 && P.f64(po::Time) - P.f64(0x828) < 0.03999999910593033) return true;
                }
                if (cVar24) { destroyBreakable(c, *Oarg); return true; }
                if (P.u8(0x7ed) == 0) GDCOL_DIED(c); else if (P.u8(0xc4c) == 0) P.u8(0x98c, 1);
            } else {
                setPosition(P, P.f32(po::PosX), !flip ? (float)(dVar42 - (double)(ph * 0.5f)) : (float)((double)(ph * 0.5f) + dVar4));
                hitGround(c, O, true);
                P.u8(po::G2, 0);
            }
            return true;
        }
    }
    return false;
}

inline bool circleHit(Mem& P, const GObj& o, bool f1cf) {
    float rx, ry, rw, rh;
    playerRect(P, rx, ry, rw, rh);
    float R = o.radius;
    if (!(o.scaleX == 1.0f && o.scaleY == 1.0f)) { float m = o.scaleX; if (m <= o.scaleY) m = o.scaleY; R = m * o.radius; }
    if (!f1cf) {
        const float cx = o.cx, cy = o.cy;
        const float maxX = rx + rw, minX = rx, maxY = ry + rh, minY = ry;
        if (cx >= minX && cx <= maxX && cy >= minY && cy <= maxY) return true;
        const float cxs[4] = {maxX, maxX, minX, minX}, cys[4] = {maxY, minY, minY, maxY};
        for (int k = 0; k < 4; ++k) {
            const float dx = cxs[k] - cx, dy = cys[k] - cy;
            const float d = std::sqrt(dx * dx + dy * dy);
            if (!(R <= std::fabs(d))) return true;
        }
        return false;
    }
    const float dx = P.f32(po::PosX) - o.cx, dy = P.f32(po::PosY) - o.cy;
    return std::sqrt(dx * dx + dy * dy) <= rw * 0.5f + R;
}

struct Obb {
    float cx[4], cy[4];
    float ax[2], ay[2];
    double org[2];
};
inline Obb makeObb(float px, float py, float w, float h, float ang) {
    Obb b;
    const float s = std::sin(ang), co = std::cos(ang);
    const float xx = co * (w * 0.5f), xy = s * (w * 0.5f);
    const float yx = -s * (h * 0.5f), yy = co * (h * 0.5f);
    b.cx[0] = (px - xx) - yx; b.cy[0] = (py - xy) - yy;
    b.cx[1] = (px + xx) - yx; b.cy[1] = (py + xy) - yy;
    b.cx[2] = (px + xx) + yx; b.cy[2] = (py + xy) + yy;
    b.cx[3] = (px - xx) + yx; b.cy[3] = (py - xy) + yy;
    b.ax[0] = b.cx[1] - b.cx[0]; b.ay[0] = b.cy[1] - b.cy[0];
    b.ax[1] = b.cx[3] - b.cx[0]; b.ay[1] = b.cy[3] - b.cy[0];
    for (int a = 0; a < 2; ++a) {
        const float invLen2 = 1.0f / (b.ay[a] * b.ay[a] + b.ax[a] * b.ax[a]);
        b.ax[a] *= invLen2; b.ay[a] *= invLen2;
        b.org[a] = (double)(b.ax[a] * b.cx[0] + b.ay[a] * b.cy[0]);
    }
    return b;
}
inline bool obbOverlaps1Way(const Obb& t, const Obb& o) {
    for (int a = 0; a < 2; ++a) {
        double lo = 0, hi = 0;
        for (int k = 0; k < 4; ++k) {
            const double d = (double)(t.ay[a] * o.cy[k] + t.ax[a] * o.cx[k]);
            if (k == 0) lo = hi = d; else { if (d < lo) lo = d; if (d > hi) hi = d; }
        }
        if (t.org[a] + 1.0 < lo || hi < t.org[a]) return false;
    }
    return true;
}
inline bool obbOverlap(const Obb& a, const Obb& b) { return obbOverlaps1Way(a, b) && obbOverlaps1Way(b, a); }

inline bool objRotatedBox(const GObj& o) { return o.oriented && !(std::fmod(std::fabs(o.rot), 90.0f) == 0.0f); }

inline Obb obbFromCorners(const float* x, const float* y) {
    Obb b;
    for (int k = 0; k < 4; ++k) { b.cx[k] = x[k]; b.cy[k] = y[k]; }
    b.ax[0] = b.cx[1] - b.cx[0]; b.ay[0] = b.cy[1] - b.cy[0];
    b.ax[1] = b.cx[3] - b.cx[0]; b.ay[1] = b.cy[3] - b.cy[0];
    for (int a = 0; a < 2; ++a) {
        const float invLen2 = 1.0f / (b.ay[a] * b.ay[a] + b.ax[a] * b.ax[a]);
        b.ax[a] *= invLen2; b.ay[a] *= invLen2;
        b.org[a] = (double)(b.ax[a] * b.cx[0] + b.ay[a] * b.cy[0]);
    }
    return b;
}
inline Obb objObb(const GObj& o) {
    if (o.hasGc) {
        float x[4], y[4];
        const float dx = o.cx - o.gcx, dy = o.cy - o.gcy; const bool asCaptured = dx == 0.0f && dy == 0.0f && o.gscale == 1.0f;
        for (int k = 0; k < 4; ++k) { x[k] = asCaptured ? o.gc[2 * k] : o.gcx + (o.gc[2 * k] - o.gcx) * o.gscale + dx; y[k] = asCaptured ? o.gc[2 * k + 1] : o.gcy + (o.gc[2 * k + 1] - o.gcy) * o.gscale + dy; }
        return obbFromCorners(x, y);
    }
    const float ang = -o.rot * 0.017453292f;
    const float cs = std::fabs(std::cos(ang)), sn = std::fabs(std::sin(ang));
    const float det = cs * cs - sn * sn;
    float bw = o.w0, bh = o.h0;
    if (o.bw > 0.0f && o.bh > 0.0f) {
        bw = o.bw; bh = o.bh;
        if (g_scaledObb && o.type == 2 && std::fabs(det) > 0.05f) {
            const float sbw = (o.rw * cs - o.rh * sn) / det, sbh = (o.rh * cs - o.rw * sn) / det;
            if (sbw > 0.0f && sbh > 0.0f) { bw = sbw; bh = sbh; }
        }
    }
    else if (std::fabs(det) > 0.002f) { bw = (o.rw * cs - o.rh * sn) / det; bh = (o.rh * cs - o.rw * sn) / det; }
    return makeObb(o.cx, o.cy, bw, bh, ang);
}
inline Obb playerObbAt(Mem& P, bool turned) {
    float qx, qy, qw, qh;
    if (P.u8(0x368)) {
        qw = P.f32(0x2fc) * P.f32(0x488) * P.f32(0x394);
        qh = P.f32(0x300) * P.f32(0x48c) * P.f32(0x398);
        qx = P.f32(po::PosX) - qw * 0.5f;
        qy = P.f32(po::PosY) - qh * 0.5f;
    } else {
        playerRect(P, qx, qy, qw, qh);
        if (P.u8(0x390)) { std::swap(qw, qh); qx = P.f32(po::PosX) - qw * 0.5f; qy = P.f32(po::PosY) - qh * 0.5f; }
    }
    return makeObb(qx + qw * 0.5f, qy + qh * 0.5f, qw, qh, turned ? -P.f32(0x38) * 0.017453292f : 0.0f);
}
inline Obb playerObb(Mem& P) { return playerObbAt(P, true); }

inline const bool g_keyObs = std::getenv("KEYOBS") != nullptr;

struct RotAskObs { std::atomic<long long> asks[3] = {}, miss[3] = {}, turnedOnly[3] = {}, open[3] = {}; };
inline RotAskObs g_rotAsk;
inline bool rotAskOverlap(int site, Mem& P, const GObj& o) {
    const Obb ob = objObb(o);
    const Obb pb = playerObb(P);
    const bool hit = obbOverlap(pb, ob);
    if (g_obbDumpHi >= g_obbDumpLo) {
        const double ppx = (double)P.f32(po::PosX);
        if (ppx >= g_obbDumpLo && ppx <= g_obbDumpHi)
            std::printf("obbdump site=%d px=%.3f uid=%d rot=%.4f bw=%.4f bh=%.4f w0=%.3f h0=%.3f hasGc=%d rect=%.3f,%.3f,%.3f,%.3f c=%.3f,%.3f obb=%.3f,%.3f;%.3f,%.3f;%.3f,%.3f;%.3f,%.3f pl=%.3f,%.3f;%.3f,%.3f;%.3f,%.3f;%.3f,%.3f hit=%d\n", site, ppx, o.uid, (double)o.rot, (double)o.bw, (double)o.bh, (double)o.w0, (double)o.h0, (int)o.hasGc,
                        (double)o.rx, (double)o.ry, (double)o.rw, (double)o.rh, (double)o.cx, (double)o.cy,
                        (double)ob.cx[0], (double)ob.cy[0], (double)ob.cx[1], (double)ob.cy[1], (double)ob.cx[2], (double)ob.cy[2], (double)ob.cx[3], (double)ob.cy[3],
                        (double)pb.cx[0], (double)pb.cy[0], (double)pb.cx[1], (double)pb.cy[1], (double)pb.cx[2], (double)pb.cy[2], (double)pb.cx[3], (double)pb.cy[3], (int)hit);
    }
    if (g_keyObs) {
        g_rotAsk.asks[site].fetch_add(1, std::memory_order_relaxed);
        if (!hit) g_rotAsk.miss[site].fetch_add(1, std::memory_order_relaxed);
        if (obbOverlap(playerObbAt(P, false), ob) != hit) g_rotAsk.turnedOnly[site].fetch_add(1, std::memory_order_relaxed);
        const double px = 0.5 * ((double)pb.cx[0] + (double)pb.cx[2]), py = 0.5 * ((double)pb.cy[0] + (double)pb.cy[2]);
        const double e0x = (double)ob.cx[1] - ob.cx[0], e0y = (double)ob.cy[1] - ob.cy[0], e1x = (double)ob.cx[3] - ob.cx[0], e1y = (double)ob.cy[3] - ob.cy[0];
        const double l0 = e0x * e0x + e0y * e0y, l1 = e1x * e1x + e1y * e1y;
        const double u = l0 > 0.0 ? std::min(1.0, std::max(0.0, ((px - ob.cx[0]) * e0x + (py - ob.cy[0]) * e0y) / l0)) : 0.0;
        const double v = l1 > 0.0 ? std::min(1.0, std::max(0.0, ((px - ob.cx[0]) * e1x + (py - ob.cy[0]) * e1y) / l1)) : 0.0;
        const double d = std::hypot(px - ((double)ob.cx[0] + u * e0x + v * e1x), py - ((double)ob.cy[0] + u * e0y + v * e1y));
        const double w = std::hypot((double)pb.cx[1] - pb.cx[0], (double)pb.cy[1] - pb.cy[0]), h = std::hypot((double)pb.cx[3] - pb.cx[0], (double)pb.cy[3] - pb.cy[0]);
        if (d >= 0.5 * std::min(w, h) && d <= 0.5 * std::hypot(w, h)) g_rotAsk.open[site].fetch_add(1, std::memory_order_relaxed);
    }
    return hit;
}

inline void unsup(Ctx& c, int key) { ++c.unsupported; ++c.unsupportedBy[key]; }

inline void runNormalRotation(Mem& P, bool force, float f) {
    if (!force) {
        if (P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing) || P.u8(po::ModeRobot) || P.u8(po::ModeSpider) || P.u8(0x9ec)) return;
        if (P.u8(0xb78) && !P.u8(0xb09) && !P.u8(0xb08) && !P.u8(0xb61) && !P.u8(0xb62)) return;
    }
    const float fVar4 = P.f32(0x9f8) == 1.0f ? 0.43333334f : 0.33333334f;
    P.u8(0x730, 1);
    const int iVar3 = P.u8(po::Upside) ? -0xb4 : 0xb4;
    const int iVar1 = P.u8(po::Leftward) ? -1 : 1;
    const int iVar2 = P.u8(po::Sideways) ? -1 : 1;
    P.f32(0x728, ((float)(iVar3 * iVar1) * (float)iVar2 * P.f32(0xb8c) * f) / fVar4);
}

inline void runBallRotation(Mem& P, float f) {
    if (P.u8(0x9ec) || P.u8(0xb78)) return;
    P.u8(0x670, f != 1.0f);
    P.f32(0x72c, f);
    const float fVar4 = P.f32(0x9f8) == 1.0f ? 1.0f : 0.8f;
    const float spd = P.f32(0x9fc);
    float fVar5 = 1.0f;
    if (spd == 0.7f) fVar5 = 1.2405638f;
    else if (spd == 1.1f) fVar5 = 0.80424345f;
    else if (spd == 1.3f) fVar5 = 0.6657693f;
    else if (spd == 1.6f) fVar5 = 0.5409375f;
    const int iVar3 = P.u8(po::Upside) ? -0x78 : 0x78;
    const int iVar2 = P.u8(po::Leftward) ? -1 : 1;
    fVar5 = (float)(iVar3 * iVar2) / (fVar4 * 0.2f * fVar5);
    P.f32(0x728, fVar5);
    if (P.u8(po::Sideways)) P.f32(0x728, fVar5 * -1.0f);
    P.u8(0x730, 1);
}

inline void runBallRotation2(Mem& P) {
    if (P.u8(0x9ec)) return;
    const float fVar4 = P.f32(0x9f8) == 1.0f ? 1.0f : 0.8f;
    const float spd = P.f32(0x9fc);
    float fVar5 = 1.0f;
    if (spd == 0.7f) fVar5 = 1.2405638f;
    else if (spd == 1.1f) fVar5 = 0.80424345f;
    else if (spd == 1.3f) fVar5 = 0.6657693f;
    else if (spd == 1.6f) fVar5 = 0.5409375f;
    const int iVar3 = P.u8(po::Upside) ? 0x154 : -0x154;
    P.u8(0x731, 1);
    const int iVar2 = P.u8(po::Leftward) ? -1 : 1;
    P.f32(0x728, (float)(((double)(float)(iVar3 * iVar2) * (double)P.f32(0xb8c)) / ((double)fVar4 * 0.8 * (double)fVar5)));
}

inline void streakResume(Mem& P, const Layer* L = nullptr) {
    if (L && levelFlipping(P, *L)) return;
    if (!P.u8(0x733)) P.u8(0x980, 1);
}

inline void playerFlipGravity
(Ctx& c, uint8_t up, bool p3) {
    Mem& P = c.P;
    (void)p3;
    if (P.u8(po::Upside) == up) return;
    P.u8(0x5a0, 0);
    P.u8(po::Upside, up);

    if (c.gameEvents) c.gameEvents->push_back({up ? gdev::kGravityInverted : gdev::kGravityRestored, -1, -1});
    P.f64(0x808, P.f64(po::Time));
    P.f64(po::FloorBottomY, 0.0);
    P.f64(po::CeilTopY, 0.0);
    P.u8(0xa31, 0);
    if (P.u8(po::WasOnSlope) || P.u8(po::OnSlope)) P.u8(po::Slope694, P.u8(po::Slope694) == 0 ? 1 : 0);
    c.topDict.clear();
    c.botDict.clear();
    P.put<int64_t>(0x5e0, -1);
    P.put<int64_t>(0x5d0, -1);
    P.put<int64_t>(0x5d8, -1);
    if (P.u8(0x7e9) == 0) P.f64(po::Vy, P.f64(po::Vy) * 0.5);

    P.u8(0x369, 1);
    if (!P.u8(po::ModeBall) && !P.u8(po::ModeWave) && P.u8(0x7e9) == 0) { P.u8(0x7eb, 1); streakResume(P, &c.L); }
    P.put<uint64_t>(0xa34, P.get<uint64_t>(0xa08));
    P.u8(po::G, 0);
    if (P.u8(po::ModeBall)) { rotReset(P); runBallRotation2(P); return; }
    if (P.u8(po::ModeSwing)) unsup(c, 1100);
}

inline void propellPlayer(Ctx& c, float coef, bool noEffects, int type) {
    Mem& P = c.P;
    (void)noEffects; (void)type;
    P.u8(po::Boost, 1);
    P.u8(po::G2, 0);
    P.u8(po::G, 0);
    P.u8(0x7eb, 1);
    P.put<uint16_t>(po::OnSlope, 0);
    const float f5 = P.f32(0x9f8) != 1.0f ? 0.8f : 1.0f;
    const int dir = P.u8(po::Upside) ? -1 : 1;
    setYVelocity(P, (double)((float)dir * coef * 16.0f * f5));
    if (P.u8(po::ModeBall) || P.u8(po::ModeSpider) || P.u8(po::ModeSwing)) P.f64(po::Vy, P.f64(po::Vy) * 0.6000000238418579);
    if (P.u8(0xa32) == 0 && P.u8(0x9ec) == 0) {
        rotReset(P);
        if (!P.u8(po::ModeBall)) runNormalRotation(P, false, 1.0f); else runBallRotation(P, 1.0f);
    }
    streakResume(P, &c.L);
    P.f32(0xa34, P.f32(po::PosX));
    P.f32(0xa38, P.f32(po::PosY));
}

inline void togglePlayerScale(Ctx& c, bool mini) {
    Mem& P = c.P;
    const float cur = P.f32(0x9f8);
    if (!mini) {
        if (cur == 1.0f) return;
        if (P.u8(0xb78)) P.i32(0xaf8, 2);
        P.f32(0x9f8, 1.0f);
    } else {
        if (cur != 1.0f) return;
        P.f32(0x9f8, 0.6f);
    }
    P.f32(0x394, P.f32(0x9f8));
    P.f32(0x398, P.f32(0x9f8));
    if (!(P.u8(0x7ec) && P.u8(0x7e9) == 0)) {
        P.f32(0x40, P.f32(0x9f8));
        P.f32(0x44, P.f32(0x9f8));
    }
    if (P.u8(po::ModeBall) && P.u8(0x730) && !P.u8(0xa32) && !P.u8(0x9ec)) { rotReset(P); runBallRotation(P, 1.0f); }
    P.u8(0x5a0, 0);
}

inline bool objFacingDown(const GObj& o) {
    const int r = (int)o.rot;
    bool b = false;
    if (r != (r / 90) * 90) {
        if ((unsigned)(r - 0x5b) < 0xb3u || (unsigned)(r + 0x10d) < 0xb3u) b = true;
        return o.flipY ? !b : b;
    }
    const int a = r < 0 ? -r : r;
    return o.flipY ? (a != 180) : (a == 180);
}
inline bool objFacingLeft(const GObj& o) {
    const int r = (int)o.rot;
    bool b = false;
    if (r != (r / 90) * 90) {
        if ((unsigned)(r - 0x5b) < 0xb3u || (unsigned)(r + 0x10d) < 0xb3u) b = true;
        return o.flipY ? !b : b;
    }
    const int v = r >= 0 ? r : r + 360;
    return (v == 270 && !o.flipY) || (v == 90 && o.flipY);
}

inline void setLeftward(Mem& P, uint8_t nw) {
    const uint8_t old = P.u8(0x9ca);
    P.u8(0x9ca, nw);
    if (old != nw) P.i32(0x9d0, 2);
    if (old != nw && P.u8(po::ModeWave) && P.u8(0x980)) P.u8(0x5a0, 0);
    if (P.u8(po::ModeBall) && P.u8(0xa32) == 0 && P.u8(0x9ec) == 0) {
        P.put<uint16_t>(0x730, 0); P.u8(0x670, 0); P.put<uint32_t>(0x728, 0);
        runBallRotation(P, 1.0f);
    }
}

inline void reversePlayerPort(Ctx& c, GObj* ring) {
    Mem& P = c.P;
    if (P.u8(0xb78)) return;
    if (ring && P.u8(0x562)) {
        const float pend = (float)P.f64(0x9d8);

        const float dx = (float)ring->realX() - (P.f32(po::PosX) + pend);
        const float dy = (float)ring->realY() - (P.f32(po::PosY) + pend);
        const float d = P.u8(po::Sideways) ? dy : dx;
        P.f64(0x9d8, (double)(d + d) + P.f64(0x9d8));
    }
    setLeftward(P, P.u8(0x9ca) == 0 ? 1 : 0);
}

inline void gravityPad(Ctx& c, GObj* o) {
    Mem& P = c.P;
    uint8_t up = (P.u8(po::Sideways) == 0 ? objFacingDown(*o) : objFacingLeft(*o)) ? 1 : 0;
    up ^= 1;
    if (P.u8(po::Upside) == up) return;
    if (o->reverse) reversePlayerPort(c, o);
    P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy - 10.0f);
    setObj(c, 0xa88, o);
    propellPlayer(c, 0.800000011920929f, false, 10);
    playerFlipGravity(c, up, true);
    dualFlipSite(c, up ^ 1, true);
    P.u8(0x7e8, 1);
}

inline void padBump(Ctx& c, GObj* o) {
    Mem& P = c.P;
    const int type = o->type;
    P.f32(0xa08, o->cx);
    P.f32(0xa0c, o->cy - 10.0f);
    uint32_t bits = 0x3f800000;
    float coef;
    if (type == 9) {
        if (P.u8(po::ModeShip)) bits = 0x3eb33333;
        else if (P.u8(po::ModeUfo)) bits = 0x3ecccccd;
        else if (P.u8(po::ModeBall)) bits = 0x3f333333;
        else if (P.u8(po::ModeSpider)) bits = 0x3f333333;
        else bits = 0x3f266666;
    } else if (type == 0x22) {
        const bool big = P.f32(0x9f8) >= 1.0f;
        if (P.u8(po::ModeShip)) bits = big ? 0x3f2147ae : 0x3f733333;
        else if (P.u8(po::ModeUfo)) bits = big ? 0x3f19999a : 0x3f7ae148;
        else bits = 0x3fa00000;
    }
    std::memcpy(&coef, &bits, 4);
    setObj(c, 0xa88, o);
    if (o->reverse) reversePlayerPort(c, o);

    if (P.u8(0xb78) || !P.u8(0xbb8)) P.u8(0x9a4, 1);
    propellPlayer(c, coef, false, type);
    P.u8(0x95a, 0);
    if (type == 0x22) P.u8(0x95a, 1);

}

inline void padSpider(Ctx& c, GObj* o) {
    Mem& P = c.P;
    P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy - 10.0f);
    setObj(c, 0xa88, o);
    if (o->reverse) reversePlayerPort(c, o);
    if (P.u8(0xb78) || !P.u8(0xbb8)) P.u8(0x9a4, 1);
    const bool facing = P.u8(po::Sideways) ? objFacingLeft(*o) : objFacingDown(*o);
    if (facing != (P.u8(po::Upside) != 0)) playerFlipGravity(c, P.u8(po::Upside) ? 0 : 1, true);
    if (c.spiderJump) c.spiderJump(c); else unsup(c, 2005);
}

inline void forceBlockPush(Ctx& c, const GObj& o, float& vx, float& vy) {
    Mem& P = c.P;
    float r = o.radius;
    if (!(o.radius > 0.0f)) r = std::max(o.rw, o.rh) * 0.5f;
    else if (!(o.scaleX == 1.0f && o.scaleY == 1.0f)) r = std::max(o.scaleX, o.scaleY) * r;
    if (!(r > 0.0f)) r = 1.0f;
    const float px = P.f32(po::PosX), py = P.f32(po::PosY);
    float ang;
    if (!o.fbRelative) ang = ((90.0f - o.rot) + (o.flipY ? 180.0f : 0.0f)) * 0.017453292f;
    else ang = (float)((double)std::atan2(o.cy - py, o.cx - px) + (o.flipY ? 0.0 : 3.141592653589793));
    float mag = o.fbForce;
    if (o.fbRange) {
        float t = 0.0f;
        if (!o.fbRelative) {
            const float dx = o.cx - px, dy = o.cy - py;
            t = ((std::sin(ang) * dy + std::cos(ang) * dx + r) / r) * 0.5f;
        } else {
            const float dist = std::sqrt((o.cx - px) * (o.cx - px) + (o.cy - py) * (o.cy - py));
            if (dist < r) t = 1.0f - dist / r;
        }
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        mag = o.fbMin + (o.fbMax - o.fbMin) * t;
    }
    vx = std::cos(ang) * mag;
    vy = std::sin(ang) * mag;
}

inline void redirectPlayerForce(Ctx& c, float ang, float rmod, float rmin, float rmax) {
    Mem& P = c.P;
    float x = (float)P.f64(0xb00), y = (float)P.f64(po::Vy);
    const float t = ang * 0.017453292f;
    const float half = 3.1415927f;
    float a = t - std::atan2(y, x);
    float d = a;
    if (a < -half) d = std::ceil(std::floor(std::fabs(a) / half) * 0.5f) * (half + half) + a;
    else if (half < a) d = a - std::ceil(std::floor(std::fabs(a) / half) * 0.5f) * (half + half);
    if (d != 0.0f) {
        const float cs = std::cos(d), sn = std::sin(d);
        const float nx = cs * x - sn * y;
        const float ny = cs * y + sn * x;
        x = nx; y = ny;
    }
    x *= rmod; y *= rmod;
    const float len = std::sqrt(y * y + x * x);
    if (rmax > 0.0f && len > rmax) { const float s = rmax / len; x *= s; y *= s; }
    else if (rmin > 0.0f && len < rmin) {
        if (len != 0.0f) { const float s = rmin / len; x *= s; y *= s; }
        else { y = std::sin(t) * rmin; x = std::cos(t) * rmin; }
    }
    if (P.u8(0x9cb)) std::swap(x, y);
    P.u8(0x95a, 1);
    P.f64(po::Vy, (double)y);
    if (P.u8(0xb78)) { P.u8(0xb9c, 1); P.f64(0xb00, (double)x); }
}

inline double (*g_tpExitShiftHook)(int uid, long long t, bool yAxis) = nullptr;
inline double (*g_tpExitTurnHook)(int uid, long long t) = nullptr;
inline thread_local long long g_tpExitTick = -1;
inline void setDashBodyRotation(Mem& P);

inline void redirectDash(Ctx& c, float degrees) {

    Mem& P = c.P;
    float x = (float)P.f64(0x570), y = (float)P.f64(0x578);
    float delta = degrees * 0.017453292f - std::atan2(y, x);

    constexpr float pi = 3.1415927410125732f;
    if (std::fabs(delta) > pi) {
        const float turns = std::ceil(std::floor(std::fabs(delta) / pi) * 0.5f);
        delta -= std::copysign(turns * (pi + pi), delta);
    }
    if (delta != 0.0f) {
        const float sn = std::sin(delta), cs = std::cos(delta);
        const float nx = cs * x - sn * y;
        y = sn * x + cs * y;
        x = nx;
    }
    const bool side = P.u8(po::Sideways) != 0;
    const int wrapped = ((int)(-(std::atan2(y, x) * 57.29578f)) - (side ? 90 : 0)) % 360;
    P.f64(0x580, -(wrapped < 0 ? wrapped + 360 : wrapped));
    if (side) std::swap(x, y);
    P.f64(0x570, x); P.f64(0x578, y);
    if (x < 0.0f) setLeftward(P, !side);
    else if (x > 0.0f) setLeftward(P, side);
    setDashBodyRotation(P);
    if (c.restartDashSpin) c.restartDashSpin(c);
}

inline void teleportPortal(Ctx& c, GObj* o) {
    Mem& P = c.P;
    P.u8(0x560, 1);
    const bool dashRedirect = (o->tpFm & kTpRedirectDash) != 0;
    const bool dashUsesEntry = (o->tpFm & kTpDashUsesEntryAngle) != 0;

    const bool hasTarget = dashRedirect ? !dashUsesEntry : (o->objectId == 747 || o->tpEx != 0.0f || o->tpEy != 0.0f);

    if (hasTarget) {
        const float px = P.f32(po::PosX), py = P.f32(po::PosY);
        P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy);
        setObj(c, 0xa88, o);
        P.f32(0xc44, 0.0f);
        float tx, ty;
        if (o->objectId == 747) { tx = px; ty = o->tpY; ty += o->cy - o->cy0; } else { tx = o->tpEx; ty = o->tpEy; }
        if (o->objectId != 747 && g_tpExitShiftHook && g_tpExitTick >= 0) {
            tx += (float)g_tpExitShiftHook(o->uid, g_tpExitTick, false); ty += (float)g_tpExitShiftHook(o->uid, g_tpExitTick, true);
        }
        if (o->tpSave) {

            tx -= (o->tpRX + (o->cx - o->cx0)) - px;
            ty -= (o->tpRY + (o->cy - o->cy0)) - py;
        }
        if (o->tpKeepX) tx = px;
        if (o->tpKeepY) ty = py;
        c.tpLog.push_back({o->uid, px, tx});
        setPosition(P, tx, ty);
        if (o->objectId == 3022) { P.f32(0xa00, tx); P.f32(0xa04, ty); }
        P.u8(0x369, 1);
    }
    if (o->tpGrav == 1) playerFlipGravity(c, 0, true);
    else if (o->tpGrav == 2) playerFlipGravity(c, 1, true);
    else if (o->tpGrav == 3) playerFlipGravity(c, P.u8(po::Upside) ? 0 : 1, true);
    if (hasTarget) {
        P.u8(0xa14, 0);
        P.u8(0x5a0, 0);
    }
    const bool redirectsDash = dashRedirect && P.u8(0x9ec);
    float forceAngle = o->tpAng;
    if (dashUsesEntry) {

        forceAngle = (o->flipX ? 180.0f : 0.0f) - o->rot;
    } else if (((o->tpFm & 5) || redirectsDash) && g_tpExitTurnHook && g_tpExitTick >= 0) {

        const double turn = g_tpExitTurnHook(o->uid, g_tpExitTick);
        if (turn != 0.0) forceAngle = (float)((double)forceAngle - turn);
    }
    if (o->tpFm & 4) redirectPlayerForce(c, forceAngle, o->tpRmod, o->tpRmin, o->tpRmax);
    else if (o->tpFm & 1) {
        const bool add = (o->tpFm & 2) != 0;
        if (o->tpF == 0.0f && !add) { P.u8(0x95a, 0); P.f64(po::Vy, 0.0); if (P.u8(0xb78)) { P.f64(0xb00, 0.0); P.u8(0xb9c, 0); } }
        else {
            const float a = forceAngle * 0.017453292f;
            const float px = std::cos(a), py = std::sin(a);
            const float len = std::sqrt(py * py + px * px);
            if (0.0f < len) {
                const float s = o->tpF / len;
                float x = px * s, y = py * s;
                if (P.u8(0x9cb)) std::swap(x, y);
                P.u8(0x95a, 1);
                double vy = (double)y; if (add) vy += P.f64(po::Vy);
                P.f64(po::Vy, vy);
                if (P.u8(0xb78)) { double vx = (double)x; if (add) vx += P.f64(0xb00); P.f64(0xb00, vx); P.u8(0xb9c, 1); }
            }
        }
    }
    if (redirectsDash) redirectDash(c, forceAngle);
    if (c.L.dual) unsup(c, 1101);
}

enum : int { kShip = 0x9c1, kUfo = 0x9c2, kBall = 0x9c3, kWave = 0x9c4, kRobot = 0x9c5, kSpider = 0x9c6, kSwing = 0x9cc };

inline void hitboxPending(Mem& P) {
    P.f32(0x360, P.f32(0x2fc) * P.f32(0x9f8));
    P.f32(0x364, P.f32(0x300) * P.f32(0x9f8));
}

inline void resetPlayerIcon(Mem& P, bool rebuild = true) {
    P.f32(0x2fc, 30.0f); P.f32(0x300, 30.0f); P.f32(0xab8, 30.0f);
    if (P.u8(0xa32) == 0 && P.u8(0x9ec) == 0) {
        rotReset(P);
        if (!P.u8(po::ModeBall)) runNormalRotation(P, false, 1.0f); else runBallRotation(P, 1.0f);
    }
    if (P.u8(0x980)) P.u8(0x980, 0);
    if (rebuild) hitboxPending(P);
}

inline void setNodeRotation(Mem& P, float r) {
    if (P.f32(0x38) != r || P.f32(0x3c) != r) {
        P.put<uint16_t>(0x368, 0x101);
        P.u8(0x350, 1);
        P.f32(0x38, r);
        P.f32(0x3c, r);
        P.u8(0x390, (r == 90.0f || r == -90.0f || r == 270.0f || r == -270.0f) ? 1 : 0);
    }
}
inline void toggleMode(Ctx& c, int flag, bool on);

inline void switchedToMode(Ctx& c, int keep) {
    for (int f : {kShip, kUfo, kBall, kWave, kRobot, kSpider, kSwing})
        if (f != keep) toggleMode(c, f, false);
}

inline void toggleMode(Ctx& c, int flag, bool on) {
    Mem& P = c.P;
    if ((P.u8(flag) != 0) == on) return;
    P.f64(0x7e0, P.f64(po::Time));
    P.u8(flag, on);
    if (flag == kRobot || flag == kSpider) {
        if (!on) { if (flag == kSpider) resetPlayerIcon(P, false); }
        else {
            switchedToMode(c, flag);
            if (flag == kSpider) { P.f32(0xab8, 27.0f); P.f32(0x2fc, 27.0f); P.f32(0x300, 27.0f); }
            P.f64(0x838, 1.5);
            rotReset(P);
            setNodeRotation(P, 0.0f);
            if (P.u8(0x9ec)) {
                float r = (float)((double)(P.u8(0x9cb) ? 90 : 0) - P.f64(0x580));
                if (P.u8(0x9ca)) r += 180.0f;
                setNodeRotation(P, r);
            }
        }
        rotReset(P);
        return;
    }
    if (on) switchedToMode(c, flag);
    if (flag == kBall) {
        if (!on) setNodeRotation(P, P.u8(po::Upside) ? 180.0f : 0.0f);
        rotReset(P);
        return;
    }
    rotReset(P);
    P.f64(po::Vy, P.f64(po::Vy) * 0.5);
    setNodeRotation(P, 0.0f);
    P.u8(po::G2, 0);
    P.u8(po::G, 0);
    P.u8(0x7eb, 0);
    if (flag == kSwing && on) unsup(c, 1201);
    if (!on) {
        resetPlayerIcon(P);
        if (flag == kSwing) setNodeRotation(P, P.u8(po::Upside) ? 180.0f : 0.0f);
    } else {
        if (flag == kWave) {
            const bool fromSpiderCache = P.f32(0x360) == 27.0f;
            P.f32(0xab8, 20.0f); P.f32(0x2fc, 10.0f); P.f32(0x300, 10.0f);
            if (!fromSpiderCache) hitboxPending(P);
            P.u8(0x5a0, 0);
        }
        streakResume(P, &c.L);
        P.u8(0x7ee, 0);
        if (flag == kShip) P.u8(0x7ef, 0);
    }
}

inline void setDashBodyRotation(Mem& P) {
    float rotation = (float)((P.u8(po::Sideways) ? 90.0 : 0.0) - P.f64(0x580));
    if (P.u8(po::Leftward)) rotation += 180.0f;
    setNodeRotation(P, rotation);
}

inline void modePortal(Ctx& c, GObj* o) {
    Mem& P = c.P;
    P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy);
    setObj(c, 0xa88, o);
    if (!dualWillSwitch(c, o->type) && c.L.dual) unsup(c, 1102);
    switch (o->type) {
    case 5: switchedToMode(c, kShip); toggleMode(c, kShip, true); break;
    case 0x13: switchedToMode(c, kUfo); toggleMode(c, kUfo, true); break;
    case 0x1a: switchedToMode(c, kWave); toggleMode(c, kWave, true); break;
    case 0x10: switchedToMode(c, kBall); toggleMode(c, kBall, true); break;
    case 6:
        for (int f : {kShip, kUfo, kBall, kWave, kRobot, kSpider, kSwing}) toggleMode(c, f, false);

        if (P.u8(0x9ec)) {
            setDashBodyRotation(P);
            if (c.restartDashSpin) c.restartDashSpin(c);
        }
        break;
    case 0x1b: switchedToMode(c, kRobot); toggleMode(c, kRobot, true); break;
    case 0x21: switchedToMode(c, kSpider); toggleMode(c, kSpider, true); break;
    case 0x29: switchedToMode(c, kSwing); toggleMode(c, kSwing, true); break;
    }
}

inline void ringJumpWrites(Ctx& c, int ty) {
    Mem& P = c.P;
    const bool hcl = P.u8(po::ModeBall) || P.u8(po::ModeSwing) || P.u8(po::ModeSpider);
    auto flip = [&]() { playerFlipGravity(c, P.u8(po::Upside) ? 0 : 1, true); };
    switch (ty) {
    case 0xb: case 0xc: case 0x23: case 0xd: case 0x1d:
        P.u8(0x98e, 0);
        P.u8(po::Boost, 1);
        P.u8(po::G2, 0);
        P.u8(po::G, 0);
        if (hcl) P.u8(0x98d, 0);
        if (ty == 0xd || ty == 0x1d) flip();
        break;
    case 0x20:
        P.u8(0x98e, 0);
        if (P.u8(po::ModeBall) || P.u8(po::ModeSwing)) P.u8(0x98d, 0);
        break;
    case 0x25: case 0x26:
        if (ty == 0x26) flip();
        break;
    case 0x2b:
        P.u8(0x98d, 0);
        break;
    case 0x24:
        if (c.p22) P.u8(0x98e, 0);
        break;
    case 0x2e:
        P.u8(0x98e, 0);
        break;
    default: return;
    }
    P.u8(0x848, 1);
    P.u8(ty == 0x24 ? 0x994 : ty == 0x2e ? 0x995 : 0x993, 1);
    if (ty != 0x24 && ty != 0x2e) P.u8(0x7e8, 1);
}

inline void determineSlopeDirection(GObj& o) {
    const float r = (float)((int)o.rot % 360);
    const bool a180 = std::fabs(r) == 180.0f, a90 = (r == 90.0f || r == -270.0f), a270 = (r == -90.0f || r == 270.0f);
    const bool r0 = r == 0.0f;
    o.slopeUphill = false;
    int d = -1;
    if (!o.flipX && !o.flipY) d = r0 ? 0 : a180 ? 3 : a90 ? 4 : a270 ? 5 : -1;
    else if (!o.flipX && o.flipY) d = r0 ? 1 : a180 ? 2 : a90 ? 7 : a270 ? 6 : -1;
    else if (o.flipX && o.flipY) d = r0 ? 3 : a180 ? 0 : a90 ? 5 : a270 ? 4 : -1;
    else d = r0 ? 2 : a180 ? 1 : a90 ? 6 : a270 ? 7 : -1;
    if (d < 0) return;
    o.slopeDir = d;
    o.slopeUphill = (d == 0 || d == 3 || d == 6 || d == 7);
}

inline void ownBoxOf(const GObj& o, float& bw, float& bh) {
    bw = o.w0; bh = o.h0;
    if (o.bw > 0.0f && o.bh > 0.0f) { bw = o.bw; bh = o.bh; return; }
    const float ang = -o.rot * 0.017453292f;
    const float cs = std::fabs(std::cos(ang)), sn = std::fabs(std::sin(ang));
    const float det = cs * cs - sn * sn;
    if (std::fabs(det) > 0.002f) { bw = (o.rw * cs - o.rh * sn) / det; bh = (o.rh * cs - o.rw * sn) / det; }
}

inline void turnObjectAboutPlayer(GObj& o, float px, float py, float* slopeTurnDy = nullptr) {
    const float sn = std::sin(1.5707964f), cs = std::cos(1.5707964f);
    float bw, bh;
    ownBoxOf(o, bw, bh);
    auto turn = [&](float x, float y, float& nx, float& ny) {
        const float dx = x - px;
        nx = (cs * dx - sn * (y - py)) + px;
        ny = cs * (y - py) + sn * dx + py;
    };
    if (slopeTurnDy) {

        const float ox = (float)o.realX(), oy = (float)o.realY();
        const float turnedY = (float)((double)(cs * (oy - py) + sn * (ox - px)) + py);
        *slopeTurnDy = turnedY - oy;
    }
    float nx, ny;
    turn(o.cx, o.cy, nx, ny);
    const float ddx = nx - o.cx, ddy = ny - o.cy;
    o.prevCx += ddx; o.prevCy += ddy;
    o.cx = nx; o.cy = ny;
    if (o.hasGc) {
        for (int k = 0; k < 4; ++k) { float qx, qy; turn(o.gc[2 * k], o.gc[2 * k + 1], qx, qy); o.gc[2 * k] = qx; o.gc[2 * k + 1] = qy; }
        float qx, qy; turn(o.gcx, o.gcy, qx, qy); o.gcx = qx; o.gcy = qy;
    }
    o.rot -= 90.0f;
    float W, H;
    const float rm = std::fmod(std::fabs(o.rot), 180.0f);
    if (rm == 0.0f) { W = bw; H = bh; }
    else if (rm == 90.0f) { W = bh; H = bw; }
    else { const float a = o.rot * 0.017453292f; const float cc = std::fabs(std::cos(a)), ss = std::fabs(std::sin(a)); W = bw * cc + bh * ss; H = bw * ss + bh * cc; }
    o.rw = W; o.rh = H;
    o.rx = o.cx - W * 0.5f; o.ry = o.cy - H * 0.5f;
    if (o.type == 0x19) determineSlopeDirection(o);
}

inline bool handleRotatedCollisionInternal(Ctx& c, float dt, GObj* O, const float* rectArg, bool noOverlap, bool forced, bool slope) {
    Mem& P = c.P;
    const float x0 = P.f32(po::PosX), y0 = P.f32(po::PosY);
    float slopeTurnDy = 0.0f;
    std::vector<std::pair<GObj*, GObj>> saved;
    auto turnOne = [&](GObj* o) {
        for (const auto& s : saved) if (s.first == o) return;
        saved.push_back({o, *o});
        turnObjectAboutPlayer(*o, x0, y0, slope && o == O ? &slopeTurnDy : nullptr);
    };
    turnOne(O);
    for (int u : c.touched) if (GObj* t = c.byUid(u)) turnOne(t);
    bool r = false;
    if (!slope) r = collidedWithObjectInternal(c, dt, O, rectArg, noOverlap);
    else collidedWithSlopeInternal(c, dt, O, forced, slopeTurnDy);
    const float x1 = P.f32(po::PosX), y1 = P.f32(po::PosY);
    setPosition(P, (y1 - y0) + x0, y0 - (x1 - x0));
    for (const auto& s : saved) {
        GObj& o = *s.first; const GObj& g = s.second;
        o.cx = g.cx; o.cy = g.cy; o.prevCx = g.prevCx; o.prevCy = g.prevCy; o.rx = g.rx; o.ry = g.ry; o.rw = g.rw; o.rh = g.rh; o.rot = g.rot;
        o.slopeDir = g.slopeDir; o.slopeUphill = g.slopeUphill; o.gcx = g.gcx; o.gcy = g.gcy;
        for (int k = 0; k < 8; ++k) o.gc[k] = g.gc[k];
    }
    return r;
}

inline void destroyBreakable(Ctx& c, GObj& o, bool platformerContact) {
    if (platformerContact) c.P.u8(0x996, 1);
    o.activated = true;
    if (c.actLog) c.actLog->push_back(&o);
    if (c.gameEvents) c.gameEvents->push_back({gdev::gdEventOfType(o.type), o.uid, o.type});
}

inline bool freshMatters(const GObj& o) {
    switch (o.type) {
    case 0x28: case 0x2d: case 0x16: return false;
    case 0xb: case 0xc: case 0xd: case 0x1d: case 0x20: case 0x23: case 0x24: case 0x25: case 0x26: case 0x2b: case 0x2e: return false;
    case 0x14: return o.objectId == 200 || o.objectId == 201 || o.objectId == 202 || o.objectId == 203 || o.objectId == 1334;
    default: return true;
    }
}
inline bool collidedWithObject(Ctx& c, float dt, GObj* O, const float* rectArg, bool noOverlap) {
    if (c.P.u8(po::Sideways)) return handleRotatedCollisionInternal(c, dt, O, rectArg, noOverlap, false, false);
    return collidedWithObjectInternal(c, dt, O, rectArg, noOverlap);
}
inline void collidedWithSlope(Ctx& c, float dt, GObj* o, bool forced) {
    if (c.P.u8(po::Sideways)) { handleRotatedCollisionInternal(c, dt, o, nullptr, false, forced, true); return; }
    const float bx = c.P.f32(po::PosX), by = c.P.f32(po::PosY);
    collidedWithSlopeInternal(c, dt, o, forced);
}

inline void collisionCheckObjects(Ctx& c, float dt, const std::vector<GObj*>& cand, std::vector<GObj*>& solids, std::vector<GObj*>& hazards) {
    Mem& P = c.P;
    float px, py, pw, ph;
    playerRect(P, px, py, pw, ph);

    int64_t callKey = INT64_MIN; bool rectStale = false;
    const bool byCall = c.L.scaleX > 0.0f;
    auto callKeyOf = [&](const GObj& q) -> int64_t {
        if (q.extCol) return -1;
        auto cellOf = [](double v, float s) -> int { if (!(v > 0.0)) return 0; return (int)(v < 1e7 ? (double)s * v : (double)(s * 1e7f)); };
        return ((int64_t)cellOf(q.realX(), c.L.scaleX) << 32) ^ (int64_t)(uint32_t)cellOf(q.realY(), c.L.dynHeight ? 0.01f : 0.0f);
    };
    for (GObj* o : cand) {

        if (rectStale && callKeyOf(*o) != callKey) { playerRect(P, px, py, pw, ph); rectStale = false; }
        if (o->type == 7 || o->inactive || o->activated) continue;
        if (o->type == 0 || o->type == 0x15) { solids.push_back(o); continue; }
        if (o->type == 2 || o->type == 0x2f) { hazards.push_back(o); continue; }
        if (o->type == 0x27) continue;
        c.curUid = o->uid;
        float rx = o->rx, ry = o->ry, rw = o->rw, rh = o->rh;
        if (o->type == 0x19) { rx = o->cx - o->rw; ry = o->cy - o->rh; rw = o->rw * 2.0f; rh = o->rh * 2.0f; }
        if (o->radius <= 0.0f) {
            if (!(rx <= px + pw && px <= rx + rw && ry <= py + ph && py <= ry + rh)) continue;
        } else if (!circleHit(P, *o, c.L.f1cf)) continue;
        if (o->type != 0x19 && objRotatedBox(*o) && o->radius <= 0.0f) {
            if (!rotAskOverlap(0, P, *o)) continue;
        }
        if (g_objChanGate && c.L.chan != 0 && o->chan != 0 && o->chan != c.L.chan) continue; if (byCall && !rectStale) { callKey = callKeyOf(*o); rectStale = true; }   if (o->type == 0x19) {
            collidedWithSlope(c, dt, o, false);
            playerRect(P, px, py, pw, ph);
        } else {
            if (o->type == 10 && P.u8(po::Upside) == (((P.u8(po::Sideways) == 0 ? objFacingDown(*o) : objFacingLeft(*o)) ? 1 : 0) ^ 1)) continue;

            const bool seenBefore = (o->multiAct ? (c.gateIn && c.gateIn->count(o->uid)) : (c.everIn && (c.everIn->count(o->uid) || (c.everBase && c.everBase->count(o->uid)) || (c.everRule && c.everRule(c.everRuleCtx, o->uid))))) != 0;
            const bool fresh = !seenBefore;
            if (seenBefore && !o->multiAct && freshMatters(*o) && (P.u8(po::Leftward) || P.u8(po::Sideways)) && !(c.everIn && c.everIn->count(o->uid)) && !(c.everBase && c.everBase->count(o->uid))) c.everGuess = true;
            c.everNow.insert(o->uid);
            c.fired.push_back({o->type + (fresh ? 1000 : 0), o->uid});
            c.gateNow.insert(o->uid);
            switch (o->type) {
            case 3:
            case 4:
                if (!fresh) break;
                setObj(c, 0xa88, o);
                P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy);
                { const uint8_t up0 = P.u8(po::Upside); playerFlipGravity(c, o->type == 3 ? 1 : 0, false);
                dualFlipSite(c, up0, false); }
                break;
            case 8: case 9: case 0x22:
                if (fresh) { padBump(c, o); gdev::notePadEvents(c.gameEvents, o->uid, o->type); }
                break;
            case 10:
                if (fresh) { gravityPad(c, o); gdev::notePadEvents(c.gameEvents, o->uid, o->type); }
                break;
            case 0x2c:
                if (fresh) { padSpider(c, o); gdev::notePadEvents(c.gameEvents, o->uid, o->type); }
                break;
            case 0x2a:
                if (!fresh) break;
                if (c.L.dual && !c.dualH) unsup(c, 1101);
                P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy);
                setObj(c, 0xa88, o);
                { const uint8_t up0 = P.u8(po::Upside); playerFlipGravity(c, up0 ? 0 : 1, true); dualFlipSite(c, up0, true, false); }
                break;
            case 5: case 6: case 0x10: case 0x13: case 0x1a: case 0x1b: case 0x21:
                if (fresh) modePortal(c, o);
                break;
            case 0x1c:

                if (fresh) { teleportPortal(c, o); playerRect(P, px, py, pw, ph); }
                break;
            case 0x29:
                if (fresh && !c.L.f317e) modePortal(c, o);
                break;
            case 0x14: case 0x2d: case 0x16:
                if (c.rotApply && o->type == 0x14 && o->objectId == 2900 && o->touchTrig) playerRotateGameplay(c, *o);
                break;
            case 0xe: case 0xf:
                if (fresh) { P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy); setObj(c, 0xa88, o); }
                break;
            case 0x11: case 0x12:
                if (!fresh) break;
                P.f32(0xa08, o->cx); P.f32(0xa0c, o->cy);
                setObj(c, 0xa88, o);
                togglePlayerScale(c, o->type == 0x12);
                break;
            case 0xb: case 0xc: case 0xd: case 0x1d: case 0x20: case 0x23: case 0x24: case 0x25: case 0x26: case 0x2b: case 0x2e:

                c.ringsTouched.push_back(o->uid);

                if (!P.u8(po::ModeShip) && !P.u8(po::ModeUfo) && !P.u8(po::ModeWave) && !P.u8(po::ModeSwing) && !o->claim
                    && !P.u8(0x9c8) && P.u8(0x992) && P.u8(0x991) && !P.u8(0x9ec)) {
                    if (c.ringJump) c.ringJump(c, o);
                    else if (!c.hsKnown) unsup(c, o->type);
                    else {

                        const int slot = o->type == 0x24 ? 0x994 : 0x993;
                        if ((!c.usedRings || !c.usedRings->count(o->uid)) && !P.u8((size_t)slot)) {
                            if (c.usedRings) c.usedRings->insert(o->uid);
                            noteFired(c.fireOrder, o->uid); gdev::noteOrbEvents(c.gameEvents, o->uid, o->type);
                            ringJumpWrites(c, o->type);
                            if (o->type == 0x24 || o->type == 0x25 || o->type == 0x26 || o->type == 0x2b) unsup(c, o->type);
                        }
                    }
                }
                if (o->type == 0x2e) playerRect(P, px, py, pw, ph);
                break;
            case 0x28:
                switch (o->objectId) {
                case 0x743: P.i32(0xb84, 2); break;
                case 0x6db: P.i32(0xb80, 2); break;
                case 0x715: P.i32(0xb7c, 2); break;
                case 0xb32: P.i32(0xb88, 2); break;
                case 0x725:
                    if (P.u8(0x9ec)) { if (c.stopDash) { c.stopDash(c); P.u8(0x98d, 0); } else unsup(c, 4001); }
                    break;
                case 0x815: case 0xe3d: {
                    P.i32(0xb90, 2);
                    if (o->fbId > 0) { if (c.forceSeen.count(o->fbId)) break; c.forceSeen.insert(o->fbId); P.put<uint64_t>(0xba8, (uint64_t)c.forceSeen.size()); }
                    float vx, vy;
                    forceBlockPush(c, *o, vx, vy);
                    P.f32(0xb94, P.f32(0xb94) + vx);
                    P.f32(0xb98, P.f32(0xb98) + vy);
                    const float len2 = P.f32(0xb98) * P.f32(0xb98) + P.f32(0xb94) * P.f32(0xb94);
                    if (9999.0f < std::sqrt(len2)) { const float k = 9999.0f / std::sqrt(len2); P.f32(0xb94, P.f32(0xb94) * k); P.f32(0xb98, P.f32(0xb98) * k); unsup(c, 4002); }
                    break;
                }
                default: break;
                }
                break;
            case 23:
                if (fresh) { c.bornFired = true; c.bornY = P.f32(po::PosY); c.bornVy = P.f64(po::Vy); P.u8(0xaa1, 1); if (!dualPortalHook(c, true)) unsup(c, o->type); }
                break;
            case 24:
                if (fresh) { P.u8(0xaa1, 0); if (!dualPortalHook(c, false)) unsup(c, o->type); }
                break;
            default:
                if (fresh) unsup(c, o->type);
                break;
            }
        }
    }
}

inline int checkCollisions(Ctx& c, float dt, bool ignoreDamage, const std::vector<GObj*>& cand) {
    Mem& P = c.P;

    struct MapSize { Ctx& c; ~MapSize() {
        uint64_t n = 0;
        if (!c.touched.empty()) {
            static thread_local std::vector<int> u;
            u.assign(c.touched.begin(), c.touched.end());
            std::sort(u.begin(), u.end());
            n = (uint64_t)(std::unique(u.begin(), u.end()) - u.begin());
        }
        c.P.put<uint64_t>(0x6f8, n);
    } } mapSize{c};
    const Layer& L = c.L;
    const uint8_t lVar9 = P.u8(0x560);
    P.u8(0x560, 0);
    P.u8(0x848, 0);
    P.f64(po::CeilTopY, 0.0);
    P.f64(po::FloorBottomY, 0.0);
    P.f64(po::LeftX, 0.0);
    P.f64(po::RightX, 0.0);
    P.u8(po::WasOnSlope, P.u8(po::OnSlope));
    P.u8(po::OnSlope, 0);
    P.u8(0xb40, P.u8(po::G2));
    if (P.u8(po::G2) && !P.u8(0xb61) && !P.u8(0xb62) && 0 < P.i32(0xb44)) { P.i32(0xb44, 0); P.f64(0xb48, P.f64(po::Time)); }
    if (P.u8(po::NodeFlag671) == 0) P.u8(po::NodeFlag671, 1); else P.put<int64_t>(po::Cf, 0);
    c.touched.clear();
    c.topDict.clear();
    c.botDict.clear();
    if (P.get<int64_t>(po::Cf)) c.touched.push_back((int)P.get<int64_t>(po::Cf) - 1);
    if (P.get<int64_t>(po::Cd0)) c.touched.push_back((int)P.get<int64_t>(po::Cd0) - 1);
    const float fVar18 = P.f32(0xab8);
    float fVar22 = 0.0f;
    if (P.f32(0x9f8) != 1.0f) fVar22 = (1.0f - P.f32(0x9f8)) * fVar18 * 0.5f;
    const float fVar25 = fVar18 * 0.5f;
    const float fVar23 = (fVar25 + 90.0f) - fVar22;
    const bool flip = P.u8(po::Upside) != 0;
    const bool boundedModes = P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing) || P.u8(po::ModeBall) || P.u8(po::ModeSpider) || L.dual;
    bool bVar3 = !L.freeMode && boundedModes;
    const uint8_t killPrev = P.u8(0xc40);
    P.u8(0xc40, 0);
    uint8_t cVar13 = 0, cVar19 = 0;
    const float x0 = P.f32(po::PosX);
    if (!L.f317e) {
        if (P.u8(po::Leftward) && x0 < -30.0f) { cVar13 = 1; cVar19 = 1; }
    } else if (x0 < -30.0f) {
        P.f64(0xb00, 0.0);
        setPosition(P, -30.0f, P.f32(po::PosY));
    }
    float y = P.f32(po::PosY);
    if (fVar23 <= y || (bVar3 && boundedModes)) {
        if (fVar22 + L.ceilWord < y) cVar13 = 1;
    } else if (!flip) {
        cVar13 = cVar19;
        if (P.u8(po::Boost) == 0) {
            setPosition(P, P.f32(po::PosX), fVar23);
            hitGround(c, nullptr, false);
            updateCollide(c, 1, nullptr);
        }
    } else {
        if (P.f64(0x808) != 0.0 && P.f64(po::Time) - P.f64(0x808) < 0.10000000149011612) {
            setPosition(P, P.f32(po::PosX), fVar23);
            hitGround(c, nullptr, true);
            updateCollide(c, 0, nullptr);
            P.u8(po::G2, 0);
            return 0;
        }
        cVar13 = 1;
    }
    if (bVar3 && lVar9 == 0) {

        const float ceilY = L.maxPortalY, floorY = L.minPortalY;
        const float fVar26 = ceilY - L.w764;
        const uint8_t cVar4 = (P.u8(po::ModeShip) && P.u8(0x98d)) ? 1 : 0;
        const float cTop = (ceilY - fVar25) + fVar22;
        const float cBot = (fVar25 + floorY) - fVar22;
        y = P.f32(po::PosY);
        const bool cubeFam = !P.u8(po::ModeShip) && !P.u8(po::ModeUfo) && !P.u8(po::ModeWave) && !P.u8(po::ModeSwing) && !P.u8(po::ModeBall)
                             && !P.u8(po::ModeSpider) && P.i32(0xb84) < 1;
        const double now = P.f64(po::Time);
        auto recentFlip = [&]() { return (P.f64(0x808) != 0.0 && now - P.f64(0x808) < 0.2) || (P.f64(0x7e0) != 0.0 && now - P.f64(0x7e0) < 0.2); };
        if (y <= cTop) {
            if (y <= cBot && cBot != y) {
                if (!P.u8(po::WasOnSlope) || cBot - fVar18 * 0.5f <= y) {
                    bool bVar2 = false, b3 = false;
                    float vyKeep = (float)P.f64(po::Vy);
                    float add = 0.0f;
                    bool kill = false;
                    if (cubeFam && flip) {
                        b3 = true;
                        if (!recentFlip()) kill = true;
                    } else {
                        b3 = false;
                        if (flip || ((P.u8(po::ModeShip) || P.u8(po::ModeWave)) && P.u8(0x98e)) || fVar26 == 0.0f) bVar2 = false; else bVar2 = true;
                        if ((P.u8(po::ModeShip) || P.u8(po::ModeWave)) && P.u8(0x98e) && L.speedA != L.speedB) add = 1.0f;
                    }
                    if (kill) cVar13 = 1;
                    else {
                        setPosition(P, P.f32(po::PosX), add + cBot);
                        if (b3) { P.f64(po::Vy, 0.0); P.u8(po::G2, 0); P.u8(po::G, 0); }
                        else if ((!P.u8(po::ModeShip) && !P.u8(po::ModeSwing)) || (P.f64(po::Vy) <= 0.0 && P.f64(po::Vy) != 0.0)) hitGround(c, nullptr, flip);
                        updateCollide(c, !flip ? 1 : 0, nullptr);
                        if ((bVar2 && (double)vyKeep < P.f64(po::Vy)) || (flip && cVar4 && fVar26 < 0.0f)) setYVelocity(P, (double)vyKeep);
                        P.u8(0x9b9, 0);
                    }
                } else cVar13 = 1;
            }
        } else {
            if (!P.u8(po::WasOnSlope) || y <= fVar25 + ceilY) {
                bool bVar2 = false, b3 = false;
                float vyKeep = (float)P.f64(po::Vy);
                bool kill = false;
                if (cubeFam && !flip) {
                    b3 = true;
                    if (!recentFlip()) kill = true;
                } else {
                    b3 = false;
                    if (!flip || ((P.u8(po::ModeShip) || P.u8(po::ModeWave)) && P.u8(0x98e)) || fVar26 == 0.0f) bVar2 = false; else bVar2 = true;
                }
                if (kill) cVar13 = 1;
                else {
                    setPosition(P, P.f32(po::PosX), cTop);
                    if (b3) { P.f64(po::Vy, 0.0); P.u8(po::G2, 0); P.u8(po::G, 0); }
                    else if (0.0 < P.f64(po::Vy)) hitGround(c, nullptr, !flip);
                    updateCollide(c, flip ? 1 : 0, nullptr);
                    if ((bVar2 && P.f64(po::Vy) <= (double)vyKeep && (double)vyKeep != P.f64(po::Vy)) || (!flip && cVar4 && 0.0f < fVar26)) {
                        double d = (double)vyKeep, ip = (double)(int)vyKeep;
                        if (d != ip) d = std::round((d - ip) * 1000.0) / 1000.0 + ip;
                        P.f64(po::Vy, d);
                    }
                    P.u8(0x9b9, 0);
                }
            } else cVar13 = 1;
        }
    }

    if (killPrev != 0 && cVar13 != 0) {
        { c.died = !ignoreDamage; c.why = __LINE__; }
        return 1;
    }
    P.u8(0xc40, cVar13);

    struct ColBufs { std::vector<GObj*> solids, hazards; };
    static thread_local std::vector<std::unique_ptr<ColBufs>> t_colBufs;
    static thread_local size_t t_colDepth = 0;
    if (t_colBufs.size() <= t_colDepth) t_colBufs.emplace_back(new ColBufs);
    ColBufs& colBufs = *t_colBufs[t_colDepth++];
    struct ColDepthGuard { ~ColDepthGuard() { --t_colDepth; } } colDepthGuard;
    std::vector<GObj*>& solids = colBufs.solids;
    std::vector<GObj*>& hazards = colBufs.hazards;
    solids.clear(); hazards.clear();
    collisionCheckObjects(c, dt, cand, solids, hazards);

    {

        bool preReg = P.get<int64_t>(po::GroundObj) != 0 && P.u8(0x660) != 0;
        for (size_t k = 0; k < solids.size(); ++k) {
            GObj* o = solids[solids.size() - 1 - k];
            if (o->inactive) continue;
            c.curUid = o->uid;
            float px, py, pw, ph;
            playerRect(P, px, py, pw, ph);
            if (preReg && o->groupCount > 0) {
                bool hit = false;
                if (o->cx != o->prevCx || o->cy != o->prevCy) {

                    const bool solidFlip = P.u8(po::Upside) != 0;
                    const bool down = !solidFlip ? (o->cy < o->prevCy) : (o->prevCy < o->cy);
                    if (down) {
                        float gy = o->ry, gh = o->rh + dt * 5.0f;
                        if (solidFlip) gy -= dt * 5.0f;
                        if (rectsIntersect(px, py, pw, ph, o->rx, gy, o->rw, gh)) { setObj(c, po::Collided, o); hit = true; }
                    }
                }
                preReg = !hit;
            }
            if (slopeDbgOn(P)) std::fprintf(slopeDbgOut(), "slopedbg solid uid %d type %d rect %.3f %.3f %.3f %.3f (cx %.3f cy %.3f prev %.3f %.3f) player %.3f %.3f %.3f %.3f overlap %d\n", o->uid, o->type, (double)o->rx, (double)o->ry, (double)o->rw, (double)o->rh, (double)o->cx, (double)o->cy, (double)o->prevCx, (double)o->prevCy, (double)px, (double)py, (double)pw, (double)ph, (int)(o->rx <= px + pw && px <= o->rx + o->rw && o->ry <= py + ph && py <= o->ry + o->rh));
            if (o->rx <= px + pw && px <= o->rx + o->rw && o->ry <= py + ph && py <= o->ry + o->rh)
                collidedWithObject(c, dt, o, nullptr, false);
            if (c.died) return 1;
        }
    }

    {
        float px, py, pw, ph;
        playerRect(P, px, py, pw, ph);
        P.u8(0x369, 0);
        for (GObj* o : hazards) {
            if (o->inactive) continue;
            bool hit;
            if (o->radius <= 0.0f) hit = o->rx <= px + pw && px <= o->rx + o->rw && o->ry <= py + ph && py <= o->ry + o->rh;
            else hit = circleHit(P, *o, c.L.f1cf);
            if (hit) {

                if (objRotatedBox(*o) && !(o->radius > 0.0f)) {
                    if (!rotAskOverlap(1, P, *o)) continue;
                }
                { c.died = !ignoreDamage; c.why = __LINE__; c.whyUid = o->uid; }
                return 1;
            }
        }
    }
    postCollision(c, dt, L.betweenSteps);
    return c.died ? 1 : 0;
}

struct DualHooks {
    void* self = nullptr;
    void (*flip)(void* self, Ctx& c, uint8_t newUp, bool p3) = nullptr;
    void (*willSwitch)(void* self, Ctx& c, int type) = nullptr;
    void (*portal)(void* self, Ctx& c, bool on) = nullptr;
};

inline void dualFlipSite(Ctx& c, uint8_t up0, bool p3, bool count) {
    if (!c.dualH) { if (count && c.L.dual) unsup(c, 1101); return; }
    if (up0 != c.P.u8(po::Upside)) c.dualH->flip(c.dualH->self, c, c.P.u8(po::Upside), p3);
}

inline void dualRingFlip(Ctx& c, uint8_t up0) {
    if (c.dualH && up0 != c.P.u8(po::Upside)) c.dualH->flip(c.dualH->self, c, c.P.u8(po::Upside), true);
}

inline bool dualWillSwitch(Ctx& c, int type) {
    if (!c.dualH) return false;
    c.dualH->willSwitch(c.dualH->self, c, type);
    return true;
}
inline bool dualPortalHook(Ctx& c, bool on) {
    if (!c.dualH) return false;
    c.dualH->portal(c.dualH->self, c, on);
    return true;
}

inline void playerRotateGameplay(Ctx& c, const GObj& o) {
    Mem& P = c.P;
    if (!c.rotSpent) return;
    for (int u : c.rotFired) if (u == o.uid) return;
    for (int u : *c.rotSpent) if (u == o.uid) return;
    c.rotFired.push_back(o.uid); if (g_objChanGate && o.rotSwch >= 0) c.L.chan = o.rotSwch;
    const bool plat = P.u8(po::Platformer) != 0;
    const double vy0 = P.f64(po::Vy);
    const double spd = plat ? P.f64(0xb00) : (double)P.f32(0x9fc) * P.f64(0x7c0);
    const uint8_t up0 = P.u8(po::Upside);
    const uint8_t sw0 = P.u8(po::Sideways);
    const uint8_t sw1 = (unsigned)(o.rotMv - 3) < 2u ? 1 : 0;
    P.u8(po::Sideways, sw1);
    playerFlipGravity(c, (o.rotMv == 1 || o.rotMv == 4) ? 1 : 0, true);
    const uint8_t lf0 = P.u8(po::Leftward);
    setLeftward(P, plat ? lf0 : (uint8_t)((o.rotGnd == 3 || o.rotGnd == 2) ? 1 : 0));
    if (sw1 == sw0 && up0 == P.u8(po::Upside) && lf0 == P.u8(po::Leftward)) return;
    if (sw1 != sw0) {
        c.topDict.clear(); c.botDict.clear();
        P.put<int64_t>(0x5d0, -1); P.put<int64_t>(0x5d8, -1); P.put<int64_t>(0x5e0, -1);
        const float spF = (float)spd, vyF = (float)vy0;
        float nx = vyF, ny = spF;
        if (o.rotEdit) {
            if (!o.rotOvr) { nx = vyF * o.rotVmx; ny = spF * o.rotVmy; }
            else { nx = o.rotVmx; ny = o.rotVmy; }
        }
        P.u8(0x95a, 1);
        P.f64(po::Vy, (double)ny);
        if (plat) { P.u8(0xb9c, 1); P.f64(0xb00, (double)nx); }
        P.u8(po::Boost, 1);
        P.u8(po::G2, 0);
        P.put<uint64_t>(0xa34, 0);
        if (o.rotDont) { P.u8(0x95a, 0); P.u8(0xb9c, 0); }
        const bool plain = !P.u8(po::ModeShip) && !P.u8(po::ModeUfo) && !P.u8(po::ModeWave) && !P.u8(po::ModeSwing) && !P.u8(po::ModeBall) && !P.u8(po::ModeRobot) && !P.u8(po::ModeSpider)
                           && !P.u8(0x730) && !P.u8(0xa32);
        if (plain && P.u8(0x9ec) == 0) {
            P.put<uint16_t>(0x730, 0); P.u8(0x670, 0); P.put<uint32_t>(0x728, 0);
            runNormalRotation(P, false, 1.0f);
        }
    }
    if (P.u8(0x9ec)) {

        if (sw1 != sw0) {
            const float travel = (float)P.f64(0x570);
            P.f64(0x570, P.f64(0x578));
            P.f64(0x578, (double)travel);
        }

        const bool left = P.u8(po::Leftward) != 0;
        double angle = P.f64(0x580);
        if (lf0 != (uint8_t)left) {
            if (sw1 != sw0) angle += 180.0;
            angle = (angle > 0.0 ? 180.0 : -180.0) - angle;
        }
        if (angle > 180.0) angle -= 360.0;
        else if (angle < -180.0) angle += 360.0;
        P.f64(0x580, angle);
        setDashBodyRotation(P);
        if (c.restartDashSpin) c.restartDashSpin(c);
    }
    if (P.u8(po::ModeBall)) unsup(c, 1102);
}

}
}
