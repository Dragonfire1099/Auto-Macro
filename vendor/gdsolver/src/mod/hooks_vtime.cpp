
#include "mod/playlayer_helpers.hpp"
#include "mod/replaystep.hpp"
#include <Geode/modify/CCActionManager.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <cstdlib>
#ifdef GEODE_IS_WINDOWS
#include <intrin.h>
#define GDS_RETURN_ADDRESS() _ReturnAddress()
#define GDS_RETURN_ADDRESS_SLOT() _AddressOfReturnAddress()
#else

#define GDS_RETURN_ADDRESS() __builtin_return_address(0)
#define GDS_RETURN_ADDRESS_SLOT() __builtin_frame_address(0)
#endif

using namespace p1;

class $modify(VTimeScheduler, cocos2d::CCScheduler) {
    GDSOLVER_HOOK_GUARD()
    void update(float dt) {
        if (botDriving()) {
            if (replaystep::active()) {
                dt = replaystep::feed(dt);
            } else {
                replaystep::reset();
                const float vt = vtimeNow();
                if (vt > 0.f) dt = vt;
            }
        }
        CCScheduler::update(dt);
    }
};

#ifdef GEODE_IS_WINDOWS
class $modify(RotDbgPlayer, PlayerObject) {
    GDSOLVER_HOOK_GUARD()
    void setRotation(float r) {
        if (g_rotDbg1 >= g_rotDbg0 && (long long)g_tick >= g_rotDbg0 && (long long)g_tick <= g_rotDbg1 && botDriving()
            && GJBaseGameLayer::get() && this == GJBaseGameLayer::get()->m_player1) {
            std::string trace;
            {
                const uintptr_t lo = (uintptr_t)geode::base::get(), hi = lo + 0x1000000;
                const uintptr_t* sp = (const uintptr_t*)GDS_RETURN_ADDRESS_SLOT();
                int found = 0;
                for (int i = 0; i < 200 && found < 10; ++i) {
                    const uintptr_t v = sp[i];
                    if (v >= lo && v < hi) { char q[40]; snprintf(q, sizeof(q), " %llx", (unsigned long long)(v - lo)); trace += q; ++found; }
                }
            }
            writeResult("rotdbg stack:" + trace);
            char b[200];
            snprintf(b, sizeof(b), "rotdbg: t=%lld setRotation(%.4f) was %.4f ra=base+0x%llx", (long long)g_tick, r, this->getRotation(),
                     (unsigned long long)((uintptr_t)GDS_RETURN_ADDRESS() - (uintptr_t)geode::base::get()));
            writeResult(b);
        }
        PlayerObject::setRotation(r);
    }
};

#endif

class $modify(CamRandLayer, GJBaseGameLayer) {
    GDSOLVER_HOOK_GUARD()
    void updateCamera(float dt) {
        if (g_camRand && botDriving()) std::srand((unsigned)(g_tick * 2654435761ull + 12345ull));
        GJBaseGameLayer::updateCamera(dt);
    }
};

class $modify(NodeDbgActionManager, cocos2d::CCActionManager) {
    GDSOLVER_HOOK_GUARD()
    void update(float dt) {
        if (replaystep::g_calls == 0 && replaystep::active()) return;
        if (g_nodeDbg1 >= g_nodeDbg0 && (long long)g_tick >= g_nodeDbg0 && (long long)g_tick <= g_nodeDbg1 && botDriving()) {
            char b[200];
            snprintf(b, sizeof(b), "amupdate: t=%lld frame=%lld dt=%.7f ra=base+0x%llx", (long long)g_tick, (long long)g_frame, dt,
                     (unsigned long long)((uintptr_t)GDS_RETURN_ADDRESS() - (uintptr_t)geode::base::get()));
            writeResult(b);
        }
        CCActionManager::update(dt);
    }
};
