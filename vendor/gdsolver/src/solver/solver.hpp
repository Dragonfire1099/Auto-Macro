#pragma once
#include <atomic>
#include <array>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_map>

#include "lend_groups.hpp"

namespace solver {

inline int g_exportDigits = 9;

struct TextBuf {
    std::string s;
    TextBuf& operator<<(const char* p) { s.append(p); return *this; }
    TextBuf& operator<<(char c) { s.push_back(c); return *this; }
    TextBuf& operator<<(const std::string& v) { s.append(v); return *this; }
    TextBuf& operator<<(bool v) { s.push_back(v ? '1' : '0'); return *this; }
    TextBuf& operator<<(int v) { return integer(v); }
    TextBuf& operator<<(unsigned v) { return integer(v); }
    TextBuf& operator<<(long v) { return integer(v); }
    TextBuf& operator<<(unsigned long v) { return integer(v); }
    TextBuf& operator<<(long long v) { return integer(v); }
    TextBuf& operator<<(unsigned long long v) { return integer(v); }
    TextBuf& operator<<(float v) { return general((double)v); }
    TextBuf& operator<<(double v) { return general(v); }
    template <class T> TextBuf& operator<<(T) = delete;
private:
    template <class I> TextBuf& integer(I v) {
        char b[24];
        const auto r = std::to_chars(b, b + sizeof b, v);
        s.append(b, (size_t)(r.ptr - b));
        return *this;
    }
    TextBuf& general(double v) {
        if (!std::isfinite(v)) {
            std::ostringstream o;
            o << v;
            s += o.str();
            return *this;
        }
        char b[40];
        const auto r = std::to_chars(b, b + sizeof b, v, std::chars_format::general, g_exportDigits);
        s.append(b, (size_t)(r.ptr - b));
        return *this;
    }
};

struct TickInfo {
    float x;
    float y;
    uint8_t grounded;
    uint8_t mode;
    uint8_t grounded2;

    float yvel;

    uint8_t dual = 0;
    uint8_t p2Grounded = 0;
};

struct Poi { float x; float y; int id = 0; bool dash = false; int uid = -1; float hw = 0.f; };
inline std::vector<Poi> g_pois;
inline bool g_poisBuilt = false;

inline bool g_aliasOrb3643 = true;
inline int dpObjId(GameObject* o) { return (g_aliasOrb3643 && o->m_objectID == 3643) ? 1594 : (int)o->m_objectID; }

inline bool g_dualSeen = false;

inline bool g_deathBooked = false;

inline std::vector<Poi> g_coins;
inline std::vector<long long> g_coinPickupTick;

constexpr float COIN_RADIUS = 20.f;

inline std::vector<long long> g_coinGdTick;

inline size_t coinsThisAttempt() {
    size_t got = 0;
    for (size_t i = 0; i < g_coins.size(); ++i)
        if ((i < g_coinGdTick.size() && g_coinGdTick[i] >= 0)
            || (i < g_coinPickupTick.size() && g_coinPickupTick[i] >= 0))
            ++got;
    return got;
}
inline size_t g_coinBest = 0;

inline int g_coinGdUnmatched = 0;

inline bool g_coinMissFired = false;

inline int g_coinMissIdx = -1;

inline std::vector<uint8_t> g_coinLiveSaid;

inline bool g_hasRotGameplay = false;

inline std::map<int, int> g_itemCounts;

struct CoinGate {
    int uid = 0, chan = 0, dir = 4, item = 0, need = 0;
    double x = 0.0, y = 0.0;

    bool miss = false;
    double mx = 0.0, my = 0.0;
};
inline std::vector<CoinGate> g_coinGates;

inline std::vector<int> g_coinNoMiss;

inline std::vector<float> g_coinMoveX;

inline int g_endTriggers = 0;

inline bool g_levelTwoPlayer = false;

inline int g_levelReverseSync = -1;

inline long long g_endTriggerFiredTick = -1;

struct CoinPos {
    long long t;
    float x, y;
    uint8_t on;
};
inline std::vector<std::vector<CoinPos>> g_coinPosLog;
inline std::vector<GameObject*> g_coinObjs;

inline int g_coinLogLines = 0;

struct Obj { float x; float y; int id; };
inline std::vector<Obj> g_hazards;
inline std::vector<Obj> g_solids;

inline bool g_gateTrace = false;
inline float g_gateX0 = 0.f, g_gateX1 = 0.f;
inline long long g_gateT0 = 0, g_gateT1 = 0;
inline long long g_gateStride = 1;
inline std::vector<GameObject*> g_gateObjs;

inline bool g_gateHdrDone = false;

inline bool g_colProbe = false;
inline long long g_cpT = 0;
inline double g_cpY0 = 0, g_cpYStep = 0, g_cpVy = 0;
inline int g_cpN = 30;
inline long long g_cpEndTick = -1;
inline bool g_cpInjected = false;

inline std::vector<TickInfo> g_log;

inline float g_levelMaxX = 0;

inline float g_dropMaxX = 0;

inline std::vector<std::pair<int, std::string>> g_dropGroupRows;

inline float g_goalX = 0;

inline float g_prevTickX = -1e9f;

inline long long g_totalAttempts = 0;

inline long long g_resetNanos = 0;
inline long long g_resetCalls = 0;
inline std::chrono::steady_clock::time_point g_solveStart;

inline long long g_restoreTickDbg = -1;

inline uint8_t modeOf(PlayerObject* p) {
    if (p->m_isShip) return 1;
    if (p->m_isBall) return 2;
    if (p->m_isBird) return 3;
    if (p->m_isDart) return 4;
    if (p->m_isRobot) return 5;
    if (p->m_isSpider) return 6;
    if (p->m_isSwing) return 7;
    return 0;
}

inline bool holdingAt(const std::vector<InputCmd>& plan, long long t) {
    bool h = false;
    for (auto& c : plan) {
        if (c.step > t) break;
        if (!c.p2) h = c.down;
    }
    return h;
}

inline float forceOf(GameObject* obj) {
    auto* fb = geode::cast::typeinfo_cast<ForceBlockGameObject*>(obj);
    return fb ? fb->m_force : 0.f;
}

template <class Out>
inline void writeObjRectsTo(Out& rf, GJBaseGameLayer* l) {

    rf << "id,type,cx,cy,w,h,groups,uid,radius,rot,sy0,sy1,shz,sdir,sup,w0,h0,"
          "tpy,tpg,tpix,tpiy,tw,zoom,zdur,zease,zrate,mvdir,gnddir,"
          "optp1,optp2,flipx,flipy,nofx,notouch,tpex,tpey,dis,"

          "editvel,vmodx,vmody,ovrvel,force,free,touch,spawn,chan,axis,exstat,rev,"

          "nocol,multiact,nomultiact,gmod,gpl,dontslide,"
          "tpfm,tpf,tpang,tprmod,tprmin,tprmax,"

          "optudg,"

          "extcol,"

          "tpsave,tprx,tpry,"

          "pcctl,scx,scy,"

          "posx,posy,"

          "claim,"

          "sscx,sscy,"

          "outerob,"

          "spidersecx,spidersecy,spiderfixedslot,slopelockx,slopecachedoffset,slopeboxdx,slopeboxdy,rectx,recty,spideruidetached,"

          "boxdx,boxdy\n";

    PlayLayer* const pl = typeinfo_cast<PlayLayer*>(l);
    GameObject* const anticheat = pl ? pl->m_anticheatSpike : nullptr;
    const bool editorBoxOffset = GameManager::sharedState()->m_editorEnabled;
    const cocos2d::CCPoint zeroBoxOffset(0.0f, 0.0f);

    const auto fixedTerrain = [l, anticheat](const GameObject* o) {
        if (!o || o == anticheat || o == l->m_endPortal || o == l->m_player1CollisionBlock
            || o == l->m_player2CollisionBlock || o->m_classType != GameObjectClassType::Game || o->m_groupCount != 0) return false;
        const auto type = o->m_objectType;

        return type == GameObjectType::Solid || type == GameObjectType::Hazard || type == GameObjectType::Slope
            || (type == GameObjectType::Breakable && o->m_objectID == 143);
    };
    std::unordered_map<const std::vector<GameObject*>*, int> spiderPrefixes;
    const auto spiderCell = [&](const GameObject* obj) -> std::array<int, 3> {
        const int x = obj->m_outerSectionIndex, y = obj->m_middleSectionIndex;
        const int slot = obj->m_innerSectionIndex;
        if (x < 0 || y < 0 || slot < 0 || (size_t)x >= l->m_nonEffectObjects.size()) return {-1, -1, -1};
        const auto* col = l->m_nonEffectObjects[x];
        if (!col || (size_t)y >= col->size()) return {-1, -1, -1};
        const auto* cell = (*col)[y];
        if (!cell) return {-1, -1, -1};
        const int count = (*l->m_nonEffectObjectsSizes[x])[y];
        if (slot >= count || (*cell)[slot] != obj) return {-1, -1, -1};
        if (!fixedTerrain(obj)) return {x, y, -1};
        auto [it, inserted] = spiderPrefixes.try_emplace(cell, 0);
        int& prefix = it->second;
        if (inserted) while (prefix < count && fixedTerrain((*cell)[prefix])) ++prefix;
        return {x, y, slot < prefix ? slot : -1};
    };
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj || obj == anticheat) continue;
        const int type = (int)obj->m_objectType;
        const auto [spiderSecX, spiderSecY, spiderFixedSlot] = !obj->m_hasExtendedCollision
            && (type == 0 || type == 2 || type == 21 || type == 25 || type == 47)
            ? spiderCell(obj) : std::array<int, 3>{-2, -2, -1};
        auto r = obj->getObjectRect();
        double sy0 = 0.0, sy1 = 0.0;
        int shz = 0, sdir = 0, sup = 0;
        if ((int)obj->m_objectType == 25) {
            sy0 = obj->slopeYPos(r.origin.x);
            sy1 = obj->slopeYPos(r.origin.x + r.size.width);
            shz = obj->m_slopeIsHazard ? 1 : 0;
            sdir = obj->m_slopeDirection;
            sup = obj->m_slopeUphill ? 1 : 0;
        }
        double tpy = 0.0, tpex = 0.0, tpey = 0.0;
        int tpg = 0, tpix = 0, tpiy = 0;
        int tpfm = 0;
        int tpsave = 0;
        double tprx = 0.0, tpry = 0.0;
        float tpf = 0.f, tpang = 0.f, tprmod = 0.f, tprmin = 0.f, tprmax = 0.f;

