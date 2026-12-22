
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

#include "mod/plan_edges.hpp"

using p1::InputCmd;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

static std::vector<InputCmd> readBack(const std::string& text) {
    std::vector<InputCmd> out;
    std::istringstream in(text);
    std::string line;
    int prevMask = 0;
    while (std::getline(in, line)) {
        int t = 0, d = 0;
        if (line.rfind("input=", 0) == 0 && std::sscanf(line.c_str() + 6, "%d,%d", &t, &d) == 2)
            p1::pushInputMask(out, t, d, prevMask);
    }
    return out;
}
static std::string written(const std::vector<InputCmd>& plan) {
    std::ostringstream o;
    p1::writeInputLines(o, plan);
    return o.str();
}
static bool same(const std::vector<InputCmd>& a, const std::vector<InputCmd>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].step != b[i].step || a[i].down != b[i].down || a[i].p2 != b[i].p2) return false;
    return true;
}

static std::vector<InputCmd> canon(std::vector<InputCmd> v) {
    std::stable_sort(v.begin(), v.end(), [](const InputCmd& a, const InputCmd& b) {
        if (a.step != b.step) return a.step < b.step;
        return a.p2 < b.p2;
    });
    return v;
}
static void roundtrip(const char* name, const std::vector<InputCmd>& plan, bool exact) {
    const std::vector<InputCmd> back = readBack(written(plan));
    const bool ok = exact ? same(plan, back) : same(canon(plan), canon(back));
    if (!ok) {
        std::printf("FAIL %s\n  wrote:\n%s", name, written(plan).c_str());
        ++g_fail;
    }
}

static int fileMode(int argc, char** argv) {
    int bad = 0, n = 0;
    for (int i = 1; i < argc; ++i) {
        std::ifstream f(argv[i], std::ios::binary);
        if (!f) { std::printf("cannot read %s\n", argv[i]); ++bad; continue; }
        std::stringstream ss;
        ss << f.rdbuf();
        std::string text = ss.str();
        if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) text.erase(0, 3);
        std::string norm;
        {
            std::istringstream in(text);
            std::string l;
            while (std::getline(in, l)) {
                if (!l.empty() && l.back() == 13) l.pop_back();
                if (l.rfind("input=", 0) == 0) norm += l + "\n";
            }
        }
        const std::string again = written(readBack(norm));
        ++n;
        if (again != norm) { std::printf("DIFFERS %s\n", argv[i]); ++bad; }
    }
    std::printf("%d plan file(s) read back and rewritten, %d differ\n", n, bad);
    return bad ? 1 : 0;
}

int main(int argc, char** argv) {
    if (argc > 1) return fileMode(argc, argv);

    roundtrip("p2 release+press in one tick", {{100, true, true}, {200, false, true}, {200, true, true}, {300, false, true}}, true);
    roundtrip("p2 held across two re-presses", {{10, true, true}, {20, false, true}, {20, true, true}, {40, false, true}, {40, true, true}, {50, false, true}}, true);
    roundtrip("p1 release+press in one tick, p2 present", {{10, true}, {20, false}, {20, true}, {30, false}, {35, true, true}, {36, false, true}}, true);
    roundtrip("both players re-press in one tick", {{10, true}, {10, true, true}, {20, false}, {20, true}, {20, false, true}, {20, true, true}, {30, false}, {30, false, true}}, false);
    roundtrip("p1 and p2 press together", {{10, true}, {10, true, true}, {20, false}, {20, false, true}}, false);
    roundtrip("p2 only", {{5, true, true}, {9, false, true}, {12, true, true}, {13, false, true}}, true);
    roundtrip("p1 only, taps in one tick", {{5, true}, {5, false}, {9, true}, {9, false}}, true);
    roundtrip("p1 only", {{5, true}, {9, false}, {12, true}, {13, false}}, true);

    {
        std::vector<InputCmd> held, fresh;
        int prevHeld = 2, prevFresh = 0;
        for (const auto& l : std::vector<std::pair<int, int>>{{27905, 0}, {27917, 2}, {27919, 0}}) {
            p1::pushInputMask(held, l.first, l.second, prevHeld);
            p1::pushInputMask(fresh, l.first, l.second, prevFresh);
        }
        CHECK(same(held, {{27905, false, true}, {27917, true, true}, {27919, false, true}}));

        CHECK(!same(fresh, held));
    }

    {
        const std::string w = written({{100, true, true}, {200, false, true}, {200, true, true}, {300, false, true}});
        CHECK(w == "input=100,2\ninput=200,0\ninput=200,2\ninput=300,0\n");
    }

    {
        const std::string w = written({{10, true}, {10, true, true}, {20, false}, {20, false, true}});
        CHECK(w == "input=10,3\ninput=20,0\n");
    }

    {
        const std::vector<InputCmd> plan = {{10, true}, {14, false}, {20, true, true}, {25, false, true}};
        const std::string hdr = p1::planHeader("windows", "22091", "v0.7.1");
        CHECK(hdr == "# platform=windows gd=22091 mod=v0.7.1");
        std::string pl, gd, mv;
        CHECK(p1::parsePlanHeader(hdr, pl, gd, mv) && pl == "windows" && gd == "22091" && mv == "v0.7.1");
        CHECK(p1::parsePlanHeader(hdr + "\r", pl, gd, mv) && mv == "v0.7.1");
        CHECK(p1::parsePlanHeader("# platform=android", pl, gd, mv) && pl == "android" && gd.empty() && mv.empty());
        CHECK(!p1::parsePlanHeader("# lineage=abc", pl, gd, mv));
        CHECK(!p1::parsePlanHeader("input=5,1", pl, gd, mv));
        CHECK(!p1::parsePlanHeader("# platform=", pl, gd, mv));
        CHECK(same(canon(plan), canon(readBack(hdr + "\n" + written(plan)))));
        CHECK(same(canon(plan), canon(readBack("# lineage=x\n" + hdr + "\n" + written(plan)))));
    }    std::mt19937 rng(20261022);
    for (int round = 0; round < 20000; ++round) {
        std::vector<InputCmd> plan;
        bool held[2] = {false, false};
        int t = 1;
        const int n = 1 + (int)(rng() % 14);
        const bool twoPlayer = rng() % 4 != 0;
        for (int k = 0; k < n; ++k) {
            if (rng() % 3 != 0) t += 1 + (int)(rng() % 5);
            const int who = twoPlayer ? (int)(rng() % 2) : 0;
            held[who] = !held[who];
            plan.push_back({t, held[who], who == 1});
        }

        const std::vector<InputCmd> back = readBack(written(plan));
        if (!same(canon(plan), canon(back))) {
            std::printf("FAIL random round %d\n  wrote:\n%s", round, written(plan).c_str());
            ++g_fail;
            break;
        }
    }
    if (g_fail) { std::printf("%d failure(s)\n", g_fail); return 1; }
    std::printf("plan writer/reader round trip: ok\n");
    return 0;
}
