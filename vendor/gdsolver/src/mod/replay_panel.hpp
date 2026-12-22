#pragma once

#include <chrono>
#include <filesystem>
#include <future>
#include <memory>

#include "mod/human_veto.hpp"
#include "mod/itermap.hpp"
#include "mod/replay_panel_geom.hpp"
#include "mod/session_hotkeys.hpp"

namespace p1 {
namespace replaypanel {

namespace pg = panelgeom;

constexpr int PANEL_TAG = 0x51D80;
constexpr int LABEL_TAG = 0x51D81;
constexpr int TOUCH_TAG = 0x51D82;

enum Mode { Full = 0, Recent = 1, Off = 2 };
inline int g_modePref = -1;
inline int mode() {
    if (g_modePref >= 0) return g_modePref;
    return g_cfg.replayPanel == 0 ? Off : g_cfg.replayPanel == 2 ? Recent : Full;
}
inline bool wanted() { return mode() != Off; }
inline const char* modeName() {
    return mode() == Full ? "full" : mode() == Recent ? "recent" : "off";
}

inline std::string readShared(const std::string& path, size_t cap = (size_t)512 << 20) {
    std::string out;
#ifdef GEODE_IS_WINDOWS
    const int wn = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wn <= 0) return out;
    std::wstring w((size_t)wn, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, w.data(), wn);
    HANDLE h = CreateFileW(w.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return out;
    LARGE_INTEGER sz{};
    if (GetFileSizeEx(h, &sz) && (unsigned long long)sz.QuadPart <= cap) {
        out.resize((size_t)sz.QuadPart);
        size_t got = 0;
        while (got < out.size()) {
            DWORD n = 0;
            const DWORD ask = (DWORD)std::min<size_t>(out.size() - got, 1u << 24);
            if (!ReadFile(h, out.data() + got, ask, &n, nullptr) || n == 0) break;
            got += n;
        }
        out.resize(got);
    }
    CloseHandle(h);
#else
    std::ifstream f(path, std::ios::binary);
    if (!f) return out;
    f.seekg(0, std::ios::end);
    const std::streamoff n = f.tellg();
    if (n < 0 || (unsigned long long)n > cap) return out;
    f.seekg(0);
    out.resize((size_t)n);
    f.read(out.data(), n);
    out.resize((size_t)f.gcount());
#endif
    return out;
}

struct LevelJob {
    std::string sig;
    std::shared_ptr<const pg::Level> level;
    size_t obb = 0;
    double ms = 0.0;
};
struct MoversJob {
    std::shared_ptr<const pg::Level> level;
    std::shared_ptr<const pg::Movers> movers;
    long long serial = -1, depth = -1;
    double ms = 0.0;
};

struct PlanJob {
    std::shared_ptr<const pg::Ghost> model;
    long long size = -1, mtime = 0;
    long long gen = -1;
    double ms = 0.0;
};

struct State {

    std::string levelSig;
    std::shared_ptr<const pg::Level> level;
    std::future<LevelJob> levelJob;

    std::shared_ptr<const pg::Track> gdTrack;
    std::shared_ptr<const pg::Track> track;

    std::vector<std::shared_ptr<const pg::Ghost>> ring;
    std::shared_ptr<const pg::Ghost> planStub, planShown;
    const pg::Ghost* lastPlan = nullptr;
    std::future<PlanJob> planJob;
    long long planGen = 0;
    long long planSize = -1;
    long long planMtime = 0;
    long long planStaleSize = -2, planStaleMtime = 0;
    long long plansRead = 0;
    bool planSaid = false;
    std::chrono::steady_clock::time_point planPolled = std::chrono::steady_clock::now();
    long long trackSerial = -2;
    size_t trackSrcRows = 0;
    long long staleSerial = -3;
    size_t staleRows = 0;

    std::shared_ptr<const pg::Movers> movers;
    std::vector<int> moverOf;
    long long moversSerial = -1, moversDepth = -1;
    long long askedSerial = -2, askedDepth = -2;
    std::future<MoversJob> moversJob;

    std::vector<pg::Mark> marks;
    size_t fixupsSeen = (size_t)-1;

    bool clockOn = false;
    pg::Clock clock;
    std::chrono::steady_clock::time_point last;
    pg::Camera cam;

    float leftEdge = 0.f;

    bool wasSolving = false;
    int levelId = -1;
    bool visible = false;
    long long frames = 0;
    double usSum = 0.0;
    long long runFrames = 0;
    double runUs = 0.0;
    long long runSkipped = 0;

    std::chrono::steady_clock::time_point lastFrame = std::chrono::steady_clock::now();
    bool drawn = false;
    bool held = false;

    std::chrono::steady_clock::time_point statSince = std::chrono::steady_clock::now();
    long long statFrames = 0, statHeld = 0, statOver40 = 0;
    double statGapSum = 0.0, statGapMax = 0.0;

    bool paused = false;
    int speedIdx = -1;
    bool owning = false;
    std::string lastText;

    cocos2d::CCRect box;
    bool boxValid = false;
    bool dragging = false;
    bool dragWasPaused = false;
    long long dragEvents = 0;

