#pragma once
#include "dp/stairs.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>

namespace dp {

using GroupTimeline = std::unordered_map<int, std::vector<DynSample>>;

inline bool readFileBytes(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.seekg(0, std::ios::end);
    const std::streamoff n = in.tellg();
    if (n < 0) return false;
    in.seekg(0, std::ios::beg);
    out.resize((size_t)n);
    if (n > 0 && !in.read(&out[0], n)) return false;
    return true;
}

inline int envTwinUid(int uid) { return kEnvTwinUidBase + uid; }

inline std::unordered_map<int, uint8_t> g_groupInit;

inline bool g_bootAuto = true;
inline std::vector<std::string> g_groupAutoPaths;
inline std::vector<const std::unordered_map<int, std::vector<DynSample>>*> g_groupAutoTL;

namespace groupscan {

inline bool blank(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}
inline bool digit(char c) { return c >= '0' && c <= '9'; }

inline bool scanInt(const char*& p, const char* e, int& out) {
    const char* q = p;
    while (q < e && blank(*q)) ++q;
    bool neg = false;
    if (q < e && (*q == '+' || *q == '-')) neg = *q++ == '-';
    if (q >= e || !digit(*q)) return false;
    long long v = 0;
    for (; q < e && digit(*q); ++q)
        if (v < 100000000000LL) v = v * 10 + (*q - '0');
    out = (int)(neg ? -v : v);
    p = q;
    return true;
}

inline bool scanFloat(const char*& p, const char* e, float& out) {
    static const double kPow10[] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8};
    const char* q = p;
    while (q < e && blank(*q)) ++q;
    const char* s = q;
    bool neg = false;
    if (q < e && (*q == '+' || *q == '-')) neg = *q++ == '-';
    unsigned long long m = 0;
    int nInt = 0, nFrac = 0;
    for (; q < e && digit(*q); ++q, ++nInt)
        if (nInt < 18) m = m * 10 + (unsigned long long)(*q - '0');
    if (q < e && *q == '.') {
        ++q;
        for (; q < e && digit(*q); ++q, ++nFrac)
            if (nInt + nFrac < 18) m = m * 10 + (unsigned long long)(*q - '0');
    }
    const bool letterNext = q < e && ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z'));
    if (nInt + nFrac > 0 && nInt + nFrac <= 15 && nFrac <= 8 && !letterNext) {
        const double d = (double)m / kPow10[nFrac];
        out = (float)(neg ? -d : d);
        p = q;
        return true;
    }

    if (s >= e) return false;
    char* end = nullptr;
    const float v = std::strtof(s, &end);
    if (end == s) return false;
    out = v;
    p = end;
    return true;
}

inline bool scanChar(const char*& p, const char* e, char c) {
    if (p >= e || *p != c) return false;
    ++p;
    return true;
}

}

