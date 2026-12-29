// Script functions of the retail server that Titanfall Online removed: player data, burn cards, next Titan, map change
#include "bridge.h"
#include "script.h"
#include <map>
#include <string>

static void* host() { static void* p = get("engine.dll", "VEngineServer022"); return p; }

static int slot(void* player) { return at<u16>(player, 0x45C) - 1; }
static Person people[32];
Person& person(void* player) { return people[slot(player) & 31]; }
void nobody() { memset(people, 0, sizeof people); }                             // map changed

static void result(Value* r, int type, u64 v) { r->type = type; r->flags = 0; r->v = v; }
static void result(Value* r, float v) { r->type = tFloat; r->flags = 0; *(float*)&r->v = v; }

enum { BOOL_, INT_, FLOAT_, STRING_, ENUM_ };                                   // types of player data
static bool readData(void*, void* player, Value* a, int, Value* r) {
    i64 id; int s = slot(player);
    if (!call<bool>(host(), 201, s, (char*)a[0].v, &id)) { note("player data: no %s", (char*)a[0].v); result(r, tNone, 0); return true; }
    switch (call<int>(host(), 202, s, id)) {
    case BOOL_: result(r, tBool, call<bool>(host(), 203, s, id)); break;
    case INT_: result(r, tInt, (u32)call<int>(host(), 204, s, id)); break;
    case FLOAT_: result(r, call<float>(host(), 205, s, id)); break;
    case STRING_: result(r, tString, (u64)call(host(), 206, s, id)); break;
    default: { auto v = (char*)call(host(), 207, s, id); result(r, v && *v ? tString : tNone, (u64)v); }     // the first entry of an enum means "nothing"
    }
    return true;
}
static bool readDataInt(void*, void* player, Value* a, int, Value* r) {
    i64 id; int v = 0;
    if (call<bool>(host(), 201, slot(player), (char*)a[0].v, &id)) call<bool>(host(), 209, slot(player), id, &v);
    result(r, tInt, (u32)v);
    return true;
}
static bool writeData(void*, void* player, Value* a, int, Value*) {
    i64 id; int s = slot(player); Value& v = a[1];
    if (!call<bool>(host(), 201, s, (char*)a[0].v, &id)) { note("player data: no %s", (char*)a[0].v); return true; }
    float number = v.type == tFloat ? *(float*)&v.v : (float)(int)v.v;
    int whole = v.type == tFloat ? (int)number : v.type == tBool ? (u8)v.v : (int)v.v;
    switch (call<int>(host(), 202, s, id)) {
    case BOOL_: call(host(), 210, s, id, whole != 0); break;
    case INT_: call(host(), 211, s, id, whole); break;
    case FLOAT_: call(host(), 212, s, id, number); break;
    case STRING_: call(host(), 213, s, id, v.type == tString ? (char*)v.v : ""); break;
    default: call(host(), 214, s, id, v.type == tString ? (char*)v.v : "");            // the first entry of an enum, "nothing"
    }
    return true;
}
static bool dataReady(void*, void* player, Value*, int, Value* r) { result(r, tBool, call<bool>(host(), 200, slot(player))); return true; }

// The level comes from the saved experience. Titanfall Online asked its online service.
enum { LEVELS = 0x12A86B0, LEVEL_COUNT = 0xF9561C };
static int saved(void* player, const char* name) {
    i64 id; int s = slot(player);
    return call<bool>(host(), 200, s) && call<bool>(host(), 201, s, name, &id) ? call<int>(host(), 204, s, id) : 0;
}
static void xpChanged(void* player) {
    int xp = at<int>(player, XP) = saved(player, "xp"), level = 0;
    while (level < at<int>(server, LEVEL_COUNT) && xp >= at<int>(server, LEVELS + 4 * (level + 1))) level++;
    at<int>(player, LEVEL) = level; at<int>(player, GENERATION) = saved(player, "gen");
}
int xpOf(int level) { return at<int>(server, LEVELS + 4 * level); }
void levels() { jump(server + 0x807C80, (void*)xpChanged); }

