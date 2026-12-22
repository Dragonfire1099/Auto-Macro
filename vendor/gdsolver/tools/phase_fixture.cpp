
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace p1 {
inline std::vector<std::string> g_lines;
inline void writeResult(const std::string& text, bool = false) { g_lines.push_back(text); }
}

#include "mod/phase.hpp"

using namespace p1;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++g_fail; } } while (0)

static std::string cur() {
    std::string n; double s = 0;
    return phase::current(n, s) ? n : std::string();
}
static void ms(int n) { std::this_thread::sleep_for(std::chrono::milliseconds(n)); }

static std::thread g_other;
static void switchFromGap() {
    g_other = std::thread([] { phase::begin("next"); });
    ms(100);
}

int main() {

    {
        phase::Scope reset("resetting", 10, 1);
        ms(20);
        std::thread worker([] {
            phase::Scope s("resim", 20, 1);
            ms(30);
        });
        ms(10);
        CHECK(cur() == "resim");
        worker.join();
        CHECK(cur() == "resetting");
    }
    CHECK(cur().empty());

    {
        std::thread worker;
        {
            phase::Scope reset("resetting", 10, 1);
            worker = std::thread([] {
                phase::Scope s("resim", 20, 1);
                ms(80);
            });
            ms(20);
        }
        CHECK(cur() == "resim");
        worker.join();
        CHECK(cur().empty());
    }

    p1::g_lines.clear();
    {
        phase::Scope reset("resetting", 5, 2);
        std::thread worker([] {
            phase::Scope s("resim", 6, 2);
            ms(1100);
        });
        worker.join();
    }
    int nReset = 0, nResim = 0;
    for (const std::string& l : p1::g_lines) {
        if (l.rfind("phase: resetting ", 0) == 0) ++nReset;
        if (l.rfind("phase: resim ", 0) == 0) ++nResim;
    }

    CHECK(nReset == 1 && nResim == 1);
    const size_t before = p1::g_lines.size();
    ms(50);
    CHECK(p1::g_lines.size() == before && cur().empty());

    phase::end();
    const phase::Id startId = phase::begin("start");
    phase::g_testGap = switchFromGap;
    phase::endId(startId);
    g_other.join();
    phase::g_testGap = nullptr;
    CHECK(cur() == "next");
    phase::end();
    CHECK(cur() == "next");
    {
        std::thread t([] { phase::end(); });
        t.join();
    }
    CHECK(cur() == "next");

    phase::g_active.clear();
    CHECK(cur().empty());

    {
        phase::Scope first("x");
        const phase::Id old = first.id();
        phase::endId(old);
        CHECK(cur().empty());
        phase::Scope second("x");
        CHECK(second.id() != old && cur() == "x");
        phase::endId(old);
        CHECK(cur() == "x");
    }
    CHECK(cur().empty());

    p1::g_lines.clear();
    phase::begin("short", 5, 1);
    phase::end();
    CHECK(p1::g_lines.empty());
    phase::begin("long", 123, 4);
    ms(1100);
    phase::end();
    CHECK(p1::g_lines.size() == 1);
    if (!p1::g_lines.empty()) {
        std::printf("log: %s\n", p1::g_lines[0].c_str());
        CHECK(p1::g_lines[0].rfind("phase: long ", 0) == 0);
        CHECK(p1::g_lines[0].find("(t=123, iter 4)") != std::string::npos);
    }

    std::printf(g_fail ? "FAILED %d\n" : "all ok\n", g_fail);
    return g_fail ? 1 : 0;
}
