#pragma once

#include <Geode/Geode.hpp>
#include <cmath>
#include <string>

namespace windowguard {

inline cocos2d::CCSize g_launch{0.f, 0.f};

inline void noteLaunch() {
    if (auto* v = cocos2d::CCEGLView::sharedOpenGLView()) g_launch = v->getFrameSize();
}

template <class Write>
inline bool enforce(const char* where, bool say, Write&& write) {
    auto* v = cocos2d::CCEGLView::sharedOpenGLView();
    if (!v || g_launch.width <= 0.f || g_launch.height <= 0.f) {
        if (say) write("window: " + std::string(where) + " no launch size recorded");
        return false;
    }
    const cocos2d::CCSize now = v->getFrameSize();
    if (std::fabs(now.width - g_launch.width) < 0.5f && std::fabs(now.height - g_launch.height) < 0.5f) {
        if (say)
            write("window: " + std::string(where) + " " + std::to_string((int)now.width) + "x"
                  + std::to_string((int)now.height) + " (the launch size)");
        return false;
    }
#ifdef GEODE_IS_WINDOWS
    v->resizeWindow((int)std::lround(g_launch.width), (int)std::lround(g_launch.height));
    v->centerWindow();
#endif
    const cocos2d::CCSize after = v->getFrameSize();
    write("window: " + std::string(where) + " found " + std::to_string((int)now.width) + "x"
          + std::to_string((int)now.height) + ", put back to " + std::to_string((int)g_launch.width) + "x"
          + std::to_string((int)g_launch.height) + " (now " + std::to_string((int)after.width) + "x"
          + std::to_string((int)after.height) + ")");
    return true;
}

}
