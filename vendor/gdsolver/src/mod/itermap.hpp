#pragma once

#include "mod/tickrate.hpp"
#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>
#include <vector>

#include "mod/config.hpp"

namespace p1 {
namespace itermap {

inline std::mutex g_mu;

enum Kind {
    KindDeeper = 0,
    KindFollow = 1,
    KindForced = 2,
    KindRewind = 3,
    KindWedge  = 4,
    KindCount  = 5,
};

inline const char* kindName(int k) {
    switch (k) {
        case KindDeeper: return "deeper";
        case KindFollow: return "followed";
        case KindForced: return "forced";
        case KindWedge:  return "wedged";
        default:         return "rewound";
    }
}

struct Death {
    int iter = 0;
    long long tick = 0;
    float x = 0.f, y = 0.f;
    int kind = KindRewind;
    long long anchorT = -1;
    float anchorX = 0.f;
    int backoff = 0;
    int killerId = -1;
    int killerUid = -1;
};

struct Fixup {
    int iter = 0;
    long long tick = 0;
    float x = 0.f, y = 0.f;
    int kill = 0;

    int sameDeath = 0;
};

struct Veto {
    int iter = 0;
    float x0 = 0.f, x1 = 0.f;
};

struct Path {
    int iter = 0;
    int kind = KindRewind;
    std::vector<float> xy;
};

constexpr int kPathStep = 8;

constexpr size_t kPathMaxPts = 4000;

inline std::vector<Death> g_deaths;
inline std::vector<Fixup> g_fixups;
inline std::vector<Veto>  g_vetoes;
inline std::vector<Path>  g_paths;
inline int g_rounds = 0;
inline bool g_cleared = false;
inline int g_mapLevel = -1;

inline int g_loadTried = -1;

inline int g_generation = 0;

inline int g_mapPref = -1;

inline std::vector<double> g_f10Auto;

inline std::vector<double> g_panelMouseAuto;

inline bool mapWanted() { return g_mapPref >= 0 ? g_mapPref != 0 : solveSession(); }

inline bool barVisible() {
    return g_hudOn && !g_overlayHidden && botDriving() && !showingSolve();
}
inline bool mapVisible() {
    return mapWanted() && g_hudOn && !g_overlayHidden && botDriving();
}

inline bool stripVisible() { return barVisible() || mapVisible(); }

inline long long g_seekTick = -1;

inline bool g_seekRestart = false;

inline bool g_seekRepause = false;

inline long long g_seekStepTo = -1;
constexpr long long kStepUndershoot = 16;

constexpr float kSeekLead = 240.f;
inline bool seeking() { return g_seekTick >= 0 || g_seekRestart; }

inline std::chrono::steady_clock::time_point g_seekT0{};
inline long long g_seekFrames = 0, g_seekBatches = 0, g_seekVisCalls = 0;
inline double g_seekVisMs = 0.0, g_seekDrawMs = 0.0;

inline int g_seekVisEvery = 1;

inline bool g_seekVisSkip = false;

inline bool g_seekBlind = true;
inline bool g_seekBlindNow = false;
inline bool g_seekBlindDone = false;
inline double g_seekBlindMs = 0.0;

inline bool g_profSample = false;

inline bool g_sectionHookLazy = true;

inline long long g_seekCpEvery = 600;

inline long long g_seekCpFrom = 0, g_seekCpTo = -1;
inline bool g_seekCpKeep = false;
inline long long g_seekFromCp = -1;
inline long long g_latchAt = 0;
inline bool g_headCheck = false;
inline long long g_batchFrom = -1, g_batchTo = -1;
inline long long g_pauseAtTick = 0;
inline std::vector<int> g_objWatch;
inline bool g_groupCheck = false;

inline bool g_actCensus = false;
struct ActCensusObj { long long first = -1, last = -1, boundaries = 0; int id = 0, kind = 0; };
struct ActCensus { std::map<int, ActCensusObj> objs; long long boundaries = 0, checked = 0; };
inline ActCensus g_actCensusState;
inline std::string actCensusLine() {
    const auto& c = g_actCensusState;
    std::string s = "actcensus: summary - boundaries with a switched-off activated object near a player "
        + std::to_string(c.boundaries) + " of " + std::to_string(c.checked) + ", objects " + std::to_string(c.objs.size()) + ":";
    int n = 0;
    for (const auto& [uid, e] : c.objs) {
        if (++n > 30) { s += " ..."; break; }
        s += " " + std::to_string(uid) + "/" + std::to_string(e.id) + (e.kind ? "h" : "s") + "@" + std::to_string(e.first)
             + "-" + std::to_string(e.last) + "x" + std::to_string(e.boundaries);
    }
    return s;
}
inline long long g_regionAt = 0;
inline float g_regionBox[4] = {0.f, 0.f, 0.f, 0.f};
inline bool (*g_cpAhead)(long long now, long long target) = nullptr;
inline std::string (*g_cpLine)() = nullptr;

inline long long g_seekBarTick = 0;

inline bool g_seekForward = true;

inline std::vector<float> g_xHist;

inline long long g_nowTick = 0;

inline long long g_barTicksSeen = 0;

inline void trackX(long long tick, float x) {
    g_nowTick = tick;
    if (tick > g_barTicksSeen) g_barTicksSeen = tick;
    if (tick < 0 || tick > 400000) return;
    if ((size_t)tick + 1 > g_xHist.size()) g_xHist.resize((size_t)tick + 1, -1.f);
    g_xHist[(size_t)tick] = x;
}

inline void onAttemptStart() { g_xHist.clear(); g_nowTick = 0; }

inline long long barTicks() {
    long long t = g_barTicksSeen;
    if (!g_cfg.inputs.empty() && (long long)g_cfg.inputs.back().step > t)
        t = (long long)g_cfg.inputs.back().step;
    if (t < tickrate::kTicksPerSecondI) t = tickrate::kTicksPerSecondI;
    return t + 2 * tickrate::kTicksPerSecondI;
}

inline float xAtTick(long long tick) {
    if (tick < 0 || (size_t)tick >= g_xHist.size()) return -1.f;
    return g_xHist[(size_t)tick];
}

inline bool g_dragging = false;
inline float g_dragFrac = 0.f;

constexpr int kSeekLoopsMax = 400;

constexpr float kSeekPxPerLoop = 16.f;

inline float g_stripX = 0.f, g_stripY = 0.f, g_stripW = 0.f, g_stripH = 0.f;
inline long long g_barTicks = 0;

inline float g_labelW = 0.f, g_labelH = 0.f;

inline void clearLocked() {
    g_deaths.clear();
    g_fixups.clear();
    g_vetoes.clear();
    g_paths.clear();
    g_rounds = 0;
    g_cleared = false;
    g_mapLevel = -1;
    g_loadTried = -1;
    g_seekTick = -1;
    g_seekRestart = false;
    g_seekRepause = false;
    g_seekStepTo = -1;
    g_dragging = false;
    g_barTicksSeen = 0;
    ++g_generation;
}

inline void clear() {
    std::lock_guard<std::mutex> lk(g_mu);
    clearLocked();
}

inline size_t heldBytes() {
    std::lock_guard<std::mutex> lk(g_mu);
    size_t n = g_deaths.capacity() * sizeof(Death) + g_fixups.capacity() * sizeof(Fixup)
               + g_vetoes.capacity() * sizeof(Veto) + g_paths.capacity() * sizeof(Path);
    for (const Path& p : g_paths) n += p.xy.capacity() * sizeof(float);
    return n;
}

inline long long g_killTick = -1;
inline int g_killId = -1, g_killUid = -1;
inline float g_killY = 0.f;

inline void latchKiller(long long tick, float py, int objId, int objUid) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_killTick = tick;
    g_killY = py;
    g_killId = objId;
    g_killUid = objUid;
}

inline void addDeath(int iter, long long tick, float x, float y, int kind,
                     long long anchorT, float anchorX, int backoff) {
    std::lock_guard<std::mutex> lk(g_mu);
    Death d;
    d.iter = iter;
    d.tick = tick;
    d.x = x;

    d.y = (g_killTick == tick && g_killY != 0.f) ? g_killY : y;
    d.kind = kind;
    d.anchorT = anchorT;
    d.anchorX = anchorX;
    d.backoff = backoff;
    if (g_killTick == tick) { d.killerId = g_killId; d.killerUid = g_killUid; }
    g_deaths.push_back(d);
    if (iter > g_rounds) g_rounds = iter;
    ++g_generation;
}

inline void addFixup(int iter, long long tick, float x, float y, bool kill, bool sameDeath = false) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_fixups.push_back(Fixup{iter, tick, x, y, kill ? 1 : 0, sameDeath ? 1 : 0});
    ++g_generation;
}

