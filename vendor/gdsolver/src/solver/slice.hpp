#pragma once

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace slice {

struct StrObj {
    int idx = -1;
    int id = -1;
    double x = 0.0, y = 0.0;
    std::vector<int> groups;
    bool parent = false;
    int camTarget51 = 0, camTarget71 = 0;
    int target51 = 0;
    int key71 = 0, key395 = 0, key401 = 0;
    bool noTouch = false;
    bool moveTo = false;
    bool orderedSpawn = false;
    std::vector<int> remap;

    std::vector<int> refs, parentOf;
    bool highDetail = false;
};

struct Options {
    bool positions = true;
    bool noTouchDeco = false;
    bool dropTriggers = false;

    bool aliasGroups = false;

    bool coveredHaz = false;

    bool removeUnread = false;

    int removeMode = 3;

    std::string protect;
};

struct Cut {
    bool ok = false;
    std::string refused;
    std::string head;
    std::vector<std::string_view> body;
    std::vector<StrObj> objs;

    std::vector<char> drop;

    std::vector<char> remove;
    size_t removed = 0;
    size_t objects = 0, dropped = 0;
    std::map<std::string, size_t> why;
    size_t positionalGroups = 0, relevantGroups = 0;
};

inline std::string_view kvGet(std::string_view kv, std::string_view key) {
    size_t p = 0;
    while (p < kv.size()) {
        const size_t c1 = kv.find(',', p);
        if (c1 == std::string_view::npos) break;
        const size_t c2 = kv.find(',', c1 + 1);
        const size_t e = (c2 == std::string_view::npos) ? kv.size() : c2;
        if (kv.substr(p, c1 - p) == key) return kv.substr(c1 + 1, e - c1 - 1);
        if (c2 == std::string_view::npos) break;
        p = c2 + 1;
    }
    return {};
}

inline double numOr(std::string_view s, double fallback) {
    if (s.empty()) return fallback;
    std::string t(s);
    char* end = nullptr;
    const double v = std::strtod(t.c_str(), &end);
    return (end && end != t.c_str()) ? v : fallback;
}

inline constexpr int kTypeDecoration = 7, kTypeTrigger = 20, kTypeArea = 45;
inline constexpr int kKeyframePoint = 3032;
inline bool isTeleport(int id) { return id == 747 || id == 2902 || id == 3022 || id == 3027; }
inline bool isCameraPos(int id) { return id == 2062 || id == 1914 || id == 2016; }

inline bool isMover(int id) {
    return id == 901 || id == 1346 || id == 1347 || id == 1814 || id == 2067 || id == 1007
           || id == 1006 || id == 1049 || id == 1585 || id == 1616;
}
inline bool isCosmetic(int id) {
    return id == 899 || id == 1006 || id == 2903 || id == 1818 || id == 1819 || id == 3029
           || id == 3030 || id == 3031 || id == 1934 || id == 3602 || id == 3603
           || (id >= 2904 && id <= 2924);
}

inline std::vector<int> intList(std::string_view s) {
    std::vector<int> out;
    for (size_t q = 0; q < s.size();) {
        const size_t d = s.find('.', q);
        const std::string_view one = s.substr(q, d == std::string_view::npos ? std::string_view::npos
                                                                            : d - q);
        const int v = (int)numOr(one, 0);
        if (v > 0) out.push_back(v);
        if (d == std::string_view::npos) break;
        q = d + 1;
    }
    return out;
}

inline std::unordered_set<int> readGroups(const std::vector<StrObj>& objs, int spawnGroup) {
    std::unordered_set<int> g;
    auto add = [&](int v) { if (v > 0) g.insert(v); };
    std::vector<std::pair<int, int>> remap;
    for (const auto& o : objs) {
        add(o.key71); add(o.key395); add(o.key401);

        if (o.id == 901 && o.moveTo) add(o.target51);
        switch (o.id) {
            case 1346: case 2067: case 2915: case 747: case 2902: case 3022: case 3027: case 3032:
            case 2062: case 1914: case 2016: case 3006: case 3007: case 3008:
                add(o.target51);
                break;
            case 1268:
                for (size_t k = 0; k + 1 < o.remap.size(); k += 2) remap.emplace_back(o.remap[k], o.remap[k + 1]);
                break;
            default: break;
        }
    }
    add(spawnGroup);

    for (const auto& [from, to] : remap) { add(from); add(to); }
    return g;
}

inline std::unordered_set<int> targetGroups(const std::vector<StrObj>& objs) {
    std::unordered_set<int> g;
    for (const auto& o : objs)
        if (o.target51 > 0) g.insert(o.target51);
    return g;
}

struct LiveObj {
    int id = 0, type = -1;
    std::vector<int> groups;
    bool effect = false;
    int target = 0, center = 0, tmodCenter = 0;
    bool moveTarget = false, dynamic = false;

    int uid = 0;
    bool hitBox = false;
    float rx0 = 0, ry0 = 0, rx1 = 0, ry1 = 0;
};

inline Cut cut(const std::string& raw, const std::vector<LiveObj>& live, const Options& opt = {}) {
    Cut c;
    const std::string_view all(raw);
    const size_t h = all.find(';');
    if (h == std::string_view::npos) { c.refused = "no objects in the level string"; return c; }
    c.head = std::string(all.substr(0, h));
    for (size_t p = h + 1;;) {
        const size_t e = all.find(';', p);
        c.body.push_back(all.substr(p, e == std::string_view::npos ? std::string_view::npos
                                                                   : e - p));
        if (e == std::string_view::npos) break;
        p = e + 1;
    }
    c.drop.assign(c.body.size(), 0);
    c.remove.assign(c.body.size(), 0);
    for (size_t i = 0; i < c.body.size(); ++i) {
        const std::string_view p = c.body[i];
        if (p.empty()) continue;
        StrObj o;
        o.idx = (int)i;
        o.id = (int)numOr(kvGet(p, "1"), -1);
        o.x = numOr(kvGet(p, "2"), 0.0);
        o.y = numOr(kvGet(p, "3"), 0.0);
        o.groups = intList(kvGet(p, "57"));
        o.parent = kvGet(p, "34") == "1";
        o.target51 = (int)numOr(kvGet(p, "51"), 0);
        if (opt.removeUnread) {
            o.key71 = (int)numOr(kvGet(p, "71"), 0);
            o.key395 = (int)numOr(kvGet(p, "395"), 0);
            o.key401 = (int)numOr(kvGet(p, "401"), 0);
        }
        if (isCameraPos(o.id)) {
            o.camTarget51 = o.target51;
            o.camTarget71 = (int)numOr(kvGet(p, "71"), 0);
        }
        o.noTouch = kvGet(p, "121") == "1";
        o.moveTo = kvGet(p, "100") == "1" || kvGet(p, "397") == "1";
        if (opt.coveredHaz) {
            o.highDetail = kvGet(p, "103") == "1";
            o.parentOf = intList(kvGet(p, "274"));
            if (!isCosmetic(o.id))
                for (const char* k : {"51", "71", "395", "401", "442"}) {
                    const std::vector<int> v = intList(kvGet(p, k));
                    o.refs.insert(o.refs.end(), v.begin(), v.end());
                }
        }
        if (o.id == 1268) {
            o.orderedSpawn = kvGet(p, "441") == "1";
            o.remap = intList(kvGet(p, "442"));
        }
        c.objs.push_back(std::move(o));
    }
    c.objects = c.objs.size();
    if (c.objs.empty()) { c.refused = "no objects in the level string"; return c; }

    std::unordered_map<int, int> typeOf;
    std::unordered_set<int> mixed;
    for (const auto& o : live) {
        auto [it, fresh] = typeOf.emplace(o.id, o.type);
        if (!fresh && it->second != o.type) mixed.insert(o.id);
    }
    auto typeOfId = [&](int id) {
        if (mixed.count(id)) return -1;
        auto it = typeOf.find(id);
        return it == typeOf.end() ? -1 : it->second;
    };

    std::unordered_map<int, int> otherType;
    if (opt.noTouchDeco) {
        std::unordered_map<int, std::set<int>> kinds;
        std::unordered_map<int, size_t> liveDeco, strNoTouch;
        for (const auto& o : live) {
            if (!mixed.count(o.id)) continue;
            kinds[o.id].insert(o.type);
            if (o.type == kTypeDecoration) ++liveDeco[o.id];
        }
        for (const auto& o : c.objs)
            if (mixed.count(o.id) && o.noTouch) ++strNoTouch[o.id];
        for (const auto& [id, ks] : kinds) {
            if (ks.size() != 2 || !ks.count(kTypeDecoration) || liveDeco[id] != strNoTouch[id])
                continue;
            for (int k : ks)
                if (k != kTypeDecoration) otherType[id] = k;
        }
    }
    auto typeOfObj = [&](const StrObj& o) {
        const auto it = otherType.find(o.id);
        if (it != otherType.end()) return o.noTouch ? kTypeDecoration : it->second;
        return typeOfId(o.id);
    };

    std::unordered_set<int> relevant, refG;
    for (const auto& o : live) {

        if (o.type != kTypeDecoration || o.id == kKeyframePoint)
            relevant.insert(o.groups.begin(), o.groups.end());
    }
    struct Reads { int target; std::vector<int> pos; };
    std::vector<Reads> reads;
    for (const auto& o : live) {
        if (!o.effect || o.target == 0) continue;
        Reads r{o.target, {}};
        if (o.center > 0) r.pos.push_back(o.center);
        if (o.tmodCenter > 0) r.pos.push_back(o.tmodCenter);
        if (o.moveTarget || o.dynamic) r.pos.push_back(o.target);
        if (o.type == kTypeArea) r.pos.push_back(o.target);
        reads.push_back(std::move(r));
        if (isTeleport(o.id) || isCameraPos(o.id)) refG.insert(o.target);
    }
    for (const auto& o : c.objs) {
        if (o.camTarget51 > 0) refG.insert(o.camTarget51);
        if (o.camTarget71 > 0) refG.insert(o.camTarget71);
    }
    const int spawnGroup = (int)numOr(kvGet(c.head, "kA36"), 0);
    if (spawnGroup > 0) refG.insert(spawnGroup);

    for (;;) {
        const size_t r0 = relevant.size(), p0 = refG.size();
        relevant.insert(refG.begin(), refG.end());
        for (const auto& r : reads)
            if (relevant.count(r.target)) refG.insert(r.pos.begin(), r.pos.end());
        if (opt.aliasGroups)
            for (const auto& o : live)
                if (std::any_of(o.groups.begin(), o.groups.end(), [&](int g) { return refG.count(g) > 0; }))
                    relevant.insert(o.groups.begin(), o.groups.end());
        if (relevant.size() == r0 && refG.size() == p0) break;
    }
    c.positionalGroups = refG.size();
    c.relevantGroups = relevant.size();

    std::set<int> extent;
    {
        const StrObj *xmin = &c.objs[0], *xmax = &c.objs[0], *ymin = &c.objs[0], *ymax = &c.objs[0];
        for (const auto& o : c.objs) {
            if (o.x < xmin->x) xmin = &o;
            if (o.x >= xmax->x) xmax = &o;
            if (o.y < ymin->y) ymin = &o;
            if (o.y >= ymax->y) ymax = &o;
        }
        extent = {xmin->idx, xmax->idx, ymin->idx, ymax->idx};
    }

    std::vector<char> inert(c.objs.size(), 0);
    size_t orderedKept = 0;
    if (opt.dropTriggers) {
        std::unordered_set<int> R, ordered;
        for (const auto& o : live) {
            if (o.type != kTypeDecoration && o.type != kTypeTrigger)
                R.insert(o.groups.begin(), o.groups.end());
            if (!o.effect) continue;
            if (o.center > 0) R.insert(o.center);
            if (o.tmodCenter > 0) R.insert(o.tmodCenter);
            if (o.target > 0 && !(o.type == kTypeTrigger && isMover(o.id))) R.insert(o.target);
        }
        for (const auto& o : c.objs) {
            if (o.camTarget51 > 0) R.insert(o.camTarget51);
            if (o.camTarget71 > 0) R.insert(o.camTarget71);
            R.insert(o.remap.begin(), o.remap.end());
            if (o.orderedSpawn && o.target51 > 0) ordered.insert(o.target51);
        }
        if (spawnGroup > 0) R.insert(spawnGroup);

        if (opt.aliasGroups)
            for (const auto& o : live)
                if (std::any_of(o.groups.begin(), o.groups.end(), [&](int g) { return refG.count(g) > 0; }))
                    R.insert(o.groups.begin(), o.groups.end());

        auto actsOutside = [&](const StrObj& o) {
            if (isMover(o.id)) return o.target51 > 0 ? !R.count(o.target51) : isCosmetic(o.id);
            return o.target51 <= 0 && isCosmetic(o.id);
        };

        for (;;) {
            const size_t r0 = R.size();
            for (const auto& o : c.objs) {
                if (typeOfObj(o) != kTypeTrigger || actsOutside(o)) continue;
                R.insert(o.groups.begin(), o.groups.end());
                if (o.target51 > 0) R.insert(o.target51);
            }
            if (R.size() == r0) break;
        }
        for (size_t i = 0; i < c.objs.size(); ++i) {
            const StrObj& o = c.objs[i];
            if (typeOfObj(o) != kTypeTrigger || extent.count(o.idx) || !actsOutside(o)) continue;
            if (std::any_of(o.groups.begin(), o.groups.end(),
                            [&](int g) { return ordered.count(g) > 0; })) {
                ++orderedKept;
                continue;
            }
            inert[i] = 1;
        }
    }

    std::unordered_set<int> readG;
    if (opt.removeUnread) {
        readG = readGroups(c.objs, spawnGroup);
        for (const int g : intList(opt.protect)) readG.insert(g);
    }

    for (size_t i = 0; i < c.objs.size(); ++i) {
        const StrObj& o = c.objs[i];
        const int t = typeOfObj(o);
        const char* why = nullptr;
        if (t == kTypeTrigger && inert[i]) {
            c.drop[(size_t)o.idx] = 2;
            ++c.dropped;
            ++c.why["drop:trigger-inert"];
            continue;
        }
        if (t == kTypeTrigger) why = "keep:trigger";
        else if (t == kTypeArea) why = "keep:area-trigger";
        else if (t < 0) why = "keep:unmapped";
        else if (t != kTypeDecoration) why = "keep:gameplay";
        else if (o.id == kKeyframePoint) why = "keep:keyframe-point";
        else if (extent.count(o.idx)) why = "keep:deco-extent";
        else if (opt.positions && std::any_of(o.groups.begin(), o.groups.end(),
                                              [&](int g) { return refG.count(g) > 0; }))
            why = "keep:deco-referenced-as-position";
        else if (o.parent) why = "keep:deco-group-parent";
        if (why) { ++c.why[why]; continue; }
        c.drop[(size_t)o.idx] = 1;
        ++c.dropped;
        const bool byNoTouch = otherType.count(o.id) > 0;
        ++c.why[byNoTouch ? "drop:deco-no-touch"
                          : o.groups.empty() ? "drop:deco-ungrouped" : "drop:deco-grouped"];
        if (opt.removeUnread && ((o.groups.empty() ? 1 : 2) & opt.removeMode)
            && std::none_of(o.groups.begin(), o.groups.end(), [&](int g) { return readG.count(g) > 0; })) {
            c.remove[(size_t)o.idx] = 1;
            ++c.removed;
            ++c.why["remove:deco-unread-groups"];
        }
    }

    if (opt.removeUnread && c.removed > 0) {
        const std::unordered_set<int> tg = targetGroups(c.objs);
        std::unordered_map<int, std::vector<size_t>> members;
        for (size_t i = 0; i < c.objs.size(); ++i)
            for (const int g : c.objs[i].groups)
                if (tg.count(g)) members[g].push_back(i);
        std::vector<int> order(tg.begin(), tg.end());
        std::sort(order.begin(), order.end());
        std::unordered_set<int> covered;
        for (const auto& [g, ms] : members) {
            for (const size_t i : ms) {
                if (typeOfObj(c.objs[i]) != kTypeDecoration) continue;
                if (!c.remove[(size_t)c.objs[i].idx]) { covered.insert(g); break; }
            }
        }
        for (const int g : order) {
            if (covered.count(g)) continue;
            const auto m = members.find(g);
            if (m == members.end()) continue;
            size_t best = (size_t)-1; int bestN = 0;
            for (const size_t i : m->second) {
                const StrObj& o = c.objs[i];
                if (!c.remove[(size_t)o.idx]) continue;
                int n = 0;
                for (const int gg : o.groups) if (tg.count(gg) && !covered.count(gg)) ++n;
                if (n > bestN) { bestN = n; best = i; }
            }
            if (best == (size_t)-1) continue;
            const StrObj& o = c.objs[best];
            c.remove[(size_t)o.idx] = 0;
            --c.removed;
            ++c.why["keep:deco-group-representative"];
            --c.why["remove:deco-unread-groups"];
            for (const int gg : o.groups) if (tg.count(gg)) covered.insert(gg);
        }
    }
    if (orderedKept) c.why["keep:trigger-ordered-spawn"] = orderedKept;
    c.ok = true;
    return c;
}

inline constexpr int kPlaceholderId = 1292;

inline bool g_placeholderGroups = true;
inline void appendPlaceholder(std::string& out, std::string_view p, char kind) {
    const std::string_view x = kvGet(p, "2"), y = kvGet(p, "3"), hd = kvGet(p, "103");
    out += "1,";
    if (kind == 1) out.append(kvGet(p, "1"));
    else out += std::to_string(kPlaceholderId);
    out += ",2,";
    out.append(x.empty() ? std::string_view("0") : x);
    out += ",3,";
    out.append(y.empty() ? std::string_view("0") : y);
    if (kind == 1 && kvGet(p, "121") == "1") out += ",121,1";
    if (!hd.empty()) { out += ",103,"; out.append(hd); }
    if (g_placeholderGroups) {
        const std::string_view g = kvGet(p, "57");
        if (!g.empty()) { out += ",57,"; out.append(g); }
        const std::string_view pg = kvGet(p, "274");
        if (!pg.empty()) { out += ",274,"; out.append(pg); }
    }
}

inline std::string build(const Cut& c, const std::vector<std::pair<double, double>>& keepX,
                         size_t* keptOut = nullptr, bool holdUids = false,
                         size_t* placeholdersOut = nullptr, std::vector<int>* ordinalsOut = nullptr) {
    std::vector<char> addBack(c.body.size(), 0);
    for (const auto& o : c.objs) {
        if (!c.drop[(size_t)o.idx]) continue;
        for (const auto& w : keepX)
            if (o.x >= w.first && o.x <= w.second) { addBack[(size_t)o.idx] = 1; break; }
    }
    std::string out = c.head;
    size_t kept = 0, placeholders = 0;
    int ordinal = -1;
    if (ordinalsOut) ordinalsOut->clear();
    for (size_t i = 0; i < c.body.size(); ++i) {
        if (!c.body[i].empty()) ++ordinal;
        if (!c.body[i].empty() && c.drop[i] && !addBack[i]) {
            if (!holdUids || (i < c.remove.size() && c.remove[i])) continue;
            out += ';';
            appendPlaceholder(out, c.body[i], c.drop[i]);
            ++placeholders;
            if (ordinalsOut) ordinalsOut->push_back(ordinal);
            continue;
        }
        out += ';';
        out.append(c.body[i]);
        if (!c.body[i].empty()) {
            ++kept;
            if (ordinalsOut) ordinalsOut->push_back(ordinal);
        }
    }
    if (keptOut) *keptOut = kept;
    if (placeholdersOut) *placeholdersOut = placeholders;
    return out;
}

struct OrdinalUids {
    std::vector<int> uid;
    std::vector<std::vector<int>> extra;
    size_t matched = 0;
    bool suspect = false;
};

inline bool mayBeUnbuilt(int id) { return id == 142 || id == 1329; }

inline int builtIdOf(int stringId) {
    switch (stringId) {
        case 104: return 915;
        case 221: case 717: case 718: case 743: return 899;
        case 675: return 1734;
        case 676: return 1735;
        case 677: return 1736;
        case 1008: return 1292;
        default: break;
    }
    if (stringId >= 1964 && stringId <= 2011) return 1964;
    return stringId;
}
inline bool idMatches(int builtId, int stringId) { return builtId == stringId || builtId == builtIdOf(stringId); }

inline OrdinalUids ordinalUids(const std::vector<int>& ids,
                               const std::vector<std::pair<int, int>>& byUid) {
    OrdinalUids r;
    r.uid.assign(ids.size(), -1);
    r.extra.resize(ids.size());
    size_t j = 0;
    for (const auto& [uid, id] : byUid) {

        if (j < ids.size() && !idMatches(id, ids[j]) && mayBeUnbuilt(ids[j])) {
            size_t m = j;
            while (m < ids.size() && mayBeUnbuilt(ids[m]) && !idMatches(id, ids[m])) ++m;
            if (m < ids.size() && idMatches(id, ids[m])) while (j < m) r.uid[j++] = -2;
        }
        if (j < ids.size() && idMatches(id, ids[j])) {
            r.uid[j++] = uid;
        } else if (j > 0) {
            r.extra[j - 1].push_back(uid);
            if (mayBeUnbuilt(id)) r.suspect = true;
        }
    }
    while (j < ids.size() && mayBeUnbuilt(ids[j])) r.uid[j++] = -2;
    r.matched = j;
    return r;
}
inline std::vector<int> stringIds(std::string_view levelString) {
    std::vector<int> ids;
    const size_t h = levelString.find(';');
    if (h == std::string_view::npos) return ids;
    for (size_t p = h + 1; p < levelString.size();) {
        const size_t e = levelString.find(';', p);
        const std::string_view part = levelString.substr(p, e == std::string_view::npos
                                                                 ? std::string_view::npos : e - p);
        if (!part.empty()) ids.push_back((int)numOr(kvGet(part, "1"), -1));
        if (e == std::string_view::npos) break;
        p = e + 1;
    }
    return ids;
}

inline void dropCoveredHazards(Cut& c, const std::vector<LiveObj>& live) {
    if (!c.ok) return;
    std::vector<std::pair<int, int>> bu;
    bu.reserve(live.size());
    for (const auto& o : live) bu.emplace_back(o.uid, o.id);
    std::sort(bu.begin(), bu.end());
    std::vector<int> ids;
    ids.reserve(c.objs.size());
    for (const auto& o : c.objs) ids.push_back(o.id);
    const OrdinalUids ou = ordinalUids(ids, bu);
    if (ou.matched != ids.size() || ou.suspect) { ++c.why["coveredhaz:uids-not-matched"]; return; }
    std::unordered_map<int, const LiveObj*> byUidMap;
    for (const auto& o : live) byUidMap.emplace(o.uid, &o);
    std::unordered_set<int> moving;
    for (const auto& o : c.objs) {
        moving.insert(o.refs.begin(), o.refs.end());
        moving.insert(o.parentOf.begin(), o.parentOf.end());
    }
    for (const auto& o : live)
        if (o.effect) { moving.insert(o.target); moving.insert(o.center); moving.insert(o.tmodCenter); }
    struct H { size_t k; float x0, y0, x1, y1; };
    std::vector<H> hz;
    for (size_t k = 0; k < c.objs.size(); ++k) {
        const StrObj& o = c.objs[k];
        if (c.drop[(size_t)o.idx] || o.parent || o.noTouch) continue;
        const int uid = ou.uid[k];
        if (uid < 0) continue;
        const auto it = byUidMap.find(uid);
        if (it == byUidMap.end() || !it->second->hitBox) continue;
        const LiveObj& g = *it->second;
        if (g.id != o.id) continue;
        if (std::any_of(o.groups.begin(), o.groups.end(), [&](int x) { return moving.count(x) > 0; })) continue;
        if (std::any_of(g.groups.begin(), g.groups.end(), [&](int x) { return moving.count(x) > 0; })) continue;
        if (!(g.rx1 > g.rx0 && g.ry1 > g.ry0)) continue;
        hz.push_back({k, g.rx0, g.ry0, g.rx1, g.ry1});
    }
    c.why["coveredhaz:static-hit-box-hazards"] = hz.size();
    constexpr float kCell = 128.f;
    auto cellOf = [](float v) { return (long long)std::floor(v / kCell); };
    std::unordered_map<long long, std::vector<size_t>> grid;
    auto key = [](long long gx, long long gy) { return gx * 1000003LL + gy; };
    for (size_t i = 0; i < hz.size(); ++i)
        for (long long gx = cellOf(hz[i].x0); gx <= cellOf(hz[i].x1); ++gx)
            for (long long gy = cellOf(hz[i].y0); gy <= cellOf(hz[i].y1); ++gy)
                grid[key(gx, gy)].push_back(i);
    std::vector<size_t> order(hz.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const double aa = (double)(hz[a].x1 - hz[a].x0) * (hz[a].y1 - hz[a].y0);
        const double ab = (double)(hz[b].x1 - hz[b].x0) * (hz[b].y1 - hz[b].y0);
        return aa != ab ? aa < ab : a < b;
    });
    std::vector<char> gone(hz.size(), 0);
    size_t n = 0;
    for (size_t i : order) {
        const H& h = hz[i];
        bool covered = false;
        for (long long gx = cellOf(h.x0); gx <= cellOf(h.x1) && !covered; ++gx)
            for (long long gy = cellOf(h.y0); gy <= cellOf(h.y1) && !covered; ++gy) {
                const auto it = grid.find(key(gx, gy));
                if (it == grid.end()) continue;
                for (size_t j : it->second) {
                    if (j == i || gone[j] || c.objs[hz[j].k].highDetail) continue;
                    const H& o = hz[j];
                    if (o.x0 <= h.x0 && o.y0 <= h.y0 && o.x1 >= h.x1 && o.y1 >= h.y1) { covered = true; break; }
                }
            }
        if (!covered) continue;
        gone[i] = 1;
        c.drop[(size_t)c.objs[h.k].idx] = 3;
        ++c.dropped;
        ++n;
    }
    c.why["drop:hazard-covered"] = n;
}

}
