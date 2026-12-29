// Navigation of the pilots: nodes and links of the map plus the jumps, climbs, drops and ziplines that only pilots can use
#include "nav.h"
#include <algorithm>
#include <queue>
#include <unordered_map>

enum { TRACE = 0x108F910, FILTER = 0xC3B148, NETWORK = 0x10900C8, GLOBALS = 0x108F808 };
enum { ROPES = 0x1099340, NEXT_ROPE = 0x7D0, BENDS = 0x694, BEND = 0x6DC };              // ziplines: list, next one, points of one
static const Vec LEAST = { -15, -15, 0 }, MOST = { 15, 15, 70 };                // hull of a standing pilot
static const float RUN = 280;                                                   // units per second, for travel costs

Hit trace(const Vec& from, const Vec& to, const Vec& least, const Vec& most, void* ignore) {
    alignas(16) u8 ray[0x60] = {}, result[0x90] = {}; Vec half = (most - least) * .5f, middle = (most + least) * .5f, d = to - from;
    at<Vec>(ray, 0) = from + middle; at<Vec>(ray, 16) = d; at<Vec>(ray, 32) = middle * -1; at<Vec>(ray, 48) = half; at<float>(ray, 60) = half.z - half.x;
    ray[72] = half.dot(half) < 1e-6f; ray[73] = d.dot(d) != 0;
    void* filter[4] = { server + FILTER, ignore }; call(at<void*>(server, TRACE), 5, ray, ignore ? As::walls | 0x2000000 : As::walls, filter, 0, result);
    return { at<float>(result, 48), result[59] != 0, at<Vec>(result, 16), at<Vec>(result, 32), at<void*>(result, 96) };
}
static bool clear(const Vec& a, const Vec& b, const Vec& least = LEAST, const Vec& most = MOST) { Hit h = trace(a, b, least, most); return h.fraction == 1 && !h.inside; }
bool walks(Vec p, const Vec& end, const Vec& least, const Vec& most, float step) {
    Vec d = end - p; float z = p.z; int n = (int)(d.flat() / 32) + 1;
    for (int i = 1; i <= n; i++) {
        float lift = min(step, 20.f); Vec from, to;                             // full step height only where needed: some gates are low
        for (;; lift = step) {
            from = { p.x + d.x * (i - 1) / n, p.y + d.y * (i - 1) / n, z + lift }; to = { p.x + d.x * i / n, p.y + d.y * i / n, z + lift };
            if (clear(from, to, least, most)) break; if (lift == step) return false;
        }
        Hit down = trace(to, { to.x, to.y, z - step - 8 }, least, most);
        if (down.fraction == 1 || down.normal.z < .65f) return false;
        z = down.at.z;
    }
    return fabsf(z - end.z) < step + 6;
}
bool straight(const Vec& a, const Vec& b, Kind who) {
    As as(who);
    if ((b - a).flat() > 700 || fabsf(b.z - a.z) > 120) return false;
    return who == TITAN ? walks(a, b, { -60, -60, 0 }, { 60, 60, 235 }, 80) : walks(a, b, LEAST, MOST, 20);
}

Edge edgeOf(const Vec& from, const Vec& to) {
    Vec d = to - from, high = { from.x, from.y, to.z - 8 }, low = from + Vec{ 0, 0, 30 }, most = { 15, 15, 60 }; float far_ = d.flat(); Vec in = Vec{ d.x, d.y, 0 } * (1 / (far_ + .01f));
    float edge = trace(high, high + in * far_, LEAST, most).fraction * far_, foot = trace(low, low + in * far_, LEAST, most).fraction * far_;
    return { from + in * (min(edge, foot) - 3), in, foot > edge + 12 };
}

struct Link { u16 to; Way way; u8 who; float cost; };                           // who = kinds that can use it
struct Node { Vec at; u8 who; std::vector<Link> ways; };
static std::vector<Node> nodes;
static std::unordered_map<int, std::vector<u16>> cells;                         // nodes by position, 256 units per cell
static int state;                                                               // 0 = none, 1 = in progress, 2 = ready
static char mapName[64];

