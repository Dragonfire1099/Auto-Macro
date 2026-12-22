#pragma once

#include "dp/game_event.hpp"
#include "dp/trigshadow.hpp"
#include "dp/constants.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace dp {
namespace gdtrig {

inline std::vector<std::string> tsSplit(const std::string& s, char d) {
    std::vector<std::string> out;
    size_t n = 1;
    for (char ch : s) if (ch == d) ++n;
    out.reserve(n);
    size_t from = 0;
    for (;;) {
        const size_t at = s.find(d, from);
        if (at == std::string::npos) { out.emplace_back(s, from, std::string::npos); break; }
        out.emplace_back(s, from, at - from);
        from = at + 1;
    }
    return out;
}

struct TsLines {
    std::vector<std::string> lines;
    const std::string& at(size_t i) const { static const std::string none; return i < lines.size() ? lines[i] : none; }
};
inline TsLines tsReadLines(const std::string& path) {
    TsLines r;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) r.lines.push_back(line);
    return r;
}

struct TsLevelObjs {
    bool ok = false;
    std::vector<std::string> objs;
};
inline TsLevelObjs tsReadLevelObjs(const std::string& path) {
    TsLevelObjs r;
    std::ifstream lf(path, std::ios::binary);
    if (!lf) return r;
    std::stringstream ss; ss << lf.rdbuf();
    r.ok = true;
    r.objs = tsSplit(ss.str(), ';');
    return r;
}
inline std::string tsTrim(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}

inline std::map<int, std::string> g_areaWhy;

struct TrigTracked { int uid = 0; double x = 0, y = 0, rot = 0; int on = 1; };

struct TrigLoadOpts {
    std::string ref;
    std::string bitsFile;
    std::string areaTargetsFile;
    std::string stopDumpFile;
    std::string extDir;
    std::unordered_set<int> firedUids;
    int areaPhase = 1, spawnPhase = 2, attemptNo = 1;
    bool noArea = false, noSpawn = false, doubleRotate = false, screenAreas = false, noWindow = false, noChannels = false;
    bool noItemCompare = false, noAreaEdit = false, noUncoveredAreas = false, noAngleArea = false, noRotFloat = false;
    bool noNestedRemap = false, noRemapMainObj = false, noSpawnDelayRemap = false, noBlockers = false;
    bool settingsInert = false;
    bool camLock = false;
    bool items = false;
    bool areaEditWide = false;
    bool follow = false;
    bool pickTok = false;
    bool areaXy0 = false;
    bool areaAngle = false;
    bool areaRadial = false;
    bool areaScale = false;
    bool scaleTrig = false;
    bool pickup = false;
    bool remapChain = false;
    bool areaEOut = false;
    bool random = false;
    bool particleNoDraw = false;
    bool randomPin = false;
    bool collision = false;
    std::string levelString;
};
struct SeqParams { std::vector<std::pair<int, int>> targets; int mode = 0, resetMode = 0; double minInt = 0, reset = 0; bool unique = false; };

inline std::unordered_map<int, SeqParams> parseSequences(const TsLevelObjs& lvl, const TsLines& objrects) {
    std::unordered_map<int, SeqParams> out;
    if (!lvl.ok) return out;
    struct Str { double x = 0, y = 0; SeqParams p; };
    std::vector<Str> strs;
    for (const std::string& o : lvl.objs) {
        if (o.compare(0, 7, "1,3607,") != 0) continue;
        const auto f = tsSplit(o, ',');
        Str s; bool ok = false;
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            const std::string& k = f[i]; const std::string& v = f[i + 1];
            if (k == "2") s.x = std::atof(v.c_str());
            else if (k == "3") { s.y = std::atof(v.c_str()); ok = true; }
            else if (k == "435") { const auto g = tsSplit(v, '.'); for (size_t j = 0; j + 1 < g.size(); j += 2) s.p.targets.push_back({std::atoi(g[j].c_str()), std::atoi(g[j + 1].c_str())}); }
            else if (k == "436") s.p.mode = std::atoi(v.c_str());
            else if (k == "437") s.p.minInt = std::atof(v.c_str());
            else if (k == "438") s.p.reset = std::atof(v.c_str());
            else if (k == "439") s.p.resetMode = std::atoi(v.c_str());
            else if (k == "505") s.p.unique = std::atoi(v.c_str()) != 0;
        }
        if (ok) strs.push_back(s);
    }
    struct Row { int uid; double cx, cy; };
    std::vector<Row> rows;
    {
        const auto head = tsSplit(tsTrim(objrects.at(0)), ',');
        int cId = -1, cUid = -1, cCx = -1, cCy = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "id") cId = (int)i; if (head[i] == "uid") cUid = (int)i; if (head[i] == "cx") cCx = (int)i; if (head[i] == "cy") cCy = (int)i; }
        for (size_t li = 1; cId >= 0 && cUid >= 0 && li < objrects.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrects.lines[li]), ',');
            if ((int)c.size() <= std::max(std::max(cId, cUid), std::max(cCx, cCy)) || c[(size_t)cId] != "3607") continue;
            rows.push_back({std::atoi(c[(size_t)cUid].c_str()), std::atof(c[(size_t)cCx].c_str()), std::atof(c[(size_t)cCy].c_str())});
        }
    }
    std::unordered_map<int, SeqParams> best;
    for (double dy : {0.0, 90.0}) {
        std::unordered_map<int, SeqParams> cur; std::unordered_set<int> used;
        for (const Str& s : strs) {
            int bu = -1; double bd = 1e18;
            for (const Row& r : rows) { if (used.count(r.uid)) continue; const double d = std::fabs(r.cx - s.x) + std::fabs(r.cy - (s.y + dy)); if (d < bd) { bd = d; bu = r.uid; } }
            if (bu >= 0 && bd <= 6.0) { used.insert(bu); cur[bu] = s.p; }
        }
        if (cur.size() > best.size()) best = cur;
    }
    return best;
}

struct TimerParams { int item = 0; double start = 0, stop = 0; bool stopOn = false, dontOverride = false, ignoreTW = false, startPaused = false, hasMod = false; float mod = 1.0f; };
inline std::unordered_map<int, TimerParams> parseTimers(const TsLevelObjs& lvl, const TsLines& objrects, std::unordered_set<int>& steered) {
    std::unordered_map<int, TimerParams> out;
    if (!lvl.ok) return out;
    struct Str { double x = 0, y = 0; TimerParams p; };
    std::vector<Str> strs;
    for (const std::string& o : lvl.objs) {
        const bool timer = o.compare(0, 7, "1,3614,") == 0;
        if (!timer && o.compare(0, 7, "1,3615,") != 0 && o.compare(0, 7, "1,3617,") != 0) continue;
        const auto f = tsSplit(o, ',');
        Str s; bool ok = false;
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            const std::string& k = f[i]; const std::string& v = f[i + 1];
            if (k == "2") s.x = std::atof(v.c_str());
            else if (k == "3") { s.y = std::atof(v.c_str()); ok = true; }
            else if (k == "80") s.p.item = std::atoi(v.c_str());
            else if (k == "467") s.p.start = std::atof(v.c_str());
            else if (k == "473") s.p.stop = std::atof(v.c_str());
            else if (k == "474") s.p.stopOn = std::atoi(v.c_str()) != 0;
            else if (k == "468") s.p.dontOverride = std::atoi(v.c_str()) != 0;
            else if (k == "469") s.p.ignoreTW = std::atoi(v.c_str()) != 0;
            else if (k == "470") { s.p.mod = (float)std::atof(v.c_str()); s.p.hasMod = true; }
            else if (k == "471") s.p.startPaused = std::atoi(v.c_str()) != 0;
        }
        if (!timer) { steered.insert(s.p.item); continue; }
        if (ok) strs.push_back(s);
    }
    struct Row { int uid; double cx, cy; };
    std::vector<Row> rows;
    {
        const auto head = tsSplit(tsTrim(objrects.at(0)), ',');
        int cId = -1, cUid = -1, cCx = -1, cCy = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "id") cId = (int)i; if (head[i] == "uid") cUid = (int)i; if (head[i] == "cx") cCx = (int)i; if (head[i] == "cy") cCy = (int)i; }
        for (size_t li = 1; cId >= 0 && cUid >= 0 && li < objrects.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrects.lines[li]), ',');
            if ((int)c.size() <= std::max(std::max(cId, cUid), std::max(cCx, cCy)) || c[(size_t)cId] != "3614") continue;
            rows.push_back({std::atoi(c[(size_t)cUid].c_str()), std::atof(c[(size_t)cCx].c_str()), std::atof(c[(size_t)cCy].c_str())});
        }
    }
    std::unordered_map<int, TimerParams> best;
    for (double dy : {0.0, 90.0}) {
        std::unordered_map<int, TimerParams> cur; std::unordered_set<int> used;
        for (const Str& s : strs) {
            int bu = -1; double bd = 1e18;
            for (const Row& r : rows) { if (used.count(r.uid)) continue; const double d = std::fabs(r.cx - s.x) + std::fabs(r.cy - (s.y + dy)); if (d < bd) { bd = d; bu = r.uid; } }
            if (bu >= 0 && bd <= 6.0) { used.insert(bu); cur[bu] = s.p; }
        }
        if (cur.size() > best.size()) best = cur;
    }
    return best;
}

struct RandParams { std::vector<std::pair<int, int>> targets; double chance = 0.0; };
inline std::unordered_map<int, RandParams> parseRandoms(const TsLevelObjs& lvl, const TsLines& objrects, const char* idStr) {
    if (!lvl.ok) return {};
    const bool adv = std::strcmp(idStr, "2068") == 0;
    const std::string pre = std::string("1,") + idStr + ",";
    struct Str { double x = 0, y = 0; RandParams p; };
    std::vector<Str> strs;
    for (const std::string& o : lvl.objs) {
        if (o.compare(0, pre.size(), pre) != 0) continue;
        const auto f = tsSplit(o, ',');
        Str s; bool ok = false;
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            const std::string& k = f[i]; const std::string& v = f[i + 1];
            if (k == "2") s.x = std::atof(v.c_str());
            else if (k == "3") { s.y = std::atof(v.c_str()); ok = true; }
            else if (adv && k == "152") { const auto g = tsSplit(v, '.'); for (size_t j = 0; j + 1 < g.size(); j += 2) s.p.targets.push_back({std::atoi(g[j].c_str()), std::atoi(g[j + 1].c_str())}); }
            else if (!adv && k == "10") s.p.chance = std::atof(v.c_str());
            else if (!adv && (k == "51" || k == "71")) { const int g = std::atoi(v.c_str()); if (g > 0) s.p.targets.push_back({g, 1}); }
        }
        if (ok) strs.push_back(s);
    }
    struct Row { int uid; double cx, cy; };
    std::vector<Row> rows;
    {
        const auto head = tsSplit(tsTrim(objrects.at(0)), ',');
        int cId = -1, cUid = -1, cCx = -1, cCy = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "id") cId = (int)i; if (head[i] == "uid") cUid = (int)i; if (head[i] == "cx") cCx = (int)i; if (head[i] == "cy") cCy = (int)i; }
        for (size_t li = 1; cId >= 0 && cUid >= 0 && li < objrects.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrects.lines[li]), ',');
            if ((int)c.size() <= std::max(std::max(cId, cUid), std::max(cCx, cCy)) || c[(size_t)cId] != idStr) continue;
            rows.push_back({std::atoi(c[(size_t)cUid].c_str()), std::atof(c[(size_t)cCx].c_str()), std::atof(c[(size_t)cCy].c_str())});
        }
    }
    std::unordered_map<int, RandParams> best;
    for (double dy : {0.0, 90.0}) {
        std::unordered_map<int, RandParams> cur; std::unordered_set<int> used;
        for (const Str& s : strs) {
            int bu = -1; double bd = 1e18;
            for (const Row& r : rows) { if (used.count(r.uid)) continue; const double d = std::fabs(r.cx - s.x) + std::fabs(r.cy - (s.y + dy)); if (d < bd) { bd = d; bu = r.uid; } }
            if (bu >= 0 && bd <= 6.0) { used.insert(bu); cur[bu] = s.p; }
        }
        if (cur.size() > best.size()) best = cur;
    }
    return best;
}