struct GroupRowParser {
    GroupTimeline g;
    std::vector<int> order;
    long long rows = 0;
    long long* endOut;
    std::unordered_map<int, uint8_t>* initOut;
    GroupRowParser(long long* eo, std::unordered_map<int, uint8_t>* io) : endOut(eo), initOut(io) {
        if (endOut) *endOut = -1;
        if (initOut) initOut->clear();
    }
    void line(const char* b, const char* e) {
        using namespace groupscan;
        int t = 0, uid = 0, on = 1, env = 0;
        float cx = 0, cy = 0, w = 0, h = 0, rot = 0;

        const size_t len = (size_t)(e - b);
        if (len >= 4 && !std::memcmp(b, "end,", 4)) {
            if (endOut) *endOut = std::atoll(std::string(b + 4, e).c_str());
            return;
        }
        if (len >= 5 && !std::memcmp(b, "init,", 5)) {
            const char* q = b + 5;
            int u = 0, o = 1;
            if (initOut && scanInt(q, e, u) && scanChar(q, e, ',') && scanInt(q, e, o))
                (*initOut)[u] = o ? 1 : 0;
            return;
        }
        const char* q = b;
        int n = 0;
        if (scanInt(q, e, t) && ++n && scanChar(q, e, ',') && scanInt(q, e, uid) && ++n
            && scanChar(q, e, ',') && scanFloat(q, e, cx) && ++n
            && scanChar(q, e, ',') && scanFloat(q, e, cy) && ++n
            && scanChar(q, e, ',') && scanFloat(q, e, w) && ++n
            && scanChar(q, e, ',') && scanFloat(q, e, h) && ++n
            && scanChar(q, e, ',') && scanInt(q, e, on) && ++n
            && scanChar(q, e, ',') && scanFloat(q, e, rot) && ++n
            && scanChar(q, e, ',') && scanInt(q, e, env))
            ++n;
        if (n < 6) return;
        const auto slot = g.try_emplace(uid);
        if (slot.second) order.push_back(uid);
        slot.first->second.push_back({t, cx, cy, w * 0.5f, h * 0.5f,
                                      (uint8_t)(on ? 1 : 0), rot, (uint8_t)(env ? 1 : 0)});
        ++rows;
    }
    GroupTimeline finish(const std::string& path) {
        for (auto& kv : g) {
            std::sort(kv.second.begin(), kv.second.end(),
                      [](const DynSample& a, const DynSample& b2) { return a.t < b2.t; });
            kv.second.shrink_to_fit();
        }
        std::printf("groups: %lld samples for %zu objects (%s)\n", rows, g.size(),
                    path.c_str());
        return std::move(g);
    }
};

inline GroupTimeline parseGroupTimeline(const std::string& bytes, const std::string& path,
                                        long long* endOut = nullptr,
                                        std::unordered_map<int, uint8_t>* initOut = nullptr) {
    GroupRowParser P(endOut, initOut);
    const char* p = bytes.data();
    const char* const end = p + bytes.size();

    auto nextLine = [&](const char*& b, const char*& e) {
        if (p >= end) return false;
        b = p;
        const char* nl = static_cast<const char*>(std::memchr(p, '\n', (size_t)(end - p)));
        e = nl ? nl : end;
        p = nl ? nl + 1 : end;
        if (nl && e > b && e[-1] == '\r') --e;
        return true;
    };
    const char* b = nullptr;
    const char* e = nullptr;
    nextLine(b, e);
    while (nextLine(b, e)) P.line(b, e);
    return P.finish(path);
}

constexpr size_t kGroupChunk = 32u << 20;
inline bool parseGroupTimelineFile(const std::string& path, GroupTimeline& out, long long* endOut = nullptr,
                                   std::unordered_map<int, uint8_t>* initOut = nullptr) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (endOut) *endOut = -1;
        if (initOut) initOut->clear();
        std::fprintf(stderr, "groups: cannot open %s\n", path.c_str());
        out = GroupTimeline{};
        return false;
    }
    GroupRowParser P(endOut, initOut);
    std::string buf;
    buf.resize(kGroupChunk);
    size_t have = 0;
    bool header = true;
    auto lines = [&](const char* s, const char* const end) {
        while (s < end) {
            const char* nl = static_cast<const char*>(std::memchr(s, '\n', (size_t)(end - s)));
            const char* e = nl ? nl : end;
            const char* next = nl ? nl + 1 : end;
            if (nl && e > s && e[-1] == '\r') --e;
            if (header) header = false;
            else P.line(s, e);
            s = next;
        }
    };
    while (true) {
        in.read(&buf[have], (std::streamsize)(buf.size() - have));
        const size_t got = (size_t)in.gcount();
        const size_t total = have + got;
        if (total == 0) break;
        const bool eof = got < buf.size() - have;
        size_t cut = total;
        if (!eof) {
            const char* nl = nullptr;
            for (size_t i = total; i > 0; --i) if (buf[i - 1] == '\n') { nl = &buf[i - 1]; break; }
            if (!nl) { buf.resize(buf.size() * 2); have = total; continue; }
            cut = (size_t)(nl - buf.data()) + 1;
        }
        lines(buf.data(), buf.data() + cut);
        have = total - cut;
        if (have) std::memmove(&buf[0], &buf[cut], have);
        if (eof) break;
    }
    out = P.finish(path);
    return true;
}

