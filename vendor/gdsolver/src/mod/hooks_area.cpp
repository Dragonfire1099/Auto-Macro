
#include "mod/playlayer_helpers.hpp"

using namespace p1;

namespace {

bool envActive() {
    return g_cfg.areaEnv && grouptrace::g_on && g_started && !g_sessionOver
           && !secsolve::g_active;
}

bool rotScaleVaries(EnterEffectInstance* inst) {
    using namespace areaenv;
    return fld<float>(inst, kLenV) != 0.f || fld<float>(inst, kOffV) != 0.f
           || fld<float>(inst, kOffYV) != 0.f || fld<float>(inst, kRotV) != 0.f
           || fld<float>(inst, kScaleXV) != 0.f || fld<float>(inst, kScaleYV) != 0.f;
}

#ifdef GEODE_IS_WINDOWS

void areaDumpRow(GJBaseGameLayer* l, cocos2d::CCArray* objects, EnterEffectInstance* inst, cocos2d::CCPoint position, int outerMin, int outerMax, int middleMin, int middleMax,
                 int startIndex, bool targetGroups, bool reset) {
    static std::ofstream f;
    static int s_level = -1;
    const int level = suite::active() ? suite::current() : 0;
    if (!f.is_open() || level != s_level) {
        if (f.is_open()) f.close();
        f.open(std::string(DATA_DIR) + (level ? "/areadump_" + std::to_string(level) + ".csv" : std::string("/areadump.csv")), std::ios::trunc);
        f << "attempt,tick,trig,posX,posY,p1x,p1y,p2x,p2y,layerX,layerY,zoom,camPX,camPY,nObj,outerMin,outerMax,middleMin,middleMax,startIndex,targetGroups,reset,len,off,modFront,modBack,deadzone,moveX,moveY,"
             "obj0uid,obj0realX,obj0realY,obj0x,obj0y\n";
        s_level = level;
    }
    using namespace areaenv;
    void* trig = fld<void*>(inst, kTrigger);
    const int trigUid = trig ? static_cast<GameObject*>(trig)->m_uniqueID : -1;
    const float zoom = *reinterpret_cast<const float*>(reinterpret_cast<const char*>(l) + gdoff::kLayerCameraZoom);
    f.precision(10);
    f << g_attempt << ',' << g_tick << ',' << trigUid << ',' << position.x << ',' << position.y << ','
      << (l->m_player1 ? l->m_player1->getPositionX() : -1.f) << ',' << (l->m_player1 ? l->m_player1->getPositionY() : -1.f) << ','
      << (l->m_player2 ? l->m_player2->getPositionX() : -1.f) << ',' << (l->m_player2 ? l->m_player2->getPositionY() : -1.f) << ','
      << (l->m_objectLayer ? l->m_objectLayer->getPositionX() : 0.f) << ',' << (l->m_objectLayer ? l->m_objectLayer->getPositionY() : 0.f) << ',' << zoom << ',' << *reinterpret_cast<const float*>(reinterpret_cast<const char*>(l) + 0x410) << ',' << *reinterpret_cast<const float*>(reinterpret_cast<const char*>(l) + 0x414) << ','
      << (objects ? (int)objects->count() : -1) << ',' << outerMin << ',' << outerMax << ',' << middleMin << ',' << middleMax << ',' << startIndex << ',' << (int)targetGroups << ',' << (int)reset << ','
      << fld<float>(inst, kLen) << ',' << fld<float>(inst, 0x18) << ',' << fld<float>(inst, kModFront) << ',' << fld<float>(inst, kModBack) << ',' << fld<float>(inst, kDeadzone) << ','
      << fld<float>(inst, kMoveX) << ',' << fld<float>(inst, kMoveY) << ',';
    GameObject* o0 = (objects && objects->count() > 0) ? static_cast<GameObject*>(objects->objectAtIndex(0)) : nullptr;
    if (o0) {
        const cocos2d::CCPoint rp = areaPos(o0);
        f << o0->m_uniqueID << ',' << rp.x << ',' << rp.y << ',' << o0->m_positionX << ',' << o0->m_positionY << '\n';
    } else {
        f << "-1,0,0,0,0\n";
    }
    f.flush();

    if (targetGroups && objects) {
        static std::ofstream g;
        static std::set<std::pair<int, int>> seen;
        static int s_levelK = -1;
        if (!g.is_open() || level != s_levelK) {
            if (g.is_open()) g.close();
            seen.clear();
            g.open(std::string(DATA_DIR) + (level ? "/areakids_" + std::to_string(level) + ".csv" : std::string("/areakids.csv")), std::ios::trunc);
            g << "trig,parent,px,py,nKids,kids\n";
            s_levelK = level;
        }
        auto* dicts = fld<cocos2d::CCArray*>(l, kLayerGroupDicts);
        const int gi = fld<int>(inst, kGroupIndex) + 1;
        auto* dict = (dicts && gi >= 0 && (unsigned)gi < dicts->count()) ? static_cast<cocos2d::CCDictionary*>(dicts->objectAtIndex(gi)) : nullptr;
        g.precision(10);
        for (unsigned i = 0; i < objects->count(); ++i) {
            auto* po = static_cast<GameObject*>(objects->objectAtIndex(i));
            if (!po || !seen.insert({trigUid, po->m_uniqueID}).second) continue;
            auto* kids = dict ? static_cast<cocos2d::CCArray*>(dict->objectForKey((intptr_t)fld<int>(po, kGroupKey))) : nullptr;
            g << trigUid << ',' << po->m_uniqueID << ',' << po->m_positionX << ',' << po->m_positionY << ',' << (kids ? (int)kids->count() : -1) << ',';
            if (kids)
                for (unsigned k = 0; k < kids->count(); ++k) {
                    auto* c = static_cast<GameObject*>(kids->objectAtIndex(k));
                    if (c) g << (k ? " " : "") << c->m_uniqueID;
                }
            g << '\n';
        }
        g.flush();
    }
}
#endif

#ifdef GEODE_IS_WINDOWS

std::ofstream& levelFile(std::ofstream& f, int& sLevel, const char* stem, const char* ext, const char* header) {
    const int level = suite::active() ? suite::current() : 0;
    if (!f.is_open() || level != sLevel) {
        if (f.is_open()) f.close();
        f.open(std::string(DATA_DIR) + "/" + stem + (level ? "_" + std::to_string(level) : std::string()) + ext, std::ios::trunc);
        f << header;
        sLevel = level;
    }
    return f;
}

#if GEODE_COMP_GD_VERSION >= 22091
void followRows(GJBaseGameLayer* l) {
    static std::ofstream f;
    static int s_level = -1;
    GJEffectManager* em = l->m_effectManager;
    if (!em) return;
    levelFile(f, s_level, "follow", ".csv", "attempt,tick,slot,uid,target,centre,leader,dx,dy,xmod,ymod,flag,lx,ly,lpx,lpy,lframe,frame\n");
    f.precision(10);
    static std::map<size_t, std::array<double, 2>> last;
    static int lastLevel = -1;
    if (lastLevel != s_level) { last.clear(); lastLevel = s_level; }
    const char* const eb = reinterpret_cast<const char*>(em);
    const char* const* b = *reinterpret_cast<const char* const* const*>(eb + gdoff::kEffMgrFollowNodes);
    const char* const* e = *reinterpret_cast<const char* const* const*>(eb + gdoff::kEffMgrFollowNodes + 8);
    if (!b || e < b || (size_t)(e - b) > 100000) return;
    auto mainObj = [&](int g) -> GameObject* {
        if (g <= 0) return nullptr;
        if (l->m_parentGroupsDict)
            if (auto* pa = static_cast<cocos2d::CCArray*>(l->m_parentGroupsDict->objectForKey(g)); pa && pa->count() > 0) return static_cast<GameObject*>(pa->objectAtIndex(0));
        if (auto* gr = l->getGroup(g); gr && gr->count() == 1) return static_cast<GameObject*>(gr->objectAtIndex(0));
        return nullptr;
    };
    size_t slot = 0;
    for (const char* const* it = b; it != e; ++it, ++slot) {
        const char* n = *it;
        if (!n) continue;
        const double dx = *reinterpret_cast<const double*>(n + gdoff::kNodeDeltaX), dy = *reinterpret_cast<const double*>(n + gdoff::kNodeDeltaY);
        auto lit = last.find(slot);
        if (lit == last.end()) { if (dx == 0.0 && dy == 0.0) continue; last[slot] = {dx, dy}; }
        else if (lit->second[0] == dx && lit->second[1] == dy) continue;
        else lit->second = {dx, dy};
        const int centre = *reinterpret_cast<const int*>(n + gdoff::kNodeCenter);
        GameObject* ld = mainObj(centre);
        auto* cmd = *reinterpret_cast<GroupCommandObject2* const*>(n + gdoff::kNodeCommand);
        const char* lb = reinterpret_cast<const char*>(ld);
        f << g_attempt << ',' << g_tick << ',' << slot << ',' << (cmd ? cmd->m_triggerUniqueID : -1) << ',' << (cmd ? cmd->m_targetGroupID : -1) << ',' << centre << ',' << (ld ? ld->m_uniqueID : -1) << ',' << dx << ',' << dy << ','
          << *reinterpret_cast<const double*>(n + gdoff::kNodeXMod) << ',' << *reinterpret_cast<const double*>(n + gdoff::kNodeYMod) << ',' << (int)*reinterpret_cast<const unsigned char*>(n + gdoff::kNodeFlag) << ','
          << (ld ? *reinterpret_cast<const double*>(lb + gdoff::kObjRealX) : 0.0) << ',' << (ld ? *reinterpret_cast<const double*>(lb + gdoff::kObjRealY) : 0.0) << ','
          << (ld ? *reinterpret_cast<const float*>(lb + gdoff::kObjLastX) : 0.f) << ',' << (ld ? *reinterpret_cast<const float*>(lb + gdoff::kObjLastY) : 0.f) << ',' << (ld ? *reinterpret_cast<const int*>(lb + gdoff::kObjLastFrame) : 0) << ','
          << *reinterpret_cast<const int*>(reinterpret_cast<const char*>(l) + gdoff::kLayerFrameCounter) << '\n';
    }
    f.flush();
}
#else
void followRows(GJBaseGameLayer*) {}
#endif

void areaVarSection(GJBaseGameLayer* l) {
    static std::ofstream f;
    static int s_level = -1, s_attempt = -1;
    levelFile(f, s_level, "areavar", ".txt", "");
    if (s_attempt == g_attempt) return;
    s_attempt = g_attempt;
    f.precision(10);
    f << "# attempt " << g_attempt << " tick " << g_tick << '\n';
    for (size_t i = 0; i < l->m_varianceValues.size(); ++i)
        if (l->m_varianceValues[i] != 0.f) f << "table " << i << ' ' << l->m_varianceValues[i] << '\n';
    if (l->m_objects)
        for (auto* o : CCArrayExt<GameObject*>(l->m_objects))
            if (o && o->m_varianceIndex != 0) f << "object " << o->m_uniqueID << ' ' << o->m_varianceIndex << '\n';
    f.flush();
}

void areaOrderRow(std::vector<EnterEffectInstance>* effects, GJAreaActionType type) {
    static std::ofstream f;
    static int s_level = -1;
    static std::map<const void*, std::vector<int>> last;
    static int s_lastLevel = -1;
    levelFile(f, s_level, "areaorder", ".txt", "");
    if (s_lastLevel != s_level) { last.clear(); s_lastLevel = s_level; }
    std::vector<int> ids;
    bool bad = false;
    for (size_t i = 0; i < effects->size(); ++i) {
        EnterEffectObject* o = (*effects)[i].m_gameObject;
        if (!o) { ids.push_back(-1); continue; }
        if (o->m_objectID < 3006 || o->m_objectID > 3010) { bad = true; ids.push_back(-1); continue; }
        ids.push_back(o->m_uniqueID);
    }
    auto& prev = last[effects];
    if (prev == ids) return;
    prev = ids;
    f << g_attempt << ' ' << g_tick << ' ' << (int)type << (bad ? " !" : "");
    for (int u : ids) f << ' ' << u;
    f << '\n';
    f.flush();
}
#endif
#ifndef GEODE_IS_WINDOWS

bool moveVaries(EnterEffectInstance* inst) {
    using namespace areaenv;
    return fld<float>(inst, kLenV) != 0.f || fld<float>(inst, kOffV) != 0.f
           || fld<float>(inst, kOffYV) != 0.f || fld<float>(inst, kDistV) != 0.f
           || fld<float>(inst, kAngleV) != 0.f || fld<float>(inst, kMoveXV) != 0.f
           || fld<float>(inst, kMoveYV) != 0.f;
}
#endif

}