struct TriggerDrawInventory { size_t particles = 0, rangedSpawns = 0, follows = 0, randoms = 0, advancedRandoms = 0; };

inline size_t drawingParticles(const TsLevelObjs& lvl) {
    std::unordered_map<int, int> members, parents;
    std::vector<int> centres;
    for (const std::string& o : lvl.objs) {
        if (o.compare(0, 2, "1,") != 0) continue;
        const auto f = tsSplit(o, ',');
        bool parent = false, particle = false; int centre = 0; std::string groups;
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            if (f[i] == "1") particle = f[i + 1] == "3608";
            else if (f[i] == "34") parent = f[i + 1] == "1";
            else if (f[i] == "57") groups = f[i + 1];
            else if (f[i] == "71") centre = std::atoi(f[i + 1].c_str());
        }
        for (const std::string& g : tsSplit(groups, '.')) { const int gi = std::atoi(g.c_str()); if (gi > 0) { ++members[gi]; if (parent) ++parents[gi]; } }
        if (particle) centres.push_back(centre);
    }
    size_t n = 0;
    for (int c : centres) {
        if (c < 1) continue;
        const auto m = members.find(c);
        if (m == members.end() || m->second == 0) continue;
        const auto p = parents.find(c);
        if (p != parents.end() && p->second > 0) continue;
        if (m->second == 1) continue;
        ++n;
    }
    return n;
}
inline TriggerDrawInventory triggerDrawInventory(const TsLevelObjs& lvl, bool particleNoDraw = false) {
    TriggerDrawInventory n;
    if (!lvl.ok) return n;
    for (const std::string& o : lvl.objs) {
        if (o.compare(0, 7, "1,3608,") == 0) { if (!particleNoDraw) ++n.particles; continue; }
        if (o.compare(0, 7, "1,3016,") == 0) { ++n.follows; continue; }
        if (o.compare(0, 7, "1,1912,") == 0) { ++n.randoms; continue; }
        if (o.compare(0, 7, "1,2068,") == 0) { ++n.advancedRandoms; continue; }
        if (o.compare(0, 7, "1,1268,") != 0) continue;
        const auto f = tsSplit(o, ',');
        for (size_t i = 0; i + 1 < f.size(); i += 2) if (f[i] == "556" && std::strtof(f[i + 1].c_str(), nullptr) != 0.f) { ++n.rangedSpawns; break; }
    }
    if (particleNoDraw) n.particles = drawingParticles(lvl);
    return n;
}
struct SclParams { double sx = 1.0, sy = 1.0, skx = 0.0, sky = 0.0; bool divX = false, divY = false, onlyMove = false, relScale = false, relRot = false; };

inline std::unordered_map<int, SclParams> parseTransforms(const TsLevelObjs& lvl, const TsLines& objrects) {
    std::unordered_map<int, SclParams> out;
    if (!lvl.ok) return out;
    struct Str { double x = 0, y = 0; SclParams p; };
    std::vector<Str> strs;
    for (const std::string& o : lvl.objs) {
        if (o.compare(0, 7, "1,2067,") != 0) continue;
        const auto f = tsSplit(o, ',');
        Str s; bool ok = false;
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            const std::string& k = f[i]; const std::string& v = f[i + 1];
            if (k == "2") s.x = std::atof(v.c_str());
            else if (k == "3") { s.y = std::atof(v.c_str()); ok = true; }
            else if (k == "150") s.p.sx = std::atof(v.c_str());
            else if (k == "151") s.p.sy = std::atof(v.c_str());
            else if (k == "133") s.p.onlyMove = std::atoi(v.c_str()) != 0;
            else if (k == "153") s.p.divX = std::atoi(v.c_str()) != 0;
            else if (k == "154") s.p.divY = std::atoi(v.c_str()) != 0;
            else if (k == "577") s.p.relScale = std::atoi(v.c_str()) != 0;
            else if (k == "452") s.p.relRot = std::atoi(v.c_str()) != 0;
            else if (k == "450") s.p.skx = std::atof(v.c_str());
            else if (k == "451") s.p.sky = std::atof(v.c_str());
        }
        if (ok) strs.push_back(s);
    }
    struct Row { int uid; double cx, cy; };
    std::vector<Row> rows;
    {
        const auto head = tsSplit(tsTrim(objrects.at(0)), ',');
        int cId = -1, cUid = -1, cCx = -1, cCy = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "id") cId = (int)i; if (head[i] == "uid") cUid = (int)i; if (head[i] == "cx") cCx = (int)i; if (head[i] == "cy") cCy = (int)i; }
        for (size_t li = 1; cId >= 0 && cUid >= 0 && li < objrects.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrects.lines[li]), ',');
            if ((int)c.size() <= std::max(std::max(cId, cUid), std::max(cCx, cCy)) || c[(size_t)cId] != "2067") continue;
            rows.push_back({std::atoi(c[(size_t)cUid].c_str()), std::atof(c[(size_t)cCx].c_str()), std::atof(c[(size_t)cCy].c_str())});
        }
    }
    std::unordered_map<int, SclParams> best;
    for (double dy : {0.0, 90.0}) {
        std::unordered_map<int, SclParams> cur; std::unordered_set<int> used;
        for (const Str& s : strs) {
            int bu = -1; double bd = 1e18;
            for (const Row& r : rows) { if (used.count(r.uid)) continue; const double d = std::fabs(r.cx - s.x) + std::fabs(r.cy - (s.y + dy)); if (d < bd) { bd = d; bu = r.uid; } }
            if (bu >= 0 && bd <= 6.0) { used.insert(bu); cur[bu] = s.p; }
        }
        if (cur.size() > best.size()) best = cur;
    }
    return best;
}
inline std::unordered_set<int> parseCountMulti(const TsLevelObjs& lvl, const TsLines& objrects) {
    std::unordered_set<int> out;
    if (!lvl.ok) return out;
    struct Str { double x = 0, y = 0; bool multi = false; };
    std::vector<Str> strs;
    for (const std::string& o : lvl.objs) {
        if (o.compare(0, 7, "1,1611,") != 0) continue;
        const auto f = tsSplit(o, ',');
        Str s; bool ok = false;
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            if (f[i] == "2") s.x = std::atof(f[i + 1].c_str());
            else if (f[i] == "3") { s.y = std::atof(f[i + 1].c_str()); ok = true; }
            else if (f[i] == "104") s.multi = std::atoi(f[i + 1].c_str()) != 0;
        }
        if (ok) strs.push_back(s);
    }
    struct Row { int uid; double cx, cy; };
    std::vector<Row> rows;
    {
        const auto head = tsSplit(tsTrim(objrects.at(0)), ',');
        int cId = -1, cUid = -1, cCx = -1, cCy = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "id") cId = (int)i; if (head[i] == "uid") cUid = (int)i; if (head[i] == "cx") cCx = (int)i; if (head[i] == "cy") cCy = (int)i; }
        for (size_t li = 1; cId >= 0 && cUid >= 0 && li < objrects.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrects.lines[li]), ',');
            if ((int)c.size() <= std::max(std::max(cId, cUid), std::max(cCx, cCy)) || c[(size_t)cId] != "1611") continue;
            rows.push_back({std::atoi(c[(size_t)cUid].c_str()), std::atof(c[(size_t)cCx].c_str()), std::atof(c[(size_t)cCy].c_str())});
        }
    }
    std::unordered_set<int> best;
    for (double dy : {0.0, 90.0}) {
        std::unordered_set<int> cur, used;
        for (const Str& s : strs) {
            int bu = -1; double bd = 1e18;
            for (const Row& r : rows) { if (used.count(r.uid)) continue; const double d = std::fabs(r.cx - s.x) + std::fabs(r.cy - (s.y + dy)); if (d < bd) { bd = d; bu = r.uid; } }
            if (bu >= 0 && bd <= 6.0) { used.insert(bu); if (s.multi) cur.insert(bu); }
        }
        if (cur.size() >= best.size()) best = cur;
    }
    return best;
}struct TrigLoadResult { std::set<int> untracked; bool haveBits = false; std::unordered_map<int, std::vector<int>> groupsOf; std::set<int> pickRun; };