    float zoom = 1.f;
    bool freeView = false;
    float freeCx = 0.f, freeCy = 0.f;
    int hvDrag = 0;
    float hvX0 = 0.f, hvY0 = 0.f, hvX1 = 0.f, hvY1 = 0.f;
    std::vector<pg::FrameIn::VBox> humanBoxes, phantomBoxes;
    std::string hvStamp;
    bool followKeyWas = false;
};
inline State g_s;

inline double busyMs() { return std::max(80.0, 2.0 * g_cfg.frameBudgetMs); }
inline std::string planPath() { return std::string(DATA_DIR) + "/dp_tail.txt.trace.csv"; }
constexpr double kStatEverySec = 30.0;

inline void stretch(const pg::Track& tr, long long& a, long long& b) {
    pg::stretchOf(tr, mode() == Recent ? g_cfg.replayPanelSpan : 0, a, b);
}

inline void say(const std::string& line) {
    writeResult("replaypanel: " + line);
}

inline std::shared_ptr<const pg::Track> copyTrack(const std::vector<AnchorRow>& rows, long long serial) {
    auto tr = std::make_shared<pg::Track>();
    tr->f.resize(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        const AnchorRow& r = rows[i];
        if (!r.valid) continue;
        pg::Frame& f = tr->f[i];
        f.x = r.x; f.y = r.y; f.vy = r.vy;
        f.x2 = r.x2; f.y2 = r.y2;
        f.mode = (signed char)r.mode;
        f.flip = (signed char)(r.flip != 0);
        f.mini = (signed char)(r.mini != 0);
        f.dual = (signed char)(r.dual != 0);
        f.og = (signed char)(r.onGround != 0);
        f.gframe = (signed char)(r.gframe & 3);
        f.valid = true;
    }
    tr->serial = serial;
    tr->finish();
    return tr;
}

inline void rebuildShown(bool restart) {
    std::shared_ptr<const pg::Track> next = g_s.gdTrack;
    const pg::Ghost* plan = (g_s.planShown && !g_s.planShown->f.empty()) ? g_s.planShown.get() : nullptr;
    if (plan) {
        auto sp = std::make_shared<pg::Track>(pg::spliceGhost(g_s.gdTrack.get(), *plan));
        sp->serial = g_s.gdTrack ? g_s.gdTrack->serial : -2;
        next = sp;
    }
    const bool changed = next != g_s.track;
    g_s.track = next;
    if (!g_s.track) return;
    if (changed) g_s.fixupsSeen = (size_t)-1;

    const bool planChanged = plan != g_s.lastPlan;
    g_s.lastPlan = plan;
    if (!g_s.clockOn || restart || planChanged) {
        long long a, z;
        stretch(*g_s.track, a, z);
        g_s.clock = pg::Clock{(double)a, 0.0};
        g_s.clockOn = true;
        g_s.cam.on = false;
        g_s.last = std::chrono::steady_clock::now();
    }
}

inline void adoptTrack(std::shared_ptr<const pg::Track> tr, size_t srcRows, const char* what) {
    g_s.gdTrack = std::move(tr);
    g_s.trackSerial = g_s.gdTrack->serial;
    g_s.trackSrcRows = srcRows;
    char b[160];
    snprintf(b, sizeof(b), "path of the %s (attempt %lld): ticks %lld..%lld", what, g_s.trackSerial, g_s.gdTrack->first,
             g_s.gdTrack->last);
    say(b);
    rebuildShown(false);
}

inline void resetPath() {
    g_s.gdTrack.reset();
    g_s.track.reset();
    g_s.ring.clear();
    g_s.planStub.reset();
    g_s.planShown.reset();
    g_s.planSize = -1;
    g_s.planMtime = 0;
    g_s.plansRead = 0;
    g_s.planSaid = false;
    ++g_s.planGen;

    {
        long long sz = 0, mt = 0;
        std::error_code ec;
        const auto fs = std::filesystem::file_size(planPath(), ec);
        const auto ft = std::filesystem::last_write_time(planPath(), ec);
        if (!ec) { sz = (long long)fs; mt = (long long)ft.time_since_epoch().count(); g_s.planStaleSize = sz; g_s.planStaleMtime = mt; }
        else g_s.planStaleSize = -2;
    }
    g_s.lastPlan = nullptr;
    g_s.trackSerial = -2;
    g_s.trackSrcRows = 0;
    g_s.staleSerial = anchors::g_deepestSerial;
    g_s.staleRows = anchors::g_deepest.size();
    g_s.movers.reset();
    g_s.moverOf.clear();
    g_s.moversSerial = g_s.moversDepth = -1;
    g_s.askedSerial = g_s.askedDepth = -2;
    g_s.marks.clear();
    g_s.fixupsSeen = (size_t)-1;
    g_s.clockOn = false;
    g_s.cam.on = false;
}

inline void retire() {
    const bool had = g_s.track || g_s.level || g_s.movers;
    resetPath();
    g_s.level.reset();
    g_s.levelSig.clear();
    g_s.leftEdge = 0.f;
    g_s.levelId = -1;
    g_s.drawn = false;
    g_s.held = false;
    g_s.paused = false;
    g_s.owning = false;
    g_s.boxValid = false;
    g_s.dragging = false;
    g_s.dragEvents = 0;
    g_s.zoom = 1.f;
    g_s.freeView = false;
    g_s.hvDrag = 0;
    g_s.humanBoxes.clear();
    g_s.phantomBoxes.clear();
    g_s.hvStamp.clear();
    g_s.lastText.clear();
    if (had) {
        char b[160];
        snprintf(b, sizeof(b), "emptied (%lld frames drawn, %lld held while the game was busy, %.0f us a frame on average)",
                 g_s.runFrames, g_s.runSkipped, g_s.runFrames > 0 ? g_s.runUs / (double)g_s.runFrames : 0.0);
        say(b);
    }
    g_s.runFrames = 0;
    g_s.runUs = 0.0;
    g_s.runSkipped = 0;
}

inline void startLevelJob() {
    if (g_s.levelJob.valid()) return;
    const std::string sig = dpsolve::g_csvSig;
    std::string csv = dpsolve::g_csv;
    const std::string obbPath = std::string(DATA_DIR) + "/obb.txt";
    g_s.levelJob = std::async(std::launch::async, [sig, csv = std::move(csv), obbPath]() {
        const auto t0 = std::chrono::steady_clock::now();
        LevelJob j;
        j.sig = sig;
        const std::string obbText = readShared(obbPath, (size_t)64 << 20);
        const pg::ObbMap obb = pg::parseObb(obbText);
        j.obb = obb.size();
        j.level = std::make_shared<const pg::Level>(pg::parseObjrects(csv, &obb));
        j.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return j;
    });
}

inline void startMoversJob(long long tMax) {
    if (g_s.moversJob.valid() || !g_s.level || dpsolve::g_groupsPath.empty()) return;
    g_s.askedSerial = dpsolve::g_groupsSerial;
    g_s.askedDepth = dpsolve::g_groupsDepth;
    const std::string path = dpsolve::g_groupsPath;
    auto level = g_s.level;
    const long long serial = dpsolve::g_groupsSerial, depth = dpsolve::g_groupsDepth;
    g_s.moversJob = std::async(std::launch::async, [path, level, serial, depth, tMax]() {
        const auto t0 = std::chrono::steady_clock::now();
        MoversJob j;
        j.level = level;
        j.serial = serial;
        j.depth = depth;
        const std::string text = readShared(path);
        j.movers = std::make_shared<const pg::Movers>(pg::parseGroups(text, *level, tMax));
        j.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return j;
    });
}

inline bool ready(const std::future<LevelJob>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}
inline bool ready(const std::future<MoversJob>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}
inline bool ready(const std::future<PlanJob>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

constexpr long long kPlanMinTicks = 120;

inline bool planStampOf(long long& size, long long& mtime) {
    std::error_code ec;
    const std::string path = planPath();
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec) return false;
    const auto mt = std::filesystem::last_write_time(path, ec);
    if (ec) return false;
    size = (long long)sz;
    mtime = (long long)mt.time_since_epoch().count();
    return true;
}

inline void startPlanJob(long long size, long long mtime) {
    const std::string path = planPath();
    const long long gen = g_s.planGen;
    g_s.planJob = std::async(std::launch::async, [path, size, mtime, gen]() {
        const auto t0 = std::chrono::steady_clock::now();
        PlanJob j;
        j.size = size;
        j.mtime = mtime;
        j.gen = gen;
        const std::string text = readShared(path, (size_t)256 << 20);
        const pg::Track tr = pg::parseModelTrace(text);
        if (tr.first >= 0) j.model = pg::ghostOf(tr);
        j.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return j;
    });
}

inline std::shared_ptr<const pg::Ghost> deepestPlan() {
    std::shared_ptr<const pg::Ghost> best;
    for (const auto& g : g_s.ring)
        if (g && !g->f.empty() && (!best || g->endX() > best->endX())) best = g;
    return best ? best : g_s.planStub;
}

inline void applyPlan() {
    const auto best = deepestPlan();
    if (!best || best == g_s.planShown) return;
    g_s.planShown = best;
    if (wanted()) rebuildShown(false);
}

inline void pushPlan(const std::shared_ptr<const pg::Ghost>& g) {
    ++g_s.plansRead;
    if (g->last() - g->first() < kPlanMinTicks) {
        if (g_s.ring.empty()) g_s.planStub = g;
        return;
    }

    if (!g_s.ring.empty()) {
        const pg::Ghost& h = *g_s.ring.front();
        if (h.first() == g->first() && h.last() == g->last() && h.endX() == g->endX() && h.f.back().y == g->f.back().y) return;
    }
    g_s.ring.insert(g_s.ring.begin(), g);
    const size_t cap = (size_t)std::max<long long>(1, g_cfg.replayPanelPlans);
    if (g_s.ring.size() > cap) g_s.ring.resize(cap);
    g_s.planStub.reset();
    if (!g_s.planSaid) {
        g_s.planSaid = true;
        char b[200];
        snprintf(b, sizeof(b), "plan of the model: ticks %lld..%lld (from the anchor); the last %zu are drawn together, the deepest followed",
                 g->first(), g->last(), cap);
        say(b);
    }
}

inline void pollPlan() {
    if (ready(g_s.planJob)) {
        PlanJob j = g_s.planJob.get();
        if (j.gen != g_s.planGen) return;
        g_s.planSize = j.size;
        g_s.planMtime = j.mtime;
        if (j.model) {
            pushPlan(j.model);
            if (!g_s.planShown) applyPlan();
        }
    }
    const auto now = std::chrono::steady_clock::now();
    if (g_s.planJob.valid() || std::chrono::duration<double>(now - g_s.planPolled).count() < 1.0) return;
    g_s.planPolled = now;
    long long size = 0, mtime = 0;
    if (!planStampOf(size, mtime)) return;
    if (size == g_s.planSize && mtime == g_s.planMtime) return;
    if (size == g_s.planStaleSize && mtime == g_s.planStaleMtime) return;
    startPlanJob(size, mtime);
}

inline bool levelCurrent() { return g_s.level && g_s.levelSig == dpsolve::g_csvSig; }

inline void refresh() {

    if (!dpsolve::g_csv.empty() && dpsolve::g_csvSig != g_s.levelSig && !g_s.levelJob.valid()) {
        if (!g_s.levelSig.empty()) resetPath();
        startLevelJob();
    }
    if (ready(g_s.levelJob)) {
        LevelJob j = g_s.levelJob.get();
        if (j.sig == dpsolve::g_csvSig) {
            g_s.level = j.level;
            g_s.levelSig = j.sig;
            g_s.movers.reset();
            g_s.moverOf.clear();
            g_s.askedSerial = g_s.askedDepth = -2;
            char b[160];
            snprintf(b, sizeof(b), "level %zu boxes (%zu not drawn), %zu oriented boxes, read in %.1f ms",
                     j.level->objs.size(), j.level->hidden, j.obb, j.ms);
            say(b);
        }
    }

    const std::vector<AnchorRow>& rows = anchors::g_deepest;
    if (!rows.empty() && (anchors::g_deepestSerial != g_s.trackSerial || rows.size() != g_s.trackSrcRows)
        && !(anchors::g_deepestSerial == g_s.staleSerial && rows.size() == g_s.staleRows)) {
        adoptTrack(copyTrack(rows, anchors::g_deepestSerial), rows.size(), "deepest attempt");
    }

    if (ready(g_s.moversJob)) {
        MoversJob j = g_s.moversJob.get();
        if (j.level == g_s.level) {
            g_s.movers = j.movers;
            g_s.moversSerial = j.serial;
            g_s.moversDepth = j.depth;
            g_s.moverOf.assign(g_s.level->objs.size(), -1);
            for (size_t k = 0; k < g_s.movers->m.size(); ++k) g_s.moverOf[(size_t)g_s.movers->m[k].obj] = (int)k;
            char b[200];
            snprintf(b, sizeof(b), "moving geometry of attempt %lld: %zu objects, %lld rows up to tick %lld, read in %.1f ms",
                     g_s.moversSerial, g_s.movers->m.size(), g_s.movers->rowsRead, g_s.movers->cover, j.ms);
            say(b);
        }
    }
    if (g_s.level && g_s.track && !g_s.moversJob.valid() && !dpsolve::g_groupsPath.empty() && dpsolve::g_groupsDepth >= 0
        && (dpsolve::g_groupsSerial != g_s.askedSerial || dpsolve::g_groupsDepth != g_s.askedDepth))
        startMoversJob(g_s.track->last + 600);

    if (g_s.track) {
        std::lock_guard<std::mutex> lk(itermap::g_mu);
        if (itermap::g_fixups.size() != g_s.fixupsSeen) {
            g_s.fixupsSeen = itermap::g_fixups.size();
            g_s.marks.clear();
            for (const itermap::Fixup& fx : itermap::g_fixups) {
                const pg::Frame* f = g_s.track->at(fx.tick);
                if (f && std::fabs(f->x - fx.x) < 3.f && std::fabs(f->y - fx.y) < 3.f)
                    g_s.marks.push_back(pg::Mark{fx.tick, fx.x, fx.y, fx.kill != 0});
            }
            std::sort(g_s.marks.begin(), g_s.marks.end(),
                      [](const pg::Mark& a, const pg::Mark& b) { return a.t < b.t; });
        }
    }
}

inline cocos2d::CCRect panelBox(cocos2d::CCNode* parent, std::initializer_list<int> textTags) {
    using namespace cocos2d;
    const CCSize v = CCDirector::sharedDirector()->getWinSize();
    const float m = v.width * 0.012f;
    const float y0 = v.height * 0.50f, y1 = v.height - m;
    float right = 0.f;
    for (const int tag : textTags) {
        CCNode* n = parent->getChildByTag(tag);
        if (!n || !n->isVisible()) continue;
        const CCRect b = n->boundingBox();
        if (b.getMaxY() < y0 || b.getMinY() > y1) continue;
        right = std::max(right, b.getMaxX());
    }
    const float want = std::min(v.width * 0.60f, right + 5.f);
    g_s.leftEdge = std::max(g_s.leftEdge, std::max(v.width * 0.42f, want));
    return CCRect(g_s.leftEdge, y0, v.width - m - g_s.leftEdge, y1 - y0);
}

inline void initSpeed() {
    if (g_s.speedIdx >= 0) return;
    const float want = g_cfg.replayPanelSpeed > 0.f ? g_cfg.replayPanelSpeed : 1.f;
    int best = WATCH_SPEED_1X;
    for (int i = 0; i < WATCH_SPEED_N; ++i)
        if (std::fabs(std::log(WATCH_SPEEDS[i] / want)) < std::fabs(std::log(WATCH_SPEEDS[best] / want))) best = i;
    g_s.speedIdx = best;
}

inline void clampTick() {
    if (!g_s.track) return;
    long long a, z;
    stretch(*g_s.track, a, z);
    g_s.clock.tick = std::max((double)a, std::min((double)z, g_s.clock.tick));
}

inline void advanceClock(const pg::Track& tr) {
    using clk = std::chrono::steady_clock;
    const auto now = clk::now();
    double dt = std::chrono::duration<double>(now - g_s.last).count();
    g_s.last = now;
    if (dt > 0.1) dt = 0.1;
    if (g_s.paused) return;
    initSpeed();
    long long a, z;
    stretch(tr, a, z);
    if (g_s.clock.advance(dt, (double)WATCH_SPEEDS[g_s.speedIdx], a, z)) {
        g_s.cam.on = false;
        applyPlan();
    }
}

inline bool owns() { return g_s.owning; }

inline void keyPause() {
    g_s.paused = !g_s.paused;
    say(g_s.paused ? "paused (F2)" : "playing (F2)");
}
inline void keyStep(int ticks) {
    g_s.paused = true;
    g_s.clock.hold = 0.0;
    g_s.clock.tick += (double)ticks;
    clampTick();
}
inline void keySeek(long long ticks) {
    g_s.clock.hold = 0.0;
    g_s.clock.tick += (double)ticks;
    clampTick();
    g_s.cam.on = false;
}
inline void keySpeed(int dir) {
    initSpeed();
    g_s.speedIdx = std::max(0, std::min(WATCH_SPEED_N - 1, g_s.speedIdx + dir));
    char b[48];
    snprintf(b, sizeof(b), "pace %gx", (double)WATCH_SPEEDS[g_s.speedIdx]);
    say(b);
}

constexpr float kBarBandFrac = 0.08f;
constexpr float kBarBandMin = 12.f;
constexpr float kBarInset = 3.f;

inline bool onBar(float x, float y) {
    if (!g_s.boxValid || !g_s.owning) return false;
    const cocos2d::CCRect& b = g_s.box;
    const float slack = 4.f;
    return x >= b.getMinX() - slack && x <= b.getMaxX() + slack && y >= b.getMinY() - slack
        && y <= b.getMinY() + std::max(kBarBandMin, b.size.height * kBarBandFrac);
}

inline float barFrac(float x) {
    const float x0 = g_s.box.getMinX() + kBarInset, x1 = g_s.box.getMaxX() - kBarInset;
    const float f = x1 > x0 ? (x - x0) / (x1 - x0) : 0.f;
    return std::max(0.f, std::min(1.f, f));
}

inline long long seekToFrac(float f) {
    if (!g_s.track) return -1;
    long long a, z;
    stretch(*g_s.track, a, z);
    g_s.clock.hold = 0.0;
    g_s.clock.tick = (double)a + (double)f * (double)(z - a);
    clampTick();
    g_s.cam.on = false;
    return (long long)std::floor(g_s.clock.tick);
}

inline bool pressAt(float x, float y) {
    if (!onBar(x, y) || !g_s.track) return false;
    g_s.dragging = true;
    g_s.dragWasPaused = g_s.paused;
    g_s.paused = true;
    const long long t = seekToFrac(barFrac(x));
    if (++g_s.dragEvents <= 5) {
        char b[96];
        snprintf(b, sizeof(b), "mouse: press on the bar at %.0f%% -> tick %lld", (double)(barFrac(x) * 100.f), t);
        say(b);
    }
    return true;
}
inline void dragTo(float x) {
    if (g_s.dragging) seekToFrac(barFrac(x));
}

inline void letGo(float x, bool cancelled) {
    if (!g_s.dragging) return;
    long long t = (long long)std::floor(g_s.clock.tick);
    if (!cancelled) t = seekToFrac(barFrac(x));
    g_s.dragging = false;
    g_s.paused = g_s.dragWasPaused;
    g_s.last = std::chrono::steady_clock::now();
    if (g_s.dragEvents <= 5) {
        char b[96];
        snprintf(b, sizeof(b), "mouse: %s at tick %lld (%s)", cancelled ? "cancelled" : "released", t,
                 g_s.paused ? "stopped" : "playing");
        say(b);
    }
}

inline void autoMouse() {
    const auto& v = itermap::g_panelMouseAuto;
    static size_t idx = 0;
    static int dragFrame = -1;
    static bool armed = false;
    static std::chrono::steady_clock::time_point t0;
    if (v.empty() || !g_s.boxValid || !g_s.owning) {
        armed = false;
        return;
    }
    if (!armed) { armed = true; idx = 0; dragFrame = -1; t0 = std::chrono::steady_clock::now(); }
    if (idx * 3 >= v.size()) return;
    const double s = v[idx * 3], f0 = v[idx * 3 + 1], f1 = v[idx * 3 + 2];
    const float w = g_s.box.size.width - 2.f * kBarInset;
    auto X = [&](double f) { return g_s.box.getMinX() + kBarInset + (float)f * w; };
    const float y = g_s.box.getMinY() + 2.f;
    if (dragFrame < 0) {
        if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < s) return;
        if (!pressAt(X(f0), y)) { ++idx; return; }
        if (f1 < 0.0) { letGo(X(f0), false); ++idx; return; }
        dragFrame = 0;
        return;
    }
    ++dragFrame;
    const double f = f0 + (f1 - f0) * std::min(1.0, dragFrame / 8.0);
    dragTo(X(f));
    if (dragFrame >= 8) { letGo(X(f1), false); dragFrame = -1; ++idx; }
}

inline bool vetoOn() {
#ifdef GEODE_IS_WINDOWS
    return g_cfg.humanVeto != 0;
#else
    return false;
#endif
}

inline bool viewOn() {
#ifdef GEODE_IS_WINDOWS
    return true;
#else
    return false;
#endif
}
inline bool inPicture(float x, float y) {
    if (!g_s.boxValid || !g_s.owning) return false;
    const cocos2d::CCRect& b = g_s.box;
    return x >= b.getMinX() && x <= b.getMaxX() && y >= b.getMinY() && y <= b.getMaxY() && !onBar(x, y);
}

inline bool worldAt(float sx, float sy, double& wx, double& wy) {
    if (!g_s.cam.viewValid) return false;
    const pg::View& v = g_s.cam.view;
    const float px = sx - g_s.box.getMinX(), py = sy - g_s.box.getMinY();
    wx = (double)v.cx + (double)(px - v.px) / (double)v.scale;
    wy = (double)v.cy + (double)(py - v.py) / (double)v.scale;
    return true;
}

inline void detachView() {
    if (g_s.freeView || !g_s.cam.viewValid) return;
    const pg::View& v = g_s.cam.view;
    g_s.freeCx = v.cx + (g_s.box.size.width * 0.5f - v.px) / v.scale;
    g_s.freeCy = v.cy + (g_s.box.size.height * 0.5f - v.py) / v.scale;
    g_s.freeView = true;
}
inline void zoomAt(float sx, float sy, int dir) {
    if (!g_s.cam.viewValid || dir == 0) return;
    double wx, wy;
    if (!worldAt(sx, sy, wx, wy)) return;
    const float oldZoom = g_s.zoom;
    g_s.zoom = std::max(0.25f, std::min(32.f, g_s.zoom * (dir > 0 ? 1.25f : 0.8f)));
    if (g_s.zoom == oldZoom) return;
    const float W = g_s.box.size.width, H = g_s.box.size.height;
    const float newScale = (W / 640.f) * g_s.zoom;
    const float px = sx - g_s.box.getMinX(), py = sy - g_s.box.getMinY();
    if (!g_s.freeView) return;
    g_s.freeCx = (float)wx - (px - W * 0.5f) / newScale;
    g_s.freeCy = (float)wy - (py - H * 0.5f) / newScale;
}
inline void vetoPress(float x, float y) {
    g_s.hvDrag = (vetoOn() && keyHeld(Key::Veto)) ? 1 : 2;
    g_s.hvX0 = g_s.hvX1 = x;
    g_s.hvY0 = g_s.hvY1 = y;
    if (g_s.hvDrag == 2) detachView();
}
inline void vetoMove(float x, float y) {
    if (g_s.hvDrag == 1) {
        g_s.hvX1 = x; g_s.hvY1 = y;
    } else if (g_s.hvDrag == 2 && g_s.cam.viewValid) {
        const float scale = g_s.cam.view.scale;
        g_s.freeCx -= (x - g_s.hvX1) / scale;
        g_s.freeCy -= (y - g_s.hvY1) / scale;
        g_s.hvX1 = x; g_s.hvY1 = y;
    }
}

inline void vetoRelease(float x, float y, bool cancelled) {
    const int mode = g_s.hvDrag;
    g_s.hvDrag = 0;
    if (mode != 1 || cancelled) return;
    const float dx = std::fabs(x - g_s.hvX0), dy = std::fabs(y - g_s.hvY0);
    double ax, ay, bx, by;
    if (!worldAt(g_s.hvX0, g_s.hvY0, ax, ay) || !worldAt(x, y, bx, by)) return;
    if (dx < 3.f && dy < 3.f) {
        const int n = humanveto::removeAt(bx, by);
        char b[120];
        snprintf(b, sizeof(b), "veto: %s at x %.0f y %.0f", n ? "removed the box" : "no box here", bx, by);
        say(b);
    } else {
        humanveto::Box box;
        box.x0 = std::min(ax, bx); box.x1 = std::max(ax, bx);
        box.y0 = std::min(ay, by); box.y1 = std::max(ay, by);
        box.mode = -1;
        const bool ok = humanveto::append(box);
        char b[200];
        snprintf(b, sizeof(b), "veto: %s x %.1f..%.1f y %.1f..%.1f (%s)", ok ? "put down" : "COULD NOT WRITE", box.x0, box.x1, box.y0, box.y1,
                 humanveto::path().c_str());
        say(b);
    }
    g_s.hvStamp.clear();
}

inline void refreshVetoBoxes() {
    std::error_code ec;
    const std::string pth = humanveto::path();
    const auto sz = std::filesystem::file_size(pth, ec);
    const auto tm = std::filesystem::last_write_time(pth, ec);
    const std::string stamp = ec ? std::string("-") : std::to_string((long long)sz) + "/" + std::to_string((long long)tm.time_since_epoch().count());
    if (stamp != g_s.hvStamp) {
        g_s.hvStamp = stamp;
        g_s.humanBoxes.clear();
        for (const humanveto::Box& b : humanveto::read())
            g_s.humanBoxes.push_back({(float)b.x0, (float)b.x1, (float)b.y0, (float)b.y1});
        char vb[160];
        snprintf(vb, sizeof(vb), "veto: %zu box(es) read from %s", g_s.humanBoxes.size(), pth.c_str());
        say(vb);
    }
    g_s.phantomBoxes.clear();
    if (humanveto::loopBands)
        for (const std::string& s : *humanveto::loopBands) {
            humanveto::Box b;
            if (humanveto::parseLine(s, b)) g_s.phantomBoxes.push_back({(float)b.x0, (float)b.x1, (float)b.y0, (float)b.y1});
        }
}

class PanelTouch : public cocos2d::CCLayer {
public:
    static PanelTouch* create() {
        auto* r = new PanelTouch();
        if (r && r->init()) { r->autorelease(); return r; }
        CC_SAFE_DELETE(r);
        return nullptr;
    }
    bool init() {
        if (!CCLayer::init()) return false;
        this->setTouchEnabled(true);
        this->setMouseEnabled(true);
        return true;
    }
    void registerWithTouchDispatcher() override {
        cocos2d::CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -0x7001, true);
    }
    bool ccTouchBegan(cocos2d::CCTouch* t, cocos2d::CCEvent*) override {
        if (!t) return false;
        const cocos2d::CCPoint p = t->getLocation();
        if (pressAt(p.x, p.y)) return true;
        if (viewOn() && inPicture(p.x, p.y)) { vetoPress(p.x, p.y); return true; }
        return false;
    }
    void ccTouchMoved(cocos2d::CCTouch* t, cocos2d::CCEvent*) override {
        if (!t) return;
        if (g_s.hvDrag) { vetoMove(t->getLocation().x, t->getLocation().y); return; }
        dragTo(t->getLocation().x);
    }
    void ccTouchEnded(cocos2d::CCTouch* t, cocos2d::CCEvent*) override {
        if (g_s.hvDrag) { vetoRelease(t ? t->getLocation().x : 0.f, t ? t->getLocation().y : 0.f, t == nullptr); return; }
        letGo(t ? t->getLocation().x : g_s.box.getMinX(), t == nullptr);
    }
    void ccTouchCancelled(cocos2d::CCTouch*, cocos2d::CCEvent*) override {
        if (g_s.hvDrag) { vetoRelease(0.f, 0.f, true); return; }
        letGo(0.f, true);
    }

