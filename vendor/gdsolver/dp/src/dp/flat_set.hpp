#pragma once

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace dp {

template <class T>
class FlatSet {
    std::vector<T> v_;
public:
    using value_type = T;
    using iterator = typename std::vector<T>::const_iterator;
    using const_iterator = iterator;
    FlatSet() = default;
    template <class It> FlatSet(It a, It b) { insert(a, b); }
    iterator begin() const { return v_.cbegin(); }
    iterator end() const { return v_.cend(); }
    size_t size() const { return v_.size(); }
    bool empty() const { return v_.empty(); }
    void clear() { v_.clear(); }
    std::pair<iterator, bool> insert(const T& x) {
        if (v_.empty() || v_.back() < x) { v_.push_back(x); return {v_.cend() - 1, true}; }
        auto it = std::lower_bound(v_.begin(), v_.end(), x);
        if (it != v_.end() && !(x < *it)) return {iterator(it), false};
        it = v_.insert(it, x);
        return {iterator(it), true};
    }
    template <class It> void insert(It a, It b) { for (; a != b; ++a) insert(*a); }
    size_t count(const T& x) const { return std::binary_search(v_.begin(), v_.end(), x) ? 1 : 0; }
    iterator find(const T& x) const {
        auto it = std::lower_bound(v_.cbegin(), v_.cend(), x);
        return (it != v_.cend() && !(x < *it)) ? it : v_.cend();
    }
    size_t erase(const T& x) {
        auto it = std::lower_bound(v_.begin(), v_.end(), x);
        if (it == v_.end() || x < *it) return 0;
        v_.erase(it);
        return 1;
    }
    iterator erase(iterator it) { return v_.erase(it); }
    void swap(FlatSet& o) noexcept { v_.swap(o.v_); }
    bool operator==(const FlatSet& o) const { return v_ == o.v_; }
    bool operator!=(const FlatSet& o) const { return v_ != o.v_; }
};

}
