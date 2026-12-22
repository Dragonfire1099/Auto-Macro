
#pragma once
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <mutex>
#include <vector>
#include <tuple>
inline bool g_e9cOn = false;
inline std::map<int, std::string> g_e9cGroupWhy;
inline std::map<int, std::set<int>> g_e9cUnrunIds;
inline void e9cWhy(int g, const char* s) { if (g_e9cOn) g_e9cGroupWhy[g] = s; }

inline std::set<int> g_e9cPlacedTouch, g_e9cPlacedAuto, g_e9cGoneTouch, g_e9cGoneAuto;
inline std::mutex g_e9cMu;
inline void e9cMark(std::set<int>& s, int uid) { std::lock_guard<std::mutex> lk(g_e9cMu); s.insert(uid); }
struct E9cObj { int uid; bool fT, fA, hit; std::string cls, why, act; };
inline std::vector<E9cObj> g_e9cObj;
inline void e9cReport() {
    {
        if (!g_e9cOn || g_e9cObj.empty()) return;
        const char* path = std::getenv("E9CENSUS_FILE"); if (!path) return;
        const char* tag = std::getenv("E9CENSUS_TAG");
        struct C { long long n = 0, fT = 0, fA = 0, pT = 0, pA = 0, gT = 0, gA = 0, any = 0; };
        std::map<std::string, C> m;
        for (const E9cObj& o : g_e9cObj) {
            if (!o.hit) continue;
            C& c = m[o.cls + " " + (o.why.empty() ? "-" : o.why)];
            ++c.n; c.fT += o.fT; c.fA += o.fA;
            const bool pT = g_e9cPlacedTouch.count(o.uid) > 0, pA = g_e9cPlacedAuto.count(o.uid) > 0;
            c.pT += pT; c.pA += pA; c.gT += g_e9cGoneTouch.count(o.uid) > 0; c.gA += g_e9cGoneAuto.count(o.uid) > 0; c.any += (pT || pA);
        }
        if (std::FILE* f = std::fopen(path, "a")) {
            for (const auto& kv : m) std::fprintf(f, "E9R tag=%s key=%s n=%lld fT=%lld fA=%lld placedT=%lld placedA=%lld placedAny=%lld goneT=%lld goneA=%lld\n", tag ? tag : "-", [&] { std::string k = kv.first; for (char& ch : k) if (ch == ' ') ch = '|'; return k; }().c_str(), kv.second.n, kv.second.fT, kv.second.fA, kv.second.pT, kv.second.pA, kv.second.any, kv.second.gT, kv.second.gA);
            std::fclose(f);
        }
    }
};