static int cellOf(float x, float y) { return ((int)floorf(x / 256) + 512) << 12 | ((int)floorf(y / 256) + 512); }
template <class F> static void around(const Vec& p, float radius, F f) {
    int r = (int)ceilf(radius / 256);
    for (int i = -r; i <= r; i++) for (int k = -r; k <= r; k++) {
        auto c = cells.find(cellOf(p.x + i * 256, p.y + k * 256));
        if (c != cells.end()) for (u16 n : c->second) f(n);
    }
}

static float effort(float up) { return up / 160 + (up > 260 ? 12 : up > 200 ? 3 : 0); }                   // tall walls take several attempts
static bool pilotWay(const Vec& a, const Vec& b, Link& l) {
    Vec d = b - a; float far_ = d.flat();
    if (d.z > 36) {                                                             // up: jump, second jump, pull up
        if (d.z > 350 || far_ > max(320 - d.z * .4f, 130.f)) return false;      // measured limits: 230 below an overhanging edge, 350 at a flush wall
        Vec top = { a.x, a.y, b.z + 12 };
        if (!clear(a + Vec{ 0, 0, 4 }, top) || !clear(top, b + Vec{ 0, 0, 12 }) || d.z > 230 && edgeOf(a, b).hangs) return false;
        l.way = d.z > 60 ? CLIMB : JUMP; l.cost = far_ / RUN + .5f + effort(d.z); return true;
    }
    if (d.z > -60) {                                                            // across a gap
        if (far_ > 480) return false;
        if (!clear(a + Vec{ 0, 0, 44 }, b + Vec{ 0, 0, 44 })) return false;
        l.way = JUMP; l.cost = far_ / RUN + .5f; return true;
    }
    if (far_ > 480 || d.z < -1100) return false;
    Vec edge = { b.x, b.y, a.z + 30 };
    if (!clear(a + Vec{ 0, 0, 30 }, edge) || !clear(edge, b + Vec{ 0, 0, 6 })) return false;
    l.way = DROP; l.cost = far_ / RUN + .2f + sqrtf(-d.z / 375) * .7f; return true;
}

