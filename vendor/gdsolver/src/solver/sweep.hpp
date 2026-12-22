#pragma once
#include <bitset>
namespace orbtrace {
inline long long g_lastPress = -1;
inline int g_lines = 0;
inline void reset() { g_lastPress = -1; }
}
namespace padtrace {
inline int g_lines = 0;
inline void reset() { g_lines = 0; }
}

namespace touchseed {
inline std::unordered_map<int, int> g_first;

inline int g_p2 = 0;

inline int g_calls = 0;
inline void reset() { g_first.clear(); g_p2 = 0; g_calls = 0; }
}

namespace touchfire {
inline std::unordered_map<int, int> g_first;
inline int g_p2 = 0;
inline int g_calls = 0;
inline void reset() { g_first.clear(); g_p2 = 0; g_calls = 0; }
}

namespace effectfire {
inline std::unordered_map<int, int> g_first;
inline void reset() { g_first.clear(); }
}

namespace portalseed {
inline std::unordered_map<int, int> g_first;
inline std::unordered_map<int, int> g_first2;
inline int g_calls = 0;
inline void reset() { g_first.clear(); g_first2.clear(); g_calls = 0; }
}

namespace padseed {
inline std::unordered_map<int, int> g_first;
inline int g_calls = 0;
inline void reset() { g_first.clear(); g_calls = 0; }
}

namespace ringseed {
inline std::vector<std::pair<int, int>> g_fired;
inline std::vector<std::pair<int, int>> g_fired2;
inline int g_calls = 0;

inline std::vector<std::pair<int, int>> g_all;
inline void noteAll(int uid, int tick) { if (g_all.empty() || g_all.back() != std::pair<int, int>{uid, tick}) g_all.push_back({uid, tick}); }

inline std::vector<std::pair<int, int>> g_events;
inline std::bitset<128> g_listened;
inline bool g_listenedRead = false;
inline void noteEvent(int event, int tick) {
    if (event < 0 || event >= 128 || !g_listened.test((size_t)event)) return;
    for (auto it = g_events.rbegin(); it != g_events.rend() && it->second == tick; ++it)
        if (it->first == event) return;
    g_events.push_back({event, tick});
}
inline void reset() { g_fired.clear(); g_fired2.clear(); g_all.clear(); g_events.clear(); g_listened.reset(); g_listenedRead = false; g_calls = 0; }
}
