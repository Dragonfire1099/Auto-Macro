#pragma once

#include <charconv>
#include <chrono>
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <xmmintrin.h>
#endif
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <vector>

namespace grouptrace {

inline size_t formatRow(char (&b)[160], long long t, int uid, float cx, float cy, float w, float h, int on,
                        float rot, bool env) {
#ifdef _MSC_VER

    {
        char* p = b;
        char* const last = b + sizeof(b) - 1;
        bool ok = true;
        auto num = [&](auto v) {
            const auto r = std::to_chars(p, last, v);
            if (r.ec == std::errc()) p = r.ptr; else ok = false;
        };
        auto fix = [&](float v) {
            const auto r = std::to_chars(p, last, v, std::chars_format::fixed, 3);
            if (r.ec == std::errc()) p = r.ptr; else ok = false;
        };
        auto put = [&](char c) {
            if (p < last) *p++ = c; else ok = false;
        };
        num(t); put(',');
        num(uid); put(',');
        fix(cx); put(',');
        fix(cy); put(',');
        fix(w); put(',');
        fix(h); put(',');
        num(on); put(',');
        fix(rot);
        if (env) { put(','); put('1'); }
        put('\n');
        if (ok) return (size_t)(p - b);
    }
#endif
    if (env)
        snprintf(b, sizeof(b), "%lld,%d,%.3f,%.3f,%.3f,%.3f,%d,%.3f,1\n", t, uid, cx, cy, w, h, on, rot);
    else
        snprintf(b, sizeof(b), "%lld,%d,%.3f,%.3f,%.3f,%.3f,%d,%.3f\n", t, uid, cx, cy, w, h, on, rot);
    return std::strlen(b);
}

inline long long g_tickNanos = 0, g_tickCalls = 0;

inline unsigned long long g_tickCycles = 0;
inline unsigned long long threadCycles() {
#ifdef GEODE_IS_WINDOWS
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return (unsigned long long)c;
#else
    return 0;
#endif
}

inline unsigned long long fileFnv(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return 0;
    unsigned long long h = 1469598103934665603ULL;
    std::vector<char> buf(1 << 20);
    while (f.read(buf.data(), (std::streamsize)buf.size()) || f.gcount()) {
        const std::streamsize got = f.gcount();
        for (std::streamsize i = 0; i < got; ++i) {
            h ^= (unsigned char)buf[(size_t)i];
            h *= 1099511628211ULL;
        }
    }
    return h;
}

inline bool g_on = false;
inline long long g_stride = 1;

inline bool g_all = false;

inline int g_smart = 4;

inline bool g_bootGate = true;
inline int g_nonQuiet = 0;
inline int g_areaMovers = 0;
inline int g_rotGameplay = 0;

inline bool g_quietScan = true;
inline bool g_quietPremise = false;
inline bool g_quietBase = false;
inline std::vector<uint32_t> g_activeIdx;
inline int g_premiseBreaks = 0;
struct Tracked {
    GameObject* obj = nullptr;
    int uid = -1;

    float cx = 0, cy = 0, w = 0, h = 0;

    float rot = 0;
    int on = -1;

    int env = 0;
    bool emitted = false;

    bool smartOnly = false;

    bool smartQuiet = false;

    float wx = 0, wy = 0, wrot = 0, ww = 0, wh = 0;
    int won = -1;
    bool wValid = false;

    float wlx = 0, wly = 0;
    int wstamp = 0;

    float wsx = 0, wsy = 0, wrx = 0, wry = 0, sox = 0, soy = 0;
    bool wsValid = false, soValid = false;

