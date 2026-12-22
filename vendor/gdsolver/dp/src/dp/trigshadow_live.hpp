#pragma once

#include "dp/tickrate.hpp"
#include "dp/guard_hit.hpp"
#include "dp/cam_model.hpp"
#include "dp/trigevent.hpp"
#include "dp/trigshadow_load.hpp"

#include <array>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <sys/stat.h>
#include <sys/types.h>
#include <cstdio>
#include <map>
#include <limits>
#include <memory>
#include <mutex>
#include <set>
#include <unordered_map>
#include <unordered_set>

#include "dp/cam_y_obs.hpp"
#include "dp/thread_pool.hpp"
#include "dp/game_event.hpp"
#include "dp/trigevent_togstate.hpp"

namespace dp {

inline const Obj* shadowObjByUid(int uid, int frame);

inline bool g_b2WorldOn = false;
inline std::atomic<uint64_t> g_b2WorldSum{0};
inline std::atomic<uint64_t> g_b2WorldSeq{0};
inline std::atomic<long long> g_b2WorldGroups{0};

struct TrigLive {
    using Clock = std::chrono::steady_clock;
    struct Line { bool camTouch = false;
 std::shared_ptr<gdtrig::TrigShadow> sh; double x = 0; bool taken = false; bool shared = false; uint64_t told = 0; uint64_t evtold = 0; dp::gdcam::CamState cam; uint16_t fb[kTouchBits] = {}; std::shared_ptr<gdtrig::TrigShadow> orig; };
    bool on = false;

    bool events = false, replay = false;
    int evShift = 0;
    bool built = false;
    std::vector<int> boxUid;
    std::atomic<long long> evGiven{0};
    long long evReplays = 0, evReplaySteps = 0, evNoTrack = 0, evOwedFresh = 0;
    double evReplayMs = 0;
    std::string dir, ext;
    std::string optList;
    std::shared_ptr<gdtrig::TrigShadow> base;
    std::unordered_map<uint64_t, Line> prev, cur;

    void memCensus(char* out, size_t cap) const {
        std::unordered_set<const void*> pages, chunks, shs; size_t tab = 0; long long cc[5] = {};
        for (const auto* m : {&cur, &prev}) for (const auto& kv : *m) { const Line& L = kv.second; if (!L.sh || !shs.insert((const void*)L.sh.get()).second) continue; tab += L.sh->objs.collectPtrs(pages, chunks); long long v[5]; L.sh->copyCensus(v); for (int q = 0; q < 5; ++q) cc[q] += v[q]; }
        const double MB = 1.0 / (1024.0 * 1024.0);
        std::snprintf(out, cap, "memcensus: timelines=%zu distinctPages=%zu (%.0f MB) distinctChunks=%zu (%.0f MB) pointerTables=%.1f MB; container elements over the timelines: histories %lld spawn %lld stepMaps %lld pending %lld keyed %lld",
                      shs.size(), pages.size(), (double)pages.size() * (double)gdtrig::CowPages<gdtrig::ObjState>::pageBytes() * MB, chunks.size(), (double)chunks.size() * (double)gdtrig::CowPages<gdtrig::ObjState>::chunkBytes() * MB, (double)tab * MB, cc[0], cc[1], cc[2], cc[3], cc[4]);
    }
    void pageDiag(double& pagesDiff, double& objsChanged, double& minPages, size_t& nSampled, size_t sample = 16, double* pageShareMean = nullptr, double* fieldDiff = nullptr) const {
        double fd0[8] = {}; if (!fieldDiff) fieldDiff = fd0;
        pagesDiff = objsChanged = minPages = 0.0; nSampled = 0;
        if (pageShareMean) *pageShareMean = 0.0;
        if (cur.empty()) return;
        using OS = gdtrig::ObjState; using CP = gdtrig::CowPages<OS>;
        const size_t stride = std::max<size_t>(1, cur.size() / sample);
        size_t k = 0; const CP* last = nullptr; double shareSum = 0.0; size_t nShare = 0;
        for (const auto& kv : cur) {
            if ((k++ % stride) != 0) continue;
            const Line& L = kv.second;
            if (!L.sh) continue;
            const CP& o = L.sh->objs;
            shareSum += o.pageShare(); ++nShare;
            if (last && last != &o) {
                size_t pd = 0, oc = 0;
                for (size_t pi = 0; pi < o.pageCount() && pi < last->pageCount(); ++pi) {
                    const OS* a = o.pageData(pi); const OS* b = last->pageData(pi);
                    if (a == b) continue;
                    ++pd;
                    for (size_t j = 0; j < CP::pageElems() && ((pi << 5) + j) < o.size(); ++j) {
                        if (a[j].x != b[j].x || a[j].y != b[j].y || a[j].rot != b[j].rot || a[j].counter != b[j].counter) ++oc;
                        if (a[j].areaStamp != b[j].areaStamp) ++fieldDiff[0];
                        if (a[j].lastTrig != b[j].lastTrig || a[j].lastTrigId != b[j].lastTrigId) ++fieldDiff[1];
                        if (a[j].asx != b[j].asx || a[j].asy != b[j].asy) ++fieldDiff[2];
                        if (a[j].osx != b[j].osx || a[j].osy != b[j].osy) ++fieldDiff[3];
                        if (a[j].ax != b[j].ax || a[j].ay != b[j].ay) ++fieldDiff[4];
                        if (a[j].blind != b[j].blind || a[j].blindArea != b[j].blindArea) ++fieldDiff[5];
                        if (std::memcmp(&a[j], &b[j], sizeof(OS)) != 0) ++fieldDiff[6];
                    }
                }
                pagesDiff += (double)pd; objsChanged += (double)oc; minPages += std::ceil((double)oc / (double)CP::pageElems());
                ++nSampled;
            }
            last = &o;
        }
        if (nSampled) { pagesDiff /= (double)nSampled; objsChanged /= (double)nSampled; minPages /= (double)nSampled; for (int q = 0; q < 8; ++q) fieldDiff[q] /= (double)nSampled; }
        if (pageShareMean && nShare) *pageShareMean = shareSum / (double)nShare;
    }
    size_t shadowBytesEstimate(size_t sample = 24) const {
        size_t total = 0;
        for (const auto* m : {&cur, &prev}) {
            if (m->empty()) continue;
            double sum = 0.0; size_t n = 0;
            const size_t stride = std::max<size_t>(1, m->size() / sample);
            size_t k = 0;
            for (const auto& kv : *m) {
                if ((k++ % stride) != 0) continue;
                const Line& L = kv.second;
                if (!L.sh) continue;
                const double uc = (double)std::max<long>(1, L.sh.use_count());
                sum += ((double)L.sh->objs.pageShare() * (double)gdtrig::CowPages<gdtrig::ObjState>::pageBytes() + (double)L.sh->dynPrivBytes() + (double)sizeof(gdtrig::TrigShadow)) / uc;
                ++n;
            }
            if (n) total += (size_t)(sum / (double)n * (double)m->size());
        }
        return total;
    }
    long long layerJumps = 0;
    long long lastT = -1, layers = 0, groupsSeen = 0, steps = 0, moves = 0, copies = 0, fresh = 0, maxLines = 0, sumLines = 0, snapSamples = 0;
    double stepMs = 0, copyMs = 0, snapSumKB = 0, snapMaxKB = 0;
    size_t objCount = 0, covered = 0, trigCount = 0, trigRun = 0;
    gdtrig::CowPages<gdtrig::ObjState> init;

    bool load(const std::string& arg) {
        const size_t c = arg.find(',');
        dir = arg.substr(0, c);
        ext = c == std::string::npos ? std::string() : arg.substr(c + 1);
        on = true;

        singlePath = false; layerMoved = false;

        if (!(replayMemo.ladder != 0 && replayMemo.ladder == dp::g_ladderSerial)) replayMemo = ReplayMemo{};
        replayMemo.search = 0;
        camTouchDone = false;
        if (!supplySaved.empty()) { supplyGroups = supplySaved; supplySaved.clear(); }
        if (built && dataSig() != builtSig) { built = false; levelChanged = true; }

        if (built && !supplyGroups0.empty()) { supplyGroups = supplyGroups0; supplySaved.clear(); anchorSeen = false; }
        return true;
    }

    std::string builtSig;

    void recheckGroups() {
        if (!dp::g_tslGroupSig || !built) return;
        keepLayers = dp::g_tslKeepLayers && dp::g_ladderSerial != 0 && keptSerial == dp::g_ladderSerial && keptGen == dp::g_groupLayersGen;
        tslRebuild = true;
        built = false; levelChanged = true;
    }

    struct ObjSz { int type; double w, h, radius; };
    struct LoadCache {
        std::string key; std::shared_ptr<const gdtrig::TrigShadow> S; gdtrig::TrigLoadResult R; std::map<int, std::string> areaDelta; long long hits = 0, misses = 0;

        bool osxValid = false, osxHave = false, osxStart = false; std::vector<float> osx0, osy0; long long osxScaled = 0;
        bool objValid = false, hasTeleport = false; std::unordered_map<int, ObjSz> objSize; std::vector<int> solid;
    };
    long long callBuilds = 0, callHits = 0; double callBuildMs = 0;
    LoadCache slc;
    static void slcMix(uint64_t& h, const void* p, size_t n) { const unsigned char* c = (const unsigned char*)p; for (size_t i = 0; i < n; ++i) { h ^= c[i]; h *= 1099511628211ULL; } }
    static void slcStr(uint64_t& h, const std::string& s) { const uint64_t n = s.size(); slcMix(h, &n, sizeof n); slcMix(h, s.data(), s.size()); }
    static void slcFile(uint64_t& h, const std::string& path) {
        slcStr(h, path);
        std::ifstream f(path, std::ios::binary);
        if (!f) { const char z = 0; slcMix(h, &z, 1); return; }
        const char one = 1; slcMix(h, &one, 1);
        char buf[1 << 16]; uint64_t total = 0;
        while (f.read(buf, sizeof buf) || f.gcount() > 0) { const size_t n = (size_t)f.gcount(); slcMix(h, buf, n); total += n; if (n < sizeof buf) break; }
        slcMix(h, &total, sizeof total);
    }
    static std::string loadCacheKey(const gdtrig::TrigLoadOpts& o) {

        #if defined(_MSC_VER) && defined(_M_X64)
        static_assert(sizeof(gdtrig::TrigLoadOpts) == 304, "TrigLoadOpts changed: add the new field to TrigLive::loadCacheKey (trigshadow_live.hpp) and update this size");
#endif
        uint64_t h = 1469598103934665603ULL;
        const bool bs[] = {o.noArea, o.noSpawn, o.doubleRotate, o.screenAreas, o.noWindow, o.noChannels, o.noItemCompare, o.noAreaEdit, o.noUncoveredAreas, o.noAngleArea, o.noRotFloat, o.noNestedRemap, o.noRemapMainObj, o.noSpawnDelayRemap, o.noBlockers,
                           o.settingsInert, o.camLock, o.items, o.areaEditWide, o.follow, o.pickTok, o.areaXy0, o.areaAngle, o.areaRadial, o.areaScale, o.scaleTrig, o.pickup, o.remapChain, o.areaEOut, o.random, o.randomPin, o.collision,
                           gdtrig::g_collEvent, dp::g_spawnBySource == 1, gdev::g_evCanonCheck};
        for (bool b : bs) { const char c = b ? 1 : 0; slcMix(h, &c, 1); }
        slcMix(h, &o.areaPhase, sizeof(int)); slcMix(h, &o.spawnPhase, sizeof(int)); slcMix(h, &o.attemptNo, sizeof(int));
        { std::vector<int> fu(o.firedUids.begin(), o.firedUids.end()); std::sort(fu.begin(), fu.end()); for (int u : fu) slcMix(h, &u, sizeof u); }
        for (const std::string& d : {o.ref, o.extDir}) {
            slcStr(h, d);
            if (d.empty()) continue;
            for (const char* n : {"objrects", "objgroups", "levelsettings", "areavar", "areas", "trigext", "areaeffect", "collblocks", "areaedit", "areafx", "triggers", "items", "rotgameplay"}) slcFile(h, d + "/" + n + ".txt");
        }
        for (const std::string* p : {&o.bitsFile, &o.areaTargetsFile, &o.stopDumpFile, &o.levelString}) { slcStr(h, *p); if (!p->empty()) slcFile(h, *p); }
        char out[24]; std::snprintf(out, sizeof out, "%016llx", (unsigned long long)h);
        return out;
    }
    bool tslRebuild = false, keepLayers = false;
    long long keptSerial = 0; unsigned long long keptGen = 0;
    long long keptLayerRebuilds = 0;
    bool levelChanged = false;
    std::set<int> supplySaved;
    std::set<int> namedGroups;
    std::string dataSig() const {
        std::string s;
        for (const std::string& d : {dir, ext}) {
            if (d.empty()) continue;
            for (const char* f : {"objrects.txt", "objgroups.txt", "triggers.txt", "trigext.txt", "areas.txt", "rotgameplay.txt", "areaeffect.txt", "areaedit.txt", "areatargets.txt", "multi.txt", "stopdump.txt", "collblocks.txt"}) {
                const std::string p = d + "/" + f;
#ifdef _WIN32
                struct _stat64 st;
                if (_stat64(p.c_str(), &st) != 0) { s += "-;"; continue; }
#else
                struct stat st;
                if (stat(p.c_str(), &st) != 0) { s += "-;"; continue; }
#endif
                s += std::to_string((long long)st.st_size) + ":" + std::to_string((long long)st.st_mtime) + ";";
            }
        }
        if (dp::g_tapNarrowGate) s += "narrowgate;";
        if (dp::g_shadowParticleNoDraw) s += "pnd;";
        if (dp::g_shadowRandom) s += "random;";
        s += "sbs" + std::to_string(dp::g_spawnBySource) + ";";
        return s;
    }

    std::unordered_set<int> narrowGate;
    void resetLevel() {
        narrowGate.clear();
        base.reset(); init.clear(); boxUid.clear(); camTrace.clear();
        evTicks.clear(); evOrdMemo.clear(); evOwnPrev.clear(); evOwnCur.clear(); evcCarried = evcCarriedDiff = 0; evcFormLines = evcFormPlaces = evcFormNoTruth = 0; evcFormWorst = 0; evcFormUid.clear(); wmLayer.clear(); wmMerged = wmChecked = wmViolations = wmCollisions = 0; stepMemo.clear(); shareSteps = false; replayMemo = ReplayMemo{}; osx0Have_ = false;
        prev.clear(); cur.clear(); pend.clear(); supCur.reset(); supPre.clear(); supPreP.reset(); supObj.clear(); supSlot.clear(); supFlat.clear(); supAny = false;
        supplyGroups = namedGroups; supplySaved.clear(); supplyUids.clear(); supplyGroups0.clear(); partialGroups.clear();
        anchorSeen = false; lastT = -1; layerJumps = 0; layerMoved = false; layerTake = false; anchorRngReported = false;
        objCount = covered = trigCount = trigRun = 0;
        crossBuilt = false; crossPm.clear(); crossRun.clear(); gin = GroupIn{}; annIn.clear();
    }

    void refreshBoxes() {
        if (!events || !built) return;
        bool same = boxUid.size() == std::min(g_touch.size(), (size_t)kTouchBits);
        for (size_t b = 0; same && b < boxUid.size(); ++b) if (boxUid[b] != g_touch[b].uid) same = false;
        if (same) return;
        boxUid.clear();
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) boxUid.push_back(g_touch[b].uid);
        gdEntry.clear();
        ++boxRemaps;
    }
    long long boxRemaps = 0;

    bool tapFedKeep = false; int tapWinTicksKeep = 0; uint32_t tapWinMaskKeep = 0;
    std::vector<int> orbTokKeep;
    std::atomic<long long> orbTokFed{0};
    std::vector<int> pickTokKeep;
    std::atomic<long long> pickTokFed{0};
    struct TapKeep { int uid; bool chain, perPress; int slot, cap, sat; bool narrow, countForm; };
    std::vector<TapKeep> tapKeep;
    std::vector<gdev::TapNearBox> tapNearKeep;
    double tapNearPxKeep = 0, tapNearPyKeep = 0;
    bool levelMayGoBackKeep = true;
    std::vector<gdtrig::TapMove> tapMovesKeep;
    std::vector<gdtrig::CountForm> countFormsKeep;
    double tapPastKeep[8] = {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()};

    std::vector<int> collIdsKeep;
    std::vector<gdev::CollRect> collRectsKeep;
    std::atomic<long long> collFedTokens{0};
    static uint8_t collLook(double x, double y, double half, uint8_t prev);
    static uint8_t collBitsIn(const gdtrig::TrigShadow& Z, double x, double y, double half, uint8_t prev) {
        uint8_t on = 0, unknown = 0;
        for (const gdev::CollRect& r : gdev::g_collRects) {
            const auto bi = Z.byUid.find(r.uid);
            if (bi == Z.byUid.end()) continue;
            const gdtrig::ObjState& o = Z.objs[(size_t)bi->second];
            if (o.blind) { unknown |= (uint8_t)(1u << r.slot); continue; }
            if (!o.on()) continue;
            const float x0 = (float)o.x - (float)r.w * 0.5f, x1 = x0 + (float)r.w, y0 = (float)o.y - (float)r.h * 0.5f, y1 = y0 + (float)r.h;
            const float px0 = (float)(x - half), px1 = (float)(x + half), py0 = (float)(y - half), py1 = (float)(y + half);
            if (px0 <= x1 && x0 <= px1 && py0 <= y1 && y0 <= py1) on |= (uint8_t)(1u << r.slot);
        }
        return (uint8_t)(on | (prev & unknown));
    }
    void restoreTapFlags() {
        if (built) gdev::g_orbTokUids = orbTokKeep;
        if (built && dp::g_pickupTok) gdev::g_pickTokUids = pickTokKeep;
        gdev::rootTokMerge();
        if (built && !collIdsKeep.empty()) { gdev::g_collFed = true; gdev::g_collIds = collIdsKeep; gdev::g_collRects = collRectsKeep; gdev::g_collLook = &TrigLive::collLook; }
        if (built) gdev::g_levelMayGoBack = levelMayGoBackKeep;
        if (!built || !tapFedKeep) return;
        bool any = false;
        for (gdtrig::TogTap& tp : gdtrig::g_togTable.taps)
            for (const TapKeep& k : tapKeep) if (k.uid == tp.uid && (k.narrow || k.countForm)) { tp.chain = k.chain; tp.perPress = k.perPress; tp.slot = k.slot; tp.cap = k.cap; tp.sat = k.sat; tp.narrow = k.narrow; tp.countForm = k.countForm; any = true; break; }
        if (!any) return;
        gdev::g_tapNear = tapNearKeep; gdev::g_tapNearPx = tapNearPxKeep; gdev::g_tapNearPy = tapNearPyKeep;
        gdev::g_tapFed = true; gdev::g_tapWinTicks = tapWinTicksKeep; gdev::g_tapWinMask = tapWinMaskKeep;
        gdtrig::g_tapMoves = tapMovesKeep;
        gdtrig::g_countForms = countFormsKeep;
        for (int i = 0; i < 8; ++i) gdev::g_tapPastX[i] = tapPastKeep[i];
    }

    void countFormTry(gdtrig::TogTap& tp, const gdtrig::TrigShadow& S, const std::map<int, const gdtrig::TrigDef*>& tdOf, int capCount) {
        const auto trigsIn = [&](int g) { std::vector<const gdtrig::TrigDef*> r; const auto m = S.members.find(g); if (m != S.members.end()) for (size_t i : m->second) { const auto it = tdOf.find(S.objs[i].uid); if (it != tdOf.end()) r.push_back(it->second); } return r; };
        const auto no = [&](const std::string& why) { std::printf("trigshadowlive:   Tap %d: not a Count form (%s)\n", tp.uid, why.c_str()); };
        std::set<int> items, own;
        for (const gdtrig::TrigDef* d : trigsIn(tp.target)) { own.insert(d->uid); if (d->id == 1817) items.insert(d->pkItem); else if (d->id != 899 && d->id != 1006 && d->id != 1007) return no("its group holds trigger " + std::to_string(d->uid) + " (id " + std::to_string(d->id) + ")"); }
        const gdtrig::TrigDef* count = nullptr;
        for (const auto& kv : tdOf) { const gdtrig::TrigDef& c = *kv.second;
            if (c.id == 3619 || c.id == 3641) return no("the level has an item trigger the form does not follow (" + std::to_string(c.id) + ")");
            if (c.id == 1817 && items.count(c.pkItem) && !own.count(c.uid)) return no("another Pickup feeds the item");
            if ((c.id == 1611 || c.id == 1811) && items.count(c.cntItem)) { if (count || c.id != 1611) return no("more than one Count, or an Instant Count"); count = &c; } }
        if (!count || count->cntCount != capCount || capCount < 1 || count->spawn || count->touch) return no("no crossed Count at the cap");
        gdtrig::CountForm f; f.tapUid = tp.uid; f.slot = tp.slot; f.thresh = capCount;
        std::set<int> toggles;

        { const auto cm = S.members.find(count->target); if (cm != S.members.end()) for (size_t i : cm->second) if (!tdOf.count(S.objs[i].uid)) return no("the Count's group holds object " + std::to_string(S.objs[i].uid) + ", which the Count switches"); }
        for (const gdtrig::TrigDef* d : trigsIn(count->target)) {
            const auto m = S.members.find(d->target);
            if (d->id == 901 && d->spawn && !d->touch && !d->lockPlayer && !d->lockCam && d->center == 0 && d->chan == 0 && !d->mvtgt && !d->dynmode && !d->lockrot && d->sdelay == 0) {
                gdtrig::TapMove mv; mv.tapUid = tp.uid; mv.dx = d->ox; mv.dy = d->oy; mv.dur = d->dur; mv.kind = d->ease; mv.rate = d->erate;
                if (m != S.members.end()) for (size_t j : m->second) mv.uids.push_back(S.objs[j].uid);
                f.moves.push_back(std::move(mv));
            } else if (d->id == 1049 && d->spawn && !d->touch && d->sdelay == 0) {
                toggles.insert(d->uid);
                if (m != S.members.end()) for (size_t j : m->second) (d->togon == 1 ? f.onUids : f.offUids).push_back(S.objs[j].uid);
            } else return no("the Count's group holds trigger " + std::to_string(d->uid) + " (id " + std::to_string(d->id) + ")");
        }
        std::unordered_set<int> switched(f.onUids.begin(), f.onUids.end()); switched.insert(f.offUids.begin(), f.offUids.end());
        for (const auto& kv : S.members) { bool holds = false; for (size_t j : kv.second) if (switched.count(S.objs[j].uid)) { holds = true; break; }
            if (!holds) continue;

            static const std::set<int> keeps = {901, 1346, 1347, 2067, 1814, 1935, 899, 1006, 1007, 915, 1520, 1612, 1613, 1268};
            for (const auto& td : tdOf) { const gdtrig::TrigDef& o = *td.second; if (o.target == kv.first && !toggles.count(o.uid) && !keeps.count(o.id) && !(o.id == 1049 && !o.spawn && !o.touch && o.cx < tp.cx)) return no("trigger " + std::to_string(o.uid) + " (id " + std::to_string(o.id) + ") may also switch a toggled object"); } }
        tp.countForm = true;
        std::printf("trigshadowlive:   Tap %d: Count form -- Count %d (item count %d): %zu Move(s), %zu object(s) switched on, %zu off, put on each state from its own count and age\n", tp.uid, count->uid, capCount, f.moves.size(), f.onUids.size(), f.offUids.size());
        gdtrig::g_countForms.push_back(std::move(f));
    }
    void ensure() {
        if (built) return;
        struct BuildTimer { TrigLive* s; std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now(); ~BuildTimer() { s->callBuildMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); ++s->callBuilds; } } buildTimer{this};
        tapFedKeep = false;
        if (levelChanged) {
            std::printf("trigshadowlive: the level data changed (%s): the shadow is built again\n", dir.c_str());
            const bool keepAnn = dp::g_tslKeepLayers && tslRebuild;
            const GroupIn sgin = gin; const auto sann = annIn;
            const bool kl = keepAnn && keepLayers;
            const auto sprev = prev; const auto scur = cur; const auto sOwnPrev = evOwnPrev; const auto sOwnCur = evOwnCur; const long long sLastT = lastT, sJumps = layerJumps;
            resetLevel();
            if (keepAnn) { gin = sgin; annIn = sann; }
            if (kl) { prev = sprev; cur = scur; evOwnPrev = sOwnPrev; evOwnCur = sOwnCur; lastT = sLastT; layerJumps = sJumps; ++keptLayerRebuilds; }
            levelChanged = false; tslRebuild = false;
        }
        built = true;
        if (g_e9cOn) { g_e9cGroupWhy.clear(); g_e9cUnrunIds.clear(); }
        builtSig = dataSig();
        gdtrig::TrigLoadOpts lo;
        lo.ref = dir;
        lo.extDir = ext;
        lo.collision = gdtrig::g_collEvent;
        lo.areaEOut = true;
        lo.areaXy0 = dp::g_shadowAreaXy0;
        lo.follow = dp::g_shadowFollowTrig;
        lo.pickTok = dp::g_pickupTok && events;
        { std::ifstream f(dir + "/areatargets.txt"); if (f) lo.areaTargetsFile = dir + "/areatargets.txt"; else if (!ext.empty()) { std::ifstream g(ext + "/areatargets.txt"); if (g) lo.areaTargetsFile = ext + "/areatargets.txt"; } }
        { const std::string sd = (ext.empty() ? dir : ext) + "/stopdump.txt"; std::ifstream f(sd); if (f) lo.stopDumpFile = sd; }