struct PrefixHash {
    uint64_t a = 0x9E3779B97F4A7C15ULL, b = 0xC2B2AE3D27D4EB4FULL;
    uint64_t len = 0;
    unsigned char tail[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    unsigned tn = 0;
    static uint64_t rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
    void word(uint64_t w) {
        a = rotl((a ^ w) * 0x9E3779B97F4A7C15ULL, 31) * 0xC2B2AE3D27D4EB4FULL;
        b = rotl(b + w * 0x165667B19E3779F9ULL, 27) * 0x85EBCA77C2B2AE63ULL;
    }

    void update(const char* p, size_t n) {
        len += n;
        if (tn) {
            while (n && tn < 8) { tail[tn++] = (unsigned char)*p++; --n; }
            if (tn < 8) return;
            uint64_t w;
            std::memcpy(&w, tail, 8);
            word(w);
            tn = 0;
        }
        while (n >= 8) {
            uint64_t w;
            std::memcpy(&w, p, 8);
            word(w);
            p += 8;
            n -= 8;
        }
        while (n) { tail[tn++] = (unsigned char)*p++; --n; }
    }
    bool same(const PrefixHash& o) const {
        return a == o.a && b == o.b && len == o.len && tn == o.tn && std::memcmp(tail, o.tail, tn) == 0;
    }
};

struct TickMark {
    int tick = 0;
    uint64_t off = 0;
    PrefixHash h;
};

struct GroupParseMeta {
    bool valid = false;
    long long rows = 0;
    long long endIn = -1;
    uint64_t pfxBytes = 0;
    PrefixHash pfx;
    bool dupFree = false;
    bool sorted = false;
    std::vector<TickMark> marks;
    std::vector<int> order;
};

inline int parseGroupTimelineFileMeta(const std::string& path, GroupTimeline& out, long long* endOut,
                                      std::unordered_map<int, uint8_t>* initOut, GroupParseMeta& meta,
                                      GroupTimeline* base = nullptr, const GroupParseMeta* baseMeta = nullptr,
                                      const std::unordered_map<int, uint8_t>* baseInit = nullptr,
                                      long long baseEnd = -1, uint64_t* keptBytes = nullptr,
                                      uint64_t* parsedBytes = nullptr) {
    meta = GroupParseMeta{};
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (endOut) *endOut = -1;
        if (initOut) initOut->clear();
        std::fprintf(stderr, "groups: cannot open %s\n", path.c_str());
        out = GroupTimeline{};
        return -1;
    }
    std::string buf;
    buf.resize(kGroupChunk);
    PrefixHash h;
    uint64_t resumeOff = 0;
    int resumeTick = std::numeric_limits<int>::max();
    size_t keepMarks = 0;
    bool fullKeep = false;
    const bool tryInc = base && baseMeta && baseMeta->valid && baseMeta->dupFree && baseMeta->sorted && baseMeta->pfxBytes > 0
                        && !baseMeta->marks.empty();
    if (tryInc) {

        const std::vector<TickMark>& mk = baseMeta->marks;
        uint64_t pos = 0;
        auto feedTo = [&](uint64_t target) {
            while (pos < target) {
                const size_t want = (size_t)std::min<uint64_t>(target - pos, buf.size());
                in.read(&buf[0], (std::streamsize)want);
                if ((size_t)in.gcount() != want) return false;
                h.update(buf.data(), want);
                pos += want;
            }
            return true;
        };
        size_t j = 0;
        bool allMarks = true;
        for (; j < mk.size(); ++j) {
            if (!feedTo(mk[j].off) || !h.same(mk[j].h)) { allMarks = false; break; }
        }
        if (allMarks) {
            if (feedTo(baseMeta->pfxBytes) && h.same(baseMeta->pfx)) {
                resumeOff = baseMeta->pfxBytes;
                keepMarks = mk.size();
                fullKeep = true;
            } else if (!mk.empty()) {
                resumeOff = mk.back().off;
                resumeTick = mk.back().tick;
                keepMarks = mk.size() - 1;
                h = mk.back().h;
            }
        } else if (j > 0) {
            resumeOff = mk[j - 1].off;
            resumeTick = mk[j - 1].tick;
            keepMarks = j - 1;
            h = mk[j - 1].h;
        }

        if (resumeOff > 0 && !fullKeep && baseMeta->endIn >= 0) resumeOff = 0;
        in.clear();
        if (resumeOff > 0) in.seekg((std::streamoff)resumeOff, std::ios::beg);
        else { in.seekg(0, std::ios::beg); h = PrefixHash{}; }
    }
    const bool inc = resumeOff > 0;
    long long tailEnd = -1;
    GroupRowParser P(&tailEnd, initOut);
    long long lastEnd = -1, endIn = (inc && fullKeep) ? baseEnd : -1;
    bool haveSnap = false;
    PrefixHash snap;
    uint64_t snapOff = 0;
    uint64_t off = resumeOff;
    size_t have = 0;
    bool header = !inc;
    const char* hp = nullptr;
    std::vector<TickMark> marks;
    bool sorted = true;
    int lastTick = inc && keepMarks > 0 ? baseMeta->marks[keepMarks - 1].tick : std::numeric_limits<int>::min();
    bool haveTick = inc && keepMarks > 0;
    auto lines = [&](const char* s0, const char* const end) {
        const char* s = s0;
        hp = s0;
        while (s < end) {
            const char* nl = static_cast<const char*>(std::memchr(s, '\n', (size_t)(end - s)));
            const char* e = nl ? nl : end;
            const char* next = nl ? nl + 1 : end;
            const char* le = e;
            if (nl && le > s && le[-1] == '\r') --le;
            if (header) header = false;
            else {
                const size_t len = (size_t)(le - s);
                const bool isEnd = len >= 4 && !std::memcmp(s, "end,", 4);
                if (isEnd) {
                    if (!haveSnap) {
                        h.update(hp, (size_t)(s - hp));
                        hp = s;
                        snap = h;
                        snapOff = off + (uint64_t)(s - buf.data());
                        haveSnap = true;
                    }
                    lastEnd = std::atoll(std::string(s + 4, le).c_str());
                } else {
                    if (haveSnap) {
                        haveSnap = false;
                        endIn = lastEnd;
                    }
                    if (len >= 5 && std::memcmp(s, "init,", 5) != 0) {
                        const char* q = s;
                        int t = 0;
                        if (groupscan::scanInt(q, le, t) && q < le && *q == ',') {
                            if (!haveTick || t != lastTick) {
                                if (haveTick && t < lastTick) sorted = false;
                                h.update(hp, (size_t)(s - hp));
                                hp = s;
                                TickMark m;
                                m.tick = t;
                                m.off = off + (uint64_t)(s - buf.data());
                                m.h = h;
                                marks.push_back(m);
                                lastTick = t;
                                haveTick = true;
                            }
                        }
                    }
                }
                P.line(s, le);
            }
            s = next;
        }
    };
    while (true) {
        in.read(&buf[have], (std::streamsize)(buf.size() - have));
        const size_t got = (size_t)in.gcount();
        const size_t total = have + got;
        if (total == 0) break;
        const bool eof = got < buf.size() - have;
        size_t cut = total;
        if (!eof) {
            const char* nl = nullptr;
            for (size_t i = total; i > 0; --i) if (buf[i - 1] == '\n') { nl = &buf[i - 1]; break; }
            if (!nl) { buf.resize(buf.size() * 2); have = total; continue; }
            cut = (size_t)(nl - buf.data()) + 1;
        }
        lines(buf.data(), buf.data() + cut);
        h.update(hp, (size_t)(buf.data() + cut - hp));
        hp = nullptr;
        off += cut;
        have = total - cut;
        if (have) std::memmove(&buf[0], &buf[cut], have);
        if (eof) break;
    }