    float pcx = 0, pcy = 0, pw = 0, ph = 0, prot = 0;
    bool pvalid = false;
};

inline std::vector<Tracked> g_objs;

inline bool g_wtOn = false;

inline bool g_wtLast = false;

inline GJBaseGameLayer* g_owner = nullptr;

#ifdef GEODE_IS_WINDOWS
inline constexpr const char* kHeader = "tick,uid,cx,cy,w,h,on,rot\r\n";
#else
inline constexpr const char* kHeader = "tick,uid,cx,cy,w,h,on,rot\n";
#endif

inline size_t endRow(char (&b)[160], size_t n) {
#ifdef GEODE_IS_WINDOWS
    if (n > 0 && n < sizeof(b) && b[n - 1] == '\n') { b[n - 1] = '\r'; b[n] = '\n'; ++n; }
#endif
    return n;
}

class RowFile {
public:
    RowFile() : buf_(kBuf) {}
    ~RowFile() { close(); }
    RowFile(const RowFile&) = delete;
    RowFile& operator=(const RowFile&) = delete;
    bool is_open() const { return f_.is_open(); }
    void open(const std::string& path, std::ios::openmode mode) {
        f_.open(path, mode | std::ios::binary);
        n_ = 0;
    }
    void close() {
        if (f_.is_open()) { drain(); f_.close(); }
        n_ = 0;
    }
    void flush() {
        if (f_.is_open()) { drain(); f_.flush(); }
    }
    long long tellp() {
        drain();
        return (long long)f_.tellp();
    }
    void seekp(std::streamoff off, std::ios::seekdir dir) {
        drain();
        f_.seekp(off, dir);
    }
    void write(const char* p, size_t n) {
        if (n == 0 || !f_.is_open()) return;
        if (n_ + n > buf_.size()) drain();
        if (n >= buf_.size()) { f_.write(p, (std::streamsize)n); return; }
        std::memcpy(buf_.data() + n_, p, n);
        n_ += n;
    }
    void write(const std::string& s) { write(s.data(), s.size()); }
    void write(const char* s) { write(s, std::strlen(s)); }

private:
    void drain() {
        if (n_) { f_.write(buf_.data(), (std::streamsize)n_); n_ = 0; }
    }
    static constexpr size_t kBuf = 1u << 20;
    std::ofstream f_;
    std::vector<char> buf_;
    size_t n_ = 0;
};
inline RowFile g_out;
inline RowFile g_wt;

inline bool g_wsOn = false;
inline RowFile g_ws;

inline bool g_soOn = false;
inline RowFile g_so;

inline bool g_hold = false;
inline long long g_rows = 0;
inline long long g_lastTick = -1;

struct Roll {
    long long rows = 0;
    long long depth = -1;
};

inline Roll g_lastRoll;

constexpr float kEps = 0.05f;

inline bool smallMove(float d) { const float eps = g_cfg.gtEps; return eps > 0.0f ? d < eps : d == 0.0f; }

inline void reset() {
    g_objs.clear();
    g_nonQuiet = 0; g_areaMovers = 0; g_rotGameplay = 0;
    g_quietScan = true; g_quietPremise = false; g_quietBase = false; g_activeIdx.clear(); g_premiseBreaks = 0;
    areaenv::clear();
    g_owner = nullptr;
    g_rows = 0;
    g_lastTick = -1;

    g_lastRoll = Roll{};
    if (g_out.is_open()) g_out.close();
    if (g_wt.is_open()) g_wt.close();
    if (g_ws.is_open()) g_ws.close();
    if (g_so.is_open()) g_so.close();
}

inline bool owns(GJBaseGameLayer* l) { return l && g_owner == l; }

inline void build(GJBaseGameLayer* l) {
    reset();
    areaenv::resetTallies();
    if (!g_on || !l || !l->m_objects) return;
    g_owner = l;
    std::set<int> exitGroups;
    if (g_smart) {
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj) continue;
            const int oid = (int)obj->m_objectID;
            if (oid != 3022 && oid != 3027 && oid != 2902) continue;
            auto* e = static_cast<EffectGameObject*>(obj);
            if (e->m_targetGroupID > 0) exitGroups.insert(e->m_targetGroupID);
        }
    }
    std::ofstream smartOut;
    if (g_smart) { smartOut.open(std::string(DATA_DIR) + "/smart_tracked.txt", std::ios::trunc); smartOut << "uid\trule\n"; }
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj) continue;
        { const int oid = (int)obj->m_objectID; if ((oid >= 3006 && oid <= 3008) || (oid >= 3011 && oid <= 3013)) ++g_areaMovers; else if (oid == 2900) ++g_rotGameplay; }
        const int t7 = (int)obj->m_objectType;

        if ((t7 == 22 || t7 == 31) && !g_cfg.coinMode && !g_cfg.coinRoute)
            continue;
        int smartRule = 0;
        if (g_smart && !g_all) {
            if (g_smart >= 2 && t7 != 7 && t7 != 20 && obj->m_groupCount <= 0) smartRule = 1;
            else if (t7 == 7 && obj->m_groupCount > 0 && obj->m_groups) { for (int gi = 0; gi < obj->m_groupCount && gi < 10; ++gi) if (exitGroups.count((int)(*obj->m_groups)[gi])) { smartRule = 2; break; } }
            else if (t7 == 20 && static_cast<EffectGameObject*>(obj)->m_isTouchTriggered) smartRule = 3;
        }
        if (!g_all && smartRule == 0) {
            if (obj->m_groupCount <= 0) continue;

            if (t7 == 7) continue;
        }

        if (t7 == 20 && smartRule != 3 && !g_all) {
            const int oid = (int)obj->m_objectID;
            const bool wanted = oid == 200 || oid == 201 || oid == 202
                                || oid == 203 || oid == 1334 || oid == 2900;
            if (!wanted) continue;
        }
        if (smartRule && smartOut.is_open()) smartOut << obj->m_uniqueID << "\t" << smartRule << "\n";
        Tracked t;
        t.obj = obj;
        if (smartRule) {
            const bool wanted20 = t7 == 20 && ((int)obj->m_objectID == 200 || (int)obj->m_objectID == 201 || (int)obj->m_objectID == 202 || (int)obj->m_objectID == 203 || (int)obj->m_objectID == 1334 || (int)obj->m_objectID == 2900);
            const bool normal = obj->m_groupCount > 0 && t7 != 7 && (t7 != 20 || wanted20);
            t.smartOnly = !normal && !(g_smart >= 3 && smartRule == 1);
            t.smartQuiet = !normal && g_smart == 4 && smartRule == 1;
        }
        t.uid = obj->m_uniqueID;
        if (!t.smartQuiet && !t.smartOnly) ++g_nonQuiet;
        g_objs.push_back(t);
    }
    g_out.open(std::string(DATA_DIR) + "/grouptrace.txt", std::ios::trunc);
    g_out.write(kHeader);
    g_quietPremise = g_areaMovers == 0 && g_rotGameplay == 0;
    g_quietScan = !g_quietPremise || g_wtOn || g_wsOn || g_soOn || g_all || g_cfg.gtQuietAudit;
    for (size_t oi = 0; oi < g_objs.size(); ++oi) if (!g_objs[oi].smartQuiet) g_activeIdx.push_back((uint32_t)oi);
    log::info("grouptrace: tracking {} grouped objects ({} not smartQuiet, {} area movers, {} rotate gameplay; the smartQuiet ones are {})", g_objs.size(), g_nonQuiet, g_areaMovers, g_rotGameplay,
              g_quietScan ? "scanned every tick" : "read once, at the baseline tick");
}