        if ((int)obj->m_objectType == 28 || obj->m_objectID == 3022
            || ((int)obj->m_objectType == 46
                && geode::cast::typeinfo_cast<TeleportPortalObject*>(obj))) {
            auto* tp = static_cast<TeleportPortalObject*>(obj);
            tpy = obj->getRealPosition().y + tp->m_teleportYOffset;
            tpg = tp->m_gravityMode;
            tpix = tp->m_ignoreX ? 1 : 0;
            tpiy = tp->m_ignoreY ? 1 : 0;
            tpsave = tp->m_saveOffset ? 1 : 0;
            if (tpsave) {
                const auto rp = obj->getRealPosition();
                tprx = (double)rp.x;
                tpry = (double)rp.y;
            }
            GameObject* exitObj = nullptr;
            if (tp->m_orangePortal) {
                exitObj = tp->m_orangePortal;
                auto ep = tp->m_orangePortal->getRealPosition();
                tpex = ep.x;
                tpey = ep.y;
            } else if (tp->m_targetGroupID > 0) {

                auto* grp = l->getGroup(tp->m_targetGroupID);
                const int n = grp ? (int)grp->count() : 0;
                if (n >= 1) {
                    auto* ex = static_cast<GameObject*>(grp->objectAtIndex(0));
                    exitObj = ex;
                    auto ep = ex->getRealPosition();
                    tpex = ep.x;
                    tpey = ep.y;
                }
                if (n != 1)
                    log::info("solver: teleport uid {} target group {} has {} "
                              "members (random exit - NOT deterministic)",
                              obj->m_uniqueID, tp->m_targetGroupID, n);
            }

            tpfm = (tp->m_staticForceEnabled ? 1 : 0) | (tp->m_staticForceAdditive ? 2 : 0)
                   | (tp->m_redirectForceEnabled ? 4 : 0);
            if (tp->m_redirectDash) tpfm |= exitObj ? 8 : 24;
            tpf = tp->m_staticForce;
            tprmod = tp->m_redirectForceMod;
            tprmin = tp->m_redirectForceMin;
            tprmax = tp->m_redirectForceMax;
            if (exitObj) {
                const int eid = exitObj->m_objectID;
                const bool portalLike = eid == 38 || eid == 747 || eid == 749 || eid == 2064
                                        || eid == 2902;
                const float a = (portalLike ? 180.f : 90.f) - exitObj->getRotation();
                tpang = (exitObj->m_isFlipX ? 180.f : 0.f) + a;
            } else {
                tpang = (obj->m_isFlipX ? 180.f : 0.f) - obj->getRotation();
            }
        }
        double tw = 0.0;
        if (obj->m_objectID == 1935)
            tw = static_cast<EffectGameObject*>(obj)->m_timeWarpTimeMod;

        double zm = 0.0, zdur = 0.0, zrate = 0.0;
        int zease = 0;
        if (obj->m_objectID == 1913) {
            auto* e = static_cast<EffectGameObject*>(obj);
            zm = e->m_zoomValue;
            zdur = e->m_duration;
            zease = (int)e->m_easingType;
            zrate = e->m_easingRate;
        }

        int mvdir = 0, gnddir = 0;

        int editvel = 0, ovrvel = 0, dontslide = 0;
        float vmodx = 0.f, vmody = 0.f;
        if (obj->m_objectID == 2900) {
            auto* rg = static_cast<RotateGameplayGameObject*>(obj);
            mvdir = rg->m_moveDirection;
            gnddir = rg->m_groundDirection;
            editvel = rg->m_editVelocity ? 1 : 0;
            ovrvel = rg->m_overrideVelocity ? 1 : 0;
            dontslide = rg->m_dontSlide ? 1 : 0;
            vmodx = rg->m_velocityModX;
            vmody = rg->m_velocityModY;
        }

        const int flx = obj->m_isFlipX ? 1 : 0;
        const int fly = obj->m_isFlipY ? 1 : 0;
        const int nofx = obj->m_hasNoEffects ? 1 : 0;
        const int notch = obj->m_isNoTouch ? 1 : 0;
        int optp1 = 0, optp2 = 0, optudg = 0;
        if (obj->m_objectID == 2899) {
            auto* go = static_cast<GameOptionsTrigger*>(obj);
            optp1 = (int)go->m_disableP1Controls;
            optp2 = (int)go->m_disableP2Controls;
            optudg = (int)go->m_unlinkDualGravity;
        }

        int touch = 0, spawn = 0, chan = 0, axis = 0, exstat = 0, freem = 0, rev = 0;
        if (auto* e = geode::cast::typeinfo_cast<EffectGameObject*>(obj)) {
            rev = e->m_isReverse ? 1 : 0;
            touch = e->m_isTouchTriggered ? 1 : 0;
            spawn = e->m_isSpawnTriggered ? 1 : 0;
            chan = e->m_channelValue;
            axis = (int)e->m_moveTargetMode;

            freem = e->m_cameraIsFreeMode ? 1 : 0;
        }
        if (auto* c = geode::cast::typeinfo_cast<CameraTriggerGameObject*>(obj))
            exstat = c->m_exitStatic ? 1 : 0;
        int multiAct = 0, noMultiAct = 0;
        if (auto* eg = geode::cast::typeinfo_cast<EnhancedGameObject*>(obj)) {
            multiAct = eg->m_isMultiActivate ? 1 : 0;
            noMultiAct = eg->m_isNoMultiActivate ? 1 : 0;
        }