    bool dupFree = true;
    GroupTimeline tailG = std::move(P.g);
    for (auto& kv : tailG) {
        std::sort(kv.second.begin(), kv.second.end(),
                  [](const DynSample& x, const DynSample& y) { return x.t < y.t; });
        for (size_t i = 1; i < kv.second.size(); ++i)
            if (kv.second[i].t == kv.second[i - 1].t) { dupFree = false; break; }
    }
    long long rows = P.rows;
    std::vector<int> order;
    if (inc) {

        GroupTimeline kept;
        order.reserve(baseMeta->order.size() + P.order.size());
        long long keptRows = 0;
        bool ok = dupFree && sorted;
        for (int uid : baseMeta->order) {
            const auto f = base->find(uid);
            if (f == base->end()) { ok = false; break; }
            std::vector<DynSample>& v = f->second;
            if (resumeTick != std::numeric_limits<int>::max()) {
                const auto cut = std::lower_bound(v.begin(), v.end(), resumeTick, [](const DynSample& x, int t) { return x.t < t; });
                v.erase(cut, v.end());
            }
            if (v.empty()) continue;
            keptRows += (long long)v.size();
            order.push_back(uid);
            kept.emplace(uid, std::move(v));
        }
        for (const auto& kv : tailG) {
            if (!ok) break;
            const auto d = kept.find(kv.first);
            if (d != kept.end() && !d->second.empty() && !(kv.second.front().t > d->second.back().t)) ok = false;
        }
        if (!ok) {
            in.close();
            return parseGroupTimelineFileMeta(path, out, endOut, initOut, meta, nullptr, nullptr, nullptr, -1,
                                              keptBytes, parsedBytes);
        }

        out = std::move(kept);
        for (int uid : P.order) {
            std::vector<DynSample>& src = tailG[uid];
            auto d = out.find(uid);
            if (d == out.end()) { out.emplace(uid, std::move(src)); order.push_back(uid); continue; }
            d->second.reserve(d->second.size() + src.size());
            d->second.insert(d->second.end(), src.begin(), src.end());
        }
        rows += keptRows;
        if (initOut) {
            std::unordered_map<int, uint8_t> in2 = baseInit ? *baseInit : std::unordered_map<int, uint8_t>{};
            for (const auto& kv : *initOut) in2[kv.first] = kv.second;
            *initOut = std::move(in2);
        }
        if (endOut) *endOut = tailEnd >= 0 ? tailEnd : (fullKeep ? baseEnd : -1);
        if (keptBytes) *keptBytes = resumeOff;
        if (parsedBytes) *parsedBytes = off - resumeOff;
        meta.marks.assign(baseMeta->marks.begin(), baseMeta->marks.begin() + (std::ptrdiff_t)keepMarks);
        meta.marks.insert(meta.marks.end(), marks.begin(), marks.end());
    } else {
        order = std::move(P.order);
        out = std::move(tailG);
        for (auto& kv : out) kv.second.shrink_to_fit();
        if (endOut) *endOut = tailEnd;
        if (keptBytes) *keptBytes = 0;
        if (parsedBytes) *parsedBytes = off;
        meta.marks = std::move(marks);
    }
    meta.valid = true;
    meta.rows = rows;
    meta.dupFree = inc ? true : dupFree;
    meta.sorted = sorted;
    meta.order = std::move(order);
    meta.endIn = haveSnap ? endIn : (lastEnd >= 0 ? lastEnd : endIn);
    if (haveSnap) {
        meta.pfxBytes = snapOff;
        meta.pfx = snap;
    } else {
        meta.pfxBytes = off;
        meta.pfx = h;
    }
    std::printf("groups: %lld samples for %zu objects (%s)\n", rows, out.size(), path.c_str());
    return inc ? 1 : 0;
}
inline GroupTimeline loadGroupTimeline(const std::string& path,
                                       long long* endOut = nullptr,
                                       std::unordered_map<int, uint8_t>* initOut = nullptr) {
    std::string bytes;
    if (!readFileBytes(path, bytes)) {
        if (endOut) *endOut = -1;
        if (initOut) initOut->clear();
        std::fprintf(stderr, "groups: cannot open %s\n", path.c_str());
        return GroupTimeline{};
    }
    return parseGroupTimeline(bytes, path, endOut, initOut);
}

