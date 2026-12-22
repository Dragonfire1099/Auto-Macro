
#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <new>
#include <unordered_map>
#include <vector>

namespace dp {
namespace gdcol {

struct SlRange { uint16_t lo, hi; };
inline constexpr SlRange kSlRanges[] = {
    {0x38, 0x40}, {0x4c, 0x54}, {0x11c, 0x120}, {0x2fc, 0x304}, {0x358, 0x36c}, {0x390, 0x39c}, {0x4d0, 0x4d8}, {0x560, 0x564},
    {0x568, 0x5a4}, {0x5d0, 0x5d8}, {0x5e0, 0x5f0}, {0x600, 0x610}, {0x628, 0x648}, {0x650, 0x658}, {0x660, 0x664}, {0x670, 0x674},
    {0x678, 0x698}, {0x6a0, 0x6a4}, {0x6f8, 0x700}, {0x728, 0x734}, {0x7c0, 0x7d8}, {0x7e0, 0x7f4}, {0x808, 0x810}, {0x828, 0x830}, {0x838, 0x84c},
    {0x890, 0x898}, {0x908, 0x90c}, {0x938, 0x95c}, {0x960, 0x970}, {0x980, 0x984}, {0x98c, 0x994}, {0x9a4, 0x9d4}, {0x9d8, 0x9e8},
    {0x9ec, 0x9f0}, {0x9f8, 0xa20}, {0xa24, 0xa28}, {0xa30, 0xa34}, {0xa88, 0xa94}, {0xa98, 0xaa4}, {0xaa8, 0xab0}, {0xab8, 0xac0},
    {0xac4, 0xac8}, {0xae0, 0xae8}, {0xaec, 0xafc}, {0xb40, 0xb50}, {0xb58, 0xb60}, {0xb7c, 0xb9c}, {0xba8, 0xbac}, {0xc40, 0xc48}};
inline constexpr size_t slWordCount() {
    size_t n = 0;
    for (const SlRange& r : kSlRanges) n += (size_t)(r.hi - r.lo) / 4;
    return n;
}
inline constexpr size_t kSlWords = slWordCount();
static_assert(kSlWords == 171, "the carried words (S2 stage 0's footprint, and +0x6f8)");

inline constexpr size_t kSlRangeCount = sizeof(kSlRanges) / sizeof(kSlRanges[0]);
inline constexpr bool slRangesWhole() { for (const SlRange& r : kSlRanges) if (r.hi <= r.lo || (r.hi - r.lo) % 4) return false; return true; }
static_assert(slRangesWhole(), "every carried range is a whole number of 4-byte words");
inline constexpr size_t slRangeStart(size_t ri) { size_t k = 0; for (size_t i = 0; i < ri; ++i) k += (size_t)(kSlRanges[i].hi - kSlRanges[i].lo) / 4; return k; }
template <size_t I> inline constexpr size_t kSlRangeStart = slRangeStart(I);
template <size_t I> inline constexpr size_t kSlRangeBytes = (size_t)(kSlRanges[I].hi - kSlRanges[I].lo);
template <size_t I> inline constexpr size_t kSlRangeLo = (size_t)kSlRanges[I].lo;

inline constexpr int slWordIndex(size_t off) {
    int k = 0;
    for (const SlRange& r : kSlRanges) {
        if (off >= r.lo && off < r.hi) return k + (int)((off - r.lo) / 4);
        k += (int)((r.hi - r.lo) / 4);
    }
    return -1;
}
inline bool slCarried(size_t off) {
    for (const SlRange& r : kSlRanges)
        if (off >= r.lo && off < r.hi) return true;
    return false;
}

inline constexpr int kSlGate = 12, kSlUsed = 4, kSlArr = 4, kSlNow = 4, kSlEver = 24, kSlAct = 8;
inline constexpr int kSlEverMax = 64;
inline constexpr float kSlPruneMargin = 60.0f;

inline constexpr int kSlActMax = 48;
inline int g_slActCap = kSlAct;
inline float g_slPruneMargin = kSlPruneMargin;

inline bool g_shadowRevKeepEver = false;

enum : uint8_t { kSlValid = 1, kSlDashOn = 2, kSlDashFirst = 4, kSlSpeedDirty = 8, kSlRngOn = 16, kSlPlatNoted = 32, kSlOverflow = 64, kSlAmbiguous = 128 };

enum : uint8_t { kSlEverW = 1, kSlPruneW = 2, kSlLastBtn = 4, kSlSeedMovers = 8, kSlHeadPending = 16, kSlCtrlOff = 32, kSlSpiderPass = 64, kSlSpiderEarly = 128 };

enum : uint8_t { kSl3EverRev = 1 };

enum : uint8_t { kLyFree = 1, kLyNoSnap = 2, kLyDual = 4, kLyBandOn = 8, kLyHeightKnown = 16, kLyPortalKnown = 32, kLyW764Known = 64, kLyFlipped = 128 };

enum : uint8_t { kLyFlipKnown = 1, kLyFlipTween = 2, kLyOn = 4 };

struct ShadowLite {
    double layerTime = 0.0;
    uint32_t w[kSlWords] = {};
    int32_t gate[kSlGate] = {}, used[kSlUsed] = {}, arr[kSlArr] = {}, now[kSlNow] = {}, ever[kSlEverMax] = {}, act[kSlActMax] = {};
    float everW = 0.f, pruneW = 0.f;