class $modify(AreaEnvLayer, GJBaseGameLayer) {
    GDSOLVER_HOOK_GUARD()
#ifdef GEODE_IS_WINDOWS
    void processAreaMoveGroupAction(cocos2d::CCArray* objects, EnterEffectInstance* instance,
                                    cocos2d::CCPoint position, int outerMin, int outerMax,
                                    int middleMin, int middleMax, int startIndex,
                                    bool targetGroups, bool reset) {
        if (g_cfg.areaDump && g_started && !g_sessionOver && instance) {
            areaDumpRow(this, objects, instance, position, outerMin, outerMax, middleMin, middleMax, startIndex, targetGroups, reset);
        }
        const bool on = envActive() && instance
                        && areaenv::fld<void*>(instance, areaenv::kTrigger) != nullptr;
        if (on) {
            areaenv::g_act = areaenv::Action{true, this, instance,
                                             areaenv::fld<void*>(instance, areaenv::kTrigger),
                                             position, targetGroups};
        }
        GJBaseGameLayer::processAreaMoveGroupAction(objects, instance, position, outerMin,
                                                    outerMax, middleMin, middleMax, startIndex,
                                                    targetGroups, reset);
        if (on) {
            areaenv::settle();
            areaenv::g_act = areaenv::Action{};
        }
    }