inline long long g_groupsEndT = -1;

constexpr int kBootAlignWin = 60;
constexpr int kBootAlignMaxShift = 240;
constexpr double kBootAlignMinTravel = 3.0;
constexpr double kBootAlignTol = 0.05;

inline int bootAlignShift(const std::vector<DynSample>& live,
                          const std::vector<DynSample>& boot, int cover,
                          bool* moving = nullptr, double* bestErrOut = nullptr,
                          int* nFit = nullptr) {
    std::vector<const DynSample*> win;
    for (const DynSample& s : live)
        if (s.t > cover - kBootAlignWin && s.t <= cover) win.push_back(&s);
    if (win.size() < 10 || boot.empty()) return 0;
    double travel = 0.0;
    for (const DynSample* s : win)
        travel = std::max(travel, std::fabs((double)s->cx - win.front()->cx)
                                      + std::fabs((double)s->cy - win.front()->cy));
    if (travel < kBootAlignMinTravel) return 0;
    if (moving) *moving = true;
    auto at = [&](int t) -> const DynSample* {
        const auto it = std::lower_bound(
            boot.begin(), boot.end(), t,
            [](const DynSample& a, int v) { return a.t < v; });
        return (it != boot.end() && it->t == t) ? &*it : nullptr;
    };
    int best = 0;
    double bestErr = 1e18;

    for (int k = 0; k <= 2 * kBootAlignMaxShift; ++k) {
        const int s = (k & 1) ? (k + 1) / 2 : -(k / 2);
        double err = 0.0;
        size_t n = 0;
        for (const DynSample* w : win) {
            const DynSample* b = at(w->t + s);
            if (!b) continue;
            err += std::fabs((double)b->cx - w->cx) + std::fabs((double)b->cy - w->cy);
            ++n;
        }
        if (n * 5 < win.size() * 4) continue;
        err /= (double)n;
        if (err < kBootAlignTol && nFit) ++*nFit;
        if (err < bestErr - 1e-9) { bestErr = err; best = s; }
    }
    if (bestErrOut) *bestErrOut = bestErr;
    return bestErr < kBootAlignTol ? best : 0;
}

