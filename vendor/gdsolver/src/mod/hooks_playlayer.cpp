
#include "mod/tickrate.hpp"
#include "mod/tickrate_read.hpp"
#include "mod/playlayer_helpers.hpp"
#include "mod/macro_export.hpp"
#include "mod/window_guard.hpp"
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/GameObject.hpp>

using namespace p1;

static void writeLevelStr(GJGameLevel* lv, PlayLayer* pl) {
    static PlayLayer* s_done = nullptr;
    if (!lv || s_done == pl) return;
    s_done = pl;
    std::string s = lv->m_levelType == GJLevelType::Main ? std::string(LocalLevelManager::sharedState()->getMainLevelString(lv->m_levelID.value())) : std::string(lv->m_levelString);
    s = gdcompat::rawLevelString(std::move(s));
    std::ofstream f(std::string(DATA_DIR) + "/levelstr.lvl", std::ios::binary | std::ios::trunc);
    if (f) f.write(s.data(), (std::streamsize)s.size());
    log::info("levelstr: {} bytes written", s.size());
}

static void endHeldAttempt(PlayLayer* pl, const char* how) {
    if (!g_botAttempt) return;
    g_botAttempt = false;
    char where[96] = "";
    if (pl && pl->m_player1) snprintf(where, sizeof(where), " player x=%.1f y=%.1f dead=%d;", pl->m_player1->getPositionX(), pl->m_player1->getPositionY(), (int)pl->m_player1->m_isDead);
    writeResult(std::string("held attempt: ended (") + how + ") after " + std::to_string(g_pcCalls - g_heldFromPc) + " physics steps;" + where + " level record changed: " + progressDiff(g_progressAtStart, sampleProgress(g_progressLevel)));
}

static void leaveLevelCleanup(const char* why, const char* censusWhy) {

    seekcp::resetSession();
    if (g_started) {
        if (!g_sessionOver) {
            log::info("session ended by {}", censusWhy);
            endSession(why);
        }

        if (g_solveMemHeld) dpsolve::releaseSolveMemory(censusWhy);
        g_botAttempt = true;
        g_heldFromPc = g_pcCalls;
        resetSessionState();
        dpsolve::memCensus(censusWhy);
        g_cfg = Config{};
    } else {
        dpsolve::memCensus(censusWhy);
    }

    audio::neutral();

    notify::clear();
}

static void persistWorldApply(GJEffectManager* em) {
    static int s_logs = 0;
    std::string was, now;
    for (auto& kv : em->m_persistentItemCountMap)
        was += std::to_string(kv.first) + ":" + std::to_string(kv.second) + " ";
    em->m_persistentItemCountMap.clear();
    em->m_persistentTimerItemSet.clear();
    if (g_cfg.persistWorld > 0) {
        const std::string& s = g_cfg.persistItems;
        size_t p = 0;
        while (p < s.size()) {
            size_t q = s.find(',', p);
            if (q == std::string::npos) q = s.size();
            const std::string one = s.substr(p, q - p);
            const size_t c = one.find(':');
            if (c != std::string::npos) {
                const int id = std::atoi(one.substr(0, c).c_str());
                const int v = std::atoi(one.substr(c + 1).c_str());
                em->m_persistentItemCountMap[id] = v;
                now += std::to_string(id) + ":" + std::to_string(v) + " ";
            }
            p = q + 1;
        }
    }
    if (s_logs < 6) {
        ++s_logs;
        writeResult("persistworld: k=" + std::to_string(g_cfg.persistWorld) + " attempt "
                    + std::to_string(g_attempt) + ": kept items {" + was + "} -> {" + now + "}"
                    + (g_cfg.persistWorld > 0 && g_cfg.persistItems.empty()
                           ? " (no persistitems: the empty table, as k=0)" : ""));
    }
}

class $modify(PlayLayer) {
    GDSOLVER_HOOK_GUARD()

    CheckpointObject* markCheckpoint() {
        auto* ck = PlayLayer::markCheckpoint();
        if (solver::ckpttrace::g_on) noteCkpt("mark", m_player1, (void*)ck, -1);
        return ck;
    }
    CheckpointObject* createCheckpoint() {
        auto* ck = PlayLayer::createCheckpoint();
        if (solver::ckpttrace::g_on) noteCkpt("create", m_player1, (void*)ck, -1);
        return ck;
    }

    void dtFlushCells() {
        if (recordsHeld()) {
            static int s_said = 0;
            if (s_said++ < 5) writeResult("held: death markers (k140) write skipped (PlayLayer 0x51e9b0)");
            return;
        }
        PlayLayer::dtFlushCells();
    }