        int claim = 0;
        if ((int)obj->m_objectType == 36)
            if (auto* ro = geode::cast::typeinfo_cast<RingObject*>(obj)) claim = ro->m_claimTouch ? 1 : 0;
        double gmod = 0.0;
        int gpl = 0;
        if (obj->m_objectID == 2066) {
            auto* e = static_cast<EffectGameObject*>(obj);
            gmod = e->m_gravityValue;
            gpl = (e->m_targetPlayer1 ? 1 : 0) | (e->m_targetPlayer2 ? 2 : 0)
                  | (e->m_followCPP ? 4 : 0);
        }
        int pcctl = 0;
        if (obj->m_objectID == 1932) {
            auto* pc = static_cast<PlayerControlGameObject*>(obj);
            pcctl = (pc->m_stopJump ? 1 : 0) | (pc->m_stopMove ? 2 : 0) | (pc->m_stopRotation ? 4 : 0)
                    | (pc->m_stopSlide ? 8 : 0) | (pc->m_targetPlayer1 ? 16 : 0) | (pc->m_targetPlayer2 ? 32 : 0);
        }
        const bool rawSlopeOffset = type == 25 && obj->m_customBoxOffset.equals(zeroBoxOffset);
        const bool useSlopeCache = type == 25 && !rawSlopeOffset && !editorBoxOffset && !obj->m_boxOffsetCalculated;
        const auto& slopeOffset = rawSlopeOffset ? obj->m_customBoxOffset : useSlopeCache ? obj->m_boxOffset : zeroBoxOffset;
        char posX[32], posY[32], rectX[32], rectY[32];
        *std::to_chars(posX, posX + sizeof(posX) - 1, obj->m_positionX).ptr = '\0';
        *std::to_chars(posY, posY + sizeof(posY) - 1, obj->m_positionY).ptr = '\0';
        *std::to_chars(rectX, rectX + sizeof(rectX) - 1, r.origin.x).ptr = '\0';
        *std::to_chars(rectY, rectY + sizeof(rectY) - 1, r.origin.y).ptr = '\0';
        rf << dpObjId(obj) << "," << type << ","
           << (r.origin.x + r.size.width * 0.5f) << ","
           << (r.origin.y + r.size.height * 0.5f) << ","
           << r.size.width << "," << r.size.height << ","
           << (int)obj->m_groupCount << "," << obj->m_uniqueID << ","
           << obj->m_objectRadius << "," << obj->getRotation() << ","
           << sy0 << "," << sy1 << "," << shz << "," << sdir << "," << sup
           << "," << obj->m_width << "," << obj->m_height
           << "," << tpy << "," << tpg << "," << tpix << "," << tpiy
           << "," << tw
           << "," << zm << "," << zdur << "," << zease << "," << zrate
           << "," << mvdir << "," << gnddir
           << "," << optp1 << "," << optp2
           << "," << flx << "," << fly << "," << nofx << "," << notch
           << "," << tpex << "," << tpey
           << "," << (obj->m_isDisabled ? 1 : 0)
           << "," << editvel << "," << vmodx << "," << vmody << "," << ovrvel
           << "," << forceOf(obj)
           << "," << freem << "," << touch << "," << spawn << "," << chan
           << "," << axis << "," << exstat << "," << rev
           << "," << (int)(unsigned char)reinterpret_cast<const char*>(obj)[gdoff::kObjPassable]
           << "," << multiAct << "," << noMultiAct
           << "," << gmod << "," << gpl
           << "," << dontslide
           << "," << tpfm << "," << tpf << "," << tpang
           << "," << tprmod << "," << tprmin << "," << tprmax
           << "," << optudg
           << "," << (obj->m_hasExtendedCollision ? 1 : 0)
           << "," << tpsave << "," << tprx << "," << tpry
           << "," << pcctl

           << "," << obj->m_scaleX << "," << obj->m_scaleY
           << "," << static_cast<const char*>(posX) << "," << static_cast<const char*>(posY)
           << "," << claim
           << "," << obj->m_startScaleX << "," << obj->m_startScaleY
           << "," << (obj->m_shouldUseOuterOb ? 1 : 0)
           << "," << spiderSecX << "," << spiderSecY << "," << spiderFixedSlot
           << "," << (type == 25 && obj->m_tempOffsetXRelated ? 1 : 0)
           << "," << (rawSlopeOffset || useSlopeCache ? 1 : 0)
           << "," << slopeOffset.x << "," << slopeOffset.y
           << "," << static_cast<const char*>(rectX) << "," << static_cast<const char*>(rectY)
           << "," << (obj->m_isUIObject && obj->m_outerSectionIndex < 0 ? 1 : 0)
           << "," << obj->getBoxOffset().x << "," << obj->getBoxOffset().y
           << "\n";
    }
}

inline void writeObjRects(std::ostream& rf, GJBaseGameLayer* l) { writeObjRectsTo(rf, l); }

inline std::string objRectsText(GJBaseGameLayer* l) {
    TextBuf b;
    b.s.reserve(l && l->m_objects ? (size_t)l->m_objects->count() * 160 : 0);
    writeObjRectsTo(b, l);
    return std::move(b.s);
}

inline GJBaseGameLayer* g_objRectsLayer = nullptr;
inline std::string g_objRectsText;
inline void forgetObjRectsText() {
    g_objRectsLayer = nullptr;
    std::string gone = std::move(g_objRectsText);
    g_objRectsText = std::string();
}

inline void writeStopDump(GJBaseGameLayer* l) {
    static GJBaseGameLayer* s_done = nullptr;
    if (s_done == l) return;
    s_done = l;
#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22090
    std::ofstream sf(std::string(DATA_DIR) + "/stopdump.txt", std::ios::trunc);
    sf << "uid,id,target,mode,usecontrol,controlid\n";

    std::ofstream mf(std::string(DATA_DIR) + "/multi.txt", std::ios::trunc);
    mf << "uid,multi,spawn,touch\n";
    std::ofstream af(std::string(DATA_DIR) + "/areaeffect.txt", std::ios::trunc);
    af << "uid,id,effectid,useeffectid\n";
    bool logged = false;
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj) continue;
        auto* e = geode::cast::typeinfo_cast<EffectGameObject*>(obj);
        if (!e) continue;
        mf << obj->m_uniqueID << "," << (e->m_isMultiTriggered ? 1 : 0) << "," << (e->m_isSpawnTriggered ? 1 : 0) << "," << (e->m_isTouchTriggered ? 1 : 0) << "\n";
        if (obj->m_objectID >= 3006 && obj->m_objectID <= 3015)
            if (auto* ee = geode::cast::typeinfo_cast<EnterEffectObject*>(obj)) af << obj->m_uniqueID << "," << obj->m_objectID << "," << ee->m_effectID << "," << (ee->m_useEffectID ? 1 : 0) << "\n";
        const bool stop = obj->m_objectID == 1616;
        if (!stop && e->m_controlID == 0) continue;
        int mode = -1;
        if (stop)
            if (auto* tc = geode::cast::typeinfo_cast<TriggerControlGameObject*>(obj)) {
                const char* base = reinterpret_cast<const char*>(tc);
                const char* after = reinterpret_cast<const char*>(&tc->m_triggerControlFrame) + sizeof(std::string);
                mode = *reinterpret_cast<const int*>(after);
                if (!logged) {
                    log::info("stopdump: m_triggerControlFrame=+{:#x} mode read at +{:#x}", (size_t)(reinterpret_cast<const char*>(&tc->m_triggerControlFrame) - base), (size_t)(after - base));
                    logged = true;
                }
            }
        sf << obj->m_uniqueID << "," << obj->m_objectID << "," << e->m_targetGroupID << "," << mode << "," << (e->m_targetControlID ? 1 : 0) << "," << e->m_controlID << "\n";
    }
#endif
}

inline void writeKeyframes(GJBaseGameLayer* l) {
    static GJBaseGameLayer* s_done = nullptr;
    if (s_done == l) return;
    s_done = l;
    std::ofstream kf(std::string(DATA_DIR) + "/keyframes.txt", std::ios::trunc);
    kf << "trig,anim,idx,n,duration,easing,rate,refOnly,spawnGroup,spawnDelay,proximity,spawned,curve,curveLength,refRunDuration,timeMode,pdx,pdy,scaleX,scaleY,rotation,cmdDuration\n";
#if defined(GEODE_IS_WINDOWS) && GEODE_COMP_GD_VERSION >= 22090
    auto* em = l->m_effectManager;
    if (!em || !l->m_keyframeGroups || !l->m_objects) return;
    kf.precision(10);
    int tables = 0, skipped = 0, skipNoPoints = 0, skipNoArr = 0, skipNoCmd = 0, seen3033 = 0;
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj || obj->m_objectID != 3033) continue;
        ++seen3033;
        auto* t = geode::cast::typeinfo_cast<KeyframeAnimTriggerObject*>(obj);
        if (!t) continue;
        auto* grp = l->getGroup(t->m_animationID);
        std::vector<int> anims;
        int targetFromPoint = 0;
        if (grp)
            for (auto* p : CCArrayExt<GameObject*>(grp)) {
                if (!p || p->m_objectID != 3032) continue;
                if (auto* k = geode::cast::typeinfo_cast<KeyframeGameObject*>(p)) {
                    if (std::find(anims.begin(), anims.end(), k->m_keyframeGroup) == anims.end()) anims.push_back(k->m_keyframeGroup);
                    if (!targetFromPoint) targetFromPoint = k->m_targetGroupID;
                }
            }
        if (anims.empty()) { ++skipped; ++skipNoPoints; if (skipNoPoints <= 4) log::info("keyframes: trigger uid {} (animation group {}, target {}) has no keyframe point in its group ({} members)", t->m_uniqueID, t->m_animationID, t->m_targetGroupID, grp ? (int)grp->count() : -1); continue; }
        bool allOk = true;
        std::ostringstream rows;
        rows.precision(10);
        for (const int anim : anims) {
            auto* arr = static_cast<cocos2d::CCArray*>(l->m_keyframeGroups->objectForKey(anim));
            if (!arr) { allOk = false; ++skipNoArr; if (skipNoArr <= 4) log::info("keyframes: trigger uid {}: the game holds no keyframe array for animation {}", t->m_uniqueID, anim); break; }
            const int target = t->m_targetGroupID ? t->m_targetGroupID : targetFromPoint;
            GameObject* center = l->tryGetMainObject(t->m_centerGroupID);
            auto* cmd = em->createKeyframeCommand(target, arr, center, t->m_uniqueID, t->m_controlID, true, t->m_positionXMod, t->m_positionYMod, t->m_rotationMod, t->m_scaleXMod, t->m_scaleYMod, t->m_timeMod, std::vector<int>());
            if (!cmd) { allOk = false; ++skipNoCmd; if (skipNoCmd <= 4) log::info("keyframes: trigger uid {}: createKeyframeCommand made no command for animation {}", t->m_uniqueID, anim); break; }
            int idx = 0;
            const int n = (int)cmd->m_keyframes.size();
            for (const auto& k : cmd->m_keyframes) {
                rows << t->m_uniqueID << ',' << anim << ',' << idx << ',' << n << ',' << k.m_duration << ',' << k.m_easingType << ',' << k.m_easingRate << ',' << (int)k.m_refOnly << ',' << k.m_spawnGroup << ',' << k.m_spawnDelay << ','
                     << (int)k.m_proximity << ',' << (int)k.m_spawned << ',' << (int)k.m_curve << ',' << k.m_curveLength << ',' << k.m_refRunDuration << ',' << k.m_timeMode << ','
                     << k.m_positionDelta.x << ',' << k.m_positionDelta.y << ',' << k.m_scaleX << ',' << k.m_scaleY << ',' << k.m_rotation << ',' << cmd->m_duration << '\n';
                ++idx;
            }
        }
        if (!allOk) { ++skipped; continue; }
        kf << rows.str();
        ++tables;
    }
    em->resetTempGroupCommands(false);
    log::info("keyframes: {} table(s) written, {} Keyframe Animate trigger(s) left out ({} of {} seen: {} with no keyframe point in the group, {} with no array, {} with no command)", tables, skipped, skipped, seen3033, skipNoPoints, skipNoArr, skipNoCmd);
