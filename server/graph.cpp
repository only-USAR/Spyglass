// Node graph for soldiers and Titans. Twelve maps came with nodes but without links: this file links them,
// saves maps/graphs/<map>.ain in the folder of the mod and lets the original server load it.
#include "nav.h"
#include "script.h"
#include <algorithm>
#include <string>
#include <unordered_map>

enum { REVISION = 19, NETWORK = 0x10900C8, MANAGER = 0x10900D8, GLOBALS = 0x108F808, BODIES = 0xB5E1D0, KINDS = 5 };
struct Body { Vec least, most; float step; };                                   // soldier, Spectre, drone, soldier, Titan
struct Point { Vec at; float floor[KINDS]; bool fits[KINDS]; int zone[KINDS], group; std::vector<int> ways, wide; };       // links of soldiers, links of Titans
struct Way2 { int a, b; u8 can[KINDS]; };

static const float REACH = 720;                                                 // longest link in Respawn's own graphs
static std::vector<Point> points; static std::vector<Way2> found; static std::unordered_map<u64, int> lines;
static Body bodies[KINDS];

static bool fits(const Point& a, const Point& b, int kind) {
    const Body& w = bodies[kind]; Vec up = { 0, 0, a.floor[kind] }, to = { 0, 0, b.floor[kind] }; As as(kind == 4 ? TITAN : SOLDIER);
    return a.fits[kind] && b.fits[kind] && walks(a.at + up, b.at + to, w.least, w.most, w.step);
}

static void begin(u8* net) {
    int n = at<int>(net, 0x78); u8** own = at<u8**>(net, 0x80); points.assign(n, {}); found.clear(); lines.clear();
    for (int k = 0; k < KINDS; k++) { u8* b = at<u8*>(server, BODIES + 8 * k); bodies[k] = { at<Vec>(b, 16), at<Vec>(b, 28), at<float>(b, 40) }; }
    for (int i = 0; i < n; i++) {
        Point& p = points[i]; p.at = at<Vec>(own[i], 4);
        for (int k = 0; k < KINDS; k++) {
            As as(k == 4 ? TITAN : SOLDIER); const Vec least = bodies[k].least, flat = { bodies[k].most.x, bodies[k].most.y, least.z + 1 }; Hit h;                 // deep trace: some nodes float above a road
            for (float up : { 1.f, 30.f }) if (h = trace(p.at + Vec{ 0, 0, up - least.z }, p.at - Vec{ 0, 0, 384 }, least, flat); !h.inside) break;
            p.fits[k] = !h.inside && h.fraction < 1; p.floor[k] = p.fits[k] ? h.at.z - p.at.z : 0;
        }
    }
}
static void link(int a, int b, bool man, bool titan) {                            // one shared link
    u64 key = (u64)min(a, b) << 32 | max(a, b); auto known = lines.find(key); if (known == lines.end()) known = lines.emplace(key, (int)found.size()).first, found.push_back({ a, b });
    Way2& w = found[known->second]; const Point &p = points[a], &q = points[b];
    if (man) w.can[0] = w.can[3] = 1, w.can[1] = p.fits[1] && q.fits[1], w.can[2] = fits(p, q, 2), points[a].ways.push_back(b), points[b].ways.push_back(a);
    if (titan) w.can[4] = 1, points[a].wide.push_back(b), points[b].wide.push_back(a);
}
static std::vector<std::pair<float, int>> around(int i) {
    std::vector<std::pair<float, int>> all;
    for (int k = 0; k < (int)points.size(); k++) if (Vec d = points[k].at - points[i].at; k != i && fabsf(d.x) < REACH && fabsf(d.y) < REACH && d.length() < REACH) all.push_back({ d.length(), k });
    std::sort(all.begin(), all.end()); return all;
}
static void connect(int i) {                                                    // to the nearest nodes in every direction, separately for soldiers and Titans
    const Point& a = points[i];
    for (auto& n : around(i)) {
        const Point& b = points[n.second]; Vec d = b.at - a.at;
        auto open = [&](const std::vector<int>& ways) { for (int o : ways) if (Vec e = points[o].at - a.at; o == n.second || d.dot(e) > .92f * n.first * e.length()) return false; return ways.size() < 9; };
        bool man = open(a.ways) && fits(a, b, 0), titan = open(a.wide) && fits(a, b, 4); if (man || titan) link(i, n.second, man, titan);
    }
}
static int root(std::vector<int>& of, int i) { while (of[i] != i) i = of[i] = of[of[i]]; return i; }
static void join(int kind) {                                                    // connects isolated parts
    std::vector<int> of(points.size()); for (size_t i = 0; i < of.size(); i++) of[i] = (int)i;
    for (auto& w : found) if (w.can[kind]) of[root(of, w.a)] = root(of, w.b);
    for (int i = 0; i < (int)points.size(); i++) if (points[i].fits[kind]) for (auto& n : around(i))
        if (points[n.second].fits[kind] && root(of, i) != root(of, n.second) && fits(points[i], points[n.second], kind)) of[root(of, i)] = root(of, n.second), link(i, n.second, !kind, kind != 0);
}