inline bool g_groupHoldDeath = false;

inline bool g_seamKeepOn = false;

struct GroupOverlayUndo {
    int uid = 0;
    bool had = false;
    int nOver = 0;
    int shift = 0;
    std::vector<DynSample> head;
    long long spillOff = -1;
    size_t spillN = 0;
    unsigned long long spillSum = 0;
    int ovrN = 0;
    uint8_t ovrOn = 1;
};

inline unsigned long long rowsSum(const DynSample* p, size_t n) {
    const unsigned char* b = reinterpret_cast<const unsigned char*>(p);
    const size_t bytes = n * sizeof(DynSample);
    unsigned long long h = 1469598103934665603ULL;
    size_t i = 0;
    for (; i + 8 <= bytes; i += 8) {
        unsigned long long w;
        std::memcpy(&w, b + i, 8);
        h = (h ^ w) * 1099511628211ULL;
        h ^= h >> 29;
    }
    for (; i < bytes; ++i) h = (h ^ b[i]) * 1099511628211ULL;
    return h;
}

struct UndoSpill {
    std::string path;
    std::fstream f;
    long long size = 0;

    explicit UndoSpill(const std::string& nearFile = std::string()) {

        static unsigned long long counter = 0;
        std::string dir;
        const size_t cut = nearFile.find_last_of("/\\");
        if (cut != std::string::npos) dir = nearFile.substr(0, cut);
        if (dir.empty()) {
            const char* e = std::getenv("TEMP");
            if (!e || !*e) e = std::getenv("TMP");
            dir = (e && *e) ? e : ".";
        }
        path = dir + "/gdsolver_undo_" + std::to_string((unsigned long long)std::chrono::steady_clock::now().time_since_epoch().count())
               + "_" + std::to_string(++counter) + ".bin";
    }
    ~UndoSpill() {
        if (f.is_open()) f.close();
        if (opened) std::remove(path.c_str());
    }
    UndoSpill(const UndoSpill&) = delete;
    UndoSpill& operator=(const UndoSpill&) = delete;
    bool opened = false;

    bool ok() {
        if (!opened) {
            f.open(path, std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc);
            opened = true;
        }
        return f.is_open() && f.good();
    }