#endif
}

inline void writeTrigExt(GJBaseGameLayer* l, bool coll = false) {
    static GJBaseGameLayer* s_done = nullptr;
    if (s_done == l) return;
    s_done = l;
#if GEODE_COMP_GD_VERSION >= 22090
    std::ofstream tf(std::string(DATA_DIR) + "/trigext.txt", std::ios::trunc);
    tf << "uid,id,cx,cy,ord,chan,spawn,touch,target,center,tp1,tp2,mva,ctr,item1,item2,i1mode,i2mode,tgtmode,mod1,mod2,res1,res2,res3,tol,rnd1,rnd2,sgn1,sgn2,actgrp,itemraw,tfscx,tfscy,tf450,tf451,tfonlymove,tfdivx,tfdivy,tfrelrot,tfrelscale,flxmod,flymod,arprio,aru7d8,arrange,aru7fc,arch,aruse,varidx" << (coll ? ",cpp,onexit" : "") << "\n";
    auto mainObj = [&](int g) -> int {
        if (g <= 0) return 0;
        GameObject* m = nullptr;
        if (l->m_parentGroupsDict)
            if (auto* pa = static_cast<cocos2d::CCArray*>(l->m_parentGroupsDict->objectForKey(g)); pa && pa->count() > 0)
                m = static_cast<GameObject*>(pa->objectAtIndex(0));
        if (!m)
            if (auto* gr = l->getGroup(g); gr && gr->count() == 1) m = static_cast<GameObject*>(gr->objectAtIndex(0));
        return m ? m->m_uniqueID : -1;
    };
    if (coll) {
        std::ofstream cf(std::string(DATA_DIR) + "/collblocks.txt", std::ios::trunc);
        cf << "uid,blockid\n";
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects))
            if (obj && obj->m_objectID == 1816)
                if (auto* cb = geode::cast::typeinfo_cast<EffectGameObject*>(obj)) cf << obj->m_uniqueID << "," << cb->m_itemID << "\n";
    }
    long long n = 0, nE = 0;

    {
        std::error_code ec;
        std::filesystem::remove(std::string(DATA_DIR) + "/areaedit.txt", ec);
    }
    std::ofstream af;
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj) continue;
        auto* e = geode::cast::typeinfo_cast<EffectGameObject*>(obj);
        if (e) ++nE;
        if (!e || !obj->m_isTrigger) continue;
        auto tr = obj->getObjectRect();
        tf << obj->m_uniqueID << "," << dpObjId(obj) << "," << (tr.origin.x + tr.size.width * 0.5f) << "," << (tr.origin.y + tr.size.height * 0.5f) << ","
           << e->m_ordValue << "," << e->m_channelValue << "," << (e->m_isSpawnTriggered ? 1 : 0) << "," << (e->m_isTouchTriggered ? 1 : 0) << ","
           << e->m_targetGroupID << "," << e->m_centerGroupID << "," << (e->m_targetPlayer1 ? 1 : 0) << "," << (e->m_targetPlayer2 ? 1 : 0) << ",";
        const int ga = e->m_targetModCenterID > 0 ? e->m_targetModCenterID : e->m_targetGroupID;
        tf << (e->m_useMoveTarget ? mainObj(ga) : 0) << "," << mainObj(e->m_centerGroupID) << "," << e->m_itemID << "," << e->m_itemID2 << ",";
        if (auto* it = geode::cast::typeinfo_cast<ItemTriggerGameObject*>(obj))
            tf << it->m_item1Mode << "," << it->m_item2Mode << "," << it->m_targetItemMode << "," << it->m_mod1 << "," << it->m_mod2 << "," << it->m_resultType1 << ","
               << it->m_resultType2 << "," << it->m_resultType3 << "," << it->m_tolerance << "," << it->m_roundType1 << "," << it->m_roundType2 << "," << it->m_signType1 << ","
               << it->m_signType2 << ",";
        else
            tf << "-1,-1,-1,0,0,-1,-1,-1,0,-1,-1,-1,-1,";
        tf << (e->m_activateGroup ? 1 : 0) << ",";
        {
            if (geode::cast::typeinfo_cast<ItemTriggerGameObject*>(obj) || obj->m_objectID == 3022 || obj->m_objectID == 1817) {
                const char* b = reinterpret_cast<const char*>(obj);
                char buf[16];

                const int offEnd = obj->m_objectID == 3022 ? 0x7a0 : obj->m_objectID == 1817 ? 0x750 : obj->m_objectID == 3641 ? 0x774 : 0x770;
                for (int off = 0x740; off <= offEnd; off += 4) {
                    std::snprintf(buf, sizeof(buf), "%08x", *reinterpret_cast<const unsigned*>(b + off));
                    tf << (off == 0x740 ? "" : ":") << buf;
                }
            } else tf << "-";
        }

        if (auto* tt = geode::cast::typeinfo_cast<TransformTriggerGameObject*>(obj))
            tf << "," << tt->m_objectScaleX << "," << tt->m_objectScaleY << "," << tt->m_property450 << "," << tt->m_property451 << "," << (tt->m_onlyMove ? 1 : 0) << ","
               << (tt->m_divideX ? 1 : 0) << "," << (tt->m_divideY ? 1 : 0) << "," << (tt->m_relativeRotation ? 1 : 0) << "," << (tt->m_relativeScale ? 1 : 0);
        else
            tf << ",-,-,-,-,-,-,-,-,-";

        if (obj->m_objectID == 1347) tf << "," << e->m_followXMod << "," << e->m_followYMod; else tf << ",-,-";
        if (auto* en = geode::cast::typeinfo_cast<EnterEffectObject*>(obj); en && obj->m_objectID >= 3006 && obj->m_objectID <= 3010)
            tf << "," << en->m_priority << "," << en->m_unk7d8 << "," << en->m_areaRange << "," << en->m_unk7fc << "," << en->m_enterChannel << "," << (en->m_useEffectID ? 1 : 0);
        else
            tf << ",-,-,-,-,-,-";
        tf << "," << obj->m_varianceIndex;
        if (coll) tf << "," << (e->m_followCPP ? 1 : 0) << "," << (e->m_triggerOnExit ? 1 : 0);
        tf << "\n";
        ++n;
        if (obj->m_objectID >= 3011 && obj->m_objectID <= 3015) {
            if (!af.is_open()) {
                af.open(std::string(DATA_DIR) + "/areaedit.txt", std::ios::trunc);
                af << "uid,id,cx,cy,target,effectid,useeffectid,dur,etype,erate,intype,inrate,inbuf,outtype,outrate,outbuf,raw5a0,raw740\n";
            }
            af << obj->m_uniqueID << "," << obj->m_objectID << "," << (tr.origin.x + tr.size.width * 0.5f) << "," << (tr.origin.y + tr.size.height * 0.5f) << "," << e->m_targetGroupID << ",";
            if (auto* en = geode::cast::typeinfo_cast<EnterEffectObject*>(obj))
                af << en->m_effectID << "," << (en->m_useEffectID ? 1 : 0) << "," << e->m_duration << "," << (int)e->m_easingType << "," << e->m_easingRate << "," << (int)en->m_easingInType << ","
                   << en->m_easingInRate << "," << en->m_easingInBuffer << "," << (int)en->m_easingOutType << "," << en->m_easingOutRate << "," << en->m_easingOutBuffer << ",";
            else
                af << "-1,-1," << e->m_duration << ",0,0,0,0,0,0,0,0,";
            const char* b = reinterpret_cast<const char*>(obj);
            char buf[16];
            for (int off = 0x5a0; off <= 0x5d0; off += 4) {
                std::snprintf(buf, sizeof(buf), "%08x", *reinterpret_cast<const unsigned*>(b + off));
                af << (off == 0x5a0 ? "" : ":") << buf;
            }
            af << ",";
            for (int off = 0x740; off <= 0x800; off += 4) {
                std::snprintf(buf, sizeof(buf), "%08x", *reinterpret_cast<const unsigned*>(b + off));
                af << (off == 0x740 ? "" : ":") << buf;
            }
            af << "\n";
        }
    }
    log::info("trigext: {} trigger objects of {} effect objects", n, nE);