inline size_t searchFixupsLocked() {
    size_t n = 0;
    for (const Fixup& x : g_fixups) n += x.sameDeath ? 1 : 0;
    return n;
}

inline void addVeto(int iter, float x0, float x1) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_vetoes.push_back(Veto{iter, x0, x1});
    ++g_generation;
}

inline void beginPath(int iter, int kind) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_paths.push_back(Path{iter, kind, {}});
}
inline void addPathPoint(float x, float y) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_paths.empty()) return;
    std::vector<float>& v = g_paths.back().xy;
    if (v.size() >= kPathMaxPts * 2) return;
    v.push_back(x);
    v.push_back(y);
}
inline void endPath() {
    std::lock_guard<std::mutex> lk(g_mu);

    if (!g_paths.empty() && g_paths.back().xy.size() < 4) g_paths.pop_back();
    ++g_generation;
}

inline std::string pathFor(int levelId) {
    char name[64];

    snprintf(name, sizeof(name),
             g_cfg.coinFiles ? "/itermap_lv%d_coins.txt" : "/itermap_lv%d.txt", levelId);
    return std::string(DATA_DIR) + name;
}

inline bool emptyLocked() { return g_deaths.empty() && g_fixups.empty() && g_paths.empty(); }

inline bool save(int levelId, bool cleared) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (emptyLocked()) return false;
    g_cleared = cleared;
    const std::string path = pathFor(levelId);
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << "# gdsolver iteration map\n";
    f << "level=" << levelId << "\n";
    f << "rounds=" << g_rounds << "\n";
    f << "cleared=" << (cleared ? 1 : 0) << "\n";
    for (const Death& d : g_deaths)
        f << "death=" << d.iter << ',' << d.tick << ',' << d.x << ',' << d.y << ','
          << d.kind << ',' << d.anchorT << ',' << d.anchorX << ',' << d.backoff << ','
          << d.killerId << ',' << d.killerUid << "\n";
    for (const Fixup& x : g_fixups)
        f << "fixup=" << x.iter << ',' << x.tick << ',' << x.x << ',' << x.y << ','
          << x.kill << ',' << x.sameDeath << "\n";
    for (const Veto& v : g_vetoes)
        f << "veto=" << v.iter << ',' << v.x0 << ',' << v.x1 << "\n";

    for (const Path& p : g_paths) {
        if (p.xy.size() < 4) continue;
        f << "path=" << p.iter << ',' << p.kind;
        for (float v : p.xy) f << ',' << v;
        f << "\n";
    }
    g_mapLevel = levelId;
    return true;
}

inline bool load(int levelId) {
    std::ifstream f(pathFor(levelId));
    if (!f) return false;
    std::lock_guard<std::mutex> lk(g_mu);
    clearLocked();
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq);
        const char* v = line.c_str() + eq + 1;
        if (key == "rounds") { g_rounds = std::atoi(v); }
        else if (key == "cleared") { g_cleared = (*v == '1'); }
        else if (key == "death") {
            Death d;
            double x = 0, y = 0, ax = 0;
            long long tick = 0, at = -1;
            if (sscanf(v, "%d,%lld,%lf,%lf,%d,%lld,%lf,%d,%d,%d", &d.iter, &tick, &x, &y,
                       &d.kind, &at, &ax, &d.backoff, &d.killerId, &d.killerUid) >= 5) {
                d.tick = tick; d.x = (float)x; d.y = (float)y;
                d.anchorT = at; d.anchorX = (float)ax;
                g_deaths.push_back(d);
                if (d.iter > g_rounds) g_rounds = d.iter;
            }
        } else if (key == "fixup") {
            Fixup x;
            double fx = 0, fy = 0;
            long long tick = 0;

            if (sscanf(v, "%d,%lld,%lf,%lf,%d,%d", &x.iter, &tick, &fx, &fy, &x.kill,
                       &x.sameDeath) >= 4) {
                x.tick = tick; x.x = (float)fx; x.y = (float)fy;
                g_fixups.push_back(x);
            }
        } else if (key == "path") {
            Path p;
            const char* q = v;
            char* end = nullptr;
            p.iter = (int)std::strtol(q, &end, 10);
            if (end == q || *end != ',') continue;
            q = end + 1;
            p.kind = (int)std::strtol(q, &end, 10);
            if (end == q) continue;
            q = end;
            while (*q == ',') {
                const double d = std::strtod(q + 1, &end);
                if (end == q + 1) break;
                p.xy.push_back((float)d);
                q = end;
            }
            if (p.xy.size() >= 4) {
                p.xy.resize(p.xy.size() & ~size_t(1));
                g_paths.push_back(std::move(p));
            }
        } else if (key == "veto") {
            Veto vt;
            double a = 0, b = 0;
            if (sscanf(v, "%d,%lf,%lf", &vt.iter, &a, &b) == 3) {
                vt.x0 = (float)a; vt.x1 = (float)b;
                g_vetoes.push_back(vt);
            }
        }
    }
    g_mapLevel = levelId;
    ++g_generation;
    return !emptyLocked();
}