static int count, linked, wide, extra;                                              // a new map is processed in small steps, some per frame
static void begin(u8* net) {
    count = at<int>(net, 0x78); linked = wide = extra = 0; u8** own = at<u8**>(net, 0x80); nodes.assign(count, {}); cells.clear();
    for (int i = 0; i < count; i++) {
        Vec p = at<Vec>(own[i], 4);
        nodes[i].at = p + Vec{ 0, 0, at<float>(own[i], 0x10) };                 // at floor level
        cells[cellOf(p.x, p.y)].push_back((u16)i);
    }
    for (int i = 0; i < count; i++) for (int k = 0; k < at<int>(own[i], 0x80); k++) {
        u8* l = at<u8**>(own[i], 0x68)[k]; int a = at<short>(l, 0), b = at<short>(l, 2); u8 who = l[4] & 1 | (l[8] & 1) << 1;      // links of soldiers and Titans
        if (a != i || !who || b < 0 || b >= count) continue;
        float cost = (nodes[a].at - nodes[b].at).length() / RUN; linked++; wide += who >> 1;
        nodes[a].ways.push_back({ (u16)b, WALK, who, cost }); nodes[b].ways.push_back({ (u16)a, WALK, who, cost });
    }
}
static std::vector<Vec> docks;                                                  // doors of the evacuation ship, often above roofs without nodes
void dock(const Vec& door) { docks.push_back(door); }
static int nodeNear(const Vec& p, float radius) { int found = -1; around(p, radius, [&](u16 k) { if (float l = (nodes[k].at - p).length(); l < radius) radius = l, found = k; }); return found; }
static int add(const Vec& p) { nodes.push_back({ p, PILOT }); cells[cellOf(p.x, p.y)].push_back((u16)(nodes.size() - 1)); return (int)nodes.size() - 1; }
static bool floorAt(Vec& p, float up, float down) {
    Hit h = trace(p + Vec{ 0, 0, up }, p - Vec{ 0, 0, down }, LEAST, MOST); if (h.fraction == 1 || h.inside || h.normal.z < .7f) return false;
    p = h.at; return true;
}
static void explore(const Vec& door) {                                          // walkable floor around a door
    std::vector<int> open;
    for (int k = 0; k < 48; k++) {
        float turn = (k % 12) * .5236f, far_ = 70 + 70.f * (k / 12); Vec p = door + Vec{ cosf(turn) * far_, sinf(turn) * far_, 0 };
        if (trace(door, p, {}, {}).fraction == 1 && floorAt(p, 0, 220) && nodeNear(p, 90) < 0) open.push_back(add(p));
    }
    for (size_t i = 0; i < open.size() && open.size() < 160; i++) for (int k = 0; k < 8; k++) {
        const Vec p = nodes[open[i]].at; Vec q = p + Vec{ cosf(k * .7854f), sinf(k * .7854f), 0 } * 110; if (!floorAt(q, 40, 40) || !straight(p, q, PILOT)) continue;
        int n = nodeNear(q, 70); if (n < 0) open.push_back(n = add(q)); else if (n == open[i] || !straight(p, nodes[n].at, PILOT)) continue;
        float cost = (nodes[n].at - p).length() / RUN; bool known = false; for (Link& l : nodes[n].ways) known |= l.to == open[i];
        if (!known) nodes[open[i]].ways.push_back({ (u16)n, WALK, PILOT, cost }), nodes[n].ways.push_back({ (u16)open[i], WALK, PILOT, cost });
    }
}
static void measure(int i) {                                                    // links of one node, only one per direction and height
    const Vec& a = nodes[i].at; std::vector<std::pair<float, u16>> near_; std::vector<Link> kept = nodes[i].ways; size_t before = kept.size();
    for (Link& l : kept) if (const Vec& b = nodes[l.to].at; l.who & PILOT && !walks(a, b, LEAST, MOST, 20)) if (As as(SOLDIER); walks(a, b, LEAST, MOST, 20)) l.who &= ~PILOT;        // blocked by a player clip
    around(a, 480, [&](u16 k) { Vec d = nodes[k].at - a; if (k != i && d.flat() < 480) near_.push_back({ d.length(), k }); });
    std::sort(near_.begin(), near_.end());
    for (auto& n : near_) {
        const Vec& b = nodes[n.second].at; Vec d = b - a; bool same = false;
        for (auto& o : kept) if (o.who & PILOT) { Vec e = nodes[o.to].at - a; same |= o.to == n.second || d.dot(e) > .93f * n.first * e.length(); }
        if (same) continue;
        Link l = { n.second, WALK, PILOT };
        if (pilotWay(a, b, l)) kept.push_back(l);
        if (kept.size() - before >= 10) break;
    }
    extra += (int)(kept.size() - before); nodes[i].ways = kept; for (auto& l : kept) nodes[i].who |= l.who;
}