static void zones(int kind) {                                                   // connected nodes share a number from 4 up, 1 = isolated
    int next = 4; std::vector<std::vector<int>> to(points.size());
    for (auto& w : found) if (w.can[kind]) to[w.a].push_back(w.b), to[w.b].push_back(w.a);
    for (auto& p : points) p.zone[kind] = 0;
    for (int i = 0; i < (int)points.size(); i++) {
        if (points[i].zone[kind]) continue;
        if (to[i].empty()) { points[i].zone[kind] = 1; continue; }
        std::vector<int> open = { i }; points[i].zone[kind] = next;
        while (!open.empty()) { int k = open.back(); open.pop_back(); for (int o : to[k]) if (!points[o].zone[kind]) points[o].zone[kind] = next, open.push_back(o); }
        next++;
    }
}

template <class T> static void put(std::string& s, T v) { s.append((char*)&v, sizeof v); }
static std::string file(u8* net, int mapVersion, int revision) {
    std::string s; int n = (int)points.size(); u8** own = at<u8**>(net, 0x80);
    std::vector<std::vector<int>> groups;                                       // groups of up to six neighbours
    for (auto& p : points) p.group = -1;
    for (int i = 0; i < n; i++) {
        if (points[i].group >= 0) continue;
        std::vector<int> g = { i }; points[i].group = (int)groups.size();
        for (size_t k = 0; k < g.size() && g.size() < 6; k++) for (int o : points[g[k]].ways)
            if (g.size() < 6 && points[o].group < 0 && (points[o].at - points[i].at).length() < 260) points[o].group = (int)groups.size(), g.push_back(o);
        if (g.size() == 1) for (int o : points[i].ways) if (int to = points[o].group; to >= 0 && to < (int)groups.size() && groups[to].size() < 8 && (points[o].at - points[i].at).length() < 260) { points[i].group = to; break; }
        if (points[i].group == (int)groups.size()) groups.push_back(g); else groups[points[i].group].push_back(i);
    }
    std::vector<Vec> middle; for (auto& g : groups) { Vec m = {}; for (int k : g) m = m + points[k].at; middle.push_back(m * (1.f / g.size())); }
    std::vector<std::pair<int, int>> joins; std::vector<std::vector<int>> joinsOf(groups.size());
    for (auto& w : found) {
        int a = points[w.a].group, b = points[w.b].group; if (a == b) continue; if (a > b) std::swap(a, b);
        if (std::find(joins.begin(), joins.end(), std::make_pair(a, b)) != joins.end()) continue;
        joinsOf[a].push_back((int)joins.size()); joinsOf[b].push_back((int)joins.size()); joins.push_back({ a, b });
    }
    put(s, 54); put(s, mapVersion); put(s, 0); put(s, n);
    for (int i = 0; i < n; i++) {
        const Point& p = points[i]; put(s, p.at); put(s, at<float>(own[i], 0x24)); for (float f : p.floor) put(s, f);
        put(s, (u8)2); put(s, at<int>(own[i], 0x2C)); for (int z : p.zone) put(s, (short)z);
        for (int k = 0; k < KINDS; k++) put(s, (u8)10);
        put(s, (short)p.group); put(s, (short)-1); put(s, revision ? at<u64>(own[i], 0xA4) : 0ull);
    }
    put(s, (int)found.size()); for (auto& w : found) { put(s, (short)w.a); put(s, (short)w.b); put(s, (u8)0); for (u8 c : w.can) put(s, c); }
    for (int i = 0; i < n; i++) put(s, 1);
    put(s, (short)0);
    for (int k = 0; k < KINDS; k++) {
        int z = 1; for (auto& p : points) z = max(z, p.zone[k] - 3);
        std::vector<u32> bits((z * z + 31) / 32); for (int i = 0; i < z; i++) bits[i * (z + 1) / 32] |= 1u << (i * (z + 1) & 31);
        put(s, z); put(s, (short)(z * z)); put(s, (short)bits.size()); for (u32 b : bits) put(s, b);
    }
    put(s, (int)groups.size());
    for (size_t i = 0; i < groups.size(); i++) {
        put(s, (int)i); put(s, (u8)0); put(s, middle[i]); put(s, (int)groups[i].size()); for (int k : groups[i]) put(s, (short)k);
        put(s, (int)joinsOf[i].size()); for (int k : joinsOf[i]) put(s, (short)k); put(s, (u8)10);
    }
    put(s, (int)joins.size()); for (auto& j : joins) { put(s, (short)j.first); put(s, (short)j.second); put(s, (middle[j.first] - middle[j.second]).length()); put(s, (u8)0); put(s, (u8)1); put(s, (u8)1); }
    put(s, revision); return s;
}
static void read(const char* path) {                                            // what the server does when a map starts
    u8* manager = at<u8*>(server, MANAGER); alignas(16) u8 buffer[0x80] = {};
    ((void (*)(void*, int))(server + 0x96D760))(buffer, 0);
    if (((bool (*)(u64, void*, const char*))(server + 0x63ED80))(0, buffer, path)) {
        u8* net = at<u8*>(server, NETWORK); at<int>(net, 0x78) = at<int>(net, 8) = 0;                       // removes the nodes without links
        ((void (*)(void*, void*))(server + 0x63EE90))(manager, buffer); ((void (*)(void*, void*, const char*))(server + 0x63F010))(manager, buffer, path);
        for (int f : { 0x60E490, 0x640C60 }) ((void (*)())(server + f))();
        ((void (*)(void*))(server + 0x640BA0))(manager);
    } else note("%s cannot be read", path);
    ((void (*)(void*))(server + 0x38B060))(buffer);
}