inline TrigLoadResult loadTrigShadow(TrigShadow& S, const TrigLoadOpts& o, const std::vector<TrigTracked>& tracked) {
    TrigLoadResult R;
    const std::string& ref = o.ref;
    const std::string& bitsFile = o.bitsFile;
    const std::string& areaTargetsFile = o.areaTargetsFile;
    const std::string& stopDumpFile = o.stopDumpFile;
    const std::string& extDir = o.extDir;
    const std::unordered_set<int>& firedUids = o.firedUids;
    const int areaPhase = o.areaPhase, spawnPhase = o.spawnPhase, attemptNo = o.attemptNo;
    const bool noArea = o.noArea, noSpawn = o.noSpawn, doubleRotate = o.doubleRotate, screenAreas = o.screenAreas, noWindow = o.noWindow, noChannels = o.noChannels;
    const bool noItemCompare = o.noItemCompare, noAreaEdit = o.noAreaEdit, noUncoveredAreas = o.noUncoveredAreas, noAngleArea = o.noAngleArea, noRotFloat = o.noRotFloat;
    const bool noNestedRemap = o.noNestedRemap, noRemapMainObj = o.noRemapMainObj, noSpawnDelayRemap = o.noSpawnDelayRemap, noBlockers = o.noBlockers;
    std::unordered_map<int, std::vector<int>>& groupsOf = R.groupsOf;
    std::unordered_map<int, SeqParams> seqP;
    std::unordered_map<int, TimerParams> timerP; std::unordered_set<int> timerSteered;
    std::unordered_map<int, RandParams> randP;
    size_t nSeq = 0, nRand = 0, nNamed = 0;
    bool randRun = false;

    const TsLines objrectsFile = tsReadLines(ref + "/objrects.txt");
    TsLevelObjs levelObjs; bool levelObjsRead = false;
    auto lvlObjs = [&]() -> const TsLevelObjs& { if (!levelObjsRead) { levelObjs = tsReadLevelObjs(o.levelString); levelObjsRead = true; } return levelObjs; };
    const TriggerDrawInventory drawInventory = o.levelString.empty() ? TriggerDrawInventory{} : triggerDrawInventory(lvlObjs(), o.particleNoDraw);
    size_t dumpedRanges = 0;
    std::unordered_map<int, long long> rankOf;
    {
        std::ifstream f(ref + "/objgroups.txt");
        std::string line;
        while (std::getline(f, line)) {
            std::istringstream is(line);
            if (line.starts_with("#spawnorder ")) {
                std::string tag;
                int group;
                if (!(is >> tag >> group)) continue;
                std::vector<OrderedSpawnMember> list;
                OrderedSpawnMember member{};
                while (is >> member.uid >> member.x) list.push_back(member);
                S.setOrderedSpawnMembers(group, std::move(list));
                continue;
            }
            int uid;
            if (!(is >> uid)) continue;
            rankOf[uid] = (long long)rankOf.size();
            int g;
            while (is >> g) groupsOf[uid].push_back(g);
        }
    }

    std::set<int> bitsOff;
    std::unordered_map<int, int> cnt;
    bool& haveBits = R.haveBits;
    if (!bitsFile.empty()) {
        std::ifstream f(bitsFile);
        std::string line;
        while (std::getline(f, line)) {
            const auto c = tsSplit(tsTrim(line), ',');
            if (c.empty()) continue;
            if (c[0] == "off" && c.size() > 1) bitsOff.insert(std::atoi(c[1].c_str()));
            else if (c[0] == "cnt" && c.size() > 2) cnt[std::atoi(c[1].c_str())] = std::atoi(c[2].c_str());
            else if (c[0] == "groupbits") haveBits = true;
        }
    }
    std::set<int>& untracked = R.untracked;
    std::set<int> trackedUids;
    for (const TrigTracked& tr : tracked) trackedUids.insert(tr.uid);
    std::unordered_set<int> inObjrects;
    {
        const auto head = tsSplit(tsTrim(objrectsFile.at(0)), ',');
        int cUid = -1;
        for (size_t i = 0; i < head.size(); ++i) if (head[i] == "uid") cUid = (int)i;
        for (size_t li = 1; cUid >= 0 && li < objrectsFile.lines.size(); ++li) { const auto c = tsSplit(tsTrim(objrectsFile.lines[li]), ','); if ((int)c.size() > cUid) inObjrects.insert(std::atoi(c[(size_t)cUid].c_str())); }
    }
    for (const TrigTracked& r0 : tracked) {
        const int uid = r0.uid;
        if (!inObjrects.empty() && !inObjrects.count(uid)) untracked.insert(uid);
        const auto g = groupsOf.find(uid);

        int counter = 0;
        const auto ci = cnt.find(uid);
        if (ci != cnt.end()) counter = ci->second;
        else if (r0.on == 0) counter = -1;
        S.addObject(uid, r0.x, r0.y, r0.rot, counter, g == groupsOf.end() ? std::vector<int>() : g->second, rankOf.count(uid) ? rankOf[uid] : -1);
    }

    {
        const auto head = tsSplit(tsTrim(objrectsFile.at(0)), ',');
        int cUid = -1, cCx = -1, cCy = -1, cRot = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "uid") cUid = (int)i; if (head[i] == "cx") cCx = (int)i; if (head[i] == "cy") cCy = (int)i; if (head[i] == "rot") cRot = (int)i; }
        for (size_t li = 1; cUid >= 0 && li < objrectsFile.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrectsFile.lines[li]), ',');
            if ((int)c.size() <= std::max(std::max(cUid, cCx), std::max(cCy, cRot))) continue;
            const int uid = std::atoi(c[(size_t)cUid].c_str());
            if (trackedUids.count(uid)) continue;
            const auto g = groupsOf.find(uid);
            if (g == groupsOf.end()) continue;
            int counter = 0;
            const auto ci = cnt.find(uid);
            if (ci != cnt.end()) counter = ci->second;
            else for (int gg : g->second) if (bitsOff.count(gg)) --counter;
            S.addObject(uid, std::atof(c[(size_t)cCx].c_str()), std::atof(c[(size_t)cCy].c_str()), std::atof(c[(size_t)cRot].c_str()), counter, g->second, rankOf.count(uid) ? rankOf[uid] : -1);
            untracked.insert(uid);
        }
    }
    {
        const auto head = tsSplit(tsTrim(objrectsFile.at(0)), ',');
        int cUid = -1, cDx = -1, cDy = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "uid") cUid = (int)i; if (head[i] == "boxdx") cDx = (int)i; if (head[i] == "boxdy") cDy = (int)i; }
        for (size_t li = 1; cUid >= 0 && cDx >= 0 && cDy >= 0 && li < objrectsFile.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrectsFile.lines[li]), ',');
            if ((int)c.size() <= std::max(cUid, std::max(cDx, cDy))) continue;
            S.setBoxOffset(std::atoi(c[(size_t)cUid].c_str()), std::atof(c[(size_t)cDx].c_str()), std::atof(c[(size_t)cDy].c_str()));
        }
    }
    {
        const auto head = tsSplit(tsTrim(objrectsFile.at(0)), ',');
        int cUid = -1, cType = -1;
        for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "uid") cUid = (int)i; if (head[i] == "type") cType = (int)i; }
        for (size_t li = 1; cUid >= 0 && cType >= 0 && li < objrectsFile.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrectsFile.lines[li]), ',');
            if ((int)c.size() <= std::max(cUid, cType)) continue;
            S.setObjectType(std::atoi(c[(size_t)cUid].c_str()), std::atoi(c[(size_t)cType].c_str()));
        }
    }
    for (int g : bitsOff) S.setGroupBit(g, false);
    {
        std::ifstream lf(ref + "/levelsettings.txt"); std::string line; int fr = -1, fg = -1, fn = -1;
        while (std::getline(lf, line)) {
            line = tsTrim(line);
            const auto val = [&](const char* key) -> int { const size_t n = std::strlen(key); return line.compare(0, n, key) == 0 ? std::atoi(line.c_str() + n) : -1; };
            const int g1 = val("fixGravityBug="), n1 = val("fixNegativeScale="), r1 = val("fixRadiusCollision=");
            if (r1 >= 0) fr = r1;
            if (g1 >= 0) fg = g1;
            if (n1 >= 0) fn = n1;
        }
        S.rotReplace = fr == 0 && fg == 0 && fn == 0;
    }
    S.areaPhase = areaPhase;
    S.spawnModel = !noSpawn;
    S.spawnGroupBySource = g_spawnBySource == 1;
    S.floatRotate = !doubleRotate;
    S.spawnPhase = spawnPhase;
    S.sectionWindow = !noWindow;
    S.settingsInert = o.settingsInert;
    S.spawnDelayRemap = !noSpawnDelayRemap;
    S.remapMainObj = !noRemapMainObj;
    S.nestedRemap = !noNestedRemap;
    S.rotFloat = !noRotFloat;
    S.uncoveredAreasOn = !noUncoveredAreas;
    std::unordered_map<int, AreaDef> areas;
    std::unordered_map<int, int> areaIndex;
    std::unordered_map<unsigned, int> mapIndex;
    std::vector<std::pair<int, char>> flagUids;
    std::unordered_map<int, unsigned> trigKey;
    if (!areaTargetsFile.empty()) {
        std::ifstream tf(areaTargetsFile);
        std::string line;
        while (std::getline(tf, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream is(line);
            std::string kind;
            is >> kind;
            if (kind == "X" || kind == "K" || kind == "P") { int u; while (is >> u) flagUids.push_back({u, kind[0]}); }
            else if (kind == "T") { int u; unsigned key; if (is >> u >> key) trigKey[u] = key; }
            else if (kind == "M") { unsigned key; int ix, cnt; if (is >> key >> ix >> cnt) mapIndex[key] = ix; }
            else if (kind == "A") {
                int i; is >> i;
                std::vector<int> v;
                int u;
                while (is >> u) v.push_back(u);
                S.addAreaArray(i, std::move(v));
            } else if (kind == "D") {
                int i; is >> i;
                std::unordered_map<int, std::vector<int>> d;
                std::string tok;
                while (is >> tok) {
                    const size_t c = tok.find(':');
                    if (c == std::string::npos) continue;
                    auto& v = d[std::atoi(tok.substr(0, c).c_str())];
                    std::string kids = tok.substr(c + 1);
                    size_t p = 0;
                    while (p < kids.size()) {
                        size_t q = kids.find(',', p);
                        if (q == std::string::npos) q = kids.size();
                        if (q > p) v.push_back(std::atoi(kids.substr(p, q - p).c_str()));
                        p = q + 1;
                    }
                }
                S.addAreaDict(i, std::move(d));
            }
        }
    }
    for (const auto& fu : flagUids) S.setAreaFlag(fu.first, fu.second);
    {

        std::ifstream f(ref + "/areavar.txt");
        if (f) {
            std::string line; std::vector<float> tab(2000, 0.0f); std::unordered_map<int, int> idx; int sections = 0; bool any = false;
            while (std::getline(f, line)) {
                if (!line.empty() && line[0] == '#') { if (++sections > 1) break; continue; }
                char kind[16] = {0}; int a = 0; double b = 0;
                if (std::sscanf(line.c_str(), "%15s %d %lf", kind, &a, &b) != 3) continue;
                if (!std::strcmp(kind, "table")) { if (a >= 0 && a < 2000) { tab[(size_t)a] = (float)b; any = true; } }
                else if (!std::strcmp(kind, "object")) idx[a] = (int)b;
            }
            if (any) S.setVariance(std::move(tab), idx);
        }
    }
    if (!S.varKnown() && !inObjrects.empty()) {

        std::vector<int> us(inObjrects.begin(), inObjrects.end());
        std::sort(us.begin(), us.end());
        std::vector<float> tab(2000);
        uint64_t st = 0;
        for (int j = 0; j < 2000; ++j) { st = st * 0x343fdULL + 0x269ec3ULL; const float r = (float)((st >> 16) & 0x7fffULL); tab[(size_t)j] = 2.0f * (r / 32767.0f) - 1.0f; }
        std::unordered_map<int, int> idx;
        uint64_t s2 = 2531011ULL;
        for (int u : us) { s2 = s2 * 0x343fdULL + 0x269ec3ULL; const float r = (float)((s2 >> 16) & 0x7fffULL); const int v = (int)((r / 32767.0f) * 1900.0f); if (v != 0) idx[u] = v; }
        S.setVariance(std::move(tab), idx);
    }
    {
        std::ifstream f(ref + "/areas.txt");
        std::string line;
        std::getline(f, line);
        const auto head = tsSplit(tsTrim(line), ',');
        std::map<std::string, int> col;
        for (size_t i = 0; i < head.size(); ++i) col[head[i]] = (int)i;
        auto has = [&](const char* n) { return col.count(n) > 0; };
        bool ok = !noArea;
        for (const char* n : {"uid", "id", "target", "special", "center", "dirType", "xy", "inbound", "len", "lenV", "off", "offV", "modFront", "modBack", "deadzone", "moveX", "moveXV", "moveY", "moveYV", "twoDir", "relative", "eInType", "eInRate", "eInBuf", "eOut"}) if (!has(n)) ok = false;
        while (ok && std::getline(f, line)) {
            const auto c = tsSplit(tsTrim(line), ',');
            if ((int)c.size() <= col["eOut"]) continue;
            auto D = [&](const char* n) { return std::atof(c[(size_t)col[n]].c_str()); };
            auto I = [&](const char* n) { return std::atoi(c[(size_t)col[n]].c_str()); };
            if (I("id") == 3008 && o.areaScale && has("scaleX") && has("scaleXV") && has("scaleY") && has("scaleYV")) {
                AreaDef a;
                a.uid = I("uid"); a.target = I("target"); a.special = I("special"); a.center = I("center"); a.dirType = I("dirType"); a.inbound = I("inbound") != 0; a.twoDir = I("twoDir") != 0;
                a.len = D("len"); a.off = D("off"); a.modFront = I("twoDir") ? -std::fabs(D("modFront")) : D("modFront"); a.modBack = D("modBack"); a.deadzone = D("deadzone");
                a.eInType = I("eInType"); a.eInRate = D("eInRate"); a.eInBuf = I("eInBuf");
                a.scaleKind = true; a.scaleX = D("scaleX"); a.scaleY = D("scaleY");
                if (has("offY")) a.offY = D("offY");
                a.lenV = D("lenV"); a.offV = D("offV"); if (has("offYV")) a.offYV = D("offYV");
                const bool shape = (a.dirType == 1 || a.dirType == 2 || (a.dirType == 0 && o.areaRadial && has("offY") && has("offYV") && (D("offYV") == 0 || S.varKnown()))) && (!(a.lenV != 0 || a.offV != 0 || a.offYV != 0) || S.varKnown()) && D("scaleXV") == 0 && D("scaleYV") == 0 && I("relative") == 0 && I("eOut") == 0 && a.eInBuf != -3
                                   && (a.special == -1 || (a.special == 0 && a.center > 0) || (a.special <= -3 && a.special >= -11 && screenAreas)) && (int)a.len > 0;
                if (areaIndex.empty()) for (const auto& tk : trigKey) { const auto mi = mapIndex.find(tk.second); if (mi != mapIndex.end()) areaIndex[tk.first] = mi->second; }
                if (shape && !areaTargetsFile.empty() && areaIndex.count(a.uid) && areaIndex[a.uid] < 1) { a.index = 0; areas[a.uid] = a; S.addArea(a); continue; }
            }
            if (I("id") != 3006) {
                const int aid = I("id");
                if ((aid == 3007 || aid == 3008) && !areaTargetsFile.empty()) {
                    if (areaIndex.empty()) for (const auto& tk : trigKey) { const auto mi = mapIndex.find(tk.second); if (mi != mapIndex.end()) areaIndex[tk.first] = mi->second; }
                    const auto ai = areaIndex.find(I("uid"));
                    if (ai != areaIndex.end()) S.addUncoveredArea(ai->first, ai->second);
                }
                continue;
            }
            AreaDef a;
            a.uid = I("uid"); a.target = I("target"); a.special = I("special"); a.center = I("center"); a.dirType = I("dirType"); a.inbound = I("inbound") != 0; a.twoDir = I("twoDir") != 0;
            a.len = D("len"); a.off = D("off"); a.modFront = I("twoDir") ? -std::fabs(D("modFront")) : D("modFront");    a.modBack = D("modBack"); a.deadzone = D("deadzone"); a.moveX = D("moveX"); a.moveY = D("moveY");
            a.eInType = I("eInType"); a.eInRate = D("eInRate"); a.eInBuf = I("eInBuf");
            const bool eOutCols = has("eOutType") && has("eOutRate") && has("eOutBuf");
            if (o.areaEOut && eOutCols && I("eOut") != 0) { a.eOutOn = true; a.eOutType = I("eOutType"); a.eOutRate = D("eOutRate"); a.eOutBuf = I("eOutBuf"); }
            const bool hasRel = has("relative") && has("relFade") && has("offY") && has("offYV");
            if (hasRel) { a.offY = D("offY"); a.relative = I("relative") != 0; a.relFade = D("relFade"); }
            a.lenV = D("lenV"); a.offV = D("offV"); a.moveXV = D("moveXV"); a.moveYV = D("moveYV");
            if (has("offYV")) a.offYV = D("offYV");
            if (has("moveDistV")) a.moveDistV = D("moveDistV");
            if (has("angleV")) a.angleV = D("angleV");
            const bool varFine = !a.anyVar() || S.varKnown();

            const bool relShape = !noAngleArea && hasRel && a.dirType == 0 && I("relative") != 0 && I("xy") == 0 && (D("moveDist") != 0 || a.moveDistV != 0) && varFine && (o.areaXy0 || (D("moveX") == 0 && D("moveY") == 0));
            const bool angleShape = relShape || (!noAngleArea && I("xy") == 0 && (D("angle") == 0 || o.areaAngle) && varFine && (D("moveDist") != 0 || a.moveDistV != 0) && (o.areaXy0 || (D("moveX") == 0 && D("moveY") == 0)));
            if (angleShape) { a.angleMode = true; a.moveDist = D("moveDist"); a.angle = relShape ? 0.0 : D("angle"); }
            const bool dirOk = a.dirType == 1 || a.dirType == 2 || (a.dirType == 0 && hasRel && o.areaRadial && (D("offYV") == 0 || S.varKnown()));
            const bool shape = dirOk && (I("xy") == 1 || angleShape) && varFine && (I("relative") == 0 || relShape) && (I("eOut") == 0 || a.eOutOn) && a.eOutBuf != -3
                               && (a.special == -1 || (a.special == 0 && a.center > 0) || (a.special <= -3 && a.special >= -11 && screenAreas)) && a.eInBuf != -3 && (int)a.len > 0;
            {
                std::string w;
                if (!(a.dirType == 1 || a.dirType == 2)) w += "+dir" + std::to_string(a.dirType);
                if (I("xy") != 1 && !angleShape) w += "+angle";
                if (D("lenV") != 0 || D("offV") != 0 || D("moveXV") != 0 || D("moveYV") != 0) w += "+variation";
                if (I("relative") != 0) w += "+relative";
                if (I("eOut") != 0 && !a.eOutOn) w += "+eOut";
                if (!(a.special == -1 || (a.special == 0 && a.center > 0) || (a.special <= -3 && a.special >= -11))) w += "+centre" + std::to_string(a.special);
                if (a.eInBuf == -3) w += "+easeUnknown";
                if ((int)a.len <= 0) w += "+len0";
                g_areaWhy[a.uid] = w;
            }

            if (!shape && has("moveDist") && has("moveDistV") && D("moveDist") == 0 && D("moveDistV") == 0 && D("moveX") == 0 && D("moveXV") == 0 && D("moveY") == 0 && D("moveYV") == 0) {
                S.addNoopTrigger(a.uid);
                { if (areaIndex.empty()) for (const auto& tk : trigKey) { const auto mi = mapIndex.find(tk.second); if (mi != mapIndex.end()) areaIndex[tk.first] = mi->second; }
                  const auto xi = areaIndex.find(a.uid); if (!areaTargetsFile.empty() && xi != areaIndex.end()) S.noteNoopIndex(a.uid, xi->second); }
                g_areaWhy[a.uid] = "+nodisplacement";
                continue;
            }
            if (areaIndex.empty()) for (const auto& tk : trigKey) { const auto mi = mapIndex.find(tk.second); if (mi != mapIndex.end()) areaIndex[tk.first] = mi->second; }
            if (shape && !areaTargetsFile.empty() && areaIndex.count(a.uid)) {
                a.index = areaIndex[a.uid];
                if (S.areaTablesFor(a.index)) { areas[a.uid] = a; S.addArea(a); }
            }
            if (!areas.count(a.uid) && !areaTargetsFile.empty() && areaIndex.count(a.uid)) S.addUncoveredArea(a.uid, areaIndex[a.uid]);
            if (g_areaWhy[a.uid].empty() && !areas.count(a.uid)) g_areaWhy[a.uid] = (areaTargetsFile.empty() || !areaIndex.count(a.uid)) ? "+notargets" : "+notables";
        }
    }
    std::unordered_map<int, std::pair<int, bool>> stopModes;
    if (!stopDumpFile.empty()) {
        std::ifstream sf(stopDumpFile);
        std::string sl;
        std::getline(sf, sl);
        while (std::getline(sf, sl)) {
            const auto c = tsSplit(tsTrim(sl), ',');
            if (c.size() < 6 || c[1] != "1616") continue;
            stopModes[std::atoi(c[0].c_str())] = {std::atoi(c[3].c_str()), c[4] != "0"};
        }
    }

    struct ExtRow { int actgrp = 0, cpp = 0, onexit = 0; int id = 0, ord = 0, chan = 0, spawn = 0, touch = 0, tp1 = 0, tp2 = 0, mva = 0, target = 0, center = 0, item1 = 0, item2 = 0, i1mode = 0, i2mode = 0, tmode = 0, res1 = 0, res2 = 0, res3 = 0, rnd1 = 0, rnd2 = 0, sgn1 = 0, sgn2 = 0; double cx = 0, cy = 0, mod1 = 0, mod2 = 0, tol = 0; bool followCol = false; double flx = 0, fly = 0; std::vector<unsigned> raw; };
    std::unordered_map<int, ExtRow> extRows;
    if (!extDir.empty()) {
        std::ifstream ef(extDir + "/trigext.txt");
        std::string el;
        if (ef && std::getline(ef, el)) {
            const auto eh = tsSplit(tsTrim(el), ',');
            std::map<std::string, int> ec;
            for (size_t i = 0; i < eh.size(); ++i) ec[eh[i]] = (int)i;
            bool eok = true;
            for (const char* n : {"uid", "id", "cx", "cy", "ord", "chan", "spawn", "touch", "tp1", "tp2", "mva"}) if (!ec.count(n)) eok = false;
            while (eok && std::getline(ef, el)) {
                const auto c = tsSplit(tsTrim(el), ',');
                if ((int)c.size() < (int)eh.size()) continue;
                ExtRow r;
                r.id = std::atoi(c[(size_t)ec["id"]].c_str()); r.cx = std::atof(c[(size_t)ec["cx"]].c_str()); r.cy = std::atof(c[(size_t)ec["cy"]].c_str());
                r.ord = std::atoi(c[(size_t)ec["ord"]].c_str()); r.chan = std::atoi(c[(size_t)ec["chan"]].c_str()); r.spawn = std::atoi(c[(size_t)ec["spawn"]].c_str()); r.touch = std::atoi(c[(size_t)ec["touch"]].c_str());
                if (ec.count("target") && ec.count("center") && ec.count("item1") && ec.count("tol")) {
                    r.target = std::atoi(c[(size_t)ec["target"]].c_str()); r.center = std::atoi(c[(size_t)ec["center"]].c_str());
                    r.item1 = std::atoi(c[(size_t)ec["item1"]].c_str()); r.item2 = std::atoi(c[(size_t)ec["item2"]].c_str()); r.i1mode = std::atoi(c[(size_t)ec["i1mode"]].c_str()); r.i2mode = std::atoi(c[(size_t)ec["i2mode"]].c_str());
                    r.mod1 = std::atof(c[(size_t)ec["mod1"]].c_str()); r.mod2 = std::atof(c[(size_t)ec["mod2"]].c_str()); r.tol = std::atof(c[(size_t)ec["tol"]].c_str());
                    r.res1 = std::atoi(c[(size_t)ec["res1"]].c_str()); r.res2 = std::atoi(c[(size_t)ec["res2"]].c_str()); r.res3 = std::atoi(c[(size_t)ec["res3"]].c_str());
                    r.rnd1 = std::atoi(c[(size_t)ec["rnd1"]].c_str()); r.rnd2 = std::atoi(c[(size_t)ec["rnd2"]].c_str()); r.sgn1 = std::atoi(c[(size_t)ec["sgn1"]].c_str()); r.sgn2 = std::atoi(c[(size_t)ec["sgn2"]].c_str());
                }
                if (ec.count("tgtmode")) r.tmode = std::atoi(c[(size_t)ec["tgtmode"]].c_str());
                if (ec.count("itemraw") && c[(size_t)ec["itemraw"]] != "-") for (const std::string& h : tsSplit(c[(size_t)ec["itemraw"]], ':')) r.raw.push_back((unsigned)std::strtoul(h.c_str(), nullptr, 16));
                if (ec.count("flxmod") && ec.count("flymod") && c[(size_t)ec["flxmod"]] != "-" && c[(size_t)ec["flymod"]] != "-") { r.followCol = true; r.flx = std::atof(c[(size_t)ec["flxmod"]].c_str()); r.fly = std::atof(c[(size_t)ec["flymod"]].c_str()); }
                if (ec.count("actgrp")) r.actgrp = std::atoi(c[(size_t)ec["actgrp"]].c_str());
                if (ec.count("cpp")) r.cpp = std::atoi(c[(size_t)ec["cpp"]].c_str());
                if (ec.count("onexit")) r.onexit = std::atoi(c[(size_t)ec["onexit"]].c_str());
                if (ec.count("item1") && ec.count("item2")) { r.item1 = std::atoi(c[(size_t)ec["item1"]].c_str()); r.item2 = std::atoi(c[(size_t)ec["item2"]].c_str()); }
                r.tp1 = std::atoi(c[(size_t)ec["tp1"]].c_str()); r.tp2 = std::atoi(c[(size_t)ec["tp2"]].c_str()); r.mva = std::atoi(c[(size_t)ec["mva"]].c_str());
                extRows[std::atoi(c[(size_t)ec["uid"]].c_str())] = r;
            }
        }
    }
    const bool haveExt = !extRows.empty();

    std::set<int> compareOk;

    std::set<int> itemUnknown, runPk, runEd, runPs;
    if (haveExt && !noItemCompare) {
        auto raw = [](const ExtRow& r, size_t i) -> unsigned { return i < r.raw.size() ? r.raw[i] : 0u; };
        auto flagByte = [&](const ExtRow& r, size_t w, int b) -> int { return (int)((raw(r, w) >> (8 * b)) & 0xffu); };
        for (const auto& kv : extRows) if (kv.second.id == 3614) itemUnknown.insert(kv.second.item1);

        auto readHad = [&](int mode, int item) { return mode == 5 || (mode == 1 && !itemUnknown.count(item)); };

        auto usedItem = [](int mode, int item) { return !(mode == 0 || (item < 1 && (unsigned)(mode - 3) > 1u)); };
        std::set<int> bad;

        std::set<int> restless;
        if (o.pickTok) for (const auto& kv : extRows) switch (kv.second.id) { case 901: case 1049: case 1594: case 1611: case 1811: case 1815: case 1346: case 1347: case 1814: case 2067: case 3006: case 3007: case 3008: case 3009: case 3010: case 3016: case 3033: restless.insert(kv.second.target); break; default: break; }
        auto stays = [&](int uid) { const auto g = groupsOf.find(uid); if (g != groupsOf.end()) for (int h : g->second) if (restless.count(h)) return false; return true; };
        if (attemptNo != 1)
            for (const auto& kv : extRows) if (kv.second.id == 3641 && flagByte(kv.second, 13, 0) != 0) itemUnknown.insert(kv.second.item1);
        for (bool changed = true; changed;) {
            changed = false;
            for (const auto& kv : extRows) {
                const ExtRow& r = kv.second;
                if (r.id != 1817 && r.id != 3619 && r.id != 3641) continue;
                if (bad.count(kv.first)) continue;
                bool ok = r.touch == 0 || (o.pickTok && r.id == 1817 && r.spawn == 0 && stays(kv.first));
                if (r.id == 1817) {
                    const int mode = (int)raw(r, 1);
                    ok = ok && r.raw.size() >= 4 && mode >= 0 && mode <= 2;
                    const bool override = flagByte(r, 2, 1) != 0;
                    if (ok && (mode != 0 || !override) && itemUnknown.count(r.item1)) ok = false;
                } else if (r.id == 3619) {
                    const int tm = r.tmode < 1 ? 1 : r.tmode;
                    ok = ok && tm == 1;
                    const bool u1 = usedItem(r.i1mode, r.item1), u2 = usedItem(r.i2mode, r.item2);
                    if (ok && u1 && !readHad(r.i1mode, r.item1)) ok = false;
                    if (ok && u2 && !readHad(r.i2mode, r.item2)) ok = false;
                    if (ok && r.res1 != 0 && itemUnknown.count(r.target)) ok = false;
                } else {
                    ok = ok && r.raw.size() >= 14 && flagByte(r, 13, 3) == 0;
                    if (ok && flagByte(r, 13, 1) != 0 && flagByte(r, 13, 2) != 0) for (const auto& kv2 : extRows) if (kv2.second.id == 3641 && bad.count(kv2.first)) ok = false;
                }
                if (!ok) {
                    bad.insert(kv.first); changed = true;
                    if (r.id == 1817 || r.id == 3641) itemUnknown.insert(r.item1);
                    else if (r.id == 3619) itemUnknown.insert(r.target);
                    if (r.id == 3641) for (const auto& kv2 : extRows) if (kv2.second.id == 3641) itemUnknown.insert(kv2.second.item1);
                }
            }
        }
        for (const auto& kv : extRows) {
            const ExtRow& r = kv.second;
            if (bad.count(kv.first)) continue;
            if (r.id == 1817) runPk.insert(kv.first); else if (r.id == 3619) runEd.insert(kv.first); else if (r.id == 3641) runPs.insert(kv.first);
            if (o.pickTok && r.id == 1817 && r.touch != 0 && r.spawn == 0) R.pickRun.insert(kv.first);
        }
        for (const auto& kv : extRows) {
            const ExtRow& r = kv.second;
            if (r.id != 3620) continue;
            const int m1 = r.i1mode < 1 ? 1 : r.i1mode;
            const bool use2 = !(r.i2mode == 0 || (r.item2 < 1 && (unsigned)(r.i2mode - 3) > 1u));
            if (readHad(m1, r.item1) && (!use2 || readHad(r.i2mode, r.item2))) compareOk.insert(kv.first);
        }
    }
    bool haveAreaFx = false;
    if (haveExt) {
        std::ifstream af(extDir + "/areaeffect.txt");
        std::unordered_map<int, int> fx;
        std::string al;
        if (af && std::getline(af, al)) {
            while (std::getline(af, al)) { const auto c = tsSplit(tsTrim(al), ','); if (c.size() >= 3) fx[std::atoi(c[0].c_str())] = std::atoi(c[2].c_str()); }
            haveAreaFx = !fx.empty();
            S.setAreaEffectIds(fx);
        }
    }
    bool collisionBlocksLoaded = false;
    std::vector<int> contactIds;
    if (o.collision) {
        std::ifstream cf(ref + "/collblocks.txt");
        std::unordered_map<int, int> bid;
        std::string cl;
        while (cf && std::getline(cf, cl)) { const auto c = tsSplit(tsTrim(cl), ','); if (c.size() >= 2 && c[0] != "uid") bid[std::atoi(c[0].c_str())] = std::atoi(c[1].c_str()); }
        if (!bid.empty()) {
            const auto head = tsSplit(tsTrim(objrectsFile.at(0)), ',');
            int cUid = -1, cW = -1, cH = -1;
            for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "uid") cUid = (int)i; if (head[i] == "w") cW = (int)i; if (head[i] == "h") cH = (int)i; }
            std::map<int, std::pair<double, double>> sz;
            for (size_t li = 1; cUid >= 0 && cW >= 0 && cH >= 0 && li < objrectsFile.lines.size(); ++li) {
                const auto c = tsSplit(tsTrim(objrectsFile.lines[li]), ',');
                if ((int)c.size() <= std::max(cUid, std::max(cW, cH))) continue;
                const int u = std::atoi(c[(size_t)cUid].c_str());
                if (bid.count(u)) sz[u] = {std::atof(c[(size_t)cW].c_str()), std::atof(c[(size_t)cH].c_str())};
            }

            std::vector<std::pair<long long, int>> order;
            for (const auto& kv : bid) order.push_back({rankOf.count(kv.first) ? rankOf[kv.first] : (long long)kv.first + (1LL << 40), kv.first});
            std::sort(order.begin(), order.end());
            for (const auto& ou : order) { const auto z = sz.find(ou.second); if (z != sz.end()) S.addCollisionBlock(ou.second, bid[ou.second], z->second.first, z->second.second); }
            collisionBlocksLoaded = !S.collBlocks.empty();
            S.collisionModel = collisionBlocksLoaded;
            std::printf("collision: %zu collision blocks from collblocks.txt\n", S.collBlocks.size());
        }
    }
    std::set<int> editOkUid;
    if (haveExt && !noAreaEdit) {
        std::ifstream ef(extDir + "/areaedit.txt");
        std::string el;
        if (ef && std::getline(ef, el)) {
            const auto eh = tsSplit(tsTrim(el), ',');
            std::map<std::string, int> ec;
            for (size_t i = 0; i < eh.size(); ++i) ec[eh[i]] = (int)i;
            bool eok = true;
            for (const char* n : {"uid", "id", "target", "useeffectid", "dur", "intype", "inrate", "inbuf", "raw740"}) if (!ec.count(n)) eok = false;
            while (eok && std::getline(ef, el)) {
                const auto c = tsSplit(tsTrim(el), ',');
                if ((int)c.size() < (int)eh.size()) continue;
                AreaEdit e;
                e.uid = std::atoi(c[(size_t)ec["uid"]].c_str()); e.target = std::atoi(c[(size_t)ec["target"]].c_str()); e.useEffect = std::atoi(c[(size_t)ec["useeffectid"]].c_str()) != 0;
                e.dur = (float)std::atof(c[(size_t)ec["dur"]].c_str()); e.type = std::atoi(c[(size_t)ec["intype"]].c_str()); e.rate = (float)std::atof(c[(size_t)ec["inrate"]].c_str()); e.buf = std::atoi(c[(size_t)ec["inbuf"]].c_str());
                std::vector<unsigned> w;
                for (const std::string& h : tsSplit(c[(size_t)ec["raw740"]], ':')) w.push_back((unsigned)std::strtoul(h.c_str(), nullptr, 16));
                auto word = [&](unsigned off) -> unsigned { const size_t k = (off - 0x740u) / 4u; return k < w.size() ? w[k] : 0u; };
                auto isF = [](unsigned v) { float f; std::memcpy(&f, &v, 4); return f == -99.0f; };

                struct Slot { int idx; unsigned off; bool flt; bool kept; };
                static const Slot slots[] = {{0, 0x744, false, true}, {1, 0x748, false, false}, {2, 0x74c, false, true}, {3, 0x750, false, false}, {4, 0x7c8, true, false}, {5, 0x7cc, true, false}, {6, 0x7f0, true, true},
                                             {7, 0x75c, false, false}, {8, 0x760, false, false}, {9, 0x774, false, false}, {10, 0x778, false, false}, {11, 0x7a8, false, true}, {12, 0x7ac, false, false}, {13, 0x7b0, false, true},
                                             {14, 0x7b4, false, false}, {15, 0x764, true, false}, {16, 0x768, true, false}, {17, 0x76c, true, false}, {18, 0x770, true, false}, {19, 0x7dc, true, false}, {20, 0x7e0, true, false},
                                             {21, 0x7d0, true, false}, {22, 0x7d4, true, false}, {23, 0x7e4, true, false}, {24, 0x7e8, true, false}, {25, 0x754, false, false}, {26, 0x758, false, false}, {27, 0x78c, true, false}};
                bool ok = true;
                for (const Slot& s : slots) {
                    const unsigned v = word(s.off);
                    const bool unset = s.flt ? isF(v) : (int)v == -99;
                    if (unset) continue;
                    const bool wide = o.areaEditWide && (s.idx == 7 || s.idx == 15 || s.idx == 17 || (s.idx >= 21 && s.idx <= 25) || s.idx == 27);
                    if (!s.kept && !wide) { ok = false; continue; }
                    float fv;
                    if (s.flt) std::memcpy(&fv, &v, 4); else fv = (float)(int)v;
                    e.fields.push_back({s.idx, fv});
                }
                if ((word(0x7ec) & 0xff00u) && !o.areaEditWide) ok = false;
                std::sort(e.fields.begin(), e.fields.end());
                S.addAreaEditInfo(e.uid, e.target, e.useEffect);
                if (ok) { S.addAreaEdit(e); editOkUid.insert(e.uid); }
            }
        }
    }
    if (!haveAreaFx) {
        std::ifstream af(ref + "/areafx.txt");
        std::unordered_map<int, int> fx;
        std::string al;
        if (af && std::getline(af, al)) {
            while (std::getline(af, al)) { const auto c = tsSplit(tsTrim(al), ','); if (c.size() >= 2) fx[std::atoi(c[0].c_str())] = std::atoi(c[1].c_str()); }
            haveAreaFx = !fx.empty();
            S.setAreaEffectIds(fx);
        }
    }

    std::set<int> itemsWrittenElsewhere;
    if (o.items) {
        auto scan = [&](const std::string& file, bool trigRows) {
            std::ifstream f(file); std::string line; std::getline(f, line);
            const auto head = tsSplit(tsTrim(line), ','); int cId = -1, cIt = -1, cIt2 = -1;
            for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "id") cId = (int)i; if (head[i] == "item") cIt = (int)i; if (head[i] == "item2") cIt2 = (int)i; }
            while (cId >= 0 && cIt >= 0 && std::getline(f, line)) {
                const auto c = tsSplit(tsTrim(line), ',');
                if ((int)c.size() <= std::max(cId, std::max(cIt, cIt2))) continue;
                const int id = std::atoi(c[(size_t)cId].c_str());
                if (trigRows ? (id == 3619 || id == 3641) : id == 1817) { itemsWrittenElsewhere.insert(std::atoi(c[(size_t)cIt].c_str())); if (cIt2 >= 0 && trigRows) itemsWrittenElsewhere.insert(std::atoi(c[(size_t)cIt2].c_str())); }
            }
        };
        scan(ref + "/triggers.txt", true); scan(ref + "/items.txt", false);
    }
    std::unordered_set<int> cntMultiSet;
    if (o.items && !o.levelString.empty()) cntMultiSet = parseCountMulti(lvlObjs(), objrectsFile);
    std::unordered_map<int, SclParams> sclP;
    if (o.scaleTrig && !o.levelString.empty()) sclP = parseTransforms(lvlObjs(), objrectsFile);
    {
        std::ifstream f(ref + "/triggers.txt");
        std::string line;
        std::getline(f, line);
        const auto head = tsSplit(tsTrim(line), ',');
        std::map<std::string, int> col;
        for (size_t i = 0; i < head.size(); ++i) col[head[i]] = (int)i;
        auto need = [&](const char* n) { return col.count(n) ? col[n] : -1; };
        const int cUid = need("uid"), cId = need("id"), cCx = need("cx"), cTarget = need("target"), cCenter = need("center"), cTouch = need("touch"), cSpawn = need("spawn"), cDur = need("dur"),
                  cOx = need("ox"), cOy = need("oy"), cEase = need("ease"), cRate = need("erate"), cDeg = need("deg"), cT360 = need("t360"), cChan = need("chan"), cTogon = need("togon"), cActgrp = need("actgrp"),
                  cItem = need("item"), cCount = need("count"), cCmode = need("cmode"), cActg = need("actgrp"), cLx = need("lockx"), cLy = need("locky"), cLcx = need("lockcamx"), cLcy = need("lockcamy"), cLrot = need("lockrot"), cMmx = need("movemodx"), cMmy = need("movemody"),
                  cCy2 = need("cy"), cSdelay = need("sdelay"), cSrange = need("srange"), cSord = need("sord"), cSordd = need("sordd"), cOrd = need("ord"), cRemap = need("remap"), cResetRemap = need("resetremap"), cSilent = need("silent"),
                  cCtrobj = need("ctrobj"), cMvtgt = need("mvtgt"), cMvaxis = need("mvaxis"), cTmodctr = need("tmodctr"), cDynmode = need("dynmode"), cDirdist = need("dirdist"), cEvents = need("events"), cEvx = need("evextra");
        while (std::getline(f, line)) {
            const auto c = tsSplit(tsTrim(line), ',');
            if ((int)c.size() <= cLcy) continue;
            auto I = [&](int k) { return k >= 0 ? std::atoi(c[(size_t)k].c_str()) : 0; };
            auto D = [&](int k) { return k >= 0 ? std::atof(c[(size_t)k].c_str()) : 0.0; };
            TrigDef t;
            t.uid = I(cUid); t.id = I(cId); t.areaOk = areas.count(t.uid) > 0; t.target = I(cTarget); t.center = I(cCenter); t.chan = I(cChan); t.touch = I(cTouch); t.spawn = I(cSpawn);
            t.togon = cTogon >= 0 ? std::atoi(c[(size_t)cTogon].c_str()) : -1;
            if (t.id == 3619 || t.id == 3641 || t.id == 1817) { if (runEd.count(t.uid) || runPk.count(t.uid) || runPs.count(t.uid)) continue; }
            if (t.id == 2067) { const auto sp = sclP.find(t.uid); if (sp != sclP.end() && !sp->second.onlyMove && sp->second.skx == 0.0 && sp->second.sky == 0.0) { t.sclOk = true; t.sclRel = sp->second.relScale; t.sclX = sp->second.sx == 0.0 ? 1.0 : sp->second.sx; t.sclY = sp->second.sy == 0.0 ? 1.0 : sp->second.sy; if (sp->second.divX) t.sclX = 1.0 / t.sclX; if (sp->second.divY) t.sclY = 1.0 / t.sclY; } }
            if (o.pickup && t.id == 1594 && t.touch && cActgrp >= 0) t.togon = I(cActgrp) != 0 ? 1 : 0;
            if (t.id == 1594 && t.touch && cActgrp >= 0) t.actgrpCol = I(cActgrp) != 0 ? 1 : 0;
            { const int cSponly = need("sponly"); if (t.id == 1594 && t.touch && cSponly >= 0 && I(cSponly) == 1) t.spawnOnly = true; }
            if (o.items && (t.id == 1611 || t.id == 1811) && cItem >= 0 && cCount >= 0 && cActg >= 0 && (t.id == 1611 || cCmode >= 0)) { t.cntItem = I(cItem); t.cntCount = I(cCount); t.cntMode = t.id == 1811 ? I(cCmode) : 0; t.cntAct = I(cActg) != 0; t.cntMulti = cntMultiSet.count(t.uid) > 0; t.cntOk = !t.touch && !(haveExt && !noItemCompare ? itemUnknown.count(t.cntItem) > 0 : itemsWrittenElsewhere.count(t.cntItem) > 0); }
            t.ease = I(cEase); t.t360 = I(cT360);
            t.cx = D(cCx); t.cy = D(cCy2); t.dur = D(cDur); t.ox = D(cOx); t.oy = D(cOy); t.erate = D(cRate); t.deg = D(cDeg);
            t.lockPlayer = I(cLx) != 0 || I(cLy) != 0;
            t.lockPX = I(cLx) != 0; t.lockPY = I(cLy) != 0;
            t.modX = D(cMmx) == 0.0 ? 1.0 : (double)(float)D(cMmx); t.modY = D(cMmy) == 0.0 ? 1.0 : (double)(float)D(cMmy);
            if (o.follow && t.id == 1347 && t.center > 0 && t.target > 0) {
                const auto xi = extRows.find(t.uid);
                if (xi != extRows.end() && xi->second.followCol) { t.fMx = (double)(float)xi->second.flx; t.fMy = (double)(float)xi->second.fly; t.followOk = true; }
            }
            t.lockCam = I(cLcx) != 0 || I(cLcy) != 0;
        t.lockCX = I(cLcx) != 0; t.lockCY = I(cLcy) != 0; t.camLockOk = o.camLock;
            t.lockrot = I(cLrot) != 0;
            t.sdelay = D(cSdelay); t.sord = I(cSord) != 0; t.sordd = I(cSordd) != 0; t.ord = I(cOrd); t.silent = I(cSilent) != 0; t.remap = cRemap >= 0 && c[(size_t)cRemap] != "-" && !c[(size_t)cRemap].empty();
            if (t.id == 1268) {
                if (cSrange >= 0 && cSrange < (int)c.size() && !c[(size_t)cSrange].empty()) {
                    const char* range = c[(size_t)cSrange].c_str();
                    char* end = nullptr;
                    const float parsed = std::strtof(range, &end);
                    t.srangeUnknown = end == range || *end || !std::isfinite(parsed);
                    if (!t.srangeUnknown) { t.srange = parsed; if (parsed != 0.f) ++dumpedRanges; }
                } else {
                    t.srangeUnknown = drawInventory.rangedSpawns != 0;
                }
            }
            if (t.id == 1268 && cResetRemap >= 0 && cResetRemap < (int)c.size()) {
                const std::string& reset = c[(size_t)cResetRemap];
                if (reset == "0" || reset == "1") t.resetRemap = I(cResetRemap);
            }
            t.ctrCol = cCtrobj >= 0; t.ctrObj = I(cCtrobj);
            if (t.id == 3604 && cEvents >= 0 && cEvx >= 0 && (int)c.size() > std::max(cEvents, cEvx)) {
                const std::string& es = c[(size_t)cEvents];
                if (es != "-") for (size_t p = 0; p < es.size();) { const size_t q = es.find(';', p); t.evList.push_back(std::atoi(es.c_str() + p)); if (q == std::string::npos) break; p = q + 1; }
                int x1 = 0, x2 = 0; std::sscanf(c[(size_t)cEvx].c_str(), "%d:%d", &x1, &x2);
                t.evKey = x1 * 10000 + x2;
                t.evOk = !t.touch && !t.evList.empty() && x1 == 0 && x2 == 0 && t.target != 0;
            }
            t.areaStopOk = t.id == 3024 && haveAreaFx;
            t.editOk = t.id >= 3011 && t.id <= 3015 && editOkUid.count(t.uid) > 0;
            if (haveExt) { const auto xi = extRows.find(t.uid); if (xi != extRows.end()) { t.mvaCol = true; t.mvaObj = xi->second.mva; t.tpCol = true; t.tpPlayer = xi->second.tp1 != 0 || xi->second.tp2 != 0; } }
            if (t.id == 3620 && haveExt) {
                const auto xi = extRows.find(t.uid);
                if (xi != extRows.end()) {
                    const ExtRow& r = xi->second;
                    t.i1mode = r.i1mode; t.i2mode = r.i2mode; t.item1 = r.item1; t.item2 = r.item2; t.mod1 = (float)r.mod1; t.mod2 = (float)r.mod2; t.tol = (float)r.tol;
                    t.res1 = r.res1; t.res2 = r.res2; t.res3 = r.res3; t.rnd1 = r.rnd1; t.rnd2 = r.rnd2; t.sgn1 = r.sgn1; t.sgn2 = r.sgn2; t.itemCmp = compareOk.count(t.uid) > 0;
                }
            }
            if (t.id == 1815 && haveExt && collisionBlocksLoaded) {
                const auto xi = extRows.find(t.uid);
                if (xi != extRows.end()) { t.collA = xi->second.item1; t.collB = xi->second.item2; t.collActivate = xi->second.actgrp != 0; t.collOk = true; }
                if (g_collEvent && xi != extRows.end() && (xi->second.tp1 || xi->second.tp2 || xi->second.cpp)) {
                    t.collPlayer = xi->second.tp1 && !xi->second.cpp;
                    t.collOk = t.collPlayer;
                    if (t.collPlayer) {
                        t.collA = 10000; t.collOnExit = xi->second.onexit != 0;
                        if (std::find(contactIds.begin(), contactIds.end(), t.collB) == contactIds.end()) {
                            if ((int)contactIds.size() < dp::gdev::kCollSlots) contactIds.push_back(t.collB);
                            else { t.collOk = false; t.collPlayer = false; std::printf("collision: --collevent: more than %d block IDs, trigger %d is not run\n", dp::gdev::kCollSlots, t.uid); }
                        }
                    }
                }
            }
            t.mvtgt = I(cMvtgt) > 0; t.mvaxis = I(cMvaxis); t.tmodctr = I(cTmodctr); t.dynmode = I(cDynmode) > 0; t.dirDist = D(cDirdist);
            if (t.remap) {
                for (const std::string& e : tsSplit(c[(size_t)cRemap], ';')) {
                    const auto q = tsSplit(e, ':');
                    if (q.size() >= 3) t.remapTo.push_back({std::atoi(q[0].c_str()), std::atoi(q[2].c_str())});
                }
            }
            t.remapOk = o.remapChain && t.id == 1268 && t.remap && !t.remapTo.empty();
            if (t.id == 1616) { const auto sm = stopModes.find(t.uid); if (sm != stopModes.end()) { t.stopMode = sm->second.first; t.stopCtrl = sm->second.second; } }
            if (t.id == 3022) continue;
            S.addTrigger(t);
        }
    }
    {
        const auto head = tsSplit(tsTrim(objrectsFile.at(0)), ',');
        std::map<std::string, int> col;
        for (size_t i = 0; i < head.size(); ++i) col[head[i]] = (int)i;
        bool ok = true;

        std::map<int, std::tuple<int, int, int>> rgSw;
        std::map<int, int> rgOrd;
        if (!noChannels) {
            std::ifstream rf(ref + "/rotgameplay.txt");
            if (rf) {
                std::string rl;
                std::getline(rf, rl);
                const auto rh = tsSplit(tsTrim(rl), ',');
                std::map<std::string, int> rc;
                for (size_t i = 0; i < rh.size(); ++i) rc[rh[i]] = (int)i;
                if (rc.count("uid") && rc.count("swarm") && rc.count("swch") && rc.count("chanOnly")) {
                    S.setChannelModel(true);
                    while (std::getline(rf, rl)) {
                        const auto c = tsSplit(tsTrim(rl), ',');
                        if (rc.count("ord") && (int)c.size() > rc["ord"] && (int)c.size() > rc["uid"]) rgOrd[std::atoi(c[(size_t)rc["uid"]].c_str())] = std::atoi(c[(size_t)rc["ord"]].c_str());
                        if ((int)c.size() <= rc["swch"] || c[(size_t)rc["swarm"]] == "-") continue;
                        rgSw[std::atoi(c[(size_t)rc["uid"]].c_str())] = std::make_tuple(std::atoi(c[(size_t)rc["swarm"]].c_str()), std::atoi(c[(size_t)rc["swch"]].c_str()), std::atoi(c[(size_t)rc["chanOnly"]].c_str()));
                    }
                }
            }
        }
        std::unordered_set<int> listedUids; for (const TrigDef& tt : S.triggers()) listedUids.insert(tt.uid);
        if (!o.levelString.empty() && haveExt) seqP = parseSequences(lvlObjs(), objrectsFile);
        if (!o.levelString.empty() && haveExt) timerP = parseTimers(lvlObjs(), objrectsFile, timerSteered);
        if (!o.levelString.empty() && haveExt) randP = parseRandoms(lvlObjs(), objrectsFile, "2068");
        if (o.random && !o.levelString.empty() && lvlObjs().ok) {

            const bool rangesKnown = drawInventory.rangedSpawns == dumpedRanges;
            if (drawInventory.particles || !rangesKnown || (dumpedRanges && drawInventory.follows))
                std::printf("random: trigger draw order is not covered (Spawn Particle, missing srange, or mixed Advanced Follow/Delay Range); using no predicted RNG draws\n");
            else {
                randRun = true; S.rngPinFirst_ = o.randomPin; S.drawOnFollow = true;
                for (const auto& kv : parseRandoms(lvlObjs(), objrectsFile, "1912")) S.markRandom(kv.first, kv.second.chance);
            }
        }
        if (!randRun && !o.levelString.empty()) {
            for (const auto& kv : parseRandoms(lvlObjs(), objrectsFile, "1912")) S.markRandom(kv.first, kv.second.chance, true);
        }
        size_t nBlockers = 0;
        for (const char* n : {"id", "uid", "cx", "touch", "spawn", "chan", "tw"}) if (!col.count(n)) ok = false;
        for (size_t li = 1; ok && li < objrectsFile.lines.size(); ++li) {
            const auto c = tsSplit(tsTrim(objrectsFile.lines[li]), ',');
            if ((int)c.size() <= col["tw"]) continue;
            const int oid = std::atoi(c[(size_t)col["id"]].c_str());

            if (oid == 1912 || oid == 2068 || oid == 3607 || oid == 3609 || oid == 3614 || oid == 3615 || oid == 3620) {
                bool listed = false;
                for (const TrigDef& tt : S.triggers()) if (tt.uid == std::atoi(c[(size_t)col["uid"]].c_str())) { listed = true; break; }
                if (oid == 3620 && compareOk.count(std::atoi(c[(size_t)col["uid"]].c_str()))) listed = true;
                if (oid == 3607 && seqP.count(std::atoi(c[(size_t)col["uid"]].c_str()))) { const auto xi = extRows.find(std::atoi(c[(size_t)col["uid"]].c_str())); if (xi != extRows.end() && xi->second.touch == 0) listed = true; }
                if (oid == 2068 && randP.count(std::atoi(c[(size_t)col["uid"]].c_str())) && extRows.count(std::atoi(c[(size_t)col["uid"]].c_str()))) listed = true;
                if ((oid == 3609 || oid == 3614 || oid == 3615) && extRows.count(std::atoi(c[(size_t)col["uid"]].c_str()))) listed = true;
                if (!listed) { S.unknownActivators = true; S.unlistedActivators.push_back({std::atoi(c[(size_t)col["uid"]].c_str()), oid}); }
            }

            if (!noBlockers && !haveExt && col.count("type") && col.count("cy") && c[(size_t)col["type"]] == "20" && oid != 1935 && oid != 1612 && oid != 1613 && oid != 2899 && oid != 2900 && oid != 2066 && oid != 3022 && oid != 2016 && oid != 3642
                && std::atoi(c[(size_t)col["touch"]].c_str()) == 0) {
                const int buid = std::atoi(c[(size_t)col["uid"]].c_str());
                if (!listedUids.count(buid) && firedUids.count(buid)) {
                    TrigDef b; b.id = 0; b.uid = buid; b.cx = std::atof(c[(size_t)col["cx"]].c_str()); b.cy = std::atof(c[(size_t)col["cy"]].c_str()); b.chan = std::atoi(c[(size_t)col["chan"]].c_str()); b.spawn = std::atoi(c[(size_t)col["spawn"]].c_str());
                    S.addTrigger(b); ++nBlockers; continue;
                }
            }
            if (oid == 1932 && g_pcSpawn && col.count("pcctl")) {
                const int pc = (int)c.size() > col["pcctl"] ? std::atoi(c[(size_t)col["pcctl"]].c_str()) : 0;
                const bool p1 = (pc & 16) != 0 || (pc & 32) == 0;
                if ((pc & 1) && p1 && std::atoi(c[(size_t)col["spawn"]].c_str()) == 1 && std::atoi(c[(size_t)col["touch"]].c_str()) == 0 && std::atoi(c[(size_t)col["chan"]].c_str()) == 0) {
                    TrigDef t; t.id = 1932; t.pcOk = true;
                    t.uid = std::atoi(c[(size_t)col["uid"]].c_str()); t.cx = std::atof(c[(size_t)col["cx"]].c_str()); t.cy = col.count("cy") ? std::atof(c[(size_t)col["cy"]].c_str()) : 0.0;
                    t.spawn = 1; t.touch = 0; t.chan = 0; t.tw = std::atof(c[(size_t)col["tw"]].c_str());
                    S.addTrigger(t);
                    continue;
                }
            }
            if (oid != 1935 && oid != 1612 && oid != 1613 && oid != 2899 && oid != 2900 && oid != 2066 && oid != 3022) continue;
            if (oid == 2900 && !S.channelModel()) continue;
            TrigDef t;
            t.id = oid;
            if (oid == 2900) {
                const auto sw = rgSw.find(std::atoi(c[(size_t)col["uid"]].c_str()));
                if (sw != rgSw.end()) { t.rgSwarm = std::get<0>(sw->second); t.rgSwch = std::get<1>(sw->second); t.rgChanOnly = std::get<2>(sw->second) != 0; }
                const int gd = col.count("gnddir") && (int)c.size() > col["gnddir"] ? std::atoi(c[(size_t)col["gnddir"]].c_str()) : 0;
                t.rgDir = gd;
                if (col.count("rot") && (int)c.size() > col["rot"]) {
                    const int r = ((int)std::atof(c[(size_t)col["rot"]].c_str())) % 360;
                    const bool fx = col.count("flipx") && (int)c.size() > col["flipx"] && std::atoi(c[(size_t)col["flipx"]].c_str()) != 0;
                    t.rgSortDir = r == 0 ? (fx ? 3 : 4) : (r == 180 || r == -180) ? (fx ? 4 : 3) : (r == 90 || r == -270) ? (fx ? 1 : 2) : (r == 270 || r == -90) ? (fx ? 2 : 1) : 4;
                }
            }
            if (oid == 3022) for (const char* n : {"tpy", "tpg", "tpix", "tpiy", "tpex", "tpey", "tpfm", "tpf", "tpang", "tprmod", "tprmin", "tprmax", "tpsave", "tprx", "tpry", "tpfm", "touch", "spawn"}) if (col.count(n) && (int)c.size() > col[n]) t.raw += std::string(n) + "=" + c[(size_t)col[n]] + " ";
            if (oid == 2066 && col.count("gmod")) { t.gmod = std::atof(c[(size_t)col["gmod"]].c_str()); t.gpl = col.count("gpl") ? std::atoi(c[(size_t)col["gpl"]].c_str()) : 0; }
            if (oid == 2899 && col.count("optp1")) { t.optp1 = std::atoi(c[(size_t)col["optp1"]].c_str()); t.optp2 = col.count("optp2") ? std::atoi(c[(size_t)col["optp2"]].c_str()) : 0; t.optudg = col.count("optudg") ? std::atoi(c[(size_t)col["optudg"]].c_str()) : 0; }
            t.uid = std::atoi(c[(size_t)col["uid"]].c_str());
            t.cx = std::atof(c[(size_t)col["cx"]].c_str());
            t.cy = col.count("cy") ? std::atof(c[(size_t)col["cy"]].c_str()) : 0.0;
            t.touch = std::atoi(c[(size_t)col["touch"]].c_str());
            t.spawn = std::atoi(c[(size_t)col["spawn"]].c_str());
            t.chan = std::atoi(c[(size_t)col["chan"]].c_str());
            t.tw = std::atof(c[(size_t)col["tw"]].c_str());
            if (g_shadowRgOrd && (oid == 2900 || oid == 2899)) { const auto oi = rgOrd.find(t.uid); if (oi != rgOrd.end()) t.ord = oi->second; }
            S.addTrigger(t);
        }
    }
    if (haveExt && !noBlockers) {
        std::unordered_set<int> have; for (const TrigDef& tt : S.triggers()) have.insert(tt.uid);
        size_t nb = 0, nCmp = 0;

        std::unordered_set<int> timerRead;
        for (const auto& kv : extRows) {
            const ExtRow& r = kv.second;
            if (r.id != 3620 && r.id != 3619) continue;
            if (r.i1mode == 2) timerRead.insert(r.item1);
            if (r.i2mode == 2) timerRead.insert(r.item2);
            if (r.id == 3619 && r.tmode == 2) timerRead.insert(r.target);
        }
        size_t nTm = 0, nTmRun = 0, nTmNoRow = 0, nTmNoMod = 0, nTmSteered = 0, nTmRead = 0, nTmCtl = 0;
        for (const auto& kv : extRows) {
            const ExtRow& r = kv.second;
            const bool namedOnly = r.id == 2068 || r.id == 3609 || r.id == 3614 || r.id == 3615;
            if (have.count(kv.first) || (r.touch != 0 && !namedOnly && !(o.pickTok && r.id == 1817 && runPk.count(kv.first)))) continue;
            if (r.id == 1935 || r.id == 1612 || r.id == 1613 || r.id == 2899 || r.id == 2900 || r.id == 2066 || r.id == 3022) continue;
            TrigDef b; b.id = 0; b.uid = kv.first; b.cx = r.cx; b.cy = r.cy; b.chan = r.chan; b.spawn = r.spawn; b.ord = r.ord;
            if (r.id == 3620) {
                b.id = 3620; b.target = r.target; b.center = r.center; b.i1mode = r.i1mode; b.i2mode = r.i2mode; b.item1 = r.item1; b.item2 = r.item2; b.mod1 = (float)r.mod1; b.mod2 = (float)r.mod2; b.tol = (float)r.tol;
                b.res1 = r.res1; b.res2 = r.res2; b.res3 = r.res3; b.rnd1 = r.rnd1; b.rnd2 = r.rnd2; b.sgn1 = r.sgn1; b.sgn2 = r.sgn2; b.itemCmp = compareOk.count(kv.first) > 0;
                ++nCmp;
            }
            if (r.id == 1817 && runPk.count(kv.first)) {
                b.id = 1817; b.pkItem = r.item1; b.pkCount = (int)r.raw[0]; b.pkMode = (int)r.raw[1]; b.pkOverride = ((r.raw[2] >> 8) & 0xffu) != 0; float fct; std::memcpy(&fct, &r.raw[3], 4); b.pkFactor = fct; b.pkOk = true; b.touch = r.touch;
            }
            if (r.id == 3619 && runEd.count(kv.first)) {
                b.id = 3619; b.pkItem = r.target; b.edTmode = r.tmode < 1 ? 1 : r.tmode; b.i1mode = r.i1mode; b.i2mode = r.i2mode; b.item1 = r.item1; b.item2 = r.item2; b.mod1 = (float)r.mod1; b.mod2 = (float)r.mod2; b.tol = (float)r.tol;
                b.res1 = r.res1; b.res2 = r.res2; b.res3 = r.res3; b.rnd1 = r.rnd1; b.rnd2 = r.rnd2; b.sgn1 = r.sgn1; b.sgn2 = r.sgn2; b.edOk = true; b.touch = r.touch;
            }
            if (r.id == 3641 && runPs.count(kv.first)) {
                b.id = 3641; b.pkItem = r.item1; b.psEnable = ((r.raw[13]) & 0xffu) != 0; b.psAll = ((r.raw[13] >> 8) & 0xffu) != 0; b.psReset = ((r.raw[13] >> 16) & 0xffu) != 0; b.psOk = true; b.touch = r.touch;
            }
            if (r.id == 3607) {
                const auto sp = seqP.find(kv.first);
                if (sp != seqP.end() && !sp->second.targets.empty()) {
                    b.id = 3607; b.seqOk = true; b.seqTargets = sp->second.targets; b.seqMode = sp->second.mode; b.seqResetMode = sp->second.resetMode; b.seqMinInt = sp->second.minInt; b.seqReset = sp->second.reset; b.seqUnique = sp->second.unique;
                    ++nSeq;
                }
            }
            if (r.id == 2068) {
                const auto rp = randP.find(kv.first);
                if (rp != randP.end() && !rp->second.targets.empty()) { b.id = 2068; b.seqTargets = rp->second.targets; b.touch = r.touch; b.randOk = randRun; ++nRand; }
            }
            if (r.id == 3609 || r.id == 3614 || r.id == 3615) {
                b.id = r.id; b.target = r.target; b.center = r.center; b.touch = r.touch; ++nNamed;
            }
            if (r.id == 3016 && randRun) { b.id = 3016; b.target = r.target; }
            S.addTrigger(b); ++nb;
        }
        if (nRand || nNamed) std::printf("named activators: %zu Advanced Random (group lists from the level string), %zu Instant Collision / Timer / Time Event (target / center from trigext); none is run\n", nRand, nNamed);
        if (nSeq) std::printf("sequences: %zu Sequence triggers run (their lists from the level string)\n", nSeq);

        std::unordered_set<int> timerCtl;
        std::unordered_set<int> areaTrigUids;
        for (const TrigDef& c : S.triggers()) if (c.id >= 3006 && c.id <= 3010) areaTrigUids.insert(c.uid);

        for (const TrigDef& c : S.triggers()) if (c.id == 1616) {
            bool notRun = c.stopCtrl || !stopModes.count(c.uid);
            if (!notRun && c.stopMode != 0) { const auto m = S.members.find(c.target); if (m != S.members.end()) for (size_t j : m->second) if (areaTrigUids.count(S.objs[j].uid)) { notRun = true; break; } }
            if (!notRun) continue; const auto m = S.members.find(c.target); if (m != S.members.end()) for (size_t j : m->second) timerCtl.insert(S.objs[j].uid); }
        for (const TrigDef& tt : std::vector<TrigDef>(S.triggers().begin(), S.triggers().end())) {
            if (tt.id != 3614) continue;
            ++nTm;
            const auto tp = timerP.find(tt.uid);
            if (tp == timerP.end()) ++nTmNoRow;
            else if (!tp->second.hasMod) ++nTmNoMod;
            else if (timerSteered.count(tp->second.item)) ++nTmSteered;
            else if (timerRead.count(tp->second.item)) ++nTmRead;
            else if (timerCtl.count(tt.uid)) ++nTmCtl;
            else { S.setTimer(tt.uid, tp->second.item, tp->second.start, tp->second.stop, tp->second.stopOn, tp->second.dontOverride, tp->second.ignoreTW, tp->second.startPaused, tp->second.mod); ++nTmRun; }
        }
        if (nTm) std::printf("timers: %zu Timer trigger(s) (3614), %zu run (their keys from the level string); not run: %zu with no row in the level string, %zu without a time modifier key, %zu whose item a Time Event / Time Control names, %zu whose timer an item trigger reads or writes, %zu in a group named by a Stop trigger the shadow does not run as the game does (by control ID, or its mode not in the call)\n", nTm, nTmRun, nTmNoRow, nTmNoMod, nTmSteered, nTmRead, nTmCtl);
        std::printf("trigext: %zu trigger objects, %zu without a row in triggers.txt go in as entries that do nothing (%zu Item Compares, %zu of them run)\n", extRows.size(), nb, nCmp, compareOk.size());
        if (!runPk.empty() || !runEd.empty() || !runPs.empty() || !itemUnknown.empty())
            std::printf("items: %zu Pickup, %zu Item Edit, %zu Item Persist run; %zu items are not had (a writer the shadow does not run)\n", runPk.size(), runEd.size(), runPs.size(), itemUnknown.size());
        S.setAttempt(attemptNo);
    }

    if (randRun && dumpedRanges) {
        size_t randoms = 0, advancedRandoms = 0;
        for (const TrigDef& t : S.triggers()) {
            if (t.id == 1912 && t.randOk) ++randoms;
            if (t.id == 2068 && t.randOk) ++advancedRandoms;
        }
        if (randoms == drawInventory.randoms && advancedRandoms == drawInventory.advancedRandoms)
            S.enableSpawnDelayRng();
        else {
            std::printf("random: a Random trigger is missing from the dump; using no predicted RNG draws\n");
            S.disableTriggerRng();
        }
    }
    return R;
}

}
}
