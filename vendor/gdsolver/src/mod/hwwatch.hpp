
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#if defined(GEODE_IS_WINDOWS) || defined(_WIN32)
#include <Windows.h>
#endif

namespace hwwatch {

inline long long g_off = 0;
inline long long g_from = 0;
inline long long g_to = 0;
inline bool g_anyModule = false;
inline long long g_depth = 128;
inline long long g_absRva = 0;
inline long long g_uid = 0;
inline void* g_uidObj = nullptr; inline void* g_uidLayer = nullptr;
inline long long g_deref = 0;

#if defined(GEODE_IS_WINDOWS) || defined(_WIN32)
struct Row { long long tick; uintptr_t rip; uintptr_t st[6]; unsigned val, prev; };
inline constexpr int kMaxRows = 4096;
inline Row g_rows[kMaxRows];
inline std::atomic<int> g_n{0};
inline int g_written = 0;
inline std::atomic<long long> g_tickNow{0};
inline uintptr_t g_addr = 0, g_base = 0, g_codeLo = 0, g_codeHi = 0;
inline unsigned g_last = 0;
inline HANDLE g_mainThread = nullptr;
inline PVOID g_veh = nullptr;
inline std::ofstream g_file;

inline LONG CALLBACK handler(PEXCEPTION_POINTERS ep) {
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* c = ep->ContextRecord;
    if (!(c->Dr6 & 1) || g_addr == 0) return EXCEPTION_CONTINUE_SEARCH;
    unsigned cur = 0;
    __try { cur = *reinterpret_cast<const unsigned*>(g_addr); } __except (EXCEPTION_EXECUTE_HANDLER) { cur = 0; }
    if (cur == g_last) { c->Dr6 = 0; return EXCEPTION_CONTINUE_EXECUTION; }
    const unsigned prevVal = g_last;
    g_last = cur;
    const int i = g_n.fetch_add(1);
    if (i < kMaxRows) {
        Row& r = g_rows[i];
        r.tick = g_tickNow.load();
        r.rip = (uintptr_t)c->Rip;
        for (auto& s : r.st) s = 0;
        __try {
            const uintptr_t* sp = reinterpret_cast<const uintptr_t*>(c->Rsp);
            int k = 0;
            for (int j = 0; j < (int)g_depth && k < 6; ++j) {
                if (sp[j] >= g_codeLo && sp[j] < g_codeHi) { r.st[k++] = sp[j]; continue; }
                if (g_anyModule && sp[j] > 0x10000) {
                    MEMORY_BASIC_INFORMATION mbi;
                    if (VirtualQuery(reinterpret_cast<LPCVOID>(sp[j]), &mbi, sizeof(mbi)) == sizeof(mbi) && mbi.State == MEM_COMMIT && (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) r.st[k++] = sp[j];
                }
            }
            r.val = cur;
            r.prev = prevVal;
        } __except (EXCEPTION_EXECUTE_HANDLER) { r.val = cur; r.prev = prevVal; }
    }
    c->Dr6 = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

struct DrArgs { HANDLE th; uintptr_t addr; bool ok; };

inline bool applyDr(uintptr_t addr) {
    if (!g_mainThread) return false;
    DrArgs args{g_mainThread, addr, false};
    HANDLE h = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* a = static_cast<DrArgs*>(p);
        if (SuspendThread(a->th) == (DWORD)-1) return 1;
        CONTEXT c{};
        c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        if (GetThreadContext(a->th, &c)) {
            if (a->addr) {
                c.Dr0 = a->addr;
                c.Dr7 = (c.Dr7 & ~((3ull << 16) | (3ull << 18))) | 1ull | (1ull << 16) | (3ull << 18);
            } else {
                c.Dr7 &= ~1ull;
                c.Dr0 = 0;
            }
            c.Dr6 = 0;
            a->ok = SetThreadContext(a->th, &c) != 0;
        }
        ResumeThread(a->th);
        return 0;
    }, &args, 0, nullptr);
    if (!h) return false;
    WaitForSingleObject(h, 3000);
    CloseHandle(h);
    return args.ok;
}

inline void flushRows(const std::string& dir) {
    const int n = std::min(g_n.load(), kMaxRows);
    if (g_written >= n) return;
    if (!g_file.is_open()) {
        g_file.open(dir + "/hwwatch.csv", std::ios::trunc);
        g_file << "tick,rip,st0,st1,st2,st3,st4,st5,value_now,value_before\n";
    }
    char b[480];
    for (; g_written < n; ++g_written) {
        const Row& r = g_rows[g_written];
        int m = snprintf(b, sizeof(b), "%lld,%llx", r.tick, (unsigned long long)(r.rip - g_base));
        for (auto s : r.st) {
            if (!s) { m += snprintf(b + m, sizeof(b) - (size_t)m, ",0"); continue; }
            if (s >= g_codeLo && s < g_codeHi) { m += snprintf(b + m, sizeof(b) - (size_t)m, ",%llx", (unsigned long long)(s - g_base)); continue; }
            HMODULE hm = nullptr; char nm[80] = "?";
            if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(s), &hm) && hm) { GetModuleFileNameA(hm, nm, sizeof(nm)); const char* sl = strrchr(nm, '\\'); memmove(nm, sl ? sl + 1 : nm, strlen(sl ? sl + 1 : nm) + 1); }
            m += snprintf(b + m, sizeof(b) - (size_t)m, ",%s+%llx", nm, (unsigned long long)(s - reinterpret_cast<uintptr_t>(hm)));
        }
        m += snprintf(b + m, sizeof(b) - (size_t)m, ",%08x,%08x\n", r.val, r.prev);
        g_file.write(b, m);
    }
    g_file.flush();
}