inline void commitWtrace() {
    if (!g_wtOn || !g_wt.is_open()) return;
    g_wt.flush();
    const std::string cur = std::string(DATA_DIR) + "/wtrace.csv";
    const std::string last = std::string(DATA_DIR) + "/wtrace_last.csv";
    const std::string tmp = last + ".tmp";
    {
        std::ifstream src(cur, std::ios::binary);
        std::ofstream dst(tmp, std::ios::binary | std::ios::trunc);
        if (!src || !dst) { std::error_code ec0; std::filesystem::remove(tmp, ec0); return; }
        dst << src.rdbuf();
        dst.flush();
    }
    std::error_code ec;
    std::filesystem::rename(tmp, last, ec);
    if (ec) { std::filesystem::remove(tmp, ec); log::warn("grouptrace: wtrace_last.csv could not be written ({})", ec.message()); }
}

inline void commitSide(RowFile& rf, const char* cur, const char* last) {
    if (!rf.is_open()) return;
    rf.flush();
    const std::string c = std::string(DATA_DIR) + "/" + cur, l = std::string(DATA_DIR) + "/" + last, tmp = l + ".tmp";
    {
        std::ifstream src(c, std::ios::binary);
        std::ofstream dst(tmp, std::ios::binary | std::ios::trunc);
        if (!src || !dst) { std::error_code ec0; std::filesystem::remove(tmp, ec0); return; }
        dst << src.rdbuf();
        dst.flush();
    }
    std::error_code ec;
    std::filesystem::rename(tmp, l, ec);
    if (ec) { std::filesystem::remove(tmp, ec); log::warn("grouptrace: {} could not be written ({})", last, ec.message()); }
}
inline Roll roll(long long endTick = -1) {
    Roll r;

    if (!g_on || g_objs.empty()) { g_lastRoll = r; return r; }
    for (auto& t : g_objs) { t.emitted = false; t.pvalid = false; }
    g_quietBase = false;
    commitWtrace();
    if (g_wsOn) commitSide(g_ws, "wscale.csv", "wscale_last.csv");
    if (g_soOn) commitSide(g_so, "scaleoff.csv", "scaleoff_last.csv");
    if (g_out.is_open()) {
        g_out.close();
        const std::string cur = std::string(DATA_DIR) + "/grouptrace.txt";
        if (g_rows > 0) {

            const std::string last =
                std::string(DATA_DIR) + "/grouptrace_last.txt";
            const std::string tmp = last + ".tmp";

            if (endTick >= 0) {
                std::ofstream app(cur, std::ios::binary | std::ios::app);
                app << "end," << endTick << "\n";
            }

            unsigned long long checkSig = 0;
            if (g_cfg.gtRollCheck) checkSig = fileFnv(cur);
            std::error_code ec;
            std::filesystem::rename(cur, last, ec);
            if (ec) {
                static bool s_said = false;
                if (!s_said) {
                    s_said = true;
                    log::warn("grouptrace: renaming the recording onto grouptrace_last.txt failed ({}) "
                              "- copying it instead from now on when that happens", ec.message());
                }

                {
                    std::ifstream src(cur, std::ios::binary);
                    std::ofstream dst(tmp, std::ios::binary | std::ios::trunc);
                    dst << src.rdbuf();
                    dst.flush();
                }
                ec.clear();
                std::filesystem::rename(tmp, last, ec);
            }
            if (g_cfg.gtRollCheck && !ec) {
                const unsigned long long got = fileFnv(last);
                log::info("gtrollcheck: {} (copy {:016x} last {:016x})",
                          got == checkSig ? "same bytes" : "MISMATCH", checkSig, got);
            }
            if (ec) {

                std::filesystem::remove(tmp, ec);
                log::warn("grouptrace: rename failed, keeping the previous "
                          "grouptrace_last.txt");
            } else {
                r.rows = g_rows;
                r.depth = g_lastTick;
            }
        }
        g_out.open(cur, std::ios::trunc);
        g_out.write(kHeader);
    }
    g_rows = 0;
    g_lastTick = -1;
    g_lastRoll = r;
    return r;
}