#endif
}

inline void writeAreaTargets(GJBaseGameLayer* l) {
    static GJBaseGameLayer* s_done = nullptr;
    if (s_done == l) return;
    s_done = l;

#ifdef GEODE_IS_WINDOWS
    {
        std::ofstream tf(std::string(DATA_DIR) + "/areatargets.txt", std::ios::trunc);
        tf << "# T trig index | A i uids | D i parent:kids ...\n";
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj || obj->m_objectID < 3006 || obj->m_objectID > 3010) continue;

            char* ob = reinterpret_cast<char*>(obj);
            const unsigned key = ((unsigned)(unsigned char)ob[0x739] + ((unsigned)(unsigned char)ob[0x738] + 10u) * 10u) * 1000000u + (unsigned)*reinterpret_cast<int*>(ob + 0x5c8);
            tf << "T " << obj->m_uniqueID << " " << key << " " << obj->m_objectID << "\n";
        }

        size_t mapRows = 0;
        for (const auto& [key, range] : l->m_targetGroups) {
            if (mapRows++ == 100000) break;
            tf << "M " << static_cast<unsigned>(key) << " " << range.first << " " << range.second << "\n";
        }
        {
            std::string lx = "X", lk = "K", lp = "P";
            for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
                if (!obj) continue;
                const char* ob = reinterpret_cast<const char*>(obj);
                if (ob[0x2c8]) lx += " " + std::to_string(obj->m_uniqueID);
                if (ob[0x520]) lk += " " + std::to_string(obj->m_uniqueID);
                if (ob[0x305]) lp += " " + std::to_string(obj->m_uniqueID);
            }
            tf << lx << "\n" << lk << "\n" << lp << "\n";
        }
        auto* arr = l->m_targetGroupsArray;
        tf << "# targetGroupsArray " << (arr ? (int)arr->count() : -1) << " elements\n";
        for (unsigned i = 0; arr && i < arr->count(); ++i) {
            cocos2d::CCObject* o = arr->objectAtIndex(i);
            if (auto* a = geode::cast::typeinfo_cast<cocos2d::CCArray*>(o)) {
                tf << "A " << i;
                for (unsigned k = 0; k < a->count(); ++k)
                    if (auto* g = static_cast<GameObject*>(a->objectAtIndex(k))) tf << " " << g->m_uniqueID;
                tf << "\n";
            } else if (auto* d = geode::cast::typeinfo_cast<cocos2d::CCDictionary*>(o)) {
                tf << "D " << i;
                if (auto* keys = d->allKeys()) {
                    for (unsigned q = 0; q < keys->count(); ++q) {
                        auto* ki = geode::cast::typeinfo_cast<cocos2d::CCInteger*>(keys->objectAtIndex(q));
                        if (!ki) continue;
                        const int key = ki->getValue();
                        tf << " " << key << ":";
                        auto* kids = geode::cast::typeinfo_cast<cocos2d::CCArray*>(d->objectForKey(key));
                        if (kids)
                            for (unsigned k = 0; k < kids->count(); ++k) {
                                if (auto* g = static_cast<GameObject*>(kids->objectAtIndex(k))) tf << (k ? "," : "") << g->m_uniqueID;
                            }
                    }
                }
                tf << "\n";
            } else {
                tf << "? " << i << "\n";
            }
        }
    }
#endif
}

inline std::atomic<bool> g_levelFlagsWritten{false};
inline bool g_layerWasReset = false;
inline std::string levelFlagsOnDisk(const std::string& path) {
    std::ostringstream s;
    if (std::ifstream in(path); in) s << in.rdbuf();
    return s.str();
}
inline void writeLevelFlags(GJBaseGameLayer* l) {
    const int ls22 = l->m_levelSettings ? (l->m_levelSettings->m_enable22Changes ? 1 : 0) : -1;
    const int p22a = l->m_player1 ? (l->m_player1->m_enable22Changes ? 1 : 0) : -1;
    const int p22b = l->m_player2 ? (l->m_player2->m_enable22Changes ? 1 : 0) : -1;
    std::ostringstream body;
    body << "enable22Changes=" << ls22 << "\nplayer1Enable22Changes=" << p22a << "\nplayer2Enable22Changes=" << p22b
         << "\nspawnGroupBySource=" << (l->m_enable22Changes ? 1 : 0) << "\n";

    const std::string path = std::string(DATA_DIR) + "/levelflags.txt";
    if (levelFlagsOnDisk(path) != body.str()) {
        g_levelFlagsWritten = false;
        std::ofstream(path, std::ios::trunc) << body.str();
        if (levelFlagsOnDisk(path) != body.str()) {
            std::error_code ec;
            std::filesystem::remove(path, ec);
            writeResult(std::string("levelflags: WRITE FAILED - the file does not hold this layer's values and is not given to the solver")
                        + (ec ? " (it could not be removed either)" : ""));
            return;
        }
        log::info("levelflags: enable22Changes={} player1={} player2={} spawnGroupBySource={}", ls22, p22a, p22b, (int)l->m_enable22Changes);
    }
    g_levelFlagsWritten = true;
}

