// Auto-Macro v2: beam-search bot for Geometry Dash (Geode mod)
//
// Pause a CLASSIC level -> press "Gen Macro". The mod resets the level in practice mode and searches
// for a click sequence using the game's own physics.
//
// What changed from v1 (DFS) and why it copes with harder levels:
//   * BEAM SEARCH instead of DFS. All candidate states advance together, one decision layer at a time.
//     Memory is O(beam width), not O(level length), so long levels no longer blow up.
//   * DIVERSITY. Survivors are kept per (y, y-velocity, gamemode, held) "cell", so the beam does not
//     collapse onto one near-identical line. A bad early commitment is usually covered by a sibling.
//   * KEYFRAME BACKTRACKING. About once a second the mod stores a few diverse states. If the whole
//     beam dies, it rewinds to an older keyframe, widens the beam, and tries again; repeated failures
//     in the same spot rewind further back each time.
//   * LIGHTWEIGHT PATHS. Clicks are stored as a shared parent-pointer list, not per-state vectors.
//   * Settings (mod.json): beam width, max beam width, ticks per decision.
//
// NOT COMPILED OR TESTED by the author. Things most likely to need a tweak on your GD + Geode
// version are marked  // VERIFY

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <cstdint>
#include <Geode/binding/PlayerCheckpoint.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <numeric>
#include <random>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <gdr/gdr.hpp> // GDReplayFormat, added through CMake (CPM), NOT copied into src/

#ifdef GEODE_IS_WINDOWS
#include <Windows.h> // QueryThreadCycleTime, used only by the [AutoMacro perf] diagnostics  // VERIFY
#endif

using namespace geode::prelude;

namespace {
    constexpr float  TPS               = 240.f;  // physics ticks per second (GD default)
    // Spend a larger slice per rendered frame on search. The old 10 ms budget made
    // even short levels advance at only a fraction of real time on slower machines.
    // A higher budget made the game unresponsive without increasing the number
    // of expansions; each individual checkpoint/physics step dominates instead.
    constexpr double BUDGET_MS         = 30.0;
    constexpr int    FRAME_OFFSET      = 0;      // shift if the replay is off by one frame in Eclipse
    // Experiment switch: clear the game's leftover-time accumulator before every manual step (see stepTick).
    // Set to false to get the plain behaviour again and compare the "[AutoMacro timing]" lines.
    constexpr bool   CLEAR_EXTRA_DELTA = true;
    // Before the search starts, replay one fixed input pattern twice from the root snapshot and compare the
    // two runs tick by tick. Logs the first tick/field that differs. Turn off once you trust the setup.
    // Keep the diagnostic available in source, but don't spend 480 physics ticks
    // before every search. It was a large startup delay and isn't part of solving.
    constexpr bool   DETERMINISM_TEST_ON_START = false;
    constexpr int    DET_TEST_TICKS    = 240;

    // CPU cycles this thread has actually executed (not wall time). Comparing cycles-per-ms during restore
    // with cycles-per-ms during the physics stride tells us whether restore is computing or waiting.
    unsigned long long threadCycles() {
#ifdef GEODE_IS_WINDOWS
        ULONG64 c = 0;
        QueryThreadCycleTime(GetCurrentThread(), &c);
        return static_cast<unsigned long long>(c);
#else
        return 0;
#endif
    }

    constexpr int    KEY_EVERY_TICKS   = 240;    // keyframe roughly once per second of level time
    constexpr size_t KEY_KEEP          = 16;     // states stored per keyframe
    constexpr size_t MAX_KEYFRAMES     = 60;     // memory cap (the oldest after the root get dropped)
    constexpr int    MAX_FAIL_STREAK   = 12;     // give up after this many consecutive failures in one area

    constexpr int    PER_CELL          = 3;      // max candidate states per cell per layer
    constexpr float  CELL_Y            = 6.f;    // y bucket size (game units)
    constexpr float  CELL_VEL          = 1.f;    // y-velocity bucket size

    struct State {
        CheckpointObject* cp = nullptr; // owns one reference
        int      tick = 0;              // tick index at the start of the next decision
        bool     holding = false;
        int      tail = -1;             // index into Bot::hist (last click on this line), -1 = none
        uint64_t cell = 0;
        double   extraDelta = 0.0;      // GJBaseGameLayer::m_extraDelta; the checkpoint does NOT save it
    };

    struct Hist { // one click event
        int  parent;
        int  tick;
        bool down;
    };

    struct Keyframe {
        int tick = 0;
        std::vector<State> states; // each owns one reference
    };

    struct Bot {
        // run state
        bool running = false;
        bool died = false;
        bool completed = false;
        bool pendingToggle = false;
        bool holding = false;
        bool inStep = false; // true while we step the game ourselves
        bool warm = false;   // level is running normally until its first physics ticks have happened
        int  warmFrames = 0;
        int  stuck = 0;      // consecutive strides in which the game did not advance
        int  calls = 0;      // diagnostic: every processCommands call
        int  halfCalls = 0;  // diagnostic: ...of which isHalfTick == true
        bool wasPractice = false;
        int  ticks = 0;
        int  rootTick = 0; // the root snapshot is taken after warm-up, so this is not always zero

        // parameters (from settings)
        int    stride = 8;
        size_t beamBase = 4;
        size_t beamMax = 24;
        size_t beam = 4;