static std::vector<u8> reached;                                                 // nodes a pilot can reach from everywhere
static void flood() {
    count = (int)nodes.size(); size_t least = count + 1; reached.assign(count, 1);
    for (int s = 0; s < count; s += count / 24 + 1) {
        std::vector<u8> seen(count); std::vector<int> all = { s }; seen[s] = 1;
        for (size_t i = 0; i < all.size(); i++) for (auto& l : nodes[all[i]].ways) if (l.who & PILOT && !seen[l.to]) seen[l.to] = 1, all.push_back(l.to);
        if (all.size() > count * .4f && all.size() < least) least = all.size(), reached = seen;
    }
}
static bool bridge(int i) {                                                     // connects an isolated node from the floor beside it, adding a node there if needed
    const Vec to = nodes[i].at; int found = 0;
    for (int k = 0; k < 48 && found < 3; k++) {
        float turn = (k % 12) * .5236f, far_ = 50 + 50.f * (k / 12); Vec top = to + Vec{ cosf(turn) * far_, sinf(turn) * far_, 12 };
        if (!clear(to + Vec{ 0, 0, 12 }, top)) continue;
        Hit floor = trace(top, top - Vec{ 0, 0, 360 }, LEAST, MOST); float up = to.z - floor.at.z;
        if (floor.fraction == 1 || floor.inside || floor.normal.z < .7f || up < 40 || up > 230 && edgeOf(floor.at, to).hangs) continue;
        int from = -1; float best = 1e9f;
        around(floor.at, 400, [&](u16 n) { float l = (nodes[n].at - floor.at).length(); if (n < reached.size() && reached[n] && l < best && l < 400 && straight(nodes[n].at, floor.at, PILOT)) best = l, from = n; });
        if (from < 0) continue;
        u16 base = (u16)nodes.size(); if (base == 0xFFFF) return found; nodes.push_back({ floor.at, PILOT }); cells[cellOf(floor.at.x, floor.at.y)].push_back(base);
        nodes[from].ways.push_back({ base, WALK, PILOT, best / RUN }); nodes[base].ways = { { (u16)from, WALK, PILOT, best / RUN }, { (u16)i, up > 60 ? CLIMB : JUMP, PILOT, .5f + effort(up) } };
        found++; extra += 2;
    }
    return found;
}

typedef std::vector<Vec> Rope_;                                                 // points of a zipline
static std::vector<Rope_> ropes;
static const Vec EYES = { 0, 0, 60 };
static Vec onRope(const Rope_& rope, float s) {                                 // point at this distance from the start
    for (size_t i = 0; i + 1 < rope.size(); i++) { Vec d = rope[i + 1] - rope[i]; float l = d.length(); if (s <= l || i + 2 == rope.size()) return rope[i] + d * (l > 0 ? min(s / l, 1.f) : 0); s -= l; }
    return rope[0];
}
static float lengthOf(const Rope_& rope) { float l = 0; for (size_t i = 0; i + 1 < rope.size(); i++) l += (rope[i + 1] - rope[i]).length(); return l; }
static bool landing(Vec feet, u16& node) {                                      // node below a release point
    Hit floor = trace(feet, feet - Vec{ 0, 0, 1300 }, LEAST, MOST); if (floor.inside || floor.fraction == 1 || floor.normal.z < .7f) return false;
    float best = 1e9f; around(floor.at, 256, [&](u16 k) { Vec d = nodes[k].at - floor.at; if (float l = d.length(); nodes[k].who & PILOT && l < best && l < 260 && fabsf(d.z) < 70 && clear(floor.at + Vec{ 0, 0, 24 }, nodes[k].at + Vec{ 0, 0, 24 }, LEAST, { 15, 15, 40 })) best = l, node = k; });
    return best < 1e9f;
}
static void slides() {
    ropes.clear(); int before = extra; struct Grip { float far_, s; u16 node; };
    for (u8* r = at<u8*>(server, ROPES); r; r = at<u8*>(r, NEXT_ROPE)) {
        int n = at<int>(r, BENDS); if (n < 2 || n > 20) continue;
        Rope_ rope((Vec*)(r + BEND), (Vec*)(r + BEND) + n); float all = lengthOf(rope); if (all < 700) continue;
        ropes.push_back(rope);
        std::vector<Grip> grips, chosen;                                        // positions from where a pilot can grab it, with both jumps if needed
        for (float s = 40; s < all; s += 90) { Vec p = onRope(rope, s); around(p, 256, [&](u16 k) { Vec d = p - (nodes[k].at + EYES); if (nodes[k].who & PILOT && d.flat() < 110 && d.z > -60 && d.z < 205 && trace(nodes[k].at + EYES, p, {}, {}).fraction == 1) grips.push_back({ d.length(), s, k }); }); }
        std::sort(grips.begin(), grips.end(), [](const Grip& x, const Grip& y) { return x.far_ < y.far_; });
        for (Grip& g : grips) { bool near_ = chosen.size() >= 8; for (Grip& c : chosen) near_ |= fabsf(c.s - g.s) < 350; if (!near_) chosen.push_back(g); }
        for (Grip& g : chosen) for (int way : { -1, 1 }) for (float end = way < 0 ? 130 : all - 130; (end - g.s) * way > 450; end -= 160.f * way) {
            Vec feet = onRope(rope, end) - Vec{ 0, 0, 85 }; u16 to; if (!landing(feet, to) || to == g.node) continue;
            nodes[g.node].ways.push_back({ to, SLIDE, PILOT, 1 + g.far_ / 200 + fabsf(end - g.s) / 600 + sqrtf(max(feet.z - nodes[to].at.z, 0.f) / 375) * .7f }); extra++; break;
        }
    }
    if (!ropes.empty()) note("ziplines: %d, %d ways to slide", (int)ropes.size(), extra - before);
}
Rope ropeOf(const Vec& from, const Vec& to) {
    Rope best = { from, to }; float least = 1e9f; Vec eyes = from + EYES;
    for (auto& rope : ropes) {
        Vec grip = {}, off = {}; float g = 1e9f, o = 1e9f, all = lengthOf(rope);
        for (float s = 0; s <= all; s += 30) { Vec p = onRope(rope, s); if (float l = (p - eyes).length(); l < g) g = l, grip = p; if (float l = (p - to).flat(); l < o) o = l, off = p; }
        if (g + o < least) least = g + o, best = { grip, off };
    }
    return best;
}

