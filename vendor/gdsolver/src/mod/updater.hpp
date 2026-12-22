#pragma once

#include <string>

namespace p1::updater {

enum class State { Idle, Checking, UpToDate, Available, Downloading, Staged, Failed };

inline std::string g_urlOverride;

inline int g_testOverride = -1;

inline bool g_autoInstall = false;

std::string buildId();

std::string selfTag();

std::string hudVersion();

void startHash();
State state();

std::string latestVersion();

std::string availableText();

std::string message();

void checkOnce();

void checkNow();

bool canInstall();

void startInstall();

void restartGame();

}