        // search state
        std::vector<State> cur, next;
        size_t ci = 0;
        int    child = 0;
        int    layerTick = 0;
        int    lastKeyTick = 0;
        int    bestTick = 0;
        int    lastFailTick = -1000000;
        int    failStreak = 0;
        int    retryUntil = 0;
        int    retries = 0;
        size_t expanded = 0;
        size_t deaths = 0;
        // per-phase timing (ms), summed over `timedN` expansions; printed and reset in the pump log
        double msRestore = 0, msStride = 0, msSnap = 0;
        unsigned long long cycRestore = 0, cycStride = 0;
        size_t timedN = 0;

        std::vector<Hist> hist;
        std::vector<Keyframe> keyframes;
        std::unordered_set<uint64_t> seen;
        std::unordered_map<uint64_t, int> cellCount;
        std::mt19937 rng{12345};

        CCLabelBMFont* label = nullptr;

        static Bot& get() {
            static Bot b;
            return b;
        }
    };

    uint64_t mix(uint64_t h, uint64_t v) {
        h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return h;
    }

    uint64_t q(float v, float scale) {
        return static_cast<uint64_t>(static_cast<int64_t>(std::lround(v * scale)));
    }

    uint64_t modeBits(PlayerObject* p) { // VERIFY: these PlayerObject fields
        uint64_t m = 0;
        if (p->m_isShip) m |= 1;
        if (p->m_isBall) m |= 2;
        if (p->m_isBird) m |= 4;
        if (p->m_isDart) m |= 8;
        if (p->m_isRobot) m |= 16;
        if (p->m_isSpider) m |= 32;
        if (p->m_isSwing) m |= 64;
        if (p->m_isUpsideDown) m |= 128;
        return m;
    }

    struct Keys {
        uint64_t exact;
        uint64_t cell;
    };

    Keys makeKeys(GJBaseGameLayer* gl, int tick, bool holding) {
        auto p1 = gl->m_player1;
        uint64_t e = 1469598103934665603ULL;
        uint64_t c = 1099511628211ULL;

        uint64_t mb = modeBits(p1);
        e = mix(e, static_cast<uint64_t>(tick));
        e = mix(e, q(p1->getPositionX(), 4.f));
        e = mix(e, q(p1->getPositionY(), 4.f));
        e = mix(e, q(static_cast<float>(p1->m_yVelocity), 16.f)); // VERIFY
        e = mix(e, mb);
        e = mix(e, holding ? 1ULL : 0ULL);

        c = mix(c, q(p1->getPositionY(), 1.f / CELL_Y));
        c = mix(c, q(static_cast<float>(p1->m_yVelocity), 1.f / CELL_VEL));
        c = mix(c, mb);
        c = mix(c, holding ? 1ULL : 0ULL);

        if (gl->m_gameState.m_isDualMode && gl->m_player2) { // VERIFY: m_gameState.m_isDualMode
            auto p2 = gl->m_player2;
            e = mix(e, q(p2->getPositionY(), 4.f));
            e = mix(e, q(static_cast<float>(p2->m_yVelocity), 16.f));
            c = mix(c, q(p2->getPositionY(), 1.f / CELL_Y));
            c = mix(c, q(static_cast<float>(p2->m_yVelocity), 1.f / CELL_VEL));
        }
        return {e, c};
    }

    int64_t readSetting(char const* id, int64_t def, int64_t lo, int64_t hi) {
        int64_t v = def;
        if (Mod::get()->hasSetting(id)) v = Mod::get()->getSettingValue<int64_t>(id);
        return std::clamp(v, lo, hi);
    }

    void releaseStates(std::vector<State>& v) {
        for (auto& s : v) {
            if (s.cp) s.cp->release();
        }
        v.clear();
    }

    // Picks up to n indices, round-robin across cells so the picks are spread out.
    std::vector<size_t> pickDiverse(std::vector<State> const& v, size_t n) {
        auto& b = Bot::get();
        std::vector<size_t> idx(v.size());
        std::iota(idx.begin(), idx.end(), 0);
        std::shuffle(idx.begin(), idx.end(), b.rng);

        std::unordered_map<uint64_t, int> rank;
        std::vector<std::pair<int, size_t>> ranked;
        ranked.reserve(idx.size());
        for (auto i : idx) ranked.push_back({rank[v[i].cell]++, i});
        std::stable_sort(ranked.begin(), ranked.end(), [](auto const& a, auto const& c) { return a.first < c.first; });

        std::vector<size_t> out;
        for (size_t k = 0; k < ranked.size() && out.size() < n; k++) out.push_back(ranked[k].second);
        return out;
    }

    // ---- determinism test helpers ---------------------------------------------------------------
    struct TickState {
        float  nodeX = 0, nodeY = 0, physX = 0, physY = 0, rot = 0;
        double yVel = 0, extraDelta = 0, levelTime = 0;
        unsigned int progress = 0;
        int  ticks = 0;
        bool died = false, completed = false;
    };

    TickState readTickState(PlayLayer* pl) {
        auto& b = Bot::get();
        TickState t;
        auto p = pl->m_player1;
        t.nodeX = p->getPositionX();
        t.nodeY = p->getPositionY();
        t.physX = p->m_position.x;
        t.physY = p->m_position.y;
        t.rot = p->getRotation();
        t.yVel = static_cast<double>(p->m_yVelocity);
        t.extraDelta = static_cast<double>(pl->m_extraDelta);
        t.levelTime = static_cast<double>(pl->m_gameState.m_levelTime);
        t.progress = pl->m_gameState.m_currentProgress;
        t.ticks = b.ticks;
        t.died = b.died;
        t.completed = b.completed;
        return t;
    }

