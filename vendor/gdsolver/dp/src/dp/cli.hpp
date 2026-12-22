#pragma once
#include "dp/tickrate.hpp"
#include <cstdarg>

#include "dp/reset.hpp"
#include "dp/cam_y_replay.hpp"
#include "dp/cam_y_search.hpp"
#include "dp/clearance.hpp"
#include "dp/prof_sample.hpp"
#include "dp/refwatch.hpp"
#include "dp/search_census.hpp"
#include "dp/model.hpp"
#include "dp/statefile.hpp"
#include "dp/search_dp.hpp"
#include "dp/switch_model.hpp"
#include "dp/removed_flags.gen.hpp"
#include "dp/trigevent_togload.hpp"
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
#include <xmmintrin.h>
#endif

namespace dp {
std::string levelCacheProfile();

inline double g_prepMark[6] = {-1, -1, -1, -1, -1, -1};

inline std::string g_callStages;

inline bool g_b2Cap = false;
inline std::vector<double> g_b2ObjCx;
inline double g_b2Reach = 0.0;
inline std::unordered_map<int, double> g_b2UidCx;
inline long long g_b2TEnd = -1;
inline double g_stageWalkMs = 0, g_stagePostMs = 0;
inline int g_stageWalks = 0, g_stageOnce = 0;

#ifdef _WIN32
extern "C" {
struct DpMemCounters {
    unsigned long cb, pageFaults;
    size_t peakWs, ws, qpPaged, qPaged, qpNonPaged, qNonPaged, pagefile, peakPagefile;
};
__declspec(dllimport) void* __stdcall GetCurrentProcess(void);
__declspec(dllimport) int __stdcall K32GetProcessMemoryInfo(void*, DpMemCounters*, unsigned long);
}
#endif
inline void memStageMark(const char* what) {
    static const bool on = std::getenv("DP_MEMSTAGE") != nullptr;
    if (!on) return;
#ifdef _WIN32
    DpMemCounters m{};
    m.cb = sizeof m;
    K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m);
    static const auto t0 = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("memstage: %s private=%.2f GB ws=%.2f GB at %.0f ms\n", what, m.pagefile / 1073741824.0, m.ws / 1073741824.0, ms);
#else
    std::printf("memstage: %s (not measured here)\n", what);
#endif
}

inline const bool g_memMarkInit = (g_memMark = std::getenv("DP_MEMSTAGE") ? &memStageMark : nullptr, true);

struct LevelTextCache {
    std::string text;

    bool haveRows = false;
    CsvRows rows;
    bool haveTypes = false, havePos = false, haveSpawnX = false;
    std::unordered_map<int, int> types;
    std::unordered_set<int> rotSpawn;
    std::unordered_map<int, std::pair<double, double>> pos;

    std::unordered_map<int, double> spawnX;
};

inline LevelTextCache g_levelTextCache;
inline bool g_csvRows = true;
inline bool g_csvRowsCheck = false;
inline LevelTextCache& levelTextFor(const std::string& text) {
    LevelTextCache& c = g_levelTextCache;
    if (c.text.size() != text.size() || c.text != text) {
        c = LevelTextCache{};
        c.text = text;
    }
    return c;
}

struct GroupFileParse {
    std::string path, bytes;
    std::string sig;
    GroupTimeline one;
    bool deathEnd = false;
    GroupParseMeta meta;
    long long end = -1;
    std::unordered_map<int, uint8_t> init;
    std::string line;
    std::string ovLine;
    std::vector<GroupOverlayUndo> undo;
};
struct GroupLayersCache {
    bool valid = false;
    std::vector<GroupFileParse> files;
    size_t nNormal = 0;
    bool holdDeath = false;
    bool seamKeepOn = false;
    GroupTimeline merged;
    std::shared_ptr<UndoSpill> spill;
    std::unordered_map<int, uint8_t> init;
    std::string report;
    long long endT = -1;
};

inline std::unordered_map<std::string, std::string> g_fileSigHint;

inline bool g_groupSigCheck = false;

inline unsigned long long g_groupIncCalls = 0, g_groupIncHits = 0, g_groupIncKeptBytes = 0, g_groupIncParsedBytes = 0;
inline GroupLayersCache g_groupLayersCache;
inline const GroupTimeline& groupLayersFor(const std::vector<std::string>& normalPaths) {
    GroupLayersCache& c = g_groupLayersCache;
    static const GroupTimeline kNone;
    g_groupInit.clear();
    g_groupsEndT = -1;

    std::vector<std::string> paths = normalPaths;
    const size_t nNormal = paths.size();
    if (g_bootAuto)
        for (const std::string& p : g_groupAutoPaths) paths.push_back(p);
    g_groupAutoTL.clear();
    auto publishAuto = [&]() {
        for (size_t i = nNormal; i < c.files.size(); ++i) g_groupAutoTL.push_back(&c.files[i].one);
    };
    if (paths.empty()) return kNone;
    std::vector<std::string> hint(paths.size());
    for (size_t i = 0; i < paths.size(); ++i) {
        const auto h = g_fileSigHint.find(paths[i]);
        if (h != g_fileSigHint.end()) hint[i] = h->second;
    }
    bool sigHit = c.valid && c.holdDeath == g_groupHoldDeath && c.seamKeepOn == g_seamKeepOn && c.files.size() == paths.size() && c.nNormal == nNormal;
    for (size_t i = 0; i < paths.size() && sigHit; ++i)
        sigHit = !hint[i].empty() && c.files[i].path == paths[i] && c.files[i].sig == hint[i];
    if (sigHit && !g_groupSigCheck) {
        std::fputs(c.report.c_str(), stdout);
        g_groupInit = c.init;
        g_groupsEndT = c.endT;
        publishAuto();
        return c.merged;
    }

    auto cachedBySig = [&](size_t i) -> GroupFileParse* {
        if (hint[i].empty() || g_groupSigCheck) return nullptr;
        for (GroupFileParse& old : c.files)
            if (old.path == paths[i] && old.sig == hint[i]) return &old;
        return nullptr;
    };
    std::vector<std::string> bytes(paths.size());
    std::vector<uint8_t> bySig(paths.size(), 0);

    std::vector<uint8_t> streamed(paths.size(), 0);
    bool readable = true;
    for (size_t i = 0; i < paths.size() && readable; ++i) {
        if (cachedBySig(i)) { bySig[i] = 1; continue; }
        if (!hint[i].empty() && !g_groupSigCheck) {
            streamed[i] = 1;
            readable = std::ifstream(paths[i], std::ios::binary).good();
            continue;
        }
        readable = readFileBytes(paths[i], bytes[i]);
    }
    auto sameFiles = [&]() {
        if (c.files.size() != paths.size() || c.nNormal != nNormal) return false;
        for (size_t i = 0; i < paths.size(); ++i) {
            if (c.files[i].path != paths[i]) return false;
            if (streamed[i]) return false;
            if (bySig[i] ? c.files[i].sig != hint[i] : c.files[i].bytes != bytes[i]) return false;
        }
        return true;
    };
    const bool byteHit = readable && c.valid && c.holdDeath == g_groupHoldDeath && c.seamKeepOn == g_seamKeepOn && sameFiles();

    if (sigHit)
        std::printf("groupsigcheck: %s (%s)\n",
                    byteHit ? "signature hit, bytes agree" : "MISMATCH - a signature hit whose bytes differ",
                    paths[0].c_str());
    if (byteHit) {
        for (size_t i = 0; i < paths.size(); ++i)
            if (!hint[i].empty()) c.files[i].sig = hint[i];
        std::fputs(c.report.c_str(), stdout);
        g_groupInit = c.init;
        g_groupsEndT = c.endT;
        publishAuto();
        return c.merged;
    }

    memStageMark("groups miss");
    ++g_groupLayersGen;

    auto identical = [&](const GroupFileParse& old, size_t i) {
        if (old.path.empty() || old.path != paths[i]) return false;
        if (!hint[i].empty() && !g_groupSigCheck) return old.sig == hint[i];
        return readable && !old.bytes.empty() && old.bytes == bytes[i];
    };

    size_t p = 0;
    if (readable && c.valid && c.seamKeepOn == g_seamKeepOn)
        while (p < nNormal && p < c.nNormal && identical(c.files[p], p)
               && (p == 0 || c.files[p].deathEnd == (g_groupHoldDeath && p + 1 == paths.size())))
            ++p;

    std::vector<GroupFileParse> autoKept(paths.size() - nNormal);
    std::vector<uint8_t> autoHave(paths.size() - nNormal, 0);
    if (readable && c.valid)
        for (size_t i = nNormal; i < paths.size(); ++i)
            for (size_t j = c.nNormal; j < c.files.size(); ++j)
                if (identical(c.files[j], i)) {
                    autoKept[i - nNormal] = std::move(c.files[j]);
                    c.files[j].path.clear();
                    autoHave[i - nNormal] = 1;
                    break;
                }

    if (p >= 1)
        for (size_t j = c.nNormal; j-- > p;)
            if (!undoGroupOverlay(c.merged, c.files[j].undo, c.spill.get())) {
                std::printf("groups: the undo log of %s does not read back as written; the timeline is built again\n", paths[j].c_str());
                p = 0;
                break;
            }
    std::vector<GroupFileParse> files(paths.size());
    GroupTimeline gt;
    std::shared_ptr<UndoSpill> spill;

    GroupTimeline incBase;
    GroupParseMeta incMeta;
    std::unordered_map<int, uint8_t> incInit;
    bool incTry = false;
    if (p == 0 && nNormal == 1 && c.valid && c.nNormal == 1 && !c.files.empty() && c.files[0].path == paths[0] && c.files[0].meta.valid
        && c.holdDeath == g_groupHoldDeath && c.seamKeepOn == g_seamKeepOn && streamed[0] && readable && !g_groupSigCheck) {
        incTry = true;
        incBase = std::move(c.merged);
        incMeta = c.files[0].meta;
        incInit = c.files[0].init;
    }
    const long long incBaseEnd = incTry ? incMeta.endIn : -1;
    if (p >= 1) {
        gt = std::move(c.merged);
        spill = c.spill;
        for (size_t i = 0; i < p; ++i) files[i] = std::move(c.files[i]);
    }

    c = GroupLayersCache{};
    if (!spill) spill = std::make_shared<UndoSpill>(paths[0]);
    std::string report;
    bool allRead = readable;
    for (size_t gi = 0; gi < paths.size(); ++gi) {
        GroupFileParse& f = files[gi];
        const bool normal = gi < nNormal;
        bool kept = false;
        if (normal && gi < p) {
            f.sig = hint[gi];
            kept = true;
            std::fputs(f.line.c_str(), stdout);
            std::fputs(f.ovLine.c_str(), stdout);
        } else if (!normal && autoHave[gi - nNormal]) {
            f = std::move(autoKept[gi - nNormal]);
            f.sig = hint[gi];
            kept = true;
            std::fputs(f.line.c_str(), stdout);
        } else {
            f.path = paths[gi];
            f.sig = hint[gi];
            if (!allRead) {
                f.one = loadGroupTimeline(paths[gi], &f.end, &f.init);
            } else if (!hint[gi].empty() && !g_groupSigCheck) {
                if (normal && gi == 0 && nNormal == 1) {
                    uint64_t kept = 0, parsed = 0;
                    const int r = parseGroupTimelineFileMeta(paths[gi], f.one, &f.end, &f.init, f.meta, incTry ? &incBase : nullptr,
                                                             incTry ? &incMeta : nullptr, incTry ? &incInit : nullptr, incBaseEnd, &kept, &parsed);
                    if (r < 0) allRead = false;
                    if (incTry && r >= 0) {
                        g_groupIncCalls += 1;
                        if (r == 1) {
                            g_groupIncHits += 1;
                            g_groupIncKeptBytes += kept;
                            g_groupIncParsedBytes += parsed;
                        }
                        std::printf("groups: differential parse of %s: %s%llu bytes of the last generation kept (hash equal), %llu parsed (hits %llu of %llu tries)\n",
                                    paths[gi].c_str(), r == 1 ? "" : "NOT USED, whole file parsed; ", (unsigned long long)(r == 1 ? kept : 0),
                                    (unsigned long long)parsed, (unsigned long long)g_groupIncHits, (unsigned long long)g_groupIncCalls);
                    }
                    GroupTimeline().swap(incBase);
                } else if (!parseGroupTimelineFile(paths[gi], f.one, &f.end, &f.init)) allRead = false;
            } else {
                f.bytes = std::move(bytes[gi]);
                f.one = parseGroupTimeline(f.bytes, paths[gi], &f.end, &f.init);
            }
            long long rows = 0;
            for (const auto& kv : f.one) rows += (long long)kv.second.size();
            char b[768];
            std::snprintf(b, sizeof b, "groups: %lld samples for %zu objects (%s)\n", rows,
                          f.one.size(), paths[gi].c_str());
            f.line = b;
        }

        if (!f.sig.empty() && !g_groupSigCheck) std::string().swap(f.bytes);
        report += f.line;
        memStageMark(kept ? "groups file kept" : "groups file parsed");
        if (!normal) continue;
        if (g_groupInit.empty()) g_groupInit = f.init;
        if (kept) {
            report += f.ovLine;
        } else if (gi == 0) {
            gt = std::move(f.one);
            GroupTimeline().swap(f.one);
        } else {
            std::string ov;
            f.deathEnd = g_groupHoldDeath && gi + 1 == paths.size();
            overlayGroupTimelineConsume(gt, f.one, f.deathEnd, f.end, &ov, &f.undo, spill.get());
            std::fputs(ov.c_str(), stdout);
            f.ovLine = ov;
            report += ov;
            GroupTimeline().swap(f.one);
        }
    }
    long long endT = -1;
    for (size_t fi = 0; fi < nNormal; ++fi) endT = std::max(endT, files[fi].end);
    g_groupsEndT = endT;
    c.merged = std::move(gt);
    c.endT = endT;
    c.spill = spill;
    c.nNormal = nNormal;
    if (allRead) {
        c.valid = true;
        c.files = std::move(files);
        c.holdDeath = g_groupHoldDeath;
        c.seamKeepOn = g_seamKeepOn;
        c.init = g_groupInit;
        c.report = std::move(report);
        publishAuto();
    }

    if (std::getenv("DP_GROUPCHECK") && allRead) {
        GroupTimeline ref;
        std::string sink;
        for (size_t gi = 0; gi < nNormal; ++gi) {
            GroupTimeline one;
            long long e = -1;
            std::unordered_map<int, uint8_t> in;
            std::string bytesAgain;
            readFileBytes(paths[gi], bytesAgain);
            one = parseGroupTimeline(bytesAgain, paths[gi], &e, &in);
            if (gi == 0) ref = std::move(one);
            else overlayGroupTimeline(ref, one, g_groupHoldDeath && gi + 1 == paths.size(), e, &sink);
        }
        std::printf("groupcheck: %s (%zu objects, prefix %zu of %zu)\n", groupTimelinesEqual(ref, c.merged) ? "same" : "DIFFERENT",
                    ref.size(), p, nNormal);
    }
    return c.merged;
}

inline void lcCheckProfile(const char* which, const std::string& stored) {
    const std::string now = levelCacheProfile();
    if (now == stored) { std::printf("levelcachecheck: %s globals the load writes agree\n", which); return; }
    size_t a = 0, b = 0, shown = 0;
    std::printf("levelcachecheck: %s globals MISMATCH:", which);
    while ((a < stored.size() || b < now.size()) && shown < 12) {
        const size_t ea = std::min(stored.find(' ', a), stored.size()), eb = std::min(now.find(' ', b), now.size());
        const std::string x = stored.substr(a, ea - a), y = now.substr(b, eb - b);
        if (x != y) { std::printf(" [%s] -> [%s]", x.c_str(), y.c_str()); ++shown; }
        a = ea + 1; b = eb + 1;
    }
    std::printf("\n");
}
struct LadderLevelCache {
    unsigned long long ladder = 0;
    std::vector<std::string> args;
    unsigned long long groupsGen = 0;
    Level level;
    LoadLevelWrites writes;
    std::string printed;
    uint64_t hash = 0;
    std::string profile;
};
inline unsigned long long g_ladder = 0;

inline bool g_declineToLadder = false;
inline bool g_declinedToLadder = false;

inline LadderLevelCache g_ladderLevel;

inline bool g_levelCacheCheck = false;
struct LevelHash {
    uint64_t h = 1469598103934665603ULL;
    void bytes(const void* p, size_t n) {
        const unsigned char* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ULL; }
    }
};
template <class T> struct LvhAlwaysFalse : std::false_type {};
template <class T> inline void lvh(LevelHash& H, const T& v) {
    static_assert(std::is_trivially_copyable<T>::value || LvhAlwaysFalse<T>::value,
                  "levelHash: a member type that is neither plain data nor a vector/string");
    H.bytes(&v, sizeof v);
}
template <class T> inline void lvh(LevelHash& H, const std::vector<T>& v);

inline void lvh(LevelHash& H, const DynRows& r) { lvh(H, r.rows()); }
inline void lvh(LevelHash& H, const std::string& s) {
    const size_t n = s.size();
    H.bytes(&n, sizeof n);
    H.bytes(s.data(), n);
}
template <class T> inline void lvh(LevelHash& H, const std::vector<T>& v) {
    const size_t n = v.size();
    H.bytes(&n, sizeof n);
    if constexpr (std::is_trivially_copyable<T>::value) {
        if (n) H.bytes(v.data(), n * sizeof(T));
    } else {
        for (const T& x : v) lvh(H, x);
    }
}
inline void levelHashDyn(LevelHash& H, const Dynamics& d) {
    lvh(H, d.objs);
    lvh(H, d.samples);
    lvh(H, d.everRot);
    lvh(H, d.obbBc0);
    lvh(H, d.obbBs0);
    lvh(H, d.shiftSaid);
    lvh(H, d.cur);
    lvh(H, d.bucket);
    lvh(H, d.formula);
    lvh(H, d.prevCy);
    lvh(H, d.lastStep1);
    lvh(H, d.baseCy);
    lvh(H, d.baseSy0);
    lvh(H, d.baseSy1);
    lvh(H, d.on);
    lvh(H, d.onEv);
    lvh(H, d.onInit);
    lvh(H, d.offBox);
    lvh(H, d.trigMask);
    lvh(H, d.recAuto);
    lvh(H, d.trigDx);
    lvh(H, d.trigDy);
    lvh(H, d.trigDur);
    lvh(H, d.trigEase);
    lvh(H, d.trigErate);
    lvh(H, d.trigRecFire);
    lvh(H, d.boxRecEntry);
    lvh(H, d.recLag);
    lvh(H, d.autoLag);
    lvh(H, d.autoClosed);
    lvh(H, d.autoAnchor);
    lvh(H, d.anchorUnrec);
    lvh(H, d.recAnchorX);

    lvh(H, d.areaOf);
    lvh(H, d.areaBaseX);
    lvh(H, d.areaBaseY);
    lvh(H, d.areaBaseHa);
    lvh(H, d.areaBaseHb);
    lvh(H, d.areaBaseRot);
    lvh(H, d.areaArmed);
    lvh(H, d.areaAdd);
    {
        lvh(H, d.disarmEv);
        lvh(H, d.disarmInit);
    }
    lvh(H, d.armDep);
    if (g_supplyOnRec) lvh(H, d.togCtl);
    lvh(H, d.obbLatchT);

    lvh(H, d.tailOnEv);
    lvh(H, d.tailOnBox);
    lvh(H, d.tailRecEnd);
    for (const Dynamics::RigTail& r : d.rigTail) {
        lvh(H, r.t0); lvh(H, r.lockA); lvh(H, r.lockB);
        lvh(H, r.x); lvh(H, r.y); lvh(H, r.r);
    }
    lvh(H, d.recSelfFire);

    lvh(H, d.touchLeads);
    lvh(H, d.recOwnMove);
    lvh(H, d.autoReach);
    lvh(H, d.autoDx);
    lvh(H, d.autoDy);
    lvh(H, d.autoDur);
    lvh(H, d.autoEase);
    lvh(H, d.autoErate);
    lvh(H, d.autoParts);
    lvh(H, d.rotSplit);
    lvh(H, d.touchParts);
    lvh(H, d.autoLock);
    lvh(H, d.autoLockTrig);
    lvh(H, d.touchLock);
    lvh(H, d.anyTrig);
    lvh(H, d.anyAuto);
    lvh(H, d.lastT);
    lvh(H, d.seekEpoch);
    lvh(H, d.pureEpoch);
    lvh(H, d.pureT);
    lvh(H, d.pureFire);
    lvh(H, d.byBucket);
    lvh(H, d.anyUidM1);
    lvh(H, d.nNonPure);
}
inline uint64_t levelHashOf(const Level& L) {
    LevelHash H;
    lvh(H, L.objs);
    lvh(H, L.portals);
    lvh(H, L.pads);
    lvh(H, L.orbs);
    lvh(H, L.speeds);
    lvh(H, L.slopes);
    lvh(H, L.coins);
    lvh(H, L.coinDyn);
    levelHashDyn(H, L.dyn);
    lvh(H, L.topAhead);
    lvh(H, L.bucketX0);
    lvh(H, L.maxX);
    lvh(H, L.maxY);
    lvh(H, L.unsupported);
    lvh(H, L.gpHandoff);
    return H.h;
}

struct ReplayLevelCache {
    bool valid = false;
    std::vector<std::string> args;
    unsigned long long groupsGen = 0;
    std::string csv;
    std::vector<std::pair<std::string, std::string>> files;
    Level level;
    LoadLevelWrites writes;
    std::string printed;
    uint64_t hash = 0;
    std::string profile;
};
inline ReplayLevelCache g_replayLevel;

template <class T> inline void dropHeld(T& x) {
    T gone = std::move(x);
    x = T{};
}
inline void releaseCrossCallCaches() {
    dropHeld(g_levelTextCache);
    dropHeld(g_groupLayersCache);
    dropHeld(g_trigRowsCache);
    dropHeld(g_groupMembersCache);
    dropHeld(g_replayLevel);
    dropHeld(g_fileSigHint);
    dropHeld(g_levelCsv);
}

inline size_t crossCallCacheBytes() {
    auto tl = [](const GroupTimeline& g) {
        size_t n = 0;
        for (const auto& kv : g) n += kv.second.capacity() * sizeof(DynSample);
        return n;
    };
    size_t n = g_levelTextCache.text.capacity() + g_levelTextCache.rows.filtered.capacity()
               + g_levelTextCache.rows.places.capacity() * sizeof(CsvRows::Place)
               + g_levelCsv.capacity() + tl(g_groupLayersCache.merged)
               + g_groupLayersCache.report.capacity() + g_trigRowsCache.bytes.capacity()
               + g_groupMembersCache.bytes.capacity() + g_replayLevel.csv.capacity()
               + g_replayLevel.printed.capacity();
    for (const GroupFileParse& f : g_groupLayersCache.files) n += f.bytes.capacity() + tl(f.one);
    for (const auto& f : g_replayLevel.files) n += f.second.capacity();
    for (const auto& kv : g_groupMembersCache.byGroup) n += kv.second.capacity() * sizeof(int);
    return n;
}

inline size_t crossCallGroupBytes() {
    auto tl = [](const GroupTimeline& g) {
        size_t n = 0;
        for (const auto& kv : g) n += kv.second.capacity() * sizeof(DynSample);
        return n;
    };
    size_t n = tl(g_groupLayersCache.merged);
    for (const GroupFileParse& f : g_groupLayersCache.files) n += f.bytes.capacity() + tl(f.one);
    return n;
}

inline std::vector<std::string> ladderArgs(int argc, char** argv) {
    std::vector<std::string> a;
    for (int i = 0; i < argc; ++i) {

        if (i + 1 < argc
            && (!std::strcmp(argv[i], "--capmap") || !std::strcmp(argv[i], "--gridmap")
                || !std::strcmp(argv[i], "--search"))) {
            ++i;
            continue;
        }
        a.push_back(argv[i]);
    }
    return a;
}

inline void ppOut(const char* fmt, ...) {
    static const char* const lg = std::getenv("DP_PHASELOG");
    char buf[4096];
    va_list ap; va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    std::fputs(buf, stdout);
    if (lg) if (FILE* f = std::fopen(lg, "a")) { std::fputs(buf, f); std::fclose(f); }
}

struct IncReport {
    ~IncReport() {
        {
            static const char* const tl = std::getenv("DP_TPLOG");
            if (tl && g_tpCensus.pass.load())
                if (FILE* f = std::fopen(tl, "a"))
                    { std::fprintf(f, "pass %lld event %lld dist %lld eventOnly %lld distOnly %lld\n", g_tpCensus.pass.load(), g_tpCensus.event.load(), g_tpCensus.dist.load(), g_tpCensus.eventOnly.load(), g_tpCensus.distOnly.load()); { std::lock_guard<std::mutex> lk(g_tpExMu); for (const auto& e : g_tpEx) std::fprintf(f, "tpex t %.0f dx %.2f dy %.2f\n", e[0], e[1], e[2]); } std::fclose(f); }
        }
        if (g_sqStats.colChecked.load() || ((g_phaseProf || g_incCheck) && (g_sqStats.colIx.load() || g_sqStats.colScan.load())))
            std::printf("collect: %lld calls by the index of the stable quiet objects (%.1f objects looked at a call), %lld by the scan of the bucket; %lld held against the scan (COLLECTCHECK)\n",
                        g_sqStats.colIx.load(), (double)g_sqStats.colLooked.load() / (double)std::max(g_sqStats.colIx.load(), 1LL), g_sqStats.colScan.load(), g_sqStats.colChecked.load());
        if (!(g_phaseProf || g_incCheck)) return;
        const IncStats& s = g_incStats;
        std::printf("incplace: seeks full=%lld inc=%lld (placed %lld of %lld object-ticks) applyTriggers lists=%lld "
                    "(%lld objects) plain=%lld builds=%lld (%.1f ms) failed=%lld | check: %lld compared, %lld disagree (%lld objects not counted: only the step groupPrevApply writes next differed)\n",
                    s.seekFull, s.seekInc, s.procInc, s.objsInc, s.atLists, s.atListObjs, s.atFull, s.builds,
                    s.buildMs, s.buildFail, s.checked, s.mismatch, s.gpStep);
        if (g_incCheck)
            if (const char* lg = std::getenv("DP_INCLOG"))
                if (FILE* f = std::fopen(lg, "a")) { std::fprintf(f, "compared %lld disagree %lld\n", (long long)s.checked, (long long)s.mismatch); std::fclose(f); }
        if (g_sqStats.heads.load())
            std::printf("quiet: %lld no-recording objects with no controller (%lld of them reached by a touch box that moves them by nothing, %lld more of that kind with recorded on/off rows, taken off the rule %lld times); %lld of %lld object-visits of the group walks passed by (%.2f%%) in %lld calls; %lld checked against the walks (K1CHECK); %lld short lists checked against the full ones (QLISTCHECK)%s\n",
                        g_sqStats.objects.load(), g_sqStats.touchInert.load(), g_sqStats.touchRec.load(), g_sqStats.trGated.load(), g_sqStats.passed.load(), g_sqStats.visits.load(), 100.0 * (double)g_sqStats.passed.load() / (double)std::max(g_sqStats.visits.load(), 1LL), g_sqStats.heads.load(),
                        g_sqStats.checked.load(), g_sqStats.listChecked.load(), g_sqForeign.load() ? "; STOPPED: the supply wrote an object of another Dynamics" : "");
        if (g_sqStats.anchored.load())
            std::printf("quiet anchored: %lld objects of the supply with a controller; %lld syncs of their supplied on/off, %lld changes; %lld made not stable at a head; %lld objects added to the seek's lists over all calls; the slots' list made %lld times, kept %lld times, %lld held against the seek's own (K1CHECK)\n",
                        g_sqStats.anchored.load(), g_sqStats.syncs.load(), g_sqStats.flips.load(), g_sqStats.gated.load(), g_sqStats.todoA.load(), g_sqStats.selMade.load(), g_sqStats.selReused.load(), g_sqStats.selChecked.load());
        if (g_phaseProf)
            std::printf("quiet time: head %.2f s (gate %.2f, of which the supply sync %.2f), after-walks %.2f, seek list %.2f; collect (all six buckets) %.2f, supply hits %.2f\n", g_sqStats.nsHead.load() * 1e-9, g_sqStats.nsGate.load() * 1e-9, g_sqStats.nsSync.load() * 1e-9, g_sqStats.nsAfter.load() * 1e-9, g_sqStats.nsProc.load() * 1e-9, g_sqStats.nsCollect.load() * 1e-9, g_sqStats.nsHits.load() * 1e-9);
            std::printf("incanchor: slots/tick=%.0f placed/tick=%.0f (%.2f%%) over %lld ticks; wake calls %lld, %lld objects woken; %lld slots hold switches past the recording's end, a list took one for a switch's tick %lld times (counted under --phaseprof); the lists took %lld objects the supply had written\n",
                        s.pTicks ? (double)s.pSlots / (double)s.pTicks : 0.0, s.pTicks ? (double)s.pPlaced / (double)s.pTicks : 0.0,
                        s.pSlots ? 100.0 * (double)s.pPlaced / (double)s.pSlots : 0.0, s.pTicks, s.pWakes, s.pWokeObjs, s.pSwSlots, s.pSwListed, s.wListed);
    }
};

inline constexpr const char* kDefaultBundle[] = {
    "--gridgroundpresscube",
};

inline void readLevelFlags(const char* path) {
    std::ifstream lf(path);
    std::string ln;
    int own = -1, level = -1;
    const auto bit = [&ln](const char* key) -> int {
        const size_t n = std::strlen(key);
        if (ln.compare(0, n, key) != 0) return -1;
        const std::string v = ln.substr(n, ln.find_last_not_of(" \r\n\t") + 1 - n);
        return v == "0" ? 0 : v == "1" ? 1 : -1;
    };
    while (std::getline(lf, ln)) {
        if (const int v = bit("player1Enable22Changes="); v >= 0) g_hsP22 = v;
        if (const int v = bit("spawnGroupBySource="); v >= 0) own = v;
        if (const int v = bit("enable22Changes="); v >= 0) level = v;
    }
    if (const int v = own >= 0 ? own : level; v >= 0) g_spawnBySource = v;
}

inline void e9Census(const Level& L) {
    if (!g_e9cOn || !g_trigLive.on) return;
    g_trigLive.ensure();
    const char* path = std::getenv("E9CENSUS_FILE");
    if (!path || !g_trigLive.base) return;
    const char* tag = std::getenv("E9CENSUS_TAG");
    const auto& S = *g_trigLive.base;
    const Dynamics& D = L.dyn;
    static const char* const prio[] = {"ylock", "playerlock", "camreader", "camx-nocam", "touchbox", "partial-notok", "uncovered-whole"};
    std::map<std::tuple<std::string, std::string, std::string>, std::pair<long long, long long>> cnt;
    for (size_t i = 0; i < D.objs.size(); ++i) {
        const bool fd = (i < D.formula.size() && D.formula[i]) || (i < D.autoAnchor.size() && D.autoAnchor[i] >= 0);
        if (!fd) continue;
        const int uid = D.objs[i].uid;
        const bool hit = D.objs[i].type != 7 && D.objs[i].type != 20;
        std::string cls, why, act;
        if (g_trigLive.covers(uid)) cls = "covered";
        else if (g_trigLive.hasSlot(uid)) { cls = "R4"; why = "camx-or-lock-bound"; }
        else {
            const auto bi = S.byUid.find(uid);
            if (bi == S.byUid.end()) cls = "noshadowobj";
            else {
                const size_t ix = (size_t)bi->second;
                if (!S.coveredObject(ix)) {
                    cls = "R2";
                    const std::string wu = S.whyUncovered(ix);
                    why = wu.find("area-array") != std::string::npos ? "area-array" : "group";
                    std::set<int> ids;
                    size_t p = 0;
                    while ((p = wu.find("group ", p)) != std::string::npos) { p += 6; const int g = std::atoi(wu.c_str() + p); const auto it = g_e9cUnrunIds.find(g); if (it != g_e9cUnrunIds.end()) ids.insert(it->second.begin(), it->second.end()); }
                    for (int id : ids) act += (act.empty() ? "" : "+") + std::to_string(id);
                    if (act.empty()) act = "-";
                } else {
                    std::string best; int bestRank = 99;
                    for (int g : S.objs[ix].groups) {
                        const auto it = g_e9cGroupWhy.find(g);
                        if (it == g_e9cGroupWhy.end() || it->second.compare(0, 8, "supplied") == 0) continue;
                        for (int r = 0; r < 7; ++r) if (it->second == prio[r] && r < bestRank) { bestRank = r; best = it->second; }
                    }
                    if (best.empty()) { cls = "nocand"; }
                    else { cls = (best == "uncovered-whole") ? "R2g" : "R3"; why = best; }
                }
            }
        }
        auto& c = cnt[std::make_tuple(cls, why, act)];
        ++c.first; if (hit) ++c.second;
        g_e9cObj.push_back(E9cObj{uid, i < D.formula.size() && D.formula[i] != 0, i < D.autoAnchor.size() && D.autoAnchor[i] >= 0, hit, cls, why, act});
    }
    if (std::FILE* f = std::fopen(path, "a")) {
        for (const auto& kv : cnt)
            std::fprintf(f, "E9C tag=%s class=%s why=%s act=%s fd=%lld hit=%lld\n", tag ? tag : "-", std::get<0>(kv.first).c_str(), std::get<1>(kv.first).empty() ? "-" : std::get<1>(kv.first).c_str(), std::get<2>(kv.first).empty() ? "-" : std::get<2>(kv.first).c_str(), kv.second.first, kv.second.second);
        std::fclose(f);
    }
}
inline int cliMainOnce(int argc, char** argv) {

    const auto cliT0 = std::chrono::steady_clock::now();
    ++g_stageOnce;

    g_listOnce.full = false;
    for (int i = 1; i < argc; ++i) if (!std::strcmp(argv[i], "--listfull")) g_listOnce.full = true;
    struct ListNote { ~ListNote() { lprintfNote(); } } listNote;
    const IncReport incReport;
    for (double& m : g_prepMark) m = -1;

    setTickRate(kDefaultTicksPerSecond);
    for (int i = 1; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--tickrate")) {
            const int v = std::atoi(argv[i + 1]);
            if (v >= 30 && v <= 100000) setTickRate(v);
            else { std::printf("tickrate: %s is not a rate (30 to 100000 steps per second); the call stays at %d\n", argv[i + 1], kDefaultTicksPerSecond); }
        }
    if (!tickRateIsDefault())
        std::printf("tickrate: %d steps per second, not %d -- NOT VERIFIED: the model's per-tick values were measured at %d and a solution is not guaranteed\n", kTicksPerSecondI, kDefaultTicksPerSecond, kDefaultTicksPerSecond);
    g_groupSigCheck = false;
    g_levelCacheCheck = false;
    g_csvRows = true;
    g_csvRowsCheck = false;
    g_rotFitCheck = false;
    g_rotFitChecked = g_rotFitMismatch = 0;
    g_incCheck = false;
    g_stateCross = true;
    g_crossMinLag = 3;
    g_crossLagUnit = 1;
    g_crossCxHeads = false;
    g_crossBehind = true;
    g_crossBehindTurn = true;
    g_crossNoted = 0;
    g_crossOver = 0;
    g_incStats = IncStats{};
    ++g_dynPlaceGen;
    g_needSizeT = -1;
    g_needSpeedX = -1.0;
    g_needSpeedNot = false;
    g_needGmodX = -1.0;
    g_needGmodVal = 1.0;
    g_needGmodNot = false;
    g_dumpStateT = -1;
    g_dumpStatePath.clear();
    g_startStatePath.clear();
    g_planPrevHeld = -1;
    g_shadowStepModes = 0;
    g_shadowSeedFile.clear();
    auto prepMark = [&](int k) {
        g_prepMark[k] = std::chrono::duration<double>(std::chrono::steady_clock::now() - cliT0)
                            .count();
    };

    g_outcome.reset();

    resetInvocationState();

#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
    std::printf("fpenv: mxcsr=0x%04x\n", (unsigned)_mm_getcsr());
    for (int i = 1; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--mxcsr")) {
            _mm_setcsr((unsigned)std::strtoul(argv[i + 1], nullptr, 0));
            std::printf("fpenv: mxcsr set to 0x%04x\n", (unsigned)_mm_getcsr());
        }
#elif defined(__aarch64__)

    {
        unsigned long long fpcr = 0;
        __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
        std::printf("fpenv: fpcr=0x%08llx\n", fpcr);
    }
#endif

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--eval-padgate")) continue;
        if (i + 1 >= argc) {
            std::printf("--eval-padgate needs a case file\n");
            return 2;
        }
        std::FILE* f = std::fopen(argv[i + 1], "r");
        if (!f) {
            std::printf("--eval-padgate: cannot read %s\n", argv[i + 1]);
            return 2;
        }
        char buf[512];
        while (std::fgets(buf, sizeof buf, f)) {
            std::string line(buf);
            bool blank = true;
            for (char& ch : line) {
                if (ch == ',') ch = ' ';
                else if (!std::isspace((unsigned char)ch)) blank = false;
            }
            if (blank) continue;
            std::istringstream is(line);
            double v[13];
            int n = 0;
            while (n < 13 && (is >> v[n])) ++n;
            if (n < 13) { std::printf("hit=?\n"); continue; }
            Obj o{};
            o.cx = v[0];  o.cy = v[1];  o.hw = v[2];  o.hh = v[3];
            o.ohw = v[4]; o.ohh = v[5]; o.rc = v[6];  o.rs = v[7];
            o.oriented = (v[8] != 0.0);
            std::printf("hit=%d\n",
                        orientedHit(o, v[9], v[10], v[11], v[12]) ? 1 : 0);
        }
        std::fclose(f);
        return 0;
    }
    if (argc < 2) {
        std::printf("usage: leveldp <objrects.csv> [--out plan.txt]\n");
        return 2;
    }

    {
        for (int i = 1; i < argc; ++i)
            for (const auto& r : kRemovedFlags) {
                const size_t n = std::strlen(r[0]);
                const bool hit = r[0][n - 1] == '='
                    ? !std::strncmp(argv[i], r[0], n) : !std::strcmp(argv[i], r[0]);
                if (hit) {
                    std::printf("leveldp: %s was removed in %s; the behaviour is fixed "
                                "(since %s)\n", argv[i], r[1], r[2]);
                    std::fprintf(stderr, "leveldp: %s was removed in %s; the behaviour is "
                                 "fixed (since %s)\n", argv[i], r[1], r[2]);
                    return 2;
                }
            }
    }

    std::vector<std::string> bundleStore;
    std::vector<char*> bundleArgv;
    {
        bool skip = false;
        for (int i = 1; i < argc; ++i)
            if (!std::strcmp(argv[i], "--bundle-applied")) skip = true;
        if (!skip) {
            bundleStore.push_back("--bundle-applied");
            for (const char* f : kDefaultBundle) bundleStore.push_back(f);
            bundleArgv.push_back(argv[0]);
            bundleArgv.push_back(argv[1]);
            for (std::string& s : bundleStore) bundleArgv.push_back(s.data());
            for (int i = 2; i < argc; ++i) bundleArgv.push_back(argv[i]);
            argv = bundleArgv.data();
            argc = (int)bundleArgv.size();
            std::printf("bundle: %zu default flags (--no-<flag> for one)\n", sizeof(kDefaultBundle) / sizeof(kDefaultBundle[0]));
        }
    }
    std::string outPath = "leveldp_plan.txt";

    std::string replayPath;
    long long replayWin = -1;

    long long t0 = 0;
    long long startSnapUid = -1;
    double startSnapDist = 0.0;
    int startFrame = 0;
    double x0 = -kDx;

    double x0World = -1e18;
    int dbgLayers = 0;
    std::string snapLogPath;
    std::vector<std::string> groupsPaths;
    std::string trigPath, grpPath, obbPath, setPath, rotQPath, itemPath;
    std::string areasPath;
    double endPortalArg = 0.0;

    State init{(float)kFloorY, 0.f, 0, 0, 1, 0};

    registerCollisionFamily();
    for (int i = 2; i < argc; ++i) {

        if (!std::strcmp(argv[i], "--bootauto")) g_bootAuto = true;
        if (!std::strcmp(argv[i], "--supsizepastrec")) g_supSizePastRec = true;
        if (!std::strcmp(argv[i], "--bigsecframe")) g_bigSecFrame = true;
        if (!std::strcmp(argv[i], "--tapmoveron")) g_tapMoverOn = true;
        if (!std::strcmp(argv[i], "--no-tapmoveron")) g_tapMoverOn = false;
        if (!std::strcmp(argv[i], "--tslgroupsig")) g_tslGroupSig = true;
        if (!std::strcmp(argv[i], "--no-tslgroupsig")) g_tslGroupSig = false;
        if (!std::strcmp(argv[i], "--shadowloadcache")) g_shadowLoadCache = true;
        if (!std::strcmp(argv[i], "--no-shadowloadcache")) g_shadowLoadCache = false;
        if (!std::strcmp(argv[i], "--tslkeeplayers")) g_tslKeepLayers = true;
        if (!std::strcmp(argv[i], "--no-tslkeeplayers")) g_tslKeepLayers = false;
        if (!std::strcmp(argv[i], "--hazrandomunknown")) g_hazRandomUnknown = true;
        if (!std::strcmp(argv[i], "--recleadsmove")) g_recLeadsMove = true;
        if (!std::strcmp(argv[i], "--anchortogglecount")) g_anchorTogCount = true;
        if (!std::strcmp(argv[i], "--anchortogglemove")) g_anchorToggleMove = true;
        if (!std::strcmp(argv[i], "--no-anchortogglemove")) g_anchorToggleMove = false;
        if (!std::strcmp(argv[i], "--no-recleadsmove")) g_recLeadsMove = false;
        if (!std::strcmp(argv[i], "--no-bootauto")) g_bootAuto = false;
        if (!std::strcmp(argv[i], "--needtrig-unseen")) g_needUnseen = true;
        if (!std::strcmp(argv[i], "--needtrigdroppassed")) g_needDropPassed = true;
        if (!std::strcmp(argv[i], "--spawnremap")) g_spawnRemap = true;
        if (!std::strcmp(argv[i], "--no-spawnremap")) g_spawnRemap = false;

        if (!std::strcmp(argv[i], "--gravtoggle")) g_gravToggle = true;
        if (!std::strcmp(argv[i], "--touchoff")) g_touchOwnOff = true;
        if (!std::strcmp(argv[i], "--no-touchoff")) g_touchOwnOff = false;
        if (!std::strcmp(argv[i], "--touchvisited")) g_touchVisited = true;
        if (!std::strcmp(argv[i], "--nostepmemo")) g_noStepMemo = true;
        if (!std::strcmp(argv[i], "--stepmemo")) g_noStepMemo = false;
        if (!std::strcmp(argv[i], "--supview")) g_supView = true;
        if (!std::strcmp(argv[i], "--no-supview")) g_supView = false;
        if (!std::strcmp(argv[i], "--replaykeep")) g_replayKeep = true;
        if (!std::strcmp(argv[i], "--no-replaykeep")) g_replayKeep = false;
        if (!std::strcmp(argv[i], "--replaykeepcheck")) g_replayKeep = g_replayKeepCheck = true;
        if (!std::strcmp(argv[i], "--prevown")) g_prevOwn = true;
        if (!std::strcmp(argv[i], "--no-prevown")) g_prevOwn = false;
        if (!std::strcmp(argv[i], "--fed3640")) g_fed3640 = true;
        if (!std::strcmp(argv[i], "--portalrotsup")) g_portalRotSup = true;
        if (!std::strcmp(argv[i], "--no-portalrotsup")) g_portalRotSup = false;
        if (!std::strcmp(argv[i], "--rotspawntouch")) g_rotSpawnTouch = true;
        if (!std::strcmp(argv[i], "--no-rotspawntouch")) g_rotSpawnTouch = false;
        if (!std::strcmp(argv[i], "--padrotsup")) g_padRotSup = true;
        if (!std::strcmp(argv[i], "--supplyrings")) g_supplyRings = true;
        if (!std::strcmp(argv[i], "--orbrotsup")) g_orbRotSup = true;
        if (!std::strcmp(argv[i], "--reccollchain")) g_recCollChain = true;
        if (!std::strcmp(argv[i], "--orbchainonrec")) g_orbChainOnRec = true;
        if (!std::strcmp(argv[i], "--behindorb")) g_behindOrb = true;
        if (!std::strcmp(argv[i], "--atdiag")) g_atDiag = true;
        if (!std::strcmp(argv[i], "--memguardshadow")) g_memGuardShadow = true;
        if (!std::strcmp(argv[i], "--unreaddiag")) g_unreadDiag = true;
        if (!std::strcmp(argv[i], "--spawnlogshare")) g_spawnLogShare = true;
        if (!std::strcmp(argv[i], "--no-spawnlogshare")) g_spawnLogShare = false;
        if (!std::strcmp(argv[i], "--pagededup")) g_pageDedup = true;
        if (!std::strcmp(argv[i], "--no-pagededup")) g_pageDedup = false;
        if (!std::strcmp(argv[i], "--scaledobb")) g_scaledObb = true;
        if (!std::strcmp(argv[i], "--grouppar")) g_groupPar = true;
        if (!std::strcmp(argv[i], "--no-grouppar")) g_groupPar = false;
        if (!std::strcmp(argv[i], "--groupparcheck")) g_groupPar = g_groupParCheck = true;
        if (!std::strcmp(argv[i], "--groupparbreak")) g_groupParBreak = true;
        if (!std::strcmp(argv[i], "--preshare")) g_preShare = true;
        if (!std::strcmp(argv[i], "--no-preshare")) g_preShare = false;
        if (!std::strcmp(argv[i], "--worldmerge")) g_worldMerge = true;
        if (!std::strcmp(argv[i], "--no-worldmerge")) g_worldMerge = false;
        if (!std::strcmp(argv[i], "--worldmergecheck")) g_worldMerge = g_worldMergeCheck = true;

        if (!std::strcmp(argv[i], "--rotboost")) g_rotBoost = true;
        if (!std::strcmp(argv[i], "--no-rotboost")) g_rotBoost = false;

        if (!std::strcmp(argv[i], "--ctrlwinlag")) g_ctrlWinLag = true;
        if (!std::strcmp(argv[i], "--no-ctrlwinlag")) g_ctrlWinLag = false;

        if (!std::strcmp(argv[i], "--partialbyx")) g_partialByX = true;
        if (!std::strcmp(argv[i], "--no-partialbyx")) g_partialByX = false;
        if (!std::strcmp(argv[i], "--partialphys")) g_partialPhys = true;
        if (!std::strcmp(argv[i], "--no-partialphys")) g_partialPhys = false;
        if (!std::strcmp(argv[i], "--skyprune")) g_skyPrune = true;
        if (!std::strcmp(argv[i], "--no-skyprune")) g_skyPrune = false;
        if (!std::strcmp(argv[i], "--ladderbyx")) g_ladderByX = true;
        if (!std::strcmp(argv[i], "--ladderlevelcache")) g_ladderLevelCache = true;
        if (!std::strcmp(argv[i], "--shadowseedtol") && i + 1 < argc) g_shadowSeedTol = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--shadowsdiff")) g_shadowSDiff = true;
        if (!std::strcmp(argv[i], "--shadowquietdump") && i + 1 < argc) g_shadowQuietDumpPath = argv[i + 1];
        if (!std::strcmp(argv[i], "--shadowcoldump") && i + 1 < argc) g_shadowColDumpPath = argv[i + 1];
        if (!std::strcmp(argv[i], "--shadowcolderive")) g_shadowColDerive = true;
        if (!std::strcmp(argv[i], "--spinseed")) g_spinSeed = true;
        if (!std::strcmp(argv[i], "--no-spinseed")) g_spinSeed = false;
        if (!std::strcmp(argv[i], "--seedslope2")) g_seedSlope2 = true;
        if (!std::strcmp(argv[i], "--shadowdashage")) g_shadowDashAge = true;
        if (!std::strcmp(argv[i], "--no-shadowdashage")) g_shadowDashAge = false;
        if (!std::strcmp(argv[i], "--shadowareaxy0")) g_shadowAreaXy0 = true;
        if (!std::strcmp(argv[i], "--no-shadowareaxy0")) g_shadowAreaXy0 = false;
        if (!std::strcmp(argv[i], "--e9census")) g_e9cOn = true;
        if (!std::strcmp(argv[i], "--reachcount")) g_reachOn = true;
        if (!std::strcmp(argv[i], "--noplaceformula")) g_noPlaceFormula = true;
        if (!std::strcmp(argv[i], "--no-noplaceformula")) g_noPlaceFormula = false;
        if (!std::strcmp(argv[i], "--xlockcover")) g_xlockCover = true;
        if (!std::strcmp(argv[i], "--no-xlockcover")) g_xlockCover = false;
        if (!std::strcmp(argv[i], "--camboundcover")) g_camBoundCover = true;
        if (!std::strcmp(argv[i], "--no-camboundcover")) g_camBoundCover = false;
        if (!std::strcmp(argv[i], "--p2gravboth")) g_p2GravBoth = true;
        if (!std::strcmp(argv[i], "--ringlivesize")) g_ringLiveSize = true;
        if (!std::strcmp(argv[i], "--no-ringlivesize")) g_ringLiveSize = false;
        if (!std::strcmp(argv[i], "--shadowringobb")) g_shadowRingObb = true;
        if (!std::strcmp(argv[i], "--no-shadowringobb")) g_shadowRingObb = false;
        if (!std::strcmp(argv[i], "--no-p2gravboth")) g_p2GravBoth = false;
        if (!std::strcmp(argv[i], "--dualgravtouch")) g_dualGravTouch = true;
        if (!std::strcmp(argv[i], "--no-dualgravtouch")) g_dualGravTouch = false;
        if (!std::strcmp(argv[i], "--noactchain")) g_noActChain = true;
        if (!std::strcmp(argv[i], "--no-noactchain")) g_noActChain = false;
        if (!std::strcmp(argv[i], "--shadowfollowtrig")) g_shadowFollowTrig = true;
        if (!std::strcmp(argv[i], "--no-shadowfollowtrig")) g_shadowFollowTrig = false;
        if (!std::strcmp(argv[i], "--shadowrandom")) g_shadowRandom = true;
        if (!std::strcmp(argv[i], "--no-shadowrandom")) g_shadowRandom = false;
        if (!std::strcmp(argv[i], "--shadowparticlenodraw")) g_shadowParticleNoDraw = true;
        if (!std::strcmp(argv[i], "--shadowringrefire")) g_shadowRingRefire = true;
        if (!std::strcmp(argv[i], "--no-shadowringrefire")) g_shadowRingRefire = false;
        if (!std::strcmp(argv[i], "--tapnarrowgate")) g_tapNarrowGate = true;
        if (!std::strcmp(argv[i], "--no-tapnarrowgate")) g_tapNarrowGate = false;
        if (!std::strcmp(argv[i], "--trigsupplyonrec")) g_supplyOnRec = true;
        if (!std::strcmp(argv[i], "--no-trigsupplyonrec")) g_supplyOnRec = false;
        if (!std::strcmp(argv[i], "--tptouchobb")) g_tpTouchObb = true;
        if (!std::strcmp(argv[i], "--no-tptouchobb")) g_tpTouchObb = false;
        if (!std::strcmp(argv[i], "--touchplayerobb")) g_touchPlayerObb = true;
        if (!std::strcmp(argv[i], "--no-touchplayerobb")) g_touchPlayerObb = false;
        if (!std::strcmp(argv[i], "--touchquiet")) g_touchQuiet = true;
        if (!std::strcmp(argv[i], "--no-touchquiet")) g_touchQuiet = false;
        if (!std::strcmp(argv[i], "--sametickedge")) g_sameTickEdge = true;
        if (!std::strcmp(argv[i], "--no-sametickedge")) g_sameTickEdge = false;
            if (!std::strcmp(argv[i], "--gravrevturn")) g_gravRevTurn = true;
            if (!std::strcmp(argv[i], "--no-gravrevturn")) g_gravRevTurn = false;
            if (!std::strcmp(argv[i], "--shadowrgord")) gdtrig::g_shadowRgOrd = true;
            if (!std::strcmp(argv[i], "--no-shadowrgord")) gdtrig::g_shadowRgOrd = false;
            if (!std::strcmp(argv[i], "--shadowrevkeepever")) gdcol::g_shadowRevKeepEver = true;
            if (!std::strcmp(argv[i], "--no-shadowrevkeepever")) gdcol::g_shadowRevKeepEver = false;
            if (!std::strcmp(argv[i], "--slopeofflag")) g_slopeOffLag = true;
            if (!std::strcmp(argv[i], "--no-slopeofflag")) g_slopeOffLag = false;
            if (!std::strcmp(argv[i], "--taptrialshring")) g_tapTrialShRing = true;
            if (!std::strcmp(argv[i], "--no-taptrialshring")) g_tapTrialShRing = false;
        if (!std::strcmp(argv[i], "--trigsupplycentre")) g_supplyCentre = true;
        if (!std::strcmp(argv[i], "--no-trigsupplycentre")) g_supplyCentre = false;
        if (!std::strcmp(argv[i], "--shadowtimecover")) g_shadowTimeCover = true;
        if (!std::strcmp(argv[i], "--no-shadowtimecover")) g_shadowTimeCover = false;
        if (!std::strcmp(argv[i], "--shadowcamfire")) g_shadowCamFire = true;
        if (!std::strcmp(argv[i], "--no-shadowcamfire")) g_shadowCamFire = false;
        if (!std::strcmp(argv[i], "--camfloorgd")) dp::gdcam::g_camFloorGd = true;
        if (!std::strcmp(argv[i], "--no-camfloorgd")) dp::gdcam::g_camFloorGd = false;
        if (!std::strcmp(argv[i], "--camfloorfresh")) dp::gdcam::g_camFloorFresh = true;
        if (!std::strcmp(argv[i], "--no-camfloorfresh")) dp::gdcam::g_camFloorFresh = false;
        if (!std::strcmp(argv[i], "--camtpvoid")) dp::gdcam::g_camTpVoid = true;
        if (!std::strcmp(argv[i], "--no-camtpvoid")) dp::gdcam::g_camTpVoid = false;
        if (!std::strcmp(argv[i], "--camexitaxis")) dp::gdcam::g_camExitAxis = true;
        if (!std::strcmp(argv[i], "--no-camexitaxis")) dp::gdcam::g_camExitAxis = false;
        if (!std::strcmp(argv[i], "--areacentrecover")) gdtrig::g_areaCentreCover = true;
        if (!std::strcmp(argv[i], "--no-areacentrecover")) gdtrig::g_areaCentreCover = false;
        if (!std::strcmp(argv[i], "--touchownoff")) gdtrig::g_touchOwnOff = true;
        if (!std::strcmp(argv[i], "--no-touchownoff")) gdtrig::g_touchOwnOff = false;
        if (!std::strcmp(argv[i], "--touchcalllog")) gdtrig::g_touchCallLog = true;
        if (!std::strcmp(argv[i], "--shadowparticle")) gdtrig::g_shadowParticle = true;
        if (!std::strcmp(argv[i], "--no-shadowparticle")) gdtrig::g_shadowParticle = false;
        if (!std::strcmp(argv[i], "--collevent")) gdtrig::g_collEvent = true;
        if (!std::strcmp(argv[i], "--no-collevent")) gdtrig::g_collEvent = false;
        if (!std::strcmp(argv[i], "--evcanon")) gdev::g_evCanon = true;
        if (!std::strcmp(argv[i], "--tapcountform")) gdev::g_tapCountForm = true;
        if (!std::strcmp(argv[i], "--no-tapcountform")) gdev::g_tapCountForm = false;
        if (!std::strcmp(argv[i], "--evorderkey")) gdev::g_evOrderKey = true;
        if (!std::strcmp(argv[i], "--no-evorderkey")) gdev::g_evOrderKey = false;
        if (!std::strcmp(argv[i], "--no-evcanon")) gdev::g_evCanon = false;
        if (!std::strcmp(argv[i], "--evcanoncheck")) gdev::g_evCanonCheck = true;
        if (!std::strcmp(argv[i], "--tapedgekey")) gdev::g_tapEdgeKey = true;
        if (!std::strcmp(argv[i], "--no-tapedgekey")) gdev::g_tapEdgeKey = false;
        if (!std::strcmp(argv[i], "--lockxkey")) gdev::g_lockXKey = true;
        if (!std::strcmp(argv[i], "--no-lockxkey")) gdev::g_lockXKey = false;
        if (!std::strcmp(argv[i], "--crosspendkey")) gdev::g_crossPendKey = true;
        if (!std::strcmp(argv[i], "--no-crosspendkey")) gdev::g_crossPendKey = false;
        if (!std::strcmp(argv[i], "--lockxkeyparts") && i + 1 < argc) gdev::g_lockXKeyParts = std::atoi(argv[++i]);
        if (!std::strcmp(argv[i], "--noopeditcover")) gdtrig::g_noopEditCover = true;
        if (!std::strcmp(argv[i], "--no-noopeditcover")) gdtrig::g_noopEditCover = false;
        if (!std::strcmp(argv[i], "--camnogroupspawn")) dp::gdcam::g_camNoGroupSpawn = true;
        if (!std::strcmp(argv[i], "--no-camnogroupspawn")) dp::gdcam::g_camNoGroupSpawn = false;
        if (!std::strcmp(argv[i], "--camtouchrot")) dp::gdcam::g_camTouchRot = true;
        if (!std::strcmp(argv[i], "--no-camtouchrot")) dp::gdcam::g_camTouchRot = false;
        if (!std::strcmp(argv[i], "--camstaticnotarget")) dp::gdcam::g_camStaticNoTarget = true;
        if (!std::strcmp(argv[i], "--no-camstaticnotarget")) dp::gdcam::g_camStaticNoTarget = false;
        if (!std::strcmp(argv[i], "--spidergrid")) gdcol::g_spiderGrid = true;
        if (!std::strcmp(argv[i], "--no-spidergrid")) gdcol::g_spiderGrid = false;
        if (!std::strcmp(argv[i], "--ballstakeseed")) g_ballStakeSeed = true;
        if (!std::strcmp(argv[i], "--no-ballstakeseed")) g_ballStakeSeed = false;
        if (!std::strcmp(argv[i], "--rotq64")) g_rotQ64 = true;
        if (!std::strcmp(argv[i], "--no-rotq64")) g_rotQ64 = false;
        if (!std::strcmp(argv[i], "--fixkillworld")) g_fixKillWorld = true;
        if (!std::strcmp(argv[i], "--no-fixkillworld")) g_fixKillWorld = false;
        if (!std::strcmp(argv[i], "--touchrearm")) g_touchReArm = true;
        if (!std::strcmp(argv[i], "--no-touchrearm")) g_touchReArm = false;
        if (!std::strcmp(argv[i], "--tracehold")) g_traceHold = true;
        if (!std::strcmp(argv[i], "--hsshadow")) g_hsShadow = true;
        if (!std::strcmp(argv[i], "--ringslots")) { g_ringSlots = true; g_hsShadow = true; }
        if (!std::strcmp(argv[i], "--no-ringslots")) g_ringSlots = false;
        if (!std::strcmp(argv[i], "--no-ringslotskey")) g_ringSlotsKey = false;
        if (!std::strcmp(argv[i], "--ringslotskey")) g_ringSlotsKey = true;
        if (!std::strcmp(argv[i], "--holdrecbox")) g_holdRecBox = true;
        if (!std::strcmp(argv[i], "--no-holdrecbox")) g_holdRecBox = false;
        if (!std::strcmp(argv[i], "--hsmergeaudit")) { g_hsMergeAudit = true; g_hsShadow = true; }
        if (!std::strcmp(argv[i], "--no-hsshadow")) { g_hsShadow = false; g_ringSlots = false; }
        if (!std::strcmp(argv[i], "--hsp22") && i + 1 < argc) g_hsP22 = std::atoi(argv[i + 1]) ? 1 : 0;
        if (!std::strcmp(argv[i], "--tracecontact")) g_traceContact = true;

        if (!std::strcmp(argv[i], "--levelflags") && i + 1 < argc) readLevelFlags(argv[i + 1]);

        if (!std::strncmp(argv[i], "--shadowstep=", 13)) g_shadowStepModes = shadowModesOf(argv[i] + 13);
        if (!std::strcmp(argv[i], "--shadowseedfile") && i + 1 < argc) g_shadowSeedFile = argv[i + 1];
        if (!std::strcmp(argv[i], "--seamkeepon")) g_seamKeepOn = true;
        if (!std::strcmp(argv[i], "--no-seamkeepon")) g_seamKeepOn = false;
        if (!std::strcmp(argv[i], "--sametick")) g_sameTick = true;
        if (!std::strcmp(argv[i], "--no-sametick")) g_sameTick = false;
        if (!std::strcmp(argv[i], "--waveslopeminik") && i + 1 < argc)
            std::sscanf(argv[i + 1], "%lf,%lf,%lf", &g_wsMiniR, &g_wsMiniL, &g_wsMiniY);
        if (!std::strcmp(argv[i], "--no-waveslopeminik")) g_wsMiniR = g_wsMiniL = g_wsMiniY = -1.0;
        if (!std::strcmp(argv[i], "--spentglobal")) g_spentGlobal = true;
        if (!std::strcmp(argv[i], "--no-spentglobal")) g_spentGlobal = false;
        if (!std::strcmp(argv[i], "--startrev") && i + 1 < argc) {
            const char* v = argv[i + 1];
            g_startRevOff = std::atof(v);
            const char* comma = std::strchr(v, ',');
            g_startRevCarry = comma ? std::atof(comma + 1) : 0.0;
        }
        if (!std::strcmp(argv[i], "--stopjump")) g_stopJump = true;
        if (!std::strcmp(argv[i], "--no-stopjump")) g_stopJump = false;
        if (!std::strcmp(argv[i], "--reversetrig")) g_reverseTrig = true;
        if (!std::strcmp(argv[i], "--no-reversetrig")) g_reverseTrig = false;
        if (!std::strcmp(argv[i], "--teleporttrig")) g_teleportTrig = true;
        if (!std::strcmp(argv[i], "--no-teleporttrig")) g_teleportTrig = false;

        if (!std::strcmp(argv[i], "--widescan")) g_wideScan = true;
        if (!std::strcmp(argv[i], "--no-widescan")) g_wideScan = false;

        if (!std::strcmp(argv[i], "--startp2dx") && i + 1 < argc) g_startP2dx = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--startp2left") && i + 1 < argc) g_startP2Left = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--startrhover2") && i + 1 < argc) g_startRHover2 = std::atoi(argv[i + 1]);

        if (!std::strcmp(argv[i], "--recprov") && i + 1 < argc) {
            long long a = -1, b = -1, c = -1;
            if (std::sscanf(argv[i + 1], "%lld,%lld,%lld", &a, &b, &c) == 3) {
                g_recProvGiven = true;
                g_recProvRec = a;
                g_recProvAnchor = b;
                g_recProvReach = c;
            }
        }

        if (!std::strcmp(argv[i], "--gravtouch")) g_gravTouch = true;
        if (!std::strcmp(argv[i], "--no-gravtouch")) g_gravTouch = false;
        if (!std::strcmp(argv[i], "--startgmod") && i + 1 < argc) g_startGmod = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--tptouch")) g_tpTouch = true;
        if (!std::strcmp(argv[i], "--no-tptouch")) g_tpTouch = false;

        if (!std::strcmp(argv[i], "--tpback")) g_tpBack = true;
        if (!std::strcmp(argv[i], "--no-tpback")) g_tpBack = false;
        if (!std::strcmp(argv[i], "--startxhi") && i + 1 < argc) g_startXhi = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--tppush")) g_tpPush = true;
        if (!std::strcmp(argv[i], "--no-tppush")) g_tpPush = false;
        if (!std::strcmp(argv[i], "--tpexitrot")) g_tpExitRot = true;
        if (!std::strcmp(argv[i], "--no-tpexitrot")) g_tpExitRot = false;
        if (!std::strcmp(argv[i], "--tpexitmove")) g_tpExitMove = true;
        if (!std::strcmp(argv[i], "--pcspawn")) g_pcSpawn = true;
        if (!std::strcmp(argv[i], "--no-pcspawn")) g_pcSpawn = false;
        if (!std::strcmp(argv[i], "--ctrlwinrelease")) g_ctrlWinRelease = true;
        if (!std::strcmp(argv[i], "--no-ctrlwinrelease")) g_ctrlWinRelease = false;
        if (!std::strcmp(argv[i], "--no-tpexitmove")) g_tpExitMove = false;
        if (!std::strcmp(argv[i], "--nocolone")) g_noColOneWay = true;
        if (!std::strcmp(argv[i], "--no-nocolone")) g_noColOneWay = false;
        if (!std::strcmp(argv[i], "--nocolstatic")) g_noColStatic = true;
        if (!std::strcmp(argv[i], "--no-nocolstatic")) g_noColStatic = false;
        if (!std::strcmp(argv[i], "--touchretimemixed")) g_touchRetimeMixed = true;

        if (!std::strcmp(argv[i], "--rectouch") && i + 1 < argc) {
            g_recTouchGiven = true;
            g_recTouch.clear();
            const std::string v = argv[i + 1];
            size_t p = 0;
            while (p < v.size()) {
                size_t q = v.find(',', p);
                if (q == std::string::npos) q = v.size();
                const std::string tok = v.substr(p, q - p);
                const int u = std::atoi(tok.c_str());
                const size_t c = tok.find(':');
                if (u > 0) g_recTouch[u] = (c != std::string::npos) ? std::atoi(tok.c_str() + c + 1) : -1;
                p = q + 1;
            }
        }

        if (!std::strcmp(argv[i], "--ghostlevels") && i + 1 < argc) {
            std::ifstream gf(argv[i + 1]);
            if (!gf) {
                std::printf("ghostlevels: cannot open %s\n", argv[i + 1]);
                return 2;
            }
            std::vector<std::pair<long long, int>> rows;
            std::string gl;
            while (std::getline(gf, gl)) {
                long long gt;
                int gv;
                if (std::sscanf(gl.c_str(), "%lld,%d", &gt, &gv) == 2) rows.emplace_back(gt, gv);
            }
            g_ghostOn = true;
            g_ghostLvl.clear();
            if (!rows.empty()) {
                long long lo = rows.front().first, hi = rows.front().first;
                for (const auto& r : rows) { lo = std::min(lo, r.first); hi = std::max(hi, r.first); }
                g_ghostBase = lo;
                g_ghostLvl.assign((size_t)(hi - lo + 1), 0);
                for (const auto& r : rows) g_ghostLvl[(size_t)(r.first - lo)] = (uint8_t)(r.second != 0);
            }
        }
        if (!std::strcmp(argv[i], "--swapbodies")) g_swapBodies = true;
        if (!std::strcmp(argv[i], "--startact2") && i + 1 < argc) g_startAct2 = std::atoi(argv[i + 1]) != 0 ? 1 : 0;
        if (!std::strcmp(argv[i], "--bodybit") && i + 1 < argc) g_bodyBit = std::atoi(argv[i + 1]) == 2 ? 2 : 1;

        if (!std::strcmp(argv[i], "--mustrelease") && i + 1 < argc) {
            for (const char* p = argv[i + 1]; *p; ) {
                const long long a0 = std::atoll(p);
                const char* col = std::strchr(p, ':');
                const long long a1 = col ? std::atoll(col + 1) : a0;
                for (long long q = a0; q <= a1; ++q) g_mustPress.push_back({q, 0});
                const char* c = std::strchr(p, ',');
                if (!c) break;
                p = c + 1;
            }
            std::sort(g_mustPress.begin(), g_mustPress.end());
            g_mustPress.erase(std::unique(g_mustPress.begin(), g_mustPress.end(),
                                          [](const auto& a, const auto& b) { return a.first == b.first; }), g_mustPress.end());
        }
        if (!std::strcmp(argv[i], "--p2tappress")) g_p2TapPress = true;
        if (!std::strcmp(argv[i], "--no-p2tappress")) g_p2TapPress = false;

        if (!std::strcmp(argv[i], "--mustpress") && i + 1 < argc) {
            for (const char* p = argv[i + 1]; *p; ) {
                const long long a0 = std::atoll(p);
                const char* col = std::strchr(p, ':');
                const long long a1 = col ? std::atoll(col + 1) : a0;
                for (long long q = a0; q <= a1; ++q) g_mustPress.push_back({q, 1});
                g_mustPress.push_back({a1 + 1, 0});
                const char* c = std::strchr(p, ',');
                if (!c) break;
                p = c + 1;
            }
            std::sort(g_mustPress.begin(), g_mustPress.end());
        }
        if (!std::strcmp(argv[i], "--tapbyplayer")) g_tapByPlayer = true;
        if (!std::strcmp(argv[i], "--no-tapbyplayer")) g_tapByPlayer = false;
        if (!std::strcmp(argv[i], "--p2taps")) g_p2Taps = true;
        if (!std::strcmp(argv[i], "--no-p2taps")) g_p2Taps = false;
        if (!std::strcmp(argv[i], "--layerxstat")) g_layerXStat = true;
        if (!std::strcmp(argv[i], "--trigshadowcheck") && i + 1 < argc) g_trigLive.checkEvery = std::max(0, std::atoi(argv[i + 1]));
        if (!std::strcmp(argv[i], "--trigshadowevents")) g_trigLive.events = true;
        if (!std::strcmp(argv[i], "--trigshadowreplay")) g_trigLive.replay = true;
        if (!std::strcmp(argv[i], "--trigshadowcover") && i + 1 < argc) { std::stringstream gs(argv[i + 1]); std::string tk; while (std::getline(gs, tk, ',')) if (!tk.empty()) g_trigLive.coverGroups.insert(std::atoi(tk.c_str())); }
        if (!std::strcmp(argv[i], "--trigshadowuid") && i + 1 < argc) { std::stringstream us(argv[i + 1]); std::string tk; while (std::getline(us, tk, ',')) if (!tk.empty()) g_trigLive.watch[std::atoi(tk.c_str())] = {}; }
        if (!std::strcmp(argv[i], "--trigshadowrandlog") && i + 1 < argc) gdtrig::g_randLogFile = argv[i + 1];
        if (!std::strcmp(argv[i], "--trigshadowtable") && i + 1 < argc) g_trigLive.tableFile = argv[i + 1];
        if (!std::strcmp(argv[i], "--trigshadowgd") && i + 1 < argc) g_trigLive.gdDir = argv[i + 1], g_trigLive.gdReset();
        if (!std::strcmp(argv[i], "--trigshadowevshift") && i + 1 < argc) g_trigLive.evShift = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--trigshadowopts") && i + 1 < argc) g_trigLive.optList = argv[i + 1];
        if (!std::strcmp(argv[i], "--trigshadowreportfull")) g_trigLive.reportFull = true;
        if (!std::strcmp(argv[i], "--trigshadowxcont")) g_trigLive.xcont = true;
        if (!std::strcmp(argv[i], "--trigsupplycam")) g_trigLive.supplyCam = true;
        if (!std::strcmp(argv[i], "--trigshadowworld")) g_trigLive.supplyWorld = true;
        if (!std::strcmp(argv[i], "--no-touchrotgp")) g_touchRotGp = false;
        if (!std::strcmp(argv[i], "--touchrotgp")) g_touchRotGp = true;
        if (!std::strcmp(argv[i], "--trigsupplyarea")) g_trigLive.supplyArea = true;
        if (!std::strcmp(argv[i], "--trigsupplydeco")) g_trigLive.supplyDeco = true;
        if (!std::strcmp(argv[i], "--trigsupply-all")) g_trigLive.supplyAll = true;
        if (!std::strcmp(argv[i], "--trigsupplytake")) g_trigLive.take = true;
        if (!std::strcmp(argv[i], "--trigsupplynolock")) g_trigLive.supplyNoLock = true;
        if (!std::strcmp(argv[i], "--trigsupply-group") && i + 1 < argc) { g_trigLive.supplyGroups.insert(std::atoi(argv[i + 1])); g_trigLive.namedGroups.insert(std::atoi(argv[i + 1])); std::printf("trigsupply: group %d is supplied by the shadow (needs --trigshadowlive)\n", std::atoi(argv[i + 1])); }
        if (!std::strcmp(argv[i], "--trigshadowlive") && i + 1 < argc) g_trigLive.load(argv[i + 1]);
        if (!std::strcmp(argv[i], "--shadowrotprobe")) g_shadowRotProbe = true;
        if (!std::strcmp(argv[i], "--shadowrotbook")) { g_shadowRotBook = true; std::printf("shadowrotbook: a touch Rotate Gameplay spends its queue slot where the shadow's pass turned the body (default off)\n"); }
        if (!std::strcmp(argv[i], "--canonorder")) { g_canonOrder = 1; std::printf("canonorder: on, dedupe key first\n"); }
        if (!std::strcmp(argv[i], "--canonorder-y")) { g_canonOrder = 2; std::printf("canonorder: on, y first\n"); }
        if (!std::strcmp(argv[i], "--placetable")) { g_placeObs.on = true; std::printf("placetable: observing whether the placement of the moving geometry is a function of the world (observation only; needs the world's tog data, which every run keeps)\n"); }
    if (!std::strcmp(argv[i], "--shadowactcap") && i + 1 < argc) { gdcol::g_slActCap = std::max(1, std::min(gdcol::kSlActMax, std::atoi(argv[i + 1]))); std::printf("shadowactcap: the activated list of a shadow block holds %d (default %d)\n", gdcol::g_slActCap, gdcol::kSlAct); }
        if (!std::strcmp(argv[i], "--shadowprunemargin") && i + 1 < argc) { gdcol::g_slPruneMargin = (float)std::atof(argv[i + 1]); std::printf("shadowprunemargin: a static object leaves the shadow block's lists %g px behind the player (default %g)\n", (double)gdcol::g_slPruneMargin, (double)gdcol::kSlPruneMargin); }
        if (!std::strcmp(argv[i], "--fieldcheck")) { registerCollisionFamily(); fcheck::g_on = true; std::printf("fieldcheck: comparing every registered family's derived fields with the old tick's (observation only)\n"); }
        if (!std::strcmp(argv[i], "--familycopycheck")) fcheck::g_familyCopyCheck = true;
        if (!std::strcmp(argv[i], "--fieldcheck-default") && i + 1 < argc) {
            const std::string a = argv[i + 1]; const size_t colon = a.find('=');
            std::vector<std::string> fs; size_t p = colon == std::string::npos ? 0 : colon + 1;
            while (p <= a.size()) { size_t q = a.find(',', p); if (q == std::string::npos) q = a.size(); if (q > p) fs.push_back(a.substr(p, q - p)); p = q + 1; }
            fcheck::registerDefaultCensus(colon == std::string::npos ? "census" : a.substr(0, colon), fs); fcheck::g_on = true;
            std::printf("fieldcheck: census of %zu member(s) against their default values\n", fs.size());
        }
        if (!std::strcmp(argv[i], "--layerdigest2") && i + 1 < argc) { g_layerDigest2Path = argv[i + 1]; std::printf("layerdigest2: writing %s (the canonical serializer, every field of every state)\n", g_layerDigest2Path.c_str()); }
        if (!std::strcmp(argv[i], "--layerbytes2") && i + 1 < argc) g_layerBytes2T.push_back(std::atoll(argv[i + 1]));
        if (!std::strcmp(argv[i], "--layerdigest") && i + 1 < argc) { g_layerDigestPath = argv[i + 1]; std::printf("layerdigest: writing %s\n", g_layerDigestPath.c_str()); }
        if (!std::strcmp(argv[i], "--worldkey")) { g_worldKey = 1; std::printf("worldkey: observing (dxHist kept, distinct keys counted per layer)\n"); }
    if (!std::strcmp(argv[i], "--togtrace")) g_togTrace = 1;
    if (!std::strcmp(argv[i], "--worldtree")) { g_worldTree.on = true; std::printf("worldtree: observing how a layer's states split into groups and worlds (observation only)\n"); }
    if (!std::strcmp(argv[i], "--bandpairs")) { g_bandPair.on = true; std::printf("bandpairs: counting children that differ only in the raw bandAnim byte (observation only)\n"); }
    if (!std::strcmp(argv[i], "--no-gridgroundpresscube")) g_gridGroundPress = g_gridGroundPressCube = false;
    if (!std::strcmp(argv[i], "--worldkeytable")) { g_worldKey = 2; g_worldTable.on = true; std::printf("worldtable: observing (the world key of every frontier state, worlds / edges / lifetimes, the camera-summary criteria)\n"); }
        if (!std::strcmp(argv[i], "--canonshuffle") && i + 1 < argc) g_canonShuffle = std::atoi(argv[i + 1]);

        if (!std::strcmp(argv[i], "--no-gravtoggle")) g_gravToggle = false;
        if (!std::strcmp(argv[i], "--camystart") && i + 1 < argc) g_camyStart = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--camystatic") && i + 1 < argc) g_camyStaticSeed = argv[i + 1];
        if (!std::strcmp(argv[i], "--camynolive")) dp::gdcam::g_camNoLive = true;
        if (!std::strcmp(argv[i], "--camylevel") && i + 1 < argc) g_camyLevel = argv[i + 1];
        if (!std::strcmp(argv[i], "--camyzoom") && i + 1 < argc) std::sscanf(argv[i + 1], "%lf,%lf", &g_camyZoomSeed, &g_camyOffSeed);
        if (!std::strcmp(argv[i], "--camyrest") && i + 1 < argc) g_camyRest = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--camyband")) { g_camy = true; g_camyBand = true; }
        if (!std::strcmp(argv[i], "--camy")) g_camy = true;

        if (!std::strcmp(argv[i], "--portalobb")) g_portalObb = true;
        if (!std::strcmp(argv[i], "--no-portalobb")) g_portalObb = false;
        if (!std::strcmp(argv[i], "--capholdclass")) g_capHoldClass = true;
        if (!std::strcmp(argv[i], "--no-capholdclass")) g_capHoldClass = false;
        if (!std::strcmp(argv[i], "--capboxclass")) g_capBoxClass = true;
        if (!std::strcmp(argv[i], "--no-capboxclass")) g_capBoxClass = false;
        if (!std::strcmp(argv[i], "--ringchainhop")) g_ringChainHop = true;
        if (!std::strcmp(argv[i], "--no-ringchainhop")) g_ringChainHop = false;
        if (!std::strcmp(argv[i], "--tprotkeepx")) g_tpRotKeepX = true;
        if (!std::strcmp(argv[i], "--no-tprotkeepx")) g_tpRotKeepX = false;
        if (!std::strcmp(argv[i], "--tplate")) gdtrig::g_tpLate = true;
        if (!std::strcmp(argv[i], "--no-tplate")) gdtrig::g_tpLate = false;
        if (!std::strcmp(argv[i], "--capholdpair")) g_capHoldPair = true;
        if (!std::strcmp(argv[i], "--no-capholdpair")) g_capHoldPair = false;
        if (!std::strcmp(argv[i], "--shadowsupply")) g_shadowSupply = true;
        if (!std::strcmp(argv[i], "--xtrackchan")) g_xTrackChan = true;
        if (!std::strcmp(argv[i], "--shadowspiderjump")) g_shadowSpiderJump = true;
        if (!std::strcmp(argv[i], "--no-shadowsupply")) g_shadowSupply = false;
        if (!std::strcmp(argv[i], "--shadowdual")) g_shadowDual = true;
        if (!std::strcmp(argv[i], "--no-shadowdual")) g_shadowDual = false;
        if (!std::strcmp(argv[i], "--forceboxon")) g_forceBoxOn = true;
        if (!std::strcmp(argv[i], "--no-forceboxon")) g_forceBoxOn = false;
        if (!std::strcmp(argv[i], "--portalobbmode")) g_portalObbMode = true;
        if (!std::strcmp(argv[i], "--no-portalobbmode")) g_portalObbMode = false;
        if (!std::strcmp(argv[i], "--portalobbinv")) g_portalObbInv = true;
        if (!std::strcmp(argv[i], "--no-portalobbinv")) g_portalObbInv = false;
        if (!std::strcmp(argv[i], "--rottouch")) g_rotTouch = true;
        if (!std::strcmp(argv[i], "--no-rottouch")) g_rotTouch = false;
        if (!std::strcmp(argv[i], "--rotrecbox")) g_rotRecBox = true;
        if (!std::strcmp(argv[i], "--no-rotrecbox")) g_rotRecBox = false;
        if (!std::strcmp(argv[i], "--touchfollowrigid")) g_touchFollowRigid = true;
        if (!std::strcmp(argv[i], "--no-touchfollowrigid")) g_touchFollowRigid = false;
        if (!std::strcmp(argv[i], "--followtouchbox")) g_followTouchBox = true;
        if (!std::strcmp(argv[i], "--no-followtouchbox")) g_followTouchBox = false;
        if (!std::strcmp(argv[i], "--pickuptok")) g_pickupTok = true;
        if (!std::strcmp(argv[i], "--no-pickuptok")) g_pickupTok = false;
        if (!std::strcmp(argv[i], "--touchroottok")) g_touchRootTok = true;
        if (!std::strcmp(argv[i], "--no-touchroottok")) g_touchRootTok = false;
        if (!std::strcmp(argv[i], "--timelinealone")) g_timelineAlone = true;
        if (!std::strcmp(argv[i], "--no-timelinealone")) g_timelineAlone = false;
        if (!std::strcmp(argv[i], "--startcount")) g_startCount = true;
        if (!std::strcmp(argv[i], "--no-startcount")) g_startCount = false;
        if (!std::strcmp(argv[i], "--bandholdportal")) g_bandHoldPortal = true;
        if (!std::strcmp(argv[i], "--no-bandholdportal")) g_bandHoldPortal = false;
        if (!std::strcmp(argv[i], "--warpoffchan")) g_warpOffChan = true;
        if (!std::strcmp(argv[i], "--no-warpoffchan")) g_warpOffChan = false;
        if (!std::strcmp(argv[i], "--gravlate")) g_gravLate = true;
        if (!std::strcmp(argv[i], "--no-gravlate")) g_gravLate = false;
        if (!std::strcmp(argv[i], "--uiobjects")) g_uiObjects = true;
        if (!std::strcmp(argv[i], "--no-uiobjects")) g_uiObjects = false;
        if (!std::strcmp(argv[i], "--ordkeyedx")) gdtrig::g_ordKeyedX = true;
        if (!std::strcmp(argv[i], "--no-ordkeyedx")) gdtrig::g_ordKeyedX = false;
        if (!std::strcmp(argv[i], "--chandirplain")) gdtrig::g_chanDirPlain = g_rotQDirPlain = true;
        if (!std::strcmp(argv[i], "--no-chandirplain")) gdtrig::g_chanDirPlain = g_rotQDirPlain = false;
        if (!std::strcmp(argv[i], "--tprespawn")) gdtrig::g_tpRespawn = true;
        if (!std::strcmp(argv[i], "--no-tprespawn")) gdtrig::g_tpRespawn = false;
        if (!std::strcmp(argv[i], "--tpresetskip")) gdtrig::g_tpResetSkip = true;
        if (!std::strcmp(argv[i], "--no-tpresetskip")) gdtrig::g_tpResetSkip = false;
        if (!std::strcmp(argv[i], "--followkey")) g_followKey = true;
        if (!std::strcmp(argv[i], "--no-followkey")) g_followKey = false;
        if (!std::strcmp(argv[i], "--spidernoextcol")) g_spiderNoExtCol = true;
        if (!std::strcmp(argv[i], "--no-spidernoextcol")) g_spiderNoExtCol = false;
        if (!std::strcmp(argv[i], "--areaadd")) g_areaAdd = true;
        if (!std::strcmp(argv[i], "--no-areaadd")) g_areaAdd = false;
        if (!std::strcmp(argv[i], "--followtouch")) g_followTouch = true;
        if (!std::strcmp(argv[i], "--no-followtouch")) g_followTouch = false;
        if (!std::strcmp(argv[i], "--tap2max") && i + 1 < argc) g_tap2Max = std::max(1, std::min(4, std::atoi(argv[i + 1])));

        if (!std::strcmp(argv[i], "--goalgd")) g_goalGd = true;
        if (!std::strcmp(argv[i], "--no-goalgd")) g_goalGd = false;

        if (!std::strcmp(argv[i], "--rawvalues")) g_rawValues = 1;
        if (!std::strcmp(argv[i], "--no-rawvalues")) g_rawValues = 0;

        if (!std::strcmp(argv[i], "--heldall")) g_heldAll = 1;
        if (!std::strcmp(argv[i], "--no-heldall")) g_heldAll = 0;

        if (!std::strcmp(argv[i], "--heldcellcap")) g_heldCellCap = 1;

        if (i + 1 < argc && !std::strcmp(argv[i], "--heldcelltwins"))
            g_heldCellTwins = std::atoi(argv[++i]);
        if (!std::strcmp(argv[i], "--trigdump")) g_trigDump = true;
        if (!std::strcmp(argv[i], "--stopdump")) g_stopDump = true;
        if (!std::strcmp(argv[i], "--trigeffect")) g_trigEffect = true;

        if (!std::strcmp(argv[i], "--memstat")) g_memStat = true;

        if (!std::strcmp(argv[i], "--phaseprof")) g_phaseProf = true;

        if (!std::strcmp(argv[i], "--layerprof") && i + 1 < argc) { g_layerProf.path = argv[++i]; g_layerProf.callPending = true; g_phaseProf = true; }
        if (!std::strcmp(argv[i], "--groupsigcheck")) g_groupSigCheck = true;
        if (!std::strcmp(argv[i], "--levelcachecheck")) g_levelCacheCheck = true;
        if (!std::strcmp(argv[i], "--no-csvrows")) g_csvRows = false;
        if (!std::strcmp(argv[i], "--csvrowscheck")) g_csvRowsCheck = true;
        if (!std::strcmp(argv[i], "--rotfitcheck")) g_rotFitCheck = true;
        if (!std::strcmp(argv[i], "--incplacecheck")) g_incCheck = true;
        if (!std::strcmp(argv[i], "--statecross")) g_stateCross = true;
        if (!std::strcmp(argv[i], "--no-statecross")) g_stateCross = false;
        if (!std::strcmp(argv[i], "--crosscx")) g_crossCxHeads = true;
        if (!std::strcmp(argv[i], "--no-crosscx")) g_crossCxHeads = false;
        if (!std::strcmp(argv[i], "--crossbehind")) g_crossBehind = true;
        if (!std::strcmp(argv[i], "--no-crossbehind")) g_crossBehind = false;
        if (!std::strcmp(argv[i], "--crossbehindturn")) g_crossBehindTurn = true;
        if (!std::strcmp(argv[i], "--no-crossbehindturn")) g_crossBehindTurn = false;
        if (!std::strcmp(argv[i], "--crossminlag") && i + 1 < argc) g_crossMinLag = std::max(1, std::atoi(argv[i + 1]));
        if (!std::strcmp(argv[i], "--crosslagunit") && i + 1 < argc) g_crossLagUnit = std::max(1, std::atoi(argv[i + 1]));

        if (!std::strcmp(argv[i], "--firebcheck")) g_fireBCheck = true;

        if (!std::strcmp(argv[i], "--groupfire")) g_groupFire = true;

        if (!std::strcmp(argv[i], "--dupbatchcheck")) g_dupBatchCheck = true;

        if (!std::strcmp(argv[i], "--supobs")) g_supObs = true;

        if (!std::strcmp(argv[i], "--witnessauto")) g_witnessAuto = true;
        if (!std::strcmp(argv[i], "--no-witnessauto")) g_witnessAuto = false;

        if (!std::strcmp(argv[i], "--rotqueue")) g_rotQueue = true;
        if (!std::strcmp(argv[i], "--rotqgdarray")) g_rotQGdArray = true;
        if (!std::strcmp(argv[i], "--no-rotqgdarray")) g_rotQGdArray = false;

        if (!std::strcmp(argv[i], "--startrotq")) {
            const char* p = argv[i + 1];
            g_startRotChan = std::atoi(p);
            const char* c = std::strchr(p, ',');
            if (c) {
                g_startRotRev = (unsigned)std::strtoul(c + 1, nullptr, 16);
                p = std::strchr(c + 1, ',');
                while (p) {
                    g_startRotSpent.push_back(std::atoi(p + 1));
                    p = std::strchr(p + 1, ',');
                }
            }
        }

        if (!std::strcmp(argv[i], "--seeddump")) g_seedDump = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--seedevery")) g_seedEvery = std::atoi(argv[i + 1]);

        if (!std::strcmp(argv[i], "--needsize") && i + 1 < argc) {
            long long nt = -1;
            int nm = 0;
            if (std::sscanf(argv[i + 1], "%lld:%d", &nt, &nm) == 2) {
                g_needSizeT = nt;
                g_needSizeMini = nm ? 1 : 0;
            }
        }
        if (!std::strcmp(argv[i], "--needspeed") && i + 1 < argc) {
            double nx = -1.0, nm = 0.0;
            const char* colon = std::strchr(argv[i + 1], ':');
            const bool no = colon && colon[1] == '!';
            if (colon && std::sscanf(argv[i + 1], "%lf", &nx) == 1 && std::sscanf(colon + (no ? 2 : 1), "%lf", &nm) == 1
                && nm > 0.0) {
                g_needSpeedX = nx;
                g_needSpeedNot = no;
                g_needSpeedCode = (int)speedCodeForDx((double)dxForSpeedMul(nm));
            }
        }
        if (!std::strcmp(argv[i], "--needgmod") && i + 1 < argc) {
            double nx = -1.0, nm = 1.0;
            const char* colon = std::strchr(argv[i + 1], ':');
            const bool no = colon && colon[1] == '!';
            if (colon && std::sscanf(argv[i + 1], "%lf", &nx) == 1 && std::sscanf(colon + (no ? 2 : 1), "%lf", &nm) == 1) {
                g_needGmodX = nx;
                g_needGmodNot = no;
                g_needGmodVal = nm;
            }
        }
        if (!std::strcmp(argv[i], "--dumpstate") && i + 1 < argc) {
            const char* a = argv[i + 1];
            const char* colon = std::strchr(a, ':');
            if (colon) {
                g_dumpStateT = std::atoll(a);
                g_dumpStatePath = std::string(colon + 1);
            }
        }
        if (!std::strcmp(argv[i], "--start-state") && i + 1 < argc) g_startStatePath = argv[i + 1];

        if (!std::strcmp(argv[i], "--p2touch")) g_p2Touch = true;

        if (!std::strcmp(argv[i], "--no-spentpad")) g_spentPadSeed = false;

        if (!std::strcmp(argv[i], "--anchor-state")) g_anchorState = argv[i + 1];
        if (!std::strcmp(argv[i], "--touchseed") && i + 1 < argc) g_touchSeedArg = argv[i + 1];

        if (!std::strcmp(argv[i], "--xtrackwalk") && i + 1 < argc) g_xTrackWalkPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--keyframes") && i + 1 < argc) {
            gdtrig::g_kfTable.clear();
            std::ifstream kf(argv[i + 1]);
            std::string ln; std::map<std::string, int> col; bool hdr = true;
            std::map<std::pair<int, int>, std::pair<long long, long long>> first;
            while (std::getline(kf, ln)) {
                if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                std::vector<std::string> f; size_t q = 0;
                while (true) { const size_t r = ln.find(',', q); f.push_back(ln.substr(q, r == std::string::npos ? std::string::npos : r - q)); if (r == std::string::npos) break; q = r + 1; }
                if (hdr) { for (size_t k = 0; k < f.size(); ++k) col[f[k]] = (int)k; hdr = false; continue; }
                auto num = [&](const char* name) -> double { const auto it = col.find(name); return it == col.end() || (size_t)it->second >= f.size() ? 0.0 : std::atof(f[(size_t)it->second].c_str()); };
                const int uid = (int)num("trig");
                const std::pair<long long, long long> key{(long long)num("attempt"), (long long)num("tick")};
                const int anim = (int)num("anim");
                const auto fi = first.find({uid, anim});
                if (fi == first.end()) first[{uid, anim}] = key; else if (fi->second != key) continue;
                gdtrig::KfEntry e;
                e.dur = num("duration"); e.ease = (int)num("easing"); e.rate = (float)num("rate"); e.refOnly = num("refOnly") != 0.0; e.spawnGroup = (int)num("spawnGroup");
                e.proximity = num("proximity") != 0.0; e.curve = num("curve") != 0.0; e.curveLen = num("curveLength"); e.refRun = num("refRunDuration");
                e.pdx = (float)num("pdx"); e.pdy = (float)num("pdy"); e.sclX = num("scaleX"); e.sclY = num("scaleY"); e.rot = num("rotation"); e.spawnDelay = (float)num("spawnDelay");
                auto& tabs = gdtrig::g_kfTable[uid];
                if (num("idx") == 0.0) tabs.emplace_back();
                if (tabs.empty()) continue;
                auto& v = tabs.back().e;
                if ((size_t)num("idx") != v.size()) continue;
                v.push_back(e);
            }
            for (auto& kv : gdtrig::g_kfTable) for (auto& tb : kv.second) tb.finish();
            gdtrig::g_kfOn = !gdtrig::g_kfTable.empty();
            std::printf("keyframes: %zu trigger table(s) from %s (%s)\n", gdtrig::g_kfTable.size(), argv[i + 1], gdtrig::g_kfOn ? "on" : "empty");
            if (const char* kt = std::getenv("KFTEST")) {
                int tu = 0, ta = 0, ts = 0;
                if (std::sscanf(kt, "%d,%d,%d", &tu, &ta, &ts) == 3) {
                    const auto fi = gdtrig::g_kfTable.find(tu);
                    if (fi != gdtrig::g_kfTable.end() && (size_t)ta < fi->second.size()) {
                        double tm = 0.0; uint64_t sp = 0;
                        for (int n = 1; n <= ts; ++n) {
                            tm += (double)(float)(1.0 / 240.0);
                            double X = 0, Y = 0; std::vector<std::pair<int, double>> fr;
                            fi->second[(size_t)ta].eval(tm, X, Y, &sp, &fr);
                            std::printf("kftest: %d %.9f %.9f", n, X, Y);
                            for (const auto& f : fr) std::printf(" spawn %d delay %.4f", f.first, f.second);
                            std::printf("\n");
                        }
                    }
                    std::exit(0);
                }
            }
        }

        if (!std::strcmp(argv[i], "--xtrack") && i + 1 < argc) {
            g_xTrack.clear();
            g_xTrackW.clear();
            g_xTrackCh.clear();
            g_xTrackBtn.clear();
            g_xTrackBtn2.clear();
            g_xTrackRot.clear();
            g_xTrackMode.clear();
            std::vector<std::array<double, 4>> camHere;
            std::ifstream xf(argv[i + 1]);
            std::string ln;
            int ct = 0, cx = 1, ccl = -1, ccw = -1, cyw = -1, cgf = -1, crc = -1, cbt = -1, cmd = -1, crt = -1, cmn = -1, cb2 = -1;
            bool first = true;
            while (std::getline(xf, ln)) {
                std::vector<std::string> f;
                size_t p = 0;
                while (true) {
                    const size_t q = ln.find(',', p);
                    f.push_back(ln.substr(p, q == std::string::npos ? std::string::npos : q - p));
                    if (q == std::string::npos) break;
                    p = q + 1;
                }
                if (first) {
                    first = false;
                    bool hdr = false;
                    for (size_t k = 0; k < f.size(); ++k) {
                        if (f[k] == "tick") { ct = (int)k; hdr = true; }
                        if (f[k] == "x") { cx = (int)k; hdr = true; }
                        if (f[k] == "camL") ccl = (int)k;
                        if (f[k] == "camW") ccw = (int)k;
                        if (f[k] == "y") cyw = (int)k;
                        if (f[k] == "gframe") cgf = (int)k;
                        if (f[k] == "rotch") crc = (int)k;
                        if (f[k] == "btn") cbt = (int)k;
                        if (f[k] == "btn2") cb2 = (int)k;
                        if (f[k] == "mode") cmd = (int)k;
                        if (f[k] == "prot") crt = (int)k;
                        if (f[k] == "pmini") cmn = (int)k;
                    }
                    if (hdr) continue;
                }
                if ((int)f.size() <= std::max(ct, cx)) continue;
                g_xTrack.push_back({std::atoi(f[ct].c_str()), std::atof(f[cx].c_str())});
                if (crt >= 0 && cmn >= 0 && (int)f.size() > std::max(crt, cmn)) g_xTrackRot.push_back({(float)std::atof(f[crt].c_str()), (uint8_t)(std::atoi(f[cmn].c_str()) != 0 ? 1 : 0)});
                g_xTrackBtn.push_back((cbt >= 0 && (int)f.size() > cbt && !f[cbt].empty()) ? (int8_t)(std::atoi(f[cbt].c_str()) != 0 ? 1 : 0) : (int8_t)-1);
                g_xTrackBtn2.push_back((cb2 >= 0 && (int)f.size() > cb2 && !f[cb2].empty() && std::atoi(f[cb2].c_str()) >= 0) ? (int8_t)(std::atoi(f[cb2].c_str()) != 0 ? 1 : 0) : (int8_t)-1);
                g_xTrackMode.push_back((cmd >= 0 && (int)f.size() > cmd && !f[cmd].empty()) ? (int8_t)std::atoi(f[cmd].c_str()) : (int8_t)-1);

                if (crc >= 0) g_xTrackCh.push_back((int)f.size() > crc && !f[crc].empty() ? std::atoi(f[crc].c_str()) : -1);

                if (cyw >= 0 && cgf >= 0 && (int)f.size() > std::max(cyw, cgf))
                    g_xTrackW.push_back({std::atof(f[cx].c_str()), std::atof(f[cyw].c_str()), (double)(std::atoi(f[cgf].c_str()) & 3)});
                if (ccl >= 0 && ccw >= 0 && (int)f.size() > std::max(ccl, ccw))
                    camHere.push_back({std::atof(f[cx].c_str()), std::atof(f[ccl].c_str()), std::atof(f[ccw].c_str())});
            }

            if (!g_camFromFile && camHere.size() == g_xTrack.size()) g_camXtrackRaw = camHere;
            std::printf("xtrack: %zu rows from %s\n", g_xTrack.size(), argv[i + 1]);
        }

        if (!std::strcmp(argv[i], "--camtrack") && i + 1 < argc) {
            std::ifstream cf(argv[i + 1]);
            std::string ln;
            std::getline(cf, ln);
            std::vector<std::array<double, 4>> raw;
            while (std::getline(cf, ln)) {
                int tk = 0;
                double x = 0, cl = 0, cw = 0;
                if (std::sscanf(ln.c_str(), "%d,%lf,%lf,%lf", &tk, &x, &cl, &cw) == 4 && cw > 0) raw.push_back({x, cl, cw});
            }
            g_camXtrackRaw = raw;
            g_camFromFile = true;
            std::printf("camtrack: %zu rows from %s\n", raw.size(), argv[i + 1]);
        }

        if (!std::strcmp(argv[i], "--touchentered") && i + 1 < argc) {
            g_touchEnteredGiven = true;
            g_touchEntered.clear();
            g_touchEnteredT.clear();
            const std::string v = argv[i + 1];
            size_t p = 0;
            while (p < v.size()) {
                size_t q = v.find(',', p);
                if (q == std::string::npos) q = v.size();
                const std::string tok = v.substr(p, q - p);
                const int u = std::atoi(tok.c_str());
                if (u > 0) {
                    g_touchEntered.insert(u);
                    const size_t c = tok.find(':');
                    if (c != std::string::npos)
                        g_touchEnteredT[u] = std::atoi(tok.c_str() + c + 1);
                }
                p = q + 1;
            }
        }

        if (!std::strcmp(argv[i], "--evpre") && i + 1 < argc) {
            g_evPre.clear();
            const std::string v = argv[i + 1];
            size_t p = 0;
            while (p < v.size()) {
                size_t q = v.find(',', p);
                if (q == std::string::npos) q = v.size();
                const std::string tok = v.substr(p, q - p);
                const int u = std::atoi(tok.c_str());
                const size_t c = tok.find(':');
                if (u > 0 && c != std::string::npos) g_evPre.push_back({u, std::atoll(tok.c_str() + c + 1)});
                p = q + 1;
            }
        }

        if (!std::strcmp(argv[i], "--evraised") && i + 1 < argc) {
            g_evRaised.clear();
            g_evRaisedGiven = true;
            const std::string v = argv[i + 1];
            size_t p = 0;
            while (p < v.size()) {
                size_t q = v.find(',', p);
                if (q == std::string::npos) q = v.size();
                const std::string tok = v.substr(p, q - p);
                const int ev = std::atoi(tok.c_str());
                const size_t c = tok.find(':');
                if (ev > 0 && ev < 128 && c != std::string::npos) g_evRaised.push_back({ev, std::atoll(tok.c_str() + c + 1)});
                p = q + 1;
            }
        }

        if (!std::strcmp(argv[i], "--rectouchentered") && i + 1 < argc) {
            g_recTouchEnteredGiven = true;
            g_recTouchEnteredT.clear();
            const std::string v = argv[i + 1];
            size_t p = 0;
            while (p < v.size()) {
                size_t q = v.find(',', p);
                if (q == std::string::npos) q = v.size();
                const std::string tok = v.substr(p, q - p);
                const int u = std::atoi(tok.c_str());
                const size_t c = tok.find(':');
                if (u > 0 && c != std::string::npos) g_recTouchEnteredT[u] = std::atoi(tok.c_str() + c + 1);
                p = q + 1;
            }
        }

        if (!std::strcmp(argv[i], "--shiftstat")) g_shiftStat = true;

        if (!std::strcmp(argv[i], "--clearprobe")) g_clearProbe = true;
        if (!std::strcmp(argv[i], "--tptrigjumpnext")) g_tpTrigJumpNext = true;
        if (!std::strcmp(argv[i], "--rotchanwide")) g_rotChanWide = true;
        if (!std::strcmp(argv[i], "--objchangate")) gdcol::g_objChanGate = true;
        if (!std::strcmp(argv[i], "--spiderdbg")) gdcol::spider::debugOn() = true;
        if (!std::strcmp(argv[i], "--portaudit")) g_portAudit = true;
        if (!std::strcmp(argv[i], "--capaudit")) g_capAudit = true;
        if (!std::strcmp(argv[i], "--capauditevery") && i + 1 < argc) g_capAuditEvery = std::max(1, std::atoi(argv[i + 1]));

        if (!std::strcmp(argv[i], "--refwatch") && i + 1 < argc) {
            if (!loadRefTrace(argv[i + 1]))
                std::printf("refwatch: cannot read %s\n", argv[i + 1]);
            else {
                g_refWatch = true;
                std::printf("refwatch: %zu reference rows\n", g_refRows.size());
            }
        }

        if (!std::strcmp(argv[i], "--rejoinwatch") && i + 1 < argc) {
            if (!loadTraceInto(argv[i + 1], g_rjRows))
                std::printf("rejoin: cannot read %s\n", argv[i + 1]);
            else
                g_rjOn = true;
        }
        if (!std::strcmp(argv[i], "--rejoinuse")) g_rjUse = true;
        if (!std::strcmp(argv[i], "--rejoinprobe") && i + 1 < argc) g_rejoinProbe = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--rejoinfull")) g_rjFull = true;
        if (!std::strcmp(argv[i], "--rejoinafter") && i + 1 < argc)
            g_rjAfter = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--refeps") && i + 1 < argc)
            g_refEps = std::atof(argv[i + 1]);

        if (!std::strcmp(argv[i], "--rotqtoggle")) g_rotQToggle = true;
        if (!std::strcmp(argv[i], "--rottouchoff")) g_rotTouchOff = true;
        if (!std::strcmp(argv[i], "--no-rottouchoff")) g_rotTouchOff = false;
        if (!std::strcmp(argv[i], "--ctrlcrossdual")) g_ctrlCrossDual = true;
        if (!std::strcmp(argv[i], "--no-ctrlcrossdual")) g_ctrlCrossDual = false;
        if (!std::strcmp(argv[i], "--touchcensus")) g_touchCensus = true;
        if (!std::strcmp(argv[i], "--lagfit")) g_lagFitDbg = true;

        if (!std::strcmp(argv[i], "--keycensus")) g_keyCensus = true;

        if (!std::strcmp(argv[i], "--searchcensus")) g_searchCensus = 16;

        if (!std::strcmp(argv[i], "--censuslayers") && i + 1 < argc) { g_censusLayersPath = argv[++i]; g_censusLayersOn = true; }

        if (!std::strcmp(argv[i], "--autospread")) g_autoSpread = true;

        if (!std::strcmp(argv[i], "--twinaudit")) g_twinAudit = true;

        if (!std::strcmp(argv[i], "--trigraw")) g_trigRaw = true;

        if (!std::strcmp(argv[i], "--groupholddeath")) g_groupHoldDeath = true;
        if (!std::strcmp(argv[i], "--anchorride")) g_anchorRide = true;
        if (!std::strcmp(argv[i], "--no-anchorride")) g_anchorRide = false;
        if (!std::strcmp(argv[i], "--vetophys")) g_vetoPhys = true;
        if (!std::strcmp(argv[i], "--resimladderpartial")) g_resimLadderPartial = true;
        if (!std::strcmp(argv[i], "--no-resimladderpartial")) g_resimLadderPartial = false;
        if (!std::strcmp(argv[i], "--rlbound") && i + 1 < argc) g_resimLadderBound = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--rlspread0")) g_resimLadderSpread0 = true;
        if (!std::strcmp(argv[i], "--no-rlspread0")) g_resimLadderSpread0 = false;
        if (!std::strcmp(argv[i], "--verdictinfo")) g_verdictInfo = true;

        if (!std::strcmp(argv[i], "--needtrig-unseen")) g_needUnseen = true;
        if (!std::strcmp(argv[i], "--airpress")) g_airPress = true;
        if (!std::strcmp(argv[i], "--refadopt")) g_refAdopt = true;
        if (!std::strcmp(argv[i], "--refadoptsl")) g_refAdopt = g_refAdoptSl = true;
        if (!std::strcmp(argv[i], "--refadoptmem")) g_refAdopt = g_refAdoptMem = true;
        if (!std::strcmp(argv[i], "--tracestate")) g_traceState = true;
        if (!std::strcmp(argv[i], "--no-airpress")) g_airPress = false;

        if (!std::strcmp(argv[i], "--replayon")) g_replayOn = true;

        if (!std::strcmp(argv[i], "--slopedbg")) g_slopeDbg = true;
            if (!std::strcmp(argv[i], "--vywriter") && i + 1 < argc) g_vyWatchT = std::atoll(argv[++i]);
            if (!std::strcmp(argv[i], "--vywriter2") && i + 1 < argc) g_vyWatchT2 = std::atoll(argv[++i]);
            if (!std::strcmp(argv[i], "--fxwatch") && i + 1 < argc) g_fxWatchT = std::atoll(argv[++i]);
            if (!std::strcmp(argv[i], "--rotwatch") && i + 1 < argc
                && std::sscanf(argv[++i], "%lld,%lld", &g_rotWatchLo, &g_rotWatchHi) != 2)
                g_rotWatchLo = g_rotWatchHi = -1;
            if (!std::strcmp(argv[i], "--qfoldwatch") && i + 1 < argc
                && std::sscanf(argv[++i], "%lld,%lld", &g_qfoldLo, &g_qfoldHi) != 2)
                g_qfoldLo = g_qfoldHi = -1;

        if (!std::strcmp(argv[i], "--rotcheck")) g_rotCheck = true;

        if (!std::strcmp(argv[i], "--ladderovercapstop")) g_ladderOverCapStop = true;
        if (!std::strcmp(argv[i], "--no-ladderovercapstop")) g_ladderOverCapStop = false;
        if (!std::strcmp(argv[i], "--ladderfirsthit")) g_ladderFirstHit = true;
        if (!std::strcmp(argv[i], "--no-ladderfirsthit")) g_ladderFirstHit = false;

        if (!std::strcmp(argv[i], "--capenvelope")) g_capEnvelope = true;
        if (!std::strcmp(argv[i], "--rotpretaplazy")) g_rotPreTapLazy = true;
        if (!std::strcmp(argv[i], "--gridgroundpress")) g_gridGroundPress = true;
        if (!std::strcmp(argv[i], "--gridgroundpresscube")) g_gridGroundPress = g_gridGroundPressCube = true;
        if (!std::strcmp(argv[i], "--gridringpress")) g_gridRingPress = true;
        if (!std::strcmp(argv[i], "--no-gridringpress")) g_gridRingPress = false;
        if (!std::strcmp(argv[i], "--lossystat")) g_lossyStat = true;

        if (!std::strcmp(argv[i], "--coins")) g_coinRoute = true;

        if (!std::strcmp(argv[i], "--worldgates")) g_worldGates = true;
    }
    for (int i = 2; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--threads")) g_threads = std::atoi(argv[i + 1]);

    for (int i = 2; i + 1 < argc; ++i) {
        if (!std::strcmp(argv[i], "--wavetidy")) g_waveTidy = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--wavetoggle")) g_waveToggle = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--startedge")) g_startEdge = std::atoi(argv[i + 1]);
    }
    for (int i = 2; i < argc; ++i)
        if (!std::strcmp(argv[i], "--glitchdeco")) g_glitchDeco = true;

    for (int i = 2; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--coinwin")
            && (std::sscanf(argv[i + 1], "%lf,%lf,%lf", &g_coinWinY, &g_coinWinVy, &g_coinWinLen) != 3
                || !(g_coinWinY > 0.0 && g_coinWinVy > 0.0 && g_coinWinLen > 0.0)))
            g_coinWinY = g_coinWinVy = g_coinWinLen = 0.0;
    if (g_coinWinY > 0.0)
        std::printf("coinwin: cap cells y/%.1f vy/%.2f over %.0f px before each coin still lacked\n",
                    g_coinWinY, g_coinWinVy, g_coinWinLen);
    for (int i = 2; i + 1 < argc; ++i) {
        if (!std::strcmp(argv[i], "--out")) outPath = argv[i + 1];
        if (!std::strcmp(argv[i], "--dbg")) dbgLayers = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--cap")) g_aliveCap = (size_t)std::atoll(argv[i + 1]);

        if (!std::strcmp(argv[i], "--search")) {
            if (!std::strcmp(argv[i + 1], "beam")) g_searchMethod = 1;
            else if (!std::strcmp(argv[i + 1], "montecarlo")) g_searchMethod = 2;
            else if (!std::strcmp(argv[i + 1], "dp")) g_searchMethod = 0;
            else std::printf("search: unknown method '%s', using dp\n", argv[i + 1]);
        }
        if (!std::strcmp(argv[i], "--beam")) g_beamWidth = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--mcrollouts")) g_mcRollouts = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--mcwindow")) g_mcWindow = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--mctoggles")) g_mcToggles = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--mcsteps")) g_mcSteps = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--mcsafety")) g_mcSafetyS = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--mcstall")) g_mcStall = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--mccall")) g_mcCall = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--seed")) g_searchSeed = std::atoll(argv[i + 1]);

        if (!std::strcmp(argv[i], "--capmap")) {
            g_capMap.clear();
            for (const char* p = argv[i + 1]; *p;) {
                char* e = nullptr;
                const double x = std::strtod(p, &e);
                if (e == p || *e != ':') break;
                p = e + 1;
                const long long c = std::strtoll(p, &e, 10);
                if (e == p || c <= 0) break;
                g_capMap.emplace_back(x, (size_t)c);
                p = (*e == ',') ? e + 1 : e;
            }
        }

        if (!std::strcmp(argv[i], "--gridmap")) {
            g_gridMap.clear();
            for (const char* p = argv[i + 1]; *p;) {
                char* e = nullptr;
                const double x = std::strtod(p, &e);
                if (e == p || *e != ':') break;
                p = e + 1;
                const long k = std::strtol(p, &e, 10);
                if (e == p || k < 0) break;
                g_gridMap.emplace_back(x, (int)k);
                p = (*e == ',') ? e + 1 : e;
            }
        }

        if (!std::strcmp(argv[i], "--coinmask")) g_coinMaskSeed = std::atoi(argv[i + 1]);

        if (!std::strcmp(argv[i], "--coinskip")) g_coinSkip = std::atoi(argv[i + 1]);

        if (!std::strcmp(argv[i], "--hazdbg")) g_hazDbgUid = std::atoi(argv[i + 1]);

        if (!std::strcmp(argv[i], "--trigdbg")) g_trigDbgT = std::atoll(argv[i + 1]);

        if (!std::strcmp(argv[i], "--fbforce")) {
            const char* v = argv[i + 1];
            g_fbForceBox = std::atoi(v);
            const char* c = std::strchr(v, ':');
            g_fbForceTick = c ? std::atoi(c + 1) : 0;
        }

        if (!std::strcmp(argv[i], "--coindbg")) g_coinDbgT = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--gcnodes")) g_gcNodes = (size_t)std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--memlimit")) g_memLimitMiB = (size_t)std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--shipyq")) g_shipYq = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--keyxq")) g_keyXq = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--keyxqfly")) g_keyXqFly = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--minpulse")) g_minPulse = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--inputgrid")) g_inputGrid = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--wavepulse")) g_wavePulse = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--shipvq")) g_shipVq = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--snaplog")) snapLogPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--groups")) groupsPaths.push_back(argv[i + 1]);

        if (!std::strcmp(argv[i], "--groupstreamtest") && argc > 0)
            for (int k = 1; k + 1 < argc; ++k)
                if (!std::strcmp(argv[k], "--groups")) g_fileSigHint[argv[k + 1]] = "streamtest";
        if (!std::strcmp(argv[i], "--groupsauto")) g_groupAutoPaths.push_back(argv[i + 1]);

        if (!std::strcmp(argv[i], "--supporttol"))
            kSupportTol = std::atof(argv[i + 1]);

        if (!std::strcmp(argv[i], "--landtol"))
            kLandTol = std::atof(argv[i + 1]);

        if (!std::strcmp(argv[i], "--stickgap"))
            kStickGap = std::atof(argv[i + 1]);

        if (!std::strcmp(argv[i], "--rotperp"))
            kRotPerpWin = std::atof(argv[i + 1]);

        if (!std::strcmp(argv[i], "--stepdepth"))
            kStepDepth = std::atof(argv[i + 1]);

        if (!std::strcmp(argv[i], "--ctrlwin") || !std::strcmp(argv[i], "--ctrlwin2")) {
            auto& wins = argv[i][9] ? g_ctrlWin2 : g_ctrlWin;
            for (const char* p = argv[i + 1]; *p; ) {
                long long a0 = std::atoll(p);
                const char* col = std::strchr(p, ':');
                long long a1 = col ? std::atoll(col + 1) : a0;
                wins.push_back({a0, a1});
                const char* c = std::strchr(p, ',');
                if (!c) break;
                p = c + 1;
            }
        }

        if (!std::strcmp(argv[i], "--ctrlwinopen")) {
            const char* col = std::strchr(argv[i + 1], ':');
            g_ctrlOpenT0 = std::atoll(argv[i + 1]);
            g_ctrlOpenX0 = col ? std::atof(col + 1) : 0.0;
            g_ctrlOpenEnd = std::nan("");
        }

        if (!std::strcmp(argv[i], "--pinrows")) {
            std::ifstream pf(argv[i + 1]);
            if (!pf) {
                std::printf("pinrows: cannot open %s\n", argv[i + 1]);
            } else {
                std::string ln;
                while (std::getline(pf, ln)) {
                    long long pt;
                    double px, py;
                    const int nf = std::sscanf(ln.c_str(), "%lld,%lf,%lf", &pt, &px, &py);
                    if (nf == 3) g_pinRows.push_back({pt, (float)px, (float)py});

                    else if (nf == 2) g_pinRows.push_back({pt, (float)px, std::numeric_limits<float>::quiet_NaN()});
                }
                std::sort(g_pinRows.begin(), g_pinRows.end(), [](const PinRow& a, const PinRow& b) { return a.t < b.t; });
                std::printf("pinrows: %zu pinned ticks from %s\n", g_pinRows.size(), argv[i + 1]);
            }
        }

        if (!std::strcmp(argv[i], "--spentrot")) {
            for (const char* p = argv[i + 1]; *p; ) {
                g_spentRot.push_back(std::atoi(p));
                const char* c = std::strchr(p, ',');
                if (!c) break;
                p = c + 1;
            }
        }

        if (!std::strcmp(argv[i], "--spentpad")) {
            for (const char* p = argv[i + 1]; *p; ) {
                g_spentPad.push_back(std::atoi(p));
                const char* c = std::strchr(p, ',');
                if (!c) break;
                p = c + 1;
            }
        }

        if (!std::strcmp(argv[i], "--solidorddbg")) {
            g_solidOrdDbgT0 = std::atoll(argv[i + 1]);
            const char* c = std::strchr(argv[i + 1], ':');
            g_solidOrdDbgT1 = c ? std::atoll(c + 1) : g_solidOrdDbgT0;
        }

        if (!std::strcmp(argv[i], "--spentorb")) {
            for (const char* p = argv[i + 1]; *p; ) {
                g_spentOrb.push_back(std::atoi(p));
                const char* c = std::strchr(p, ',');
                if (!c) break;
                p = c + 1;
            }
        }

        if (!std::strcmp(argv[i], "--spentorb2")) {
            for (const char* p = argv[i + 1]; *p; ) {
                g_spentOrb2.push_back(std::atoi(p));
                const char* c = std::strchr(p, ',');
                if (!c) break;
                p = c + 1;
            }
        }
        if (!std::strcmp(argv[i], "--dyndbg")) g_dynDbg = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--dynposdump")) { g_dynPosDumpT.clear(); for (const char* q = argv[i + 1]; *q;) { char* e = nullptr; const long long v = std::strtoll(q, &e, 10); if (e == q) break; g_dynPosDumpT.push_back(v); q = (*e == ',') ? e + 1 : e; } }
        if (!std::strcmp(argv[i], "--obbdump") && std::sscanf(argv[i + 1], "%lf,%lf", &g_obbDumpLo, &g_obbDumpHi) != 2) { g_obbDumpLo = 0.0; g_obbDumpHi = -1.0; }
        if (!std::strcmp(argv[i], "--geodump") && i + 4 < argc) {
            if (g_geoDumpF) std::fclose(g_geoDumpF);
            g_geoDumpF = std::fopen(argv[i + 1], "w");
            if (g_geoDumpF) std::fprintf(g_geoDumpF, "t,uid,cx,cy,hw,hh,on\n");
            g_geoT0 = std::atoll(argv[i + 2]);
            g_geoT1 = std::atoll(argv[i + 3]);
            g_geoStride = std::max(1LL, (long long)std::atoll(argv[i + 4]));
        }
        if (!std::strcmp(argv[i], "--triggers")) trigPath = argv[i + 1];
        if (!std::strcmp(argv[i], "--objgroups")) grpPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--items")) itemPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--coinmargin")) kCoinMargin = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--itembase")) {
            g_itemBase.clear();
            std::stringstream ss(argv[i + 1]);
            std::string ent;
            while (std::getline(ss, ent, ',')) {
                int it = 0, n = 0;
                if (std::sscanf(ent.c_str(), "%d:%d", &it, &n) == 2 && it != 0)
                    g_itemBase.push_back({it, n});
            }
        }

        if (!std::strcmp(argv[i], "--rotgameplay")) rotQPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--areas")) areasPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--levelsettings")) setPath = argv[i + 1];
        if (!std::strcmp(argv[i], "--endportalx")) endPortalArg = std::atof(argv[i + 1]);

        if (!std::strcmp(argv[i], "--obb")) obbPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--forceids")) g_forceIdsPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--bandtrack")) loadBandTrack(argv[i + 1]);

        if (!std::strcmp(argv[i], "--bandtrackend")) g_bandTrackEnd = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--startband")) {

            double f = 0, c = 0;
            if (std::sscanf(argv[i + 1], "%lf,%lf", &f, &c) != 2) {
                g_startBandKind = BandKind::Unknown;
                std::fprintf(stderr, "startband: `%s` is not a readable f,c pair\n",
                             argv[i + 1]);
            } else if (c > f) {
                g_startBandKind = BandKind::Interval;
                g_startBandFloor = f;
                g_startBandCeil = c;
            } else if (c == f) {
                g_startBandKind = BandKind::Degenerate;
                g_startBandFloor = g_startBandCeil = f;
                std::fprintf(stderr, "startband: `%s` is a collapsed band\n",
                             argv[i + 1]);
            } else {
                g_startBandKind = BandKind::Unknown;
                std::fprintf(stderr, "startband: `%s` has the ceiling below the "
                             "floor\n", argv[i + 1]);
            }
        }

        if (!std::strcmp(argv[i], "--needtrig"))
            g_needTrig |= touchBit(std::atoi(argv[i + 1]));

        if (!std::strcmp(argv[i], "--needtrig-uid"))
            g_needTrigUids.push_back(std::atoi(argv[i + 1]));

        if (!std::strcmp(argv[i], "--needtrig-skip"))
            g_needSkip |= touchBit(std::atoi(argv[i + 1]));
        if (!std::strcmp(argv[i], "--bands")) g_bandPath = argv[i + 1];
        if (!std::strcmp(argv[i], "--replay")) replayPath = argv[i + 1];

        if (!std::strcmp(argv[i], "--replaywin")) replayWin = std::atoll(argv[i + 1]);

        if (!std::strcmp(argv[i], "--fixups")) {
            std::ifstream ff(argv[i + 1]);
            std::string ln;
            while (std::getline(ff, ln)) {
                if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF &&
                    (unsigned char)ln[1] == 0xBB && (unsigned char)ln[2] == 0xBF)
                    ln.erase(0, 3);
                Fixup f{};
                double x, y, vy, dy, dvy;
                int in, mode, mini, flip, g, g2, kill = 0;
                const int n = std::sscanf(
                    ln.c_str(),
                    "x=%lf,in=%d,mode=%d,mini=%d,flip=%d,g=%d,"
                    "y=%lf,vy=%lf,dy=%lf,dvy=%lf,g2=%d,kill=%d",
                    &x, &in, &mode, &mini, &flip, &g, &y, &vy, &dy, &dvy,
                    &g2, &kill);
                if (n < 11) continue;
                f.x = (float)x; f.y = (float)y; f.vy = (float)vy;
                f.dy = (float)dy; f.dvy = (float)dvy;
                f.in = (uint8_t)in; f.mode = (uint8_t)mode;
                f.mini = (uint8_t)mini; f.flip = (uint8_t)flip;
                f.g = (uint8_t)g; f.gAfter = (uint8_t)g2;
                f.kill = (uint8_t)(kill != 0);

                if (const char* d = std::strstr(ln.c_str(), ",dual2=")) {
                    double y2, vy2, dy2, dvy2;
                    int g2b;
                    if (std::sscanf(d, ",dual2=%lf,%lf,%lf,%lf,%d",
                                    &y2, &vy2, &dy2, &dvy2, &g2b) == 5) {
                        f.dual = 1;
                        f.y2 = (float)y2; f.vy2 = (float)vy2;
                        f.dy2 = (float)dy2; f.dvy2 = (float)dvy2;
                        f.gAfter2 = (uint8_t)g2b;
                    }
                }

                if (const char* d2 = std::strstr(ln.c_str(), ",in2=")) {
                    int v2;
                    if (std::sscanf(d2, ",in2=%d", &v2) == 1 && (v2 == 0 || v2 == 1)) f.in2 = (uint8_t)v2;
                }

                if (const char* d3 = std::strstr(ln.c_str(), ",kuid=")) {
                    int v3;
                    if (std::sscanf(d3, ",kuid=%d", &v3) == 1 && v3 >= 0) f.kuid = v3;
                }
                f.ord = (int)g_fixups.size();
                g_fixups.push_back(f);
            }
            for (const Fixup& fx : g_fixups)
                (fx.kill ? g_fixupKills : g_fixupDeltas).push_back(fx);
            auto byX = [](const Fixup& a, const Fixup& b) { return a.x < b.x; };
            std::stable_sort(g_fixupKills.begin(), g_fixupKills.end(), byX);
            std::stable_sort(g_fixupDeltas.begin(), g_fixupDeltas.end(), byX);

            if (!g_fixups.empty())
                std::printf("fixups: %zu transition overrides loaded\n",
                            g_fixups.size());
        }
        if (!std::strcmp(argv[i], "--dynhazpad")) g_dynHazPad = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--dynseamgap")) g_dynSeamGap = std::atoi(argv[i + 1]);

        if (!std::strcmp(argv[i], "--histstat")) {
            g_histStatOn = true;
            g_histStatPath = argv[i + 1];
        }
        if (!std::strcmp(argv[i], "--maxplayy")) g_maxPlayY = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--shadowareay")) g_shadowAreaYUid = !std::strcmp(argv[i + 1], "auto") ? -2 : std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--shiftdbg")) g_shiftDbgUid = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--deadband")) {
            double a0 = 0, a1 = 0, b0 = -1e18, b1 = 1e18; int md = -1;
            const int n = std::sscanf(argv[i + 1], "%lf,%lf,%d,%lf,%lf",
                                      &a0, &a1, &md, &b0, &b1);
            if (n >= 2 && a1 > a0)
                g_deadBands.push_back({a0, a1, n >= 3 ? md : -1,
                                       n >= 4 ? b0 : -1e18,
                                       n >= 5 ? b1 : 1e18});
        }
        if (!std::strcmp(argv[i], "--cubeyq")) g_cubeYq = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--cubevq")) g_cubeVq = std::atof(argv[i + 1]);
        if (!std::strcmp(argv[i], "--start")) {

            double a[33] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                            0, -1, 0, 0, 0, 0, 0, 0, -1, -1, -1, -1, 0, -9999, 0, 0};

            std::sscanf(argv[i + 1],
                        "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,"
                        "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,"
                        "%lf,%lf,%lf,%lf,%lf,%lf,%lf",
                        &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7],
                        &a[8], &a[9], &a[10], &a[11], &a[12], &a[13], &a[14],
                        &a[15], &a[16], &a[17], &a[18], &a[19], &a[20], &a[21],
                        &a[22], &a[23], &a[24], &a[25], &a[26], &a[27], &a[28],
                        &a[29], &a[30], &a[31], &a[32]);
            const uint8_t startRev = (uint8_t)((int)a[21] & 1);
            startFrame = (int)a[20] & 3;
            startSnapUid = (long long)a[18];
            startSnapDist = a[19];
            g_startSpeedMul = a[14];
            t0 = (long long)a[0];
            x0 = a[1];
            x0World = a[1];
            init = State{(float)a[2], (float)a[3], (uint8_t)a[4], (uint8_t)a[6],
                         (uint8_t)a[5], (uint8_t)a[7]};
            init.mini = (uint8_t)a[8];

            init.flipT = (a[27] < 0.0)
                             ? (uint8_t)kFlipGraceTicks
                             : (uint8_t)std::min<int>(kFlipGraceTicks,
                                                      (int)a[27]);

            init.armT = (a[28] < 0.0)
                            ? (uint8_t)kArmTicks
                            : (uint8_t)std::min<int>(kArmTicks, (int)a[28]);

            init.rev = startRev;

            init.boost = ((int)a[24] != 0) ? 1 : 0;
            if (((int)a[20] & 3) != 0) {
                const int sf = (int)a[20] & 3;
                double u, v;
                toFrame(sf, x0, a[2], u, v);
                x0 = u;
                init.y = (float)v;

                init.vy = (float)(a[3] * ((sf & 2) ? -1.0 : 1.0));
                init.frame = (uint8_t)sf;

                for (RotTrig& r : g_rotTrig)
                    if (r.frame == sf) r.firedT = (int)t0;
            }
            init.rHover = (uint8_t)a[15];

            init.dashing = (uint8_t)a[16];

            init.dashSlope = dashSlopeClamped((float)a[17], (int)init.frame);

            if (a[15] > 0 || a[16] > 0 || !((int)a[4] == 1 || (int)a[4] == 3)) init.action = (uint8_t)a[6];
            g_startHoldField = (int)a[6];

            init.rot = (float)a[22];
            init.rotNeg = (uint8_t)(a[23] != 0.0 ? 1 : 0);

            if ((int)a[4] == 2) init.rotStep = (float)std::fabs(a[29]);

            if ((int)a[4] == 0 && (int)a[5] == 0
                && std::fabs(std::fabs(a[29]) - (a[8] != 0.0 ? 1.125 : 0.8653846)) < 2e-3)
                init.rotBoost = 1;

            if ((int)a[4] == 0 && (int)a[5] == 0 && !init.rotBoost) {
                const double r = std::fabs(a[29]) / (a[8] != 0.0 ? 2.25 : 1.7307692);
                if (r >= 0.09 && r <= 4.0) init.rotGm = (float)r;
            }

            init.hitG = (uint8_t)(a[5] != 0.0 ? 1 : 0);
            init.dual = (uint8_t)a[9];
            if (init.dual) {
                init.y2 = (float)a[10];
                init.vy2 = (float)a[11];
                init.flip2 = (uint8_t)a[12];
                init.grounded2 = (uint8_t)a[13];
                init.hitG2 = init.grounded2 ? 1 : 0;

                init.mode2 = (a[25] >= 0.0) ? (uint8_t)a[25] : init.mode;
                init.mini2 = (a[26] >= 0.0) ? (uint8_t)(a[26] != 0.0)
                                            : init.mini;

                {
                    const bool told = a[30] > -9998.0;
                    init.rot2 = told ? (float)a[30] : init.rot;
                    init.rotNeg2 = told ? (uint8_t)(a[31] != 0.0 ? 1 : 0) : init.rotNeg;
                    init.rotStep2 = (init.mode2 == 2)
                                        ? (told ? (float)std::fabs(a[32]) : init.rotStep) : 0.f;
                }
            }
        }
    }

    double dx2Start = (init.dual && init.frame == 0) ? g_startP2dx : 0.0;
    if (g_swapBodies && replayPath.empty() && init.dual && init.frame == 0) {
        x0 += dx2Start;
        x0World += dx2Start;
        dx2Start = -dx2Start;
    }
    init.xAbs = (float)x0;

    if (init.dual && init.frame == 0) init.dx2 = (float)dx2Start;
    if (init.dual && init.frame == 0) init.rev2 = g_startP2Left != 0 ? 1 : 0;
    if (init.dual && g_startRHover2 > 0) init.rHover2 = (uint8_t)std::min(g_startRHover2, 255);

    long long horizon = 0;
    long long planCut = 0;
    for (int i = 2; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--horizon")) horizon = std::atoll(argv[i + 1]);

    prepMark(0);

    const unsigned long long groupsGenBefore = g_groupLayersGen;
    memStageMark("call start");
    const GroupTimeline& gt = groupLayersFor(groupsPaths);
    memStageMark("groups done");
    g_trigLive.recheckGroups();

    if (g_groupLayersGen != groupsGenBefore) {
        dropHeld(g_ladderLevel);
        dropHeld(g_replayLevel);
        memStageMark("stale level caches dropped");
    }

    constexpr size_t kLevelCacheMaxRows = 40000000;
    size_t groupRows = 0;
    for (const auto& kv : gt) groupRows += kv.second.size();
    const bool cacheLevels = groupRows <= kLevelCacheMaxRows;
    prepMark(1);
    if (!trigPath.empty() && !grpPath.empty()) {

        g_touchRetimeFrom = t0;

        if (g_coinRoute) {
            g_coinUids = coinUids(argv[1]);
            std::printf("coins: %zu coin uids for the trigger window\n",
                        g_coinUids.size());
        }
        loadStartCounts(trigPath, grpPath);
        if (gatesModelled() && !itemPath.empty()) {
            loadCollectibles(itemPath);
            if (!g_collect.empty())
                lprintf("items: %zu pickups\n", g_collect.size());

            lprintf("items: %zu item givers\n", g_itemGiver.size());
        }

        std::unordered_map<int, int> objTypesOwn;
        const std::unordered_map<int, int>* objTypesP = &objTypesOwn;
        if (!g_levelCsv.empty()) {
            LevelTextCache& lc = levelTextFor(g_levelCsv);
            if (!lc.haveTypes) {
                std::istringstream cs(g_levelCsv);
                lc.types = loadObjTypesFrom(cs, &lc.rotSpawn);
                lc.haveTypes = true;
            }
            objTypesP = &lc.types;
            g_rotSpawnPre = lc.rotSpawn;
        } else {
            g_rotSpawnPre.clear();
            objTypesOwn = loadObjTypes(argv[1], &g_rotSpawnPre);
        }
        const std::unordered_map<int, int>& objTypes = *objTypesP;

        g_touchQuietAreas = areasPath;
        if (g_touchQuietAreas.empty()) {
            const std::string dump = argv[1];
            const size_t sl = dump.find_last_of("/\\");
            g_touchQuietAreas = (sl == std::string::npos ? std::string(".") : dump.substr(0, sl)) + "/areas.txt";
        }
        bool winTouch = false;

        const bool rotWin = startFrame != 0 && x0World > -1e17;
        const double xGate = rotWin ? x0World : x0;
        if (!winTouch && xGate > -1e17) {

            const std::vector<TouchTrig> plain =
                loadTouchTriggers(trigPath, grpPath, -1e18,
                                  &objTypes);

            double lastBox = -1e18;
            for (const TouchTrig& e : plain)
                if (e.count < 0 && !e.tap) lastBox = std::max(lastBox, e.cx);
            if ((int)plain.size() >= kTouchBits && !plain.empty()
                && lastBox < xGate - 200.0) {
                winTouch = true;

                lprintf("triggers: the plain %d all lie behind the anchor "
                            "(last %.0f < %.0f) - windowing from the anchor\n",
                            (int)plain.size(), lastBox, xGate);

            } else if (g_trigDroppedAhead > 0) {

                const double dxReach = std::max((double)kDxF, g_startSpeedMul > 0.0
                                                ? (double)dxForSpeedMul(g_startSpeedMul) : 0.0);
                const double reach = (double)(horizon > 0 ? horizon : 3000) * dxReach;
                if (g_trigFirstAheadX < xGate + reach) {
                    winTouch = true;
                    lprintf("triggers: the plain %d drop a box ahead at x=%.0f within "
                                "the anchor's reach (%.0f + %.0f) - windowing from the "
                                "anchor\n", (int)plain.size(), g_trigFirstAheadX, xGate,
                                reach);
                }
            }
        }

        std::unordered_map<int, std::pair<double, double>> objPosOwn;
        const std::unordered_map<int, std::pair<double, double>>* objPosP = &objPosOwn;
        if (!g_levelCsv.empty()) {
            LevelTextCache& lc = levelTextFor(g_levelCsv);
            if (!lc.havePos) {
                std::istringstream cs(g_levelCsv);
                lc.pos = loadObjPos(cs);
                lc.havePos = true;
            }
            objPosP = &lc.pos;
        } else {
            std::ifstream fs(argv[1]);
            if (fs) objPosOwn = loadObjPos(fs);
        }
        const std::unordered_map<int, std::pair<double, double>>& objPos = *objPosP;
        prepMark(5);
        std::printf("movetarget: %zu object positions from %s\n", objPos.size(),
                    g_levelCsv.empty() ? "the dump" : "the in-process level table");
        if (rotWin && winTouch) g_trigWinNear = x0World;

        {
            if (!g_levelCsv.empty()) {
                LevelTextCache& lc = levelTextFor(g_levelCsv);
                if (!lc.haveSpawnX) {
                    std::istringstream cs(g_levelCsv);
                    lc.spawnX = loadObjSpawnX(cs);
                    lc.haveSpawnX = true;
                }
                g_spawnableX = lc.spawnX;
            } else {
                std::ifstream fs(argv[1]);
                if (fs) g_spawnableX = loadObjSpawnX(fs);
            }
            lprintf("spawnlag: %zu spawn-triggered objects\n", g_spawnableX.size());
        }
        g_touch = loadTouchTriggers(trigPath, grpPath, winTouch ? x0 : -1e18,
                                    &objTypes,
                                    &objPos);
        g_rotTouchBoxes.clear();
        if (g_touchRotGp) {
            std::vector<RotTouchBox> rb;
            if (!g_levelCsv.empty()) { std::istringstream cs(g_levelCsv); rb = loadRotTouchBoxes(cs); }
            else { std::ifstream fs(argv[1]); if (fs) rb = loadRotTouchBoxes(fs); }
            size_t behind = 0;
            for (const RotTouchBox& r : rb) {
                if (x0 > 0.0 && r.cx < x0 - 100.0) { ++behind; continue; }
                g_rotTouchBoxes.push_back(r);
            }
            std::stable_sort(g_rotTouchBoxes.begin(), g_rotTouchBoxes.end(), [](const RotTouchBox& p, const RotTouchBox& q) { return p.cx < q.cx; });
            size_t leftOut = 0;
            if (g_rotTouchBoxes.size() > 32) { leftOut = g_rotTouchBoxes.size() - 32; g_rotTouchBoxes.resize(32); }
            lprintf("touchrotgp: %zu touch Rotate Gameplay box(es) in the rot latch (State::trig bits %d..%d; %zu behind the anchor, %zu past the 32 the spare half holds); the window g_touch has %zu boxes of %d\n", g_rotTouchBoxes.size(), (int)kTouchBits, (int)kTouchBits + (int)g_rotTouchBoxes.size() - 1, behind, leftOut, g_touch.size(), (int)kTouchBits);
        }
        if (std::getenv("TSEV_BOXES"))
            for (size_t b = 0; b < g_touch.size(); ++b) std::printf("touchbox %zu uid %d cx %.1f cy %.1f hw %.1f hh %.1f\n", b, g_touch[b].uid, g_touch[b].cx, g_touch[b].cy, g_touch[b].hw, g_touch[b].hh);
        for (size_t b = 0; b < g_touch.size(); ++b) {
            int n = 0, lo = 1 << 30, hi = 0;
            for (const TrigCtl& c : g_touch[b].ctl)
                if (c.spawnLag > 0) {
                    ++n;
                    lo = std::min(lo, c.spawnLag);
                    hi = std::max(hi, c.spawnLag);
                }
            if (n > 0)
                lprintf("spawnlag: box %zu uid %d (x=%.0f) delays %d of %zu objects "
                            "by %d..%d ticks\n", b, g_touch[b].uid, g_touch[b].cx, n,
                            g_touch[b].ctl.size(), lo, hi);
        }
        g_trigWinNear = -1e18;

        g_outcome.trigWinTouch = g_touch.empty() ? -1 : (winTouch ? 1 : 0);
        g_outcome.trigTotal = (long long)g_trigTotal;
        g_outcome.trigRelevantN = (long long)g_trigRelevantN;
        g_outcome.trigKept = (long long)g_trigKept;
        g_outcome.trigDroppedRelevant = (long long)g_trigDroppedRelevant;
        g_outcome.trigDroppedBehind = (long long)g_trigDroppedBehind;
        g_outcome.trigDroppedAhead = (long long)g_trigDroppedAhead;
        g_outcome.trigMaxKeptX = g_trigMaxKeptX;

        {
            unsigned long long h = 1469598103934665603ull;
            for (const TouchTrig& t : g_touch) {
                unsigned long long u = (unsigned long long)(unsigned)t.uid;
                for (int k = 0; k < 8; ++k) {
                    h ^= (u >> (k * 8)) & 0xffull;
                    h *= 1099511628211ull;
                }
            }
            g_outcome.trigMapSig = g_touch.empty() ? 0ull : h;
        }
        buildTouchMoveTicks();

        g_pressWin.clear();
        g_actMask = TouchMask{};
        g_touchOffMask = TouchMask{};
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            if (g_touch[b].press)
                g_pressWin.push_back({g_touch[b].cx - g_touch[b].hw - 35.0,
                                      g_touch[b].cx + g_touch[b].hw + 15.0, (int)b});
            if (g_touch[b].activator) g_actMask |= touchBit((int)b);
            if (g_touch[b].offSwitch && !g_touch[b].offUids.empty()) g_touchOffMask |= touchBit((int)b);
        }
        g_chanSwitch.clear();
        readChanSwitchers(rotQPath.empty() ? rotQPathBeside(argv[1]) : rotQPath);
        g_rotQUidSet.clear();
        if (g_rotQToggle) {
            std::ifstream rqf(rotQPath.empty() ? rotQPathBeside(argv[1]) : rotQPath);
            std::string rql;
            std::getline(rqf, rql);
            while (std::getline(rqf, rql)) {
                const size_t c1 = rql.find(',');
                if (c1 == std::string::npos) continue;
                g_rotQUidSet.insert(std::atoi(rql.c_str()));
            }
            for (const GravTrig& gt : g_gravTrigs) g_rotQUidSet.insert(gt.uid);
        }
        g_autoTrig = loadAutoTriggers(trigPath, grpPath);
        g_supplyMoverUids.clear();
        g_collChainUids.clear();
        if (g_recCollChain) {
            g_collChainUids = loadCollisionChainMovers(trigPath, grpPath);
            std::printf("reccollchain: %zu object(s) a Collision trigger's chain moves are read from their recording rows (--reccollchain)\n", g_collChainUids.size());
        }
        gdev::g_supplyEventUids.clear();
        g_supplyOnHook = g_trigLive.supplyAll ? &supplyOnHookFn : nullptr;
        g_supplyOnSyncHook = g_trigLive.supplyAll ? &supplyOnSync : nullptr;
        g_supplyCoversHook = &supplyCoversFn;
        if (g_trigLive.supplyAll) {
            g_supplyMoverUids = loadSpawnReachedMovers(trigPath, grpPath);
            std::printf("trigsupply: %zu object(s) a Spawn's chain moves can be taken in as movers (--trigsupply-all; those with no recording and no other controller)\n", g_supplyMoverUids.size());
            if (g_supplyRings) {
                const std::unordered_set<int> rg = loadMovedRings(trigPath, grpPath);
                g_supplyMoverUids.insert(rg.begin(), rg.end());
                std::printf("trigsupply: %zu toggle ring(s) a Move / Rotate moves are movers (--supplyrings)\n", rg.size());
            }
            if (!g_trigDroppedOrbObjs.empty()) {
                for (const int u : g_trigDroppedOrbObjs) { g_supplyMoverUids.insert(u); gdev::g_supplyEventUids.insert(u); }
                std::printf("trigsupply: %zu object(s) a Toggle Orb past the touch-box window switches take the shadow's on / off (those with no recording)\n", g_trigDroppedOrbObjs.size());
            }
            if (g_trigLive.supplyArea) {
                const std::unordered_set<int> ar = loadAreaTargetMovers(trigPath, grpPath);
                g_supplyMoverUids.insert(ar.begin(), ar.end());
                std::printf("trigsupply: %zu object(s) an Area Move / Scale acts on can be taken in as movers (--trigsupplyarea), %zu in all\n", ar.size(), g_supplyMoverUids.size());
            }
        }

        g_autoStopBy.assign(g_autoTrig.size(), {});
        {
            std::unordered_map<int, int> autoIdx;
            for (size_t a = 0; a < g_autoTrig.size(); ++a)
                if (g_autoTrig[a].stopMoves.empty()) autoIdx[g_autoTrig[a].uid] = (int)a;
            for (size_t s = 0; s < g_autoTrig.size(); ++s)
                for (const int mu : g_autoTrig[s].stopMoves) {
                    const auto f = autoIdx.find(mu);
                    if (f != autoIdx.end()) g_autoStopBy[(size_t)f->second].push_back((int)s);
                }
        }

        g_autoDisarm.assign(g_autoTrig.size(), {});
        {
            std::unordered_map<int, std::vector<int>> autoIdx;
            for (size_t a = 0; a < g_autoTrig.size(); ++a) autoIdx[g_autoTrig[a].uid].push_back((int)a);
            size_t nTied = 0;
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
                for (const TouchTrig::TogEv& e : g_touch[b].trigTog) {
                    const auto f = autoIdx.find(e.uid);
                    if (f == autoIdx.end()) continue;
                    for (const int a : f->second) {
                        g_autoDisarm[(size_t)a].push_back({(int)b, e.on, e.delay});
                        ++nTied;
                        std::printf("tapdisarm: box %zu (uid %d) switches %s the x-crossing trigger uid %d "
                                    "(x=%.0f) +%.0f\n", b, g_touch[b].uid, e.on ? "on" : "off", e.uid,
                                    g_autoTrig[(size_t)a].cx, e.delay);
                    }
                }
            std::printf("tapdisarm: %zu switch(es) of x-crossing triggers by boxes\n", nTied);
        }

        if (g_touchOwnOff) {
            std::unordered_map<int, int> autoIdx;
            for (size_t a = 0; a < g_autoTrig.size(); ++a) autoIdx[g_autoTrig[a].uid] = (int)a;
            for (TouchTrig& tb : g_touch) {
                if (tb.ownTog.empty()) continue;
                bool all = true;
                for (TouchTrig::OwnTog& e : tb.ownTog) {
                    const auto f = autoIdx.find(e.uid);
                    e.autoIdx = f == autoIdx.end() ? -1 : f->second;
                    if (e.autoIdx < 0) all = false;
                }
                std::printf("touchoff: box uid %d at (%.0f,%.0f) -", tb.uid, tb.cx, tb.cy);
                for (const TouchTrig::OwnTog& e : tb.ownTog)
                    std::printf(" %s at x=%.0f (Toggle uid %d)", e.on ? "on" : "off", e.cx, e.uid);
                std::printf("%s\n", all ? "" : " - a Toggle has no crossing tick, left as it was");
                if (!all) tb.ownTog.clear();
            }
        }

        if (g_touchReArm && g_touchOwnOff) {
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
                for (const int ru : g_touch[b].reArmUids)
                    for (TouchTrig& tb : g_touch)
                        if (tb.uid == ru && !tb.ownTog.empty()) {
                            tb.ringArm.push_back((int)b);
                            std::printf("touchrearm: ring box %zu (uid %d) switches the touch box uid %d back on\n",
                                        b, g_touch[b].uid, tb.uid);
                        }
        }
    }
    prepMark(2);
    if (!obbPath.empty()) g_obb = loadObb(obbPath);

    if (setPath.empty()) setPath = settingsPathBeside(argv[1]);
    if (!setPath.empty() && loadLevelSettings(setPath) && g_fixRadiusCollision)
        std::printf("levelsettings: fixRadiusCollision=1 - circular hazards "
                    "use centre distance (branch A) in this level\n");

    if (endPortalArg > 0.0) g_endPortalX = endPortalArg;

    Level L;
    {
        std::vector<std::string> la;
        if (g_ladder) la = ladderArgs(argc, argv);
        bool isReplay = false;
        for (int i = 2; i < argc && !isReplay; ++i) isReplay = !std::strcmp(argv[i], "--replay");
        isReplay = isReplay && !g_ladder;
        if (!isReplay) g_replayLevel = ReplayLevelCache{};
        std::vector<std::string> ra;
        std::vector<std::pair<std::string, std::string>> rf;
        bool replayKeyed = false;
        if (isReplay) {
            replayKeyed = true;
            for (int i = 0; i < argc; ++i) {
                const bool fixVal = i > 0 && !std::strcmp(argv[i - 1], "--fixups");
                ra.push_back(fixVal ? std::string() : std::string(argv[i]));
                if (fixVal || i < 2) continue;
                const std::string a = argv[i];
                if (a.empty() || a[0] == '-') continue;
                if (std::find(groupsPaths.begin(), groupsPaths.end(), a) != groupsPaths.end())
                    continue;

                if (g_bootAuto && std::find(g_groupAutoPaths.begin(), g_groupAutoPaths.end(), a) != g_groupAutoPaths.end())
                    continue;

                std::string bytes;
                if (readFileBytes(a, bytes)) rf.emplace_back(a, std::move(bytes));
            }
        }

        g_ctrlTrigFrom = g_recProvGiven ? (long long)g_recProvReach
                                        : (g_ctrlWin.empty() ? -1LL : std::numeric_limits<long long>::max());
        if (g_ladder && g_ladderLevelCache && g_ladderLevel.ladder == g_ladder
            && g_ladderLevel.groupsGen == g_groupLayersGen && g_ladderLevel.args == la) {
            L = g_ladderLevel.level;
            g_ladderLevel.writes.put();
            lputs(g_ladderLevel.printed.data(), g_ladderLevel.printed.size());
            if (g_levelCacheCheck) {
                const uint64_t hc = levelHashOf(g_ladderLevel.level), hl = levelHashOf(L);
                std::printf("levelcachecheck: ladder %s (stored %016llx cached %016llx copy %016llx)\n",
                            (hc == g_ladderLevel.hash && hl == g_ladderLevel.hash) ? "reuse ok" : "MISMATCH",
                            (unsigned long long)g_ladderLevel.hash, (unsigned long long)hc, (unsigned long long)hl);
                lcCheckProfile("ladder", g_ladderLevel.profile);
            }
        } else if (replayKeyed && g_replayLevel.valid && g_replayLevel.args == ra
                   && g_replayLevel.groupsGen == g_groupLayersGen && g_replayLevel.csv == g_levelCsv
                   && g_replayLevel.files == rf) {
            L = g_replayLevel.level;
            g_replayLevel.writes.put();
            lputs(g_replayLevel.printed.data(), g_replayLevel.printed.size());
            if (g_levelCacheCheck) {
                const uint64_t hc = levelHashOf(g_replayLevel.level), hl = levelHashOf(L);
                std::printf("levelcachecheck: %s (stored %016llx cached %016llx copy %016llx)\n",
                            (hc == g_replayLevel.hash && hl == g_replayLevel.hash) ? "reuse ok" : "MISMATCH",
                            (unsigned long long)g_replayLevel.hash, (unsigned long long)hc,
                            (unsigned long long)hl);
                lcCheckProfile("replay", g_replayLevel.profile);
            }
        } else {
            std::string printed;

            const CsvRows* rowsP = nullptr;
            if (g_csvRows && !g_levelCsv.empty() && !g_glitchDeco) {
                LevelTextCache& lc = levelTextFor(g_levelCsv);
                if (!lc.haveRows) {
                    lc.rows = buildCsvRows(g_levelCsv);
                    lc.haveRows = true;
                }
                rowsP = &lc.rows;
            }
            if (g_ladder || replayKeyed) g_loadPrinted = &printed;

            if (g_csvRowsCheck && rowsP) {
                const CsvRows fresh = buildCsvRows(g_levelCsv);
                bool same = fresh.noDrop == rowsP->noDrop && fresh.maxUid == rowsP->maxUid
                            && fresh.filtered == rowsP->filtered && fresh.places.size() == rowsP->places.size();
                for (size_t i = 0; same && i < fresh.places.size(); ++i)
                    same = fresh.places[i].uid == rowsP->places[i].uid && fresh.places[i].cx == rowsP->places[i].cx
                           && fresh.places[i].cy == rowsP->places[i].cy;
                std::printf("csvrowscheck: %s (%zu places, max uid %d, %s)\n", same ? "same" : "MISMATCH",
                            rowsP->places.size(), rowsP->maxUid, rowsP->noDrop ? "nothing dropped" : "rows dropped");
            }

            g_uiUids.clear();
            g_uiDropped = 0;
            if (g_uiObjects && !trigPath.empty() && !grpPath.empty()) {
                const auto* rowsU = trigRowsCached(trigPath);
                const auto* memU = groupMembersCached(grpPath);
                size_t nTrig = 0;
                if (rowsU && memU)
                    for (const auto& kv : *rowsU) {
                        if (kv.second.id != 3613 || kv.second.target <= 0) continue;
                        ++nTrig;
                        const auto gi = memU->find(kv.second.target);
                        if (gi != memU->end()) g_uiUids.insert(gi->second.begin(), gi->second.end());
                    }
                std::printf("uiobjects: %zu UI trigger(s), %zu object(s) of their groups are no part of the collision\n", nTrig, g_uiUids.size());
            }
            L = loadLevel(argv[1], groupsPaths.empty() ? nullptr : &gt,
                          g_touch.empty() ? nullptr : &g_touch,
                          g_autoTrig.empty() ? nullptr : &g_autoTrig, rowsP);
            if (g_uiObjects) std::printf("uiobjects: %lld row(s) of the level left out\n", g_uiDropped);            g_loadPrinted = nullptr;
            memStageMark("level loaded");
            if (g_bootAuto) {
                size_t nb = 0;
                for (const uint8_t b : L.dyn.bootRows) nb += b;
                std::printf("bootauto: %zu object(s) read from the left-out recording\n", nb);
            }
            if (!cacheLevels && (replayKeyed || g_ladder))
                std::printf("levelcache: not kept (%zu recording rows)\n", groupRows);
            if (replayKeyed && cacheLevels) {
                g_replayLevel = ReplayLevelCache{};
                g_replayLevel.valid = true;
                g_replayLevel.args = std::move(ra);
                g_replayLevel.groupsGen = g_groupLayersGen;
                g_replayLevel.csv = g_levelCsv;
                g_replayLevel.files = std::move(rf);
                g_replayLevel.level = L;
                g_replayLevel.writes.take();
                g_replayLevel.printed = printed;
                if (g_levelCacheCheck) { g_replayLevel.hash = levelHashOf(g_replayLevel.level); g_replayLevel.profile = levelCacheProfile(); }
            }
            if (g_ladder && cacheLevels && g_ladderLevelCache) {
                g_ladderLevel.ladder = g_ladder;
                g_ladderLevel.args = std::move(la);
                g_ladderLevel.groupsGen = g_groupLayersGen;
                g_ladderLevel.level = L;
                g_ladderLevel.writes.take();
                g_ladderLevel.printed = std::move(printed);
                if (g_levelCacheCheck) { g_ladderLevel.hash = levelHashOf(g_ladderLevel.level); g_ladderLevel.profile = levelCacheProfile(); }
            }
            memStageMark("level cached");
        }
    }
    prepMark(3);

    if (!g_xTrack.empty() && g_xTrackW.empty() && g_zoomCrossN == g_zoomTrigs.size()) {
        for (size_t k = 0; k < g_zoomTrigs.size(); ++k) {
            if (g_zoomCrossT[k].load(std::memory_order_relaxed) != kZoomCrossUnknown) continue;
            for (const auto& row : g_xTrack) {
                if ((long long)row.first > t0) break;
                if (row.second >= g_zoomTrigs[k].cx) { g_zoomCrossT[k].store((long long)row.first, std::memory_order_relaxed); break; }
            }
        }
    }

    g_dynKillUids.clear();
    g_fixKillStale = 0;
    if (g_fixKillWorld)
        for (const Obj& o : L.dyn.objs) g_dynKillUids.insert(o.uid);

    auto spawnFireX = [&](double rootX, double delayS) {
        if (delayS <= 0.0) return rootX;
        double dxR = kDxF;
        for (const Obj& o : L.speeds) {
            if (o.cx - o.hw - kCubeHalf > rootX) break;
            dxR = dxForSpeedId(o.id);
        }
        const double lag = std::max(0.0, std::ceil(delayS * kTicksPerSecond - 1e-9) - 1.0);
        const double fx = rootX + lag * dxR;
        auto inside = [&](double x) { return x > rootX && x <= fx; };
        for (const Obj& o : L.speeds)
            if (inside(o.cx - o.hw - kCubeHalf)) return std::nan("");
        for (const TimeWarp& w : g_timeWarps)
            if (inside(w.cx)) return std::nan("");
        for (const TpTrig& t : g_tpTrigs)
            if (inside(t.cx) && !t.ignX) return std::nan("");
        for (const Obj& p : L.portals)
            if (p.type == 28 && (p.tpKeep & 4) && inside(p.cx)) return std::nan("");
        return fx;
    };

    if (!g_gravSpawned.empty() && !trigPath.empty()
        && !grpPath.empty()) {
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        int added = 0;
        if (rows && mem) {
            std::unordered_map<int, double> want;
            for (const GravSpawned& p : g_gravSpawned) want.emplace(p.uid, p.cx);
            for (const SpawnFire& f : spawnFiresOf(want, *rows, *mem))
                for (const GravSpawned& p : g_gravSpawned) {
                    if (p.uid != f.uid) continue;
                    const double fx = spawnFireX(f.rootX, f.delayS);
                    if (std::isnan(fx)) {
                        std::printf("gravspawn: uid %d (root uid %d at x=%.0f, delay %.3fs) is delayed across a "
                                    "speed change, a warp or a teleport - NOT modelled\n", p.uid, f.rootUid,
                                    f.rootX, f.delayS);
                        continue;
                    }
                    g_gravTrigs.push_back({fx, p.mod, p.uid});
                    ++added;
                    std::printf("gravspawn: uid %d gravity x%.3f at x=%.0f (root uid %d at x=%.0f, delay %.3fs)\n",
                                p.uid, p.mod, fx, f.rootUid, f.rootX, f.delayS);
                }
        }
        if (added)
            std::stable_sort(g_gravTrigs.begin(), g_gravTrigs.end(),
                             [](const GravTrig& a, const GravTrig& b) { return a.cx < b.cx; });
    } else if (!g_gravSpawned.empty() && !trigPath.empty() && !grpPath.empty()) {
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        int added = 0;
        if (rows && mem) {
            std::vector<const TrigRow*> spawns;
            for (const auto& kv : *rows)
                if (kv.second.id == 1268 && !kv.second.touch && !kv.second.spawn && kv.second.target != 0
                    && kv.second.sdelay == 0.0)
                    spawns.push_back(&kv.second);
            std::sort(spawns.begin(), spawns.end(),
                      [](const TrigRow* a, const TrigRow* b) { return a->uid < b->uid; });
            for (const GravSpawned& p : g_gravSpawned)
                for (const TrigRow* S : spawns) {
                    const auto gi = mem->find(S->target);
                    if (gi == mem->end()
                        || std::find(gi->second.begin(), gi->second.end(), p.uid) == gi->second.end())
                        continue;
                    g_gravTrigs.push_back({S->cx, p.mod, p.uid});
                    ++added;
                    std::printf("gravspawn: uid %d gravity x%.3f at x=%.0f (Spawn uid %d)\n", p.uid, p.mod,
                                S->cx, S->uid);
                }
        }
        if (added)
            std::stable_sort(g_gravTrigs.begin(), g_gravTrigs.end(),
                             [](const GravTrig& a, const GravTrig& b) { return a.cx < b.cx; });
    }

    if (g_teleportTrig && !g_tpTrigs.empty() && !trigPath.empty() && !grpPath.empty()) {
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        if (rows && mem) {
            std::vector<TpTrig> keep;
            for (const TpTrig& t : g_tpTrigs) {
                const auto r = rows->find(t.uid);
                bool off = false;
                if (r != rows->end()) {
                    bool spawnOn = false;
                    off = offAtCrossing(r->second, *rows, *mem, &spawnOn) && !spawnOn;
                    if (!off)
                        forTogglesHolding(t.uid, *rows, *mem, [&](const TrigRow& X) {
                            if (!X.spawn || X.togon != 0 || off) return;
                            for (const auto& kv : *rows) {
                                const TrigRow& S = kv.second;
                                if (S.target == 0 || S.cx > t.cx) continue;
                                const auto gi = mem->find(S.target);
                                if (gi != mem->end()
                                    && std::find(gi->second.begin(), gi->second.end(), X.uid) != gi->second.end()) {
                                    off = true;
                                    return;
                                }
                            }
                        });
                }
                if (off) {
                    std::printf("teleporttrig: uid %d at x=%.0f is in a group a Toggle switches off before it is "
                                "reached - NOT modelled (--tptrigoff, removed)\n", t.uid, t.cx);
                    continue;
                }
                keep.push_back(t);
            }
            g_tpTrigs.swap(keep);
        }
    }

    if (g_teleportTrig && !g_tpSpawned.empty() && !trigPath.empty() && !grpPath.empty()) {
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        int added = 0;
        if (rows && mem) {
            std::unordered_map<int, double> want;
            for (const TpTrig& t : g_tpSpawned) want.emplace(t.uid, t.cx);
            for (const SpawnFire& f : spawnFiresOf(want, *rows, *mem))
                for (const TpTrig& t : g_tpSpawned) {
                    if (t.uid != f.uid) continue;
                    const double fx = spawnFireX(f.rootX, f.delayS);
                    if (std::isnan(fx)) {
                        std::printf("teleporttrig: uid %d (root uid %d at x=%.0f, delay %.3fs) is delayed across a "
                                    "speed change, a warp or a teleport - NOT modelled\n", t.uid, f.rootUid,
                                    f.rootX, f.delayS);
                        continue;
                    }
                    const bool back = !t.ignX && t.tx < fx - 0.5 && !g_tpBack;
                    std::printf("teleporttrig: uid %d spawned at x=%.0f (root uid %d at x=%.0f, delay %.3fs) -> "
                                "(%.1f, %.1f)%s\n", t.uid, fx, f.rootUid, f.rootX, f.delayS, t.tx, t.ty,
                                back ? " moving x backwards - NOT modelled"
                                     : "");
                    if (back) continue;
                    TpTrig u = t;
                    u.cx = fx;
                    u.spawned = true;
                    g_tpTrigs.push_back(u);
                    ++added;
                }
        }
        if (added)
            std::stable_sort(g_tpTrigs.begin(), g_tpTrigs.end(),
                             [](const TpTrig& a, const TpTrig& b) { return a.cx < b.cx; });
    }

    const bool tpTouchChain = g_tpTouch && g_teleportTrig && !g_tpSpawned.empty();
    const bool gravTouchChain = g_gravTouch && !g_gravSpawned.empty();
    if ((tpTouchChain || gravTouchChain) && !trigPath.empty() && !grpPath.empty()) {
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        if (rows && mem && tpTouchChain) {
            std::unordered_map<int, double> want;
            for (const TpTrig& t : g_tpSpawned) want.emplace(t.uid, t.cx);
            for (const SpawnFire& f : spawnFiresOf(want, *rows, *mem, true))
                for (const TpTrig& t : g_tpSpawned) {
                    if (t.uid != f.uid) continue;
                    const bool back = !t.ignX && t.tx < f.rootX - f.rootHw - 0.5 && !g_tpBack;
                    std::printf("teleporttrig: uid %d spawned by the touch box uid %d at (%.0f,%.0f), delay %.3fs -> "
                                "(%.1f, %.1f)%s\n", t.uid, f.rootUid, f.rootX, f.rootY, f.delayS, t.tx, t.ty,
                                f.delayS > 0.0 ? " delayed - NOT modelled"
                                : back ? " moving x backwards - NOT modelled" : "");
                    if (g_touchRootTok && f.delayS > 0.0) gdev::g_rootTokWant.insert(f.rootUid);
                    if (g_timelineAlone && f.delayS > 0.0) gdev::g_timelineForPlayer = true;
                    if (f.delayS > 0.0 || back) continue;
                    TpTrig u = t;
                    u.cx = f.rootX;
                    g_tpTouchBoxes.push_back({f.rootX, f.rootY, f.rootHw, f.rootHh, u, f.rootUid});
                }
            std::stable_sort(g_tpTouchBoxes.begin(), g_tpTouchBoxes.end(),
                             [](const TpTouchBox& a, const TpTouchBox& b) { return a.cx < b.cx; });
            if (g_tpTouchBoxes.size() > 254) g_tpTouchBoxes.resize(254);
        }
        if (rows && mem && gravTouchChain) {
            std::unordered_map<int, double> want;
            for (const GravSpawned& p : g_gravSpawned) want.emplace(p.uid, p.cx);
            for (const SpawnFire& f : spawnFiresOf(want, *rows, *mem, true))
                for (const GravSpawned& p : g_gravSpawned) {
                    if (p.uid != f.uid) continue;
                    std::printf("gravtouch: uid %d gravity x%.3f spawned by the touch box uid %d at (%.0f,%.0f), "
                                "delay %.3fs%s\n", p.uid, p.mod, f.rootUid, f.rootX, f.rootY, f.delayS,
                                f.delayS > 0.0 ? " - NOT modelled" : "");
                    if (g_touchRootTok && f.delayS > 0.0) gdev::g_rootTokWant.insert(f.rootUid);
                    if (f.delayS > 0.0) continue;
                    g_gravTouchBoxes.push_back({f.rootX, f.rootY, f.rootHw, f.rootHh, p.mod, p.uid});
                }
            if (!gdev::g_rootTokWant.empty()) std::printf("touchroottok: %zu touch root(s) told to the trigger shadow when the body meets them\n", gdev::g_rootTokWant.size());

            for (const PressRing& r : g_pressRings) {
                const auto ri = rows->find(r.uid);
                if (ri == rows->end() || ri->second.id != 1594 || ri->second.sponly != 1 || ri->second.target == 0) continue;
                const auto gi = mem->find(ri->second.target);
                if (gi == mem->end()) continue;
                for (const GravSpawned& p : g_gravSpawned) {
                    if (std::find(gi->second.begin(), gi->second.end(), p.uid) == gi->second.end()) continue;
                    const auto ti = rows->find(p.uid);
                    const double delayS = ti == rows->end() ? 0.0 : ti->second.sdelay;
                    std::printf("gravorb: uid %d gravity x%.3f spawned by the ring uid %d at (%.0f,%.0f)%s\n", p.uid, p.mod, r.uid, r.cx, r.cy,
                                delayS > 0.0 ? " delayed - NOT modelled" : "");
                    if (delayS > 0.0) continue;
                    GravTouchBox b{r.cx, r.cy, r.hw, r.hh, p.mod, p.uid};
                    b.ringUid = r.uid;
                    g_gravTouchBoxes.push_back(b);
                }
            }
            std::stable_sort(g_gravTouchBoxes.begin(), g_gravTouchBoxes.end(),
                             [](const GravTouchBox& a, const GravTouchBox& b) { return a.cx < b.cx; });
            if (g_gravTouchBoxes.size() > 253) g_gravTouchBoxes.resize(253);
        }
    }

    g_eventFires.clear();
    gdcol::g_levelHasEventTrig = true;
    if (!trigPath.empty()) {
        if (const auto* evRows = trigRowsCached(trigPath)) {
            gdcol::g_levelHasEventTrig = false;
            for (const auto& kv : *evRows) if (kv.second.id == 3604) { gdcol::g_levelHasEventTrig = true; break; }
            gdev::evChainReset();
            gdev::rootTokMerge();

            const auto* evMem = grpPath.empty() ? nullptr : groupMembersCached(grpPath);

            bool evReverse = false;
            for (const auto& kv : *evRows) if (kv.second.id == 1917 || kv.second.id == 2900) { evReverse = true; break; }
            std::unordered_set<int> evTargeted;
            for (const auto& kv : *evRows) if (kv.second.target != 0) evTargeted.insert(kv.second.target);
            for (const auto& kv : *evRows)
                if (kv.second.id == 3604 && !kv.second.touch && kv.second.target != 0 && kv.second.evx1 == 0 && kv.second.evx2 == 0) {

                    bool other = kv.second.spawn != 0 || kv.second.chan != 0 || evReverse || evMem == nullptr;
                    if (!other) for (const auto& g : *evMem) { if (!evTargeted.count(g.first)) continue; for (const int u : g.second) if (u == kv.second.uid) { other = true; break; } if (other) break; }
                    const double from = other ? -std::numeric_limits<double>::infinity() : kv.second.cx;
                    for (const int e : kv.second.events) if (e >= 0 && e < 128) { gdev::g_evListened[e >> 6] |= 1ull << (e & 63); gdev::evFromLower(e, from); }
                }
        }
    }

    if ((!g_gravSpawned.empty() || !g_tpSpawned.empty()) && !trigPath.empty() && !grpPath.empty()) {
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        if (rows && mem) {
            std::vector<const TrigRow*> roots;
            for (const auto& kv : *rows)
                if (kv.second.id == 3604 && !kv.second.touch && !kv.second.spawn && kv.second.chan == 0
                    && kv.second.target != 0 && !kv.second.events.empty())
                    roots.push_back(&kv.second);
            std::sort(roots.begin(), roots.end(), [](const TrigRow* a, const TrigRow* b) { return a->uid < b->uid; });
            std::unordered_map<int, double> wantG, wantT;
            for (const GravSpawned& p : g_gravSpawned) wantG.emplace(p.uid, p.cx);
            for (const TpTrig& t : g_tpSpawned) wantT.emplace(t.uid, t.cx);
            for (const TrigRow* R : roots) {
                if (R->evx1 != 0 || R->evx2 != 0) {
                    std::printf("eventtrig: uid %d at x=%.0f filters on an extra ID (%d:%d) - NOT modelled\n", R->uid,
                                R->cx, R->evx1, R->evx2);
                    continue;
                }
                std::string evs;
                for (const int e : R->events) evs += (evs.empty() ? "" : ",") + std::to_string(e);
                if (!wantG.empty())
                    for (const SpawnFire& f : spawnFiresFromRoots({R}, wantG, *rows, *mem))
                        for (const GravSpawned& p : g_gravSpawned) {
                            if (p.uid != f.uid) continue;
                            std::printf("eventtrig: uid %d at x=%.0f on event(s) %s spawns gravity x%.3f (uid %d)%s\n",
                                        R->uid, R->cx, evs.c_str(), p.mod, p.uid,
                                        f.delayS > 0.0 ? " delayed - NOT modelled" : "");
                            if (f.delayS > 0.0 || g_gravTouchBoxes.size() >= 253) continue;
                            g_gravTouchBoxes.push_back({R->cx, -1e9, 0.0, 0.0, p.mod, -1});
                            g_eventFires.push_back({R->events, R->cx, 1, (int)g_gravTouchBoxes.size() - 1});
                        }
                if (g_teleportTrig && !wantT.empty())
                    for (const SpawnFire& f : spawnFiresFromRoots({R}, wantT, *rows, *mem))
                        for (const TpTrig& t : g_tpSpawned) {
                            if (t.uid != f.uid) continue;
                            std::printf("eventtrig: uid %d at x=%.0f on event(s) %s spawns the teleport uid %d -> "
                                        "(%.1f, %.1f)%s\n", R->uid, R->cx, evs.c_str(), t.uid, t.tx, t.ty,
                                        f.delayS > 0.0 ? " delayed - NOT modelled" : "");
                            if (f.delayS > 0.0 || g_tpTouchBoxes.size() >= 254) continue;
                            TpTrig u = t;
                            u.cx = R->cx;
                            g_tpTouchBoxes.push_back({R->cx, 0.0, 0.0, 0.0, u, R->uid, true});
                            g_eventFires.push_back({R->events, R->cx, 0, (int)g_tpTouchBoxes.size() - 1});
                        }
            }
        }
    }

    if (g_gravTouch && g_trigLive.on && !g_gravSpawned.empty())
        for (const GravSpawned& p : g_gravSpawned) {
            if (g_gravTouchBoxes.size() >= 253) break;
            bool placed = false;
            for (const GravTrig& gt : g_gravTrigs) placed = placed || gt.uid == p.uid;
            for (const GravTouchBox& b : g_gravTouchBoxes) placed = placed || b.uid == p.uid;
            if (placed) continue;
            g_gravTouchBoxes.push_back({p.cx, -1e9, 0.0, 0.0, p.mod, p.uid});
            std::printf("gravphantom: uid %d gravity x%.3f at x=%.0f has a box for the trigger shadow's fire only\n", p.uid, p.mod, p.cx);
            if (g_timelineAlone) gdev::g_timelineForPlayer = true;
        }

    g_tpBackHi.clear();
    g_tpBackObj.clear();
    if (g_tpBack) {
        int nBack = 0;

        for (TpTrig& t : g_tpTrigs)
            if (!t.ignX) {
                t.backIdx = tpBackIdx(t.cx);
                ++nBack;
            }
        for (TpTouchBox& b : g_tpTouchBoxes)
            if (!b.t.ignX && b.t.tx < b.cx - b.hw - 0.5) {
                b.t.backIdx = tpBackIdx(b.cx - b.hw);
                ++nBack;
            }
        for (const Obj& p : L.portals)
            if (p.type == 28 && (p.tpKeep & 8) && p.uid >= 0) {
                g_tpBackObj[p.uid] = tpBackIdx(p.cx - p.hw);
                ++nBack;
            }
        for (const Obj& o : L.orbs)
            if (o.type == 46 && !(o.tpKeep & 1) && (o.tpEx != 0.0 || o.tpEy != 0.0) && o.tpEx < o.cx - 0.5
                && o.uid >= 0) {
                g_tpBackObj[o.uid] = tpBackIdx(o.cx);
                ++nBack;
            }
        if (nBack)
            std::printf("tpback: %d teleport(s) move x back; the crossings read the farthest x reached\n", nBack);

        for (RevTrig& t : g_revTrigs) t.backIdx = tpBackIdx(t.cx);

        if (!std::isnan(g_startXhi) && g_startXhi > (init.frame == 0 ? x0 : x0World) + 0.5) {
            const int i = tpBackIdx(g_startXhi);
            if (i >= 0) init.tpBack = (uint8_t)(i + 1);
            std::printf("tpback: the anchor at x=%.1f has been as far as x=%.1f\n", x0, g_startXhi);
        }
    }

    if (g_startEdge >= 0) init.edgeAge = (uint8_t)std::min(254, g_startEdge);

    if (!std::isnan(g_startRevOff) && (true)) {
        init.revOff = (float)g_startRevOff;
        init.revCarry = (float)g_startRevCarry;
    }

    {
        g_gravAnchorChan = g_startRotChan;
        g_gravAnchorRev = init.rev ? 1 : 0;
        g_gravAnchorX = crossXOf(x0, g_tpBack ? init.tpBack : 0);
    }
    if (g_gravTouch && !std::isnan(g_startGmod) && init.frame == 0) {
        const double cross = gravModOfCh(crossXOf(x0, g_tpBack ? init.tpBack : 0), 0, !g_rotQ.empty() ? (int)g_startRotChan : -1, init.rev != 0, 0u);
        if (std::fabs(g_startGmod - cross) > 1e-6) {
            g_gravTouchBoxes.push_back({x0, -1e9, 0.0, 0.0, g_startGmod, -1});
            init.gravTouch = (uint8_t)g_gravTouchBoxes.size();
            std::printf("gravtouch: the anchor at x=%.1f starts at gravity x%.3f (the crossing triggers give x%.3f)\n",
                        x0, g_startGmod, cross);
        }
    }

    if (g_tpTouchObb) {
        size_t nTp = 0;
        for (TpTouchBox& b : g_tpTouchBoxes) {
            b.turned = false;
            if (b.event) continue;
            const auto it = g_obb.find(b.boxUid);
            if (it == g_obb.end()) continue;
            const double rotDeg = -std::atan2(it->second.s, it->second.c) * 180.0 / 3.14159265358979;

            const int irot = (int)(rotDeg + (rotDeg >= 0 ? 1e-4 : -1e-4));
            if (irot % 90 == 0) continue;
            b.turned = true;
            b.thw = it->second.hw;
            b.thh = it->second.hh;
            b.trot = rotDeg;
            ++nTp;
        }
        if (nTp) std::printf("tptouchobb: %zu touch teleport box(es) met by their turned box\n", nTp);
    }

    if (g_tpTouch && g_teleportTrig && init.frame == 0 && !init.dual && !init.rev && init.tpTouch == 0) {
        const double ph = (init.mode == 4 && init.mini) ? kWaveContactHalfMini : playerHalf(init.mode, init.mini != 0);
        for (size_t i = 0; i < g_tpTouchBoxes.size(); ++i) {
            const TpTouchBox& b = g_tpTouchBoxes[i];
            if (!b.event && tpTouchMeets(b, (double)init.xAbs, (double)init.y, ph)) {
                init.tpTouch = (uint8_t)(i + 1);
                std::printf("tptouchseed: the anchor at x=%.1f is inside the touch teleport box uid %d (spent)\n", x0, b.t.uid);
                break;
            }
        }
    }

    if (g_reverseTrig && !g_revTouchBoxes.empty() && init.frame == 0 && !init.dual) {
        const double ph = (init.mode == 4 && init.mini) ? kWaveContactHalfMini : playerHalf(init.mode, init.mini != 0);
        for (size_t i = 0; i < g_revTouchBoxes.size() && i < 16; ++i) {
            const RevTouchBox& b = g_revTouchBoxes[i];
            const bool inside = std::fabs((double)init.xAbs - b.cx) <= b.hw + ph && std::fabs((double)init.y - b.cy) <= b.hh + ph;
            const bool passed = init.rev ? (double)init.xAbs < b.cx - b.hw - ph : (double)init.xAbs > b.cx + b.hw + ph;
            if (inside || passed) {
                init.revFired |= (uint16_t)(1u << i);
                std::printf("reversetrig: the anchor at x=%.1f is %s the touch Reverse box uid %d (spent)\n", x0, inside ? "inside" : "past", b.uid);
            }
        }
    }

    if (!L.unsupported.empty()) {
        std::printf("unsupported: %s\n", L.unsupported.c_str());
        std::fprintf(stderr, "level unsupported: %s\n", L.unsupported.c_str());
        g_outcome.unsupported = L.unsupported;
        return 2;
    }
    g_baseLv = &L;
    ++g_levelGen;

    buildCamRows();
    g_areas.clear();
    L.dyn.areaOf.clear();
    L.dyn.areaArmed.clear();
    L.dyn.areaAdd.clear();

    if (areasPath.empty() && argc > 1) {
        std::string dir = argv[1];
        const size_t sl = dir.find_last_of("/\\");
        dir = sl == std::string::npos ? std::string(".") : dir.substr(0, sl);
        std::vector<std::string> cand{dir + "/areas.txt"};
        const size_t sl2 = dir.find_last_of("/\\");
        if (sl2 != std::string::npos && dir.substr(sl2 + 1) == "snaps") cand.push_back(dir.substr(0, sl2) + "/areas.txt");
        for (const std::string& c : cand)
            if (std::ifstream(c)) {
                areasPath = c;
                std::printf("areamove: no --areas, read %s\n", c.c_str());
                break;
            }
    }

    if (areasPath.empty() || grpPath.empty())
        std::printf("areamove: nothing taken - no %s\n", areasPath.empty() ? "--areas file (areas.txt)"
                                                                          : "--objgroups file");
    else if (!std::ifstream(areasPath))
        std::printf("areamove: nothing taken - cannot read %s\n", areasPath.c_str());
    if (!areasPath.empty() && !grpPath.empty() && !L.dyn.objs.empty()) {
        std::ifstream af(areasPath);
        std::string line;
        std::vector<std::string> head;
        size_t nRead = 0;
        if (af && std::getline(af, line)) {
            std::stringstream hs(line);
            for (std::string c; std::getline(hs, c, ',');) head.push_back(c);
        }
        auto col = [&](const std::vector<std::string>& f, const char* name, double dflt) {
            for (size_t k = 0; k < head.size() && k < f.size(); ++k)
                if (head[k] == name) return f[k].empty() ? dflt : std::atof(f[k].c_str());
            return dflt;
        };
        while (af && std::getline(af, line)) {
            std::vector<std::string> f;
            std::stringstream ls(line);
            for (std::string c; std::getline(ls, c, ',');) f.push_back(c);
            ++nRead;
            AreaAct a;
            a.uid = (int)col(f, "uid", -1);
            a.id = (int)col(f, "id", 0);
            a.cx = col(f, "cx", 0);
            a.target = (int)col(f, "target", 0);
            a.special = (int)col(f, "special", 0);
            a.dirType = (int)col(f, "dirType", 0);
            a.xy = col(f, "xy", 0) != 0;
            a.inbound = col(f, "inbound", 0) != 0;
            a.len = col(f, "len", 0);
            a.off = col(f, "off", 0);
            a.modFront = col(f, "modFront", 1);
            a.modBack = col(f, "modBack", 1);
            if (col(f, "twoDir", 0) != 0) a.modFront = -std::fabs(a.modFront);
            a.deadzone = col(f, "deadzone", 0);
            a.moveX = col(f, "moveX", 0);
            a.moveY = col(f, "moveY", 0);
            a.eInType = (int)col(f, "eInType", 0);
            a.eInRate = col(f, "eInRate", 2);
            a.eInBuf = (int)col(f, "eInBuf", -3);
            a.moveDist = col(f, "moveDist", 0);
            a.angle = col(f, "angle", 0);
            a.scaleX = col(f, "scaleX", 1);
            a.scaleY = col(f, "scaleY", 1);
            a.rot = col(f, "rot", 0);

            const bool modeXY = g_areaAdd && a.id == 3006 && a.xy, modeAD = g_areaAdd && a.id == 3006 && !a.xy;
            if (modeXY || modeAD) reachHit(reachc::areaadd);
            const bool varies = col(f, "lenV", 0) != 0 || col(f, "offV", 0) != 0 || col(f, "offYV", 0) != 0
                                || (!modeAD && (col(f, "moveXV", 0) != 0 || col(f, "moveYV", 0) != 0))
                                || (!modeXY && (col(f, "moveDistV", 0) != 0 || col(f, "angleV", 0) != 0))
                                || col(f, "scaleXV", 0) != 0 || col(f, "scaleYV", 0) != 0 || col(f, "rotV", 0) != 0;

            const bool outSame = col(f, "eOut", 0) == 0
                                 || (col(f, "eOutType", 0) == col(f, "eInType", 0)
                                     && col(f, "eOutRate", 2) == col(f, "eInRate", 2)
                                     && col(f, "eOutBuf", -3) == col(f, "eInBuf", -3));

            if (a.special <= -3 && a.special >= -11 && !g_camRows.empty()) {
                a.screen = true;
                a.fx = (a.special == -4 || a.special == -5 || a.special == -6) ? 0.0
                     : (a.special == -9 || a.special == -10 || a.special == -11) ? 1.0 : 0.5;
                a.special = -1;
            }
            const bool shape = (a.id == 3006 || a.id == 3007 || a.id == 3008) && a.special == -1 && a.dirType == 1
                               && !varies && col(f, "relative", 0) == 0 && outSame && a.len > 0;
            if (shape) g_areas.push_back(a);
        }
        const auto* members = groupMembersCached(grpPath);
        Dynamics& D = L.dyn;
        const size_t N = D.objs.size();
        D.areaOf.assign(N, {});
        D.areaArmed.assign(N, 0);
        D.areaBaseX.assign(N, 0.0);
        D.areaBaseY.assign(N, 0.0);
        D.areaBaseHa.assign(N, 0.0);
        D.areaBaseHb.assign(N, 0.0);
        D.areaBaseRot.assign(N, 0.0);
        std::unordered_map<int, size_t> dynIdx;
        for (size_t i = 0; i < N; ++i) dynIdx[D.objs[i].uid] = i;
        if (members)
            for (size_t k = 0; k < g_areas.size(); ++k) {
                const auto gi = members->find(g_areas[k].target);
                if (gi == members->end()) continue;
                for (const int u : gi->second)
                    if (const auto di = dynIdx.find(u); di != dynIdx.end()) D.areaOf[di->second].push_back((int)k);
            }
        size_t nCand = 0, nArmed = 0;
        double worstArmed = 0.0;
        for (size_t i = 0; i < N; ++i) {

            const bool oneRow = D.samples[i].size() == 1 && D.autoAnchor[i] < 0
                                && !D.trigMask[i].any() && D.partsAny[i].empty();
            if (D.areaOf[i].empty() || (D.samples[i].size() < 2 && !oneRow) || g_xTrack.empty()) continue;
            ++nCand;
            const auto& sm = D.samples[i];
            const double bx = sm[0].cx, by = sm[0].cy, r0 = sm[0].rot;
            bool before = true;
            for (const int k : D.areaOf[i])
                before = before && (xRefAt(std::max(1, sm[0].t - 1)) < g_areas[(size_t)k].cx || sm[0].t <= 1);

            const double q = std::fmod(std::fabs(r0), 180.0);
            const bool right = q < 1e-3 || std::fabs(q - 90.0) < 1e-3 || std::fabs(q - 180.0) < 1e-3;
            const bool swap = std::fabs(q - 90.0) < 1e-3;
            const double ha = swap ? sm[0].hh : sm[0].hw, hb = swap ? sm[0].hw : sm[0].hh;
            double worst = before ? 0.0 : 1e9;
            for (size_t r = 1; r < sm.size() && worst <= kAreaArmTol; ++r) {
                const double prx = xRefAt(std::max(1, sm[r].t - 1));
                const AreaPose p = areaPoseOf(D.areaOf[i], bx, by, ha, hb, r0, prx, std::max(1, sm[r].t - 1));
                if (p.sized && !right) { worst = 1e9; break; }
                worst = std::max({worst, std::fabs(p.cx - (double)sm[r].cx), std::fabs(p.cy - (double)sm[r].cy)});
                if (p.sized)
                    worst = std::max({worst, std::fabs(p.hw - (double)sm[r].hw), std::fabs(p.hh - (double)sm[r].hh)});
            }
            if (oneRow && worst <= kAreaArmTol) {
                const AreaPose p = areaPoseOf(D.areaOf[i], bx, by, ha, hb, r0, xRefAt(g_xTrack.back().first), g_xTrack.back().first);
                if (p.sized && !right) worst = 1e9;
                else worst = std::max({worst, std::fabs(p.cx - bx), std::fabs(p.cy - by)});
                if (p.sized) worst = std::max({worst, std::fabs(p.hw - (double)sm[0].hw), std::fabs(p.hh - (double)sm[0].hh)});
            }
            if (g_dynDbg == D.objs[i].uid || g_dynDbg == -6)
                std::printf("areamove: uid %d, %zu action(s), base (%.3f,%.3f), worst %.4f px over %zu rows -> %s\n",
                            D.objs[i].uid, D.areaOf[i].size(), bx, by, worst, sm.size(),
                            worst <= kAreaArmTol ? "armed" : "not armed");
            if (worst <= kAreaArmTol) {
                D.areaArmed[i] = 1;
                D.areaBaseX[i] = bx;
                D.areaBaseY[i] = by;
                D.areaBaseHa[i] = ha;
                D.areaBaseHb[i] = hb;
                D.areaBaseRot[i] = r0;
                worstArmed = std::max(worstArmed, worst);
                ++nArmed;
                D.anyAuto = true;
            }
        }
        std::printf("areamove: %zu area trigger(s) read, %zu of the covered shape; %zu of %zu object(s) armed "
                    "(worst %.4f px)%s\n", nRead, g_areas.size(), nArmed, nCand, worstArmed,
                    g_xTrack.empty() ? " - no --xtrack, nothing armed" : "");
    }
    if (g_nanSlopeDropped)
        std::printf("nanslope: %d ramp(s) with no line (scale 0, sy0/sy1 nan) left out of the level\n",
                    g_nanSlopeDropped);

    L.dyn.armDep.clear();
    {
        Dynamics& D = L.dyn;
        const size_t N = D.objs.size();
        D.armDep.assign(N, 0);
        auto offInit = [](int k) {
            return k >= 0 && (size_t)k < g_autoTrig.size() && g_autoTrig[(size_t)k].offInit != 0;
        };
        size_t nDep = 0;
        for (size_t i = 0; i < N; ++i) {
            bool dep = (i < D.autoAnchor.size() && offInit(D.autoAnchor[i]))
                       || (i < D.autoLockTrig.size() && offInit(D.autoLockTrig[i]));
            if (i < D.autoParts.size())
                for (const Dynamics::AutoPart& p : D.autoParts[i]) dep = dep || offInit(p.trig);
            if (i < D.partsAny.size())
                for (const Dynamics::AutoPart& p : D.partsAny[i]) dep = dep || offInit(p.trig);
            if (dep) {
                D.armDep[i] = 1;
                ++nDep;
            }
        }
        lprintf("boxarm: %zu moving object(s) take a Move that only a box switches back on\n", nDep);
    }

    L.dyn.togCtl.clear();
    if (g_supplyOnRec && g_trigLive.supplyAll) {
        Dynamics& D = L.dyn;
        const std::unordered_set<int> tog = loadToggleControlled(trigPath, grpPath);
        D.togCtl.assign(D.objs.size(), 0);

        std::unordered_set<int> own;
        for (const TouchTrig& tt : g_touch) if (tt.count >= 0 || tt.tap) for (const auto& e : tt.togEv) own.insert(e.uid);
        size_t nTog = 0, nRows = 0, nAhead = 0, nOwn = 0;
        for (size_t i = 0; i < D.objs.size(); ++i)
            if (D.objs[i].uid >= 0 && tog.count(D.objs[i].uid)) {
                if (own.count(D.objs[i].uid)) { ++nOwn; continue; }
                if (g_trigDroppedAheadObjs.count(D.objs[i].uid)) { ++nAhead; continue; }
                D.togCtl[i] = 1; ++nTog; if (D.togRec(i)) ++nRows;
            }
        std::printf("trigsupply: --trigsupplyonrec: %zu moving object(s) a Toggle controls, %zu of them with recorded rows take the shadow's on / off; left as they were: %zu a Count bit or Tap of the window switches, %zu a touch box past the window acts on\n", nTog, nRows, nOwn, nAhead);
    }
    ++g_dynPlaceGen;

    dp::gdtrig::g_togTable = dp::gdtrig::TogTable{};
    ++dp::gdtrig::g_togTableGen;
    {
        const auto* wtRows = trigPath.empty() ? nullptr : trigRowsCached(trigPath);
        const auto* wtMem = grpPath.empty() ? nullptr : groupMembersCached(grpPath);
        if (!wtRows || !wtMem) {
            lprintf("worldtog: no --triggers / --objgroups -- State::tog and xgate stay 0\n");
        } else {
            dp::gdtrig::TogLoadReport rep;
            dp::gdtrig::g_togTable = dp::gdtrig::buildTogTable(*wtRows, *wtMem, &rep);
            g_trigLive.restoreTapFlags();
            if (rep.overflow)
                lprintf("worldtog: more than 128 toggleable groups -- the table is left empty, State::tog and xgate stay 0\n");
            else
                lprintf("worldtog: %d Tap(s), %d gated trigger(s) in %d toggleable group(s) (%d switched by a Toggle Orb: no producer yet, %d gated trigger(s) sit only in such groups: their digest sees the group on)\n",
                            rep.taps, rep.gates, rep.groups, rep.orbGroups, rep.gatesOnlyOrb);
            if (rep.gatedObjs > 0)
                lprintf("worldtog: %d object(s) of the level sit in a group only a Tap switches: the shadow's world keeps them off while it is off\n", rep.gatedObjs);

            if (!g_tpBack && rep.taps > 0) {
                int nBack = 0;
                for (const TpTrig& t : g_tpTrigs)
                    if (!t.ignX && t.tx < t.cx - 0.5) ++nBack;
                for (const TpTouchBox& b : g_tpTouchBoxes)
                    if (!b.t.ignX && b.t.tx < b.cx - b.hw - 0.5) ++nBack;
                for (const Obj& p : L.portals)
                    if (p.type == 28 && (p.tpKeep & 8) && p.uid >= 0) ++nBack;
                for (const Obj& o : L.orbs)
                    if (o.type == 46 && !(o.tpKeep & 1) && (o.tpEx != 0.0 || o.tpEy != 0.0) && o.tpEx < o.cx - 0.5 && o.uid >= 0) ++nBack;
                if (nBack)
                    lprintf("worldtog: WARNING: this level has %d Tap(s) and %d teleport(s) that move x back, and --tpback is off: a Tap stays armed in the game once crossed, but here it follows the current x -- run with --tpback\n",
                                rep.taps, nBack);
            }
        }
    }

    if (!g_ctrlTouchBoxes.empty() && !trigPath.empty() && !grpPath.empty()) {
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        if (rows && mem)
            for (const auto& kv : *rows) {
                const TrigRow& T = kv.second;
                if (T.id != 1595 || T.thold != 1 || T.ttog != 2 || T.touch || T.spawn || !(tapByOf(T) & 1)) continue;
                const auto g = mem->find(T.target);
                if (g == mem->end()) continue;
                for (CtrlTouchBox& b : g_ctrlTouchBoxes)
                    if (!b.holdOff && T.cx < b.cx
                        && std::find(g->second.begin(), g->second.end(), b.uid) != g->second.end()) {
                        b.holdOff = 1;
                        std::printf("ctrltouch: uid %d is off while the button is held (Touch uid %d "
                                    "at x=%.0f)\n", b.uid, T.uid, T.cx);
                    }
            }
    }

    if (!trigPath.empty() && !grpPath.empty() && !L.dyn.objs.empty()) {
        if (!g_heldAll)
            std::printf("holdtap: nothing taken - needs --heldall (the button in every mode)\n");
        const auto* rows = trigRowsCached(trigPath);
        const auto* mem = groupMembersCached(grpPath);
        if (g_heldAll && rows && mem)
            for (const auto& kv : *rows) {
                const TrigRow& T = kv.second;
                if (T.id != 1595 || T.thold != 1 || T.ttog != 2 || T.touch || T.spawn || !(tapByOf(T) & 1)) continue;
                const auto g = mem->find(T.target);
                if (g == mem->end()) continue;
                int nHaz = 0, nOther = 0;
                double lo = 1e18, hi = -1e18;
                for (Obj& o : L.dyn.objs) {
                    if (std::find(g->second.begin(), g->second.end(), o.uid) == g->second.end()) continue;
                    if (o.type != 2 && o.type != 47) { ++nOther; continue; }
                    if (o.holdTapX <= 0.f || (float)T.cx < o.holdTapX) o.holdTapX = (float)T.cx;
                    lo = std::min(lo, o.cx - o.hw);
                    hi = std::max(hi, o.cx + o.hw);
                    ++nHaz;
                }
                if (nHaz) g_holdTapSpans.push_back({lo, hi});
                std::printf("holdtap: Touch uid %d at x=%.0f (group %d) switches %d moving hazard(s) off while "
                            "the button is held (x %.0f..%.0f)%s\n", T.uid, T.cx, T.target, nHaz, lo, hi,
                            nOther ? " - its other moving objects are left to the recording" : "");
            }
    }
    if (!g_ctrlTouchBoxes.empty() && !g_ctrlWin.empty()) {
        const double dxA = g_startSpeedMul > 0.0 ? (double)dxForSpeedMul(g_startSpeedMul) : (double)kDxF;
        std::vector<std::pair<long long, long long>> kept;
        for (const auto& w : g_ctrlWin) {
            const CtrlTouchBox* hit = nullptr;
            if (w.first > t0) {
                const double xw = x0 + (double)(w.first - t0) * dxA;
                for (const CtrlTouchBox& b : g_ctrlTouchBoxes)
                    if (b.on && std::fabs(xw - b.cx) <= b.hw + 15.0 + dxA) { hit = &b; break; }
            }
            if (hit)
                std::printf("ctrltouch: window %lld:%lld dropped (x ~%.1f at its start is over uid %d)\n",
                            w.first, w.second, x0 + (double)(w.first - t0) * dxA, hit->uid);
            else
                kept.push_back(w);
        }
        g_ctrlWin.swap(kept);
    }
    g_gpHandoff = L.gpHandoff;
    if (!g_gpHandoff.empty())
        std::printf("gravity portals: %zu bits shared past %d, handed on at x=%.1f..%.1f\n",
                    g_gpHandoff.size(), kGravPortalBits, g_gpHandoff.front().x,
                    g_gpHandoff.back().x);

    if (!trigPath.empty() && !grpPath.empty() && !L.dyn.objs.empty()) {
        const auto* rowsF = trigRowsCached(trigPath);
        const auto* memF = groupMembersCached(grpPath);
        if (rowsF && memF) {

            static const std::unordered_set<int> kNeutral = {1, 2, 3, 20, 24, 36, 51, 57, 64, 67, 96, 155};
            std::unordered_map<int, double> followX;
            std::unordered_set<int> otherMoved;
            int nTrig = 0, nOk = 0, nNoCol = 0;
            for (const auto& kv : *rowsF) {
                const TrigRow& r = kv.second;
                if (r.target <= 0) continue;
                bool follow = false;
                if (r.id == 3016 && !r.touch && !r.spawn && r.center == 0) {
                    ++nTrig;
                    if (r.advp.empty()) ++nNoCol;
                    else {
                        std::unordered_map<int, std::string> keys;
                        for (size_t p = 0; p < r.advp.size();) {
                            const size_t e = r.advp.find('|', p);
                            const std::string pr = r.advp.substr(p, e == std::string::npos ? std::string::npos : e - p);
                            const size_t q = pr.find('=');
                            if (q != std::string::npos) keys[std::atoi(pr.c_str())] = pr.substr(q + 1);
                            if (e == std::string::npos) break;
                            p = e + 1;
                        }
                        bool ok = keys.count(138) && keys[138] == "1" && keys.count(306) && keys[306] == "1";
                        for (const auto& k : keys) if (!kNeutral.count(k.first) && k.first != 138 && k.first != 306) ok = false;
                        follow = ok;
                        if (ok) ++nOk;
                    }
                }
                const bool transform = r.id == 901 || r.id == 1346 || r.id == 1347 || r.id == 1814 || r.id == 2067
                                       || (r.id >= 3006 && r.id <= 3008) || (r.id >= 3011 && r.id <= 3013) || (r.id == 3016 && !follow);
                const auto it = memF->find(r.target);
                if (it == memF->end()) continue;
                for (const int uid : it->second) {
                    if (follow) {
                        const auto f = followX.find(uid);
                        if (f == followX.end()) followX[uid] = r.cx;
                        else otherMoved.insert(uid);
                    } else if (transform) otherMoved.insert(uid);
                }
            }
            L.dyn.advFollowX.assign(L.dyn.objs.size(), -1e30);
            int nF = 0, nSkip = 0;
            for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
                const auto f = followX.find(L.dyn.objs[i].uid);
                if (f == followX.end()) continue;
                if (otherMoved.count(L.dyn.objs[i].uid)) { ++nSkip; continue; }
                L.dyn.advFollowX[i] = f->second;
                ++nF;
            }
            L.dyn.anyAdvFollow = nF > 0;
            if (nTrig)
                std::printf("advfollow: %d Advanced Follow trigger(s), %d on Player 1 along x only with no other key (%d without the advp column); %d object(s) follow the player (previous tick's x) from the trigger's crossing, %d left to their recording (another transform acts on them)\n",
                            nTrig, nOk, nNoCol, nF, nSkip);
        }
    }

    std::vector<std::pair<size_t, std::vector<int>>> rigidSrc;
    if (!g_touch.empty() && !trigPath.empty() && !grpPath.empty() && !L.dyn.objs.empty()) {

        const auto* rowsP = trigRowsCached(trigPath);
        if (rowsP) {
            const std::unordered_map<int, TrigRow>& rows = *rowsP;
            std::unordered_set<int> moved;
            std::unordered_set<int> rigid;
            std::unordered_set<int> bent;
            for (const auto& kv : rows) {
                const TrigRow& r = kv.second;
                if (r.target <= 0) continue;
                if (r.id == 901 && (r.ox != 0.0 || r.oy != 0.0)) moved.insert(r.target);
                if (r.id == 901 || r.id == 1347 || r.id == 1814) rigid.insert(r.target);
                if (r.id == 1346 || r.id == 2067 || (r.id >= 3006 && r.id <= 3008)
                    || (r.id >= 3011 && r.id <= 3013) || r.id == 3016)
                    bent.insert(r.target);
            }
            std::unordered_map<int, std::vector<int>> movedOf;
            std::unordered_map<int, std::vector<int>> rigidOf;
            std::unordered_set<int> bentUid;
            if (!moved.empty() || !rigid.empty() || !bent.empty()) {

                if (const auto* mem = groupMembersCached(grpPath)) {
                    for (const int g : moved) {
                        const auto it = mem->find(g);
                        if (it != mem->end()) for (const int uid : it->second) movedOf[uid].push_back(g);
                    }
                    for (const int g : rigid) {
                        const auto it = mem->find(g);
                        if (it != mem->end()) for (const int uid : it->second) rigidOf[uid].push_back(g);
                    }
                    for (const int g : bent) {
                        const auto it = mem->find(g);
                        if (it != mem->end()) for (const int uid : it->second) bentUid.insert(uid);
                    }
                }
                for (auto& kv : movedOf) std::sort(kv.second.begin(), kv.second.end());
                for (auto& kv : rigidOf) std::sort(kv.second.begin(), kv.second.end());
            }
            const auto rigidSig = [&](int uid) {
                const auto it = rigidOf.find(uid);
                return it == rigidOf.end() ? std::vector<int>{} : it->second;
            };
            int nFollow = 0, nRefused = 0;
            for (TouchTrig& T : g_touch) {
                const auto want = movedOf.find(T.uid);
                const std::vector<int> wantRigid = rigidSig(T.uid);
                const std::vector<int> wantMoved = want == movedOf.end() ? std::vector<int>{} : want->second;

                if (wantMoved.empty() && !(g_touchFollowRigid && !wantRigid.empty())) continue;
                int best = -1, nSameMoves = 0;
                double bestD = 1e18;
                for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
                    const int u = L.dyn.objs[i].uid;
                    const auto have = movedOf.find(u);
                    if (wantMoved.empty() ? (have != movedOf.end() || rigidSig(u) != wantRigid) : (have == movedOf.end() || have->second != wantMoved)) continue;
                    ++nSameMoves;
                    if (bentUid.count(T.uid) || bentUid.count(u) || rigidSig(u) != wantRigid)
                        continue;
                    const double d = std::fabs(L.dyn.objs[i].cx - T.cx)
                                     + std::fabs(L.dyn.objs[i].cy - T.cy);
                    if (d < bestD) { bestD = d; best = (int)i; }
                }
                if (best < 0) {
                    if (g_touchFollowRigid && wantMoved.empty() && !bentUid.count(T.uid)) {
                        std::vector<int> c;
                        for (const auto& kv : rigidOf) if (kv.first != T.uid && kv.second == wantRigid && !movedOf.count(kv.first) && !bentUid.count(kv.first)) c.push_back(kv.first);
                        std::sort(c.begin(), c.end());
                        if (!c.empty()) rigidSrc.push_back({(size_t)(&T - g_touch.data()), std::move(c)});
                    }
                    if (nSameMoves) {
                        ++nRefused;
                        std::printf("touchfollow: box uid %d NOT followed: %s\n", T.uid,
                                    bentUid.count(T.uid)
                                        ? "a Rotate/Scale/Area/Advanced Follow moves its "
                                          "group, by an amount that depends on position"
                                        : "no recorded object shares all its transforms");
                    }
                    continue;
                }

                T.followIdx = best;
                T.followX0 = L.dyn.objs[(size_t)best].cx;
                T.followY0 = L.dyn.objs[(size_t)best].cy;
                ++nFollow;
                std::printf("touchfollow: box uid %d follows dynamic uid %d (%zu moved "
                            "group(s), %.0f px away)\n", T.uid,
                            L.dyn.objs[(size_t)best].uid, wantMoved.empty() ? wantRigid.size() : wantMoved.size(), bestD);
            }
            if (nFollow || nRefused)
                std::printf("touchfollow: %d box(es) follow, %d refused\n", nFollow, nRefused);
            if (nFollow) g_touchFollowObjs = &L.dyn.objs;
        }
    }

    if ((!g_touch.empty() || !g_gravTouchBoxes.empty()) && !trigPath.empty() && !grpPath.empty()) {
        const auto* rowsP2 = trigRowsCached(trigPath);
        const auto* mem2 = groupMembersCached(grpPath);
        if (rowsP2 && mem2) {
            struct MoveRec { double cx, ox, oy, dur; };
            std::unordered_map<int, std::vector<MoveRec>> byGroup;
            std::unordered_set<int> bentG;
            for (const auto& kv : *rowsP2) {
                const TrigRow& r = kv.second;
                if (r.target <= 0) continue;
                if (r.id == 901 && !r.touch && !r.spawn && !r.lockx && !r.locky && r.mvtgt == 0 && !r.lockcamx && !r.lockcamy
                    && (r.ox != 0.0 || r.oy != 0.0))
                    byGroup[r.target].push_back({r.cx, r.ox, r.oy, r.dur});
                if (r.id == 1346 || r.id == 2067 || (r.id >= 3006 && r.id <= 3008) || (r.id >= 3011 && r.id <= 3013) || r.id == 3016
                    || r.id == 901 || r.id == 1347 || r.id == 1814) {

                    if (r.id != 901 && r.id != 1347 && r.id != 1814) bentG.insert(r.target);
                }
            }
            std::unordered_set<int> want;
            for (const TouchTrig& T : g_touch) want.insert(T.uid);
            for (const GravTouchBox& b : g_gravTouchBoxes) want.insert(b.uid);
            std::unordered_map<int, std::vector<int>> groupsOfUid;
            for (const auto& gm : *mem2)
                for (const int u : gm.second)
                    if (want.count(u)) groupsOfUid[u].push_back(gm.first);
            const auto shiftOf = [&](int uid, double boxCx, double& dx, double& dy) {
                dx = dy = 0.0;
                const auto gi = groupsOfUid.find(uid);
                if (gi == groupsOfUid.end()) return false;
                for (const int g : gi->second)
                    if (bentG.count(g)) { dx = dy = 0.0; return false; }
                bool any = false;
                for (const int g : gi->second) {
                    const auto mi = byGroup.find(g);
                    if (mi == byGroup.end()) continue;
                    for (const MoveRec& m : mi->second)
                        if (m.cx + 1300.0 * std::max(0.0, m.dur) < boxCx) { dx += m.ox; dy += m.oy; any = true; }
                }
                return any;
            };
            int nMoved = 0;

            std::unordered_set<size_t> providers;
            for (const GravTouchBox& b : g_gravTouchBoxes) {
                if (b.uid < 0) continue;
                for (size_t i = 0; i < g_touch.size(); ++i) {
                    const TouchTrig& T = g_touch[i];
                    if (T.id != 1049 || T.togOn != 0) continue;
                    const auto rt = rowsP2->find(T.uid);
                    if (rt == rowsP2->end()) continue;
                    const auto gm = mem2->find(rt->second.target);
                    if (gm != mem2->end() && std::find(gm->second.begin(), gm->second.end(), b.uid) != gm->second.end())
                        providers.insert(i);
                }
            }
            for (size_t i = 0; i < g_touch.size(); ++i) {
                TouchTrig& T = g_touch[i];
                if (T.followIdx >= 0 || !providers.count(i)) continue;
                double dx, dy;
                if (shiftOf(T.uid, T.cx, dx, dy)) {
                    std::printf("boxmoves: touch box uid %d (%.0f,%.0f) -> (%.0f,%.0f)\n", T.uid, T.cx, T.cy, T.cx + dx, T.cy + dy);
                    T.cx += dx; T.cy += dy;
                    ++nMoved;
                }
            }
            for (GravTouchBox& b : g_gravTouchBoxes) {
                double dx, dy;
                if (b.uid >= 0 && shiftOf(b.uid, b.cx, dx, dy)) {
                    std::printf("boxmoves: gravity trigger uid %d (%.0f,%.0f) -> (%.0f,%.0f)\n", b.uid, b.cx, b.cy, b.cx + dx, b.cy + dy);
                    b.cx += dx; b.cy += dy;
                    ++nMoved;
                }

                b.offBits.clear();
                if (b.uid < 0) continue;
                for (size_t i = 0; i < g_touch.size(); ++i) {
                    const TouchTrig& T = g_touch[i];
                    if (T.id != 1049 || T.togOn != 0) continue;
                    const auto rt = rowsP2->find(T.uid);
                    if (rt == rowsP2->end()) continue;
                    const auto gm = mem2->find(rt->second.target);
                    if (gm == mem2->end()) continue;
                    if (std::find(gm->second.begin(), gm->second.end(), b.uid) != gm->second.end()) {
                        b.offBits.push_back((int)i);
                        std::printf("boxmoves: gravity trigger uid %d is switched off by touch Toggle uid %d (box %zu)\n", b.uid, T.uid, i);
                    }
                }
            }
            if (nMoved) std::printf("boxmoves: %d box(es) displaced by their groups' Moves\n", nMoved);
        }
    }

    {
        size_t nRec = 0;
        for (TouchTrig& T : g_touch) {
            T.recBox = nullptr;
            if (!T.press || T.offSwitch) continue;
            bool arms = false;
            for (const TouchTrig::TogEv& e : T.trigTog) arms = arms || e.on;
            if (!arms) continue;
            const auto it = gt.find(T.uid);
            if (it == gt.end() || it->second.size() < 2) continue;
            T.recBox = &it->second;
            ++nRec;
        }
        lprintf("boxarm: %zu toggle block(s) tested where the recording has them\n", nRec);
    }
    {
        size_t nRec = 0;
        for (RotTrig& r : g_rotTrig) {
            r.rec = nullptr;
            if (!g_rotRecBox || !r.touch) continue;
            const auto it = gt.find(r.uid);
            if (it == gt.end() || it->second.size() < 2) continue;
            r.rec = &it->second;
            ++nRec;
        }
        if (g_rotRecBox) lprintf("rotrecbox: %zu touch Rotate Gameplay trigger(s) tested where the recording has them\n", nRec);
    }
    {
        size_t nRec = 0;
        for (const auto& s : rigidSrc) {
            TouchTrig& T = g_touch[s.first];
            if (T.recBox || gt.count(T.uid)) continue;
            for (const int u : s.second) {
                const auto it = gt.find(u);
                if (it == gt.end() || it->second.size() < 2) continue;
                T.followRec = &it->second;
                lprintf("touchfollowrigid: box uid %d moves as the recording's uid %d does\n", T.uid, u);
                ++nRec;
                break;
            }
        }
        if (g_touchFollowRigid) lprintf("touchfollowrigid: %zu touch box(es) follow a recorded object's translation\n", nRec);
    }

    {
        size_t nObb = 0;
        for (TouchTrig& T : g_touch) {
            T.obb = false;

            const auto it = g_obb.find(T.uid);
            if (it == g_obb.end()) continue;
            T.obb = true;
            T.obbHw = it->second.hw;
            T.obbHh = it->second.hh;
            T.obbRot = -std::atan2(it->second.s, it->second.c) * 180.0 / 3.14159265358979;
            ++nObb;
        }
        if (nObb) std::printf("touchobb: %zu touch box(es) met by their turned box\n", nObb);
    }

    g_followYs.clear();
    g_followSecObjs.clear();
    g_followCellStickyUids.clear();
    if (!trigPath.empty() && !grpPath.empty()) {
        const auto* rowsP = trigRowsCached(trigPath);
        if (rowsP) {
            const std::unordered_map<int, TrigRow>& rows = *rowsP;
            std::vector<const TrigRow*> fy;
            for (const auto& kv : rows)
                if (kv.second.id == 1814 && kv.second.target > 0) fy.push_back(&kv.second);
            std::sort(fy.begin(), fy.end(),
                      [](const TrigRow* a, const TrigRow* b) { return a->cx < b->cx; });

            static const std::unordered_map<int, std::vector<int>> noMembers;
            const auto* memP = fy.empty() ? nullptr : groupMembersCached(grpPath);
            const std::unordered_map<int, std::vector<int>>& members = memP ? *memP : noMembers;
            if (memP) g_followCellStickyUids = followCellStickyUids(rows, members);
            std::unordered_map<int, double> y0Of;
            if (!fy.empty())
                for (const std::vector<Obj>* v : {&L.objs, &L.portals, &L.pads, &L.orbs, &L.speeds,
                                                  &L.slopes, &L.dyn.objs})
                    for (const Obj& o : *v) y0Of.emplace(o.uid, (double)o.cy);

            double dxMax = (double)kDxF;
            for (const Obj& o : L.speeds) dxMax = std::max(dxMax, (double)dxForSpeedId(o.id));
            if (g_startSpeedMul > 0.0)
                dxMax = std::max(dxMax, (double)dxForSpeedMul(g_startSpeedMul));
            double slotFree[kFollowYSlots];
            for (double& v : slotFree) v = -1e300;
            for (const TrigRow* r : fy) {
                const char* why = nullptr;
                int slot = -1;
                for (int sl = 0; sl < kFollowYSlots; ++sl)
                    if (slotFree[sl] < r->cx && (slot < 0 || slotFree[sl] < slotFree[slot]))
                        slot = sl;
                if (!r->fyCols) why = "from a dump without the follow columns";
                else if (r->spawn || (r->touch && !g_followTouch)) why = "touch- or spawn-triggered";
                else if (r->fyDelay > 0.0) why = "delayed (a ring of past y a state cannot carry)";
                else if (r->fySpeed <= 0.0) why = "at speed 0";
                else if (slot < 0) why = "one more than a state's slots while the others run";
                FollowY f;
                f.slot = slot;
                f.endX = r->cx + r->dur * kTicksPerSecond * dxMax;
                f.cx = r->cx;
                if (r->touch) {
                    f.touch = true;
                    f.tcx = r->cx; f.tcy = r->cy;
                    f.thw = r->w > 0.0 ? 0.5 * r->w : 15.0; f.thh = r->h > 0.0 ? 0.5 * r->h : 15.0;
                    f.cx = r->cx - f.thw - 30.0;
                }
                f.uid = r->uid;
                f.group = r->target;
                f.k = std::min(std::max(0.25 * r->fySpeed, 0.0), 1.0);
                f.offset = (double)r->fyOffset;
                f.maxStep = r->fyMax > 0.0 ? 0.25 * r->fyMax : 0.0;
                f.durTicks = r->dur * kTicksPerSecond;
                f.refUid = -1;
                const auto mit = members.find(r->target);
                if (!why && mit != members.end())
                    for (int u : mit->second) {
                        const auto yit = y0Of.find(u);
                        if (yit == y0Of.end()) continue;
                        if (f.refUid < 0) {
                            f.refUid = u;
                            f.y0ref = yit->second;
                        }
                        f.objs.push_back({u, yit->second});
                    }

                if (!why && g_followTouchBox && mit != members.end()) {
                    const std::unordered_set<int> mem(mit->second.begin(), mit->second.end());
                    for (size_t bi = 0; bi < g_touch.size(); ++bi) {
                        const TouchTrig& T = g_touch[bi];
                        if (!mem.count(T.uid) || T.followIdx >= 0 || T.recBox || T.followYCmd >= 0) continue;
                        f.boxes.push_back(bi);
                    }
                    if (!f.boxes.empty() && f.refUid < 0) {
                        for (int u : mit->second) {
                            const auto it = gt.find(u);
                            if (it == gt.end() || it->second.empty()) continue;
                            f.refUid = u;
                            f.y0ref = (double)it->second.front().cy;
                            f.refRec = &it->second;
                            break;
                        }
                        if (f.refUid < 0) { f.refUid = g_touch[f.boxes[0]].uid; f.y0ref = g_touch[f.boxes[0]].cy; }
                    }
                }
                if (!why && f.objs.empty() && f.boxes.empty()) why = "its group holds nothing the model collides with";
                if (why) {
                    std::printf("followy: uid %d at x=%.0f (group %d) NOT modelled: %s\n",
                                r->uid, r->cx, r->target, why);

                    if (mit != members.end()) {
                        size_t n0 = g_followSecObjs.size();
                        for (int u : mit->second) {
                            const auto yit = y0Of.find(u);
                            if (yit != y0Of.end()) g_followSecObjs.push_back({u, yit->second});
                        }
                        std::printf("followsection: group %d's %zu object(s) are bucketed at their "
                                    "load-time cells\n", r->target, g_followSecObjs.size() - n0);
                    }
                    continue;
                }
                std::printf("followy: uid %d at x=%.0f slot %d: group %d (%zu object(s), ref uid "
                            "%d at y=%.1f), k %.4f, offset %+.0f, max step %.3f, %.0f ticks "
                            "(over by x=%.0f)\n",
                            r->uid, r->cx, slot, f.group, f.objs.size(), f.refUid, f.y0ref, f.k,
                            f.offset, f.maxStep, f.durTicks, f.endX);
                slotFree[slot] = f.endX;
                for (const size_t bi : f.boxes) {
                    f.boxYh.push_back({g_touch[bi].cy, g_touch[bi].hh});
                    f.boxPastX = std::max(f.boxPastX, g_touch[bi].cx + g_touch[bi].hw + 30.0);
                    g_touch[bi].followYCmd = (int)g_followYs.size();
                    g_touch[bi].followYy0 = g_touch[bi].cy;
                    std::printf("followtouchbox: box uid %d (y=%.1f) stands where a state's Follow Player Y uid %d has brought it%s\n", g_touch[bi].uid, g_touch[bi].cy, f.uid,
                                f.refRec ? " (reference: a recorded member)" : "");
                }
                g_followYs.push_back(std::move(f));
            }
        }
    }

    g_bigSecObjs.clear();
    g_bigSecDyn.clear();
    {
        std::unordered_set<int> followed;
        for (const FollowY& f : g_followYs)
            for (const auto& m : f.objs) followed.insert(m.first);
        for (const auto& m : g_followSecObjs) followed.insert(m.first);

        for (const std::vector<Obj>* v : {&L.objs, &L.portals, &L.pads, &L.orbs, &L.speeds, &L.slopes})
            for (const Obj& o : *v)
                if ((o.hw > kBigSecHalf || o.hh > kBigSecHalf) && !o.extCol && !followed.count(o.uid))
                    g_bigSecObjs.push_back({o.uid, (double)o.cy});

        for (const Obj& o : L.dyn.objs)
            if ((o.hw > kBigSecHalf || o.hh > kBigSecHalf || o.radius > kBigSecHalf) && !o.extCol
                && !followed.count(o.uid))
                g_bigSecDyn.push_back({o.uid, (double)o.cy});
        std::printf("bigsection: %zu static and %zu grouped collider(s) are met only from their own "
                    "section cell:", g_bigSecObjs.size(), g_bigSecDyn.size());
        for (size_t i = 0; i < g_bigSecObjs.size() && i < 24; ++i)
            std::printf(" %d", g_bigSecObjs[i].first);
        if (!g_bigSecDyn.empty()) std::printf(" | grouped:");
        for (size_t i = 0; i < g_bigSecDyn.size() && i < 24; ++i)
            std::printf(" %d", g_bigSecDyn[i].first);
        std::printf("\n");
    }

    if (!g_followYs.empty()) {
        if (t0 > 0) L.dyn.seek((int)t0);
        for (int sl = 0; sl < kFollowYSlots; ++sl) {
            const int own = followOwner(sl, x0World);
            if (own < 0) continue;
            FollowY& f = g_followYs[(size_t)own];
            const uint8_t bit = (uint8_t)(1u << sl);
            if (t0 <= 0) {
                f.tAct = t0;
                init.followF[sl] = (float)f.y0ref;
                init.followOk = (uint8_t)(init.followOk | bit);
                continue;
            }
            for (const Obj& o : L.dyn.objs)
                if (o.uid == f.refUid) {
                    init.followF[sl] = (float)o.cy;
                    init.followOk = (uint8_t)(init.followOk | bit);
                    break;
                }

            if (!(init.followOk & bit) && f.refRec && !f.refRec->empty()) {
                const std::vector<DynSample>& sm = *f.refRec;
                size_t lo = 0, hi = sm.size();
                while (lo + 1 < hi) {
                    const size_t md = (lo + hi) / 2;
                    if (sm[md].t <= t0) lo = md; else hi = md;
                }
                if (sm[lo].t <= t0) {
                    init.followF[sl] = sm[lo].cy;
                    init.followOk = (uint8_t)(init.followOk | bit);
                }
            }

            if (f.touch) {
                if (init.followOk & bit) {
                    const double dxA = g_startSpeedMul > 0.0 ? (double)dxForSpeedMul(g_startSpeedMul) : (double)kDxF;
                    init.followOwn[sl] = (uint8_t)(own + 1);
                    init.followN[sl] = (uint16_t)std::min(65535.0, std::max(0.0, std::floor((x0World - f.tcx) / dxA)));
                }
                continue;
            }

            if (f.tAct < 0) {
                const double dxA = g_startSpeedMul > 0.0 ? (double)dxForSpeedMul(g_startSpeedMul)
                                                         : (double)kDxF;

                f.tAct = t0 - (long long)std::floor((x0World - f.cx) / dxA);
            }
            std::printf("followy: uid %d (slot %d) at the anchor t=%lld: %s, crossed at t=%lld\n",
                        f.uid, sl, t0,
                        (init.followOk & bit) ? "seeded from the recording" : "no recorded row - "
                        "the group stays where the recording puts it", f.tAct);
        }
    }

    if (g_forceIdsPath.empty()) g_forceIdsPath = forceIdsPathBeside(argv[1]);
    if (!g_forceIdsPath.empty()) applyForceIds(g_forceIdsPath);

    for (const RotTrig& r : g_rotTrig) (void)frameLevel(L, r.frame);

    if (!g_spentRot.empty()) {
        int hit = 0;
        for (int su : g_spentRot)
            for (RotTrig& r : g_rotTrig)
                if (r.uid == su && r.firedT < 0) { r.firedT = 0; ++hit; }
        std::printf("spentrot: %d/%zu triggers pre-fired\n",
                    hit, g_spentRot.size());
    }

    if (startSnapUid >= 0) {
        for (const Obj& o : L.objs)
            if (o.uid == (int)startSnapUid) { init.snapObj = &o; break; }
        if (!init.snapObj)
            for (const Obj& o : L.dyn.objs)
                if (o.uid == (int)startSnapUid) { init.snapObj = &o; break; }
        if (init.snapObj) init.snapDist = (float)startSnapDist;
        else std::printf("start: snap uid %lld not found in the level\n",
                         startSnapUid);
    }

    if (t0 > 0 && startFrame == 0) {
        const double sHalf = playerHalf(init.mode, init.mini != 0);
        int slot = 0;
        for (const Obj& o : L.pads) {
            if (slot >= 4) break;
            if (std::fabs(x0 - o.cx) >= o.hw + sHalf + kPadReach) continue;
            if (std::fabs((double)init.y - o.cy) >= o.hh + sHalf) continue;

            double sRotPad = (double)init.rot;
            if (o.type == 8) {

                if (!padPlayerRotMode(init.mode)) sRotPad = 0.0;
            }
            if (o.oriented
                && !orientedHit(o, x0, (double)init.y, sHalf, sRotPad))
                continue;
            init.usedPad[slot++] = &o;
        }

        if (g_spentPadSeed && !g_spentPad.empty()) {
            for (int su : g_spentPad) {
                for (Obj& o : L.pads)
                    if (o.uid == su && !o.multiAct) o.spentRun = 1;
                for (Obj& o : L.dyn.objs)
                    if (o.uid == su && !o.multiAct) o.spentRun = 1;
            }
            int seeded = 0, gone = 0, unknown = 0, overflow = 0, carried = 0;
            for (int su : g_spentPad) {
                const Obj* pad = nullptr;
                for (const Obj& o : L.pads)
                    if (o.uid == su) { pad = &o; break; }
                if (!pad) {
                    bool moving = false;
                    for (const Obj& o : L.dyn.objs)
                        if (o.uid == su) { moving = true; break; }
                    (moving ? carried : unknown) += 1;
                    continue;
                }
                if (std::fabs(x0 - pad->cx) >= pad->hw + sHalf + kPadReach) {
                    ++gone;
                    continue;
                }
                bool have = false;
                for (int i = 0; i < slot; ++i)
                    if (init.usedPad[i] == pad) { have = true; break; }
                if (have) continue;
                if (slot >= 4) { ++overflow; continue; }
                init.usedPad[slot++] = pad;
                ++seeded;
            }

            std::printf("spentpad: %d/%zu pads pre-fired (%d already outside "
                        "the x window, %d carried by moving geometry, %d not a "
                        "pad in this level)\n",
                        seeded, g_spentPad.size(), gone, carried, unknown);
            if (overflow)
                std::printf("spentpad: %d DROPPED - all four usedPad slots are "
                            "taken at t0\n", overflow);
        }
    }

    if (t0 > 0) {

        auto pressRingSpent = [](int su) {

            for (const PressRing& r : g_pressRings)
                if (r.uid == su) return !r.multiAct;
            return false;
        };
        if (!g_spentOrb.empty()) {
            int seeded = 0, unknown = 0, carried = 0, pressed = 0;
            for (int su : g_spentOrb) {
                const Obj* ring = nullptr;
                for (const Obj& o : L.orbs)
                    if (o.uid == su) { ring = &o; break; }

                if (!ring)
                    for (size_t i = 0; i < L.dyn.objs.size(); ++i)
                        if (L.dyn.objs[i].uid == su && L.dyn.bucket[i] == Dynamics::ORB) {
                            ring = &L.dyn.objs[i];
                            ++carried;
                            break;
                        }
                if (!ring && pressRingSpent(su)) {
                    notePressRingFired(init, su);
                    if (g_spentGlobal) markSpentGlobal(g_spentMap1, su);
                    ++pressed;
                    continue;
                }
                if (!ring) { ++unknown; continue; }
                noteRingFired(init, ring);
                if (g_spentGlobal && !ring->multiAct) markSpentGlobal(g_spentMap1, su);
                ++seeded;
            }
            std::printf("spentorb: %d/%zu rings pre-fired (%d not a ring in this level)\n",
                        seeded, g_spentOrb.size(), unknown);
            std::printf("spentorb: %d of them carried by moving geometry\n", carried);
            if (pressed) std::printf("spentorb: %d toggle rings pre-fired (--ringpresseat, removed)\n", pressed);
        }

        if (!g_spentOrb2.empty()) {
            int seeded2 = 0, unknown2 = 0, pressed2 = 0;
            auto swapRings = [](State& s) {
                std::swap(s.usedOrb, s.usedOrb2);
                std::swap(s.usedOrbOld, s.usedOrbOld2);
                for (int i = 0; i < 3; ++i) std::swap(s.usedOrbHist[i], s.usedOrbHist2[i]);
            };
            for (int su : g_spentOrb2) {
                const Obj* ring = nullptr;
                for (const Obj& o : L.orbs)
                    if (o.uid == su) { ring = &o; break; }
                if (!ring)
                    for (size_t i = 0; i < L.dyn.objs.size(); ++i)
                        if (L.dyn.objs[i].uid == su && L.dyn.bucket[i] == Dynamics::ORB) {
                            ring = &L.dyn.objs[i];
                            break;
                        }
                if (!ring && pressRingSpent(su)) {
                    swapRings(init);
                    notePressRingFired(init, su, true);
                    swapRings(init);
                    if (g_spentGlobal) markSpentGlobal(g_spentMap2, su);
                    ++pressed2;
                    continue;
                }
                if (!ring) { ++unknown2; continue; }
                swapRings(init);
                noteRingFired(init, ring);
                swapRings(init);
                if (g_spentGlobal && !ring->multiAct) markSpentGlobal(g_spentMap2, su);
                ++seeded2;
            }
            std::printf("spentorb2: %d/%zu of the second body's rings pre-fired (%d not a ring in this level)\n",
                        seeded2, g_spentOrb2.size(), unknown2);
            if (pressed2) std::printf("spentorb2: %d toggle rings pre-fired (--ringpresseat, removed)\n", pressed2);
        }
    }

    std::vector<std::pair<int, int>> payloadTouch;
    std::vector<int> payloadPortal, payloadPortal2;
    std::vector<std::pair<std::string, int>> payloadHist;
    g_anchorRngKnown = false; g_trigLive.anchorRngReported = false;
    int histVersion = 1;
    bool havePayload = false;
    if (!g_anchorState.empty()) {
        std::vector<std::pair<std::string, std::string>> kv;
        std::string unknown;
        if (!parseAnchorState(g_anchorState, kv, unknown)) {
            std::printf("seed payload rejected: unknown key '%s'\n"
                        "  this exe knows:", unknown.c_str());
            for (const char* kk : kAnchorKeys) std::printf(" %s", kk);
            std::printf("\n  a payload naming something else was written by a "
                        "build that carries what this one would drop\n");
            return 2;
        }
        bool sawTouchKey = false, sawPortalKey = false, sawPortal2Key = false;
        bool sawHistKey = false, sawEverKey = false;
        for (const auto& p : kv) {
            if (p.first == "owns") {
                if (p.second.find("touch") != std::string::npos)
                    g_ownsTouch = true;
                if (p.second.find("portal") != std::string::npos)
                    g_ownsPortal = true;
                if (p.second.find("hist") != std::string::npos)
                    g_ownsHist = true;
                if (p.second.find("ever") != std::string::npos)
                    g_ownsEver = true;
            } else if (p.first == "ever") {

                g_everPayloadSet.clear();
                for (int u : parseUidList(p.second)) if (u >= 0) g_everPayloadSet.insert(u);
                sawEverKey = true;
            } else if (p.first == "ever2") {
                g_everPayloadSet2.clear();
                for (int u : parseUidList(p.second)) if (u >= 0) g_everPayloadSet2.insert(u);
            } else if (p.first == "hist") {

                const std::string& v = p.second;
                const size_t b1 = v.find('|');
                const size_t b2 = (b1 == std::string::npos) ? b1
                                                            : v.find('|', b1 + 1);
                if (b2 == std::string::npos
                    || (v.substr(0, b1) != "1" && v.substr(0, b1) != "2"
                        && v.substr(0, b1) != "3" && v.substr(0, b1) != "4"
                        && v.substr(0, b1) != "5" && v.substr(0, b1) != "6"
                        && v.substr(0, b1) != "7" && v.substr(0, b1) != "8"
                        && v.substr(0, b1) != "9" && v.substr(0, b1) != "10" && v.substr(0, b1) != "11" && v.substr(0, b1) != "12" && v.substr(0, b1) != "13")) {
                    std::printf("seed payload rejected: hist '%s' is not version "
                                "1 to 13 (version|count|name:value,...)\n", v.c_str());
                    return 2;
                }
                histVersion = std::atoi(v.substr(0, b1).c_str());
                const int want = std::atoi(v.substr(b1 + 1, b2 - b1 - 1).c_str());
                int got = 0;
                size_t i = b2 + 1;
                while (i < v.size()) {
                    size_t c = v.find(',', i);
                    if (c == std::string::npos) c = v.size();
                    const std::string nv = v.substr(i, c - i);
                    i = c + 1;
                    if (nv.empty()) continue;
                    const size_t colon = nv.find(':');
                    const std::string name = nv.substr(0, colon);
                    bool known = false;
                    for (const char* hn : histNamesFor(histVersion))
                        if (hn && name == hn) known = true;
                    if (colon == std::string::npos || !known) {
                        std::printf("seed payload rejected: hist name '%s' is "
                                    "not one version %d knows:", name.c_str(),
                                    histVersion);
                        for (const char* hn : histNamesFor(histVersion))
                            if (hn) std::printf(" %s", hn);
                        std::printf("\n");
                        return 2;
                    }
                    payloadHist.emplace_back(name,
                                             std::atoi(nv.substr(colon + 1).c_str()));
                    ++got;
                }
                if (got != want) {
                    std::printf("seed payload rejected: hist says %d values and "
                                "carries %d\n", want, got);
                    return 2;
                }
                sawHistKey = true;
            } else if (p.first == "touch") {
                payloadTouch = parseTouchPayload(p.second);
                sawTouchKey = true;
            } else if (p.first == "portal") {
                payloadPortal = parseUidList(p.second);
                sawPortalKey = true;
            } else if (p.first == "portal2") {
                payloadPortal2 = parseUidList(p.second);
                sawPortal2Key = true;
            }
        }
        havePayload = g_ownsTouch;

        std::string missing;
        if (g_ownsTouch && !sawTouchKey) missing = "touch";

        if (g_ownsPortal && !sawPortalKey)
            missing += (missing.empty() ? "" : " ") + std::string("portal");
        if (g_ownsPortal && !sawPortal2Key)
            missing += (missing.empty() ? "" : " ") + std::string("portal2");
        if (g_ownsEver && !sawEverKey)
            missing += (missing.empty() ? "" : " ") + std::string("ever");

        if (g_ownsHist) {
            if (!sawHistKey)
                missing += (missing.empty() ? "" : " ") + std::string("hist");
            for (const char* hn : histNamesFor(histVersion)) {
                if (!hn) continue;
                bool have = false;
                for (const auto& h : payloadHist) if (h.first == hn) have = true;
                if (sawHistKey && !have)
                    missing += (missing.empty() ? "" : " ") + std::string(hn);
            }
        }
        if (!missing.empty()) {

            std::printf("seed payload incomplete: missing %s\n"
                        "  a payload REPLACES the recording-derived seed, "
                        "so an omitted key is set by nobody\n"
                        "  this exe wants:", missing.c_str());
            for (const char* kk : kAnchorKeys) std::printf(" %s", kk);
            std::printf("\n  payload carried:");
            for (const auto& p : kv) std::printf(" %s", p.first.c_str());
            std::printf("\n  (the shorter list is the older build)\n");
            return 2;
        }

        if (g_ownsEver && sawEverKey && t0 > 0) {
            g_everPayloadOn = true;
            std::printf("seed payload: ever %zu uids, ever2 %zu uids (decides everything behind the anchor)\n", g_everPayloadSet.size(), g_everPayloadSet2.size());
        } else { g_everPayloadSet.clear(); g_everPayloadSet2.clear(); }
    }
    if (t0 > 0 && havePayload) {
        int set = 0, unmapped = 0;
        for (const auto& ut : payloadTouch) {
            int bit = -1;
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
                if (g_touch[b].uid == ut.first) { bit = (int)b; break; }
            if (bit < 0) { ++unmapped; continue; }
            init.trig |= touchBit(bit);
            init.fireB[bit] = (uint16_t)std::max(0, ut.second);
            ++set;
        }
        std::printf("seed payload: %d boxes set, %d named but not in this "
                    "build's window\n", set, unmapped);

        std::printf("seed: touch=payload lock=recording\n");

        std::printf("seed payload: values are the state at t0; a first-tick "
                    "difference near one dx means the payload was written at "
                    "t0+1\n");
    }

    if (t0 > 0 && !g_touchSeedArg.empty()) {
        int set = 0, unmapped = 0;
        for (const auto& ut : parseTouchPayload(g_touchSeedArg)) {
            int bit = -1;
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
                if (g_touch[b].uid == ut.first) { bit = (int)b; break; }
            if (bit < 0) { ++unmapped; continue; }
            init.trig |= touchBit(bit);
            init.fireB[bit] = (uint16_t)std::max(0, ut.second);
            ++set;
        }
        std::printf("seed touchseed: %d boxes set, %d named but not in this "
                    "build's window\n", set, unmapped);
    }

    if (t0 > 0 && g_ownsPortal) {
        int set = 0, unmapped = 0;
        for (int half = 0; half < 2; ++half) {
            const std::vector<int>& ids = half ? payloadPortal2 : payloadPortal;
            GravLatch& mask = half ? init.portalLatch2 : init.portalLatch;
            for (int uid : ids) {
                int bit = -1;
                double px = 0.0;
                for (const Obj& p : L.portals)
                    if (p.uid == uid && p.gpBit >= 0) { bit = p.gpBit; px = p.cx; break; }

                if (bit < 0)
                    for (const Obj& p : L.dyn.objs)
                        if (p.uid == uid && p.gpBit >= 0) { bit = p.gpBit; px = p.cx; break; }
                if (bit < 0) { ++unmapped; continue; }

                bool handedOn = false;
                for (const GpHandoff& h : g_gpHandoff)
                    handedOn = handedOn || (h.bit == bit && px < h.x && (double)init.xAbs >= h.x);
                if (handedOn) continue;

                mask.set(bit);
                ++set;
            }
        }
        std::printf("seed payload: %d gravity portals spent (%s/%s), %d "
                    "named but not a gravity portal in this level\n",
                    set, gravLatchHex(init.portalLatch).c_str(),
                    gravLatchHex(init.portalLatch2).c_str(), unmapped);
        std::printf("seed: portal=payload\n");

        {
            int uidA = -1, uidB = -1, nOver = 0;
            double cxA = -1e30, cxB = -1e30;
            auto consider = [&](const Obj& p) {
                if (p.type != 28 || p.gpBit >= 0 || p.uid < 0) return;
                if (std::find(payloadPortal.begin(), payloadPortal.end(), p.uid) == payloadPortal.end()) return;
                const double half = 15.0;
                if (std::fabs((double)init.xAbs - p.cx) > p.hw + half) return;
                if (std::fabs((double)init.y - p.cy) >= p.hh + half) return;
                ++nOver;
                if (p.cx > cxA) { uidB = uidA; cxB = cxA; uidA = p.uid; cxA = p.cx; }
                else if (p.cx > cxB) { uidB = p.uid; cxB = p.cx; }
            };
            for (const Obj& p : L.portals) consider(p);
            for (size_t k = 0; k < L.dyn.objs.size(); ++k)
                if (L.dyn.bucket[k] == Dynamics::PORT) consider(L.dyn.objs[k]);
            init.tpMarkA = uidA;
            init.tpMarkB = uidB;
            std::printf("seed: tpmark=%d,%d (%d fired teleports overlap the anchor pose)\n", uidA, uidB, nOver);
            if (nOver > 2)
                std::printf("seed: tpmark WARNING %d overlapping fired teleports, only two fit State::tpMarkA/B\n", nOver);
        }
    }

    if (g_ctrlCrossDual && t0 <= 1 && !g_ownsHist && init.frame == 0 && !init.dual) {
        int st1 = 0, st2 = 0;
        for (const CtrlTrig& ct : g_ctrlTrigs) { if (ct.cx > (double)init.xAbs) break; if (!ct.gated && ct.chan == 0) st1 = ct.v == 1 ? 1 : 0; }
        for (const CtrlTrig2& ct : g_ctrlTrigs2) { if (ct.cx > (double)init.xAbs) break; if (!ct.gated && ct.chan == 0) st2 = ct.v == 1 ? 1 : 0; }
        init.ctrlT = (uint8_t)st1; init.ctrlT2 = (uint8_t)st2;
        if (st1 || st2) std::printf("seed: --ctrlcrossdual at the head: State::ctrlT = %d, ctrlT2 = %d (the Options triggers behind x %.1f)\n", st1, st2, (double)init.xAbs);
    }

    if (t0 > 0 && g_ownsHist) {
        int ctrlOffSeed = -1, ctrlOff2Seed = -1;
        g_anchorRngKnown = false;
        for (const auto& h : payloadHist) {
            if (h.first == "pressSpent") { init.pressSpent = (uint8_t)(h.second != 0); g_seedHistT0 = t0; }
            else if (h.first == "pressSpent2")
                init.pressSpent2 = (uint8_t)(h.second != 0);
            else if (h.first == "jumpBuf" && init.mode == 2)
                init.jumpBuf = (uint8_t)(h.second == 1);
            else if (h.first == "freeMode" && g_freeModeCol)
                init.bandBranch = (uint8_t)((init.bandBranch & ~kBandFree)
                                            | kBandFreeKnown
                                            | (h.second != 0 ? kBandFree : 0));
            else if (h.first == "spiderJumpT" && h.second >= 0)
                init.spiderJumpT = (uint8_t)std::min(h.second, spiderJumpGraceTicks());

            else if (h.first == "ball728" && g_ballStakeSeed && h.second >= 0)
                init.ball728 = (uint8_t)(h.second ? 2 : 1);

            else if (h.first == "spin" && g_spinSeed) { g_seedSpinKnown = true; g_seedSpin = h.second; g_seedSpinT = t0; }

            else if (h.first == "dashAge" && g_shadowDashAge && h.second >= 0) { g_seedDashAgeKnown = true; g_seedDashAge = h.second; g_seedDashAgeT = t0; }

            else if (h.first == "gmod2" && h.second >= 0) { g_seedGmod2Known = true; g_seedGmod2Milli = h.second; g_seedGmod2X = x0; }

            else if (h.first == "ctrlOff") ctrlOffSeed = h.second;
            else if (h.first == "ctrlOff2") ctrlOff2Seed = h.second;
            else if (h.first == "rng") { g_anchorRngKnown = true; g_anchorRng = (uint32_t)h.second; }
        }
        (void)ctrlOff2Seed;
        if (ctrlOffSeed == 1 && init.frame == 0 && !init.dual) { init.ctrlT = 1; std::printf("seed: ctrlOff=1 at the anchor (hist version 12): State::ctrlT = 1\n"); }

        int dash2 = 0, dashRing2 = -1;
        for (const auto& h : payloadHist) {
            if (h.first == "dashing2") dash2 = h.second;
            else if (h.first == "dashRing2") dashRing2 = h.second;
        }
        if (init.dual && dash2 != 0) {
            const Obj* ring = nullptr;
            for (const Obj& o : L.orbs)
                if (o.uid == dashRing2) { ring = &o; break; }
            if (!ring)
                for (size_t i = 0; i < L.dyn.objs.size(); ++i)
                    if (L.dyn.objs[i].uid == dashRing2 && L.dyn.bucket[i] == Dynamics::ORB) {
                        ring = &L.dyn.objs[i];
                        break;
                    }
            init.dashing2 = 1;
            init.dashSlope2 = ring ? dashSlopeOf(ring, (int)init.frame) : 0.f;
            std::printf("seed: dashing2=1 ring uid %d%s slope %.6f\n", dashRing2,
                        ring ? "" : " NOT a ring in this level (slope 0)",
                        (double)init.dashSlope2);
        }

        if (init.pressSpent && (init.mode == 3 || init.mode == 7))
            init.action = 1;

        if (histVersion >= 6 && g_startHoldField > 0) {
            int jb = -1, jb2 = -1;
            for (const auto& h : payloadHist) {
                if (h.first == "jumpBuf") jb = h.second;
                else if (h.first == "jumpBuf2") jb2 = h.second;
            }
            if (jb == 0) init.holdDead = 1;
            if (init.dual && jb2 == 0) init.holdDead2 = 1;
            if (init.holdDead || init.holdDead2) init.action = 1;
            std::printf("seed: holdseed jumpBuf=%d jumpBuf2=%d -> holdDead=%d holdDead2=%d\n", jb,
                        jb2, (int)init.holdDead, (int)init.holdDead2);

        } else if (histVersion >= 6 && g_twoPlayer && init.dual && g_startAct2 == 1) {

            int jb2 = -1;
            for (const auto& h : payloadHist)
                if (h.first == "jumpBuf2") jb2 = h.second;
            if (jb2 == 0) init.holdDead2 = 1;
            std::printf("seed: holdseed2 jumpBuf2=%d -> holdDead2=%d\n", jb2, (int)init.holdDead2);
        }
        std::printf("seed: hist=payload v%d pressSpent=%d pressSpent2=%d "
                    "freeMode=%s spiderJumpT=%d", histVersion, (int)init.pressSpent,
                    (int)init.pressSpent2,
                    !(init.bandBranch & kBandFreeKnown) ? "unknown"
                    : (init.bandBranch & kBandFree) ? "1" : "0",
                    (int)init.spiderJumpT);
        if (histVersion >= 4)
            for (const auto& h : payloadHist)
                if (h.first.rfind("slope", 0) == 0)
                    std::printf(" %s=%d", h.first.c_str(), h.second);
        std::printf("\n");
    }

    if (t0 <= 0 && g_freeModeCol) init.bandBranch |= kBandFreeKnown;

    if (t0 > 0 && !g_touch.empty()) {
        if (!havePayload)
            std::printf("seed: touch=recording lock=recording\n");

        int nCtl = 0, nNoRec = 0, nNoOff = 0, nNotEntered = 0, nEnteredRedated = 0;
        for (size_t b = 0; b < g_touch.size(); ++b) {

            const bool chainBox = (g_touch[b].count >= 0 || g_touch[b].tap);
            const bool mayOpen = !g_touchEnteredGiven
                                 || g_touchEntered.count(g_touch[b].uid) != 0 || chainBox;
            if (!mayOpen) ++nNotEntered;

            bool keepRecFire = false;

            if (g_seedDump >= 0 || g_seedEvery > 0) {
                int passes = 0, movedNoOff = 0, offNoMove = 0, noRec = 0;
                for (const TrigCtl& c : g_touch[b].ctl) {
                    const auto itc = gt.find(c.uid);
                    if (itc == gt.end() || itc->second.empty()) { ++noRec; continue; }
                    const DynSample& f = itc->second.front();
                    double mv = 0.0;
                    for (const DynSample& s : itc->second)
                        mv = std::max(mv, std::hypot((double)s.cx - (double)f.cx,
                                                     (double)s.cy - (double)f.cy));
                    const bool hasOff = std::hypot((double)c.dx, (double)c.dy) > 0.5;
                    if (hasOff && mv > 0.5) ++passes;
                    else if (!hasOff && mv > 0.5) ++movedNoOff;
                    else if (hasOff) ++offNoMove;
                }

                const int win = (b < g_touchMoveTicks.size())
                                ? g_touchMoveTicks[b] : -1;
                std::printf("boxctl: box=%zu ctl=%zu seedable=%d "
                            "movedButNoTableOffset=%d offsetButNoMotion=%d "
                            "noRecording=%d window=%d%s\n",
                            b, g_touch[b].ctl.size(), passes, movedNoOff,
                            offNoMove, noRec, win,
                            (passes == 0 && movedNoOff > 0)
                                ? "  <- MISSED: recorded motion, no table offset"
                                : "");
            }
            for (const TrigCtl& c : g_touch[b].ctl) {
                ++nCtl;
                const auto it = gt.find(c.uid);
                const bool dbg = (g_dynDbg >= 0 && c.uid == g_dynDbg);
                if (it == gt.end() || it->second.empty()) {
                    ++nNoRec;
                    if (dbg)
                        lprintf("triggers: dyndbg uid=%d box=%zu -- no "
                                    "recording\n", c.uid, b);
                    continue;
                }
                if (std::hypot((double)c.dx, (double)c.dy) <= 0.5) ++nNoOff;
                if (dbg)
                    lprintf("triggers: dyndbg uid=%d box=%zu off=(%.1f,%.1f) "
                                "samples=%zu t[%d..%d]\n", c.uid, b,
                                (double)c.dx, (double)c.dy, it->second.size(),
                                it->second.front().t, it->second.back().t);

                long long entryT = -1;
                const DynSample* basePtr = &it->second.front();
                {
                    const auto et = g_touchEnteredT.find(g_touch[b].uid);
                    if (et != g_touchEnteredT.end() && et->second > 0
                        && (long long)et->second <= t0) {
                        entryT = et->second;
                        const DynSample* nextPtr = nullptr;
                        for (const DynSample& s : it->second) {
                            if ((long long)s.t <= entryT) basePtr = &s;
                            else if (!nextPtr) nextPtr = &s;
                        }

                        if (nextPtr && basePtr != &it->second.front()
                            && entryT - (long long)basePtr->t <= 3
                            && (long long)nextPtr->t - entryT <= 3) {
                            entryT = -1;
                            basePtr = &it->second.front();
                        }
                    }
                }
                const DynSample& s0 = *basePtr;
                const DynSample* at = &s0;
                for (const DynSample& s : it->second)
                    if ((long long)s.t <= t0) at = &s;
                const double moved = std::hypot((double)at->cx - (double)s0.cx,
                                                (double)at->cy - (double)s0.cy);
                const double full = std::hypot((double)c.dx, (double)c.dy);

                if (c.lockTicks > 0.0
                    && std::hypot((double)c.dx, (double)c.dy) <= 0.5) {
                    const DynSample& f0 = it->second.front();
                    const DynSample* atL = &f0;
                    for (const DynSample& s : it->second)
                        if ((long long)s.t <= t0) atL = &s;
                    init.lockOff = (float)((double)atL->cx - (double)f0.cx);
                    if (dbg)
                        lprintf("triggers: dyndbg uid=%d box=%zu lock seed "
                                    "%.3f (recorded cx %.3f - base %.3f)\n",
                                    c.uid, b, (double)init.lockOff,
                                    (double)atL->cx, (double)f0.cx);
                }

                const int lag = recordLag((double)c.dx, (double)c.dy,
                                          c.durTicks, c.ease, c.erate);

                const bool useX = std::fabs((double)c.dx) > 0.5;
                const bool useY = std::fabs((double)c.dy) > 0.5;
                long long recFire = -1;
                for (const DynSample& s : it->second) {
                    if (entryT >= 0 && (long long)s.t <= entryT) continue;
                    const double ddx = (double)s.cx - (double)s0.cx;
                    const double ddy = (double)s.cy - (double)s0.cy;
                    const bool moved =
                        (useX || useY)
                            ? ((useX && std::fabs(ddx) > 0.05)
                               || (useY && std::fabs(ddy) > 0.05))
                            : (std::hypot(ddx, ddy) > 0.05);
                    if (moved) {

                        recFire = (long long)s.t - lag - 1;

                        recFire -= c.spawnLag;

                        if (g_touch[b].count >= 0) recFire += 1;
                        if (g_seedDump >= 0 || g_seedEvery > 0)
                            std::printf("seedscan: box=%zu uid=%d firstRow=%d "
                                        "lag=%d recFire=%lld dx=%.2f dy=%.2f "
                                        "dur=%.3f ease=%d\n",
                                        b, c.uid, s.t, lag, recFire,
                                        (double)c.dx, (double)c.dy, c.durTicks,
                                        c.ease);
                        break;
                    }
                }

                if (havePayload) continue;
                if (!mayOpen) continue;
                if (full > 0.5 && moved > full * 0.5) {
                    init.trig |= touchBit(b);
                    keepRecFire = entryT >= 0 && recFire >= 0;

                    init.trigT = (int32_t)(t0 - (long long)std::llround(c.durTicks));

                    init.fireB[b] = (uint16_t)std::max(
                        0LL, recFire >= 0 ? recFire
                                          : t0 - (long long)std::llround(c.durTicks));
                    break;
                }

                if (full > 0.5 && moved > 0.5) {
                    init.trig |= touchBit(b);
                    keepRecFire = entryT >= 0 && recFire >= 0;
                    g_recPhase |= touchBit(b);

                    init.fireB[b] = (uint16_t)std::max(
                        0LL, recFire >= 0
                                 ? recFire
                                 : t0 - (long long)std::llround(
                                            (moved / full) * c.durTicks));
                    break;
                }

                if (full <= 0.5 && recFire >= 0 && recFire <= t0 && (g_touch[b].id != 1594 || recFire >= t0 - 2)) {
                    init.trig |= touchBit(b);
                    keepRecFire = entryT >= 0;

                    init.fireB[b] = (uint16_t)std::max(0LL, recFire);
                    break;
                }
            }

            if (!havePayload && (init.trig & touchBit(b)) && !keepRecFire) {
                const auto et = g_touchEnteredT.find(g_touch[b].uid);
                if (et != g_touchEnteredT.end() && et->second > 0
                    && (long long)et->second <= t0) {
                    if (init.fireB[b] != (uint16_t)et->second) ++nEnteredRedated;
                    init.fireB[b] = (uint16_t)et->second;
                }
            }
        }

        if (!havePayload && g_touchEnteredGiven) {
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
                const TouchMask bit = touchBit((int)b);
                if (init.trig & bit) continue;
                const auto et = g_touchEnteredT.find(g_touch[b].uid);
                if (et == g_touchEnteredT.end() || et->second <= 0 || (long long)et->second > t0) continue;

                if (g_touch[b].id == 1594 && !g_touchSeedArg.empty() && (long long)et->second < t0 - 1) continue;
                init.trig |= bit;
                init.fireB[b] = (uint16_t)et->second;
                init.trigT = std::max(init.trigT, (int32_t)et->second);
                lprintf("triggers: box %zu uid %d was entered by the anchor (t=%d), so the anchor "
                            "starts with it set\n", b, g_touch[b].uid, et->second);
            }
        }

        if (!havePayload && g_touchEnteredGiven) {
            TouchMask arms{};
            for (const TouchTrig& R : g_touch)
                if (R.armBy) arms |= R.armBy;
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
                const TouchMask bit = touchBit((int)b);
                if (!(arms & bit) || (init.trig & bit)) continue;
                const auto et = g_touchEnteredT.find(g_touch[b].uid);
                if (et == g_touchEnteredT.end() || et->second <= 0
                    || (long long)et->second > t0)
                    continue;
                init.trig |= bit;
                init.fireB[b] = (uint16_t)et->second;
                init.trigT = std::max(init.trigT, (int32_t)et->second);
                lprintf("triggers: --tapclosebox: box %zu uid %d arms a spawned root and "
                            "was entered at t=%d <= t0, so the anchor starts with it set\n",
                            b, g_touch[b].uid, et->second);
            }
        }

        if (!havePayload && g_recProvGiven && g_recProvRec == g_recProvAnchor && !g_xTrack.empty()) {
            const double xP1 = xRefAt((int)t0);
            const double dx2 = init.dual ? (double)init.dx2 : 0.0;
            size_t nSet = 0;
            for (size_t k = 0; k < g_autoTrig.size(); ++k) {
                const AutoTrig& A = g_autoTrig[k];
                if (!A.offInit) continue;
                const int cross = xRefCross(A.cx);
                if (cross < 1) continue;
                int fired = -1;
                for (size_t i = 0; i < L.dyn.objs.size() && i < L.dyn.autoParts.size() && fired < 0; ++i) {
                    const Dynamics::AutoPart* mine = nullptr;
                    for (const Dynamics::AutoPart& p : L.dyn.autoParts[i])
                        if (p.trig == (int)k) mine = &p;
                    if (!mine || std::fabs(mine->dx) > 0.001f) continue;
                    const int w0 = cross - 1, w1 = cross + (int)std::ceil(mine->dur) + 3;
                    if ((long long)w1 > g_recProvReach) continue;
                    bool overlap = false;
                    for (const Dynamics::AutoPart& p : L.dyn.autoParts[i]) {
                        if (&p == mine || std::fabs(p.dy) < 0.001f) continue;
                        const int c2 = xRefCross(g_autoTrig[(size_t)p.trig].cx);
                        if (c2 >= 0 && c2 <= w1 && c2 + (int)std::ceil(p.dur) + 3 >= w0) overlap = true;
                    }
                    if (overlap) continue;
                    const std::vector<DynSample>& sm = L.dyn.samples[i];
                    if (sm.size() < 2 || sm.front().t > w0 || sm.back().t < w1) continue;
                    auto cyAt = [&](int t) {
                        size_t lo = 0, hi = sm.size();
                        while (lo + 1 < hi) {
                            const size_t md = (lo + hi) / 2;
                            if (sm[md].t <= t) lo = md; else hi = md;
                        }
                        return (double)sm[lo].cy;
                    };
                    const double d = cyAt(w1) - cyAt(w0);
                    if (std::fabs(d - (double)mine->dy) < 1.0) fired = 1;
                    else if (std::fabs(d) < 1.0) fired = 0;
                }
                if (fired != 1) continue;
                for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
                    const TouchTrig& B = g_touch[b];
                    bool arms = false;
                    for (const TouchTrig::TogEv& e : B.trigTog) arms = arms || (e.on && e.uid == A.uid);
                    if (!arms) continue;
                    if (init.trig & touchBit((int)b)) break;
                    const double reach = B.cx + B.hw;
                    if (!(reach < xP1 || (dx2 > 0.0 && reach < xP1 + dx2))) continue;
                    const int at = std::max(0, std::min(xRefCross(B.cx - B.hw - dx2), cross - 1));
                    init.trig |= touchBit((int)b);
                    init.fireB[b] = (uint16_t)at;
                    init.trigT = std::max(init.trigT, (int32_t)at);
                    ++nSet;
                    lprintf("boxarm: box %zu uid %d starts set at t0=%lld - the recording fired the Move uid %d "
                                "on its crossing t=%d; dated t=%d\n", b, B.uid, t0, A.uid, cross, at);
                    break;
                }
            }
            lprintf("boxarm: anchor t0=%lld, %zu block(s) set from the recording\n", t0, nSet);
        }
        lprintf("triggers: anchor scan t0=%lld: %d controlled objects, "
                    "%d with no recording, %d with no offset\n",
                    t0, nCtl, nNoRec, nNoOff);
        if (g_touchEnteredGiven)
            lprintf("triggers: --touchentered names %zu boxes (%zu with an entry "
                        "tick, %d opened boxes re-dated by it); %d of %zu boxes "
                        "may not open from the recording\n",
                        g_touchEntered.size(), g_touchEnteredT.size(), nEnteredRedated,
                        nNotEntered, g_touch.size());
        if (init.trig)
            lprintf("triggers: anchor starts with mask 0x%llx (already open "
                        "in the recording)\n",
                        (unsigned long long)init.trig.word(0));
        if (g_recPhase)
            lprintf("triggers: mask 0x%llx was still MOVING at the anchor -- "
                        "replayed from the recording's own phase\n",
                        (unsigned long long)g_recPhase.word(0));
    }

    if (t0 > 0 && x0World > -1e17)
        for (AutoTrig& A : g_autoTrig) {
            if (!A.rotQOnly || A.fireT >= 0 || x0World < A.cx) continue;
            long long ft = 0;
            if (!g_xTrack.empty()) {
                const bool hasW = g_xTrackW.size() == g_xTrack.size();
                if (hasW || startFrame == 0)
                    for (size_t k = 0; k < g_xTrack.size(); ++k)
                        if ((hasW ? g_xTrackW[k][0] : g_xTrack[k].second) >= A.cx) { ft = (long long)g_xTrack[k].first; break; }
            }
            A.fireT = (int)ft;
            A.fireX = A.lockLastX = A.cx;
            if (g_dynDbg >= 0) std::printf("anchortrig(queue Toggle) uid=%d cx=%.1f world x0=%.2f -> fireT=%d\n", A.uid, A.cx, x0World, A.fireT);
        }
    if (!g_autoTrig.empty() && x0 > 0.0) {

        double dxA = kDxF;
        {
            size_t si = 0;
            auto gate = [&](const Obj& o) { return o.cx - o.hw - kCubeHalf; };
            while (si < L.speeds.size() && gate(L.speeds[si]) <= x0) {
                dxA = dxForSpeedId(L.speeds[si].id);
                ++si;
            }
        }

        bool canReverse = false;
        for (const std::vector<Obj>* v : {&L.orbs, &L.pads, &L.dyn.objs})
            for (const Obj& o : *v) canReverse = canReverse || o.rev != 0;

        std::set<int> tapSwitched;
        for (int u : dp::gdtrig::g_togTable.tapMembers) tapSwitched.insert(u);
        const auto firstMotionT = [&](size_t i) {
            const auto& sm = L.dyn.samples[i];
            for (size_t k = 1; k < sm.size(); ++k)
                if (std::fabs(sm[k].cx - sm[0].cx) > 0.05f || std::fabs(sm[k].cy - sm[0].cy) > 0.05f || std::fabs(sm[k].hw - sm[0].hw) > 0.05f || std::fabs(sm[k].hh - sm[0].hh) > 0.05f) return sm[k].t;
            return -1;
        };
        const auto sharedPast = [&](int rf) {
            return canReverse && rf >= 0 && (long long)rf <= (long long)t0;
        };
        int behind = 0, fromX = 0, fromRec = 0, xTracked = 0;

        if (!g_xTrackWalkPath.empty() && !g_xTrack.empty() && (long long)g_xTrack.back().first < (long long)t0) {
            std::ifstream wf(g_xTrackWalkPath);
            std::string ln;
            int ct = -1, cx = -1, cy = -1, cf = -1;
            if (std::getline(wf, ln)) {
                size_t p = 0, k = 0;
                while (true) {
                    const size_t q = ln.find(',', p);
                    const std::string nm = ln.substr(p, q == std::string::npos ? std::string::npos : q - p);
                    if (nm == "tick") ct = (int)k; else if (nm == "x") cx = (int)k; else if (nm == "y") cy = (int)k; else if (nm == "frame") cf = (int)k;
                    ++k;
                    if (q == std::string::npos) break;
                    p = q + 1;
                }
            }
            const bool hasW = g_xTrackW.size() == g_xTrack.size();
            const bool hasCh = g_xTrackCh.size() == g_xTrack.size();
            const int lastTick = g_xTrack.back().first;
            std::vector<std::pair<int, double>> addX; std::vector<std::array<double, 3>> addW;
            bool ok = ct >= 0 && cx >= 0 && (!hasW || (cy >= 0 && cf >= 0 && (int)g_xTrackW.back()[2] == 0));
            while (ok && std::getline(wf, ln)) {
                std::vector<std::string> f;
                size_t p = 0;
                while (true) {
                    const size_t q = ln.find(',', p);
                    f.push_back(ln.substr(p, q == std::string::npos ? std::string::npos : q - p));
                    if (q == std::string::npos) break;
                    p = q + 1;
                }
                if ((int)f.size() <= std::max(ct, cx)) continue;
                const int tk = std::atoi(f[ct].c_str());
                if (tk <= lastTick || tk > (int)t0) continue;
                if (!addX.empty() && tk != addX.back().first + 1) { ok = false; break; }
                if (addX.empty() && tk != lastTick + 1) { ok = false; break; }
                addX.push_back({tk, std::atof(f[cx].c_str())});
                if (hasW) {
                    if ((int)f.size() <= std::max(cy, cf) || (std::atoi(f[cf].c_str()) & 3) != 0) { ok = false; break; }
                    addW.push_back({std::atof(f[cx].c_str()), std::atof(f[cy].c_str()), 0.0});
                }
            }
            if (ok && !addX.empty()) {
                const int lastCh = hasCh ? g_xTrackCh.back() : -1;
                for (size_t k = 0; k < addX.size(); ++k) {
                    g_xTrack.push_back(addX[k]);
                    if (hasW) g_xTrackW.push_back(addW[k]);
                    if (hasCh) g_xTrackCh.push_back(lastCh);
                    g_xTrackBtn.push_back(-1); g_xTrackMode.push_back(-1);
                }
                std::printf("xtrack: carried on %zu rows (t %d..%d) from the walk trace %s\n", addX.size(), addX.front().first, addX.back().first, g_xTrackWalkPath.c_str());
            } else std::printf("xtrack: the walk trace %s did not carry the track on to t=%lld (%zu usable rows)\n", g_xTrackWalkPath.c_str(), (long long)t0, addX.size());
        }
        if (!g_trigLive.supplyWorld) g_xTrackW.clear();
        for (size_t b = 0; b < g_autoTrig.size(); ++b) {
            AutoTrig& A = g_autoTrig[b];

            double acx = A.cx;
            bool acxFrame = false;
            if (startFrame != 0 && A.chan != 0 && A.chan == g_startRotChan) {
                double v;
                toFrame(startFrame, A.cx, A.cy, acx, v);
                acxFrame = true;
            }

            for (std::vector<std::array<double, 4>>& xs : L.dyn.autoLockExtra)
                for (std::array<double, 4>& e : xs)
                    if ((int)e[0] == (int)b) e[3] = std::nan("");

            int rf = -1;
            for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
                if (L.dyn.autoAnchor[i] != (int)b || L.dyn.trigRecFire[i] < 0)
                    continue;

                if (i < L.dyn.anchorUnrec.size() && L.dyn.anchorUnrec[i])
                    continue;

                if (i < L.dyn.recAnchorX.size() && L.dyn.recAnchorX[i] >= 0)
                    continue;
                int rfi = L.dyn.trigRecFire[i];
                if (!tapSwitched.empty() && tapSwitched.count(L.dyn.objs[i].uid)) { rfi = firstMotionT(i); if (rfi < 0) continue; }
                const int tr = rfi - L.dyn.autoLag[i];
                if (rf < 0 || tr < rf) rf = tr;
            }

            if (acx > x0) {
                if ((g_trigRaw || sharedPast(rf)) && rf >= 0) {
                    A.fireT = rf;
                    A.fireX = A.lockLastX = acx;
                    if (g_dynDbg >= 0)
                        std::printf("anchortrig(ahead) uid=%d cx=%.1f rf=%d "
                                    "-> fireT=%d\n", A.uid, A.cx, rf, A.fireT);
                    continue;
                }

                if (canReverse && A.fireT < 0) {
                    for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
                        if (L.dyn.fromBootRows(i)) continue;
                        if (L.dyn.autoParts[i].size() != 1
                            || L.dyn.autoParts[i][0].trig != (int)b
                            || L.dyn.autoParts[i][0].dur > 0.0
                            || L.dyn.samples[i].size() < 2)
                            continue;
                        const Dynamics::AutoPart& p = L.dyn.autoParts[i][0];
                        const std::vector<DynSample>& sm = L.dyn.samples[i];
                        const double bx = sm[0].cx, by = sm[0].cy;
                        for (const DynSample& s : sm) {
                            if ((long long)s.t > t0) break;
                            if (std::fabs((s.cx - bx) - p.dx) > 1.0
                                || std::fabs((s.cy - by) - p.dy) > 1.0)
                                continue;
                            A.fireT = s.t;
                            A.fireX = A.lockLastX = acx;
                            ++fromRec;

                            std::printf("anchortrig: ahead trigger uid=%d cx=%.1f "
                                        "was unresolved -> fireT=%d from uid%d's "
                                        "recording (dur=%.2f d=(%.1f,%.1f))\n",
                                        A.uid, A.cx, A.fireT, L.dyn.objs[i].uid,
                                        p.dur, (double)p.dx, (double)p.dy);
                            break;
                        }
                        if (A.fireT >= 0) break;
                    }
                }
                continue;
            }

            long long est = t0 - (long long)std::floor(
                (x0 - acx) / (dxA > 0.0 ? dxA : (double)kDxF)) + A.delay;

            if (acxFrame) {

                if (g_xTrackW.size() == g_xTrack.size())
                    for (size_t k = 0; k < g_xTrack.size(); ++k) {
                        if ((int)g_xTrackW[k][2] != startFrame) continue;
                        double u, v;
                        toFrame(startFrame, g_xTrackW[k][0], g_xTrackW[k][1], u, v);
                        if (u >= acx) {
                            est = (long long)g_xTrack[k].first + A.delay;
                            ++xTracked;
                            break;
                        }
                    }
            } else if (!g_xTrack.empty()) {

                const bool byChan = g_xTrackChan && A.chan != 0 && g_xTrackCh.size() == g_xTrack.size()
                                    && std::find(g_xTrackCh.begin(), g_xTrackCh.end(), -1) == g_xTrackCh.end();
                bool hit = false;
                for (size_t k = 0; k < g_xTrack.size(); ++k) {
                    if (byChan && g_xTrackCh[k] != A.chan) continue;
                    if (g_xTrack[k].second >= A.cx) {
                        est = (long long)g_xTrack[k].first + A.delay;
                        ++xTracked;
                        hit = true;
                        break;
                    }
                }
                if (byChan && !hit) {
                    A.fireT = -1;
                    A.fireX = A.lockLastX = acx;
                    if (g_dynDbg >= 0)
                        std::printf("anchortrig uid=%d cx=%.1f chan=%d: no --xtrack row in its channel at or past it -> not fired\n", A.uid, A.cx, A.chan);
                    ++behind;
                    continue;
                }
            }
            const int estT = (int)std::max(0LL, est);

            if (rf >= 0 && (g_trigRaw || sharedPast(rf)
                            || std::llabs((long long)rf - (long long)estT) <= 60)) {
                A.fireT = rf;
            } else {
                A.fireT = estT;
                if (rf >= 0) ++fromX;
            }

            A.fireX = A.lockLastX = acx;

            for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
                if (L.dyn.autoLockTrig[i] != (int)b
                    || L.dyn.samples[i].size() < 2 || L.dyn.fromBootRows(i))
                    continue;
                bool xFree = true;
                for (const auto& p : L.dyn.autoParts[i])
                    xFree = xFree && std::fabs(p.dx) <= 0.001f;
                if (!xFree) continue;
                const auto& sm = L.dyn.samples[i];
                const DynSample* at = &sm.front();
                for (const DynSample& s : sm)
                    if ((long long)s.t <= t0) at = &s;
                const double D = (double)at->cx - (double)sm.front().cx;

                const double lm = lockMod(A);
                A.fireX = x0 - (lm != 0.0 ? D / lm : D);
                A.lockLastX = x0;
                break;
            }

            {
                bool extra = false;
                for (std::vector<std::array<double, 4>>& xs : L.dyn.autoLockExtra)
                    for (std::array<double, 4>& e : xs)
                        if ((int)e[0] == (int)b) { e[3] = x0; extra = true; }
                if (extra) { A.lockLastX = x0; }
            }
            if (g_dynDbg >= 0)
                std::printf("anchortrig uid=%d cx=%.1f rf=%d estT=%d -> fireT=%d "
                            "(x0=%.2f dxA=%.5f t0=%lld)\n",
                            A.uid, A.cx, rf, estT, A.fireT, x0, dxA, (long long)t0);
            ++behind;
        }
        if (behind || fromRec)
            std::printf("autotrig: %d behind the anchor (%d re-dated from x, "
                        "the recording disagreed by >60 ticks); %d ahead of it "
                        "resolved from a recording\n", behind, fromX, fromRec);
        if (!g_xTrack.empty())
            std::printf("autotrig: %d of the %d behind the anchor dated by GD's x (--xtrack, "
                        "%zu rows)\n", xTracked, behind, g_xTrack.size());

        {
            int nOpen = 0;
            for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
                if (!L.dyn.autoClosed[i] || L.dyn.autoParts[i].size() < 2 || L.dyn.autoLockTrig[i] >= 0
                    || L.dyn.fromBootRows(i))
                    continue;
                const std::vector<DynSample>& sm = L.dyn.samples[i];
                const DynSample* at = nullptr;
                for (const DynSample& s : sm) {
                    if ((long long)s.t > t0) break;
                    at = &s;
                }
                if (!at || at == &sm.front()) continue;
                double cx = sm.front().cx, cy = sm.front().cy;
                for (const Dynamics::AutoPart& p : L.dyn.autoParts[i]) {
                    const int f = g_autoTrig[(size_t)p.trig].fireT;
                    if (f < 0 || at->t < f) continue;
                    const int te = std::min(at->t, autoStopT(p.trig));
                    if (te < f) continue;
                    const double e = p.dur > 0.0 ? gdEase(p.ease, p.erate, (double)(te - f) / p.dur)
                                                 : instantE(te, f);
                    cx += p.dx * e;
                    cy += p.dy * e;
                }
                const bool missX = std::fabs(cx - (double)at->cx) > 0.5, missY = std::fabs(cy - (double)at->cy) > 0.5;
                if (!missX && !missY) continue;

                if (!canReverse && !g_trigRaw) {
                    bool movX = false, movY = false;
                    for (const Dynamics::AutoPart& p : L.dyn.autoParts[i]) {
                        movX = movX || std::fabs(p.dx) > 0.001f;
                        movY = movY || std::fabs(p.dy) > 0.001f;
                    }
                    if (!((missX && !movX) || (missY && !movY))) continue;
                }
                L.dyn.autoClosed[i] = 0;
                ++nOpen;
                if (g_dynDbg == L.dyn.objs[i].uid)
                    std::printf("closedpast: uid=%d closed form (%.2f,%.2f) vs its row t=%d (%.2f,%.2f) -> "
                                "recording\n", L.dyn.objs[i].uid, cx, cy, at->t, (double)at->cx,
                                (double)at->cy);
            }
            if (nOpen)
                std::printf("closedpast: %d closed-form objects miss their own row at the anchor and read "
                            "their recording\n", nOpen);
        }
    }

    if (g_areaAdd && !g_xTrack.empty() && L.dyn.areaOf.size() == L.dyn.objs.size()
        && L.dyn.areaArmed.size() == L.dyn.objs.size() && L.dyn.autoClosed.size() == L.dyn.objs.size()) {
        Dynamics& D = L.dyn;
        const size_t N = D.objs.size();
        D.areaAdd.assign(N, 0);
        size_t nCand = 0, nAdd = 0, nWorse = 0;
        for (size_t i = 0; i < N; ++i) {
            if (D.areaOf[i].empty() || D.areaArmed[i] || !D.autoClosed[i] || D.autoParts[i].empty()
                || D.autoLockTrig[i] >= 0 || D.trigMask[i].any() || D.samples[i].empty() || D.fromBootRows(i))
                continue;
            bool movesOnly = true, before = true;
            const std::vector<DynSample>& sm = D.samples[i];
            for (const int k : D.areaOf[i]) {
                movesOnly = movesOnly && g_areas[(size_t)k].id == 3006;
                before = before && (xRefAt(std::max(1, sm[0].t - 1)) < g_areas[(size_t)k].cx || sm[0].t <= 1);
            }
            if (!movesOnly || !before) continue;
            ++nCand;
            const double bx0 = sm[0].cx, by0 = sm[0].cy;
            double worstWith = 0.0, worstWithout = 0.0;
            for (size_t r = 1; r < sm.size() && (long long)sm[r].t <= t0; ++r) {
                double cx = bx0, cy = by0;
                for (const Dynamics::AutoPart& p : D.autoParts[i]) {
                    const int f = g_autoTrig[(size_t)p.trig].fireT;
                    if (f < 0 || sm[r].t < f) continue;
                    const int te = std::min(sm[r].t, autoStopT(p.trig));
                    if (te < f) continue;
                    const double e = p.dur > 0.0 ? gdEase(p.ease, p.erate, (double)(te - f) / p.dur) : instantE(te, f);
                    cx += p.dx * e;
                    cy += p.dy * e;
                }
                const double prx = xRefAt(std::max(1, sm[r].t - 1));
                double adx = 0.0, ady = 0.0;
                for (const int k : D.areaOf[i]) {
                    const AreaAct& a = g_areas[(size_t)k];
                    if (prx < a.cx) continue;
                    double ax = 0.0, ay = 0.0;
                    if (areaDisp(a, cx, areaCentreX(a, prx, std::max(1, sm[r].t - 1)), ax, ay)) { adx += ax; ady += ay; }
                }
                worstWithout = std::max({worstWithout, std::fabs(cx - (double)sm[r].cx), std::fabs(cy - (double)sm[r].cy)});
                worstWith = std::max({worstWith, std::fabs(cx + adx - (double)sm[r].cx), std::fabs(cy + ady - (double)sm[r].cy)});
            }
            const bool ok = worstWith <= worstWithout + 0.01;
            if (g_dynDbg == D.objs[i].uid || g_dynDbg == -6)
                std::printf("areaadd: uid %d, %zu action(s), rows to t=%lld: worst %.3f px with the area, %.3f without -> %s\n",
                            D.objs[i].uid, D.areaOf[i].size(), (long long)t0, worstWith, worstWithout, ok ? "added" : "not added");
            if (ok) { D.areaAdd[i] = 1; D.anyAuto = true; ++nAdd; }
            else ++nWorse;
        }
        std::printf("areaadd: %zu closed-form object(s) under Area Moves; %zu take their displacement, %zu fit the rows worse "
                    "with it and keep the old placement\n", nCand, nAdd, nWorse);
        ++g_dynPlaceGen;
    }
    std::printf("recanchorx: %d objects re-paired on the recording run's crossing of their anchor%s\n",
                g_recAnchorXN, g_xTrack.empty() ? " (no --xtrack: none decided)" : "");
    std::printf("rotlag: %d objects anchored on a Rotate given the rotation's threshold lag\n", g_rotLagN);
    std::printf("rottail: %d turned objects go on turning past the recording's end\n", g_rotTailN);
    std::printf("recendtail: %d of %d rig objects go on past their last row as the simulated rig%s; %d "
                "objects' switches go on past it\n", g_recEndTailN, g_recEndTailTried,
                g_xTrack.empty() ? " (no --xtrack: none simulated)" : "", g_recEndTailOnN);

    g_recOwnEntry.fill(-1);
    if (g_recTouchEnteredGiven) {
        int nOwn = 0;
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            const auto et = g_recTouchEnteredT.find(g_touch[b].uid);
            if (et != g_recTouchEnteredT.end() && et->second > 0) { g_recOwnEntry[b] = et->second; ++nOwn; }
        }

        std::printf("rectouchentered: the recording's attempt entered %d of %zu boxes%s\n", nOwn,
                    std::min(g_touch.size(), (size_t)kTouchBits), " (--touchonrec, removed, reads them)");
    }

    {
        g_touchRecEntry.fill(-1);
        int nRec = 0;
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            const auto et = g_touchEnteredT.find(g_touch[b].uid);
            if (et != g_touchEnteredT.end() && et->second > 0 && (long long)et->second <= t0) {
                g_touchRecEntry[b] = et->second;
                ++nRec;
            } else if (g_recProvGiven) {
                const auto rt = g_recTouch.find(g_touch[b].uid);
                if (rt != g_recTouch.end() && rt->second > 0 && (long long)rt->second <= g_recProvReach) {
                    g_touchRecEntry[b] = rt->second;
                    ++nRec;
                }
            }
        }
        size_t nForm = 0;
        for (size_t i = 0; i < L.dyn.objs.size(); ++i)
            if (i < L.dyn.formula.size() && L.dyn.formula[i]) ++nForm;
        std::printf("formularec: %zu formula-driven objects, %d boxes with the attempt's entry tick\n",
                    nForm, nRec);
        if (!g_recProvGiven)
            std::printf("formularec: no --recprov, so the recording's attempt is unknown and it is not read\n");
        else
            std::printf("formularec: recording of attempt %lld, anchor rows of attempt %lld, reached t=%lld -> %s\n",
                        g_recProvRec, g_recProvAnchor, g_recProvReach,
                        (g_recProvRec >= 0 && g_recProvRec == g_recProvAnchor) ? "read up to that tick"
                                                                                : "another attempt, not read");
    }

    {
        g_recTouchBit.fill(-1);
        int nRec = 0;
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            const auto rt = g_recTouch.find(g_touch[b].uid);
            if (rt != g_recTouch.end() && rt->second > 0) {
                g_recTouchBit[b] = rt->second;
                ++nRec;
            }
        }
        if (g_recTouchGiven)
            std::printf("slambox: --rectouch names %zu boxes, %d of them loaded with an entry tick\n",
                        g_recTouch.size(), nRec);
        else
            std::printf("slambox: no --rectouch on this call, the slam steps follow --slamdedup (%s)\n",
                        "on");
    }

    if (g_dynDbg >= 0) {
        bool found = false;
        for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
            if (L.dyn.objs[i].uid != g_dynDbg) continue;
            found = true;
            const auto& sm = L.dyn.samples[i];
            std::printf("dyndbg: uid=%d IN DYN  samples=%zu", g_dynDbg, sm.size());
            if (!sm.empty())
                std::printf("  first(t=%d cy=%.3f)  last(t=%d cy=%.3f)",
                            sm.front().t, sm.front().cy, sm.back().t, sm.back().cy);
            std::printf("\n  closed=%d  trigMask=0x%llx recFire=%d (lag %d -> "
                        "true %d; autoLag %d)  autoAnchor=%d autoD=(%.1f,%.1f) "
                        "autoDur=%.2f ease=%d/%.2f\n",
                        (int)L.dyn.autoClosed[i],
                        (unsigned long long)L.dyn.trigMask[i].word(0),
                        L.dyn.trigRecFire[i], L.dyn.recLag[i],
                        L.dyn.trigRecFire[i] >= 0
                            ? L.dyn.trigRecFire[i] - L.dyn.recLag[i] : -1,
                        L.dyn.autoLag[i],
                        L.dyn.autoAnchor[i], L.dyn.autoDx[i], L.dyn.autoDy[i],
                        L.dyn.autoDur[i], L.dyn.autoEase[i], L.dyn.autoErate[i]);
            const int aA = L.dyn.autoAnchor[i];
            if (aA >= 0)
                std::printf("  anchor trigger: uid=%d cx=%.1f fireT=%d delay=%d\n",
                            g_autoTrig[(size_t)aA].uid, g_autoTrig[(size_t)aA].cx,
                            g_autoTrig[(size_t)aA].fireT,
                            g_autoTrig[(size_t)aA].delay);
        }
        if (!found)
            std::printf("dyndbg: uid=%d is NOT in dyn (static grid)\n", g_dynDbg);
    }
    if (g_needUnseen) {

        for (size_t b = 0; b < g_touch.size(); ++b) {
            bool seenIt = false;
            for (size_t i = 0; i < L.dyn.objs.size() && !seenIt; ++i)
                if ((L.dyn.trigMask[i] & touchBit(b)) && L.dyn.trigRecFire[i] >= 0)
                    seenIt = true;

            if (!seenIt && !(init.trig & touchBit(b))) {

                const bool passed = g_touch[b].cx + g_touch[b].hw + 40.0 < x0;
                const bool skip = (g_needSkip & touchBit(b)).any();
                std::printf("needtrig: box=%zu cx=%.0f cy=%.0f hw=%.0f "
                            "passed=%d skipped=%d uid=%d\n",
                            b, g_touch[b].cx, g_touch[b].cy, g_touch[b].hw,
                            passed ? 1 : 0, skip ? 1 : 0, g_touch[b].uid);
                if (skip) continue;

                if (g_needDropPassed && (init.rev ? (g_touch[b].cx - g_touch[b].hw > x0) : (g_touch[b].cx + g_touch[b].hw < x0))) {
                    std::printf("needtrig: box=%zu uid=%d dropped: its x range ends behind the anchor x=%.0f (--needtrigdroppassed)\n", b, g_touch[b].uid, x0);
                    continue;
                }
                g_needTrig |= touchBit(b);

                g_outcome.needTrigMask |= touchBit(b);
                if (passed) g_outcome.needTrigPassed |= touchBit(b);
            }
        }
    }

    for (const int u : g_needTrigUids) {
        int bit = -1;
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
            if (g_touch[b].uid == u) { bit = (int)b; break; }
        if (bit < 0) {
            std::printf("needtrig-uid: uid %d is not a box of this call's window - not required\n", u);
            continue;
        }
        const TouchTrig& T = g_touch[(size_t)bit];
        if (init.trig & touchBit(bit)) {
            std::printf("needtrig-uid: uid %d (box %d) is already entered at the anchor\n", u, bit);
            continue;
        }

        const bool behind = (init.rev) ? T.cx - T.hw - 40.0 > x0
                                                        : T.cx + T.hw + 40.0 < x0;
        if (behind) {
            std::printf("needtrig-uid: uid %d (box %d, cx=%.0f) is behind the anchor x=%.0f - not "
                        "required\n", u, bit, T.cx, x0);
            continue;
        }
        g_needTrig |= touchBit(bit);
        std::printf("needtrig-uid: uid %d = box %d cx=%.0f cy=%.0f hw=%.0f - required\n", u, bit,
                    T.cx, T.cy, T.hw);
    }
    if (reachIf(reachc::noplaceturned_level, g_noPlaceFormula && std::any_of(g_rotTrig.begin(), g_rotTrig.end(), [](const RotTrig& r) { return r.frame != 0; }))) {
        for (const RotTrig& r : g_rotTrig) if (r.frame != 0) { g_npLevelUid = r.uid; g_npLevelX = r.cx; g_npLevelFrame = r.frame; break; }
    }

    if (rotQPath.empty()) rotQPath = rotQPathBeside(argv[1]);

    g_rotSpawnOnly.clear();
    if (!rotQPath.empty() && !g_rotTrig.empty() && !trigPath.empty() && !grpPath.empty()) {
        const auto* rowsS = trigRowsCached(trigPath);
        const auto* memS = groupMembersCached(grpPath);
        if (rowsS && memS) {
            g_rotSpawnOnly = rotSpawnOnly(g_rotSpawnType, *rowsS, *memS, g_touch);
            size_t nOrb = 0;
            for (const auto& kv : g_rotSpawnOnly) nOrb += kv.second.empty() ? 0 : 1;
            if (!g_rotSpawnOnly.empty()) lprintf("rotq: %zu spawn-triggered 2899 / 2900 no Spawn targets, left off the crossing walk (%zu spawned by a Toggle Orb)\n", g_rotSpawnOnly.size(), nOrb);
        }
    }
    if (!rotQPath.empty() && !g_rotTrig.empty() && !loadRotQueue(rotQPath))
        lprintf("rotq: could not read %s\n", rotQPath.c_str());

    if (g_rotQ.size() > (g_rotQ64 ? 64u : 32u)) {
        lprintf("rotq: %zu entries, but State::rotSpent is a %d-bit cursor "
                    "- entries %d+ would be consumed without being recorded. "
                    "Refusing the queue on this level.\n", g_rotQ.size(), g_rotQ64 ? 64 : 32, g_rotQ64 ? 65 : 33);
        g_rotQueue = false;
        g_rotQ.clear();
    }

    if (!g_rotQ.empty())
        for (int ch = 0; ch <= 15; ++ch)
            for (int k = g_rotQBeg[(size_t)ch]; k < g_rotQEnd[(size_t)ch]; ++k) {
                const RotQEntry& e = g_rotQ[(size_t)k];
                char b[256];

                const RotTrig* rtp = e.rotIdx >= 0 ? &g_rotTrig[(size_t)e.rotIdx] : nullptr;
                std::snprintf(b, sizeof b, "%s%d,%d,%.4f,%.4f,%d,%d,%d,%d,%d,%d,%.4f,%.4f",
                              g_outcome.rotQOrder.empty() ? "" : ";", ch, e.uid,
                              (double)e.px, (double)e.py, (int)e.swarm, (int)e.swch,
                              (int)e.chanOnly,
                              rtp ? rtp->gndDir : -1,
                              (int)e.id,
                              rtp ? (int)rtp->touch : 0, rtp ? rtp->hw : 0.0, rtp ? rtp->hh : 0.0);
                g_outcome.rotQOrder += b;
                if (g_rotQGdArray || !g_rotSpawnOnly.empty()) g_outcome.rotQOrder += e.skip ? ",1" : ",0";
            }

    g_rotQOff.assign(g_rotQ.size(), 0);
    g_rotQOn.assign(g_rotQ.size(), 0);
    g_rotTrigOff.assign(g_rotTrig.size(), 0);
    g_rotTrigOn.assign(g_rotTrig.size(), 0);
    if (g_rotQToggle) {
        auto maskFor = [](int uid, int want) {
            uint32_t m = 0;
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
                if (g_touch[b].togOn != want) continue;
                for (const TrigCtl& ct : g_touch[b].ctl)
                    if (ct.uid == uid) { m |= (uint32_t)touchBit((int)b).word(0); break; }
            }
            if (g_rotTouchOff && want == 0)
                for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
                    if (!g_touch[b].offSwitch) continue;
                    for (const auto& te : g_touch[b].togEv)
                        if (te.uid == uid && te.on == 0) { m |= (uint32_t)touchBit((int)b).word(0); break; }
                }
            return m;
        };
        for (size_t k = 0; k < g_rotQ.size(); ++k) {
            g_rotQOff[k] = maskFor(g_rotQ[k].uid, 0);
            g_rotQOn[k] = maskFor(g_rotQ[k].uid, 1);
            if (g_rotQOff[k] | g_rotQOn[k])
                lprintf("rotqtoggle: queue uid %d off=0x%x on=0x%x\n",
                            g_rotQ[k].uid, g_rotQOff[k], g_rotQOn[k]);
        }
        for (size_t k = 0; k < g_rotTrig.size(); ++k) {
            g_rotTrigOff[k] = maskFor(g_rotTrig[k].uid, 0);
            g_rotTrigOn[k] = maskFor(g_rotTrig[k].uid, 1);
        }

        g_rotQAutoTog.assign(g_rotQ.size(), {});
        for (size_t k = 0; k < g_rotQ.size(); ++k)
            for (size_t ai = 0; ai < g_autoTrig.size(); ++ai)
                for (const AutoTrig::Tog& tg : g_autoTrig[ai].tog)
                    if (tg.uid == g_rotQ[k].uid) {
                        g_rotQAutoTog[k].push_back({(int)ai, tg.on, tg.delay});
                        lprintf("rotqtoggle: queue uid %d is switched %s by the autonomous Toggle uid %d (x=%.0f, delay %.0f)\n",
                                    g_rotQ[k].uid, tg.on ? "on" : "off", g_autoTrig[ai].uid, g_autoTrig[ai].cx, tg.delay);
                    }

        g_gravOff.clear();
        for (const GravTrig& gt : g_gravTrigs) {
            GravOff go;
            go.off = maskFor(gt.uid, 0);
            go.on = maskFor(gt.uid, 1);
            for (const AutoTrig& A : g_autoTrig) {
                if (A.chan != 0) continue;
                for (const AutoTrig::Tog& tg : A.tog)
                    if (tg.uid == gt.uid) go.autoTog.push_back({A.cx, tg.on});
            }
            if (go.off | go.on || !go.autoTog.empty()) {
                lprintf("rotqtoggle: gravity trigger uid %d (x=%.0f, x%.3f): touch off=0x%x on=0x%x, %zu autonomous Toggle(s)\n", gt.uid, gt.cx, gt.mod, go.off, go.on, go.autoTog.size());
                g_gravOff[gt.uid] = go;
            }
        }
    }

    if (g_startRotChan >= 0) {
        if (g_rotQ.empty()) {
            std::printf("startrotq: no rotation queue on this level - the seed "
                        "has nothing to bind to and is ignored\n");
            g_outcome.startRotHit = 0;
            g_outcome.startRotGiven = (int)g_startRotSpent.size();
            g_outcome.startRotMiss = "(no queue)";
        } else {
            init.rotChan = (uint8_t)g_startRotChan;
            init.rotRev = (uint16_t)g_startRotRev;
            init.rotSpent = 0;
            int hit = 0;
            std::string miss;
            for (int su : g_startRotSpent) {
                bool found = false;
                for (size_t q = 0; q < g_rotQ.size() && q < 64; ++q)
                    if (g_rotQ[q].uid == su) {
                        init.rotSpent |= (uint64_t)1 << q;
                        found = true;
                        ++hit;
                        break;
                    }
                if (!found) {
                    miss += miss.empty() ? "" : ",";
                    miss += std::to_string(su);
                }
            }
            std::printf("startrotq: chan=%d rev=0x%04x spent=%d/%zu of %zu "
                        "queued%s%s\n",
                        (int)init.rotChan, (unsigned)init.rotRev, hit,
                        g_startRotSpent.size(), g_rotQ.size(),
                        miss.empty() ? "" : "  NOT IN THE QUEUE: ",
                        miss.c_str());
            g_outcome.startRotHit = hit;
            g_outcome.startRotGiven = (int)g_startRotSpent.size();
            g_outcome.startRotMiss = miss;
            if (const uint64_t byOrb = rotOrbSpent(init) & ~init.rotSpent) {
                init.rotSpent |= byOrb;
                std::printf("startrotq: %d slot(s) a Toggle Orb had spent before the anchor, 0x%llx\n", popCount64(byOrb), (unsigned long long)byOrb);
            }
        }
    }

    g_camTouchEnts.clear(); g_camTouchNew = 0; g_camTouchSpan = 2.0 * kGroupWinMargin;
    if (dp::gdcam::g_camTouchRot && g_rotQueue && g_rotTouch)
        for (size_t k = 0; k < g_rotQ.size() && k < 64; ++k) {
            const RotQEntry& e = g_rotQ[k];
            if (e.id != 2900 || e.rotIdx < 0 || !g_rotTrig[(size_t)e.rotIdx].touch) continue;
            const RotTrig& r = g_rotTrig[(size_t)e.rotIdx];
            const bool seeded = ((init.rotSpent >> k) & 1ull) != 0;
            g_camTouchEnts.push_back({r.cx, r.cy, r.hw, r.hh, seeded});
            if (!seeded) g_camTouchNew |= (uint64_t)1 << k;
        }
    if (!g_ctrlTrigs.empty()) {
        int gated = 0;
        for (const CtrlTrig& t : g_ctrlTrigs) gated += t.gated;
        std::printf("ctrlwintrig: %zu Options triggers on player 1's controls (%d touch/spawn-triggered); %s\n",
                    g_ctrlTrigs.size(), gated,
                    !g_rotTrig.empty() ? "the level turns its gameplay - not used"
                    : g_ctrlTrigFrom == std::numeric_limits<long long>::max() ? "the recorded windows stand"
                                                                              : "answering past the reach");
    }
    std::printf("level: %zu colliders, %zu portals, %zu pads, %zu orbs, "
                "%zu moving, maxX=%.0f\n",
                L.objs.size(), L.portals.size(), L.pads.size(), L.orbs.size(),
                L.dyn.size(), L.maxX);
    if (g_dynSeamCut > 0)
        std::printf("dynseam: %d moving object(s) lost their recorded rows after a gap longer than %s (a seam between attempts, by the rule; --dynseamgap/--dynseamlen, removed)\n",
                    g_dynSeamCut, "the level's length in ticks");

    if (!g_rotTrig.empty()) {
        lprintf("rotation: %zu gameplay-rotation objects (id 2900)\n",
                    g_rotTrig.size());
        for (const RotTrig& r : g_rotTrig)
            lprintf("  rot: (%.0f,%.0f) frame=%d travel=%s\n",
                        r.cx, r.cy, r.frame,
                        r.frame == 0 ? "+X" : r.frame == 1 ? "-Y"
                        : r.frame == 2 ? "-X" : "+Y");
    }

    if (!g_rotQ.empty()) {
        lprintf("rotq: %zu queued objects in %d channels\n",
                    g_rotQ.size(), g_rotQChans);
        for (int ch = 0; ch <= 15; ++ch) {
            if (g_rotQEnd[(size_t)ch] <= g_rotQBeg[(size_t)ch]) continue;
            int d = 4;
            for (const RotQEntry& e : g_rotQ)
                if (e.swarm && e.swch == ch && e.rotIdx >= 0) {
                    d = rotQDirection(g_rotTrig[(size_t)e.rotIdx].rawRot,
                                      g_rotTrig[(size_t)e.rotIdx].flipX != 0);
                    break;
                }
            lprintf("  rotq ch=%d dir=%s n=%d\n", ch,
                        d == 1 ? "y+" : d == 2 ? "y-" : d == 3 ? "x-" : "x+",
                        g_rotQEnd[(size_t)ch] - g_rotQBeg[(size_t)ch]);
            for (int k = g_rotQBeg[(size_t)ch]; k < g_rotQEnd[(size_t)ch]; ++k) {
                const RotQEntry& e = g_rotQ[(size_t)k];
                lprintf("    [%d] uid=%d ord=%d (%.0f,%.0f) swarm=%d "
                            "swch=%d chanOnly=%d gnddir=%d rev=%d\n",
                            k - g_rotQBeg[(size_t)ch], e.uid, e.ord, e.px, e.py,
                            e.swarm, e.swch, e.chanOnly,
                            e.rotIdx >= 0 ? g_rotTrig[(size_t)e.rotIdx].gndDir : -1,
                            e.rotIdx >= 0
                                ? ((unsigned)(g_rotTrig[(size_t)e.rotIdx].gndDir - 2) < 2u)
                                : 0);
            }
        }
    }

    if (L.dyn.anyAuto) {
        size_t autoN = 0, closedN = 0, closedRec = 0, lockN = 0;
        for (size_t i = 0; i < L.dyn.size(); ++i) {
            if (L.dyn.autoAnchor[i] < 0) continue;
            ++autoN;
            if (L.dyn.autoLock[i] > 0.0) ++lockN;
            if (!L.dyn.autoClosed[i]) continue;
            ++closedN;
            if (L.dyn.trigRecFire[i] >= 0) ++closedRec;
        }
        std::printf("autotrig: %zu/%zu moved objects match the closed form "
                    "(%zu of them checked against a recording, %zu follow the "
                    "player)%s\n",
                    closedN, autoN, closedRec, lockN,
                    ", --trigclosed ON");
    }

    auto rideAtAnchor = [&](uint8_t grounded, uint8_t flip, float y,
                            uint8_t& onSlope, float& slopeM, uint8_t& slopeT,
                            uint8_t& rideLanded) {
        if (!grounded) return;
        const double pH = init.mini ? kMiniHalf : kCubeHalf;
        for (const Obj& sp : L.slopes) {
            const double sx0 = sp.cx - sp.hw, sx1 = sp.cx + sp.hw;
            const double m = (sp.sy1 - sp.sy0) / (sx1 - sx0);
            if (m == 0.0) continue;

            const double mEff = flip ? -m : m;
            const double xr0 =
                x0 + (mEff > 0 ? slopeXOffset(m, pH) : -slopeXOffset(m, pH));
            if (xr0 < sx0 || xr0 > sx1 + 1.5) continue;
            const double top =
                sp.sy0 + m * (std::min(xr0, sx1) - sx0) + (flip ? -pH : pH);
            if (std::fabs((double)y - top) > 0.6) continue;
            onSlope = 1;
            slopeM = (float)m;

            slopeT = 24;

            rideLanded = 1;
            break;
        }
    };
    rideAtAnchor(init.grounded, init.flip, init.y,
                 init.onSlope, init.slopeM, init.slopeT, init.rideLanded);
    if (init.dual)
        rideAtAnchor(init.grounded2, init.flip2, init.y2,
                     init.onSlope2, init.slopeM2, init.slopeT2,
                     init.rideLanded2);

    if (init.onSlope) init.rideLanded = 1;
    if (init.dual && init.onSlope2) init.rideLanded2 = 1;

    if (g_anchorRide && t0 > 0) {
        constexpr int kRideAgeLag = 1;
        auto histVal = [&](const char* name) {
            for (const auto& h : payloadHist) if (h.first == name) return h.second;
            return -1;
        };
        const int on = histVal("slopeOn"), under = histVal("slopeUnder");
        const int uid = histVal("slopeUid"), age = histVal("slopeAge");
        const int landed = histVal("slopeLanded");
        const Obj* ramp = nullptr;

        const Level& RL = (init.frame != 0) ? frameLevel(L, (int)init.frame) : L;
        if (uid >= 0) {
            for (const Obj& sp : RL.slopes)
                if (sp.uid == uid) { ramp = &sp; break; }
            if (!ramp)
                for (const Obj& o : RL.dyn.objs)
                    if (o.slope && o.uid == uid) { ramp = &o; break; }
        }
        const double m = (ramp && ramp->hw > 0.0)
            ? (ramp->sy1 - ramp->sy0) / (2.0 * ramp->hw) : 0.0;
        const char* skip = nullptr;
        if (!g_ownsHist || histVersion < 4) skip = "no version-4 hist payload";
        else if (on != 1) skip = on == 0 ? "off a ramp (slopeOn=0)" : "slopeOn not said";
        else if (under < 0 || age < 0) skip = "slopeUnder / slopeAge not said";
        else if (!ramp) skip = "the uid is not a ramp in this level";
        else if (m == 0.0) skip = "the ramp is flat";
                else if (under == 0 && landed < 0) skip = "slopeLanded not said";
        else if (under == 0 && init.mode == 4) skip = "a floor ride on a wave";
        if (skip) {
            std::printf("anchorride: nothing seeded, %s (slopeOn=%d slopeUnder=%d "
                        "slopeUid=%d slopeAge=%d slopeLanded=%d)\n",
                        skip, on, under, uid, age, landed);
        } else {
            const int A = std::max(0, age - kRideAgeLag);
            const int wasOn = init.onSlope, wasT = init.slopeT;
            const char* regime = nullptr;
            if (under == 1) {
                regime = "underside";
                init.onSlope = 0; init.slopeT = 0; init.rideLanded = 0; init.slopeM = 0.f;
                init.seatT = 0;
                init.ceilT = (uint8_t)std::min(200, A + 1);
                init.ceilM4 = (uint8_t)std::min<long>(255, std::lround(std::fabs(m) * 4.0));
                init.ceilMode = init.mode;
                g_seedUnderUid = uid; g_seedUnderT = t0;
            } else if (landed == 1) {
                regime = "floor-landed";
                init.onSlope = 1;
                init.slopeT = (uint8_t)std::min(24, A);
                init.rideLanded = 1;
                init.slopeM = (float)m;
                init.slopeUid0 = uid;
                init.slopeUidNow = uid;
                init.seatT = 0;
                init.ceilT = 0; init.ceilM4 = 0;
            } else {
                regime = "floor-seat";
                init.onSlope = 0; init.slopeT = 0; init.rideLanded = 0; init.slopeM = 0.f;
                init.seatT = (uint8_t)std::min(24, A + 1);
                init.ceilT = 0; init.ceilM4 = 0;
            }
            std::printf("anchorride: %s uid=%d m=%.4f ceilRamp=%d flip=%d mode=%d "
                        "slopeAge=%d A=%d slopeLanded=%d -> onSlope=%d slopeT=%d "
                        "rideLanded=%d slopeM=%.4f seatT=%d ceilT=%d ceilM4=%d ceilMode=%d "
                        "(the geometric guess had onSlope=%d slopeT=%d)\n",
                        regime, uid, m, slopeIsCeiling(ramp->slopeDir) ? 1 : 0,
                        (int)init.flip, (int)init.mode, age, A, landed,
                        (int)init.onSlope, (int)init.slopeT, (int)init.rideLanded,
                        (double)init.slopeM, (int)init.seatT, (int)init.ceilT,
                        (int)init.ceilM4, (int)init.ceilMode, wasOn, wasT);
        }
    }

    if (g_seedSlope2 && t0 > 0 && init.dual) {
        constexpr int kRideAgeLag2 = 1;
        auto histVal2 = [&](const char* name) {
            for (const auto& h : payloadHist) if (h.first == name) return h.second;
            return -1;
        };
        const int on = histVal2("slopeOn2"), under = histVal2("slopeUnder2");
        const int uid = histVal2("slopeUid2"), age = histVal2("slopeAge2");
        const int landed = histVal2("slopeLanded2");
        const Obj* ramp = nullptr;
        const Level& RL2 = (init.frame != 0) ? frameLevel(L, (int)init.frame) : L;
        if (uid >= 0) {
            for (const Obj& sp : RL2.slopes)
                if (sp.uid == uid) { ramp = &sp; break; }
            if (!ramp)
                for (const Obj& o : RL2.dyn.objs)
                    if (o.slope && o.uid == uid) { ramp = &o; break; }
        }
        const double m2 = (ramp && ramp->hw > 0.0) ? (ramp->sy1 - ramp->sy0) / (2.0 * ramp->hw) : 0.0;
        const char* skip = nullptr;
        if (!g_ownsHist || histVersion < 11) skip = "no version-11 hist payload";
        else if (on != 1) skip = on == 0 ? "off a ramp (slopeOn2=0)" : "slopeOn2 not said";
        else if (under < 0 || age < 0) skip = "slopeUnder2 / slopeAge2 not said";
        else if (!ramp) skip = "the uid is not a ramp in this level";
        else if (m2 == 0.0) skip = "the ramp is flat";
        else if (under == 0 && landed < 0) skip = "slopeLanded2 not said";
        else if (init.mode2 == 4) skip = "a floor ride on a wave";
        if (skip) {
            std::printf("seedslope2: nothing seeded, %s (slopeOn2=%d slopeUnder2=%d slopeUid2=%d slopeAge2=%d slopeLanded2=%d)\n", skip, on, under, uid, age, landed);
        } else {
            const int A = std::max(0, age - kRideAgeLag2);
            const int wasOn = init.onSlope2, wasT = init.slopeT2;
            const char* regime = nullptr;
            if (under == 1) {

                regime = "underside";
                init.onSlope2 = 0; init.slopeT2 = 0; init.rideLanded2 = 0; init.slopeM2 = 0.f;
                init.seatT2 = 0;
                init.ceilT2 = (uint8_t)std::min(200, A + 1);
                init.ceilM42 = (uint8_t)std::min<long>(255, std::lround(std::fabs(m2) * 4.0));
                if (init.ceilMode == 0) init.ceilMode = init.mode2;
                g_seedUnderUid2 = uid; g_seedUnderT2 = t0;
            } else if (landed == 1) {
                regime = "floor-landed";
                init.onSlope2 = 1; init.slopeT2 = (uint8_t)std::min(24, A); init.rideLanded2 = 1; init.slopeM2 = (float)m2;
                init.slopeUid02 = uid; init.slopeUidNow2 = uid; init.seatT2 = 0; init.ceilT2 = 0; init.ceilM42 = 0;
            } else {
                regime = "floor-seat";
                init.onSlope2 = 0; init.slopeT2 = 0; init.rideLanded2 = 0; init.slopeM2 = 0.f;
                init.seatT2 = (uint8_t)std::min(24, A + 1); init.ceilT2 = 0; init.ceilM42 = 0;
            }
            std::printf("seedslope2: %s uid=%d m=%.4f slopeAge2=%d A=%d slopeLanded2=%d -> onSlope2=%d slopeT2=%d rideLanded2=%d slopeM2=%.4f seatT2=%d (the geometric guess had onSlope2=%d slopeT2=%d)\n",
                        regime, uid, m2, age, A, landed, (int)init.onSlope2, (int)init.slopeT2, (int)init.rideLanded2, (double)init.slopeM2, (int)init.seatT2, wasOn, wasT);
        }
    }

    if (t0 > 0) {
        const int t1 = (int)t0 + 1;
        const double half = playerHalf(init.mode, init.mini != 0);
        auto over = [&](double bx, double by, double hw, double hh) {
            return init.frame == 0 && std::fabs(x0World - bx) <= hw + half
                   && std::fabs((double)init.y - by) <= hh + half;
        };
        for (const FlipHeadBox& b : g_flipHeadBoxes) {
            if (rideStage(b, t1) != 1) continue;
            double bx, by;
            flipHeadAt(b, t1, bx, by);
            const bool on = over(bx, by, b.hw, b.hh);
            if (on) init.fgArm = (uint8_t)kArmTicks;
            lprintf("ridebox: anchor t=%lld inside fliphead uid %d's ride - %s "
                        "(box %.2f,%.2f, frame %d)\n", t0, b.uid,
                        on ? "riding with it, armed" : "not overlapping it, unarmed", bx, by,
                        (int)init.frame);
        }
        for (const ArmBox& b : g_armBoxes) {
            if (rideStage(b, t1) != 1) continue;
            double bx, by;
            armBoxAt(b, t1, bx, by);
            const bool on = over(bx, by, b.hw, b.hh);
            if (on && init.armT >= (uint8_t)kArmTicks) init.armT = 0;
            lprintf("ridebox: anchor t=%lld inside ceilarm uid %d's ride - %s "
                        "(box %.2f,%.2f, frame %d, armT %d)\n", t0, b.uid,
                        on ? "riding with it, armed" : "not overlapping it, unarmed", bx, by,
                        (int)init.frame, (int)init.armT);
        }
    }
    double goalX = L.maxX + 60.0;

    if (g_goalGd && g_endPortalX > 0.0 && !g_endPortalFlipX) {
        const double zoom = camScaleAt(g_endPortalX - 300.0, (double)kDx, -1);
        const double gdGoal = g_endPortalX - 300.0 / (zoom > 0.0 ? zoom : 1.0);
        std::printf("goalgd: end portal x %.2f, zoom %.3f -> goal %.2f (L.maxX + 60 = %.2f)\n",
                    g_endPortalX, zoom, gdGoal, goalX);
        goalX = gdGoal;
    }

    const uint32_t coinAll = g_coinRoute && !L.coins.empty()
        ? (uint32_t)((1u << L.coins.size()) - 1u) : 0u;
    if (g_coinRoute) {
        if (L.coins.size() > 8) {
            std::printf("coins: %zu is more than the 8 the mask holds -- "
                        "routing disabled\n", L.coins.size());
        } else if (L.coins.empty()) {
            std::printf("coins: none in this level\n");
        } else {
            std::printf("coins: %zu to collect, mask 0x%x\n",
                        L.coins.size(), coinAll);
            for (size_t i = 0; i < L.coins.size(); ++i)
                std::printf("  coin %zu: (%.0f,%.0f) box %.1fx%.1f\n", i,
                            L.coins[i].cx, L.coins[i].cy,
                            L.coins[i].hw * 2, L.coins[i].hh * 2);
        }
    }
    const bool coinOn = coinAll != 0 && L.coins.size() <= 8;

    const bool gatesOn = coinOn || g_worldGates;

    std::vector<CoinCountReq> coinReq;
    if (coinOn) {
        for (const TouchTrig& T : g_touch) {
            if (T.count < 0 || T.cmode != 2) continue;
            for (const TrigCtl& c : T.ctl) {
                int ci = -1;
                for (size_t i = 0; i < L.coins.size(); ++i)
                    if (L.coins[i].uid == c.uid) { ci = (int)i; break; }
                if (ci < 0) continue;
                const double reach = L.coins[(size_t)ci].hh + 15.0;
                if (std::fabs((double)c.dy) <= reach) continue;
                coinReq.push_back({T.item, T.count, ci});
                std::printf("coins: coin %d needs item %d to reach %d before it"
                            " (uid %d moves it %.0f px, reach %.0f)\n",
                            ci, T.item, T.count, c.uid, (double)c.dy, reach);
            }
        }
    }

    std::unordered_map<int, TouchMask> itemBits;
    std::vector<std::vector<std::pair<int, int>>> bitItemGive(g_touch.size());

    struct TapGive {
        TouchMask bit{};
        int item = 0, per = 0;
        double armX = 0.0, closeX = 1e18;

        int armChan = 0, closeChan = 0;
        double armY = 0.0, closeY = 0.0;

        TouchMask armBy{};

        bool closeBox = false;
        double closeHw = 0.0, closeHh = 0.0;
        int closeUid = -1;
        int by = 1;
    };
    TapGive tapGive;

    std::vector<TapGive> tapExtra;

    std::unordered_set<int> multiCountItems;
    for (const auto& tb : g_touch)
        if (tb.count >= 2 && tb.item != 0) multiCountItems.insert(tb.item);
    if (gatesOn && !g_itemGiver.empty()) {
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            std::vector<std::pair<int, int>>& v = bitItemGive[b];
            for (const TrigCtl& c : g_touch[b].ctl) {
                const auto gi = g_itemGiver.find(c.uid);
                if (gi == g_itemGiver.end()) continue;

                bool isPickup = false;
                for (const auto& col : g_collect)
                    if (col.uid == c.uid) { isPickup = true; break; }
                if (isPickup) continue;
                bool seen = false;
                for (auto& p : v)
                    if (p.first == gi->second) { ++p.second; seen = true; break; }
                if (!seen) v.push_back({gi->second, 1});
            }
            if (g_touch[b].tap && v.size() == 1
                && (g_touch[b].tapCloseX < 1e17 || (g_touch[b].armBy) || multiCountItems.count(v[0].first))) {
                if (!tapGive.bit) {
                    tapGive.bit = touchBit((int)b);
                    tapGive.armBy = g_touch[b].armBy;
                    tapGive.item = v[0].first;
                    tapGive.per = v[0].second;
                    tapGive.armX = g_touch[b].cx;
                    tapGive.armY = g_touch[b].cy;
                    tapGive.armChan = g_touch[b].tapChan;
                    tapGive.closeX = g_touch[b].tapCloseX;
                    tapGive.closeY = g_touch[b].tapCloseY;
                    tapGive.closeChan = g_touch[b].tapCloseChan;
                    tapGive.closeBox = g_touch[b].tapCloseTouch
                                       && g_touch[b].tapCloseX < 1e17;
                    tapGive.closeHw = g_touch[b].tapCloseHw;
                    tapGive.closeHh = g_touch[b].tapCloseHh;
                    tapGive.closeUid = g_touch[b].tapCloseUid;
                    tapGive.by = g_touch[b].tapBy;
                    lprintf("items: tap %zu uid %d gives item %d x%d PER PRESS,"
                                " open from (%.0f,%.0f) on channel %d to the Stop at"
                                " (%.0f,%.0f) on channel %d\n", b, g_touch[b].uid,
                                tapGive.item, tapGive.per, tapGive.armX, tapGive.armY,
                                tapGive.armChan, tapGive.closeX, tapGive.closeY,
                                tapGive.closeChan);
                    if (tapGive.closeBox)
                        lprintf("items: --tapclosebox: the Stop uid %d is a touch box "
                                    "%.1fx%.1f, and shuts the window on the first tick the "
                                    "player's rect overlaps it\n", tapGive.closeUid,
                                    2.0 * tapGive.closeHw, 2.0 * tapGive.closeHh);
                    v.clear();
                    continue;
                }
                if (tapExtra.size() < 3 && tapExtra.size() + 1 < (size_t)g_tap2Max) {
                    TapGive g;
                    g.bit = touchBit((int)b);
                    g.armBy = g_touch[b].armBy;
                    g.item = v[0].first;
                    g.per = v[0].second;
                    g.armX = g_touch[b].cx;
                    g.armY = g_touch[b].cy;
                    g.armChan = g_touch[b].tapChan;
                    g.closeX = g_touch[b].tapCloseX;
                    g.closeY = g_touch[b].tapCloseY;
                    g.closeChan = g_touch[b].tapCloseChan;
                    g.closeBox = g_touch[b].tapCloseTouch && g_touch[b].tapCloseX < 1e17;
                    g.closeHw = g_touch[b].tapCloseHw;
                    g.closeHh = g_touch[b].tapCloseHh;
                    g.closeUid = g_touch[b].tapCloseUid;
                    g.by = g_touch[b].tapBy;
                    tapExtra.push_back(g);
                    lprintf("items: --tap2: tap %zu uid %d is counting tap #%zu, gives item %d x%d PER PRESS,"
                                " open from (%.0f,%.0f) on channel %d to the Stop at (%.0f,%.0f) on channel %d\n", b,
                                g_touch[b].uid, tapExtra.size() + 1, g.item, g.per, g.armX, g.armY, g.armChan,
                                g.closeX, g.closeY, g.closeChan);
                    v.clear();
                    continue;
                }
                lprintf("items: tap %zu uid %d also counts presses -- only one"
                            " is held per call, so it gives once\n", b,
                            g_touch[b].uid);
            }
            for (const auto& p : v) itemBits[p.first] |= touchBit((int)b);
            if (!v.empty()) {
                std::printf("items: box %zu uid %d (x=%.0f) gives", b,
                            g_touch[b].uid, g_touch[b].cx);
                for (const auto& p : v)
                    std::printf(" item %d x%d", p.first, p.second);
                std::printf("\n");
            }
        }
    }

    if (tapGive.closeBox && t0 > 0 && g_touchEnteredGiven) {
        const auto et = g_touchEnteredT.find(tapGive.closeUid);
        if (et != g_touchEnteredT.end() && et->second > 0 && (long long)et->second <= t0) {
            init.taps = 0x40;
            lprintf("items: --tapclosebox: the Stop uid %d was entered at t=%d <= t0, so "
                        "the window starts shut\n", tapGive.closeUid, et->second);
        }
    }

    auto chainItems = [&itemBits, &bitItemGive](TouchMask trig, int item) -> int {
        const auto mi = itemBits.find(item);
        if (mi == itemBits.end() || !(trig & mi->second)) return 0;
        int add = 0;
        for (size_t b = 0; b < bitItemGive.size(); ++b) {
            if (!(trig & touchBit((int)b))) continue;
            for (const auto& p : bitItemGive[b])
                if (p.first == item) add += p.second;
        }
        return add;
    };

    TouchMask tapGateBits{};

    std::vector<TouchMask> tapExtraGate(tapExtra.size(), TouchMask{});
    for (size_t e = 0; e < tapExtra.size(); ++e)
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
            if (g_touch[b].count >= 0 && !g_touch[b].tap && g_touch[b].item == tapExtra[e].item)
                tapExtraGate[e] |= touchBit((int)b);

    std::vector<int> tapExtraCap(tapExtra.size(), 0x3f);
    for (size_t e = 0; e < tapExtra.size(); ++e) {
        int mx = 0;
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
            if (g_touch[b].count >= 0 && !g_touch[b].tap && g_touch[b].item == tapExtra[e].item) mx = std::max(mx, g_touch[b].count);
        if (mx > 0) tapExtraCap[e] = std::min(0x3f, mx + 1);
    }
    std::vector<TouchMask> coinEnable(L.coins.size(), TouchMask{});
    if (gatesOn)
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            const TouchTrig& T = g_touch[b];
            if (T.count < 0 || T.cmode != 3) continue;
            if (tapGive.bit && T.item == tapGive.item) tapGateBits |= touchBit((int)b);
            if (!coinOn) continue;
            for (const TrigCtl& c : T.ctl)
                for (size_t ci = 0; ci < L.coins.size(); ++ci)
                    if (L.coins[ci].uid == c.uid && !(coinEnable[ci] & touchBit((int)b))) {
                        coinEnable[ci] |= touchBit((int)b);
                        std::printf("coins: coin %zu is switched on by Item Compare uid %d"
                                    " (item %d at least %d)\n",
                                    ci, T.uid, T.item, T.count);
                    }
        }

    if (coinOn)
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
            if (g_touch[b].tap) continue;
            if (g_touch[b].count >= 0 && !(g_touch[b].armBy)) continue;
            for (const int u : g_touch[b].togOnUids)
                for (size_t ci = 0; ci < L.coins.size(); ++ci)
                    if (L.coins[ci].uid == u
                        && !(coinEnable[ci] & touchBit((int)b))) {
                        coinEnable[ci] |= touchBit((int)b);
                        std::printf("coins: coin %zu is switched on by the Toggle in"
                                    " touch box uid %d's chain\n", ci, g_touch[b].uid);
                    }
        }

    std::vector<uint8_t> coinAnyFrame(L.coins.size(), 0);
    for (size_t ci = 0; ci < L.coins.size(); ++ci) {
        if (!coinEnable[ci]) continue;
        bool moved = false;
        for (size_t b = 0; b < g_touch.size() && !moved; ++b)
            for (const TrigCtl& c : g_touch[b].ctl)
                if (c.uid == L.coins[ci].uid
                    && (c.dx != 0.f || c.dy != 0.f || c.durTicks != 0.0
                        || c.lockTicks != 0.0 || c.lockYTicks != 0.0 || c.tmode != 0)) {
                    moved = true;
                    break;
                }
        if (moved) continue;
        coinAnyFrame[ci] = 1;
        std::printf("coins: coin %zu never moves, so it is collected in any frame\n", ci);
    }

    bool haveCmpGate = false;
    for (const TouchTrig& T : g_touch)
        if (T.count >= 0 && T.cmode == 3) haveCmpGate = true;

    bool tapDisarmBox = false;
    if (!gatesOn)
        for (const TouchTrig& T : g_touch)
            if (T.tap) tapDisarmBox = true;
    bool tapSole = tapGive.bit.any() && !itemBits.count(tapGive.item);
    for (const auto& col : g_collect)
        if (col.item == tapGive.item) tapSole = false;

    int chanDir[16];
    for (int ch = 0; ch < 16; ++ch) {
        chanDir[ch] = 4;
        for (const RotQEntry& e : g_rotQ)
            if (e.swarm && e.swch == ch && e.rotIdx >= 0) {
                chanDir[ch] = rotQDirection(g_rotTrig[(size_t)e.rotIdx].rawRot,
                                            g_rotTrig[(size_t)e.rotIdx].flipX != 0);
                break;
            }
    }
    const bool tapQueue = g_rotQueue && !g_rotQ.empty();
    auto reachedOn = [&chanDir](int ch, double wx, double wy, double px, double py) {
        switch (chanDir[ch & 15]) {
            case 1: return wy >= py;
            case 2: return wy <= py;
            case 3: return wx <= px;
            default: return wx >= px;
        }
    };

    uint8_t gatedMask = 0;
    std::vector<double> tapMissX(L.coins.size(), 0.0), tapMissY(L.coins.size(), 0.0);
    if (tapGive.bit)
        for (size_t ci = 0; ci < L.coins.size(); ++ci) {
            if (!(coinEnable[ci] & tapGateBits) || ((g_coinSkip >> ci) & 1)) continue;
            const Obj& c = L.coins[ci];
            const int d = chanDir[tapGive.closeChan & 15];

            if (!reachedOn(tapGive.closeChan, c.cx, c.cy, tapGive.closeX, tapGive.closeY))
                continue;
            gatedMask |= (uint8_t)(1u << ci);
            const double m = 15.0;
            tapMissX[ci] = d == 3 ? c.cx - c.hw - m : (d == 1 || d == 2) ? c.cx : c.cx + c.hw + m;
            tapMissY[ci] = d == 1 ? c.cy + c.hh + m : d == 2 ? c.cy - c.hh - m : c.cy;
        }

    if (tapGive.bit && tapSole)
        for (size_t ci = 0; ci < L.coins.size(); ++ci) {
            const TouchMask gates = coinEnable[ci] & tapGateBits;
            if (!gates || ((g_coinSkip >> ci) & 1)) continue;
            int need = 1 << 30;
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
                if (gates & touchBit((int)b)) need = std::min(need, g_touch[b].count);
            const bool miss = ((gatedMask >> ci) & 1) != 0;
            char e[224];
            std::snprintf(e, sizeof e, "%s%d,%d,%.3f,%.3f,%d,%d,%d,%d,%.3f,%.3f",
                          g_outcome.coinGates.empty() ? "" : ";", L.coins[ci].uid,
                          tapGive.closeChan, tapGive.closeX, tapGive.closeY,
                          chanDir[tapGive.closeChan & 15], tapGive.item, need,
                          miss ? 1 : 0, tapMissX[ci], tapMissY[ci]);
            g_outcome.coinGates += e;
        }
    auto passedOn = [&](const State& st, int frame, int ch, double wx, double wy,
                        double px, double py) {

        if (!tapQueue) return ch == 0 && frame == 0 && wx > px;
        if ((st.rotChan & 15) == (ch & 15) && reachedOn(ch, wx, wy, px, py)) return true;
        const int beg = g_rotQBeg[(size_t)(ch & 15)], end = g_rotQEnd[(size_t)(ch & 15)];
        for (int k = beg; k < end && k < 32; ++k)
            if (((st.rotSpent >> k) & 1ull)
                && reachedOn(ch, g_rotQ[(size_t)k].px, g_rotQ[(size_t)k].py, px, py))
                return true;
        return false;
    };

    auto itemGates = [&](State& ks, uint8_t prevAction, int input, const StepCtx& K,
                         int gframe, double px, double py, double ph, long long t) {

        if ((gframe == 0
             && (!g_collect.empty() || !itemBits.empty() || tapGive.bit || tapDisarmBox))
            || (gframe != 0 && haveCmpGate)) {
            for (size_t ii = 0; gframe == 0 && ii < g_collect.size() && ii < 16; ++ii) {
                const uint16_t ibit = (uint16_t)(1u << ii);
                if (ks.items & ibit) continue;
                const Collectible& C = g_collect[ii];
                if (std::fabs(px - C.cx) <= C.hw + ph - kCoinMargin
                    && std::fabs(py - C.cy) <= C.hh + ph - kCoinMargin) {

                    if (g_coinDbgT >= 0 && !g_itemSaid[ii]) {
                        g_itemSaid[ii] = 1;
                        std::printf("itemcollect: t=%lld item=%d uid=%d"
                                    " player=(%.3f,%.3f) obj=(%.3f,%.3f)"
                                    " |dx|=%.3f |dy|=%.3f bound=(%.3f,%.3f)"
                                    " mode=%d mini=%d\n",
                                    (long long)t, C.item, C.uid, px, py,
                                    C.cx, C.cy, std::fabs(px - C.cx),
                                    std::fabs(py - C.cy),
                                    C.hw + ph - kCoinMargin,
                                    C.hh + ph - kCoinMargin,
                                    (int)ks.mode, (int)ks.mini);
                    }
                    ks.items |= ibit;
                }
            }
            if (K.trigs)
                for (const auto& tb : *K.trigs) {
                    const TouchTrig* T = tb.first;
                    if (T->count < 0 || (ks.trig & tb.second)) continue;
                    if (T->tap) continue;

                    if (T->armBy && !(ks.trig & T->armBy)) continue;
                    if (gframe != 0 && T->cmode != 3) continue;
                    int n = 0;
                    for (const auto& ib : g_itemBase)
                        if (ib.first == T->item) n += ib.second;
                    const int nBase = n;
                    for (size_t ii = 0; ii < g_collect.size() && ii < 16; ++ii)
                        if ((ks.items & (uint16_t)(1u << ii))
                            && g_collect[ii].item == T->item)
                            ++n;

                    n += chainItems(ks.trig, T->item);

                    if (tapGive.bit && T->item == tapGive.item)
                        n += (int)(ks.taps & 0x3f) * tapGive.per;

                    for (size_t e = 0; e < tapExtra.size(); ++e)
                        if (T->item == tapExtra[e].item)
                            n += (int)(ks.tapsX[e] & 0x3f) * tapExtra[e].per;

                    const bool hit = T->cmode == 3 ? (n >= T->count)
                                   : T->cmode == 1 ? (n > T->count)
                                   : T->cmode == 2 ? (n < T->count)
                                   : (nBase <= T->count && T->count <= n);

                    if (g_coinDbgT >= 0 && T->count >= 0 && !T->tap) {
                        const int bi = touchBitIndex(tb.second);
                        const int key = std::min(n, 60) + 1;
                        if (bi >= 0 && bi < kTouchBits
                            && g_countSaid[bi].load() < key) {
                            g_countSaid[bi].store(key);
                            std::printf("countgate: t=%lld bit=%d uid=%d id=%d "
                                        "item=%d cmode=%d need=%d n=%d base=%d "
                                        "px=%.1f hit=%d\n",
                                        (long long)t, bi, T->uid, T->id,
                                        T->item, T->cmode, T->count, n, nBase,
                                        px, hit ? 1 : 0);
                        }
                    }
                    if (!hit) continue;

                    if (T->id == 1811 && px < T->cx) continue;
                    ks.trig |= tb.second;
                    ks.trigT = (int32_t)t;
                    const int b = touchBitIndex(tb.second);
                    if (g_touchFireT[b] < 0) g_touchFireT[b] = (int)t;
                    ks.fireB[b] = (uint16_t)t;
                }
        }

        int tapIn = input;
        uint8_t tapPrev = prevAction;
        double tapPx = px;
        if (g_p2Taps && g_twoPlayer) {
            if (g_swapBodies) {
                tapPx = px + (double)ks.dx2;
            } else {
                tapIn = secondLevelAt(t);
                tapPrev = (uint8_t)secondLevelAt(t - 1);
            }
        }

        const ButtonEdges be = g_tapByPlayer ? buttonEdges(input, (int)prevAction, t) : ButtonEdges{};
        if (g_tapByPlayer) tapPx = (g_twoPlayer && g_swapBodies) ? px + (double)ks.dx2 : px;
        if (K.trigs && (g_tapByPlayer ? be.press != 0 : (tapIn && !tapPrev)) && gframe == 0)
            for (const auto& tb : *K.trigs) {
                const TouchTrig* T = tb.first;
                if (!T->tap || (ks.trig & tb.second) || (g_tapByPlayer && !(be.press & T->tapBy))) continue;

                if (T->armBy ? !(ks.trig & T->armBy) : (tapPx <= T->cx)) continue;
                ks.trig |= tb.second;
                ks.trigT = (int32_t)t;
                const int b = touchBitIndex(tb.second);
                if (g_touchFireT[b] < 0) g_touchFireT[b] = (int)t;
                ks.fireB[b] = (uint16_t)t;
            }

        if (tapGive.bit) {
            if (ks.trig & tapGateBits) {
                ks.taps = 0;
            } else {
                double wx = 0.0, wy = 0.0;
                fromFrame(gframe, (double)ks.xAbs, (double)ks.y, wx, wy);
                uint8_t tp = ks.taps;
                const bool armed =
                    (tp & 0x80) != 0
                    || (tapGive.armBy ? (bool)(ks.trig & tapGive.armBy)
                                      : passedOn(ks, gframe, tapGive.armChan, wx, wy,
                                                 tapGive.armX, tapGive.armY));

                bool boxShut = false;
                if (tapGive.closeBox && armed && gframe == 0) {
                    const double half = playerHalf(ks.mode, ks.mini != 0);
                    const double preY = (!ks.dual && g_preBtnSet) ? g_preBtnY : wy;
                    boxShut = std::fabs(wx - tapGive.closeX) <= tapGive.closeHw + half
                              && (std::fabs(wy - tapGive.closeY) <= tapGive.closeHh + half
                                  || std::fabs(preY - tapGive.closeY) <= tapGive.closeHh + half);
                }
                const bool shut =
                    (tp & 0x40) != 0 || boxShut
                    || (!tapGive.closeBox && armed && tapGive.closeX < 1e17
                        && (tapGive.armBy ? (gframe == 0 && wx > tapGive.closeX)
                                          : passedOn(ks, gframe, tapGive.closeChan, wx, wy,
                                                     tapGive.closeX, tapGive.closeY)));
                if (shut) {
                    tp = 0x40;
                } else if (armed) {
                    tp |= 0x80;
                    if ((g_tapByPlayer ? (be.press & tapGive.by) != 0 : (input && !prevAction)) && (tp & 0x3f) < 0x3f) ++tp;
                }
                ks.taps = tp;
            }
        }

        for (size_t e = 0; e < tapExtra.size(); ++e) {
            const TapGive& g = tapExtra[e];
            if (ks.trig & tapExtraGate[e]) {
                ks.tapsX[e] = 0;
                continue;
            }
            double wx = 0.0, wy = 0.0;
            fromFrame(gframe, (double)ks.xAbs, (double)ks.y, wx, wy);
            uint8_t tp = ks.tapsX[e];
            const bool armed =
                (tp & 0x80) != 0
                || (g.armBy ? (bool)(ks.trig & g.armBy)
                            : passedOn(ks, gframe, g.armChan, wx, wy, g.armX, g.armY));
            bool boxShut = false;
            if (g.closeBox && armed && gframe == 0) {
                const double half = playerHalf(ks.mode, ks.mini != 0);
                const double preY = (!ks.dual && g_preBtnSet) ? g_preBtnY : wy;
                boxShut = std::fabs(wx - g.closeX) <= g.closeHw + half
                          && (std::fabs(wy - g.closeY) <= g.closeHh + half
                              || std::fabs(preY - g.closeY) <= g.closeHh + half);
            }
            const bool shut =
                (tp & 0x40) != 0 || boxShut
                || (!g.closeBox && armed && g.closeX < 1e17
                    && (g.armBy ? (gframe == 0 && wx > g.closeX)
                                : passedOn(ks, gframe, g.closeChan, wx, wy, g.closeX, g.closeY)));
            if (shut) {
                tp = 0x40;
            } else if (armed) {
                tp |= 0x80;
                if ((g_tapByPlayer ? (be.press & g.by) != 0 : (input && !prevAction)) && (tp & 0x3f) < tapExtraCap[e]) ++tp;
            }
            ks.tapsX[e] = tp;
        }
    };

    const auto revPast = [&](double cx) {
        for (const std::vector<Obj>* v : {&L.orbs, &L.pads, &L.dyn.objs})
            for (const Obj& o : *v)
                if (o.rev != 0 && o.cx > cx) return true;
        return false;
    };
    std::vector<uint8_t> coinPruneOk(L.coins.size(), 0);
    if (coinOn) {
        for (size_t ci = 0; ci < L.coins.size(); ++ci) {
            const double past = L.coins[ci].cx + L.coins[ci].hw + 40.0;
            if (revPast(L.coins[ci].cx)) {
                std::printf("coins: coin %zu at x=%.0f -- something past it turns "
                            "the player round, so passing it says nothing (no "
                            "miss prune)\n", ci, L.coins[ci].cx);

                g_outcome.coinNoPrune += (g_outcome.coinNoPrune.empty() ? "" : ";")
                                         + std::to_string(L.coins[ci].uid);
                continue;
            }
            if (g_rotTrig.empty()) { coinPruneOk[ci] = 1; continue; }
            size_t idx = g_rotTrig.size();
            for (size_t j = 0; j < g_rotTrig.size(); ++j)
                if (g_rotTrig[j].cx > L.coins[ci].cx) { idx = j; break; }
            double minRe = 1e18;
            for (size_t j = idx; j < g_rotTrig.size(); ++j)
                if (g_rotTrig[j].frame == 0)
                    minRe = std::min(minRe, g_rotTrig[j].cx);
            coinPruneOk[ci] = (minRe > past) ? (uint8_t)1 : (uint8_t)0;
            if (!coinPruneOk[ci])
                g_outcome.coinNoPrune += (g_outcome.coinNoPrune.empty() ? "" : ";")
                                         + std::to_string(L.coins[ci].uid);
            if (!g_rotTrig.empty())
                std::printf("coins: coin %zu at x=%.0f -- the frame returns to 0"
                            " next at x=%.0f, %s\n", ci, L.coins[ci].cx,
                            minRe > 1e17 ? -1.0 : minRe,
                            coinPruneOk[ci] ? "so passing it is final"
                                            : "which is BEHIND it, so passing it "
                                              "says nothing (no miss prune)");
        }
    }

    std::vector<CoinOnGate> coinGate;

    if (coinOn) {
        for (size_t ci = 0; ci < L.coins.size(); ++ci) {
            if (!coinPruneOk[ci]) continue;
            CoinOnGate g{(int)ci, {}};
            for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b) {
                if (g_touch[b].togOn != 1) continue;
                bool hits = false;
                for (const TrigCtl& c : g_touch[b].ctl)
                    if (c.uid == L.coins[ci].uid) { hits = true; break; }
                if (!hits) continue;
                g.ons.push_back({touchBit((int)b),
                                 g_touch[b].cx + g_touch[b].hw + 15.0});
            }
            if (g.ons.empty()) continue;
            coinGate.push_back(std::move(g));
            std::printf("coins: coin %zu is switched on by %zu box(es), the last"
                        " at x=%.0f\n", ci, coinGate.back().ons.size(),
                        coinGate.back().ons.back().second);
        }
    }

    if (coinOn && !g_rotTrig.empty()) {
        size_t n = 0;
        for (uint8_t ok : coinPruneOk) n += ok ? 1 : 0;
        std::printf("coins: the level turns the frame -- %zu of %zu coins can "
                    "still be called missed once passed\n", n, coinPruneOk.size());
    }

    g_yBound = std::max(700.0, L.maxY + 120.0);

    std::printf("  yBound=%.0f (level maxY=%.0f)\n", g_yBound, L.maxY);
    {
        double lo = 1e18, hi = -1e18;
        auto scan = [&](const std::vector<Obj>& v) {
            for (const Obj& o : v) {
                lo = std::min(lo, o.cx - o.hw);
                hi = std::max(hi, o.cx + o.hw);
            }
        };
        scan(L.objs); scan(L.pads); scan(L.orbs); scan(L.portals);
        if (lo < hi) {
            const size_t n = (size_t)((hi - lo) / 30.0) + 2;
            g_topAhead.assign(n, -1e18);
            auto put = [&](const std::vector<Obj>& v) {
                for (const Obj& o : v) {
                    long long i = (long long)((o.cx - lo) / 30.0);
                    if (i < 0) i = 0;
                    if (i >= (long long)n) i = (long long)n - 1;
                    g_topAhead[(size_t)i] =
                        std::max(g_topAhead[(size_t)i], o.cy + o.hh);
                }
            };
            put(L.objs); put(L.pads); put(L.orbs); put(L.portals);
            for (size_t i = n - 1; i-- > 0;)
                g_topAhead[i] = std::max(g_topAhead[i], g_topAhead[i + 1]);

            if (!L.dyn.objs.empty()) {
                g_topAheadDyn.assign(n, -1e18);
                auto upOf = [](const std::vector<Dynamics::AutoPart>& v) {
                    double s = 0.0;
                    for (const Dynamics::AutoPart& p : v) s += std::max(0.0, (double)p.dy);
                    return s;
                };
                for (size_t i = 0; i < L.dyn.objs.size(); ++i) {
                    const Obj& o = L.dyn.objs[i];
                    double up = 0.0, s1 = 0.0, s2 = 0.0;
                    if (i < L.dyn.autoParts.size()) s1 += upOf(L.dyn.autoParts[i]);
                    if (i < L.dyn.touchParts.size()) s1 += upOf(L.dyn.touchParts[i]);
                    if (i < L.dyn.partsAny.size()) s2 = upOf(L.dyn.partsAny[i]);
                    up = std::max(s1, s2);
                    double s3 = 0.0;
                    if (i < L.dyn.autoDy.size()) s3 += std::max(0.0, (double)L.dyn.autoDy[i]);
                    if (i < L.dyn.trigDy.size()) s3 += std::max(0.0, (double)L.dyn.trigDy[i]);
                    up = std::max(up, s3);
                    double top = o.cy + o.hh + up, cxMin = o.cx;
                    if (i < L.dyn.baseCy.size())
                        top = std::max(top, (double)L.dyn.baseCy[i] + o.hh + up);
                    if (i < L.dyn.samples.size())
                        for (const DynSample& sm : L.dyn.samples[i]) {
                            top = std::max(top, (double)sm.cy + (double)sm.hh);
                            cxMin = std::min(cxMin, (double)sm.cx);
                        }
                    long long b = (long long)((cxMin - lo) / 30.0);
                    if (b < 0) b = 0;
                    if (b >= (long long)n) b = (long long)n - 1;
                    g_topAheadDyn[(size_t)b] = std::max(g_topAheadDyn[(size_t)b], top);
                }
                for (size_t i = n - 1; i-- > 0;)
                    g_topAheadDyn[i] = std::max(g_topAheadDyn[i], g_topAheadDyn[i + 1]);
                std::printf("escdyn: %zu moving objects on the escapee table\n", L.dyn.objs.size());
            }
        }
    }

    long long tEnd = (long long)std::ceil(std::max(goalX, L.maxX + 60.0) / kDx) + 2;
    if (t0 > 0) tEnd = std::max(tEnd, t0 + 8000);

    const gdapprox::ShipParams SP = gdapprox::ShipParams::normal();
    const gdapprox::ShipParams SPmini = gdapprox::ShipParams::mini();
    const gdapprox::UfoParams UP = gdapprox::UfoParams::normal();
    const gdapprox::UfoParams UPmini = gdapprox::UfoParams::mini();

    const bool checkWanted = g_check.enabled.load(std::memory_order_relaxed);

    struct CheckGuard {
        bool on;
        ~CheckGuard() { if (on) g_check.reset(); }
    } checkGuard{checkWanted};
    if (checkWanted) g_check.reset();

    ModelWorld world{L, &SP, &SPmini, &UP, &UPmini, coinOn, &coinEnable, &coinAnyFrame, {}, {}};

    if (!g_shadowStepModes) {
        std::printf("leveldp: the shadow step is the only tick there is: pass --shadowstep=all\n");
        return 2;
    }
    if (g_platformerMode) {
        std::printf("leveldp: this is a platformer level: not supported (the shadow step has no old model to fall back to, and it does not step platformer levels)\n");
        return 2;
    }
    shadowStepInit(argv[1], L);

    if (gatesOn || tapDisarmBox) {
        world.gatesCtx = (void*)&itemGates;
        world.gates = [](void* ctx, State& ks, uint8_t prevAction, int input, const StepCtx& K,
                         int gframe, double px, double py, double ph, long long t) {
            (*static_cast<decltype(itemGates)*>(ctx))(ks, prevAction, input, K, gframe, px, py, ph, t);
        };
    }
    world.tapBit = tapGive.bit;

    world.nTapX = (int)tapExtra.size();
    for (size_t e = 0; e < tapExtra.size() && e < 3; ++e) world.tapXGate[e] = tapExtraGate[e];
    world.tapGateBits = tapGateBits;

    const Model model{world};

    const size_t kParallelMin = 64;
    std::unique_ptr<ThreadPool> pool;
    if (g_threads > 1) pool.reset(new ThreadPool(g_threads - 1));

    struct DynParLoan {
        ~DynParLoan() { g_dynParTasks = nullptr; }
    } dynParLoan;
    if (pool)
        g_dynParTasks = [&pool](size_t n, const std::function<void(size_t)>& task) {
            pool->parallelTasks(n, task);
        };
    long long bestT = 0;
    double bestX = 0;
    State goalState{};
    bool solved = false;

    size_t maxAlive = 0;
    long long capHits = 0, capDropped = 0;
    double capHitX0 = -1.0;

    long long cellSpared = 0, cellCuts = 0, cellTwinsKept = 0;
    SearchCensus census;
    TwinStats twin;

    {
        FlyBand seed;

        double seedRefY = 0.0;
        bool seedDual = false;
        int seedMode = (int)init.mode;
        for (const Obj& p : L.portals) {
            if (p.cx > x0) break;
            if (p.type == 23 || p.type == 24) {
                seedDual = (p.type == 23);
                if (seedDual) {
                    seedRefY = p.cy;
                    seed = bandFor(seedRefY, bandHeightDual(seedMode));
                }
                continue;
            }
            const double modeH = bandHeightFor(p.type);
            const bool isModeP = modeH > 0.0 || p.type == 6 || p.type == 27;
            if (isModeP) {
                seedMode = (p.type == 5)    ? 1
                           : (p.type == 16) ? 2
                           : (p.type == 19) ? 3
                           : (p.type == 26) ? 4
                                            : 0;
            }
            if (seedDual && isModeP) {
                seed = bandFor(seedRefY, bandHeightDual(seedMode));
            } else if (modeH > 0.0) {
                seedRefY = p.cy;
                seed = bandFor(p.cy, modeH);
            }
        }
        init.bandRefY = (float)seedRefY;

        const FlyBand replaySeed = seed;
        uint8_t replayBits = 0;
        bool replayHaveBand = false;
        double replayStaticX = -1e18;
        if (g_staticCamCol && !g_staticCams.empty()) {
            struct Ev { double cx; int kind; };
            std::vector<Ev> evs;
            for (const StaticCam& sc : g_staticCams) if (sc.cx <= x0) evs.push_back({sc.cx, sc.exit_ ? 1 : 0});
            for (const Obj& p : L.portals) {
                if (p.cx > x0) break;
                if (p.type == 23 || p.type == 24) continue;
                const double mh = bandHeightFor(p.type);
                const bool isModeP = mh > 0.0 || p.type == 6 || p.type == 27;
                if (!isModeP) continue;
                evs.push_back({p.cx, (mh > 0.0 && !(g_freeModeCol && p.freeMode)) ? 2 : 3});
            }
            std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.cx < b.cx; });
            for (const Ev& e : evs) {
                if (e.kind == 0) { replayBits = (uint8_t)((replayBits | 1) & ~2); replayStaticX = e.cx; }
                else if (e.kind == 1) replayBits &= (uint8_t)~1;
                else if (e.kind == 2) {
                    if (!(replayBits & 1)) replayBits |= 3;
                    replayHaveBand = true;
                }
                else if (replayBits & 2) replayBits &= (uint8_t)~1;
            }
        }

        double startSeedF = std::nan(""), startSeedC = std::nan("");
        if (startBandUsable()) {

            double bandY = (double)init.y;
            if (!init.dual && (init.frame == 1 || init.frame == 3)) {
                double wX = 0.0, wY = 0.0;
                fromFrame((int)init.frame, (double)init.xAbs, (double)init.y, wX, wY);
                bandY = wY;
            }
            const bool inside = bandY >= g_startBandFloor - 1.0
                                && bandY <= g_startBandCeil + 1.0;
            if (inside) {
                seed.floorY = g_startBandFloor;
                seed.ceilY = g_startBandCeil;

                if (!g_zoomTrigs.empty() && (init.bandBranch & 3) != 1 && seed.floorY > kGroundY - 0.01
                    && seed.ceilY < 1e8 && seed.ceilY > seed.floorY) {
                    const double cs = camScaleAt((double)init.xAbs, (double)kDx, t0);
                    if (cs > 0.0 && std::fabs(cs - 1.0) > 1e-9) {
                        const double mid = 0.5 * (seed.floorY + seed.ceilY), h = (seed.ceilY - seed.floorY) * cs;
                        seed.floorY = mid - 0.5 * h;
                        seed.ceilY = mid + 0.5 * h;
                        std::printf("startband: [%.4f, %.4f] at zoom %.6f is [%.4f, %.4f] at zoom 1\n", g_startBandFloor, g_startBandCeil, cs, seed.floorY, seed.ceilY);
                    }
                }
                startSeedF = seed.floorY; startSeedC = seed.ceilY;

                if ((replayBits & 3) == 1 && replayHaveBand) {
                    init.bandBranch |= kBandAnchorA;
                    double exitX = 1e18;
                    for (const StaticCam& sc : g_staticCams) if (sc.exit_ && sc.cx > x0) { exitX = sc.cx; break; }
                    g_anchorBandB = AnchorBandB{true, (float)replaySeed.floorY, (float)replaySeed.ceilY, exitX};
                    std::printf("anchorbandb: branch A at the anchor (a Static Camera since x=%.0f); the portal band [%.1f, %.1f] waits for its exit (x=%.0f)\n", replayStaticX, replaySeed.floorY, replaySeed.ceilY, exitX);
                }
            } else {
                std::printf("startband: anchor y=%.2f is OUTSIDE [%.1f, %.1f]"
                            " - ignoring it (stale pmin/pmax)\n",
                            (double)init.y, g_startBandFloor, g_startBandCeil);
                seed.floorY = kGroundY;
                seed.ceilY = 1e9;
            }
        }

        init.bandFloor = (float)seed.floorY;
        init.bandCeil = (float)seed.ceilY;

        if (g_camyBand) { const bool fromGD = startBandUsable() && seed.floorY == startSeedF && seed.ceilY == startSeedC; init.bandOffY = fromGD ? (g_camyZoomSeed > 0.0 ? (float)g_camyOffSeed : 1e30f) : 0.f; }

        if (startBandUsable() && !g_bandTrack.empty() && !bandTrackIsCamera()
            && seed.floorY == startSeedF && seed.ceilY == startSeedC) {
            double fl = 0.0, ce = 0.0;
            if (bandTrackRowAt(t0, fl, ce)
                && (std::fabs(fl - g_startBandFloor) > 1.0 || std::fabs(ce - g_startBandCeil) > 1.0)) {
                init.bandBranch |= kBandOwn;
                std::printf("bandowntrack: the anchor's band [%.1f, %.1f] is not the recording's "
                            "[%.1f, %.1f] at t=%lld - its own from the start\n",
                            g_startBandFloor, g_startBandCeil, fl, ce, t0);
            }
        }
        if (startBandUsable())
            std::printf("startband: the seed will start in [%.1f, %.1f]\n",
                        seed.floorY, seed.ceilY);

        if (init.dual) {
            double lo = -1e18, hi = 1e18;
            int used = 0;
            auto take = [&](double fl, double ce) -> bool {
                const double H = ce - fl;
                if (std::fabs(H - kBandFly) > 0.01 && std::fabs(H - kBandOther) > 0.01)
                    return true;
                if (fl <= 90.0 + 0.01) {
                    const double b = 90.0 + H * 0.5 + 30.0;
                    if (b <= lo) return false;
                    hi = std::min(hi, b);
                    ++used;
                    return true;
                }
                if (std::fabs(fl - std::round(fl / 30.0) * 30.0) > 0.01) return true;
                const double a = fl + H * 0.5, b = a + 30.0;
                if (b <= lo || a >= hi) return false;
                lo = std::max(lo, a);
                hi = std::min(hi, b);
                ++used;
                return true;
            };
            bool open = true;
            if (startBandUsable()) open = take(g_startBandFloor, g_startBandCeil);
            for (size_t k = g_bandTrackIntervals.size(); open && k-- > 0;) {
                const BandTrackRow& r = g_bandTrack[g_bandTrackIntervals[k]];
                if ((long long)r.t > t0) continue;
                open = take((double)r.fl, (double)r.ce);
            }
            if (used > 0 && lo > -1e17 && hi < 1e17) {

                double pick = 0.0;
                const char* how = nullptr;
                if (seedRefY >= lo && seedRefY < hi) {
                    pick = seedRefY;
                    how = "the portal replay";
                } else {
                    double bestX = -1e18;
                    auto consider = [&](const Obj& p) {
                        if (p.type != 23 || p.cx > x0 || p.cx <= bestX) return;
                        if (p.cy >= lo && p.cy < hi) {
                            bestX = p.cx;
                            pick = p.cy;
                            how = "a dual portal";
                        }
                    };
                    for (const Obj& p : L.portals) consider(p);
                    for (size_t k = 0; k < L.dyn.objs.size() && k < L.dyn.bucket.size(); ++k)
                        if (L.dyn.bucket[k] == Dynamics::PORT) consider(L.dyn.objs[k]);
                    if (!how) {
                        pick = (lo + hi) * 0.5;
                        how = "the rows' midpoint";
                    }
                }
                init.bandRefY = (float)pick;
                std::printf("dualband: the anchor is inside a dual - reference y %.1f (%s) from %d"
                            " band row(s), in [%.1f, %.1f) (the portal replay gave %.1f)\n",
                            (double)init.bandRefY, how, used, lo, hi, seedRefY);
            } else {
                std::printf("dualband: the anchor is inside a dual but no band row bounds the"
                            " reference y - left at %.1f\n", seedRefY);
            }
        }
    }
    size_t ceilIdx = 0;

    float curDxF = kDxF;
    size_t spdIdx = 0;
    auto speedGate = [&](const Obj& o) { return o.cx - o.hw - kCubeHalf; };
    while (spdIdx < L.speeds.size() && speedGate(L.speeds[spdIdx]) <= x0) {
        curDxF = dxForSpeedId(L.speeds[spdIdx].id);
        ++spdIdx;
    }

    if (g_startSpeedMul > 0.0) {
        const float measured = dxForSpeedMul(g_startSpeedMul);
        if (measured != curDxF)
            std::printf("start speed: replay-by-x says %.5f, GD says %.5f "
                        "(mul %.3f) - using GD\n",
                        (double)curDxF, (double)measured, g_startSpeedMul);
        curDxF = measured;
    }

    init.dx = curDxF;

    bool startStateLoaded = false;
    StateFile startSF;
    if (!g_startStatePath.empty()) {
        StateFile& sf = startSF;
        std::string why;
        if (!readStateFile(g_startStatePath, sf, why)) {
            std::printf("startstate: %s: %s - NOT applied\n", g_startStatePath.c_str(), why.c_str());
        } else if (sf.t != t0) {
            std::printf("startstate: %s holds t=%lld, the call's --start is t=%lld - NOT applied\n",
                        g_startStatePath.c_str(), (long long)sf.t, t0);
        } else if (!applyStateFile(sf, L, init, curDxF, why)) {
            std::printf("startstate: %s: %s - NOT applied\n", g_startStatePath.c_str(), why.c_str());
        } else {
            startStateLoaded = true;
            g_outcome.startStateT = t0;
            g_planPrevHeld = g_startHoldField >= 0 ? g_startHoldField : (int)init.held;
            std::printf("startstate: t=%lld x=%.4f y=%.4f vy=%.4f mode=%d frame=%d from %s\n", t0,
                        (double)init.xAbs, (double)init.y, (double)init.vy, (int)init.mode,
                        (int)init.frame, g_startStatePath.c_str());
        }
    }

    if (g_twoPlayer && replayPath.empty() && !g_swapBodies && (init.dual || g_levelHasDualOn)) {
        g_twoBodyCall = true;
        g_ghostOn = true;
        g_twoBodyBirthMode = !init.dual;
    }

    if (g_twoPlayer && init.dual && g_startAct2 >= 0) init.action2 = (uint8_t)g_startAct2;
    if (g_swapBodies && replayPath.empty() && init.dual) {
        const uint8_t a1 = init.action, a2 = (init.action2 == 2) ? (uint8_t)0 : init.action2;
        swapHalves(init);
        init.action = a2;
        init.action2 = a1;
        init.held = (g_startAct2 >= 0) ? (uint8_t)g_startAct2 : (uint8_t)0;
        std::printf("swapbodies: the second player is the searched body (y=%.3f vy=%.3f flip=%d mode=%d), the first the ghost (y2=%.3f)\n",
                    (double)init.y, (double)init.vy, (int)init.flip, (int)init.mode, (double)init.y2);
    }

    prepMark(4);
    if (g_e9cOn) e9Census(L);
    if (!replayPath.empty()) {
        struct Edge { long long press; int v; };
        std::vector<Edge> edges;
        std::vector<Edge> edges2;
        {
            std::ifstream pf(replayPath);
            if (!pf) {
                std::printf("REPLAY: cannot open %s\n", replayPath.c_str());
                return 2;
            }
            std::string ln;
            while (std::getline(pf, ln)) {

                if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF &&
                    (unsigned char)ln[1] == 0xBB && (unsigned char)ln[2] == 0xBF)
                    ln.erase(0, 3);
                long long p; int v;
                if (std::sscanf(ln.c_str(), "input=%lld,%d", &p, &v) == 2) {

                    if ((v & ~3) || ((v & 2) && !g_twoPlayer)) {
                        std::printf("REPLAY: input=%lld,%d holds a button this call does not drive%s\n", p, v,
                                    (v & 2) && !(v & ~3) ? " (the level is not two-player: no levelsettings twoPlayer=1)" : "");
                        return 2;
                    }
                    edges.push_back(Edge{p, v & 1});
                    if (g_twoPlayer) edges2.push_back(Edge{p, (v >> 1) & 1});
                }
            }
        }

        std::stable_sort(edges.begin(), edges.end(),
                         [](const Edge& a, const Edge& b) { return a.press < b.press; });
        std::stable_sort(edges2.begin(), edges2.end(),
                         [](const Edge& a, const Edge& b) { return a.press < b.press; });
        if (!g_ctrlWin.empty()) {
            const size_t nOrig = edges.size();
            for (const auto& w : g_ctrlWin) {
                int heldBefore = 0, heldAfter = 0;
                for (size_t k = 0; k < nOrig; ++k) {
                    if (edges[k].press < w.second) heldBefore = edges[k].v;
                    if (edges[k].press <= w.second) heldAfter = edges[k].v;
                    else break;
                }
                if (heldBefore) {
                    edges.push_back(Edge{w.second, 1});
                    if (!heldAfter) {
                        edges.push_back(Edge{w.second + 1, 0});

                    }
                    std::printf("REPLAY: ctrl re-push at t=%lld (held into "
                                "window end)\n", w.second);
                }
            }

            std::stable_sort(edges.begin(), edges.end(),
                             [](const Edge& a, const Edge& b) { return a.press < b.press; });
        }
        std::printf("REPLAY: %zu edges from %s\n", edges.size(), replayPath.c_str());
        g_hist = HistStat{};
        g_histFired.clear();

        auto latOf = [](uint8_t m) { return (m == 1 || m == 3) ? 2 : 1; };
        size_t eIdx = 0;
        std::vector<std::pair<long long, int>> fx;

        std::set<long long> refreshEff, tapEff;
        int pressLevel = 0;
        auto scheduleTick = [&](size_t from, size_t to, long long eff, uint8_t mode,
                                std::vector<std::pair<long long, int>>& out) {
            const int before = pressLevel;
            bool fresh = false;
            int lvl = before;
            for (size_t k = from; k < to; ++k) {
                if (edges[k].v != 0 && lvl == 0) fresh = true;
                lvl = edges[k].v;
            }
            pressLevel = lvl;
            if (!g_sameTick || to - from < 2 || !fresh) {
                for (size_t k = from; k < to; ++k) out.push_back({eff, edges[k].v});
                return;
            }
            if (lvl == 0) {
                out.push_back({eff, 1});
                out.push_back({eff + 1, 0});
                tapEff.insert(eff);
                if (before != 0) refreshEff.insert(eff);
            } else {
                out.push_back({eff, lvl});
                if (lvl != 0 && before != 0) refreshEff.insert(eff);
            }
        };

        int preLevel = 0;
        bool preRise = false;
        while (eIdx < edges.size() && edges[eIdx].press <= t0) {
            const long long eff = edges[eIdx].press + latOf(init.mode);
            size_t to = eIdx + 1;
            while (to < edges.size() && edges[to].press == edges[eIdx].press) ++to;
            std::vector<std::pair<long long, int>> tick;
            scheduleTick(eIdx, to, eff, init.mode, tick);
            for (const auto& e : tick) {
                if (e.first <= t0) {
                    preRise = (e.first == t0) && e.second != 0 && preLevel == 0;
                    preLevel = e.second;
                } else {
                    fx.push_back(e);
                }
            }
            eIdx = to;
        }

        size_t eIdx2 = 0;
        std::vector<std::pair<long long, int>> fx2;
        int preLevel2 = 0;
        while (eIdx2 < edges2.size() && edges2[eIdx2].press <= t0) {
            const long long eff = edges2[eIdx2].press + latOf(init.mode2);
            if (eff <= t0) preLevel2 = edges2[eIdx2].v;
            else fx2.push_back({eff, edges2[eIdx2].v});
            ++eIdx2;
        }
        if (g_twoPlayer && init.dual) init.action2 = (uint8_t)preLevel2;
        if (startStateLoaded) {

            if ((int)init.action != preLevel)
                std::printf("startstate: the plan's input level at t0 reads %d, the state's %d - the "
                            "state's is kept\n", preLevel, (int)init.action);
            preLevel = (int)init.action;
        } else {
        init.action = (uint8_t)preLevel;

        if (init.pressSpent && (init.mode == 3 || init.mode == 7))
            init.action = 1;

        if (init.mode == 7 && preRise) init.rHover = 1;
        }
        std::ofstream tr(outPath + ".trace.csv");
        tr.precision(10);

        tr << "tick,x,y,vy,mode,grounded,dual,y2,vy2,flip2,act"
              ",onslope,slopem,slopet,bandf,bandc,mini,held,dx,nearorb,clamp"
              ",clampuid,clampcx,clampcy,flip,frame,rot,rotneg"

              ",grounded2,onslope2,slopem2,slopet2,mode2,ceilt,ceilt2,mini2"

              ",fxblk"

           << (g_traceState ? ",svy,sflip" : "")

           << (g_traceHold ? ",jb,ps,rh,hd" : "")

           << ((g_traceHold && g_hsShadow) ? ",gh,gs,ghm,gsm,gslot,grf,ghb,gsb,ghmb,gsmb,gslotb,gh2,gs2,ghm2,gsm2,gslot2" : "")

           << (g_traceContact ? ",snapuid,slopeuid,gunid" : "")

           << ",dx2"

           << (g_twoPlayer ? ",act2" : "")

           << (g_camy ? ",camy,camzoom,camoffy,camsrc,camunk,campportal,camtwstart,camys,camcode,camsunk,freeb,lt,lmin,lmax" : "") << "\n";

        std::ofstream sn;
        if (!snapLogPath.empty()) {
            sn.open(snapLogPath);
            g_snapOut = &sn;
        }
        State s = init;
        if (t0 > 0) g_evPreAnchor = (long long)t0;
        if (gdtrig::g_collEvent && t0 > 0 && !startStateLoaded) { gdev::g_collAnchorT = (long long)t0; s.collOn = gdev::kCollUnknown; }
        CamyRun camyRun;
        if (g_camy) { camyRun.restPt = (float)g_camyRest; camyRun.seedZoom = (float)g_camyZoomSeed; camyRun.seedOff = (float)g_camyOffSeed; camyRun.begin(g_camyLevel, g_maxPlayY, g_camyStart, g_camyStaticSeed); camyRun.preroll(g_xTrack, (long long)t0); }

        float stCamY = g_camyStart > -1e29 ? (float)g_camyStart : -1.0f, stStart = 0.0f, stDy = -1e30f, stTan = -1e30f, stRefSeed = -1e30f; uint8_t stCp = 0; double stPrevY = (double)init.y; long long stUnk = 0;
        bool restSeeded = false;
        if (g_camy && camyRun.seedStatic) {
            stStart = camyRun.sdStart; stRefSeed = camyRun.sdTarget;
            const double D = (double)camyRun.sdDur * kTicksPerSecond, span = (double)camyRun.sdTarget - (double)camyRun.sdStart;
            double e = std::fabs(span) < 1e-6 ? 1.0 : ((double)camyRun.sdCur - (double)camyRun.sdStart) / span; e = e < 0 ? 0 : (e > 1 ? 1 : e);
            const double uu = e < 0.5 ? std::sqrt(e / 2.0) : 1.0 - std::sqrt(2.0 * (1.0 - e)) / 2.0;
            stCp = (uint8_t)std::max(1, std::min(120, (int)std::llround(uu * D)));
        }

        bool sawSeedTick = false;

        FrameSlices rfs;
        bindFrameSlices(rfs, frameLevel(L, (int)init.frame));

        int pendingFrame = -1;
        const float rDxF = curDxF;
        int curIn = preLevel;
        int curIn2 = preLevel2;

        if (g_twoPlayer && (g_p2Taps || g_tapByPlayer)) {
            g_p2ReplayBase = t0;
            g_p2ReplayLvl.assign(1, (uint8_t)(curIn2 > 0 ? 1 : 0));
        }
        size_t fxIdx = 0, fxIdx2 = 0;
        long long diedT = -1;
        double diedX = 0;
        long long lastT = t0;
        bool windowEnd = false;
        for (long long t = t0 + 1; t <= tEnd; ++t) {
            if (replayWin >= 0 && t > t0 + replayWin) { windowEnd = true; break; }
            lastT = t;
            while (fxIdx < fx.size() && fx[fxIdx].first <= t)
                curIn = fx[fxIdx++].second;
            while (fxIdx2 < fx2.size() && fx2[fxIdx2].first <= t)
                curIn2 = fx2[fxIdx2++].second;
            if (g_twoPlayer && (g_p2Taps || g_tapByPlayer)) {
                g_p2ReplayLvl.resize((size_t)(t - g_p2ReplayBase + 1), 0);
                g_p2ReplayLvl[(size_t)(t - g_p2ReplayBase)] = (uint8_t)(curIn2 > 0 ? 1 : 0);
            }

            const float rDxUsed = ((s.dx > 0.f) ? s.dx : rDxF)
                                  * (s.rev ? -1.f : 1.f);
            const double xPrevR = (double)s.xAbs;

            const double xCrossR = crossBaseX(s);
            const double x = (double)advanceX(s.xAbs, rDxUsed);
            if (g_dynDbg == -2 && t == t0 + 1)
                std::printf("revdbg init.rev=%d (at replay start)\n", (int)init.rev);
            if (g_dynDbg == -2 && t <= t0 + 3)
                std::printf("revdbg t=%lld s.rev=%d dx=%.4f xPrev=%.3f x=%.3f\n",
                            t, (int)s.rev, rDxUsed, xPrevR, x);

            for (AutoTrig& A : g_autoTrig) {
                if (A.fireT >= 0) continue;
                if (A.chan != 0 && g_rotQueue && !g_rotQ.empty()) {

                    if ((int)s.rotChan != A.chan) continue;

                    double ucx = A.cx;
                    if ((int)s.frame != 0) { double v; toFrame((int)s.frame, A.cx, A.cy, ucx, v); }
                    if (s.rev ? (xPrevR > ucx) : (xPrevR < ucx)) continue;
                } else {

                    if (A.chan != 0 && A.chanStatic) continue;
                    if (xPrevR < A.cx) break;
                }
                A.fireT = (int)(t - 1) + A.delay;
                A.fireX = A.lockLastX = xPrevR;
                std::printf("autotrig: uid %d x=%.0f crossed at t=%lld, "
                            "effect t=%d\n", A.uid, A.cx, t - 1, A.fireT);
            }

            auto rotScan = [&](double xFromS, double xToS, double yS) {
                RotTrig* rBest = nullptr;
                bool bestSame = false;
                double bestDvR = 1e18;
                for (RotTrig& r : g_rotTrig) {

                    const bool same = (r.setRev < 0)
                        ? (r.frame == (int)s.frame)
                        : (r.frame == (int)s.frame
                           && r.setRev == (int)s.rev);
                    if ((same ? r.revT : r.firedT) >= 0) continue;
                    const double ru = frameU((int)s.frame, r.cx, r.cy);
                    const bool cross = s.rev ? (xFromS > ru && xToS <= ru)
                                             : (xFromS < ru && xToS >= ru);

                    const double dvR =
                        std::fabs(yS
                                  - frameV((int)s.frame, r.cx, r.cy));
                    if (!cross || dvR > kRotPerpWin) continue;
                    if (dvR < bestDvR) {
                        bestDvR = dvR; rBest = &r; bestSame = same;
                    }
                }
                if (rBest) {

                    pendingFrame = rBest->frame;
                    if (!bestSame) rBest->firedT = (int)t;
                    else rBest->revT = (int)t;
                }
            };
            rotScan(xCrossR, x, (double)s.y);

            uint16_t fbForced[kTouchBits];
            const uint16_t* fbUse = s.fireB;
            if (g_fbForceBox >= 0 && g_fbForceBox < kTouchBits && s.trig.test(g_fbForceBox)) {
                std::copy(s.fireB, s.fireB + kTouchBits, fbForced);
                fbForced[g_fbForceBox] = (uint16_t)g_fbForceTick;
                fbUse = fbForced;
            }

            GroupEnv env;
            double pLo = x, pHi = x;
            p2Widen(pLo, pHi, p2Dx(s), p2Dx(s));
            if (g_rolloutGroupHook) { g_trigLive.singlePath = true; g_rolloutGroupHook(t, std::fabs((float)rDxUsed), s, x); }
            prepareGroup(world, rfs, env, (int)s.frame, s.trig, (int)s.trigT, fbUse,
                         s.lockOff + (float)(x - xPrevR), x, xPrevR, rDxUsed, pLo, pHi, t,
                         GroupOpts{false, false, false});
            if (g_rolloutPlaceHook) g_rolloutPlaceHook(env, (int)s.frame, (int)s.rev);
            dynPosDump(env);
            const std::vector<std::pair<const TouchTrig*, TouchMask>>& rt = env.trigs;
            if (g_slopeDbg && s.frame != 0) {
                std::printf("trigcand t=%lld frame=%d x=%.3f y=%.3f "
                            "boxes=%zu cand=%zu:",
                            (long long)t, (int)s.frame, x, (double)s.y,
                            touchFor((int)s.frame).size(), rt.size());
                for (const auto& tb : rt)
                    std::printf(" (%.1f,%.1f %.0fx%.0f du=%.2f dv=%.2f)",
                                tb.first->cx, tb.first->cy,
                                2 * tb.first->hw, 2 * tb.first->hh,
                                std::fabs(x - tb.first->cx),
                                std::fabs((double)s.y - tb.first->cy));
                std::printf("\n");
            }
            const StepCtx K = env.ctx();
            bool rdead = false;
            g_nearOrb = 0;
            g_clampWhy = "";
            g_clampUid = -1;

            g_clampCx = g_clampCy = 0.f;
            g_deadWhy = "";
            g_deadObj = nullptr;

            g_deadCx = g_deadCy = 0.f;
            const bool sPrevGrounded = (s.grounded != 0);
            const bool sPrevFresh = (s.action == 0 || s.pSpiderTap != 0 || (g_sameTick && curIn != 0 && refreshEff.count(t)));
            const double sPrevY = (double)s.y;
            const double sPrevRot = (double)s.rot;
            const int wgFrame = (int)s.frame;

            if (g_sameTick && curIn != 0 && refreshEff.count(t)) s.action = 0;

            if (g_sameTick && curIn != 0 && tapEff.count(t)) {
                bool deadTry = false;

                const State tryC = [&] { ShProbeScope census; return shadowAdvance(State(s), 1, K, deadTry); }();
                const bool ring = (tryC.ringHold && !s.ringHold)
                                  || (tryC.usedOrb != nullptr && tryC.usedOrb != s.usedOrb);
                const bool groundJump = s.grounded && sameTickTapMode(s.mode)
                                        && ((tryC.pressSpent && !s.pressSpent)
                                            || (s.mode == 2 && tryC.flip != s.flip));
                bool shRing = false;
                if (g_tapTrialShRing) { const gdcol::ShadowLite* a0 = gdcol::slOf(s.slRef); const gdcol::ShadowLite* b0 = gdcol::slOf(tryC.slRef); shRing = b0 && b0->nFired > 0 && (!a0 || a0->nFired == 0 || a0->fired[0] != b0->fired[0]); }
                if (!ring && !groundJump && !shRing) curIn = 0;

                g_nearOrb = 0;
                g_clampWhy = "";
                g_clampUid = -1;
                g_clampCx = g_clampCy = 0.f;
                g_deadWhy = "";
                g_deadObj = nullptr;
                g_deadCx = g_deadCy = 0.f;
            }
            const uint8_t wgPrev = s.action;
            const uint64_t rotSpentBefore = s.rotSpent;
            if (g_gravRevTurn) {
                static thread_local long long revLastT = -2; static thread_local int revLast = 0;
                if (t != revLastT + 1) { revLast = (int)s.rev; t_gravRevTurnX = std::nan(""); }
                else if ((int)s.rev != revLast) { revLast = (int)s.rev; t_gravRevTurnX = (double)s.xAbs; }
                revLastT = t;
            }
            t_sameTickRefreshNow = g_sameTickEdge && g_sameTick && curIn != 0 && refreshEff.count(t) != 0;
            State c = shadowAdvance(s, curIn, K, rdead, g_twoPlayer ? curIn2 : -1);
            t_sameTickRefreshNow = false;
            c.action = (uint8_t)curIn;
            static const char* const cyTrace = std::getenv("CYTRACE_FILE");
            static const long long cyT0 = std::getenv("CYTRACE_T0") ? std::atoll(std::getenv("CYTRACE_T0")) : -1, cyT1 = std::getenv("CYTRACE_T1") ? std::atoll(std::getenv("CYTRACE_T1")) : -2;
            const bool cyOn = cyTrace && t >= cyT0 && t <= cyT1;
            if (cyOn) if (std::FILE* lf = std::fopen(cyTrace, "a")) { std::fprintf(lf, "t=%lld after-shadow c.y %.4f c.vy %.4f c.flip %d fgArm %d armT %d rot %.3f ctrlT %d rotChan %d rev %d\n", t, (double)c.y, (double)c.vy, (int)c.flip, (int)c.fgArm, (int)c.armT, (double)c.rot, (int)c.ctrlT, (int)c.rotChan, (int)c.rev); std::fclose(lf); }

            {
                std::vector<dp::gdtrig::TogChange> wtCh;
                togWorldStep(s, c, curIn, (long long)t, g_togTrace ? &wtCh : nullptr);
                for (const dp::gdtrig::TogChange& e : wtCh) {
                    if (e.gate) std::printf("togtrace: t=%lld gate uid %d fired %d\n", t, e.uid, e.fired ? 1 : 0);
                    else std::printf("togtrace: t=%lld tap uid %d group %d %s\n", t, e.uid, e.group, e.on ? "on" : "off");
                }
            }
            if (cyOn) if (std::FILE* lf = std::fopen(cyTrace, "a")) { std::fprintf(lf, "t=%lld before s=c c.y %.4f c.vy %.4f c.flip %d fgArm %d armT %d\n", t, (double)c.y, (double)c.vy, (int)c.flip, (int)c.fgArm, (int)c.armT); std::fclose(lf); }
            s = c;
            CamyOut camyOut; CamyStateOut camyS;
            if (g_camy) {
                double cwx, cwy;
                fromFrame((int)s.frame, (double)s.xAbs, (double)s.y, cwx, cwy);
                CamyTickIn ci; ci.t = (long long)t; ci.x = cwx; ci.y = cwy; ci.mode = (int)s.mode; ci.flip = s.flip != 0; ci.dual = s.dual != 0; ci.frame = (int)s.frame;
                const CamyPortalEv evCopy = g_camyEv;
                camyOut = camyRun.step(ci, &g_camyEv);
                { CamYGroup cg; cg.valid = camyRun.haveLevel; cg.t = (long long)t; cg.tick = camyRun.dbgYt; cg.zoomPrev = camyRun.dbgZp; cg.offYPrev = camyRun.dbgOp;
                  if (evCopy.valid && !evCopy.leave) stRefSeed = -1e30f;
                  if (!restSeeded) { restSeeded = true; if (g_camyRest > -1e29 && camyRun.restOn) { stCp = 254; stStart = (float)g_camyRest; stTan = 1e30f; } }
                  camyS = camyStepState(stCamY, stCp, stStart, stDy, stTan, stPrevY, s, cwy, cg, &evCopy, (long long)t, (float)g_maxPlayY, stRefSeed > -1e29f ? stRefSeed : (float)s.bandRefY);
                  stCamY = camyS.camY; stCp = camyS.camPortal; stStart = camyS.camTwStart; stDy = camyS.camDy; stTan = camyS.camTan; stPrevY = cwy; if (camyS.unk) ++stUnk;

                  static bool camyBChecked = false, camyBTrust = true;
                  if (!camyBChecked && cg.valid) { camyBChecked = true; if (g_camyZoomSeed > 0.0 && std::fabs((double)cg.tick.offY - g_camyOffSeed) > 0.5) { camyBTrust = false; std::printf("camy: branch B off for this replay: the timeline's Offset Y %.3f at the anchor against GD's %.3f\n", (double)cg.tick.offY, g_camyOffSeed); } }
                  camyWriteBand(s, camyS, cg.valid ? cg.tick.zoom : 1.0f, (cg.valid && !cg.tick.unkOff && camyBTrust) ? cg.tick.offY : 1e30f, (long long)t); }
                s.camY = camyOut.camY; s.camPortal = (uint8_t)(camyOut.src == 1 ? 1 : 0);
            }

            if ((g_seedDump >= 0 && t == (long long)g_seedDump)
                || (g_seedEvery > 0 && t % (long long)g_seedEvery == 0)) {

                std::printf("seed: t=%lld sizeof=%zu trig=0x%llx trigT=%d "
                            "lockOff=%.4f rotSpent=0x%llx rotChan=%d "
                            "rotRev=0x%x rotStep=%.6f rotNeg=%d rotBoost=%d "
                            "ringHold=%d pressSpent=%d portalLatch=%s/%s "
                            "groundUid=%d usedOrbOld=%d usedOrbHist=%d|%d|%d portSeen=%d|%d|%d "
                            "touchRing=%d|%d|%d|%d/%x taps=%d fireB=",
                            t, sizeof(State), (unsigned long long)s.trig.word(0),
                            (int)s.trigT,
                            (double)s.lockOff, (unsigned long long)s.rotSpent, (int)s.rotChan,
                            (unsigned)s.rotRev, (double)s.rotStep,
                            (int)s.rotNeg, (int)s.rotBoost, (int)s.ringHold,
                            (int)s.pressSpent, gravLatchHex(s.portalLatch).c_str(),
                            gravLatchHex(s.portalLatch2).c_str(),
                            (int)s.groundUid, (int)s.usedOrbOld, (int)s.usedOrbHist[0],
                            (int)s.usedOrbHist[1], (int)s.usedOrbHist[2], (int)s.portSeen[0],
                            (int)s.portSeen[1], (int)s.portSeen[2], (int)s.touchRing[0],
                            (int)s.touchRing[1], (int)s.touchRing[2], (int)s.touchRing[3],
                            (unsigned)s.touchRingT, (int)s.taps);
                for (int b = 0; b < kTouchBits; ++b)
                    if (s.fireB[b]) std::printf("%d:%u,", b, s.fireB[b]);
                std::printf("\n");
                if (s.revOff != 0.f || s.revCarry != 0.f)
                    std::printf("seedrev: t=%lld revOff=%.6f revCarry=%.6f\n", t, (double)s.revOff, (double)s.revCarry);

                std::printf("seed: t=%lld spdFired=%d|%d spdFired2=%d|%d\n", t,
                                (int)s.spdFired[0], (int)s.spdFired[1],
                                (int)s.spdFired2[0], (int)s.spdFired2[1]);

                std::printf("seed: t=%lld spdMore=%d|%d spdMore2=%d|%d\n", t, (int)s.spdMore[0],
                            (int)s.spdMore[1], (int)s.spdMore2[0], (int)s.spdMore2[1]);

                std::printf("seed: t=%lld a1cLatch=%d\n", t, (int)s.a1cLatch);

                std::printf("seed: t=%lld ball728=%d\n", t, (int)s.ball728);

                std::printf("seed: t=%lld dx2=%.4f\n", t, (double)s.dx2);

                if (!g_followYs.empty())
                    std::printf("seed: t=%lld followOk=%d followF=%.3f|%.3f followOwn=%d|%d followN=%d|%d\n", t,
                                (int)s.followOk, (double)s.followF[0], (double)s.followF[1],
                                (int)s.followOwn[0], (int)s.followOwn[1], (int)s.followN[0], (int)s.followN[1]);

                if (!g_rotQ.empty()) {
                    char head[64];
                    std::snprintf(head, sizeof head, "%d,%04x",
                                  (int)s.rotChan, (unsigned)s.rotRev);
                    std::string arg(head);
                    for (size_t q = 0; q < g_rotQ.size() && q < 32; ++q)
                        if ((s.rotSpent >> q) & 1ull)
                            arg += "," + std::to_string(g_rotQ[q].uid);
                    std::printf("seedrotq: t=%lld --startrotq %s\n",
                                t, arg.c_str());
                    g_outcome.seedRotQ = arg;
                }
                sawSeedTick = true;
            }

            if (pendingFrame < 0 && !(s.tpSkip & 4) && !g_rotTrig.empty() && std::fabs((double)s.xAbs - x) > 4.0)
                rotScan(xCrossR, (double)s.xAbs, (double)s.y);
            if (g_rotTouch && pendingFrame < 0) {
                double twx, twy;
                fromFrame((int)s.frame, (double)s.xAbs, (double)s.y, twx, twy);
                for (const RotTrig& r : g_rotTrig)
                    if (rotTouchHitAt(r, twx, twy, playerHalf(s.mode, s.mini != 0), t)) {
                        pendingFrame = r.frame;
                        break;
                    }
            }

            if (pendingFrame < 0 && g_rotQueue && !g_rotQ.empty())
                pendingFrame = (int)s.frame;
            if (pendingFrame >= 0) {
                double wx0, wy0;
                fromFrame((int)s.frame, (double)s.xAbs, (double)s.y, wx0, wy0);
                const int rev0dbg = (int)s.rev;
                const int f0dbg = (int)s.frame;
                const uint8_t up0Rot = gdUpOf(s);
                const int nf = applyRotation(s, xCrossR, (double)rDxUsed, t,
                                             curIn, sPrevGrounded,
                                             sPrevY, true, sPrevFresh);
                if (nf >= 0 && gdUpOf(s) != up0Rot) s.flipT = 0;
                if (nf >= 0) ballRestakeAfterTurn(s, sPrevRot);
                if ((nf >= 0 && nf != f0dbg) || (int)s.rev != rev0dbg) {
                    if (nf >= 0 && nf != f0dbg)
                        bindFrameSlices(rfs, frameLevel(L, nf));
                    lprintf("rotation: frame -> %d at t=%lld "
                                "world=(%.1f,%.1f) u=%.3f v=%.3f vy=%.3f "
                                "f0=%d rev0=%d -> rev=%d flip=%d\n",
                                (nf >= 0 ? nf : f0dbg), t, wx0, wy0,
                                (double)s.xAbs, (double)s.y,
                                (double)s.vy, f0dbg, rev0dbg,
                                (int)s.rev, (int)s.flip);
                }
                pendingFrame = -1;
            }
            shadowRotFinish(s, rotSpentBefore);

            model.fireGates(s, wgPrev, curIn, K, wgFrame, t, rdead);

            double wX, wY;
            fromFrame((int)s.frame, (double)s.xAbs, (double)s.y, wX, wY);

            double rowVy = (double)s.vy;
            int rowFlip = (int)s.flip;
            if ((s.mode == 1 || s.mode == 3) && !s.dual && !s.jumpBuf
                && !s.pressSpent) {
                int nextIn = curIn;
                for (size_t j = fxIdx; j < fx.size() && fx[j].first <= t + 1; ++j)
                    nextIn = fx[j].second;
                if (!g_ctrlWin.empty() && ctrlInputOffAt(t + 1, curIn != 0)) nextIn = 0;
                const float ringDx = (s.dx > 0.f) ? s.dx : K.dxF;
                const Obj* ring = nextIn
                    ? flyEarlyRing(s, K, (double)ringDx * timeWarpAt((double)s.xAbs, g_warpOffChan && !g_rotQ.empty() ? (int)s.rotChan : -1)
                                             * (s.rev ? -1.0 : 1.0))
                    : nullptr;
                if (ring) {
                    State d = s;
                    const bool hs = g_histStatOn;
                    g_histStatOn = false;

                    if (ring->type == 43 && applyFlySpiderRing(d, ring, K)) {
                        wY = (double)d.y;
                    } else {
                        d = s;
                        applyFlyEarlyRing(d, ring, ringDx);
                    }
                    g_histStatOn = hs;
                    rowVy = (double)d.vy;
                    rowFlip = (int)d.flip;
                }
            }
            const double vyGd = rowVy
                                * (s.frame == 3 ? -1.0 : 1.0);

            if ((g_vyWatchT >= 0 && t == g_vyWatchT)
                || (g_vyWatchT2 >= 0 && t == g_vyWatchT2)) {
                char impt[96] = "-";
                const int nimp = g_impCount < 8 ? g_impCount : 8;
                for (int k = 0, o = 0; k < nimp; ++k)
                    o += std::snprintf(impt + o, sizeof impt - o, k ? ",%d" : "%d",
                                       g_impTrail[(g_impCount - nimp + k) & 7]);
                std::printf("vywriter: t=%lld writes=%d lastline=%d ywrites=%d ylastline=%d vy=%.6f y=%.4f impsite=%d "
                            "impcount=%d imptrail=%s traceVy=%.6f frame=%d mode=%d\n",
                            (long long)t, g_vyWrites, g_vyWriter, g_yWrites, g_yWriter, (double)s.vy, (double)s.y, g_impulseSite,
                            g_impCount, impt, vyGd, (int)s.frame, (int)s.mode);
            }

            tr << t << ',' << wX << ',' << wY << ',' << vyGd << ','
               << (int)s.mode << ',' << (int)s.grounded << ',' << (int)s.dual
               << ',' << s.y2 << ',' << s.vy2 << ',' << (int)s.flip2 << ','
               << curIn
               << ',' << (int)s.onSlope << ',' << s.slopeM << ','
               << (int)s.slopeT << ',' << s.bandFloor << ',' << s.bandCeil
               << ',' << (int)s.mini << ',' << (int)s.held << ',' << s.dx
               << ',' << (int)g_nearOrb
               << ',' << (*g_clampWhy ? g_clampWhy : "-")
               << ',' << g_clampUid << ',' << g_clampCx << ',' << g_clampCy
               << ',' << rowFlip << ',' << (int)s.frame

               << ',' << s.rot << ',' << (int)s.rotNeg
               << ',' << (int)s.grounded2 << ',' << (int)s.onSlope2
               << ',' << s.slopeM2 << ',' << (int)s.slopeT2
               << ',' << (int)s.mode2 << ',' << (int)s.ceilT
               << ',' << (int)s.ceilT2 << ',' << (int)s.mini2
               << ',' << g_fxBlockedUid;
            if (g_traceState)
                tr << ',' << (double)s.vy * (s.frame == 3 ? -1.0 : 1.0) << ',' << (int)s.flip;
            if (g_traceHold)
                tr << ',' << (int)s.jumpBuf << ',' << (int)s.pressSpent << ',' << (int)s.ringHold << ',' << (int)s.holdDead;
            if (g_traceHold && g_hsShadow)
                tr << ',' << (int)(s.gdHS & kHsH ? 1 : 0) << ',' << (int)(s.gdHS & kHsS ? 1 : 0) << ',' << (int)(s.gdHS & kHsHm ? 1 : 0) << ',' << (int)(s.gdHS & kHsSm ? 1 : 0)
                   << ',' << (int)(((s.gdHS & kHsSlotA) ? 1 : 0) | ((s.gdHS & kHsSlotB) ? 2 : 0) | ((s.gdHS & kHsSlotC) ? 4 : 0)) << ',' << (int)(s.gdHS & kHsRF ? 1 : 0)
                   << ',' << (int)(s.gdHS & kHsH ? 1 : 0) << ',' << (int)(s.gdHS & kHsS ? 1 : 0) << ',' << (int)(s.gdHS & kHsHm ? 1 : 0) << ',' << (int)(s.gdHS & kHsSm ? 1 : 0)
                   << ',' << (int)(((s.gdHS & kHsSlotA) ? 1 : 0) | ((s.gdHS & kHsSlotB) ? 2 : 0) | ((s.gdHS & kHsSlotC) ? 4 : 0))
                   << ',' << (int)(s.gdHS2 & kHsH ? 1 : 0) << ',' << (int)(s.gdHS2 & kHsS ? 1 : 0) << ',' << (int)(s.gdHS2 & kHsHm ? 1 : 0) << ',' << (int)(s.gdHS2 & kHsSm ? 1 : 0)
                   << ',' << (int)(((s.gdHS2 & kHsSlotA) ? 1 : 0) | ((s.gdHS2 & kHsSlotB) ? 2 : 0) | ((s.gdHS2 & kHsSlotC) ? 4 : 0));
            if (g_traceContact)
                tr << ',' << (s.snapObj ? (int)s.snapObj->uid : -1) << ',' << (int)s.slopeUidNow << ',' << (int)s.groundUid;
            tr << ',' << s.dx2;
            if (g_twoPlayer) tr << ',' << curIn2;
            if (g_camy) tr << ',' << camyOut.camY << ',' << camyOut.zoom << ',' << camyOut.offY << ',' << camyOut.src << ',' << (camyOut.unk ? 1 : 0) << ',' << (int)s.camPortal << ',' << s.camTwStart << ',' << camyS.camY << ',' << (int)camyS.camPortal << ',' << (camyS.unk ? 1 : 0) << ',' << (((s.bandBranch & kBandFreeKnown) != 0) ? (((s.bandBranch & kBandFree) != 0) ? 1 : 0) : 2) << ',' << g_shadowLayerObs.t << ',' << g_shadowLayerObs.mn << ',' << g_shadowLayerObs.mx;
            tr << "\n";

            if (g_dumpStateT >= 0 && t == g_dumpStateT && !rdead) {
                bool okRefs = true;
                const StateFile sf = captureState(s, t, rDxF, L, okRefs);
                const bool wrote = okRefs && writeStateFile(g_dumpStatePath, sf);
                if (g_b2Cap) {
                    Level& LF = frameLevel(L, (int)s.frame);
                    g_b2ObjCx.clear(); g_b2Reach = 0.0; g_b2UidCx.clear(); g_b2TEnd = tEnd;
                    { const std::vector<Obj>* ls[8]; Model::objLists(LF, ls); for (int k = 0; k < 8; ++k) for (const Obj& o : *ls[k]) g_b2UidCx[o.uid] = o.cx; }
                    for (const Obj& o : LF.dyn.objs) { g_b2ObjCx.push_back(o.cx); g_b2Reach = std::max(g_b2Reach, o.radius > 0.0 ? o.radius : std::max(o.hw, o.hh)); }
                }
                std::printf("dumpstate: t=%lld x=%.4f y=%.4f mode=%d frame=%d -> %s%s\n", t, (double)s.xAbs,
                            (double)s.y, (int)s.mode, (int)s.frame, g_dumpStatePath.c_str(),
                            !okRefs ? " NOT WRITTEN (an object pointer outside the levels)"
                            : !wrote ? " NOT WRITTEN (write failed)" : "");

                double dwx, dwy;
                fromFrame((int)s.frame, (double)s.xAbs, (double)s.y, dwx, dwy);

                int heldPress = 0;
                for (const Edge& e : edges) {
                    if (e.press >= t) break;
                    heldPress = e.v ? 1 : 0;
                }
                char ds[512];
                std::snprintf(ds, sizeof ds,
                              "%lld,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%d,%.6f,%.6f,%d,%d,0,%d,%d,%.6f,"
                              "-1,0,%d,%d,%.6f,%d,%d,%d,%d,%d,%d,%.6f",
                              t, dwx, dwy, (double)s.vy * (s.frame == 3 ? -1.0 : 1.0), (int)s.mode,
                              (int)s.grounded, heldPress, (int)s.flip, (int)s.mini, (int)s.dual, (double)s.y2,
                              (double)s.vy2, (int)s.flip2, (int)s.grounded2, (int)s.rHover, (int)s.dashing,
                              (double)s.dashSlope, (int)s.frame, (int)s.rev, (double)s.rot, (int)s.rotNeg,
                              (int)s.boost, (int)s.mode2, (int)s.mini2, (int)s.flipT, (int)s.armT,
                              (double)s.rotStep);
                std::printf("dumpstate-start: %s\n", ds);
                if (okRefs && wrote) {
                    g_outcome.dumpT = t;
                    g_outcome.dumpStart = ds;
                }
            }
            if (rdead) {

                if (g_replayOn) {
                    if (diedT < 0) { diedT = t; diedX = (double)s.xAbs; }
                } else {
                    diedT = t;
                    diedX = (double)s.xAbs;
                    break;
                }
            }
            if ((double)s.xAbs >= goalX) break;
            if (eIdx < edges.size() && edges[eIdx].press == t) {
                size_t to = eIdx + 1;
                while (to < edges.size() && edges[to].press == t) ++to;
                scheduleTick(eIdx, to, t + latOf(s.mode), s.mode, fx);
                eIdx = to;

                if (g_sameTick)
                    std::stable_sort(fx.begin() + (long long)fxIdx, fx.end(),
                                     [](const auto& a, const auto& b) { return a.first < b.first; });
            }

            while (eIdx2 < edges2.size() && edges2[eIdx2].press == t) {
                fx2.push_back({t + latOf(s.dual ? s.mode2 : s.mode), edges2[eIdx2].v});
                ++eIdx2;
            }
        }
        g_outcome.replayDiedT = diedT;
        if (g_histStatOn) {
            if (FILE* hf = std::fopen(g_histStatPath.c_str(), "a")) {
                std::fprintf(hf,
                             "histstat out=%s x=%.1f died=%lld touchMax=%d touchDrop=%d "
                             "portMax=%d portFull=%d padMax=%d padFull=%d orbFired=%d "
                             "orbDrop=%d orbRefire=%d padRefire=%d\n",
                             outPath.c_str(), (double)s.xAbs, diedT, g_hist.touchMax,
                             g_hist.touchDrop, g_hist.portMax, g_hist.portFull, g_hist.padMax,
                             g_hist.padFull, g_hist.orbFired, g_hist.orbDrop, g_hist.orbRefire,
                             g_hist.padRefire);
                std::fclose(hf);
            }
        }
        if (g_reachOn) {
            std::printf("reach:");
            for (int ri = 0; ri < reachc::N; ++ri) std::printf(" %s=%lld", reachc::kName[ri], g_reachCnt[ri].load());
            reachPrintFirst();
            std::printf(" holdrecbox=%lld\n", (long long)g_statHoldRecBoxHits.load());
            if (const char* rf = std::getenv("GDREACH_FILE")) if (std::FILE* rfh = std::fopen(rf, "a")) {
                std::fprintf(rfh, "%s", outPath.c_str());
                for (int ri = 0; ri < reachc::N; ++ri) std::fprintf(rfh, " %s=%lld", reachc::kName[ri], g_reachCnt[ri].load());
                std::fprintf(rfh, " holdrecbox=%lld\n", (long long)g_statHoldRecBoxHits.load());
                std::fclose(rfh);
            }
        }
        if (g_holdRecBox && g_statHoldRecBoxHits.load() > 0)
            std::printf("holdrecbox: %lld box-ticks left out of the punch hold\n", g_statHoldRecBoxHits.load());
        if (diedT >= 0) {
            std::printf("portseen6: slot overflow %lld\n", (long long)g_portSeenOverflow.load());
    portAuditPrint();
    capAuditPrint();
            std::printf("spdseenall: spill nodes %zu\n", spdSpillCount());
            std::printf("REPLAY: model DIED at t=%lld x=%.1f (y=%.2f vy=%.3f "
                        "mode=%d grounded=%d dual=%d y2=%.2f vy2=%.3f held=%d)\n",
                        diedT, diedX, (double)s.y, (double)s.vy, (int)s.mode,
                        (int)s.grounded, (int)s.dual, (double)s.y2,
                        (double)s.vy2, (int)curIn);

            if (*g_deadWhy) {
                std::printf("REPLAY: cause=%s", g_deadWhy);
                if (g_deadObj)
                    std::printf(" obj=uid%d id%d %gx%g @%.2f,%.2f (now %.2f,%.2f)",
                                g_deadObj->uid, g_deadObj->id,
                                2 * g_deadObj->hw, 2 * g_deadObj->hh,
                                (double)g_deadCx, (double)g_deadCy,
                                g_deadObj->cx, g_deadObj->cy);

                if (g_deadObj) {
                    const char* home = "?";
                    auto in = [&](const std::vector<Obj>& v) {
                        return !v.empty() && g_deadObj >= v.data()
                               && g_deadObj < v.data() + v.size();
                    };
                    if (in(L.objs)) home = "L.objs";
                    else if (in(L.dyn.objs)) home = "L.dyn";
                    else if (in(L.slopes)) home = "L.slopes";
                    else for (int fi = 1; fi < 4; ++fi)
                        if (g_frameLv[fi]) {
                            if (in(g_frameLv[fi]->objs)) { home = "frame.objs"; break; }
                            if (in(g_frameLv[fi]->dyn.objs)) { home = "frame.dyn"; break; }
                            if (in(g_frameLv[fi]->slopes)) { home = "frame.slopes"; break; }
                        }
                    std::printf(" from=%s", home);
                }
                std::printf("\n");
            }
            else if (g_shDeathNote.t >= 0 && g_shDeathNote.t >= diedT - 1 && g_shDeathNote.t <= diedT + 1) {

                std::printf("REPLAY: shadow-cause=collide.hpp:%d", g_shDeathNote.why);
                if (g_shDeathNote.uid >= 0) {
                    const Obj* ko = nullptr;
                    auto find = [&](const std::vector<Obj>& v) { for (const Obj& o : v) if (o.uid == g_shDeathNote.uid) { ko = &o; return true; } return false; };
                    if (!find(L.objs) && !find(L.dyn.objs) && !find(L.slopes))
                        for (int fi = 1; fi < 4 && !ko; ++fi)
                            if (g_frameLv[fi] && !find(g_frameLv[fi]->objs) && !find(g_frameLv[fi]->dyn.objs)) find(g_frameLv[fi]->slopes);
                    if (ko) std::printf(" obj=uid%d id%d %gx%g @%.2f,%.2f", ko->uid, ko->id, 2 * ko->hw, 2 * ko->hh, ko->cx, ko->cy);
                    else std::printf(" obj=uid%d (not in the level tables)", g_shDeathNote.uid);
                } else std::printf(" (no object named: a rule of the pass)");
                std::printf(" at step t=%lld\n", g_shDeathNote.t);
            }
        }
        else if (windowEnd)
            std::printf("REPLAY: WINDOW END at t=%lld x=%.1f (--replaywin %lld)\n", lastT, (double)s.xAbs, replayWin);
        else
            std::printf("REPLAY: SURVIVED to t=%lld x=%.1f (goal %.1f)\n",
                        lastT, (double)s.xAbs, goalX);

        if (g_seedDump >= 0 && !sawSeedTick)
            std::printf("seedrotq: t=%d NOT REACHED - this walk ended at "
                        "t=%lld, so there is no state to seed from\n",
                        g_seedDump, lastT);
        std::printf("trace -> %s.trace.csv\n", outPath.c_str());
        shadowStepPrint();
        std::printf("formularec: %lld formula-driven placements read the recording, %lld took "
                    "the formula (a box the state and the attempt disagree on)\n",
                    g_formulaRecHit.load(), g_formulaRecMiss.load());
        g_snapOut = nullptr;
        return 0;
    }

    struct CoinTables {
        decltype(L)& L;
        decltype(passedOn)& passedOn;
        decltype(tapGive)& tapGive;
        decltype(tapGateBits)& tapGateBits;
        decltype(gatedMask)& gatedMask;
        decltype(tapMissX)& tapMissX;
        decltype(tapMissY)& tapMissY;
        decltype(coinGate)& coinGate;
        decltype(tapSole)& tapSole;
        decltype(coinEnable)& coinEnable;
        decltype(coinReq)& coinReq;
        decltype(coinPruneOk)& coinPruneOk;
    };
    const CoinTables coinTables{L, passedOn, tapGive, tapGateBits, gatedMask, tapMissX,
                                tapMissY, coinGate, tapSole, coinEnable, coinReq, coinPruneOk};
    const CurrentRules<CoinTables> rules{goalX, coinOn, coinAll, coinTables};

    if (g_trigLive.on && !g_xTrackBtn.empty()) g_trigLive.ensure();
    if (gdev::g_tapFed && !startStateLoaded && !g_xTrack.empty() && g_xTrackBtn.size() == g_xTrack.size() && g_xTrackMode.size() == g_xTrack.size()) {
        bool every = true;
        for (const int8_t b : g_xTrackBtn) if (b < 0) { every = false; break; }
        if (every) {
            std::map<long long, ButtonEdges> edgeAt;

            bool two = g_tapByPlayer && g_twoPlayer && g_xTrackBtn2.size() == g_xTrack.size();
            if (two) for (const int8_t b : g_xTrackBtn2) if (b < 0) { two = false; break; }
            for (int body = 0; body < (two ? 2 : 1); ++body) {
                int prevBtn = 0;
                for (size_t k = 0; k < g_xTrack.size(); ++k) {
                    const int lvl = body ? g_xTrackBtn2[k] : g_xTrackBtn[k];
                    if (lvl == prevBtn) continue;
                    const int mdx = g_xTrackMode[k] >= 0 ? (int)g_xTrackMode[k] : (int)init.mode;
                    ButtonEdges& at = edgeAt[(long long)g_xTrack[k].first - 1 + (mdx == 1 || mdx == 3 ? 2 : 1)];
                    const int bits = (g_tapByPlayer && g_twoPlayer && !two) ? 3 : 1 << body;
                    (lvl ? at.press : at.release) |= bits;
                    prevBtn = lvl;
                }
            }
            if (!edgeAt.empty()) {
                std::unordered_map<long long, double> xAt;
                for (const auto& r : g_xTrack) xAt[(long long)r.first] = r.second;
                const auto& taps = gdtrig::g_togTable.taps;
                uint64_t dig = 0; uint32_t win = 0;
                uint8_t tapN[8] = {}, tapAge[8] = {}, tapDown = 0;
                long long nHeard = 0;
                for (long long kt = edgeAt.begin()->first; kt <= (long long)t0; ++kt) {
                    win = (win << 1) & gdev::g_tapWinMask;
                    for (const gdtrig::TogTap& tp : taps)
                        if (tp.chain && !tp.perPress && tp.slot >= 0 && tapN[tp.slot] >= tp.cap && tapAge[tp.slot] < tp.sat) ++tapAge[tp.slot];
                    const auto ei = edgeAt.find(kt);
                    if (ei == edgeAt.end()) continue;
                    const auto xi = xAt.find(kt - 1);
                    if (xi == xAt.end()) continue;
                    std::vector<int> evs;
                    for (size_t k = 0; k < taps.size(); ++k) {
                        const gdtrig::TogTap& tp = taps[k];
                        const int ed = tapEdgeOf(ei->second, g_tapByPlayer ? tp.by : 1, tp.thold != 0);
                        if (!ed || !tp.chain || !(xi->second >= tp.cx) || xi->second >= tp.stopCx) continue;
                        if (!tp.narrow) evs.push_back(gdev::kTapTok + 4 * (int)k + ed);
                        if (tp.perPress) win |= 1u;
                        if (tp.slot >= 0 && tapN[tp.slot] < tp.cap) ++tapN[tp.slot];
                        if (!tp.narrow) gdev::tapEdgeNote(tapDown, tp.slot, ed);
                        ++nHeard;
                    }
                    if (!evs.empty()) dig = gdev::evChainAdd(dig, kt, evs);
                }
                if (nHeard > 0) {
                    init.evgate = dig;
                    std::memcpy(init.tapN, tapN, sizeof tapN);
                    std::memcpy(init.tapAge, tapAge, sizeof tapAge);
                    init.tapWin = win;
                    init.tapDown = tapDown;
                    std::printf("tapfeed: %lld Tap edge(s) heard before the anchor (t0=%lld), from the track's button column\n", nHeard, (long long)t0);
                }
            }
        }
    }
    if (t0 > 0) g_evPreAnchor = (long long)t0;
    if (gdtrig::g_collEvent && t0 > 0 && !startStateLoaded) { gdev::g_collAnchorT = (long long)t0; init.collOn = gdev::kCollUnknown; }
    rules.init(init);

    g_progress.begin(t0, horizon > 0 ? std::min(tEnd, t0 + 2 * horizon) : tEnd);
    struct ProgressGuard { ~ProgressGuard() { g_progress.end(); } } progressGuard;

    double pp[7] = {0, 0, 0, 0, 0, 0, 0};

    struct PostProf {
        bool armed = false;
        std::chrono::steady_clock::time_point searchEnd;
        double walkMs = 0, walkShMs = 0; int walks = 0;
        ~PostProf() {
            if (!armed) return;
            const double all = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - searchEnd).count();
            std::printf("postprof: after the search %.0f ms: witness walk %.0f ms in %d walk(s) (the trigger shadow inside them %.0f ms), the rest %.0f ms\n", all, walkMs, walks, walkShMs, all - walkMs);
            g_stagePostMs += all; g_stageWalkMs += walkMs; g_stageWalks += walks;
        }
    } postProf;
    auto ppLast = std::chrono::steady_clock::now();
    auto ppMark = [&](int b) {
        if (g_memMark && g_memMarkWin) { char mb[24]; std::snprintf(mb, sizeof mb, "layer stage %d done", b); g_memMark(mb); }
        if (!g_phaseProf) return;
        const auto n = std::chrono::steady_clock::now();
        pp[b] += std::chrono::duration<double>(n - ppLast).count();
        g_ppMain[b] += std::chrono::duration<double>(n - ppLast).count();
        g_ppAnyMark = n;
        ppLast = n;
    };
    const auto ppStart = std::chrono::steady_clock::now();
    psamp::start();

    struct SearchIn {
        decltype(t0)& t0;
        decltype(dbgLayers)& dbgLayers;
        decltype(init)& init;
        decltype(horizon)& horizon;
        decltype(planCut)& planCut;
        decltype(goalX)& goalX;
        decltype(tEnd)& tEnd;
        decltype(curDxF)& curDxF;
        decltype(model)& model;
        decltype(pool)& pool;
        decltype(kParallelMin)& kParallelMin;
        decltype(ppMark)& ppMark;
        decltype(checkWanted)& checkWanted;
    };
    struct SearchOutcome {
        decltype(bestT)& bestT;
        decltype(bestX)& bestX;
        decltype(goalState)& goalState;
        decltype(solved)& solved;
        decltype(maxAlive)& maxAlive;
        decltype(capDropped)& capDropped;
        decltype(capHits)& capHits;
        double& capHitX0;
        decltype(cellCuts)& cellCuts;
        decltype(cellSpared)& cellSpared;
        decltype(cellTwinsKept)& cellTwinsKept;
        decltype(census)& census;
        decltype(twin)& twin;
    };
    struct SearchEnv {
        SearchIn in;
        SearchOutcome outcome;
    };

    struct AutoFire { int fireT; double fireX, lockLastX; };
    std::vector<AutoFire> autoBeforeSearch;
    for (const AutoTrig& A : g_autoTrig) autoBeforeSearch.push_back({A.fireT, A.fireX, A.lockLastX});

    struct RlAuto { int fireT; double fireX; int fireSpreadT; double lockLastX; };
    struct RlRot { int firedT, revT; };
    auto rlSaveTrig = [](std::vector<RlAuto>& a, std::vector<RlRot>& r) {
        a.clear();
        r.clear();
        for (const AutoTrig& A : g_autoTrig) a.push_back({A.fireT, A.fireX, A.fireSpreadT, A.lockLastX});
        for (const RotTrig& R : g_rotTrig) r.push_back({R.firedT, R.revT});
    };
    std::vector<RlAuto> rlAutoBefore;
    std::vector<RlRot> rlRotBefore;
    rlSaveTrig(rlAutoBefore, rlRotBefore);
    SearchResult found;
    {
        SearchEnv se{
            {t0, dbgLayers, init, horizon, planCut, goalX, tEnd, curDxF, model, pool, kParallelMin,
             ppMark, checkWanted},
            {bestT, bestX, goalState, solved, maxAlive, capDropped, capHits, capHitX0, cellCuts, cellSpared,
             cellTwinsKept, census, twin}};

        ++g_run.calls;
        int rc = g_searchMethod == 1   ? searchBeam(se, rules, found)
                 : g_searchMethod == 2 ? searchMontecarlo(se, rules, found)
                                       : searchLayers(se, rules, found);

        if (rc < 0 && found.kind == SearchResult::Declined && g_declineToLadder) {
            std::printf("search: declined -- the layer DP answers this call under the cap ladder\n");
            g_declinedToLadder = true;
            return 0;
        }
        if (rc < 0 && found.kind == SearchResult::Declined) {
            std::printf("search: declined -- the layer DP answers this call\n");
            found = SearchResult{};
            rc = searchLayers(se, rules, found);
        }
        if (!found.deterministic) ++g_run.nondet;
        if (rc >= 0) return rc;
    }

    if (g_fireBCheck)
        std::printf("firebcheck: bit-without-tick=%llu tick-without-bit=%llu too-early=%llu"
                    " (both must be 0)\n", g_fireBNoTick, g_fireBNoBit, g_fireBTooEarly);
    std::printf("portseen6: slot overflow %lld\n", (long long)g_portSeenOverflow.load());
    portAuditPrint();
    capAuditPrint();
    lossyStatPrint();
            std::printf("spdseenall: spill nodes %zu\n", spdSpillCount());
    std::printf("capstat: maxAlive=%zu capHits=%lld dropped=%lld cap=%zu\n",
                maxAlive, capHits, capDropped, g_aliveCap);
    if (g_dupBatchLayers > 0 || g_dupBatchCheck) {
        std::printf("dupbatch: %lld layers; %lld leaders took %lld followers (%lld parents) into their pass; checked %lld, mismatches %lld\n",
                    g_dupBatchLayers, g_dupBatchLeaders, g_dupBatchFollowers, g_dupBatchParents, g_dupBatchChecked, g_dupBatchMismatch);
        std::printf("dupbatch: groups keyed with their touch fire ticks too (the model's own placement can stand): named groups only %lld, a blind timeline %lld, a ground-clamped mover %lld\n",
                    g_dupBatchFireKeyed[1], g_dupBatchFireKeyed[3], g_dupBatchFireKeyed[5]);
        std::printf("dupbatch: groups keyed without their ticks: a turned frame %lld, a mover with no supply slot %lld; their builds that noted the ticks they read %lld: every tick (the previous place was carried over) %lld, some %lld, none %lld; candidates a leader did not take for a tick it read %lld\n",
                    g_dupBatchFireKeyed[2], g_dupBatchFireKeyed[4], g_dupBatchRead[0] + g_dupBatchRead[1] + g_dupBatchRead[2], g_dupBatchRead[0], g_dupBatchRead[1], g_dupBatchRead[2], g_dupBatchRead[3]);
    }
    if (g_supObs) {
        const SupObsStat& S = g_supObsStat;
        std::printf("supobs: %lld placed mover-ticks of the lists (frame 0); half size: as at load %lld (the shadow scaled %lld of them), other than at load %lld (shadow scale other than 1: %lld, of which load x scale gives the model's size %lld; "
                    "shadow scale 1: %lld), no row %lld, largest difference %.4f (uid %d); supplied x outside the list's window %lld (near %lld, portals %lld, pads %lld, orbs %lld, slopes %lld)\n",
                    S.placed, S.sizeLoad, S.scaledButLoad, S.sizeDiff, S.sizeDiffScaled, S.sizeScaledMatch, S.sizeDiffUnscaled, S.noRow, S.maxDiff, S.maxDiffUid,
                    S.outWin, S.outWinBy[0], S.outWinBy[1], S.outWinBy[2], S.outWinBy[3], S.outWinBy[4]);
    }
    shadowStepPrint();

    {
        std::printf("groupxsplit: gap>2*%.0f+|dx| layers-split=%lld max-parts=%d\n",
                    kGroupWinMargin, g_groupXSplitLayers, g_groupXSplitMax);
        g_groupXSplitLayers = 0;
        g_groupXSplitMax = 0;
    }
    if (g_heldCellCap && g_heldAll)
        std::printf("cellcap: spared=%lld cut=%lld twinsKept=%lld (layers over the cap in states "
                    "whose cells fit / layers cut by cells / twins kept past the cap)\n",
                    cellSpared, cellCuts, cellTwinsKept);
    if (g_searchCensus > 0) census.print();
    census.writeRows();
    twin.print();
    camyPrint();
    if (g_camy) g_outcome.camy = camySummary();
    if (g_touchRetimeMixed) {
        g_outcome.mixed = mixedSummary();
        g_mixedPrinted = true;
        std::printf("touchretimemixed: %s\n", g_outcome.mixed.c_str());
    }
    if (g_shStats.eligible.load() > 0) g_outcome.shstep = shadowStepSummary();

    if (g_coinDbgT >= 0 && coinOn)
        for (size_t i = 0; i < L.coins.size() && i < 8; ++i) {

            if (g_coinNearDy[i] < 0.0) {
                std::printf("coinnear: coin=%zu at (%.0f,%.0f) NEVER ENTERED "
                            "(seen=%lld, the coin test reached x=%.0f, this "
                            "coin's x bound starts at %.0f)%s\n",
                            i, L.coins[i].cx, L.coins[i].cy, g_coinSeen[i],
                            g_coinProbeMaxX, L.coins[i].cx - L.coins[i].hw - 15.0,
                            (g_coinProbeMaxX < L.coins[i].cx - L.coins[i].hw - 15.0)
                                ? "  <-- NOT YET: the search never got this far"
                                : "  <-- a real zero: the search passed it and no "
                                  "state was inside the x bound");
                continue;
            }
            std::printf("coinnear: coin=%zu at (%.0f,%.0f) closest |dy|=%.3f at "
                        "t=%lld player=(%.3f,%.3f)  yBound=%.1f  seen=%lld%s\n",
                        i, L.coins[i].cx, L.coins[i].cy, g_coinNearDy[i],
                        g_coinNearT[i], g_coinNearX[i], g_coinNearY[i],
                        L.coins[i].hh + 15.0, g_coinSeen[i],
                        (g_coinNearDy[i] <= L.coins[i].hh + 5.0) ? "  <-- inside" : "");
        }
    if (g_keyCensus) {
        long long tot = 0;
        for (int b = 0; b < kTouchBits; ++b) tot += g_keyCount[b].load();
        std::printf("keycensus: total=%lld over %zu boxes\n", tot, g_touch.size());
        for (size_t b = 0; b < g_touch.size() && b < (size_t)kTouchBits; ++b)
            std::printf("keycensus: box=%zu uid=%d cx=%.0f moveTicks=%lld splits=%lld\n",
                        b, g_touch[b].uid, g_touch[b].cx,
                        (long long)(b < g_touchMoveTicks.size() ? g_touchMoveTicks[b] : -1),
                        (long long)g_keyCount[b].load());
    }
    clearReport();
    g_outcome.capHits = capHits;
    g_outcome.capHitX0 = capHitX0;
    if (!g_fixups.empty()) {
        std::printf("fixups: %lld transitions overridden this call\n",
                    g_fixupHits);
        if (g_fixKillWorld)
            std::printf("fixkillworld: %lld kill-record lookup(s) came up empty because the record's killer is off (%zu moving object(s) known)\n",
                        (long long)g_fixKillStale.load(), g_dynKillUids.size());

        const FixupCensusRow fc = fixupCensus();
        for (int f = 0; f < 4; ++f)
            for (int r = 0; r < 2; ++r)
                if (frameRevReach(f, r) || fc.call[f][r] || fc.hit[f][r])
                    std::printf("framerev: f%d rev%d steps=%lld lookups=%lld hits=%lld\n",
                                f, r, frameRevReach(f, r), fc.call[f][r], fc.hit[f][r]);
        const auto perFrame = [](const long long (&n)[4][2], int f) { return n[f][0] + n[f][1]; };
        std::printf("fixupcall:  f0=%lld f1=%lld f2=%lld f3=%lld rotated=%lld",
                    perFrame(fc.call, 0), perFrame(fc.call, 1),
                    perFrame(fc.call, 2), perFrame(fc.call, 3), fc.callRot);
        for (int i = 0, n = g_fixupCallRotSeen.load(); i < n; ++i)
            std::printf(" x=%.1f", g_fixupCallRotX[i]);
        std::printf("\n");
        std::printf("fixupframe: f0=%lld f1=%lld f2=%lld f3=%lld rotated=%lld",
                    perFrame(fc.hit, 0), perFrame(fc.hit, 1),
                    perFrame(fc.hit, 2), perFrame(fc.hit, 3), fc.hitRot);
        for (int i = 0, n = g_fixupRotSeen.load(); i < n; ++i)
            std::printf(" x=%.1f", g_fixupRotX[i]);
        std::printf("\n");
    }

    if (g_refWatch)
        std::printf("refwatch: %s%s%s%s\n",
                    g_refLostAt < 0 ? "CARRIED to the end"
                                    : "lost (see the line above)",

                    g_refAdoptT >= 0 ? " -- a SUBSTITUTE lineage since t=" : "",
                    g_refAdoptT >= 0 ? std::to_string(g_refAdoptT).c_str() : "",
                    g_refAdoptT >= 0 ? (", overlooked:" + g_refAdoptFields).c_str() : "");
    psamp::flush();
    if (g_phaseProf) {
        ppMark(6);
        if (g_layerProf.f) { double lpT[LayerProf::kMax]; const int lpN = layerProfTotals(lpT); g_layerProf.endSearch(lpT, lpN); }
        postProf.armed = true; postProf.searchEnd = std::chrono::steady_clock::now();
        const double tot = std::chrono::duration<double>(std::chrono::steady_clock::now() - ppStart).count();
        ppOut("phaseprof: layers=%lld total=%.2fs setup=%.2f step=%.2f dedupe=%.2f cap=%.2f "
                    "gc=%.2f mem=%.2f rest=%.2f prep=%.2f\n", bestT - t0, tot, pp[0], pp[1], pp[2],
                    pp[3], pp[4], pp[5], pp[6],
                    std::chrono::duration<double>(ppStart - cliT0).count());

        ppOut("phaseprof: setup= autotrig %.2f groupkeys %.2f rottrig+autoown %.2f prepare-rest %.2f (s)\n", g_ppSub[0], g_ppSub[1], g_ppSub[2], g_ppSub[3]);
        ppOut("phaseprof: pre-step object copies (s, cumulative): view() %.2f, activate() %.2f, memo hit %.2f, memo store %.2f, the step's assignNear %.2f, the drop of the layer's views %.2f\n", g_ppPreCopy[0], g_ppPreCopy[1], g_ppPreCopy[2], g_ppPreCopy[3], g_ppPreCopy[4], g_ppPreCopy[5]);
        ppOut("phaseprof: dupbatch pre-pass by part (s, cumulative): the state pass %.2f, group()+view %.2f, content+track hash %.2f (%lld timelines hashed of %lld groups), objects-before hash %.2f, the key's rest %.2f, autoown+insert %.2f\n", g_ppPre[0], g_ppPre[1], g_ppPre[2], g_ppPreHashed, g_ppPreGroups, g_ppPre[3], g_ppPre[4], g_ppPre[5]);
        { double sum = 0.0; for (int q = 0; q < kPpStretch; ++q) sum += g_ppStretch[q];
          ppOut("phaseprof: setup by stretch (s, cumulative): layer head+autotrig %.2f, speed groups %.2f, group keys %.2f, announce %.2f, dupbatch pre-pass %.2f, group loop head %.2f, shadow group()/activate %.2f, rottrig+autoown %.2f, model.prepare %.2f, supply movers %.2f, rest to the step %.2f; sum %.2f\n", g_ppStretch[0], g_ppStretch[1], g_ppStretch[2], g_ppStretch[3], g_ppStretch[4], g_ppStretch[5], g_ppStretch[6], g_ppStretch[7], g_ppStretch[8], g_ppStretch[9], g_ppStretch[10], sum); }
        ppOut("phaseprof: prepare= seek %.2f applyTriggers %.2f near %.2f other-windows %.2f touch+coins+follow %.2f veto+solidorder %.2f (s)\n", g_ppSub[4], g_ppSub[5],
                    g_ppSub[6], g_ppSub[7], g_ppSub[8], g_ppSub[9]);
        ppOut("phaseprof: prepareGroup by its own clock (entry to exit, wall seconds summed over %lld calls and threads): %.2f s -- the prepare= buckets above sum to %.2f s\n", g_ppPrepCalls.load(), (double)g_ppPrepNs.load() * 1e-9, g_ppSub[4] + g_ppSub[5] + g_ppSub[6] + g_ppSub[7] + g_ppSub[8] + g_ppSub[9]);
        ppOut("phaseprof: prepareGroup by part, each from the call's own entry or the part before (wall s summed over calls and threads): seek %.2f applyTriggers %.2f near %.2f other-windows %.2f touch+coins+follow %.2f veto+solidorder %.2f\n", (double)g_ppPrepPartNs[4].load() * 1e-9, (double)g_ppPrepPartNs[5].load() * 1e-9, (double)g_ppPrepPartNs[6].load() * 1e-9, (double)g_ppPrepPartNs[7].load() * 1e-9, (double)g_ppPrepPartNs[8].load() * 1e-9, (double)g_ppPrepPartNs[9].load() * 1e-9);
        if (g_atDiag) {
            static const char* const nm[7] = {"skipped before work", "formula object read from the recording", "formula object placed by the closed form", "placed by the area pass only", "Toggle on/off read from the supply", "idle (no controller / no rows)", "recording path (touch- or trigger-controlled)"};
            long long tot = 0; double est = 0.0;
            for (int q = 0; q < 7; ++q) { tot += g_atdStats.n[q].load(); const long long sn = g_atdStats.sampledN[q].load(); if (sn) est += (double)g_atdStats.n[q].load() * ((double)g_atdStats.sampledNs[q].load() / (double)sn) * 1e-9; }
            ppOut("atdiag: %lld visits, estimated %.2f s (sampled; the applyTriggers bucket above is %.2f s)\n", tot, est, g_ppSub[5]);
            for (int q = 0; q < 7; ++q) {
                const long long n = g_atdStats.n[q].load(), sn = g_atdStats.sampledN[q].load();
                const double mean = sn ? (double)g_atdStats.sampledNs[q].load() / (double)sn : 0.0;
                ppOut("atdiag:   %d %-48s visits %12lld (%5.1f%%)  mean %8.0f ns (%lld sampled)  est %7.2f s\n", q, nm[q], n, tot ? 100.0 * (double)n / (double)tot : 0.0, mean, sn, (double)n * mean * 1e-9);
            }
            for (int q = 0; q < 8; ++q) { g_atdStats.n[q] = 0; g_atdStats.sampledNs[q] = 0; g_atdStats.sampledN[q] = 0; }
        }
        if (g_unreadDiag) {
            static const char* const nm[7] = {"skipped", "formula read", "formula closed form", "area only", "toggle from supply", "idle", "recording path"};
            ppOut("unreaddiag: %lld calls of applyTriggersImpl (the last of each Dynamics not counted); objects placed / not kept by a collect / not even tested by one, by path:\n", g_udStats.calls.load());
            long long P = 0, U = 0, X = 0;
            for (int q = 0; q < 7; ++q) { const long long a = g_udStats.placed[q].load(), u = g_udStats.unread[q].load(), x = g_udStats.unexamined[q].load(); P += a; U += u; X += x; ppOut("unreaddiag:   %d %-22s placed %12lld  unread %12lld (%5.1f%%)  unexamined %12lld (%5.1f%%)\n", q, nm[q], a, u, a ? 100.0 * (double)u / (double)a : 0.0, x, a ? 100.0 * (double)x / (double)a : 0.0); }
            ppOut("unreaddiag:   all %-22s placed %12lld  unread %12lld (%5.1f%%)  unexamined %12lld (%5.1f%%)\n", "", P, U, P ? 100.0 * (double)U / (double)P : 0.0, X, P ? 100.0 * (double)X / (double)P : 0.0);
            ppOut("unreaddiag: the objects that take lockLastX: placed %lld, unread %lld, unexamined %lld\n", g_udStats.lockPlaced.load(), g_udStats.lockUnread.load(), g_udStats.lockUnexamined.load());
        }
        ppOut("phaseprof: groups=%lld (%.2f a layer) parents stepped=%lld (%.1f a layer, %.1f a group)\n", g_ppGroups,
                    bestT > t0 ? (double)g_ppGroups / (double)(bestT - t0) : 0.0, g_ppParents,
                    bestT > t0 ? (double)g_ppParents / (double)(bestT - t0) : 0.0,
                    g_ppGroups ? (double)g_ppParents / (double)g_ppGroups : 0.0);
        ppOut("phaseprof: step blocks wall=%.2f s, children's work=%.2f thread-s, on %d threads => %.0f%% busy; %lld of the groups stepped on one thread\n",
                    (double)g_ppStepNs * 1e-9, (double)g_ppKidNs.load() * 1e-9, (int)g_threads,
                    g_ppStepNs > 0 ? 100.0 * (double)g_ppKidNs.load() / ((double)g_ppStepNs * (double)std::max(1, (int)g_threads)) : 0.0,
                    g_ppSerialGroups);
        ppOut("phaseprof: a child's step by part (thread-s; %lld children reached the tick): checks before the tick %.2f, the tick %.2f, after the tick %.2f, dedupe key %.2f, rest %.2f; shadow store gc %.2f s (wall, in the cap bucket)\n",
                    (long long)g_ppKidStepped.load(), (double)g_ppKidSeg[0].load() * 1e-9, (double)g_ppKidSeg[1].load() * 1e-9, (double)g_ppKidSeg[2].load() * 1e-9, (double)g_ppKidSeg[3].load() * 1e-9,
                    (double)g_ppKidSeg[4].load() * 1e-9, (double)g_ppSlGcNs * 1e-9);
        if (gdcol::g_keyObs)
            std::printf("btnobs: %lld layers, %lld states, %lld with a button-phase call in the latch; the layers hold %lld more (latch, signature) pairs with btnSig than without it, in %lld layers\n",
                        g_btnObsLayers, g_btnObsStates, g_btnObsWith, g_btnObsExtra, g_btnObsLayersSplit);
        if (gdcol::g_keyObs) {
            const RotKeyObs& R = g_rotKeyObs; const gdcol::RotAskObs& A = gdcol::g_rotAsk;
            std::printf("rotobs: %lld groups, %lld live children (cube %lld, ball %lld, other %lld), %lld keys; keys whose children differ in the angle %lld, within a quarter turn %lld (%lld children) | "
                        "oriented-box questions asked / no overlap / not the unturned box's answer / some angle could answer either way: portal-pad-orb %lld / %lld / %lld / %lld, hazard %lld / %lld / %lld / %lld, "
                        "seen-gate %lld / %lld / %lld / %lld\n",
                        R.groups, R.kids, R.byMode[0], R.byMode[1], R.byMode[2], R.keys, R.mixed, R.mixedQ, R.kidsQ,
                        (long long)A.asks[0].load(), (long long)A.miss[0].load(), (long long)A.turnedOnly[0].load(), (long long)A.open[0].load(),
                        (long long)A.asks[1].load(), (long long)A.miss[1].load(), (long long)A.turnedOnly[1].load(), (long long)A.open[1].load(),
                        (long long)A.asks[2].load(), (long long)A.miss[2].load(), (long long)A.turnedOnly[2].load(), (long long)A.open[2].load());
            std::printf("boost2obs: %lld groups with dual children, %lld of them; second exemption bit up: %lld on a ship / ufo / swing outside the band, %lld on a flying body inside it (cleared before it is read), "
                        "%lld on a body that does not read it now | distinct keys %lld, without the bit's term %lld, without it on the inside-the-band children only %lld\n",
                        g_boost2Obs.groups, g_boost2Obs.dualKids, g_boost2Obs.up[0], g_boost2Obs.up[1], g_boost2Obs.up[2], g_boost2Obs.keys, g_boost2Obs.keysNoBit, g_boost2Obs.keysCanon);
            std::printf("boostobs: %lld groups, %lld live children; first exemption bit up: %lld on a ship / ufo / swing its next update does not clear, %lld on a flying body it clears unread, "
                        "%lld on a body that does not read it now | distinct keys %lld, without the bit's term %lld, without it on the cleared-unread children only %lld\n",
                        g_boost1Obs.groups, g_boost1Obs.kids, g_boost1Obs.up[0], g_boost1Obs.up[1], g_boost1Obs.up[2], g_boost1Obs.keys, g_boost1Obs.keysNoBit, g_boost1Obs.keysCanon);
        }
        if (g_stateCross) {
            std::printf("statecross: %lld late crossings noted, %lld records lost (xcOver)\n", (long long)g_crossNoted.load(),
                        (long long)g_crossOver.load());
            size_t nMove = 0, nHead = 0;
            for (size_t i = 0; i < g_crossHead.size(); ++i) {
                nMove += g_crossHead[i] >= 0;
                nHead += g_crossHead[i] == (int)i;
            }
            std::printf("statecross: %zu moving triggers at %zu x (--crosscx %s)\n", nMove, nHead, g_crossCxHeads ? "on" : "off");
        }
        const CenStats& cs = g_cen;
        std::printf("census: ticks=%lld always-objects/tick=%.0f | near unchanged=%lld moved=%lld | ahead unchanged=%lld moved=%lld | "
                    "behind unchanged=%lld moved=%lld (of which never-forward unchanged=%lld moved=%lld, can-catch-up unchanged=%lld moved=%lld) | "
                    "unchanged: anchor fired=%lld unfired=%lld\n", cs.ticks, cs.ticks ? (double)cs.n / (double)cs.ticks : 0.0,
                    cs.zone[0][0], cs.zone[0][1], cs.zone[1][0], cs.zone[1][1], cs.zone[2][0], cs.zone[2][1],
                    cs.never[0], cs.never[1], cs.behindCatch[0], cs.behindCatch[1], cs.idleFired, cs.idleUnfired);
    }
    if (g_rjOn)
        std::printf("rejoin: t0=%lld after=%lld reached=%lld layers=%lld exact=%lld(m%d,n%lld) "
                    "near2=%lld(m%d,n%lld) near8=%lld(m%d,n%lld)\n",
                    t0, g_rjAfter, bestT, g_rjLayers,
                    g_rjFirst[0], g_rjMode[0], g_rjLayersNear[0],
                    g_rjFirst[1], g_rjMode[1], g_rjLayersNear[1],
                    g_rjFirst[2], g_rjMode[2], g_rjLayersNear[2]);

    if (checkWanted) {
        while (g_check.enabled.load(std::memory_order_acquire)
               && !g_check.cancel.load(std::memory_order_acquire)
               && g_check.judged.load(std::memory_order_acquire) < g_check.published())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        if (g_check.cancel.load(std::memory_order_acquire)) {
            std::printf("CANCELLED: after the search, waiting on a checkpoint (search abandoned "
                        "by the caller)\n");
            std::fflush(stdout);
            g_outcome.verdict = VerdictCancelled;
            g_outcome.cancelT = bestT;
            g_outcome.deepT = bestT;
            g_outcome.deepX = bestX;
            return 3;
        }
    }

    if (found.kind == SearchResult::Partial) {
        solved = true;
        goalState = found.goal;
        planCut = 0;
        std::printf("PARTIAL: frontier died at t=%lld x=%.1f, emitting the "
                    "deepest branch\n", found.t, found.x);

        g_outcome.verdict = VerdictPartial;
        g_outcome.deepT = bestT;
        g_outcome.deepX = bestX;
    }

    auto coinWallAt = [&](double x) -> int {
        if (!coinOn) return -1;
        for (size_t ci = 0; ci < L.coins.size() && ci < coinPruneOk.size(); ++ci) {
            if (!coinPruneOk[ci]) continue;
            const double edge = (double)L.coins[ci].cx + (double)L.coins[ci].hw;
            if (x >= edge - 5.0 && x <= edge + 40.0) {
                std::printf("coinwall: the frontier died at coin %zu's miss prune (x %.1f, far "
                            "edge %.1f)\n", ci, x, edge);
                return (int)ci;
            }
        }
        return -1;
    };
    if (g_outcome.deepX >= 0.0 && coinOn) {
        const int cw = coinWallAt(bestX);
        if (cw >= 0) g_outcome.coinWall = cw;
    }
    if (found.kind == SearchResult::NoPlan) {
        std::printf("FAILED: frontier died at t=%lld x=%.1f\n", found.t, found.x);
        g_outcome.verdict = VerdictFailed;
        g_outcome.deepT = bestT;
        g_outcome.deepX = bestX;

        const std::vector<State>& prev = found.lastLayer;
        for (size_t i = 0; i < prev.size() && i < 12; ++i)
            std::printf("  prev[%zu]: y=%.2f vy=%.2f mode=%d g=%d held=%d\n", i,
                        (double)prev[i].y, (double)prev[i].vy, (int)prev[i].mode,
                        (int)prev[i].grounded, (int)prev[i].held);
        return 1;
    }

    if (g_outcome.verdict == VerdictPartial)
        std::printf("SOLVED at x=%.0f, reconstructing plan (verdict PARTIAL: the deepest branch, t=%lld "
                    "x=%.1f)\n", (double)goalState.y * 0 + goalX, (long long)g_outcome.deepT,
                    (double)g_outcome.deepX);
    else
        std::printf("SOLVED at x=%.0f, reconstructing plan\n", (double)goalState.y * 0 + goalX);
        if (g_hsMergeAudit)
            std::printf("hsmergeaudit: stored %lld, dropped %lld (shadow-distinct from both survivors %lld), replaced %lld (distinct %lld)\n", g_hsMergeStored.load(), g_hsMergeDropped.load(),
                        g_hsMergeDroppedDistinct.load(), g_hsMergeReplaced.load(), g_hsMergeReplacedDistinct.load());

    g_inRecon = true;
    if (g_outcome.verdict != VerdictPartial) g_outcome.verdict = VerdictSolved;

    std::vector<uint8_t> lvl = std::move(found.inputs);

    if (planCut > 0 && (long long)lvl.size() > planCut - t0)
        lvl.resize((size_t)std::max<long long>(0, planCut - t0));

    if (g_rjJoinT >= 0 && (long long)lvl.size() == g_rjJoinT - t0) {
        size_t added = 0;
        for (long long k = g_rjJoinT + 1;; ++k) {
            const auto it = g_rjRows.find(k);
            if (it == g_rjRows.end() || it->second.act < 0) break;
            lvl.push_back((uint8_t)it->second.act);
            ++added;
        }
        std::printf("rejoin: the plan carries on with %zu ticks of the old plan's inputs\n", added);
    } else if (g_rjJoinT >= 0) {
        std::printf("rejoin: the prefix is %zu ticks, not %lld - not joined\n", lvl.size(),
                    g_rjJoinT - t0);
    }
    std::vector<uint8_t> modeAt(lvl.size(), 0);

    std::vector<State> rlStates;
    std::vector<double> rlLockX;
    uint8_t rlKind0 = kDeathPhysics;
    uint8_t pubKind = kDeathPhysics;
    std::vector<RlAuto> rlAutoPlan;
    std::vector<RlRot> rlRotPlan;
    rlSaveTrig(rlAutoPlan, rlRotPlan);

    auto witnessWalk = [&]() {
        struct WalkTimer {
            PostProf& p; std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now(); double sh0 = g_trigLive.grpTotalMs;
            ~WalkTimer() { p.walkMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); p.walkShMs += g_trigLive.grpTotalMs - sh0; ++p.walks; }
        } walkTimer{postProf};
        std::ofstream tr(outPath + ".trace.csv");

        tr.precision(10);

        tr << "tick,x,y,vy,mode,grounded,dual,y2,vy2,flip2,act,flip,frame"
              ",rotspent,rotchan,rotrev,dead,key\n";
        std::ofstream sn;
        if (!snapLogPath.empty()) {
            sn.open(snapLogPath);
            g_snapOut = &sn;
        }
        State s = init;

        if (startStateLoaded) restoreStateWorld(startSF, L);

        FlyBand rBand;
        size_t rIdx = 0;

        float rDxF = kDxF;
        size_t rSpd = 0;
        auto rGate = [&](const Obj& o) { return o.cx - o.hw - kCubeHalf; };
        while (rSpd < L.speeds.size() && rGate(L.speeds[rSpd]) <= x0) {
            rDxF = dxForSpeedId(L.speeds[rSpd].id);
            ++rSpd;
        }

        if (g_startSpeedMul > 0.0) rDxF = dxForSpeedMul(g_startSpeedMul);

        if (g_witnessAuto || g_stateCross) {
            for (size_t ai = 0; ai < g_autoTrig.size() && ai < autoBeforeSearch.size(); ++ai) {
                g_autoTrig[ai].fireT = autoBeforeSearch[ai].fireT;
                g_autoTrig[ai].fireX = autoBeforeSearch[ai].fireX;
                g_autoTrig[ai].lockLastX = autoBeforeSearch[ai].lockLastX;
            }
            g_rolloutFiresAuto = true;
        }
        struct RolloutAutoOff {
            ~RolloutAutoOff() { g_rolloutFiresAuto = false; }
        } rolloutAutoOff;
        std::ostream& trOut = tr;
        auto wrPre =
            [&](size_t i, long long t, const State& prev, State& c, bool rdead, const StepCtx& K) {

                model.fireGates(c, prev.action, (int)lvl[i], K, (int)prev.frame, t, rdead);

                if (rdead) {
                    if (g_resimDead == 0) {

                        if (!g_deadWhy || !*g_deadWhy) {
                            g_deadWhy = "shadow/record-kill";
                            g_deadKind = kDeathPhysics;
                        }
                        g_resimFirst = (int)t;
                        g_resimWhy = g_deadWhy;
                        rlKind0 = g_deadKind;
                        pubKind = g_deadKind;

                        {
                            double wxR, wyR;
                            fromFrame((int)c.frame, (double)c.xAbs, (double)c.y, wxR, wyR);
                            g_resimPX = (float)wxR;
                        }

                        g_resimUid = g_deadObj ? g_deadObj->uid : -1;
                        g_resimObjX = g_deadCx;
                        g_resimObjY = g_deadCy;
                        g_resimTrig = prev.trig;

                        g_resimFrame = (int)c.frame;
                    }
                    g_resimLast = (int)t;
                    ++g_resimDead;
                }
                ++g_resimTicks;
            };
        auto wrPost = [&](size_t i, long long t, const State& s, bool rdead) {
                modeAt[i] = s.mode;

                if (!rdead) {
                    g_deadWhy = "";
                    g_deadObj = nullptr;
                    g_deadCx = g_deadCy = 0.f;
                    g_deadKind = kDeathPhysics;
                }
                {
                    if (rlStates.size() <= i) rlStates.resize(i + 1);
                    rlStates[i] = s;
                    const size_t nA = g_autoTrig.size();
                    if (rlLockX.size() < (i + 1) * nA) rlLockX.resize((i + 1) * nA);
                    for (size_t a = 0; a < nA; ++a) rlLockX[i * nA + a] = g_autoTrig[a].lockLastX;
                }
                trOut << t << ',' << (double)s.xAbs << ',' << s.y << ',' << s.vy << ','
                   << (int)s.mode << ',' << (int)s.grounded << ',' << (int)s.dual
                   << ',' << s.y2 << ',' << s.vy2 << ',' << (int)s.flip2 << ','
                   << (int)lvl[i] << ',' << (int)s.flip << ',' << (int)s.frame
                   << ',' << s.rotSpent << ',' << (int)s.rotChan
                   << ',' << (unsigned)s.rotRev << ',' << (rdead ? 1 : 0)
                   << ',' << (unsigned long long)keyOf(s, (long long)t) << "\n";

                if (g_rjJoinT >= 0 && (long long)t > g_rjJoinT && g_outcome.rejoinBadT < 0) {
                    const auto ot = g_rjRows.find((long long)t);
                    if (ot != g_rjRows.end()) {
                        const RefRow& o = ot->second;
                        const char* why = nullptr;
                        if ((o.mode >= 0 && (int)s.mode != o.mode) || (o.flip >= 0 && (int)s.flip != o.flip)
                            || (o.frame >= 0 && (int)s.frame != o.frame))
                            why = "mode/flip/frame";
                        else if (std::fabs((double)s.y - o.y) > g_refEps
                                 || std::fabs((double)s.vy - o.vy) > g_refEps)
                            why = "y/vy";
                        else if (rdead && o.dead == 0)
                            why = "a kill the old walk did not have";
                        if (why) {
                            g_outcome.rejoinBadT = (long long)t;
                            g_outcome.rejoinBadWhy = why;
                            std::printf("rejoin: the joined walk leaves the old one at t=%lld (%s)\n",
                                        (long long)t, why);
                        }
                    }
                }
            };

        {
            g_deadObj = nullptr;
            g_deadWhy = "";
            g_deadCx = g_deadCy = 0.f;
            g_deadKind = kDeathPhysics;
        }

        g_trigLive.singlePath = true;
        s = model.rollout(s, t0, lvl, rDxF, wrPre, wrPost);
        g_trigLive.singlePath = false;
        g_snapOut = nullptr;
    };

    auto resimLadder = [&]() {

        if (g_resimDead == 0 || g_resimFirst <= t0 || rlKind0 != kDeathPhysics) return;
        if (g_searchMethod != 0) return;
        if (!g_resimLadderPartial && g_outcome.verdict != VerdictSolved) return;
        if (g_resimLadderHold && g_outcome.verdict == VerdictPartial) {
            std::printf("resimladder: the walk dies at t=%d; a PARTIAL in a cap-ladder attempt is left "
                        "to the ladder\n", g_resimFirst);
            return;
        }
        if (!(g_outcome.verdict == VerdictSolved
              || (g_outcome.verdict == VerdictPartial
                  && (long long)g_resimFirst + kResimLadderRungs[0] < g_outcome.deepT)))
            return;
        struct Walked {
            std::vector<uint8_t> lvl, modeAt;
            std::string trace;
            long long dead = 0, ticks = 0, dieRecon = 0, planCut = 0;
            int first = -1, last = -1, uid = -1, frame = -1;
            const char* why = nullptr;
            float px = 0.f, ox = 0.f, oy = 0.f;
            TouchMask trig{};
            std::vector<std::pair<const char*, long long>> dieReconWhy;
            long long rjJoinT = -1, rejoinT = -1, rejoinBadT = -1;
            const char* rejoinBadWhy = nullptr;
        };
        auto keep = [&](Walked& w) {
            w.lvl = lvl;
            w.modeAt = modeAt;
            std::ifstream in(outPath + ".trace.csv", std::ios::binary);
            w.trace.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            w.dead = g_resimDead; w.ticks = g_resimTicks; w.dieRecon = g_dieRecon; w.planCut = planCut;
            w.first = g_resimFirst; w.last = g_resimLast; w.uid = g_resimUid; w.frame = g_resimFrame;
            w.why = g_resimWhy; w.px = g_resimPX; w.ox = g_resimObjX; w.oy = g_resimObjY;
            w.trig = g_resimTrig; w.dieReconWhy = g_dieReconWhy;
            w.rjJoinT = g_rjJoinT; w.rejoinT = g_outcome.rejoinT;
            w.rejoinBadT = g_outcome.rejoinBadT; w.rejoinBadWhy = g_outcome.rejoinBadWhy;
        };
        auto putBack = [&](const Walked& w) {
            lvl = w.lvl;
            modeAt = w.modeAt;
            { std::ofstream o(outPath + ".trace.csv", std::ios::binary); o << w.trace; }
            g_resimDead = w.dead; g_resimTicks = w.ticks; g_dieRecon = w.dieRecon; planCut = w.planCut;
            g_resimFirst = w.first; g_resimLast = w.last; g_resimUid = w.uid; g_resimFrame = w.frame;
            g_resimWhy = w.why; g_resimPX = w.px; g_resimObjX = w.ox; g_resimObjY = w.oy;
            g_resimTrig = w.trig; g_dieReconWhy = w.dieReconWhy;
            g_rjJoinT = w.rjJoinT; g_outcome.rejoinT = w.rejoinT;
            g_outcome.rejoinBadT = w.rejoinBadT; g_outcome.rejoinBadWhy = w.rejoinBadWhy;
        };

        long long rlCut = 0, rlDeepT = -1;
        double rlDeepX = -1.0;
        bool rlSolved = false, rlPartial = false, rlHorizon = false, rlCancelled = false;

        auto researchFrom = [&](long long tr, std::vector<uint8_t>& out, long long hzProbe = 0) -> bool {
            rlSolved = rlPartial = rlHorizon = rlCancelled = false;
            rlDeepT = -1;
            const size_t ip = (size_t)(tr - t0);
            const size_t nA = g_autoTrig.size();
            if (ip == 0 || ip > rlStates.size() || ip > lvl.size() || rlLockX.size() < ip * nA) return false;
            const State sTr = rlStates[ip - 1];

            for (size_t a = 0; a < nA && a < rlAutoPlan.size() && a < rlAutoBefore.size(); ++a) {
                AutoTrig& A = g_autoTrig[a];
                const RlAuto& p = rlAutoPlan[a];
                const bool kept = rlAutoBefore[a].fireT >= 0
                                  || (p.fireT >= 0 && (long long)p.fireT - A.delay <= tr);
                const RlAuto& u = kept ? p : rlAutoBefore[a];
                A.fireT = u.fireT;
                A.fireX = u.fireX;
                A.fireSpreadT = u.fireSpreadT;

                if (g_resimLadderSpread0 && A.fireT >= 0 && (long long)A.fireT - A.delay <= tr) A.fireSpreadT = 0;
                A.lockLastX = rlLockX[(ip - 1) * nA + a];
            }
            for (size_t r = 0; r < g_rotTrig.size() && r < rlRotPlan.size() && r < rlRotBefore.size(); ++r) {
                RotTrig& R = g_rotTrig[r];
                R.firedT = (rlRotPlan[r].firedT >= 0 && (long long)rlRotPlan[r].firedT <= tr)
                               ? rlRotPlan[r].firedT : rlRotBefore[r].firedT;
                R.revT = (rlRotPlan[r].revT >= 0 && (long long)rlRotPlan[r].revT <= tr)
                             ? rlRotPlan[r].revT : rlRotBefore[r].revT;
            }
            for (int f = 0; f < 4; ++f)
                if (model.frameBound(f)) model.forgetWorld(f);
            const long long t0s = t0, cutS = planCut;
            const State initS = init;
            const float dxS = curDxF;
            const bool rjOnS = g_rjOn, rjUseS = g_rjUse;

            const long long bestTS = bestT, capHitsS = capHits, capDroppedS = capDropped;
            const double bestXS = bestX;
            const bool solvedS = solved;
            const State goalS = goalState;
            const size_t maxAliveS = maxAlive;
            const long long cellCutsS = cellCuts, cellSparedS = cellSpared, cellTwinsS = cellTwinsKept;

            const auto outS = g_outcome;
            g_outcome.horizonCut = false;
            t0 = tr;
            init = sTr;
            planCut = 0;
            if (sTr.dx > 0.f) curDxF = sTr.dx;
            bestT = tr;
            bestX = (double)sTr.xAbs;
            solved = false;
            goalState = State{};
            maxAlive = 0;
            capHits = capDropped = 0;
            cellCuts = cellSpared = cellTwinsKept = 0;
            g_rjOn = g_rjUse = false;
            g_inRecon = false;
            const bool noCheck = false;
            long long hzSearch = hzProbe > 0 ? hzProbe : horizon;
            SearchEnv se2{{t0, dbgLayers, init, hzSearch, planCut, goalX, tEnd, curDxF, model, pool,
                           kParallelMin, ppMark, noCheck},
                          {bestT, bestX, goalState, solved, maxAlive, capDropped, capHits, capHitX0, cellCuts,
                           cellSpared, cellTwinsKept, census, twin}};
            ++g_run.calls;
            SearchResult f2;
            const int rc = searchLayers(se2, rules, f2);
            g_inRecon = true;
            rlSolved = f2.kind == SearchResult::Solved;
            rlPartial = f2.kind == SearchResult::Partial;
            rlHorizon = g_outcome.horizonCut;
            rlCancelled = g_outcome.verdict == VerdictCancelled;
            rlDeepT = bestT;
            rlDeepX = bestX;
            rlCut = rlSolved ? planCut : 0;
            t0 = t0s;
            init = initS;
            planCut = cutS;
            curDxF = dxS;
            g_rjOn = rjOnS;
            g_rjUse = rjUseS;
            bestT = bestTS;
            bestX = bestXS;
            solved = solvedS;
            goalState = goalS;
            maxAlive = maxAliveS;
            capHits = capHitsS;
            capDropped = capDroppedS;
            cellCuts = cellCutsS;
            cellSpared = cellSparedS;
            cellTwinsKept = cellTwinsS;
            g_outcome = outS;
            if (rc >= 0 || rlCancelled || f2.inputs.empty()) return false;
            if (!rlSolved
                && (f2.kind != SearchResult::Partial || g_resimLadderHold || !g_resimLadderPartial))
                return false;
            out.assign(lvl.begin(), lvl.begin() + (std::ptrdiff_t)ip);
            std::vector<uint8_t> tail = std::move(f2.inputs);
            if (rlCut > 0 && (long long)tail.size() > rlCut - tr) tail.resize((size_t)(rlCut - tr));
            out.insert(out.end(), tail.begin(), tail.end());
            return true;
        };
        Walked best;
        keep(best);
        const int first0 = best.first;
        long long deathAt = best.first;
        if (g_phaseProf)
            std::printf("resimladder: the walk of the plan dies at t=%d: %s uid=%d obj=(%.1f,%.1f) px=%.1f frame=%d trig=0x%llx mode=%d\n",
                        best.first, best.why ? best.why : "?", best.uid, (double)best.ox, (double)best.oy, (double)best.px,
                        best.frame, (unsigned long long)best.trig.word(0),
                        (best.first >= t0 && (size_t)(best.first - t0) < best.modeAt.size()) ? (int)best.modeAt[(size_t)(best.first - t0)] : -1);        int tries = 0;
        size_t rung = 0;
        bool bestOnDisk = true;
        std::vector<RlAuto> candAuto;
        std::vector<RlRot> candRot;
        const size_t nRungs = sizeof(kResimLadderRungs) / sizeof(kResimLadderRungs[0]);

        auto takePlan = [&](std::vector<uint8_t>&& plan) {
            lvl = std::move(plan);
            modeAt.assign(lvl.size(), 0);
            rlStates.clear();
            rlLockX.clear();
            rlKind0 = kDeathPhysics;
            pubKind = kDeathPhysics;
            g_resimDead = 0; g_resimTicks = 0; g_dieRecon = 0; g_dieReconWhy.clear();
            g_resimFirst = -1; g_resimLast = -1; g_resimUid = -1; g_resimFrame = -1;
            g_resimWhy = nullptr; g_resimPX = 0.f; g_resimObjX = 0.f; g_resimObjY = 0.f;
            g_resimTrig = TouchMask{};
            g_rjJoinT = -1;
            g_outcome.rejoinT = -1;
            g_outcome.rejoinBadT = -1;
            g_outcome.rejoinBadWhy = nullptr;
        };
        while (tries < kResimLadderMax && rung < nRungs) {
            const long long tr = deathAt - kResimLadderRungs[rung];
            if (tr <= t0) break;
            if (g_resimLadderBound > 0) {

                std::vector<uint8_t> pc;
                const long long hz = (deathAt - tr) + g_resimLadderBound;
                const bool pok = researchFrom(tr, pc, hz);
                if (rlCancelled) {
                    std::printf("resimladder: probe from t=%lld: cancelled\n", tr);
                    break;
                }
                if (!pok) {
                    std::printf("resimladder: probe from t=%lld (%lld before the walk's death at %lld, "
                                "horizon %lld): no plan - next rung\n",
                                tr, kResimLadderRungs[rung], deathAt, hz);
                    ++rung;
                    continue;
                }
                const long long pcut = planCut;
                takePlan(std::move(pc));
                planCut = rlCut;
                witnessWalk();
                bestOnDisk = false;
                const bool pclean = g_resimDead == 0;
                const long long preach = pclean ? t0 + (long long)lvl.size() : (long long)g_resimFirst;
                const bool plater = (pclean || rlKind0 == kDeathPhysics) && preach > best.first;
                planCut = pcut;
                std::printf("resimladder: probe from t=%lld (%lld before the walk's death at %lld, "
                            "horizon %lld): %zu ticks, walk %s%s\n", tr, kResimLadderRungs[rung],
                            deathAt, hz, lvl.size(),
                            pclean ? "clean" : ("dies at t=" + std::to_string(g_resimFirst)).c_str(),
                            plater ? " - the full search follows" : " - not later, next rung");
                if (!plater) {
                    ++rung;
                    continue;
                }
            }
            ++tries;
            std::vector<uint8_t> cand;
            if (!researchFrom(tr, cand)) {

                const bool past = rlPartial && !g_resimLadderPartial
                                  && rlDeepT > deathAt + kResimLadderRungs[nRungs - 1];
                char why[96];
                if (rlCancelled)
                    std::snprintf(why, sizeof(why), "cancelled");
                else if (rlPartial)
                    std::snprintf(why, sizeof(why), "PARTIAL to t=%lld%s", rlDeepT,
                                  past ? ", past the death - no rung further back" : "");
                else
                    std::snprintf(why, sizeof(why), "no plan");
                std::printf("resimladder: from t=%lld (%lld before the walk's death at %lld): %s\n",
                            tr, kResimLadderRungs[rung], deathAt, why);
                if (rlCancelled || past) break;
                ++rung;
                continue;
            }
            rlSaveTrig(candAuto, candRot);
            takePlan(std::move(cand));
            const long long cutS = planCut;
            planCut = rlCut;
            witnessWalk();
            bestOnDisk = false;
            const bool clean = g_resimDead == 0;

            const long long reach = clean ? t0 + (long long)lvl.size() : (long long)g_resimFirst;
            const long long same = (clean && !rlSolved) ? kResimLadderRungs[0] : 0;
            const bool later = (clean || rlKind0 == kDeathPhysics) && reach > best.first + same;
            char what[64] = "";
            if (!rlSolved) std::snprintf(what, sizeof(what), "PARTIAL to t=%lld, ", rlDeepT);
            std::printf("resimladder: from t=%lld (%lld before the walk's death at %lld): %s%zu ticks, "
                        "walk %s%s\n", tr, kResimLadderRungs[rung], deathAt, what, lvl.size(),
                        clean ? "clean" : ("dies at t=" + std::to_string(g_resimFirst)).c_str(),
                        !later ? " - not later" : clean ? " - kept" : " - later, kept");
            if (later) {
                keep(best);
                bestOnDisk = true;
                rlAutoPlan = candAuto;
                rlRotPlan = candRot;

                if (rlSolved) {
                    g_outcome.verdict = VerdictSolved;
                    g_outcome.horizonCut = rlHorizon;
                    g_outcome.deepT = -1;
                    g_outcome.deepX = -1.0;
                    g_outcome.coinWall = -1;
                } else {
                    g_outcome.verdict = VerdictPartial;
                    g_outcome.horizonCut = false;
                    g_outcome.deepT = rlDeepT;
                    g_outcome.deepX = rlDeepX;
                    g_outcome.coinWall = coinWallAt(rlDeepX);
                }
                if (clean) break;
                deathAt = g_resimFirst;
                rung = 0;
            } else {
                planCut = cutS;
                ++rung;
            }
        }
        if (!bestOnDisk) putBack(best);
        std::printf("resimladder: %d search(es); the walk died at t=%d, now %s\n", tries, first0,
                    best.dead == 0 ? "clean" : ("at t=" + std::to_string(best.first)).c_str());
    };

    auto rejoinCancelled = [&]() {
        return g_rejoinProbe > 0 && g_rjJoinT >= 0 && g_resimDead > 0 && g_resimFirst >= 0 && (long long)g_resimFirst >= g_rjJoinT && !t_rejoinRetry;
    };

    const long long wkBestT = g_ladderBestT.load();
    const bool wkSkip = g_resimLadderHold && g_rjJoinT < 0 && !(g_ladderByX && g_partialByX) && snapLogPath.empty()
                        && g_outcome.verdict == VerdictPartial && g_outcome.deepX >= 0.0 && g_outcome.capHits >= 0
                        && wkBestT >= 0 && g_outcome.deepT <= wkBestT;
    if (wkSkip) {
        std::printf("witnesswalk: skipped, this cap-ladder attempt died at t=%lld, not past the ladder's best t=%lld\n",
                    (long long)g_outcome.deepT, wkBestT);
    } else {
        witnessWalk();

        if (!rejoinCancelled()) resimLadder();
    }

    if (!g_bandPath.empty()) {
        std::ofstream bo(g_bandPath);
        bo << "tick,alive,ylo,yhi,x,capdrop,merged,classes\n";
        for (const BandRow& b : g_bands)
            bo << b.t << ',' << b.alive << ',' << b.ylo << ',' << b.yhi << ','
               << b.x << ',' << b.capdrop << ',' << b.merged << ',' << b.cls
               << "\n";
        std::printf("bands: %zu layers -> %s\n", g_bands.size(),
                    g_bandPath.c_str());
    }

    if (rejoinCancelled()) {
        std::printf("rejoin: the joined walk dies at t=%d, %lld ticks past the join -- searching "
                    "again without the join\n", g_resimFirst, (long long)g_resimFirst - g_rjJoinT);
        std::fflush(stdout);
        std::vector<char*> p;
        for (int i = 0; i < argc; ++i)
            if (std::strcmp(argv[i], "--rejoinuse")) p.push_back(argv[i]);
        struct Retry {
            Retry() { t_rejoinRetry = true; }
            ~Retry() { t_rejoinRetry = false; }
        } retry;
        const long long refusedT = g_rjJoinT, refusedDieT = (long long)g_resimFirst;
        ++g_rjCall.refusedN; g_rjCall.refusedT = refusedT; g_rjCall.refusedDieT = refusedDieT;
        const int rcRetry = cliMainOnce((int)p.size(), p.data());
        g_outcome.rejoinRefusedT = refusedT; g_outcome.rejoinRefusedDieT = refusedDieT;
        return rcRetry;
    }

    std::ofstream out(outPath);
    g_outcome.planWritten = true;

    int edges = 0;
    {

        const std::vector<PlanEdge> pe =
            planEdges(lvl, modeAt, t0, planPrevHeld(init), init.mode);
        for (const PlanEdge& e : pe) {

            const int bits = (g_twoPlayer && (!g_ghostOn || g_twoBodyBirthMode) && !g_swapBodies && g_bodyBit == 1) ? (e.level ? 3 : 0) : (e.level << (g_bodyBit - 1));
            out << "input=" << e.press << ',' << bits << "\n";
            ++edges;
        }

        g_run.lastT0 = t0;
        g_run.lastEdges.clear();
        for (const PlanEdge& e : pe) g_run.lastEdges.emplace_back(e.press, e.level);
    }

    std::printf("recondie: n=%lld inRecon=%d last=%s\n",
                g_dieRecon, g_inRecon ? 1 : 0,
                (g_dieRecon && g_deadWhy) ? g_deadWhy : "-");

    for (const auto& e : g_dieReconWhy)
        std::printf("recondiewhy: %s=%lld\n", e.first ? e.first : "?", e.second);

    const long long rDead = g_resimDead, rOf = g_resimTicks;
    const int rFirst = g_resimFirst, rLast = g_resimLast;
    const char* rWhy = g_resimWhy;

    if (g_vetoPhys && rDead > 0 && g_outcome.verdict == VerdictSolved && rWhy) {
        static const char* const kPhys[] = {"cube/hazard", "wave/hazard", "fly/hazard",
                                            "spider/tp-hazard", "cube/solid-side",
                                            "fly/solid-side", "crush"};
        bool phys = false;
        for (const char* p : kPhys)
            if (!std::strcmp(rWhy, p)) phys = true;
        if (phys) {
            g_outcome.verdict = VerdictPartial;
            g_outcome.deepT = rFirst;
            g_outcome.deepX = g_resimPX;
            std::printf("vetophys: SOLVED -> PARTIAL at t=%d x=%.1f (witness %s, start frame %d)\n",
                        rFirst, (double)g_resimPX, rWhy, (int)init.frame);
        }
    }
    std::printf("gfirestat: groups=%lld spread=%lld sum=%lld max=%d\n",
                g_gfireGroups, g_gfireSpread, g_gfireSum, g_gfireMax);
    std::printf("resimdie: dead=%lld of=%lld first=%d last=%d contig=%d why=%s\n",
                rDead, rOf, rFirst, rLast,
                (rDead > 0 && (long long)(rLast - rFirst + 1) == rDead) ? 1 : 0,
                rWhy ? rWhy : "-");
    if (g_resimDead > 0)
        std::printf("resimwho: uid=%d obj=(%.1f,%.1f) frame=%d trig=0x%08llx\n",
                    g_resimUid, g_resimObjX, g_resimObjY, g_resimFrame,
                    (unsigned long long)g_resimTrig.word(0));

    if (g_verdictInfo && g_outcome.verdict == VerdictSolved) {
        const int vUid   = (rDead > 0) ? g_resimUid   : -1;
        const int vFrame = (rDead > 0) ? g_resimFrame : -1;
        std::printf("vinfo: verdict=SOLVED dead=%lld of=%lld first=%d last=%d "
                    "why=%s uid=%d objframe=%d startframe=%d\n",
                    rDead, rOf, rFirst, rLast,
                    (rDead > 0 && rWhy) ? rWhy : "-",
                    vUid, vFrame, (int)init.frame);
    }

    std::fflush(stdout);

    if (rOf > 0) {
        g_outcome.resimDead = rDead;
        g_outcome.resimFirst = rFirst;
        g_outcome.resimWhy = rWhy;

        if (rDead > 0) g_outcome.resimKind = pubKind;

        g_outcome.resimUid = g_resimUid;
        g_outcome.resimObjX = g_resimObjX;
        g_outcome.resimObjY = g_resimObjY;
        g_outcome.resimTrig = g_resimTrig;
        g_outcome.resimFrame = g_resimFrame;
    }
    std::printf("plan: %d edges, %zu ticks -> %s\n", edges, lvl.size(),
                outPath.c_str());
    if (g_reachOn) {
        std::printf("reach:");
        for (int ri = 0; ri < reachc::N; ++ri) std::printf(" %s=%lld", reachc::kName[ri], g_reachCnt[ri].load());
        reachPrintFirst();
        std::printf(" holdrecbox=%lld\n", (long long)g_statHoldRecBoxHits.load());
    }
    return 0;
}

inline constexpr int kLadderMaxAttempts = 8;
inline constexpr double kLadderLead = 600.0;
inline constexpr double kLadderPast = 300.0;

struct PlainElsewhere {

    bool (*start)(const std::vector<std::string>& argv) = nullptr;

    int (*take)() = nullptr;

    void (*drop)() = nullptr;

    void (*check)(int rc) = nullptr;

    bool (*ready)(long long bestT) = nullptr;
};
inline PlainElsewhere g_plainElsewhere;

inline int cliMainBodyRun(int argc, char** argv);

inline int cliMainBody(int argc, char** argv) {
    const char* what = "body1";
    for (int i = 0; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--replay")) { what = "replay"; break; }
        if (!std::strcmp(argv[i], "--bodybit") || !std::strcmp(argv[i], "--swapbodies")) what = "body2";
    }
    g_stageWalkMs = 0; g_stagePostMs = 0; g_stageWalks = 0; g_stageOnce = 0; g_stagePrepS = 0; g_stagePrepGroups = 0;
    gdtrig::g_tapMoveApplied = 0; gdtrig::g_tapMoveUnsound = 0;
    const auto s0 = std::chrono::steady_clock::now();
    const int rc = cliMainBodyRun(argc, argv);
    char b[128];
    std::snprintf(b, sizeof b, "%s %.1fs searches=%d walk=%.0f/%d post=%.0f prep=%.1f/%lld ladder[", what, std::chrono::duration<double>(std::chrono::steady_clock::now() - s0).count(),
                  g_stageOnce, g_stageWalkMs, g_stageWalks, g_stagePostMs, g_stagePrepS, g_stagePrepGroups);
    if (!g_callStages.empty()) g_callStages += " | ";
    g_callStages += b;
    g_callStages += g_outcome.ladder.empty() ? std::string("-") : g_outcome.ladder;
    g_callStages += "]";
    if (g_trigLive.on && g_trigLive.callBuilds > 0) { char t[112]; std::snprintf(t, sizeof t, " | shadowbuild n=%lld reused=%lld %.0fms", g_trigLive.callBuilds, g_trigLive.callHits, g_trigLive.callBuildMs); g_callStages += t; }
    if (!gdtrig::g_tapMoves.empty()) { char t[96]; std::snprintf(t, sizeof t, " | tapmove applied=%lld unsound=%lld", (long long)gdtrig::g_tapMoveApplied, (long long)gdtrig::g_tapMoveUnsound); g_callStages += t; }
    return rc;
}

inline int cliMainBodyRun(int argc, char** argv) {
    long long c0 = 0;
    std::vector<std::string> base;

    bool noPlainFlat = false;

    int flatStopK = 0;
    double flatStopT = 0.0;
    for (int i = 0; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--noplainflat")) { noPlainFlat = true; continue; }
        if (!std::strcmp(argv[i], "--no-noplainflat")) { noPlainFlat = false; continue; }
        if (i + 1 < argc && !std::strcmp(argv[i], "--ladderflatstop")) {
            ++i;
            flatStopK = std::max(0, std::atoi(argv[i]));
            if (const char* comma = std::strchr(argv[i], ',')) flatStopT = std::max(0.0, std::atof(comma + 1));
            continue;
        }
        if (i + 1 < argc && !std::strcmp(argv[i], "--capladder")) {
            c0 = std::atoll(argv[++i]);
            continue;
        }

        if (i + 1 < argc && !std::strcmp(argv[i], "--capmap")) { ++i; continue; }
        if (i + 1 < argc && !std::strcmp(argv[i], "--gridmap")) { ++i; continue; }
        base.push_back(argv[i]);
    }
    if (c0 <= 0) return cliMainOnce(argc, argv);

    bool lpLadder = true, lpCheck = false;
    for (const std::string& s : base) {
        if (s == "--ladderprefix") lpLadder = true;
        if (s == "--no-ladderprefix") lpLadder = false;
        if (s == "--ladderprefixcheck") lpCheck = true;
    }
    if (lpCheck) lpLadder = true;
    g_lpc = LadderPrefixCache{};

    for (size_t i = 0; i + 1 < base.size(); ++i)
        if (base[i] == "--ladderprefixmaxmib") g_lpc.maxMiB = (size_t)std::atoll(base[i + 1].c_str());

    bool wallAgain = false;
    for (const std::string& s : base)
        if (s == "--wallagain") wallAgain = true;

    static unsigned long long s_ladders = 0;
    g_ladder = ++s_ladders;
    g_ladderBestT.store(-1);
    g_ladderStop.store(false);
    struct EndLadder {
        ~EndLadder() {
            g_ladder = 0;
            g_ladderLevel = LadderLevelCache{};
            g_lpc = LadderPrefixCache{};
            g_ladderBestT.store(-1);
            g_ladderStop.store(false);
        }
    } endLadder;

    {
        int method = 0;
        for (size_t i = 0; i + 1 < base.size(); ++i)
            if (base[i] == "--search") method = base[i + 1] == "dp" ? 0 : 1;
        if (method) {
            std::vector<char*> p;
            for (std::string& s : base) p.push_back(s.data());
            struct Clear {
                ~Clear() { g_declineToLadder = false; }
            } clear;
            g_declineToLadder = true;
            g_declinedToLadder = false;
            const int rc = cliMainOnce((int)p.size(), p.data());
            g_declineToLadder = false;
            if (!g_declinedToLadder) return rc;
            base.push_back("--search");
            base.push_back("dp");
        }
    }

    long long fullCap = -1;
    const std::string noGrid = "-1e9:1";
    struct LadderSerial { LadderSerial() { g_ladderSerial = ++g_ladderSerials; } ~LadderSerial() { g_ladderSerial = 0; } } ladderSerial;

    struct Elsewhere {
        bool on = false, taken = false;
        ~Elsewhere() {
            if (on && !taken && g_plainElsewhere.drop) g_plainElsewhere.drop();
        }
    } elsewhere;
    if (g_plainElsewhere.start && g_plainElsewhere.take && g_plainElsewhere.drop) {
        std::vector<std::string> a = base;
        a.push_back("--gridmap");
        a.push_back(noGrid);
        elsewhere.on = g_plainElsewhere.start(a);
    }

    bool envOn = false;

    uint32_t envCoinTried = 0;
    bool envCoinPending = false;
    long long envCoinT = -1;
    auto run = [&](const std::string* map, const std::string* grid) {
        std::vector<std::string> a = base;
        if (envOn) a.push_back("--capenvelope");
        if (map) {
            a.push_back("--capmap");
            a.push_back(*map);
        }
        if (grid) {
            a.push_back("--gridmap");
            a.push_back(*grid);
        }
        std::vector<char*> p;
        p.reserve(a.size());
        for (std::string& s : a) p.push_back(s.data());
        return cliMainOnce((int)p.size(), p.data());
    };

    struct Window {
        double wall, lead;
        long long cap;
        bool stepped = false, lastBack = false;
        double lastWx = 0.0;
        long long lastT = -1;
        bool backFailed = false, capFailed = false;
        int over = 0;
        double maxX = -1.0;
        long long lastHits = -1;
        bool backSame = false;
    };
    std::vector<Window> wins;

    auto mapOf = [&]() {
        std::vector<double> edges;
        for (const Window& w : wins) {
            edges.push_back(w.wall - w.lead);
            edges.push_back(w.wall + kLadderPast);
        }
        std::sort(edges.begin(), edges.end());
        edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
        char buf[64];
        std::snprintf(buf, sizeof(buf), "-1e9:%lld", c0);
        std::string m = buf;
        for (double e : edges) {
            long long c = c0;
            for (const Window& w : wins)
                if (e >= w.wall - w.lead && e < w.wall + kLadderPast) c = std::max(c, w.cap);
            std::snprintf(buf, sizeof(buf), ",%.1f:%lld", e, c);
            m += buf;
        }
        return m;
    };

    auto frontierDied = [] {
        const int v = g_outcome.verdict;
        return (v == VerdictPartial || v == VerdictFailed) && g_outcome.deepX >= 0.0
               && g_outcome.capHits >= 0;
    };

    std::string outPath;
    for (size_t i = 0; i + 1 < base.size(); ++i)
        if (base[i] == "--out") outPath = base[i + 1];
    auto planHash = [&]() -> std::string {
        std::string bytes;
        if (outPath.empty() || !readFileBytes(outPath, bytes)) return "none";
        uint64_t h = 1469598103934665603ULL;
        for (char c : bytes) {
            h ^= (uint8_t)c;
            h *= 1099511628211ULL;
        }
        char b[24];
        std::snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
        return b;
    };
    int nAttempts = 0, nIdle = 0;
    std::string plainHash = "-";
    const char* via = "attempt";

    std::string rungs;
    auto rungNote = [&](const char* tag, double ms, long long cap, long long hits, long long deepT,
                        long long work) {
        char r[112];
        if (tag[0]) std::snprintf(r, sizeof r, "%s%s%.0f", rungs.empty() ? "" : ",", tag, ms);
        else std::snprintf(r, sizeof r, "%s%.0f/%lld/%lld/%lld/%lld", rungs.empty() ? "" : ",", ms, cap, hits, deepT, work);
        rungs += r;
    };

    std::string steps;
    auto stepNote = [&](char k) { if (g_ladderKinds) steps += k; };
    int flatFull = 0;
    bool seenFullCap = false;
    bool flatStopped = false;
    double ladderWork = 0.0;
    struct Account {
        std::function<void()> f;
        ~Account() { f(); }
    } account{[&] {
        char b[960];
        const std::string chosen = planHash();
        char sb[80] = "";
        if (g_ladderKinds) std::snprintf(sb, sizeof sb, " steps=%s", steps.empty() ? "-" : steps.c_str());

        char fb[40] = "";
        if (flatStopK > 0) std::snprintf(fb, sizeof fb, " flatstop=%d,%.0f/%d%s", flatStopK, flatStopT, flatFull, flatStopped ? "/stopped" : "");
        std::snprintf(b, sizeof b, "attempts=%d idle=%d plain=%s chosen=%s via=%s%s%s rungs=%s", nAttempts,
                      nIdle, plainHash.c_str(), chosen.c_str(), via, sb, fb, rungs.empty() ? "-" : rungs.c_str());
        g_outcome.ladder = b;
        std::printf("capladder: result %s\n", b);
        std::fflush(stdout);
    }};

    long long bestT = -1;
    double bestX = -1.0;

    auto byX = [] { return g_ladderByX && g_partialByX; };
    int bestAttempt = 0;
    std::string bestMap;
    bool bestEnv = false;

    const bool keep = !outPath.empty() && !g_check.enabled.load(std::memory_order_acquire);
    const std::string keptPlan = outPath + ".best";
    const std::string keptTrace = outPath + ".best.trace.csv";
    bool kept = false;
    int keptRc = 0;
    SearchOutcome keptOutcome;
    auto copyFile = [](const std::string& from, const std::string& to) {
        std::string bytes;
        if (!readFileBytes(from, bytes)) return false;
        std::ofstream o(to, std::ios::binary | std::ios::trunc);
        o.write(bytes.data(), (std::streamsize)bytes.size());
        return (bool)o;
    };
    struct DropKept {
        std::string a, b;
        ~DropKept() {
            std::remove(a.c_str());
            std::remove(b.c_str());
        }
    } dropKept{keptPlan, keptTrace};

    auto gambleTakes = [&](int attempt) {
        if (!elsewhere.on || !g_plainElsewhere.ready || !g_plainElsewhere.ready(bestT))
            return false;
        std::printf("capladder: attempt=%d took the plain search beside it (the gamble; the "
                    "ladder had died at t=%lld at best)\n", attempt, bestT);
        std::fflush(stdout);
        elsewhere.taken = true;
        return true;
    };

    std::string lpPrevMap;
    bool lpPrevEnv = false;
    auto capOfMap = [](const std::string& map, double x) {
        long long c = (long long)g_aliveCap;
        size_t q = 0;
        while (q < map.size()) {
            size_t e = map.find(',', q);
            if (e == std::string::npos) e = map.size();
            const std::string one = map.substr(q, e - q);
            const size_t k = one.find(':');
            if (k != std::string::npos && x >= std::atof(one.substr(0, k).c_str()))
                c = std::atoll(one.substr(k + 1).c_str());
            q = e + 1;
        }
        return c;
    };

    auto runAttempt = [&](const std::string& m) {
        g_lpc.resume = -1;
        if (lpLadder && !lpPrevMap.empty() && lpPrevEnv == envOn && g_lpc.usable) {
            long long tStar = g_lpc.t0 + 1 + (long long)g_lpc.layerX.size();
            for (size_t i = 0; i < g_lpc.layerX.size(); ++i)
                if (capOfMap(lpPrevMap, g_lpc.layerX[i]) != capOfMap(m, g_lpc.layerX[i])) {
                    tStar = g_lpc.t0 + 1 + (long long)i;
                    break;
                }
            for (int i = (int)g_lpc.snaps.size() - 1; i >= 0; --i)
                if (g_lpc.snaps[(size_t)i].T <= tStar - 1) { g_lpc.resume = i; break; }
        }
        g_lpc.active = lpLadder;
        lpPrevMap = m;
        lpPrevEnv = envOn;
        if (!(lpCheck && g_lpc.resume >= 0)) {
            const int rc = run(&m, nullptr);
            g_lpc.active = false;
            return rc;
        }

        const int rcA = run(&m, nullptr);
        const long long fromT = g_lpc.resumedFrom;
        std::string planA, traceA;
        readFileBytes(outPath, planA);
        readFileBytes(outPath + ".trace.csv", traceA);
        const SearchOutcome oA = g_outcome;

        g_lpc.resume = -1;
        const int rcB = run(&m, nullptr);
        g_lpc.active = false;
        std::string planB, traceB;
        readFileBytes(outPath, planB);
        readFileBytes(outPath + ".trace.csv", traceB);
        const SearchOutcome& oB = g_outcome;
        std::string diff;
        if (rcA != rcB) diff += " rc";
        if (planA != planB) diff += " plan";
        if (traceA != traceB) diff += " trace";
        if (oA.verdict != oB.verdict) diff += " verdict";
        if (oA.deepT != oB.deepT) diff += " deepT";
        if (oA.deepX != oB.deepX) diff += " deepX";
        if (oA.capHits != oB.capHits) diff += " capHits";
        if (oA.workStates != oB.workStates) diff += " workStates";
        if (oA.planWritten != oB.planWritten) diff += " planWritten";
        std::printf("ladderprefixcheck: %s (resumed after t=%lld)%s\n", diff.empty() ? "same" : "MISMATCH",
                    fromT, diff.c_str());
        std::fflush(stdout);
        return rcB;
    };

    auto bestIsAnswer = [&](const char* why) {

        if (kept && !(g_resimLadderPartial && keptOutcome.verdict == VerdictPartial)) {
            std::remove(outPath.c_str());
            std::remove((outPath + ".trace.csv").c_str());
            if (copyFile(keptPlan, outPath) && copyFile(keptTrace, outPath + ".trace.csv")) {
                g_outcome = keptOutcome;
                std::printf("capladder: %s - attempt %d's own result is the ladder's (kept)\n", why, bestAttempt);
                std::fflush(stdout);
                return keptRc;
            }
        }
        std::printf("capladder: %s - searching attempt %d again for the result\n", why, bestAttempt);
        std::fflush(stdout);
        envOn = bestEnv;
        const auto againT0 = std::chrono::steady_clock::now();
        const int brc = run(&bestMap, nullptr);
        rungNote("A", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - againT0).count(), 0, 0, 0, 0);
        std::printf("capladder: attempt=%d again map=%s verdict=%d deepT=%lld (was %lld)"
                    " deepX=%.1f rc=%d\n", bestAttempt, bestMap.c_str(), g_outcome.verdict,
                    g_outcome.deepT, bestT, g_outcome.deepX, brc);
        std::fflush(stdout);
        return brc;
    };
    for (int attempt = 1;; ++attempt) {
        const std::string m = mapOf();
        long long maxCap = c0;
        for (const Window& w : wins) maxCap = std::max(maxCap, w.cap);
        const auto rungT0 = std::chrono::steady_clock::now();

        const int rc = [&] {
            struct Hold {
                Hold() { g_resimLadderHold = true; }
                ~Hold() { g_resimLadderHold = false; }
            } hold;
            return runAttempt(m);
        }();
        const double rungMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - rungT0).count();
        const int v = g_outcome.verdict;
        const double wx = g_outcome.deepX;
        ladderWork += (double)g_outcome.workStates;
        rungNote("", rungMs, maxCap, g_outcome.capHits, g_outcome.deepT, g_outcome.workStates);
        if (g_gridRingPress) std::printf("gridringpress: freed=%lld\n", (long long)g_gridRingFreed.load());
        std::printf("capladder: attempt=%d map=%s verdict=%d deepX=%.1f rc=%d ms=%.0f cap=%lld capHits=%lld\n",
                    attempt, m.c_str(), v, wx, rc, rungMs, maxCap, (long long)g_outcome.capHits);
        std::fflush(stdout);
        ++nAttempts;

        auto takeGamble = [&] {
            const int grc = g_plainElsewhere.take();
            plainHash = planHash();
            via = "gamble";
            return grc;
        };

        if (g_ladderStop.load()) {
            std::printf("capladder: attempt=%d stopped; took the plain search beside it (the "
                        "gamble; the ladder had died at t=%lld at best)\n", attempt, bestT);
            std::fflush(stdout);
            elsewhere.taken = true;
            return takeGamble();
        }
        if (g_outcome.capHits == 0) ++nIdle;
        if (fullCap < 0) fullCap = (long long)g_aliveCap;
        const bool died = frontierDied();
        if (!died || c0 >= fullCap) return rc;
        const bool deeper = byX() ? (g_outcome.deepX > bestX || (g_outcome.deepX == bestX && g_outcome.deepT > bestT)) : g_outcome.deepT > bestT;
        if (flatStopK > 0) {
            if (deeper) flatFull = 0;
            else if (seenFullCap) ++flatFull;
            seenFullCap = true;
        }
        if (deeper) {
            bestT = g_outcome.deepT;
            bestX = g_outcome.deepX;
            bestAttempt = attempt;
            bestMap = m;
            bestEnv = envOn;
            kept = keep && g_outcome.planWritten && copyFile(outPath, keptPlan)
                   && copyFile(outPath + ".trace.csv", keptTrace);
            if (kept) {
                keptRc = rc;
                keptOutcome = g_outcome;
            }
            g_ladderBestT.store(bestT);
        }
        if (gambleTakes(attempt)) return takeGamble();

        if (flatStopK > 0 && (flatFull >= flatStopK && ladderWork >= flatStopT * 1e6) && g_outcome.capHits != 0 && !elsewhere.on) {
            via = "held";
            flatStopped = true;
            char why[200];
            std::snprintf(why, sizeof why, "%d attempts in a row left the frontier no deeper than t=%lld, %.1f M states carried (--ladderflatstop %d,%.0f)", flatFull, (long long)bestT, ladderWork / 1e6, flatStopK, flatStopT);
            return bestIsAnswer(why);
        }
        Window* hit = nullptr;
        for (Window& w : wins)
            if (wx >= w.wall - w.lead && wx < w.wall + kLadderPast) hit = &w;

        bool plain = attempt >= kLadderMaxAttempts || g_outcome.capHits == 0;
        bool noMove = false;

        if (!plain) {
            if (envCoinPending) {
                envCoinPending = false;
                if (g_outcome.deepT <= envCoinT) envOn = false;
            } else if (!envOn && g_outcome.coinWall >= 0 && g_outcome.coinWall < 32
                       && !((envCoinTried >> g_outcome.coinWall) & 1u)) {
                envCoinTried |= 1u << g_outcome.coinWall;
                envOn = true;
                envCoinPending = true;
                envCoinT = g_outcome.deepT;
                continue;
            }
        }

        const Window hitBefore = hit ? *hit : Window{};
        const bool hitWas = hit != nullptr;
        if (hit && hit->over > 0) {

            if (g_ladderOverCapStop && hit->over == 1 && g_outcome.deepT <= hit->lastT) {

                std::printf("capladder: attempt=%d the 2x window left the death at t=%lld (not past t=%lld);"
                            " no 4x step (--ladderovercapstop)\n", attempt, (long long)g_outcome.deepT, hit->lastT);
                plain = true;
            } else if (hit->over < 2) {
                hit->cap = fullCap * 4;
                ++hit->over;
                std::printf("capladder: attempt=%d window at x %.1f still inside; its cap to %lld"
                            " (--ladderovercap, removed)\n", attempt + 1, hit->wall, hit->cap);
            } else if (g_outcome.deepT <= hit->lastT && wx <= hit->maxX && !elsewhere.on) {

                noMove = true;

                if (g_outcome.capHits != 0) plain = false;
            } else {
                plain = true;
            }
            hit->lastT = std::max(hit->lastT, g_outcome.deepT);
            hit->maxX = std::max(hit->maxX, wx);
        } else if (hit) {

            const bool winReachesHits = !g_ladderFirstHit || g_outcome.capHitX0 < 0.0 || hit->wall - hit->lead <= g_outcome.capHitX0;
            if (hit->stepped && hit->lastBack && g_outcome.deepT == hit->lastT && wx == hit->lastWx && (long long)g_outcome.capHits == hit->lastHits && winReachesHits) hit->backSame = true;
            const bool canBack = hit->wall - hit->lead > 0.0 && !hit->backSame;
            const bool canCap = hit->cap < fullCap;

            bool back = true;
            if (hit->stepped) {

                const bool moved = g_outcome.deepT > hit->lastT;
                if (moved) {
                    hit->backFailed = hit->capFailed = false;
                } else if (hit->lastBack) {
                    hit->backFailed = true;
                } else {
                    hit->capFailed = true;
                }

                if (!winReachesHits) hit->backFailed = false;
                back = moved ? hit->lastBack : !hit->lastBack;
            }
            if (back && !canBack) back = false;
            if (!back && !canCap) back = canBack;
            if ((!canBack && !canCap) || (hit->backFailed && hit->capFailed)) {

                if (hit->over < 2) {

                    hit->cap = fullCap * (hit->over == 0 ? 2 : 4);
                    ++hit->over;
                    hit->backFailed = hit->capFailed = false;
                    std::printf("capladder: attempt=%d window at x %.1f stuck at --cap; its cap to %lld"
                                " (--ladderovercap, removed)\n", attempt + 1, hit->wall, hit->cap);
                } else {
                    plain = true;
                }
            } else if (back) {
                hit->lead *= 2;
            } else {
                hit->cap = std::min(hit->cap * 4, fullCap);
            }
            hit->stepped = true;
            hit->lastBack = back;
            hit->lastWx = wx;
            hit->lastT = g_outcome.deepT;
            hit->lastHits = (long long)g_outcome.capHits;
            hit->maxX = std::max(hit->maxX, wx);
        } else if (hit && hit->cap >= fullCap) {
            plain = true;
        } else if (hit) {
            hit->cap = std::min(hit->cap * 4, fullCap);
            hit->lead *= 2;
        } else {
            wins.push_back({wx, kLadderLead, std::min(c0 * 4, fullCap), false, false, 0.0, -1, false,
                            false});
        }
        if (g_ladderKinds) {
            char k;
            if (g_outcome.capHits == 0) k = 'X';
            else if (!hitWas) k = 'W';
            else if (plain && noMove) k = 'N';
            else if (plain && g_ladderOverCapStop && hitBefore.over == 1 && g_outcome.deepT <= hitBefore.lastT) k = 'S';
            else if (plain) k = 'P';
            else if (hit && hit->over != hitBefore.over) k = 'O';
            else if (hit && hit->lead != hitBefore.lead) k = 'B';
            else if (hit && hit->cap != hitBefore.cap) k = 'C';
            else k = '?';
            stepNote(k);
        }

        if (plain && g_outcome.capHits != 0 && !wallAgain && !elsewhere.on) {
            via = "held";
            char why[200];
            std::snprintf(why, sizeof why, "the ladder ended at attempt %d (frontier died at t=%lld) and the game has not stopped twice at one wall; no plain search yet", attempt,
                          (long long)g_outcome.deepT);
            return bestIsAnswer(why);
        }

        if (plain && noPlainFlat && g_outcome.capHits != 0 && wallAgain && !elsewhere.on && g_outcome.deepT >= bestT) {
            via = "held";
            char why[200];
            std::snprintf(why, sizeof why, "the ladder ended flat at attempt %d (t=%lld); no plain search (--noplainflat)", attempt, (long long)g_outcome.deepT);
            return bestIsAnswer(why);
        }
        if (plain) {
            envOn = false;
            std::printf("capladder: attempt=%d plain search at --cap %lld%s\n", attempt + 1,
                        fullCap, elsewhere.on ? " (started with the ladder)" : "");
            std::fflush(stdout);
            int prc;
            const auto plainT0 = std::chrono::steady_clock::now();
            if (elsewhere.on && !g_plainElsewhere.check) {
                elsewhere.taken = true;
                prc = g_plainElsewhere.take();
            } else {
                prc = run(nullptr, &noGrid);
                if (elsewhere.on) {
                    elsewhere.taken = true;
                    g_plainElsewhere.check(prc);
                }
            }
            rungNote("P", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - plainT0).count(), 0, 0, 0, 0);
            plainHash = planHash();
            via = "plain";

            g_ladderStop.store(false);
            const long long plainT = g_outcome.deepT;
            if (!frontierDied() || (byX() ? g_outcome.deepX >= bestX : plainT >= bestT)) return prc;
            via = "again";
            char why[160];
            std::snprintf(why, sizeof why, "the plain search died at t=%lld, before attempt %d's t=%lld", plainT, bestAttempt, bestT);
            return bestIsAnswer(why);
        }
        if (noMove) {
            via = "nomove";
            char why[320];
            std::snprintf(why, sizeof why, "the window at x %.1f had the ladder's largest cap (%lld) and the frontier died at t=%lld x %.1f, no later and no farther on than before (t=%lld, x %.1f);"
                          " no plain search", hit->wall, hit->cap, (long long)g_outcome.deepT, wx, hit->lastT, hit->maxX);
            return bestIsAnswer(why);
        }
    }
}

inline const int g_b2CheckLvl = [] { const char* e = std::getenv("GDSOLVER_B2CHECK"); return e ? std::atoi(e) : 0; }();

struct B2MemoEntry { uint64_t key = 0; int rc2 = 0; SearchOutcome out2; std::string plan; };
inline std::vector<B2MemoEntry> g_b2Memo;
inline long long g_b2MemoHit = 0, g_b2MemoMiss = 0;

struct B2Fam {
    bool ok = false;
    std::string why, live;
    StateFile bf;
    uint64_t St = 0, Sh = 0, Sf = 0, Sa = 0, Sr = 0, Sc = 0;
    int rn = 0;
    size_t nTs = 0, nTl = 0, nTn = 0, nSet = 0, nLive = 0, nNot = 0, nUid = 0, nCn = 0, nCo = 0;
    std::vector<size_t> setAuto, setBox, farObj, noLock;
};
inline B2Fam b2Families(const std::string& stateF, long long birthT, int lvl) {
    B2Fam R;
    auto fnv = [](uint64_t h, const void* p, size_t n) { const unsigned char* c = (const unsigned char*)p; for (size_t i = 0; i < n; ++i) h = (h ^ c[i]) * 0x100000001b3ull; return h; };
    StateFile bf;
    if (!readStateFile(stateF, bf, R.why)) return R;
    R.ok = true;
    R.bf = bf;
    {
                uint64_t hSt = 0xcbf29ce484222325ull, hSh = hSt, hSf = hSt, hSa = hSt, hSr = hSt, hSc = hSt;
                State c = bf.s;
                unsigned char* cb = (unsigned char*)&c;
                auto zr = [&](size_t from, size_t to) { for (size_t i = from; i < to && i < sizeof(State); ++i) cb[i] = 0; };
                zr(offsetof(State, followOk) + sizeof(State::followOk), offsetof(State, halfPrev));
                zr(offsetof(State, spiderJumpT) + sizeof(State::spiderJumpT), offsetof(State, bandFloor));
                zr(offsetof(State, bandBranch) + sizeof(State::bandBranch), offsetof(State, bandRefY));
                zr(offsetof(State, taps) + sizeof(State::taps), offsetof(State, items));
                zr(offsetof(State, rev) + sizeof(State::rev), offsetof(State, tight));
                zr(offsetof(State, jumpBuf) + sizeof(State::jumpBuf), offsetof(State, rotStep));
                zr(offsetof(State, dashAng) + sizeof(State::dashAng), offsetof(State, rot2));
                zr(offsetof(State, bandOffY) + sizeof(State::bandOffY), offsetof(State, evgate));
                zr(offsetof(State, tapWin) + sizeof(State::tapWin), sizeof(State));
                zr(offsetof(State, slRef), offsetof(State, slRef2) + sizeof(State::slRef2));
                const uint8_t rn = c.rotNeg;
                std::memset(c.fireB, 0, sizeof c.fireB);
                c.rotNeg = 0;
                hSt = fnv(hSt, &c, sizeof c);
                { const float dxk = bf.s.dx > 0.f ? 0.f : bf.dxF; hSh = fnv(hSh, &dxk, sizeof dxk); }
                auto fv = [&](uint64_t h, const auto& v) { const uint64_t n = v.size(); h = fnv(h, &n, sizeof n); if (n) h = fnv(h, v.data(), v.size() * sizeof(v[0])); return h; };

                size_t nTs = 0, nTl = 0, nTn = 0;
                const size_t nb = std::min<size_t>(g_touch.size(), kTouchBits);
                for (size_t b = 0; b < nb; ++b) {
                    const bool entered = (bf.s.trig & touchBit((int)b)).any();
                    const bool sameUid = b < bf.touchUids.size() && bf.touchUids[b] == g_touch[b].uid;

                    const long long moving = b < g_touchMoveTicks.size() ? (long long)g_touchMoveTicks[b] : -1;
                    const bool plain = sameUid && moving >= 0;
                    hSf = fnv(hSf, &b, sizeof b);
                    if (!entered) { const int z = 0; hSf = fnv(hSf, &z, sizeof z); ++nTn; continue; }
                    if (plain && (moving <= 0 || (long long)birthT - (long long)bf.s.fireB[b] >= moving)) { const int one = 1; hSf = fnv(hSf, &one, sizeof one); ++nTs; R.setBox.push_back(b); continue; }
                    ++nTl;
                    hSf = fnv(hSf, &bf.s.fireB[b], sizeof bf.s.fireB[b]);
                    if (b < bf.touchFireT.size()) hSf = fnv(hSf, &bf.touchFireT[b], sizeof(int32_t));
                    if (b < bf.touchRecEntry.size()) hSf = fnv(hSf, &bf.touchRecEntry[b], sizeof(int32_t));
                    if (b < bf.recTouchBit.size()) hSf = fnv(hSf, &bf.recTouchBit[b], sizeof(int32_t));
                    const int rp = (bf.recPhase & touchBit((int)b)).any() ? 1 : 0; hSf = fnv(hSf, &rp, sizeof rp);
                    const int rf = (long long)bf.s.fireB[b] >= bf.touchRetimeFrom ? 1 : 0; hSf = fnv(hSf, &rf, sizeof rf);
                    if (lvl >= 2) { char lb[120]; std::snprintf(lb, sizeof lb, " [b%zu u%d fb%d mv%lld plain%d]", b, g_touch[b].uid, (int)bf.s.fireB[b], moving, (int)plain); R.live += lb; }
                }
                hSf = fv(hSf, bf.touchUids); hSf = fv(hSf, bf.ctrlWin); hSf = fv(hSf, bf.ctrlWin2);

                size_t nCn = 0, nCo = 0;
                {
                    if (g_b2Cap && g_b2ObjCx.size() == bf.carry.size()) {
                        const double reach = g_b2Reach + 2.0 * kCubeHalf + gdev::kMaxStepPx();
                        for (size_t i = 0; i < bf.carry.size(); ++i) {
                            if (std::fabs(g_b2ObjCx[i] - (double)bf.s.xAbs) > reach) { ++nCo; R.farObj.push_back(i); continue; }
                            ++nCn; hSc = fnv(hSc, &i, sizeof i); hSc = fnv(hSc, &bf.carry[i], sizeof(double));
                        }                    } else hSc = fv(hSc, bf.carry);
                }
                size_t nSet = 0, nLive = 0, nNot = 0, nUid = 0;
                autoRunEnsure();
                for (size_t i = 0; i < bf.autoUid.size(); ++i) {
                    const int ft = bf.autoFireT[i], sp = bf.autoSpread[i];
                    const double fx = bf.autoFireX[i], lk = bf.autoLock[i];
                    hSr = fnv(hSr, &ft, sizeof ft); hSr = fnv(hSr, &sp, sizeof sp); hSr = fnv(hSr, &fx, sizeof fx); hSr = fnv(hSr, &lk, sizeof lk);
                    const bool known = i < g_autoTrig.size() && g_autoTrig[i].uid == bf.autoUid[i];
                    if (!known) ++nUid;
                    double tail = known ? g_autoRun[i] : 1e18;
                    bool plain = known;
                    if (known) {
                        const AutoTrig& A = g_autoTrig[i];
                        for (const AutoTrig::Tog& tg : A.tog) tail = std::max(tail, tg.delay);
                        tail = std::max(tail, A.rotDurT);
                        plain = A.tog.empty() && A.stopMoves.empty() && !A.rotQOnly && !A.offInit && A.rotDurT == 0.0 && A.chan == 0;
                    }
                    const bool settled = ft >= 0 && plain && (double)(birthT - ft) > tail + 2.0 + (double)(known ? g_autoTrig[i].fireSpreadT : 0);
                    bool hasLock = false;
                    if (known) for (const TrigCtl& cc : g_autoTrig[i].ctl) if (cc.lockTicks > 0.0) hasLock = true;
                    if (!known) hasLock = true;
                    if (!hasLock) R.noLock.push_back(i);
                    if (ft < 0) {
                        const int nf = -1; hSa = fnv(hSa, &i, sizeof i); hSa = fnv(hSa, &nf, sizeof nf); ++nNot;
                    } else if (settled) {

                        const double off = hasLock ? (lk - fx) : 0.0;
                        const int one = 1; hSa = fnv(hSa, &i, sizeof i); hSa = fnv(hSa, &one, sizeof one); hSa = fnv(hSa, &off, sizeof off); ++nSet; R.setAuto.push_back(i);
                    } else {
                        hSa = fnv(hSa, &i, sizeof i); hSa = fnv(hSa, &ft, sizeof ft); hSa = fnv(hSa, &sp, sizeof sp); if (hasLock) { hSa = fnv(hSa, &fx, sizeof fx); hSa = fnv(hSa, &lk, sizeof lk); } ++nLive;
                        if (lvl >= 2) { char lb[160]; std::snprintf(lb, sizeof lb, " [u%d ft%d fx%.3f lk%.3f tail%.0f plain%d lock%d]", bf.autoUid[i], ft, fx, lk, tail, (int)plain, (int)hasLock); R.live += lb; }
                    }
                }
        R.St = hSt; R.Sh = hSh; R.Sf = hSf; R.Sa = hSa; R.Sr = hSr; R.Sc = hSc; R.rn = (int)rn;
        R.nTs = nTs; R.nTl = nTl; R.nTn = nTn; R.nSet = nSet; R.nLive = nLive; R.nNot = nNot; R.nUid = nUid; R.nCn = nCn; R.nCo = nCo;
    }
    return R;
}

inline int twoBodyFromBirth(int argc, char** argv, const std::string& outPath, long long t0, int rc1) {
    const SearchOutcome out1 = g_outcome;
    auto readEdges = [](const std::string& path, std::vector<std::pair<long long, int>>& e) {
        std::ifstream f(path);
        if (!f) return false;
        std::string ln;
        while (std::getline(f, ln)) {
            if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF && (unsigned char)ln[1] == 0xBB && (unsigned char)ln[2] == 0xBF) ln.erase(0, 3);
            long long p;
            int v;
            if (std::sscanf(ln.c_str(), "input=%lld,%d", &p, &v) == 2) e.emplace_back(p, v);
        }
        return true;
    };

    long long birthT = -1;
    const std::string ghostPath = outPath + ".ghost1";
    {
        std::ifstream tf(outPath + ".trace.csv");
        std::string hd;
        int actCol = -1, dualCol = -1;
        if (tf && std::getline(tf, hd)) {
            int c = 0;
            std::stringstream hs(hd);
            std::string name;
            while (std::getline(hs, name, ',')) {
                if (name == "act") actCol = c;
                if (name == "dual") dualCol = c;
                ++c;
            }
        }
        if (actCol < 0 || dualCol < 0) return rc1;
        std::ofstream gf(ghostPath, std::ios::trunc);
        std::string ln;
        while (std::getline(tf, ln)) {
            std::vector<std::string> f;
            std::stringstream ls(ln);
            std::string cell;
            while (std::getline(ls, cell, ',')) f.push_back(cell);
            if ((int)f.size() <= std::max(actCol, dualCol)) continue;
            gf << f[0] << ',' << f[(size_t)actCol] << "\n";
            if (birthT < 0 && std::atoi(f[(size_t)dualCol].c_str()) != 0) birthT = std::atoll(f[0].c_str());
        }
    }
    if (birthT < 0 || birthT <= t0) {
        std::remove(ghostPath.c_str());
        return rc1;
    }

    const std::string stateF = outPath + ".birth.state";
    const std::string replayOut = outPath + ".birth";

    const std::string planF = outPath + ".birth.plan";
    {
        int hold = 0;
        for (int i = 0; i + 1 < argc; ++i)
            if (!std::strcmp(argv[i], "--start")) {
                double fld[8] = {0, 0, 0, 0, 0, 0, 0, 0};
                const char* q = argv[i + 1];
                for (int k = 0; k < 7 && *q; ++k) {
                    fld[k] = std::atof(q);
                    const char* c = std::strchr(q, ',');
                    if (!c) break;
                    q = c + 1;
                }
                hold = fld[6] > 0.5 ? 1 : 0;
            }
        std::ofstream ef(planF, std::ios::trunc);
        if (hold) ef << "input=" << (t0 - 5) << ",3\n";
        std::ifstream pf(outPath);
        std::string ln;
        while (pf && std::getline(pf, ln)) {
            if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF && (unsigned char)ln[1] == 0xBB && (unsigned char)ln[2] == 0xBF) ln.erase(0, 3);
            if (!ln.empty()) ef << ln << "\n";
        }
    }
    std::vector<std::string> ra;
    for (int i = 0; i < argc; ++i) {
        if (i + 1 < argc && !std::strcmp(argv[i], "--out")) { ra.push_back("--out"); ra.push_back(replayOut); ++i; continue; }
        ra.push_back(argv[i]);
    }
    ra.push_back("--replay");
    ra.push_back(planF);
    ra.push_back("--dumpstate");
    ra.push_back(std::to_string(birthT) + ":" + stateF);
    std::vector<char*> pr;
    for (std::string& s : ra) pr.push_back(s.data());
    g_b2Cap = true;
    std::printf("twobody: the first body births the second at t=%lld - the second body's pass starts there\n", birthT);
    std::fflush(stdout);
    cliMainBody((int)pr.size(), pr.data());
    const std::string dumpStart = g_outcome.dumpStart;
    const bool haveState = g_outcome.dumpT == birthT && !dumpStart.empty() && std::ifstream(stateF).good();
    if (!haveState) {
        std::printf("twobody: no state at the birth (the replay wrote none) - the first body's plan stands\n");
        std::fflush(stdout);
        g_outcome = out1;
        std::remove(ghostPath.c_str());
        std::remove((replayOut + ".trace.csv").c_str());
        return rc1;
    }

    long long horizon = -1;
    for (int i = 0; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--horizon")) horizon = std::atoll(argv[i + 1]);
    std::vector<std::string> a2;
    for (int i = 0; i < argc; ++i) {
        const bool pair = i + 1 < argc;
        if (pair && (!std::strcmp(argv[i], "--out") || !std::strcmp(argv[i], "--bands") || !std::strcmp(argv[i], "--ghostlevels") || !std::strcmp(argv[i], "--bodybit")
                     || !std::strcmp(argv[i], "--start") || !std::strcmp(argv[i], "--start-state") || !std::strcmp(argv[i], "--xtrackwalk")
                     || (horizon > 0 && !std::strcmp(argv[i], "--horizon")))) {
            if (!std::strcmp(argv[i], "--out")) { a2.push_back("--out"); a2.push_back(outPath + ".b2"); }
            ++i;
            continue;
        }
        if (!std::strcmp(argv[i], "--swapbodies")) continue;
        a2.push_back(argv[i]);
    }
    a2.push_back("--start");
    a2.push_back(dumpStart);
    a2.push_back("--start-state");
    a2.push_back(stateF);
    a2.push_back("--xtrackwalk");
    a2.push_back(replayOut + ".trace.csv");
    if (horizon > 0) {
        a2.push_back("--horizon");
        a2.push_back(std::to_string(std::max<long long>(1, horizon - (birthT - t0))));
    }
    a2.push_back("--swapbodies");
    a2.push_back("--bodybit");
    a2.push_back("2");
    a2.push_back("--ghostlevels");
    a2.push_back(ghostPath);

    const bool b2Check = g_b2CheckLvl > 0;
    char b2Head[320] = "";
    std::string b2Fam, b2Live, b2GfCols;
    StateFile b2bf; bool b2bfOk = false;
    std::vector<size_t> b2SetAuto, b2SetBox, b2FarObj, b2NoLock;
    const int b2Lvl = g_b2CheckLvl;
    const B2Fam b2fam0 = b2Families(stateF, birthT, b2Lvl);
    if (b2Check) {
        auto fnv = [](uint64_t h, const void* p, size_t n) { const unsigned char* c = (const unsigned char*)p; for (size_t i = 0; i < n; ++i) h = (h ^ c[i]) * 0x100000001b3ull; return h; };
        uint64_t hS = 0xcbf29ce484222325ull, hG = hS, hX = hS, hXa = hS, hP = hS;
        long long nG = 0, nX = 0, nXa = 0;
        {
            std::ifstream sf(stateF, std::ios::binary);
            std::string fb((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>());
            constexpr size_t kHdr = 4 + 4 + 8 + 8 + 4;
            auto zero = [&](size_t from, size_t to) { for (size_t i = kHdr + from; i < kHdr + to && i < fb.size(); ++i) fb[i] = 0; };
            zero(offsetof(State, spiderJumpT) + sizeof(State::spiderJumpT), offsetof(State, bandFloor));
            zero(offsetof(State, slRef), offsetof(State, slRef2) + sizeof(State::slRef2));
            hS = fnv(hS, fb.data(), fb.size());
            hS = fnv(hS, dumpStart.data(), dumpStart.size());
        }
        {
            if (b2fam0.ok) {
                b2bf = b2fam0.bf; b2bfOk = true; b2SetAuto = b2fam0.setAuto; b2SetBox = b2fam0.setBox; b2FarObj = b2fam0.farObj; b2NoLock = b2fam0.noLock;
                char sb[480];
                std::snprintf(sb, sizeof sb, " St=%016llx(rn%d) Sh=%016llx Sf=%016llx(set%zu live%zu not%zu) Sa=%016llx(set%zu live%zu not%zu uid%zu) Sr=%016llx Sc=%016llx(near%zu far%zu cx%zu carry%zu)", (unsigned long long)b2fam0.St, b2fam0.rn, (unsigned long long)b2fam0.Sh,
                              (unsigned long long)b2fam0.Sf, b2fam0.nTs, b2fam0.nTl, b2fam0.nTn, (unsigned long long)b2fam0.Sa, b2fam0.nSet, b2fam0.nLive, b2fam0.nNot, b2fam0.nUid, (unsigned long long)b2fam0.Sr, (unsigned long long)b2fam0.Sc, b2fam0.nCn, b2fam0.nCo, g_b2ObjCx.size(), b2fam0.bf.carry.size());
                b2Fam = std::string(sb) + b2fam0.live;
            } else b2Fam = std::string(" Sfam=unread(") + b2fam0.why + ")";
        }
        {
            static const char* const kSeed[] = {"--anchor-state", "--touchseed", "--touchentered", "--spentpad", "--spentorb", "--spentorb2", "--startrotq", "--rectouch",
                                                "--rectouchentered", "--recprov", "--bandtrack", "--bandtrackend", "--rejoinafter"};
            for (size_t i = 0; i + 1 < a2.size(); ++i)
                for (const char* sd : kSeed)
                    if (a2[i] == sd) {
                        hP = fnv(hP, sd, std::strlen(sd)); hP = fnv(hP, a2[i + 1].data(), a2[i + 1].size());
                        if (a2[i + 1].find_first_of("/\\") != std::string::npos) {
                            std::ifstream pf(a2[i + 1], std::ios::binary);
                            if (pf) { std::string pb((std::istreambuf_iterator<char>(pf)), std::istreambuf_iterator<char>()); hP = fnv(hP, pb.data(), pb.size()); }
                        }
                    }
        }
        {
            std::ifstream gf(ghostPath);
            std::string ln;
            while (std::getline(gf, ln)) if (std::atoll(ln.c_str()) >= birthT) { hG = fnv(hG, ln.data(), ln.size()); hG = fnv(hG, "\n", 1); ++nG; }
        }
        {
            std::ifstream xf(replayOut + ".trace.csv");
            std::string ln;
            std::getline(xf, ln);
            while (std::getline(xf, ln)) {
                const size_t c1 = ln.find(','), c2 = c1 == std::string::npos ? c1 : ln.find(',', c1 + 1);
                const std::string tx = c1 == std::string::npos ? ln : ln.substr(0, c2 == std::string::npos ? ln.size() : c2);
                hXa = fnv(hXa, tx.data(), tx.size()); hXa = fnv(hXa, "\n", 1); ++nXa;
                if (std::atoll(ln.c_str()) < birthT) continue;
                hX = fnv(hX, tx.data(), tx.size()); hX = fnv(hX, "\n", 1); ++nX;
            }
        }
        uint64_t hGf = 0xcbf29ce484222325ull;
        long long nGf = 0;
        {
            std::ifstream wf(outPath + ".trace.csv");
            std::string ln;
            std::getline(wf, ln);
            std::vector<std::string> hd;
            { size_t p = 0; const std::string h0 = ln; while (p <= h0.size()) { size_t q = h0.find(',', p); if (q == std::string::npos) q = h0.size(); hd.push_back(h0.substr(p, q - p)); p = q + 1; } }
            std::vector<uint64_t> hc(hd.size(), 0xcbf29ce484222325ull);
            while (std::getline(wf, ln)) if (std::atoll(ln.c_str()) >= birthT) {
                hGf = fnv(hGf, ln.data(), ln.size()); hGf = fnv(hGf, "\n", 1); ++nGf;
                size_t p = 0, ci = 0;
                while (p <= ln.size() && ci < hc.size()) { size_t q = ln.find(',', p); if (q == std::string::npos) q = ln.size(); hc[ci] = fnv(hc[ci], ln.data() + p, q - p); ++ci; p = q + 1; }
            }
            b2GfCols = " Gfc{";
            for (size_t ci = 0; ci < hd.size(); ++ci) { char cb2[48]; std::snprintf(cb2, sizeof cb2, " %s=%08llx", hd[ci].c_str(), (unsigned long long)(hc[ci] >> 32)); b2GfCols += cb2; }
            b2GfCols += " }";
        }
        std::snprintf(b2Head, sizeof b2Head, "birth=%lld S=%016llx P=%016llx G=%016llx(%lld) X=%016llx(%lld) Xa=%016llx(%lld) Gf=%016llx(%lld)", birthT, (unsigned long long)hS, (unsigned long long)hP,
                      (unsigned long long)hG, nG, (unsigned long long)hX, nX, (unsigned long long)hXa, nXa, (unsigned long long)hGf, nGf);
        g_b2WorldSum.store(0); g_b2WorldSeq.store(0); g_b2WorldGroups.store(0); g_b2WorldOn = true;
    }

    uint64_t memoKey = 0;
    bool memoOk = false;
    std::string memoWhy, memoParts;
    if (b2fam0.ok && g_b2Cap && !g_b2ObjCx.empty() && g_b2TEnd > 0) {
        auto fnv = [](uint64_t h, const void* p, size_t n) { const unsigned char* c = (const unsigned char*)p; for (size_t i = 0; i < n; ++i) h = (h ^ c[i]) * 0x100000001b3ull; return h; };
        uint64_t k = 0xcbf29ce484222325ull;
        auto mixS = [&](const std::string& s) { k = fnv(k, s.data(), s.size()); k = fnv(k, "\x1f", 1); };
        auto mixU = [&](uint64_t v) { k = fnv(k, &v, sizeof v); };
        auto part = [&](const char* n) { char b[40]; std::snprintf(b, sizeof b, " %s=%08llx", n, (unsigned long long)(k >> 32)); memoParts += b; };
        mixU((uint64_t)birthT); mixU(b2fam0.St); mixU(b2fam0.Sh); mixU(b2fam0.Sf); mixU(b2fam0.Sa); mixU(b2fam0.Sc); part("fam");
        {
            std::string o;
            int idx = 0;
            for (size_t p = 0; p <= dumpStart.size(); ++idx) {
                size_t q = dumpStart.find(',', p);
                if (q == std::string::npos) q = dumpStart.size();
                if (idx != 23) { o.append(dumpStart, p, q - p); o += ','; }
                p = q + 1;
            }
            mixS(o); part("start");
        }
        {
            std::ifstream gf(ghostPath);
            std::string ln;
            while (std::getline(gf, ln)) if (std::atoll(ln.c_str()) >= birthT) mixS(ln);
            std::ifstream xf(replayOut + ".trace.csv");
            std::getline(xf, ln);
            while (std::getline(xf, ln)) {
                if (std::atoll(ln.c_str()) < birthT) continue;
                const size_t c1 = ln.find(','), c2 = c1 == std::string::npos ? c1 : ln.find(',', c1 + 1);
                mixS(c1 == std::string::npos ? ln : ln.substr(0, c2 == std::string::npos ? ln.size() : c2));
            }
        }
        part("walk");
        const double reachPx = g_b2Reach + 2.0 * kCubeHalf + gdev::kMaxStepPx();
        const double xB = (double)b2fam0.bf.s.xAbs;
        const bool cutBehind = !gdev::g_levelMayGoBack && ((int)b2fam0.bf.s.frame & 3) == 0 && !b2fam0.bf.s.rev;
        auto isFlag = [](const std::string& s) { return s.size() > 2 && s[0] == '-' && s[1] == '-'; };
        auto valueOf = [&](size_t i) -> const std::string* { return (i + 1 < a2.size() && !isFlag(a2[i + 1])) ? &a2[i + 1] : nullptr; };
        auto numAfter = [&](const char* flag, long long dflt) { for (size_t i = 0; i < a2.size(); ++i) if (a2[i] == flag && valueOf(i)) return std::atoll(valueOf(i)->c_str()); return dflt; };
        const long long bandEnd = numAfter("--bandtrackend", -1), rjAfter = numAfter("--rejoinafter", -1);
        const bool bandPast = bandEnd >= 0 && bandEnd < birthT;
        const bool rejoinPast = rjAfter >= 0 && rjAfter < birthT;
        uint64_t lastFileHash = 0;
        auto mixFile = [&](const std::string& p) {
            std::ifstream pf(p, std::ios::binary);
            if (!pf) { mixS("nofile"); return; }
            uint64_t h = 0xcbf29ce484222325ull;
            char buf[1 << 16];
            while (pf.read(buf, sizeof buf) || pf.gcount() > 0) h = fnv(h, buf, (size_t)pf.gcount());
            mixU(h);
            lastFileHash = h;
        };
        auto inList = [&](const std::string& flag) {
            for (size_t i = 0; i < a2.size(); ++i) if (a2[i] == flag && valueOf(i)) {
                std::string o;
                for (const char* p = valueOf(i)->c_str(); *p; ) {
                    const int u = std::atoi(p);
                    const auto it = g_b2UidCx.find(u);
                    if (!(cutBehind && it != g_b2UidCx.end() && it->second < xB - reachPx)) { o += std::to_string(u); o += ','; }
                    const char* c = std::strchr(p, ',');
                    if (!c) break;
                    p = c + 1;
                }
                return o.empty() ? std::string("-") : o;
            }
            return std::string("-");
        };
        static const char* const kBound[] = {"--out", "--start", "--start-state", "--xtrack", "--camtrack", "--xtrackwalk", "--ghostlevels", "--horizon", "--bandtrack", "--bandtrackend", "--rejoinafter", "--rejoinwatch",
                                             "--spentpad", "--spentorb", "--spentorb2", "--anchor-state", "--touchseed", "--touchentered", "--startrotq", "--rectouch", "--rectouchentered", "--recprov"};
        auto bound = [&](const std::string& s) { for (const char* q : kBound) if (s == q) return true; return false; };
        for (size_t i = 0; i < a2.size(); ++i) {
            if (b2Check && isFlag(a2[i])) { char pb[40]; std::snprintf(pb, sizeof pb, " [%s]%08x", a2[i].c_str() + 2, (unsigned)(k >> 32)); memoParts += pb; }
            if (isFlag(a2[i]) && bound(a2[i])) { if (valueOf(i)) ++i; continue; }
            mixS(a2[i]);
            if (i > 0 && a2[i - 1] == "--groups" && !isFlag(a2[i]) && cutBehind) {
                struct MB { double b = 0.0, bPlain = 0.0, lockT = 0.0, mod = 0.0; bool orbit = false, tmode = false; };
                static std::unordered_map<int, MB> moveBound;
                moveBound.clear();

                auto addCtl = [&](const std::vector<TrigCtl>& v, double lockMul) {
                    for (const TrigCtl& c : v) {
                        MB& mbr = moveBound[c.uid];
                        double& m = mbr.b;
                        if (c.orbit) { m = 1e18; mbr.orbit = true; }
                        else { const double add = std::fabs((double)c.dx) + (c.tmode != 0 ? std::fabs((double)c.tdx) : 0.0) + (c.lockTicks > 0.0 ? c.lockTicks * gdev::kMaxStepPx() * std::max(1.0, lockMul) : 0.0); m += add; mbr.bPlain += add; }
                        if (c.tmode != 0) mbr.tmode = true;
                        if (c.lockTicks > 0.0) { mbr.lockT = std::max(mbr.lockT, c.lockTicks); mbr.mod = std::max(mbr.mod, lockMul); }
                    }
                };
                for (const AutoTrig& A : g_autoTrig) addCtl(A.ctl, std::fabs(A.lockModX));
                for (const TouchTrig& T : g_touch) addCtl(T.ctl, 1.0);
                struct GU { double maxCx = -1e18; uint64_t h = 0xcbf29ce484222325ull, hInit = 0xcbf29ce484222325ull, hLast = 0xcbf29ce484222325ull, hAfter = 0xcbf29ce484222325ull; long long lastT = -1; };
                std::unordered_map<int, GU> gu;
                std::ifstream gf(a2[i]);
                std::string ln;
                bool opened = (bool)gf;
                while (std::getline(gf, ln)) {
                    if (ln.compare(0, 4, "end,") == 0) continue;
                    const size_t c1 = ln.find(',');
                    if (c1 == std::string::npos) { mixS(ln); continue; }
                    const size_t c2 = ln.find(',', c1 + 1);
                    const int u = std::atoi(ln.c_str() + c1 + 1);
                    GU& g = gu[u];
                    g.h = fnv(g.h, ln.data(), ln.size());
                    if (ln.compare(0, 5, "init,") == 0) { g.hInit = fnv(g.hInit, ln.data(), ln.size()); continue; }
                    if (c2 != std::string::npos) g.maxCx = std::max(g.maxCx, std::atof(ln.c_str() + c2 + 1));
                    const long long rt = std::atoll(ln.c_str());
                    if (rt > birthT) g.hAfter = fnv(g.hAfter, ln.data(), ln.size());
                    else if (rt >= g.lastT) { g.lastT = rt; g.hLast = fnv(0xcbf29ce484222325ull, ln.data(), ln.size()); }
                }
                std::vector<int> uids;
                for (const auto& kv : gu) uids.push_back(kv.first);
                std::sort(uids.begin(), uids.end());
                size_t nKept = 0, nFar = 0;
                for (const int u : uids) {
                    const GU& g = gu[u];
                    const auto mb = moveBound.find(u);
                    double bnd = mb == moveBound.end() ? 0.0 : mb->second.b;
                    double mxEff = g.maxCx;
                    if (mb != moveBound.end() && mb->second.orbit) {
                        const auto rs = g_rotSpec.find(u);
                        const auto tp = g_rotTailParts.find(u);
                        if (rs != g_rotSpec.end() && (tp == g_rotTailParts.end() || tp->second.size() <= 1)) {
                            if (rs->second.centreIdx < 0) {

                                bnd = mb->second.bPlain;
                            } else {
                                const auto ci = gu.find(rs->second.centreUid);
                                const auto cm = moveBound.find(rs->second.centreUid);
                                if (ci != gu.end() && ci->second.maxCx > -1e17 && (cm == moveBound.end() || !cm->second.orbit)) {
                                    bnd = mb->second.bPlain + (cm == moveBound.end() ? 0.0 : cm->second.b) + std::hypot((double)rs->second.relX, (double)rs->second.relY);
                                    mxEff = std::max(g.maxCx, ci->second.maxCx);
                                }
                            }
                        }
                    }                    if (g.maxCx > -1e17 && mxEff + bnd < xB - reachPx) { ++nFar; continue; }
                    mixU((uint64_t)(int64_t)u); mixU(g.hInit); mixU(g.hLast); mixU(g.hAfter); ++nKept;
                }
                char gb[64]; std::snprintf(gb, sizeof gb, " --groups=near%zu/far%zu%s", nKept, nFar, opened ? "" : "(unread)");
                memoParts += gb;
                continue;
            }            if (i > 0 && a2[i - 1] == "--fixups" && !isFlag(a2[i])) {
                std::ifstream ff(a2[i]);
                std::string ln, kept;
                size_t nDrop = 0;
                const double reachFix = reachPx + 1.2 + std::fabs((double)b2fam0.bf.s.dx2);
                while (std::getline(ff, ln)) {
                    double fx = 0.0;
                    const bool parsed = ln.compare(0, 2, "x=") == 0 && std::sscanf(ln.c_str() + 2, "%lf", &fx) == 1;
                    if (cutBehind && parsed && fx < xB - reachFix) { ++nDrop; continue; }
                    kept += ln; kept += "\n";
                }
                mixS(kept);
                char fb[48]; std::snprintf(fb, sizeof fb, " --fixups=kept%08llx/drop%zu", (unsigned long long)(fnv(0xcbf29ce484222325ull, kept.data(), kept.size()) >> 32), nDrop); memoParts += fb;
                continue;
            }
            if (!isFlag(a2[i]) && a2[i].find_first_of("/\\") != std::string::npos && a2[i].find(',') == std::string::npos) { mixFile(a2[i]); if (i > 0) { char fb[40]; std::snprintf(fb, sizeof fb, "=%08llx", (unsigned long long)(lastFileHash >> 32)); memoParts += " " + a2[i - 1] + fb;
                } }
        }
        part("argv");
        mixS(bandPast ? "bandpast" : "band");
        if (!bandPast) for (size_t i = 0; i < a2.size(); ++i) if ((a2[i] == "--bandtrack" || a2[i] == "--bandtrackend") && valueOf(i)) { mixS(*valueOf(i)); if (a2[i] == "--bandtrack") mixFile(*valueOf(i)); }
        mixS(rejoinPast ? "rejoinpast" : "rejoin");
        if (!rejoinPast) for (size_t i = 0; i < a2.size(); ++i) if ((a2[i] == "--rejoinafter" || a2[i] == "--rejoinwatch") && valueOf(i)) { mixS(*valueOf(i)); if (a2[i] == "--rejoinwatch") mixFile(*valueOf(i)); }
        part("band"); part("rejoin");
        const std::string spPad = inList("--spentpad"), spOrb = inList("--spentorb"), spOrb2 = inList("--spentorb2");
        mixS(spPad); mixS(spOrb); mixS(spOrb2);
        memoParts += " spentlists[" + spPad.substr(0, 60) + "|" + spOrb.substr(0, 60) + "|" + spOrb2.substr(0, 40) + "]";
        {
            for (size_t i = 0; i < a2.size(); ++i) if (a2[i] == "--anchor-state" && valueOf(i)) {
                const std::string& v = *valueOf(i);
                for (const char* nm : {"ever=", "ever2="}) {
                    const size_t p = v.find(std::string(";") + nm);
                    if (p == std::string::npos) continue;
                    size_t b = p + 1 + std::strlen(nm), e = v.find(';', b);
                    if (e == std::string::npos) e = v.size();
                    std::string o;
                    for (size_t s2 = b; s2 < e; ) {
                        size_t c = v.find(',', s2); if (c == std::string::npos || c > e) c = e;
                        const int u = std::atoi(v.substr(s2, c - s2).c_str());
                        const auto it = g_b2UidCx.find(u);
                        if (!(cutBehind && it != g_b2UidCx.end() && it->second < xB - reachPx)) { o += std::to_string(u); o += ','; }
                        s2 = c + 1;
                    }
                    if (!o.empty()) mixS(std::string(nm) + o);
                    memoParts += std::string(" ") + nm + o.substr(0, 60);
                }
            }
        }
        part("spent");
        {
            long long hz = numAfter("--horizon", -1);
            if (hz > 0) hz = std::min(hz, g_b2TEnd - birthT);
            mixU((uint64_t)hz);
            memoParts += " hzv=" + std::to_string(hz) + "/tEnd=" + std::to_string(g_b2TEnd) + "/birth=" + std::to_string(birthT);
        }
        part("hz");
        memoKey = k;
        memoOk = true;
    } else memoWhy = !b2fam0.ok ? "no birth State" : "no level notes";    std::vector<char*> p2;
    for (std::string& s : a2) p2.push_back(s.data());
    std::printf("twobody: the second player's pass from t=%lld (the first body's plan has its levels as the ghost)\n", birthT);
    std::fflush(stdout);
    int rc2 = 0;
    bool b2Hit = false;
    if (memoOk)
        for (const B2MemoEntry& m : g_b2Memo)
            if (m.key == memoKey) {
                std::ofstream pf(outPath + ".b2", std::ios::binary | std::ios::trunc);
                pf.write(m.plan.data(), (std::streamsize)m.plan.size());
                g_outcome = m.out2;
                rc2 = m.rc2;
                b2Hit = true;
                ++g_b2MemoHit;
                std::printf("twobody: b2memo HIT key=%016llx (the same question was answered before; hits %lld, misses %lld)\n", (unsigned long long)memoKey, g_b2MemoHit, g_b2MemoMiss);
                if (!g_callStages.empty()) g_callStages += " | ";
                char hb[96]; std::snprintf(hb, sizeof hb, "body2memo hit key=%016llx ladder[-]", (unsigned long long)memoKey);
                g_callStages += hb;
                g_callStages += " memokey{" + memoParts + " }";
                break;
            }
    if (!b2Hit) rc2 = cliMainBody((int)p2.size(), p2.data());
    const SearchOutcome out2 = g_outcome;
    if (!b2Hit && memoOk) {
        ++g_b2MemoMiss;
        B2MemoEntry me; me.key = memoKey; me.rc2 = rc2; me.out2 = out2;
        { std::ifstream pf(outPath + ".b2", std::ios::binary); me.plan.assign((std::istreambuf_iterator<char>(pf)), std::istreambuf_iterator<char>()); }
        if (g_b2Memo.size() >= 16) g_b2Memo.erase(g_b2Memo.begin());
        g_b2Memo.push_back(std::move(me));
        std::printf("twobody: b2memo miss key=%016llx (hits %lld, misses %lld)\n", (unsigned long long)memoKey, g_b2MemoHit, g_b2MemoMiss);
        if (!g_callStages.empty()) g_callStages += " | ";
        g_callStages += "b2memo miss memokey{" + memoParts + " }";
    } else if (!memoOk) std::printf("twobody: b2memo off (%s)\n", memoWhy.c_str());
    if (b2Check) {
        g_b2WorldOn = false;
        uint64_t hA1 = 0xcbf29ce484222325ull, hA2 = hA1;
        auto fnv = [](uint64_t h, const void* p, size_t n) { const unsigned char* c = (const unsigned char*)p; for (size_t i = 0; i < n; ++i) h = (h ^ c[i]) * 0x100000001b3ull; return h; };
        {
            std::ifstream pf(outPath + ".b2", std::ios::binary);
            std::string pb((std::istreambuf_iterator<char>(pf)), std::istreambuf_iterator<char>());
            std::string lad = out2.ladder;
            const size_t rp = lad.find("rungs=");
            if (rp != std::string::npos) {
                std::string o2 = lad.substr(0, rp + 6), el;
                std::stringstream ss(lad.substr(rp + 6));
                bool first = true;
                while (std::getline(ss, el, ',')) { const size_t sl = el.find('/'); if (sl != std::string::npos) el.erase(0, sl + 1); o2 += (first ? "" : ",") + el; first = false; }
                lad = o2;
            }
            char ob[160];
            std::snprintf(ob, sizeof ob, "v=%d deepT=%lld deepX=%.6f caph=%lld ws=%lld|", (int)out2.verdict, out2.deepT, out2.deepX, out2.capHits, out2.workStates);
            hA1 = fnv(hA1, pb.data(), pb.size());
            hA1 = fnv(hA1, ob, std::strlen(ob));
            hA2 = fnv(hA2, lad.data(), lad.size());
        }
        if (b2Lvl >= 3 && b2bfOk) {
            auto answerOf = [&]() {
                std::ifstream pf(outPath + ".b2", std::ios::binary);
                std::string pb((std::istreambuf_iterator<char>(pf)), std::istreambuf_iterator<char>());
                char ob[160];
                std::snprintf(ob, sizeof ob, "v=%d deepT=%lld deepX=%.6f caph=%lld ws=%lld|", (int)g_outcome.verdict, g_outcome.deepT, g_outcome.deepX, g_outcome.capHits, g_outcome.workStates);
                uint64_t h = fnv(0xcbf29ce484222325ull, pb.data(), pb.size());
                return fnv(h, ob, std::strlen(ob));
            };
            const uint64_t baseAns = answerOf();
            std::string b2Keep;
            { std::ifstream pf(outPath + ".b2", std::ios::binary); b2Keep.assign((std::istreambuf_iterator<char>(pf)), std::istreambuf_iterator<char>()); }
            const std::string stagesKeep = g_callStages;
            std::string vres;
            auto runVar = [&](const char* name, const StateFile& v) {
                writeStateFile(stateF, v);
                cliMainBody((int)p2.size(), p2.data());
                vres += std::string(" ") + name + (answerOf() == baseAns ? "=SAME" : "=DIFF");
            };
            runVar("v0control", b2bf);
            { StateFile v = b2bf; v.s.rotNeg ^= 1; runVar("v1rotNeg", v); }
            { StateFile v = b2bf; v.dxF = v.dxF > 0.f ? v.dxF * 1.5f : 1.5f; runVar(b2bf.s.dx > 0.f ? "v2dxF" : "v2dxF(sdx0)", v); }
            { StateFile v = b2bf; for (const size_t i : b2SetAuto) v.autoFireT[i] += 1; runVar("v3settledAutoFireT", v); }
            { StateFile v = b2bf; for (const size_t i : b2NoLock) { v.autoFireX[i] += 0.37; v.autoLock[i] += 0.37; } runVar("v4noLockFireX", v); }
            { StateFile v = b2bf; for (const size_t b : b2SetBox) { v.s.fireB[b] = (uint16_t)(v.s.fireB[b] + 1); if (b < v.touchFireT.size() && v.touchFireT[b] >= 0) v.touchFireT[b] += 1; if (b < v.touchRecEntry.size() && v.touchRecEntry[b] > 0) v.touchRecEntry[b] += 1; } runVar("v5restBoxFireB", v); }
            { StateFile v = b2bf; for (const size_t i : b2FarObj) if (i < v.carry.size()) v.carry[i] += 3.0; runVar("v6farCarry", v); }
            { StateFile v = b2bf; v.s.rotNeg ^= 1; for (const size_t i : b2SetAuto) v.autoFireT[i] += 1; for (const size_t i : b2NoLock) { v.autoFireX[i] += 0.37; v.autoLock[i] += 0.37; }
              for (const size_t b : b2SetBox) v.s.fireB[b] = (uint16_t)(v.s.fireB[b] + 1); for (const size_t i : b2FarObj) if (i < v.carry.size()) v.carry[i] += 3.0; runVar("v7all", v); }
            {
                static const char* const kSd[] = {"--anchor-state", "--touchseed", "--touchentered", "--spentpad", "--spentorb", "--spentorb2", "--startrotq", "--rectouch", "--rectouchentered", "--recprov"};
                static std::vector<std::pair<std::string, std::string>> prevSeeds;
                auto isSd = [&](const std::string& s) { for (const char* q : kSd) if (s == q) return true; return false; };
                std::vector<std::pair<std::string, std::string>> curSeeds;
                for (size_t i = 0; i + 1 < a2.size(); ++i) if (isSd(a2[i])) curSeeds.emplace_back(a2[i], a2[i + 1]);
                if (!prevSeeds.empty()) {
                    std::vector<std::string> a3;
                    for (size_t i = 0; i < a2.size(); ++i) { if (i + 1 < a2.size() && isSd(a2[i])) { ++i; continue; } a3.push_back(a2[i]); }
                    for (const auto& pr : prevSeeds) { a3.push_back(pr.first); a3.push_back(pr.second); }
                    std::vector<char*> p3;
                    for (std::string& s : a3) p3.push_back(s.data());
                    writeStateFile(stateF, b2bf);
                    cliMainBody((int)p3.size(), p3.data());
                    vres += std::string(" v8prevSeeds") + (answerOf() == baseAns ? "=SAME" : "=DIFF");
                } else vres += " v8prevSeeds=none";
                prevSeeds = curSeeds;
            }            g_outcome = out2;
            { std::ofstream pf(outPath + ".b2", std::ios::binary | std::ios::trunc); pf.write(b2Keep.data(), (std::streamsize)b2Keep.size()); }
            g_callStages = stagesKeep;
            b2Fam += " VAR{" + vres + " }";
        }        char b[520];
        std::snprintf(b, sizeof b, "%s Wsum=%016llx Wseq=%016llx(%lld) A1=%016llx A2=%016llx", b2Head, (unsigned long long)g_b2WorldSum.load(), (unsigned long long)g_b2WorldSeq.load(),
                      (long long)g_b2WorldGroups.load(), (unsigned long long)hA1, (unsigned long long)hA2);
        std::printf("twobody: b2chk %s\n", b);
        std::fflush(stdout);
        if (!g_callStages.empty()) g_callStages += " | ";
        g_callStages += std::string("b2chk{") + b + b2Fam + b2GfCols + "}";
    }
    std::vector<std::pair<long long, int>> e1, e2raw;
    readEdges(outPath, e1);
    readEdges(outPath + ".b2", e2raw);

    struct Ev { long long t; int bit; int lvl; };
    std::vector<Ev> ev;
    for (const auto& e : e1) {
        ev.push_back({e.first, 1, e.second & 1});
        if (e.first < birthT) ev.push_back({e.first, 2, (e.second >> 1) & 1});
    }
    for (const auto& e : e2raw)
        if (e.first >= birthT) ev.push_back({e.first, 2, (e.second >> 1) & 1});
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
    if (ev.empty()) {
        std::remove(outPath.c_str());
    } else {
        std::ofstream mf(outPath, std::ios::trunc);
        int mask = 0;
        for (size_t i = 0; i < ev.size(); ++i) {
            mask = ev[i].lvl ? (mask | ev[i].bit) : (mask & ~ev[i].bit);
            if (i + 1 < ev.size() && ev[i + 1].t == ev[i].t) continue;
            mf << "input=" << ev[i].t << ',' << mask << "\n";
        }
    }
    for (const char* sfx : {".b2", ".b2.trace.csv", ".ghost1", ".birth.state", ".birth.trace.csv", ".birth.plan"}) std::remove((outPath + sfx).c_str());
    std::remove(replayOut.c_str());
    const bool firstWorse = out1.verdict < out2.verdict
                            || (out1.verdict == out2.verdict && out1.deepT >= 0 && (out2.deepT < 0 || out1.deepT < out2.deepT));
    if (rc2 == 0 && firstWorse) g_outcome = out1;
    std::printf("twobody: merged plan %zu lines -> %s (first body verdict=%d deepT=%lld, second body from t=%lld verdict=%d deepT=%lld)\n", ev.size(), outPath.c_str(),
                (int)out1.verdict, out1.deepT, birthT, (int)out2.verdict, out2.deepT);
    std::fflush(stdout);
    return rc2 != 0 ? rc2 : rc1;
}

inline int cliMain(int argc, char** argv) {
    g_callStages.clear();
    g_trigLive.callBuilds = 0; g_trigLive.callHits = 0; g_trigLive.callBuildMs = 0;
    g_rjCall = RejoinCallNote{};
    auto rjStamp = [](int rc) {
        g_outcome.rejoinRefusedN = g_rjCall.refusedN; g_outcome.rejoinRefusedT = g_rjCall.refusedT; g_outcome.rejoinRefusedDieT = g_rjCall.refusedDieT;
        g_outcome.rejoinShortN = g_rjCall.shortN; g_outcome.rejoinShortT = g_rjCall.shortT; g_outcome.rejoinShortEndT = g_rjCall.shortEndT;
        return rc;
    };

    std::string outPath, switchTabPath;
    bool p2switch = false;
    for (int i = 0; i < argc; ++i) {
        if (i + 1 < argc && !std::strcmp(argv[i], "--out")) outPath = argv[i + 1];
        if (i + 1 < argc && !std::strcmp(argv[i], "--switchtab")) switchTabPath = argv[i + 1];
        if (!std::strcmp(argv[i], "--p2switch")) p2switch = true;
    }
    SwitchTable swTab;
    const bool swOn = p2switch && !switchTabPath.empty() && !outPath.empty() && loadSwitchTable(switchTabPath, swTab);
    if (p2switch && !swOn) std::printf("twobody: --p2switch without a readable switch table (%s)\n", switchTabPath.c_str());
    std::vector<long long> swS;
    std::string replayPlan;
    long long swT0 = 0;
    std::vector<long long> swPre;
    for (int i = 0; i + 1 < argc; ++i) {
        if (!std::strcmp(argv[i], "--replay")) replayPlan = argv[i + 1];
        if (!std::strcmp(argv[i], "--start")) swT0 = std::atoll(argv[i + 1]);
        if (!std::strcmp(argv[i], "--switchpre"))
            for (const char* q = argv[i + 1]; *q; ) {
                swPre.push_back(std::atoll(q));
                const char* c = std::strchr(q, ',');
                if (!c) break;
                q = c + 1;
            }
    }
    if (swOn) {
        if (!replayPlan.empty()) {

            std::ifstream rf(replayPlan);
            std::string ln;
            int prev = 0;
            while (rf && std::getline(rf, ln)) {
                if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF && (unsigned char)ln[1] == 0xBB && (unsigned char)ln[2] == 0xBF) ln.erase(0, 3);
                long long pt;
                int pv;
                if (std::sscanf(ln.c_str(), "input=%lld,%d", &pt, &pv) != 2) continue;
                const int bit = (pv >> (swTab.body - 1)) & 1;
                if (bit && !prev) swS.push_back(pt);
                prev = bit;
            }
        } else {
            for (const long long tk : swPre)
                if (tk < swT0) swS.push_back(tk);
            std::sort(swS.begin(), swS.end());
        }
    }
    const std::string swGroups = outPath + ".switch.groups";
    auto runPass1 = [&]() -> int {
        if (!swOn) return cliMainBody(argc, argv);
        writeSwitchGroups(swTab, swS, swGroups);
        std::vector<std::string> a;
        for (int i = 0; i < argc; ++i) a.push_back(argv[i]);
        a.push_back("--groups");
        a.push_back(swGroups);
        std::vector<char*> p;
        for (std::string& s : a) p.push_back(s.data());
        return cliMainBody((int)p.size(), p.data());
    };
    const int rc = runPass1();

    if (g_twoBodyCall && g_twoBodyBirthMode && rc == 0 && !outPath.empty() && !swOn) return rjStamp(twoBodyFromBirth(argc, argv, outPath, swT0, rc));
    if (!g_twoBodyCall || rc != 0) return rjStamp(rc);
    if (outPath.empty()) return rjStamp(rc);
    SearchOutcome out1 = g_outcome;

    auto readEdges = [](const std::string& path, std::vector<std::pair<long long, int>>& e) {
        std::ifstream f(path);
        if (!f) return false;
        std::string ln;
        while (std::getline(f, ln)) {
            if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF && (unsigned char)ln[1] == 0xBB && (unsigned char)ln[2] == 0xBF) ln.erase(0, 3);
            long long p;
            int v;
            if (std::sscanf(ln.c_str(), "input=%lld,%d", &p, &v) == 2) e.emplace_back(p, v);
        }
        return true;
    };
    std::vector<std::pair<long long, int>> e1;
    const std::string ghostPath = outPath + ".ghost1";
    struct TraceRow { long long t; double x, y; };
    std::vector<TraceRow> traceXY;
    std::vector<std::pair<long long, double>> traceX;

    auto loadPass1 = [&]() {
        e1.clear();
        traceXY.clear();
        traceX.clear();
        readEdges(outPath, e1);
        std::ifstream tf(outPath + ".trace.csv");
        std::ofstream gf(ghostPath, std::ios::trunc);
        std::string hd;
        int actCol = -1, xCol = -1, yCol = -1;
        if (tf && std::getline(tf, hd)) {
            int c = 0;
            std::stringstream hs(hd);
            std::string name;
            while (std::getline(hs, name, ',')) {
                if (name == "act") actCol = c;
                if (name == "x") xCol = c;
                if (name == "y") yCol = c;
                ++c;
            }
        }
        std::string ln;
        while (tf && actCol >= 0 && std::getline(tf, ln)) {
            std::vector<std::string> f;
            std::stringstream ls(ln);
            std::string cell;
            while (std::getline(ls, cell, ',')) f.push_back(cell);
            if ((int)f.size() > actCol) gf << f[0] << ',' << f[(size_t)actCol] << "\n";
            if (xCol >= 0 && (int)f.size() > xCol) {
                const long long tk = std::atoll(f[0].c_str());
                const double xv = std::atof(f[(size_t)xCol].c_str());
                traceX.emplace_back(tk, xv);
                traceXY.push_back({tk, xv, (yCol >= 0 && (int)f.size() > yCol) ? std::atof(f[(size_t)yCol].c_str()) : 0.0});
            }
        }
    };
    loadPass1();
    long long inputGridSw = 1;
    for (int i = 0; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--inputgrid")) inputGridSw = std::max(1LL, (long long)std::atoll(argv[i + 1]));
    std::string swMustPress, swMustRelease;
    if (swOn) {

        long long armMin = 1;
        {
            std::string trigPath;
            for (int i = 0; i + 1 < argc; ++i)
                if (!std::strcmp(argv[i], "--triggers")) trigPath = argv[i + 1];
            const std::unordered_map<int, TrigRow>* tp = trigPath.empty() ? nullptr : trigRowsCached(trigPath);
            if (tp && !traceX.empty()) {
                double firstTapX = 1e18;
                for (const auto& kv : *tp)
                    if (kv.second.id == 1595 && !kv.second.touch && !kv.second.spawn && kv.second.cx > traceX.front().second)
                        firstTapX = std::min(firstTapX, kv.second.cx);
                if (firstTapX < 1e17)
                    for (const auto& r : traceX)
                        if (r.second > firstTapX) {
                            armMin = r.first + 3;
                            break;
                        }
            }
        }
        for (int iter = 0; iter < 6 && !traceXY.empty(); ++iter) {
            if (out1.verdict == VerdictSolved) break;
            const long long tA = out1.deepT >= 0 ? out1.deepT : traceXY.back().t;
            const TraceRow& pl = traceXY.back();

            const SwObj* blocker = nullptr;
            double bestGap = 1e18;
            for (const SwObj& o : swTab.objs) {
                const SwRow s = switchState(o, swS, tA);
                if (!s.on) continue;
                const double gap = (s.cx - s.w / 2) - (pl.x + 15.0);
                if (std::fabs(s.cy - pl.y) < s.h / 2 + 15.0 + 2.0 && gap > -s.w - 30.0 && gap < 12.0 && std::fabs(gap) < bestGap) {
                    bestGap = std::fabs(gap);
                    blocker = &o;
                }
            }
            if (!blocker) {
                std::printf("twobody: switch: no wall of the table stands at the first body's stop (t=%lld x=%.1f)\n", tA, pl.x);
                break;
            }
            const std::vector<SwRow>& curve = blocker->c[swS.size() & 1];
            if (curve.empty()) break;
            const long long open = curve.back().dt + 4;
            long long tp0 = tA - open;
            tp0 -= tp0 % inputGridSw;
            const long long lo = std::max(std::max(armMin, swT0 + 1), swS.empty() ? 1LL : swS.back() + 2 * inputGridSw);
            if (tp0 < lo) tp0 = lo + ((inputGridSw - lo % inputGridSw) % inputGridSw);
            std::vector<long long> next = swS;
            next.push_back(tp0);
            const SwRow before = switchState(*blocker, swS, tA), after = switchState(*blocker, next, tA);
            if (std::fabs(before.cy - after.cy) < 0.5 && std::fabs(before.cx - after.cx) < 0.5 && before.on == after.on) {
                std::printf("twobody: switch: a press at t=%lld would not move uid %d by the first body's arrival (t=%lld)\n", tp0, blocker->uid, tA);
                break;
            }
            const SearchOutcome keepOut = out1;
            const std::vector<long long> keepS = swS;
            swS = next;
            std::printf("twobody: switch: wall uid %d stops the first body at t=%lld x=%.1f - press %zu of the second body's button at t=%lld\n", blocker->uid,
                        tA, pl.x, swS.size(), tp0);
            std::fflush(stdout);
            const int rcN = runPass1();
            if (rcN != 0 || !g_twoBodyCall) { swS = keepS; break; }
            out1 = g_outcome;
            loadPass1();
            const bool better = out1.verdict == VerdictSolved || out1.deepT > keepOut.deepT;
            std::printf("twobody: switch: with it the first body reaches t=%lld (was %lld)\n", out1.deepT, keepOut.deepT);
            if (!better) {
                swS = keepS;
                out1 = keepOut;
                runPass1();
                out1 = g_outcome;
                loadPass1();
                break;
            }
        }

        if (out1.verdict != VerdictSolved && !traceXY.empty()) {
            std::vector<size_t> editable;
            for (size_t j = 0; j < swS.size(); ++j)
                if (swS[j] >= swT0) editable.push_back(j);
            int budget = 10;
            bool improved = true, filesAreSchedule = true;
            while (improved && budget > 0 && !editable.empty() && out1.verdict != VerdictSolved) {
                improved = false;

                for (size_t ei = editable.size(); ei-- > 0 && budget > 0 && !improved;) {
                    const size_t j = editable[ei];
                    if (j >= swS.size()) continue;
                    std::vector<std::vector<long long>> cands;
                    {
                        std::vector<long long> c = swS;
                        c.erase(c.begin() + (long)j);
                        cands.push_back(c);
                    }
                    for (const long long d : {-64LL, -24LL, 24LL, 64LL}) {
                        long long tk = swS[j] + d * inputGridSw;
                        tk -= tk % inputGridSw;
                        const long long lo = std::max(std::max(armMin, swT0 + 1), j == 0 ? 1LL : swS[j - 1] + 2 * inputGridSw);
                        const long long hi = j + 1 < swS.size() ? swS[j + 1] - 2 * inputGridSw : (traceXY.back().t > swS[j] ? traceXY.back().t : swS[j] + 64);
                        if (tk < lo || tk > hi || tk == swS[j]) continue;
                        std::vector<long long> c = swS;
                        c[j] = tk;
                        cands.push_back(c);
                    }
                    for (const std::vector<long long>& c : cands) {
                        if (budget-- <= 0) break;
                        const SearchOutcome keepOut = out1;
                        const std::vector<long long> keepS = swS;
                        swS = c;
                        const int rcE = runPass1();
                        if (rcE != 0 || !g_twoBodyCall) { swS = keepS; out1 = keepOut; filesAreSchedule = false; budget = 0; break; }
                        out1 = g_outcome;
                        loadPass1();
                        const bool better = out1.verdict == VerdictSolved || out1.deepT > keepOut.deepT;
                        std::printf("twobody: switch: edit of press %zu (%zu press(es) now, first at t=%lld): the first body reaches t=%lld (was %lld)\n", j + 1, swS.size(),
                                    swS.empty() ? 0LL : swS.front(), out1.deepT, keepOut.deepT);
                        std::fflush(stdout);
                        filesAreSchedule = better;
                        if (better) {
                            improved = true;
                            editable.clear();
                            for (size_t q = 0; q < swS.size(); ++q)
                                if (swS[q] >= swT0) editable.push_back(q);
                            break;
                        }
                        swS = keepS;
                        out1 = keepOut;
                    }
                }
            }

            if (!filesAreSchedule) {
                runPass1();
                out1 = g_outcome;
                loadPass1();
            }
        }

        long long endT = std::max(swTab.tend, traceXY.empty() ? 0LL : traceXY.back().t) + 1;
        long long from = std::max(1LL, swT0);
        for (const long long tk : swS) {
            if (tk < swT0) continue;
            if (!swMustPress.empty()) swMustPress += ",";
            swMustPress += std::to_string(tk) + ":" + std::to_string(tk + inputGridSw - 1);
            if (tk - 1 >= from) {
                if (!swMustRelease.empty()) swMustRelease += ",";
                swMustRelease += std::to_string(from) + ":" + std::to_string(tk - 1);
            }
            from = tk + inputGridSw + 1;
        }
        if (endT >= from) {
            if (!swMustRelease.empty()) swMustRelease += ",";
            swMustRelease += std::to_string(from) + ":" + std::to_string(endT);
        }
        std::printf("twobody: switch: %zu press(es) of the second body's button\n", swS.size());
    }

    std::string mustPress, mustRelease;
    if (g_p2TapPress && !swOn && !traceX.empty()) {
        std::string trigPath;
        long long grid = 1;
        double holdX = 0.0;
        for (int i = 0; i + 1 < argc; ++i) {
            if (!std::strcmp(argv[i], "--triggers")) trigPath = argv[i + 1];
            if (!std::strcmp(argv[i], "--inputgrid")) grid = std::max(1LL, (long long)std::atoll(argv[i + 1]));
            if (!std::strcmp(argv[i], "--p2holdx")) holdX = std::atof(argv[i + 1]);
        }
        const std::unordered_map<int, TrigRow>* tp = trigPath.empty() ? nullptr : trigRowsCached(trigPath);
        if (tp) {
            std::vector<std::pair<double, int>> taps;
            for (const auto& kv : *tp)
                if (kv.second.id == 1595 && !kv.second.touch && !kv.second.spawn) taps.emplace_back(kv.second.cx, kv.first);
            std::sort(taps.begin(), taps.end());
            const double x0 = traceX.front().second;
            for (const auto& tap : taps) {
                if (tap.first <= x0) continue;
                long long tArm = -1;
                for (const auto& r : traceX)
                    if (r.second > tap.first) { tArm = r.first; break; }
                if (tArm < 0) continue;
                long long T = tArm + 3;
                if (T % grid) T += grid - (T % grid);
                if (!mustPress.empty()) mustPress += ",";
                mustPress += std::to_string(T) + ":" + std::to_string(T + grid - 1);
                std::printf("twobody: Tap uid %d (x %.1f) is armed by the first body at t=%lld - the second body presses at t=%lld\n", tap.second, tap.first, tArm, T);

                if (holdX > 0.0) {
                    long long tHold = traceX.back().first;
                    for (const auto& r : traceX)
                        if (r.second >= holdX) { tHold = r.first; break; }
                    const long long h0 = T + grid + 1;
                    if (tHold >= h0) {
                        if (!mustRelease.empty()) mustRelease += ",";
                        mustRelease += std::to_string(h0) + ":" + std::to_string(tHold);
                        std::printf("twobody: ...and no more until the first body is past x %.1f (t=%lld)\n", holdX, tHold);
                    }
                }
            }
        }
    }

    std::vector<std::string> a2;
    for (int i = 0; i < argc; ++i) {
        const bool pair = i + 1 < argc;
        if (pair && (!std::strcmp(argv[i], "--out") || !std::strcmp(argv[i], "--bands") || !std::strcmp(argv[i], "--ghostlevels")
                     || !std::strcmp(argv[i], "--bodybit"))) {
            if (!std::strcmp(argv[i], "--out")) { a2.push_back("--out"); a2.push_back(outPath + ".b2"); }
            ++i;
            continue;
        }
        if (!std::strcmp(argv[i], "--swapbodies")) continue;
        a2.push_back(argv[i]);
    }
    a2.push_back("--swapbodies");
    a2.push_back("--bodybit");
    a2.push_back("2");
    a2.push_back("--ghostlevels");
    a2.push_back(ghostPath);
    if (swOn) {
        a2.push_back("--groups");
        a2.push_back(swGroups);
        if (!swMustPress.empty()) { a2.push_back("--mustpress"); a2.push_back(swMustPress); }
        if (!swMustRelease.empty()) { a2.push_back("--mustrelease"); a2.push_back(swMustRelease); }
    }
    if (!mustPress.empty()) {
        a2.push_back("--mustpress");
        a2.push_back(mustPress);
    }
    if (!mustRelease.empty()) {
        a2.push_back("--mustrelease");
        a2.push_back(mustRelease);
    }
    std::vector<char*> p2;
    for (std::string& s : a2) p2.push_back(s.data());
    std::printf("twobody: the second player's pass (the first body's plan has %zu edges)\n", e1.size());
    std::fflush(stdout);
    const int rc2 = cliMainBody((int)p2.size(), p2.data());
    std::vector<std::pair<long long, int>> e2;
    {
        std::vector<std::pair<long long, int>> raw;
        if (readEdges(outPath + ".b2", raw))
            for (const auto& e : raw) e2.emplace_back(e.first, (e.second >> 1) & 1);
    }

    struct Ev { long long t; int bit; int lvl; };
    std::vector<Ev> ev;
    for (const auto& e : e1) ev.push_back({e.first, 1, e.second & 1});
    for (const auto& e : e2) ev.push_back({e.first, 2, e.second});
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
    if (ev.empty()) {
        std::remove(outPath.c_str());
    } else {
        std::ofstream mf(outPath, std::ios::trunc);
        int mask = 0;
        for (size_t i = 0; i < ev.size(); ++i) {
            mask = ev[i].lvl ? (mask | ev[i].bit) : (mask & ~ev[i].bit);
            if (i + 1 < ev.size() && ev[i + 1].t == ev[i].t) continue;
            mf << "input=" << ev[i].t << ',' << mask << "\n";
        }
    }
    std::remove((outPath + ".b2").c_str());
    std::remove((outPath + ".b2.trace.csv").c_str());

    const SearchOutcome out2 = g_outcome;
    const bool firstWorse = out1.verdict < out2.verdict
                            || (out1.verdict == out2.verdict && out1.deepT >= 0 && (out2.deepT < 0 || out1.deepT < out2.deepT));
    if (rc2 == 0 && firstWorse) g_outcome = out1;
    std::printf("twobody: merged plan %zu lines -> %s (first body verdict=%d deepT=%lld, second verdict=%d deepT=%lld)\n", ev.size(), outPath.c_str(),
                (int)out1.verdict, out1.deepT, (int)out2.verdict, out2.deepT);
    std::fflush(stdout);
    return rjStamp(rc2 != 0 ? rc2 : rc);
}

}
