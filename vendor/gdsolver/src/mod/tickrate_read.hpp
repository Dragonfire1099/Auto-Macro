#pragma once

#include "mod/tickrate.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <Geode/Geode.hpp>

namespace tickrate {

struct Reading {
    bool read = false;
    int tps = kDefaultTicksPerSecond;
    double stepsPerFrameBase = 4.0;
    double frameHz = 60.0;
    double quantum = 1.0 / 240.0;
    bool consistent = true;
    bool fourShared = false;
    std::string why;
};

struct Site {
    const unsigned char* pre; size_t npre;
    const unsigned char* post; size_t npost;
    size_t lo, hi;
};

inline uintptr_t findRipTarget(const unsigned char* fn, const Site& s) {
    for (size_t i = s.lo; i < s.hi; ++i) {
        if (std::memcmp(fn + i, s.pre, s.npre) != 0) continue;
        if (s.npost && std::memcmp(fn + i + s.npre + 4, s.post, s.npost) != 0) continue;
        int32_t disp;
        std::memcpy(&disp, fn + i + s.npre, 4);
        return (uintptr_t)(fn + i + s.npre + 4) + (intptr_t)disp;
    }
    return 0;
}

inline double readDouble(uintptr_t a) { double d; std::memcpy(&d, (const void*)a, 8); return d; }

inline Reading readGameAt(const unsigned char* base) {
    Reading r;
#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22091
    constexpr uintptr_t kModifiedDelta = 0x340630, kUpdate = 0x3406d0, kSharedFour = 0x8352f0;
    static const unsigned char kMulsdXmm7[] = {0xf2, 0x0f, 0x59, 0x3d};
    static const unsigned char kDivMulXmm1[] = {0xf2, 0x0f, 0x5e, 0xc8, 0xf2, 0x0f, 0x59, 0x0d};
    static const unsigned char kMovsdXmm6[] = {0xf2, 0x0f, 0x10, 0x35};
    static const unsigned char kMulsdXmm15Xmm6[] = {0xf2, 0x44, 0x0f, 0x59, 0xfe};
    const unsigned char* gmd = base + kModifiedDelta;
    const unsigned char* upd = base + kUpdate;

    if (gmd[0] == 0xe9 || gmd[0] == 0xeb || (gmd[0] == 0xff && gmd[1] == 0x25) || (gmd[0] == 0x48 && gmd[1] == 0xb8)) {
        r.why = "getModifiedDelta starts with a jump (another mod replaced it)";
        return r;
    }
    const uintptr_t aQ = findRipTarget(gmd, {kMulsdXmm7, sizeof kMulsdXmm7, nullptr, 0, 0x20, 0x70});
    const uintptr_t a4 = findRipTarget(upd, {kDivMulXmm1, sizeof kDivMulXmm1, nullptr, 0, 0x180, 0x300});
    const uintptr_t a60 = findRipTarget(upd, {kMovsdXmm6, sizeof kMovsdXmm6, kMulsdXmm15Xmm6, sizeof kMulsdXmm15Xmm6, 0x100, 0x200});
    if (!aQ || !a4 || !a60) {
        r.why = std::string("the instructions it reads are not where 22091 has them (") + (aQ ? "" : "getModifiedDelta ") + (a4 ? "" : "update's sub-step count ") + (a60 ? "" : "update's frame rate") + ")";
        return r;
    }
    r.quantum = readDouble(aQ);
    r.stepsPerFrameBase = readDouble(a4);
    r.frameHz = readDouble(a60);
    r.fourShared = (a4 - (uintptr_t)base) == kSharedFour;
    const double fromUpdate = r.frameHz * r.stepsPerFrameBase;
    const double fromDelta = r.quantum > 0.0 ? 1.0 / r.quantum : 0.0;
    const double w = std::round(fromUpdate);
    if (!(std::fabs(fromUpdate - w) < 1e-6) || w < 30.0 || w > 100000.0) {
        r.why = "update's step rate (" + std::to_string(fromUpdate) + " a second) is not a whole number of steps";
        return r;
    }
    r.read = true;
    r.tps = (int)w;
    r.consistent = std::fabs(fromDelta - w) < 1e-6 * w;
#else
    (void)base;
#endif
    return r;
}

inline std::string describe(const Reading& r) {
    char b[640];
    if (!r.read && r.why.empty()) return {};
    if (!r.read) {
        std::snprintf(b, sizeof b, "tickrate: not read (%s): the project's %d steps a second is assumed. NOT VERIFIED: if another mod changed the game's tick rate, solving is not guaranteed", r.why.c_str(), kDefaultTicksPerSecond);
        return b;
    }
    if (r.tps == kDefaultTicksPerSecond && r.consistent && r.frameHz == 60.0 && r.stepsPerFrameBase == 4.0) return {};
    std::string s;
    std::snprintf(b, sizeof b, "tickrate: the game steps its physics %d times a second (update: %g x %g), not %d", r.tps, r.frameHz, r.stepsPerFrameBase, kDefaultTicksPerSecond);
    s = b;
    if (!r.consistent) {
        std::snprintf(b, sizeof b, "; getModifiedDelta rounds to 1/%g s steps, which does not agree: the two literals are inconsistent", 1.0 / r.quantum);
        s += b;
    }
    if (r.fourShared && r.stepsPerFrameBase != 4.0)
        s += "; the 4.0 was rewritten where it is, and slopes and the other physics that read the same 4.0 changed with it, not only the rate";
    s += ". NOT VERIFIED: the model's per-tick values were measured at 240 and solving is not guaranteed";
    return s;
}

inline std::string refresh() {
    const Reading r = readGameAt(reinterpret_cast<const unsigned char*>(geode::base::get()));
    set(r.read ? r.tps : kDefaultTicksPerSecond);
    g_note = describe(r);
    g_verified = g_note.empty();
    return g_note;
}

}
