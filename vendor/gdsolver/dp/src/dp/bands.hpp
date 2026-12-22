#pragma once
#include "dp/progress.hpp"

namespace dp {

constexpr double kBandFly = 300.0;
constexpr double kBandBall = 240.0;
constexpr double kBandOther = 270.0;

inline double bandHeightFor(int portalType) {
    switch (portalType) {
        case 5: case 19: case 26: case 41: return kBandFly;
        case 16: return kBandBall;
        case 33: return kBandOther;

        default: return 0.0;
    }
}

inline double bandHeightDual(int mode) {
    return (mode == 1 || mode == 3 || mode == 4) ? kBandFly : kBandOther;
}

enum class BandKind : uint8_t {
    Interval,
    Degenerate,
    NoBand,
    Unknown,
};

inline BandKind g_startBandKind = BandKind::Unknown;
inline double g_startBandFloor = 0.0, g_startBandCeil = 0.0;
inline bool startBandUsable() {
    return g_startBandKind == BandKind::Interval;
}

struct BandTrackRow { int t; BandKind kind; float fl, ce; int8_t src = -1; };
inline std::vector<BandTrackRow> g_bandTrack;

inline std::vector<size_t> g_bandTrackIntervals;

struct BandSrcRow { int t; int8_t src; };
inline std::vector<BandSrcRow> g_bandSrcRows;

inline long long g_bandTrackEnd = -1;
constexpr uint8_t kBandPastEnd = 32;
inline bool bandTrackPastEnd(long long t) {
    return g_bandTrackEnd >= 0 && t > g_bandTrackEnd;
}

inline bool bandTrackRowAt(long long t, double& fl, double& ce) {
    if (g_bandTrackIntervals.empty()) return false;
    if (bandTrackPastEnd(t)) return false;
    size_t lo = 0, hi = g_bandTrackIntervals.size();
    while (lo + 1 < hi) {
        const size_t m = (lo + hi) / 2;
        if (g_bandTrack[g_bandTrackIntervals[m]].t <= t) lo = m; else hi = m;
    }
    const BandTrackRow& r = g_bandTrack[g_bandTrackIntervals[lo]];
    if ((long long)r.t > t) return false;
    fl = (double)r.fl;
    ce = (double)r.ce;
    return true;
}

constexpr uint8_t kBandOwn = 16;

inline std::atomic<int> g_bandTrackCam{-1};
inline bool bandTrackIsCamera() {
    const int cam = g_bandTrackCam.load(std::memory_order_relaxed);
    if (cam >= 0) return cam != 0;

    const size_t n = g_bandTrackIntervals.size();
    size_t off = 0;
    int verdict = 0;
    if (n >= 8) {
        for (const size_t i : g_bandTrackIntervals) {
            const double c = (double)g_bandTrack[i].ce;
            if (std::fabs(c - std::round(c / 30.0) * 30.0) >= 0.01) ++off;
        }
        verdict = (off * 2 > n) ? 1 : 0;
    }
    int unset = -1;
    if (g_bandTrackCam.compare_exchange_strong(unset, verdict, std::memory_order_relaxed)
        && n >= 8)
        std::printf("bandtrack: %zu interval rows, %zu off-grid -> %s\n",
                    n, off,
                    verdict ? "CAMERA-driven (no physical ceiling)"
                            : "portal-set (the ceiling is a wall)");
    return verdict != 0;
}

inline bool loadBandTrack(const char* path) {
    std::FILE* bf = std::fopen(path, "r");
    if (!bf) {
        std::fprintf(stderr, "bandtrack: cannot open %s\n", path);
        return false;
    }
    size_t kn[4] = {0, 0, 0, 0};
    size_t skipped = 0, nSrc = 0;
    char line[256];
    while (std::fgets(line, sizeof line, bf)) {
        BandTrackRow r{};
        char k = 0;
        float a = 0, b = 0;

        int src = -1;
        const int nf = std::sscanf(line, "%d,%c,%f,%f,%d", &r.t, &k, &a, &b, &src);
        if (nf >= 3 && k == 'S') {
            const int s = (int)a;
            g_bandSrcRows.push_back({r.t, (int8_t)((s == 0 || s == 1) ? s : -1)});
            ++nSrc;
            continue;
        }
        if (nf >= 2
            && (k == 'I' || k == 'D' || k == 'N' || k == 'U')) {
            r.src = (int8_t)((nf >= 5 && (src == 0 || src == 1)) ? src : -1);
            r.fl = a;

            r.ce = (k == 'D') ? a : b;
            r.kind = k == 'I' ? BandKind::Interval
                   : k == 'D' ? BandKind::Degenerate
                   : k == 'N' ? BandKind::NoBand
                              : BandKind::Unknown;

            if (r.kind == BandKind::Interval && !(r.ce > r.fl))
                r.kind = BandKind::Unknown;
        } else if (std::sscanf(line, "%d,%f,%f", &r.t, &r.fl, &r.ce) == 3) {
            r.kind = r.ce > r.fl  ? BandKind::Interval
                   : r.ce == r.fl ? BandKind::Degenerate
                                  : BandKind::Unknown;
            if (r.ce < r.fl)
                std::fprintf(stderr, "bandtrack: t=%d has ceil %g below floor %g\n", r.t,
                             (double)r.ce, (double)r.fl);
        } else {

            ++skipped;
            continue;
        }
        if (r.kind == BandKind::Interval)
            g_bandTrackIntervals.push_back(g_bandTrack.size());
        ++kn[(size_t)r.kind];
        g_bandTrack.push_back(r);
    }
    std::fclose(bf);
    g_bandTrackCam = -1;
    if (nSrc)
        std::printf("bandtrack: %zu rows (I %zu D %zu N %zu U %zu) unreadable %zu, source changes %zu (%s)\n",
                    g_bandTrack.size(), kn[0], kn[1], kn[2], kn[3], skipped, nSrc, path);
    else
        std::printf("bandtrack: %zu rows (I %zu D %zu N %zu U %zu) unreadable %zu (%s)\n",
                    g_bandTrack.size(), kn[0], kn[1], kn[2], kn[3], skipped, path);
    return true;
}
inline bool g_slopeDbg = false;

inline thread_local int g_threadSlot = 0;
inline constexpr int kThreadSlots = 64;
struct alignas(64) FrameRevRow { long long n[4][2]; };
inline FrameRevRow g_frameRevReach[kThreadSlots] = {};
inline long long frameRevReach(int f, int r) {
    long long sum = 0;
    for (const FrameRevRow& row : g_frameRevReach) sum += row.n[f][r];
    return sum;
}

inline long long g_fxWatchT = -1;

inline bool g_freeModeCol = false;

constexpr uint8_t kBandFreeKnown = 4;
constexpr uint8_t kBandFree = 8;
struct CamFree {
    double cx;
    uint8_t free;
    int uid;
};
inline std::vector<CamFree> g_camFrees;
inline bool flyBandFree(uint8_t branch) {

    return (branch & kBandFreeKnown) && (branch & kBandFree);
}

inline bool g_trigGateCol = false;

struct StaticCam { double cx; uint8_t exit_; };
inline std::vector<StaticCam> g_staticCams;
inline bool g_staticCamCol = false;

constexpr uint8_t kBandAnchorA = 64;
struct AnchorBandB { bool have = false; float floorY = 0.f, ceilY = 0.f; double exitX = 1e18; };

constexpr uint8_t kBandHeldPortal = 128;
inline bool g_bandHoldPortal = true;
inline double bandHeightHeld(int mode) { return (mode == 1 || mode == 3 || mode == 4 || mode == 7) ? kBandFly : (mode == 2 ? kBandBall : kBandOther); }
inline AnchorBandB g_anchorBandB;

constexpr int kBandAnimIn = 119, kBandAnimOut = 95;
constexpr double kBandRetracted = 322.0;
inline uint8_t bandAnimStart(bool animateIn) {
    return (uint8_t)(animateIn ? 0x80 : 0x00);
}
inline uint8_t bandAnimStep(uint8_t a) {
    const int e = a & 0x7f;
    return (uint8_t)((a & 0x80) | (e >= 127 ? 127 : e + 1));
}
inline double bandProgress(uint8_t a, int inTicks = kBandAnimIn) {
    const bool in = (a & 0x80) != 0;
    const int e = a & 0x7f;
    if (e >= (in ? inTicks : kBandAnimOut)) return in ? 1.0 : 0.0;

    const double u = (double)e / (in ? inTicks : kBandAnimOut);
    const double rate = in ? 2.0 : 1.5;
    const double t = 2.0 * u;
    const double e01 = t < 1.0 ? 0.5 * std::pow(t, rate)
                               : 1.0 - 0.5 * std::pow(2.0 - t, rate);
    return in ? e01 : 1.0 - e01;
}
struct FlyBand { double floorY = 0.0, ceilY = 1e9; };
inline FlyBand bandFor(double cy, double H) {
    FlyBand b;
    b.floorY = std::max(90.0, std::floor((cy - H * 0.5) / 30.0) * 30.0);
    b.ceilY = b.floorY + H;
    return b;
}
inline FlyBand heldExitBand(float refY, int mode) { return bandFor((double)refY, bandHeightHeld(mode)); }
;

constexpr double kSupportReach = 15.0;

}
