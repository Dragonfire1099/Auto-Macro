#pragma once

#include <cstdlib>
#include <istream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

struct TouchTruth {
    std::set<std::pair<long long, int>> rows;
    std::map<std::pair<long long, int>, double> px;
    int attempt = -1;
    int attempts = 0;
};

inline TouchTruth loadTouchTruth(std::istream& in, const std::set<int>& touchUid, int attemptWanted = -1) {
    struct Row { int attempt; long long tick; int uid; int spawn; int via; double px; };
    std::vector<Row> all;
    int maxAttempt = 0;
    std::string ln;
    std::getline(in, ln);
    while (std::getline(in, ln)) {
        std::istringstream is(ln);
        std::string c;
        std::vector<std::string> v;
        while (std::getline(is, c, ',')) v.push_back(c);
        if (v.size() < 7) continue;
        Row r{std::atoi(v[0].c_str()), std::atoll(v[1].c_str()), std::atoi(v[2].c_str()), std::atoi(v[5].c_str()), std::atoi(v[6].c_str()), std::atof(v[4].c_str())};
        if (r.attempt > maxAttempt) maxAttempt = r.attempt;
        all.push_back(r);
    }
    TouchTruth t;
    t.attempts = maxAttempt;
    t.attempt = attemptWanted > 0 ? attemptWanted : maxAttempt;
    for (const Row& r : all) {
        if (r.attempt != t.attempt || r.spawn != 0 || !touchUid.count(r.uid)) continue;
        t.rows.insert({r.tick, r.uid});
        t.px[{r.tick, r.uid}] = r.px;
    }
    return t;
}

inline TouchTruth loadPttTruth(std::istream& in, const std::set<int>& touchUid) {
    TouchTruth t;
    t.attempt = 1; t.attempts = 1;
    std::string ln;
    while (std::getline(in, ln)) {
        if (ln.compare(0, 7, "ptt: t=") != 0) continue;
        const long long tick = std::atoll(ln.c_str() + 7);
        const auto u = ln.find(" uid=");
        if (u == std::string::npos) continue;
        const int uid = std::atoi(ln.c_str() + u + 5);
        if (touchUid.count(uid)) t.rows.insert({tick, uid});
    }
    return t;
}

struct TouchScore {
    long long hit = 0, extra = 0, miss = 0, skipped = 0;
    std::vector<std::pair<long long, int>> extras, misses;
};
template <class SameFlight>
inline TouchScore scoreTouchCalls(const std::set<std::pair<long long, int>>& calls, const std::set<std::pair<long long, int>>& truth, long long first, long long last, SameFlight sameFlight) {
    TouchScore s;
    std::set<std::pair<long long, int>> comparable, excluded;
    for (const auto& p : truth) {
        if (p.first <= first || p.first > last) continue;
        if (sameFlight(p)) comparable.insert(p); else { excluded.insert(p); ++s.skipped; }
    }
    for (const auto& p : calls) {
        if (p.first <= first || excluded.count(p)) continue;
        if (comparable.count(p)) ++s.hit; else { ++s.extra; s.extras.push_back(p); }
    }
    for (const auto& p : comparable) if (!calls.count(p)) { ++s.miss; s.misses.push_back(p); }
    return s;
}