static bool arrayCount(void*, void*, Value* a, int, Value* r) { i64 n = 0; call<bool>(host(), 197, (char*)a[0].v, &n); result(r, tInt, n); return true; }
static bool enumCount(void*, void*, Value* a, int, Value* r) { i64 n = 0; call<bool>(host(), 194, (char*)a[0].v, &n); result(r, tInt, n); return true; }
static bool enumIndex(void*, void*, Value* a, int, Value* r) { i64 n = -1; call<bool>(host(), 195, (char*)a[0].v, (char*)a[1].v, &n); result(r, tInt, (u32)n); return true; }
static bool enumName(void*, void*, Value* a, int, Value* r) { const char* s = nullptr; call<bool>(host(), 196, (char*)a[0].v, (int)a[1].v, &s); result(r, s ? tString : tNone, (u64)s); return true; }
static bool enumHas(void*, void*, Value* a, int, Value* r) { bool b = false; if (a[1].type == tString) call<bool>(host(), 198, (char*)a[0].v, (char*)a[1].v, &b); result(r, tBool, b); return true; }

static bool getCard(void*, void* p, Value*, int, Value* r) { result(r, tInt, (u32)person(p).burnCard); return true; }
static bool setCard(void*, void* p, Value* a, int, Value*) { person(p).burnCard = (int)a[0].v; return true; }
static bool getTitan(void*, void* p, Value*, int, Value* r) { result(r, person(p).nextTitan); return true; }
static bool setTitan(void*, void* p, Value* a, int, Value*) { person(p).nextTitan = *(float*)&a[0].v; return true; }
static bool changeMap(void*, void*, Value* a, int, Value*) {                    // arguments: map, mode
    note("to %s, %s", (char*)a[0].v, (char*)a[1].v); saveProfile(); change("mp_gamemode", (char*)a[1].v); call(host(), 0, (char*)a[0].v, nullptr); return true;
}
static bool setSetting(void*, void*, Value* a, int, Value*) { change((char*)a[0].v, (char*)a[1].v); return true; }
static bool bot(void* player) { return at<u32>(player, 0x170) & 0x100; }
static int number(const char* setting, int missing) { u8* v = call<u8*>(get("vstdlib.dll", "VEngineCvar007"), 16, setting); return v ? at<int>(at<u8*>(v, 0x38), 0x5C) : missing; }
static bool searches(void*, void* p, Value*, int, Value* r) { result(r, tBool, !bot(p) && number("match_searching", 0)); return true; }              // "play" was pressed in the lobby
static bool trained(void*, void*, Value* a, int, Value* r) { void* p = entityOf(a[0].v); result(r, tBool, !p || bot(p) || number("training_hasEverBeenStarted", 1)); return true; }
static bool freeze(void*, void* p, Value*, int, Value*) { ((void (*)(void*, bool))(server + 0x805DF0))(p, false); return true; }       // the original has one more argument
static std::map<std::string, std::string> kept;                                 // texts kept over a map change
static bool keepText(void*, void*, Value* a, int, Value*) { kept[(char*)a[0].v] = (char*)a[1].v; return true; }
static bool lastMap(void*, void*, Value*, int, Value* r) { result(r, tString, (u64)kept["lastMap"].c_str()); return true; }
static bool lastMode(void*, void*, Value*, int, Value* r) { result(r, tString, (u64)kept["lastMode"].c_str()); return true; }
static bool keptText(void*, void*, Value* a, int, Value* r) { result(r, tString, (u64)kept[(char*)a[0].v].c_str()); return true; }

static bool no(void*, void*, Value*, int, Value* r) { result(r, tBool, 0); return true; }