    float everWr = 0.f, dashSpinRate = 0.f;
    float dashRot = 0.f, dashElapsed = 0.f, pendingSpeed = 0.f;
    uint32_t rng = 0;
    float lyCentre = 0.f, lyHeight = 0.f, lyLastPortalY = 0.f, lyW764 = 0.f, lyFlipAmt = 0.f, lyFlipFrom = 0.f, lyFlipTo = 0.f, lyFlipEl = 0.f;
    int32_t lyLastMode = 0, lyLastPortalUid = 0;
    int32_t fired[5] = {};
    uint8_t nGate = 0, nUsed = 0, nArr = 0, nNow = 0, nEver = 0, nAct = 0, nFired = 0;
    uint8_t flags = 0, flags2 = 0, hold = 0, frameSteps = 0, prevFrameSteps = 0, ly = 0, ly2 = 0;
    uint8_t seedId0 = 0, seedId1 = 0, flags3 = 0;
    uint8_t dropId0 = 0, dropId1 = 0;
    uint8_t everDropId0 = 0, everDropId1 = 0;
};
static_assert(sizeof(ShadowLite) % 8 == 0, "ShadowLite packs into whole 8-byte rows");

class SeedLists {
public:
    static constexpr uint32_t kMax = 65535;
    uint32_t intern(const std::vector<int>& l) {
        if (l.empty()) return 0;
        uint64_t h = 1469598103934665603ULL;
        for (int u : l) { h ^= (uint64_t)(uint32_t)u; h *= 1099511628211ULL; }
        std::lock_guard<std::mutex> g(mu_);
        auto& ids = byHash_[h];
        for (uint32_t id : ids) if (own_[id - 1] == l) return id;
        if (own_.size() >= kMax) { overflow_.fetch_add(1, std::memory_order_relaxed); return (uint32_t)own_.size(); }
        own_.push_back(l);
        const uint32_t id = (uint32_t)own_.size();
        ids.push_back(id);
        slot_[id - 1].store(&own_.back(), std::memory_order_release);
        return id;
    }

