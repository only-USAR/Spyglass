// Network tables. The original server sends the classes and fields of retail plus some of its own that the retail client does not know.
#include "bridge.h"

enum { RECORD = 0x88, TYPE = 0x10, BITS = 0x14, CHILD = 0x70, NAME = 0x48, FLAGS = 0x58, PROXY = 0x60, OFFSET = 0x78 };   // offsets in a field record
enum { WIDTH_BITS = 0x434, CELL = 0x438 };                                      // offsets in an entity: size and number of its position cells

static const char* newClasses[] = {
    "CBigBrotherPanelProp", "CControlPanelProp", "CPartsProp", "CRushPanelProp", "CSpawnItemProp", "Cmp_ability_teleport", "Cmp_ability_transfer",
    "Cmp_titanweapon_charge_cannon", "Cmp_titanweapon_minigun", "Cmp_weapon_skyfish_pistol", "Cmp_weapon_sr_valkyrie", "Cmp_weapon_test01", "Cmp_weapon_test02",
    "Cmp_weapon_test03", "Cmp_weapon_test04", "Cmp_weapon_test05", "Cmp_weapon_test06", "Cmp_weapon_test07", "Cmp_weapon_test08", "Cmp_weapon_test09",
    "Cmp_weapon_test10", "Cmp_weapon_twinb_shotgun",
};
static const char* newFields[] = {
    "m_bWallRun", "m_bDoubleJump", "m_leaderUserOID", "m_hasHacking", "m_curTitanPresetIdx", "m_nOID", "m_moveSpeedScaleAdd", "m_bFireZooming", "m_titanDeployed",
    "m_titanReady", "m_titanBuildStarted", "m_titanRespawnTime", "m_tierLevel", "m_skinCode", "m_liveryColor0", "m_liveryColor1", "m_liveryColor2",
    "m_moduleSlot_0", "m_moduleSlot_1", "m_moduleSlot_2", "m_moduleSlot_3",
};
// Three player fields exist only in retail: they replace unused ones and get their values from us.
static void rank(const void*, u8* player, const u8*, int* out, int, int) { *out = person(player).rank; }
static void burnCard(const void*, u8* player, const u8*, int* out, int, int) { *out = person(player).burnCard; }
static void nextTitan(const void*, u8* player, const u8*, float* out, int, int) { *out = person(player).nextTitan; }
static const struct { const char *own, *game; int type, bits, flags; void* proxy; } renamed[] = {
    { "m_level", "m_rank", 0, 32, 0, rank }, { "m_curPilotWeaponPresetIdx", "m_activeBurnCardIndex", 0, 8, 0, burnCard },
    { "m_prevTitanPresetIdx", "m_nextTitanRespawnAvailable", 1, 0, 4, nextTitan },
};

template <int N> static bool in(const char* s, const char* (&list)[N]) { for (auto t : list) if (!strcmp(s, t)) return true; return false; }

// The world of Titanfall Online is twice as wide: its cells start 16384 units earlier.
typedef void (*Proxy)(const void* field, u8* entity, const u8* data, int* out, int element, int id);
static Proxy cellProxy[3];
static void cell(const void* field, u8* entity, const u8* data, int* out, int element, int id) {
    cellProxy[(data - entity - CELL) / 4](field, entity, data, out, element, id);
    *out -= 16384 >> at<int>(entity, WIDTH_BITS);
}

// Projectiles name their weapon by its index in the list of weapon classes. New classes shift it: the client needs the retail index.
static Proxy classProxy;
static void weaponClass(const void* field, u8* entity, const u8* data, int* out, int element, int id) {
    classProxy(field, entity, data, out, element, id);
    static u8* client = (u8*)GetModuleHandleA("client.dll"); if (!client) return;
    const char* name = ((const char* (*)(int))(server + 0x8ECC30))(*out);
    ((bool (*)(const char*, int*))(client + 0x49D120))(name, out);
}

static void table(u8* t) {
    static u8* seen[1024]; static int count;
    for (int i = 0; i < count; i++) if (seen[i] == t) return;
    seen[count++] = t;
    if (!strcmp(at<const char*>(t, 0x10), "weapons") && at<int>(t, 8) == 2) {   // three main weapons, see weapons.cpp
        u8* f = (u8*)calloc(3, RECORD); memcpy(f, at<u8*>(t, 0), 2 * RECORD); memcpy(f + 2 * RECORD, f + RECORD, RECORD);
        at<const char*>(f + 2 * RECORD, NAME) = "002"; at<int>(f + 2 * RECORD, OFFSET) = 8;
        at<u8*>(t, 0) = f; at<int>(t, 8) = 3;
    }
    bool inventory = !strcmp(at<const char*>(t, 0x10), "DT_WeaponInventory");   // starts 16 bytes earlier since the list was moved
    u8* f = at<u8*>(t, 0); int& n = at<int>(t, 8);
    for (int i = 0; i < n; i++) {
        u8* p = f + i * RECORD; const char* name = at<const char*>(p, NAME);
        if (in(name, newFields)) { memmove(p, p + RECORD, (--n - i) * RECORD); i--; continue; }
        for (auto& r : renamed) if (!strcmp(name, r.own)) {
            at<const char*>(p, NAME) = r.game; at<int>(p, TYPE) = r.type; at<int>(p, BITS) = r.bits; at<int>(p, FLAGS) = r.flags; at<void*>(p, PROXY) = r.proxy;
        }
        if (inventory) at<int>(p, OFFSET) = !strcmp(name, "weapons") ? 0 : at<int>(p, OFFSET) + 0x10;
        if (at<u8*>(p, CHILD) && !strcmp(at<const char*>(at<u8*>(p, CHILD), 0x10), "DT_WeaponInventory")) at<int>(p, OFFSET) -= 0x10;
        int axis = !strcmp(name, "m_cellX") ? 0 : !strcmp(name, "m_cellY") ? 1 : !strcmp(name, "m_cellZ") ? 2 : -1;
        if (axis >= 0 && !(at<int>(p, FLAGS) & 0x40)) { cellProxy[axis] = at<Proxy>(p, PROXY); at<Proxy>(p, PROXY) = cell; }
        if (!strcmp(name, "m_weaponClassIndex")) classProxy = at<Proxy>(p, PROXY), at<Proxy>(p, PROXY) = weaponClass;
        if (at<u8*>(p, CHILD)) table(at<u8*>(p, CHILD));
    }
}

