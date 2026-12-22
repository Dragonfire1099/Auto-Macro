#pragma once

#include "mod/level_entry.hpp"
#include "mod/slice_uid.hpp"
#include "mod/switch_overlay.hpp"
#include "solver/slice.hpp"

namespace p1 {
namespace levelslice {

inline constexpr int kSliceMinDefault = 10000;

inline constexpr double kAddBackHalfWidth = 1500.0;

inline constexpr long long kSyncTicks = 2;

inline GJGameLevel* g_orig = nullptr;
inline std::string g_raw;
inline slice::Cut g_cut;
inline std::vector<std::pair<double, double>> g_keepX;
inline int g_addBacks = 0;
inline double g_lastPartX = -1e18;
inline std::vector<InputCmd> g_carry;
inline bool g_carryPending = false;

inline bool g_lightPending = false;
inline std::vector<AnchorRow> g_clearRows;
inline long long g_refEnd = -1;
inline bool g_refCleared = false;
inline long long g_checkedWall = -1;
inline long long g_ownWall = -1;
inline long long g_giveUpCopyAt = -1;
inline int g_wallChecks = 0;
inline bool g_swapInit = false;

inline bool g_swapQueued = false;
inline size_t g_keptNow = 0;
inline int g_verifies = 0;
inline int g_heldType = -1;
inline long long g_origCoins = 0;
inline std::chrono::steady_clock::time_point g_t0;

inline std::vector<int> g_levelUid;
inline std::vector<std::vector<int>> g_levelExtra;
inline std::vector<int> g_copyOrd, g_copyIds;
inline size_t g_placeholders = 0;

inline bool g_dropOk = false;
inline bool g_dropArmed = false;
struct GhostSet { float maxX = 0.f; std::vector<std::pair<int, std::string>> rows; };
inline std::unordered_map<GJGameLevel*, GhostSet> g_ghostMax;
inline double g_ghostUpTo = 1e18;
inline bool g_dropStopped = false;
inline int g_origAfterLast = -1;
inline const void* g_dropLayer = nullptr;
inline int g_dropLastCount = 0;
inline size_t g_dropNext = 0;
inline long long g_dropSet = 0, g_dropBackwards = 0, g_dropMismatch = 0;

inline std::vector<std::uint32_t> g_seedByUid;
inline std::vector<char> g_seedHave;
inline std::uint32_t g_origSeedAfterLast = 0;
inline bool g_origSeedHave = false;

inline std::vector<short> g_varByUid;
inline std::vector<char> g_varHave;
inline bool g_uidCheckPending = false;
inline bool g_uidsHeld = false;

inline std::vector<InputCmd> g_verifyPlan;
inline std::vector<AnchorRow> g_levelRows;
inline long long g_levelDeath = -1;
inline double g_levelDeathX = 0.0;
inline long long g_firstParting = -1;
inline int g_refFlights = 0;

inline bool g_heldFlight = false;
inline bool g_verifyRecord = false;
inline std::vector<InputCmd> g_clearPlan;
inline int g_reflies = 0;

inline std::vector<double> g_stageCuts;
inline bool g_stageGateOpen = false;
inline int g_stage = -1;
inline int g_stageHandOffs = 0;
inline std::string g_stageBase;
struct StageRemoved { double x; std::string g57, g274; };
inline std::vector<StageRemoved> g_stageRemoved;
inline std::vector<double> g_stageExtraX;
inline bool g_stageSliced = false;

inline std::vector<AnchorRow> g_stageRows;
inline long long g_stageClearT = -1;
inline double g_stageCutX = 0.0;
inline bool g_stageWatch = false;
inline int g_stageSame = 0, g_stageEdge = 0, g_stageApart = 0;

inline bool flightUnrecorded() {
    return !g_cfg.sliceVerifyRec && g_phase == Verifying && !g_verifyRecord;
}

inline int sliceMin() { return g_cfg.sliceMin >= 0 ? g_cfg.sliceMin : kSliceMinDefault; }

inline float g_origLength = 0.f;

inline void holdOrig(GJGameLevel* l) {
    if (l) l->retain();
    if (g_orig) g_orig->release();
    g_orig = l;
    g_origLength = 0.f;
}

struct Flags22 { bool have = false, said = false, layer = false, p1 = false, p2 = false; };
inline Flags22 g_flags22;

inline void takeFlags22(PlayLayer* pl) {
    if (!pl || !g_orig || pl->m_level != g_orig || !pl->m_player1 || !pl->m_player2) return;
    if (pl->m_levelLength > 1.f && g_origLength != pl->m_levelLength) {
        g_origLength = pl->m_levelLength;
        writeResult("slice: the original level's length is " + std::to_string((long long)g_origLength) + " - the percentages the HUD and the bars show are against it while a piece is flown");
    }
    g_flags22 = {true, false, pl->m_enable22Changes, pl->m_player1->m_enable22Changes, pl->m_player2->m_enable22Changes};
}

inline void giveFlags22(GJBaseGameLayer* l) {
    if (g_phase == Off || !g_flags22.have || !l->m_level || l->m_level == g_orig || !l->m_player1 || !l->m_player2) return;
    if (!g_flags22.said) {
        g_flags22.said = true;
        char b[160];
        snprintf(b, sizeof(b), "slice: the copy takes the level's 2.2 bytes: layer %d players %d %d (its own reset: %d, %d %d)",
                 (int)g_flags22.layer, (int)g_flags22.p1, (int)g_flags22.p2, (int)l->m_enable22Changes,
                 (int)l->m_player1->m_enable22Changes, (int)l->m_player2->m_enable22Changes);
        writeResult(b);
    }
    l->m_enable22Changes = g_flags22.layer;
    l->m_player1->m_enable22Changes = g_flags22.p1;
    l->m_player2->m_enable22Changes = g_flags22.p2;
}

inline float displayLength(PlayLayer* pl) {
    if (!pl) return 0.f;
    if (g_phase != Off && g_origLength > 1.f && g_orig && pl->m_level != g_orig) return g_origLength;
    return pl->m_levelLength;
}

inline void reset() {
    g_phase = Off;
    holdOrig(nullptr);
    g_flags22 = {};
    g_cut = slice::Cut{};
    g_raw.clear();
    g_keepX.clear();
    g_addBacks = 0;
    g_lastPartX = -1e18;
    g_carry.clear();
    g_carryPending = false;
    g_lightPending = false;
    g_clearRows.clear();
    g_refEnd = -1;
    g_refCleared = false;
    g_checkedWall = -1;
    g_ownWall = -1;
    g_giveUpCopyAt = -1;
    g_wallChecks = 0;
    g_swapInit = false;
    g_swapQueued = false;
    g_keptNow = 0;
    g_verifies = 0;
    g_levelUid.clear();
    g_levelExtra.clear();
    g_copyOrd.clear();
    g_copyIds.clear();
    g_placeholders = 0;
    g_dropOk = false;
    g_dropArmed = false;
    g_ghostMax.clear();
    g_ghostUpTo = 1e18;
    solver::g_dropMaxX = 0.f;
    solver::g_dropGroupRows.clear();
    g_dropStopped = false;
    g_origAfterLast = -1;
    g_dropLayer = nullptr;
    g_dropLastCount = 0;
    g_dropNext = 0;
    g_dropSet = g_dropBackwards = g_dropMismatch = 0;
    g_seedByUid.clear();
    g_seedHave.clear();
    g_origSeedAfterLast = 0;
    g_origSeedHave = false;
    g_varByUid.clear();
    g_varHave.clear();
    g_uidCheckPending = false;
    g_uidsHeld = false;
    g_verifyPlan.clear();
    g_levelRows.clear();
    g_levelDeath = -1;
    g_levelDeathX = 0.0;
    g_heldFlight = false;
    g_verifyRecord = false;
    g_clearPlan.clear();
    g_reflies = 0;
    g_firstParting = -1;
    g_refFlights = 0;
    g_heldType = -1;
    g_origCoins = 0;
    g_stageCuts.clear();
    g_stageGateOpen = false;
    g_stageRows.clear();
    g_stageClearT = -1;
    g_stageCutX = 0.0;
    g_stageWatch = false;
    g_stageSame = g_stageEdge = g_stageApart = 0;
    g_stage = -1;
    g_stageHandOffs = 0;
    g_stageBase.clear();
    g_stageExtraX.clear();
    g_stageRemoved.clear();
    g_stageSliced = false;
}

inline std::string levelString(GJGameLevel* level) {
    if (!level) return {};
    std::string s(level->m_levelString);
    const size_t b = s.find_first_not_of(" \t\r\n");
    const size_t e = s.find_last_not_of(" \t\r\n");
    s = (b == std::string::npos) ? std::string() : s.substr(b, e - b + 1);
    return gdcompat::rawLevelString(std::move(s));
}

inline std::vector<slice::LiveObj> liveObjects(GJBaseGameLayer* l) {
    std::vector<slice::LiveObj> out;
    if (!l || !l->m_objects) return out;
    out.reserve(l->m_objects->count());
    for (auto* o : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!o) continue;
        slice::LiveObj r;
        r.id = o->m_objectID;
        r.type = (int)o->m_objectType;
        r.uid = o->m_uniqueID;
        if (g_cfg.sliceCoveredHaz && o->m_objectType == GameObjectType::Hazard && o->m_objectRadius <= 0.f
            && !o->m_isNoTouch && !o->m_isDisabled) {
            const cocos2d::CCRect rc = o->getObjectRect();
            if (!o->m_shouldUseOuterOb) {
                r.hitBox = true;
                r.rx0 = rc.origin.x; r.ry0 = rc.origin.y;
                r.rx1 = rc.origin.x + rc.size.width; r.ry1 = rc.origin.y + rc.size.height;
            }
        }
        if (o->m_groupCount > 0 && o->m_groups)
            for (int i = 0; i < std::min((int)o->m_groupCount, 10); ++i)
                if ((*o->m_groups)[i] > 0) r.groups.push_back((int)(*o->m_groups)[i]);
        if (auto* e = geode::cast::typeinfo_cast<EffectGameObject*>(o)) {
            r.effect = true;
            r.target = e->m_targetGroupID;
            r.center = e->m_centerGroupID;
            r.tmodCenter = e->m_targetModCenterID;
            r.moveTarget = e->m_useMoveTarget;
            r.dynamic = e->m_isDynamicMode;
        }
        out.push_back(std::move(r));
    }
    return out;
}

inline std::vector<std::pair<int, int>> byUid(GJBaseGameLayer* l) {
    std::vector<std::pair<int, int>> out;
    if (!l || !l->m_objects) return out;
    out.reserve(l->m_objects->count());
    for (auto* o : CCArrayExt<GameObject*>(l->m_objects))
        if (o) out.emplace_back(o->m_uniqueID, o->m_objectID);
    std::sort(out.begin(), out.end());
    return out;
}

inline bool noteLevelUids(GJBaseGameLayer* l) {
    const std::vector<int> ids = slice::stringIds(g_raw);
    slice::OrdinalUids o = slice::ordinalUids(ids, byUid(l));
    g_levelUid = std::move(o.uid);
    g_levelExtra = std::move(o.extra);
    std::ofstream f(std::string(DATA_DIR) + "/slice_uids_level_lv" + std::to_string(g_cfg.levelId)
                    + ".tsv", std::ios::trunc);
    f << "ordinal\tid\tuid\tbehind\n";
    for (size_t k = 0; k < ids.size(); ++k) {
        f << k << '\t' << ids[k] << '\t' << g_levelUid[k] << '\t';
        for (size_t e = 0; e < g_levelExtra[k].size(); ++e) f << (e ? " " : "") << g_levelExtra[k][e];
        f << '\n';
    }
    if (g_cfg.sliceDrop) {
        long long tagOff = 0;
        if (l && l->m_objects)
            for (auto* ob : CCArrayExt<GameObject*>(l->m_objects))
                if (ob && sliceuid::companionOfUid(ob) != ob->m_uniqueID) ++tagOff;
        writeResult("slice: slicedrop - the level itself has " + std::to_string(tagOff) + " object(s) with a +0x34 other than their uid; "
                    "the counter after its last object is " + std::to_string(g_origAfterLast));
        g_varByUid.clear();
        g_varHave.clear();
        if (l && l->m_objects)
            for (auto* ob : CCArrayExt<GameObject*>(l->m_objects)) {
                if (!ob || ob->m_uniqueID < 0 || ob->m_uniqueID >= (1 << 24)) continue;
                if ((size_t)ob->m_uniqueID >= g_varByUid.size()) { g_varByUid.resize((size_t)ob->m_uniqueID + 1, 0); g_varHave.resize((size_t)ob->m_uniqueID + 1, 0); }
                g_varByUid[(size_t)ob->m_uniqueID] = ob->m_varianceIndex;
                g_varHave[(size_t)ob->m_uniqueID] = 1;
            }
    }
    if (o.matched != ids.size())
        writeResult("slice: uids - only " + std::to_string(o.matched) + " of the level's "
                    + std::to_string(ids.size()) + " string objects were found among its objects "
                      "in uid order");
    if (o.suspect)
        writeResult("slice: uids - a built coin is not any string object's own (it went behind another object): the manifest is not trusted");
    return o.matched == ids.size() && !o.suspect;
}

inline std::string copyString(size_t* kept) {
    size_t ph = 0;
    slice::g_placeholderGroups = g_cfg.sliceKeepGroups;
    std::string s = slice::build(g_cut, g_keepX, kept, g_cfg.sliceUids, &ph, &g_copyOrd);
    g_copyIds = slice::stringIds(s);
    g_placeholders = ph;
    g_dropArmed = g_dropOk && g_cut.removed > 0;
    g_dropLayer = nullptr;
    g_dropNext = 0;
    g_dropStopped = false;
    g_uidCheckPending = true;
    return s;
}

inline void checkCopyUids(GJBaseGameLayer* l) {
    g_uidCheckPending = false;
    const slice::OrdinalUids o = slice::ordinalUids(g_copyIds, byUid(l));
    size_t same = 0, differ = 0, behindDiffer = 0;
    long long firstBad = -1;
    std::ofstream f(std::string(DATA_DIR) + "/slice_uids_copy_lv" + std::to_string(g_cfg.levelId)
                    + ".tsv", std::ios::trunc);
    f << "index\tordinal\tid\tuid\tlevel_uid\tbehind\tlevel_behind\tok\n";
    for (size_t k = 0; k < g_copyIds.size() && k < g_copyOrd.size(); ++k) {
        const int ord = g_copyOrd[k];
        const bool known = ord >= 0 && (size_t)ord < g_levelUid.size();
        const int want = known ? g_levelUid[(size_t)ord] : -1;
        static const std::vector<int> kNone;
        const std::vector<int>& wantBehind = known ? g_levelExtra[(size_t)ord] : kNone;
        const bool last = k + 1 == g_copyIds.size();
        const bool uidOk = known && o.uid[k] == want;
        const bool behindOk = last || o.extra[k] == wantBehind;
        if (uidOk) ++same; else ++differ;
        if (!behindOk) ++behindDiffer;
        if ((!uidOk || !behindOk) && firstBad < 0) firstBad = (long long)k;
        f << k << '\t' << ord << '\t' << g_copyIds[k] << '\t' << o.uid[k] << '\t' << want << '\t';
        for (size_t e = 0; e < o.extra[k].size(); ++e) f << (e ? " " : "") << o.extra[k][e];
        f << '\t';
        for (size_t e = 0; e < wantBehind.size(); ++e) f << (e ? " " : "") << wantBehind[e];
        f << '\t' << ((uidOk && behindOk) ? 1 : 0) << '\n';
    }
    g_uidsHeld = differ == 0 && behindDiffer == 0 && o.matched == g_copyIds.size()
                 && g_copyIds.size() == g_copyOrd.size();
    char b[360];
    snprintf(b, sizeof(b), "slice: uids - the copy's %zu objects (%zu placeholders): %zu have the "
             "level's uid, %zu do not, %zu differ in what the game built behind them; %s",
             g_copyIds.size(), g_placeholders, same, differ, behindDiffer,
             g_uidsHeld ? "the copy numbers its objects as the level does"
                        : ("NOT the level's numbering (first at copy object "
                           + std::to_string(firstBad) + ") - not for fidelity").c_str());
    writeResult(b);
    if (g_dropArmed) {

        long long tagOff = 0;
        if (l && l->m_objects)
            for (auto* o : CCArrayExt<GameObject*>(l->m_objects))
                if (o && sliceuid::companionOfUid(o) != o->m_uniqueID) ++tagOff;
        writeResult("slice: slicedrop - " + std::to_string(tagOff) + " object(s) of the copy have a +0x34 other than their uid");

        long long varOff = 0, varSame = 0;
        std::string first;
        if (l && l->m_objects)
            for (auto* o2 : CCArrayExt<GameObject*>(l->m_objects)) {
                if (!o2 || o2->m_uniqueID < 0 || (size_t)o2->m_uniqueID >= g_varHave.size() || !g_varHave[(size_t)o2->m_uniqueID]) continue;
                if (o2->m_varianceIndex == g_varByUid[(size_t)o2->m_uniqueID]) { ++varSame; continue; }
                if (++varOff <= 5) first += " uid " + std::to_string(o2->m_uniqueID) + " (copy " + std::to_string(o2->m_varianceIndex) + ", level " + std::to_string(g_varByUid[(size_t)o2->m_uniqueID]) + ")";
            }
        writeResult("slice: slicedrop - " + std::to_string(varOff) + " object(s) of the copy have another variance index (+0x3f4) than the level's object of the same uid, "
                    + std::to_string(varSame) + " have the same" + (first.empty() ? std::string() : ("; first:" + first)));
        char d[300];
        snprintf(d, sizeof(d), "slice: slicedrop - the uid counter was set before %lld of the copy's objects (%lld would have had to go back, %lld "
                 "objects did not match the copy's string%s)", g_dropSet, g_dropBackwards, g_dropMismatch,
                 g_dropStopped ? "; the setting stopped there" : "");
        writeResult(d);
    }
}

inline bool inDropCopyBuild() {
    return g_dropArmed && (g_phase == Sliced || g_phase == RefFlight) && (g_stage < 0 || g_stage >= (int)g_stageCuts.size());
}

inline bool inLevelBuild() { return g_phase == Off || g_phase == Whole || g_phase == Verifying; }

inline bool seedChainOk() {
    size_t total = 0, good = 0;
    for (size_t u = 0; u + 1 < g_seedHave.size(); ++u) {
        if (!g_seedHave[u] || !g_seedHave[u + 1]) continue;
        ++total;
        if (sliceuid::seedStep(g_seedByUid[u]) == g_seedByUid[u + 1]) ++good;
    }
    return total >= 10 && good * 10 >= total * 9;
}

inline int dropBefore(GJBaseGameLayer* layer, int id, int* ctr, std::uint32_t* sd) {

    if (inLevelBuild()) {
        if (sd && *ctr >= 0 && *ctr < (1 << 24)) {
            if ((size_t)*ctr >= g_seedByUid.size()) { g_seedByUid.resize((size_t)*ctr + 1, 0); g_seedHave.resize((size_t)*ctr + 1, 0); }
            g_seedByUid[(size_t)*ctr] = *sd;
            g_seedHave[(size_t)*ctr] = 1;
        }
        return 0;
    }
    if (!g_dropOk || !inDropCopyBuild()) return 0;
    const int count = layer && layer->m_objects ? (int)layer->m_objects->count() : 0;
    if ((const void*)layer != g_dropLayer || count < g_dropLastCount) {
        g_dropNext = 0;
        g_dropStopped = false;
    }
    g_dropLayer = layer;
    g_dropLastCount = count;
    if (g_dropStopped) return 0;
    const size_t k = g_dropNext++;
    if (k >= g_copyIds.size() || k >= g_copyOrd.size() || g_copyIds[k] != id) {
        ++g_dropMismatch;
        g_dropStopped = true;
        return 0;
    }
    const int ord = g_copyOrd[k];
    const int uid = (ord >= 0 && (size_t)ord < g_levelUid.size()) ? g_levelUid[(size_t)ord] : -1;
    if (uid >= 0) {
        if (uid >= *ctr) {
            *ctr = uid;
            ++g_dropSet;
            if (sd && g_cfg.sliceDropSeed && (size_t)uid < g_seedHave.size() && g_seedHave[(size_t)uid]) *sd = g_seedByUid[(size_t)uid];
        } else {
            ++g_dropBackwards;
        }
    }
    return k + 1 == g_copyIds.size() ? 2 : 1;
}

inline void dropAfter(int* ctr, std::uint32_t* sd, int mode) {
    if (mode == 2) {
        if (g_origAfterLast >= 0 && g_origAfterLast >= *ctr) *ctr = g_origAfterLast;
        if (sd && g_cfg.sliceDropSeed && g_origSeedHave) *sd = g_origSeedAfterLast;
    } else if (inLevelBuild()) {
        g_origAfterLast = *ctr;
        if (sd) { g_origSeedAfterLast = *sd; g_origSeedHave = true; }
    }
}

inline GJGameLevel* makeCopy(const std::string& raw) {
    auto* c = GJGameLevel::create();
    if (g_dropArmed) {
        GhostSet gs;
        const bool whole = g_ghostUpTo >= 1e17;
        std::vector<int> ordOfBody(g_cut.body.size(), -1);
        { int ord = -1; for (size_t i = 0; i < g_cut.body.size(); ++i) if (!g_cut.body[i].empty()) ordOfBody[i] = ++ord; }
        for (const auto& so : g_cut.objs) {
            if ((size_t)so.idx >= g_cut.remove.size() || !g_cut.remove[(size_t)so.idx] || so.x > g_ghostUpTo) continue;
            bool back = false;
            for (const auto& w : g_keepX) if (so.x >= w.first && so.x <= w.second) { back = true; break; }
            if (back) continue;
            gs.maxX = std::max(gs.maxX, (float)so.x);
            if (so.groups.empty()) continue;
            const int ord = ordOfBody[(size_t)so.idx];
            const int uid = (whole && ord >= 0 && (size_t)ord < g_levelUid.size() && g_levelUid[(size_t)ord] >= 0)
                                ? g_levelUid[(size_t)ord] : (1 << 28) + std::max(ord, 0);
            std::string row;
            for (size_t k = 0; k < so.groups.size() && k < 10; ++k) row += (k ? " " : "") + std::to_string(so.groups[k]);
            gs.rows.emplace_back(uid, std::move(row));
        }
        g_ghostMax[c] = std::move(gs);
    }
    g_ghostUpTo = 1e18;
    c->m_levelName = g_orig->m_levelName;
    c->m_levelID = g_orig->m_levelID.value();
    c->m_levelType = GJLevelType::Editor;
    c->m_audioTrack = g_orig->m_audioTrack;
    c->m_songID = g_orig->m_songID;
    c->m_songIDs = g_orig->m_songIDs;
    c->m_sfxIDs = g_orig->m_sfxIDs;
    c->m_gameVersion = g_orig->m_gameVersion;
    c->m_levelVersion = g_orig->m_levelVersion;
    c->m_twoPlayerMode = g_orig->m_twoPlayerMode;

    c->m_levelString = gdcompat::compressLevelString(raw);
    return c;
}

inline bool buildsAsLevel(GJGameLevel* level) {
    return g_cfg.coinRoute && g_phase != Off && g_orig && level && level != g_orig;
}

inline void forgetLayer() {
    speedgate::reset();
    orbtrace::reset();
    padtrace::reset();
    touchseed::reset();
    touchfire::reset();
    effectfire::reset();
    portalseed::reset();
    padseed::reset();
    ringseed::reset();
    grouptrace::reset();
    areaenv::clear();
    cpflight::reset();
    secsolve::reset();
    hitbox::clearHidden();
    g_ckpt = nullptr; g_ckptTick = -1; g_headHeld = 0;
    solver::g_levelMaxX = 0;
    solver::g_prevTickX = -1e9f;
    solver::g_pois.clear(); solver::g_poisBuilt = false;
    solver::g_coins.clear();
    solver::g_coinPickupTick.clear();
    solver::g_coinGdTick.clear();
    solver::g_coinGdUnmatched = 0;
    solver::g_coinMissFired = false;
    solver::g_coinMissIdx = -1;
    solver::g_endTriggers = 0;
    solver::g_endTriggerFiredTick = -1;
    solver::g_hasRotGameplay = false;
    solver::g_itemCounts.clear();
    solver::g_coinGates.clear();
    solver::g_coinNoMiss.clear();
}

inline constexpr std::chrono::seconds kSwapWait{20};

inline const char* sceneBusy() {
    auto* dir = cocos2d::CCDirector::sharedDirector();
    auto* running = dir->getRunningScene();
    if (!running) return "no running scene";
    if (geode::cast::typeinfo_cast<cocos2d::CCTransitionScene*>(running)) return "a transition runs";
    if (dir->getNextScene()) return "a scene change is queued";
    auto* pl = PlayLayer::get();
    if (!pl || pl->getParent() != running) return "the level is not on screen yet";
    return nullptr;
}

inline void swapWhenClear(geode::Ref<GJGameLevel> keep, int frames, std::string waitedFor = {},
                          std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now()) {
    geode::Loader::get()->queueInMainThread([keep, frames, waitedFor, since] {
        if (!g_started || g_sessionOver) return;
        const char* busy = sceneBusy();
        if (frames == 0) phase::begin("waiting for the scene");
        std::string seen = waitedFor;
        if (busy && seen.find(busy) == std::string::npos) seen += std::string(seen.empty() ? "" : ", ") + busy;
        if (busy && std::chrono::steady_clock::now() - since < kSwapWait) {
            swapWhenClear(keep, frames + 1, seen, since);
            return;
        }
        writeResult(busy ? "slice: the scene was still changing after " + std::to_string(frames)
                               + " frames (" + busy + ") - swapping anyway"
                         : "slice: swapping the level in (waited " + std::to_string(frames)
                               + " frame(s) for the scene to settle"
                               + (seen.empty() ? "" : ": " + seen) + ")");
        takeFlags22(PlayLayer::get());
        g_forceCleanStart = true;
        g_swapInit = true;
        phase::begin("cutting / swapping the level in (slice)");
        switchoverlay::show("Switching level");   if (auto* oldLayer = PlayLayer::get()) oldLayer->pauseSchedulerAndActions();
        cocos2d::CCDirector::sharedDirector()->replaceScene(PlayLayer::scene(keep.data(), false));
        phase::end();
    });
}

inline void endWhenClear(std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now()) {
    geode::Loader::get()->queueInMainThread([since] {
        if (!g_started || g_sessionOver) return;
        if (sceneBusy() && std::chrono::steady_clock::now() - since < kSwapWait) {
            endWhenClear(since);
            return;
        }
        endSession("slice_count");
    });
}

inline void swapTo(GJGameLevel* level, size_t objects) {
    g_swapQueued = true;
    forgetLayer();
    solver::g_dropMaxX = 0.f;
    solver::g_dropGroupRows.clear();
    if (level != g_orig) {
        const auto gm = g_ghostMax.find(level);
        if (gm != g_ghostMax.end()) { solver::g_dropMaxX = gm->second.maxX; solver::g_dropGroupRows = std::move(gm->second.rows); }
    }
    g_ghostMax.clear();
    g_paused = true;
    g_keptNow = objects;
    swapWhenClear(geode::Ref<GJGameLevel>(level), 0);
}

inline std::string whyLine(const slice::Cut& c) {
    std::string s;
    for (const auto& [k, v] : c.why) s += " " + k + "=" + std::to_string(v);
    return s;
}

inline bool objectX(std::string_view o, double* x) {
    size_t pos = 0;
    while (pos < o.size()) {
        const size_t c1 = o.find(',', pos);
        if (c1 == std::string_view::npos) return false;
        const size_t c2 = o.find(',', c1 + 1);
        if (o.substr(pos, c1 - pos) == "2") {
            const std::string v(o.substr(c1 + 1, (c2 == std::string_view::npos ? o.size() : c2) - c1 - 1));
            char* end = nullptr;
            *x = std::strtod(v.c_str(), &end);
            return end != v.c_str();
        }
        if (c2 == std::string_view::npos) return false;
        pos = c2 + 1;
    }
    return false;
}

inline double stringMaxX(const std::string& raw) {
    double best = 0.0;
    size_t pos = raw.find(';');
    if (pos == std::string::npos) return 0.0;
    for (++pos; pos < raw.size();) {
        size_t e = raw.find(';', pos);
        if (e == std::string::npos) e = raw.size();
        double x;
        if (e > pos && objectX(std::string_view(raw.data() + pos, e - pos), &x)) best = std::max(best, x);
        pos = e + 1;
    }
    return best;
}

inline std::string_view objectKey(std::string_view o, std::string_view key) {
    size_t pos = 0;
    while (pos < o.size()) {
        const size_t c1 = o.find(',', pos);
        if (c1 == std::string_view::npos) return {};
        const size_t c2 = o.find(',', c1 + 1);
        if (o.substr(pos, c1 - pos) == key) return o.substr(c1 + 1, (c2 == std::string_view::npos ? o.size() : c2) - c1 - 1);
        if (c2 == std::string_view::npos) return {};
        pos = c2 + 1;
    }
    return {};
}

inline std::vector<int> objectGroups(std::string_view o) {
    std::vector<int> g;
    const std::string_view v = objectKey(o, "57");
    for (size_t pos = 0; pos < v.size();) {
        size_t e = v.find('.', pos);
        if (e == std::string_view::npos) e = v.size();
        if (e > pos) g.push_back(std::atoi(std::string(v.substr(pos, e - pos)).c_str()));
        pos = e + 1;
    }
    return g;
}

inline std::string cutPrefix(const std::string& raw, double cutX, size_t* kept, size_t* dropped) {
    *kept = *dropped = 0;
    const size_t h = raw.find(';');
    if (h == std::string::npos) return raw;
    std::string out = raw.substr(0, h + 1);
    double maxKept = 0.0;
    std::unordered_set<int> animGroups;
    for (size_t pos = h + 1; pos < raw.size();) {
        size_t e = raw.find(';', pos);
        if (e == std::string::npos) e = raw.size();
        const std::string_view o(raw.data() + pos, e - pos);
        pos = e + 1;
        if (o.empty() || o.rfind("1,3033,", 0) != 0) continue;
        double x = 0.0;
        if (objectX(o, &x) && x > cutX) continue;
        const std::string_view a = objectKey(o, "76");
        if (!a.empty()) animGroups.insert(std::atoi(std::string(a).c_str()));
    }
    std::unordered_set<int> animIds;
    if (!animGroups.empty())
        for (size_t pos = h + 1; pos < raw.size();) {
            size_t e = raw.find(';', pos);
            if (e == std::string::npos) e = raw.size();
            const std::string_view o(raw.data() + pos, e - pos);
            pos = e + 1;
            if (o.rfind("1,3032,", 0) != 0) continue;
            for (const int g : objectGroups(o)) if (animGroups.count(g)) {
                const std::string_view a = objectKey(o, "373");
                if (!a.empty()) animIds.insert(std::atoi(std::string(a).c_str()));
                break;
            }
        }
    double farMin = 1e300, farMax = -1e300;
    if (!animIds.empty())
        for (size_t pos = h + 1; pos < raw.size();) {
            size_t e = raw.find(';', pos);
            if (e == std::string::npos) e = raw.size();
            const std::string_view o(raw.data() + pos, e - pos);
            pos = e + 1;
            double x = 0.0;
            if (o.rfind("1,3032,", 0) != 0 || !objectX(o, &x) || x <= cutX) continue;
            const std::string_view a = objectKey(o, "373");
            if (a.empty() || !animIds.count(std::atoi(std::string(a).c_str()))) continue;
            farMin = std::min(farMin, x);
            farMax = std::max(farMax, x);
        }

    const double farShift = farMax >= farMin ? std::ceil(farMax - (cutX - 1.0)) : 0.0;
    size_t keptPoints = 0;
    for (size_t pos = h + 1; pos < raw.size();) {
        size_t e = raw.find(';', pos);
        if (e == std::string::npos) e = raw.size();
        const std::string_view o(raw.data() + pos, e - pos);
        pos = e + 1;
        if (o.empty()) continue;
        double x = 0.0;
        const bool has = objectX(o, &x);
        if (has && x > cutX) {
            bool point = false;
            if (!animIds.empty() && o.rfind("1,3032,", 0) == 0) {
                const std::string_view a = objectKey(o, "373");
                point = !a.empty() && animIds.count(std::atoi(std::string(a).c_str())) > 0;
            }
            if (!point) { ++*dropped; continue; }

            std::string moved;
            for (size_t q = 0; q < o.size();) {
                const size_t c1 = o.find(',', q);
                if (c1 == std::string_view::npos) { moved.append(o.substr(q)); break; }
                const size_t c2 = o.find(',', c1 + 1);
                const std::string_view k = o.substr(q, c1 - q);
                const std::string_view v = o.substr(c1 + 1, (c2 == std::string_view::npos ? o.size() : c2) - c1 - 1);
                moved.append(k);
                moved += ',';
                if (k == "2") { char b[64]; snprintf(b, sizeof(b), "%.17g", (double)(float)std::strtod(std::string(v).c_str(), nullptr) - farShift); moved += b; }
                else moved.append(v);
                if (c2 == std::string_view::npos) break;
                moved += ',';
                q = c2 + 1;
            }
            out += moved;
            out += ';';
            ++*kept;
            ++keptPoints;
            if (const double nx = (double)(float)x - farShift; nx > maxKept) maxKept = nx;
            continue;
        }
        out.append(o);
        out += ';';
        ++*kept;
        if (has) maxKept = std::max(maxKept, x);
    }
    if (keptPoints) log::info("stage cut at x={}: {} keyframe point(s) past the cut kept for {} animation group(s) ({} animation(s))", cutX, keptPoints, animGroups.size(), animIds.size());
    if (*dropped > 0 && maxKept < cutX) {
        char m[96];
        snprintf(m, sizeof(m), "1,503,2,%g,3,15;", cutX);
        out += m;
    }
    return out;
}

inline std::vector<double> parseStageCuts(const std::string& s) {
    std::vector<double> v;
    for (size_t pos = 0; pos < s.size();) {
        size_t e = s.find_first_of(",; ", pos);
        if (e == std::string::npos) e = s.size();
        if (e > pos) {
            char* end = nullptr;
            const std::string t = s.substr(pos, e - pos);
            const double x = std::strtod(t.c_str(), &end);
            if (end != t.c_str() && x > 0.0) v.push_back(x);
        }
        pos = e + 1;
    }
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

struct StageReader {
    double lo, hi;
    std::string why;
};

inline std::vector<StageReader> stageReaders(const std::string& base) {
    std::vector<StageReader> rows;
    struct Reader { double x; int id, target; std::vector<int> reads; };
    std::unordered_map<int, std::pair<double, double>> span;
    std::vector<Reader> readers;
    const size_t h = base.find(';');
    if (h == std::string::npos) return rows;
    for (size_t pos = h + 1; pos < base.size();) {
        size_t e = base.find(';', pos);
        if (e == std::string::npos) e = base.size();
        const std::string_view o(base.data() + pos, e - pos);
        pos = e + 1;
        if (o.empty()) continue;
        const int id = (int)slice::numOr(slice::kvGet(o, "1"), 0);
        const double x = slice::numOr(slice::kvGet(o, "2"), 0);
        for (const char* key : {"57", "274"})
            for (const int g : slice::intList(slice::kvGet(o, key))) {
                auto it = span.find(g);
                if (it == span.end()) span[g] = {x, x};
                else { it->second.first = std::min(it->second.first, x); it->second.second = std::max(it->second.second, x); }
            }
        if (id == 2899 || id == 2900) {
            rows.push_back({x - 400.0, x + 400.0, "rotate-gameplay/options trigger " + std::to_string(id)
                                                    + " at x=" + std::to_string((long long)x)});
            continue;
        }
        const bool area = id >= 3006 && id <= 3010;
        if (!(id == 901 || id == 1346 || id == 1347 || id == 2067 || id == 1814 || area)) continue;
        const int t = (int)slice::numOr(slice::kvGet(o, "51"), 0);
        if (t <= 0) continue;
        Reader r{x, id, t, {}};
        const int c = (int)slice::numOr(slice::kvGet(o, "71"), 0);
        const int tm = (int)slice::numOr(slice::kvGet(o, "395"), 0);
        if (c > 0) r.reads.push_back(c);
        if (tm > 0) r.reads.push_back(tm);
        if (area || slice::numOr(slice::kvGet(o, "100"), 0) == 1 || slice::numOr(slice::kvGet(o, "397"), 0) == 1)
            r.reads.push_back(t);
        if (!r.reads.empty()) readers.push_back(std::move(r));
    }

    for (const StageRemoved& rm : g_stageRemoved)
        for (const std::string* key : {&rm.g57, &rm.g274})
            for (const int g : slice::intList(*key)) {
                auto it = span.find(g);
                if (it == span.end()) span[g] = {rm.x, rm.x};
                else { it->second.first = std::min(it->second.first, rm.x); it->second.second = std::max(it->second.second, rm.x); }
            }
    for (const Reader& r : readers) {
        double gpLo = 1e18, gpHi = -1e18;
        for (const int g : r.reads) {
            const auto it = span.find(g);
            if (it == span.end()) continue;
            gpLo = std::min(gpLo, it->second.first);
            gpHi = std::max(gpHi, it->second.second);
        }
        if (gpHi < gpLo) continue;
        double lo = gpLo;
        const auto tg = span.find(r.target);
        if (tg != span.end()) lo = std::min(lo, tg->second.first);
        lo = std::max(lo, r.x);
        if (gpHi > lo)
            rows.push_back({lo, gpHi, "trigger " + std::to_string(r.id) + " at x=" + std::to_string((long long)r.x)
                                          + " on group " + std::to_string(r.target) + " reads group "
                                          + std::to_string(r.reads.front())});
    }
    return rows;
}

inline bool checkStageCuts(const std::string& base) {
    if (g_cfg.stageCutCheck <= 0) return true;
    const std::vector<StageReader> rows = stageReaders(base);
    constexpr double kMargin = 120.0;
    std::vector<std::pair<double, double>> bad;
    {
        std::vector<std::pair<double, double>> v;
        for (const auto& r : rows) v.push_back({r.lo - kMargin, r.hi + kMargin});
        std::sort(v.begin(), v.end());
        for (const auto& p : v) {
            if (!bad.empty() && p.first <= bad.back().second) bad.back().second = std::max(bad.back().second, p.second);
            else bad.push_back(p);
        }
    }
    const double maxX = stringMaxX(base);
    std::vector<double> out;
    char b[420];
    for (const double c : g_stageCuts) {
        const auto in = std::find_if(bad.begin(), bad.end(), [&](const auto& p) { return c >= p.first && c < p.second; });
        if (in == bad.end()) { out.push_back(c); continue; }
        std::string list;
        int n = 0;
        for (const auto& r : rows)
            if (c >= r.lo - kMargin && c < r.hi + kMargin && n++ < 3) list += (list.empty() ? "" : "; ") + r.why;
        double best = -1.0;
        for (const double cand : {in->first - 1.0, in->second})
            if (cand > 0.0 && cand < maxX && (out.empty() || cand > out.back()) && std::fabs(cand - c) <= g_cfg.stageCutWindow
                && (best < 0.0 || std::fabs(cand - c) < std::fabs(best - c)))
                best = cand;
        if (g_cfg.stageCutCheck == 1) {
            snprintf(b, sizeof(b), "stage: cut x=%.0f splits what a kept trigger reads (unsafe x %.0f..%.0f): %s - kept "
                     "as asked (stagecutcheck=1)", c, in->first, in->second, list.c_str());
            out.push_back(c);
        } else if (best > 0.0) {
            snprintf(b, sizeof(b), "stage: cut x=%.0f splits what a kept trigger reads (unsafe x %.0f..%.0f): %s - "
                     "moved to x=%.0f", c, in->first, in->second, list.c_str(), best);
            out.push_back(best);
        } else {
            snprintf(b, sizeof(b), "stage: cut x=%.0f splits what a kept trigger reads (unsafe x %.0f..%.0f): %s - "
                     "no safe x within %d px, the cut is dropped", c, in->first, in->second, list.c_str(), g_cfg.stageCutWindow);
        }
        writeResult(b);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    g_stageCuts = out;
    if (out.empty()) writeResult("stage: no cut is left - solving as the slice would");
    return !out.empty();
}

inline double sessionSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - g_t0).count();
}

inline GJGameLevel* makeStageCopy(int idx, size_t* keptOut) {
    size_t kept = 0, dropped = 0;
    const std::string s = cutPrefix(g_stageBase, g_stageCuts[(size_t)idx], &kept, &dropped);
    g_ghostUpTo = g_stageCuts[(size_t)idx];
    {
        std::ofstream f(std::string(DATA_DIR) + "/stage_lv" + std::to_string(g_cfg.levelId) + "_"
                            + std::to_string(idx) + ".lvl", std::ios::binary | std::ios::trunc);
        f << s;
    }
    char b[240];
    snprintf(b, sizeof(b), "stage: piece %d of %zu - the level cut at x=%.0f (%zu objects kept, %zu "
             "dropped); %.1f s into the session", idx + 1, g_stageCuts.size() + 1,
             g_stageCuts[(size_t)idx], kept, dropped, sessionSeconds());
    writeResult(b);
    *keptOut = kept;

    return makeCopy(s);
}

inline bool objectNumber(std::string_view o, const char* key, double* v) {
    const std::string k(key);
    size_t pos = 0;
    while (pos < o.size()) {
        const size_t c1 = o.find(',', pos);
        if (c1 == std::string_view::npos) return false;
        const size_t c2 = o.find(',', c1 + 1);
        if (o.substr(pos, c1 - pos) == k) {
            const std::string t(o.substr(c1 + 1, (c2 == std::string_view::npos ? o.size() : c2) - c1 - 1));
            char* end = nullptr;
            *v = std::strtod(t.c_str(), &end);
            return end != t.c_str();
        }
        if (c2 == std::string_view::npos) return false;
        pos = c2 + 1;
    }
    return false;
}

inline double stageObjectWeight(int metric, int id) {
    if (metric == 0) return id == slice::kPlaceholderId ? 0.0 : 1.0;
    return 0.0;
}

inline bool stageCutsWanted() { return !g_cfg.stageCuts.empty() || g_cfg.stageAuto >= 2 || g_cfg.stageAutoObjs > 0 || g_stageGateOpen; }

inline std::vector<double> autoStageCuts(const std::string& base, double maxX) {
    std::vector<double> cuts;
    const int metric = g_cfg.stageAutoMetric;
    std::vector<std::pair<double, double>> pts;
    double total = 0.0;
    const size_t h = base.find(';');
    if (h == std::string::npos) return cuts;
    for (size_t pos = h + 1; pos < base.size();) {
        size_t e = base.find(';', pos);
        if (e == std::string::npos) e = base.size();
        const std::string_view o(base.data() + pos, e - pos);
        pos = e + 1;
        double x = 0.0, id = 0.0;
        if (o.empty() || !objectX(o, &x)) continue;
        objectNumber(o, "1", &id);
        const double w = stageObjectWeight(metric, (int)id);
        if (w > 0.0) { pts.push_back({x, w}); total += w; }
    }

    if (metric == 0)
        for (const double ex : g_stageExtraX) { pts.push_back({ex, 1.0}); total += 1.0; }
    std::sort(pts.begin(), pts.end());
    int n = g_cfg.stageAuto;
    if (n < 2 && g_stageGateOpen) n = 4;
    if (g_cfg.stageAutoObjs > 0 && metric == 0 && total > 0.0) n = (int)std::ceil(total / (double)g_cfg.stageAutoObjs);
    if (n < 2) return cuts;
    char b[300];
    snprintf(b, sizeof(b), "stage: auto cuts from the level's own data (cfg stageauto=%d stageautoobjs=%d stageautometric=%d): "
             "%d pieces, weight %.0f over x up to %.0f - no x or wall given", g_cfg.stageAuto, g_cfg.stageAutoObjs, metric, n, total, maxX);
    writeResult(b);
    for (int j = 1; j < n; ++j) {
        double x = 0.0, run = 0.0;
        if (metric == 1) x = maxX * (double)j / (double)n;
        else {
            const double want = total * (double)j / (double)n;
            for (const auto& p : pts) { run += p.second; x = p.first; if (run >= want) break; }
        }
        if (!cuts.empty() && x <= cuts.back()) continue;
        cuts.push_back(x);
        snprintf(b, sizeof(b), "stage: auto cut %d of %d at x=%.0f (weight up to it %.0f of %.0f, %.1f%%)", j, n - 1, x,
                 run, total, total > 0.0 ? 100.0 * run / total : 0.0);
        writeResult(b);
    }
    return cuts;
}

inline bool setStageCuts(double maxX, const std::string& base) {
    std::vector<double> cuts;
    const std::vector<double> wanted = g_cfg.stageCuts.empty() ? autoStageCuts(base, maxX) : parseStageCuts(g_cfg.stageCuts);
    for (const double c : wanted)
        if (c < maxX) cuts.push_back(c);
    if (cuts.empty()) {
        writeResult("stage: not used - cfg stagecuts=" + g_cfg.stageCuts + " has no cut short of the "
                    "level's last object (x=" + std::to_string((long long)maxX) + ")");
        return false;
    }
    g_stageCuts = cuts;
    return true;
}

inline bool startStages(std::string base, bool sliced) {
    if (!checkStageCuts(base)) return false;
    g_stageBase = std::move(base);
    g_stageSliced = sliced;
    g_stage = 0;
    g_stageHandOffs = 0;
    if (sliced) g_uidCheckPending = false;
    std::string list;
    for (const double c : g_stageCuts) list += (list.empty() ? "" : ",") + std::to_string((long long)c);
    writeResult("stage: " + std::to_string(g_stageCuts.size() + 1) + " pieces, cut at x=" + list
                + (sliced ? " and the slice's copy" : " and the level itself")
                + " (last object x=" + std::to_string((long long)stringMaxX(g_raw)) + ")");
    size_t kept = 0;
    GJGameLevel* copy = makeStageCopy(0, &kept);
    g_phase = Sliced;
    g_hudPhase = "solving the first piece";
    swapTo(copy, kept);
    return true;
}

inline bool beginStagesRaw(GJBaseGameLayer* l) {
    auto* pl = PlayLayer::get();
    if (!pl || pl != l || !pl->m_level) return false;
    g_t0 = std::chrono::steady_clock::now();
    std::string raw = levelString(pl->m_level);
    if (raw.empty()) {
        writeResult("stage: not used - the level string could not be read");
        return false;
    }
    g_raw = std::move(raw);
    if (!setStageCuts(stringMaxX(g_raw), g_raw)) {
        g_raw.clear();
        return false;
    }
    holdOrig(pl->m_level);
    return startStages(g_raw, false);
}

inline long long partingTick(const std::vector<AnchorRow>& a, const std::vector<AnchorRow>& b,
                             long long until, const char** field);

constexpr long long kStageEdgeTicks = 150;

inline void stageCompare(long long end, bool cleared) {
    if (!g_stageWatch) return;
    g_stageWatch = false;
    const long long until = std::min(end, g_stageClearT);
    const char* field = "";
    const long long pt = partingTick(g_stageRows, anchors::g_live, until, &field);
    const int prev = g_stage;
    char b[400];
    if (pt < 0) {
        if (!cleared && end < g_stageClearT) {

            const bool edge = g_stageClearT - end <= kStageEdgeTicks;
            if (edge) ++g_stageEdge; else ++g_stageApart;
            snprintf(b, sizeof(b), "stage: hand-off %d at x=%.0f - %s: the next piece's first flight matches the clearing "
                     "flight to t=%lld, then died at t=%lld, %lld ticks before the clear (t=%lld): what the longer piece has that the "
                     "shorter did not kills there (or the plan is not the one that cleared)",
                     prev, g_stageCutX, edge ? "parted at the edge of the piece" : "DISAGREE", until, end,
                     g_stageClearT - end, g_stageClearT);
        } else {
            ++g_stageSame;
            snprintf(b, sizeof(b), "stage: hand-off %d at x=%.0f - consistent: the next piece's first flight matches the "
                     "clearing flight on every tick to t=%lld", prev, g_stageCutX, until);
        }
    } else {
        const double px = (size_t)pt < g_stageRows.size() ? g_stageRows[(size_t)pt].x : 0.0;
        const long long before = g_stageClearT - pt;
        if (before <= kStageEdgeTicks) ++g_stageEdge; else ++g_stageApart;
        snprintf(b, sizeof(b), "stage: hand-off %d at x=%.0f - %s: the next piece's first flight parts from the clearing "
                 "flight at t=%lld x=%.1f (%s), %lld ticks before the clear (t=%lld)", prev, g_stageCutX,
                 before <= kStageEdgeTicks ? "parted at the edge of the piece" : "DISAGREE", pt, px, field, before,
                 g_stageClearT);
    }
    writeResult(b);
}

inline bool onStageCleared(const std::vector<InputCmd>& plan, long long tick) {
    const int done = g_stage;
    stageCompare(tick, true);
    g_stageRows = anchors::g_live;
    g_stageClearT = tick;
    g_stageCutX = g_stageCuts[(size_t)done];
    g_stageWatch = true;
    ++g_stage;
    ++g_stageHandOffs;
    g_carry = plan;
    if (g_cfg.stageBreak > 0 && g_carry.size() > (size_t)g_cfg.stageBreak) {
        char kb[160];
        snprintf(kb, sizeof(kb), "stage: cfg stagebreak - the plan handed on keeps its first %d of %zu inputs",
                 g_cfg.stageBreak, g_carry.size());
        writeResult(kb);
        g_carry.resize((size_t)g_cfg.stageBreak);
    }
    g_carryPending = true;
    const bool last = g_stage >= (int)g_stageCuts.size();
    char b[300];
    snprintf(b, sizeof(b), "stage: piece %d (cut x=%.0f) cleared at t=%lld after %d rounds, %.1f s "
             "into the session - handing its plan (%zu inputs) to %s", done + 1,
             g_stageCuts[(size_t)done], tick, dpsolve::g_iter, sessionSeconds(), plan.size(),
             last ? "the level itself" : "the next piece");
    writeResult(b);
    if (last && g_stageSliced) {

        g_phase = Sliced;
        g_hudPhase = "solving on the slice's copy";
        size_t kept = 0;
        const std::string s = copyString(&kept);
        swapTo(makeCopy(s), kept + g_placeholders);
    } else if (last) {
        g_phase = Whole;
        g_hudPhase = "solving on the level itself";
        swapTo(g_orig, g_cut.objects);
    } else {
        g_phase = Sliced;
        g_hudPhase = "solving the next piece";
        size_t kept = 0;
        GJGameLevel* copy = makeStageCopy(g_stage, &kept);
        swapTo(copy, kept);
    }
    return true;
}

inline bool maybeSliceOnly(GJBaseGameLayer* l) {

    if (g_phase != Off) {
        if (g_uidCheckPending && (g_phase == Sliced || g_phase == RefFlight) && l == PlayLayer::get())
            checkCopyUids(l);
        return false;
    }
    if (!g_cfg.slice || !g_cfg.dpSolve) return false;
    auto* pl = PlayLayer::get();
    if (!pl || pl != l || !pl->m_level) return false;
    g_t0 = std::chrono::steady_clock::now();
    std::string raw = levelString(pl->m_level);
    if (raw.empty()) {
        writeResult("slice: not used - the level string could not be read");
        return false;
    }
    g_raw = std::move(raw);
    const std::vector<slice::LiveObj> live = liveObjects(l);

    const bool dropTriggers = g_cfg.sliceTriggers && !g_cfg.coinRoute;

    g_dropOk = false;
    if (g_cfg.sliceDrop) {
        std::string why;
        int* ctr = sliceuid::counter();
        int maxUid = -1;
        for (auto* o : CCArrayExt<GameObject*>(l->m_objects))
            if (o && o->m_uniqueID > maxUid) maxUid = o->m_uniqueID;
        if (!g_cfg.sliceUids) why = "cfg sliceuids=0";
        else if (!ctr) why = "this game's uid counter is not known (Android, or an executable the mod was not built for)";
        else if (g_origAfterLast < 0) why = "the counter after the level's last object was not seen (the level was built before the session began)";
        else if (g_cfg.sliceDropSeed && (!sliceuid::seed() || !g_origSeedHave || !seedChainOk())) why ="the seed commonSetup draws object numbers from was not seen to advance as an LCG (mod/slice_uid.hpp), so it cannot be held";
        else if (!sliceuid::plausible(*ctr, maxUid)) why ="the global at the counter's address (" + std::to_string(*ctr) + ") is not a counter past the highest uid (" + std::to_string(maxUid) + ")";
        if (!why.empty()) writeResult("slice: cfg slicedrop is off here - " + why + "; the copy keeps its placeholders");
        else g_dropOk = true;
    }
    g_cut = slice::cut(g_raw, live, slice::Options{!g_cfg.sliceNoPosition, g_cfg.sliceNoTouch,
                                                   dropTriggers, g_cfg.sliceAliasGroups, g_cfg.sliceCoveredHaz, g_dropOk, g_cfg.sliceDropMode, g_cfg.sliceDropProtect});
    if (g_cfg.sliceCoveredHaz) slice::dropCoveredHazards(g_cut, live);
    if (g_cfg.sliceNoPosition)
        writeResult("slice: cfg slicenoposition - decorations read as positions are dropped too "
                    "(a cut that is wrong on purpose)");
    if (!g_cut.ok) {
        writeResult("slice: not used - " + g_cut.refused);
        g_cut = slice::Cut{};
        g_raw.clear();
        return false;
    }
    char b[320];
    snprintf(b, sizeof(b), "slice: %zu objects, %zu the run cannot depend on (threshold %d); "
             "%zu positional / %zu relevant groups;", g_cut.objects, g_cut.dropped, sliceMin(),
             g_cut.positionalGroups, g_cut.relevantGroups);
    writeResult(b + whyLine(g_cut));

    if (g_cfg.dpSolve && !g_cfg.sliceCount && g_cfg.stageAutoGate > 0 && g_cfg.stageCuts.empty() && g_cfg.stageAuto < 2 && g_cfg.stageAutoObjs <= 0) {
        const long long keep = (long long)g_cut.objects - (long long)g_cut.dropped;
        g_stageGateOpen = keep >= (long long)g_cfg.stageAutoGate;
        writeResult(std::string("stage: gate ") + (g_stageGateOpen ? "open" : "closed") + " - the slice keeps " + std::to_string(keep) + " objects, cfg stageautogate="
                    + std::to_string(g_cfg.stageAutoGate) + (g_stageGateOpen ? ": stageauto=4 is in force (the cuts come from the level's own data)" : ": solved as before, no stages"));
    }

    if (g_cfg.sliceCount) {
        writeResult("slice: count only (cfg slicecount) - nothing is solved");
        g_cut = slice::Cut{};
        g_raw.clear();
        g_paused = true;
        endWhenClear();
        return true;
    }
    if ((long long)g_cut.dropped < (long long)sliceMin()) {
        writeResult("slice: not used - below the threshold; solving on the level itself");
        g_cut = slice::Cut{};
        g_raw.clear();
        return false;
    }

    g_origCoins = std::count_if(live.begin(), live.end(), [](const slice::LiveObj& o) {
        return o.id == 142 || o.id == 1329;
    });
    holdOrig(pl->m_level);
    const bool uidsWhole = noteLevelUids(l);

    if (g_dropOk && !uidsWhole) {
        std::fill(g_cut.remove.begin(), g_cut.remove.end(), 0);
        g_cut.removed = 0;
        g_dropOk = false;
        writeResult("slice: cfg slicedrop is off here - the level's uid manifest is incomplete (not every string object was matched to a built "
                    "object, see above); the copy keeps its placeholders");
    }
    size_t kept = 0;
    const std::string cutStr = copyString(&kept);
    {
        std::ofstream f(std::string(DATA_DIR) + "/slice_lv" + std::to_string(g_cfg.levelId)
                            + ".lvl",
                        std::ios::binary | std::ios::trunc);
        f << cutStr;
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - g_t0).count();
    snprintf(b, sizeof(b), "slice: solving on a copy with %zu of %zu objects (%.1f%%), cut in "
             "%lld ms - its plan is verified on the level itself before it is filed", kept,
             g_cut.objects, 100.0 * (double)kept / (double)g_cut.objects, (long long)ms);
    writeResult(b);
    if (g_dropArmed)
        writeResult("slice: cfg slicedrop - " + std::to_string(g_cut.removed) + " of the objects left out are not built at all (the game's uid "
                    "counter is set before each object the copy builds, mod/slice_uid.hpp); the other " + std::to_string(g_placeholders)
                    + " are placeholders that take their uids (slice.hpp)");
    else
    writeResult(g_cfg.sliceUids
                    ? "slice: the " + std::to_string(g_placeholders) + " objects left out are each "
                      "replaced by a placeholder that takes their uids (slice.hpp)"
                    : std::string("slice: cfg sliceuids=0 - the objects left out are removed, which "
                                  "renumbers every object after them (not for fidelity)"));
    g_stageExtraX.clear();
    g_stageRemoved.clear();
    if (g_dropArmed)
        for (const auto& so : g_cut.objs)
            if ((size_t)so.idx < g_cut.remove.size() && g_cut.remove[(size_t)so.idx]) {
                if (so.id != slice::kPlaceholderId) g_stageExtraX.push_back(so.x);
                const std::string_view body = g_cut.body[(size_t)so.idx];
                g_stageRemoved.push_back({so.x, std::string(slice::kvGet(body, "57")), std::string(slice::kvGet(body, "274"))});
            }

    if (stageCutsWanted() && setStageCuts(stringMaxX(g_raw), cutStr) && startStages(cutStr, true)) return true;
    g_phase = Sliced;
    swapTo(makeCopy(cutStr), kept + g_placeholders);
    return true;
}

inline bool maybeSlice(GJBaseGameLayer* l) {
    const bool first = g_phase == Off;
    if (maybeSliceOnly(l)) return true;

    if (first && g_phase == Off && stageCutsWanted() && g_cfg.dpSolve) return beginStagesRaw(l);
    return false;
}

inline bool takeCarry(std::vector<InputCmd>& out) {
    if (!g_carryPending) return false;
    g_carryPending = false;
    out = std::move(g_carry);
    g_carry.clear();
    return true;
}

inline bool takeLight(std::vector<InputCmd>& out) {
    if (!g_lightPending) return false;
    g_lightPending = false;
    out = std::move(g_carry);
    g_carry.clear();
    return true;
}

inline bool onRefFlightEnd(long long end, double endX, bool cleared);
inline bool onSliceCleared(const std::vector<InputCmd>& plan, long long tick) {

    if (g_phase == RefFlight) {
        double x = 0.0;
        for (auto it = anchors::g_live.rbegin(); it != anchors::g_live.rend(); ++it)
            if (it->valid) { x = it->x; break; }
        onRefFlightEnd(tick, x, true);
        return true;
    }
    if (g_phase != Sliced || !g_orig) return false;
    if (g_stage >= 0 && g_stage < (int)g_stageCuts.size()) return onStageCleared(plan, tick);
    if (g_stage >= 0) stageCompare(tick, true);
    g_clearRows = anchors::g_live;
    g_refEnd = tick;
    g_refCleared = true;
    std::vector<InputCmd> flown = plan;

    if (g_cfg.sliceVerifyBreak > 0 && flown.size() > (size_t)g_cfg.sliceVerifyBreak) {
        char kb[160];
        snprintf(kb, sizeof(kb), "slice: cfg sliceverifybreak - the plan handed to the level keeps its first %d "
                 "of %zu inputs (a verification that fails on purpose)", g_cfg.sliceVerifyBreak, flown.size());
        writeResult(kb);
        flown.resize((size_t)g_cfg.sliceVerifyBreak);
    }
    g_carry = flown;
    g_carryPending = true;
    g_phase = Verifying;
    g_verifyRecord = false;
    g_clearPlan = flown;
    ++g_verifies;
    char b[256];
    snprintf(b, sizeof(b), "slice: the copy cleared at t=%lld after %d rounds - flying the plan "
             "on the level itself (%zu inputs)", tick, dpsolve::g_iter, flown.size());
    writeResult(b);
    g_hudPhase = "verifying the plan on the level itself";
    swapTo(g_orig, g_cut.objects);
    return true;
}

inline long long partingTick(const std::vector<AnchorRow>& a, const std::vector<AnchorRow>& b,
                             long long until, const char** field);

inline void onLevelCleared(long long tick) {
    if (g_phase == Off) return;
    char b[200];
    snprintf(b, sizeof(b), "slice: cleared on the level itself at t=%lld (%s, %d add-back%s)",
             tick, g_phase == Verifying ? "the copy's plan held" : "after solving on it",
             g_addBacks, g_addBacks == 1 ? "" : "s");
    writeResult(b);

    if (g_phase == Verifying && !g_clearRows.empty() && !anchors::g_live.empty()) {
        const long long n = (long long)std::min(g_clearRows.size(), anchors::g_live.size());
        long long valid = 0;
        for (long long t = 0; t < n; ++t)
            if (g_clearRows[(size_t)t].valid && anchors::g_live[(size_t)t].valid) ++valid;
        const char* field = "";
        const long long pt = partingTick(g_clearRows, anchors::g_live, n, &field);
        char c[320];
        if (pt < 0)
            snprintf(c, sizeof(c), "slice: the level's flight and the copy's clearing flight agree on x, y, vy and mode on all %lld compared ticks "
                     "(%lld of them with both rows valid; the copy's %zu rows, the level's %zu)", n, valid, g_clearRows.size(), anchors::g_live.size());
        else
            snprintf(c, sizeof(c), "slice: the level's flight parts from the copy's clearing flight at tick %lld on %s (%lld ticks compared, %zu rows "
                     "of the copy, %zu of the level)", pt, field, n, g_clearRows.size(), anchors::g_live.size());
        writeResult(c);
    }
}

inline long long partingTick(const std::vector<AnchorRow>& a, const std::vector<AnchorRow>& b,
                             long long until, const char** field) {
    const long long n = std::min<long long>({(long long)a.size(), (long long)b.size(), until});
    for (long long t = 0; t < n; ++t) {
        const AnchorRow& p = a[(size_t)t];
        const AnchorRow& q = b[(size_t)t];
        if (!p.valid || !q.valid) continue;

        const char* f = nullptr;
        if (p.x != q.x) f = "x";
        else if (p.y != q.y) f = "y";
        else if (p.vy != q.vy) f = "vy";
        else if (p.mode != q.mode) f = "mode";
        if (f) { *field = f; return t; }
    }
    return -1;
}

inline size_t buildCopy(GJGameLevel** out) {
    size_t kept = 0;
    *out = makeCopy(copyString(&kept));
    return kept + g_placeholders;
}

inline bool addBackOrWhole(double partX) {
    char b[360];
    if (g_addBacks < g_cfg.sliceAddBacks && partX > g_lastPartX) {
        g_lastPartX = partX;
        ++g_addBacks;
        g_keepX.push_back({partX - kAddBackHalfWidth, partX + kAddBackHalfWidth});
        size_t kept = 0;
        const std::string cutStr = copyString(&kept);
        snprintf(b, sizeof(b), "slice: add-back %d - the objects dropped within %.0f px of x=%.0f "
                 "go back; solving on a copy with %zu of %zu objects, from the same plan",
                 g_addBacks, kAddBackHalfWidth, partX, kept, g_cut.objects);
        writeResult(b);
        g_carry = dpsolve::g_plan;
        g_carryPending = true;
        g_phase = Sliced;
        g_hudPhase = "solving on the copy with objects put back";
        swapTo(makeCopy(cutStr), kept + g_placeholders);
        return true;
    }
    writeResult(std::string("slice: solving on the level itself from here, with the plan and "
                            "what the run has learnt (")
                + (g_addBacks >= g_cfg.sliceAddBacks ? "add-backs spent" : "the parting did not "
                                                                             "move on")
                + ")");
    g_phase = Whole;
    g_keptNow = g_cut.objects;
    if (g_refCleared) return false;

    g_carry = dpsolve::g_plan;
    g_carryPending = true;
    swapTo(g_orig, g_cut.objects);
    return true;
}

inline bool onRefFlightEnd(long long end, double endX, bool cleared) {
    const char* field = "";
    const long long upTo = std::min(g_levelDeath, end);
    const long long pt = partingTick(anchors::g_live, g_levelRows, upTo, &field);
    char b[360];
    g_phase = Sliced;
    g_hudPhase = "solving on the copy";

    if (pt < 0 && !cleared && end == g_levelDeath && end < g_refEnd) {
        snprintf(b, sizeof(b), "slice: first attempts agree at t=%lld, before the copy's wall at "
                 "t=%lld - the copy's first attempt of the plan dies there as the level's does, so "
                 "the check says nothing about the wall; it is not checked again and nothing is "
                 "put back", end, g_refEnd);
        writeResult(b);
        g_levelRows.clear();
        return false;
    }
    if (pt < 0 && !cleared && end == g_levelDeath) {
        snprintf(b, sizeof(b), "slice: first attempts agree - the copy's first attempt of the plan "
                 "dies at t=%lld as the level's does, the same way; the check's %s the copy's "
                 "deepest attempt, not the cut. The wall is the level's own; nothing is put back",
                 end, g_firstParting >= 0 ? "parting was" : "difference was");
        writeResult(b);
        g_levelRows.clear();

        g_checkedWall = g_refEnd;
        g_ownWall = g_refEnd;
        return false;
    }
    double partX;
    if (pt >= 0) {
        partX = (size_t)pt < g_levelRows.size() ? g_levelRows[(size_t)pt].x : endX;
        snprintf(b, sizeof(b), "slice: first attempts part at t=%lld x=%.1f (%s) - the level's "
                 "(died t=%lld) and the copy's (%s t=%lld): the parting is the cut's", pt, partX,
                 field, g_levelDeath, cleared ? "cleared" : "died", end);
    } else if (cleared || end > g_levelDeath) {
        partX = g_levelDeathX;
        snprintf(b, sizeof(b), "slice: the copy's first attempt %s t=%lld, past the level's death "
                 "at t=%lld x=%.0f, the same way until then: that death is the cut's",
                 cleared ? "cleared at" : "died at", end, g_levelDeath, partX);
    } else {
        partX = endX;
        snprintf(b, sizeof(b), "slice: the copy's first attempt died at t=%lld x=%.0f, before the "
                 "level's (t=%lld), the same way until then: the level went past the copy's wall",
                 end, partX, g_levelDeath);
    }
    writeResult(b);
    g_levelRows.clear();
    return addBackOrWhole(partX);
}

inline bool onVerifyDeath(long long dt, float deathX) {
    if (g_stageWatch) stageCompare(dt, false);
    if (g_phase == RefFlight) return onRefFlightEnd(dt, deathX, false);
    if (g_phase != Verifying) return false;

    if (g_heldFlight && g_refCleared && !g_clearPlan.empty()) {
        ++g_reflies;
        g_heldFlight = false;
        g_verifyRecord = true;
        char rb[300];
        snprintf(rb, sizeof(rb), "slice: the check flight on the level died at t=%lld x=%.0f without the "
                 "recording of moving geometry (cfg sliceverifyrec=0) - flying the plan on the level again "
                 "with it, then the death is read", dt, (double)deathX);
        writeResult(rb);
        g_carry = g_clearPlan;
        g_carryPending = true;
        swapTo(g_orig, g_cut.objects);
        return true;
    }
    const char* field = "";
    const long long upTo = std::min(dt, g_refEnd >= 0 ? g_refEnd : dt);
    long long pt = partingTick(g_clearRows, anchors::g_live, upTo, &field);
    double partX = deathX;
    if (pt >= 0 && (size_t)pt < anchors::g_live.size()) partX = anchors::g_live[(size_t)pt].x;
    char b[360];

    long long firstPress = -1;
    for (const auto& in : g_cfg.inputs)
        if (in.down && !in.p2) { firstPress = in.step; break; }
    const long long syncTick = std::max<long long>(firstPress, 0) + kSyncTicks;
    const bool tookEarly = g_nextInputAtStart != 0;
    const bool beforeSync = pt >= 0 && pt <= syncTick;
    {
        std::string s = "slice: sync check - the flight's first tick found "
                        + std::to_string(g_nextInputAtStart) + " input(s) already taken; the "
                        "plan's first press at t=" + std::to_string(firstPress) + "; copy|level";
        for (long long t = std::max<long long>(firstPress, 1); t <= syncTick + 1; ++t) {
            const bool ha = (size_t)t < g_clearRows.size() && g_clearRows[(size_t)t].valid;
            const bool hb = (size_t)t < anchors::g_live.size() && anchors::g_live[(size_t)t].valid;
            const AnchorRow& ra = ha ? g_clearRows[(size_t)t] : AnchorRow{};
            const AnchorRow& rb = hb ? anchors::g_live[(size_t)t] : AnchorRow{};
            char r[160];
            snprintf(r, sizeof(r), " t%lld %.3f/%.3f/%.3f/m%d|%.3f/%.3f/%.3f/m%d", t, ra.x, ra.y,
                     ra.vy, ra.mode, rb.x, rb.y, rb.vy, rb.mode);
            s += r;
        }
        writeResult(s);
    }
    if (tookEarly || beforeSync) {
        snprintf(b, sizeof(b), "slice: the flight on the level itself died at t=%lld x=%.0f, %s - "
                 "read as the two runs not being in step, not as the cut: nothing is put back",
                 dt, (double)deathX,
                 tookEarly ? "with inputs taken before its first tick"
                           : (std::string("parting from the copy at t=") + std::to_string(pt)
                              + " (" + field + "), before the plan's first press had had its "
                                "effect").c_str());
        writeResult(b);
        g_clearRows.clear();
        if (!g_refCleared) {

            g_carry = dpsolve::g_plan;
            g_lightPending = true;
            g_phase = Sliced;
            GJGameLevel* copy = nullptr;
            const size_t kept = buildCopy(&copy);
            swapTo(copy, kept);
            return true;
        }
        writeResult("slice: solving on the level itself from here, with the plan and what the run "
                    "has learnt (the check flight was not in step with the copy)");
        g_phase = Whole;
        g_keptNow = g_cut.objects;
        return false;
    }

    const bool ownWall = pt < 0 && !g_refCleared && dt == g_refEnd;
    if (g_cfg.sliceFirstRef && !g_refCleared && !ownWall) {
        g_levelRows = anchors::g_live;
        g_levelDeath = dt;
        g_levelDeathX = deathX;
        g_firstParting = pt;
        ++g_refFlights;
        snprintf(b, sizeof(b), "slice: the check flight died at t=%lld x=%.0f, %s the copy's deepest "
                 "attempt (which is not a first attempt) - flying the plan on a fresh copy to "
                 "compare the two first attempts (cfg slicefirstref)", dt, (double)deathX,
                 pt >= 0 ? ("parting at t=" + std::to_string(pt) + " (" + field + ") from").c_str()
                         : "not ending like");
        writeResult(b);
        g_clearRows.clear();
        g_carry = g_verifyPlan;
        g_lightPending = true;
        g_phase = RefFlight;
        g_hudPhase = "flying the plan on a fresh copy";
        GJGameLevel* copy = nullptr;
        const size_t kept = buildCopy(&copy);
        swapTo(copy, kept);
        return true;
    }
    if (pt >= 0) {
        snprintf(b, sizeof(b), "slice: the plan died on the level itself at t=%lld x=%.0f; it "
                 "parted from the copy at t=%lld x=%.1f (%s)", dt, (double)deathX, pt, partX,
                 field);
    } else if (!g_refCleared && dt == g_refEnd) {

        snprintf(b, sizeof(b), "slice: the copy's wall at t=%lld is the level's own - the plan "
                 "dies there on the level too, the same way; back to the copy", dt);
        writeResult(b);
        g_clearRows.clear();
        g_checkedWall = dt;
        g_ownWall = dt;

        g_carry = dpsolve::g_plan;
        g_lightPending = true;
        g_phase = Sliced;
        GJGameLevel* copy = nullptr;
        const size_t kept = buildCopy(&copy);
        swapTo(copy, kept);
        return true;
    } else if (!g_refCleared && dt > g_refEnd) {

        pt = g_refEnd;
        if ((size_t)pt < g_clearRows.size() && g_clearRows[(size_t)pt].valid)
            partX = g_clearRows[(size_t)pt].x;
        snprintf(b, sizeof(b), "slice: the plan went on past the copy's wall on the level itself "
                 "(the copy died at t=%lld x=%.1f, the level at t=%lld x=%.0f)", g_refEnd, partX,
                 dt, (double)deathX);
    } else {
        snprintf(b, sizeof(b), "slice: the plan died on the level itself at t=%lld x=%.0f; the "
                 "player's state matched the copy's until then", dt, (double)deathX);
    }
    writeResult(b);
    g_clearRows.clear();
    return addBackOrWhole(partX);
}

inline constexpr int kWallCheckRounds = 8;
inline bool maybeCheckWall() {
    if (g_phase != Sliced || !g_orig) return false;

    if (g_stage >= 0 && g_stage < (int)g_stageCuts.size()) return false;
    if (dpsolve::g_stallRuns < kWallCheckRounds) return false;
    if (dpsolve::g_best.empty() || dpsolve::g_bestDeath < 0) return false;
    if (dpsolve::g_bestDeath == g_checkedWall) return false;
    if (anchors::g_deepest.empty()) return false;
    g_checkedWall = dpsolve::g_bestDeath;
    ++g_wallChecks;
    g_clearRows = anchors::g_deepest;
    g_refEnd = dpsolve::g_bestDeath;
    g_refCleared = false;
    g_carry = dpsolve::g_best;
    g_verifyPlan = dpsolve::g_best;
    g_lightPending = true;
    g_phase = Verifying;
    char b[256];
    snprintf(b, sizeof(b), "slice: %d rounds at the copy's wall t=%lld - flying its deepest plan "
             "on the level itself, to see whether the wall is the level's or the cut's",
             dpsolve::g_stallRuns, dpsolve::g_bestDeath);
    writeResult(b);
    g_hudPhase = "checking the copy's wall on the level itself";
    swapTo(g_orig, g_cut.objects);
    return true;
}

inline bool onGiveUp(const char* reason) {
    if (g_phase != Sliced || !g_orig) return false;
    if (g_cfg.sliceGiveUpCopy && g_ownWall >= 0 && dpsolve::g_bestDeath == g_ownWall
        && g_giveUpCopyAt != g_ownWall) {
        g_giveUpCopyAt = g_ownWall;
        char b[256];
        snprintf(b, sizeof(b), "slice: the solve gave up on the copy (%s) at t=%lld, a wall the "
                 "level shares - going on on a fresh copy from the copy's deepest plan", reason,
                 g_ownWall);
        writeResult(b);
        g_carry = dpsolve::g_best.empty() ? dpsolve::g_plan : dpsolve::g_best;
        g_carryPending = true;
        g_phase = Sliced;
        g_hudPhase = "solving on the copy again";
        GJGameLevel* copy = nullptr;
        const size_t kept = buildCopy(&copy);
        swapTo(copy, kept);
        return true;
    }
    if (g_stage >= 0) g_stage = (int)g_stageCuts.size();
    writeResult(std::string("slice: the solve gave up on the copy (") + reason
                + ") - going on on the level itself from the copy's deepest plan");
    g_carry = dpsolve::g_best.empty() ? dpsolve::g_plan : dpsolve::g_best;
    g_carryPending = true;
    g_phase = Whole;
    g_hudPhase = "solving on the level itself";
    swapTo(g_orig, g_cut.objects);
    return true;
}

inline size_t heldBytes() {
    size_t n = g_raw.capacity() + g_cut.head.capacity() + g_cut.body.capacity() * sizeof(std::string_view)
               + g_cut.objs.capacity() * sizeof(slice::StrObj) + g_cut.drop.capacity()
               + g_keepX.capacity() * sizeof(std::pair<double, double>) + g_carry.capacity() * sizeof(InputCmd)
               + (g_clearRows.capacity() + g_levelRows.capacity()) * sizeof(AnchorRow)
               + (g_levelUid.capacity() + g_copyOrd.capacity() + g_copyIds.capacity()) * sizeof(int)
               + g_verifyPlan.capacity() * sizeof(InputCmd);
    for (const auto& v : g_levelExtra) n += v.capacity() * sizeof(int);
    if (g_orig) n += g_orig->m_levelString.size();
    return n;
}

inline std::string summary() {
    if (g_phase == Off) return {};
    static const char* names[] = {"off", "sliced", "verifying", "whole", "ref-flight"};
    char b[280];
    snprintf(b, sizeof(b), "slice: ended %s - %zu of %zu objects in play, %d verification%s and "
             "%d wall check%s on the level itself, %d add-back%s", names[g_phase], g_keptNow,
             g_cut.objects, g_verifies, g_verifies == 1 ? "" : "s", g_wallChecks,
             g_wallChecks == 1 ? "" : "s", g_addBacks, g_addBacks == 1 ? "" : "s");
    std::string s = b;
    if (!g_stageCuts.empty())
        s += "; stages: " + std::to_string(g_stageHandOffs) + " of " + std::to_string(g_stageCuts.size())
             + " pieces handed on, " + std::to_string(g_stage) + " reached; hand-offs consistent "
             + std::to_string(g_stageSame) + ", parted at the piece's edge " + std::to_string(g_stageEdge)
             + ", parted before it " + std::to_string(g_stageApart);
    if (g_refFlights > 0)
        s += "; " + std::to_string(g_refFlights) + " first-attempt flight"
             + (g_refFlights == 1 ? "" : "s") + " on a fresh copy";
    return s;
}

}
}