    const std::vector<int>* get(uint32_t id) const {
        if (!id || id > kMax) return nullptr;
        return slot_[id - 1].load(std::memory_order_acquire);
    }
    void clear() {
        std::lock_guard<std::mutex> g(mu_);
        for (size_t k = 0; k < own_.size(); ++k) slot_[k].store(nullptr, std::memory_order_release);
        own_.clear(); byHash_.clear();
    }
    long long overflow() const { return overflow_.load(); }
private:
    std::atomic<const std::vector<int>*> slot_[kMax] = {};
    std::deque<std::vector<int>> own_;
    std::unordered_map<uint64_t, std::vector<uint32_t>> byHash_;
    std::mutex mu_;
    std::atomic<long long> overflow_{0};
};
inline SeedLists& seedLists() { static SeedLists S; return S; }

inline SeedLists& actDropLists() { static SeedLists S; return S; }
inline uint32_t slDropId(const ShadowLite& sl) { return (uint32_t)sl.dropId0 | ((uint32_t)sl.dropId1 << 8); }
inline void slSetDropId(ShadowLite& sl, uint32_t id) { sl.dropId0 = (uint8_t)(id & 0xff); sl.dropId1 = (uint8_t)((id >> 8) & 0xff); }
inline uint32_t slEverDropId(const ShadowLite& sl) { return (uint32_t)sl.everDropId0 | ((uint32_t)sl.everDropId1 << 8); }
inline void slSetEverDropId(ShadowLite& sl, uint32_t id) { sl.everDropId0 = (uint8_t)(id & 0xff); sl.everDropId1 = (uint8_t)((id >> 8) & 0xff); }
inline uint32_t slSeedId(const ShadowLite& sl) { return (uint32_t)sl.seedId0 | ((uint32_t)sl.seedId1 << 8); }
inline void slSetSeedId(ShadowLite& sl, uint32_t id) { sl.seedId0 = (uint8_t)(id & 0xff); sl.seedId1 = (uint8_t)((id >> 8) & 0xff); }

class SlStore {
public:
    static constexpr uint32_t kIdxBits = 22, kIdxMask = (1u << kIdxBits) - 1, kChunkBits = 10, kChunk = 1u << kChunkBits, kMaxChunks = (1u << kIdxBits) >> kChunkBits;

    static constexpr uint32_t kBatch = 32;
    ShadowLite* alloc(uint32_t& ref) {
        struct Mine { uint64_t store = 0, epoch = 0; uint32_t next = 0, end = 0, tag = 0; int pool = 0; };
        static thread_local Mine m;
        const uint64_t ep = epoch_.load(std::memory_order_relaxed);
        if (m.store != id_ || m.epoch != ep || m.next == m.end) {
            Pool& P = pool_[act_];
            const uint32_t i0 = P.n.fetch_add(kBatch, std::memory_order_relaxed);
            m.store = id_; m.epoch = ep; m.next = i0; m.end = i0 + kBatch; m.tag = P.tag; m.pool = act_;
        }
        const uint32_t i = m.next++;
        if (i + 1 >= kIdxMask) { ref = 0; overflow_.fetch_add(1, std::memory_order_relaxed); return &scratch(); }
        ref = (m.tag << kIdxBits) | (i + 1);
        return pool_[m.pool].slot(i);
    }
    uint32_t put(const ShadowLite& v) {
        uint32_t ref = 0;
        ShadowLite* p = alloc(ref);
        std::memcpy(static_cast<void*>(p), &v, sizeof v);
        return ref;
    }

    const ShadowLite* get(uint32_t ref) const {
        if (!ref) return nullptr;
        const uint32_t tag = ref >> kIdxBits, i = (ref & kIdxMask) - 1;
        for (const Pool& P : pool_)
            if (P.tag == tag && i < P.n.load(std::memory_order_relaxed)) return P.at(i);
        lost_.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }

    template <class States>
    void gc(States& live) {
        Pool& cur = pool_[act_];
        Pool& old = pool_[act_ ^ 1];
        const uint32_t curTag = cur.tag, oldTag = old.tag;
        const uint32_t curN0 = cur.n.load(std::memory_order_relaxed), oldN = old.n.load(std::memory_order_relaxed);
        const uint32_t newTag = nextTag(curTag);
        auto keep = [&](uint32_t& ref) {
            if (!ref) return;
            const uint32_t tag = ref >> kIdxBits, i = (ref & kIdxMask) - 1;
            if (tag == curTag && i < curN0) { ref = (newTag << kIdxBits) | (i + 1); return; }
            if (oldTag && tag == oldTag && i < oldN) {
                const uint32_t k = cur.n.fetch_add(1, std::memory_order_relaxed);
                if (k + 1 >= kIdxMask) { ref = 0; overflow_.fetch_add(1, std::memory_order_relaxed); return; }
                std::memcpy(static_cast<void*>(cur.slot(k)), old.at(i), sizeof(ShadowLite));
                ref = (newTag << kIdxBits) | (k + 1);
                return;
            }
            lost_.fetch_add(1, std::memory_order_relaxed);
            ref = 0;
        };
        for (auto& s : live) keep(s.slRef);

        for (auto& s : live) keep(s.slRef2);
        const uint32_t curN = cur.n.load(std::memory_order_relaxed);
        cur.tag = newTag;
        peak_ = std::max<uint64_t>(peak_, (uint64_t)curN);
        old.n.store(0, std::memory_order_relaxed);
        old.tag = nextTag(newTag);
        old.trim(((size_t)curN * 5 / 4 + kChunk) >> kChunkBits);
        act_ ^= 1;
        ++gcs_;
        epoch_.fetch_add(1, std::memory_order_relaxed);
    }
    long long lost() const { return lost_.load(); }
    long long overflow() const { return overflow_.load(); }
    long long gcs() const { return gcs_; }
    uint64_t peakSlots() const { return std::max<uint64_t>(peak_, (uint64_t)pool_[act_].n.load()); }
    size_t heldBytes() const { return (pool_[0].chunks() + pool_[1].chunks()) * (size_t)kChunk * sizeof(ShadowLite); }

private:

    struct Spare {
        static constexpr size_t kSpareMax = 64;
        std::mutex mu;
        std::vector<ShadowLite*> v;
        ShadowLite* take() { std::lock_guard<std::mutex> g(mu); if (v.empty()) return nullptr; ShadowLite* p = v.back(); v.pop_back(); return p; }
        void give(ShadowLite* p) {
            { std::lock_guard<std::mutex> g(mu); if (v.size() < kSpareMax) { v.push_back(p); return; } }
            ::operator delete(static_cast<void*>(p));
        }
        ~Spare() { for (ShadowLite* p : v) ::operator delete(static_cast<void*>(p)); }
    };
    struct Pool {
        std::unique_ptr<std::atomic<ShadowLite*>[]> c{new std::atomic<ShadowLite*>[kMaxChunks]};
        std::atomic<uint32_t> n{0};
        uint32_t tag = 0;
        std::mutex mu;
        uint32_t top = 0;
        Spare* spare = nullptr;
        Pool() { for (uint32_t k = 0; k < kMaxChunks; ++k) c[k].store(nullptr, std::memory_order_relaxed); }
        ~Pool() { spare = nullptr; trim(0); }
        ShadowLite* slot(uint32_t i) {
            std::atomic<ShadowLite*>& a = c[i >> kChunkBits];
            ShadowLite* p = a.load(std::memory_order_acquire);
            if (!p) {
                std::lock_guard<std::mutex> g(mu);
                p = a.load(std::memory_order_relaxed);
                if (!p) {
                    if (spare) p = spare->take();
                    if (!p) p = static_cast<ShadowLite*>(::operator new(sizeof(ShadowLite) * (size_t)kChunk));
                    a.store(p, std::memory_order_release);
                    top = std::max(top, (i >> kChunkBits) + 1);
                }
            }
            return p + (i & (kChunk - 1));
        }
        const ShadowLite* at(uint32_t i) const { return c[i >> kChunkBits].load(std::memory_order_acquire) + (i & (kChunk - 1)); }
        size_t chunks() const { size_t k = 0; for (uint32_t j = 0; j < kMaxChunks; ++j) k += c[j].load(std::memory_order_relaxed) != nullptr; return k; }

