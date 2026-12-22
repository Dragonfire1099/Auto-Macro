#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace solver {

template <class Object>
class LentGroups {
public:
    template <class Say>
    LentGroups(Object* o, Say&& say) : m_obj(o), m_held(o->m_groups) {
        const int count = (int)o->m_groupCount;
        const int used = std::clamp(count, 0, 10);
        const short* const own = m_held ? m_held->data() : nullptr;
        const int readable = readableWords(own, used);
        for (int i = 0; i < readable; ++i) words[i] = own[i];
        if (count < 0 || count > 10 || readable < used) {
            static int s_seen = 0;
            if (s_seen < kLines) {
                std::string held;
                for (int i = 0; i < readable; ++i) held += (i ? "." : "") + std::to_string((int)words[i]);
                char ptr[32];
                std::snprintf(ptr, sizeof(ptr), "%p", static_cast<const void*>(own));
                ++s_seen;
                say("savegroups: uid=" + std::to_string(o->m_uniqueID) + " id=" + std::to_string(o->m_objectID) + " groupCount=" + std::to_string(count)
                    + " m_groups=" + ptr + " readableWords=" + std::to_string(readable) + " of " + std::to_string(used) + " words=" + (held.empty() ? "-" : held)
                    + (s_seen == kLines ? " (further ones are not printed)" : ""));
            }
        }
        o->m_groups = &words;
    }
    ~LentGroups() { m_obj->m_groups = m_held; }
    LentGroups(LentGroups const&) = delete;
    LentGroups& operator=(LentGroups const&) = delete;

    std::array<short, 10> words{};

private:
    static constexpr int kLines = 20;

    static int readableWords(const short* p, int want) {
        if (!p) return 0;
#ifdef _WIN32
        int n = 0;
        while (n < want) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(p + n, &mbi, sizeof(mbi)) != sizeof(mbi) || mbi.State != MEM_COMMIT
                || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
                break;
            const auto* end = reinterpret_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
            const auto here = (end - reinterpret_cast<const char*>(p + n)) / (std::ptrdiff_t)sizeof(short);
            if (here <= 0) break;
            n = (int)std::min<std::ptrdiff_t>(want, n + here);
        }
        return n;
#else
        return want;
#endif
    }

    Object* const m_obj;
    std::array<short, 10>* const m_held;
};

}