    void showCompleteEffect() {
        writeResult("endscreen: showCompleteEffect");
        PlayLayer::showCompleteEffect();
    }
    void showCompleteText() {
        writeResult("endscreen: showCompleteText");
        PlayLayer::showCompleteText();
    }
    void showEndLayer() {
        writeResult("endscreen: showEndLayer (results screen)");
        PlayLayer::showEndLayer();
    }
    void updateVisibility(float dt) {

        if (PlayLayer::get() && static_cast<PlayLayer*>(this) != PlayLayer::get()) return;

        if (g_started && !g_sessionOver && g_cfg.fastdt > 0
            && g_cfg.skipRender && !g_realtimeOverride) return;
        if (g_endzoneBurn) return;

        if (g_secRenderWas >= 0) return;

        if (g_visRefresh && g_visRefreshOn) {
            g_visRefresh = false;
            m_leftSectionIndex = m_rightSectionIndex = 0;
            m_bottomSectionIndex = m_topSectionIndex = 0;
        }

        if (g_cfg.cpVisAfter && (seekcp::g_restoring || cpflight::g_starting || takeover::g_restoring)) return;

        if (itermap::g_seekVisSkip) return;

        if (itermap::seeking()) {
            const auto t0 = std::chrono::steady_clock::now();
            this->safeUpdateVisibility(dt);
            ++itermap::g_seekVisCalls;
            itermap::g_seekVisMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - t0).count();
            return;
        }
        this->safeUpdateVisibility(dt);
    }

    void safeUpdateVisibility(float dt) {
#ifdef GEODE_IS_WINDOWS
        __try {
            PlayLayer::updateVisibility(dt);
        } __except (visAvNote(GetExceptionInformation())) {
            logVisibilityCrashSwallowed();
        }
#else

        PlayLayer::updateVisibility(dt);
#endif
    }
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        audio::g_practiceSong = false;
        ++g_plInits;
        gate::memaudit::runPending();
        g_botAttempt = false;
        {
            const std::string note = tickrate::refresh();
            if (!note.empty()) geode::log::warn("{}", note);
        }
        dpsolve::g_phaseLabelsLive = false;

        if (g_deathTestTestOnly) gate::deathtest::arm(level);
        const bool armed = level && g_uiArmedLevel == level;
        if (g_uiArmedLevel && !armed)
            log::info("play menu: armed for another level, entering {} unarmed",
                      level ? level->m_levelID.value() : -1);
        g_uiArmedLevel = nullptr;
        bool want = (!g_started || g_sessionOver) && g_uiMode > 0 && armed;
        if (want && uiConfigureSession(level->m_levelID.value())) {
            reverseSyncForLevel(level);
            attemptAutoForLevel(level);
        }

        if (levelslice::g_swapInit) {
            levelslice::g_swapInit = false;
            levelslice::g_swapQueued = false;
        } else {
            g_progressLevel = level;
            g_progressAtStart = sampleProgress(level);

            if (g_started) {
                gate::memaudit::baseline();
#ifdef GEODE_IS_WINDOWS
                if (g_cfg.netTest) gate::nettest::run();
#endif
                if (g_cfg.saveTest) gate::savetest::run();
            }
        }

        if (g_rngFresh) {
            static bool saved = false;
            static long long seeds[3];
            static const uintptr_t kSeedRva[3] = {gdoff::kSeedTriggerRva, gdoff::kSeedVarIndexRva,
                                                  gdoff::kSeedVarTableRva};
            auto* base = reinterpret_cast<unsigned char*>(geode::base::get());
            for (int k = 0; k < 3; ++k) {
                auto* p = reinterpret_cast<long long*>(base + kSeedRva[k]);
                if (!saved) seeds[k] = *p;
                else *p = seeds[k];
            }
            char b[160];
            snprintf(b, sizeof(b), "rngfresh: %s e90=%lld ee0=%lld ef8=%lld",
                     saved ? "restored" : "saved", seeds[0], seeds[1], seeds[2]);
            writeResult(b);
            saved = true;
        }

        rngFixApply();
        if (botDriving() && (g_rngFix || g_rngSeedSet)) {
            char b[128];
            snprintf(b, sizeof(b), "rngfix: GD's random seeds fixed on every attempt (ee0=%lld ef8=%lld%s)",
                     g_rngSeedSet ? g_rngSeedEE0 : kRngFixEE0, g_rngSeedSet ? g_rngSeedEF8 : kRngFixEF8,
                     g_rngSeedSet ? ", from cfg rngseed" : "");
            writeResult(b);
        }
        solver::g_levelFlagsWritten = false;
        solver::g_layerWasReset = false;

        if (g_swapTiming) {
            const auto t0 = std::chrono::steady_clock::now();
            const bool ok = PlayLayer::init(level, dontCreateObjects);
            const auto now = std::chrono::steady_clock::now();
            char b[192];
            snprintf(b, sizeof(b), "swaplevel: layer built in %lld ms, %lld ms since the command "
                     "(objects=%d)",
                     (long long)std::chrono::duration_cast<std::chrono::milliseconds>(now - t0).count(),
                     (long long)std::chrono::duration_cast<std::chrono::milliseconds>(now - g_swapT0).count(),
                     level ? (int)level->m_objectCount : -1);
            writeResult(b);
            g_swapTiming = false;
            return ok;
        }
        t285Mark("PlayLayer::init starts");
        const bool okInit = PlayLayer::init(level, dontCreateObjects);
        t285Mark("PlayLayer::init done (the level's objects are built)");
        return okInit;
    }

    void processCreateObjectsFromSetup() {
        GJGameLevel* lv = m_level;
        if (levelslice::g_heldType >= 0 || !levelslice::buildsAsLevel(lv)) {
            PlayLayer::processCreateObjectsFromSetup();
            return;
        }
        levelslice::g_heldType = (int)lv->m_levelType;
        lv->m_levelType = levelslice::g_orig->m_levelType;
        PlayLayer::processCreateObjectsFromSetup();
        if (levelslice::g_heldType >= 0) {
            lv->m_levelType = (GJLevelType)levelslice::g_heldType;
            levelslice::g_heldType = -1;
        }
    }
    void createObjectsFromSetupFinished() {
        const bool held = levelslice::g_heldType >= 0;
        if (held) {
            m_level->m_levelType = (GJLevelType)levelslice::g_heldType;
            levelslice::g_heldType = -1;
        }
        PlayLayer::createObjectsFromSetupFinished();

        if (m_objects && levelslice::g_dropArmed && levelslice::inDropCopyBuild() && levelslice::g_uidCheckPending) levelslice::checkCopyUids(this);
        if (!levelslice::buildsAsLevel(m_level) || !m_objects) return;
        long long coins = 0;
        for (auto* o : CCArrayExt<GameObject*>(m_objects))
            if (o && (o->m_objectID == 142 || o->m_objectID == 1329)) ++coins;
        writeResult("slice: the copy has " + std::to_string(coins) + " of the level's "
                    + std::to_string(levelslice::g_origCoins) + " coin(s)"
                    + (held ? "" : " (it was not built under the level's type)"));
    }

    void onExit() {
        if (g_stopFollowers) {
            const int nf = stopFollowerActions(this);
            if (nf) writeResult("followers: " + std::to_string(nf) + " sprite(s) following the level's objects stopped as the layer left its scene");
        }
        PlayLayer::onExit();
        if (!g_started) endHeldAttempt(this, "the layer left its scene");
    }

    void onQuit() {
        switchoverlay::hide();

        const bool drove = g_started;
        const bool deferAudit = drove && !g_cfg.quitWhenDone && !suite::active() && !g_serveMode;
        const bool gateSaves = drove && g_cfg.saveBlock;
        const bool gateTime = drove && g_cfg.progressBlock;
        const bool saveTestAtQuit = drove && g_cfg.saveTest;
        EndLap lap("onQuit");
        hwwatch::disarm(std::string(DATA_DIR));
        leaveLevelCleanup("level_exit", "level exit");
        lap.lap("leaveLevelCleanup");
        g_quitDriving = gateSaves;
        g_quitProgress = gateTime;
        if (saveTestAtQuit) gate::savetest::run(true);
        PlayLayer::onQuit();
        lap.lap("GD_onQuit");
        g_quitDriving = false;
        g_quitProgress = false;
        if (drove) {
            if (deferAudit) gate::memaudit::defer([](const gate::memaudit::Snap* s) { gate::memaudit::report("after leaving the level", s); });
            else gate::memaudit::report("after leaving the level");
        }
        lap.lap("memaudit");
    }

#if GEODE_COMP_GD_VERSION >= 22090

    void dtCommitPlaytime() {
        PlayTimeRecord209 rec;
        if (timeBlockActive()) rec.take(this);
        PlayLayer::dtCommitPlaytime();
        if (rec.putBack()) ++g_progressRestores;
    }