    bool put(GroupOverlayUndo& u, const std::vector<DynSample>& rows) {
        if (!ok() || rows.empty()) return false;
        f.seekp(size, std::ios::beg);
        f.write(reinterpret_cast<const char*>(rows.data()), (std::streamsize)(rows.size() * sizeof(DynSample)));
        if (!f.good()) return false;
        u.spillOff = size;
        u.spillN = rows.size();
        u.spillSum = rowsSum(rows.data(), rows.size());
        size += (long long)(rows.size() * sizeof(DynSample));
        return true;
    }

    bool get(const GroupOverlayUndo& u, std::vector<DynSample>& rows) {
        rows.resize(u.spillN);
        f.clear();
        f.seekg(u.spillOff, std::ios::beg);
        f.read(reinterpret_cast<char*>(rows.data()), (std::streamsize)(u.spillN * sizeof(DynSample)));
        return f.good() && rowsSum(rows.data(), rows.size()) == u.spillSum;
    }
};

inline size_t kUndoSpillRows = 8000000;
inline void overlayGroupTimelineImpl(GroupTimeline& base, GroupTimeline& over, bool consume,
                                     bool deathEnd, long long overEnd, std::string* report,
                                     std::vector<GroupOverlayUndo>* undo, UndoSpill* spill) {

    int cover = -1;
    for (const auto& kv : over)
        if (!kv.second.empty()) cover = std::max(cover, kv.second.back().t);
    if (cover < 0) return;
    if (overEnd > cover) cover = (int)overEnd;
    int nRetimed = 0, sLo = 0, sHi = 0;
    int nMoving = 0, nNoFit = 0, nMulti = 0, mostFits = 0, nHeld = 0;
    double worstJoin = 0.0;

    bool spillNow = false;
    size_t spilled = 0;
    if (undo && spill) {
        size_t est = 0;
        for (const auto& kv : over) {
            const auto b = base.find(kv.first);
            if (b != base.end()) est += b->second.size();
        }
        spillNow = est >= kUndoSpillRows && spill->ok();
    }
    for (auto& kv : over) {

        std::vector<DynSample> merged;
        if (!consume) merged = kv.second;
        GroupOverlayUndo u;
        u.uid = kv.first;
        u.nOver = (int)kv.second.size();
        auto it = base.find(kv.first);
        u.had = it != base.end();
        if (it != base.end()) {
            bool moving = false;
            double bestErr = 0.0;
            int nFit = 0;
            const int s = bootAlignShift(kv.second, it->second, cover, &moving, &bestErr,
                                         &nFit);
            if (moving) {
                ++nMoving;
                if (nFit == 0) ++nNoFit;
                else worstJoin = std::max(worstJoin, bestErr);
                if (nFit > 1) ++nMulti;
                mostFits = std::max(mostFits, nFit);
            }
            if (s != 0) {
                sLo = nRetimed ? std::min(sLo, s) : s;
                sHi = nRetimed ? std::max(sHi, s) : s;
                ++nRetimed;
            }
            const int hold = (deathEnd && s == 0) ? 1 : 0;
            if (hold > 0) ++nHeld;
            u.shift = s;

            const bool keepOn = g_seamKeepOn && !kv.second.empty();
            const uint8_t liveOn = keepOn ? kv.second.back().on : (uint8_t)1;
            if (consume) merged = std::move(kv.second);
            bool seamSeen = false, ovr = false, firstTail = true;
            uint8_t bootOn = 1;
            for (const DynSample& b : it->second) {
                DynSample c = b;
                c.t -= s;
                if (c.t > cover + hold) {

                    if (firstTail && keepOn && seamSeen && liveOn != bootOn && c.on == bootOn) ovr = true;
                    firstTail = false;
                    if (ovr) {
                        if (c.on == bootOn) { c.on = liveOn; ++u.ovrN; }
                        else ovr = false;
                    }
                    merged.push_back(c);
                } else {
                    seamSeen = true;
                    bootOn = b.on;
                    if (undo) u.head.push_back(b);
                }
            }
            u.ovrOn = bootOn;
        } else if (consume) {
            merged = std::move(kv.second);
        }
        std::sort(merged.begin(), merged.end(),
                  [](const DynSample& a, const DynSample& b) { return a.t < b.t; });
        if (undo) {
            if (spillNow && !u.head.empty() && spill->put(u, u.head)) {
                spilled += u.head.size();
                std::vector<DynSample>().swap(u.head);
            }
            undo->push_back(std::move(u));
        }
        base[kv.first] = std::move(merged);
    }
    char b[512];
    std::string lines;
    std::snprintf(b, sizeof b, "groups: overlay covers t<=%d\n", cover);
    lines += b;
    std::snprintf(b, sizeof b, "groups: the bootstrap joined %d moving object(s) at a shift "
                  "of %d..%d ticks; %d moving at the seam, %d with no fitting "
                  "shift, worst fitting error %.4f px, %d with more than one "
                  "fitting shift (at most %d)\n", nRetimed, sLo, sHi, nMoving,
                  nNoFit, worstJoin, nMulti, mostFits);
    lines += b;
    if (deathEnd) {
        std::snprintf(b, sizeof b, "groups: --groupholddeath: the last recording ended on a "
                      "death at t=%d; %d object(s) hold its last row one tick\n", cover, nHeld);
        lines += b;
    }
    if (spilled > 0) {
        std::snprintf(b, sizeof b, "groups: undo log: %zu dropped rows (%.2f GB) written to %s (an overlay that can drop %zu rows or more does)\n",
                      spilled, (double)spilled * sizeof(DynSample) / 1073741824.0, spill->path.c_str(), kUndoSpillRows);
        lines += b;
    }
    if (report) *report += lines;
    else std::fputs(lines.c_str(), stdout);
}
inline void overlayGroupTimeline(GroupTimeline& base, const GroupTimeline& over,
                                 bool deathEnd = false, long long overEnd = -1,
                                 std::string* report = nullptr,
                                 std::vector<GroupOverlayUndo>* undo = nullptr) {
    overlayGroupTimelineImpl(base, const_cast<GroupTimeline&>(over), false, deathEnd, overEnd, report, undo, nullptr);
}

