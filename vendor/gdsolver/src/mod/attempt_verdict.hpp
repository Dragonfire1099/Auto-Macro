#pragma once

enum class AttemptEnd : int { Death = 0, StallStill, EndzoneHung, Overlong, RefusedClear };
struct AttemptVerdict { AttemptEnd kind = AttemptEnd::Death; int attempt = -1; long long sinceTick = -1; };

inline AttemptVerdict verdictFor(const AttemptVerdict& v, int curAttempt) {
    return (v.attempt >= 0 && v.attempt == curAttempt) ? v : AttemptVerdict{};
}

inline bool endIsStall(AttemptEnd k) { return k == AttemptEnd::StallStill || k == AttemptEnd::EndzoneHung; }

inline bool endIsOverlong(AttemptEnd k) { return k == AttemptEnd::Overlong; }

inline bool endPutDownByGuard(AttemptEnd k) { return endIsStall(k) || endIsOverlong(k); }

inline bool isVoidAttempt(AttemptEnd k, bool previousWasPutDownByGuard, long long lastDeath) {
    return k == AttemptEnd::RefusedClear && previousWasPutDownByGuard && lastDeath >= 0;
}
