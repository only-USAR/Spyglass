// Interfaces of the game in the layout the original server expects. Both share the functions, their order in the tables differs.
#include "bridge.h"
#include <unordered_map>

void** adapt(void* game, int count, int (*place)(int)) {
    void **table = (void**)calloc(count, 8), **real = *(void***)game;
    u8* code = (u8*)VirtualAlloc(nullptr, count * 24, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    for (int i = 0; i < count; i++, code += 24) {
        int from = place(i);
        if (from < 0) { table[i] = (void*)zero; continue; }
        code[0] = 0x48; code[1] = 0xB9; memcpy(code + 2, &game, 8);             // mov rcx, game
        code[10] = 0x48; code[11] = 0xB8; memcpy(code + 12, &real[from], 8);    // mov rax, function
        code[20] = 0xFF; code[21] = 0xE0;                                       // jmp rax
        table[i] = code;
    }
    return table;
}

static int engineSlot(int n) {
    if (n < 1 || n > 6 && n < 11 || n == 18) return -1;
    return n < 7 ? n - 1 : n < 18 ? n - 5 : n < 171 ? n - 6 : n < 196 ? n - 5 : n < 200 ? n + 19 : -1;
}
static int modelSlot(int n) { return n < 8 ? n : n < 16 || n == 18 ? -1 : n < 18 ? n - 8 : n - 9; }
static int cacheSlot(int n) { return n < 9 ? n : n < 17 || n == 21 ? -1 : n < 21 ? n - 8 : n - 9; }
static int fileSlot(int n) { return n < 9 ? n : n < 11 || n > 95 && n < 99 || n > 170 ? -1 : n - 2; }
static int materialSlot(int n) { return n < 8 ? n : n == 116 || n == 117 ? n - 33 : n == 119 ? 85 : -1; }
static int same(int n) { return n; }

static void* findMaterial(void* me, const char* name, const char*, int, int, bool complain, void*) { return call(me, 119, name, 0, (void*)nullptr, complain, (void*)nullptr); }

// Models are loaded synchronously here: load callbacks are called at once.
static bool loaded() { return true; }
static void whenLoaded(void*, void* model, void* listener) { if (listener) call(listener, 0, model); }

// Lists and buffers of the server start with an 8-byte lock, the rest matches the layout of the game.
static bool readFile(void*, const char* file, const char* path, u8* buffer, i64 most, i64 from, void* alloc) {
    return call<bool>((u8*)get("filesystem_stdio.dll", "VFileSystem017") + 8, 14, file, path, buffer + 8, most, from, alloc);
}
static bool writeFile(void*, const char* file, const char* path, u8* buffer) { return call<bool>((u8*)get("filesystem_stdio.dll", "VFileSystem017") + 8, 15, file, path, buffer + 8); }
static bool readBuffer(void*, void* file, u8* buffer, i64 most, void* alloc) { return call<bool>(get("filesystem_stdio.dll", "VFileSystem017"), 87, file, buffer + 8, most, alloc); }

static void* files() {
    static void** object[2];
    if (!object[0]) {
        u8* real = (u8*)get("filesystem_stdio.dll", "VFileSystem017");
        object[1] = adapt(real + 8, 17, same);
        object[1][14] = (void*)readFile; object[1][15] = (void*)writeFile;
        object[0] = adapt(real, 172, fileSlot);
        object[0][89] = (void*)readBuffer;
    }
    return object;
}

static void allStaticProps(void*, u8* list) { call(get("engine.dll", "StaticPropMgrServer002"), 5, list + 8); }
static void* staticProps() {
    static void** object;
    if (!object) { object = adapt(get("engine.dll", "StaticPropMgrServer002"), 6, same); object[5] = (void*)allStaticProps; }
    return &object;
}

// Shared animations of a model: 8 lists, the fifth holds groups of 7 lists. A copy is reused while its original is unchanged.
static void lists(u8* to, const u8* from, int n) { for (; n--; to += 0x28, from += 0x20) { at<u64>(to, 0) = 0; memcpy(to + 8, from, 0x20); } }
static void* sharedAnimations(void*, void* header) {
    u8* v = (u8*)call(get("engine.dll", "VModelInfoServer002"), 24, header);
    if (!v) return nullptr;
    static SRWLOCK lock; static std::unordered_map<u8*, u8*> known;             // next to each copy: the original it was made from
    AcquireSRWLockExclusive(&lock);
    u8*& copy = known[v];
    if (!copy || memcmp(copy + 0x168, v + 0x28, 0x100)) {
        copy = (u8*)calloc(1, 0x268);
        InitializeCriticalSection((CRITICAL_SECTION*)copy);
        lists(copy + 0x28, v + 0x28, 8); memcpy(copy + 0x168, v + 0x28, 0x100);
        int n = at<int>(v, 0xC0); u8 *from = at<u8*>(v, 0xA8), *to = at<u8*>(copy, 0xD0) = (u8*)calloc(n + 1, 0x120);
        for (int i = 0; i < n; i++, from += 0xE8, to += 0x120) { at<u64>(to, 0) = at<u64>(from, 0); lists(to + 8, from + 8, 7); }
    }
    u8* r = copy;
    ReleaseSRWLockExclusive(&lock);
    return r;
}

static void* models() {
    static void** object;
    if (!object) {
        object = adapt(get("engine.dll", "VModelInfoServer002"), 50, modelSlot);
        object[11] = (void*)whenLoaded; object[18] = (void*)loaded; object[33] = (void*)sharedAnimations;
    }
    return &object;
}

// Player classes: Titanfall Online reads them in its engine, so that file is loaded as a library for this one interface.
// Retail names two models per class, bodymodel_imc and bodymodel_militia. The reader gets the IMC one, looks.cpp adds the other.
static int readClass(void*, char* to, i64 room, i64 size, void* file) {
    int n = call<int>(get("filesystem_stdio.dll", "VFileSystem017"), 75, to, room, size, file);
    readLooks(to, n);
    for (int i = 0; i + 13 <= n; i++) if (!memcmp(to + i, "bodymodel_imc", 13) || !memcmp(to + i, "armsmodel_imc", 13)) memset(to + i + 9, ' ', 4);
    return n;
}
static void* classes() {
    static void *system, **view[2];
    if (system) return system;
    u8* lib = load("engine_local.dll");
    void*** all = (void***)files();
    view[0] = (void**)malloc(172 * 8); memcpy(view[0], all[0], 172 * 8); view[1] = all[1];
    view[0][77] = (void*)readClass;
    at<void*>(lib, 0x242F9F0) = at<void*>(lib, 0x243B618) = view;
    system = ((Factory)GetProcAddress((HMODULE)lib, "CreateInterface"))("StaticClassSystem001", nullptr);
    call(system, 1);
    note("%d player classes", call<int>(system, 4));
    return system;
}

// Titanfall Online lists the players of an online match here (std::map). The list stays empty.
static void* match() {
    static u8 node[0x40], data[0x100];
    if (!at<void*>(data, 0)) { for (int i = 0; i < 3; i++) at<void*>(node, i * 8) = node; node[0x18] = node[0x19] = 1; at<void*>(data, 0) = node; }
    return data;
}
static void* matchManager() {
    static void **object, *table[64];
    if (!object) { for (auto& f : table) f = (void*)zero; table[5] = (void*)match; object = table; }
    return &object;
}

static Factory real;
static void* factory(const char* name, int* found) {
    static void **engineTable, **cacheTable, **materialTable;
    void* p = nullptr;
    if (!strcmp(name, "VEngineServer022")) {
        if (!engineTable) { engineTable = adapt(real(name, nullptr), 203, engineSlot); engineTable[42] = (void*)beginMessage; engineTable[43] = (void*)endMessage; }
        p = &engineTable;
    }
    else if (!strcmp(name, "VModelInfoServer002")) p = models();
    else if (!strcmp(name, "MDLCache004")) { if (!cacheTable) cacheTable = adapt(real(name, nullptr), 65, cacheSlot); p = &cacheTable; }
    else if (!strcmp(name, "VMaterialSystem083")) {
        if (void* m = real(name, nullptr); m && !materialTable) { materialTable = adapt(m, 201, materialSlot); materialTable[118] = (void*)findMaterial; }
        p = materialTable ? &materialTable : nullptr;
    }
    else if (!strcmp(name, "VFileSystem017")) p = files();
    else if (!strcmp(name, "StaticPropMgrServer002")) p = staticProps();
    else if (!strcmp(name, "VEngineCvar007")) p = settings();
    else if (!strcmp(name, "VScriptManager009")) p = scripts(real(name, nullptr));
    else if (!strcmp(name, "StaticClassSystem001")) p = classes();
    else if (!strncmp(name, "TFOGameManager", 14)) p = matchManager();
    else if (!strncmp(name, "TFO", 3) || !strcmp(name, "VStudioRender026")) p = nexonObject();           // returns 0 for every call
    else p = real(name, nullptr);
    if (!p) note("interface %s is missing", name);
    if (found) *found = p ? 0 : 1;
    return p;
}
Factory adapted(Factory game) { real = game; return factory; }
