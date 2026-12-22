
#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace dp {
inline bool g_spawnLogShare = true;
namespace gdtrig {

inline std::atomic<long long> g_sharedConstClones{0};

template <class T>
class SharedConst {
public:
    SharedConst() : p_(std::make_shared<T>()) {}
    SharedConst(const T& v) : p_(std::make_shared<T>(v)) {}
    SharedConst(T&& v) : p_(std::make_shared<T>(std::move(v))) {}
    SharedConst& operator=(const T& v) { p_ = std::make_shared<T>(v); return *this; }
    SharedConst& operator=(T&& v) { p_ = std::make_shared<T>(std::move(v)); return *this; }

    const T& get() const { return *p_; }
    const T& operator*() const { return *p_; }
    const T* operator->() const { return p_.get(); }
    operator const T&() const { return *p_; }

    T& mut() {
        if (p_.use_count() > 1) { p_ = std::make_shared<T>(*p_); g_sharedConstClones.fetch_add(1, std::memory_order_relaxed); }
        return *p_;
    }

    auto begin() const { return p_->begin(); }
    auto end() const { return p_->end(); }
    size_t size() const { return p_->size(); }
    bool empty() const { return p_->empty(); }
    template <class K> auto find(const K& k) const { return p_->find(k); }
    template <class K> size_t count(const K& k) const { return p_->count(k); }
    template <class K> const auto& at(const K& k) const { return p_->at(k); }
    template <class K> const auto& operator[](const K& k) const { return std::as_const(*p_)[k]; }

    template <class... A> auto insert(A&&... a) { return mut().insert(std::forward<A>(a)...); }
    template <class... A> auto emplace(A&&... a) { return mut().emplace(std::forward<A>(a)...); }
    template <class... A> auto emplace_back(A&&... a) -> decltype(auto) { return mut().emplace_back(std::forward<A>(a)...); }
    template <class... A> void push_back(A&&... a) { mut().push_back(std::forward<A>(a)...); }
    template <class... A> auto erase(A&&... a) { return mut().erase(std::forward<A>(a)...); }
    template <class... A> void assign(A&&... a) { mut().assign(std::forward<A>(a)...); }
    template <class... A> void reserve(A&&... a) { mut().reserve(std::forward<A>(a)...); }
    void clear() { mut().clear(); }
    const auto& front() const { return p_->front(); }
    const auto& back() const { return p_->back(); }
    const auto* data() const { return p_->data(); }

private:
    std::shared_ptr<T> p_;
};

class IntList {
public:
    IntList() : p_(emptyVec()) {}
    IntList(const std::vector<int>& v) : p_(v.empty() ? emptyVec() : std::make_shared<const std::vector<int>>(v)) {}
    IntList(std::vector<int>&& v) : p_(v.empty() ? emptyVec() : std::make_shared<const std::vector<int>>(std::move(v))) {}
    IntList& operator=(const std::vector<int>& v) { return *this = IntList(v); }
    operator const std::vector<int>&() const { return *p_; }
    const std::vector<int>& get() const { return *p_; }
    auto begin() const { return p_->begin(); }
    auto end() const { return p_->end(); }
    size_t size() const { return p_->size(); }
    bool empty() const { return p_->empty(); }
    int operator[](size_t i) const { return (*p_)[i]; }
    int front() const { return p_->front(); }
    int back() const { return p_->back(); }
    const int* data() const { return p_->data(); }
    bool operator==(const IntList& o) const { return *p_ == *o.p_; }
    bool operator!=(const IntList& o) const { return *p_ != *o.p_; }

private:
    static const std::shared_ptr<const std::vector<int>>& emptyVec() { static const std::shared_ptr<const std::vector<int>> e = std::make_shared<const std::vector<int>>(); return e; }
    std::shared_ptr<const std::vector<int>> p_;
};

class IntSpan {
public:
    IntSpan() = default;
    explicit IntSpan(const std::vector<int>& v) : p_(v.data()), n_((uint32_t)v.size()) {}
    const int* begin() const { return p_; }
    const int* end() const { return p_ + n_; }
    size_t size() const { return n_; }
    bool empty() const { return n_ == 0; }
    int operator[](size_t i) const { return p_[i]; }
    int front() const { return p_[0]; }
    int back() const { return p_[n_ - 1]; }
    const int* data() const { return p_; }
    bool operator==(const IntSpan& o) const { return n_ == o.n_ && std::equal(p_, p_ + n_, o.p_); }
    bool operator!=(const IntSpan& o) const { return !(*this == o); }
private:
    const int* p_ = nullptr;
    uint32_t n_ = 0;
};

inline std::atomic<long long> g_cowPageCopies{0}, g_cowPageClones{0};
inline bool cowPagesEager() { static const bool e = std::getenv("COWPAGES_EAGER") != nullptr; return e; }

struct Hash2 {
    uint64_t a = 0x243f6a8885a308d3ULL, b = 0x13198a2e03707344ULL;
    static uint64_t mixA(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); h *= 0xff51afd7ed558ccdULL; return h ^ (h >> 32); }
    static uint64_t mixB(uint64_t h, uint64_t v) { h += v * 0xc2b2ae3d27d4eb4fULL; h ^= h >> 29; h *= 0x94d049bb133111ebULL; return h ^ (h >> 31); }
    void add(uint64_t v) { a = mixA(a, v); b = mixB(b, v); }
    void addD(double d) { uint64_t u; std::memcpy(&u, &d, 8); add(u); }
    void addF(float f) { uint32_t u; std::memcpy(&u, &f, 4); add((uint64_t)u); }
    void addF2(float f, float g) { uint32_t u, w; std::memcpy(&u, &f, 4); std::memcpy(&w, &g, 4); add((uint64_t)u | ((uint64_t)w << 32)); }
    void addH(const Hash2& o) { add(o.a); add(o.b); }

