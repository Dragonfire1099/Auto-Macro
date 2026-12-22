#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>
#include <string>

#ifndef GDSOLVER_EXE_GUARD
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
#define GDSOLVER_EXE_GUARD 1
#else
#define GDSOLVER_EXE_GUARD 0
#endif
#endif
#if GDSOLVER_EXE_GUARD && GEODE_COMP_GD_VERSION < 22090
#error "GDSOLVER_EXE_GUARD lists executables of GD 2.209 only; build for 2.209 or leave the guard off"
#endif

namespace gdsolver::exeguard {

struct Build {
    std::uint32_t exe, cocos, extensions;
    const char* name;
};

#if GEODE_COMP_GD_VERSION >= 22091
inline constexpr Build kBuilds[] = {
    {0x6ad2d987u, 0x6ad2d6fcu, 0x6ad2d956u, "2.209, Steam build 26002420 (exe 4EEE06D5, 2026-10-17)"},
};
#else
inline constexpr Build kBuilds[] = {
    {0x6ace3633u, 0x6acbff38u, 0x6acbefc5u, "2.209, Steam build 25909607 (exe 524265B3, 2026-10-13)"},
};
#endif

struct Verdict {
    bool guarded = false;
    bool match = true;
    std::uint32_t exe = 0, cocos = 0, extensions = 0;
};

const Verdict& verdict();

inline bool allowed() { return !verdict().guarded || verdict().match; }

std::string message();

std::string notice();

template <class Self>
void onModify(Self& self) {
    if (allowed()) return;
    for (auto& entry : self.m_hooks) entry.second->setAutoEnable(false);
}

}

#define GDSOLVER_HOOK_GUARD() \
    static void onModify(auto& self) { ::gdsolver::exeguard::onModify(self); }