inline void restart() {

    if (!g_on || g_objs.empty()) return;
    for (auto& t : g_objs) { t.emitted = false; t.pvalid = false; t.wValid = false; t.wsValid = false; t.soValid = false; }
    g_quietBase = false;
    if (g_ws.is_open()) {
        g_ws.close();
        g_ws.open(std::string(DATA_DIR) + "/wscale.csv", std::ios::trunc);
        g_ws.write("tick,uid,scaleX,scaleY,rotationX,rotationY\n");
    }
    if (g_so.is_open()) {
        g_so.close();
        g_so.open(std::string(DATA_DIR) + "/scaleoff.csv", std::ios::trunc);
        g_so.write("tick,uid,offx,offy\n");
    }
    if (g_out.is_open()) {
        g_out.close();
        g_out.open(std::string(DATA_DIR) + "/grouptrace.txt", std::ios::trunc);
        g_out.write(kHeader);
    }
    if (g_wtOn && g_wt.is_open()) {
        g_wt.close();
        g_wt.open(std::string(DATA_DIR) + "/wtrace.csv", std::ios::trunc);
        g_wt.write(g_wtLast ? "tick,uid,x,y,rot,on,w,h,lx,ly,stamp\n" : "tick,uid,x,y,rot,on,w,h\n");
    }
    g_rows = 0;
    g_lastTick = -1;
}