inline void overlayGroupTimelineConsume(GroupTimeline& base, GroupTimeline& over, bool deathEnd, long long overEnd,
                                        std::string* report, std::vector<GroupOverlayUndo>* undo, UndoSpill* spill) {
    overlayGroupTimelineImpl(base, over, true, deathEnd, overEnd, report, undo, spill);
}

inline bool groupTimelinesEqual(const GroupTimeline& a, const GroupTimeline& b) {
    if (a.size() != b.size()) return false;
    for (const auto& kv : a) {
        const auto it = b.find(kv.first);
        if (it == b.end() || it->second.size() != kv.second.size()) return false;
        for (size_t i = 0; i < kv.second.size(); ++i) {
            const DynSample &x = kv.second[i], &y = it->second[i];
            if (x.t != y.t || x.cx != y.cx || x.cy != y.cy || x.hw != y.hw || x.hh != y.hh || x.on != y.on || x.rot != y.rot
                || x.env != y.env)
                return false;
        }
    }
    return true;
}

inline bool undoGroupOverlay(GroupTimeline& base, std::vector<GroupOverlayUndo>& undo, UndoSpill* spill = nullptr) {
    for (size_t i = undo.size(); i-- > 0;) {
        GroupOverlayUndo& u = undo[i];
        if (!u.had) {
            base.erase(u.uid);
            continue;
        }
        if (u.spillOff >= 0 && (!spill || !spill->get(u, u.head))) return false;
        std::vector<DynSample>& m = base[u.uid];
        std::vector<DynSample> rows = std::move(u.head);
        rows.reserve(rows.size() + (m.size() > (size_t)u.nOver ? m.size() - (size_t)u.nOver : 0));
        for (size_t k = (size_t)u.nOver; k < m.size(); ++k) {
            DynSample b = m[k];
            b.t += u.shift;
            if (k - (size_t)u.nOver < (size_t)u.ovrN) b.on = u.ovrOn;
            rows.push_back(b);
        }
        m = std::move(rows);
    }
    undo.clear();
    return true;
}

}