    // Exact comparison on purpose: the same code from the same state should be bit-identical.
    char const* firstDiff(TickState const& a, TickState const& c) {
        if (a.nodeX != c.nodeX) return "nodeX";
        if (a.nodeY != c.nodeY) return "nodeY";
        if (a.physX != c.physX) return "physX";
        if (a.physY != c.physY) return "physY";
        if (a.rot != c.rot) return "rotation";
        if (a.yVel != c.yVel) return "yVelocity";
        if (a.extraDelta != c.extraDelta) return "extraDelta";
        if (a.levelTime != c.levelTime) return "levelTime";
        if (a.progress != c.progress) return "currentProgress";
        if (a.ticks != c.ticks) return "tickCounter";
        if (a.died != c.died) return "died";
        if (a.completed != c.completed) return "completed";
        return nullptr;
    }

    // ---- .gdr export --------------------------------------------------------------------------
    // VERIFY this whole block against the gdr.hpp you download: field / type names may differ.
    struct MacroReplay : gdr::Replay<MacroReplay, gdr::Input<>> {
        MacroReplay() : Replay("AutoMacro", 1) {}
    };

    Result<> exportGdr(PlayLayer* pl, std::vector<std::pair<int, bool>> const& inputs, int totalTicks) {
        MacroReplay r;
        r.author = "AutoMacro";
        r.description = "Generated by beam-search bot";
        r.gameVersion = GEODE_COMP_GD_VERSION; // int, e.g. 22074 for 2.2074
        r.framerate = TPS;
        r.duration = static_cast<float>(totalTicks) / TPS;
        r.levelInfo.id = pl->m_level->m_levelID.value();
        r.levelInfo.name = pl->m_level->m_levelName;

        for (auto const& [frame, down] : inputs) {
            r.inputs.push_back(gdr::Input<>(frame + FRAME_OFFSET, 1 /* jump */, false, down)); // VERIFY
        }

        std::string name;
        for (char c : std::string(pl->m_level->m_levelName)) {
            if (std::isalnum(static_cast<unsigned char>(c))) name += c;
        }
        if (name.empty()) name = "level";

        auto dir = Mod::get()->getSaveDir() / "macros";
        GEODE_UNWRAP(file::createDirectoryAll(dir)); // Geode's helper accepts the SDK's own path type
        auto path = dir / (name + ".gdr");

        auto data = r.exportData(); // GDR 2: returns a result type
        if (data.isErr()) return Err("GDR export failed");
        GEODE_UNWRAP(file::writeBinary(path, data.unwrap())); // VERIFY if the result type differs
        log::info("Macro written: {}.gdr (in the macros folder of this mod's save directory)", name);
        return Ok();
    }
}

// ---- tick counter + input injection ------------------------------------------------------------
// processCommands runs once per physics tick; inputs applied here land exactly at the start of a tick,
// which is also how replay engines apply them.
class $modify(BotBaseLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& b = Bot::get();
        if (b.running && b.pendingToggle) {
            b.holding = !b.holding;
            this->handleButton(b.holding, 1, true); // (down, button, isPlayer1)
            b.pendingToggle = false;
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        if (b.running || b.warm) {
            // Log calls made by our manual step, not the earlier warm-up calls.
            static int loggedSearchCalls = 0;
            if (b.running && b.inStep && loggedSearchCalls < 60) {
                loggedSearchCalls++;
                log::info("[AutoMacro timing] processCommands dt={} half={} last={} ticks={}",
                    dt, isHalfTick, isLastTick, b.ticks);
            }

            // This is only a provisional counter. The stepTick diagnostics below verify it.
            if (!isHalfTick) b.ticks++;
            b.calls++;
            if (isHalfTick) b.halfCalls++;
        }
    }
};