inline void ensureLoaded(int levelId) {
    if (levelId <= 0 || g_loadTried == levelId) return;

    if (g_cfg.dpSolve && !g_dpShowSolution) {
        g_loadTried = levelId;
        return;
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (!emptyLocked()) {
            g_loadTried = levelId;
            return;
        }
    }
    load(levelId);

    g_loadTried = levelId;
}

constexpr float kBucket = 30.f;

struct Hot {
    float x0 = 0.f;
    int deaths = 0;
    int fixups = 0;
    int searchFixups = 0;
    int firstIter = 0, lastIter = 0;
    float yLo = 0.f, yHi = 0.f;
    int dominant = KindRewind;
    int byKind[KindCount] = {0, 0, 0, 0, 0};
};

inline std::vector<Hot> g_hot;
inline int g_hotGen = -1;
inline int g_hotMax = 0;

inline void rebuildHotLocked() {
    if (g_hotGen == g_generation) return;
    g_hotGen = g_generation;
    g_hot.clear();
    g_hotMax = 0;
    std::map<int, Hot> by;
    for (const Death& d : g_deaths) {
        const int b = (int)std::floor(d.x / kBucket);
        auto it = by.find(b);
        if (it == by.end()) {
            Hot h;
            h.x0 = b * kBucket;
            h.firstIter = h.lastIter = d.iter;
            h.yLo = h.yHi = d.y;
            it = by.emplace(b, h).first;
        }
        Hot& h = it->second;
        ++h.deaths;
        if (d.kind >= 0 && d.kind < KindCount) ++h.byKind[d.kind];
        if (d.iter < h.firstIter) h.firstIter = d.iter;
        if (d.iter > h.lastIter) h.lastIter = d.iter;
        if (d.y < h.yLo) h.yLo = d.y;
        if (d.y > h.yHi) h.yHi = d.y;
    }
    for (const Fixup& x : g_fixups) {
        const int b = (int)std::floor(x.x / kBucket);
        auto it = by.find(b);
        if (it == by.end()) {
            Hot h;
            h.x0 = b * kBucket;
            h.firstIter = h.lastIter = x.iter;
            h.yLo = h.yHi = x.y;
            it = by.emplace(b, h).first;
        }
        ++it->second.fixups;
        if (x.sameDeath) ++it->second.searchFixups;
    }
    g_hot.reserve(by.size());
    for (auto& kv : by) {
        Hot& h = kv.second;
        for (int k = 0; k < KindCount; ++k)
            if (h.byKind[k] > h.byKind[h.dominant]) h.dominant = k;
        g_hot.push_back(h);
        if (h.deaths > g_hotMax) g_hotMax = h.deaths;
    }
}

inline const Hot* hottestLocked() {
    rebuildHotLocked();
    const Hot* best = nullptr;
    for (const Hot& h : g_hot)
        if (!best || h.deaths > best->deaths) best = &h;
    return best;
}

inline const Hot* atLocked(float px) {
    rebuildHotLocked();
    for (const Hot& h : g_hot)
        if (px >= h.x0 && px < h.x0 + kBucket) return &h;
    return nullptr;
}

constexpr int WORLD_TAG = 0x51D60;
constexpr int STRIP_TAG = 0x51D61;
constexpr int LABEL_TAG = 0x51D62;
constexpr int TOUCH_TAG = 0x51D63;
constexpr int COUNT_TAG = 0x51D64;
constexpr int COVER_TAG = 0x51D65;

inline cocos2d::ccColor4F kindColor(int k, float a) {
    switch (k) {
        case KindDeeper: return {0.30f, 0.95f, 0.45f, a};
        case KindFollow: return {0.35f, 0.80f, 1.00f, a};
        case KindForced: return {0.70f, 0.55f, 1.00f, a};
        case KindWedge:  return {1.00f, 0.45f, 0.95f, a};
        default:         return {1.00f, 0.30f, 0.25f, a};
    }
}

enum FixupKind { FixModel = 0, FixKill = 1, FixSearch = 2, FixCount = 3 };
inline int fixupKind(const Fixup& x) { return x.sameDeath ? FixSearch : x.kill ? FixKill : FixModel; }
inline const char* fixupName(int k) {
    return k == FixSearch ? "search" : k == FixKill ? "kill" : "model";
}
inline cocos2d::ccColor4F fixupColor(int k, float a) {
    switch (k) {
        case FixSearch: return {0.70f, 0.70f, 0.70f, a};
        case FixKill:   return {1.00f, 0.35f, 0.85f, a};
        default:        return {1.00f, 0.80f, 0.20f, a};
    }
}

inline cocos2d::ccColor4F vetoColor(float a) { return {0.55f, 0.15f, 0.65f, a}; }
constexpr cocos2d::ccColor3B kVetoText{190, 100, 230};

inline cocos2d::ccColor3B textRgb(const cocos2d::ccColor4F& c) {
    return {(GLubyte)(c.r * 255.f), (GLubyte)(c.g * 255.f), (GLubyte)(c.b * 255.f)};
}

