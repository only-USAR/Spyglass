// server.dll: the engine loads it as match server. It loads the original server and translates between the two.
#include "bridge.h"
#include <share.h>
#include <stdarg.h>

u8 *engine, *server;
char home[MAX_PATH];
static wchar_t bin[MAX_PATH];

void note(const char* fmt, ...) {
    static SRWLOCK lock; static FILE* f;
    AcquireSRWLockExclusive(&lock);
    if (!f) {
        const char* name = "spyglass.log"; char p[MAX_PATH + 64];
        snprintf(p, sizeof p, "%s\\%s", home, name); f = _fsopen(p, "w", _SH_DENYWR);
    }
    if (f) { va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fflush(f); }
    ReleaseSRWLockExclusive(&lock);
}

void write(void* to, const void* bytes, size_t n) {
    DWORD old; VirtualProtect(to, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(to, bytes, n);
    VirtualProtect(to, n, old, &old); FlushInstructionCache(GetCurrentProcess(), to, n);
}
void jump(void* from, void* to) {
    u8 b[14] = { 0xFF, 0x25 }; memcpy(b + 6, &to, 8); write(from, b, 14);
}
void* hook(void* from, void* to, int whole) {
    static u8 *page, *end;
    if (page + 64 > end) page = (u8*)VirtualAlloc(nullptr, 0x10000, MEM_COMMIT, PAGE_EXECUTE_READWRITE), end = page + 0x10000;
    u8* old = page; page += 64;
    memcpy(old, from, whole); jump(old + whole, (u8*)from + whole); jump(from, to);
    return old;
}

u8* load(const char* file) {
    wchar_t p[MAX_PATH + 32]; swprintf(p, MAX_PATH + 32, L"%s\\%hs", bin, file);
    u8* m = (u8*)LoadLibraryExW(p, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) note("%s: error %lu", file, GetLastError());
    return m;
}
std::string chosen(const char* name) {
    char path[MAX_PATH + 16], line[256]; snprintf(path, sizeof path, "%s\\settings.txt", home); std::string value; size_t n = strlen(name);
    if (FILE* f = fopen(path, "r")) { while (fgets(line, sizeof line, f)) if (line[strcspn(line, "\r\n")] = 0, !strncmp(line, name, n) && line[n] == ' ') value = line + n + 1; fclose(f); }
    return value;
}
void* get(const char* dll, const char* name) {
    auto f = (Factory)GetProcAddress(GetModuleHandleA(dll), "CreateInterface");
    return f ? f(name, nullptr) : nullptr;
}

static bool known() { return true; }

static void start() {
    HMODULE me; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)start, &me);
    GetModuleFileNameW(me, bin, MAX_PATH); *wcsrchr(bin, L'\\') = 0;
    if (const char* game = strstr(GetCommandLineA(), "-game ")) sscanf(game + 6, "%259s", home);       // may be relative to the folder of Titanfall
    engine = (u8*)GetModuleHandleA("engine.dll"); srand(GetTickCount());
    offline();
    ownScripts();
    server = load("server_local.dll");
    note("original server at %p", server);
    if (!server) return;
    jump(server + 0x851BD0, (void*)known);                                      // would accept only players known to the online service
    weapons();
    looksOfTeams();
    levels();
    network();
    profiles();
}

void* networkClasses(void* first);                                              // net.cpp

// Match rules by mode: the game asks its online service for them or reads its playlists.txt.
void playlist(const char* name) {
    static bool ready;
    if (!ready) { ready = true; engine[0x2ED2096] = 1; engine[0x2EDACB0] = 0; ((i64 (*)(void*))(engine + 0x160B30))(nullptr); }
    if (!((bool (*)(const char*))(engine + 0x1603F0))(name)) note("no playlist %s", name);
}

static u8* setting(const char* name) { return call<u8*>(get("vstdlib.dll", "VEngineCvar007"), 16, name); }
void change(const char* name, const char* value) { if (u8* v = setting(name)) call(v, 12, value); }

static void* game;                                                              // the original IServerGameDLL
static bool init(void*, Factory app, Factory physics, Factory files, void* globals) {
    note("start of the match server");
    if (GetModuleHandleA("client.dll")) offlineClient();
    bool ok = call<bool>(game, 0, adapted(app), physics, adapted(app), globals);
    playlists(); playlist(at<char*>(at<u8*>(setting("mp_gamemode"), 0x38), 0x48));
    change("sv_portal_players", "12");                                          // more than 1 = multiplayer, also for the class files of the client
    change("everything_unlocked", "1");
    change("serverDLCMapGroups", "15");                                         // base game and three map packs, one bit each
    change("physics_pp_broadphase", "0");                                       // two threads could delete the same contact and crash
    if (GetModuleHandleA("client.dll")) ((void (*)(void*, const char*))(engine + 0x47FF70))(engine + 0x221A6D0, "1");  // id of the local player
    return ok;
}
static void activate(void*, void* edicts, int count, int most) {                // the engine would turn it into a match lobby
    call(game, 3, edicts, count, most); nobody();
    at<int>(engine, 0x2966218) = at<int>(at<u8*>(setting("sv_lobbyType"), 0x38), 0x5C);
}
static void frame(void*, bool running) {
    call(game, 4, running);
    bots();
}
static void* classList() { return networkClasses(call(game, 10)); }
static int players() { return ((int (*)())(engine + 0x15ED60))(); }             // "max players" of the playlist
static void limits(void*, int* least, int* most, int* usual) { *least = 1; *most = *usual = 16; }
static void matchSettings(void*, void* keys) {
    call(game, 41, keys);
    char n[8]; snprintf(n, sizeof n, "%d", players()); ((void (*)(void*, const char*, const char*))(engine + 0x47A410))(keys, "members/numSlots", n);
}

// Without an online service there are no parties: every player leads one, otherwise the lobby offers no modes.
static void party(void*, u8* edict, u64 id, u64 leader, u8*, bool) { call(game, 74, edict, id, leader, edict, false, (u64)0); }

static void* clients;                                                           // the original IServerGameClients
static int slotOf(u8* edict) { return (int)((edict - at<u8*>(engine, 0x2E92548)) / 0x38) - 1; }
static void leaves(void*, u8* edict) { saveProfile(slotOf(edict)); call(clients, 4, edict); }
static void arrives(void*, u8* edict, const char* name) { call(clients, 5, edict, name); party(nullptr, edict, 0, 0, nullptr, false); }

static int same(int n) { return n; }
static int gameSlot(int n) { return n < 35 ? n : n + 2; }                       // Titanfall Online has two more functions at 35

extern "C" __declspec(dllexport) void* CreateInterface(const char* name, int* found) {
    if (!server) start();
    if (!server) return nullptr;
    char local[64]; snprintf(local, sizeof local, "%s%s", strncmp(name, "ServerGame", 10) ? "" : "Local", name);
    void* p = ((Factory)GetProcAddress((HMODULE)server, "CreateInterface"))(local, found);
    if (p && !strcmp(name, "ServerGameDLL005")) {
        static void** table;
        if (!table) { game = p; table = adapt(p, 77, gameSlot); table[0] = (void*)init; table[3] = (void*)activate; table[4] = (void*)frame; table[10] = (void*)classList; table[39] = (void*)matchSettings; table[72] = (void*)party; }
        return &table;
    }
    if (p && !strcmp(name, "ServerGameClients004")) {
        static void** table;
        if (!table) { clients = p; table = adapt(p, 21, same); table[0] = (void*)limits; table[4] = (void*)leaves; table[5] = (void*)arrives; }
        return &table;
    }
    return p;
}