inline void disarmDr() {
    if (g_addr) {
        applyDr(0);
        g_addr = 0;
    }
}

inline long long readQword(uintptr_t a) { long long v = -2; __try { v = *reinterpret_cast<const long long*>(a); } __except (EXCEPTION_EXECUTE_HANDLER) { v = -2; } return v; }
inline void logStart(const std::string& dir, long long attempt, long long t) {
    const long long v = readQword(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + (uintptr_t)g_absRva);
    std::ofstream sf(dir + "/hwabs_start.txt", std::ios::app);
    sf << attempt << "," << t << "," << std::hex << v << std::dec << "\n";
}

inline void tick(void* player, long long t, const std::string& dir) {
    if ((g_off == 0 && g_absRva == 0) || !player) return;
    g_tickNow = t;
    if (g_absRva) {
        static long long prevT = -1, attempt = 0;
        if (t < prevT || prevT < 0) {
            ++attempt;
            logStart(dir, attempt, t);
        }
        prevT = t;
    }
    if (t < g_from) return;
    if (g_to > 0 && t > g_to) { disarmDr(); return; }
    uintptr_t base0 = reinterpret_cast<uintptr_t>(player);
    if (g_uid > 0) { if (!g_uidObj) return; base0 = reinterpret_cast<uintptr_t>(g_uidObj); }
    if (g_deref) {
        __try { base0 = *reinterpret_cast<const uintptr_t*>(base0 + (uintptr_t)g_deref); } __except (EXCEPTION_EXECUTE_HANDLER) { base0 = 0; }
        if (!base0) return;
    }
    const uintptr_t want = g_absRva ? reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + (uintptr_t)g_absRva : base0 + (uintptr_t)g_off;
    if (want != g_addr) {
        if (!g_mainThread) g_mainThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, GetCurrentThreadId());
        if (!g_base) {
            g_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(g_base + dos->e_lfanew);
            g_codeLo = g_base + nt->OptionalHeader.BaseOfCode;
            g_codeHi = g_codeLo + nt->OptionalHeader.SizeOfCode;
        }
        if (!g_veh) g_veh = AddVectoredExceptionHandler(1, handler);
        g_addr = want;
        __try { g_last = *reinterpret_cast<const unsigned*>(want); } __except (EXCEPTION_EXECUTE_HANDLER) { g_last = 0; }
        applyDr(want);
    }
    flushRows(dir);
}

inline void disarm(const std::string& dir) {
    if (g_addr) {
        applyDr(0);
        g_addr = 0;
    }
    flushRows(dir);
    if (g_file.is_open()) g_file.close();
    g_written = 0;
    g_n = 0;
}
#else
inline void tick(void*, long long, const std::string&) {}
inline void disarm(const std::string&) {}
#endif

}
