#pragma once
#include "dp/state.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace dp {

inline bool g_portAudit = false;
inline int g_portAuditSample = 8;

struct PortAuditStats {
    long long layers = 0;
    long long kids = 0;
    long long keyShared = 0;
    long long pairs = 0;
    long long pairsReal = 0;
    long long sampled = 0;
    long long outcomes = 0;
    long long same = 0;
    long long keyDiffers = 0;
    long long bodyDiffers = 0;
    long long deadDiffers = 0;
    long long bothDead = 0;
    long long noInput = 0;

    long long isoOutcomes = 0, isoSame = 0, isoKeyDiffers = 0, isoBodyDiffers = 0, isoDeadDiffers = 0, isoBothDead = 0;
    long long expired = 0;
};
inline PortAuditStats g_portAuditStats;

struct PortAuditPair {
    State a, b;
    long long t = 0;
    bool done = false;
};
inline std::vector<PortAuditPair> g_portAuditPending;

inline bool portSeenDiffers(const State& a, const State& b) {
    return std::memcmp(a.portSeen, b.portSeen, sizeof a.portSeen) != 0 || std::memcmp(a.portSeen2, b.portSeen2, sizeof a.portSeen2) != 0;
}

inline bool portSeenReal(const State& s) {
    for (int i = 0; i < 3; ++i)
        if (s.portSeen[i] >= 0 || s.portSeen2[i] >= 0) return true;
    return false;
}

enum class PortOutcome { Same, KeyDiffers, BodyDiffers, DeadDiffers, BothDead };

inline PortOutcome portAuditClassify(bool deadA, bool deadB, uint64_t keyA, uint64_t keyB, const State& a, const State& b) {
    if (deadA && deadB) return PortOutcome::BothDead;
    if (deadA != deadB) return PortOutcome::DeadDiffers;
    if (keyA != keyB) return PortOutcome::KeyDiffers;
    if (a.y != b.y || a.vy != b.vy || a.xAbs != b.xAbs) return PortOutcome::BodyDiffers;
    return PortOutcome::Same;
}

template <class Kid>
std::vector<std::pair<size_t, size_t>> portAuditFind(const std::vector<Kid>& kids, long long* aliveKids = nullptr, long long* keyShared = nullptr) {
    std::vector<std::pair<size_t, size_t>> out;
    std::unordered_map<uint64_t, size_t> first;
    first.reserve(kids.size());
    for (size_t i = 0; i < kids.size(); ++i) {
        if (!kids[i].valid || kids[i].dead) continue;
        if (aliveKids) ++*aliveKids;
        const auto it = first.emplace(kids[i].key, i);
        if (it.second) continue;
        if (keyShared) ++*keyShared;
        if (portSeenDiffers(kids[it.first->second].s, kids[i].s)) out.emplace_back(it.first->second, i);
    }
    return out;
}

template <class StepFn>
void portAuditStepPair(PortAuditPair& p, StepFn&& stepFn) {
    State aSwap = p.a, bSwap = p.b;
    std::memcpy(aSwap.portSeen, p.b.portSeen, sizeof aSwap.portSeen);   std::memcpy(aSwap.portSeen2, p.b.portSeen2, sizeof aSwap.portSeen2);
    std::memcpy(bSwap.portSeen, p.a.portSeen, sizeof bSwap.portSeen);   std::memcpy(bSwap.portSeen2, p.a.portSeen2, sizeof bSwap.portSeen2);
    for (int input = 0; input < 2; ++input) {
        for (int which = 0; which < 2; ++which) {
            const State& orig = which ? p.b : p.a;
            const State& swapped = which ? bSwap : aSwap;
            State co, cs;
            uint64_t ko = 0, ks = 0;
            const int ro = stepFn(orig, input, co, ko), rs = stepFn(swapped, input, cs, ks);
            if (ro < 0 || rs < 0) continue;
            ++g_portAuditStats.isoOutcomes;
            switch (portAuditClassify(ro == 0, rs == 0, ko, ks, co, cs)) {
                case PortOutcome::Same: ++g_portAuditStats.isoSame; break;
                case PortOutcome::KeyDiffers: ++g_portAuditStats.isoKeyDiffers; break;
                case PortOutcome::BodyDiffers: ++g_portAuditStats.isoBodyDiffers; break;
                case PortOutcome::DeadDiffers: ++g_portAuditStats.isoDeadDiffers; break;
                case PortOutcome::BothDead: ++g_portAuditStats.isoBothDead; break;
            }
        }
        State ca, cb;
        uint64_t ka = 0, kb = 0;
        const int ra = stepFn(p.a, input, ca, ka), rb = stepFn(p.b, input, cb, kb);
        if (ra < 0 || rb < 0) { ++g_portAuditStats.noInput; continue; }
        ++g_portAuditStats.outcomes;
        switch (portAuditClassify(ra == 0, rb == 0, ka, kb, ca, cb)) {
            case PortOutcome::Same: ++g_portAuditStats.same; break;
            case PortOutcome::KeyDiffers: ++g_portAuditStats.keyDiffers; break;
            case PortOutcome::BodyDiffers: ++g_portAuditStats.bodyDiffers; break;
            case PortOutcome::DeadDiffers: ++g_portAuditStats.deadDiffers; break;
            case PortOutcome::BothDead: ++g_portAuditStats.bothDead; break;
        }
    }
    p.done = true;
}

inline void portAuditPrint() {
    if (!g_portAudit) return;
    const PortAuditStats& s = g_portAuditStats;
    std::printf("portaudit: layers-with-pairs=%lld alive-candidates=%lld key-shared=%lld pairs(portSeen differs)=%lld of-which-real-portal=%lld sampled=%lld expired=%lld | next-tick outcomes=%lld same=%lld key-differs=%lld"
                " body-differs=%lld dead-differs=%lld both-dead=%lld input-not-allowed=%lld | isolated (portSeen swapped, nothing else) outcomes=%lld same=%lld key-differs=%lld body-differs=%lld"
                " dead-differs=%lld both-dead=%lld\n",
                s.layers, s.kids, s.keyShared, s.pairs, s.pairsReal, s.sampled, s.expired, s.outcomes, s.same, s.keyDiffers, s.bodyDiffers, s.deadDiffers, s.bothDead, s.noInput,
                s.isoOutcomes, s.isoSame, s.isoKeyDiffers, s.isoBodyDiffers, s.isoDeadDiffers, s.isoBothDead);
}

}