    void processFollowActions() {
        GJBaseGameLayer::processFollowActions();
        if (g_cfg.follow && g_started && !g_sessionOver && !secsolve::g_active) followRows(this);
    }
    void processAreaEffects(std::vector<EnterEffectInstance>* effects, GJAreaActionType type, float dt, bool visibleFrame) {
        const bool on = g_started && !g_sessionOver && !secsolve::g_active && effects;
        if (on && g_cfg.areaVar) areaVarSection(this);
        GJBaseGameLayer::processAreaEffects(effects, type, dt, visibleFrame);
        if (on && g_cfg.areaOrder) areaOrderRow(effects, type);
    }

    bool resetAreaObjectValues(GameObject* object, bool update) {
        const bool r = GJBaseGameLayer::resetAreaObjectValues(object, update);
        if (areaenv::g_act.on && areaenv::g_act.l == this && areaenv::g_inMove == 0 && object)
            areaenv::onProcessed(object);
        return r;
    }

    void moveAreaObject(GameObject* object, float dx, float dy) {
        ++areaenv::g_inMove;
        GJBaseGameLayer::moveAreaObject(object, dx, dy);
        --areaenv::g_inMove;
        if (areaenv::g_act.on && areaenv::g_act.l == this && object)
            areaenv::onMove(object, dx, dy);
    }
#else