inline cocos2d::CCDrawNode* drawNode(cocos2d::CCNode* parent, int tag, const std::string& id,
                                     int z) {
    using namespace cocos2d;
    if (!parent) return nullptr;
    auto* n = static_cast<CCDrawNode*>(parent->getChildByTag(tag));
    if (!n) {
        n = CCDrawNode::create();
        if (!n) return nullptr;
        n->setTag(tag);
        n->setID(id);
        n->setZOrder(z);
        parent->addChild(n);
    }
    return n;
}

inline void fillRect(cocos2d::CCDrawNode* n, float x0, float y0, float x1, float y1,
                     const cocos2d::ccColor4F& c) {
    using namespace cocos2d;
    CCPoint v[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    n->drawPolygon(v, 4, c, 0.f, ccColor4F{0.f, 0.f, 0.f, 0.f});
}

inline std::vector<geode::Ref<cocos2d::CCDrawNode>> g_worldDraw;
inline std::vector<geode::Ref<cocos2d::CCNode>> g_worldCounts;

inline size_t worldNodesInScene() {
    using namespace cocos2d;
    size_t found = 0;
    auto* scene = CCDirector::sharedDirector()->getRunningScene();
    if (!scene) return 0;
    std::vector<std::pair<CCNode*, int>> todo{{scene, 0}};
    while (!todo.empty()) {
        const auto [node, depth] = todo.back();
        todo.pop_back();
        auto* kids = node->getChildren();
        if (!kids || kids->count() >= 256 || depth >= 6) continue;
        for (unsigned i = 0; i < kids->count(); ++i) {
            auto* k = static_cast<CCNode*>(kids->objectAtIndex(i));
            if (!k) continue;
            if (k->getTag() == WORLD_TAG || k->getTag() == COUNT_TAG) ++found;
            todo.push_back({k, depth + 1});
        }
    }
    return found;
}

struct WorldHide { size_t held = 0, detached = 0, foreign = 0; };

inline WorldHide hideWorldAll(cocos2d::CCNode* current) {
    WorldHide r;
    auto take = [&](cocos2d::CCNode* n) {
        ++r.held;
        n->setVisible(false);
        if (auto* p = n->getParent()) {
            if (p != current) ++r.foreign;
            n->removeFromParentAndCleanup(true);
            ++r.detached;
        }
    };
    for (auto& d : g_worldDraw)
        if (auto* n = d.data()) { n->clear(); take(n); }
    for (auto& c : g_worldCounts)
        if (auto* n = c.data()) { n->removeAllChildrenWithCleanup(true); take(n); }
    g_worldDraw.clear();
    g_worldCounts.clear();
    return r;
}

inline size_t dropWorldElsewhere(cocos2d::CCNode* layer) {
    size_t gone = 0;
    for (size_t i = 0; i < g_worldDraw.size();) {
        auto* n = g_worldDraw[i].data();
        if (n && n->getParent() == layer) { ++i; continue; }
        if (n) { n->clear(); n->setVisible(false); if (n->getParent()) n->removeFromParentAndCleanup(true); }
        g_worldDraw.erase(g_worldDraw.begin() + (long)i);
        ++gone;
    }
    for (size_t i = 0; i < g_worldCounts.size();) {
        auto* n = g_worldCounts[i].data();
        if (n && n->getParent() == layer) { ++i; continue; }
        if (n) { n->removeAllChildrenWithCleanup(true); n->setVisible(false); if (n->getParent()) n->removeFromParentAndCleanup(true); }
        g_worldCounts.erase(g_worldCounts.begin() + (long)i);
        ++gone;
    }
    return gone;
}

inline void drawWorld(cocos2d::CCNode* objectLayer) {
    using namespace cocos2d;

    static int s_gen = -1;
    if (!mapVisible()) {

        if (!g_worldDraw.empty() || !g_worldCounts.empty()) {
            const size_t drawN = g_worldDraw.size(), countN = g_worldCounts.size();
            const WorldHide h = hideWorldAll(objectLayer);
            s_gen = -1;
            char b[256];
            snprintf(b, sizeof(b),
                     "itermap: world hidden - held %zu (%zu draw, %zu counts), detached %zu, %zu not on the current layer; held now %zu, in the scene %zu",
                     h.held, drawN, countN, h.detached, h.foreign, g_worldDraw.size() + g_worldCounts.size(),
                     worldNodesInScene());
            writeResult(b);
        }
        return;
    }
    if (!objectLayer) return;

    if (const size_t gone = dropWorldElsewhere(objectLayer)) {
        s_gen = -1;
        writeResult("itermap: world - " + std::to_string(gone) + " node(s) of the map were not on the current layer and were taken off");
    }
    const bool hadDraw = objectLayer->getChildByTag(WORLD_TAG) != nullptr;
    auto* n = drawNode(objectLayer, WORLD_TAG, "itermap-world"_spr, 1 << 20);
    if (!n) return;
    if (std::none_of(g_worldDraw.begin(), g_worldDraw.end(), [n](const geode::Ref<CCDrawNode>& r) { return r.data() == n; }))
        g_worldDraw.emplace_back(n);

    auto* counts = objectLayer->getChildByTag(COUNT_TAG);
    const bool hadCounts = counts != nullptr;
    if (!counts) {
        counts = CCNode::create();
        if (!counts) return;
        counts->setTag(COUNT_TAG);
        counts->setID("itermap-counts"_spr);
        counts->setZOrder((1 << 20) + 1);
        objectLayer->addChild(counts);
    }
    if (std::none_of(g_worldCounts.begin(), g_worldCounts.end(), [counts](const geode::Ref<CCNode>& r) { return r.data() == counts; }))
        g_worldCounts.emplace_back(counts);
    n->setVisible(true);
    counts->setVisible(true);
    std::lock_guard<std::mutex> lk(g_mu);
    if (hadDraw && hadCounts && s_gen == g_generation) return;
    s_gen = g_generation;
    rebuildHotLocked();
    n->clear();
    counts->removeAllChildrenWithCleanup(true);

    for (const Veto& v : g_vetoes)
        fillRect(n, v.x0, -300.f, v.x1, 3200.f, vetoColor(0.10f));

    for (const Hot& h : g_hot) {
        if (h.deaths <= 0) continue;
        const float f = g_hotMax > 0 ? (float)h.deaths / (float)g_hotMax : 0.f;
        const float lo = h.yLo - 200.f, hi = h.yHi + 200.f;

        fillRect(n, h.x0, lo, h.x0 + kBucket, hi,
                 ccColor4F{1.00f, 0.25f, 0.20f, 0.05f + 0.25f * f});
    }

    const float ta = std::max(0.05f, std::min(0.20f, 2.0f / std::max(1.f, (float)g_paths.size())));
    for (const Path& p : g_paths) {
        const ccColor4F c = kindColor(p.kind, ta);
        for (size_t i = 2; i + 1 < p.xy.size(); i += 2)
            n->drawSegment({p.xy[i - 2], p.xy[i - 1]}, {p.xy[i], p.xy[i + 1]}, 0.8f, c);
    }

    for (const Death& d : g_deaths) {
        if (d.anchorT < 0 || d.anchorX <= 0.f) continue;
        n->drawSegment({d.anchorX, d.y - 16.f}, {d.anchorX, d.y + 16.f}, 1.2f,
                       ccColor4F{0.35f, 0.60f, 1.00f, 0.45f});
    }

    static const float kFixA[FixCount] = {0.75f, 0.85f, 0.70f};
    for (const Fixup& x : g_fixups) {
        const int k = fixupKind(x);
        n->drawDot({x.x, x.y}, 3.5f, fixupColor(k, kFixA[k]));
    }

    for (const Death& d : g_deaths) {
        const ccColor4F c = kindColor(d.kind, 0.90f);
        n->drawSegment({d.x, d.y - 26.f}, {d.x, d.y + 26.f}, 1.4f, kindColor(d.kind, 0.45f));
        n->drawDot({d.x, d.y}, 5.f, c);
    }

    for (const Hot& h : g_hot) {
        if (h.deaths <= 0) continue;
        char cb[16];
        snprintf(cb, sizeof(cb), "%d", h.deaths);
        auto* lbl = CCLabelBMFont::create(cb, "bigFont.fnt");
        if (!lbl) continue;
        lbl->setAnchorPoint({0.5f, 0.f});
        lbl->setScale(0.45f);
        lbl->setPosition({h.x0 + kBucket * 0.5f, h.yHi + 44.f});
        const ccColor4F c = kindColor(h.dominant, 1.f);
        lbl->setColor({(GLubyte)(c.r * 255.f), (GLubyte)(c.g * 255.f), (GLubyte)(c.b * 255.f)});
        lbl->setOpacity(235);
        counts->addChild(lbl);
    }
}

inline void logScreenMetrics(cocos2d::CCNode* parent) {
    using namespace cocos2d;
    static bool s_done = false;
    if (s_done) return;
    s_done = true;
    auto* d = CCDirector::sharedDirector();
    const CCSize win = d->getWinSize();
    const CCSize vis = d->getVisibleSize();
    const CCPoint vo = d->getVisibleOrigin();
    CCSize frame{0.f, 0.f};
    float sx = 0.f, sy = 0.f;
    if (auto* v = CCEGLView::sharedOpenGLView()) {
        frame = v->getFrameSize();
        sx = v->getScaleX();
        sy = v->getScaleY();
    }

    CCPoint bl{0.f, 0.f}, tr{0.f, 0.f};
    float pscale = 0.f;
    if (parent) {
        bl = parent->convertToNodeSpace({0.f, 0.f});
        tr = parent->convertToNodeSpace({win.width, win.height});
        pscale = parent->getScale();
    }

    float cw = 0.f, ch = 0.f;
#ifdef GEODE_IS_WINDOWS
    RECT rc{};
    if (HWND h = GetActiveWindow())
        if (GetClientRect(h, &rc)) {
            cw = (float)(rc.right - rc.left);
            ch = (float)(rc.bottom - rc.top);
        }
#endif
    char b[448];
    snprintf(b, sizeof(b),
             "itermap: win=%.1fx%.1f visOrigin=%.1f,%.1f visSize=%.1fx%.1f frame=%.1fx%.1f "
             "viewScale=%.3f,%.3f parentScale=%.3f nodeRect=%.1f,%.1f..%.1f,%.1f "
             "client=%.0fx%.0f",
             win.width, win.height, vo.x, vo.y, vis.width, vis.height,
             frame.width, frame.height, sx, sy, pscale, bl.x, bl.y, tr.x, tr.y, cw, ch);
    writeResult(b);
}

inline cocos2d::CCRect stripBox() {
    using namespace cocos2d;
    const CCSize v = CCDirector::sharedDirector()->getWinSize();
    const float m = v.width * 0.015f;
    const float w = v.width * 0.46f;
    const float h = v.height * 0.055f;
    return CCRect(v.width - w - m, m, w, h);
}

inline void drawStrip(cocos2d::CCNode* parent) {
    using namespace cocos2d;
    auto* n = drawNode(parent, STRIP_TAG, "itermap-strip"_spr, 1 << 20);
    if (!n) return;
    const bool on = stripVisible();
    n->setVisible(on);

    static bool s_filled = false;
    if (!on) {
        if (s_filled) { n->clear(); s_filled = false; }
        g_stripW = 0.f;
        return;
    }
    s_filled = true;
    const CCRect box = stripBox();
    const float kStripW = box.size.width, kStripH = box.size.height;
    g_stripX = box.origin.x; g_stripY = box.origin.y;
    g_stripW = kStripW;      g_stripH = kStripH;
    g_barTicks = barTicks();
    std::lock_guard<std::mutex> lk(g_mu);
    rebuildHotLocked();
    n->setPosition({box.origin.x, box.origin.y});
    n->clear();

    const float thin = kStripW * 0.004f;
    const float pad = kStripH * 0.07f;

    if (g_labelH > 0.f) {

        const float lp = kStripH * 0.25f;
        fillRect(n, kStripW - g_labelW - 1.5f * lp, kStripH,
                 kStripW, kStripH + kStripH * 0.25f + g_labelH + lp,
                 ccColor4F{0.f, 0.f, 0.f, 0.78f});
    }

    fillRect(n, 0.f, 0.f, kStripW, kStripH, ccColor4F{0.f, 0.f, 0.f, 0.78f});
    fillRect(n, 0.f, 0.f, kStripW, pad * 0.4f, ccColor4F{1.f, 1.f, 1.f, 0.25f});
    const float st = kStripW / (float)std::max(1LL, g_barTicks);

    if (mapVisible()) {

        const long long tb = std::max(1LL, g_barTicks / 200);
        std::map<long long, std::pair<int, int>> col;
        std::map<long long, int[KindCount]> kinds;
        for (const Death& d : g_deaths) {
            const long long b = d.tick / tb;
            ++col[b].first;
            if (d.kind >= 0 && d.kind < KindCount) ++kinds[b][d.kind];
        }
        int most = 0;
        for (auto& kv : col) if (kv.second.first > most) most = kv.second.first;
        for (auto& kv : col) {
            int dom = KindRewind;
            auto it = kinds.find(kv.first);
            if (it != kinds.end())
                for (int k = 0; k < KindCount; ++k)
                    if (it->second[k] > it->second[dom]) dom = k;
            const float f = most > 0 ? (float)kv.second.first / (float)most : 0.f;
            const float x0 = (float)(kv.first * tb) * st;
            fillRect(n, x0, pad, x0 + std::max(thin, (float)tb * st),
                     pad + (kStripH - pad * 3.f) * f, kindColor(dom, 0.85f));
        }

        for (const Fixup& x : g_fixups) {
            const float fx = (float)x.tick * st;
            fillRect(n, fx, kStripH - pad, fx + thin, kStripH, fixupColor(fixupKind(x), 0.9f));
        }
    }

    if (g_dragging) {
        const float gx = g_dragFrac * kStripW;
        fillRect(n, gx - thin, -pad * 2.f, gx + thin, kStripH + pad * 2.f,
                 ccColor4F{1.00f, 0.75f, 0.15f, 0.95f});
    }

    const long long headT = seeking() ? g_seekBarTick : g_nowTick;
    const float hx = std::min(kStripW, std::max(0.f, (float)headT * st));
    fillRect(n, hx - thin * 0.5f, -pad, hx + thin * 0.5f, kStripH + pad,
             ccColor4F{1.f, 1.f, 1.f, 0.95f});
}

inline void drawCover(cocos2d::CCNode* parent, bool forward) {
    using namespace cocos2d;
    auto* n = drawNode(parent, COVER_TAG, "seek-cover"_spr, (1 << 20) - 1);
    if (!n) return;
    const bool on = (seeking() || g_dragging) && barVisible();
    n->setVisible(on);
    if (!on) return;
    const CCSize v = CCDirector::sharedDirector()->getWinSize();
    n->setPosition({0.f, 0.f});
    n->clear();

    fillRect(n, 0.f, 0.f, v.width, v.height, ccColor4F{0.f, 0.f, 0.f, 1.f});

    const float s = v.height * 0.055f;
    const float cy = v.height * 0.5f;
    const float dir = forward ? 1.f : -1.f;
    for (int i = 0; i < 3; ++i) {
        const float cx = v.width * 0.5f + dir * (float)(i - 1) * s * 1.5f;
        CCPoint tri[3] = {{cx - dir * s * 0.55f, cy + s},
                          {cx + dir * s * 0.55f, cy},
                          {cx - dir * s * 0.55f, cy - s}};
        n->drawPolygon(tri, 3, ccColor4F{1.f, 1.f, 1.f, 0.30f + 0.22f * (float)i},
                       0.f, ccColor4F{0.f, 0.f, 0.f, 0.f});
    }
}

struct Span {
    size_t a = 0, b = 0;
    cocos2d::ccColor3B c{255, 255, 255};
};

struct Coloured {
    std::string s;
    std::vector<Span> spans;
    void add(const char* t) { s += t; }
    void add(const char* t, const cocos2d::ccColor3B& c) {
        const size_t a = s.size();
        s += t;
        spans.push_back(Span{a, s.size(), c});
    }
    template <class... A>
    void addf(const char* fmt, A... args) {
        char b[192];
        snprintf(b, sizeof(b), fmt, args...);
        s += b;
    }
};

inline void summary(Coloured& t, float px) {
    std::lock_guard<std::mutex> lk(g_mu);

    const long long total = std::max(1LL, g_barTicks);
    if (!mapWanted()) {
        t.addf("t=%lld / %lld (%.0f%%)  x=%.0f", (long long)g_nowTick, total,
               100.0 * (double)g_nowTick / (double)total, (double)px);
        return;
    }
    t.addf("t=%lld / %lld  x=%.0f", (long long)g_nowTick, total, (double)px);

    if (emptyLocked()) {
        t.add("\nno map recorded for this level (solve it, or py/itermap_from_log.py)");
        return;
    }
    rebuildHotLocked();

    t.add(" | ");
    if (const Hot* here = atLocked(px)) {
        t.addf("%d death%s", here->deaths, here->deaths == 1 ? "" : "s");
        if (here->deaths > 0) {
            t.add(" (");
            t.add(kindName(here->dominant), textRgb(kindColor(here->dominant, 1.f)));
            t.add(")");
        }
        t.addf(", %d fixup%s", here->fixups, here->fixups == 1 ? "" : "s");
        if (here->searchFixups) t.addf(" (%d search)", here->searchFixups);
        if (here->firstIter == here->lastIter) t.addf(", round %d", here->firstIter);
        else t.addf(", rounds %d-%d", here->firstIter, here->lastIter);
    } else {
        t.add("clear on the first plan");
    }
    t.add("\n");
    const Hot* top = hottestLocked();
    t.addf("%d rounds, %zu deaths, %zu fixups", g_rounds, g_deaths.size(), g_fixups.size());

    const size_t searchFx = searchFixupsLocked();
    if (searchFx) t.addf(" (%zu search)", searchFx);
    if (top && g_rounds > 0) {
        t.addf(", worst x=%.0f (%d ", (double)(top->x0 + kBucket * 0.5f), top->deaths);
        t.add(kindName(top->dominant), textRgb(kindColor(top->dominant, 1.f)));
        t.add(")");
    }
    t.add("\n");

    std::string tags;
    auto tag = [&](const char* s) {
        if (!tags.empty()) tags += "  ";
        tags += s;
    };

    if (g_mapLevel < 0) tag("[in progress]");
    else if (!g_cleared) tag("[not cleared]");

    if (!g_deaths.empty() && g_paths.empty()) tag("[no tails]");
    if (!tags.empty()) {
        t.add(tags.c_str());
        t.add("\n");
    }

    t.add("deaths:");
    for (int k = 0; k < KindCount; ++k) {
        t.add(" ");
        t.add(kindName(k), textRgb(kindColor(k, 1.f)));
    }
    t.add(" | fixups:");
    for (int k = 0; k < FixCount; ++k) {
        t.add(" ");
        t.add(fixupName(k), textRgb(fixupColor(k, 1.f)));
    }
    t.add(" | ");
    t.add("veto", kVetoText);
}

inline void colourLetters(cocos2d::CCLabelBMFont* lbl, const Coloured& t) {
    std::vector<cocos2d::ccColor3B> col(t.s.size(), cocos2d::ccColor3B{255, 255, 255});
    for (const Span& sp : t.spans)
        for (size_t i = sp.a; i < sp.b && i < col.size(); ++i) col[i] = sp.c;
    size_t want = 0, found = 0;
    for (size_t i = 0; i < col.size(); ++i) {
        if (t.s[i] == ' ' || t.s[i] == '\n') continue;
        auto* ch = static_cast<cocos2d::CCSprite*>(lbl->getChildByTag((int)i));
        const bool coloured = col[i].r != 255 || col[i].g != 255 || col[i].b != 255;
        want += coloured ? 1 : 0;
        if (!ch) continue;
        ch->setColor(col[i]);
        found += coloured ? 1 : 0;
    }
    static bool s_said = false;
    if (s_said || want == 0) return;
    s_said = true;
    char b[128];
    snprintf(b, sizeof(b), "itermap: readout colours - %zu of %zu letters found by tag", found, want);
    writeResult(b);
}

inline void drawLabel(cocos2d::CCNode* parent, float px) {
    using namespace cocos2d;
    auto* lbl = static_cast<CCLabelBMFont*>(parent->getChildByTag(LABEL_TAG));

    if (!stripVisible()) {
        if (lbl) {
            lbl->setVisible(false);
            if (*lbl->getString()) lbl->setString("");
        }
        g_labelW = g_labelH = 0.f;
        return;
    }
    if (!lbl) {
        lbl = CCLabelBMFont::create("", "chatFont.fnt");
        if (!lbl) return;
        lbl->setTag(LABEL_TAG);
        lbl->setID("itermap-readout"_spr);
        lbl->setAnchorPoint({1.f, 0.f});
        lbl->setScale(0.5f);

        lbl->setZOrder((1 << 20) + 2);
        lbl->setColor({255, 255, 255});
        lbl->setOpacity(255);
        parent->addChild(lbl);
    }
    lbl->setVisible(true);

    static auto s_last = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    if (!(std::chrono::duration_cast<std::chrono::milliseconds>(now - s_last).count() < 120
          && *lbl->getString())) {
        s_last = now;
        Coloured t;
        summary(t, px);
        lbl->setString(t.s.c_str());
        colourLetters(lbl, t);
    }
    const CCRect box = stripBox();

    const float lp = box.size.height * 0.25f;
    const float maxW = box.size.width - 1.5f * lp;
    const float cw = std::max(1.f, lbl->getContentSize().width);
    lbl->setScale(cw * 0.5f > maxW ? maxW / cw : 0.5f);
    lbl->setPosition({box.origin.x + box.size.width - 0.5f * lp,
                      box.origin.y + box.size.height + box.size.height * 0.25f});

    g_labelW = lbl->getContentSize().width * lbl->getScale();
    g_labelH = lbl->getContentSize().height * lbl->getScale();
}

inline bool g_seekRevive = false;

inline void dismissEndScreen() {
    using namespace cocos2d;
    auto* pl = PlayLayer::get();
    if (!pl) return;
    CCNode* hosts[2] = {pl, pl->getParent()};
    for (CCNode* host : hosts) {
        if (!host) continue;
        CCArray* kids = host->getChildren();
        if (!kids) continue;

        std::vector<CCNode*> doomed;
        for (unsigned i = 0; i < kids->count(); ++i) {
            auto* n = static_cast<CCNode*>(kids->objectAtIndex(i));
            if (geode::cast::typeinfo_cast<EndLevelLayer*>(n)) doomed.push_back(n);
        }
        for (CCNode* n : doomed) n->removeFromParentAndCleanup(true);
        if (!doomed.empty())
            writeResult("itermap: removed " + std::to_string(doomed.size())
                        + " end-of-level screen(s) before restarting");
    }
}

inline void seekToTick(long long targetTick) {
    if (targetTick < 0) targetTick = 0;
    g_seekTick = targetTick;
    g_seekForward = (targetTick >= g_nowTick);

    g_seekBarTick = targetTick;

    g_seekRestart = (targetTick <= g_nowTick) || (g_cpAhead && g_cpAhead(g_nowTick, targetTick));
    if (g_sessionOver) g_seekRevive = true;
    g_seekT0 = std::chrono::steady_clock::now();
    g_seekFrames = g_seekBatches = g_seekVisCalls = 0;
    g_seekVisMs = g_seekDrawMs = 0.0;
    g_seekBlindNow = g_seekBlindDone = false;
    g_seekBlindMs = 0.0;
    char b[192];
    snprintf(b, sizeof(b), "itermap: seek to t=%lld from t=%lld (%s%s; speed stays %gx)",
             (long long)targetTick, (long long)g_nowTick,
             g_seekRestart ? "restarting the level" : "fast-forwarding",
             g_seekRevive ? ", reviving the replay" : "", (double)g_watchSpeed);
    writeResult(b);
}

inline void endSeek(const char* why) {
    if (!seeking()) return;
    char b[320];
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - g_seekT0).count();
    snprintf(b, sizeof(b),
             "itermap: seek ended (%s) at t=%lld, back to %gx (%.0f ms, %lld frames, %lld batches, "
             "visibility %lld calls %.0f ms, draw %.0f ms)",
             why, (long long)g_nowTick, (double)g_watchSpeed, ms, g_seekFrames, g_seekBatches,
             g_seekVisCalls, g_seekVisMs, g_seekDrawMs);
    g_seekTick = -1;
    g_seekRestart = false;
    g_seekBlindNow = false;
    writeResult(b);
    if (g_seekBlindDone) {
        snprintf(b, sizeof(b), "itermap: the seek ran screen off for its first %.0f ms (cfg seekblind)",
                 g_seekBlindMs);
        writeResult(b);
    }
    if (g_cpLine && g_seekCpEvery > 0) writeResult(g_cpLine());
}