    bool scrollWheel(float y, float) override {
        if (!viewOn()) return false;
        const cocos2d::CCPoint m = geode::cocos::getMousePos();
        if (!inPicture(m.x, m.y)) return false;
        zoomAt(m.x, m.y, y > 0.f ? -1 : (y < 0.f ? 1 : 0));
        return true;
    }
};

inline cocos2d::ccColor4F premul(const pg::Color& c) {
    return cocos2d::ccColor4F{c.r * c.a, c.g * c.a, c.b * c.a, c.a};
}

inline void emit(cocos2d::CCDrawNode* n, const pg::Scene& sc, float ox, float oy) {
    using namespace cocos2d;
    static thread_local std::vector<CCPoint> v;
    n->clear();
    for (const pg::Prim& p : sc.prims) {
        const float* q = sc.pts.data() + p.off;
        switch (p.kind) {
            case pg::Prim::Poly: {
                v.resize((size_t)p.n);
                for (int i = 0; i < p.n; ++i) v[(size_t)i] = CCPoint(ox + q[2 * i], oy + q[2 * i + 1]);
                n->drawPolygon(v.data(), (unsigned)p.n, premul(p.fill), p.lw, premul(p.line));
                break;
            }
            case pg::Prim::Seg:
                n->drawSegment(CCPoint(ox + q[0], oy + q[1]), CCPoint(ox + q[2], oy + q[3]), p.lw, premul(p.line));
                break;
            case pg::Prim::Dot:
                n->drawDot(CCPoint(ox + q[0], oy + q[1]), p.lw, premul(p.line));
                break;
        }
    }
}

