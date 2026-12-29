// Main weapons. Retail pilots carry three (0 and 1 in order of pickup, 2 = anti-Titan), characters of Titanfall Online only two.
// The list is moved to the memory of an unused fog list, and the loops of the original server count to three.
#include "bridge.h"

enum { OLD = 0xBC8, LIST = 0xBB0, COUNT = 3, ENTITIES = 0x11B4788 };
enum { SLOT_OF = 0x9C0 / 8, SWITCH_TO = 0xA20 / 8, CAN_SWITCH_TO = 0xA28 / 8 }; // virtual functions of a character

static const u32 offsets[] = {                                                  // code that contains the offset of the list, 4 bytes
    0x34E4A9, 0x34E4BD, 0x34E4C5, 0x34EC26, 0x34EC57, 0x34EC94, 0x34ECA8, 0x34ECB1, 0x352670, 0x3528B6, 0x353819, 0x354587, 0x3545C1, 0x3545F5, 0x354609,
    0x354612, 0x354F16, 0x356352, 0x35F2A0, 0x35F5F1, 0x35F674, 0x35F937, 0x35FA37, 0x42DDA2, 0x592A18, 0x7083EE, 0x7FD074,
};
static const u32 insideInventory[] = { 0x35E155, 0x35EA96, 0x35F4BF, 0x35371E, 0x35372C, 0x353735, 0x35199E };       // the same, 1 byte, relative to the inventory
static const u32 counts[] = {
    0x34E4D3, 0x34ECBF, 0x352675, 0x3528BB, 0x353906, 0x354642, 0x354F59, 0x356371, 0x35F2AC, 0x35F63D, 0x35F6F6, 0x35F9D8, 0x35FAE8, 0x42DE08, 0x592A59,
    0x7083F8, 0x7FD079, 0x35E199, 0x35F53A, 0x3519E6,
};

u8* entity(u32 handle) {
    u8* e = server + ENTITIES + (handle & 0xFFFF) * 0x30;
    return handle != ~0u && (handle & 0xFFFF) < 0x4000 && at<u32>(e, 8) == handle >> 16 ? at<u8*>(e, 0) : nullptr;
}
static u8* following(void* who, void* weapon, int i) { return entity(at<u32>(who, LIST + (call<int>(who, SLOT_OF, weapon) + i) % COUNT * 4)); }

static void* next(void* who, void* weapon) {
    for (int i = 1; i < COUNT; i++) if (u8* w = following(who, weapon, i); w && call<bool>(who, CAN_SWITCH_TO, w, 0)) return w;
    return nullptr;
}
static bool switchToNext(void* who, void* weapon) {
    for (int i = 1; i <= COUNT; i++) if (u8* w = following(who, weapon, i); w && call<bool>(who, SWITCH_TO, w, 0)) return true;
    return false;
}
static bool ordnance(void* weapon) { return ((bool (*)(void*))(server + 0x8F73F0))(weapon); }
static u64 slotFor(u8* inventory, void* weapon) { return ordnance(weapon) ? 2 : entity(at<u32>(inventory, LIST - 0xBC0)) ? 1 : 0; }
static u64 placeFor(u8* who, void* weapon) {                                    // place for a weapon from the ground: a free one or that of the active weapon
    if (ordnance(weapon)) return LIST + 8;
    for (int i = 0; i < 2; i++) if (!entity(at<u32>(who, LIST + i * 4))) return LIST + i * 4;
    return at<u32>(who, LIST + 4) == at<u32>(who, 0xBEC) ? LIST + 4 : LIST;     // 0xBEC = last active one
}

// Anti-Titan weapons: Nexon used its item list, retail defines them in the weapon files.
static void (*readWeapon)(u8* info, void* keys, const char* name);
static void readRetailWeapon(u8* info, void* keys, const char* name) {
    readWeapon(info, keys, name);
    auto flag = [&](const char* key) { return ((float (*)(void*, const char*, float))(server + 0x967B10))(keys, key, 0) != 0; };
    info[0x4B0] = flag("sidearm"); info[0x4B1] = flag("ordnance");
}

void weapons() {
    int list = LIST; u8 inside = (u8)(LIST - 0xBC0), count = COUNT;
    for (u32 o : offsets) if (at<int>(server, o) == OLD) write(server + o, &list, 4); else note("weapon list: unknown code at %x", o);
    for (u32 o : insideInventory) write(server + o, &inside, 1);
    inside = -inside;
    for (u32 o : { 0x351B73, 0x351B78 }) write(server + o, &inside, 1);         // from the list back to the inventory
    for (u32 o : counts) if (server[o] == 2) write(server + o, &count, 1); else note("weapon count: unknown code at %x", o);
    int sidearm = LIST + 4, antiTitan = LIST + 8;
    write(server + 0x35F7EC, &sidearm, 4); write(server + 0x35F87C, &antiTitan, 4);

    static const u8 empty[] = { 0x48, 0x83, 0x8F, 0xB0, 0x0B, 0, 0, 0xFF, 0x48, 0x83, 0x8F, 0xB8, 0x0B, 0, 0, 0xFF, 0x0F, 0x1F, 0x80, 0, 0, 0, 0 };
    write(server + 0x34E1F1, empty, sizeof empty);                              // constructor: four times "nothing" instead of the fog list
    static const u8 nothing[] = { 0x0F, 0x1F, 0x44, 0, 0 };
    write(server + 0x34E888, nothing, 5);                                       // destructor: no fog list to free
    u8* page = nullptr;                                                         // within 2 GB, the range of a call
    for (u64 p = (u64)server - 0x100000; !page && p > (u64)server - 0x70000000; p -= 0x10000) page = (u8*)VirtualAlloc((void*)p, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    static const u8 all[] = { 0x48, 0x8D, 0x9E, 0xB0, 0x0B, 0, 0, 0xBF, COUNT, 0, 0, 0, 0xC3 };
    memcpy(page, all, sizeof all); jump(page + 32, (void*)slotFor); jump(page + 64, (void*)placeFor);
    auto toPage = [&](u32 from, int to, std::initializer_list<u8> before, std::initializer_list<u8> after) {
        write(server + from, before.begin(), before.size()); from += (u32)before.size();
        u8 b[5] = { 0xE8 }; at<int>(b, 1) = (int)(page + to - (server + from + 5)); write(server + from, b, 5);
        write(server + from + 5, after.begin(), after.size());
    };
    toPage(0x807EA4, 0, {}, { 0x66, 0x90 });                                    // weapon mods apply to all three
    toPage(0x3536DC, 32, { 0x49, 0x8B, 0xCC, 0x48, 0x8B, 0xD7 }, { 0x44, 0x8B, 0xF0, 0xEB, 0x0B });    // slotFor(r12, rdi) -> r14d
    toPage(0x7FAE42, 64, { 0x48, 0x8B, 0xCB, 0x48, 0x8B, 0xD7 }, { 0xEB, 0x15 });                      // placeFor(rbx, rdi) -> rax
    readWeapon = (decltype(readWeapon))hook(server + 0x9377F0, (void*)readRetailWeapon, 19);
    jump(server + 0x35F710, (void*)next); jump(server + 0x806EB0, (void*)switchToNext);
    static const u8 fires[] = { 0xB2, 1, 0x90, 0x90 };
    write(server + 0x8F8ACE, fires, 4);                                         // a full charge fires by itself: newer weapon files have a setting for that
}