inline int seekLoops(float dt) {
    if (g_seekRestart || g_seekTick < 0) return 0;
    float ticksPerLoop = dt * tickrate::kTicksPerSecondF;
    if (!(ticksPerLoop > 0.5f)) ticksPerLoop = 1.f;
    const long long remT = g_seekTick - g_nowTick;
    if (remT <= 0) return 0;
    const int n = (int)((float)remT / ticksPerLoop);

    return n < 1 ? 0 : (n > kSeekLoopsMax ? kSeekLoopsMax : n);
}

inline bool seekArrived(bool dead, float dt) {
    if (g_seekRestart || g_seekTick < 0) return false;
    if (dead) return true;
    const long long slack = (long long)std::max(1.f, dt * tickrate::kTicksPerSecondF);
    return g_nowTick + slack > g_seekTick;
}

constexpr long long kSeekStepTicks = 5 * tickrate::kDefaultTicksPerSecond;
inline long long seekStep(int repeats) {
    long long mult = 1 + repeats / 6;
    if (mult > 6) mult = 6;
    return kSeekStepTicks * mult;
}

inline void seekBy(long long deltaTicks) {
    long long from = (g_seekTick >= 0) ? g_seekTick : g_nowTick;
    if (deltaTicks > 0 && from < g_nowTick) from = g_nowTick;
    g_seekStepTo = -1;
    seekToTick(from + deltaTicks);
}

