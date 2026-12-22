
#include "mod/attempt_verdict.hpp"
#include <cstdio>
#include <initializer_list>

static int g_bad = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++g_bad; } } while (0)

int main() {
    const AttemptEnd all[] = {AttemptEnd::Death, AttemptEnd::StallStill, AttemptEnd::EndzoneHung, AttemptEnd::Overlong, AttemptEnd::RefusedClear};

    CHECK(!endIsStall(AttemptEnd::Death) && !endIsOverlong(AttemptEnd::Death) && !endPutDownByGuard(AttemptEnd::Death));
    CHECK(endIsStall(AttemptEnd::StallStill) && !endIsOverlong(AttemptEnd::StallStill) && endPutDownByGuard(AttemptEnd::StallStill));
    CHECK(endIsStall(AttemptEnd::EndzoneHung) && !endIsOverlong(AttemptEnd::EndzoneHung) && endPutDownByGuard(AttemptEnd::EndzoneHung));
    CHECK(!endIsStall(AttemptEnd::Overlong) && endIsOverlong(AttemptEnd::Overlong) && endPutDownByGuard(AttemptEnd::Overlong));

    CHECK(!endIsStall(AttemptEnd::RefusedClear) && !endIsOverlong(AttemptEnd::RefusedClear) && !endPutDownByGuard(AttemptEnd::RefusedClear));

    {
        const AttemptVerdict v{AttemptEnd::Overlong, 7, 40001};
        CHECK(verdictFor(v, 7).kind == AttemptEnd::Overlong && verdictFor(v, 7).sinceTick == 40001);
        CHECK(verdictFor(v, 8).kind == AttemptEnd::Death && verdictFor(v, 6).kind == AttemptEnd::Death);
        const AttemptVerdict none;
        CHECK(verdictFor(none, 0).kind == AttemptEnd::Death && verdictFor(none, -1).kind == AttemptEnd::Death);
        CHECK(verdictFor(none, 0).sinceTick == -1);
    }

    for (AttemptEnd k : all)
        for (int prev = 0; prev < 2; ++prev)
            for (long long last : {-1LL, 0LL, 5000LL}) {
                const bool want = k == AttemptEnd::RefusedClear && prev == 1 && last >= 0;
                CHECK(isVoidAttempt(k, prev == 1, last) == want);
            }

    {
        bool prevGuard = false;
        const AttemptEnd seq[] = {AttemptEnd::StallStill, AttemptEnd::RefusedClear, AttemptEnd::Death};
        const bool wantVoid[] = {false, true, false};
        for (int i = 0; i < 3; ++i) {
            CHECK(isVoidAttempt(seq[i], prevGuard, 12000) == wantVoid[i]);
            prevGuard = endPutDownByGuard(seq[i]);
        }

        CHECK(isVoidAttempt(AttemptEnd::RefusedClear, endPutDownByGuard(AttemptEnd::Overlong), 12000));

        CHECK(!isVoidAttempt(AttemptEnd::RefusedClear, endPutDownByGuard(AttemptEnd::Death), 12000));
        CHECK(!isVoidAttempt(AttemptEnd::RefusedClear, true, -1));
    }

    std::printf(g_bad ? "verdict_test: %d FAILED\n" : "verdict_test: all checks held\n", g_bad);
    return g_bad ? 1 : 0;
}
