#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace dpcore {

struct LevelStats {
    bool ok = false;
    std::size_t objs = 0, portals = 0, pads = 0, orbs = 0, moving = 0;
    double maxX = 0.0;

    std::string unsupported;
};

struct SolveProgress {
    bool running = false;

    long long from = 0, tick = 0, horizon = 0;
    double x = 0.0;
    std::size_t alive = 0;
};

enum { OutcomeFailed = 0, OutcomePartial = 1, OutcomeSolved = 2, OutcomeCancelled = 3 };

struct SolveOutcome {
    int verdict = OutcomeFailed;

    bool horizonCut = false;
    long long deepT = -1;
    double deepX = -1.0;
    long long capHits = -1;
    long long workStates = 0;

    long long cancelT = -1;

    long long resimDead = -1, resimFirst = -1;
    const char* resimWhy = nullptr;
    int resimKind = -1;

    int resimUid = -1;
    float resimObjX = 0.f, resimObjY = 0.f;

    unsigned long long resimTrig = 0;
    int resimFrame = -1;
    long long replayDiedT = -1;
    long long rejoinT = -1;
    long long rejoinBadT = -1;
    const char* rejoinBadWhy = nullptr;
    long long rejoinRefusedT = -1;
    long long rejoinRefusedDieT = -1;
    long long rejoinRefusedN = 0;
    long long rejoinShortT = -1;
    long long rejoinShortEndT = -1;
    long long rejoinShortN = 0;

    unsigned long long needTrigMask = 0, needTrigPassed = 0;

    std::string seedRotQ;

    std::string rotQOrder;

    std::string coinGates;

    std::string coinNoPrune;
    int startRotHit = -1, startRotGiven = -1;
    std::string startRotMiss;

    int trigWinTouch = -1;
    long long trigTotal = 0, trigRelevantN = 0, trigKept = 0,
              trigDroppedRelevant = 0;

    long long trigDroppedBehind = 0, trigDroppedAhead = 0;
    double trigMaxKeptX = 0.0;
    unsigned long long trigMapSig = 0;

    std::string unsupported;

    std::string ladder;
    std::string mixed;
    std::string camy;
    std::string shstep;

    long long dumpT = -1;
    std::string dumpStart;
    long long startStateT = -1;
};

struct SolveCheckpoint {
    unsigned long long call = 0;
    std::size_t index = 0;
    long long t0 = 0;
    long long tick = 0;

    std::vector<std::pair<long long, int>> edges;
};

int cliMain(int argc, char** argv);

LevelStats statsFromCsv(const std::string& csv);
void setFileSigHints(const std::unordered_map<std::string, std::string>& hints);

int solveInProcess(const std::string& csv, const std::vector<std::string>& args);
std::vector<double> prepMarks();
std::string callStages();
SolveProgress progress();
SolveOutcome outcome();

void adoptOutcome(const SolveOutcome& s);

std::string levelCsv();

void releaseCaches();

std::size_t cacheBytes();

std::size_t groupCacheBytes();

bool checkEnabled();

long long ladderBestT();
void ladderStop();

struct PlainElsewhereHooks {
    bool (*start)(const std::vector<std::string>& argv) = nullptr;
    int (*take)() = nullptr;
    void (*drop)() = nullptr;
    void (*check)(int rc) = nullptr;
    bool (*ready)(long long bestT) = nullptr;
};
void setPlainElsewhere(const PlainElsewhereHooks& h);
bool readFileBytes(const std::string& path, std::string& out);
void checkSubscribe(bool on);
bool nextCheckpoint(SolveCheckpoint& out);
unsigned long long checkCall();
bool passCheckpoint(unsigned long long call, std::size_t index);

void cancel(bool on);
long long envKillsTotal();

bool runOpen();
bool runBegin(int level, unsigned long long seed, std::string& why);
std::string runVerified(const std::vector<std::pair<long long, int>>& flown, long long deathT,
                        double x, bool cleared, long long divT);
std::string runEnd();
void runNoteSplice(const std::vector<std::pair<long long, int>>& edges, long long t0);
std::string coreVersion();
std::string defaultsProfile();

}
