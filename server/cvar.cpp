// Settings (ConVars). Objects of the original server are 8 bytes longer than those of the game: every setting exists twice and is kept in sync.
#include "bridge.h"

// Offsets in an object of the game. From IFACE on, the original adds 8 bytes; its callback list is longer
enum { NEXT = 8, NAME = 0x18, IFACE = 0x30, PARENT = 0x38, TEXT = 0x48, LENGTH = 0x50, NUMBER = 0x58, CALLS = 0x70 };
enum { VAR = 0xD7E6B8, VAR_IFACE = 0xD7E4A0, COMMAND = 0xD7E638 };             // tables in the original server

static struct Pair { u8 *game, *own; } pairs[8192];
static int count;
static void* cvar;

static u8* gameOf(u8* own) {
    for (int i = 0; i < count; i++) if (pairs[i].own == own) return at<u8*>(pairs[i].game, PARENT);
    return nullptr;
}
static void copy(const Pair& p) {
    u8* v = at<u8*>(p.game, PARENT);
    at<u64>(p.own, TEXT + 8) = at<u64>(v, TEXT); at<u64>(p.own, LENGTH + 8) = at<u64>(v, LENGTH); at<u64>(p.own, NUMBER + 8) = at<u64>(v, NUMBER);
}
static void changed(u8* iface, const char* old, float number) {
    struct Listener { void (*f)(void*, const char*, float, void*); void* user; };
    for (int i = 0; i < count; i++) {
        u8* o = pairs[i].own;
        if (at<u8*>(pairs[i].game, PARENT) != iface - IFACE || at<void*>(o, 0) != server + VAR) continue;
        copy(pairs[i]);
        for (int k = 0; k < at<int>(o, 0x98); k++) { Listener& l = at<Listener*>(o, 0x80)[k]; l.f(o + 0x38, old, number, l.user); }
    }
}

// Defaults changed by Titanfall Online, set back
static const struct { const char *name, *value; } retail[] = { { "info_spawnpoint_titan_classname", "titan_atlas" }, { "anim_showstatelog", "0" } };

static void add(void*, u8* own) {
    static u8 *var = call<u8*>(cvar, 16, "sv_cheats"), *command = call<u8*>(cvar, 18, "quit");
    bool isCommand = call<bool>(own, 1);
    u8 *r = (u8*)calloc(1, 0xA0), *like = isCommand ? command : var;
    memcpy(r, own, IFACE); memcpy(r + IFACE, own + IFACE + 8, CALLS - IFACE);
    at<u32>(r, 0x28) &= ~0x80;                                                  // not saved in the player's settings
    at<void*>(r, 0) = at<void*>(like, 0); at<void*>(r, NEXT) = nullptr;
    if (!isCommand) {
        at<void*>(r, IFACE) = at<void*>(like, IFACE); at<u8*>(r, PARENT) = r;
        i64 n = at<i64>(r, LENGTH);
        at<void*>(r, TEXT) = memcpy(heapAlloc(nullptr, 0, n), at<void*>(r, TEXT), n);
    }
    pairs[count] = { r, own };
    call(cvar, 9, r);
    for (auto& s : retail) if (!strcmp(at<char*>(own, NAME), s.name)) call(r, 12, s.value);
    at<bool>(own, 0x10) = true;
    if (!isCommand) copy(pairs[count]);
    count++;
}
static u8* find(void*, const char* name) {
    u8* r = call<u8*>(cvar, 14, name);
    if (!r) return nullptr;
    for (int i = 0; i < count; i++) if (pairs[i].game == r) return pairs[i].own;
    bool isCommand = call<bool>(r, 1);                                          // setting of the game: the server gets a converted copy
    u8* o = (u8*)calloc(1, 0xB0);
    memcpy(o, r, IFACE); memcpy(o + IFACE + 8, r + IFACE, CALLS - IFACE);
    at<u8*>(o, 0) = server + (isCommand ? COMMAND : VAR);
    if (!isCommand) at<u8*>(o, IFACE + 8) = server + VAR_IFACE, at<u8*>(o, PARENT + 8) = o;
    pairs[count++] = { r, o };
    if (!isCommand) copy(pairs[count - 1]);
    return o;
}
static u8* findVar(void* me, const char* name) { u8* o = find(me, name); return o && !call<bool>(o, 1) ? o : nullptr; }
static u8* findCommand(void* me, const char* name) { u8* o = find(me, name); return o && call<bool>(o, 1) ? o : nullptr; }

static void setText(u8* own, const char* v) { if (u8* g = gameOf(own)) call(g, 12, v); }
static void setNumber(u8* own, float v) { if (u8* g = gameOf(own)) call(g, 13, v); }
static void setWhole(u8* own, int v) { if (u8* g = gameOf(own)) call(g, 14, v); }

static int place(int n) { return n < 9 ? n : n < 11 ? -1 : n - 2; }

void* settings() {
    static void** table;
    if (table) return &table;
    cvar = get("vstdlib.dll", "VEngineCvar007");
    table = adapt(cvar, 43, place);
    table[11] = (void*)add;
    table[15] = table[16] = (void*)find; table[17] = table[18] = (void*)findVar; table[19] = table[20] = (void*)findCommand;
    void* set[] = { (void*)setText, (void*)setNumber, (void*)setWhole };
    write(server + VAR + 12 * 8, set, sizeof set);
    call(cvar, 20, (void*)changed);
    return &table;
}
