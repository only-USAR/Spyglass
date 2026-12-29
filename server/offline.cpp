// Changes to the running game, in memory only: it stays offline, hosts matches itself and logs script errors.
// The licence check (Titanfall.exe) is not touched.
#include "bridge.h"
#include <stdarg.h>

static bool outside(const char* name) { return name && strchr(name, '.') && (*name < '0' || *name > '9'); }
static void* host(const char* name) {
    if (outside(name)) return nullptr;
    return ((void* (*)(const char*))GetProcAddress(GetModuleHandleA("ws2_32.dll"), "gethostbyname"))(name);
}
static int address(const char* name, const char* service, const void* hints, void** out) {
    if (outside(name)) return WSAHOST_NOT_FOUND;
    return ((int (*)(const char*, const char*, const void*, void**))GetProcAddress(GetModuleHandleA("ws2_32.dll"), "getaddrinfo"))(name, service, hints, out);
}

static void redirect(u8* m, const char* dll, const char* name, void* to) {      // replaces an imported function
    void* real = (void*)GetProcAddress(GetModuleHandleA(dll), name);
    auto nt = (IMAGE_NT_HEADERS64*)(m + ((IMAGE_DOS_HEADER*)m)->e_lfanew);
    auto d = (IMAGE_IMPORT_DESCRIPTOR*)(m + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; real && d->Name; d++) if (!_stricmp((char*)m + d->Name, dll))
        for (void** f = (void**)(m + d->FirstThunk); *f; f++) if (*f == real) write(f, &to, 8);
}

// Script errors: the game would send a report, here they are written to spyglass.log.
static void scriptError(const char* side) {
    u8* l = (u8*)GetModuleHandleA("launcher.dll");
    const char *file = at<const char*>(l, 0x118D48), *reason = at<const char*>(l, 0x118D60), *line = at<const char*>(l, 0x118D40), *stack = at<const char*>(l, 0x118D50);
    note("script error (%s) %s #%d: %s\n    %s\n%s", side ? side : "", file ? file : "", at<int>(l, 0x118D68), reason ? reason : "", line ? line : "", stack ? stack : "");
    at<u8>(l, 0x118D73) = at<u8>(l, 0x118D59) = 0;
}
static bool no() { return false; }
static void nothing() {}
static void command(const char* text) { ((void (*)(int, const char*, int))(engine + 0x102D50))(1, text, 0); }

// PLAY in the main menu searched for a server. Now it opens the local lobby.
static void play() { change("match_searching", "0"); change("sv_lobbyType", "0"); command("map mp_lobby\n"); }
static bool welcome() { change("motd", "Welcome to Titanfall"); return true; }     // the message of the day came from the online service

// Files are preloaded on other threads, in the main menu and for the next map. A new map waits until they are done.
static u64 (*newMap)(u64, u64, u64, u64, u64, u64);
static u64 preloaded(u64 a, u64 b, u64 c, u64 d, u64 e, u64 f) { ((void (*)())(engine + 0x19D730))(); return newMap(a, b, c, d, e, f); }
// An archive may be closed only when no thread reads from it. The game frees its file list first and waits afterwards.
static void (*dropArchive)(void*, void*);
static void drop(void* files, void* archive) { call(files, 98, nullptr); ((void (*)())(engine + 0x19D730))(); dropArchive(files, archive); }

// Ends the process when everything is saved. Unloading the libraries one by one crashes: a thread of d3d11.dll still runs.
static void (*unload)(void*);
static void over(void* libraries) {
    if (call<int>(at<void*>(engine, 0x7C9950), 9) == 1) TerminateProcess(GetCurrentProcess(), 0);      // 1 = quit, otherwise a restart
    unload(libraries);
}

// Each edition of the game allows only the languages of its region and ignores -language otherwise. Nine modules store the result: all are set here.
static void language() {
    const char* option = strstr(GetCommandLineA(), "-language "); char name[64];
    if (!option || sscanf(option + 10, "%63s", name) != 1) return;
    static const struct { const char* dll; int text; } places[] = {
        { "client.dll", 0x386F850 }, { "datacache.dll", 0xC5990 }, { "engine.dll", 0x3199FC0 }, { "filesystem_stdio.dll", 0xFBD10 }, { "localize.dll", 0x6B800 },
        { "materialsystem_dx11.dll", 0x3BEBA0 }, { "vgui2.dll", 0xCAC80 }, { "vguimatsurface.dll", 0x20D020 }, { "vstdlib.dll", 0x72C90 } };
    for (auto& p : places) if (u8* m = (u8*)GetModuleHandleA(p.dll)) strcpy((char*)m + p.text, name), m[p.text + 64] = 1;
    void* files = get("filesystem_stdio.dll", "VFileSystem017"); const char* common = "vpk/client_mp_common.bsp";
    call(files, 107, common); call(files, 106, common);                         // already open with the voices of the other language: reopen
}