inline void stepBack(long long ticks) {
    const long long want = g_nowTick - ticks;
    g_seekStepTo = want < 0 ? 0 : want;
    g_seekRepause = true;
    seekToTick(g_seekStepTo - kStepUndershoot);

    char b[224];
    snprintf(b, sizeof(b),
             "itermap: [stepback] from t=%lld by %lld -> want t=%lld, seek t=%lld, restart=%d",
             (long long)g_nowTick, ticks, (long long)g_seekStepTo,
             (long long)g_seekTick, (int)g_seekRestart);
    writeResult(b);
}

inline bool barLive() {
    if (!barVisible() || g_stripW <= 0.f || g_barTicks <= 1) return false;
    if (solvingNow()) return false;
    auto* pl = PlayLayer::get();
    return pl && pl->m_player1;
}

inline bool onBar(float x, float y) {
    const float slack = g_stripH * 0.9f;
    return x >= g_stripX - slack && x <= g_stripX + g_stripW + slack
        && y >= g_stripY - slack && y <= g_stripY + g_stripH + slack;
}

inline float barFrac(float x) {
    float f = (x - g_stripX) / g_stripW;
    if (f < 0.f) f = 0.f;
    if (f > 1.f) f = 1.f;
    return f;
}

class StripTouch : public cocos2d::CCLayer {
public:
    static StripTouch* create() {
        auto* r = new StripTouch();
        if (r && r->init()) { r->autorelease(); return r; }
        CC_SAFE_DELETE(r);
        return nullptr;
    }
    bool init() {
        if (!CCLayer::init()) return false;
        this->setTouchEnabled(true);
        return true;
    }
    void registerWithTouchDispatcher() override {

        cocos2d::CCDirector::sharedDirector()->getTouchDispatcher()
            ->addTargetedDelegate(this, -0x7000, true);
    }
    bool ccTouchBegan(cocos2d::CCTouch* t, cocos2d::CCEvent*) override {
        if (!t) return false;
        const cocos2d::CCPoint p = t->getLocation();
        const bool hit = onBar(p.x, p.y);

        if (hit && !barLive()) {
            auto* pl = PlayLayer::get();
            char b[192];
            snprintf(b, sizeof(b), "itermap: press on the bar refused - vis=%d w=%.1f len=%.1f "
                     "solving=%d play=%d player=%d",
                     (int)barVisible(), (double)g_stripW, (double)g_barTicks,
                     (int)solvingNow(), (int)(pl != nullptr),
                     (int)(pl && pl->m_player1));
            writeResult(b);
        }
        if (!hit || !barLive()) return false;
        g_dragging = true;
        g_dragFrac = barFrac(p.x);
        return true;
    }
    void ccTouchMoved(cocos2d::CCTouch* t, cocos2d::CCEvent*) override {
        if (!t || !g_dragging) return;
        g_dragFrac = barFrac(t->getLocation().x);
    }
    void ccTouchEnded(cocos2d::CCTouch* t, cocos2d::CCEvent*) override {
        if (!g_dragging) return;
        if (t) g_dragFrac = barFrac(t->getLocation().x);
        g_dragging = false;
        if (!barLive()) return;
        auto* pl = PlayLayer::get();
        seekToTick((long long)(g_dragFrac * (float)g_barTicks));
    }
    void ccTouchCancelled(cocos2d::CCTouch*, cocos2d::CCEvent*) override {
        g_dragging = false;
    }
};

