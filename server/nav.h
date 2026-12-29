// Navigation of the pilots
#pragma once
#include "bridge.h"
#include <math.h>
#include <vector>

struct Vec {
    float x, y, z;
    Vec operator+(const Vec& o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec operator-(const Vec& o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec operator*(float s) const { return { x * s, y * s, z * s }; }
    float dot(const Vec& o) const { return x * o.x + y * o.y + z * o.z; }
    float length() const { return sqrtf(dot(*this)); }
    float flat() const { return sqrtf(x * x + y * y); }
};
struct Hit { float fraction; bool inside; Vec at, normal; void* what; };

enum Way : u8 { WALK, JUMP, CLIMB, DROP, SLIDE };                               // SLIDE = zipline
struct Edge { Vec column, in; bool hangs; };                                    // climb: position below the edge, direction, overhanging or not
struct Rope { Vec grip, end; };                                                 // zipline: where to grab it, where it ends
struct Step { Vec at; Way way; };                                               // way = how to get here from the previous step

enum Kind : u8 { PILOT = 1, TITAN = 2, SOLDIER = 4, BULLET = 8 };
struct As {                                                                     // selects the invisible walls for traces: each kind has its own
    static inline u32 walls = 0x1400B; u32 before = walls;
    As(Kind who) { walls = who == TITAN ? 0x20400B : who == SOLDIER ? 0x2400B : who == BULLET ? 0x4404003 : 0x1400B; }
    ~As() { walls = before; }
};

Hit trace(const Vec& from, const Vec& to, const Vec& least, const Vec& most, void* ignore = nullptr);       // ignore = nullptr: world only
bool walks(Vec from, const Vec& to, const Vec& least, const Vec& most, float step);                         // walkable without a jump
bool graph(u8* network, const char* map);                                       // graph.cpp: true = the graph is complete; builds it if links are missing
void dock(const Vec& door);                                                     // possible stop of the evacuation ship, called before the map starts
bool navigation();                                                              // true = ready; starts the preparation of a new map
bool route(const Vec& from, const Vec& to, u32 taste, Kind who, std::vector<Step>& path);
Edge edgeOf(const Vec& from, const Vec& to);
Rope ropeOf(const Vec& from, const Vec& to);
bool straight(const Vec& from, const Vec& to, Kind who);                        // near and unobstructed
bool hide(const Vec& from, const Vec& eyes, Kind who, Vec& place);              // nearest position hidden from these eyes
bool post(const Vec& at, const Vec& enemy, float radius, u32 taste, Vec& place, Vec& entry);     // position to hold: sees the approach and has cover
bool foothold(const Vec& from, Kind who, Vec& place);                           // nearest position with room to stand
void avoid(const Vec& from, const Vec& to);                                     // a bot got stuck between them