        void trim(size_t keep) {
            std::lock_guard<std::mutex> g(mu);
            const uint32_t k0 = (uint32_t)std::min<size_t>(keep, kMaxChunks);
            for (uint32_t j = k0; j < top; ++j) {
                ShadowLite* p = c[j].exchange(nullptr, std::memory_order_relaxed);
                if (!p) continue;
                if (spare) spare->give(p); else ::operator delete(static_cast<void*>(p));
            }
            if (top > k0) top = k0;
        }
    };
    static uint32_t nextTag(uint32_t t) { return t % 1023 + 1; }
    static ShadowLite& scratch() { static thread_local ShadowLite s; return s; }
    Spare spare_;
    Pool pool_[2];
    int act_ = 0;
    mutable std::atomic<long long> lost_{0};
    std::atomic<long long> overflow_{0};
    long long gcs_ = 0;
    uint64_t peak_ = 0;
    std::atomic<uint64_t> epoch_{1};
    static uint64_t newId() { static std::atomic<uint64_t> n{0}; return n.fetch_add(1, std::memory_order_relaxed) + 1; }
    const uint64_t id_ = newId();
public:
    SlStore() { pool_[0].tag = 1; pool_[0].spare = &spare_; pool_[1].spare = &spare_; }
};
inline SlStore* g_slStore = nullptr;
inline const ShadowLite* slOf(uint32_t ref) { return (ref && g_slStore) ? g_slStore->get(ref) : nullptr; }

struct SlDiffRun {
    static constexpr size_t kW = sizeof(ShadowLite) / 4;
    static_assert(sizeof(ShadowLite) % 4 == 0, "whole words");
    ShadowLite base{};
    bool haveBase = false;
    std::vector<uint32_t> data;
    std::vector<uint32_t> at;
    void add(const ShadowLite* p) {
        at.push_back((uint32_t)data.size());
        if (!p) { data.push_back(0xffffffffu); return; }
        if (!haveBase) { std::memcpy(static_cast<void*>(&base), p, sizeof base); haveBase = true; }
        uint32_t w[kW], b[kW];
        std::memcpy(w, p, sizeof w);
        std::memcpy(b, &base, sizeof b);
        const size_t n0 = data.size();
        data.push_back(0);
        for (uint32_t k = 0; k < (uint32_t)kW; ++k)
            if (w[k] != b[k]) { data.push_back(k); data.push_back(w[k]); ++data[n0]; }
        s_blocks().fetch_add(1, std::memory_order_relaxed);
        s_words().fetch_add(data[n0], std::memory_order_relaxed);
    }

    static std::atomic<long long>& s_blocks() { static std::atomic<long long> n{0}; return n; }
    static std::atomic<long long>& s_words() { static std::atomic<long long> n{0}; return n; }
    bool get(size_t i, ShadowLite& out) const {
        if (i >= at.size()) return false;
        const uint32_t* d = data.data() + at[i];
        if (d[0] == 0xffffffffu) return false;
        uint32_t w[kW];
        std::memcpy(w, &base, sizeof w);
        for (uint32_t j = 0; j < d[0]; ++j) w[d[1 + 2 * j]] = d[2 + 2 * j];
        std::memcpy(static_cast<void*>(&out), w, sizeof w);
        return true;
    }
    size_t bytes() const { return sizeof(*this) + data.capacity() * 4 + at.capacity() * 4; }
};

inline uint32_t g_slKeyMask = 0xF;

inline uint32_t g_slPressBytes = 0x7F;

inline bool g_spiderGrid = true;
inline bool g_levelHasEventTrig = true;
inline uint64_t slKeyBits(const ShadowLite& sl) {
    if (!(sl.flags & kSlValid)) return 0;
    constexpr int i98c = slWordIndex(0x98c), i990 = slWordIndex(0x990);
    static_assert(i98c >= 0 && i990 >= 0, "the press-state bytes are carried");
    uint64_t press = (g_slKeyMask & 1) ? ((uint64_t)(sl.w[i98c] & 0xffffff00u) | ((uint64_t)sl.w[i990] << 32)) : 0;
    uint32_t pb = g_slPressBytes;
    pb &= ~(16u | 32u | 64u);
    if (!g_levelHasEventTrig) pb &= ~(4u | 8u);
    if (pb != 0x7F) {
        uint64_t keep = 0;
        for (int k = 0; k < 7; ++k) if (pb & (1u << k)) keep |= 0xFFull << (8 * (k + 1));
        press &= keep;
    }
    const uint64_t bits = ((g_slKeyMask & 2) ? (uint64_t)sl.hold : 0) | ((g_slKeyMask & 4) ? ((uint64_t)(sl.flags2 & kSlLastBtn) << 4) : 0) | ((g_slKeyMask & 8) ? ((uint64_t)(sl.flags & (kSlDashOn | kSlDashFirst)) << 8) : 0);
    return ((press + 1) * 0x9E3779B97F4A7C15ull) ^ ((bits + 1) * 0xC2B2AE3D27D4EB4Full) ^ 0x5851F42D4C957F2Dull;
}

inline uint64_t slKeyBitsOf(uint32_t ref) {
    const ShadowLite* p = slOf(ref);
    return p ? slKeyBits(*p) : 0;
}

}
}