inline void buildPois(GJBaseGameLayer* l, bool obbNoLatch = false, bool areaTargets = false) {
    g_pois.clear();
    g_hazards.clear();
    g_solids.clear();
    g_coins.clear();
    g_hasRotGameplay = false;
    if (!l || !l->m_objects) return;
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj) continue;

        if (obj->m_objectID == 142 || obj->m_objectID == 1329) {
            auto p = obj->getPosition();

            const float hw = obj->getObjectRect().size.width * 0.5f;
            g_coins.push_back({p.x, p.y, obj->m_objectID, false, obj->m_uniqueID, hw});

            {
                char cb[160];
                snprintf(cb, sizeof(cb),
                         "coinstate: uid=%d id=%d at (%.1f,%.1f) disabled=%d tempdisabled=%d",
                         obj->m_uniqueID, obj->m_objectID, p.x, p.y,
                         obj->m_isGroupDisabled ? 1 : 0,
                         obj->m_isGroupDisabledTemp ? 1 : 0);
                writeResult(cb);
            }
        }
        if (obj->m_objectID == 2900) g_hasRotGameplay = true;

        if (obj->m_objectType == GameObjectType::Hazard) {
            auto p = obj->getPosition();
            g_hazards.push_back({p.x, p.y, obj->m_objectID});
        } else if (obj->m_objectType == GameObjectType::Solid) {
            auto p = obj->getPosition();
            g_solids.push_back({p.x, p.y, obj->m_objectID});
        }

        if (g_gateTrace && obj->m_groupCount > 0
            && (obj->m_objectType == GameObjectType::Solid
                || obj->m_objectType == GameObjectType::Hazard)) {
            auto p = obj->getPosition();
            if (p.x >= g_gateX0 && p.x <= g_gateX1) g_gateObjs.push_back(obj);
        }
        switch (obj->m_objectType) {
            case GameObjectType::YellowJumpRing:
            case GameObjectType::PinkJumpRing:
            case GameObjectType::GravityRing:
            case GameObjectType::GreenRing:
            case GameObjectType::RedJumpRing:
            case GameObjectType::CustomRing:
            case GameObjectType::DashRing:
            case GameObjectType::GravityDashRing:
            case GameObjectType::DropRing:
            case GameObjectType::SpiderOrb:
            case GameObjectType::TeleportOrb: {
                auto p = obj->getPosition();
                bool dash = (obj->m_objectType == GameObjectType::DashRing
                          || obj->m_objectType == GameObjectType::GravityDashRing);
                g_pois.push_back({p.x, p.y, obj->m_objectID, dash});
                break;
            }
            default:
                break;
        }
    }
    std::sort(g_pois.begin(), g_pois.end(),
        [](const Poi& a, const Poi& b) { return a.x < b.x; });
    auto byX = [](const Obj& a, const Obj& b) { return a.x < b.x; };
    std::sort(g_hazards.begin(), g_hazards.end(), byX);
    std::sort(g_solids.begin(), g_solids.end(), byX);

    std::sort(g_coins.begin(), g_coins.end(), [](const Poi& a, const Poi& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });
    g_coinPickupTick.assign(g_coins.size(), -1);
    g_coinGdTick.assign(g_coins.size(), -1);
    g_coinBest = 0;
    g_coinGdUnmatched = 0;

    g_coinMoveX.assign(g_coins.size(), -1e9f);
    g_coinObjs.assign(g_coins.size(), nullptr);
    g_coinPosLog.assign(g_coins.size(), {});
    if (!g_coins.empty()) {
        std::vector<std::vector<int>> coinGroups(g_coins.size());
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj || (obj->m_objectID != 142 && obj->m_objectID != 1329)) continue;
            for (size_t i = 0; i < g_coins.size(); ++i)
                if (g_coins[i].uid == obj->m_uniqueID) g_coinObjs[i] = obj;
            if (obj->m_groupCount <= 0 || !obj->m_groups) continue;
            for (size_t i = 0; i < g_coins.size(); ++i)
                if (g_coins[i].uid == obj->m_uniqueID) {
                    const int ng = std::min((int)obj->m_groupCount, 10);
                    for (int k = 0; k < ng; ++k) coinGroups[i].push_back((int)(*obj->m_groups)[k]);
                }
        }
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj || obj->m_objectID != 901) continue;
            auto* e = geode::cast::typeinfo_cast<EffectGameObject*>(obj);
            if (!e || e->m_targetGroupID <= 0 || e->m_isSpawnTriggered) continue;
            for (size_t i = 0; i < g_coins.size(); ++i)
                for (const int g : coinGroups[i])
                    if (g == e->m_targetGroupID)
                        g_coinMoveX[i] = std::max(g_coinMoveX[i], obj->getPositionX());
        }
        for (size_t i = 0; i < g_coins.size(); ++i)
            if (g_coinMoveX[i] > -1e8f) {
                char mb[128];
                snprintf(mb, sizeof(mb), "coinmove: coin %zu uid=%d is moved by a Move up to x=%.0f",
                         i, g_coins[i].uid, (double)g_coinMoveX[i]);
                writeResult(mb);
            }
    }
    g_levelMaxX = 0;
    g_endTriggers = 0;
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj) continue;
        g_levelMaxX = std::max(g_levelMaxX, obj->getPositionX());
        if (obj->m_objectID == 3600) ++g_endTriggers;
    }
    g_levelMaxX = std::max(g_levelMaxX, g_dropMaxX);
    if (g_endTriggers > 0) {
        char eb[128];
        snprintf(eb, sizeof(eb), "endtrigger: %d End trigger(s) (id 3600) in the level - GD can "
                 "finish it short of the end portal", g_endTriggers);
        writeResult(eb);
    }
    log::info("solver: levelMaxX={}", g_levelMaxX);
    g_goalX = (l->m_endPortal) ? l->m_endPortal->getPositionX() : 0.f;
    log::info("solver: goalX={} (endPortal), levelMaxX={}", g_goalX, g_levelMaxX);
    log::info("solver: {} orbs, {} hazards, {} solids, {} coins extracted",
        g_pois.size(), g_hazards.size(), g_solids.size(), g_coins.size());
    std::ofstream pf(std::string(DATA_DIR) + "/pois.txt", std::ios::trunc);
    for (auto& p : g_pois) pf << p.x << "," << p.y << "\n";

    std::ofstream of(std::string(DATA_DIR) + "/objects.txt", std::ios::trunc);
    for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
        if (!obj) continue;
        auto p = obj->getPosition();
        of << obj->m_objectID << "," << (int)obj->m_objectType
           << "," << p.x << "," << p.y << "\n";
    }
    {

        g_objRectsText = objRectsText(l);
        g_objRectsLayer = l;
        std::ofstream rf(std::string(DATA_DIR) + "/objrects.txt", std::ios::trunc);
        rf.write(g_objRectsText.data(), (std::streamsize)g_objRectsText.size());
    }

    {
        std::ofstream bf(std::string(DATA_DIR) + "/obb.txt", std::ios::trunc);
        bf.precision(g_exportDigits);

        bf << "uid,id,type,cx,cy,rot,x0,y0,x1,y1,x2,y2,x3,y3,oob\n";
        long long n = 0;
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj) continue;
            const float rot = obj->getRotation();
            const float m = std::fabs(std::fmod(rot, 90.f));
            if (m < 0.5f || m > 89.5f) continue;

            OBB2D* const box0 = obj->m_orientedBox;
            const bool latch0 = obj->m_shouldUseOuterOb;
            const bool boxDirty0 = obj->m_isOrientedBoxDirty;
            const bool rectDirty0 = obj->m_isObjectRectDirty;
            const cocos2d::CCRect rect0 = obj->m_objectRect;
            auto* ob = obj->getOrientedBox();
            if (ob) {
                auto p = obj->getPosition();
                bf << obj->m_uniqueID << "," << obj->m_objectID << ","
                   << (int)obj->m_objectType << "," << p.x << "," << p.y << ","
                   << rot;
                for (int i = 0; i < 4; ++i)
                    bf << "," << ob->m_corners[i].x << "," << ob->m_corners[i].y;
                bf << "," << ((obbNoLatch ? latch0 : obj->m_shouldUseOuterOb) ? 1 : 0) << "\n";
                ++n;
            }
            if (obbNoLatch) {
                obj->m_shouldUseOuterOb = latch0;
                obj->m_isOrientedBoxDirty = boxDirty0;
                obj->m_isObjectRectDirty = rectDirty0;
                obj->m_objectRect = rect0;
                if (!box0 && obj->m_orientedBox) {
                    obj->m_orientedBox->release();
                    obj->m_orientedBox = nullptr;
                }
            }
        }
        log::info("obb: {} rotated objects", n);
    }

    {
        std::ofstream ff(std::string(DATA_DIR) + "/forceblocks.txt",
                         std::ios::trunc);
        ff << "uid,id,type,cx,cy,rot,scalex,scaley,radius,rectw,recth,"
              "force,minforce,maxforce,relative,range,forceid\n";
        long long n = 0;
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            auto* fb = geode::cast::typeinfo_cast<ForceBlockGameObject*>(obj);
            if (!fb) continue;
            const auto p = fb->getPosition();
            const auto r = fb->getObjectRect();
            ff << fb->m_uniqueID << "," << fb->m_objectID << ","
               << (int)fb->m_objectType << "," << p.x << "," << p.y << ","
               << fb->getRotation() << "," << fb->m_scaleX << ","
               << fb->m_scaleY << "," << fb->m_objectRadius << ","
               << r.size.width << "," << r.size.height << ","
               << fb->m_force << "," << fb->m_minForce << ","
               << fb->m_maxForce << "," << (fb->m_relativeForce ? 1 : 0) << ","
               << (fb->m_forceRange ? 1 : 0) << "," << fb->m_forceID << "\n";
            ++n;
        }
        log::info("forceblocks: {} force blocks", n);
    }

    {
        std::ofstream tf(std::string(DATA_DIR) + "/triggers.txt", std::ios::trunc);
        tf << "uid,id,cx,cy,w,h,target,center,touch,spawn,dur,ox,oy,"
              "ease,erate,lockx,locky,grav,gravmod,"

              "deg,ord,chan,sord,sordd,t360,lockrot,"

              "sdelay,mvtgt,mvaxis,tmodctr,dirsnap,dirdist,dynmode,silent,togon,"

              "remap,item,item2,count,subcount,actgrp,thold,ttog,tdual,cmode,"
              "i1mode,i2mode,tgtmode,mod1,mod2,res1,res2,res3,tol,rnd1,rnd2,"
              "sgn1,sgn2,"

              "sponly,fyspd,fydel,fyoff,fymax,lockcamx,lockcamy,events,evextra,ctrobj,movemodx,movemody,advp,tplayer,resetremap,srange\n";

        std::ofstream gf(std::string(DATA_DIR) + "/objgroups.txt", std::ios::trunc);
        gf << "uid,groups\n";

        std::ofstream itf(std::string(DATA_DIR) + "/items.txt", std::ios::trunc);
        itf << "uid,id,cx,cy,w,h,item,points,pickup,toggle,subcount\n";
        long long nItem = 0;

        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj) continue;
            log::info("offsets: GameObject::m_isGroupDisabled=+{:#x} "
                      "m_isGroupDisabledTemp=+{:#x}",
                      (size_t)(reinterpret_cast<char const*>(&obj->m_isGroupDisabled)
                               - reinterpret_cast<char const*>(obj)),
                      (size_t)(reinterpret_cast<char const*>(&obj->m_isGroupDisabledTemp)
                               - reinterpret_cast<char const*>(obj)));
            break;
        }
        long long nTrig = 0, nGrp = 0;
        bool hasOrderedSpawn = false;
        std::array<bool, 10000> seenGroup{};
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj) continue;
            if (obj->m_groupCount > 0 && obj->m_groups) {
                gf << obj->m_uniqueID;
                const int ng = std::min((int)obj->m_groupCount, 10);
                for (int i = 0; i < ng; ++i) {
                    const int group = (*obj->m_groups)[i];
                    gf << " " << group;
                    if (group >= 0 && group < (int)seenGroup.size()) seenGroup[group] = true;
                }
                gf << "\n";
                ++nGrp;
            }
            auto* e = geode::cast::typeinfo_cast<EffectGameObject*>(obj);

            if (e && e->m_targetGroupID == 0
                && (e->m_collectibleIsPickupItem || e->m_itemID != 0)) {
                auto ir = obj->getObjectRect();
                itf << obj->m_uniqueID << "," << obj->m_objectID << ","
                    << (ir.origin.x + ir.size.width * 0.5f) << ","
                    << (ir.origin.y + ir.size.height * 0.5f) << ","
                    << ir.size.width << "," << ir.size.height << ","
                    << e->m_itemID << "," << e->m_collectiblePoints << ","
                    << (e->m_collectibleIsPickupItem ? 1 : 0) << ","
                    << (e->m_collectibleIsToggleTrigger ? 1 : 0) << ","
                    << (e->m_subtractCount ? 1 : 0) << "\n";
                ++nItem;
            }
            if (!e || e->m_targetGroupID == 0) continue;
            auto tr = obj->getObjectRect();

            auto* spawn = geode::cast::typeinfo_cast<SpawnTriggerGameObject*>(obj);
            if (spawn && spawn->m_spawnOrdered) hasOrderedSpawn = true;
            const float sdelay = spawn ? spawn->m_spawnDelay : e->m_spawnTriggerDelay;
            const float srange = spawn ? spawn->m_delayRange : 0.f;
            const int oldPrecision = (int)tf.precision();
            const int delayPrecision = srange != 0.f ? std::numeric_limits<float>::max_digits10 : oldPrecision;
            tf << obj->m_uniqueID << "," << obj->m_objectID << ","
               << (tr.origin.x + tr.size.width * 0.5f) << ","
               << (tr.origin.y + tr.size.height * 0.5f) << ","
               << tr.size.width << "," << tr.size.height << ","
               << e->m_targetGroupID << "," << e->m_centerGroupID << ","
               << (e->m_isTouchTriggered ? 1 : 0) << ","
               << (e->m_isSpawnTriggered ? 1 : 0) << ","
               << e->m_duration << "," << e->m_moveOffset.x << ","
               << e->m_moveOffset.y << ","

               << (int)e->m_easingType << "," << e->m_easingRate << ","
               << (e->m_lockToPlayerX ? 1 : 0) << ","
               << (e->m_lockToPlayerY ? 1 : 0) << ","

               << e->m_gravityValue << "," << e->m_gravityMod << ","
               << e->m_rotationDegrees << "," << e->m_ordValue << ","
               << e->m_channelValue << "," << e->m_spawnOrder << ","
               << (e->m_spawnOrdered ? 1 : 0) << ","
               << e->m_times360 << ","
               << (e->m_lockObjectRotation ? 1 : 0) << ","
               << std::setprecision(delayPrecision) << sdelay << std::setprecision(oldPrecision) << ","
               << (e->m_useMoveTarget ? 1 : 0) << ","
               << (int)e->m_moveTargetMode << ","
               << e->m_targetModCenterID << ","
               << (e->m_isDirectionFollowSnap360 ? 1 : 0) << ","
               << e->m_directionModeDistance << ","
               << (e->m_isDynamicMode ? 1 : 0) << ","
               << (e->m_isSilent ? 1 : 0) << ","

               << (obj->m_objectID == 1049 ? (e->m_activateGroup ? 1 : 0) : -1) << ",";
            {
                std::string rm;
                if (spawn) {
                    for (auto const& c : spawn->m_remapObjects) {
                        if (!rm.empty()) rm += ";";
                        rm += std::to_string(c.m_groupID) + ":"
                            + std::to_string(c.m_oldGroupID) + ":"
                            + std::to_string(c.m_chance) + ":"
                            + std::to_string(c.m_unk00c);
                    }
                }
                tf << (rm.empty() ? std::string("-") : rm) << ",";
            }
            {

                int cnt = -1, cmode = -1;
                if (auto* c = geode::cast::typeinfo_cast<CountTriggerGameObject*>(obj)) {
                    cnt = c->m_pickupCount;
                    cmode = c->m_pickupTriggerMode;
                }
                tf << e->m_itemID << "," << e->m_itemID2 << "," << cnt << ","
                   << (e->m_subtractCount ? 1 : 0) << ","
                   << (e->m_activateGroup ? 1 : 0) << ","
                   << (e->m_touchHoldMode ? 1 : 0) << ","
                   << (int)e->m_touchToggleMode << ","
                   << (e->m_isDualMode ? 1 : 0) << "," << cmode;
                if (auto* it = geode::cast::typeinfo_cast<ItemTriggerGameObject*>(obj))
                    tf << "," << it->m_item1Mode << "," << it->m_item2Mode << ","
                       << it->m_targetItemMode << "," << it->m_mod1 << ","
                       << it->m_mod2 << "," << it->m_resultType1 << ","
                       << it->m_resultType2 << "," << it->m_resultType3 << ","
                       << it->m_tolerance << "," << it->m_roundType1 << ","
                       << it->m_roundType2 << "," << it->m_signType1 << ","
                       << it->m_signType2;
                else
                    tf << ",-1,-1,-1,0,0,-1,-1,-1,0,-1,-1,-1,-1";
                auto* ring = geode::cast::typeinfo_cast<RingObject*>(obj);
                tf << "," << ((ring && ring->m_isSpawnOnly) ? 1 : 0) << ","
                   << e->m_followYSpeed << "," << e->m_followYDelay << ","
                   << e->m_followYOffset << "," << e->m_followYMaxSpeed << ","
                   << (e->m_lockToCameraX ? 1 : 0) << "," << (e->m_lockToCameraY ? 1 : 0);
                {
                    std::string evs, evx = "0:0";
                    if (auto* ev = geode::cast::typeinfo_cast<EventLinkTrigger*>(obj)) {
                        for (const int id : ev->m_eventIDs) evs += (evs.empty() ? "" : ";") + std::to_string(id);
                        evx = std::to_string(ev->m_extraID) + ":" + std::to_string(ev->m_extraID2);
                    }
                    tf << "," << (evs.empty() ? "-" : evs) << "," << evx;
                }
                {
                    int ctr = 0;
                    if (e->m_centerGroupID > 0) {
                        ctr = -1;
                        GameObject* m = nullptr;
#if GEODE_COMP_GD_VERSION >= 22090

                        if (l->m_parentGroupsDict)
                            if (auto* pa = static_cast<cocos2d::CCArray*>(l->m_parentGroupsDict->objectForKey(e->m_centerGroupID));
                                pa && pa->count() > 0)
                                m = static_cast<GameObject*>(pa->objectAtIndex(0));
#else

                        if (l->m_parentGroupsDict)
                            m = static_cast<GameObject*>(l->m_parentGroupsDict->objectForKey(e->m_centerGroupID));
#endif
                        if (!m)
                            if (auto* g = l->getGroup(e->m_centerGroupID); g && g->count() == 1)
                                m = static_cast<GameObject*>(g->objectAtIndex(0));
                        if (m) ctr = m->m_uniqueID;
                    }
                    std::string advp = "-";
                    if (auto* af = geode::cast::typeinfo_cast<AdvancedFollowTriggerObject*>(obj)) {
                        const LentGroups lent(obj, [](const std::string& s) { writeResult(s); });
                        const std::string ss = af->getSaveString(l);
                        advp.clear();
                        for (size_t p = 0; p < ss.size();) {
                            const size_t c1 = ss.find(',', p);
                            if (c1 == std::string::npos) break;
                            size_t c2 = ss.find(',', c1 + 1);
                            if (c2 == std::string::npos) c2 = ss.size();
                            if (!advp.empty()) advp += "|";
                            std::string val = ss.substr(c1 + 1, c2 - c1 - 1);

                            if (ss.compare(p, c1 - p, "57") == 0 && c1 - p == 2) {
                                val.clear();
                                for (int gi = 0; gi < std::min((int)obj->m_groupCount, 10); ++gi) val += (val.empty() ? "" : ".") + std::to_string((int)lent.words[gi]);
                                if (val.empty()) val = "-";
                            }
                            advp += ss.substr(p, c1 - p) + "=" + val;
                            p = c2 + 1;
                        }
                        if (advp.empty()) advp = "-";
                    }

                    tf << "," << ctr << "," << e->m_moveModX << "," << e->m_moveModY << "," << advp << (advp != "-" ? "|" : "") << "," << (int)e->m_touchPlayerMode
                       << "," << (spawn ? (int)spawn->m_resetRemap : -1)
                       << "," << std::setprecision(delayPrecision) << srange << std::setprecision(oldPrecision) << "\n";
                }
            }
            ++nTrig;
        }
        for (const auto& gr : g_dropGroupRows) { gf << gr.first << ' ' << gr.second << "\n"; ++nGrp; }
        if (hasOrderedSpawn) {

            gf << std::setprecision(std::numeric_limits<float>::max_digits10);
            for (int group = 0; group < (int)seenGroup.size(); ++group) {
                if (!seenGroup[group]) continue;
                gf << "#spawnorder " << group;
                if (auto* objects = l->getGroup(group)) {
                    for (auto* obj : CCArrayExt<GameObject*>(objects)) {
                        if (!obj) break;

                        bool eligible = false;
                        if (obj->m_classType == GameObjectClassType::Effect) eligible = obj->isSpawnableTrigger();
                        else if (obj->m_objectID == 2065) {
                            if (auto* animated = geode::cast::typeinfo_cast<EnhancedGameObject*>(obj))
                                eligible = animated->m_animateOnTrigger;
                        }
                        if (eligible) gf << ' ' << obj->m_uniqueID << ' ' << obj->getPosition().x;
                    }
                }
                gf << '\n';
            }
        }
        log::info("triggers: {} triggers with a target, {} grouped objects, "
                  "{} pickups", nTrig, nGrp, nItem);
    }

    {
        std::ofstream rf(std::string(DATA_DIR) + "/rotgameplay.txt",
                         std::ios::trunc);

        rf << "uid,id,cx,cy,chan,ord,sord,sordd,spx,target,"
              "chanChanged,swarm,chanOnly,swch\n";
        long long n = 0;
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj || (obj->m_objectID != 2900 && obj->m_objectID != 2899))
                continue;
            auto* e = geode::cast::typeinfo_cast<EffectGameObject*>(obj);
            if (!e) continue;
            auto tr = obj->getObjectRect();
            rf << obj->m_uniqueID << "," << obj->m_objectID << ","
               << (tr.origin.x + tr.size.width * 0.5f) << ","
               << (tr.origin.y + tr.size.height * 0.5f) << ","
               << e->m_channelValue << "," << e->m_ordValue << ","
               << e->m_spawnOrder << "," << (e->m_spawnOrdered ? 1 : 0) << ","
               << e->m_spawnXPosition << "," << e->m_targetGroupID << ","
               << (e->m_channelChanged ? 1 : 0) << ",";
            if (auto* r = geode::cast::typeinfo_cast<RotateGameplayGameObject*>(obj))
                rf << (r->m_changeChannel ? 1 : 0) << ","
                   << (r->m_channelOnly ? 1 : 0) << ","
                   << r->m_targetChannelID << "\n";
            else

                rf << "-,-,-\n";
            ++n;
        }
        if (n) log::info("rotgameplay: {} rotation-gameplay objects", n);
    }

    {
        std::ofstream af(std::string(DATA_DIR) + "/areas.txt", std::ios::trunc);
        af << "uid,id,cx,cy,target,special,raw614,center,dirType,xy,inbound,twoDir,len,lenV,off,offV,offY,offYV,"
              "modFront,modBack,deadzone,moveDist,moveDistV,angle,angleV,moveX,moveXV,moveY,moveYV,relative,"
              "relFade,eInType,eInRate,eInBuf,eOut,eOutType,eOutRate,eOutBuf,dur,scaleX,scaleXV,scaleY,scaleYV,"
              "rot,rotV\n";
        long long n = 0;
        for (auto* obj : CCArrayExt<GameObject*>(l->m_objects)) {
            if (!obj || obj->m_objectID < 3006 || obj->m_objectID > 3010) continue;
            auto* e = geode::cast::typeinfo_cast<EnterEffectObject*>(obj);
            if (!e) continue;
            auto tr = obj->getObjectRect();
            af << obj->m_uniqueID << "," << obj->m_objectID << ","
               << (tr.origin.x + tr.size.width * 0.5f) << "," << (tr.origin.y + tr.size.height * 0.5f) << ","
               << e->m_targetGroupID << "," << e->m_specialTarget << ","
               << *reinterpret_cast<int*>(reinterpret_cast<char*>(e) + gdoff::kEffSpecialTarget) << "," << e->m_centerGroupID << ","
               << e->m_directionType << "," << (e->m_xyMode ? 1 : 0) << "," << (e->m_inbound ? 1 : 0) << ","
               << (e->m_twoDirections ? 1 : 0) << "," << e->m_length << "," << e->m_lengthVariance << ","
               << e->m_offset << "," << e->m_offsetVariance << "," << e->m_offsetY << "," << e->m_offsetYVariance
               << "," << e->m_modFront << "," << e->m_modBack << "," << e->m_deadzone << "," << e->m_moveDistance
               << "," << e->m_moveDistanceVariance << "," << e->m_moveAngle << "," << e->m_moveAngleVariance << ","
               << e->m_moveX << "," << e->m_moveXVariance << "," << e->m_moveY << "," << e->m_moveYVariance << ","
               << (e->m_relative ? 1 : 0) << "," << e->m_relativeFade << "," << (int)e->m_easingInType << ","
               << e->m_easingInRate << "," << e->m_easingInBuffer << "," << (e->m_easeOutEnabled ? 1 : 0) << ","
               << (int)e->m_easingOutType << "," << e->m_easingOutRate << "," << e->m_easingOutBuffer << ","
               << e->m_duration << "," << e->m_areaScaleX << "," << e->m_areaScaleXVariance << ","
               << e->m_areaScaleY << "," << e->m_areaScaleYVariance << "," << e->m_areaRotation << ","
               << e->m_areaRotationVariance << "\n";
            ++n;
        }
        if (n) log::info("areas: {} area triggers", n);
    }
    if (areaTargets) writeAreaTargets(l);

    if (auto* ls = l->m_levelSettings) {
        std::ofstream sf(std::string(DATA_DIR) + "/levelsettings.txt",
                         std::ios::trunc);
        sf << "fixRadiusCollision=" << (ls->m_fixRadiusCollision ? 1 : 0)
           << "\nfixGravityBug=" << (ls->m_fixGravityBug ? 1 : 0)
           << "\nfixNegativeScale=" << (ls->m_fixNegativeScale ? 1 : 0)
           << "\nfixRobotJump=" << (ls->m_fixRobotJump ? 1 : 0)
           << "\nenableImpulseFix=" << (ls->m_enableImpulseFix ? 1 : 0)
           << "\ndynamicLevelHeight=" << (ls->m_dynamicLevelHeight ? 1 : 0)
           << "\nplatformerMode=" << (ls->m_platformerMode ? 1 : 0)
           << "\nreverseGameplay=" << (ls->m_reverseGameplay ? 1 : 0)
           << "\n";

        if (g_levelReverseSync >= 0) sf << "reverseSync=" << g_levelReverseSync << "\n";

        sf.precision(9);
        sf << "endPortalX=" << (l->m_endPortal ? l->m_endPortal->getPositionX() : 0.f)
           << "\nendPortalFlipX=" << ((l->m_endPortal && l->m_endPortal->m_flippedX) ? 1 : 0)
           << "\nendTriggers=" << g_endTriggers
           << "\n";

        if (ls->m_twoPlayerMode) sf << "twoPlayer=1\n";

        if (ls->m_enablePlayerSqueeze) sf << "enablePlayerSqueeze=1\n";
        g_levelTwoPlayer = ls->m_twoPlayerMode;
        log::info("levelsettings: fixRadiusCollision={} platformer={} "
                  "reverse={}", (int)ls->m_fixRadiusCollision,
                  (int)ls->m_platformerMode, (int)ls->m_reverseGameplay);
    }
}

inline long long g_deathsP1 = 0, g_deathsP2 = 0, g_deathsOther = 0;

inline long long g_anticheatCalls = 0;

inline long long g_killTick = -1;
inline int g_killUid = -1;

inline std::string g_selfKillWhy, g_killSelf;

inline int g_killAttempt = -1;

inline std::string g_killGroups;
inline float g_killX = 0.f, g_killY = 0.f;
inline float g_killPy = 0.f;

inline long long g_lastDeathTick = 0;
inline long long g_lastGroundGap = 0;
inline long long g_injThisAttempt = 0;
inline long long g_injAtDeath = 0;

namespace ckpttrace {
inline bool g_on = false;
inline int g_lastTry = -1;

inline int g_lastTimeout = -1;
inline long long g_flagLines = 0;
constexpr long long kFlagCap = 5000;

}

}
