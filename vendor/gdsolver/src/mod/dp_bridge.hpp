#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "dpcore.hpp"

namespace dpbridge {

using dpcore::LevelStats;

using dpcore::SolveProgress;

using dpcore::SolveOutcome;
using dpcore::OutcomeFailed;
using dpcore::OutcomePartial;
using dpcore::OutcomeSolved;
using dpcore::OutcomeCancelled;

using dpcore::SolveCheckpoint;

LevelStats statsFromCsv(const std::string& csv);

int solveInProcess(const std::string& csv, const std::vector<std::string>& args);

void setFileSigHints(const std::unordered_map<std::string, std::string>& hints);

bool releaseCaches();

std::size_t cacheBytes();

std::size_t groupCacheBytes();

std::string coreVersion();

std::string defaultsProfile();

SolveProgress progress();

SolveOutcome outcome();

std::vector<double> prepMarks();

std::string callStages();

void checkSubscribe(bool on);

bool nextCheckpoint(SolveCheckpoint& out);

unsigned long long checkCall();

bool passCheckpoint(unsigned long long call, std::size_t index);

void cancelSearch(bool on);

long long envKillsTotal();

void plainBeside(int mode);

std::string besideCheckTaken();

bool runBegin(int level, unsigned long long seed, std::string& why);
std::string runVerified(const std::vector<std::pair<long long, int>>& flown, long long deathT,
                        double x, bool cleared, long long divT);
std::string runEnd();

void runNoteSplice(const std::vector<std::pair<long long, int>>& edges, long long t0);

namespace second {
int solve(const std::string& csv, const std::vector<std::string>& argv);
void setFileSigHints(const std::unordered_map<std::string, std::string>& hints);
SolveOutcome outcome();

std::string takeOutput();
void cancel(bool on);
long long envKillsTotal();
void releaseCaches();
std::size_t cacheBytes();
std::size_t groupCacheBytes();
bool runBegin(int level, unsigned long long seed, std::string& why);
std::string runVerified(const std::vector<std::pair<long long, int>>& flown, long long deathT,
                        double x, bool cleared, long long divT);
std::string runEnd();
void runNoteSplice(const std::vector<std::pair<long long, int>>& edges, long long t0);
}
}