    void sumInto(uint64_t& sa, uint64_t& sb) const { sa += a; sb += b; }
    bool operator==(const Hash2& o) const { return a == o.a && b == o.b; }
    bool operator!=(const Hash2& o) const { return !(*this == o); }
};

template <class T, size_t kSeg = 256>
class SharedLog {
public:
    size_t size() const { return segs_.size() * kSeg + tail_.size(); }
    bool empty() const { return segs_.empty() && tail_.empty(); }
    const T& operator[](size_t i) const { const size_t s = i / kSeg; return s < segs_.size() ? (*segs_[s])[i % kSeg] : tail_[i - segs_.size() * kSeg]; }
    const T& back() const { return (*this)[size() - 1]; }
    void push_back(const T& x) {
        tail_.push_back(x);
        if (g_spawnLogShare && tail_.size() >= kSeg) { segs_.push_back(std::make_shared<const std::vector<T>>(std::move(tail_))); tail_ = std::vector<T>(); tail_.reserve(0); }
    }
    class const_iterator {
    public:
        const_iterator(const SharedLog* l, size_t i) : l_(l), i_(i) {}
        const T& operator*() const { return (*l_)[i_]; }
        const T* operator->() const { return &(*l_)[i_]; }
        const_iterator& operator++() { ++i_; return *this; }
        bool operator!=(const const_iterator& o) const { return i_ != o.i_; }
        bool operator==(const const_iterator& o) const { return i_ == o.i_; }
    private:
        const SharedLog* l_; size_t i_;
    };
    const_iterator begin() const { return const_iterator(this, 0); }
    const_iterator end() const { return const_iterator(this, size()); }
private:
    std::vector<std::shared_ptr<const std::vector<T>>> segs_;
    std::vector<T> tail_;
};

template <class T, unsigned Shift = 5>
class CowPages {
    static constexpr size_t kN = (size_t)1 << Shift, kMask = kN - 1;

    struct Page { T v[kN]; mutable std::atomic<uint64_t> ha{0}, hb{0}; mutable std::atomic<bool> hok{false};
        Page() : v{} {}
        Page(const Page& o) { for (size_t i = 0; i < kN; ++i) v[i] = o.v[i]; const bool ok = o.hok.load(std::memory_order_acquire); if (ok) { ha.store(o.ha.load(std::memory_order_relaxed), std::memory_order_relaxed); hb.store(o.hb.load(std::memory_order_relaxed), std::memory_order_relaxed); hok.store(true, std::memory_order_relaxed); } }
        Page& operator=(const Page& o) { for (size_t i = 0; i < kN; ++i) v[i] = o.v[i]; ha.store(o.ha.load(std::memory_order_relaxed), std::memory_order_relaxed); hb.store(o.hb.load(std::memory_order_relaxed), std::memory_order_relaxed); hok.store(o.hok.load(std::memory_order_acquire), std::memory_order_relaxed); return *this; } };
public:
    CowPages() = default;
    CowPages(const CowPages& o) : chunks_(o.chunks_), n_(o.n_), np_(o.np_) { copied(); }
    CowPages& operator=(const CowPages& o) { if (this != &o) { chunks_ = o.chunks_; n_ = o.n_; np_ = o.np_; copied(); } return *this; }

    void assignNear(const CowPages& o) {
        if (this == &o) return;
        if (chunks_.size() != o.chunks_.size() || cowPagesEager()) { *this = o; return; }
        for (size_t i = 0; i < chunks_.size(); ++i) if (chunks_[i] != o.chunks_[i]) chunks_[i] = o.chunks_[i];
        n_ = o.n_; np_ = o.np_;
        g_cowPageCopies.fetch_add(1, std::memory_order_relaxed);
    }
    CowPages(CowPages&&) noexcept = default;
    CowPages& operator=(CowPages&&) noexcept = default;