bool navigation() {
    static int next, pass; static bool found; static float spent;
    u8* net = at<u8*>(server, NETWORK); const char* map = at<char*>(at<u8*>(server, GLOBALS), 0x50);
    if (!net || !map || at<int>(net, 0x78) <= 0 || !graph(net, map)) return false;
    if (strncmp(mapName, map, 63)) { strncpy(mapName, map, 63); state = 1; next = pass = 0; found = true; spent = 0; begin(net); for (Vec& d : docks) explore(d); if (!docks.empty()) note("docks: %d with %d new places", (int)docks.size(), (int)nodes.size() - count); count = (int)nodes.size(); docks.clear(); }
    if (state == 1) {
        LARGE_INTEGER hz, a, b; QueryPerformanceFrequency(&hz); QueryPerformanceCounter(&a);
        for (float ms = 0; next < count && ms < 5; next++) { if (!pass) measure(next); else if (!reached[next]) found |= bridge(next); QueryPerformanceCounter(&b); ms = (b.QuadPart - a.QuadPart) * 1000.f / hz.QuadPart; }
        if (next == count && found && pass < 5) flood(), next = 0, found = false, pass++;
        QueryPerformanceCounter(&b); spent += (b.QuadPart - a.QuadPart) * 1000.f / hz.QuadPart;
        if (next == count) slides(), state = 2, note("ways: %d nodes, %d links of the map (%d for Titans), %d for pilots, %.0f ms", count, linked, wide, extra, spent);
    }
    return state == 2;
}

static int nearest(const Vec& p, Kind who) {
    std::vector<std::pair<float, u16>> all; As as(who);
    for (float radius = 600; all.empty() && radius < 4000; radius *= 2)
        around(p, radius, [&](u16 k) { Vec d = nodes[k].at - p; if (nodes[k].who & who) all.push_back({ d.flat() + fabsf(d.z) * 2, k }); });
    std::sort(all.begin(), all.end());
    const Vec up = { 0, 0, who == TITAN ? 80.f : 22.f }, eye = { 0, 0, 40 }, least = who == TITAN ? Vec{ -50, -50, 0 } : LEAST, most = who == TITAN ? Vec{ 50, 50, 140 } : Vec{ 15, 15, 46 };
    for (size_t i = 0; i < all.size() && i < 12; i++) if (clear(p + up, nodes[all[i].second].at + up, least, most)) return all[i].second;         // the hull fits through
    for (size_t i = 0; i < all.size() && i < 12; i++) if (trace(p + eye, nodes[all[i].second].at + eye, {}, {}).fraction == 1) return all[i].second;
    return all.empty() ? -1 : all[0].second;
}

