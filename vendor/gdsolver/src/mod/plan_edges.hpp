#pragma once

#include <ostream>
#include <string>
#include <vector>

namespace p1 {

struct InputCmd { int step; bool down; bool p2 = false; };

inline bool pushInputMask(std::vector<InputCmd>& dst, int t, int d, int& prevMask) {
    if (d & ~3) return false;
    if (((d | prevMask) & 2) == 0 || ((d ^ prevMask) & 1)) dst.push_back({t, (d & 1) != 0});
    if ((d ^ prevMask) & 2) dst.push_back({t, (d & 2) != 0, true});
    prevMask = d;
    return true;
}

inline std::string planHeader(const std::string& platform, const std::string& gd, const std::string& mod) {
    return "# platform=" + platform + " gd=" + gd + " mod=" + mod;
}

inline bool parsePlanHeader(const std::string& line, std::string& platform, std::string& gd, std::string& mod) {
    const std::string tag = "# platform=";
    if (line.compare(0, tag.size(), tag) != 0) return false;
    platform.clear(); gd.clear(); mod.clear();
    size_t p = tag.size();
    auto word = [&](size_t& at) { size_t q = line.find(' ', at); if (q == std::string::npos) q = line.size(); std::string w = line.substr(at, q - at); while (!w.empty() && (w.back() == '\r' || w.back() == '\n')) w.pop_back(); at = q < line.size() ? q + 1 : q; return w; };
    platform = word(p);
    while (p < line.size()) {
        const std::string w = word(p);
        if (w.compare(0, 3, "gd=") == 0) gd = w.substr(3);
        else if (w.compare(0, 4, "mod=") == 0) mod = w.substr(4);
    }
    return !platform.empty();
}

inline void writeInputLines(std::ostream& f, const std::vector<InputCmd>& plan) {
    bool any2 = false;
    for (const InputCmd& c : plan) any2 = any2 || c.p2;
    if (!any2) {
        for (const InputCmd& c : plan) f << "input=" << c.step << "," << (c.down ? 1 : 0) << "\n";
        return;
    }

    int mask = 0;
    for (size_t i = 0; i < plan.size();) {
        size_t j = i;
        while (j + 1 < plan.size() && plan[j + 1].step == plan[i].step) ++j;
        int toggles[2] = {0, 0};
        for (size_t k = i; k <= j; ++k) ++toggles[plan[k].p2 ? 1 : 0];
        const bool split = toggles[0] > 1 || toggles[1] > 1;
        for (size_t k = i; k <= j; ++k) {
            const int bit = plan[k].p2 ? 2 : 1;
            mask = plan[k].down ? (mask | bit) : (mask & ~bit);
            if (split || k == j) f << "input=" << plan[k].step << "," << mask << "\n";
        }
        i = j + 1;
    }
}

}
