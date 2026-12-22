#pragma once

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "mod/config.hpp"

namespace p1 {
namespace humanveto {

inline const std::vector<std::string>* loopBands = nullptr;

inline long long calls = 0;

inline std::vector<std::string> called;

inline std::vector<std::pair<std::string, long long>> forced;

inline bool assistedPlan = false;
inline bool assisted() { return assistedPlan || calls > 0; }

struct Box {
    double x0 = 0.0, x1 = 0.0;
    int mode = -1;
    double y0 = -1e18, y1 = 1e18;
};

inline std::string path() {
    return !g_cfg.humanVetoFile.empty() ? g_cfg.humanVetoFile
                                        : std::string(DATA_DIR) + "/humanveto_lv" + std::to_string(g_cfg.levelId) + ".txt";
}

inline std::string trim(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t')) ++b;
    return s.substr(b);
}

inline bool parseLine(const std::string& raw, Box& out, bool* wasContent = nullptr) {
    const std::string ln = trim(raw);
    if (wasContent) *wasContent = !(ln.empty() || ln[0] == '#');
    if (ln.empty() || ln[0] == '#') return false;
    double v[5] = {0, 0, -1, -1e18, 1e18};
    int n = 0;
    const char* p = ln.c_str();
    while (n < 5) {
        char* e = nullptr;
        const double d = std::strtod(p, &e);
        if (e == p) break;
        v[n++] = d;
        p = e;
        if (*p == ',') ++p; else break;
    }
    if (n < 2 || *p != '\0' || v[0] > v[1] || (n >= 5 && v[3] > v[4])) return false;
    out.x0 = v[0]; out.x1 = v[1];
    out.mode = (int)v[2];
    out.y0 = v[3]; out.y1 = v[4];
    return true;
}

inline std::string lineOf(const Box& b) {
    char s[160];
    std::snprintf(s, sizeof(s), "%.1f,%.1f,%d,%.1f,%.1f", b.x0, b.x1, b.mode, b.y0, b.y1);
    return s;
}

inline std::vector<std::string> readLines() {
    std::vector<std::string> v;
    std::ifstream f(path());
    std::string ln;
    while (std::getline(f, ln)) v.push_back(ln);
    return v;
}

inline std::vector<Box> read() {
    std::vector<Box> v;
    for (const std::string& ln : readLines()) {
        Box b;
        if (parseLine(ln, b)) v.push_back(b);
    }
    return v;
}

inline bool append(const Box& b) {
    std::ofstream f(path(), std::ios::app);
    if (!f) return false;
    f << lineOf(b) << "\n";
    return (bool)f;
}

inline int removeAt(double wx, double wy) {
    std::vector<std::string> lines = readLines();
    int hit = -1;
    for (size_t i = 0; i < lines.size(); ++i) {
        Box b;
        if (!parseLine(lines[i], b)) continue;
        if (wx >= b.x0 && wx <= b.x1 && wy >= b.y0 && wy <= b.y1) hit = (int)i;
    }
    if (hit < 0) return 0;
    lines.erase(lines.begin() + hit);
    std::ofstream f(path(), std::ios::trunc);
    if (!f) return 0;
    for (const std::string& l : lines) f << l << "\n";
    return 1;
}

}
}
