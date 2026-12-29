// Script engine. Descriptions of classes and functions are 8 bytes shorter per list, value types above 5 differ by one, everything else passes through.
#include "bridge.h"
#include "script.h"

struct Pass { Native call; void* target; };

static void *manager, *vm;                  // of the game
static void **vmTable;                      // the adapted table

static short toGame(short t) { return t > 5 ? t - 1 : t; }
static short toServer(short t) { return t > 5 ? t + 1 : t; }

static bool native(Pass* p, void* self, Value* a, int n, Value* r) {
    for (int i = 0; i < n; i++) a[i].type = toServer(a[i].type);
    bool ok = p->call(p->target, self, a, n, r);
    for (int i = 0; i < n; i++) a[i].type = toGame(a[i].type);
    if (r) r->type = toGame(r->type);
    return ok;
}

static void function(u8* to, u8* from) {    // converts 0x80 bytes to 0x78
    memcpy(to, from, 0x40); memcpy(to + 0x40, from + 0x48, 0x38);
    at<int>(to, 0x38) = toGame((short)at<int>(to, 0x38));
    int n = at<int>(to, 0x58), *types = (int*)calloc(n + 1, 4);
    for (int i = 0; i < n; i++) types[i] = toGame((short)at<int*>(to, 0x40)[i]);
    at<int*>(to, 0x40) = types;
    if (at<int>(to, 0x70) & 2) return;      // calls the script engine directly: unchanged
    at<Pass*>(to, 0x68) = new Pass{ at<Native>(to, 0x60), at<void*>(to, 0x68) };
    at<void*>(to, 0x60) = (void*)native;
}

static void function(u8* to, const Extra& e) {                                  // one of our own functions
    auto type = [](char c) -> int { switch (c) { case 'f': return tFloat; case 'x': return tVector; case 'i': return tInt; case 'b': return tBool; case 's': return tString; case 'h': return tObject; case 'a': return tAny; } return tNone; };
    int n = (int)strlen(e.types) - 1, *types = (int*)calloc(n + 1, 4);
    for (int i = 0; i < n; i++) types[i] = type(e.types[i + 1]);
    at<const char*>(to, 0) = at<const char*>(to, 8) = e.name; at<const char*>(to, 0x10) = "";
    at<int>(to, 0x38) = type(e.types[0]); at<int*>(to, 0x40) = types; at<i64>(to, 0x48) = n; at<int>(to, 0x58) = n;
    at<Native>(to, 0x60) = e.f; at<int>(to, 0x70) = *e.cls ? 1 : 0;
}

static u8* description(u8* own) {           // class description for the script engine of the game
    static struct { u8 *own, *game; } known[1024];
    if (!own) return nullptr;
    u32 i = (u32)((u64)own >> 4) & 1023;
    for (; known[i].own; i = i + 1 & 1023) if (known[i].own == own) return known[i].game;
    u8 *d = (u8*)calloc(1, 0x80), *from = at<u8*>(own, 0x28);
    known[i] = { own, d };
    memcpy(d, own, 0x18); memcpy(d + 0x20, own + 0x28, 0x40);
    at<u8*>(d, 0x18) = description(at<u8*>(own, 0x18));
    int &n = at<int>(d, 0x38), more = 0;
    for (auto e = extras; e->name; e++) more += !strcmp(e->cls, at<char*>(own, 0));
    u8* f = at<u8*>(d, 0x20) = (u8*)calloc(n + more + 1, 0x78);
    for (int k = 0; k < n; k++) function(f + k * 0x78, from + k * 0x80);
    for (auto e = extras; e->name; e++) if (!strcmp(e->cls, at<char*>(own, 0))) function(f + n++ * 0x78, *e);
    return d;
}

void* entityOf(u64 object) { return object ? call(vm, 41, object, description(server + 0x11ABD20)) : nullptr; }

static Value in(const Value* v) { Value r = *v; r.type = toGame(r.type); return r; }
static void out(Value* v) { v->type = toServer(v->type); }