    size_t size() const { return n_; }
    bool empty() const { return n_ == 0; }

    double pageShare() const { double s = 0.0; for (size_t pi = 0; pi < np_; ++pi) { const long uc = pageAt(pi).use_count(); s += 1.0 / (double)(uc > 0 ? uc : 1); } return s; }
    static constexpr size_t pageBytes() { return sizeof(Page); }

    size_t pagesNotShared(const CowPages& o) const { size_t n = 0; for (size_t pi = 0; pi < np_ && pi < o.np_; ++pi) if (pageAt(pi) != o.pageAt(pi)) ++n; return n; }

    const T* pageData(size_t pi) const { return pageAt(pi)->v; }
    static constexpr size_t pageElems() { return kN; }

    template <class SP, class SC> size_t collectPtrs(SP& pages, SC& chunks) const {
        for (size_t ci = 0; ci < chunks_.size(); ++ci) { chunks.insert((const void*)chunks_[ci].get()); for (size_t k = 0; k < kChunkN && (ci << kChunkShift) + k < np_; ++k) pages.insert((const void*)chunks_[ci]->p[k].get()); }
        return chunks_.capacity() * sizeof(std::shared_ptr<Chunk>);
    }
    static constexpr size_t chunkBytes() { return sizeof(Chunk); }

    class Interner {
    public:
        void clear() { m_.clear(); }
        size_t seen = 0, replaced = 0;
    private:
        friend class CowPages;
        std::unordered_map<uint64_t, std::vector<std::shared_ptr<Page>>> m_;
    };

    struct Rep { std::vector<std::shared_ptr<Page>> v; uint64_t epoch = 0; size_t seen = 0, replaced = 0; };
    void internRep(Rep& r) {
        if (r.v.size() < np_) r.v.resize(np_);
        for (size_t ci = 0; ci < chunks_.size(); ++ci) {
            std::shared_ptr<Chunk>& ch = chunks_[ci];
            if (ch.use_count() > 1) continue;
            for (size_t k = 0; k < kChunkN && (ci << kChunkShift) + k < np_; ++k) {
                std::shared_ptr<Page>& sp = ch->p[k];
                if (sp.use_count() > 1) continue;
                ++r.seen;
                std::shared_ptr<Page>& rp = r.v[(ci << kChunkShift) + k];
                if (rp && std::memcmp(rp->v, sp->v, sizeof(sp->v)) == 0) { sp = rp; ++r.replaced; } else rp = sp;
            }
        }
    }
    void internPrivate(Interner& in) {
        for (size_t ci = 0; ci < chunks_.size(); ++ci) {
            std::shared_ptr<Chunk>& ch = chunks_[ci];
            if (ch.use_count() > 1) continue;
            for (size_t k = 0; k < kChunkN && (ci << kChunkShift) + k < np_; ++k) {
                std::shared_ptr<Page>& sp = ch->p[k];
                if (sp.use_count() > 1) continue;
                ++in.seen;
                const uint64_t* w = reinterpret_cast<const uint64_t*>(sp->v);
                uint64_t h = 1469598103934665603ULL;
                for (size_t q = 0; q < sizeof(sp->v) / 8; ++q) { h ^= w[q]; h *= 1099511628211ULL; h ^= h >> 29; }
                std::vector<std::shared_ptr<Page>>& vec = in.m_[h];
                bool found = false;
                for (const std::shared_ptr<Page>& q : vec) if (std::memcmp(q->v, sp->v, sizeof(sp->v)) == 0) { sp = q; ++in.replaced; found = true; break; }
                if (!found) vec.push_back(sp);
            }
        }
    }
    const T& operator[](size_t i) const { return pageAt(i >> Shift)->v[i & kMask]; }
    const T& front() const { return (*this)[0]; }
    const T& back() const { return (*this)[n_ - 1]; }

    T& mut(size_t i) { return own(i >> Shift).v[i & kMask]; }
    void push_back(const T& x) {
        if ((n_ & kMask) == 0) {
            if ((np_ & kChunkMask) == 0) chunks_.push_back(std::make_shared<Chunk>());
            else if (chunks_.back().use_count() > 1) chunks_.back() = std::make_shared<Chunk>(*chunks_.back());
            chunks_.back()->p[np_ & kChunkMask] = std::make_shared<Page>();
            ++np_;
        }
        own(n_ >> Shift).v[n_ & kMask] = x;
        ++n_;
    }
    void assign(size_t n, const T& x) {
        chunks_.clear(); n_ = 0; np_ = 0;
        if (n == 0) return;
        auto full = std::make_shared<Page>();
        for (size_t k = 0; k < kN; ++k) full->v[k] = x;
        np_ = (n + kMask) >> Shift;
        for (size_t c = 0; c < ((np_ + kChunkMask) >> kChunkShift); ++c) {
            auto ch = std::make_shared<Chunk>();
            for (size_t k = 0; k < kChunkN && (c << kChunkShift) + k < np_; ++k) ch->p[k] = full;
            chunks_.push_back(std::move(ch));
        }
        n_ = n;
    }
    void clear() { chunks_.clear(); n_ = 0; np_ = 0; }

