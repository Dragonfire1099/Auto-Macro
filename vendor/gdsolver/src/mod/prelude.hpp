#pragma once

// Common includes and Geode hooks for the Auto Macro mod.
//
// Session files live in the directory resolved by resolveDataDir():
//   trace.csv  - hook events and per-tick diagnostics
//   dump.csv   - player state after each PlayerObject::update
//   result.txt - session status and solver output
//
// Sessions can be controlled with autorun.cfg:
//   enabled=1 / level=1 / attempts=2 / delay=2.0 / quitwhendone=1
//   input=<step>,<1|0>  (1=press, 0=release; multiple lines are supported)
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/EnhancedGameObject.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/AppDelegate.hpp>
#include "mod/gd_offsets.hpp"   // raw offsets into GD, per platform
#include "mod/exe_guard.hpp"    // no hooks, no start-up work on a GD build the mod was not made for
#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif
#include <algorithm>
#include <chrono>
#include <coroutine>
#include <thread>
#include <atomic>
#include <cmath>
#include <exception>
#include <new>
#include <climits>
#include <deque>
#include <cstring>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

using namespace geode::prelude;
