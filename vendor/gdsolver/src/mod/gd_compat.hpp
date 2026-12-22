#pragma once

#include <Geode/Geode.hpp>

#include <string>

#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
#include <Windows.h>
#endif

namespace gdcompat {

inline std::string compressLevelString(std::string const& raw) {
#if GEODE_COMP_GD_VERSION >= 22090
    return cocos2d::ZipUtils::compressString(raw, false, -1, 0);
#else
    return cocos2d::ZipUtils::compressString(raw, false, 0);
#endif
}

inline std::string rawLevelString(std::string s) {
    const size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    s = s.substr(b);
    if (s.find(';') != std::string::npos) return s;
    std::string d(cocos2d::ZipUtils::decompressString(s, false, 0));
    return d.empty() ? s : d;
}

inline void exitGame() {
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
    ::TerminateProcess(::GetCurrentProcess(), 0);
#else
    geode::utils::game::exit(false);
#endif
}

}