inline cocos2d::CCLabelBMFont* label(cocos2d::CCNode* parent) {
    using namespace cocos2d;
    auto* lbl = static_cast<CCLabelBMFont*>(parent->getChildByTag(LABEL_TAG));
    if (!lbl) {
        lbl = CCLabelBMFont::create("", "chatFont.fnt");
        if (!lbl) return nullptr;
        lbl->setTag(LABEL_TAG);
        lbl->setID("replay-panel-label"_spr);
        lbl->setAnchorPoint({0.f, 1.f});
        lbl->setScale(0.34f);
        lbl->setZOrder((1 << 20) + 3);
        parent->addChild(lbl);
    }
    return lbl;
}

inline void hide(cocos2d::CCNode* parent) {
    if (auto* n = parent->getChildByTag(PANEL_TAG)) {
        n->setVisible(false);
        static_cast<cocos2d::CCDrawNode*>(n)->clear();
    }
    if (auto* l = parent->getChildByTag(LABEL_TAG)) {
        l->setVisible(false);
        static_cast<cocos2d::CCLabelBMFont*>(l)->setString("");
    }
}

inline void update(cocos2d::CCNode* parent, bool show, std::initializer_list<int> textTags) {
    using namespace cocos2d;
    if (!parent) return;
    const auto tNow = std::chrono::steady_clock::now();
    const double gapMs = std::chrono::duration<double, std::milli>(tNow - g_s.lastFrame).count();
    g_s.lastFrame = tNow;
    const bool solving = showingSolve();
    if (solving != g_s.wasSolving) {
        g_s.wasSolving = solving;
        retire();
    }

    if (solving && g_s.levelId != g_cfg.levelId) {
        const bool changed = g_s.levelId != -1;
        if (changed) retire();
        g_s.levelId = g_cfg.levelId;
    }

    if (solving) pollPlan();
    if (!solving || !show || !wanted() || renderingOn()) {
        g_s.owning = false;
        g_s.boxValid = false;
        if (g_s.dragging) letGo(0.f, true);
        if (g_s.visible) { hide(parent); g_s.visible = false; }
        return;
    }
    if (!g_s.visible) {
        g_s.last = tNow;
        g_s.cam.on = false;
    }
    g_s.visible = true;
    g_s.owning = (bool)g_s.track;

    ++g_s.statFrames;
    g_s.statGapSum += gapMs;
    g_s.statGapMax = std::max(g_s.statGapMax, gapMs);
    if (gapMs > 40.0) ++g_s.statOver40;
    if (std::chrono::duration<double>(tNow - g_s.statSince).count() >= kStatEverySec) {
        char b[260];
        snprintf(b, sizeof(b), "last %.0f s: %lld frames, %lld held while the game was busy (gap > %.0f ms), "
                 "%lld of them over 40 ms, mean gap %.1f ms, longest %.0f ms (budget %.0f ms); plans read %lld, %zu in the ring",
                 std::chrono::duration<double>(tNow - g_s.statSince).count(), g_s.statFrames, g_s.statHeld, busyMs(),
                 g_s.statOver40, g_s.statFrames > 0 ? g_s.statGapSum / (double)g_s.statFrames : 0.0, g_s.statGapMax, g_cfg.frameBudgetMs,
                 g_s.plansRead, g_s.ring.size());
        say(b);
        g_s.statSince = tNow;
        g_s.statFrames = g_s.statHeld = g_s.statOver40 = 0;
        g_s.statGapSum = g_s.statGapMax = 0.0;
    }
    if (gapMs > busyMs() && g_s.drawn && parent->getChildByTag(PANEL_TAG) && parent->getChildByTag(LABEL_TAG)) {
        ++g_s.runSkipped;
        ++g_s.statHeld;
        g_s.last = tNow;
        if (!g_s.held) {
            g_s.held = true;
            if (auto* l = static_cast<CCLabelBMFont*>(parent->getChildByTag(LABEL_TAG))) {
                const std::string held = g_s.lastText + "  [held: the game is busy]";
                l->setString(held.c_str());
            }
        }
        return;
    }
    g_s.held = false;
    const auto c0 = std::chrono::steady_clock::now();
    refresh();

    auto* n = itermap::drawNode(parent, PANEL_TAG, "replay-panel"_spr, (1 << 20) + 2);
    auto* lbl = label(parent);
    if (!n || !lbl) return;
    n->setVisible(true);
    lbl->setVisible(true);

    const CCRect box = panelBox(parent, textTags);
    g_s.box = box;
    g_s.boxValid = true;

    if (!parent->getChildByTag(TOUCH_TAG)) {
        if (auto* tl = PanelTouch::create()) {
            tl->setTag(TOUCH_TAG);
            tl->setID("replay-panel-touch"_spr);
            parent->addChild(tl, (1 << 20) + 4);
        }
    }
    static pg::Scene S;
    std::string text;
    const pg::Track* tr = g_s.track.get();
    if (!tr || tr->last < 0 || !levelCurrent()) {
        S.reset(pg::Box{0.f, 0.f, box.size.width, box.size.height});
        S.rect(0.f, 0.f, box.size.width, box.size.height, pg::Color{0.f, 0.f, 0.f, 0.72f});
        text = !levelCurrent() ? "replay panel: reading the level..."
                               : "replay panel: waiting for a verified path";
    } else {
        advanceClock(*tr);
        tr = g_s.track.get();
        clampTick();
        pg::FrameIn in;
        in.level = g_s.level.get();
        in.movers = g_s.movers.get();
        in.moverOf = &g_s.moverOf;
        in.moversOfThisAttempt = g_s.movers && g_s.moversSerial == tr->serial;
        in.track = tr;
        in.marks = &g_s.marks;
        if (!g_s.ring.empty()) {
            in.ghosts = &g_s.ring;
            in.focus = g_s.planShown.get();
        }
        stretch(*tr, in.a, in.z);
        in.t = std::max(in.a, std::min(in.z, (long long)std::floor(g_s.clock.tick)));
        in.W = box.size.width;
        in.H = box.size.height;
        if (viewOn()) {
            const bool follow = keyHeld(Key::PanelFollow);
            if (follow && !g_s.followKeyWas) { g_s.zoom = 1.f; g_s.freeView = false; g_s.cam.on = false; say("panel: back on the player"); }
            g_s.followKeyWas = follow;
            in.zoom = g_s.zoom;
            in.freeView = g_s.freeView;
            in.freeCx = g_s.freeCx;
            in.freeCy = g_s.freeCy;
            if (vetoOn()) {
                refreshVetoBoxes();
                in.humanBoxes = &g_s.humanBoxes;
                in.phantomBoxes = &g_s.phantomBoxes;
                if (g_s.hvDrag == 1) {
                    in.dragBox = true;
                    in.dragX0 = g_s.hvX0 - box.getMinX(); in.dragY0 = g_s.hvY0 - box.getMinY();
                    in.dragX1 = g_s.hvX1 - box.getMinX(); in.dragY1 = g_s.hvY1 - box.getMinY();
                }
            }
        }
        text = pg::buildFrame(S, in, g_s.cam);
        if (vetoOn()) {
            char vb[96];
            snprintf(vb, sizeof(vb), "  veto: %zu mine, %zu loop's%s  zoom %.2gx%s", g_s.humanBoxes.size(), g_s.phantomBoxes.size(),
                     keyHeld(Key::Veto) ? " [V]" : "", (double)g_s.zoom, g_s.freeView ? " [free]" : "");
            text += vb;
        } else if (viewOn() && (g_s.freeView || g_s.zoom != 1.f)) {
            char vb[64];
            snprintf(vb, sizeof(vb), "  zoom %.2gx%s", (double)g_s.zoom, g_s.freeView ? " [free]" : "");
            text += vb;
        }
        initSpeed();
        char st[64];
        snprintf(st, sizeof(st), "  %s %gx%s", modeName(), (double)WATCH_SPEEDS[g_s.speedIdx],
                 g_s.paused ? " [paused]" : "");
        text += st;
    }
    autoMouse();
    emit(n, S, box.origin.x, box.origin.y);
    g_s.drawn = true;
    g_s.lastText = text;
    if (text != lbl->getString()) lbl->setString(text.c_str());
    lbl->setPosition({box.origin.x + 3.f, box.origin.y + box.size.height - 2.f});

    ++g_s.frames;
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - c0).count();
    g_s.usSum += us;
    ++g_s.runFrames;
    g_s.runUs += us;
    if (g_s.frames % 2000 == 0) {
        char b[160];
        snprintf(b, sizeof(b), "%lld frames, %.0f us a frame on average, %zu primitives in the last",
                 g_s.frames, g_s.usSum / 2000.0, S.prims.size());
        say(b);
        g_s.usSum = 0.0;
    }
}

inline void toggle() {
    static const int order[] = {Full, Recent, Off};
    int i = 0;
    while (i < 2 && order[i] != mode()) ++i;
    g_modePref = order[(i + 1) % 3];
    if (wanted()) rebuildShown(true);
    say(modeName());
}

inline double unconfirmedX() {
    const auto g = deepestPlan();
    if (!g || g->f.empty() || g->f.back().gframe != 0) return -1.0;
    return (double)g->endX();
}

}
}