// ---- the search --------------------------------------------------------------------------------------
class $modify(BotPlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* p, GameObject* obj) {
        if (Bot::get().running) {
            // The game keeps a hidden spike (object id 8) at x = 0 behind the start position. It is normally
            // guarded, but it kills the player on the first ticks after a checkpoint restore. It is not part of
            // the level, so ignore it (and swallow the call) rather than counting it as a death.
            if (obj && obj->m_objectID == 8 && obj->getPositionX() < 1.f) {
                static int ignored = 0;
                if (ignored < 3) {
                    ignored++;
                    log::info("[AutoMacro] ignored start-area spike hit at tick {}", Bot::get().ticks);
                }
                return;
            }
            Bot::get().died = true; // swallow the death; we roll back instead
            static int logged = 0;
            if (logged < 12) { // diagnostic: what is killing the player, and where?
                logged++;
                log::info("[AutoMacro] death #{} at tick {}: player=({:.1f},{:.1f}) yVel={:.2f} isP1={} obj={} objId={} objPos=({:.1f},{:.1f})",
                    logged, Bot::get().ticks,
                    p ? p->getPositionX() : 0.f, p ? p->getPositionY() : 0.f, p ? static_cast<float>(p->m_yVelocity) : 0.f,
                    p == m_player1, static_cast<void*>(obj), obj ? obj->m_objectID : -1,
                    obj ? obj->getPositionX() : 0.f, obj ? obj->getPositionY() : 0.f);
            }
            return;
        }
        PlayLayer::destroyPlayer(p, obj);
    }

    void levelComplete() {
        if (Bot::get().running) {
            Bot::get().completed = true;
            return;
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        if (Bot::get().running || Bot::get().warm) this->cleanup(false);
        PlayLayer::onQuit();
    }

    // ---- low-level stepping ----

    // Exactly one physics tick (original PlayLayer::update, not the hook).
    void stepTick() {
        auto& b = Bot::get();
        int before = b.ticks;
        int c0 = b.calls, h0 = b.halfCalls;
        float x0 = m_player1->getPositionX();
        float physXBefore = m_player1->m_position.x;                 // PlayerObject::m_position (logic position)
        double levelTimeAbsBefore = static_cast<double>(m_gameState.m_levelTime);
        unsigned int progressBefore = m_gameState.m_currentProgress;

        // Record the timing state around update(). GD 2.2091 modifies the supplied dt internally.
        double extraBefore = static_cast<double>(m_extraDelta);
        double levelTimeBefore = static_cast<double>(m_gameState.m_levelTime);
        double warpBefore = static_cast<double>(m_gameState.m_timeWarp);
        double queuedWarpBefore = static_cast<double>(m_gameState.m_queuedTimeWarp);

        if (CLEAR_EXTRA_DELTA) {
            // Checkpoints do not save this accumulator, and it kept growing as states were restored and stepped
            // again, so one update() ran more and more physics steps. Clear it so one update() = one tick.
            m_extraDelta = 0.0;
        }
        // dt a hair above one step so float rounding cannot make the game skip the step (only with the switch on)
        float stepDt = CLEAR_EXTRA_DELTA ? (1.f / TPS) * 1.001f : (1.f / TPS);

        b.inStep = true; // let the update hook below pass this call through to the game
        for (int i = 0; i < 3 && b.ticks == before; i++) {
            this->GJBaseGameLayer::update(stepDt);
        }
        b.inStep = false;

        int dc = b.calls - c0, dh = b.halfCalls - h0;
        float dxs = m_player1->getPositionX() - x0;

        static int timingLogs = 0;
        if (b.running && timingLogs < 40) {
            timingLogs++;
            log::info(
                "[AutoMacro timing] update dt={} extraDelta={}->{} levelTimeDelta={} "
                "timeWarp={}->{} queuedWarp={}->{} commands={} half={} tickDelta={} x={:.3f}->{:.3f} dx={:.3f}",
                1.f / TPS,
                extraBefore, static_cast<double>(m_extraDelta),
                static_cast<double>(m_gameState.m_levelTime) - levelTimeBefore,
                warpBefore, static_cast<double>(m_gameState.m_timeWarp),
                queuedWarpBefore, static_cast<double>(m_gameState.m_queuedTimeWarp),
                dc, dh, b.ticks - before, x0, m_player1->getPositionX(), dxs
            );
        }
        static int timing2Logs = 0;
        if (b.running && timing2Logs < 40) {
            timing2Logs++;
            log::info("[AutoMacro timing2] nodeX={:.3f}->{:.3f} physX={:.3f}->{:.3f} levelTime={:.6f}->{:.6f} progress={}->{}",
                x0, m_player1->getPositionX(), physXBefore, m_player1->m_position.x,
                levelTimeAbsBefore, static_cast<double>(m_gameState.m_levelTime),
                progressBefore, m_gameState.m_currentProgress);
        }
        static bool warned = false;
        if (b.ticks != before + 1 && !warned) {
            warned = true;
            log::warn("update() ran {} ticks instead of 1; timing may drift", b.ticks - before);
        }
    }

    void runStride(bool toggle) {
        auto& b = Bot::get();
        float x0 = m_player1->getPositionX();
        int t0 = b.ticks;
        b.pendingToggle = toggle;
        for (int i = 0; i < b.stride && !b.died && !b.completed; i++) {
            this->stepTick();
        }
        b.pendingToggle = false;

        // Diagnostic: at 1x speed the player moves ~1.298 units per physics tick. If it moved much more than the
        // tick counter says, the game is running physics steps that processCommands does not report.
        static int mismatches = 0;
        float dx = m_player1->getPositionX() - x0;
        int dTicks = b.ticks - t0;
        if (mismatches < 25 && !b.died && !b.completed && std::fabs(dx - 1.2983f * dTicks) > 1.5f) {
            mismatches++;
            log::info("[AutoMacro] stride mismatch: from tick {} ticks+={} dx={:.2f} (expected ~{:.2f}) toggle={}",
                t0, dTicks, dx, 1.2983f * dTicks, toggle);
        }
    }

    void restoreState(State const& s) {
        auto& b = Bot::get();

        static int restorePtrLogs = 0; // this runs for every expansion, so it must be capped
        if (restorePtrLogs < 25) {
            restorePtrLogs++;
            log::info("[AutoMacro restore ptr] cp=0x{:X} stateTick={} layerTick={}",
                static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(s.cp)),
                s.tick, b.layerTick);
        }

        if (!s.cp || !s.cp->m_player1Checkpoint) {
            log::error("[AutoMacro] Invalid checkpoint at tick {}", s.tick);
            return;
        }

        auto* pc = s.cp->m_player1Checkpoint;

        float savedX = pc->m_position.x;
        float savedY = pc->m_position.y;
        float savedLastX = pc->m_lastPosition.x;
        float savedLastY = pc->m_lastPosition.y;
        double savedVelocity = pc->m_yVelocity;

        int checkpointTick = s.cp->m_tickIndex;
        double checkpointTime = s.cp->m_levelTime;

        this->loadFromCheckpoint(s.cp);
        // loadFromCheckpoint does not touch the time accumulator. Put back the value from when this state was
        // saved (stepTick may clear it again before stepping when CLEAR_EXTRA_DELTA is on).
        m_extraDelta = s.extraDelta;

        // FIX (found from the determinism test log): loadFromCheckpoint puts the player NODE back at the saved
        // spot, but PlayerObject::m_position (the logic position the physics step actually reads) kept the value
        // from the previous simulation. So every restore resumed from wherever the last branch ended, and the
        // player drifted further each time until it hit a spike ~3300 units in. Copy it back explicitly.
        m_player1->m_position = pc->m_position;
        m_player1->m_lastPosition = pc->m_lastPosition; // VERIFY: member exists on PlayerObject in your bindings
        if (m_player2 && s.cp->m_player2Checkpoint) { // VERIFY: CheckpointObject::m_player2Checkpoint
            m_player2->m_position = s.cp->m_player2Checkpoint->m_position;
            m_player2->m_lastPosition = s.cp->m_player2Checkpoint->m_lastPosition;
        }

        b.ticks = s.tick;
        b.holding = s.holding;
        b.died = false;
        b.completed = false;

        static int restoreLogged = 0;

        if (restoreLogged < 25) {
            restoreLogged++;

            log::info(
                "[AutoMacro restore] tick={} cpTick={} cpTime={:.6f} "
                "savedPos=({:.3f},{:.3f}) savedLast=({:.3f},{:.3f}) "
                "savedVel={:.3f} livePos=({:.3f},{:.3f}) liveVel={:.3f}",
                s.tick,
                checkpointTick,
                checkpointTime,
                savedX,
                savedY,
                savedLastX,
                savedLastY,
                savedVelocity,
                m_player1->getPositionX(),
                m_player1->getPositionY(),
                static_cast<double>(m_player1->m_yVelocity)
            );
        }

        static int restore2Logs = 0;
        if (restore2Logs < 12) {
            restore2Logs++;
            log::info("[AutoMacro restore2] tick={} nodePos=({:.3f},{:.3f}) physPos=({:.3f},{:.3f}) "
                "levelTime live={:.6f} cp={:.6f} progress live={} cp={}",
                s.tick, m_player1->getPositionX(), m_player1->getPositionY(),
                m_player1->m_position.x, m_player1->m_position.y,
                static_cast<double>(m_gameState.m_levelTime), static_cast<double>(s.cp->m_gameState.m_levelTime),
                m_gameState.m_currentProgress, s.cp->m_gameState.m_currentProgress);
        }

        if (m_player1->m_holdingButtons[1] != s.holding) {
            this->handleButton(s.holding, 1, true);
        }
    }

    CheckpointObject* snapshot() {
        auto cp = this->createCheckpoint(); // VERIFY: returns a fresh CheckpointObject*
        cp->retain();

        static int snapshotLogCount = 0;
        if (snapshotLogCount < 100) {
            ++snapshotLogCount;
            log::info("[AutoMacro snapshot] cp=0x{:X} botTick={} layerTick={} pos=({:.3f},{:.3f}) cpTick={} cpTime={:.6f}",
                static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(cp)),
                Bot::get().ticks,
                Bot::get().layerTick,
                m_player1->getPositionX(),
                m_player1->getPositionY(),
                cp->m_tickIndex,
                cp->m_levelTime);
        }
        return cp;
    }

    // ---- determinism test ----
    // Restores `root`, steps a fixed click pattern for DET_TEST_TICKS ticks recording the state after every
    // tick, then does it all again and compares. Reports the FIRST tick and field that differ.
    // Uses stepTick/restoreState, i.e. exactly the machinery the search uses.
    void determinismTest(State const& root) {
        auto& b = Bot::get();

        auto run = [&](std::vector<TickState>& out) {
            this->restoreState(root);
            for (int i = 0; i < DET_TEST_TICKS; i++) {
                b.pendingToggle = (i % 37 == 20); // fixed pattern: press/release every 37 ticks
                this->stepTick();
                b.pendingToggle = false;
                out.push_back(readTickState(this));
                if (b.died || b.completed) break;
            }
        };

        std::vector<TickState> A, B;
        run(A);
        run(B);

        bool pass = (A.size() == B.size());
        size_t n = std::min(A.size(), B.size());
        for (size_t i = 0; i < n; i++) {
            if (auto d = firstDiff(A[i], B[i])) {
                log::error("[AutoMacro determinism] DIVERGED at tick +{} in field '{}' (nodeX {:.6f} vs {:.6f}, "
                    "yVel {:.6f} vs {:.6f}, extraDelta {:.9f} vs {:.9f}, levelTime {:.9f} vs {:.9f})",
                    i, d, A[i].nodeX, B[i].nodeX, A[i].yVel, B[i].yVel,
                    A[i].extraDelta, B[i].extraDelta, A[i].levelTime, B[i].levelTime);
                pass = false;
                break;
            }
        }
        if (A.size() != B.size()) {
            log::error("[AutoMacro determinism] runs ended at different lengths: {} vs {}", A.size(), B.size());
        }

        if (pass) {
            log::info("[AutoMacro determinism] PASSED over {} ticks", A.size());
            Notification::create(fmt::format("Determinism test passed ({} ticks)", A.size()), NotificationIcon::Success)->show();
        } else {
            Notification::create("Determinism test FAILED (see log)", NotificationIcon::Error)->show();
        }

        // leave everything exactly as the search expects: back at the root state
        this->restoreState(root);
        b.pendingToggle = false;
        b.died = false;
        b.completed = false;
    }

    // ---- start / stop ----

    void startSearch() {
        auto& b = Bot::get();
        if (b.running || b.warm) return;
        if (m_level->isPlatformer()) {
            Notification::create("Classic levels only", NotificationIcon::Error)->show();
            return;
        }
        if (m_levelSettings->m_twoPlayerMode) { // VERIFY: GJLevelSettings / m_levelSettings->m_twoPlayerMode
            Notification::create("2-player mode levels are not supported", NotificationIcon::Error)->show();
            return;
        }

        b.stride = static_cast<int>(readSetting("stride", 8, 1, 8));
        b.beamBase = static_cast<size_t>(readSetting("beam-width", 4, 4, 1024));
        b.beamMax = std::max<size_t>(b.beamBase, static_cast<size_t>(readSetting("max-beam-width", 24, 4, 4096)));
        b.beam = b.beamBase;

        b.wasPractice = m_isPracticeMode;
        if (!m_isPracticeMode) this->togglePracticeMode(true);
        this->resetLevel();

        b.ticks = 0;
        b.holding = false;
        b.pendingToggle = false;
        b.died = false;
        b.completed = false;

        b.cur.clear();
        b.next.clear();
        b.hist.clear();
        b.keyframes.clear();
        b.seen.clear();
        b.cellCount.clear();
        b.ci = 0;
        b.child = 0;
        b.layerTick = 0;
        b.lastKeyTick = 0;
        b.bestTick = 0;
        b.lastFailTick = -1000000;
        b.failStreak = 0;
        b.retryUntil = 0;
        b.retries = 0;
        b.expanded = 0;
        b.deaths = 0;

        auto win = CCDirector::get()->getWinSize();
        b.label = CCLabelBMFont::create("Starting level...", "bigFont.fnt");
        b.label->setScale(0.45f);
        b.label->setPosition({win.width / 2.f, win.height - 20.f});
        this->addChild(b.label, 1000);

        log::info("[AutoMacro] search started: stride={} beam={}/{} practice={}", b.stride, b.beamBase, b.beamMax, m_isPracticeMode);
        // Let the level really start first (it has a start delay after a reset). The root snapshot is taken
        // in beginSearch() once the first physics ticks have run; snapshotting right after resetLevel()
        // captured a not-yet-started state in which the player died instantly.
        b.warmFrames = 0;
        b.stuck = 0;
        b.warm = true;
    }

    // Called from the update hook once the level has started ticking: take the root snapshot and go.
    void beginSearch() {
        auto& b = Bot::get();
        b.warm = false;
        b.holding = false;
        b.pendingToggle = false;
        b.died = false;
        b.completed = false;
        b.stuck = 0;

        b.rootTick = b.ticks;

        State root;
        root.cp = this->snapshot();
        root.tick = b.rootTick;
        root.holding = false;
        root.extraDelta = static_cast<double>(m_extraDelta);
        b.cur.push_back(root);
        b.layerTick = b.rootTick;
        b.lastKeyTick = b.rootTick;
        b.bestTick = b.rootTick;

        // root keyframe so we can always rewind to the start
        Keyframe kf;
        kf.tick = b.rootTick;
        root.cp->retain();
        kf.states.push_back(root);
        b.keyframes.push_back(std::move(kf));

        log::info("[AutoMacro] level started, root snapshot at tick {} player=({:.1f},{:.1f}) yVel={:.2f}",
            b.ticks, m_player1->getPositionX(), m_player1->getPositionY(), static_cast<float>(m_player1->m_yVelocity));
        b.running = true; // from here on, the update hook runs the search loop

        if (DETERMINISM_TEST_ON_START) {
            // Safe to run here: we are already inside the update hook, and stepTick sets inStep so its nested
            // update() calls pass straight through. Ends with the game restored to the root state.
            this->determinismTest(root);
        }
    }

    void cleanup(bool resetAfter) {
        auto& b = Bot::get();
        b.running = false;
        b.warm = false;
        releaseStates(b.cur);
        releaseStates(b.next);
        for (auto& kf : b.keyframes) releaseStates(kf.states);
        b.keyframes.clear();
        b.hist.clear();
        b.seen.clear();
        b.cellCount.clear();
        if (b.label) {
            b.label->removeFromParent();
            b.label = nullptr;
        }
        if (resetAfter) {
            if (!b.wasPractice) this->togglePracticeMode(false);
            this->resetLevel();
        }
    }

    void finishSearch(std::vector<std::pair<int, bool>> const& inputs, int totalTicks) {
        size_t clicks = inputs.size();
        auto res = exportGdr(this, inputs, totalTicks);
        this->cleanup(true);

        if (res.isOk()) {
            Notification::create(fmt::format("Macro saved ({} inputs)", clicks), NotificationIcon::Success)->show();
        } else {
            log::error("Export failed: {}", res.unwrapErr());
            Notification::create("Search finished, export failed (see log)", NotificationIcon::Error)->show();
        }
    }

    void failSearch(char const* why) {
        log::warn("Search failed: {}", why);
        this->cleanup(true);
        Notification::create(why, NotificationIcon::Error)->show();
    }

    // ---- beam bookkeeping ----

    void cullNext(size_t n) {
        auto& b = Bot::get();
        if (b.next.size() <= n) return;
        auto picks = pickDiverse(b.next, n);
        std::vector<bool> keep(b.next.size(), false);
        for (auto i : picks) keep[i] = true;

        std::vector<State> kept;
        kept.reserve(n);
        for (size_t i = 0; i < b.next.size(); i++) {
            if (keep[i]) kept.push_back(b.next[i]);
            else if (b.next[i].cp) b.next[i].cp->release();
        }
        b.next = std::move(kept);
    }

    void addKeyframe() {
        auto& b = Bot::get();
        Keyframe kf;
        kf.tick = b.layerTick;
        for (auto i : pickDiverse(b.cur, KEY_KEEP)) {
            State s = b.cur[i];
            s.cp->retain(); // keyframe holds its own reference
            kf.states.push_back(s);
        }
        b.keyframes.push_back(std::move(kf));
        b.lastKeyTick = b.layerTick;

        if (b.keyframes.size() > MAX_KEYFRAMES) { // keep index 0 (the root), drop the next-oldest
            releaseStates(b.keyframes[1].states);
            b.keyframes.erase(b.keyframes.begin() + 1);
        }
    }

    void endLayer() {
        auto& b = Bot::get();
        releaseStates(b.cur);

        if (b.next.empty()) {
            this->onBeamDeath();
            return;
        }

        this->cullNext(b.beam);
        b.cur = std::move(b.next);
        b.next.clear();
        b.seen.clear();
        b.cellCount.clear();
        b.ci = 0;
        b.child = 0;
        b.layerTick += b.stride;
        b.bestTick = std::max(b.bestTick, b.layerTick);

        if (b.layerTick >= b.retryUntil && b.beam != b.beamBase) { // past the trouble spot: go back to the cheap beam
            b.beam = b.beamBase;
            b.failStreak = 0;
        }
        if (b.layerTick - b.lastKeyTick >= KEY_EVERY_TICKS) this->addKeyframe();
    }

    void onBeamDeath() {
        auto& b = Bot::get();
        int failTick = b.layerTick;
        b.retries++;
        log::warn("[AutoMacro] beam died at tick {} (expanded={} deaths={} beam={} streak={})", failTick, b.expanded, b.deaths, b.beam, b.failStreak);

        if (failTick <= b.lastFailTick + KEY_EVERY_TICKS) b.failStreak++;
        else b.failStreak = 1;
        b.lastFailTick = failTick;
        b.retryUntil = failTick + KEY_EVERY_TICKS;

        if (b.failStreak > MAX_FAIL_STREAK) {
            this->failSearch("Stuck: beam keeps dying here. Raise beam width / lower ticks per decision");
            return;
        }

        // widen the beam for the retry
        b.beam = std::min(b.beamMax, b.beam + b.beam / 2 + 1);

        // keyframes at or after the failure point only lead back into the same dead end
        // Keep the root (oldest keyframe) even if the first search layer fails.
        while (b.keyframes.size() > 1 && b.keyframes.back().tick >= failTick) {
            releaseStates(b.keyframes.back().states);
            b.keyframes.pop_back();
        }

        // rewind one more keyframe per consecutive failure in this area
        Keyframe use;
        bool have = false;
        for (int i = 0; i < b.failStreak && !b.keyframes.empty(); i++) {
            if (have) releaseStates(use.states);
            use = std::move(b.keyframes.back());
            b.keyframes.pop_back();
            have = true;
        }
        if (!have) {
            this->failSearch("No path found");
            return;
        }

        // the root keyframe must stay available for later rewinds
        if (use.tick == b.rootTick) {
            Keyframe rootCopy;
            rootCopy.tick = b.rootTick;
            for (auto s : use.states) {
                s.cp->retain();
                rootCopy.states.push_back(s);
            }
            b.keyframes.push_back(std::move(rootCopy));
        }

        b.cur = std::move(use.states);
        b.next.clear();
        b.seen.clear();
        b.cellCount.clear();
        b.ci = 0;
        b.child = 0;
        b.layerTick = use.tick;
        b.lastKeyTick = use.tick;
    }

    // ---- main loop: runs for up to BUDGET_MS per rendered frame ----

    void pump() {
        auto& b = Bot::get();
        auto t0 = std::chrono::steady_clock::now();
        auto msSince = [](std::chrono::steady_clock::time_point a) {
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
        };

        while (b.running) {
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (ms > BUDGET_MS) break;

            if (b.ci >= b.cur.size()) {
                this->endLayer();
                continue;
            }

            State s = b.cur[b.ci]; // copy: b.cur is not modified until endLayer()
            bool toggle = (b.child == 1);
            if (++b.child >= 2) {
                b.child = 0;
                b.ci++;
            }

            auto tR = std::chrono::steady_clock::now();
            auto cR = threadCycles();
            this->restoreState(s);
            b.msRestore += msSince(tR);
            b.cycRestore += threadCycles() - cR;
            auto tS = std::chrono::steady_clock::now();
            auto cS = threadCycles();
            this->runStride(toggle);
            b.msStride += msSince(tS);
            b.cycStride += threadCycles() - cS;
            b.timedN++;
            b.expanded++;

            if (!b.died && !b.completed && b.ticks == s.tick) { // the game did not advance at all
                if (++b.stuck > 200) {
                    this->failSearch("The game stopped advancing (see log)");
                    return;
                }
                continue;
            }
            b.stuck = 0;

            bool holdingNow = (s.holding != toggle);

            if (b.completed) {
                std::vector<std::pair<int, bool>> inputs;
                if (toggle) inputs.push_back({s.tick, holdingNow});
                for (int t = s.tail; t >= 0; t = b.hist[t].parent) {
                    inputs.push_back({b.hist[t].tick, b.hist[t].down});
                }
                std::reverse(inputs.begin(), inputs.end());
                this->finishSearch(inputs, b.ticks);
                return;
            }
            if (b.died) {
                b.deaths++;
                continue;
            }

            int nextTick = b.ticks; // real tick count after the stride
            auto keys = makeKeys(this, nextTick, holdingNow);
            if (!b.seen.insert(keys.exact).second) continue; // identical state already in this layer
            int& cnt = b.cellCount[keys.cell];
            if (cnt >= PER_CELL) continue;                     // this cell is already well covered
            cnt++;

            State c;
            auto tN = std::chrono::steady_clock::now();
            c.cp = this->snapshot();
            b.msSnap += msSince(tN);
            c.tick = nextTick;
            c.holding = holdingNow;
            c.cell = keys.cell;
            c.extraDelta = static_cast<double>(m_extraDelta);
            c.tail = s.tail;
            if (toggle) {
                b.hist.push_back({s.tail, s.tick, holdingNow});
                c.tail = static_cast<int>(b.hist.size()) - 1;
            }
            b.next.push_back(c);
        }

        static int pumpCalls = 0;
        if (b.running && (++pumpCalls % 120) == 1) {
            log::info("[AutoMacro] pump #{}: layerTick={} cur={} next={} ci={} ticks={} expanded={} deaths={} beam={} retries={}",
                pumpCalls, b.layerTick, b.cur.size(), b.next.size(), b.ci, b.ticks, b.expanded, b.deaths, b.beam, b.retries);
        }
        if (b.running && pumpCalls % 120 == 1 && b.timedN > 0) {
            double n = static_cast<double>(b.timedN);
            log::info("[AutoMacro perf] avg per expansion over {}: restore={:.2f}ms stride({} ticks)={:.2f}ms snapshot={:.2f}ms",
                b.timedN, b.msRestore / n, b.stride, b.msStride / n, b.msSnap / n);
            // cpuBusy = (cycles/ms during restore) / (cycles/ms during the stride, which is pure compute).
            // ~100% = restore is computing (find the loop). Far below 100% = it is WAITING (audio, GPU, lock).
            double rRate = b.msRestore > 0 ? static_cast<double>(b.cycRestore) / b.msRestore : 0.0;
            double sRate = b.msStride > 0 ? static_cast<double>(b.cycStride) / b.msStride : 0.0;
            if (sRate > 0.0) log::info("[AutoMacro perf] restore cpuBusy={:.0f}%", 100.0 * rRate / sRate);
            b.msRestore = b.msStride = b.msSnap = 0;
            b.cycRestore = b.cycStride = 0;
            b.timedN = 0;
        }
        if (b.running && b.label) {
            b.label->setString(fmt::format("t={:.1f}s  best={:.1f}s  beam={}  retries={}",
                static_cast<float>(b.layerTick) / TPS, static_cast<float>(b.bestTick) / TPS, b.beam, b.retries).c_str());
        }
    }
};