bool hide(const Vec& from, const Vec& eyes, Kind who, Vec& place) {
    std::vector<std::pair<float, u16>> all; As as(BULLET); Vec away = from - eyes; float far_ = away.length();
    around(from, 1500, [&](u16 k) { Vec d = nodes[k].at - from; float l = d.length(); if (nodes[k].who & who && l > 100 && d.dot(away) > -.4f * l * far_) all.push_back({ l, k }); });
    std::sort(all.begin(), all.end());
    for (size_t i = 0; i < all.size() && i < 40; i++) {
        place = nodes[all[i].second].at;
        if (trace(eyes, place + Vec{ 0, 0, who == TITAN ? 180.f : 50.f }, {}, {}).fraction < 1) return true;
    }
    return false;
}

bool foothold(const Vec& from, Kind who, Vec& place) {
    float best = 1e9f; As as(who); Vec up = { 0, 0, 4 }, least = who == TITAN ? Vec{ -60, -60, 0 } : LEAST, most = who == TITAN ? Vec{ 60, 60, 235 } : MOST;
    around(from, 800, [&](u16 k) { Vec p = nodes[k].at; float l = (p - from).length(); if (nodes[k].who & who && l > 60 && l < best && clear(p + up, p + up + up, least, most)) best = l, place = p; });
    return best < 1e9f;
}

static std::vector<Vec> trouble;                                                // positions where a bot got stuck
static int nodeAt(const Vec& p) { int found = -1; around(p, 1, [&](u16 k) { if ((nodes[k].at - p).length() < 1) found = k; }); return found; }
void avoid(const Vec& from, const Vec& to) {                                    // shared by all bots
    int a = nodeAt(from), b = nodeAt(to);
    if (a >= 0 && b >= 0) for (Link& l : nodes[a].ways) if (l.to == b) { l.cost += 10; return; }
    trouble.push_back(to); if (trouble.size() > 40) trouble.erase(trouble.begin());
}

bool route(const Vec& from, const Vec& to, u32 taste, Kind who, std::vector<Step>& path) {
    path.clear();
    if (state != 2) return false;
    if (straight(from, to, who)) { path = { { from, WALK }, { to, WALK } }; return true; }
    const bool air = trace(to + Vec{ 0, 0, 8 }, to - Vec{ 0, 0, 80 }, {}, {}).fraction == 1;      // target in the air (ship door): reachable from every node within a jump
    std::vector<int> ends; if (air && who == PILOT) around(to, 330, [&](u16 k) { Vec d = to - nodes[k].at; if (nodes[k].who & PILOT && d.flat() < 330 && d.z > -60 && d.z < 205) ends.push_back(k); });
    int a = nearest(from, who), b = -1; if (ends.empty()) ends.push_back(nearest(to, who)); if (a < 0 || ends[0] < 0) return false;
    static std::vector<float> cost; static std::vector<int> before, how; cost.assign(nodes.size(), 1e9f); before.assign(nodes.size(), -1); how.assign(nodes.size(), 0);
    std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<std::pair<float, int>>> open;
    auto rest = [&](int i) { return (nodes[i].at - to).length() / (RUN * 1.4f); };
    cost[a] = 0; open.push({ rest(a), a }); int closest = a;
    while (!open.empty()) {
        auto [f, i] = open.top(); open.pop();
        if (rest(i) < rest(closest)) closest = i;
        if (std::find(ends.begin(), ends.end(), i) != ends.end()) { b = i; break; }
        if (f > cost[i] + rest(i) + .001f) continue;
        for (auto& l : nodes[i].ways) {
            if (!(l.who & who)) continue;
            u32 h = (taste * 2654435761u ^ (u32)i * 73856093u ^ l.to * 19349663u) * 2654435761u;       // random costs per bot: different routes
            float c = cost[i] + l.cost * (1 + (h >> 24) / 512.f) * (l.way != SLIDE ? 1 : taste & 3 ? .7f : .25f);         // every fourth plan prefers ziplines
            for (auto& t : trouble) if ((t - nodes[l.to].at).length() < 60) c += 6;
            if (c < cost[l.to]) { cost[l.to] = c; before[l.to] = i; how[l.to] = l.way; open.push({ c + rest(l.to), l.to }); }
        }
    }
    const bool there = b >= 0; if (!there) { if (closest == a) return false; b = closest; }      // unreachable: as near as possible
    for (int i = b; i >= 0; i = before[i]) path.push_back({ nodes[i].at, (Way)how[i] });
    std::reverse(path.begin(), path.end());
    path[0].way = WALK; if (there && (who == PILOT || straight(nodes[b].at, to, who))) path.push_back({ to, air ? JUMP : WALK });
    return true;
}

