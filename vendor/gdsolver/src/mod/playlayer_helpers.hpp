#pragma once

#include "mod/render_trace.hpp"

using namespace p1;

inline uintptr_t g_visAvRip = 0, g_visAvRead = 0, g_visAvRet = 0;
#ifdef GEODE_IS_WINDOWS
inline int visAvNote(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord) {
        const uintptr_t base = (uintptr_t)GetModuleHandleW(nullptr);
        auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
        auto rel = [&](uintptr_t a) {
            return (a >= base && a - base < nt->OptionalHeader.SizeOfImage) ? a - base : a;
        };
        g_visAvRip = rel((uintptr_t)ep->ExceptionRecord->ExceptionAddress);
        g_visAvRead = ep->ExceptionRecord->NumberParameters >= 2
                          ? (uintptr_t)ep->ExceptionRecord->ExceptionInformation[1] : 0;

        g_visAvRet = 0;
        if (ep->ContextRecord) {
            __try {
                g_visAvRet = rel(*(uintptr_t*)ep->ContextRecord->Rsp);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif
inline void logVisibilityCrashSwallowed() {
    static int s_count = 0;
    ++g_visAVs;

    if (++s_count <= 5) {
        log::warn("updateVisibility access violation swallowed ({}), frame skipped", s_count);
        char b[160];
        snprintf(b, sizeof(b), "visav: n=%d t=%lld rip=GeometryDash.exe+0x%llx read=0x%llx "
                 "ret=GeometryDash.exe+0x%llx",
                 s_count, (long long)g_tick, (unsigned long long)g_visAvRip,
                 (unsigned long long)g_visAvRead, (unsigned long long)g_visAvRet);
        writeResult(b);
    }
}

struct PlayTimeRecord209 {
    static constexpr std::size_t kOff[5] = {0x6b0, 0x738, 0x73c, 0x740, 0x744};
    int v[5] = {0, 0, 0, 0, 0};
    GJGameLevel* level = nullptr;

    void take(GJBaseGameLayer* layer) {
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
        level = nullptr;
        if (!layer || !layer->m_level) return;
        if (reinterpret_cast<const char*>(&layer->m_level) - reinterpret_cast<const char*>(layer) != 0x878) return;
        level = layer->m_level;
        auto* p = reinterpret_cast<const unsigned char*>(level);
        for (int i = 0; i < 5; ++i) v[i] = *reinterpret_cast<const int*>(p + kOff[i]);
#elif GEODE_COMP_GD_VERSION >= 22090

        level = nullptr;
        if (!layer || !layer->m_level) return;
        level = layer->m_level;
        v[0] = level->m_deathTrackerFormatVersion; v[1] = level->m_firstPlayedUnix; v[2] = level->m_lastExitedUnix; v[3] = level->m_sessionPlayTime; v[4] = level->m_totalPlayTime;
#else
        (void)layer;
#endif
    }

    bool putBack() {
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
        if (!level) return false;
        bool moved = false;
        auto* p = reinterpret_cast<unsigned char*>(level);
        for (int i = 0; i < 5; ++i) {
            auto& x = *reinterpret_cast<int*>(p + kOff[i]);
            if (x != v[i]) { x = v[i]; moved = true; }
        }
        return moved;
#elif GEODE_COMP_GD_VERSION >= 22090
        if (!level) return false;
        bool moved = false;
        auto put = [&](int& x, int w) { if (x != w) { x = w; moved = true; } };
        put(level->m_deathTrackerFormatVersion, v[0]); put(level->m_firstPlayedUnix, v[1]); put(level->m_lastExitedUnix, v[2]); put(level->m_sessionPlayTime, v[3]); put(level->m_totalPlayTime, v[4]);
        return moved;
#else
        return false;
#endif
    }
};

struct NoRecordGuard {
    GJBaseGameLayer* layer;
    bool saved;
    PlayTimeRecord209 time;
    explicit NoRecordGuard(GJBaseGameLayer* l)
        : layer(progressBlockActive() ? l : nullptr), saved(l && l->m_isTestMode) {
        if (layer) {
            layer->m_isTestMode = true;
            time.take(layer);
            static int s_said = 0;
            if (g_botAttempt && !g_started && ++s_said <= 10) writeResult("held attempt: GD's record block is skipped (test mode raised around the original)");
        }
    }
    ~NoRecordGuard() {
        if (layer) {
            layer->m_isTestMode = saved;
            if (time.putBack()) ++g_progressRestores;
        }
    }
    NoRecordGuard(const NoRecordGuard&) = delete;
    NoRecordGuard& operator=(const NoRecordGuard&) = delete;
};

inline void noteCkpt(const char* what, PlayerObject* p, void* obj, long long solved) {
    char cb[256];
    snprintf(cb, sizeof(cb),
        "ckpt: %-6s tick=%lld solved=%lld x=%.2f obj=%p try=%d timeout=%d "
        "lastCkptT=%.6f totalT=%.6f",
        what, (long long)g_tick, solved,
        p ? p->getPositionX() : -1.f, obj,
        p ? (p->m_shouldTryPlacingCheckpoint ? 1 : 0) : -1,
        p ? (p->m_checkpointTimeout ? 1 : 0) : -1,
        p ? p->m_lastCheckpointTime : -1.0,
        p ? p->m_totalTime : -1.0);
    writeResult(cb);
}

inline bool visibilityPassOff() {
    if (g_started && !g_sessionOver && g_cfg.fastdt > 0 && g_cfg.skipRender && !g_realtimeOverride)
        return true;
    if (g_endzoneBurn) return true;
    if (itermap::g_seekBlindNow) return true;
    return g_secRenderWas >= 0;
}