inline void draw(cocos2d::CCNode* parent, PlayLayer* pl) {
    if (!parent) return;
    const float px = (pl && pl->m_player1) ? pl->m_player1->getPositionX() : 0.f;
    if (mapWanted() && pl && pl->m_level) ensureLoaded(pl->m_level->m_levelID.value());
    if (mapWanted()) logScreenMetrics(parent);

    if (barVisible() && !parent->getChildByTag(TOUCH_TAG)) {
        if (auto* tl = StripTouch::create()) {
            tl->setTag(TOUCH_TAG);
            tl->setID("seek-bar-touch"_spr);
            parent->addChild(tl, (1 << 20) + 1);
        }
    }

    drawCover(parent, g_dragging ? (g_dragFrac * (float)g_barTicks > (float)g_nowTick) : g_seekForward);
    drawLabel(parent, px);
    drawStrip(parent);
    drawWorld(pl ? pl->m_objectLayer : nullptr);
}

inline void toggle(int levelId) {

    ensureLoaded(levelId);

    g_mapPref = mapWanted() ? 0 : 1;
    char b[192];
    {
        std::lock_guard<std::mutex> lk(g_mu);
        ++g_generation;
        snprintf(b, sizeof(b), "itermap: %s (level %d, %zu deaths, %zu fixups, %d rounds)",
                 mapWanted() ? "shown" : "hidden", levelId, g_deaths.size(), g_fixups.size(),
                 g_rounds);
    }
    writeResult(b);
}

}
}