// ---- search driver ------------------------------------------------------------------------------------
// PlayLayer::update was never called by this GD version, so drive the search from GJBaseGameLayer::update,
// which is where the game really advances each frame. While searching, the game's own frame step is skipped.
class $modify(BotUpdateLayer, GJBaseGameLayer) {
    void update(float dt) {
        auto& b = Bot::get();
        if (b.warm && !b.inStep) {
            auto pl = PlayLayer::get();
            if (pl && static_cast<GJBaseGameLayer*>(pl) == static_cast<GJBaseGameLayer*>(this)) {
                GJBaseGameLayer::update(dt); // let the level start normally
                b.warmFrames++;
                if (b.ticks >= 1) {
                    static_cast<BotPlayLayer*>(pl)->beginSearch();
                } else if (b.warmFrames > 1200) {
                    static_cast<BotPlayLayer*>(pl)->failSearch("The level never started");
                }
                return;
            }
        }
        if (b.running && !b.inStep) {
            auto pl = PlayLayer::get();
            if (pl && static_cast<GJBaseGameLayer*>(pl) == static_cast<GJBaseGameLayer*>(this)) {
                static bool once = false;
                if (!once) {
                    once = true;
                    log::info("[AutoMacro] update hook entered while searching");
                }
                static_cast<BotPlayLayer*>(pl)->pump();
                return;
            }
        }
        GJBaseGameLayer::update(dt);
    }
};

// ---- UI: a button on the pause menu --------------------------------------------------------------------
class $modify(BotPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto spr = ButtonSprite::create("Gen Macro");
        spr->setScale(0.6f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(BotPauseLayer::onGenMacro));
        auto menu = CCMenu::create();
        menu->addChild(btn);
        auto win = CCDirector::get()->getWinSize();
        menu->setPosition({win.width - 60.f, 30.f});
        this->addChild(menu);
    }

    void onGenMacro(CCObject*) {
        auto pl = PlayLayer::get();
        if (!pl) return;
        this->onResume(nullptr); // close the pause menu
        static_cast<BotPlayLayer*>(pl)->startSearch();
    }
};