    void processAreaMoveGroupAction(cocos2d::CCArray* objects, EnterEffectInstance* instance,
                                    cocos2d::CCPoint position, int outerMin, int outerMax,
                                    int middleMin, int middleMax, int startIndex,
                                    bool targetGroups, bool reset) {
        if (envActive() && instance && objects && objects->count() > 0 && moveVaries(instance))
            ++areaenv::g_unenveloped;
        GJBaseGameLayer::processAreaMoveGroupAction(objects, instance, position, outerMin,
                                                    outerMax, middleMin, middleMax, startIndex,
                                                    targetGroups, reset);
    }
#endif

    void processAreaRotateGroupAction(cocos2d::CCArray* objects, EnterEffectInstance* instance,
                                      cocos2d::CCPoint position, int outerMin, int outerMax,
                                      int middleMin, int middleMax, int startIndex,
                                      bool targetGroups, bool reset) {
        if (envActive() && instance && objects && objects->count() > 0
            && rotScaleVaries(instance))
            ++areaenv::g_unenveloped;
        GJBaseGameLayer::processAreaRotateGroupAction(objects, instance, position, outerMin,
                                                      outerMax, middleMin, middleMax,
                                                      startIndex, targetGroups, reset);
    }

    void processAreaTransformGroupAction(cocos2d::CCArray* objects, EnterEffectInstance* instance,
                                         cocos2d::CCPoint position, int outerMin, int outerMax,
                                         int middleMin, int middleMax, int startIndex,
                                         bool targetGroups, bool reset) {
        if (envActive() && instance && objects && objects->count() > 0
            && rotScaleVaries(instance))
            ++areaenv::g_unenveloped;
        GJBaseGameLayer::processAreaTransformGroupAction(objects, instance, position, outerMin,
                                                         outerMax, middleMin, middleMax,
                                                         startIndex, targetGroups, reset);
    }
};