#endif

    void resetLevel() {

        if (takeover::takesReset() && this == PlayLayer::get()) {
            takeover::g_restorePending = true;
            return;
        }

        rngFixApply();
        phase::Scope resetPhase("resetting", dpsolve::g_phaseLabelsLive ? dpsolve::g_anchorT : -1,
                                dpsolve::g_phaseLabelsLive ? dpsolve::g_iter : -1);

        if (this != PlayLayer::get()) { { RngResetScope rngScope(this); PlayLayer::resetLevel(); } rngFixAfterReset(this); restoreProgress(); return; }

        if (secsolve::g_active) {
            { RngResetScope rngScope(this); PlayLayer::resetLevel(); }

            g_resetMarkLayer = this;
            g_resetMarkPc = g_pcCalls;
            rngFixAfterReset(this); restoreProgress(); return;
        }

        if (!g_started) { gate::memaudit::runPending(); endHeldAttempt(this, "a new attempt starts"); }
        hookdepth::Guard hg(hookdepth::RESET);
        stallwatch::Mark sm(stallwatch::RESET);

        if (g_heapCheckEvery > 0 && g_started && !g_sessionOver) {
            static long long s_lastCheck = 0;
            if (solver::g_totalAttempts - s_lastCheck >= g_heapCheckEvery) {
                s_lastCheck = solver::g_totalAttempts;
                auto t0 = std::chrono::steady_clock::now();
                int heaps = 0; long long blocks = 0;
                bool ok = postmortem::heapOk(&heaps, &blocks);
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - t0).count();
                if (!ok) {

                    postmortem::writeRaw("HEAP CORRUPTED (detected by heapcheck)");
                    writeResult("heapcheck: CORRUPT at attempt "
                        + std::to_string(solver::g_totalAttempts)
                        + " tick=" + std::to_string((long long)g_tick));
                    g_heapCheckEvery = 0;
                } else {
                    static int s_logs = 0;
                    if (++s_logs <= 3 || (solver::g_totalAttempts % (g_heapCheckEvery * 20)) == 0)
                        writeResult("heapcheck: ok at attempt "
                            + std::to_string(solver::g_totalAttempts)
                            + " (" + std::to_string(ms) + "ms, heaps=" + std::to_string(heaps)
                            + " blocks=" + std::to_string(blocks) + ")");
                }
            }
        }
        auto resetT0 = std::chrono::steady_clock::now();
        struct ResetTimer {
            std::chrono::steady_clock::time_point t0;
            ~ResetTimer() {
                solver::g_resetNanos += std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - t0).count();
                ++solver::g_resetCalls;
            }
        } resetTimer{resetT0};
        solver::g_deathBooked = false;
        speedgate::newAttempt();

        if (g_forceCleanStart && g_started && !g_sessionOver) {
            g_forceCleanStart = false;
            if (m_checkpointArray) {
                while (m_checkpointArray->count() > 0) this->removeCheckpoint(false);
            }
            if (m_isPracticeMode) this->togglePracticeMode(false);
        }

        bool ckptRestore = m_isPracticeMode && m_checkpointArray
            && m_checkpointArray->count() > 0 && g_ckpt;
        solver::g_injThisAttempt = 0;
        solver::g_restoreTickDbg = 0;
        solver::g_prevTickX = -1e9f;
        orbtrace::reset();

        if (!ckptRestore) {

            if (g_started && g_attempt > 0 && !g_attemptEndLogged)
                logAttemptEnd(g_attempt, "ended by a reset, no death and no clear", (long long)g_tick,
                              m_player1 ? m_player1->getPositionX() : 0.f, m_player1 ? m_player1->getPositionY() : 0.f, "");
            g_attemptEndLogged = false;
            ++g_attempt;
            ++g_attemptSerial;
            solver::g_cpInjected = false;
            g_injectNext = 0;

            g_stopFired = false;
            g_nextInput = 0;

            g_preludeResetPending = false;
            if (!g_prelude.empty() && g_started && !g_sessionOver) {
                const size_t idx = (size_t)(g_attempt > 0 ? g_attempt - 1 : 0);
                g_cfg.inputs = idx < g_prelude.size() ? g_prelude[idx].in : g_finalInputs;
                writeResult("sequence: attempt " + std::to_string(g_attempt) + " flies "
                            + (idx < g_prelude.size() ? "prelude block " + std::to_string(idx + 1) : std::string("the clearing block"))
                            + " (" + std::to_string(g_cfg.inputs.size()) + " inputs)");
            }
            g_attemptFed = false;
            g_nextToggle = 0;
            g_tick = 0;
            g_gameFrame = 0;
            anchors::onAttemptStart();
            padseed::reset();
            ringseed::reset();

            portalseed::reset();
            touchseed::reset();
            touchfire::reset();
            effectfire::reset();
            itermap::onAttemptStart();
            seekcp::onAttemptBegin(this);

            solver::g_coinBest = std::max(solver::g_coinBest, solver::coinsThisAttempt());
            solver::g_coinPickupTick.assign(solver::g_coins.size(), -1);

            solver::g_coinGdTick.assign(solver::g_coins.size(), -1);
            solver::g_coinGdUnmatched = 0;
            solver::g_coinMissFired = false;
            solver::g_coinMissIdx = -1;
            solver::g_endTriggerFiredTick = -1;
            for (auto& lg : solver::g_coinPosLog) lg.clear();
            route::onAttemptStart();
            solver::g_itemCounts.clear();
            solver::g_coinLiveSaid.assign(solver::g_coins.size(), 0);
            g_attemptStart = std::chrono::steady_clock::now();

            if (grouptrace::g_on) {
                if (grouptrace::owns(this)) grouptrace::restart();
                else grouptrace::build(this);
            }

            levelslice::g_heldFlight = g_started && g_cfg.dpSolve && !g_dpShowSolution
                                       && levelslice::flightUnrecorded();
            grouptrace::g_hold = levelslice::g_heldFlight || (g_started && g_cfg.dpSolve && g_dpShowSolution);

            dpsolve::g_recordAttempt = dpsolve::g_deepActive;

            cpflight::g_forceHead = false;
            cpflight::onAttemptStart(g_attempt,
                g_started && g_cfg.dpSolve && !g_dpShowSolution && !secsolve::g_on
                && !dpsolve::g_deepActive && !dpsolve::g_ckFlying
                && levelslice::g_phase != levelslice::Verifying
                && levelslice::g_phase != levelslice::RefFlight
                && !(cpflight::g_starting && cpflight::g_starting->probe)
                && !cpflight::g_controlStarting);
            if (cpflight::g_controlStarting) cpflight::startControl();
            if ((g_cfg.stopDump || (g_cfg.shadowOn())) && g_started && !g_sessionOver) solver::writeStopDump(this);
            if (g_cfg.shadowOn() && g_started && !g_sessionOver) writeLevelStr(m_level, this);
            if (g_started && !g_sessionOver && std::find(g_cfg.dpArgs.begin(), g_cfg.dpArgs.end(), std::string("--keyframes")) != g_cfg.dpArgs.end()) solver::writeKeyframes(this);
            if ((g_cfg.trigExt || (g_cfg.shadowOn())) && g_started && !g_sessionOver) solver::writeTrigExt(this, std::find(g_cfg.dpArgs.begin(), g_cfg.dpArgs.end(), std::string("--collevent")) != g_cfg.dpArgs.end());
            if ((g_cfg.areaDump || (g_cfg.shadowOn())) && g_started && !g_sessionOver) solver::writeAreaTargets(this);

            if (levelslice::g_swapQueued && !solver::g_poisBuilt && g_started && !g_sessionOver)
                writeResult("slice: a reset of the outgoing layer builds no table and starts no solve (a swap is queued)");
            if ((g_cfg.coinMode || clearance::g_on || g_cfg.dpSelfTest || g_cfg.dpSolve)
                && !solver::g_poisBuilt && !levelslice::g_swapQueued) {
                solver::buildPois(this, g_cfg.obbNoLatch, g_cfg.areaDump || (g_cfg.shadowOn()));
                solver::g_poisBuilt = true;

                if (g_cfg.routePrereq && g_cfg.coinRoute)
                    route::build(this, solver::g_coinObjs, [](const route::Prereq& p) {
                        char b[224];
                        snprintf(b, sizeof(b), "route: coin %d needs uid %d (id %d) entered at "
                                 "(%.0f,%.0f) %.0fx%.0f -- it switches on %s uid %d", p.coin,
                                 p.boxUid, p.boxId, (double)p.bx, (double)p.by,
                                 (double)(2 * p.bhw), (double)(2 * p.bhh),
                                 p.gate ? "the gate object" : "the coin itself", p.watchUid);
                        writeResult(b);
                    });
                if (g_cfg.dpSelfTest) dpSelfTest(this);

                if (g_cfg.dpSolve) dpsolve::start(this);
                solver::forgetObjRectsText();
                writeResult("pois: " + std::to_string(solver::g_pois.size()) + " orbs, "
                    + std::to_string(solver::g_coins.size()) + " coins");
            }
        }
        if (g_cfg.cbs >= 0) m_clickBetweenSteps = (g_cfg.cbs == 1);
        if (g_cfg.cos >= 0) m_clickOnSteps = (g_cfg.cos == 1);
        ev("resetLevel", m_clickBetweenSteps, ckptRestore);

        if (g_sessionOver || g_retryDone) {
            char rb[192];
            snprintf(rb, sizeof(rb),
                "retry-reset: before completed=%d locked=%d dead=%d tick=%lld",
                m_hasCompletedLevel ? 1 : 0,
                m_player1 ? (m_player1->m_isLocked ? 1 : 0) : -1,
                m_player1 ? (m_player1->m_isDead ? 1 : 0) : -1, (long long)g_tick);
            writeResult(rb);
        }

        auto resetLogLine = [this](const char* when, const char* kind) {
            if (!(g_cfg.resetLog && g_started && !g_sessionOver)) return;
            static int n = 0;
            if (++n > 2000) return;
            std::string items;
            int tuples = (int)m_spawnTuples.size(), acts = -1;
            if (m_effectManager) {
                acts = (int)m_effectManager->m_spawnTriggerActions.size();
                int shown = 0;
                for (auto& kv : m_effectManager->m_persistentItemCountMap) {
                    if (++shown > 12) { items += "..."; break; }
                    items += std::to_string(kv.first) + ":" + std::to_string(kv.second) + "/live" + std::to_string(m_effectManager->countForItem(kv.first)) + " ";
                }
            }
            int disabled = 0;
            if (m_objects)
                for (unsigned i = 0; i < m_objects->count(); ++i) {
                    auto* o = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                    if (o && o->m_isGroupDisabled) ++disabled;
                }
            writeResult(std::string("resetlog: ") + when + " " + kind + " attempt=" + std::to_string(g_attempt) + " tick=" + std::to_string((long long)g_tick)
                        + " persistent{" + items + "} tuples=" + std::to_string(tuples) + " spawnActs=" + std::to_string(acts)
                        + " groupDisabledObjs=" + std::to_string(disabled) + " pc=" + std::to_string(g_pcCalls));
        };
        const char* resetKind = ckptRestore ? "ckpt" : (cpflight::g_starting ? "cpstart" : "head");
        resetLogLine("before", resetKind);

        struct ResetLogAfter { std::function<void(const char*, const char*)> f; const char* k; ~ResetLogAfter() { f("after", k); } };
        std::unique_ptr<ResetLogAfter> resetLogAfter;
        if (g_cfg.resetLog) resetLogAfter.reset(new ResetLogAfter{resetLogLine, resetKind});

        if (g_started && !g_sessionOver && !ckptRestore && !cpflight::g_starting
            && !takeover::g_restoring && g_resetMarkLayer == this && g_resetMarkPc == g_pcCalls) {
            ++g_resetsSkipped;
            if (g_resetsSkipped <= 5)
                writeResult("singlereset: reset skipped at attempt " + std::to_string(g_attempt) + " (no physics since the last one)");
        } else {
            if (g_started && !g_sessionOver && !ckptRestore && !cpflight::g_starting && !takeover::g_restoring && m_effectManager) {

                m_spawnTuples.clear();
                m_effectManager->m_spawnTriggerActions.clear();
            }

            if (g_cfg.persistWorld >= 0 && g_started && !g_sessionOver && !ckptRestore && !cpflight::g_starting
                && !takeover::g_restoring && m_effectManager)
                persistWorldApply(m_effectManager);

            if (g_cfg.windowGuard && g_started && !g_sessionOver && !ckptRestore && !cpflight::g_starting
                && !takeover::g_restoring)
                windowguard::enforce("attempt", false, [](const std::string& s) { writeResult(s); });
            { RngResetScope rngScope(this); PlayLayer::resetLevel(); }

            solver::g_layerWasReset = true;
            if (g_cfg.coinMode || clearance::g_on || g_cfg.dpSelfTest || g_cfg.dpSolve) solver::writeLevelFlags(this);
            g_resetMarkLayer = this;
            g_resetMarkPc = g_pcCalls;

            if (!ckptRestore && !cpflight::g_starting && !takeover::g_restoring && m_objects) {
                const auto t0 = std::chrono::steady_clock::now();
                int boxes = 0;
                for (auto* o : CCArrayExt<GameObject*>(m_objects)) {
                    if (!o || !o->m_orientedBox) continue;
                    o->m_isOrientedBoxDirty = true;
                    o->m_isObjectRectDirty = true;
                    ++boxes;
                }
                static int s_ob = 0;
                if (s_ob++ < 3) {
                    char b[160];
                    snprintf(b, sizeof(b), "headboxfresh: %d oriented boxes of %d objects marked for a rebuild in %.3f ms",
                             boxes, (int)m_objects->count(),
                             std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                    writeResult(b);
                }
            }
            if (!ckptRestore && !cpflight::g_starting && !takeover::g_restoring) {
                char* lb = reinterpret_cast<char*>(static_cast<GJBaseGameLayer*>(this));
                char* gs = reinterpret_cast<char*>(&this->m_gameState);
                static int s_hb = 0;
                if (s_hb++ < 3) {
                    float was = 0.f;
                    std::memcpy(&was, gs + gdoff::kStateMaxPortalY, 4);
                    char b[180];
                    snprintf(b, sizeof(b), "headbandfresh: layer+0x%llx (m_gameState+0x5bc) was %.3f, now 0",
                             (long long)(gs + gdoff::kStateMaxPortalY - lb), (double)was);
                    writeResult(b);
                }
                std::memset(gs + gdoff::kStateMaxPortalY, 0, 4);
            }

            if (g_cfg.resetDump && m_player1 && !ckptRestore && !cpflight::g_starting && !takeover::g_restoring) {
                auto dumpBytes = [&](const char* tag, const void* p, size_t size) {
                    const unsigned char* pb = reinterpret_cast<const unsigned char*>(p);
                    for (size_t base = 0; base < size; base += 0x80) {
                        char b[620];
                        int n = snprintf(b, sizeof(b), "%s attempt=%d o=%04zx", tag, g_attempt, base);
                        for (size_t off = base; off < base + 0x80 && off < size && n < (int)sizeof(b) - 8; ++off)
                            n += snprintf(b + n, sizeof(b) - n, " %02x", (unsigned)pb[off]);
                        writeResult(b);
                    }
                };
                static bool s_names = false;
                if (!s_names) {
                    s_names = true;
                    char b[200];
#define PO_SCALAR(n) snprintf(b, sizeof(b), "rdmem: P %s %zu %zu", #n, offsetof(PlayerObject, n), sizeof(PlayerObject::n)); writeResult(b);
#define PO_OPAQUE(n) PO_SCALAR(n)
#define GO_SCALAR(n) snprintf(b, sizeof(b), "rdmem: O %s %zu %zu", #n, offsetof(GameObject, n), sizeof(GameObject::n)); writeResult(b);
#define GO_OPAQUE(n) GO_SCALAR(n)
#define GB_SCALAR(n) snprintf(b, sizeof(b), "rdmem: L %s %zu %zu", #n, offsetof(GJBaseGameLayer, n), sizeof(GJBaseGameLayer::n)); writeResult(b);
#define GB_OPAQUE(n) GB_SCALAR(n)
#define EM_SCALAR(n)
#define EM_OPAQUE(n)
#define PO_RAW_SCALAR(n,o,s) snprintf(b, sizeof(b), "rdmem: P %s %zu %zu", #n, (size_t)(o), (size_t)(s)); writeResult(b);
#define PO_RAW_OPAQUE(n,o,s) PO_RAW_SCALAR(n,o,s)
#define GO_RAW_SCALAR(n,o,s) snprintf(b, sizeof(b), "rdmem: O %s %zu %zu", #n, (size_t)(o), (size_t)(s)); writeResult(b);
#define GO_RAW_OPAQUE(n,o,s) GO_RAW_SCALAR(n,o,s)
#define GB_RAW_SCALAR(n,o,s) snprintf(b, sizeof(b), "rdmem: L %s %zu %zu", #n, (size_t)(o), (size_t)(s)); writeResult(b);
#define GB_RAW_OPAQUE(n,o,s) GB_RAW_SCALAR(n,o,s)
#include "../po_members.inc"
#undef PO_SCALAR
#undef PO_OPAQUE
#undef GO_SCALAR
#undef GO_OPAQUE
#undef GB_SCALAR
#undef GB_OPAQUE
#undef EM_SCALAR
#undef EM_OPAQUE
#undef PO_RAW_SCALAR
#undef PO_RAW_OPAQUE
#undef GO_RAW_SCALAR
#undef GO_RAW_OPAQUE
#undef GB_RAW_SCALAR
#undef GB_RAW_OPAQUE
                }
                dumpBytes("rdump:", m_player1, sizeof(PlayerObject));
                dumpBytes("rdumpL:", static_cast<GJBaseGameLayer*>(this), sizeof(GJBaseGameLayer));
                if (!g_cfg.resetDumpUids.empty() && m_objects)
                    for (auto* o : CCArrayExt<GameObject*>(m_objects))
                        if (o && std::find(g_cfg.resetDumpUids.begin(), g_cfg.resetDumpUids.end(), o->m_uniqueID)
                                     != g_cfg.resetDumpUids.end()) {
                            const std::string tag = "rdumpO: uid=" + std::to_string(o->m_uniqueID);
                            dumpBytes(tag.c_str(), o, sizeof(GameObject));
                        }
            }
        }
        rngFixAfterReset(this);

        if (secsolve::g_shaderSig) {
            static const void* s_sigLayer = nullptr;
            if (s_sigLayer != this) {
                s_sigLayer = this;
                writeResult("shadersig: first reset of level " + std::to_string(g_cfg.levelId)
                            + " " + secsolve::shaderSig(this));
            } else if (secsolve::g_shaderSigPending) {
                writeResult("shadersig: first reset after the search "
                            + secsolve::shaderSig(this));
            }
            secsolve::g_shaderSigPending = false;
        }

        const bool cpStart = !ckptRestore && cpflight::g_starting;
        if (cpStart) cpflight::splice(*cpflight::g_starting);
        else if (!ckptRestore) cpflight::afterHeadReset(this);

        if (!ckptRestore && !cpStart && grouptrace::g_on) grouptrace::snapshotInit();

        restoreProgress();
        hitbox::onLevelReset();

        const bool wasEndAnim = m_levelEndAnimationStarted;
        if (wasEndAnim) m_levelEndAnimationStarted = false;
        if (g_sessionOver || g_retryDone || wasEndAnim) {
            char rb[224];
            snprintf(rb, sizeof(rb),
                "retry-reset: after  completed=%d locked=%d dead=%d x=%.1f "
                "endAnimWas=%d (cleared)",
                m_hasCompletedLevel ? 1 : 0,
                m_player1 ? (m_player1->m_isLocked ? 1 : 0) : -1,
                m_player1 ? (m_player1->m_isDead ? 1 : 0) : -1,
                m_player1 ? m_player1->getPositionX() : -1.f,
                wasEndAnim ? 1 : 0);
            writeResult(rb);
        }

        if (!ckptRestore && !cpStart && !takeover::g_restoring && g_started && g_cfg.blockInput) {

            g_injecting = true;
            this->handleButton(false, 1, true);
            g_injecting = false;
        }

        if (g_started && g_finishedAttempts >= g_cfg.maxAttempts + (int)g_prelude.size()) {
            endSession("max_attempts");
        }
    }

    void pauseGame(bool unfocused) {

        if (!this->getParent()) {
            writeResult("pause: refused - the layer has no scene to put the pause menu in");
            log::warn("pause: refused - the layer has no scene to put the pause menu in");
            return;
        }

        if (!unfocused && g_started && !g_sessionOver && secsolve::inFlight() && !takeover::personDriving() && !g_secPauseBypass) {
            if (!g_secPauseReq && !g_secUserPause) {
                g_secPauseReq = true;
                switchoverlay::g_pausing = true;
                log::info("pause: Escape during a section search - kept as a request, the pause menu opens at the next layer boundary");
            }
            return;
        }

        if (unfocused && g_started && !g_sessionOver && !takeover::personDriving()) {
            ++g_unfocusPauseBlocked;
            if (g_unfocusPauseBlocked <= 3)
                writeResult("pause: ignored an unfocus-pause (automated session, n="
                    + std::to_string(g_unfocusPauseBlocked) + ")");
            return;
        }

        if (!unfocused && workerInputGate() && !takeover::personDriving()) {
            noteWorkerInputDrop("a manual pause");
            return;
        }
        PlayLayer::pauseGame(unfocused);
    }

    void storeCheckpoint(CheckpointObject* checkpoint) {
        PlayLayer::storeCheckpoint(checkpoint);

        if (solver::ckpttrace::g_on)
            noteCkpt("store", m_player1, (void*)checkpoint, -1);

        if (takeover::personDriving() && !takeover::g_restoring && this == PlayLayer::get()) {
            if (takeover::g_hasPending && checkpoint == takeover::g_pendingSrc) {
                takeover::g_commitPending = true;
            } else {
                takeover::g_cpWanted = true;
                takeover::g_wantedSrc = checkpoint;
            }
        }
    }

    void removeCheckpoint(bool first) {
        const void* gone = nullptr;
        if (takeover::personDriving() && this == PlayLayer::get() && m_checkpointArray
            && m_checkpointArray->count() > 0)
            gone = first ? m_checkpointArray->objectAtIndex(0) : m_checkpointArray->lastObject();
        PlayLayer::removeCheckpoint(first);
        if (gone) takeover::gameRemoved(gone);
    }

    void rollGroupTrace(bool death = false) {
        if (!grouptrace::g_on) return;

        if (cpflight::g_probeFlying || cpflight::g_controlFlying) return;

        long long end = g_tick;
        if (death && g_cfg.gtDeathRow && grouptrace::g_deathRowsT == g_tick + 1) {
            end = g_tick + 1;
            grouptrace::commitRows(grouptrace::g_deathRows, end);
        }
        grouptrace::g_deathRowsT = -1;
        grouptrace::g_deathRows.clear();

        const auto rollT0 = std::chrono::steady_clock::now();
        auto r = grouptrace::roll(end);
        const double rollMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - rollT0).count();
        writeResult("gt_last: attempt=" + std::to_string(g_attempt)
            + " rows=" + std::to_string(r.rows)
            + " depth=" + std::to_string(r.depth)
            + " end=" + std::to_string(end));

        if (itermap::g_profSample) {
            char b[240];

            const unsigned long long crc = r.rows > 0 ? grouptrace::fileFnv(std::string(DATA_DIR) + "/grouptrace_last.txt") : 0ull;
            snprintf(b, sizeof(b), "gttime: attempt=%d ticks=%lld tickms=%.0f tickmcyc=%.0f rollms=%.0f rows=%lld crc=%016llx",
                     (int)g_attempt, grouptrace::g_tickCalls, grouptrace::g_tickNanos / 1e6,
                     (double)grouptrace::g_tickCycles / 1e6, rollMs, r.rows, crc);
            writeResult(b);
        }
        grouptrace::g_tickNanos = 0;
        grouptrace::g_tickCycles = 0;
        grouptrace::g_tickCalls = 0;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        const std::string selfWhy = std::move(solver::g_selfKillWhy);
        solver::g_selfKillWhy.clear();

        if (this != PlayLayer::get()) {
            NoRecordGuard nr(this);
            PlayLayer::destroyPlayer(player, object);
            return;
        }

        char siteBuf[256];
        bool siteArmed = false;

        const bool anticheat = object && object == m_anticheatSpike;

        const bool swallowBody = g_cfg.noDeath || (g_cfg.noDeathCode == 2 && player && player == m_player1)
                                 || (g_cfg.noDeathCode == 3 && player && player == m_player2);
        if (anticheat) ++solver::g_anticheatCalls;
        if ((g_cfg.hitboxTrace || g_cfg.dpSolve || g_cfg.noDeathCode != 0) && g_started && !g_sessionOver
            && player && !anticheat) {
            char kb[240];
            snprintf(kb, sizeof(kb),
                "killer: t=%lld who=%s py=%.3f pvy=%.3f px=%.3f obj=%s uid=%d "
                "id=%d type=%d ox=%.3f oy=%.3f",
                (long long)g_tick,
                player == m_player1 ? "p1" : player == m_player2 ? "p2" : "?",
                player->getPositionY(), (double)player->m_yVelocity,
                player->getPositionX(), object ? "yes" : "NULL",
                object ? (int)object->m_uniqueID : -1,
                object ? (int)object->m_objectID : -1,
                object ? (int)object->m_objectType : -1,
                object ? object->getPositionX() : 0.f,
                object ? object->getPositionY() : 0.f);

            if (g_cfg.noDeath && dpsolve::g_deepActive && dpsolve::g_recordKind == dpsolve::RecBootstrap) ++dpsolve::g_bootKillerQuiet;
            else writeResult(kb);
            solver::g_killTick = (long long)g_tick;
            solver::g_killUid = object ? (int)object->m_uniqueID : -1;
            solver::g_killSelf = (object && player && object == static_cast<GameObject*>(player)) ? (selfWhy.empty() ? std::string("self") : selfWhy) : std::string();
            solver::g_killAttempt = g_attempt;
            solver::g_killGroups.clear();
            if (object && object->m_groupCount > 0 && object->m_groups) {
                const int ng = std::min((int)object->m_groupCount, 10);
                for (int gi = 0; gi < ng; ++gi) solver::g_killGroups += (gi ? "," : "") + std::to_string((int)(*object->m_groups)[gi]);
            }
            solver::g_killX = object ? object->getPositionX() : 0.f;
            solver::g_killY = object ? object->getPositionY() : 0.f;
            solver::g_killPy = player->getPositionY();

            if (g_cfg.killerSite && !player->m_isDead && !secsolve::g_noKill
                && !secsolve::g_active && !swallowBody) {
#ifdef GEODE_IS_WINDOWS
                static uintptr_t base = 0, size = 0;
                if (!base) {
                    base = (uintptr_t)GetModuleHandleW(nullptr);
                    auto* dos = (IMAGE_DOS_HEADER*)base;
                    auto* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
                    size = nt->OptionalHeader.SizeOfImage;
                }
                char* sb = siteBuf;
                constexpr int kSb = (int)sizeof siteBuf;
                int o = snprintf(sb, kSb, "killsite: t=%lld obj=%s rva=",
                                 (long long)g_tick, object ? "yes" : "NULL");
                int kept = 0;

                ULONG_PTR sp = (ULONG_PTR)&kept;
                MEMORY_BASIC_INFORMATION mbi{};
                if (VirtualQuery((LPCVOID)sp, &mbi, sizeof mbi)) {
                    ULONG_PTR end = (ULONG_PTR)mbi.BaseAddress + mbi.RegionSize;
                    if (end > sp + 0x4000) end = sp + 0x4000;
                    for (ULONG_PTR p = sp;
                         p + 8 <= end && kept < 6 && o < kSb - 20;
                         p += 8) {
                        const ULONG_PTR v = *(ULONG_PTR*)p;
                        if (v < base || v - base >= size) continue;
                        o += snprintf(sb + o, kSb - o, "%s%llx",
                                      kept++ ? "," : "",
                                      (unsigned long long)(v - base));
                    }
                }
                if (!kept) snprintf(sb + o, kSb - o, "(none in module)");
#else

                snprintf(siteBuf, sizeof siteBuf, "killsite: t=%lld obj=%s rva=(unavailable)",
                         (long long)g_tick, object ? "yes" : "NULL");
#endif
                siteArmed = true;
            }

            if (player == m_player1)
                itermap::latchKiller((long long)g_tick, player->getPositionY(),
                                     object ? (int)object->m_objectID : -1,
                                     object ? (int)object->m_uniqueID : -1);
        }
        if (secsolve::g_active && secsolve::g_killLog && player == m_player1) {
            char kb[220];
            snprintf(kb, sizeof(kb),
                     "seckill: d=%d py=%.3f pvy=%.3f px=%.1f obj=%s uid=%d "
                     "id=%d ox=%.1f oy=%.1f",
                     secsolve::g_depth, player->getPositionY(),
                     (double)player->m_yVelocity, player->getPositionX(),
                     object ? "yes" : "NULL", object ? object->m_uniqueID : -1,
                     object ? object->m_objectID : -1,
                     object ? object->getPositionX() : 0.f,
                     object ? object->getPositionY() : 0.f);
            writeResult(kb);
        }

        if (anticheat && (secsolve::g_noKill || swallowBody)) {
            if (!(m_player1 && m_player1->m_isLocked) && !m_playerDied) m_damageVerified = true;
            return;
        }
        if (secsolve::g_noKill) {
            if (player == m_player1 || player == m_player2) secsolve::g_died = true;
            return;
        }
        if (secsolve::g_active) {
            NoRecordGuard nr(this);
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        hookdepth::Guard hg(hookdepth::DESTROY);
        stallwatch::Mark sm(stallwatch::DESTROY);

        if (swallowBody) return;

        bool wasDead = player->m_isDead;

        char killDesc[112]; killDesc[0] = 0;
        if (!wasDead)
            snprintf(killDesc, sizeof killDesc, " killer=%s uid=%d id=%d type=%d at %.1f,%.1f who=%s",
                     object ? "object" : "none", object ? (int)object->m_uniqueID : -1, object ? (int)object->m_objectID : -1,
                     object ? (int)object->m_objectType : -1, object ? object->getPositionX() : 0.f, object ? object->getPositionY() : 0.f,
                     player == m_player1 ? "p1" : player == m_player2 ? "p2" : "?");

        grouptrace::g_deathRowsT = -1;

        if (g_cfg.gtDeathRow && !wasDead && grouptrace::g_on && g_started && !g_sessionOver
            && !secsolve::g_active && g_gameFrame == 0) {
            grouptrace::g_deathRows = grouptrace::captureRows(g_tick + 1);
            grouptrace::g_deathRowsT = g_tick + 1;
        }

        char kb[280];
        const bool gateLine = !wasDead && solver::g_gateTrace;
        if (gateLine) {
            const char* who = player == m_player1 ? "p1"
                            : player == m_player2 ? "p2" : "?";
            if (object) {

                auto orr = peekObjectRect(object);
                snprintf(kb, sizeof(kb),
                    "killer: tick=%lld who=%s uid=%d id=%d type=%d ox=%.1f oy=%.1f "
                    "rect=%.2f,%.2f,%.2f,%.2f on=%d px=%.1f py=%.1f",
                    (long long)g_tick, who, object->m_uniqueID, object->m_objectID,
                    (int)object->m_objectType,
                    object->getPositionX(), object->getPositionY(),
                    orr.origin.x, orr.origin.y, orr.size.width, orr.size.height,
                    (object->m_isGroupDisabled || object->m_isGroupDisabledTemp)
                        ? 0 : 1,
                    player->getPositionX(), player->getPositionY());
            }
            else
                snprintf(kb, sizeof(kb),
                    "killer: tick=%lld who=%s (no object) px=%.1f py=%.1f",
                    (long long)g_tick, who,
                    player->getPositionX(), player->getPositionY());
        }
        {

            NoRecordGuard nr(this);
            PlayLayer::destroyPlayer(player, object);
        }

        if (gateLine && player->m_isDead) writeResult(kb);
        if (siteArmed && !wasDead && player->m_isDead) writeResult(siteBuf);
        if (!wasDead && player->m_isDead) {
            if (player == m_player1) ++solver::g_deathsP1;
            else if (player == m_player2) ++solver::g_deathsP2;
            else ++solver::g_deathsOther;
        }
        restoreProgress();

        bool isP1 = (player == m_player1);
        bool isP2Dual = (player == m_player2 && m_gameState.m_isDualMode);

        if (!wasDead && player->m_isDead && (isP1 || isP2Dual)
            && !solver::g_deathBooked) {
            solver::g_deathBooked = true;
            auto pos = (isP1 || !m_player1) ? player->getPosition()
                                            : m_player1->getPosition();
            if (isP2Dual) {
                static int s_p2logs = 0;
                if (++s_p2logs <= 5)
                    writeResult("dual: booked a p2 death as the run end (tick="
                        + std::to_string((long long)g_tick)
                        + " x=" + std::to_string((int)pos.x) + ")");
            }
            ev("destroyPlayer", pos.x, pos.y);

            clearance::observe(solver::g_log, g_tick);
            if (g_started) {
                ++g_finishedAttempts;
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - g_attemptStart).count();
                double speed = ms > 0 ? (g_tick / tickrate::kTicksPerSecond) / (ms / 1000.0) : 0;

                rollGroupTrace(true);
                flushAll();
                if (g_cfg.anchorSweep > 0 && g_anchorSweepHook) g_anchorSweepHook();
                cpflight::noteEnd(g_tick);
                cpflight::objLine(this, "death", g_tick);
                writeResult("death: attempt=" + std::to_string(g_attempt)
                    + " tick=" + std::to_string(g_tick)
                    + " x=" + std::to_string(pos.x)
                    + " wallMs=" + std::to_string(ms)
                    + " speedX=" + std::to_string(speed));
                logAttemptEnd(g_attempt, "died", (long long)g_tick, pos.x, pos.y, killDesc);

                if (takeover::personDriving()) takeover::died(g_tick, pos.x);

                else if (takeover::approaching() && !takeover::keyOnly())
                    takeover::diedBeforePoint(g_tick, pos.x);
                if (g_serveMode) g_serveWait = true;

                if (g_secRung && secsolve::g_on && !g_ckpt && g_cfg.checkpointAt >= 0
                    && g_tick < g_cfg.checkpointAt)
                    dpsolve::secRungPrefixFailed(g_tick, pos.x, "died");

                if (g_cfg.dpSolve) dpsolve::onDeath(g_tick, pos.x);
            }
        }
    }

    void levelComplete() {
        if (this != PlayLayer::get()) {
            NoRecordGuard nr(this);
            PlayLayer::levelComplete();
            return;
        }

        if (g_started && !g_sessionOver && !m_isPlatformer
            && (secsolve::inFlight() || secsolve::g_active || !m_levelEndAnimationStarted)) {
            const bool during = secsolve::inFlight() || secsolve::g_active;
            writeResult(std::string("complete: refused - ")
                        + (during ? "raised during a section search"
                                  : "the attempt never started the end animation")
                        + " (x=" + std::to_string((int)(m_player1 ? m_player1->getPositionX() : -1.f))
                        + " tick=" + std::to_string(g_tick) + ")");
            return;
        }
        hookdepth::Guard hg(hookdepth::COMPLETE);
        stallwatch::Mark sm(stallwatch::COMPLETE);
        ev("levelComplete");

        if (g_cfg.dpSolve && g_cfg.dpCheck && g_started && g_tick == 0) {
            writeResult("dpsolve:   [check] ignoring a completion raised before the attempt's "
                        "first tick - it belongs to the attempt before");
            return;
        }

        if (g_started && m_player1) {
            float lm = solver::g_levelMaxX;
            if (lm <= 0 && m_objects) {
                for (auto* obj : CCArrayExt<GameObject*>(m_objects))
                    if (obj) lm = std::max(lm, obj->getPositionX());
            }
            static int s_cc = 0;
            if (++s_cc <= 40)
                writeResult("clearcheck: x=" + std::to_string((int)m_player1->getPositionX())
                    + " levelMaxX=" + std::to_string((int)lm)
                    + " goalX=" + std::to_string((int)solver::g_goalX)
                    + " margin=" + std::to_string((int)(lm - m_player1->getPositionX()))
                    + " tick=" + std::to_string(g_tick)
                    + " solve=0");
        }

        if (g_started && g_cfg.coinMode && !solver::g_coins.empty()) {
            size_t got = 0;
            for (auto pu : solver::g_coinPickupTick)
                if (pu >= 0 && pu <= g_tick) ++got;

            std::string s = "coin: level complete with " + std::to_string(got) + "/"
                + std::to_string(solver::g_coins.size())
                + " coins (COARSE r=" + std::to_string((int)solver::COIN_RADIUS)
                + " at the load position -- GD's own count is the coingd: line)"
                + " (pickup ticks:";
            for (auto pu : solver::g_coinPickupTick) s += " " + std::to_string(pu);
            writeResult(s + ")");

            size_t gdGot = 0;
            for (auto pu : solver::g_coinGdTick) if (pu >= 0) ++gdGot;
            std::string g = "coingd: level complete with " + std::to_string(gdGot) + "/"
                + std::to_string(solver::g_coins.size()) + " coins (pickup ticks:";
            for (auto pu : solver::g_coinGdTick) g += " " + std::to_string(pu);
            writeResult(g + ") unmatched=" + std::to_string(solver::g_coinGdUnmatched));

            std::string d;
            long long maxLag = 0;
            for (size_t i = 0; i < solver::g_coins.size(); ++i) {
                const long long ours = i < solver::g_coinPickupTick.size()
                                           ? solver::g_coinPickupTick[i] : -1;
                const long long gd = i < solver::g_coinGdTick.size()
                                         ? solver::g_coinGdTick[i] : -1;
                if ((ours >= 0) != (gd >= 0)) {
                    d += " #" + std::to_string(i)
                       + "(uid" + std::to_string(solver::g_coins[i].uid)
                       + " ours=" + std::to_string(ours)
                       + " gd=" + std::to_string(gd) + ")";
                } else if (ours >= 0) {
                    maxLag = std::max(maxLag, ours > gd ? ours - gd : gd - ours);
                }
            }
            writeResult("coincmp:" + (d.empty() ? std::string(" agree") : d)
                        + " maxlag=" + std::to_string(maxLag));
        }

        const bool serveRearmed = g_started && g_serveMode && g_serveRearm && !g_cfg.dpSolve;
        const bool takeOver = (g_started && dpsolve::takesOverClear()) || serveRearmed
                              || (g_started && takeover::personDriving() && takeover::g_fromSolve && g_takeClearHook);
        if (!takeOver) {

            EndLap lapG("levelComplete(GD's own)");
            NoRecordGuard nr(this);
            PlayLayer::levelComplete();
            lapG.lap("PlayLayer_levelComplete");
        }
        restoreProgress();
        if (g_started) {
            ++g_finishedAttempts;

            clearance::observe(solver::g_log, (long long)solver::g_log.size(), false);

            if (g_endzoneBurn) {
                double sec = std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - g_endzoneStart).count();
                writeResult("endzone: burned in " + std::to_string(sec) + "s");
                g_endzoneBurn = false;
            }
            float cx = m_player1 ? m_player1->getPositionX() : -1.f;

            float maxX = solver::g_levelMaxX;
            if (maxX <= 0 && m_objects) {
                for (auto* obj : CCArrayExt<GameObject*>(m_objects))
                    if (obj) maxX = std::max(maxX, obj->getPositionX());
            }

            float goalX = solver::g_goalX;
            if (goalX <= 0.f && m_endPortal) goalX = m_endPortal->getPositionX();
            EndLap lapC("levelComplete(after GD)");
            rollGroupTrace();
            lapC.lap("rollGroupTrace");
            cpflight::noteEnd(g_tick);

            if (serveRearmed) flushAll();
            writeResult("complete: attempt=" + std::to_string(g_attempt)
                + " step=" + std::to_string(m_currentStep)
                + " tick=" + std::to_string(g_tick)
                + " x=" + std::to_string((int)cx)
                + " levelMaxX=" + std::to_string((int)maxX)
                + " goalX=" + std::to_string((int)goalX)

                + " pct=" + std::to_string(this->getCurrentPercent()));
            logAttemptEnd(g_attempt, "cleared the level", (long long)g_tick, cx, m_player1 ? m_player1->getPositionY() : 0.f, "");

            if (takeover::personDriving()) {
                const bool fromSolve = takeover::g_fromSolve;
                takeover::cleared(g_tick, cx);
                if (fromSolve && g_takeClearHook) { g_takeClearHook(); return; }
            }

            if (serveRearmed) {
                g_serveWait = true;
                return;
            }

            if (g_cfg.dpSolve && dpsolve::g_recordAttempt) {
                if (dpsolve::g_deepActive) dpsolve::finishDeepRecord("reached the end");
                else writeResult("dpsolve: the no-death pass reached the end after its recorder "
                                 "had already retired - not a clear");
                return;
            }

            if (g_cfg.dpSolve && cpflight::g_probeFlying) {
                writeResult(cpflight::probeCapture(g_tick, cx, "cleared"));
                g_paused = true;
                return;
            }
            if (g_cfg.dpSolve && cpflight::g_controlFlying) {
                writeResult(cpflight::controlEnd(g_tick, cx, "cleared"));
                g_paused = true;
                return;
            }

            const float goal = (goalX > 0.f) ? goalX : maxX;

            const bool endTrigLevel = g_cfg.dpEndTrigClear && solver::g_endTriggerFiredTick >= 0;

            if (g_cfg.dpSolve && !g_dpShowSolution && cx >= 0.f && goal > 1.f
                && levelslice::g_phase != levelslice::Sliced
                && levelslice::g_phase != levelslice::RefFlight
                && (goal - cx) > g_clearMargin
                && this->getCurrentPercent() < 95.0f && !endTrigLevel) {
                char fb[256];
                snprintf(fb, sizeof(fb),
                    "dpsolve: refusing a clear %.0fpx short of the goal (x=%.0f goal=%.0f "
                    "pct=%.2f, tolerance %.0f) - not a solution",
                    (double)(goal - cx), (double)cx, (double)goal,
                    this->getCurrentPercent(), (double)g_clearMargin);
                writeResult(fb);
                g_verdict = AttemptVerdict{AttemptEnd::RefusedClear, g_attempt, (long long)g_tick};
                dpsolve::onDeath(g_tick, cx);
                return;
            }

            if (g_cfg.dpSolve && !g_dpShowSolution && g_cfg.coinRoute
                && !solver::g_coins.empty()) {
                size_t got = 0;
                for (auto pu : solver::g_coinGdTick) if (pu >= 0) ++got;
                if (got < solver::g_coins.size()) {
                    writeResult("dpsolve: refusing a clear with " + std::to_string(got) + "/"
                                + std::to_string(solver::g_coins.size())
                                + " coins - not an all-coins solution");

                    long long dT = g_tick;
                    float dX = cx;
                    dpsolve::fileCoinMissPost(dT, dX);
                    dpsolve::onDeath(dT, dX);
                    return;
                }
            }

            bool byFlight = false;
            if (g_cfg.dpSolve && g_cfg.dpCheck && !g_dpShowSolution && dpsolve::g_running.load())
                byFlight = dpsolve::ckClearedDuringJob();

            if (g_cfg.dpSolve && !g_dpShowSolution
                && levelslice::onSliceCleared(g_cfg.inputs, g_tick))
                return;

            if (g_cfg.dpSolve && !g_dpShowSolution && cpflight::g_from >= 0) {
                writeResult("cpflight: attempt " + std::to_string(g_attempt)
                            + " cleared from the checkpoint at t=" + std::to_string(cpflight::g_from)
                            + " - flying the plan from the head before it is filed");
                cpflight::g_forceHead = true;
                cpflight::g_headPending = true;
                return;
            }
            if (g_cfg.dpSolve && !g_dpShowSolution) levelslice::onLevelCleared(g_tick);

            if (g_cfg.dpSolve && !g_dpShowSolution && !g_cfg.inputs.empty()) {
                char name[128];
                snprintf(name, sizeof(name),
                         g_cfg.coinFiles ? "%s/solution_lv%d_coins.txt"
                                         : "%s/solution_lv%d_dp.txt",
                         DATA_DIR, g_cfg.levelId);
                if (resumestore::g_active) resumestore::discard(g_cfg.levelId);

                const bool asSequence = g_attemptPrelude > 0 && g_preludeHave;
                std::string keptNote;
                for (const auto& kv : g_preludeKept) keptNote += (keptNote.empty() ? "" : " ") + std::to_string(kv.first) + "=" + std::to_string(kv.second);
                bool filed;
                if (asSequence) {
                    std::vector<PreludeAttempt> pre(1);
                    pre[0].until = 1;
                    filed = writeAttemptSequence(name, pre, g_cfg.inputs, "", "attemptprelude: an empty first attempt leaves the kept items " + keptNote);
                    if (filed) writeResult("dpsolve: the solution is filed as an attempt sequence (an empty first attempt, then the clearing plan; the first attempt leaves the kept items " + keptNote + ")");
                } else {
                    filed = writeInputsFile(name, g_cfg.inputs);
            if (filed) appendHumanLine(name, g_humanRanges);
                }
                if (filed) {

                    writeSolvedWith(name, Mod::get()->getVersion().toVString());
                    writeResult(std::string("dpsolve: solution saved -> ") + name);
                    notify::show("Auto Macro: verified solution saved", NotificationIcon::Success, 3.f);
                    if (asSequence) {
                        writeResult("macro export skipped: this solution depends on a prior attempt");
                    } else {
                        const auto macroResult = macroexport::save(m_level, g_cfg.inputs, g_tick);
                        if (macroResult.isErr()) {
                            writeResult("macro export failed: GDR file could not be written");
                            log::error("Auto Macro could not write the verified GDR replay");
                        } else {
                            writeResult("macro exported to Eclipse Menu's replays folder");
                            notify::show("Auto Macro: .gdr saved to Eclipse replays", NotificationIcon::Success, 4.f);
                        }
                    }
                }

                dpsolve::mapClear(g_tick, byFlight);
                if (itermap::save(g_cfg.levelId, true))
                    writeResult("dpsolve: itermap saved -> "
                                + itermap::pathFor(g_cfg.levelId));
            }

            if (g_cfg.dpSolve && dpsolve::onCleared()) return;

            endSession("level_complete");
        }
    }
};