static int run(void*, void* f, Value* args, int n, Value* result, void* scope) {
    Value a[32];
    for (int i = 0; i < n; i++) a[i] = in(args + i);
    int status = call<int>(vm, 32, f, a, n, result, scope);
    if (result) out(result);
    return status;
}
static void addFunction(void*, u8* own) { u8* f = (u8*)calloc(1, 0x78); function(f, own); call(vm, 33, f); }
static bool addClass(void*, u8* own) { return call<bool>(vm, 34, description(own)); }
static void baseClass(void*, u8* own) { call(vm, 35, description(own)); }          // IsValid() in scripts needs it
static void* addInstance(void*, u8* own, void* object) { return call(vm, 36, description(own), object); }
static void* objectOf(void*, void* instance, u8* own) { return call(vm, 41, instance, description(own)); }
static void newArray(void*, Value* v, bool b) { call(vm, 44, v, b); out(v); }
static void newArray2(void*, Value* v) { call(vm, 45, v); out(v); }
static bool append(void*, void* array, Value* v) { Value a = in(v); return call<bool>(vm, 46, array, &a); }
static bool element(void*, void* array, int i, Value* v) { bool ok = call<bool>(vm, 48, array, i, v); out(v); return ok; }
static bool set(void*, void* scope, const char* key, Value* v) { Value a = in(v); return call<bool>(vm, 50, scope, key, &a); }
static void newTable(void*, Value* v, bool b) { call(vm, 52, v, b); out(v); }
static void newTable2(void*, Value* v) { call(vm, 53, v); out(v); }
static bool value(void*, void* scope, const char* key, Value* v) { bool ok = call<bool>(vm, 56, scope, key, v); out(v); return ok; }
static void release(void*, Value* v) { v->type = toGame(v->type); call(vm, 57, v); out(v); }
static void output(void*, void* self, int id, void* activator, Value* v, u8* named, int n) {
    Value a = in(v); u8 copy[24 * 16];
    memcpy(copy, named, n * 24);
    for (int i = 0; i < n; i++) at<short>(copy, i * 24 + 16) = toGame(at<short>(copy, i * 24 + 16));
    call(vm, 82, self, id, activator, &a, copy, n);
}
static void outputText(void*, void* self, const char* name, void* activator, void* caller, Value* v) {
    Value a = in(v); call(vm, 84, self, name, activator, caller, &a);
}

// Our scripts run after the first one of the game: spyglass_server.nut on the server, spyglass_ui.nut in the menus
static bool (*runFile)(void*, const char*, const char*, bool);
static bool withOurs(void* any, const char* path, const char* name, bool warn) {
    bool ok = runFile(any, path, name, warn);
    if (strncmp(name, "vscript_", 8)) return ok;
    char ours[64], where[96]; snprintf(ours, sizeof ours, "spyglass_%s", name + 8); snprintf(where, sizeof where, "scripts\\vscripts\\%s", ours);
    runFile(any, where, ours, false);
    return ok;
}
void ownScripts() {
    void **slot = (void**)((u8*)GetModuleHandleA("launcher.dll") + 0xDE138) + 20, *ours = (void*)withOurs;
    *(void**)&runFile = *slot; write(slot, &ours, 8);
}

static int vmSlot(int n) { return n < 4 ? n : n < 6 ? -1 : n - 2; }

static void* create(void*, int language, int context, float time) {
    vm = call(manager, 8, language, context, time);
    if (!vm) return nullptr;
    vmTable = adapt(vm, 122, vmSlot);
    static const struct { int slot; void* f; } own[] = {
        { 34, run }, { 35, addFunction }, { 36, addClass }, { 37, baseClass }, { 38, addInstance }, { 43, objectOf }, { 46, newArray }, { 47, newArray2 }, { 48, append },
        { 50, element }, { 52, set }, { 54, newTable }, { 55, newTable2 }, { 58, value }, { 59, release }, { 84, output }, { 86, outputText },
    };
    for (auto& o : own) vmTable[o.slot] = o.f;
    for (auto e = extras; e->name; e++) if (!*e->cls) { u8* f = (u8*)calloc(1, 0x78); function(f, *e); call(vm, 33, f); }
    return &vmTable;
}
static void destroy(void*, void*) { call(manager, 9, vm); vm = nullptr; }
static void* current() { return vm && call(manager, 10) == vm ? &vmTable : nullptr; }

static int same(int n) { return n; }

void* scripts(void* game) {
    static void** table;
    if (!table) {
        manager = game;
        table = adapt(game, 11, same);
        table[8] = (void*)create; table[9] = (void*)destroy; table[10] = (void*)current;
    }
    return &table;
}
