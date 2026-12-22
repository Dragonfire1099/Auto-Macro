
#include "mod/playlayer_helpers.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJEffectManager.hpp>

using namespace p1;

#ifdef GEODE_IS_WINDOWS

constexpr double kFirstAttemptCount = 0.0;

class $modify(AttemptPinLayer, GJBaseGameLayer) {
    GDSOLVER_HOOK_GUARD()

    double getItemValue(int type, int id) {
        const double v = GJBaseGameLayer::getItemValue(type, id);
        if (type != 5 || !botDriving()) return v;

        if (g_attemptReadsSeen++ < 20)
            writeResult("attemptone: attempt count read on attempt " + std::to_string(g_attempt)
                        + ": the game has " + std::to_string((long long)v)
                        + (g_attemptOne ? ", answered as on the first attempt"
                           : g_attemptCount >= 0 ? ", answered as " + std::to_string(g_attemptCount)
                                                     + " (cfg attemptcount)"
                           : g_attemptAutoCount >= 0 ? ", answered as " + std::to_string(g_attemptAutoCount)
                                                     + " (attemptauto)"
                                                 : std::string(", left as it is")));
        if (g_attemptOne) {
            ++g_attemptReadsPinned;
            return kFirstAttemptCount;
        }

        const long long pin = g_attemptCount >= 0 ? g_attemptCount : g_attemptAutoCount;
        if (pin >= 0) {
            ++g_attemptReadsPinned;
            return (double)pin;
        }
        return v;
    }
};

class $modify(AttemptPinEffects, GJEffectManager) {
    GDSOLVER_HOOK_GUARD()

    template <class M> static std::string itemsText(const M& m) {
        std::map<int, int> s;
        for (const auto& kv : m) s[(int)kv.first] = (int)kv.second;
        std::string t; int n = 0;
        for (const auto& kv : s) { if (n++ >= 12) { t += " ..."; break; } t += " " + std::to_string(kv.first) + "=" + std::to_string(kv.second); }
        return t.empty() ? " -" : t;
    }

    bool preludeTransfer() {
        if (g_attemptPrelude <= 0 || !attemptPinActive()) return false;
        if (!g_preludeHave) {
            if (m_persistentItemCountMap.empty()) return false;
            g_preludeKept.clear();
            for (const auto& kv : m_persistentItemCountMap) g_preludeKept.push_back({(int)kv.first, (int)kv.second});
            g_preludeHave = true;
            writeResult("attemptprelude: the kept items the first attempt left, taken as the start of every attempt:" + itemsText(m_persistentItemCountMap));
        }
        m_persistentItemCountMap.clear();
        for (const auto& kv : g_preludeKept) m_persistentItemCountMap[kv.first] = kv.second;
        GJEffectManager::transferPersistentItems();
        ++g_preludeRestores;
        return true;
    }
    void transferPersistentItems() {
        if (botDriving() && preludeTransfer()) {
            if (g_itemLog && g_itemLogLines < 200) { ++g_itemLogLines; writeResult(std::string("itemlog: transfer prelude | kept:") + itemsText(m_persistentItemCountMap) + " | live after:" + itemsText(m_itemCountMap)); }
            return;
        }
        if (g_itemLog && botDriving()) {
            const bool pin = attemptPinActive();
            const std::string kept = itemsText(m_persistentItemCountMap), before = itemsText(m_itemCountMap);
            if (g_itemLogLines < 200 && (kept != " -" || before != " -")) {
                ++g_itemLogLines;

                if (pin) ++g_persistTransfersSkipped;
                else GJEffectManager::transferPersistentItems();
                writeResult(std::string("itemlog: transfer pin ") + (pin ? "on" : "off") + " | kept:" + kept + " | live before:" + before + " | live after:" + itemsText(m_itemCountMap));
                return;
            }
        }
        if (attemptPinActive()) {

            if (g_persistTransfersSkipped < 5) {
                std::string kept;
                int n = 0;
                for (const auto& kv : m_persistentItemCountMap) {
                    if (n++ >= 8) { kept += " ..."; break; }
                    kept += " " + std::to_string(kv.first) + "=" + std::to_string(kv.second);
                }
                writeResult("attemptpin: kept items not carried over (" + std::to_string(m_persistentItemCountMap.size()) + " kept:" + kept + ")");
            }
            ++g_persistTransfersSkipped;
            return;
        }
        GJEffectManager::transferPersistentItems();
    }
};

#endif
