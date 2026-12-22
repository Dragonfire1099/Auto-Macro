
#pragma once
#include <cstdlib>
#include <string>
namespace p1 {

constexpr long long kRngEarlySeed = 0x48c67641LL;

inline long long rngEarlyParse(const std::string& val) {
    if (val == "1") return kRngEarlySeed;
    if (!val.empty() && val.size() < 19 && val.find_first_not_of("0123456789") == std::string::npos) { const long long n = std::strtoll(val.c_str(), nullptr, 10); if (n > 1) return n; }
    return 0;
}
}
