#pragma once

#include "mod/config.hpp"
#include "mod/gd_compat.hpp"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <unordered_map>
#include <string>
#include <vector>

#ifdef GEODE_IS_WINDOWS
#include <cocos-ext.h>
#if GEODE_COMP_GD_VERSION >= 22090
#include <Geode/binding/GDFileWriter.hpp>
#endif
#endif

namespace p1 {
namespace gate {

#ifdef GEODE_IS_WINDOWS
inline void* extensionsProc(const char* name) {
    HMODULE m = GetModuleHandleA("libExtensions.dll");
    return m ? reinterpret_cast<void*>(GetProcAddress(m, name)) : nullptr;
}
inline const char* requestUrl(void* req) {
    using Fn = const char* (*)(void*);
    static Fn fn = reinterpret_cast<Fn>(extensionsProc("?getUrl@CCHttpRequest@extension@cocos2d@@QEAAPEBDXZ"));
    return fn && req ? fn(req) : nullptr;
}
inline int requestType(void* req) {
    using Fn = int (*)(void*);
    static Fn fn = reinterpret_cast<Fn>(
        extensionsProc("?getRequestType@CCHttpRequest@extension@cocos2d@@QEAA?AW4HttpRequestType@123@XZ"));
    return fn && req ? fn(req) : -1;
}
inline int requestDataSize(void* req) {
    using Fn = int (*)(void*);
    static Fn fn = reinterpret_cast<Fn>(extensionsProc("?getRequestDataSize@CCHttpRequest@extension@cocos2d@@QEAAHXZ"));
    return fn && req ? fn(req) : -1;
}
#endif

inline std::string describeRequest(const char* url, int type, int dataSize) {
    std::string u = url ? url : "(unreadable)";
    const size_t q = u.find('?');
    if (q != std::string::npos) u = u.substr(0, q) + "?...";
    const char* m = type == 0 ? "GET" : type == 1 ? "POST" : type == 2 ? "PUT" : type == 3 ? "DELETE" : "?";
    return std::string(m) + " " + u + (dataSize > 0 ? " (body " + std::to_string(dataSize) + " B)" : "");
}

inline std::string fileNameOf(const char* path) {
    std::string p = path ? path : "(null)";
    const size_t s = p.find_last_of("/\\");
    return s == std::string::npos ? p : p.substr(s + 1);
}

inline void noteBlocked(const char* what, long long n, const std::string& detail) {
    if (n <= 8) writeResult(std::string(what) + ": refused: " + detail, false);
}

#ifdef GEODE_IS_WINDOWS
namespace nettest {
inline long long g_answers = 0;
struct Sink : cocos2d::CCObject {
    void onResponse(cocos2d::extension::CCHttpClient*, cocos2d::extension::CCHttpResponse* r) {
        ++g_answers;
        writeResult(std::string("nettest: an answer came back (succeeded=") + (r && r->isSucceed() ? "1" : "0")
                    + " code=" + std::to_string(r ? r->getResponseCode() : -1) + "): the request was NOT refused", false);
    }
};
inline void run() {
    static Sink* sink = nullptr;
    if (!sink) sink = new Sink();
    auto* req = new cocos2d::extension::CCHttpRequest();
    req->setUrl("http://127.0.0.1:9/gdsolver-nettest");
    req->setRequestType(cocos2d::extension::CCHttpRequest::kHttpGet);
    req->setTag("gdsolver-nettest");
    req->setResponseCallback(sink, httpresponse_selector(Sink::onResponse));
    const long long before = g_blockedSend;
    cocos2d::extension::CCHttpClient::getInstance()->send(req);
    req->release();
    writeResult(std::string("nettest: one request to 127.0.0.1:9 through CCHttpClient::send; refused by the gate: ")
                    + (g_blockedSend > before ? "yes" : "NO (it was sent)") + " (netblock="
                    + (g_cfg.netBlock ? "1" : "0") + ")", false);
}
}
#endif

#ifdef GEODE_IS_WINDOWS
namespace nettrace {
template <class Fn> inline Fn proc(const char* name) { return reinterpret_cast<Fn>(extensionsProc(name)); }
inline const char* kGetTarget = "?getTarget@CCHttpRequest@extension@cocos2d@@QEAAPEAVCCObject@3@XZ";
inline const char* kGetSelector = "?getSelector@CCHttpRequest@extension@cocos2d@@QEAA?AV_prxy@123@XZ";
inline const char* kSetCallback =
    "?setResponseCallback@CCHttpRequest@extension@cocos2d@@QEAAXPEAVCCObject@3@P843@EAAXPEAVCCHttpClient@23@PEAVCCHttpResponse@23@@Z@Z";
inline const char* kGetRequest = "?getHttpRequest@CCHttpResponse@extension@cocos2d@@QEAAPEAVCCHttpRequest@23@XZ";
inline const char* kIsSucceed = "?isSucceed@CCHttpResponse@extension@cocos2d@@QEAA_NXZ";
inline const char* kGetCode = "?getResponseCode@CCHttpResponse@extension@cocos2d@@QEAAJXZ";
inline const char* kGetData = "?getResponseData@CCHttpResponse@extension@cocos2d@@QEAAPEAV?$vector@DV?$allocator@D@std@@@std@@XZ";
inline const char* kGetError = "?getErrorBuffer@CCHttpResponse@extension@cocos2d@@QEAAPEBDXZ";

struct Orig {
    cocos2d::CCObject* target;
    unsigned long long sel;
};
inline std::unordered_map<void*, Orig> g_orig;
inline long long g_sent = 0, g_answered = 0;

struct Sink : cocos2d::CCObject {
    void onResponse(cocos2d::extension::CCHttpClient* client, cocos2d::extension::CCHttpResponse* r) {
        ++g_answered;
        auto getReq = proc<void* (*)(void*)>(kGetRequest);
        auto isOk = proc<bool (*)(void*)>(kIsSucceed);
        auto getCode = proc<long (*)(void*)>(kGetCode);
        auto getData = proc<std::vector<char>* (*)(void*)>(kGetData);
        auto getErr = proc<const char* (*)(void*)>(kGetError);
        void* req = r && getReq ? getReq(r) : nullptr;
        std::string line = "nettrace: answer to ";
        line += describeRequest(requestUrl(req), requestType(req), -1);
        if (r && isOk && getCode && getData) {
            const bool ok = isOk(r);
            const std::vector<char>* d = getData(r);
            const size_t n = d ? d->size() : 0;
            line += std::string(": succeeded=") + (ok ? "1" : "0") + " http=" + std::to_string(getCode(r)) + " bytes=" + std::to_string(n);

            if (d && n > 0 && n <= 12) {
                bool numeric = true;
                for (char c : *d) numeric = numeric && ((c >= '0' && c <= '9') || c == '-');
                if (numeric) line += " value=" + std::string(d->data(), n);
            }
            if (!ok && getErr) {
                const char* e = getErr(r);
                if (e && *e) line += std::string(" error=\"") + std::string(e).substr(0, 120) + "\"";
            }
        } else {
            line += ": (the response accessors are not available)";
        }
        writeResult(line, false);
        auto it = g_orig.find(req);
        if (it != g_orig.end()) {
            const Orig o = it->second;
            g_orig.erase(it);
            if (o.target) {
                cocos2d::extension::SEL_HttpResponse sel;
                std::memcpy(&sel, &o.sel, sizeof(sel));
                (o.target->*sel)(client, r);
            }
        }
    }
};

inline void wrap(cocos2d::extension::CCHttpRequest* request) {
    static Sink* sink = nullptr;
    if (!sink) sink = new Sink();
    auto getTarget = proc<cocos2d::CCObject* (*)(void*)>(kGetTarget);
    auto getSelector = proc<void* (*)(void*, unsigned long long*)>(kGetSelector);
    auto setCallback = proc<void (*)(void*, cocos2d::CCObject*, cocos2d::extension::SEL_HttpResponse)>(kSetCallback);
    ++g_sent;
    writeResult("nettrace: send " + describeRequest(requestUrl(request), requestType(request), requestDataSize(request)), false);
    if (!getTarget || !getSelector || !setCallback) { writeResult("nettrace: (the request accessors are not available; answers are not traced)", false); return; }
    cocos2d::CCObject* target = getTarget(request);
    if (!target) return;
    unsigned long long raw = 0;
    getSelector(request, &raw);
    g_orig[request] = Orig{target, raw};
    setCallback(request, sink, httpresponse_selector(Sink::onResponse));
}
}
#endif

namespace deathtest {
inline void arm(GJGameLevel* level) {
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
    if (!level || (int)level->m_levelType != 3) return;
    auto* p = reinterpret_cast<unsigned char*>(level);
    p[0x7b8] = 1;
    *reinterpret_cast<int*>(p + 0x7bc) = 1000;
    writeResult("deathtest: level " + std::to_string(level->m_levelID.value()) + " flagged for the death-data upload (rate 1000/1000)", false);
#else
    (void)level;
#endif
}
}

namespace savetest {

inline void run(bool atQuit = false) {
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
    const char* name = atQuit ? "gdsolver-savetest-quit.dat" : "gdsolver-savetest.dat";
    const std::string path = std::string(cocos2d::CCFileUtils::sharedFileUtils()->getWritablePath()) + name;
    const long long before = g_blockedSave;
    GDFileWriter::writeAtomic(path, std::string("gdsolver savetest"));
    FILE* f = std::fopen(path.c_str(), "rb");
    const bool exists = f != nullptr;
    if (f) std::fclose(f);
    writeResult(std::string("savetest") + (atQuit ? " (at the leave of the level)" : "") + ": one write through the game's atomic writer; refused by the gate: "
                + (g_blockedSave > before ? "yes" : "NO (it was written)") + "; file in the save folder: " + (exists ? "yes" : "no")
                + " (saveblock=" + (g_cfg.saveBlock ? "1" : "0") + ", leave-gate=" + (g_quitDriving ? "1" : "0") + ")", false);
    (void)atQuit;
#else
    writeResult("savetest: not available on this build (the atomic writer is 2.209 Windows)", false);
#endif
}
}

namespace memaudit {

using Flat = std::map<std::string, std::string>;

struct Snap {
    bool valid = false;
    std::string why;
    Flat gm;
    Flat ll;
};

inline std::string fnv(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char b[20];
    std::snprintf(b, sizeof(b), "%016llx", (unsigned long long)h);
    return b;
}

inline std::string scalar(const std::string& t, const std::string& x) {
    if (x.size() > 160) return t + ":<" + std::to_string(x.size()) + " chars fnv " + fnv(x) + ">";
    return t + ":" + x;
}

inline void flatten(const std::string& xml, Flat& out) {
    struct Frame { bool isList; int idx; int n; std::string path; };
    std::vector<Frame> st;
    std::string key;
    auto childPath = [&]() {
        Frame& f = st.back();
        ++f.n;
        return f.isList ? f.path + "[" + std::to_string(f.idx++) + "]" : f.path + "/" + key;
    };
    const size_t n = xml.size();
    size_t i = 0;
    while (i < n) {
        const size_t lt = xml.find('<', i);
        if (lt == std::string::npos) break;
        size_t p = lt + 1;
        bool close = false;
        if (p < n && xml[p] == '/') { close = true; ++p; }
        const size_t ns = p;
        while (p < n && (std::isalnum((unsigned char)xml[p]) || xml[p] == '_')) ++p;
        const std::string name = xml.substr(ns, p - ns);
        if (p < n && xml[p] == '/') ++p;
        if (name.empty() || p >= n || xml[p] != '>') { i = lt + 1; continue; }
        ++p;
        size_t te = xml.find('<', p);
        if (te == std::string::npos) te = n;
        const std::string text = xml.substr(p, te - p);
        i = te;
        if (name == "plist" || name == "xml") continue;
        if (close) {
            if ((name == "d" || name == "dict" || name == "a") && !st.empty()) {
                const Frame f = st.back();
                st.pop_back();
                if (f.n == 0) out[f.path.empty() ? "/" : f.path] = f.isList ? "a:[]" : "d:{}";
            }
            continue;
        }
        if (name == "d" || name == "dict" || name == "a") {
            const std::string path = st.empty() ? std::string() : childPath();
            st.push_back({name == "a", 0, 0, path});
        } else if (name == "k") {
            key = text;
        } else if (!st.empty()) {
            const std::string path = childPath();
            out[path] = name == "t" ? "t:1" : name == "f" ? "f:0" : scalar(name, text);
        }
    }
}

inline bool decode(const std::string& s, std::string& xml, std::string& how) {
    if (s.empty()) { how = "empty save string"; return false; }

    const std::string a = cocos2d::ZipUtils::decompressString(s, false, 11);
    if (a.find("<dict>") != std::string::npos || a.find("<d>") != std::string::npos) { xml = a; return true; }
    const std::string b = cocos2d::ZipUtils::decompressString(s, true, 11);
    if (b.find("<dict>") != std::string::npos || b.find("<d>") != std::string::npos) { xml = b; return true; }
    how = "the save string did not decode to a plist (" + std::to_string(s.size()) + " B in)";
    return false;
}

inline std::string categoryOf(const std::string& path) {
    std::string top = path.size() > 1 && path[0] == '/' ? path.substr(1) : path;
    top = top.substr(0, top.find_first_of("/["));
    if (top == "reportedAchievements") return "achievements";
    if (top == "unlockValueKeeper") return "unlocks";
    if (top.rfind("GS_", 0) == 0) return "stats";
    if (top == "LLM_02") return "other";
    if (top.rfind("GLM_", 0) == 0 || top.rfind("LLM_", 0) == 0) return "level record";
    return "other";
}

inline bool hasCategory(const Flat& f, const char* cat) {
    for (const auto& kv : f)
        if (categoryOf(kv.first) == cat) return true;
    return false;
}

inline Snap take() {
    Snap s;
    try {
        auto* gm = GameManager::sharedState();
        auto* ll = LocalLevelManager::sharedState();
        if (!gm) { s.why = "no GameManager"; return s; }
        std::string xml, how;
        using Clk = std::chrono::steady_clock;
        const auto q0 = Clk::now();
        const std::string gmSave = gm->getCompressedSaveString();
        const auto q1 = Clk::now();
        if (!decode(gmSave, xml, how)) { s.why = "GameManager: " + how; return s; }
        const auto q2 = Clk::now();
        flatten(xml, s.gm);
        const auto q3 = Clk::now();
        const size_t gmXmlBytes = xml.size();
        double cmpMs = 0;
        if (g_endProf) {
            const auto c0 = Clk::now();
            const std::string again = cocos2d::ZipUtils::compressString(xml, false, 0, -1);
            cmpMs = std::chrono::duration<double, std::milli>(Clk::now() - c0).count();
            if (again.empty()) cmpMs = -1;
        }
        double llMs = 0;
        if (ll) {
            const auto l0 = Clk::now();
            xml.clear();
            if (decode(ll->getCompressedSaveString(), xml, how)) flatten(xml, s.ll);

            llMs = std::chrono::duration<double, std::milli>(Clk::now() - l0).count();
        }
        if (g_endProf) {
            char b[200];
            std::snprintf(b, sizeof(b), "endprof: memaudit.take gmSave=%.1f decode=%.1f flatten=%.1f compress=%.1f ll=%.1f keys=%zu xmlBytes=%zu",
                          std::chrono::duration<double, std::milli>(q1 - q0).count(), std::chrono::duration<double, std::milli>(q2 - q1).count(),
                          std::chrono::duration<double, std::milli>(q3 - q2).count(), cmpMs, llMs, s.gm.size(), gmXmlBytes);
            writeResult(b, false);
        }
    } catch (const std::exception& e) {
        s.why = std::string("exception: ") + e.what();
        return s;
    }

    for (const char* c : {"stats", "level record"})
        if (!hasCategory(s.gm, c)) { s.why = std::string("no ") + c + " keys in the game's save (" + std::to_string(s.gm.size()) + " keys)"; return s; }
    s.valid = true;
    return s;
}

inline Snap g_start;
inline bool g_haveStart = false;

using PendingAudit = std::function<void(const Snap*)>;
inline std::vector<PendingAudit> g_pending;
inline std::chrono::steady_clock::time_point g_pendingSince;
constexpr double kSettleMinWait = 3.0, kSettleIdle = 1.5, kSettleMaxWait = 120.0;
inline double inputIdleSeconds() {
#ifdef GEODE_IS_WINDOWS
    LASTINPUTINFO li{};
    li.cbSize = sizeof(li);
    if (GetLastInputInfo(&li)) return (double)(GetTickCount() - li.dwTime) / 1000.0;
#endif
    return 1e9;
}
inline void runPending() {
    if (g_pending.empty()) return;
    auto list = std::move(g_pending);
    g_pending.clear();
    Snap snap;
    const Snap* sp = nullptr;
    const auto r0 = std::chrono::steady_clock::now();
    if (g_haveStart && g_start.valid) { snap = take(); sp = &snap; }
    for (auto& f : list) f(sp);
    if (g_endProf) {
        const double waited = std::chrono::duration<double>(r0 - g_pendingSince).count();
        const double blocked = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - r0).count();
        char b[200];
        std::snprintf(b, sizeof b, "endprof: settle audit ran %.1f s after it was put off, PlayLayer on screen=%d, input idle %.1f s, main thread blocked %.0f ms", waited, PlayLayer::get() ? 1 : 0, inputIdleSeconds(), blocked);
        writeResult(b, false);
    }
}
inline void armPending() {
    geode::Loader::get()->queueInMainThread([] {
        if (g_pending.empty()) return;
        const double since = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_pendingSince).count();

        if (since >= kSettleMaxWait || (since >= kSettleMinWait && inputIdleSeconds() >= kSettleIdle && !PlayLayer::get())) runPending();
        else armPending();
    });
}
inline void defer(PendingAudit f) {
    const bool first = g_pending.empty();
    g_pending.push_back(std::move(f));
    if (first) { g_pendingSince = std::chrono::steady_clock::now(); armPending(); }
}
inline void baseline() {
    runPending();
    if (!g_cfg.memAudit) { g_haveStart = false; return; }
    g_start = take();
    g_haveStart = true;
}

struct Change { std::string which, path, a, b; };

inline void diffFlat(const char* which, const Flat& a, const Flat& b, std::vector<Change>& out) {
    for (const auto& kv : a) {
        auto it = b.find(kv.first);
        if (it == b.end()) out.push_back({which, kv.first, kv.second, "(absent)"});
        else if (it->second != kv.second) out.push_back({which, kv.first, kv.second, it->second});
    }
    for (const auto& kv : b)
        if (!a.count(kv.first)) out.push_back({which, kv.first, "(absent)", kv.second});
}

inline long long g_leaks = 0;

inline void report(const char* when, const Snap* given = nullptr) {
    if (!g_haveStart) return;
    if (!g_start.valid) {
        writeResult(std::string("memaudit [") + when + "]: UNAVAILABLE -- no baseline (" + g_start.why + ")", false);
        return;
    }

    const Snap taken = given ? Snap() : take();
    const Snap& now = given ? *given : taken;
    if (!now.valid) {
        writeResult(std::string("memaudit [") + when + "]: UNAVAILABLE -- " + now.why, false);
        return;
    }
    std::vector<Change> ch;
    diffFlat("gm", g_start.gm, now.gm, ch);
    diffFlat("ll", g_start.ll, now.ll, ch);
    std::map<std::string, int> by;
    for (const auto& c : ch) ++by[categoryOf(c.path)];
    long long leak = 0;
    for (const char* c : {"achievements", "unlocks", "stats", "level record"}) leak += by[c];
    g_leaks += leak;
    std::string line = std::string("memaudit [") + when + "]: " + (ch.empty() ? "none" : (leak ? "LEAK" : "settings only"))
        + " (compared gm=" + std::to_string(now.gm.size()) + " ll=" + std::to_string(now.ll.size()) + " keys; changed:"
        + " achievements=" + std::to_string(by["achievements"]) + " unlocks=" + std::to_string(by["unlocks"])
        + " stats=" + std::to_string(by["stats"]) + " levelrecord=" + std::to_string(by["level record"])
        + " other=" + std::to_string(by["other"]) + ")";
    writeResult(line, false);

    int shown = 0;
    for (const bool leakPass : {true, false})
        for (const auto& c : ch) {
            const std::string cat = categoryOf(c.path);
            if ((cat != "other") != leakPass) continue;
            if (++shown > 24) { writeResult("memaudit: ... " + std::to_string(ch.size()) + " changes in all", false); return; }
            writeResult("memaudit:   [" + cat + "] " + c.which + " " + c.path + ": " + c.a + " -> " + c.b, false);
        }
}

inline std::string levelRecordChanges(const Snap* given = nullptr) {
    if (!g_haveStart || !g_start.valid) return std::string();
    const Snap taken = given ? Snap() : take();
    const Snap& now = given ? *given : taken;
    if (!now.valid) return std::string();
    std::vector<Change> ch;
    diffFlat("gm", g_start.gm, now.gm, ch);
    diffFlat("ll", g_start.ll, now.ll, ch);
    std::string names;
    int n = 0;
    for (const auto& c : ch) {
        if (categoryOf(c.path) != "level record") continue;
        if (++n <= 3) names += (names.empty() ? "" : ", ") + c.path + " " + c.a + "->" + c.b;
    }
    if (!n) return std::string();
    return "memaudit=" + std::to_string(n) + " key(s) (" + names + (n > 3 ? ", ..." : "") + ")";
}

}
}
}