inline void snapshotInit() {
    if (!g_on || g_hold || g_objs.empty() || !g_out.is_open()) return;
    for (const auto& tr : g_objs) {
        if (!tr.obj || tr.smartOnly || tr.smartQuiet) continue;
        const int on = (tr.obj->m_isGroupDisabled || tr.obj->m_isGroupDisabledTemp) ? 0 : 1;
        char b[160];
        size_t n = (size_t)snprintf(b, sizeof(b), "init,%d,%d\n", tr.uid, on);
        n = endRow(b, n);
        g_out.write(b, n);
    }
}

inline constexpr size_t kPrefetchAhead = 6;
inline void prefetchObject(const void* o) {
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
    if (!o) return;
    const char* p = static_cast<const char*>(o);
    _mm_prefetch(p, _MM_HINT_T0);
    _mm_prefetch(p + 0x40, _MM_HINT_T0);
    _mm_prefetch(p + 0x28e, _MM_HINT_T0);
    _mm_prefetch(p + 0x358, _MM_HINT_T0);
    _mm_prefetch(p + 0x394, _MM_HINT_T0);
#else
    (void)o;
#endif
}

inline void tick(long long t) {
    if (!g_on || g_hold || g_objs.empty() || !g_out.is_open()) return;
    if (g_stride > 1 && (t % g_stride) != 0) return;
    struct TickTimer {
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        unsigned long long c0 = threadCycles();
        ~TickTimer() {
            g_tickNanos += std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - t0).count();
            g_tickCycles += threadCycles() - c0;
            ++g_tickCalls;
        }
    } timer;

    const bool scanAll = g_quietScan || !g_quietBase;
    if (!g_quietScan) g_quietBase = true;
    const size_t nObjs = scanAll ? g_objs.size() : g_activeIdx.size();
    for (size_t ki = 0; ki < nObjs; ++ki) {
        const size_t oi = scanAll ? ki : (size_t)g_activeIdx[ki];
        auto& tr = g_objs[oi];
        if (ki + kPrefetchAhead < nObjs) prefetchObject(g_objs[scanAll ? ki + kPrefetchAhead : (size_t)g_activeIdx[ki + kPrefetchAhead]].obj);
        if (!tr.obj) continue;
        auto r = tr.obj->getObjectRect();
        const float cx = r.origin.x + r.size.width * 0.5f;
        const float cy = r.origin.y + r.size.height * 0.5f;
        const float w = r.size.width, h = r.size.height;
        const float rot = tr.obj->getRotation();

        const int on = (tr.obj->m_isGroupDisabled
                        || tr.obj->m_isGroupDisabledTemp) ? 0 : 1;
        if (g_wtOn) {
            const float wx = tr.obj->m_positionX, wy = tr.obj->m_positionY;
            float wlx = 0, wly = 0;
            int wstamp = 0;
            if (g_wtLast) {
                const char* base = reinterpret_cast<const char*>(tr.obj);
                wlx = *reinterpret_cast<const float*>(base + gdoff::kObjLastPosition);
                wly = *reinterpret_cast<const float*>(base + gdoff::kObjLastPosition + sizeof(float));
                wstamp = *reinterpret_cast<const int*>(base + gdoff::kObjLastFrameStamp);
            }
            if (!tr.wValid || wx != tr.wx || wy != tr.wy || rot != tr.wrot || on != tr.won || w != tr.ww || h != tr.wh
                || (g_wtLast && (wlx != tr.wlx || wly != tr.wly || wstamp != tr.wstamp))) {
                if (!g_wt.is_open()) {
                    g_wt.open(std::string(DATA_DIR) + "/wtrace.csv", std::ios::trunc);
                    g_wt.write(g_wtLast ? "tick,uid,x,y,rot,on,w,h,lx,ly,stamp\n" : "tick,uid,x,y,rot,on,w,h\n");
                }
                char wb[220];
                int wn = snprintf(wb, sizeof(wb), "%lld,%d,%.9g,%.9g,%.9g,%d,%.9g,%.9g", t, tr.uid, (double)wx, (double)wy, (double)rot, on, (double)w, (double)h);
                if (g_wtLast) wn += snprintf(wb + wn, sizeof(wb) - (size_t)wn, ",%.9g,%.9g,%d", (double)wlx, (double)wly, wstamp);
                wb[wn++] = '\n';
                g_wt.write(wb, (size_t)wn);
                tr.wx = wx; tr.wy = wy; tr.wrot = rot; tr.won = on; tr.ww = w; tr.wh = h; tr.wValid = true;
                tr.wlx = wlx; tr.wly = wly; tr.wstamp = wstamp;
            }
        }
        if (g_wsOn) {
            const float sx = tr.obj->m_scaleX, sy = tr.obj->m_scaleY, rx = tr.obj->getRotationX(), ry = tr.obj->getRotationY();
            if (!tr.wsValid || sx != tr.wsx || sy != tr.wsy || rx != tr.wrx || ry != tr.wry) {
                if (!g_ws.is_open()) {
                    g_ws.open(std::string(DATA_DIR) + "/wscale.csv", std::ios::trunc);
                    g_ws.write("tick,uid,scaleX,scaleY,rotationX,rotationY\n");
                }
                char sb[200];
                const int sn = snprintf(sb, sizeof(sb), "%lld,%d,%.9g,%.9g,%.9g,%.9g\n", t, tr.uid, (double)sx, (double)sy, (double)rx, (double)ry);
                g_ws.write(sb, (size_t)sn);
                tr.wsx = sx; tr.wsy = sy; tr.wrx = rx; tr.wry = ry; tr.wsValid = true;
            }
        }
        if (g_soOn) {
            const float ox = tr.obj->m_scaleXOffset, oy = tr.obj->m_scaleYOffset;
            if (!tr.soValid || ox != tr.sox || oy != tr.soy) {
                if (!g_so.is_open()) {
                    g_so.open(std::string(DATA_DIR) + "/scaleoff.csv", std::ios::trunc);
                    g_so.write("tick,uid,offx,offy\n");
                }
                char ob[120];
                const int on2 = snprintf(ob, sizeof(ob), "%lld,%d,%.9g,%.9g\n", t, tr.uid, (double)ox, (double)oy);
                g_so.write(ob, (size_t)on2);
                tr.sox = ox; tr.soy = oy; tr.soValid = true;
            }
        }
        if (tr.smartOnly) continue;

        float ex = cx, ey = cy, ew = w, eh = h;
        const int env = areaenv::envelope(tr.obj, ex, ey, ew, eh) ? 1 : 0;

        const bool rest = tr.pvalid && ex == tr.pcx && ey == tr.pcy && ew == tr.pw && eh == tr.ph && rot == tr.prot;
        tr.pcx = ex; tr.pcy = ey; tr.pw = ew; tr.ph = eh; tr.prot = rot; tr.pvalid = true;
        const bool restRow = g_cfg.gtRestRow && rest && tr.emitted
            && (std::fabs(ex - tr.cx) >= 0.0005f || std::fabs(ey - tr.cy) >= 0.0005f
                || std::fabs(ew - tr.w) >= 0.0005f || std::fabs(eh - tr.h) >= 0.0005f
                || std::fabs(rot - tr.rot) >= 0.0005f);
        if (tr.smartQuiet && !tr.emitted) { tr.cx = ex; tr.cy = ey; tr.w = ew; tr.h = eh; tr.rot = rot; tr.on = on; tr.env = env; tr.emitted = true; continue; }
        if (!restRow && tr.emitted && on == tr.on && env == tr.env && smallMove(std::fabs(ex - tr.cx))
            && smallMove(std::fabs(ey - tr.cy)) && smallMove(std::fabs(ew - tr.w))
            && smallMove(std::fabs(eh - tr.h)) && smallMove(std::fabs(rot - tr.rot)))
            continue;
        if (g_cfg.gtQuietAudit && tr.smartQuiet && g_quietPremise) {
            if (++g_premiseBreaks <= 20) {
                log::warn("grouptrace: smartQuiet object uid {} moved at tick {} on a level with no Area / Rotate Gameplay trigger", tr.uid, (long long)t);
                writeResult("gt_premise: uid=" + std::to_string(tr.uid) + " t=" + std::to_string((long long)t));
            }
        }
        tr.cx = ex; tr.cy = ey; tr.w = ew; tr.h = eh; tr.rot = rot; tr.on = on; tr.env = env;
        tr.emitted = true;
        char b[160];
        size_t n;
        if (env) {
            n = formatRow(b, t, tr.uid, ex, ey, ew, eh, on, rot, true);
            ++areaenv::g_rows;
        } else {
            n = formatRow(b, t, tr.uid, cx, cy, w, h, on, rot, false);
        }
        n = endRow(b, n);
        g_out.write(b, n);
        ++g_rows;
        g_lastTick = t;
    }

    if ((t % 600) == 0) { g_out.flush(); if (g_wt.is_open()) g_wt.flush(); if (g_ws.is_open()) g_ws.flush(); if (g_so.is_open()) g_so.flush(); }

}