    class const_iterator {
    public:
        const_iterator(const CowPages* c, size_t i) : c_(c), i_(i) {}
        const T& operator*() const { return (*c_)[i_]; }
        const T* operator->() const { return &(*c_)[i_]; }
        const_iterator& operator++() { ++i_; return *this; }
        bool operator!=(const const_iterator& o) const { return i_ != o.i_; }
        bool operator==(const const_iterator& o) const { return i_ == o.i_; }
    private:
        const CowPages* c_; size_t i_;
    };
    const_iterator begin() const { return const_iterator(this, 0); }
    const_iterator end() const { return const_iterator(this, n_); }

    template <class F>
    Hash2 pagesHash(F&& f) const {
        Hash2 r;
        for (size_t pi = 0; pi < np_; ++pi) {
            const Page& p = *pageAt(pi);
            if (!p.hok.load(std::memory_order_acquire)) { Hash2 h; f(p.v, std::min(kN, n_ - (pi << Shift)), h); p.ha.store(h.a, std::memory_order_relaxed); p.hb.store(h.b, std::memory_order_relaxed); p.hok.store(true, std::memory_order_release); ++hashedPages_; }
            r.a += Hash2::mixA(p.ha.load(std::memory_order_relaxed), (uint64_t)pi); r.b += Hash2::mixB(p.hb.load(std::memory_order_relaxed), (uint64_t)pi);
        }
        r.add((uint64_t)n_);
        return r;
    }
    long long hashedPages() const { return hashedPages_; }

    size_t pageCount() const { return np_; }
    static constexpr size_t pageOf(size_t i) { return i >> Shift; }

    class Watch {
    public:
        void clear() { seen_.clear(); }
        template <class Idx>
        size_t differing(const CowPages& c, const Idx& which) const {
            if (seen_.size() != which.size()) return which.size();
            size_t d = 0;
            for (size_t k = 0; k < which.size(); ++k) d += seen_[k] != c.pageAt((size_t)which[k]) ? 1 : 0;
            return d;
        }
        template <class Idx, class F>
        void sync(const CowPages& c, const Idx& which, F&& f) {
            if (seen_.size() != which.size()) seen_.assign(which.size(), nullptr);
            for (size_t k = 0; k < which.size(); ++k) {
                const std::shared_ptr<Page>& p = c.pageAt((size_t)which[k]);
                if (seen_[k] != p) { seen_[k] = p; f(k); }
            }
        }
    private:
        std::vector<std::shared_ptr<Page>> seen_;
    };

    size_t ownedPages() const { size_t k = 0; for (size_t pi = 0; pi < np_; ++pi) if (pageAt(pi).use_count() == 1 && chunks_[pi >> kChunkShift].use_count() == 1) ++k; return k; }

private:
    Page& own(size_t pi) {
        std::shared_ptr<Chunk>& ch = chunks_[pi >> kChunkShift];
        if (ch.use_count() > 1) ch = std::make_shared<Chunk>(*ch);
        std::shared_ptr<Page>& p = ch->p[pi & kChunkMask];
        if (p.use_count() > 1) { p = std::make_shared<Page>(*p); g_cowPageClones.fetch_add(1, std::memory_order_relaxed); }
        p->hok.store(false, std::memory_order_relaxed);
        return *p;
    }
    void copied() {
        g_cowPageCopies.fetch_add(1, std::memory_order_relaxed);
        if (cowPagesEager()) for (size_t pi = 0; pi < np_; ++pi) { std::shared_ptr<Chunk>& ch = chunks_[pi >> kChunkShift]; if (ch.use_count() > 1) ch = std::make_shared<Chunk>(*ch); std::shared_ptr<Page>& p = ch->p[pi & kChunkMask]; p = std::make_shared<Page>(*p); }
    }

    static constexpr size_t kChunkShift = 6, kChunkN = (size_t)1 << kChunkShift, kChunkMask = kChunkN - 1;
    struct Chunk { std::shared_ptr<Page> p[kChunkN]; };
    const std::shared_ptr<Page>& pageAt(size_t pi) const { return chunks_[pi >> kChunkShift]->p[pi & kChunkMask]; }
    std::vector<std::shared_ptr<Chunk>> chunks_;
    size_t n_ = 0, np_ = 0;
    mutable long long hashedPages_ = 0;
};

}
}