class $modify(PauseLayer) {
    GDSOLVER_HOOK_GUARD()
    void goEdit() {
        leaveLevelCleanup("editor_exit", "editor exit");
        PauseLayer::goEdit();
    }
};

class $modify(EndLevelLayer) {
    GDSOLVER_HOOK_GUARD()
    void goEdit() {
        leaveLevelCleanup("editor_exit", "editor exit");
        EndLevelLayer::goEdit();
    }
};

namespace {
template <class Orig>
GameObject* sliceDropBuild(std::vector<std::string>& propValues, std::vector<void*>& propIsPresent, GJBaseGameLayer* gameLayer, bool lowDetail, Orig orig) {
    int* ctr = nullptr;
    std::uint32_t* sd = nullptr;
    int mode = 0;
    if (g_cfg.sliceDrop && propValues.size() > 1 && propIsPresent.size() > 1 && propIsPresent[1]) {
        ctr = sliceuid::counter();
        sd = sliceuid::seed();
        if (ctr) mode = levelslice::dropBefore(gameLayer, atoi(propValues[1].c_str()), ctr, sd);
    }
    GameObject* r = orig(propValues, propIsPresent, gameLayer, lowDetail);
    if (ctr) levelslice::dropAfter(ctr, sd, mode);
    return r;
}
}