bool fillWithBots(void*, void*, Value*, int, Value*); bool botGo(void*, void*, Value*, int, Value*); bool botStop(void*, void*, Value*, int, Value*); bool botLook(void*, void*, Value*, int, Value*);         // bots.cpp
bool botWatch(void*, void*, Value*, int, Value*); bool botFire(void*, void*, Value*, int, Value*); bool botHold(void*, void*, Value*, int, Value*); bool botLock(void*, void*, Value*, int, Value*);
bool botDock(void*, void*, Value*, int, Value*); bool botTap(void*, void*, Value*, int, Value*); bool botCover(void*, void*, Value*, int, Value*); bool botGoing(void*, void*, Value*, int, Value*); bool botAimed(void*, void*, Value*, int, Value*); bool botSkill(void*, void*, Value*, int, Value*); bool botTrain(void*, void*, Value*, int, Value*); bool botPost(void*, void*, Value*, int, Value*); bool botGuard(void*, void*, Value*, int, Value*);

bool graphFinished(void*, void*, Value*, int, Value*);                          // graph.cpp

const Extra extras[] = {
    { "", "PersistenceGetArrayCount", "is", arrayCount }, { "", "PersistenceGetEnumCount", "is", enumCount },
    { "", "PersistenceGetEnumIndexForItemName", "iss", enumIndex }, { "", "PersistenceGetEnumItemNameForIndex", "asi", enumName },
    { "", "PersistenceEnumValueIsValid", "bsa", enumHas }, { "", "IsOptimizedLobby", "b", no }, { "", "GraphFinished", "v", graphFinished },
    { "CGameRules", "ChangeMap", "vss", changeMap }, { "CGameRules", "GetRecentMap", "si", lastMap }, { "CGameRules", "GetRecentGameMode", "si", lastMode }, { "", "SetSetting", "vss", setSetting }, { "", "KeepText", "vss", keepText }, { "", "KeptText", "ss", keptText }, { "", "FillWithBots", "vi", fillWithBots }, { "", "GetTrainingHasEverBeenStarted", "ba", trained },
    { "CBasePlayer", "GetPersistentVar", "as", readData }, { "CBasePlayer", "GetPersistentVarAsInt", "is", readDataInt },
    { "CBasePlayer", "SetPersistentVar", "vsa", writeData }, { "CBasePlayer", "IsPersistenceAvailable", "b", dataReady },
    { "CBasePlayer", "GetActiveBurnCardIndex", "i", getCard }, { "CBasePlayer", "SetActiveBurnCardIndex", "vi", setCard },
    { "CBasePlayer", "WantsMatchmaking", "b", searches }, { "CBasePlayer", "FreezeControlsOnServer", "v", freeze },
    { "CBasePlayer", "BotGo", "vxf", botGo }, { "CBasePlayer", "BotCover", "bx", botCover }, { "CBasePlayer", "BotStop", "v", botStop }, { "CBasePlayer", "BotLook", "vx", botLook }, { "CBasePlayer", "BotWatch", "vaff", botWatch },
    { "CBasePlayer", "BotFire", "vff", botFire }, { "CBasePlayer", "BotLock", "vaa", botLock }, { "CBasePlayer", "BotHold", "vi", botHold }, { "CBasePlayer", "BotTap", "vi", botTap },
    { "CBasePlayer", "BotGoing", "b", botGoing }, { "CBasePlayer", "BotAimed", "b", botAimed }, { "CBasePlayer", "BotSkill", "f", botSkill }, { "CBasePlayer", "BotTrain", "vf", botTrain },
    { "", "BotDock", "vx", botDock }, { "CBasePlayer", "BotPost", "bxxf", botPost }, { "CBasePlayer", "BotGuard", "v", botGuard },
    { "CBasePlayer", "GetNextTitanRespawnAvailable", "f", getTitan }, { "CBasePlayer", "SetNextTitanRespawnAvailable", "vf", setTitan },
    {},
};
