
#pragma once
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>
#include <string>

namespace dp {

inline void guardHit(const char* site, long long bound, const char* what) {
    static std::mutex mu;
    static std::set<std::string> seen;
    std::lock_guard<std::mutex> lk(mu);
    if (!seen.insert(site).second) return;
    std::printf("guard: %s hit its bound of %lld; %s -- what it was building is INCOMPLETE (a failure of the loader, not a result)\n", site, bound, what);
    std::fflush(stdout);

    static const char* const lg = std::getenv("DP_GUARDLOG");
    if (lg)
        if (FILE* f = std::fopen(lg, "a")) { std::fprintf(f, "%s\t%lld\t%s\n", site, bound, what); std::fclose(f); }
}

}
