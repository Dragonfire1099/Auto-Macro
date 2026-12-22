#include <Geode/Geode.hpp>
#include "mod/exe_guard.hpp"

using namespace geode::prelude;

#include <Geode/modify/MenuLayer.hpp>

class $modify(GDSolverMenuLayer, MenuLayer) {
    GDSOLVER_HOOK_GUARD()
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }
        log::info("gdsolver loaded; MenuLayer::init hook fired");
        return true;
    }
};

$execute {
    log::info("gdsolver: mod binary loaded");
}
