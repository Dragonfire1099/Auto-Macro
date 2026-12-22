#pragma once

#include "mod/exe_guard.hpp"
#include "mod/gd_offsets.hpp"

namespace p1 {
namespace sliceuid {

#if !defined(GEODE_IS_WINDOWS)

inline int g_androidState = 0;
inline void androidOff() { g_androidState = -1; }
inline bool androidCodeOk() {
    int& state = g_androidState;
    if (state) return state > 0;
    static const std::uint32_t kAssign[7] = {0xf0006ec2, 0xb9401841, 0xb9039401, 0x11000423, 0xb9003401, 0xb9001843, 0xd65f03c0};
    static const std::uint32_t kReset[4] = {0xf0006ec0, 0x52800141, 0xb9001801, 0xd65f03c0};
    static const std::uint32_t kOfv[4] = {0xa9a87bfd, 0x910003fd, 0x6d0627e8, 0xa90573fb};
    auto same = [](std::size_t rva, const std::uint32_t* w, int n) {
        const auto* p = reinterpret_cast<const std::uint32_t*>(geode::base::get() + rva);
        for (int i = 0; i < n; ++i) if (p[i] != w[i]) return false;
        return true;
    };
    bool ok = same(gdoff::kAndAssignUniqueIdRva, kAssign, 7) && same(gdoff::kAndResetMidRva, kReset, 4) && same(gdoff::kAndObjectFromVectorRva, kOfv, 4);
    state = ok ? 1 : -1;
    if (!ok) geode::log::warn("slicedrop: the code at GameObject::assignUniqueID / resetMID / objectFromVector is not the 2.2091 libcocos2dcpp.so the uid counter and the seed were found in, so slicedrop is off (the slice keeps its placeholders)");
    return ok;
}
#endif

inline int* counter() {
    if (gdoff::kGlobalUidCounter == 0) return nullptr;
#if defined(GEODE_IS_WINDOWS)
    if (!gdsolver::exeguard::allowed()) return nullptr;
#else
    if (!androidCodeOk()) return nullptr;
#endif
    return reinterpret_cast<int*>(geode::base::get() + gdoff::kGlobalUidCounter);
}

inline std::uint32_t* seed() {
    if (gdoff::kGlobalObjSeed == 0) return nullptr;
#if defined(GEODE_IS_WINDOWS)
    if (!gdsolver::exeguard::allowed()) return nullptr;
#else
    if (!androidCodeOk()) return nullptr;
#endif
    return reinterpret_cast<std::uint32_t*>(geode::base::get() + gdoff::kGlobalObjSeed);
}
inline std::uint32_t seedStep(std::uint32_t s) { return s * 0x343fdu + 0x269ec3u; }

inline int companionOfUid(GameObject* o) {
    return *reinterpret_cast<int*>(reinterpret_cast<char*>(o) + 0x34);
}

inline bool plausible(int value, int maxUid) {
    return value > maxUid && value - maxUid <= 64;
}

}
}