#ifdef GEODE_IS_WINDOWS
class $modify(SliceUidObject, GameObject) {
    GDSOLVER_HOOK_GUARD()
    static GameObject* objectFromVector(std::vector<std::string>& propValues, std::vector<void*>& propIsPresent, GJBaseGameLayer* gameLayer, bool lowDetail) {
        return sliceDropBuild(propValues, propIsPresent, gameLayer, lowDetail, [](auto& v, auto& p, auto* l, bool d) { return GameObject::objectFromVector(v, p, l, d); });
    }
};
#elif defined(GEODE_IS_ANDROID64)

namespace {
using OfvFn = GameObject* (*)(std::vector<std::string>&, std::vector<void*>&, GJBaseGameLayer*, bool);
GameObject* sliceUidObjectFromVectorAndroid(std::vector<std::string>& propValues, std::vector<void*>& propIsPresent, GJBaseGameLayer* gameLayer, bool lowDetail) {
    auto orig = reinterpret_cast<OfvFn>(geode::base::get() + gdoff::kAndObjectFromVectorRva);
    return sliceDropBuild(propValues, propIsPresent, gameLayer, lowDetail, orig);
}
}
$execute {
    if (!sliceuid::androidCodeOk()) return;
    auto res = Mod::get()->hook(reinterpret_cast<void*>(geode::base::get() + gdoff::kAndObjectFromVectorRva), &sliceUidObjectFromVectorAndroid,
                                "GameObject::objectFromVector (slicedrop)");
    if (res.isErr()) {
        sliceuid::androidOff();
        log::warn("slicedrop: hooking GameObject::objectFromVector failed: {} (the slice keeps its placeholders)", res.unwrapErr());
    }
}
#endif