        bool multiOpt = false;
        {
            size_t p = 0;
            while (p <= optList.size()) {
                size_t q = optList.find(',', p); if (q == std::string::npos) q = optList.size();
                const std::string o = optList.substr(p, q - p); p = q + 1;
                if (o == "remap") lo.remapChain = true;
                else if (o == "editwide") lo.areaEditWide = true;
                else if (o == "angle") lo.areaAngle = true;
                else if (o == "radial") lo.areaRadial = true;
                else if (o == "areascale") lo.areaScale = true;
                else if (o == "items") lo.items = true;
                else if (o == "settings") lo.settingsInert = true;
                else if (o == "camlock") lo.camLock = true;
                else if (o == "screen") lo.screenAreas = true;
                else if (o.compare(0, 9, "cammodel=") == 0) { camModelOn = camModel.load(o.substr(9)); if (!camModelOn) std::printf("trigshadowlive: cammodel: cannot read %s\n", o.substr(9).c_str()); }
                else if (o == "cam") { lo.screenAreas = true; loadCam(); }
                else if (o == "multi") multiOpt = true;
                else if (o == "random") lo.random = true;
                else if (o == "randompin") { lo.random = true; lo.randomPin = true; }
                else if (o.compare(0, 6, "scale=") == 0) { lo.scaleTrig = true; lo.levelString = o.substr(6); }
                else if (o == "all") { lo.remapChain = lo.areaEditWide = lo.areaAngle = lo.areaRadial = lo.areaScale = lo.items = true; multiOpt = true; }
            }
        }
        if (dp::g_shadowRandom) lo.random = lo.randomPin = true;
        lo.particleNoDraw = dp::g_shadowParticleNoDraw;
        auto S = std::make_shared<gdtrig::TrigShadow>();
        const std::vector<gdtrig::TrigTracked> none;
        gdtrig::TrigLoadResult lr;
        bool slcHit = false, slcOn = false;
        {
            const std::string slcKey = dp::g_shadowLoadCache ? loadCacheKey(lo) : std::string();
            slcOn = !slcKey.empty();
            if (!slcKey.empty() && slc.S && slc.key == slcKey) {
                S = std::make_shared<gdtrig::TrigShadow>(*slc.S);
                lr = slc.R;
                for (const auto& kv : slc.areaDelta) gdtrig::g_areaWhy[kv.first] = kv.second;
                ++slc.hits; ++callHits; slcHit = true;
                std::printf("trigshadowlive: shadowloadcache: the loader's result is reused (key %s, %lld hit(s), %lld load(s))\n", slcKey.c_str(), slc.hits, slc.misses);
            } else {
                const std::map<int, std::string> whyBefore = gdtrig::g_areaWhy;
                lr = gdtrig::loadTrigShadow(*S, lo, none);
                if (!slcKey.empty()) {
                    slc.key = slcKey; slc.S = std::make_shared<const gdtrig::TrigShadow>(*S); slc.R = lr; slc.areaDelta.clear(); ++slc.misses; slc.osxValid = slc.objValid = false;
                    for (const auto& kv : gdtrig::g_areaWhy) { const auto b = whyBefore.find(kv.first); if (b == whyBefore.end() || b->second != kv.second) slc.areaDelta[kv.first] = kv.second; }
                } else { slc.S.reset(); slc.key.clear(); }
            }
        }
        {
            osx0Have_ = false; osx0_.clear(); osy0_.clear(); osx0Scaled_ = 0; gdev::g_objrectsStartScale = false;
            const bool osxReuse = slcHit && slc.osxValid;
            if (osxReuse) {
                osx0Have_ = slc.osxHave; osx0_ = slc.osx0; osy0_ = slc.osy0; osx0Scaled_ = slc.osxScaled; gdev::g_objrectsStartScale = slc.osxStart;
                if (osx0Scaled_) std::printf("osx0: the call's objrects holds %lld of %zu objects at a scale other than the level string's\n", osx0Scaled_, osx0_.size());
            }
            std::ifstream of; std::string ol;
            if (!osxReuse) of.open(dir + "/objrects.txt");
            if (!osxReuse && of && std::getline(of, ol)) {
                std::vector<std::string> hd; { size_t p = 0; while (p <= ol.size()) { size_t q = ol.find(',', p); if (q == std::string::npos) q = ol.size(); hd.push_back(ol.substr(p, q - p)); p = q + 1; } }
                auto col = [&](const char* n) { for (size_t i = 0; i < hd.size(); ++i) if (hd[i] == n) return (int)i; return -1; };
                const int cU = col("uid"), cSx = col("scx"), cSy = col("scy"), cS0x = col("sscx"), cS0y = col("sscy");
                if (cU >= 0 && cSx >= 0 && cSy >= 0 && cS0x >= 0 && cS0y >= 0) {
                    const size_t n = S->objs.size();
                    osx0_.assign(n, 1.f); osy0_.assign(n, 1.f);
                    const int need = std::max({cU, cSx, cSy, cS0x, cS0y});
                    while (std::getline(of, ol)) {
                        std::vector<std::string> f; size_t p = 0; while (p <= ol.size()) { size_t q = ol.find(',', p); if (q == std::string::npos) q = ol.size(); f.push_back(ol.substr(p, q - p)); p = q + 1; }
                        if ((int)f.size() <= need) continue;
                        const auto it = S->byUid.find(std::atoi(f[(size_t)cU].c_str()));
                        if (it == S->byUid.end() || (size_t)it->second >= n) continue;
                        const double a = std::atof(f[(size_t)cSx].c_str()), a0 = std::atof(f[(size_t)cS0x].c_str()), b = std::atof(f[(size_t)cSy].c_str()), b0 = std::atof(f[(size_t)cS0y].c_str());
                        const double rx = a0 != 0.0 ? a / a0 : 1.0, ry = b0 != 0.0 ? b / b0 : 1.0;
                        if (rx > 0.0 && std::isfinite(rx)) osx0_[(size_t)it->second] = (float)rx;
                        if (ry > 0.0 && std::isfinite(ry)) osy0_[(size_t)it->second] = (float)ry;
                        if (std::fabs(rx - 1.0) > 1e-6 || std::fabs(ry - 1.0) > 1e-6) ++osx0Scaled_;
                    }
                    osx0Have_ = true;
                    gdev::g_objrectsStartScale = true;
                    if (osx0Scaled_) std::printf("osx0: the call's objrects holds %lld of %zu objects at a scale other than the level string's\n", osx0Scaled_, n);
                }
            }
            if (slcOn && !osxReuse) { slc.osxValid = true; slc.osxHave = osx0Have_; slc.osx0 = osx0_; slc.osy0 = osy0_; slc.osxScaled = osx0Scaled_; slc.osxStart = gdev::g_objrectsStartScale; }
        }
        if (multiOpt) {
            std::ifstream mf((ext.empty() ? dir : ext) + "/multi.txt");
            std::string ml; std::getline(mf, ml);
            std::unordered_map<int, bool> mm;
            while (std::getline(mf, ml)) { const size_t c = ml.find(','); if (c != std::string::npos && c + 1 < ml.size()) mm[std::atoi(ml.substr(0, c).c_str())] = ml[c + 1] != '0'; }
            if (!mm.empty()) S->setMultiMap(mm);
        }
        if (events) { S->setTouchEvents({}); S->setRecordComplete(true); }
        if (gdev::evAnyListened()) S->setEventsFed();
        {

            std::map<int, const gdtrig::TrigDef*> tdOf;
            for (const gdtrig::TrigDef& d : S->triggers()) tdOf[d.uid] = &d;
            std::set<int> chainTaps, narrowTaps;
            std::vector<gdtrig::TapMove> narrowMoves;
            std::vector<gdev::TapNearBox> nearIv;
            double pastBase[8]; for (double& p : pastBase) p = std::numeric_limits<double>::infinity();
            std::unordered_map<int, ObjSz> objSize;
            bool hasTeleport = false;
            const bool objReuse = slcHit && slc.objValid;
            std::vector<int> solidNew;
            if (objReuse) { objSize = slc.objSize; hasTeleport = slc.hasTeleport; for (int su : slc.solid) evcSolid.insert(su); }
            if (!objReuse) {
                std::ifstream of(dir + "/objrects.txt"); std::string ol;
                if (of && std::getline(of, ol)) {
                    std::vector<std::string> hd; { size_t p = 0; while (p <= ol.size()) { size_t q = ol.find(',', p); if (q == std::string::npos) q = ol.size(); hd.push_back(ol.substr(p, q - p)); p = q + 1; } }
                    auto col = [&](const char* n) { for (size_t i = 0; i < hd.size(); ++i) if (hd[i] == n) return (int)i; return -1; };
                    const int cT = col("type"), cW = col("w"), cH = col("h"), cU = col("uid"), cR = col("radius"), cX = col("cx"), cTx = col("tpex"), cI = col("id");
                    const int cN = col("notouch");
                    if (cT >= 0 && cW >= 0 && cH >= 0 && cU >= 0) while (std::getline(of, ol)) {
                        std::vector<std::string> f; size_t p = 0; while (p <= ol.size()) { size_t q = ol.find(',', p); if (q == std::string::npos) q = ol.size(); f.push_back(ol.substr(p, q - p)); p = q + 1; }
                        if ((int)f.size() <= std::max({cT, cW, cH, cU})) continue;
                        if (cX >= 0 && cTx >= 0 && cI >= 0 && (int)f.size() > std::max({cX, cTx, cI}) && std::atoi(f[cI].c_str()) != 747 && std::atof(f[cTx].c_str()) != 0.0 && std::atof(f[cTx].c_str()) < std::atof(f[cX].c_str()) - std::atof(f[cW].c_str())) hasTeleport = true;
                        objSize[std::atoi(f[cU].c_str())] = {std::atoi(f[cT].c_str()), std::atof(f[cW].c_str()), std::atof(f[cH].c_str()), cR >= 0 && (int)f.size() > cR ? std::atof(f[cR].c_str()) : 0.0};
                        if (gdev::g_evCanonCheck) { const int ty = std::atoi(f[cT].c_str()); if (ty != 7 && ty != 20 && !(cN >= 0 && (int)f.size() > cN && std::atoi(f[cN].c_str()) != 0)) { const int su = std::atoi(f[cU].c_str()); evcSolid.insert(su); solidNew.push_back(su); } }
                    }
                }
                if (slcOn) { slc.objValid = true; slc.objSize = objSize; slc.hasTeleport = hasTeleport; slc.solid = solidNew; }
            }
            gdev::g_levelMayGoBack = hasTeleport || objSize.empty();
            for (const gdtrig::TrigDef& t : S->triggers()) if (t.id == 1917 || t.id == 2900) { gdev::g_levelMayGoBack = true; break; }
            levelMayGoBackKeep = gdev::g_levelMayGoBack;
            long long spanMax = 0;
            std::string spanNote;
            bool tooLong = false;
            int slots = 0;
            for (gdtrig::TogTap& tp : gdtrig::g_togTable.taps) {
                tp.chain = false; tp.slot = -1; tp.cap = 255; tp.countForm = false;
                const auto m = S->members.find(tp.target);
                if (m == S->members.end()) continue;
                for (size_t i : m->second) if (tdOf.count(S->objs[i].uid)) { tp.chain = true; break; }
                if (!tp.chain) continue;

                std::set<int> seenG, items;
                std::vector<std::pair<int, long long>> work{{tp.target, 0}};
                bool perPress = false;
                std::vector<gdtrig::TapMove> mvs; bool narrowBad = false;
                std::vector<std::pair<size_t, double>> reachJ;
                std::set<int> ownMoves;
                long long spanA = 0, spanB = 0;
                int capCount = 1;
                auto walk = [&](bool counts) {
                    while (!work.empty()) {
                        const auto [g, acc] = work.back();
                        work.pop_back();
                        if (!seenG.insert(g).second) continue;
                        const auto mm = S->members.find(g);
                        if (mm == S->members.end()) continue;
                        for (size_t oi : mm->second) {
                            const auto it = tdOf.find(S->objs[oi].uid);
                            if (it == tdOf.end()) continue;
                            const gdtrig::TrigDef& d = *it->second;

                            if (d.id == 901) {
                                if (!counts && d.spawn && !d.touch && !d.lockPlayer && !d.lockCam && d.center == 0 && d.chan == 0 && !d.mvtgt && !d.dynmode && !d.lockrot) {
                                    gdtrig::TapMove m; m.tapUid = tp.uid; m.dx = d.ox; m.dy = d.oy; m.dur = d.dur; m.kind = d.ease; m.rate = d.erate;
                                    const auto tm2 = S->members.find(d.target);
                                    if (tm2 != S->members.end()) for (size_t j : tm2->second) m.uids.push_back(S->objs[j].uid);
                                    ownMoves.insert(d.uid);
                                    mvs.push_back(std::move(m));
                                } else narrowBad = true;
                            } else if (d.id != 1006 && d.id != 1007 && d.id != 899 && d.id != 1817 && d.id != 1611 && d.id != 1811 && !(counts && d.id == 1049)) narrowBad = true;
                            const double delayMax = d.srange != 0.f ? std::max(0.0, d.sdelay + std::fabs(d.srange)) : d.sdelay;
                            { long long& sp = counts ? spanB : spanA; sp = std::max(sp, acc + (long long)std::ceil((d.dur + delayMax) * kTicksPerSecond)); }
                            if (d.id != 1268 && d.id != 1817 && d.id != 1611 && d.id != 1811 && d.id != 1616 && d.id != 899 && d.id != 1006 && d.id != 1007) {
                                const auto tm = S->members.find(d.target);
                                if (tm != S->members.end()) for (size_t j : tm->second) {

                                    double reach = 30.0;
                                    const auto sz = objSize.find(S->objs[j].uid);
                                    if (sz != objSize.end()) { if (sz->second.type == 7 || sz->second.type == 20) continue; reach = (sz->second.radius > 0 ? sz->second.radius : 0.5 * std::max(sz->second.w, sz->second.h)) + kCubeHalf; }
                                    const double x = S->objs[j].x, y = S->objs[j].y, wx = std::fabs(d.ox), wy = std::fabs(d.oy);
                                    nearIv.push_back({x - wx - reach, x + wx + reach, y - wy - reach, y + wy + reach});
                                    reachJ.emplace_back(j, reach);
                                }
                            }
                            if (d.id == 1268) work.push_back({d.target, acc + (long long)std::ceil(delayMax * kTicksPerSecond)});
                            else if (d.id == 1817) items.insert(d.pkItem);
                            else if (d.id == 1611 || d.id == 1811 || d.id == 1049 || d.id == 1616) {}
                            else if (!counts) perPress = true;
                        }
                    }
                };
                walk(false);
                for (bool grew = true; grew;) {
                    grew = false;
                    for (const auto& kv : tdOf) {
                        const gdtrig::TrigDef& c = *kv.second;
                        if ((c.id != 1611 && c.id != 1811) || !items.count(c.cntItem)) continue;
                        capCount = std::max(capCount, c.cntCount);
                        const size_t before = seenG.size();
                        work.push_back({c.target, 0});
                        walk(true);
                        grew = grew || seenG.size() != before;
                    }
                }
                tp.perPress = perPress;
                tp.cap = perPress ? 255 : std::max(1, std::min(255, capCount));
                tp.sat = (int)std::min<long long>(255, (perPress ? 0 : spanB) + gdev::kTapLag);
                if (perPress) { spanMax = std::max(spanMax, std::max(spanA, spanB)); tooLong = tooLong || spanB + gdev::kTapLag > 31 || spanA + gdev::kTapLag > 31; }
                else tooLong = tooLong || spanB + gdev::kTapLag > 255;
                spanNote += " [Tap " + std::to_string(tp.uid) + ": " + (perPress ? "per-press effects, span " + std::to_string(spanA) + " steps, then Counts " + std::to_string(spanB) : "counts only, what the Counts start runs " + std::to_string(spanB) + " steps") + ", cap " + std::to_string(tp.cap) + "]";
                if (slots < 8) tp.slot = slots;
                ++slots;
                tp.narrow = perPress && !narrowBad && !mvs.empty();
                if (tp.narrow) {
                    for (gdtrig::TapMove& m : mvs) narrowMoves.push_back(std::move(m)); narrowTaps.insert(tp.uid);

                    std::unordered_set<size_t> js; for (const auto& r : reachJ) js.insert(r.first);
                    std::set<int> gs;
                    for (const auto& kv : S->members) for (size_t j : kv.second) if (js.count(j)) { gs.insert(kv.first); break; }
                    double up = 0.0; bool open = hasTeleport; std::string openWhy = hasTeleport ? "a teleport portal whose exit is behind it" : "";
                    for (const gdtrig::TrigDef& t : S->triggers()) if (t.id == 1917 || t.id == 2900) { open = true; openWhy = "trigger " + std::to_string(t.uid) + " (id " + std::to_string(t.id) + ") can turn the player round"; break; }
                    for (const gdtrig::TrigDef& t : S->triggers()) {
                        if (!gs.count(t.target)) continue;
                        if (t.id == 1346 || t.id == 1347 || t.id == 2067 || t.id == 1814 || t.id == 1935 || t.id == 2066) { open = true; openWhy = "trigger " + std::to_string(t.uid) + " (id " + std::to_string(t.id) + ") moves a member by a rule this does not follow"; break; }
                        if (t.id != 901) continue;
                        const bool plain = !t.touch && !t.lockPlayer && !t.lockCam && t.center == 0 && t.chan == 0 && !t.mvtgt && !t.dynmode && !t.lockrot;
                        if (!plain) { open = true; openWhy = "Move " + std::to_string(t.uid) + " on a member group is not plain"; break; }

                        double lo = 0.0, hi = 0.0;
                        for (int k = 0; k <= 256; ++k) { const double e = (double)gdtrig::eased((float)k / 256.0f, t.ease, (float)t.erate); lo = std::min(lo, e); hi = std::max(hi, e); }
                        const double toward = std::max({0.0, (double)t.ox * lo, (double)t.ox * hi});
                        if (ownMoves.count(t.uid)) up += toward * (double)tp.cap;
                        else if (t.spawn) { open = true; openWhy = "Move " + std::to_string(t.uid) + " on a member group is spawned by something else"; break; }
                        else up += toward;
                    }
                    if (open) std::printf("trigshadowlive:   Tap slot %d: its count stays in the key (the bound is open: %s)\n", tp.slot, openWhy.c_str());
                    if (!open && !reachJ.empty() && tp.slot >= 0) {
                        double hi = -1e300; for (const auto& r : reachJ) hi = std::max(hi, (double)S->objs[r.first].x + r.second);
                        pastBase[tp.slot] = hi + up;
                    }
                }
                else chainTaps.insert(tp.uid);
                if (dp::g_tapNarrowGate && tp.narrow) {
                    std::set<int> seen;
                    std::vector<std::pair<int, bool>> todo;
                    for (const auto& kv : tdOf) if (kv.second->id == 1611 && items.count(kv.second->cntItem)) todo.push_back({kv.second->target, true});
                    while (!todo.empty()) {
                        const auto [g, switched] = todo.back();
                        todo.pop_back();
                        if (!seen.insert(g * 2 + (switched ? 1 : 0)).second) continue;
                        const auto mm = S->members.find(g);
                        if (mm == S->members.end()) continue;
                        for (size_t oi : mm->second) {
                            const auto it = tdOf.find(S->objs[oi].uid);
                            if (it == tdOf.end()) { if (switched) narrowGate.insert(S->objs[oi].uid); }
                            else if (it->second->id == 1049) todo.push_back({it->second->target, true});
                            else if (it->second->id == 1268) todo.push_back({it->second->target, false});
                        }
                    }
                }
                if (dp::gdev::g_tapCountForm && !perPress && tp.slot >= 0) countFormTry(tp, *S, tdOf, capCount);
            }
            const long long win = spanMax + gdev::kTapLag;

            if (!chainTaps.empty() && (slots > 8 || tooLong)) {
                std::printf("trigshadowlive: %zu Tap(s) (1595) hold a trigger in their group but the shadow does not run them: %s;%s\n", chainTaps.size(), slots > 8 ? "more than 8 chain Taps (State::tapN)" : "an effect runs longer than the key's window (31 steps per press, 255 after a count: State::tapWin / tapAge)", spanNote.c_str());
                for (gdtrig::TogTap& tp : gdtrig::g_togTable.taps) { tp.chain = false; tp.slot = -1; tp.narrow = false; tp.countForm = false; }
                chainTaps.clear(); narrowTaps.clear(); narrowMoves.clear(); gdtrig::g_countForms.clear(); narrowGate.clear();
            }
            if (!narrowGate.empty()) std::printf("trigshadowlive: --tapnarrowgate: %zu object(s) a Count fed by a narrow Tap switches take no on / off from the shadow\n", narrowGate.size());
            if (!chainTaps.empty() || !narrowTaps.empty()) {
                {
                    std::set<int> fedTaps = chainTaps; fedTaps.insert(narrowTaps.begin(), narrowTaps.end());
                    if (!fedTaps.empty()) S->setGroupToggleFed(fedTaps);
                }
                gdev::g_tapFed = true;
                tapMovesKeep = narrowMoves; gdtrig::g_tapMoves = narrowMoves;
                gdev::g_tapWinTicks = (int)win; gdev::g_tapWinMask = win >= 32 ? 0xffffffffu : ((1u << win) - 1u);
                gdev::g_tapNear = nearIv; tapNearKeep = nearIv;
                for (int i = 0; i < 8; ++i) { gdev::g_tapPastX[i] = pastBase[i] + (std::isinf(pastBase[i]) ? 0.0 : (double)win * gdev::kMaxStepPx()); tapPastKeep[i] = gdev::g_tapPastX[i]; }
                for (int i = 0; i < 8; ++i) if (!std::isinf(gdev::g_tapPastX[i])) std::printf("trigshadowlive:   Tap slot %d: its count leaves the key past x %.1f (the farthest an object it moves can reach, + the player's travel in the effect window)\n", i, gdev::g_tapPastX[i]);
                gdev::g_tapNearPx = tapNearPxKeep = (double)win * gdev::kMaxStepPx(); gdev::g_tapNearPy = tapNearPyKeep = (double)win * gdev::kMaxVyStepPx;
                tapFedKeep = true; tapWinTicksKeep = gdev::g_tapWinTicks; tapWinMaskKeep = gdev::g_tapWinMask;
                tapKeep.clear(); for (const gdtrig::TogTap& tp : gdtrig::g_togTable.taps) tapKeep.push_back({tp.uid, tp.chain, tp.perPress, tp.slot, tp.cap, tp.sat, tp.narrow, tp.countForm});
                countFormsKeep = gdtrig::g_countForms;
                std::printf("trigshadowlive: %zu of the level's %zu Tap(s) (1595) hold a trigger in their group: the shadow runs those chains from the presses the states raise (State::evgate); the key sees them as a count per Tap and the last %lld steps (State::tapN / tapWin)\n", chainTaps.size(), gdtrig::g_togTable.taps.size(), win);
                for (const gdtrig::TogTap& tp : gdtrig::g_togTable.taps) if (tp.chain) std::printf("trigshadowlive:   Tap %d (cx %.0f, stop %s) group %d: slot %d, counted up to %d%s\n", tp.uid, tp.cx, tp.stopCx < 1e299 ? std::to_string((long long)tp.stopCx).c_str() : "none", tp.target, tp.slot, tp.cap, tp.narrow ? " (narrow: its plain Move is applied in the pass from the presses counted, no chain in the timeline)" : "");
            }
        }
        if (events) {
            std::map<int, int> tb;
            for (const TouchTrig& b : g_touch) if (b.id == 1594 && !b.spawnRing) tb[b.uid] = b.offSwitch ? 0 : (b.activator ? 1 : 2);

            for (const gdtrig::TrigDef& d : S->triggers()) if (d.id == 1594 && d.touch && !tb.count(d.uid)) tb[d.uid] = 2;
            if (!tb.empty()) { S->setToggleBoxes(tb); std::printf("trigshadowlive: %zu touch Toggle Block(s) (1594) run in the shadow\n", tb.size()); }
            orbTokKeep.clear(); for (const auto& kv : tb) orbTokKeep.push_back(kv.first);
            gdev::g_orbTokUids = orbTokKeep;
        }
        S->supplyCentre = dp::g_supplyCentre;
        S->timeCover = dp::g_shadowTimeCover;
        S->finish();
        if (events) {
            if (dp::g_pickupTok) {
                std::set<int> pk;
                for (const gdtrig::TrigDef& d : S->triggers()) if (d.id == 1817 && d.touch && !d.spawn && lr.pickRun.count(d.uid)) pk.insert(d.uid);
                pickTokKeep.assign(pk.begin(), pk.end());
                gdev::g_pickTokUids = pickTokKeep;
                std::printf("trigshadowlive: pickuptok: %zu touch Pickup(s) (1817) told to the shadow when the body meets them\n", pickTokKeep.size());
            }
            gdev::rootTokMerge();
        }
        camWatch(*S, dir);
        if (dp::g_shadowTimeCover) { std::printf("shadowtimecover: %zu unrun trigger(s) cover their objects until they are seen to fire:", S->lateCount()); for (const gdtrig::TrigDef& t : S->triggers()) if (S->lateTrig_.count(t.uid)) std::printf(" %d:%d@%.0f%s", t.uid, t.id, t.cx, t.spawn ? "s" : ""); std::printf("\n"); }
        if (S->eventsFed()) {
            size_t nEv = 0, nRun = 0;
            for (const gdtrig::TrigDef& t : S->triggers()) if (t.id == 3604) { ++nEv; if (S->modelled(t.uid)) ++nRun; }
            std::printf("trigshadowlive: %zu Event trigger(s) (3604) in the dump, %zu run (the game events are handed over: State::evgate)\n", nRun ? nEv : nEv, nRun);
            if (dp::g_groupCensus || gdev::g_evOrderKey) {
                evTicks.clear(); size_t nFix = 0;
                std::unordered_map<int, int> objId; { std::ifstream f(dir + "/objrects.txt"); std::string line; std::getline(f, line); const auto head = gdtrig::tsSplit(gdtrig::tsTrim(line), ','); size_t ci = 0, cu = 0; for (size_t i = 0; i < head.size(); ++i) { if (head[i] == "id") ci = i; if (head[i] == "uid") cu = i; } while (std::getline(f, line)) { const auto c = gdtrig::tsSplit(gdtrig::tsTrim(line), ','); if (c.size() > std::max(ci, cu)) objId[std::atoi(c[cu].c_str())] = std::atoi(c[ci].c_str()); } }
                for (const auto& kv : S->evTickTable(objId)) { const long long w = kv.second.fixed ? (long long)std::llround(kv.second.window * kTicksPerSecond) : -1; evTicks[kv.first] = w; nFix += kv.second.fixed; if (dp::g_groupCensus) std::printf("evtick: event %d: %s, window %.3f s%s%d (uid %d)\n", kv.first, kv.second.fixed ? "tick-free after its window" : "tick kept", kv.second.window, kv.second.fixed ? " " : " because of id ", kv.second.why, kv.second.whyUid); }
                std::printf("evtick: %zu of %zu listened event(s) tick-free after their window\n", nFix, evTicks.size());
            }
        }
        if (!tableFile.empty()) writeTable(*S);
        if (events) {
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) boxUid.push_back(g_touch[b].uid);
        }
        objCount = S->objs.size();
        for (size_t i = 0; i < S->objs.size(); ++i) if (S->coveredObject(i)) ++covered;
        trigCount = S->triggers().size();
        for (const gdtrig::TrigDef& d : S->triggers()) if (S->modelled(d.uid)) ++trigRun;
        collIdsKeep.clear(); collRectsKeep.clear();
        if (gdtrig::g_collEvent) {
            size_t nT = 0;
            for (const gdtrig::TrigDef& d : S->triggers()) {
                if (d.id != 1815 || !d.collPlayer || !S->modelled(d.uid)) continue;
                ++nT;
                if (std::find(collIdsKeep.begin(), collIdsKeep.end(), d.collB) == collIdsKeep.end() && (int)collIdsKeep.size() < gdev::kCollSlots) collIdsKeep.push_back(d.collB);
            }
            for (size_t sl = 0; sl < collIdsKeep.size(); ++sl) for (const auto& b : S->collBlocks) if (b.blockId == collIdsKeep[sl]) collRectsKeep.push_back({(int)sl, b.uid, b.w, b.h});
            if (!collIdsKeep.empty()) { gdev::g_collFed = true; gdev::g_collIds = collIdsKeep; gdev::g_collRects = collRectsKeep; gdev::g_collLook = &TrigLive::collLook; }
            std::printf("trigshadowlive: --collevent: %zu P1 Collision trigger(s) run, %zu block ID(s), %zu block(s)%s\n", nT, collIdsKeep.size(), collRectsKeep.size(),
                        supplyAll || !supplyGroups.empty() ? "" : " (no group is supplied: the states cannot look)");
        }
        init = S->objs;
        if (dp::g_hazRandomUnknown) {
            dp::g_hazRandomUids.clear();
            for (int u : S->randomOffUids()) dp::g_hazRandomUids.insert(u);
            std::printf("hazrandomunknown: %zu object(s) in a group a Toggle off behind a Random the shadow does not run may switch off (not hit past the recording's end)\n", dp::g_hazRandomUids.size());
        }
        if (dp::g_tapMoverOn) {
            dp::g_tapRandomUids.clear();
            for (int u : S->randomOffUids()) dp::g_tapRandomUids.insert(u);
            std::printf("tapmoveron: %zu object(s) in a group a Toggle off behind a Random may switch off (left as the recording has them)\n", dp::g_tapRandomUids.size());
        }
        base = S;
        crossBuilt = false;
        on = true;
        if (supplyDeco) buildDecoInert(*S, dir);
        if (supplyAll) {
            size_t cand = 0;
            for (int g : S->moverTargetGroups()) if (S->members.count(g) && supplyGroups.insert(g).second) ++cand;
            std::printf("trigsupply: --trigsupply-all: %zu candidate group(s) (targets of the Moves / Rotates / Scales the shadow runs), %zu with the ones named\n", cand, supplyGroups.size());
        }

        for (auto gi = supplyGroups.begin(); gi != supplyGroups.end();) {
            const auto mi = S->members.find(*gi);
            size_t nCov = 0;
            size_t nDeco = 0;
            if (mi != S->members.end()) for (size_t i : mi->second) { if (S->coveredObject(i)) ++nCov; else if (supplyDeco && decoInert.count(S->objs[i].uid)) { ++nCov; ++nDeco; } }
            if (nDeco) decoCounted += (long long)nDeco;
            if (mi != S->members.end() && nCov != mi->second.size()) {
                int shown = 0;
                for (size_t i : mi->second) if (!S->coveredObject(i) && !(supplyDeco && decoInert.count(S->objs[i].uid)) && shown++ < 6) { std::printf("trigsupply:   group %d member uid %d is not covered (its groups:", *gi, S->objs[i].uid); for (int g2 : S->objs[i].groups) std::printf(" %d", g2); std::printf("; why: %s)\n", S->whyUncovered(i).c_str()); }
            }
            if (mi != S->members.end() && nCov > 0 && nCov != mi->second.size()) {
                int via = 0;
                if (S->partialSupplyOk(*gi, &via)) {
                    std::printf("trigsupply: group %d is supplied for its %zu covered members of %zu ; the others stay on the recording\n", *gi, nCov, mi->second.size());
                    partialGroups.insert(*gi);
                } else std::printf("trigsupply: group %d is not supplied partly: its group %d is read as a whole by a trigger the shadow runs\n", *gi, via);
                if (!partialGroups.count(*gi)) { e9cWhy(*gi, "partial-notok"); gi = supplyGroups.erase(gi); continue; }
            } else
            if (mi == S->members.end() || mi->second.empty() || nCov != mi->second.size()) {
                std::printf("trigsupply: group %d is NOT supplied: %zu of %zu members covered by the shadow (a group is supplied whole or not at all)\n", *gi, nCov, mi == S->members.end() ? (size_t)0 : mi->second.size());
                e9cWhy(*gi, "uncovered-whole"); gi = supplyGroups.erase(gi);
                continue;
            }
            { int tu = 0, mu = 0;
              if (S->groupTouchBoxMoved(*gi, &tu, &mu)) {
                  std::printf("trigsupply: group %d is NOT supplied: a touch trigger %d acts on it and its box is moved by Move %d\n", *gi, tu, mu);
                  e9cWhy(*gi, "touchbox"); gi = supplyGroups.erase(gi);
                  continue;
              } }
            int bVia = 0;
            if (supplyAll && S->groupReadsPlayerLockY(*gi, &bVia)) {
                std::printf("trigsupply: group %d is NOT supplied: a Move locked to the player's Y acts on its group %d (--trigsupply-all)\n", *gi, bVia);
                e9cWhy(*gi, "ylock"); gi = supplyGroups.erase(gi);
                continue;
            }
            const int bnd = supplyBoundary(*S, *gi, supplyNoLock, supplyCam, &bVia);
            if (bnd == 4 && !(camModelOn || !camTrace.empty())) {
                std::printf("trigsupply: group %d is NOT supplied: a Move locked to the camera X acts on its group %d and there is no camera (--trigshadowopts cammodel=LEVEL)\n", *gi, bVia);
                e9cWhy(*gi, "camx-nocam"); gi = supplyGroups.erase(gi);
                continue;
            }
            if (bnd == 3) for (size_t i : mi->second) xlockUids.insert(S->objs[i].uid);
            if (bnd == 4 || (bnd == 3 && !dp::g_xlockCover)) for (size_t i : mi->second) camBoundUids.insert(S->objs[i].uid);
            if (dp::g_camBoundCover && S->groupReadsCamY(*gi)) for (size_t i : mi->second) camYBoundUids.insert(S->objs[i].uid);
            if (bnd == 4) std::printf("trigsupply: group %d is supplied although a camera X reader (a Move locked to the camera X, a screen Area Move along x) acts on its group %d (--trigsupplycam): its value follows the camera model; a timeline whose camera was uncertain keeps the model's placement\n", *gi, bVia);
            if (bnd == 1) {
                std::printf("trigsupply: group %d is NOT supplied: a trigger that reads the camera (a screen Area / a camera-locked Move) acts on its group %d\n", *gi, bVia);
                e9cWhy(*gi, "camreader"); gi = supplyGroups.erase(gi);
                continue;
            }
            if (bnd == 2) {
                std::printf("trigsupply: group %d is NOT supplied: a Move locked to the player (lockx / locky) acts on its group %d (--trigsupplynolock)\n", *gi, bVia);
                e9cWhy(*gi, "playerlock"); gi = supplyGroups.erase(gi);
                continue;
            }
            if (bnd == 3) std::printf("trigsupply: group %d is supplied although a Move locked to the player (lockx / locky) acts on its group %d: its value follows the group's own x curve (a world-shared value would need the curve in its key)\n", *gi, bVia);
            e9cWhy(*gi, bnd == 3 ? "supplied-xlock" : bnd == 4 ? "supplied-camx" : partialGroups.count(*gi) ? "supplied-partial" : "supplied");
            for (size_t i : mi->second) if (!partialGroups.count(*gi) || S->coveredObject(i) || (supplyDeco && decoInert.count(S->objs[i].uid))) supplyUids.push_back(S->objs[i].uid);
            ++gi;
        }
        supplyGroups0 = supplyGroups;
        finishSupply();
        if (!supplyGroups.empty()) std::printf("trigsupply: %zu group(s), %zu object(s) supplied by the shadow\n", supplyGroups.size(), supplyUids.size());
        if (supplyAll) { std::printf("trigsupply: --trigsupply-all groups:"); for (int g : supplyGroups) std::printf(" %d", g); std::printf("\n"); }
        std::printf("trigshadowlive: %s: objects %zu, covered %zu, triggers %zu, run %zu%s%s (touch boxes %zu)\n", dir.c_str(), objCount, covered, trigCount, trigRun, events ? ", events" : "", replay ? ", replay" : "", boxUid.size());

        if (objCount == 0) {
            const char* msg = "trigshadowlive: ERROR: the shadow holds 0 objects (no objrects.txt, or an empty one, in %s): every supplied group falls back to the model and this run measures nothing of the trigger shadow\n";
            std::printf(msg, dir.c_str());
            std::fprintf(stderr, msg, dir.c_str());
        }
    }

    static uint64_t keyOf(float dx, uint64_t trigWord, int frame, int rev, uint64_t fsig, int xc) {
        auto mix = [](uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; };
        uint32_t d; std::memcpy(&d, &dx, 4);
        uint64_t h = mix(0x1234567ULL, d);
        h = mix(h, trigWord); h = mix(h, (uint64_t)(uint32_t)frame); h = mix(h, (uint64_t)(uint32_t)rev); h = mix(h, fsig); h = mix(h, (uint64_t)(uint32_t)xc);
        return h;
    }

    struct EvAlt { uint64_t evg = 0, world = 0; bool sat = false; uint32_t edges = 0; bool keyDiff = false, heldDiff = false; uint64_t evKey = 0, pk = 0; uint8_t tn[8] = {}, ta[8] = {}; };
    struct SnapObj { int uid; double x, y; };
    struct Pending { uint64_t key; double x; Line* parent; float dx = 0.0f; int frame = 0; bool snap = false; std::vector<SnapObj> objs; uint64_t wk = 0, fs = 0; long long parents = 0; uint64_t parentKey = 0; bool hasParentKey = false; bool parentNamed = false;
                     uint64_t bits = 0; uint32_t btn = 0; uint16_t fb[kTouchBits] = {};
                     uint64_t evg = 0;
                     bool cross = false; uint32_t cross0 = 0, cross1 = 0;
                     double wy = std::nan("");
                     double wx = std::nan("");
                     bool camTouch = false;
                     std::vector<EvAlt> alts = {};
                     std::shared_ptr<gdtrig::TrigShadow> sh; bool stepped = false; CamYGroup camY; dp::gdcam::CamLive live; };
    std::vector<Pending> pend;

    struct Bucket { long long layers = 0, keys = 0, worlds = 0, sigs = 0, parents = 0, maxKeys = 0, maxWorlds = 0, maxSigs = 0; };
    std::map<long long, Bucket> buckets;
    long long wLayers = 0, wKeys = 0, wWorlds = 0, wSigs = 0, wParents = 0, wMaxWorlds = 0, wMaxSigs = 0;
    std::map<long long, long long> worldHist;

    struct View { std::shared_ptr<gdtrig::TrigShadow> cur; gdtrig::CowPages<gdtrig::ObjState> pre; std::shared_ptr<const gdtrig::CowPages<gdtrig::ObjState>> preP; const gdtrig::CowPages<gdtrig::ObjState>& preObjs() const { return preP ? *preP : pre; } std::vector<int> tp, grav; long long pendIdx = -1; };
    long long actPend = -1;
    Pending& pendCur() { return (actPend >= 0 && (size_t)actPend < pend.size()) ? pend[(size_t)actPend] : pend.back(); }
    const Pending& pendCur() const { return (actPend >= 0 && (size_t)actPend < pend.size()) ? pend[(size_t)actPend] : pend.back(); }
    View view() const { View v; v.cur = supCur; { const PpClock c(g_phaseProf ? &g_ppPreCopy[0] : nullptr); if (supPreP) v.preP = supPreP; else v.pre = supPre; } v.tp = tpFires_; v.grav = gravFires_; v.pendIdx = (long long)pend.size() - 1; return v; }
    void activate(const View& v, long long t) { supCur = v.cur; { const PpClock c(g_phaseProf ? &g_ppPreCopy[1] : nullptr); supPreP = v.preP; if (!supPreP) supPre = v.pre; } tpFires_ = v.tp; tpFiresTick_ = t; gravFires_ = v.grav; gravFiresTick_ = t; actPend = v.pendIdx; }
    void parents(long long n) { if (on && !pend.empty()) pendCur().parents = n; }

    std::set<int> supplyGroups;
    bool xcont = false;
    std::map<long long, std::vector<std::pair<float, double>>> seenX;
    long long xcontSteps = 0, xcontReplays = 0;
    long long evRaisedFiled = 0;
    long long evPreGiven = 0, evPreUnknown = 0;
    long long evEnteredGiven = 0;
    long long gapSteps = 0, gapReplays = 0;
    long long supGround = 0;

    bool take = false;
    std::vector<uint64_t> annKeys; long long annT = -1;
    bool layerTake = false;
    long long takeLayers = 0, takeCopyLayers = 0;
    long long parentOwnHistory = 0, parentFallback = 0;

    struct GroupIn { bool cross = false; uint32_t cross0 = 0, cross1 = 0; bool salt = false; bool hasWorld = false; uint64_t world = 0; uint64_t evg = 0; bool camTouch = false; std::vector<EvAlt> alts = {}; bool own = false; uint32_t btn = 0; };
    GroupIn gin;
    static uint64_t crossMix(uint64_t k, uint64_t v) { k ^= v + 0x9e3779b97f4a7c15ULL + (k << 6) + (k >> 2); return k * 0xff51afd7ed558ccdULL; }
    static uint64_t storeKeyOf(uint64_t k, const GroupIn& in) { if (in.camTouch) k = crossMix(k, 0x63746368ULL); if (!in.cross) return k; uint64_t s = crossMix(k, 0x78630000ULL + in.cross1); return in.salt ? crossMix(s, 0x73616c74ULL + in.cross0) : s; }
    static uint64_t lookKeyOf(uint64_t k, const GroupIn& in) { if (in.camTouch) k = crossMix(k, 0x63746368ULL); return in.cross ? crossMix(k, 0x78630000ULL + in.cross0) : k; }
    std::vector<GroupIn> annIn;
    void announce(long long t, const std::vector<uint64_t>& keys, const std::vector<GroupIn>& ins) { if (!on || !take) return; annT = t; annKeys = keys; annIn = ins; }
    long long parentByWorld = 0;
    std::atomic<long long> crossSteps{0}, crossShort{0}, crossOver{0};

    std::vector<double> crossPm; std::vector<uint32_t> crossRun; bool crossBuilt = false;
    void crossBuild() {
        crossBuilt = true; crossPm.clear(); crossRun.assign(1, 0u);
        const std::vector<size_t>* q = base ? base->chanQueue(0) : nullptr;
        if (!q) return;
        double m = -1e300;
        for (size_t n = 0; n < q->size(); ++n) {
            const gdtrig::TrigDef& T = base->triggers()[(*q)[n]];
            m = std::max(m, (double)T.cx); crossPm.push_back(m);
            crossRun.push_back(crossRun.back() + (base->kindRunsNow(T) ? 1u : 0u));
        }
    }
    bool crossOn() { if (!on || !built || !base) return false; if (!crossBuilt) crossBuild(); return crossRun.back() > 0; }
    uint32_t crossCount(double x) const { return crossRun[(size_t)(std::upper_bound(crossPm.begin(), crossPm.end(), x) - crossPm.begin())]; }

    struct SavedLayer { bool have = false; long long t = -1; std::unordered_map<uint64_t, Line> lines; };
    long long savedLayers = 0, restoredLayers = 0;
    void saveLayer(SavedLayer& S, long long t) {
        S = SavedLayer{};
        if (!on || !supplyOn() || lastT != t) return;
        for (auto& kv : cur) kv.second.shared = true;
        S.have = true; S.t = t; S.lines = cur;
        ++savedLayers;
    }
    void restoreLayer(const SavedLayer& S) {
        if (!on || !S.have) return;
        endLayer();
        prev.clear(); cur = S.lines; lastT = S.t;
        stepMemo.clear(); wmLayer.clear(); layerMoved = false; layerTake = false; actPend = -1;
        ++restoredLayers;
    }
    size_t savedBytes(const SavedLayer& S) const {
        return S.lines.size() * (sizeof(Line) + sizeof(gdtrig::TrigShadow) + objCount * sizeof(gdtrig::ObjState));
    }

    int entryJump(long long e) const {
        if (g_xTrack.empty() || g_xTrackW.size() != g_xTrack.size()) return -1;
        const auto it = std::lower_bound(g_xTrack.begin(), g_xTrack.end(), e, [](const std::pair<int, double>& a, long long v) { return (long long)a.first < v; });
        if (it == g_xTrack.end() || (long long)it->first != e || it == g_xTrack.begin()) return -1;
        const size_t k = (size_t)(it - g_xTrack.begin());
        if ((long long)g_xTrack[k - 1].first != e - 1) return -1;
        return (std::fabs(g_xTrackW[k][0] - g_xTrackW[k - 1][0]) >= 30.0 || std::fabs(g_xTrackW[k][1] - g_xTrackW[k - 1][1]) >= 30.0) ? 1 : 0;
    }
    int touchBehindDecision(const gdtrig::TrigShadow& S, int uid) const {
        const gdtrig::TrigDef* t = S.triggerByUid(uid);
        if (!t) return 8;
        if (!g_touchEnteredGiven) return 2;
        if (g_xTrack.empty()) return 3;
        if (!S.modelled(uid)) return 4;
        if (t->id == 1594) {
            if (!g_behindOrb || g_touchSeedArg.empty()) return 5;
            for (const auto& ut : parseTouchPayload(g_touchSeedArg)) if (ut.first == uid) return ut.second > 0 ? 0 : 1;
            return 1;
        }
        if (t->id == 1268) return 9;
        if (t->multi) return 6;
        if (S.touchBoxRidesMover(uid)) return 7;
        const auto et = g_touchEnteredT.find(uid);
        if (et == g_touchEnteredT.end() || et->second <= 0) return 1;
        return entryJump(et->second) < 0 ? 3 : 0;
    }
    long long behindGroups = 0, behindDecidable = 0, behindMovers = 0, behindDecidableMovers = 0, behindTrigs[10] = {};

    bool noteBehind(const gdtrig::TrigShadow& S, int g, double x0) {
        ++behindGroups;
        const auto mi = S.members.find(g);
        const long long nm = mi == S.members.end() ? 0 : (long long)mi->second.size();
        behindMovers += nm;
        const std::vector<int> us = S.touchBehindUids(g, x0);
        bool all = !us.empty();
        for (int u : us) { const int d = touchBehindDecision(S, u); ++behindTrigs[d]; if (d > 1) all = false; }
        if (all) { ++behindDecidable; behindDecidableMovers += nm; }
        return all;
    }
    std::set<int> supplyGroups0;
    bool anchorSeen = false;
    bool singlePath = false;
    bool layerMoved = false;
    long long singleViolations = 0;
    bool supplyNoLock = false;

    static int supplyBoundary(const gdtrig::TrigShadow& S, int g, bool noLock, bool allowCam, int* via) {
        const int cr = S.groupCameraReader(g, via);
        if (cr == 1 || (cr == 2 && !allowCam)) return 1;
        if (S.groupReadsPlayerLock(g, via)) return noLock ? 2 : 3;
        return cr == 2 ? 4 : 0;
    }
    long long supFrame = 0;

    bool supplyWorld = false;
    void stepCoords(int frame, double u, double& X, double& Y) const {
        X = u; Y = 0.0;
        if (!supplyWorld) return;
        switch (frame & 3) { case 0: break; case 1: X = 0.0; Y = -u; break; case 2: X = -u; break; default: X = 0.0; Y = u; break; }
    }

    bool supplyArea = false;
    bool supplyDeco = false;
    std::unordered_set<int> decoInert;
    long long decoCounted = 0, decoReferenced = 0, decoAreaReached = 0;
    void buildDecoInert(const gdtrig::TrigShadow& S, const std::string& refDir) {
        decoInert.clear(); decoCounted = decoReferenced = decoAreaReached = 0;
        std::unordered_set<int> deco;
        std::ifstream f(refDir + "/objrects.txt");
        std::string line;
        if (!std::getline(f, line)) { std::printf("trigsupply: --trigsupplydeco: no %s/objrects.txt: nothing is left out\n", refDir.c_str()); return; }
        int cu = -1, ct = -1;
        { std::vector<std::string> h; size_t p = 0; while (true) { const size_t q = line.find(',', p); h.push_back(line.substr(p, q == std::string::npos ? std::string::npos : q - p)); if (q == std::string::npos) break; p = q + 1; }
          for (size_t k = 0; k < h.size(); ++k) { std::string n = h[k]; while (!n.empty() && (n.back() == '\r' || n.back() == ' ')) n.pop_back(); if (n == "uid") cu = (int)k; if (n == "type") ct = (int)k; } }
        if (cu < 0 || ct < 0) { std::printf("trigsupply: --trigsupplydeco: objrects.txt has no uid / type column: nothing is left out\n"); return; }
        while (std::getline(f, line)) {
            std::vector<std::string> c; size_t p = 0;
            while (true) { const size_t q = line.find(',', p); c.push_back(line.substr(p, q == std::string::npos ? std::string::npos : q - p)); if (q == std::string::npos) break; p = q + 1; }
            if ((int)c.size() <= std::max(cu, ct)) continue;
            if (std::atoi(c[(size_t)ct].c_str()) == 7) deco.insert(std::atoi(c[(size_t)cu].c_str()));
        }
        std::unordered_set<int> referenced;
        for (const gdtrig::TrigDef& d : S.triggers()) {
            if (d.ctrObj > 0) referenced.insert(d.ctrObj);
            if (d.mvaObj > 0) referenced.insert(d.mvaObj);
            if (d.center > 0) { const auto mi = S.members.find(d.center); if (mi != S.members.end()) for (size_t i : mi->second) referenced.insert(S.objs[i].uid); }
        }
        for (int u : deco) {
            if (referenced.count(u)) { ++decoReferenced; continue; }
            if (S.uncoveredBy(u) != 0) { ++decoAreaReached; continue; }
            decoInert.insert(u);
        }
        std::printf("trigsupply: --trigsupplydeco: %zu decoration object(s), %zu are not counted when a group is tested (%lld are a trigger's centre / measure object or in a centre group, %lld are reached by an Area's parent / child arrays)\n", deco.size(), decoInert.size(), decoReferenced, decoAreaReached);
    }
    bool supplyAll = false;
    bool supplyCam = false;
    std::atomic<long long> supCamBlind{0};
    int dbgFrame = 0, dbgRev = 0;
    long long dbgParents = 0;
    std::set<int> partialGroups;
    std::vector<int> supplyUids;
    std::unordered_set<int> xlockUids;
    std::unordered_set<int> camBoundUids;
    std::unordered_set<int> camYBoundUids;
    bool camAllCertain() const { return dp::g_camBoundCover && camModelOn && camModel.unknownMinX >= 1e17; }
    bool covers(int uid) const { const bool c = hasSlot(uid) && (!camBoundUids.count(uid) || (camAllCertain() && !camYBoundUids.count(uid))); if (c && camBoundUids.count(uid)) reachHit(reachc::camboundcover); if (g_reachOn && camBoundUids.count(uid)) { reachHit(reachc::camboundasked); if (camModelOn && camModel.unknownMinX >= 1e17) reachHit(reachc::camboundcertainlevel); if (camYBoundUids.count(uid)) reachHit(reachc::camboundybound); } if (c && g_xlockCover && xlockUids.count(uid)) reachHit(reachc::xlockcover); return c; }
    struct SupVal { double x = 0, y = 0, px = 0, py = 0, rot = 0; bool pon = true; float sx = 1.f, sy = 1.f, psx = 1.f, psy = 1.f; };

    std::vector<int> supObj;
    std::unordered_map<int, int> supSlot;

    std::vector<int> supFlat;
    int slotOf(int uid) const {
        if (!supFlat.empty()) return uid >= 0 && (size_t)uid < supFlat.size() ? supFlat[(size_t)uid] : -1;
        const auto it = supSlot.find(uid); return it == supSlot.end() ? -1 : it->second;
    }
    std::shared_ptr<gdtrig::TrigShadow> supCur;
    gdtrig::CowPages<gdtrig::ObjState> supPre;
    using Objs = gdtrig::CowPages<gdtrig::ObjState>;
    std::shared_ptr<const Objs> supPreP;

    static inline thread_local const View* tlView = nullptr;
    static inline thread_local long long tlViewTick = -1;
    const std::shared_ptr<gdtrig::TrigShadow>& curSh() const { return tlView ? tlView->cur : supCur; }
    const Objs& preObjs() const { if (tlView) return tlView->preObjs(); return supPreP ? *supPreP : supPre; }
    struct ViewScope {
        const View* was; long long wasTick;
        ViewScope(const View* v, long long t) : was(tlView), wasTick(tlViewTick) { if (v) { tlView = v; tlViewTick = t; } }
        ~ViewScope() { tlView = was; tlViewTick = wasTick; }
        ViewScope(const ViewScope&) = delete; ViewScope& operator=(const ViewScope&) = delete;
    };
    bool supAny = false;

    std::vector<float> osx0_, osy0_;
    bool osx0Have_ = false;
    long long osx0Scaled_ = 0;
    float osx0Of(size_t ix) const { return osx0Have_ && ix < osx0_.size() && osx0_[ix] != 0.f ? osx0_[ix] : 1.f; }
    float osy0Of(size_t ix) const { return osx0Have_ && ix < osy0_.size() && osy0_[ix] != 0.f ? osy0_[ix] : 1.f; }
    bool supVal(size_t slot, SupVal& v) const {
        const int ix = supObj[slot];
        if (ix < 0 || !curSh()) return false;
        const gdtrig::ObjState& o = curSh()->objs[(size_t)ix];
        if (o.blind) return false;
        const gdtrig::ObjState& q = preObjs()[(size_t)ix];
        const float d0x = osx0Of((size_t)ix), d0y = osy0Of((size_t)ix);
        v.x = o.x; v.y = o.y; v.rot = o.rot; v.sx = o.osx / d0x; v.sy = o.osy / d0y; v.psx = q.osx / d0x; v.psy = q.osy / d0y; v.px = q.x; v.py = q.y; v.pon = q.on();
        return true;
    }

    bool ownScaleAt(int uid, float& sx, float& sy, float& psx, float& psy) const {
        if (!base || !curSh() || !osx0Have_) return false;
        const auto bi = base->byUid.find(uid);
        if (bi == base->byUid.end()) return false;
        const size_t ix = (size_t)bi->second;
        if (ix >= preObjs().size() || ix >= curSh()->objs.size()) return false;
        const gdtrig::ObjState& o = curSh()->objs[ix];
        if (o.blind) return false;
        const gdtrig::ObjState& q = preObjs()[ix];
        const float d0x = osx0Of(ix), d0y = osy0Of(ix);
        sx = o.osx / d0x; sy = o.osy / d0y; psx = q.osx / d0x; psy = q.osy / d0y;
        return true;
    }

    long long supGen = 0;
    bool hasSlot(int uid) const { const int sl = slotOf(uid); return sl >= 0 && supObj[(size_t)sl] >= 0; }
    long long unsupMovers_ = -1;
    template <class V> long long unsupMovers(const V& dynObjs) {
        if (unsupMovers_ < 0) {
            long long n = 0;
            std::string first;
            for (const auto& o : dynObjs) { const auto it = supSlot.find(o.uid); if (it == supSlot.end() || supObj[(size_t)it->second] < 0) { if (n < 40) first += " " + std::to_string(o.uid); ++n; } }
            unsupMovers_ = n;
            std::printf("dupbatch: %lld of the model's %zu movers have no slot in the supply (%zu slots):%s\n", n, (size_t)dynObjs.size(), supSlot.size(), first.c_str());
        }
        return unsupMovers_;
    }
    void finishSupply() {
        std::sort(supplyUids.begin(), supplyUids.end()); supplyUids.erase(std::unique(supplyUids.begin(), supplyUids.end()), supplyUids.end());
        supSlot.clear(); supObj.assign(supplyUids.size(), -1);
        for (size_t i = 0; i < supplyUids.size(); ++i) {
            supSlot[supplyUids[i]] = (int)i;
            if (base) { const auto bi = base->byUid.find(supplyUids[i]); if (bi != base->byUid.end()) supObj[i] = (int)bi->second; }
        }
        supFlat.clear();
        if (!supplyUids.empty() && supplyUids.front() >= 0 && supplyUids.back() < (1 << 24)) {
            supFlat.assign((size_t)supplyUids.back() + 1, -1);
            for (size_t i = 0; i < supplyUids.size(); ++i) supFlat[(size_t)supplyUids[i]] = (int)i;
        }
        supCur.reset(); supPre.clear(); supPreP.reset(); supAny = false; unsupMovers_ = -1; ++supGen;
    }
    bool supplyOn() const { return on && (!supplyGroups.empty() || (supplyAll && !built) || (dp::g_timelineAlone && gdev::g_timelineForPlayer)); }

    std::vector<int> tpFires_; long long tpFiresTick_ = -1;
    const std::vector<int>& tpCur() const { return tlView ? tlView->tp : tpFires_; }
    const std::vector<int>& tpFiresAt(long long t) const { static const std::vector<int> none; return t == (tlView ? tlViewTick : tpFiresTick_) ? tpCur() : none; }

    std::vector<int> gravFires_; long long gravFiresTick_ = -1;

    template <class Sh> static void gravFiresOf(const Sh& m, long long lastT, std::vector<int>& out) {
        for (auto gi = m.gravChanges.rbegin(); gi != m.gravChanges.rend() && (gi->step == lastT || (g_gravLate && gi->step == lastT - 1)); ++gi) {
            if (gi->step == lastT) { if (!(g_gravLate && gi->late)) out.push_back(gi->uid); }
            else if (gi->late) out.push_back(-gi->uid - 1);
        }
    }

    template <class Sh> static void stepFiresOf(const Sh& m, long long lastT, std::vector<int>& tp, std::vector<int>& grav) {
        tp.clear(); grav.clear();
        for (auto ei = m.events.rbegin(); ei != m.events.rend() && ei->step == lastT; ++ei) tp.push_back(ei->uid);
        std::reverse(tp.begin(), tp.end());

        if (gdtrig::g_tpLate)
            for (auto ei = m.events.rbegin(); ei != m.events.rend() && ei->step >= lastT - 1; ++ei)
                if (ei->step == lastT - 1 && ei->late && ei->id == 3022) tp.insert(tp.begin(), ei->uid);

        if (g_pcSpawn)
            for (auto ei = m.events.rbegin(); ei != m.events.rend() && ei->step >= lastT - 1; ++ei)
                if (ei->step == lastT - 1 && ei->late && ei->id == 1932) tp.insert(tp.begin(), -ei->uid - 1);
        gravFiresOf(m, lastT, grav);
        std::reverse(grav.begin(), grav.end());
    }
    const std::vector<int>& gravCur() const { return tlView ? tlView->grav : gravFires_; }
    const std::vector<int>& gravFiresAt(long long t) const { static const std::vector<int> none; return t == (tlView ? tlViewTick : gravFiresTick_) ? gravCur() : none; }
    bool valueAt(int uid, double& x, double& y, double& px, double& py) const {
        const int sl = slotOf(uid);
        SupVal v;
        if (sl < 0 || !supVal((size_t)sl, v)) return false;
        x = v.x; y = v.y; px = v.px; py = v.py;
        return true;
    }

    mutable std::unique_ptr<std::atomic<int>[]> ayBySlot_; mutable std::atomic<long long> ayGen_{-1}; mutable std::mutex ayMu_;

    int areaYAreaOf(int uid) const {
        const int sl = slotOf(uid);
        if (sl < 0 || !curSh()) return -1;
        const int ix = supObj[(size_t)sl];
        if (ix < 0) return -1;
        if (ayGen_.load() != supGen) {
            std::lock_guard<std::mutex> lk(ayMu_);
            if (ayGen_.load() != supGen) {
                std::unique_ptr<std::atomic<int>[]> t(new std::atomic<int>[supObj.size()]);
                for (size_t i = 0; i < supObj.size(); ++i) t[i].store(-2);
                ayBySlot_ = std::move(t); ayGen_.store(supGen);
            }
        }
        int au = ayBySlot_[(size_t)sl].load();
        if (au == -2) { const gdtrig::AreaDef* d = curSh()->areaYSole((size_t)ix); au = d ? d->uid : -1; ayBySlot_[(size_t)sl].store(au); }
        return au;
    }
    bool areaYAt(int uid, double& bx, double& by, double& cx, const gdtrig::AreaDef*& def) const {
        const int au = areaYAreaOf(uid);
        if (au < 0) return false;
        const int ix = supObj[(size_t)slotOf(uid)];
        if (curSh()->objs[(size_t)ix].blind) return false;
        def = curSh()->areaDefPtr(au);
        return def && gdtrig::TrigShadow::areaYShapeOk(*def) && curSh()->areaYPieces((size_t)ix, bx, by, cx);
    }

    struct SupXs { gdtrig::CowPages<gdtrig::ObjState>::Watch watch; std::vector<double> x, lo, hi; long long used = 0; };
    static constexpr size_t kSupXsMax = 6, kSupXsNear = 24, kSupXsStep = 256;
    struct SupXIndex {
        long long gen = -1; size_t slots = 0, pages = 0;
        std::vector<uint32_t> page, start;
        std::vector<int> slot;
        std::vector<SupXs> xs; long long clock = 0;
        long long calls = 0, pagesRead = 0, arrays = 0, checked = 0, pagesOpened = 0;
        std::vector<std::pair<int, double>> hit;
    };
    mutable SupXIndex supIx_;
    void supplyHitsScan(double x0, double x1, std::vector<std::pair<int, double>>& out) const {
        for (size_t i = 0; i < supObj.size(); ++i) {
            if (supObj[i] < 0) continue;
            const gdtrig::ObjState& o = curSh()->objs[(size_t)supObj[i]];
            if (!o.blind && o.x >= x0 && o.x <= x1) out.emplace_back(supplyUids[i], o.x);
        }
    }
    void supplyHits(double x0, double x1, std::vector<std::pair<int, double>>& out) const {
        if (!curSh()) return;
        static std::mutex mu;
        std::lock_guard<std::mutex> lk(mu);
        const gdtrig::CowPages<gdtrig::ObjState>& objs = curSh()->objs;
        SupXIndex& ix = supIx_;
        if (ix.gen != supGen || ix.slots != supObj.size() || ix.pages != objs.pageCount()) {
            ix.gen = supGen; ix.slots = supObj.size(); ix.pages = objs.pageCount();
            ix.xs.clear(); ix.xs.reserve(kSupXsMax);
            std::vector<std::pair<uint32_t, int>> ps;
            for (size_t i = 0; i < supObj.size(); ++i) if (supObj[i] >= 0) ps.emplace_back((uint32_t)objs.pageOf((size_t)supObj[i]), (int)i);
            std::sort(ps.begin(), ps.end());
            ix.page.clear(); ix.start.clear(); ix.slot.clear();
            for (const auto& e : ps) {
                if (ix.page.empty() || ix.page.back() != e.first) { ix.page.push_back(e.first); ix.start.push_back((uint32_t)ix.slot.size()); }
                ix.slot.push_back(e.second);
            }
            ix.start.push_back((uint32_t)ix.slot.size());
        }
        const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
        SupXs* c = nullptr; SupXs* best = nullptr; size_t bestD = (size_t)-1;
        std::array<SupXs*, kSupXsMax> ord{}; size_t n = 0;
        for (SupXs& s : ix.xs) ord[n++] = &s;
        std::sort(ord.begin(), ord.begin() + n, [](const SupXs* a, const SupXs* b) { return a->used > b->used; });
        for (size_t k = 0; k < n && !c; ++k) {
            const size_t d = ord[k]->watch.differing(objs, ix.page);
            if (d < bestD) { bestD = d; best = ord[k]; }
            if (d <= kSupXsNear) c = ord[k];
        }
        if (!c && best && bestD <= kSupXsStep) c = best;
        if (!c) {
            if (ix.xs.size() < kSupXsMax) {
                if (best) ix.xs.push_back(*best); else { ix.xs.emplace_back(); ix.xs.back().x.assign(supObj.size(), nan); ix.xs.back().lo.assign(ix.page.size(), inf); ix.xs.back().hi.assign(ix.page.size(), -inf); }
                c = &ix.xs.back(); ++ix.arrays;
            } else {
                c = ord[n - 1];
                if (c != best) *c = *best;
            }
        }
        c->watch.sync(objs, ix.page, [&](size_t k) {
            double lo = inf, hi = -inf;
            for (uint32_t j = ix.start[k]; j < ix.start[k + 1]; ++j) {
                const size_t s = (size_t)ix.slot[j];
                const gdtrig::ObjState& o = objs[(size_t)supObj[s]];
                c->x[s] = o.blind ? nan : o.x;
                if (o.blind || o.x != o.x) continue;
                if (o.x < lo) lo = o.x;
                if (o.x > hi) hi = o.x;
            }
            c->lo[k] = lo; c->hi[k] = hi;
            ++ix.pagesRead;
        });
        c->used = ++ix.clock; ++ix.calls;
        const size_t out0 = out.size();
        const double* const xs = c->x.data();
        const double* const plo = c->lo.data(); const double* const phi = c->hi.data();
        ix.hit.clear();
        for (size_t k = 0, m = ix.page.size(); k < m; ++k) {
            if (!(phi[k] >= x0 && plo[k] <= x1)) continue;
            ++ix.pagesOpened;
            for (uint32_t j = ix.start[k]; j < ix.start[k + 1]; ++j) { const int s = ix.slot[j]; const double v = xs[(size_t)s]; if (v >= x0 && v <= x1) ix.hit.emplace_back(s, v); }
        }
        std::sort(ix.hit.begin(), ix.hit.end(), [](const std::pair<int, double>& a, const std::pair<int, double>& b) { return a.first < b.first; });
        for (const auto& h : ix.hit) out.emplace_back(supplyUids[(size_t)h.first], h.second);
        static const bool check = std::getenv("SUPHITS_CHECK") != nullptr;
        if (check) {
            std::vector<std::pair<int, double>> ref;
            supplyHitsScan(x0, x1, ref);
            bool same = ref.size() == out.size() - out0;
            for (size_t i = 0; same && i < ref.size(); ++i) same = ref[i].first == out[out0 + i].first && std::memcmp(&ref[i].second, &out[out0 + i].second, sizeof(double)) == 0;
            ++ix.checked;
            if (!same) {
                std::printf("suphits: MISMATCH at call %lld (layer %lld, window %.3f..%.3f): the arrays give %zu hits, the scan of the objects %zu\n", ix.calls, lastT, x0, x1, out.size() - out0, ref.size());
                std::fflush(stdout);
                std::abort();
            }
        }
    }

    bool scaleAt(int uid, float& sx, float& sy) const {
        const int sl = slotOf(uid);
        SupVal v;
        if (sl < 0 || !supVal((size_t)sl, v)) return false;
        sx = v.sx; sy = v.sy;
        return true;
    }

    bool scaleAt(int uid, float& sx, float& sy, float& psx, float& psy) const {
        const int sl = slotOf(uid);
        SupVal v;
        if (sl < 0 || !supVal((size_t)sl, v)) return false;
        sx = v.sx; sy = v.sy; psx = v.psx; psy = v.psy;
        return true;
    }

    bool rotAt(int uid, double& rot) const {
        const int sl = slotOf(uid);
        SupVal v;
        if (sl < 0 || !supVal((size_t)sl, v)) return false;
        rot = v.rot;
        return true;
    }

    bool onAt(int uid, bool& on) const {
        const int sl = slotOf(uid);
        SupVal v;
        if (sl < 0 || !supVal((size_t)sl, v)) return false;
        on = v.pon;
        return true;
    }

    struct SupStat { long long n = 0, posF = 0, posExact = 0, dExact = 0, gdN = 0, oldT = 0, shT = 0, oldP = 0, shP = 0, shPOnly = 0; double maxPos = 0, maxD = 0; };
    std::map<int, SupStat> supStat;
    long long supN = 0, supExact = 0, supDExact = 0, supGroupsDone = 0, supF = 0;
    int checkEvery = 0;
    struct UidStat { long long n = 0, atT = 0, atPrev = 0, none = 0; double maxD = 0, sumD = 0; };
    std::map<int, UidStat> uidStat;

    struct WatchStat { long long snaps = 0, notIn = 0, uncov = 0, firstNoneT = -1, firstNoneModel = 0; double firstNoneD = 0; };
    std::map<int, WatchStat> watch;
    std::set<int> coverGroups;
    long long chkLayers = 0, chkGroups = 0, chkObjs = 0, chkAtT = 0, chkAtPrev = 0, chkNone = 0, chkUncovered = 0, chkNotInShadow = 0, chkIdle = 0;
    long long chkHist[5] = {0, 0, 0, 0, 0};
    double chkMs = 0, snapMs = 0, modelSnapMs = 0;
    bool snapping() const { return !pend.empty() && pendCur().snap; }
    void snapObj(int uid, double x, double y) { if (snapping()) pendCur().objs.push_back({uid, x, y}); }

    struct WEntry { uint64_t key = 0, hist = 0, lhist = 0; float dx = 0.f; };
    std::unordered_map<uint32_t, WEntry> wPrev, wCur;
    long long wLayerT = -2;
    size_t wLastArena = 0;
    long long wGcResets = 0;
    struct WInfo { long long first = 0, last = 0, layers = 0, lastLayerSeen = -1; std::unordered_set<uint64_t> parentKeys; };
    std::unordered_map<uint64_t, WInfo> wTable;
    std::unordered_set<uint64_t> lyKeys, lyKeysC, lyKeysL;
    long long wSumKeysL = 0, wMaxKeysL = 0;
    long long wGroups = 0, wUnknown = 0, wSingle = 0, wMulti = 0, wApproxHit = 0, wApproxMiss = 0, wEdges = 0, wLayers2 = 0;
    long long wSumKeys = 0, wSumKeysC = 0, wMaxKeysC = 0, wMaxKeys = 0;
    long long wStates = 0, wHistSplit = 0;
    static uint64_t wmix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; }
    void wFlushLayer() {
        if (lyKeys.empty()) return;
        ++wLayers2; wSumKeys += (long long)lyKeys.size(); wSumKeysC += (long long)lyKeysC.size(); wSumKeysL += (long long)lyKeysL.size(); wMaxKeysL = std::max(wMaxKeysL, (long long)lyKeysL.size());
        wMaxKeys = std::max(wMaxKeys, (long long)lyKeys.size()); wMaxKeysC = std::max(wMaxKeysC, (long long)lyKeysC.size());
        lyKeys.clear(); lyKeysC.clear(); lyKeysL.clear();
    }
    template <class Arena, class States>
    void members(const Arena& arena, const States& cur, const std::vector<size_t>& gidx, float gdx) {
        if (!on || pend.empty()) return;
        if (arena.size() < wLastArena) { wPrev.clear(); wCur.clear(); ++wGcResets; }
        wLastArena = arena.size();
        if (lastT != wLayerT) { wFlushLayer(); wPrev.swap(wCur); wCur.clear(); wLayerT = lastT; }
        const Pending& pd = pendCur();
        std::unordered_set<uint64_t> parentSet, hists, lhists;
        const bool lockAct = pd.parent && pd.parent->sh && pd.parent->sh->lockActive();
        for (size_t i : gidx) {
            const uint32_t node = cur[i].parent;
            WEntry mine; mine.key = pd.key; mine.dx = gdx;
            uint64_t ph = 0, lh = 0;
            if (node < arena.size()) {
                const auto it = wPrev.find(arena[node].parent());
                if (it != wPrev.end()) { parentSet.insert(it->second.key); const uint64_t dxb = (uint64_t)*reinterpret_cast<const uint32_t*>(&it->second.dx); ph = wmix(it->second.hist, dxb); lh = lockAct ? wmix(it->second.lhist, dxb) : it->second.lhist; }
            }
            mine.hist = ph; mine.lhist = lh;
            hists.insert(ph); lhists.insert(lh);
            wCur[node] = mine;
            ++wStates;
        }
        ++wGroups;
        if (hists.size() > 1) ++wHistSplit;
        if (parentSet.empty()) ++wUnknown;
        else {
            if (parentSet.size() == 1) ++wSingle; else ++wMulti;
            if (pd.hasParentKey) { if (parentSet.count(pd.parentKey)) ++wApproxHit; else ++wApproxMiss; }
        }
        lyKeys.insert(pd.key);
        for (uint64_t h : hists) lyKeysC.insert(wmix(pd.key, h));
        for (uint64_t h : lhists) lyKeysL.insert(wmix(pd.key, h));
        WInfo& w = wTable[pd.key];
        if (w.layers == 0) { w.first = lastT; }
        w.last = lastT;
        if (w.lastLayerSeen != lastT) { ++w.layers; w.lastLayerSeen = lastT; }
        for (uint64_t pk : parentSet) if (w.parentKeys.insert(pk).second) ++wEdges;
    }
    void wPrint() const {
        if (!wGroups) return;
        long long dead = 0, lifeSum = 0, lifeMax = 0, multiParent = 0;
        for (const auto& kv : wTable) {
            lifeSum += kv.second.last - kv.second.first + 1; lifeMax = std::max(lifeMax, kv.second.last - kv.second.first + 1);
            if (kv.second.last < lastT - 50) ++dead;
            if (kv.second.parentKeys.size() > 1) ++multiParent;
        }
        std::printf("trigshadowlive: world table: %zu worlds seen (alive at the end %zu, finished earlier %lld; life in layers mean %.1f max %lld), %lld distinct parent edges, %lld worlds with more than one parent; arena compactions %lld\n",
                    wTable.size(), wTable.size() - (size_t)dead, dead, wTable.empty() ? 0.0 : (double)lifeSum / (double)wTable.size(), lifeMax, wEdges, multiParent, wGcResets);
        std::printf("trigshadowlive: world table: %lld groups measured (%lld states): exact parent unknown %lld, one parent group %lld, states from two or more parent groups %lld; the approximate parent is among the exact ones in %lld of %lld (%.1f%%)\n",
                    wGroups, wStates, wUnknown, wSingle, wMulti, wApproxHit, wApproxHit + wApproxMiss, (wApproxHit + wApproxMiss) ? 100.0 * (double)wApproxHit / (double)(wApproxHit + wApproxMiss) : 0.0);
        std::printf("trigshadowlive: world table: a layer holds %.2f worlds (max %lld); with the dx history of the states' ancestors %.2f (max %lld, x%.2f); %lld groups hold states with different dx histories\n",
                    wLayers2 ? (double)wSumKeys / (double)wLayers2 : 0.0, wMaxKeys, wLayers2 ? (double)wSumKeysC / (double)wLayers2 : 0.0, wMaxKeysC, wSumKeys ? (double)wSumKeysC / (double)wSumKeys : 0.0, wHistSplit);
        std::printf("trigshadowlive: world table: with the dx history restricted to the ticks a player-lock Move is running (the P7 key for lock groups): %.2f worlds a layer (max %lld, x%.2f of the plain worlds)\n",
                    wLayers2 ? (double)wSumKeysL / (double)wLayers2 : 0.0, wMaxKeysL, wSumKeys ? (double)wSumKeysL / (double)wSumKeys : 0.0);
    }

    void markSnap(long long t) { if (checkEvery > 0 && !pend.empty() && t % checkEvery == 0) pendCur().snap = true; }

    std::string tableFile;
    void writeTable(const gdtrig::TrigShadow& S) {
        std::ofstream o(tableFile, std::ios::trunc);
        if (!o) { std::printf("trigshadowtable: cannot write %s\n", tableFile.c_str()); return; }
        o << "# unknownActivators=" << (S.unknownActivators ? 1 : 0) << " unlisted=" << S.unlistedActivators.size() << " touchFed=" << (S.touchWasFed() ? 1 : 0) << "\n";
        o << "uid,id,start,cx,modelled,fed,kindRuns,reason,blockers\n";
        for (const gdtrig::TrigDef& t : S.triggers()) {
            const bool mod = S.modelled(t.uid), fed = S.isFedSpawn(t.uid), kr = S.kindRunsNow(t);
            const std::set<int> bl = S.blockersOf(t.uid);
            std::string reason;
            if (mod && !fed) reason = "run";
            else if (mod && fed) reason = "fed-from-record";
            else if (t.touch && !S.touchWasFed()) reason = "touch-not-fed";
            else if (t.spawn && S.unknownActivators) reason = "unknownActivators";
            else if (t.spawn && !bl.empty()) reason = "spawn-blocked";
            else if (!kr && t.chan != 0 && !t.spawn && !S.chanModelOn()) reason = "channel-no-model";
            else if (!kr && t.touch && S.touchWasFed() && (t.id == 1268 || t.id == 1616)) reason = "touch-fed-kind-excluded";
            else if (!kr) reason = "kind-not-run";
            else reason = "other";
            o << t.uid << ',' << t.id << ',' << (t.touch ? "touch" : (t.spawn ? "spawn" : "auto")) << ',' << t.cx << ',' << (mod ? 1 : 0) << ',' << (fed ? 1 : 0) << ',' << (kr ? 1 : 0) << ',' << reason << ',';
            bool first = true; for (int b : bl) { if (!first) o << '|'; o << b; first = false; }
            o << '\n';
        }
        for (const auto& u : S.unlistedActivators) o << u.first << ',' << u.second << ",unlisted,0,0,0,0,unlisted-activator,\n";
    }    std::string gdDir;
    std::map<long long, double> gdX;
    std::unordered_map<int, std::vector<std::array<double, 3>>> gdTr;
    bool gdLoaded = false;
    long long gdN = 0, gdModelOk = 0, gdShadowOk = 0, gdBoth = 0, gdOff = 0;

    std::map<long long, std::array<long long, 3>> gdLay;
    std::unordered_set<int> gdGrpMembers; bool gdGrpRead = false; int gdGrpWanted = -1;
    void gdReadMembers() {
        gdGrpRead = true;
        const char* g = std::getenv("TSGD_GROUP"); if (!g) return;
        gdGrpWanted = std::atoi(g);
        std::ifstream f(gdDir + "/objgroups.txt"); std::string l; std::getline(f, l);
        while (std::getline(f, l)) {
            std::vector<long long> v; size_t p = 0;
            while (p < l.size()) { while (p < l.size() && !std::isdigit((unsigned char)l[p]) && l[p] != '-') ++p; if (p >= l.size()) break; char* e = nullptr; v.push_back(std::strtoll(l.c_str() + p, &e, 10)); p = (size_t)(e - l.c_str()); }
            if (v.size() >= 2) for (size_t i = 1; i < v.size(); ++i) if (v[i] == gdGrpWanted) { gdGrpMembers.insert((int)v[0]); break; }
        }
    }
    std::map<int, std::pair<long long, long long>> gdUidBad;
    long long tyCat[5] = {0, 0, 0, 0, 0};
    std::map<int, std::array<long long, 17>> tyUid;
    long long tyBand[6] = {0, 0, 0, 0, 0, 0};
    size_t dbgI = 0, dbgN = 0; uint64_t dbgFsig = 0;
    long long tyCatC[2][5] = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}};
    long long tyBandC[2][5] = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}, tyShOk01[5] = {0, 0, 0, 0, 0}, tyShOk05[5] = {0, 0, 0, 0, 0};

    std::unordered_map<int, std::vector<std::pair<long long, int>>> gdOnTr;
    long long gdSkExtra = 0, gdSkMissing = 0, gdSkBoth = 0, gdSkTick[6] = {0, 0, 0, 0, 0, 0};
    long long gdTrEnd = -1, gdBeyond = 0;
    void gdReset() { gdLoaded = false; gdX.clear(); gdTr.clear(); gdOnTr.clear(); gdEntry.clear(); gdGrpRead = false; gdTrEnd = -1; }
    void gdLoad() {
        if (gdLoaded || gdDir.empty()) return;
        gdLoaded = true;
        { std::ifstream f(gdDir + "/dump.csv"); std::string l; bool head = true; int ct = -1, cx = -1; std::vector<std::string> col;
          while (std::getline(f, l)) { std::stringstream ss(l); std::string c; std::vector<std::string> v; while (std::getline(ss, c, ',')) v.push_back(c);
            if (head) { head = false; for (size_t i = 0; i < v.size(); ++i) { if (v[i] == "tick") ct = (int)i; if (v[i] == "x") cx = (int)i; } continue; }
            if (ct >= 0 && cx >= 0 && (int)v.size() > std::max(ct, cx)) gdX[std::atoll(v[ct].c_str())] = std::atof(v[cx].c_str()); } }
        { std::ifstream f(gdDir + "/grouptrace_last.txt"); std::string l;
          while (std::getline(f, l)) { if (l.compare(0, 4, "end,") == 0) { gdTrEnd = std::max(gdTrEnd, (long long)std::atoll(l.c_str() + 4)); continue; } if (l.empty() || l[0] == 'i' || l[0] == 't') continue; std::stringstream ss(l); std::string c; std::vector<std::string> v; while (std::getline(ss, c, ',')) v.push_back(c);
            if (v.size() < 4) continue; gdTr[std::atoi(v[1].c_str())].push_back({(double)std::atoll(v[0].c_str()), std::atof(v[2].c_str()), std::atof(v[3].c_str())}); if (v.size() > 6) gdOnTr[std::atoi(v[1].c_str())].push_back({std::atoll(v[0].c_str()), std::atoi(v[6].c_str())}); } }
    }

    std::vector<long long> gdEntry;
    long long gdMaskSkip = 0, gdClampSkip = 0;
    void gdEntries() {
        if (!gdEntry.empty()) return;
        std::vector<std::array<double, 3>> path;
        { std::ifstream f(gdDir + "/dump.csv"); std::string l; bool head = true; int ct = -1, cx = -1, cy = -1;
          while (std::getline(f, l)) { std::stringstream ss(l); std::string c; std::vector<std::string> v; while (std::getline(ss, c, ',')) v.push_back(c);
            if (head) { head = false; for (size_t i = 0; i < v.size(); ++i) { if (v[i] == "tick") ct = (int)i; if (v[i] == "x") cx = (int)i; if (v[i] == "y") cy = (int)i; } continue; }
            if (ct >= 0 && cx >= 0 && cy >= 0 && (int)v.size() > std::max(ct, std::max(cx, cy))) path.push_back({(double)std::atoll(v[ct].c_str()), std::atof(v[cx].c_str()), std::atof(v[cy].c_str())}); } }
        std::map<size_t, long long> fileTick;
        if (const char* lf = std::getenv("TSGD_LATCHFILE")) { std::ifstream f(lf); long long bb, tt; while (f >> bb >> tt) fileTick[(size_t)bb] = tt; }
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            long long first = (long long)1 << 60;
            if (fileTick.count(b)) { gdEntry.push_back(fileTick[b]); continue; }
            for (const auto& r : path)
                if (std::fabs(r[1] - g_touch[b].cx) <= g_touch[b].hw + 15.0 && std::fabs(r[2] - g_touch[b].cy) <= g_touch[b].hh + 15.0) { first = (long long)r[0]; break; }
            gdEntry.push_back(first);
        }
        if (gdEntry.empty()) gdEntry.push_back((long long)1 << 60);
    }
    uint64_t gdMaskAt(long long t) {
        gdEntries();
        uint64_t m = 0;
        for (size_t b = 0; b < gdEntry.size() && b < 64; ++b) if (gdEntry[b] <= t) m |= 1ull << b;
        return m;
    }

    long long gdGrpPath = 0, gdGrpSame = 0, gdGrpExtraOnly = 0, gdGrpMissingOnly = 0, gdGrpBoth = 0, gdGrpTick = 0;
    void gdGroup(const Pending& p, double x) {
        if (gdDir.empty()) return;
        gdLoad();
        static const long long shift = [] { const char* e = std::getenv("TSGD_SHIFT"); return e ? std::atoll(e) : 0LL; }();
        const auto xi = gdX.find(lastT + shift);
        if (xi == gdX.end() || std::fabs(xi->second - x) > 0.5) return;
        ++gdGrpPath;
        const uint64_t gm = gdMaskAt(lastT);
        const uint64_t extra = p.bits & ~gm, missing = gm & ~p.bits;
        if (extra && missing) { ++gdGrpBoth; return; }
        if (extra) { ++gdGrpExtraOnly; return; }
        if (missing) { ++gdGrpMissingOnly; return; }
        for (size_t b = 0; b < gdEntry.size() && b < (size_t)kTouchBits; ++b)
            if (((p.bits >> b) & 1ull) && (long long)p.fb[b] != gdEntry[b]) { ++gdGrpTick; return; }
        ++gdGrpSame;
    }
    void gdCompare(double groupX, const SnapObj& o, const gdtrig::ObjState* Sp, uint64_t bits, const uint16_t* fb) {
        if (gdDir.empty()) return;
        gdLoad();
        static const bool noSkip = std::getenv("TSGD_NOSKIP") != nullptr;
        static const long long shift = [] { const char* e = std::getenv("TSGD_SHIFT"); return e ? std::atoll(e) : 0LL; }();
        const auto xi = gdX.find(lastT + shift);
        { static int dbg = 0; if (dbg < 5 && std::getenv("TSGD_DBG")) { ++dbg; std::printf("trigshadowgd: debug layer %lld groupX %.4f gd x %s %.4f (rows %zu, traces %zu)\n", lastT, groupX, xi == gdX.end() ? "none" : "row", xi == gdX.end() ? 0.0 : xi->second, gdX.size(), gdTr.size()); } }
        if (xi == gdX.end() || std::fabs(xi->second - groupX) > 0.5) return;
        if (!noSkip) {
            const uint64_t gm = gdMaskAt(lastT);
            if (bits != gm) { const uint64_t extra = bits & ~gm, missing = gm & ~bits; ++(extra && missing ? gdSkBoth : extra ? gdSkExtra : gdSkMissing); ++gdMaskSkip; return; }
        }

        static const long long fbTol = [] { const char* e = std::getenv("TSGD_FBTOL"); return e ? std::atoll(e) : 0LL; }();
        for (size_t b = 0; b < gdEntry.size() && b < (size_t)kTouchBits; ++b)
            if (!noSkip && ((bits >> b) & 1ull) && ((long long)fb[b] > gdEntry[b] || (long long)fb[b] < gdEntry[b] - fbTol)) {
                const long long d = (long long)fb[b] - gdEntry[b];
                ++gdSkTick[d > 5 ? 5 : d > 2 ? 4 : d > 0 ? 3 : d >= -2 ? 2 : d >= -5 ? 1 : 0];
                ++gdMaskSkip; return;
            }
        if (gdTrEnd < 0 || lastT > gdTrEnd) { ++gdBeyond; return; }
        const auto bi = base->byUid.find(o.uid);
        if (bi == base->byUid.end()) return;
        double gx = init[bi->second].x, gy = init[bi->second].y;
        const auto it = gdTr.find(o.uid);
        if (it != gdTr.end()) {
            const auto& v = it->second;
            size_t lo = 0, hi = v.size();
            while (lo < hi) { const size_t m = (lo + hi) / 2; if (v[m][0] <= (double)lastT) lo = m + 1; else hi = m; }
            if (lo > 0) { gx = v[lo - 1][1]; gy = v[lo - 1][2]; }
        }

        static const bool keepNeg = std::getenv("TSGD_KEEPNEG") != nullptr;
        if (!keepNeg && gy < 0.0) { ++gdClampSkip; return; }
        {

            double gx1 = gx, gy1 = gy;
            if (it != gdTr.end()) { const auto& v = it->second; size_t lo = 0, hi = v.size(); while (lo < hi) { const size_t m = (lo + hi) / 2; if (v[m][0] <= (double)(lastT + 1)) lo = m + 1; else hi = m; } if (lo > 0) { gx1 = v[lo - 1][1]; gy1 = v[lo - 1][2]; } }
            const auto eq = [](double a, double b) { return std::fabs(a - b) <= 0.01; };
            const bool xT = eq(o.x, gx), yT = eq(o.y, gy), xT1 = eq(o.x, gx1), yT1 = eq(o.y, gy1);
            const bool moves = !eq(gy, gy1) || !eq(gx, gx1);
            int cat = 4;
            if (xT && yT) cat = moves ? 0 : 3;
            else if (xT && yT1) cat = 1;
            else if (xT1 && yT1) cat = 2;
            ++tyCat[cat];
            auto& tu = tyUid[o.uid]; ++tu[cat];
            tu[13] = Sp ? 1 : 0;
            const int ci = Sp ? 1 : 0;
            ++tyCatC[ci][cat];
            if (const char* ra = std::getenv("TSGD_RECALL")) {
                int ru = 0, rf = 0, rc = 0; std::sscanf(ra, "%d:%d:%d", &ru, &rf, &rc);
                static int shownAll = 0;
                if (o.uid == ru && lastT >= rf && shownAll < rc) { ++shownAll; std::printf("trigshadowall: [entry %zu of %zu, bits %llx] layer %lld cat %d model (%.4f, %.4f) row t (%.4f, %.4f) shadow %s (%.4f, %.4f) group x %.4f\n", dbgI, dbgN, (unsigned long long)bits, lastT, cat, o.x, o.y, gx, gy, Sp ? "covered" : "none", Sp ? Sp->x : 0.0, Sp ? Sp->y : 0.0, groupX); }
            }
            if (cat == 1 || cat == 2 || cat == 4) {
                const double d0c = std::max(std::fabs(o.x - gx), std::fabs(o.y - gy));
                const int bc = cat == 1 ? 0 : cat == 2 ? 1 : d0c <= 0.05 ? 2 : d0c <= 1.0 ? 3 : 4;
                ++tyBandC[ci][bc];
                if (Sp) { const double sd = std::max(std::fabs(Sp->x - gx), std::fabs(Sp->y - gy)); if (sd <= 0.01) ++tyShOk01[bc]; if (sd <= 0.05) ++tyShOk05[bc]; }
                if (const char* ru = std::getenv("TSGD_RECUID")) {
                    static int shown = 0;
                    static const int recN = [] { const char* e = std::getenv("TSGD_RECN"); return e ? std::atoi(e) : 14; }();
                    if (o.uid == std::atoi(ru) && shown < recN && (cat == 4 ? d0c > 0.05 : true)) {
                        ++shown;
                        double px = 0, py = 0, qx = 0, qy = 0; long long pt = -1, qt = -1;
                        if (it != gdTr.end()) { const auto& v = it->second; size_t lo = 0, hi = v.size(); while (lo < hi) { const size_t m = (lo + hi) / 2; if (v[m][0] <= (double)lastT) lo = m + 1; else hi = m; }
                            if (lo > 0) { pt = (long long)v[lo - 1][0]; px = v[lo - 1][1]; py = v[lo - 1][2]; } if (lo < v.size()) { qt = (long long)v[lo][0]; qx = v[lo][1]; qy = v[lo][2]; } }
                        std::printf("trigshadowrec: [entry %zu of %zu, bits %llx] uid %d layer %lld model (%.3f, %.3f) | row before: tick %lld (%.3f, %.3f) after: tick %lld (%.3f, %.3f) | row t (%.3f, %.3f) row t+1 (%.3f, %.3f) | shadow %s (%.3f, %.3f) | d0 %.3f | group x %.3f game player x %.3f\n", dbgI, dbgN, (unsigned long long)bits, o.uid, lastT, o.x, o.y, pt, px, py, qt, qx, qy, gx, gy, gx1, gy1, Sp ? "covered" : "none", Sp ? Sp->x : 0.0, Sp ? Sp->y : 0.0, d0c, groupX, xi->second);
                    }
                }
            }
            if (cat == 4) {
                const double d0 = std::max(std::fabs(o.x - gx), std::fabs(o.y - gy)), d1 = std::max(std::fabs(o.x - gx1), std::fabs(o.y - gy1)), dm = std::min(d0, d1);
                const int b0 = d0 <= 0.05 ? 0 : d0 <= 1.0 ? 1 : 2, bm = dm <= 0.05 ? 0 : dm <= 1.0 ? 1 : 2;
                ++tu[5 + b0]; ++tu[8 + bm]; ++tyBand[b0]; ++tyBand[3 + bm];
                tu[11] = std::max(tu[11], (long long)(d0 * 1000.0)); tu[12] += (long long)(d0 * 1000.0);
            }
        }
        if (!Sp) return;
        const gdtrig::ObjState& S = *Sp;
        { const double sdr = std::max(std::fabs(S.x - gx), std::fabs(S.y - gy));
          if (const char* rf = std::getenv("TSGD_RECFAR")) {
              int fu = 0, fc = 40; std::sscanf(rf, "%d:%d", &fu, &fc);
              static int shownFar = 0;
              if (o.uid == fu && sdr > 0.05 && shownFar < fc) { ++shownFar; std::printf("trigshadowfar: [entry %zu of %zu, bits %llx] uid %d layer %lld model (%.4f, %.4f) row t (%.4f, %.4f) shadow (%.4f, %.4f) group x %.4f\n", dbgI, dbgN, (unsigned long long)bits, o.uid, lastT, o.x, o.y, gx, gy, S.x, S.y, groupX); }
          } auto& tu2 = tyUid[o.uid]; if (sdr > 0.05) { ++tu2[14]; tu2[15] = std::max(tu2[15], (long long)(sdr * 1000.0)); if (std::max(std::fabs(o.x - gx), std::fabs(o.y - gy)) > 0.05) ++tu2[16]; } }
        const bool mOk = std::max(std::fabs(o.x - gx), std::fabs(o.y - gy)) <= 0.01;
        const bool sOk = std::max(std::fabs(S.x - gx), std::fabs(S.y - gy)) <= 0.01;
        ++gdN; if (mOk) ++gdModelOk; if (sOk) ++gdShadowOk; if (mOk && sOk) ++gdBoth;
        if (!gdGrpRead) gdReadMembers();
        if (gdGrpWanted >= 0 && gdGrpMembers.count(o.uid)) { auto& L = gdLay[lastT]; ++L[0]; if (sOk) ++L[1]; if (mOk) ++L[2]; }
        auto& u = gdUidBad[o.uid]; ++u.second; if (!sOk) { ++u.first; ++gdOff; }
        static const char* const envAllUid = std::getenv("TSGD_ALLUID");
        if (const char* da = envAllUid) { static long long shownA = 0; static const long long lo = [] { const char* e = std::getenv("TSGD_ALLLO"); return e ? std::atoll(e) : 0LL; }(), hi = [] { const char* e = std::getenv("TSGD_ALLHI"); return e ? std::atoll(e) : (1LL << 60); }(); if (o.uid == std::atoi(da) && lastT >= lo && lastT <= hi && shownA < 4000) { ++shownA; long long rowT = -1; int rowOn = -1; { const auto oi = gdOnTr.find(o.uid); if (oi != gdOnTr.end()) { const auto& ov = oi->second; size_t lo2 = 0, hi2 = ov.size(); while (lo2 < hi2) { const size_t m2 = (lo2 + hi2) / 2; if (ov[m2].first <= lastT) lo2 = m2 + 1; else hi2 = m2; } if (lo2 > 0) { rowT = ov[lo2 - 1].first; rowOn = ov[lo2 - 1].second; } } } std::printf("tsgdall: uid %d layer %lld shadow (%.3f, %.3f) game (%.3f, %.3f) row tick %lld on %d flight end %lld\n", o.uid, lastT, S.x, S.y, gx, gy, rowT, rowOn, gdTrEnd); } }
        static const char* const envGdUid = std::getenv("TSGD_UID");
        if (const char* du = envGdUid) { static int shown = 0; if (o.uid == std::atoi(du) && !sOk && shown < 12) { ++shown; std::printf("trigshadowgd: uid %d layer %lld group bits %llx game bits %llx: shadow (%.3f, %.3f) model (%.3f, %.3f) game (%.3f, %.3f)\n", o.uid, lastT, (unsigned long long)bits, (unsigned long long)gdMaskAt(lastT), S.x, S.y, o.x, o.y, gx, gy); } }
    }

    long long supSkipNoDir = 0, supSkipBits = 0, supSkipFb = 0, supSkipX = 0;
    long long fbTol = [] { const char* e = std::getenv("TSGD_FBTOL"); return e ? std::atoll(e) : 0LL; }();
    bool gdPathOk(double groupX, uint64_t bits, const uint16_t* fb) {
        if (gdDir.empty()) { ++supSkipNoDir; return false; }
        gdLoad();
        if (bits != gdMaskAt(lastT)) { ++supSkipBits; return false; }
        for (size_t b = 0; b < gdEntry.size() && b < (size_t)kTouchBits; ++b)
            if (((bits >> b) & 1ull) && std::llabs((long long)fb[b] - gdEntry[b]) > fbTol) { ++supSkipFb; static const bool fbDbg = std::getenv("TSGD_FBDBG") != nullptr; if (fbDbg && supSkipFb <= 12) std::printf("trigsupply: layer %lld box bit %zu: the group's entry tick %d, the game's %lld\n", lastT, b, (int)fb[b], gdEntry[b]); return false; }
        static const long long shift = [] { const char* e = std::getenv("TSGD_SHIFT"); return e ? std::atoll(e) : 0LL; }();
        const auto xi = gdX.find(lastT + shift);
        if (xi == gdX.end() || std::fabs(xi->second - groupX) > 0.5) {
            ++supSkipX;
            static const bool xDbg = std::getenv("TSGD_XDBG") != nullptr;
            if (xDbg && supSkipX <= 8) std::printf("trigsupply: layer %lld group x %.4f, the game's x at row %lld: %s %.4f\n", lastT, groupX, lastT + shift, xi == gdX.end() ? "none" : "row", xi == gdX.end() ? 0.0 : xi->second);
            return false;
        }
        return true;
    }
    bool gdPlace(int uid, long long tick, double& gx, double& gy) {
        const auto bi = base->byUid.find(uid);
        if (bi == base->byUid.end()) return false;
        gx = init[bi->second].x; gy = init[bi->second].y;
        const auto it = gdTr.find(uid);
        if (it != gdTr.end()) {
            const auto& v = it->second;
            size_t lo = 0, hi = v.size();
            while (lo < hi) { const size_t m = (lo + hi) / 2; if (v[m][0] <= (double)tick) lo = m + 1; else hi = m; }
            if (lo > 0) { gx = v[lo - 1][1]; gy = v[lo - 1][2]; }
        }
        return true;
    }

    void supplyNote(int uid, double ocx, double ocy, double odcx, double odcy, double ncx, double ncy, double ndcx, double ndcy,
                    double olx, double oly, double slx, double sly) {
        SupStat& s = supStat[uid];
        ++s.n; ++supN;
        static const char* const tsupUid = std::getenv("TSUP_UID");
        if (const char* du = tsupUid) {
            static int shown = 0;
            if (uid == std::atoi(du) && shown < 400 && !pend.empty()) { ++shown; std::printf("tsup: layer %lld frame %d rev %d parent %s groupX %.4f shadow(%.4f, %.4f) model(%.4f, %.4f) supplied dc(%.4f, %.4f) model dc(%.4f, %.4f)\n", lastT, dbgFrame, dbgRev, pend.back().parent ? "yes" : "NONE", pend.back().x, slx, sly, olx, oly, ndcx, ndcy, odcx, odcy); }
        }
        if (ocx == ncx && ocy == ncy) { ++s.posExact; ++supExact; }
        if ((float)ocx == (float)ncx && (float)ocy == (float)ncy) { ++s.posF; ++supF; }
        if (odcx == ndcx && odcy == ndcy) { ++s.dExact; ++supDExact; }
        s.maxPos = std::max(s.maxPos, std::max(std::fabs(ocx - ncx), std::fabs(ocy - ncy)));
        s.maxD = std::max(s.maxD, std::max(std::fabs(odcx - ndcx), std::fabs(odcy - ndcy)));
        if (!pend.empty() && gdPathOk(pendCur().x, pendCur().bits, pendCur().fb)) {
            double gtx, gty, gpx, gpy;
            if (gdPlace(uid, lastT, gtx, gty) && gdPlace(uid, lastT - 1, gpx, gpy)) {
                auto near = [](double ax, double ay, double bx, double by) { return std::max(std::fabs(ax - bx), std::fabs(ay - by)) <= 0.01; };
                ++s.gdN;
                if (near(olx, oly, gtx, gty)) ++s.oldT;
                if (near(slx, sly, gtx, gty)) ++s.shT;
                if (near(olx, oly, gpx, gpy)) ++s.oldP;
                if (near(slx, sly, gpx, gpy)) { ++s.shP; if (!near(slx, sly, gtx, gty)) ++s.shPOnly; }
            }
        }
    }

    bool reportFull = false;
    void supplyPrint(bool full) const {
        std::printf("trigsupply: parents of new keys: %lld picked among the timelines told only this group's own touches (entered at the same ticks), %lld fell back to the nearest in x (the old pick)\n", parentOwnHistory, parentFallback);
        std::printf("trigsupply: parents of new keys: %lld took the timeline their first member was stepped in (before the pick above)\n", parentByWorld);
        if (savedLayers || restoredLayers) std::printf("trigsupply: --ladderprefix: %lld layers' timelines kept by a save, %lld given back to a resumed attempt\n", savedLayers, restoredLayers);
        std::printf("trigsupply: x-crossing split: %lld timelines stepped for a group with crossing counts; %lld had passed fewer running triggers than the group has crossed, %lld more\n", crossSteps.load(), crossShort.load(), crossOver.load());
        std::printf("trigsupply: vertical-channel crossings that waited because the step had no world y (frame 0, a group of many states): %lld\n", (long long)gdtrig::g_vertWaitsY.load());
        if (take) std::printf("trigsupply: take-over: %lld layers took their parents over, %lld layers copied (a key the previous layer lacks)\n", takeLayers, takeCopyLayers);
        std::printf("trigsupply: movers collected at the shadow's place (the model's own place was outside the window): %lld\n", (long long)g_supHitAdded.load());
        if (supIx_.calls) std::printf("trigsupply: the windows' movers by x: %lld calls read %lld of the timeline's pages again (%.2f a call; %zu pages hold a supplied object), %lld arrays; %lld pages opened for their range (%.2f a call); %lld calls checked against the scan\n", supIx_.calls, supIx_.pagesRead, (double)supIx_.pagesRead / (double)supIx_.calls, supIx_.page.size(), supIx_.arrays, supIx_.pagesOpened, (double)supIx_.pagesOpened / (double)supIx_.calls, supIx_.checked);
        if (supCamBlind && !supN) std::printf("trigsupply: no mover-tick supplied; %lld group steps left on the model's placement: a Move locked to the camera stepped with a camera the model was not certain of\n", supCamBlind.load());
        if (!supN) return;
        std::printf("trigsupply: %lld supplied mover-ticks in %lld group steps: position bit-equal to the model's placement for %lld (%.3f%%), equal as float for %lld (%.3f%%), dcx / dcy bit-equal for %lld (%.3f%%)\n",
                    supN, supGroupsDone, supExact, 100.0 * (double)supExact / (double)supN, supF, 100.0 * (double)supF / (double)supN, supDExact, 100.0 * (double)supDExact / (double)supN);
        if (supCamBlind.load()) std::printf("trigsupply: %lld group steps left on the model's placement: a Move locked to the camera stepped with a camera the model was not certain of\n", supCamBlind.load());
        if (supGround) std::printf("trigsupply: %lld mover-ticks left on the model's placement: GD's rect of the mover lies wholly below y = 0 (its top is raised to 0, so the rect's centre is not the position)\n", supGround);
        std::printf("trigsupply: not held against the game's rows: no --trigshadowgd %lld, touch latch is not the game's %lld, box entry ticks differ %lld, the group's x is not the game's %lld\n", supSkipNoDir, supSkipBits, supSkipFb, supSkipX);
        if (!full) {
            long long differ = 0; double mp = 0.0, md = 0.0; int mpU = -1, mdU = -1;
            for (const auto& kv : supStat) {
                const SupStat& s = kv.second;
                if (s.posExact != s.n || s.dExact != s.n) ++differ;
                if (s.maxPos > mp) { mp = s.maxPos; mpU = kv.first; }
                if (s.maxD > md) { md = s.maxD; mdU = kv.first; }
            }
            std::printf("trigsupply:   %zu uids, %lld of them not bit-equal to the model's placement on every tick; max |pos diff| %.6f (uid %d), max |dc diff| %.6f (uid %d); one line a uid in the last report or with --trigshadowreportfull\n",
                        supStat.size(), differ, mp, mpU, md, mdU);
            return;
        }
        for (const auto& kv : supStat) {
            const SupStat& s = kv.second;
            std::printf("trigsupply:   uid %d: %lld ticks, position equal %lld (as float %lld), dc equal %lld, max |pos diff| %.6f, max |dc diff| %.6f", kv.first, s.n, s.posExact, s.posF, s.dExact, s.maxPos, s.maxD);
            if (s.gdN) std::printf(" | vs the game's rows on its path (%lld): model = row t %lld, row t-1 %lld; shadow = row t %lld, row t-1 %lld (only t-1: %lld)", s.gdN, s.oldT, s.oldP, s.shT, s.shP, s.shPOnly);
            std::printf("\n");
        }
    }

    std::atomic<long long> evFedNodes{0}, evNotAncestor{0}, evListenerCalls{0};

    long long evcCause[2][5][3] = {};

    static int evChainDiffer(uint64_t a, uint64_t b, long long now, size_t* edges, bool* lastKindDiff) {
        if (a == b) return 0;
        std::map<int, std::vector<std::pair<long long, int>>> t[2];
        for (int s = 0; s < 2; ++s) {
            std::vector<gdev::EvNode> chain;
            evChain(s ? b : a, 0, chain);
            for (size_t i = chain.size(); i-- > 0;)
                for (const int e : chain[i].events)
                    if (gdev::isTapTok(e)) t[s][(e - gdev::kTapTok) >> 2].push_back({chain[i].step, (e - gdev::kTapTok) & 3});
        }
        std::set<int> ids;
        for (int s = 0; s < 2; ++s) for (const auto& kv : t[s]) { ids.insert(kv.first); edges[s] += kv.second.size(); }
        bool differ = false, counts = false; long long newest = std::numeric_limits<long long>::min();
        for (const int id : ids) {
            const auto &u = t[0][id], &v = t[1][id];
            if (!u.empty() && !v.empty() && u.back().second != v.back().second) *lastKindDiff = true;
            const auto presses = [](const std::vector<std::pair<long long, int>>& w) { size_t n = 0; for (const auto& x : w) if (x.second == 1) ++n; return n; };
            if (presses(u) != presses(v)) counts = true;
            size_t k = 0; while (k < u.size() && k < v.size() && u[k] == v[k]) ++k;
            if (k == u.size() && k == v.size()) continue;
            differ = true;
            if (k < u.size()) newest = std::max(newest, u.back().first);
            if (k < v.size()) newest = std::max(newest, v.back().first);
        }
        return counts ? 1 : !differ ? 4 : (now - newest <= gdev::g_tapWinTicks ? 2 : 3);
    }
    long long evcLast[2][2] = {};
    long long evcCnt[2][2][2] = {}, evcEdgeOff = 0;

    mutable std::map<int, std::pair<long long, double>> evcHitUid;
    std::unordered_set<int> evcSolid; long long evcHit[3] = {}, evcHitCam[3] = {}, evcHitCause[2][5][2] = {}; double evcHitWorst = 0;
    int evcHitClass(const gdtrig::TrigShadow& a, const gdtrig::TrigShadow& b, double* worst) const {
        int c = 2;
        for (size_t i = 0; i < a.objs.size() && i < b.objs.size(); ++i) {
            const gdtrig::ObjState& u = a.objs[i]; const gdtrig::ObjState& v = b.objs[i];
            if (!evcSolid.count(u.uid)) continue;
            const double d = std::max(std::fabs(u.x - v.x), std::fabs(u.y - v.y));
            if (d > 0) { c = 0; *worst = std::max(*worst, d); auto& w = evcHitUid[u.uid]; ++w.first; w.second = std::max(w.second, d); }
            else if (c == 2 && (u.rot != v.rot || u.counter != v.counter || u.blind != v.blind || u.asx != v.asx || u.asy != v.asy || u.osx != v.osx || u.osy != v.osy)) c = 1;
        }
        return c;
    }
    long long evcPendBase = 0, evcPendGroups = 0;
    long long evcNoWorld = 0;
    long long evcKind[3] = {}, evcKindDiff[3] = {};
    long long evcGroups = 0, evcLines = 0, evcSat = 0, evcDiff = 0, evcDiffSat = 0, evcNoLine = 0, evcPlaceDiff = 0, evcCamDiff = 0; double evcWorst = 0; std::map<std::string, long long> evcWhy;

    struct EvOwn { std::shared_ptr<gdtrig::TrigShadow> sh; uint64_t told = 0, evtold = 0; dp::gdcam::CamState cam; int depth = 0; bool truth = false; };
    static constexpr int kEvcDepth = 16;
    std::map<std::pair<uint64_t, uint64_t>, EvOwn> evOwnPrev, evOwnCur; long long evcCarried = 0, evcCarriedDiff = 0;
    long long evcFormLines = 0, evcFormPlaces = 0, evcFormNoTruth = 0; std::map<int, std::pair<long long, double>> evcFormUid; mutable double evcFormWorst = 0;
    void countFormOn(gdtrig::TrigShadow& S, const EvAlt& a) const {
        for (const gdtrig::CountForm& f : gdtrig::g_countForms) {
            if (a.tn[f.slot] < f.thresh) continue;
            for (const gdtrig::TapMove& m : f.moves) { const double w = gdtrig::countFormShare(m, a.ta[f.slot] + gdtrig::countFormMoveLat());
                for (int uid : m.uids) { const auto it = S.byUid.find(uid); if (it != S.byUid.end()) { gdtrig::ObjState& o = S.objs.mut((size_t)it->second); o.x += m.dx * w; o.y += m.dy * w; } } }
            if (a.ta[f.slot] + gdtrig::countFormTogLat() > 0) {
                for (int uid : f.onUids) { const auto it = S.byUid.find(uid); if (it != S.byUid.end()) S.objs.mut((size_t)it->second).counter = 0; }
                for (int uid : f.offUids) { const auto it = S.byUid.find(uid); if (it != S.byUid.end()) S.objs.mut((size_t)it->second).counter = -1; }
            }
        }
    }
    void evCanonVerify(const Pending& p, const gdtrig::TrigShadow& g, const dp::gdcam::CamState& gcam, double wx, double wy) {
        ++evcGroups;
        const gdtrig::Hash2 hg = g.contentHash();
        if (lastT != evcCurT) { evcPrevT = evcCurT; evcCurT = lastT; }
        uint64_t parKey = 0; bool hasPar = false;
        for (const auto& kv : prev) if (&kv.second == p.parent) { parKey = kv.first; hasPar = true; break; }
        evcHist[{evcCurT, p.key}] = {parKey, hasPar ? evcPrevT : -1, hg.a, p.evg, p.x, p.cross0, p.cross1, p.frame, evcWatchY(g)};
        for (const EvAlt& a : p.alts) {
            const auto wi = prev.find(a.world);
            if (wi == prev.end() || !wi->second.sh) { ++evcNoLine; continue; }
            ++evcLines; if (a.sat) ++evcSat;
            const int kind = a.evg != p.evg ? 2 : (p.parent == &wi->second ? 0 : 1);
            ++evcKind[kind];

            const bool form = !gdtrig::g_countForms.empty();
            uint64_t ck = a.evKey, cp = a.pk;
            if (form) { ck = a.evg; cp = 0; std::lock_guard<std::mutex> lk(gdev::g_evChainMu); const auto it = gdev::g_evChain.find(a.evg); if (it != gdev::g_evChain.end()) cp = it->second.prev; }
            auto ow = evOwnPrev.find({a.world, ck}); if (ow == evOwnPrev.end()) ow = evOwnPrev.find({a.world, cp});
            Line from = wi->second; int depth = 0;
            if (ow != evOwnPrev.end()) { from.sh = ow->second.sh; from.told = ow->second.told; from.evtold = ow->second.evtold; from.cam = ow->second.cam; depth = ow->second.depth; ++evcCarried; }
            gdtrig::TrigShadow z(*from.sh);
            Pending q = p; q.parent = &from; q.evg = a.evg;
            gdev::g_feedCountTaps = true; feed(z, q, from.told); gdev::g_feedCountTaps = false;
            setCamAt(z, lastT);
            dp::gdcam::CamState zc = from.cam;
            if (camModelOn) camModelStep(z, zc, p.x, p.frame, &p.live, true, p.camTouch);
            z.step(lastT, wx, wy);
            if (camModelOn) camModelAfter(z, zc);
            const gdtrig::Hash2 hz = z.contentHash();
            const bool truth = !form || (ow != evOwnPrev.end() ? ow->second.truth : (a.tn[gdtrig::g_countForms[0].slot] == 0));
            const bool cam = !camModelOn || dp::gdcam::camSame(zc, gcam);
            if (form || depth + 1 < kEvcDepth) evOwnCur.emplace(std::make_pair(p.key, ck), EvOwn{std::make_shared<gdtrig::TrigShadow>(z), p.bits, a.evg, zc, depth + 1, truth});
            if (hz.a == hg.a && hz.b == hg.b && cam) continue;
            std::unique_ptr<gdtrig::TrigShadow> formed;
            if (form && !truth) { ++evcFormNoTruth; continue; }
            if (form) { formed = std::make_unique<gdtrig::TrigShadow>(g); countFormOn(*formed, a); ++evcFormLines; }
            if (depth > 0) ++evcCarriedDiff;
            ++evcDiff; ++evcKindDiff[kind]; if (a.sat) ++evcDiffSat; if (!cam) ++evcCamDiff;
            bool moved = false;
            for (size_t i = 0; i < g.objs.size() && i < z.objs.size(); ++i) { const double d = std::max(std::fabs(g.objs[i].x - z.objs[i].x), std::fabs(g.objs[i].y - z.objs[i].y)); if (d > 0) { moved = true; evcWorst = std::max(evcWorst, d); } }
            if (moved) ++evcPlaceDiff;
            if (moved && kind == 1 && hasPar) {
                evcTrace(a.world, parKey);
                evcLockEnsure();
                long long lk = 0, other = 0;
                for (size_t i = 0; i < g.objs.size() && i < z.objs.size(); ++i) if (evcSolid.count(g.objs[i].uid) && (g.objs[i].x != z.objs[i].x || g.objs[i].y != z.objs[i].y)) { if (evcLockUids.count(g.objs[i].uid)) ++lk; else ++other; }
                if (lk + other) ++evcLockCase[!other ? 0 : lk ? 1 : 2]; evcLockObj[0] += lk; evcLockObj[1] += other;
                if (evcSamples < 12) {
                    ++evcSamples; std::printf("evc309: t=%lld x=%.1f", (long long)lastT, p.x);
                    int n = 0; for (size_t i = 0; i < g.objs.size() && i < z.objs.size() && n < 4; ++i) if (g.objs[i].x != z.objs[i].x || g.objs[i].y != z.objs[i].y) { ++n; std::printf(" | uid %d group's %.2f,%.2f own %.2f,%.2f", g.objs[i].uid, (double)g.objs[i].x, (double)g.objs[i].y, (double)z.objs[i].x, (double)z.objs[i].y); }
                    std::printf("\n");
                }
            }
            const char* why = g.worldDiff(z);
            ++evcWhy[why ? why : (cam ? "(hash only)" : "camera")];
            bool parentsDiffer = false;
            if (p.parent && p.parent->sh && p.parent != &wi->second) { const gdtrig::Hash2 pa = p.parent->sh->contentHash(), pb = wi->second.sh->contentHash(); parentsDiffer = pa.a != pb.a || pa.b != pb.b || (camModelOn && !dp::gdcam::camSame(p.parent->cam, wi->second.cam)); }
            else if (!p.parent) parentsDiffer = true;
            const bool contentSame = hz.a == hg.a && hz.b == hg.b;
            size_t edges[2] = {};
            bool lastKind = false;
            const int how = evChainDiffer(a.evg, p.evg, (long long)lastT, edges, &lastKind);
            if (how == 1 && edges[0] == edges[1]) ++evcLast[lastKind ? 1 : 0][a.heldDiff ? 1 : 0];
            ++evcCause[parentsDiffer ? 1 : 0][how][contentSame ? 0 : (moved ? 1 : 2)];
            const int hit = evcHitClass(formed ? *formed : g, z, &evcHitWorst);
            if (form && hit == 0) {
                double w = 0.0;
                for (size_t i = 0; i < formed->objs.size() && i < z.objs.size(); ++i) { const gdtrig::ObjState &u = formed->objs[i], &v = z.objs[i]; if (!evcSolid.count(u.uid)) continue; const double d = std::max(std::fabs(u.x - v.x), std::fabs(u.y - v.y)); w = std::max(w, d); if (d > 0.01) { auto& e = evcFormUid[u.uid]; ++e.first; e.second = std::max(e.second, d); } }
                if (w > 0.01) ++evcFormPlaces; evcFormWorst = std::max(evcFormWorst, w); }
            ++evcHit[hit]; if (!cam) ++evcHitCam[hit]; if (hit < 2) ++evcHitCause[parentsDiffer ? 1 : 0][how][hit];
            if (hit == 0 && kind == 1 && hasPar) {
                evcHitTrace(a.world, parKey);
                if (evcHitAt < 16) {
                    ++evcHitAt;
                    const auto ga = evcHist.find({evcPrevT, parKey}), ow = evcHist.find({evcPrevT, a.world});
                    if (ga != evcHist.end() && ow != evcHist.end())
                        std::printf("evchitat: layer %lld group x %.3f q %u/%u watch %.3f own-step %.3f | parent line x %.3f q %u/%u watch %.3f | own line x %.3f q %u/%u watch %.3f\n", (long long)lastT, p.x, p.cross0, p.cross1, evcWatchY(g), evcWatchY(z), ga->second.x, ga->second.q0, ga->second.q1, ga->second.watch, ow->second.x, ow->second.q0, ow->second.q1, ow->second.watch);
                }
            }
            if (how == 1) { ++evcCnt[edges[0] == edges[1] ? 1 : 0][a.keyDiff ? 1 : 0][a.sat ? 1 : 0]; if (edges[0] != a.edges) ++evcEdgeOff; }
        }
    }

    struct EvcRec { uint64_t parKey = 0; long long parT = -1; uint64_t hash = 0, evg = 0; double x = 0; uint32_t q0 = 0, q1 = 0; int frame = 0; double watch = std::nan(""); };
    int evcWatchUid = -2; std::map<std::string, long long> evcHitSplit; int evcHitShown = 0, evcHitAt = 0;
    double evcWatchY(const gdtrig::TrigShadow& z) {
        if (evcWatchUid == -2) { const char* e = std::getenv("EVC_WATCH_UID"); evcWatchUid = e ? std::atoi(e) : -1; }
        const auto it = z.byUid.find(evcWatchUid);
        return it == z.byUid.end() ? std::nan("") : z.objs[it->second].y;
    }

    void evcHitTrace(uint64_t ka, uint64_t kb) {
        std::vector<std::pair<EvcRec, EvcRec>> path; std::vector<long long> at;
        long long ta = evcPrevT, tb = evcPrevT;
        while (!(ka == kb && ta == tb)) {
            const auto a = evcHist.find({ta, ka}), b = evcHist.find({tb, kb});
            if (a == evcHist.end() || b == evcHist.end()) { ++evcHitSplit["no common line found"]; return; }
            path.push_back({a->second, b->second}); at.push_back(ta);
            ka = a->second.parKey; ta = a->second.parT; kb = b->second.parKey; tb = b->second.parT;
        }
        if (path.empty()) { ++evcHitSplit["one parent line"]; return; }
        size_t i = path.size();
        while (i > 0 && path[i - 1].first.watch == path[i - 1].second.watch) --i;
        std::string s = "split by" + evcInputs(path.back().first, path.back().second) + "; the watched object first differs ";
        if (i == 0) s += "nowhere on the way";
        else s += std::to_string(path.size() - i) + " layers below, there by" + evcInputs(path[i - 1].first, path[i - 1].second);
        ++evcHitSplit[s];
        if (evcHitShown < 4 && i > 0) {
            ++evcHitShown;
            for (size_t j = path.size(); j-- > 0 && j + 4 > i - 1;) std::printf("evchitpath: layer %lld a x %.4f q %u/%u y %.3f | b x %.4f q %u/%u y %.3f\n", at[j], path[j].first.x, path[j].first.q0, path[j].first.q1, path[j].first.watch, path[j].second.x, path[j].second.q0, path[j].second.q1, path[j].second.watch);
        }
    }
    std::map<std::pair<long long, uint64_t>, EvcRec> evcHist; long long evcCurT = -1, evcPrevT = -1; int evcSamples = 0; std::map<std::string, long long> evcSplit;
    static std::string evcInputs(const EvcRec& a, const EvcRec& b) {
        std::string s;
        if (a.x != b.x) s += " x";
        if (a.q0 != b.q0 || a.q1 != b.q1) s += " crossings";
        if (a.evg != b.evg) s += " chain";
        if (a.frame != b.frame) s += " frame";
        return s.empty() ? " none" : s;
    }

    bool evcLockInit = false; std::unordered_set<int> evcLockUids; std::vector<std::pair<int, double>> evcLockTrig;
    std::unordered_map<uint32_t, uint64_t> evcDig; long long evcOffGroups = 0, evcBGroups = 0, evcBLayers = 0, evcBMax = 0;
    long long evcLockCase[3] = {}, evcLockObj[2] = {};
    long long evcLkGroups = 0, evcLkMembers = 0, evcLkDistinct = 0, evcLkMaxDistinct = 0, evcLkApart = 0; double evcLkSpread = 0, evcLkMaxSpread = 0;
    std::map<int, std::pair<long long, std::set<float>>> evcCross;

    double lockXFirst = std::nan(""); const void* lockXFor = nullptr;
    double lockXFrom() {
        if (!base) ensure();
        if (!base) return std::numeric_limits<double>::infinity();
        if (lockXFor != (const void*)base.get()) { lockXFor = (const void*)base.get(); lockXFirst = std::numeric_limits<double>::infinity(); for (const auto& t : base->triggers()) if (t.lockPX) lockXFirst = std::min(lockXFirst, t.cx); }
        return lockXFirst;
    }
    void evcLockEnsure() {
        if (evcLockInit || !base) return;
        evcLockInit = true;
        std::set<int> targets;
        for (const auto& t : base->triggers()) if (t.lockPX || t.lockPY) { targets.insert(t.target); evcLockTrig.push_back({t.uid, t.cx}); }
        for (const int g : targets) { const auto mi = base->members.find(g); if (mi == base->members.end()) continue; for (const size_t i : mi->second) evcLockUids.insert(base->objs[i].uid); }
    }
    template <class States, class Arena> void evcLockCensus(const States& cur, const std::vector<uint32_t>& groupOf, size_t ngroups, const Arena& arena, long long t) {
        evcLockEnsure();
        if (evcLockTrig.empty() || cur.empty()) return;
        {
            std::set<std::pair<uint32_t, uint64_t>> pairs; std::map<uint32_t, std::set<uint64_t>> per;
            for (size_t i = 0; i < cur.size(); ++i) {
                const uint32_t node = cur[i].parent;
                uint64_t dg = 0;
                if (node < arena.size()) { const auto it = evcDig.find(arena[node].parent()); if (it != evcDig.end()) dg = it->second; }
                const float x = (float)cur[i].xAbs, dx = (float)cur[i].dx;
                if (dx > 0.f) for (const auto& tr : evcLockTrig) if ((double)(x - dx) < tr.second && (double)x >= tr.second) { uint32_t b = 0; std::memcpy(&b, &x, 4); dg = gdtrig::wkMix(dg, ((uint64_t)(uint32_t)tr.first << 32) | b); }
                evcDig[node] = dg;
                pairs.insert({groupOf[i], dg}); per[groupOf[i]].insert(dg);
            }
            evcOffGroups += (long long)ngroups; evcBGroups += (long long)pairs.size(); ++evcBLayers;
            for (const auto& kv : per) evcBMax = std::max(evcBMax, (long long)kv.second.size());
            (void)t;
        }
        double first = evcLockTrig[0].second; for (const auto& t : evcLockTrig) first = std::min(first, t.second);
        std::vector<std::set<float>> xs(ngroups); std::vector<long long> n(ngroups, 0);
        for (size_t i = 0; i < cur.size(); ++i) {
            const float x = (float)cur[i].xAbs, dx = (float)cur[i].dx;
            if (dx > 0.f) for (const auto& t : evcLockTrig) if ((double)(x - dx) < t.second && (double)x >= t.second) { auto& c = evcCross[t.first]; ++c.first; c.second.insert(x); }
            if ((double)x > first) { xs[groupOf[i]].insert(x); ++n[groupOf[i]]; }
        }
        for (size_t j = 0; j < ngroups; ++j) {
            if (xs[j].empty()) continue;
            const double sp = (double)*xs[j].rbegin() - (double)*xs[j].begin();
            ++evcLkGroups; evcLkMembers += n[j]; evcLkDistinct += (long long)xs[j].size(); evcLkMaxDistinct = std::max(evcLkMaxDistinct, (long long)xs[j].size());
            evcLkSpread += sp; evcLkMaxSpread = std::max(evcLkMaxSpread, sp); if (xs[j].size() > 1) ++evcLkApart;
        }
    }
    void evcTrace(uint64_t ka, uint64_t kb) {
        std::vector<std::pair<EvcRec, EvcRec>> path;
        long long ta = evcPrevT, tb = evcPrevT;
        while (!(ka == kb && ta == tb)) {
            const auto a = evcHist.find({ta, ka}), b = evcHist.find({tb, kb});
            if (a == evcHist.end() || b == evcHist.end()) { ++evcSplit["no common line found"]; return; }
            path.push_back({a->second, b->second});
            ka = a->second.parKey; ta = a->second.parT; kb = b->second.parKey; tb = b->second.parT;
        }
        if (path.empty()) { ++evcSplit["one parent line"]; return; }
        size_t i = path.size();
        while (i > 0 && path[i - 1].first.hash == path[i - 1].second.hash) --i;
        std::string s = "split by" + evcInputs(path.back().first, path.back().second) + "; contents first differ ";
        if (i == 0) s += "nowhere on the way (camera or another state alone)";
        else s += std::to_string(path.size() - i) + " layers below, there by" + evcInputs(path[i - 1].first, path[i - 1].second) + " (split at layer " + std::to_string(ta) + ")";
        ++evcSplit[s];
    }

    auto namedParent(uint64_t lk, const GroupIn& in) {
        auto it = prev.find(lk);
        if (!in.hasWorld) return it;
        if (in.own) { const auto wi = prev.find(in.world); if (wi != prev.end()) return wi; }
        if (it != prev.end()) {
            if (!(gdev::g_evCanon || gdev::g_evOrderKey) || !in.evg || it->second.evtold == in.evg) return it;
            std::vector<gdev::EvNode> chain;
            if (evChain(in.evg, it->second.evtold, chain)) return it;
            if (gdev::g_evOrderKey && dropToldInOrder(chain, it->second.evtold)) return it;
            const auto wi = prev.find(in.world);
            return wi != prev.end() ? wi : it;
        }
        return prev.find(in.world);
    }

    bool dropToldInOrder(std::vector<gdev::EvNode>& chain, uint64_t toldDig) const {
        std::vector<gdev::EvNode> told;
        evChain(toldDig, 0, told);
        if (told.empty() || told.size() > chain.size()) return false;
        if (told.back().prev != chain.back().prev) return false;
        for (size_t i = 0; i < told.size(); ++i) {
            const gdev::EvNode &a = chain[chain.size() - 1 - i], &b = told[told.size() - 1 - i];
            if (a.events != b.events) return false;
            if (a.step != b.step) for (const int e : a.events) {
                if (gdev::isTapTok(e)) continue;
                const auto w = evTicks.find(e);
                if (w == evTicks.end() || w->second < 0 || lastT - std::min(a.step, b.step) <= w->second + 1) return false;
            }
        }
        chain.resize(chain.size() - told.size());
        return true;
    }

    static bool evChain(uint64_t evg, uint64_t toldDig, std::vector<gdev::EvNode>& chain) {
        bool reached = toldDig == 0;
        {
            std::lock_guard<std::mutex> lk(gdev::g_evChainMu);
            uint64_t d = evg;
            for (; d != 0 && chain.size() < 4096; ) {
                if (d == toldDig) { reached = true; break; }
                const auto it = gdev::g_evChain.find(d);
                if (it == gdev::g_evChain.end()) break;
                chain.push_back(it->second);
                d = it->second.prev;
            }
            if (!reached && d != 0 && chain.size() >= 4096) dp::guardHit("trigshadow_live feedEvents: the event-chain walk", 4096, "the events a node was told of were cut");
        }
        return reached;
    }

    using FedEvents = std::vector<std::pair<long long, std::vector<int>>>;
    static FedEvents fedEvents(const gdtrig::TrigShadow& S, uint64_t evg, uint64_t toldDig) {
        FedEvents r;
        if (evg == 0 || evg == toldDig || !(S.eventsFed() || S.groupTogglesFed() || gdev::g_collFed || !gdev::g_orbTokUids.empty() || !gdev::g_pickTokUids.empty())) return r;
        std::vector<gdev::EvNode> chain; evChain(evg, toldDig, chain);
        r.reserve(chain.size()); for (const gdev::EvNode& n : chain) r.push_back({n.step, n.events});
        return r;
    }
    void feedEvents(gdtrig::TrigShadow& S, const Pending& p, uint64_t toldDig, bool inOrder) {
        if (p.evg == 0 || p.evg == toldDig || !(S.eventsFed() || S.groupTogglesFed() || gdev::g_collFed || !gdev::g_orbTokUids.empty() || !gdev::g_pickTokUids.empty())) return;
        std::vector<gdev::EvNode> chain;
        const bool reached = evChain(p.evg, toldDig, chain);
        if (!reached) ++evNotAncestor;

        if (!reached && gdev::g_evOrderKey) dropToldInOrder(chain, toldDig);
        long long lastStep = std::numeric_limits<long long>::min();
        const long long raisedBefore = S.eventsRaised;
        struct Tally { std::atomic<long long>& n; const gdtrig::TrigShadow& z; long long b; ~Tally() { n += z.eventsRaised - b; } } tally{evListenerCalls, S, raisedBefore};
        for (size_t i = chain.size(); i-- > 0;) {
            const gdev::EvNode& n = chain[i];
            if (!inOrder && n.step != lastStep) { S.endEventStep(); lastStep = n.step; }
            for (const int e : n.events) {
                if (gdev::isOrbTok(e)) {
                    const size_t oi = (size_t)((e - gdev::kOrbTok) >> 2); const bool button = ((e - gdev::kOrbTok) & 1) != 0, before = ((e - gdev::kOrbTok) & 2) != 0;
                    if (oi >= gdev::g_orbTokUids.size()) continue;
                    if (inOrder) S.addTouchEvent(n.step - (before ? 1 : 0) + evShift, gdev::g_orbTokUids[oi], button); else S.fireTouchLate(gdev::g_orbTokUids[oi], button);
                    ++evFedNodes; ++orbTokFed;
                    if (gdev::g_orbDbgUid >= 0) gdev::orbDbgOnce(inOrder ? "fed-replay" : "fed", gdev::g_orbTokUids[oi], (long long)n.step, before ? 1 : 0);
                    continue;
                }
                if (gdev::isPickTok(e)) {
                    const size_t pi = (size_t)(e - gdev::kPickTok);
                    if (pi >= gdev::g_pickTokUids.size()) continue;
                    if (inOrder) S.addTouchEvent(n.step + evShift, gdev::g_pickTokUids[pi], false); else S.fireTouchLate(gdev::g_pickTokUids[pi], false);
                    ++evFedNodes; ++pickTokFed;
                    continue;
                }
                if (gdev::isCollTok(e)) {
                    const size_t slot = (size_t)((e - gdev::kCollTok) >> 1);
                    if (slot >= gdev::g_collIds.size()) continue;
                    if (inOrder) S.addPlayerContact(n.step, gdev::g_collIds[slot], ((e - gdev::kCollTok) & 1) != 0); else S.playerContactLate(gdev::g_collIds[slot], ((e - gdev::kCollTok) & 1) != 0);
                    ++evFedNodes; ++collFedTokens;
                    continue;
                }
                if (gdev::isTapTok(e)) {
                    const size_t ti = (size_t)((e - gdev::kTapTok) >> 2); const int kind = (e - gdev::kTapTok) & 3;
                    if (ti >= gdtrig::g_togTable.taps.size() || !S.groupTogglesFed()) continue;
                    const gdtrig::TogTap& tp = gdtrig::g_togTable.taps[ti];
                    if (tp.countForm && !gdev::g_feedCountTaps) continue;
                    const bool on = kind == 1 ? tp.ttog == 1 : tp.ttog != 1;
                    if (inOrder) S.addGroupToggleEvent(n.step + 1, tp.target, on, tp.uid); else S.toggleGroupLate(tp.target, on, tp.uid);
                    ++evFedNodes;
                    continue;
                }
                if (inOrder) S.addGameEvent(n.step, e); else S.raiseEventLate(e);
                ++evFedNodes;
            }
        }
    }
    void feed(gdtrig::TrigShadow& S, const Pending& p, uint64_t told, bool inOrder = false) {
        feedTouch(S, p, told, inOrder);
        feedEvents(S, p, inOrder ? 0 : (p.parent ? p.parent->evtold : 0), inOrder);
    }
    void feedTouch(gdtrig::TrigShadow& S, const Pending& p, uint64_t told, bool inOrder) {
        if (!events) return;
        const uint64_t owed = p.bits & ~told;
        if (!owed) return;
        for (size_t b = 0; b < boxUid.size() && b < (size_t)kTouchBits; ++b) {
            if (!((owed >> b) & 1ull) || boxUid[b] < 0) continue;
            const bool button = b < 32 && ((p.btn >> b) & 1u) != 0;
            if (inOrder) S.addTouchEvent((long long)p.fb[b] + evShift, boxUid[b], button);
            else S.fireTouchLate(boxUid[b], button);
            ++evGiven;
            static const bool evDbg = std::getenv("TSEV_DBG") != nullptr;
            if (evDbg && evGiven <= 40) {
                long long ge = -1; if (!gdDir.empty()) { gdEntries(); if (b < gdEntry.size()) ge = gdEntry[b] > ((long long)1 << 59) ? -2 : gdEntry[b]; }
                std::printf("trigshadowev: layer %lld bit %zu uid %d fireB %d step %lld; game's first overlap tick %lld\n", lastT, b, boxUid[b], (int)p.fb[b], (long long)p.fb[b] + evShift, ge);
            }
        }

        for (size_t r = 0; r < g_rotTouchBoxes.size() && r < 32; ++r) {
            const int bit = kTouchBits + (int)r;
            if (!((owed >> bit) & 1ull)) continue;
            if (inOrder) S.addTouchEvent(lastT + evShift, g_rotTouchBoxes[r].uid, false);
            else S.fireTouchLate(g_rotTouchBoxes[r].uid, false);
            ++evGiven;
        }
    }

    dp::gdcam::CamModel camModel; bool camModelOn = false;
    std::atomic<long long> camCertain{0}, camUncertain{0};

    std::atomic<long long> camTpVoids{0}, camTpArea{0}, camTpLock{0}, camTpSupplied{0};
    void camTpVoid(gdtrig::TrigShadow& Z, dp::gdcam::CamState& cs) {
        cs.cenX = -1e30f;
        std::vector<size_t> area, lock;
        if (!Z.voidPrevCam(area, lock)) return;
        ++camTpVoids; camTpArea += (long long)area.size(); camTpLock += (long long)lock.size();
        if (area.empty() && lock.empty()) return;
        std::unordered_set<size_t> acted(area.begin(), area.end());
        acted.insert(lock.begin(), lock.end());
        for (int ix : supObj) if (ix >= 0 && acted.count((size_t)ix) && !Z.objs[(size_t)ix].blind) ++camTpSupplied;
    }

    bool camTouchDone = false, camTouchWasBound = false;
    std::vector<CamTouchEnt> camTouchBox;
    std::atomic<long long> camTouchSteps{0}, camTouchRanged{0};
    void camTouchBind() {
        if (camTouchDone) return;
        camTouchDone = true;
        camTouchBox.clear();
        if (!camModelOn || (g_camTouchEnts.empty() && !camTouchWasBound)) return;
        std::vector<std::pair<double, double>> at;
        for (const CamTouchEnt& e : g_camTouchEnts) at.push_back({e.cx, e.cy});
        const std::vector<char> bound = camModel.bindTouch(at);
        long long seeded = 0;
        for (size_t k = 0; k < bound.size(); ++k) if (bound[k]) { camTouchBox.push_back(g_camTouchEnts[k]); seeded += g_camTouchEnts[k].seeded ? 1 : 0; }
        camTouchWasBound = !camTouchBox.empty();
        if (!g_camTouchEnts.empty()) std::printf("camtouchrot: %zu of the queue's %zu touch Rotate Gameplay trigger(s) are held per timeline (%lld spent in the anchor's seed); the camera X is unknown from x %.1f\n",
                                                  camTouchBox.size(), g_camTouchEnts.size(), seeded, camModel.unknownMinX);
    }

    void camTouchRow(dp::gdcam::CamState& cs, double wx, double wy) {
        for (const CamTouchEnt& e : camTouchBox) if (std::fabs(wx - e.cx) <= e.hw + 15.0 && std::fabs(wy - e.cy) <= e.hh + 15.0) cs.touchLatch = true;
    }

    void camTouchRange(dp::gdcam::CamState& cs, double x, int frame, bool spentOnly) {
        if (cs.touchLatch) return;
        for (const CamTouchEnt& e : camTouchBox) {
            if (spentOnly && !e.seeded) continue;
            if (frame != 0 || (x >= e.cx - e.hw - 15.0 - g_camTouchSpan && x <= e.cx + e.hw + 15.0 + g_camTouchSpan)) { cs.touchLatch = true; ++camTouchRanged; return; }
        }
    }

    void camModelStep(gdtrig::TrigShadow& Z, dp::gdcam::CamState& cs, double x, int frame = 0, const dp::gdcam::CamLive* live = nullptr, bool predicted = false, bool touched = false) {
        if (predicted && !camTouchBox.empty()) camTouchRange(cs, x, frame, true);
        if (touched || cs.touchLatch) {
            std::vector<size_t> a, b; cs.cenX = -1e30f; Z.voidPrevCam(a, b); ++camTouchSteps;
        }
        if (predicted && dp::gdcam::g_camTpVoid && dp::gdcam::CamModel::jumped(cs, x)) camTpVoid(Z, cs);
        float zoom = 1.0f;
        double wx = x, wy = 0.0; stepCoords(frame, x, wx, wy);
        const float px = camModel.step(cs, x, &zoom, nullptr, wx, supplyWorld ? wy : std::nan(""), live, touched);
        Z.cam.l = px; Z.cam.b = 0.0; Z.cam.w = (double)(569.0f / zoom); Z.cam.h = (double)(320.0f / zoom);
        Z.cam.ok = !cs.uncertain; Z.cam.okY = false;
        if (cs.uncertain) ++camUncertain; else ++camCertain;
        static const bool camWhy = std::getenv("TSCAM_WHY") != nullptr;
        if (cs.uncertain && camWhy) {
            static int shown = 0;
            if (shown++ < 40) std::printf("tscamwhy: step %lld x %.3f runMax %.3f static %d edge %d%d exit %d behind %d tp %d unknown %d (unknownMinX %.1f)\n", (long long)Z.stepNo_, x, cs.runMax, cs.staticX ? 1 : 0, cs.edgeX[1] ? 1 : 0, cs.edgeX[2] ? 1 : 0, cs.n <= cs.exitUntil ? 1 : 0, x < cs.runMax - 1.0 ? 1 : 0, cs.n <= cs.tpUntil ? 1 : 0, camModel.useUnknown && camModel.unknownMinX <= cs.runMax ? 1 : 0, camModel.unknownMinX);
        }
    }

    std::atomic<long long> camLiveSteps{0}, camLivePlaced{0}, camLiveYPlaced{0};
    void camModelAfter(gdtrig::TrigShadow& Z, dp::gdcam::CamState& cs) {
        if (cs.fedRead < Z.watchReach.size()) camFire(Z, cs);
        if (!cs.liveNeed && !cs.liveYNeed) return;
        ++camLiveSteps;
        dp::gdcam::CamLive lv;
        const int g = cs.liveNeed ? cs.xev.tgt : cs.yev.tgt;
        float tx = 0.0f, ty = 0.0f;
        if (!dp::gdcam::g_camNoLive && Z.firstMemberPos(g, &tx, &ty)) { lv.okPos = true; lv.pg = g; lv.px = tx; lv.py = ty; }
        float left = (float)Z.cam.l;
        const bool placed = camModel.resolveLive(cs, lv, &left);
        gdtrig::Cam c = Z.cam;
        if (placed) { c.l = (double)left; c.ok = true; ++camLivePlaced; --camUncertain; ++camCertain; }
        if (cs.cenYOk) { c.b = (double)cs.cenY - c.h * 0.5; c.okY = true; ++camLiveYPlaced; }
        if (placed || cs.cenYOk) Z.setStepCam(c);
        if (cs.nPend && c.ok) { c.ok = false; Z.setStepCam(c); --camCertain; ++camUncertain; }
    }

    std::unordered_map<int, int> camFedByUid;
    std::atomic<long long> camFed{0};
    void camFire(gdtrig::TrigShadow& Z, dp::gdcam::CamState& cs) {
        for (; cs.fedRead < Z.watchReach.size(); ++cs.fedRead) {
            const auto it = camFedByUid.find(Z.watchReach[cs.fedRead].second);
            if (it != camFedByUid.end()) { camModel.fed(cs, it->second); ++camFed; }
        }
        if (cs.nPend && Z.cam.ok) { gdtrig::Cam c = Z.cam; c.ok = false; Z.setStepCam(c); --camCertain; ++camUncertain; }
    }

    void camWatch(gdtrig::TrigShadow& S, const std::string& dir) {
        camFedByUid.clear();
        if (!dp::g_shadowCamFire || !camModelOn || camModel.spawnCams.empty()) return;
        std::vector<std::vector<int>> at(camModel.spawnCams.size());
        std::ifstream f(dir + "/objrects.txt");
        std::string line;
        std::getline(f, line);
        std::map<std::string, size_t> col;
        { const auto head = gdtrig::tsSplit(gdtrig::tsTrim(line), ','); for (size_t i = 0; i < head.size(); ++i) col[head[i]] = i; }
        if (col.count("id") && col.count("cx") && col.count("cy") && col.count("uid")) {
            const size_t need = std::max({col["id"], col["cx"], col["cy"], col["uid"]});
            while (std::getline(f, line)) {
                const auto c = gdtrig::tsSplit(gdtrig::tsTrim(line), ',');
                if (c.size() <= need) continue;
                const int id = std::atoi(c[col["id"]].c_str());
                if (id != 1913 && id != 1914 && id != 1916 && id != 1935 && id != 2062 && id != 2900) continue;
                const double x = std::atof(c[col["cx"]].c_str()), y = std::atof(c[col["cy"]].c_str());
                for (size_t k = 0; k < at.size(); ++k) { const auto& w = camModel.spawnCams[k]; if (w.id == id && std::fabs(w.x - x) < 0.01 && std::fabs(w.y - y) < 0.01) at[k].push_back(std::atoi(c[col["uid"]].c_str())); }
            }
        }
        std::vector<int> fed;
        for (size_t k = 0; k < at.size(); ++k) {
            if (at[k].size() != 1 || !S.spawnSeen(at[k][0])) continue;
            camFedByUid[at[k][0]] = (int)k; S.watchSpawn(at[k][0], camModel.spawnCams[k].multi); fed.push_back((int)k);
        }
        camModel.setFed(fed);
        std::printf("shadowcamfire: %zu of %zu spawn-fired camera trigger(s) are received from the shadow:", fed.size(), at.size());
        for (const auto& kv : camFedByUid) std::printf(" %d:%d@%.0f", kv.first, camModel.spawnCams[(size_t)kv.second].id, camModel.spawnCams[(size_t)kv.second].x);
        std::printf("; the camera X is unknown from x %.1f\n", camModel.unknownMinX);
    }
    struct CamT { double x, y, zoom; };
    std::map<long long, CamT> camTrace;
    void loadCam() {
        for (const std::string& d : {ext, dir}) {
            if (d.empty()) continue;
            std::ifstream f(d + "/camtrace.csv");
            if (!f) continue;
            std::string line; std::getline(f, line);
            long long att = -1;
            std::map<long long, CamT> cur;
            while (std::getline(f, line)) {
                std::vector<std::string> c; size_t p = 0;
                while (p <= line.size()) { size_t q = line.find(',', p); if (q == std::string::npos) q = line.size(); c.push_back(line.substr(p, q - p)); p = q + 1; }
                if (c.size() < 7) continue;
                const long long a = std::atoll(c[0].c_str());
                if (a != att) { att = a; cur.clear(); }
                cur[std::atoll(c[1].c_str())] = {std::atof(c[2].c_str()), std::atof(c[3].c_str()), std::atof(c[4].c_str())};
            }
            camTrace = cur;
            return;
        }
    }
    void setCamAt(gdtrig::TrigShadow& Z, long long t) const {
        if (camTrace.empty()) return;
        const auto it = camTrace.find(t);
        if (it == camTrace.end() || it->second.zoom <= 0) return;
        const float z = (float)it->second.zoom;
        Z.cam.l = it->second.x; Z.cam.b = it->second.y; Z.cam.w = (double)(569.0f / z); Z.cam.h = (double)(320.0f / z); Z.cam.ok = true; Z.cam.okY = true;
    }

    long long anchorRngMatch = 0, anchorRngDiff = 0;
    bool anchorRngReported = false;
    void anchorRngCheck(gdtrig::TrigShadow& S) {
        if (!g_anchorRngKnown || anchorRngReported) return;
        anchorRngReported = true;
        const uint32_t mine = (uint32_t)(S.rng_ & 0xffffffffULL);
        const bool same = mine == g_anchorRng;
        (same ? anchorRngMatch : anchorRngDiff) += 1;
        const bool taken = !same && (S.drawOnFollow || S.rngPinFirst_);
        std::printf("trigshadowlive: anchor rng: the game %u (0x%08x), the shadow %u (0x%08x) after %lld draws: %s%s\n", g_anchorRng, g_anchorRng, mine, mine, S.randDraws_, same ? "SAME" : "DIFFERENT", taken ? " (the game's value is taken in)" : "");
        if (std::FILE* af = std::fopen((dir + "/anchor_rng.txt").c_str(), "a")) { std::fprintf(af, "%lld,%u,%u,%lld,%d\n", lastT, g_anchorRng, mine, S.randDraws_, same ? 1 : 0); std::fclose(af); }
        if (taken) S.rng_ = g_anchorRng;
    }
    void replayInto(gdtrig::TrigShadow& S, const Pending& p, dp::gdcam::CamState* cs = nullptr) {
        if (cs && !camTouchBox.empty() && lastT > 1 && ((!replay && !events) || g_xTrack.empty())) cs->touchLatch = true;
        if (!replay && !events) return;

        if (events && g_touchEnteredGiven) {
            std::set<int> boxed(boxUid.begin(), boxUid.end());
            for (const auto& kv : g_touchEnteredT) {
                if (kv.second <= 0 || (long long)kv.second >= lastT || boxed.count(kv.first) || !S.modelled(kv.first)) continue;
                S.addTouchEvent((long long)kv.second + evShift + (entryJump(kv.second) == 1 ? 1 : 0), kv.first);
                ++evEnteredGiven;
            }
        }

        if (events && g_evRaisedGiven) {
            for (const auto& f : g_evRaised)
                if (f.second < g_evPreAnchor && gdev::evListened(f.first)) { S.addGameEvent(f.second + 1, f.first); ++evRaisedFiled; }
        } else if (events && !g_evPre.empty()) {
            for (const auto& f : g_evPre) {
                if (f.second >= g_evPreAnchor) continue;
                const Obj* o = shadowObjByUid(f.first, 0);
                if (!o) { ++evPreUnknown; continue; }
                int e[2];
                gdev::eventsOfFiring((int)o->type, e);
                for (const int ev : e)
                    if (gdev::evListened(ev)) { S.addGameEvent(f.second + 1, ev); ++evPreGiven; }
            }
        }
        feed(S, p, 0, true);
        if (g_xTrack.empty()) { ++evNoTrack; return; }
        const auto r0 = Clock::now();
        const char* dbgUid = std::getenv("TSEV_UID");
        const auto dbgIt = dbgUid ? S.byUid.find(std::atoi(dbgUid)) : S.byUid.end();
        bool dbgDone = false;
        long long lastDone = -1; size_t lastK = (size_t)-1;
        const bool worldRows = supplyWorld && g_xTrackW.size() == g_xTrack.size();
        uint8_t collPrev = 0;
        size_t xi = 0;
        struct RandLogScope { RandLogScope() { gdtrig::g_randLogReplay = true; } ~RandLogScope() { gdtrig::g_randLogReplay = false; } } randLogScope;
        for (const auto& kv : g_xTrack) {
            const size_t k = xi++;
            if (kv.first >= lastT) break;
            if (cs && camModelOn && !camTouchBox.empty()) { if (g_xTrackW.size() == g_xTrack.size()) camTouchRow(*cs, g_xTrackW[k][0], g_xTrackW[k][1]); else camTouchRange(*cs, kv.second, 0, false); }
            if (cs && camModelOn) camModelStep(S, *cs, kv.second); else setCamAt(S, kv.first);
            if (worldRows) S.step(kv.first, g_xTrackW[k][0], g_xTrackW[k][1]); else
            S.step(kv.first, kv.second, 0.0);
            if (cs && camModelOn) camModelAfter(S, *cs);
            if (gdev::g_collFed && kv.first <= gdev::g_collAnchorT && worldRows && (int)g_xTrackW[k][2] == 0) {
                const bool turned = k < g_xTrackRot.size();
                const uint8_t now = collBitsIn(S, g_xTrackW[k][0], g_xTrackW[k][1], turned ? gdev::collHalf(g_xTrackRot[k].second ? 0.6 : 1.0, (double)g_xTrackRot[k].first) : 15.0, collPrev);
                for (size_t sl = 0; sl < gdev::g_collIds.size(); ++sl) if ((now ^ collPrev) & (1u << sl)) S.playerContactLate(gdev::g_collIds[sl], (now & (1u << sl)) != 0);
                collPrev = now;
            }
            lastDone = kv.first; lastK = k;
            ++evReplaySteps;
            if (dbgUid && !dbgDone && dbgIt != S.byUid.end()) {
                const gdtrig::ObjState& o = S.objs[dbgIt->second];
                const gdtrig::ObjState& o0 = init[dbgIt->second];
                if (o.x != o0.x || o.y != o0.y) { dbgDone = true; std::printf("trigshadowev: replay moved uid %s at step %lld to (%.3f, %.3f) from (%.3f, %.3f)\n", dbgUid, (long long)kv.first, o.x, o.y, o0.x, o0.y); }
            }
        }
        if (xcont && lastDone >= 0) {
            bool any = false;
            for (auto it = seenX.upper_bound(lastDone); it != seenX.end() && it->first < lastT; ++it) {
                double x = it->second.front().second;
                for (const auto& e : it->second) if (e.first == p.dx) { x = e.second; break; }
                if (cs && camModelOn) camTouchRange(*cs, x, p.frame, false);
                if (cs && camModelOn) camModelStep(S, *cs, x); else setCamAt(S, it->first);
                S.step(it->first, x, 0.0);
                if (cs && camModelOn) camModelAfter(S, *cs);
                ++evReplaySteps; ++xcontSteps; any = true;
                lastDone = it->first;
            }
            if (any) ++xcontReplays;
        }

        if (lastDone >= 0 && lastDone + 1 < lastT && p.frame == 0 && lastK != (size_t)-1 && (!worldRows || (int)g_xTrackW[lastK][2] == 0)) {
            const double xl = g_xTrack[lastK].second, yl = worldRows ? g_xTrackW[lastK][1] : 0.0;
            const double xl0 = worldRows ? g_xTrackW[lastK][0] : xl;
            if (g_xTrack[lastK].first == lastDone) {
                for (long long t = lastDone + 1; t < lastT; ++t) {
                    const double f = (double)(t - lastDone) / (double)(lastT - lastDone);
                    const double x = xl + (p.x - xl) * f, wx = xl0 + (p.x - xl0) * f;
                    if (cs && camModelOn) camTouchRange(*cs, x, p.frame, false);
                    if (cs && camModelOn) camModelStep(S, *cs, x); else setCamAt(S, t);
                    if (worldRows) S.step(t, wx, yl); else S.step(t, x, 0.0);
                    if (cs && camModelOn) camModelAfter(S, *cs);
                    ++evReplaySteps; ++gapSteps;
                }
                ++gapReplays;
                lastDone = lastT - 1;
            }
        }
        if (cs && !camTouchBox.empty() && lastDone + 1 < lastT && lastT > 1) cs->touchLatch = true;
        ++evReplays;
        evReplayMs += std::chrono::duration<double, std::milli>(Clock::now() - r0).count();
    }

    struct ReplayMemo { bool have = false; long long t = -1; uint64_t bits = 0, evg = 0; uint32_t btn = 0; uint16_t fb[kTouchBits] = {}; double x = 0; int frame = 0; bool gap = false; std::shared_ptr<const gdtrig::TrigShadow> sh; std::shared_ptr<gdtrig::TrigShadow> of; dp::gdcam::CamState cam; long long ladder = 0; size_t track = 0; int search = 1; };
    ReplayMemo replayMemo;
    long long replayReused = 0, replayKept = 0;
    std::shared_ptr<gdtrig::TrigShadow> freshTimeline(const Pending& p, dp::gdcam::CamState& cam) {
        static const bool diag = std::getenv("TSEV_UID") != nullptr || std::getenv("TSEV_DBG") != nullptr;
        const bool keep = !xcont && !diag && gdtrig::g_randLogFile.empty();
        ReplayMemo& M = replayMemo;
        if (keep && M.have && M.of == base && M.t == lastT && M.bits == p.bits && M.btn == p.btn && M.evg == p.evg && M.frame == p.frame && (!M.gap || std::memcmp(&M.x, &p.x, sizeof(double)) == 0) && std::memcmp(M.fb, p.fb, sizeof M.fb) == 0
            && (M.search != 0 || (dp::g_replayKeep && M.track == g_xTrack.size()))) {
            if (M.search == 0 && dp::g_replayKeepCheck) {
                std::shared_ptr<gdtrig::TrigShadow> r = std::make_shared<gdtrig::TrigShadow>(*base);
                dp::gdcam::CamState rc = cam;
                replayInto(*r, p, &rc);
                const gdtrig::Hash2 a = r->contentHash(), b = M.sh->contentHash(), at = r->trackHash(), bt = std::const_pointer_cast<gdtrig::TrigShadow>(M.sh)->trackHash();
                const bool same = a == b && at == bt && r->dynHash() == M.sh->dynHash() && r->rng_ == M.sh->rng_ && dp::gdcam::camSame(rc, M.cam);
                std::printf("replaykeepcheck: layer %lld %s\n", (long long)lastT, same ? "same" : "MISMATCH");
            }
            ++replayReused; if (M.search == 0) ++replayKept; cam = M.cam;
            return std::make_shared<gdtrig::TrigShadow>(*M.sh);
        }
        std::shared_ptr<gdtrig::TrigShadow> m = std::make_shared<gdtrig::TrigShadow>(*base);
        const long long gap0 = gapReplays;
        replayInto(*m, p, &cam);
        if (keep && (!M.have || M.search == 0)) {
            M.have = true; M.gap = gapReplays != gap0; M.t = lastT; M.bits = p.bits; M.btn = p.btn; M.evg = p.evg; M.frame = p.frame; M.x = p.x; std::memcpy(M.fb, p.fb, sizeof M.fb);
            M.sh = std::make_shared<const gdtrig::TrigShadow>(*m); M.of = base; M.cam = cam;
            M.ladder = dp::g_replayKeep ? dp::g_ladderSerial : 0; M.track = g_xTrack.size(); M.search = 1;
        }
        return m;
    }

    double nowCopyMs = 0, nowFillMs = 0, nowStepMs = 0, nowTailMs = 0;
    double nowFeedMs = 0, nowTakeMs = 0, nowCopyOnlyMs = 0, nowFreshMs = 0, nowCamMs = 0, nowStepProperMs = 0, nowEvScanMs = 0, nowStoreMs = 0;

    uint64_t supHashOfCurrent() const {
        uint64_t h = 1469598103934665603ULL;
        auto mixb = [&](uint64_t v) { h ^= v; h *= 1099511628211ULL; };
        auto bitsOf = [](double d) { uint64_t u; std::memcpy(&u, &d, sizeof u); return u; };
        for (size_t i = 0; i < supObj.size(); ++i) {
            SupVal v; const bool ok = supVal(i, v);
            mixb((uint64_t)(ok ? 1 : 0));
            if (!ok) continue;
            mixb(bitsOf(v.x)); mixb(bitsOf(v.y)); mixb(bitsOf(v.px)); mixb(bitsOf(v.py)); mixb(bitsOf((double)v.sx)); mixb(bitsOf((double)v.sy)); mixb(v.pon ? 1u : 0u);
        }
        mixb(0x7470ULL); for (int u : tpCur()) mixb((uint64_t)(uint32_t)u);
        mixb(0x6772ULL); for (int u : gravCur()) mixb((uint64_t)(uint32_t)u);
        return h;
    }

    struct EvOrd { long long from = 0, until = -1; uint64_t h = 0; };
    std::unordered_map<uint64_t, EvOrd> evOrdMemo;
    uint64_t evOrderDigest(uint64_t evgate, long long t) {
        const auto m = evOrdMemo.find(evgate);
        if (m != evOrdMemo.end() && t >= m->second.from && t <= m->second.until) return m->second.h;
        std::vector<std::pair<long long, int>> seq;
        uint64_t root = 0;
        { std::lock_guard<std::mutex> lk(gdev::g_evChainMu); std::vector<const gdev::EvNode*> ns; for (uint64_t d = evgate; d;) { const auto it = gdev::g_evChain.find(d); if (it == gdev::g_evChain.end()) break; ns.push_back(&it->second); d = it->second.prev; }
          for (size_t i = ns.size(); i-- > 0;) for (const int e : ns[i]->events) if (!gdev::isTapTok(e)) seq.push_back({ns[i]->step, e});
          root = ns.empty() ? evgate : ns.back()->prev; }
        EvOrd o; o.from = t; o.until = std::numeric_limits<long long>::max(); o.h = 0x4b32ULL;
        if (root) o.h = crossMix(crossMix(o.h, 0x524f4f54ULL), root);
        if (gdev::g_evOrderBreak == 1) seq.clear();
        long long prevStep = std::numeric_limits<long long>::min();
        for (const auto& pr : seq) {

            o.h = crossMix(o.h, pr.first != prevStep ? 0x53544550ULL : 0x53414d45ULL);
            prevStep = pr.first;
            const auto w = evTicks.find(pr.second);
            const bool free = w != evTicks.end() && w->second >= 0, open = free && t - pr.first <= w->second + 1;
            o.h = crossMix(o.h, (uint64_t)(uint32_t)pr.second);
            if ((!free || open) && gdev::g_evOrderBreak != 3) o.h = crossMix(o.h, (uint64_t)pr.first);
            if (open) o.until = std::min(o.until, pr.first + w->second + 1);
        }
        evOrdMemo[evgate] = o;
        return o.h;
    }
    std::map<int, long long> evTicks;
    void supHashLine(const gdtrig::TrigShadow& m) {
        static std::FILE* const f = [] { const char* e = std::getenv("SUPHASH_OUT"); return (e && *e) ? std::fopen(e, "a") : nullptr; }();
        if (!f) return;
        uint64_t h = 1469598103934665603ULL; size_t nOk = 0;
        auto mixb = [&](uint64_t v) { h ^= v; h *= 1099511628211ULL; };
        auto bitsOf = [](double d) { uint64_t u; std::memcpy(&u, &d, sizeof u); return u; };
        for (size_t i = 0; i < supObj.size(); ++i) {
            SupVal v; const bool ok = supVal(i, v);
            mixb((uint64_t)(ok ? 1 : 0));
            if (!ok) continue;
            ++nOk;
            mixb(bitsOf(v.x)); mixb(bitsOf(v.y)); mixb(bitsOf(v.px)); mixb(bitsOf(v.py)); mixb(bitsOf((double)v.sx)); mixb(bitsOf((double)v.sy)); mixb(v.pon ? 1u : 0u);
        }
        mixb(0x7470ULL); for (int u : tpFires_) mixb((uint64_t)(uint32_t)u);
        mixb(0x6772ULL); for (int u : gravFires_) mixb((uint64_t)(uint32_t)u);
        if (lastT % 64 == 0) std::fprintf(f, "%lld %zu %016llx %016llx\n", (long long)lastT, nOk, (unsigned long long)h, (unsigned long long)m.dynHash());
        else std::fprintf(f, "%lld %zu %016llx\n", (long long)lastT, nOk, (unsigned long long)h);
        static long long lines = 0;
        if ((++lines & 4095) == 0) std::fflush(f);
    }

    struct WsRow { gdtrig::Hash2 pc, pt, in, cc, ct; bool reads = false; };
    std::vector<WsRow> wsRows; long long wsT = -1, wsViol = 0, wsPairs = 0, wsSteps = 0; double wsHashMs = 0;
    static std::FILE* worldStatFile() { static std::FILE* const f = [] { const char* e = std::getenv("WORLDHASH_OUT"); return (e && *e) ? std::fopen(e, "a") : nullptr; }(); return f; }
    static bool worldStatOn() { return worldStatFile() != nullptr; }
    void worldStatBefore(WsRow& r, const gdtrig::TrigShadow& m, double wx, double wy) {
        const auto t0 = Clock::now();
        if (lastT != wsT) { worldStatFlush(); wsT = lastT; }
        r.pc = m.contentHash(); r.pt = m.trackHash();
        r.in.addD(wx); r.in.addD(wy); r.in.addD(m.cam.l); r.in.addD(m.cam.b); r.in.addD(m.cam.w); r.in.addD(m.cam.h); r.in.add((m.cam.ok ? 1 : 2) + (m.cam.okY ? 4 : 0));
        wsHashMs += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    }
    void worldStatAfter(WsRow& r, const gdtrig::TrigShadow& m) {
        const auto t0 = Clock::now();
        r.cc = m.contentHash(); r.ct = m.trackHash(); r.reads = m.readsPlayerPlace();
        wsRows.push_back(r); ++wsSteps;
        wsHashMs += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    }
    void worldStatFlush() {
        if (wsRows.empty() || !worldStatOn()) { wsRows.clear(); return; }
        auto k1 = [](const gdtrig::Hash2& a) { return a.a ^ (a.b * 0x9e3779b97f4a7c15ULL); };
        auto k2 = [&](const gdtrig::Hash2& a, const gdtrig::Hash2& b) { return gdtrig::Hash2::mixA(k1(a), k1(b)); };
        std::unordered_set<uint64_t> sPc, sPct, sCc, sCct;
        std::unordered_map<uint64_t, uint64_t> pure;
        long long reads = 0, pairs = 0, viol = 0;
        for (const WsRow& r : wsRows) {
            sPc.insert(k1(r.pc)); sPct.insert(k2(r.pc, r.pt)); sCc.insert(k1(r.cc)); sCct.insert(k2(r.cc, r.ct));
            if (r.reads) ++reads;
            const uint64_t key = gdtrig::Hash2::mixA(k2(r.pc, r.pt), k1(r.in)), val = k2(r.cc, r.ct);
            const auto ins = pure.emplace(key, val);
            if (!ins.second) { ++pairs; if (ins.first->second != val) { ++viol; if (wsViol + viol <= 20) std::printf("worldhash: PURITY VIOLATION at layer %lld: two timelines with one content, track and input have different children\n", wsT); } }
        }
        wsPairs += pairs; wsViol += viol;
        long long hashed = 0;
        for (const auto& kv : prev) if (kv.second.sh) hashed += kv.second.sh->objs.hashedPages();
        std::fprintf(worldStatFile(), "%lld %zu %zu %zu %zu %zu %lld %lld %lld %lld\n", wsT, wsRows.size(), sPc.size(), sPct.size(), sCc.size(), sCct.size(), reads, pairs, viol, hashed);
        wsRows.clear();
    }

    bool shareSteps = false;
    struct StepMemo { std::shared_ptr<const gdtrig::CowPages<gdtrig::ObjState>> preP; bool camTouch = false; dp::gdcam::CamState pcam; FedEvents fed; Line* line = nullptr; const gdtrig::TrigShadow* parentSh = nullptr; uint64_t owed = 0, evg = 0, evtold = 0; double x = 0, wy = 0, wx = 0; int frame = 0; gdtrig::CowPages<gdtrig::ObjState> pre; std::vector<int> tp, grav; bool anyBlind = false; };
    std::unordered_map<uint64_t, StepMemo> stepMemo;
    long long sharedSteps = 0, memoStores = 0;

    struct StepTask {
        size_t pi = 0;
        bool mayShare = false, follower = false, sample = false;
        uint64_t owedNow = 0, mkey = 0; double wx0 = 0.0, wy0 = 0.0; FedEvents fedNow;
        const gdtrig::TrigShadow* parentSh = nullptr;
        int how = 0;
        std::shared_ptr<gdtrig::TrigShadow> m, source;
        Line L; std::shared_ptr<const Objs> preP; Objs pre; std::vector<int> tp, grav; bool anyBlind = false;
        bool wantHash = false; gdtrig::Hash2 content, track, preHash;
        double feedMs = 0, takeMs = 0, copyOnlyMs = 0, freshMs = 0, camMs = 0, stepProperMs = 0, pagesUs = 0, spawnUs = 0; long long census[5] = {};
        Clock::time_point tA, tB, tC;
    };
    void stepKey(Pending& p, StepTask& T) {
        T.tA = Clock::now();
        double wx0 = p.x, wy0 = 0.0; stepCoords(p.frame, p.x, wx0, wy0);
        if (supplyWorld && p.frame == 0 && std::isfinite(p.wy)) wy0 = p.wy;
        if (supplyWorld && (p.frame & 1) && std::isfinite(p.wx)) wx0 = p.wx;
        T.wx0 = wx0; T.wy0 = wy0;
        T.parentSh = p.parent ? p.parent->sh.get() : nullptr;
        T.mayShare = shareSteps && (!g_noStepMemo || g_worldMerge) && p.parent && p.parent->sh && !singlePath && !gdev::g_evCanonCheck;
        T.owedNow = (T.mayShare && events) ? (p.bits & ~p.parent->told) : 0;
        if (T.mayShare) {
            if (g_worldMerge && !g_wmNoEvg) T.fedNow = fedEvents(*p.parent->sh, p.evg, p.parent->evtold);
            gdtrig::Hash2 h; h.add((uint64_t)(uintptr_t)p.parent->sh.get()); h.add(T.owedNow); if (!g_worldMerge) { h.add(p.evg); h.add(p.parent->evtold); } else { h.add((uint64_t)T.fedNow.size()); for (const auto& n : T.fedNow) { h.add((uint64_t)n.first); h.add((uint64_t)n.second.size()); for (int e : n.second) h.add((uint64_t)(uint32_t)e); } } h.addD(p.x); h.addD(wy0); h.addD(wx0); h.add((uint64_t)(uint32_t)p.frame); if (p.camTouch) h.add(0x63746368ULL);
            T.mkey = h.a ^ (h.b * 0x9e3779b97f4a7c15ULL);
        }
    }

    StepMemo* memoFor(Pending& p, StepTask& T) {
        if (!T.mayShare) return nullptr;
        const auto it = stepMemo.find(T.mkey);
        const double wy0 = T.wy0, wx0 = T.wx0; const uint64_t owedNow = T.owedNow; const FedEvents& fedNow = T.fedNow;
        if (it != stepMemo.end() && it->second.parentSh == p.parent->sh.get() && it->second.owed == owedNow && (g_worldMerge ? (g_wmNoEvg || it->second.fed == fedNow) : (it->second.evg == p.evg && it->second.evtold == p.parent->evtold)) && it->second.frame == p.frame && it->second.camTouch == p.camTouch
            && std::memcmp(&it->second.x, &p.x, sizeof(double)) == 0 && std::memcmp(&it->second.wy, &wy0, sizeof(double)) == 0 && std::memcmp(&it->second.wx, &wx0, sizeof(double)) == 0
            && (!g_worldMerge || g_wmNoCam || dp::gdcam::camSame(it->second.pcam, p.parent->cam))) return &it->second;
        return nullptr;
    }
    void stepShared(Pending& p, StepTask& T, StepMemo& M) {
        const auto tA = T.tA; const double wx0 = T.wx0, wy0 = T.wy0;
        Line L; L.sh = M.line->sh; L.x = p.x; L.told = p.bits; L.evtold = p.evg; for (int b = 0; b < kTouchBits; ++b) L.fb[b] = p.fb[b];
        L.cam = M.line->cam; L.camTouch = p.camTouch; L.shared = true; M.line->shared = true;
        supCur = L.sh; { const PpClock c(g_phaseProf ? &g_ppPreCopy[2] : nullptr); supPreP = M.preP; if (!supPreP) supPre = M.pre; }
        tpFires_ = M.tp; tpFiresTick_ = lastT; gravFires_ = M.grav; gravFiresTick_ = lastT;
        if (M.anyBlind) ++supCamBlind;
        supHashLine(*L.sh);
        p.sh = L.sh; p.stepped = true;
        { Line& kept = (cur[p.key] = std::move(L)); if (g_worldMergeCheck) wmVerify(p, kept, wx0, wy0, true, tpFires_, gravFires_); }
        ++supGroupsDone; ++sharedSteps;
        nowCopyMs += std::chrono::duration<double, std::milli>(Clock::now() - tA).count();
    }
    void stepChoose(Pending& p, StepTask& T) {
        if (!p.parent) { ++fresh; T.how = 3; }
        else if (layerTake && p.parentNamed && !p.parent->taken && !p.parent->shared) { p.parent->taken = true; ++moves; T.how = 1; }
        else if (singlePath && pend.size() == 1 && !p.parent->taken && !p.parent->shared) { p.parent->taken = true; layerMoved = true; ++moves; T.how = 1; }
        else { ++copies; T.how = 2; T.sample = (copies & 63) == 0; }
    }
    void stepCompute(Pending& p, StepTask& T, Objs& preInto) {
        std::shared_ptr<gdtrig::TrigShadow> m;
        dp::gdcam::CamState freshCam;
        const double wx0 = T.wx0, wy0 = T.wy0;
        const auto tS = Clock::now();
        const auto fed = [&](gdtrig::TrigShadow& Z) { const auto fA = Clock::now(); feed(Z, p, p.parent->told); T.feedMs += std::chrono::duration<double, std::milli>(Clock::now() - fA).count(); };
        if (T.how == 3) { m = freshTimeline(p, freshCam); anchorRngCheck(*m); }
        else if (T.how == 1) { m = p.parent->sh; fed(*m); }
        else { m = std::make_shared<gdtrig::TrigShadow>(T.source ? *T.source : *p.parent->sh); { if (T.sample) { const auto sA = Clock::now(); { gdtrig::CowPages<gdtrig::ObjState> tmpPages = m->objs; (void)tmpPages; } const auto sB = Clock::now(); { auto f1 = m->spawnFires; auto f2 = m->spawnReach; (void)f1; (void)f2; } const auto sC = Clock::now(); T.pagesUs = std::chrono::duration<double, std::micro>(sB - sA).count(); T.spawnUs = std::chrono::duration<double, std::micro>(sC - sB).count(); m->copyCensus(T.census); } } fed(*m); }
        T.tB = Clock::now();
        { const double chainMs = std::chrono::duration<double, std::milli>(T.tB - tS).count() - T.feedMs; (T.how == 1 ? T.takeMs : T.how == 2 ? T.copyOnlyMs : T.freshMs) += chainMs; }
        { const PpClock c(g_phaseProf && !batchParallel ? &g_ppPreCopy[4] : nullptr); if (g_preShare && shareSteps) T.preP = std::make_shared<const Objs>(m->objs); else { T.preP.reset(); preInto.assignNear(m->objs); } }
        T.m = m;
        T.tC = Clock::now();
        Line& L = T.L; L = Line{}; L.sh = m; L.x = p.x; L.told = p.bits; L.evtold = p.evg; for (int b = 0; b < kTouchBits; ++b) L.fb[b] = p.fb[b];
        setCamAt(*m, lastT);
        L.camTouch = p.camTouch;
        if (camModelOn) { L.cam = p.parent ? p.parent->cam : freshCam; camModelStep(*m, L.cam, p.x, p.frame, &p.live, true, p.camTouch); }
        const auto tK1 = Clock::now(); T.camMs = std::chrono::duration<double, std::milli>(tK1 - T.tC).count();
        { const double wx = wx0, wy = wy0;
          WsRow wr; const bool ws = worldStatOn(); if (ws) worldStatBefore(wr, *m, wx, wy);
          m->step(lastT, wx, wy); pdAfterStep(*m);
          T.stepProperMs = std::chrono::duration<double, std::milli>(Clock::now() - tK1).count();
          if (camModelOn) camModelAfter(*m, L.cam);
          if (ws) worldStatAfter(wr, *m); }
    }

    void stepScan(Pending& p, StepTask& T, const Objs& preObjs) {
        const std::shared_ptr<gdtrig::TrigShadow>& m = T.m;
        static const char* const tsupAll = std::getenv("TSUP_ALL");
        if (const char* da = tsupAll) {
            static int shownAll = 0;
            const auto bi = m->byUid.find(std::atoi(da));
            if (bi != m->byUid.end() && shownAll < 40000) { ++shownAll; std::printf("tsall: layer %lld parent %s groupX %.4f uid y %.4f x %.4f\n", lastT, p.parent ? "yes" : "NONE", p.x, m->objs[bi->second].y, m->objs[bi->second].x); }
        }
        T.anyBlind = false;
        if (m->anyBlind())
            for (size_t i = 0; i < supObj.size() && !T.anyBlind; ++i) if (supObj[i] >= 0 && m->objs[(size_t)supObj[i]].blind) T.anyBlind = true;
        stepFiresOf(*m, lastT, T.tp, T.grav);
        if (T.wantHash) { T.content = m->contentHash(); T.track = m->trackHash(); T.preHash = gdtrig::TrigShadow::objsHash(T.preP ? *T.preP : preObjs); }
    }
    void stepCommit(Pending& p, StepTask& T) {
        const std::shared_ptr<gdtrig::TrigShadow>& m = T.m;
        const double wx0 = T.wx0, wy0 = T.wy0;
        (T.how == 1 ? nowTakeMs : T.how == 2 ? nowCopyOnlyMs : nowFreshMs) += T.how == 1 ? T.takeMs : T.how == 2 ? T.copyOnlyMs : T.freshMs;
        nowFeedMs += T.feedMs; nowCamMs += T.camMs; nowStepProperMs += T.stepProperMs;
        if (T.sample) { copyPagesUs += T.pagesUs; copySpawnUs += T.spawnUs; ++copySampleN; ++copyCensusN; for (int q = 0; q < 5; ++q) { copyCensusSum[q] += T.census[q]; if (T.census[q] > copyCensusMax[q]) copyCensusMax[q] = T.census[q]; } }
        ++steps;
        if (p.cross) {
            ++crossSteps;
            const size_t cq = std::min(m->chanCursor(0), crossRun.size() - 1);
            const uint32_t has = crossRun[cq];
            if (has != p.cross1) {
                std::atomic<long long>& n = has < p.cross1 ? crossShort : crossOver;
                const long long now = ++n;
                if (now <= 6) std::printf("trigsupply: crosscheck layer %lld x %.4f: the group has crossed %u running trigger(s) (%u before the step), its timeline has passed %u (queue cursor %zu, active channel %d, vertical %d, parent %s)\n",
                                          lastT, p.x, p.cross1, p.cross0, has, m->chanCursor(0), m->activeChan(), (int)m->travelsVertical(), !p.parent ? "none (replayed)" : p.parentNamed ? "named" : "guessed");
            }
        }
        supCur = m;
        supPreP = T.preP;
        tpFires_ = T.tp; tpFiresTick_ = lastT;
        gravFires_ = T.grav; gravFiresTick_ = lastT;
        if (T.anyBlind) ++supCamBlind;
        const auto tF0 = Clock::now();
        supHashLine(*m);
        const auto tF1 = Clock::now(); nowEvScanMs += std::chrono::duration<double, std::milli>(tF1 - tF0).count();
        Line& stored = (cur[p.key] = std::move(T.L));
        if (g_worldMergeCheck) wmVerify(p, stored, wx0, wy0, false, tpFires_, gravFires_);
        if (gdev::g_evCanonCheck && !p.alts.empty()) evCanonVerify(p, *m, stored.cam, wx0, wy0);
        const auto tM0 = Clock::now();
        if (T.mayShare) ++memoStores;
        if (T.mayShare) {
            StepMemo& M = stepMemo[T.mkey];
            if (g_worldMerge) { M.pcam = p.parent->cam; M.fed = std::move(T.fedNow); }
            M.camTouch = p.camTouch; M.line = &stored; M.parentSh = T.parentSh; M.owed = T.owedNow; M.evg = p.evg; M.evtold = p.parent ? p.parent->evtold : 0; M.x = p.x; M.wy = wy0; M.wx = wx0; M.frame = p.frame; { const PpClock c(g_phaseProf ? &g_ppPreCopy[3] : nullptr); if (supPreP) M.preP = supPreP; else M.pre = supPre; } M.tp = tpFires_; M.grav = gravFires_; M.anyBlind = T.anyBlind;
        }
        nowMemoStoreMs += std::chrono::duration<double, std::milli>(Clock::now() - tM0).count();
        p.sh = m; p.stepped = true;
        ++supGroupsDone;
        const auto tE = Clock::now();
        nowStoreMs += std::chrono::duration<double, std::milli>(tE - tF1).count();
        nowCopyMs += std::chrono::duration<double, std::milli>(T.tB - T.tA).count(); nowFillMs += std::chrono::duration<double, std::milli>(T.tC - T.tB).count();
        nowStepMs += std::chrono::duration<double, std::milli>(tF0 - T.tC).count(); nowTailMs += std::chrono::duration<double, std::milli>(tE - tF0).count();
    }
    void stepNow(Pending& p) {
        StepTask T;
        stepKey(p, T);
        if (StepMemo* M = memoFor(p, T)) { stepShared(p, T, *M); return; }
        stepChoose(p, T);
        stepCompute(p, T, supPre);
        stepScan(p, T, supPre);
        stepCommit(p, T);
    }

    bool batching = false, batchParallel = false;
    std::vector<size_t> batchPend;
    std::vector<View> batchViews;
    std::unordered_map<const gdtrig::TrigShadow*, std::pair<gdtrig::Hash2, gdtrig::Hash2>> batchHash;
    std::unordered_map<const Objs*, gdtrig::Hash2> batchPreHash;
    long long gpBatches = 0, gpSteps = 0, gpFollow = 0, gpSerial = 0, gpChecked = 0, gpDiffer = 0;
    bool batchAllowed() const {
        static const bool diag = std::getenv("TSUP_ALL") || std::getenv("TSEV_DBG") || std::getenv("TSCAM_WHY") || std::getenv("SUPHASH_OUT") || std::getenv("TSLOCK");
        return on && !diag && !singlePath && !gdev::g_evCanonCheck && !worldStatOn() && !gdtrig::g_randLogReplay && gdev::g_orbDbgUid < 0;
    }
    void batchBegin() { batching = true; batchPend.clear(); batchViews.clear(); batchHash.clear(); batchPreHash.clear(); }
    void batchRun(dp::ThreadPool* pool) {
        batching = false;
        const size_t n = batchPend.size();
        if (!n) return;
        ++gpBatches;
        std::vector<StepTask> Ts(n);
        std::unordered_map<uint64_t, size_t> planned;
        std::unordered_set<const Line*> taken, copied;
        std::vector<size_t> work;
        for (size_t k = 0; k < n; ++k) {
            StepTask& T = Ts[k]; T.pi = batchPend[k]; Pending& p = pend[T.pi];
            stepKey(p, T); T.wantHash = true;
            if (T.mayShare) {
                const auto it = planned.find(T.mkey);
                if (it != planned.end()) {
                    const StepTask& A = Ts[it->second]; const Pending& a = pend[A.pi];
                    if (A.parentSh == T.parentSh && A.owedNow == T.owedNow && (g_worldMerge ? (g_wmNoEvg || A.fedNow == T.fedNow) : (a.evg == p.evg && a.parent->evtold == p.parent->evtold)) && a.frame == p.frame && a.camTouch == p.camTouch
                        && std::memcmp(&a.x, &p.x, sizeof(double)) == 0 && std::memcmp(&A.wy0, &T.wy0, sizeof(double)) == 0 && std::memcmp(&A.wx0, &T.wx0, sizeof(double)) == 0
                        && (!g_worldMerge || g_wmNoCam || dp::gdcam::camSame(a.parent->cam, p.parent->cam))) { T.follower = true; continue; }
                }
                planned[T.mkey] = k;
            }
            stepChoose(p, T);
            if (T.how == 1) taken.insert(p.parent); else if (T.how == 2) copied.insert(p.parent);
        }
        bool conflict = false;
        for (const Line* l : taken) conflict = conflict || copied.count(l) != 0;
        for (size_t k = 0; k < n; ++k) if (!Ts[k].follower && Ts[k].how != 3) work.push_back(k);
        const bool par = pool && !conflict && work.size() >= 2;
        if (par) {
            for (size_t k = 0; k < n; ++k) if (!Ts[k].follower && Ts[k].how == 3) { StepTask& T = Ts[k]; Pending& p = pend[T.pi]; stepCompute(p, T, T.pre); stepScan(p, T, T.pre); }
            if (g_groupParCheck) for (size_t k : work) { StepTask& T = Ts[k]; if (T.how == 1) T.source = std::make_shared<gdtrig::TrigShadow>(*pend[T.pi].parent->sh); }
            batchParallel = true;
            pool->parallelTasks(work.size(), [&](size_t w) {
                StepTask& T = Ts[work[w]]; Pending& p = pend[T.pi];
                std::shared_ptr<gdtrig::TrigShadow> keep; keep.swap(T.source);
                stepCompute(p, T, T.pre);
                if (g_groupParBreak && (w & 1)) T.m->cam.l += 0.001;
                stepScan(p, T, T.pre);
                T.source.swap(keep);
            });
            batchParallel = false;
            if (g_groupParCheck) for (size_t k : work) {
                StepTask& T = Ts[k]; Pending& p = pend[T.pi];
                StepTask S; S.pi = T.pi; S.mayShare = T.mayShare; S.owedNow = T.owedNow; S.wx0 = T.wx0; S.wy0 = T.wy0; S.parentSh = T.parentSh; S.how = 2; S.source = T.source; S.wantHash = true;
                stepCompute(p, S, S.pre); stepScan(p, S, S.pre);
                ++gpChecked;
                const char* why = S.m->worldDiff(*T.m);
                if (!why && camModelOn && !dp::gdcam::camSame(S.L.cam, T.L.cam)) why = "the line's camera";
                if (!why && (S.tp != T.tp || S.grav != T.grav || S.anyBlind != T.anyBlind)) why = "the step's fires";
                if (!why && (!(S.content.a == T.content.a && S.content.b == T.content.b) || !(S.track.a == T.track.a && S.track.b == T.track.b) || !(S.preHash.a == T.preHash.a && S.preHash.b == T.preHash.b))) why = "a hash";
                if (why && ++gpDiffer <= 20) std::printf("grouppar check: layer %lld group %zu: the parallel step differs from the serial one in %s\n", lastT, T.pi, why);
            }
        } else if (work.size() >= 2) ++gpSerial;
        for (size_t k = 0; k < n; ++k) {
            StepTask& T = Ts[k]; Pending& p = pend[T.pi];
            if (T.follower) {
                if (StepMemo* M = memoFor(p, T)) { T.tA = Clock::now(); stepShared(p, T, *M); ++gpFollow; }
                else { stepChoose(p, T); stepCompute(p, T, T.pre); stepScan(p, T, T.pre); if (!T.preP) supPre = T.pre; batchNote(T); stepCommit(p, T); ++gpSteps; }
            } else {
                if (!par) { stepCompute(p, T, T.pre); stepScan(p, T, T.pre); }
                if (!T.preP) supPre = std::move(T.pre);
                batchNote(T); stepCommit(p, T); ++gpSteps;
            }
            View v = view(); v.pendIdx = (long long)T.pi;
            if (g_worldMerge && v.cur) {
                auto h = batchHash.find(v.cur.get());
                if (h == batchHash.end()) h = batchHash.emplace(v.cur.get(), std::make_pair(v.cur->contentHash(), v.cur->trackHash())).first;
                mergeWorld(v.pendIdx, h->second.first, h->second.second);
            }
            batchViews.push_back(std::move(v));
        }
    }
    void batchNote(const StepTask& T) {
        if (!T.wantHash) return;
        batchHash.emplace(T.m.get(), std::make_pair(T.content, T.track));
        if (T.preP) batchPreHash.emplace(T.preP.get(), T.preHash);
    }

    struct WmKey { uint64_t a, b, c, d; long long step; size_t watched; bool camTouch;
                   bool operator==(const WmKey& o) const { return a == o.a && b == o.b && c == o.c && d == o.d && step == o.step && watched == o.watched && camTouch == o.camTouch; } };
    struct WmKeyHash { size_t operator()(const WmKey& k) const { return (size_t)(k.a ^ (k.c * 0x9e3779b97f4a7c15ULL)); } };
    std::unordered_map<WmKey, uint64_t, WmKeyHash> wmLayer;
    long long wmMerged = 0, wmChecked = 0, wmViolations = 0, wmCollisions = 0;
    void mergeWorld(long long pendIdx, const gdtrig::Hash2& content, const gdtrig::Hash2& track) {
        if (pendIdx < 0 || (size_t)pendIdx >= pend.size() || !pend[(size_t)pendIdx].stepped) return;
        const uint64_t key = pend[(size_t)pendIdx].key;
        const auto li = cur.find(key);
        if (li == cur.end() || !li->second.sh) return;
        Line& L = li->second;
        const auto in = wmLayer.emplace(WmKey{content.a, content.b, track.a, track.b, L.sh->lastStep(), L.sh->watchReach.size(), L.camTouch}, key);
        if (in.second) return;
        const auto fi = cur.find(in.first->second);
        if (fi == cur.end() || !fi->second.sh || fi->second.sh == L.sh) return;
        Line& F = fi->second;
        if (g_worldMergeCheck) {
            if (const char* why = L.sh->worldDiff(*F.sh)) { if (++wmCollisions <= 20) std::printf("worldmergecheck: layer %lld: two timelines with one key differ in %s\n", lastT, why); return; }
            if (!L.orig) L.orig = L.sh;
        }
        L.sh = F.sh; L.shared = true; F.shared = true; ++wmMerged;
    }

    void wmVerify(Pending& p, Line& child, double wx, double wy, bool hit, const std::vector<int>& tp, const std::vector<int>& grav) {
        if (!p.parent) return;
        const std::shared_ptr<gdtrig::TrigShadow> src = p.parent->orig ? p.parent->orig : (hit ? p.parent->sh : std::shared_ptr<gdtrig::TrigShadow>());
        if (!src) return;
        auto m = std::make_shared<gdtrig::TrigShadow>(*src);
        feed(*m, p, p.parent->told);
        setCamAt(*m, lastT);
        dp::gdcam::CamState cs = p.parent->cam;
        if (camModelOn) camModelStep(*m, cs, p.x, p.frame, &p.live, true, p.camTouch);
        m->step(lastT, wx, wy);
        if (camModelOn) camModelAfter(*m, cs);
        ++wmChecked;
        const char* why = child.sh->worldDiff(*m);
        if (!why && camModelOn && !dp::gdcam::camSame(child.cam, cs)) why = "the line's camera";
        std::vector<int> tp2, grav2;
        stepFiresOf(*m, lastT, tp2, grav2);
        if (!why && tp2 != tp) why = "the step's Teleport fires";
        if (!why && grav2 != grav) why = "the step's Gravity fires";
        if (why && ++wmViolations <= 20) std::printf("worldmergecheck: layer %lld (%s): the line's own step differs in %s\n", lastT, hit ? "shared step" : "stepped from a merged parent", why);
        child.orig = std::move(m);
    }

    gdtrig::CowPages<gdtrig::ObjState>::Interner pdTable;
    std::atomic<uint64_t> pdEpoch{1}; std::atomic<long long> pdStepSeen{0}, pdStepRep{0};
    void pdAfterStep(gdtrig::TrigShadow& m) {
        if (!g_pageDedup) return;
        thread_local gdtrig::CowPages<gdtrig::ObjState>::Rep rep;
        const uint64_t e = pdEpoch.load(std::memory_order_relaxed);
        if (rep.epoch != e) { rep.v.clear(); rep.epoch = e; }
        const size_t s0 = rep.seen, r0 = rep.replaced;
        m.objs.internRep(rep);
        pdStepSeen.fetch_add((long long)(rep.seen - s0), std::memory_order_relaxed); pdStepRep.fetch_add((long long)(rep.replaced - r0), std::memory_order_relaxed);
    }
    long long pdSeen = 0, pdRep = 0, pdLayers = 0; double pdMs = 0.0;
    void dedupLayer() {
        const auto a = Clock::now();
        pdTable.seen = pdTable.replaced = 0;
        for (auto& kv : cur) if (kv.second.sh) kv.second.sh->objs.internPrivate(pdTable);
        pdTable.clear(); pdEpoch.fetch_add(1, std::memory_order_relaxed);
        pdSeen += (long long)pdTable.seen; pdRep += (long long)pdTable.replaced; ++pdLayers;
        pdMs += std::chrono::duration<double, std::milli>(Clock::now() - a).count();
    }
    void endLayer() {
        if (pend.empty()) return;
        std::unordered_map<Line*, int> claims;
        for (const Pending& p : pend) if (p.parent && !p.stepped) ++claims[p.parent];
        std::vector<std::shared_ptr<gdtrig::TrigShadow>> mine(pend.size());
        std::vector<dp::gdcam::CamState> freshCam(pend.size());
        {
            std::unordered_set<uint64_t> wk, fs;
            long long par = 0;
            for (const Pending& p : pend) { wk.insert(p.wk); fs.insert(p.fs); par += p.parents; }
            Bucket& b = buckets[lastT / 2000];
            ++b.layers; b.keys += (long long)pend.size(); b.worlds += (long long)wk.size(); b.sigs += (long long)fs.size(); b.parents += par;
            b.maxKeys = std::max(b.maxKeys, (long long)pend.size()); b.maxWorlds = std::max(b.maxWorlds, (long long)wk.size()); b.maxSigs = std::max(b.maxSigs, (long long)fs.size());
            ++wLayers; wKeys += (long long)pend.size(); wWorlds += (long long)wk.size(); wSigs += (long long)fs.size(); wParents += par;
            wMaxWorlds = std::max(wMaxWorlds, (long long)wk.size()); wMaxSigs = std::max(wMaxSigs, (long long)fs.size());
            ++worldHist[(long long)wk.size()];
        }
        const auto t0 = Clock::now();
        for (size_t i = 0; i < pend.size(); ++i) {
            Line* par = pend[i].parent;
            if (pend[i].stepped) { mine[i] = pend[i].sh; continue; }
            if (!par) { mine[i] = freshTimeline(pend[i], freshCam[i]); ++fresh; anchorRngCheck(*mine[i]); }
            else if (--claims[par] == 0 && !par->taken && !par->shared) { par->taken = true; mine[i] = par->sh; ++moves; feed(*mine[i], pend[i], par->told); }
            else { mine[i] = std::make_shared<gdtrig::TrigShadow>(*par->sh); ++copies; feed(*mine[i], pend[i], par->told); }
        }
        const auto t1 = Clock::now();
        std::vector<std::vector<std::pair<double, double>>> pre(pend.size());
        bool anySnap = false;
        for (size_t i = 0; i < pend.size(); ++i) {
            if (!pend[i].snap) continue;
            anySnap = true;
            const auto s0 = Clock::now();
            pre[i].reserve(pend[i].objs.size());
            if (pend[i].stepped) { for (size_t k = 0; k < pend[i].objs.size(); ++k) pre[i].push_back({1e18, 1e18}); continue; }
            for (const SnapObj& o : pend[i].objs) {
                const auto bi = mine[i]->byUid.find(o.uid);
                pre[i].push_back(bi == mine[i]->byUid.end() ? std::make_pair(1e18, 1e18) : std::make_pair(mine[i]->objs[bi->second].x, mine[i]->objs[bi->second].y));
            }
            snapMs += std::chrono::duration<double, std::milli>(Clock::now() - s0).count();
        }
        for (size_t i = 0; i < pend.size(); ++i) {
            if (pend[i].stepped) continue;
            setCamAt(*mine[i], lastT);
            Line L; L.sh = mine[i]; L.x = pend[i].x; L.told = pend[i].bits; L.evtold = pend[i].evg; for (int b = 0; b < kTouchBits; ++b) L.fb[b] = pend[i].fb[b];
            L.camTouch = pend[i].camTouch;
            if (camModelOn) {
                if (pend[i].parent) L.cam = pend[i].parent->cam;
                else L.cam = freshCam[i];
                camModelStep(*mine[i], L.cam, pend[i].x, pend[i].frame, &pend[i].live, true, pend[i].camTouch);
            }
            { double wx = pend[i].x, wy = 0.0; stepCoords(pend[i].frame, pend[i].x, wx, wy); const bool wyOk = supplyWorld && pend[i].frame == 0 && std::isfinite(pend[i].wy); if (wyOk) wy = pend[i].wy; const bool wxOk = supplyWorld && (pend[i].frame & 1) && std::isfinite(pend[i].wx); if (wxOk) wx = pend[i].wx; mine[i]->step(lastT, wx, wy); pdAfterStep(*mine[i]); if (camModelOn) camModelAfter(*mine[i], L.cam); }
            cur[pend[i].key] = std::move(L);
            ++steps;
        }
        const auto t2 = Clock::now();
        if (anySnap) {
            const auto c0 = Clock::now();
            ++chkLayers;
            for (size_t i = 0; i < pend.size(); ++i) {
                if (!pend[i].snap) continue;
                ++chkGroups;
                gdGroup(pend[i], pend[i].x);
                const gdtrig::TrigShadow& Z = *mine[i];
                for (size_t k = 0; k < pend[i].objs.size(); ++k) {
                    const SnapObj& o = pend[i].objs[k];
                    const auto bi = Z.byUid.find(o.uid);
                    const auto wi = watch.empty() ? watch.end() : watch.find(o.uid);
                    if (wi != watch.end()) ++wi->second.snaps;
                    if (bi == Z.byUid.end()) { ++chkNotInShadow; if (wi != watch.end()) ++wi->second.notIn; dbgI = i; dbgN = pend.size(); gdCompare(pend[i].x, o, nullptr, pend[i].bits, pend[i].fb); continue; }
                    if (!Z.coveredObject(bi->second) || !Z.actedOnByModelled(bi->second)) { ++chkUncovered; if (wi != watch.end()) ++wi->second.uncov; dbgI = i; dbgN = pend.size(); gdCompare(pend[i].x, o, nullptr, pend[i].bits, pend[i].fb); continue; }
                    const gdtrig::ObjState& S = Z.objs[bi->second];
                    const double dT = std::max(std::fabs(S.x - o.x), std::fabs(S.y - o.y));
                    const double dP = pre[i][k].first > 1e17 ? 1e18 : std::max(std::fabs(pre[i][k].first - o.x), std::fabs(pre[i][k].second - o.y));
                    dbgI = i; dbgN = pend.size(); gdCompare(pend[i].x, o, &S, pend[i].bits, pend[i].fb);
                    UidStat& us = uidStat[o.uid];
                    ++chkObjs; ++us.n;
                    const bool okT = dT <= 0.01, okP = dP <= 0.01;
                    if (okT) { ++chkAtT; ++us.atT; }
                    else if (okP) { ++chkAtPrev; ++us.atPrev; }
                    else { ++chkNone; ++us.none; if (wi != watch.end() && wi->second.firstNoneT < 0) { wi->second.firstNoneT = lastT; wi->second.firstNoneD = dT; } }
                    us.maxD = std::max(us.maxD, dT); us.sumD += dT;
                    ++chkHist[dT <= 0.01 ? 0 : dT <= 0.5 ? 1 : dT <= 2.0 ? 2 : dT <= 20.0 ? 3 : 4];
                }
                pend[i].objs.clear();
            }
            chkMs += std::chrono::duration<double, std::milli>(Clock::now() - c0).count();
        }
        copyMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
        stepMs += std::chrono::duration<double, std::milli>(t2 - t1).count();
        pend.clear(); actPend = -1;
        ++layers;
        maxLines = std::max(maxLines, (long long)cur.size());
        sumLines += (long long)cur.size();
        if (layers % 256 == 0) {
            for (const auto& kv : cur) {
                const gdtrig::TrigShadow& Z = *kv.second.sh;
                long long n = 0;
                for (size_t i = 0; i < Z.objs.size(); ++i) {
                    const gdtrig::ObjState& a = Z.objs[i]; const gdtrig::ObjState& b = init[i];
                    if (a.x != b.x || a.y != b.y || a.rot != b.rot || a.counter != b.counter || a.ax != b.ax || a.ay != b.ay) ++n;
                }
                const double kb = ((double)n * 48.0 + (double)Z.dynPrivBytes()) / 1024.0;
                snapSumKB += kb; ++snapSamples; snapMaxKB = std::max(snapMaxKB, kb);
            }
        }
        if (layers % 2000 == 0) print(reportFull);
    }

    double grpEnsureMs = 0, grpLayerMs = 0, grpTakeCheckMs = 0, grpMemoClearMs = 0;
    double nowMemoStoreMs = 0, copyPagesUs = 0, copySpawnUs = 0; long long copySampleN = 0; long long copyCensusN = 0, copyCensusSum[5] = {0, 0, 0, 0, 0}, copyCensusMax[5] = {0, 0, 0, 0, 0};
    double grpTotalMs = 0, grpEndLayerMs = 0, grpClearMs = 0, grpPre = 0, grpFind = 0, grpPush = 0, grpStepNow = 0;

    long long camYNoParent = 0, camYNoModel = 0;
    void camYTickFor(Pending& p, long long t) {
        if (!camModelOn) { ++camYNoModel; return; }
        if (!p.parent) { ++camYNoParent; return; }
        dp::gdcam::CamState cs = p.parent->cam;

        p.live = dp::gdcam::CamLive{};
        if (cs.yev.liveWait && p.parent->sh && !dp::gdcam::g_camNoLive) { float ly = 0.0f; ++dp::gdcam::g_camLiveAsked; int lw = 0; if (!p.parent->sh->firstMemberY(cs.yev.tgt, &ly, &lw)) ++dp::gdcam::g_camLiveWhy[(lw < 0 || lw > 4) ? 0 : lw]; else { p.live.ok = true; p.live.g = cs.yev.tgt; p.live.y = ly; ++dp::gdcam::g_camLiveGot; } }
        dp::gdcam::CamYTick yt;
        p.camY.zoomPrev = cs.zoomY.v; p.camY.offYPrev = cs.offY.v;
        { double wx = p.x, wy = 0.0; stepCoords(p.frame, p.x, wx, wy); camModel.step(cs, p.x, nullptr, &yt, wx, supplyWorld ? wy : std::nan(""), &p.live); }
        p.camY.valid = true; p.camY.t = t; p.camY.key = p.key; p.camY.tick = yt;
    }
    CamYGroup camYOfLast() const { return (on && !pend.empty()) ? pendCur().camY : CamYGroup{}; }
    void group(long long t, float dx, uint64_t trigWord, int frame, int rev, uint64_t fsig, int xc, double x, const uint16_t* fireB = nullptr, double wy = std::nan(""), double wxw = std::nan("")) {
        if (!on) return;
        keptSerial = dp::g_ladderSerial; keptGen = dp::g_groupLayersGen;
        const auto gA = Clock::now();
        ensure();
        refreshBoxes();
        camTouchBind();
        grpEnsureMs += std::chrono::duration<double, std::milli>(Clock::now() - gA).count();
        if (!anchorSeen) {
            anchorSeen = true;
            if (!supplyGroups.empty() && base) {
                for (auto gi = supplyGroups.begin(); gi != supplyGroups.end();) {
                    int tu = 0;
                    int mu = 0;
                    if (base->groupTouchBehind(*gi, x, &tu)) {
                        if (noteBehind(*base, *gi, x)) { std::printf("trigsupply: group %d stays supplied: its touch trigger(s) behind the anchor (x %.1f) are all decided by the anchor's history\n", *gi, x); ++gi; continue; }
                        std::printf("trigsupply: group %d is NOT supplied: a touch trigger %d that acts on it has its box behind the anchor (x %.1f): the touch fired before the anchor and the shadow has no Event for it\n", *gi, tu, x);
                        gi = supplyGroups.erase(gi);
                    } else if (supplyAll && base->groupGateTouchBehind(*gi, x, &tu, &mu)) {
                        if (noteBehind(*base, *gi, x)) { std::printf("trigsupply: group %d stays supplied: its touch trigger(s) behind the anchor (x %.1f) are all decided by the anchor's history\n", *gi, x); ++gi; continue; }
                        std::printf("trigsupply: group %d is NOT supplied: a touch trigger %d behind the anchor (x %.1f) gates the trigger %d that moves it\n", *gi, tu, x, mu);
                        gi = supplyGroups.erase(gi);
                    } else ++gi;
                }
                if (behindGroups) std::printf("trigsupply: behind the anchor (x %.1f): %lld group(s) with a touch box behind it, %lld of them decided by the anchor's history and kept (%lld of %lld members); the touch triggers: %lld entered, %lld not entered, undecided: no payload %lld, no x track %lld, not run %lld, toggle block %lld, multi %lld, box rides a mover %lld, unknown %lld, touch Spawn %lld\n",
                                              x, behindGroups, behindDecidable, behindDecidableMovers, behindMovers, behindTrigs[0], behindTrigs[1], behindTrigs[2], behindTrigs[3], behindTrigs[4], behindTrigs[5], behindTrigs[6], behindTrigs[7], behindTrigs[8], behindTrigs[9]);
                supplyUids.clear();
                for (int g : supplyGroups) { const auto mi = base->members.find(g); if (mi != base->members.end()) for (size_t i : mi->second) if (!partialGroups.count(g) || base->coveredObject(i) || (supplyDeco && decoInert.count(base->objs[i].uid))) supplyUids.push_back(base->objs[i].uid); }
                finishSupply();
                if (supplyAll) { std::printf("trigsupply: --trigsupply-all groups after the anchor check:"); for (int g : supplyGroups) std::printf(" %d", g); std::printf("\n"); }
            }
        }
        const auto gL0 = Clock::now();
        if (t != lastT) {
            const auto eA = Clock::now();
            endLayer();
            grpEndLayerMs += std::chrono::duration<double, std::milli>(Clock::now() - eA).count();
            if (g_pageDedup) dedupLayer();
            const auto cA = Clock::now();
            evOwnPrev.swap(evOwnCur); evOwnCur.clear(); if (lastT >= 0 && t != lastT + 1) evOwnPrev.clear();
            prev.swap(cur);
            cur.clear();
            grpClearMs += std::chrono::duration<double, std::milli>(Clock::now() - cA).count();
            if (lastT >= 0 && t != lastT + 1) {
                if (++layerJumps <= 20) std::printf("trigshadowlive: layer %lld follows layer %lld: the %zu parent timeline(s) of the earlier search are dropped\n", t, lastT, prev.size());
                prev.clear();
            }
            lastT = t;
            const auto mc0 = Clock::now();
            stepMemo.clear();
            wmLayer.clear();
            grpMemoClearMs += std::chrono::duration<double, std::milli>(Clock::now() - mc0).count();
            layerMoved = false;
            layerTake = false;
            if (take && !gdev::g_evCanonCheck && supplyOn() && annT == t && !annKeys.empty()) {
                const auto tk0 = Clock::now();
                std::vector<uint64_t> ks; ks.reserve(annKeys.size());
                bool ok = true;
                for (size_t i = 0; i < annKeys.size() && ok; ++i) {
                    const GroupIn in = i < annIn.size() ? annIn[i] : GroupIn{};
                    const uint64_t lk = lookKeyOf(annKeys[i], in);
                    const auto ai = namedParent(lk, in);
                    if (ai != prev.end()) ks.push_back(ai->first);
                    else ok = false;
                }
                std::sort(ks.begin(), ks.end());
                if (ok) ok = std::adjacent_find(ks.begin(), ks.end()) == ks.end();
                layerTake = ok;
                if (ok) ++takeLayers; else ++takeCopyLayers;
                grpTakeCheckMs += std::chrono::duration<double, std::milli>(Clock::now() - tk0).count();
            }
        }
        else if (singlePath && layerMoved) {
            if (++singleViolations == 1) std::printf("trigsupply: ERROR a second group at layer %lld after the first took its parent timeline over (singlePath): the supply is switched off\n", t);
            supplySaved = supplyGroups;
            supplyGroups.clear();
        }
        const auto g1 = Clock::now();
        grpLayerMs += std::chrono::duration<double, std::milli>(g1 - gL0).count();
        ++groupsSeen;
        const GroupIn in = gin; gin = GroupIn{};
        const uint64_t k0 = keyOf(dx, trigWord, frame, rev, fsig, xc);
        if (g_b2WorldOn) { const uint64_t e = gdtrig::wkMix(k0, (uint64_t)t + 0x9e3779b97f4a7c15ull); g_b2WorldSum.fetch_add(e); g_b2WorldSeq.store(gdtrig::wkMix(g_b2WorldSeq.load(), e)); g_b2WorldGroups.fetch_add(1); }
        const uint64_t k = storeKeyOf(k0, in), lk = lookKeyOf(k0, in);
        Line* par = nullptr;
        const auto pi = namedParent(lk, in);
        if (pi != prev.end() && pi->first != lk) ++parentByWorld;
        if (pi != prev.end()) par = &pi->second;
        else {

            Line* ok = nullptr;
            for (auto& kv : prev) {
                const Line& L = kv.second;
                bool same = (L.told & ~trigWord) == 0;

                if (same && fireB) for (int b = 0; b < kTouchBits && same; ++b) {
                    if (!((L.told >> b) & 1ull) || L.fb[b] == fireB[b]) continue;
                    const long long moving = (size_t)b < g_touchMoveTicks.size() ? (long long)g_touchMoveTicks[(size_t)b] : 0;
                    if (moving > 0 && (t - (long long)fireB[b] < moving || t - (long long)L.fb[b] < moving)) same = false;
                }
                if (same && (!ok || std::fabs(L.x - x) < std::fabs(ok->x - x))) ok = &kv.second;
            }
            if (ok) { par = ok; ++parentOwnHistory; }
            else if (!prev.empty()) {
                ++parentFallback;
                static int shownFb = 0;
                if (shownFb++ < 12) std::printf("trigshadowlive: parent fallback at layer %lld (x %.4f, touch latch %llx): no timeline of layer %lld was told only the touches this group has, entered at the same ticks; the nearest in x is taken (the old pick)\n", t, x, (unsigned long long)trigWord, lastT - 1);
                for (auto& kv : prev) if (!par || std::fabs(kv.second.x - x) < std::fabs(par->x - x)) par = &kv.second;
            }
        }
        const auto g2 = Clock::now();
        actPend = -1;
        pend.push_back({k, x, par});
        pend.back().dx = dx;
        pend.back().frame = frame;
        pend.back().wy = wy;
        pend.back().wx = wxw;
        if (xcont) { auto& v = seenX[t]; bool has = false; for (const auto& e : v) if (e.first == dx) { has = true; break; } if (!has && v.size() < 8) v.push_back({dx, x}); }
        pend.back().bits = trigWord;
        pend.back().btn = in.btn;
        pend.back().evg = in.evg;
        pend.back().camTouch = in.camTouch;
        pend.back().alts = in.alts;
        pend.back().cross = in.cross; pend.back().cross0 = in.cross0; pend.back().cross1 = in.cross1;
        if (fireB) { for (int b = 0; b < kTouchBits; ++b) pend.back().fb[b] = fireB[b]; }
        if (par) { pend.back().hasParentKey = true; pend.back().parentNamed = pi != prev.end(); pend.back().parentKey = (pi != prev.end()) ? pi->first : [&] { for (auto& kv : prev) if (&kv.second == par) return kv.first; return (uint64_t)0; }(); }
        { auto mix = [](uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; };
          pend.back().wk = mix(mix(mix(0x7ULL, trigWord), fsig), (uint64_t)(uint32_t)xc); pend.back().fs = fsig; }
        const auto g3 = Clock::now();
        if (g_camy) camYTickFor(pend.back(), t);
        if (supplyOn()) { if (batching) batchPend.push_back(pend.size() - 1); else stepNow(pend.back()); }
        const auto g4 = Clock::now();
        grpTotalMs += std::chrono::duration<double, std::milli>(g4 - gA).count();
        grpPre += std::chrono::duration<double, std::milli>(g1 - gA).count(); grpFind += std::chrono::duration<double, std::milli>(g2 - g1).count();
        grpPush += std::chrono::duration<double, std::milli>(g3 - g2).count(); grpStepNow += std::chrono::duration<double, std::milli>(g4 - g3).count();
    }

    void print(bool full = true) const {
        if (!on || !layers) return;
        if (gpBatches) std::printf("grouppar: %lld layers batched, %lld steps, %lld taken from an earlier group, %lld layers left serial; check: %lld compared, %lld differ\n", gpBatches, gpSteps, gpFollow, gpSerial, gpChecked, gpDiffer);
        if (g_worldMerge) std::printf("worldmerge: %lld lines took an equal timeline, %lld steps shared by the memo; check: %lld steps compared, %lld differ, %lld merged pairs differ\n", wmMerged, sharedSteps, wmChecked, wmViolations, wmCollisions);
        std::printf("trigshadowlive: layers %lld groups %lld (timelines a layer: mean %.2f max %lld) steps %lld, took over %lld, copied %lld (splits and new keys), fresh %lld; "
                    "step %.4f ms each, copy %.3f ms each; snapshot of a timeline (sampled %lld): mean %.1f KB max %.1f KB\n",
                    layers, groupsSeen, (double)sumLines / (double)layers, maxLines, steps, moves, copies, fresh,
                    steps ? stepMs / (double)steps : 0.0, copies + fresh ? copyMs / (double)(copies + fresh) : 0.0,
                    snapSamples, snapSamples ? snapSumKB / (double)snapSamples : 0.0, snapMaxKB);
        if (gdev::g_evCanonCheck) {
            std::printf("trigshadowlive: --evcanoncheck: groups %lld, member lineages stepped %lld (a Tap count at its cap: %lld), no line %lld; different from the group's timeline %lld (at the cap: %lld), objects elsewhere in %lld (worst %.4f px), camera differs in %lld;", evcGroups, evcLines, evcSat, evcNoLine, evcDiff, evcDiffSat, evcPlaceDiff, evcWorst, evcCamDiff);
            for (const auto& kv : evcWhy) std::printf(" first-differing %s %lld", kv.first.c_str(), kv.second);
            static const char* const how[5] = {"same chain", "Tap press counts differ", "Tap steps differ inside the window", "Tap steps differ older than the window", "same Tap tokens, other events differ"};
            for (int a = 0; a < 2; ++a) for (int b = 0; b < 5; ++b) if (evcCause[a][b][0] + evcCause[a][b][1] + evcCause[a][b][2]) std::printf("; parents %s, %s: camera alone %lld, places %lld, other %lld", a ? "already differ" : "equal", how[b], evcCause[a][b][0], evcCause[a][b][1], evcCause[a][b][2]);
            for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) for (int c = 0; c < 2; ++c) if (evcCnt[a][b][c]) std::printf("; press counts differ with %s edge counts, tapN %s, %s: %lld", a ? "equal" : "different", b ? "different" : "equal", c ? "at the cap" : "below the cap", evcCnt[a][b][c]);
            for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) if (evcLast[a][b]) std::printf("; equal edge counts, newest Tap token %s, held button %s: %lld", a ? "of another kind" : "of one kind", b ? "differs" : "equal", evcLast[a][b]);
            if (evcEdgeOff) std::printf("; of those, member chains whose edges are not their tapN %lld", evcEdgeOff);
            std::printf("; carried across layers (up to %d): %lld lineage steps from a lineage's own earlier line, %lld of them different", kEvcDepth, evcCarried, evcCarriedDiff);
            if (!gdtrig::g_countForms.empty()) std::printf("; Count form: differing lines compared %lld, with a body-meetable object more than 0.01 px elsewhere after the form %lld (worst %.4f px), not compared (no truth line) %lld", evcFormLines, evcFormPlaces, evcFormWorst, evcFormNoTruth);
            if (!gdtrig::g_countForms.empty()) { std::printf("; form objects off:"); int n = 0; for (const auto& kv : evcFormUid) { if (++n > 12) break; std::printf(" uid %d x%lld %.3f px", kv.first, kv.second.first, kv.second.second); } std::printf(" (%zu)", evcFormUid.size()); }
            std::printf("; own line and chain %lld different %lld; same chain, another line %lld different %lld; another chain %lld different %lld", evcKind[0], evcKindDiff[0], evcKind[1], evcKindDiff[1], evcKind[2], evcKindDiff[2]);
            std::printf("\n");
            std::printf("evchit: %zu objects a body can meet; differing lineages with such an object elsewhere %lld (by %.4f px at most; camera differs too in %lld), else differing in angle / switch / scale %lld (camera %lld), none of them differing %lld (camera %lld)\n", evcSolid.size(), evcHit[0], evcHitWorst, evcHitCam[0], evcHit[1], evcHitCam[1], evcHit[2], evcHitCam[2]);
            { static const char* const how[5] = {"same chain", "Tap press counts differ", "Tap steps differ inside the window", "Tap steps differ older than the window", "same Tap tokens, other events differ"};
              for (int a = 0; a < 2; ++a) for (int b = 0; b < 5; ++b) if (evcHitCause[a][b][0] + evcHitCause[a][b][1]) std::printf("evchit: parents %s, %s: places %lld, other state %lld\n", a ? "already differ" : "equal", how[b], evcHitCause[a][b][0], evcHitCause[a][b][1]); }
            { std::vector<std::pair<long long, int>> v; for (const auto& kv : evcHitUid) v.push_back({kv.second.first, kv.first}); std::sort(v.rbegin(), v.rend()); std::printf("evchituid: %zu object(s);", evcHitUid.size()); for (size_t i = 0; i < v.size() && i < 12; ++i) std::printf(" uid %d x%lld %.3f px%s", v[i].second, v[i].first, evcHitUid.at(v[i].second).second, evcLockUids.count(v[i].second) ? " (lock)" : ""); std::printf("\n"); }
            for (const auto& kv : evcHitSplit) std::printf("evchitsplit: %lld: %s\n", kv.second, kv.first.c_str());
            std::printf("evcpend: groups %lld, with the pending crossing split off %lld (+%.2f%%)\n", evcPendBase, evcPendGroups, evcPendBase ? 100.0 * (double)(evcPendGroups - evcPendBase) / (double)evcPendBase : 0.0);
            std::printf("evcmissing: members with no line of the layer before %lld, lineages whose line was gone %lld, layers %lld\n", evcNoWorld, evcNoLine, layers);
            for (const auto& kv : evcSplit) std::printf("evc309: %lld places differ: %s\n", kv.second, kv.first.c_str());
            std::printf("evclock: %zu Move(s) locked to the player, %zu target object(s); places-differ cases with the differing objects all lock objects %lld, some %lld, none %lld; differing objects lock %lld, other %lld\n", evcLockTrig.size(), evcLockUids.size(), evcLockCase[0], evcLockCase[1], evcLockCase[2], evcLockObj[0], evcLockObj[1]);
            std::printf("evclock: layer groups past the first such trigger %lld, members %lld, groups with more than one x %lld, distinct x a group mean %.3f max %lld, x spread mean %.3f max %.3f px\n", evcLkGroups, evcLkMembers, evcLkApart, evcLkGroups ? (double)evcLkDistinct / (double)evcLkGroups : 0.0, evcLkMaxDistinct, evcLkGroups ? evcLkSpread / (double)evcLkGroups : 0.0, evcLkMaxSpread);
            std::printf("evclock: groups %lld over %lld layers; split by the lock crossings' x they would be %lld (+%.2f%%), most digests in one group %lld\n", evcOffGroups, evcBLayers, evcBGroups, evcOffGroups ? 100.0 * (double)(evcBGroups - evcOffGroups) / (double)evcOffGroups : 0.0, evcBMax);
            for (const auto& kv : evcCross) { double cx = 0; for (const auto& t : evcLockTrig) if (t.first == kv.first) cx = t.second; std::printf("evclock: trigger %d (x %.2f) crossed by %lld states at %zu distinct x (%.4f .. %.4f)\n", kv.first, cx, kv.second.first, kv.second.second.size(), (double)*kv.second.second.begin(), (double)*kv.second.second.rbegin()); }
        }
        if (evFedNodes || evNotAncestor.load()) std::printf("trigshadowlive: game events handed to the timelines: %lld, listener calls %lld; groups whose parent's digest was not on their chain: %lld\n", evFedNodes.load(), evListenerCalls.load(), evNotAncestor.load());
        if (grpTotalMs > 0) std::printf("trigshadowlive: group() %.0f ms in all (endLayer %.0f ms, dropping the older layer %.0f ms); before the key %.0f, find parent %.0f, push %.0f, stepNow %.0f\n", grpTotalMs, grpEndLayerMs, grpClearMs, grpPre, grpFind, grpPush, grpStepNow);
        if (grpTotalMs > 0) std::printf("trigshadowlive: group() before the key: ensure+refreshBoxes %.0f ms, layer change %.0f ms (endLayer %.0f, dropping the older layer %.0f, take check %.0f), anything else %.0f ms\n", grpEnsureMs, grpLayerMs, grpEndLayerMs, grpClearMs, grpTakeCheckMs, grpPre - grpEnsureMs - grpLayerMs);
        if (grpTotalMs > 0) std::printf("trigshadowlive: the layer change's remainder: stepMemo.clear() %.0f ms, anything else %.0f ms; the memo's store (inside stepNow's store) %.0f ms; memo stores %lld, memo hits (steps taken from it) %lld of %lld group steps\n", grpMemoClearMs, grpLayerMs - grpEndLayerMs - grpClearMs - grpTakeCheckMs - grpMemoClearMs, nowMemoStoreMs, memoStores, sharedSteps, groupsSeen);
        {
            static const char* const ml = std::getenv("DP_MEMOLOG");
            if (ml && groupsSeen > 0) if (FILE* f = std::fopen(ml, "a")) { std::fprintf(f, "groups %lld stores %lld hits %lld\n", (long long)groupsSeen, (long long)memoStores, (long long)sharedSteps); std::fclose(f); }
        }
        if (copySampleN > 0) std::printf("trigshadowlive: of a copy (sampled %lld, one in 64): the object pages' table copied and dropped %.1f us, the two spawn lists copied and dropped %.1f us\n", copySampleN, copyPagesUs / copySampleN, copySpawnUs / copySampleN);
        if (copyCensusN > 0) std::printf("trigshadowlive: a copied timeline holds (mean / max elements over %lld copies): histories %.0f / %lld, spawn lists %.0f / %lld, step-keyed maps %.0f / %lld, pending+cmds+listeners %.0f / %lld, keyed tables %.0f / %lld\n", copyCensusN, (double)copyCensusSum[0] / copyCensusN, copyCensusMax[0], (double)copyCensusSum[1] / copyCensusN, copyCensusMax[1], (double)copyCensusSum[2] / copyCensusN, copyCensusMax[2], (double)copyCensusSum[3] / copyCensusN, copyCensusMax[3], (double)copyCensusSum[4] / copyCensusN, copyCensusMax[4]);
        if (nowCopyMs + nowStepMs > 0) std::printf("trigshadowlive: stepNow parts (ms): take-over %.0f (%lld timelines), copy %.0f (%lld), fresh %.0f (%lld), feed %.0f; before the step proper (Line, camera at the tick, camera model) %.0f, the step proper %.0f, after it %.0f; the events scan %.0f, the store %.0f\n", nowTakeMs, moves, nowCopyOnlyMs, copies, nowFreshMs, fresh, nowFeedMs, nowCamMs, nowStepProperMs, nowStepMs - nowCamMs - nowStepProperMs, nowEvScanMs, nowStoreMs);
        if (nowCopyMs + nowStepMs > 0) std::printf("trigshadowlive: stepNow %lld calls: copy+feed %.0f ms, supply table %.0f ms, step %.0f ms, rest %.0f ms; shared-table clones %lld\n", supGroupsDone, nowCopyMs, nowFillMs, nowStepMs, nowTailMs, (long long)gdtrig::g_sharedConstClones.load());
        { static const bool cowStat = std::getenv("COWPAGES_STAT") != nullptr;
          if (cowStat) std::printf("trigshadowlive: object pages: %zu a timeline; %lld page-table copies, %lld pages cloned by a write\n", base ? base->objs.pageCount() : (size_t)0, (long long)gdtrig::g_cowPageCopies.load(), (long long)gdtrig::g_cowPageClones.load());
          if (cowStat && !cur.empty() && cur.begin()->second.sh) std::printf("trigshadowlive: a timeline's other copied members (elements): %s\n", cur.begin()->second.sh->copiedSizes().c_str());
          if (cowStat && worldStatOn()) std::printf("trigshadowlive: world hash: %lld steps hashed (before and after), %.0f ms; purity pairs %lld, violations %lld\n", wsSteps, wsHashMs, wsPairs, wsViol); }
        if (events || replay)
            std::printf("trigshadowlive: events %s (step shift %d), replay %s: %lld touch Events given, %lld parentless timelines replayed (%lld steps, %.2f ms), %lld without an x track\n",
                        events ? "on" : "off", evShift, (replay || events) ? "on" : "off", evGiven.load(), evReplays, evReplaySteps, evReplayMs, evNoTrack);
            if (orbTokFed || gdev::g_orbTokMade.load()) std::printf("trigshadowlive: Toggle Orb fires outside the touch-box window: %lld put on a chain by the states, %lld handed to a timeline\n", gdev::g_orbTokMade.load(), orbTokFed.load());
            if (pickTokFed.load() || gdev::g_pickTokMade.load()) std::printf("trigshadowlive: pickuptok: %lld contact(s) put on a chain by the states, %lld handed to a timeline\n", gdev::g_pickTokMade.load(), pickTokFed.load());
        if (g_evRaisedGiven) std::printf("trigshadowlive: evraised: %zu event(s) before the anchor, %lld filed into replays\n", g_evRaised.size(), evRaisedFiled);
        if (!g_evPre.empty()) std::printf("trigshadowlive: evpre: %zu firing(s) before the anchor, %lld listened events filed into replays, %lld firing(s) of an unknown uid\n", g_evPre.size(), evPreGiven, evPreUnknown);
        if (replayKept) std::printf("replaykeep: %lld parentless timeline(s) started from an earlier search's replay\n", replayKept);
        if (replayReused) std::printf("trigshadowlive: %lld parentless timeline(s) started from the call's first replay instead of replaying again\n", replayReused);
        if (gapReplays) std::printf("trigshadowlive: x-track gap: %lld parentless timeline(s) had ticks between the end of the x track and their layer, walked in a straight line, %lld steps\n", gapReplays, gapSteps);
        if (xcont) std::printf("trigshadowlive: xcont:%lld parentless timeline(s) went on past the x track along the call's own layers, %lld steps\n", xcontReplays, xcontSteps);
        if (camModelOn) std::printf("trigshadowlive: cammodel: %lld timeline-layers with the model camera X certain (the follow formula), %lld uncertain (a Static Camera that moves X or a left / right Camera Edge active: screen Areas not run)\n", camCertain.load(), camUncertain.load());
        if (camModelOn && !camTouchBox.empty()) std::printf("trigshadowlive: camtouchrot: %lld timeline-step(s) uncertain by a touch; %lld timeline(s) by the x of a box without a known place\n", camTouchSteps.load(), camTouchRanged.load());
        if (camModelOn && dp::gdcam::g_camTpVoid) std::printf("trigshadowlive: camtpvoid: %lld step(s) took back the camera of the step before (a jump of x); objects under a screen Area in force then %lld, under a running camera lock %lld; of them placed by the supply %lld\n", camTpVoids.load(), camTpArea.load(), camTpLock.load(), camTpSupplied.load());
        if (camModelOn && camLiveSteps.load()) std::printf("trigshadowlive: cammodel: %lld timeline-steps under a follow Static Camera with a moving target: the camera X placed from the live target on %lld, the camera Y on %lld\n", camLiveSteps.load(), camLivePlaced.load(), camLiveYPlaced.load());
        if (gdGrpPath)
            std::printf("trigshadowgd: groups on the game's path (x): %lld; with the game's touch latch and entry ticks %lld (%.2f%%); a box the game had not touched (extra) only %lld, a box the game had overlapped that the latch lacks (missing) only %lld, both %lld; the same boxes entered on other ticks %lld\n",
                        gdGrpPath, gdGrpSame, 100.0 * (double)gdGrpSame / (double)gdGrpPath, gdGrpExtraOnly, gdGrpMissingOnly, gdGrpBoth, gdGrpTick);
        if (!coverGroups.empty() && base) {
            for (int g : coverGroups) {
                const auto mi = base->members.find(g);
                if (mi == base->members.end()) { std::printf("trigshadowcover: group %d has no members in the shadow\n", g); continue; }
                long long cov = 0, notActed = 0, unc = 0; std::string bad;
                for (size_t i : mi->second) {
                    const bool c = base->coveredObject(i), a = base->actedOnByModelled(i);
                    if (c && a) { ++cov; continue; }
                    if (!c) ++unc; else ++notActed;
                    if (bad.size() < 400) { bad += " " + std::to_string(base->objs[i].uid) + (c ? "(not acted on)" : "(uncovered: " + base->whyUncovered(i) + ")"); }
                }
                std::printf("trigshadowcover: group %d: %zu members, %lld covered and moved, %lld uncovered, %lld covered but not acted on by a modelled trigger%s%s\n", g, mi->second.size(), cov, unc, notActed, bad.empty() ? "" : ":", bad.c_str());
            }
        }
        if (gdN) {
            std::printf("trigshadowgd: row-type census of the model's placed movers against the game's rows: A (x, y of row t) %lld, B (x of row t, y of row t+1) %lld, C (x, y of row t+1) %lld, S (nothing moves between the rows) %lld, N (none) %lld\n", tyCat[0], tyCat[1], tyCat[2], tyCat[3], tyCat[4]);
            std::printf("trigshadowgd: census by shadow cover: covered and moved A %lld B %lld C %lld S %lld N %lld | not covered A %lld B %lld C %lld S %lld N %lld\n", tyCatC[1][0], tyCatC[1][1], tyCatC[1][2], tyCatC[1][3], tyCatC[1][4], tyCatC[0][0], tyCatC[0][1], tyCatC[0][2], tyCatC[0][3], tyCatC[0][4]);
            std::printf("trigshadowgd: off row t by class (B / C / N<=0.05 / N 0.05-1 / N>1): covered %lld %lld %lld %lld %lld, of which the shadow is within 0.01 of row t: %lld %lld %lld %lld %lld, within 0.05: %lld %lld %lld %lld %lld; not covered %lld %lld %lld %lld %lld\n",
                        tyBandC[1][0], tyBandC[1][1], tyBandC[1][2], tyBandC[1][3], tyBandC[1][4], tyShOk01[0], tyShOk01[1], tyShOk01[2], tyShOk01[3], tyShOk01[4], tyShOk05[0], tyShOk05[1], tyShOk05[2], tyShOk05[3], tyShOk05[4], tyBandC[0][0], tyBandC[0][1], tyBandC[0][2], tyBandC[0][3], tyBandC[0][4]);
            std::printf("trigshadowgd: N bands (|model - row t| 0.01-0.05 / 0.05-1 / > 1 px): %lld / %lld / %lld; against the nearer of rows t and t+1: %lld / %lld / %lld\n", tyBand[0], tyBand[1], tyBand[2], tyBand[3], tyBand[4], tyBand[5]);
            if (const char* tp = std::getenv("TSGD_TYPEOUT")) { std::ofstream tf(tp); tf << "uid,A,B,C,S,N,n1,n2,n3,m1,m2,m3,max_d0_milli,sum_d0_milli,covered,shadow_far,shadow_far_max_milli,both_far\n"; for (const auto& kv : tyUid) { tf << kv.first; for (int k = 0; k < 17; ++k) tf << ',' << kv.second[(size_t)k]; tf << '\n'; } }
            std::printf("trigshadowgd: %lld movers on the game's path held against the game's own rows: the model within 0.01 for %lld (%.2f%%), the shadow within 0.01 for %lld (%.2f%%), both %lld; shadow off: %lld (%lld skipped: the group's touch latch is not the game's)\n",
                        gdN, gdModelOk, 100.0 * (double)gdModelOk / (double)gdN, gdShadowOk, 100.0 * (double)gdShadowOk / (double)gdN, gdBoth, gdOff, gdMaskSkip);
            std::printf("trigshadowgd: %lld mover-layers left out: after the end of the flight grouptrace_last records\n", gdBeyond);
            std::printf("trigshadowgd: latch skips on the game's path: mask has a box the game had not entered %lld, lacks one the game had %lld, both %lld; same boxes, entered on another tick: latch earlier by >5 / 3-5 / 1-2 ticks %lld %lld %lld, later by 1-2 / 3-5 / >5 %lld %lld %lld\n", gdSkExtra, gdSkMissing, gdSkBoth, gdSkTick[0], gdSkTick[1], gdSkTick[2], gdSkTick[3], gdSkTick[4], gdSkTick[5]);
            std::printf("trigshadowgd: %lld further mover-layers left out: the game's row has its centre below y = 0 (getObjectRect pulls such a rect's top edge to 0, so the row is not the place; TSGD_KEEPNEG=1 keeps them)\n", gdClampSkip);
            std::vector<std::pair<int, std::pair<long long, long long>>> v(gdUidBad.begin(), gdUidBad.end());
            std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second.first != b.second.first ? a.second.first > b.second.first : a.first < b.first; });
            for (size_t i = 0; i < v.size() && i < 8 && v[i].second.first > 0; ++i)
                std::printf("trigshadowgd:   uid %d: the shadow is off the game's row %lld of %lld times\n", v[i].first, v[i].second.first, v[i].second.second);
        }
        if (gdGrpWanted >= 0) {
            long long ln = 0, ls = 0, lm = 0;
            for (const auto& kv : gdLay) { ln += kv.second[0]; ls += kv.second[1]; lm += kv.second[2]; }
            std::printf("trigshadowgd: group %d (%zu members): %zu layers with a compared member, %lld member-layers: the shadow within 0.01 of the game for %lld (%.2f%%), the model for %lld (%.2f%%); %lld group-layers skipped (the group's touch latch is not the game's)\n",
                        gdGrpWanted, gdGrpMembers.size(), gdLay.size(), ln, ls, ln ? 100.0 * (double)ls / (double)ln : 0.0, lm, ln ? 100.0 * (double)lm / (double)ln : 0.0, gdMaskSkip);
            for (int who = 1; who <= 2; ++who) {
                std::printf("trigshadowgd:   layers where every compared member agrees with the game, %s:", who == 1 ? "shadow" : "model");
                long long s0 = -1, e0 = -1; int shown = 0;
                for (const auto& kv : gdLay) {
                    const bool ok = kv.second[(size_t)who] == kv.second[0];
                    if (ok) { if (s0 < 0) s0 = kv.first; else if (kv.first > e0 + 3) { if (shown++ < 14) std::printf(" %lld-%lld", s0, e0); s0 = kv.first; } e0 = kv.first; }
                    else if (s0 >= 0) { if (shown++ < 14) std::printf(" %lld-%lld", s0, e0); s0 = -1; }
                }
                if (s0 >= 0 && shown++ < 14) std::printf(" %lld-%lld", s0, e0);
                std::printf("%s\n", shown >= 14 ? " ..." : "");
            }
        }
        if (checkEvery > 0 && chkLayers) {
            std::printf("trigshadowcheck: every %d layer(s): %lld layers compared, %lld group snapshots, %lld movers compared (%lld not in the shadow, %lld not covered or not moved by it); "
                        "model = shadow at tick t for %lld (%.2f%%), at tick t-1 for %lld (%.2f%%), neither for %lld (%.2f%%); |diff at t| <=0.01 %lld, <=0.5 %lld, <=2 %lld, <=20 %lld, more %lld; "
                        "cost per compared layer: the model's movers walked %.4f ms + the shadow's before-place %.4f ms + compare %.4f ms\n",
                        checkEvery, chkLayers, chkGroups, chkObjs, chkNotInShadow, chkUncovered,
                        chkAtT, chkObjs ? 100.0 * (double)chkAtT / (double)chkObjs : 0.0, chkAtPrev, chkObjs ? 100.0 * (double)chkAtPrev / (double)chkObjs : 0.0,
                        chkNone, chkObjs ? 100.0 * (double)chkNone / (double)chkObjs : 0.0,
                        chkHist[0], chkHist[1], chkHist[2], chkHist[3], chkHist[4], modelSnapMs / (double)chkLayers, snapMs / (double)chkLayers, (chkMs - snapMs) / (double)chkLayers);
            for (const auto& wkv : watch) {
                const WatchStat& w = wkv.second;
                const auto us = uidStat.find(wkv.first);
                const auto gb = gdUidBad.find(wkv.first);
                std::printf("trigshadowcheck: watch uid %d: model placed it as a mover in %lld compared layers; shadow does not know it %lld, does not cover / move it %lld; compared %lld (at t %lld, at t-1 %lld, neither %lld, max |diff| %.3f)%s",
                            wkv.first, w.snaps, w.notIn, w.uncov, us == uidStat.end() ? 0LL : us->second.n, us == uidStat.end() ? 0LL : us->second.atT, us == uidStat.end() ? 0LL : us->second.atPrev,
                            us == uidStat.end() ? 0LL : us->second.none, us == uidStat.end() ? 0.0 : us->second.maxD, w.firstNoneT >= 0 ? "" : "; ");
                if (w.firstNoneT >= 0) std::printf("; first layer matching neither shadow tick: t=%lld (|diff| %.3f); ", w.firstNoneT, w.firstNoneD);
                if (gb != gdUidBad.end()) std::printf("against the game's rows: the shadow is off %lld of %lld times\n", gb->second.first, gb->second.second);
                else std::printf("against the game's rows: never compared (%s)\n", gdDir.empty() ? "no --trigshadowgd" : "no layer of the group on the game's path");
            }
            std::vector<std::pair<int, UidStat>> v(uidStat.begin(), uidStat.end());
            std::sort(v.begin(), v.end(), [](const std::pair<int, UidStat>& a, const std::pair<int, UidStat>& b) { return a.second.none != b.second.none ? a.second.none > b.second.none : a.first < b.first; });
            for (size_t i = 0; i < v.size() && i < 14; ++i)
                std::printf("trigshadowcheck:   uid %d: %lld compared, %lld at t, %lld at t-1, %lld neither (max |diff| %.3f, mean %.4f)\n", v[i].first, v[i].second.n, v[i].second.atT, v[i].second.atPrev,
                            v[i].second.none, v[i].second.maxD, v[i].second.n ? v[i].second.sumD / (double)v[i].second.n : 0.0);
        }
        if (wLayers) {
            std::printf("trigshadowlive: worlds: %lld layers; a layer holds (mean / max) %.2f / %lld groups (full keys), %.2f / %lld worlds (touch mask + fire signature + xc), %.2f / %lld fire signatures; %.1f parent states stepped (summed over the groups)\n",
                        wLayers, (double)wKeys / (double)wLayers, maxLines, (double)wWorlds / (double)wLayers, wMaxWorlds, (double)wSigs / (double)wLayers, wMaxSigs, (double)wParents / (double)wLayers);
            if (!full) std::printf("trigshadowlive: worlds: %zu buckets of 2000 ticks (one line a bucket in the last report or with --trigshadowreportfull)\n", buckets.size());
            for (const auto& kv : buckets) {
                if (!full) break;
                const Bucket& b = kv.second;
                std::printf("trigshadowlive: worlds bucket t=%lld..%lld: %lld layers, groups %.2f (max %lld), worlds %.2f (max %lld), signatures %.2f (max %lld), parents %.1f\n",
                            kv.first * 2000, kv.first * 2000 + 1999, b.layers, (double)b.keys / (double)b.layers, b.maxKeys, (double)b.worlds / (double)b.layers, b.maxWorlds,
                            (double)b.sigs / (double)b.layers, b.maxSigs, (double)b.parents / (double)b.layers);
            }
            std::printf("trigshadowlive: worlds a layer, histogram:");
            for (const auto& kv : worldHist) std::printf(" %lld:%lld", kv.first, kv.second);
            std::printf("\n");
        }
        wPrint();
        supplyPrint(full);
        std::fflush(stdout);
    }
    ~TrigLive() { if (on) { endLayer(); print(); } }
};
inline TrigLive g_trigLive;

inline uint8_t TrigLive::collLook(double x, double y, double half, uint8_t prev) {
    return g_trigLive.curSh() ? collBitsIn(*g_trigLive.curSh(), x, y, half, prev) : (uint8_t)(prev | gdev::kCollUnknown);
}

inline bool supplyCoversFn(int uid) { return g_trigLive.supplyOn() && g_trigLive.covers(uid); }

inline bool supplyOnHookFn(int uid, int& on) {
    bool b = true;
    if (!g_trigLive.narrowGate.empty() && g_trigLive.narrowGate.count(uid)) return false;
    if (!g_trigLive.supplyOn() || !g_trigLive.onAt(uid, b)) return false;
    on = b ? 1 : 0;
    if (uid == gdev::g_orbDbgUid) gdev::orbDbgOnce(b ? "supply-on" : "supply-off", uid, (long long)g_trigLive.lastT, on);
    return true;
}

}