static void save(const char* map, int revision) {
    std::string s = file(at<u8*>(server, NETWORK), at<int>(at<u8*>(server, GLOBALS), 0x58), revision); char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\maps", home); CreateDirectoryA(path, nullptr); strcat(path, "\\graphs"); CreateDirectoryA(path, nullptr);
    snprintf(path, sizeof path, "%s\\maps\\graphs\\%s.ain", home, map);
    if (FILE* f = fopen(path, "wb")) { fwrite(s.data(), 1, s.size(), f); fclose(f); }
}
bool graphFinished(void*, void*, Value*, int, Value*) {                         // called by mp/_graph.nut when the landing spots are known
    const char* map = at<char*>(at<u8*>(server, GLOBALS), 0x50); save(map, REVISION);
    at<int>(at<u8*>(server, NETWORK), 0x74) = REVISION; note("graph of %s: finished", map); return true;
}

bool graph(u8* net, const char* map) {                                          // false = still in progress
    static int next = -1; static float spent; static char done[64];
    if (!strncmp(done, map, 63)) return true;
    if (next < 0) {
        int links = 0, n = at<int>(net, 0x78); for (int i = 0; i < n; i++) links += at<int>(at<u8**>(net, 0x80)[i], 0x80);
        if (links) { strncpy(done, map, 63); return true; }
        begin(net); next = 0; spent = 0;
    }
    LARGE_INTEGER hz, a, b; QueryPerformanceFrequency(&hz); QueryPerformanceCounter(&a); float ms = 0;
    float slice = 8;
    for (; next < (int)points.size() && ms < slice; next++) { connect(next); QueryPerformanceCounter(&b); ms = (b.QuadPart - a.QuadPart) * 1000.f / hz.QuadPart; }
    spent += ms;
    if (next < (int)points.size()) return false;
    join(0); join(4); for (int k = 0; k < KINDS; k++) zones(k);
    note("graph of %s: %d nodes, %d links, %.0f ms", map, (int)points.size(), (int)found.size(), spent);
    char path[MAX_PATH]; save(map, 0); snprintf(path, sizeof path, "maps/graphs/%s.ain", map); read(path);
    remove((std::string(home) + "/" + path).c_str());                           // temporary, graphFinished() saves the final one
    ((bool (*)(const char*, void*))(server + 0x54D330))("mp/_graph", nullptr);
    strncpy(done, map, 63); next = -1; return true;
}