inline std::string g_deathRows;
inline long long g_deathRowsT = -1;

inline std::string captureRows(long long t) {
    std::string out;
    if (!g_on || g_hold || g_objs.empty() || !g_out.is_open()) return out;
    for (const auto& tr : g_objs) {
        if (!tr.obj || tr.smartOnly || (tr.smartQuiet && !tr.emitted)) continue;
        auto r = tr.obj->getObjectRect();
        const float cx = r.origin.x + r.size.width * 0.5f;
        const float cy = r.origin.y + r.size.height * 0.5f;
        const float w = r.size.width, h = r.size.height;
        const float rot = tr.obj->getRotation();
        const int on = (tr.obj->m_isGroupDisabled || tr.obj->m_isGroupDisabledTemp) ? 0 : 1;
        float ex = cx, ey = cy, ew = w, eh = h;
        const int env = areaenv::envelope(tr.obj, ex, ey, ew, eh) ? 1 : 0;
        if (tr.emitted && on == tr.on && env == tr.env && smallMove(std::fabs(ex - tr.cx))
            && smallMove(std::fabs(ey - tr.cy)) && smallMove(std::fabs(ew - tr.w))
            && smallMove(std::fabs(eh - tr.h)) && smallMove(std::fabs(rot - tr.rot)))
            continue;
        char b[160];
        size_t n = env ? formatRow(b, t, tr.uid, ex, ey, ew, eh, on, rot, true)
                       : formatRow(b, t, tr.uid, cx, cy, w, h, on, rot, false);
        n = endRow(b, n);
        out.append(b, n);
    }
    return out;
}

inline void commitRows(const std::string& rows, long long t) {
    if (rows.empty() || !g_out.is_open()) return;
    g_out.write(rows);
    for (const char c : rows) if (c == '\n') ++g_rows;
    g_lastTick = t;
}

}