// Entities of a class the retail client does not know are sent as their parent class.
static void answerParents(u8* first) {
    auto known = [&](u8* table) -> u8* { for (u8* c = first; c; c = at<u8*>(c, 0x10)) if (at<u8*>(c, 8) == table) return c; return nullptr; };
    auto text = IMAGE_FIRST_SECTION((IMAGE_NT_HEADERS64*)(server + ((IMAGE_DOS_HEADER*)server)->e_lfanew));
    for (u8 *p = server + text->VirtualAddress, *end = p + text->Misc.VirtualSize - 8; p < end; p++) {
        if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 5 || p[7] != 0xC3) continue;                    // lea rax, class; ret
        u8* c = p + 7 + at<int>(p, 3); bool ours = false;
        for (u8* k = first; k && !ours; k = at<u8*>(k, 0x10)) ours = k == c;
        if (!ours || !in(at<const char*>(c, 0), newClasses)) continue;
        while (c && in(at<const char*>(c, 0), newClasses)) c = known(at<u8*>(at<u8*>(at<u8*>(c, 8), 0), CHILD));
        if (int to = (int)(c - p - 7); c) write(p + 3, &to, 4);
    }
}

void* networkClasses(void* first) {
    static bool done;
    if (done) return first;
    done = true;
    answerParents((u8*)first);
    for (void **at_ = &first, *c; (c = *at_); ) {
        if (in(at<const char*>(c, 0), newClasses)) { *at_ = at<void*>(c, 0x10); continue; }
        table(at<u8*>(c, 8));
        at_ = &at<void*>(c, 0x10);
    }
    return first;
}

// Messages are sent by number. Titanfall Online has seven more: they are matched by name, unknown ones are dropped.
static const char* messages[] = {
    "Geiger", "Train", "HudText", "SayText", "TextMsg", "HudMsg", "ResetHUD", "GameTitle", "ItemPickup", "ShowMenu", "Shake", "Tilt", "Fade",
    "VGUIMenu", "Rumble", "Battery", "Damage", "VoiceMask", "RequestState", "CloseCaption", "CloseCaptionDirect", "SquadMemberDied", "CreditsMsg",
    "LogoTimeMsg", "AchievementEvent", "UpdateJalopyRadar", "CurrentTimescale", "DesiredTimescale", "CreditsPortalMsg", "InventoryFlash",
    "IndicatorFlash", "ControlHelperAnimate", "TakePhoto", "Flash", "HudPingIndicator", "OpenRadialMenu", "AddLocator", "MPMapCompleted",
    "MPMapIncomplete", "MPMapCompletedData", "MPTauntEarned", "MPTauntUnlocked", "MPTauntLocked", "MPAllTauntsLocked", "PortalFX_Surface",
    "PaintWorld", "PaintEntity", "ChangePaintColor", "PaintBombExplode", "RemoveAllPaint", "PaintAllSurfaces", "RemovePaint", "StartSurvey",
    "ApplyHitBoxDamageEffect", "SetMixLayerTriggerFactor", "TransitionFade", "HudElemSetVisibility", "HudElemLabelSetText", "HudElemImageSet",
    "HudElemSetColor", "HudElemSetColorBG", "RemoteFunctionCall", "RemoteFunctionCallsChecksum", "PlayerNotifyDidDamage", "EnemySpotted",
    "MinimapPing", "RemoteBulletFired", "RemoteWeaponReload",
};
static bool nowhere;
void* beginMessage(void*, void* to, int, const char* name, bool sure) {
    void* host = get("engine.dll", "VEngineServer022");
    for (int i = 0; i < 68; i++) if (!strcmp(name, messages[i])) return call(host, 36, to, i, name, sure);
    static u8 bytes[4096], writer[0x40];
    at<u8*>(writer, 0) = bytes; at<int>(writer, 8) = sizeof bytes; at<int>(writer, 12) = sizeof bytes * 8; at<u64>(writer, 16) = 0;
    nowhere = true;
    return writer;
}
void endMessage(void*) {
    if (nowhere) nowhere = false;
    else call(get("engine.dll", "VEngineServer022"), 37);
}

void network() {
    static const u8 bits = 14;
    write(server + 0x97154D, &bits, 1);                                         // positions in messages: half the range, one bit less
}