bool post(const Vec& at_, const Vec& enemy, float radius, u32 taste, Vec& place, Vec& entry) {
    std::vector<Step> way; const Vec chest = { 0, 0, 50 }; const bool shot = (enemy - at_).length() < 1, high = radius > 1500 && !shot;       // large radius: high position that overlooks the place; enemy == at_: only a line of fire is needed
    if (!high && !shot && (!route(enemy, at_, taste, PILOT, way) || way.size() < 2)) return false;
    float back = 0, want = 500.f + taste % 300; entry = high || shot ? at_ : way[0].at;       // where an enemy comes into view
    if (!high && !shot) for (size_t i = way.size() - 1; i > 0; i--) { float l = (way[i].at - way[i - 1].at).length(); if (back + l > want) { entry = way[i].at + (way[i - 1].at - way[i].at) * ((want - back) / l); break; } back += l; }
    std::vector<u16> all; around(at_, radius, [&](u16 k) { Vec d = nodes[k].at - at_; if (nodes[k].who & PILOT && d.flat() < radius && (high ? d.flat() > 800 && d.z > 100 : shot ? d.flat() > 250 : fabsf(d.z) < 250)) all.push_back(k); });
    float best = -1e9f; u32 dice = taste * 2654435761u; As as(BULLET);
    for (size_t i = 0; i < all.size() && i < 70; i++) {
        dice = dice * 1664525 + 1013904223; std::swap(all[i], all[i + dice % (all.size() - i)]);
        Vec p = nodes[all[i]].at, eyes = p + EYES, d = entry + chest - eyes; float far_ = d.length(); if (far_ < 180 || far_ > 3000 || trace(eyes, entry + chest, {}, {}).fraction < 1) continue;
        Vec side = Vec{ d.y, -d.x, 0 } * (45 / (d.flat() + 1)); int open = 0;
        for (int k = 0; k < 6; k++) open += trace(eyes, eyes + Vec{ cosf(k * 1.047f), sinf(k * 1.047f), 0 } * 900, {}, {}).fraction == 1;
        float good = (trace(entry + chest, p + Vec{ 0, 0, 28 }, {}, {}).fraction < 1 ? 1.5f : 0)                                        // hidden while crouched
            + (trace(eyes, eyes + side, {}, {}).fraction < 1 || trace(eyes, eyes - side, {}, {}).fraction < 1 ? .6f : 0)                 // next to a corner
            + max(-.5f, min((p.z - entry.z) / 200, 1.f)) - (p - at_).flat() / radius * .8f - open * .2f + (dice >> 24) / 320.f;
        if (good > best) best = good, place = p;
    }
    return best > -1e8f;
}

