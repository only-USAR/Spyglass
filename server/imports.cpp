// Replacements for what the original server imports: allocator of the game, empty log, no online reporting
#include "bridge.h"
#include "exports.h"

struct Allocator { virtual void* a(); virtual void* alloc(size_t); virtual void* b(); virtual void* realloc(void*, size_t); virtual void c(); virtual void free(void*); virtual void d(); virtual void e(); virtual size_t size(void*); };

static Allocator* memory() {
    static Allocator* a;
    if (!a) {
        HMODULE t = GetModuleHandleA("tier0.dll");
        auto p = (Allocator**)GetProcAddress(t, "g_pMemAllocSingleton");
        if (!*p) *p = ((Allocator* (*)())GetProcAddress(t, "CreateGlobalMemAlloc"))();
        a = *p;
    }
    return a;
}

extern "C" void* heapAlloc(HANDLE, DWORD flags, size_t n) {
    void* p = memory()->alloc(n);
    return p && flags & HEAP_ZERO_MEMORY ? memset(p, 0, n) : p;
}
extern "C" BOOL heapFree(HANDLE, DWORD, void* p) { memory()->free(p); return TRUE; }
extern "C" void* heapReAlloc(HANDLE, DWORD flags, void* p, size_t n) {
    if (flags & HEAP_REALLOC_IN_PLACE_ONLY) return nullptr;
    size_t old = memory()->size(p);
    void* q = memory()->realloc(p, n);
    if (q && flags & HEAP_ZERO_MEMORY && n > old) memset((char*)q + old, 0, n - old);
    return q;
}
extern "C" size_t heapSize(HANDLE, DWORD, const void* p) { return memory()->size((void*)p); }

extern "C" void* self(void* p) { return p; }
extern "C" u64 zero() { return 0; }

// File log and environment of Titanfall Online: every method returns an empty string.
static void* silent() { static u64 empty[4]; return empty; }
extern "C" void* nexonObject() {
    static void* table[64]; static void** object = table;
    if (!table[0]) for (void*& f : table) f = (void*)silent;
    return &object;
}