// Campaign page (spyglass_ui.nut): its files are in the archive, an update marked them as hidden.
static void campaign() {
    u8 *archive = *at<u8**>(get("filesystem_stdio.dll", "VFileSystem017"), 0x3A8), *file = at<u8*>(archive, 0x240);
    for (int n = at<int>(archive, 0x230); n--; file += 0x50) {
        const char *path = at<char*>(file, 0), *name = at<char*>(file, 8), *kind = at<char*>(file, 16);
        if (!strcmp(name, "menu_campaign") || !strcmp(name, "campaign") && !strcmp(kind, "menu") || !strcmp(path, "materials/ui/menu/campaign_menu")) at<u8>(file, 0x40) |= 1;
    }
}

// Replaces the online sign-in. The player's name: start option +name, else the one from the start window, else the EA app is asked once.
static void signIn() {
    static bool done = strstr(GetCommandLineA(), "+name "); if (done) return;
    done = true; if (std::string name = chosen("name"); !name.empty()) return note("name of the player: from the start window"), change("name", name.c_str());
    bool asked = false; auto run = [](int what) { return ((u64 (*)())(engine + what))(); };
    run(0x15BE90);                                                              // connect
    for (u64 end = GetTickCount64() + 3000; engine[0x2ECB770] && !engine[0x2ECB773] && GetTickCount64() < end; Sleep(10)) {
        run(0x3617B0);                                                          // process answers
        if (!asked && run(0x35D6D0)) asked = true, ((int (*)(int, int, void*, void*))(engine + 0x35D910))(0, 10000, engine + 0x15BD20, nullptr);
    }
    note("name of the player: %s", engine[0x2ECB773] ? "from the EA app" : "the saved one, the EA app does not answer");
    run(0x15D330);                                                              // disconnect
}

void offline() {
    language(); campaign();
    u8* launcher = (u8*)GetModuleHandleA("launcher.dll");
    for (u8* m : { engine, launcher }) {
        redirect(m, "WSOCK32.dll", "gethostbyname", (void*)host);
        redirect(m, "WS2_32.dll", "getaddrinfo", (void*)address);
        redirect(m, "WININET.dll", "InternetOpenUrlA", (void*)no);
        redirect(m, "tier0.dll", "SendRemoteErrorReport", (void*)no);
    }
    jump(engine + 0x15BDA0, (void*)no);                                         // hosting would wait for the online sign-in
    jump(engine + 0x15CDB0, (void*)signIn);
    jump(engine + 0x1F990, (void*)nothing);                                     // sorts the players of a lobby into teams: our scripts do that
    jump(engine + 0x1C8A0, (void*)play);
    jump(engine + 0x1C9E0, (void*)nothing);                                     // cancels the search for a match
    jump(engine + 0x1B2C0, (void*)welcome);
    jump(launcher + 0x39CD0, (void*)scriptError);
    unload = (decltype(unload))hook(launcher + 0x72C00, (void*)over, 16);
    for (int at_ : { 0x62BDBC, 0x62BDE2 }) if (!memcmp(engine + at_, "server_", 7)) write(engine + at_, "client_", 7);  // names of map archives
}
void offlineClient() {
    redirect((u8*)GetModuleHandleA("client.dll"), "tier0.dll", "SendRemoteErrorReport", (void*)no);
    newMap = (decltype(newMap))hook(engine + 0x1331F0, (void*)preloaded, 15);
    void **unmount = (*(void***)get("filesystem_stdio.dll", "VFileSystem017")) + 135, *ours = (void*)drop; dropArchive = (decltype(dropArchive))*unmount; write(unmount, &ours, 8);
    // File loaded by another thread meanwhile: only materials may be tested for errors, not everything except textures
    u8* code = (u8*)GetModuleHandleA("filesystem_stdio.dll") + 0x74E10; static const int text = 0x5E6A5; static const u8 unless = 0x75;
    if (code[14] == 0x74) write(code + 3, &text, 4), write(code + 14, &unless, 1);
}
