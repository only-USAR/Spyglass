// Player profile. Online it was stored on a server, here in <mod>\profile.txt, one "name value" per line. Values that are 0 or empty are left out,
// names that the definition (cfg/server/*.pdef) does not contain are ignored.
#include "bridge.h"
#include <map>
#include <string>
#include <vector>

enum { BOOL_, INT_, FLOAT_, STRING_ };                                          // types of data, every other type is an enum
struct Field { std::string type, name, count; };
static std::map<std::string, std::vector<std::string>> lists;
static std::map<std::string, std::vector<Field>> parts;                         // "" = the profile itself

static void* host() { return get("engine.dll", "VEngineServer022"); }
static FILE* open(const char* file, const char* how) { char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\%s", home, file); return fopen(path, how); }

static void define() {
    FILE* f = open("cfg\\server\\persistent_player_data_version_1.pdef", "r"); char line[256], a[64], b[64]; std::string list, part;
    while (f && fgets(line, sizeof line, f)) {
        int n = sscanf(line, "%63s %63s", a, b); if (n < 1) continue;
        if (!strcmp(a, "$ENUM_START")) list = b;
        else if (!strcmp(a, "$STRUCT_START")) part = b;
        else if (*a == '$') list = part = "";
        else if (!list.empty()) lists[list].push_back(a);
        else if (n == 2) { char* c = strchr(b, '['); parts[part].push_back({ a, c ? std::string(b, c) : b, c ? std::string(c + 1, strchr(c, ']')) : "" }); }
    }
    if (f) fclose(f);
}

template <class F> static void each(const std::string& type, const std::string& before, F& f) {
    for (Field& x : parts[type]) {
        std::vector<std::string> places;
        if (x.count.empty()) places.push_back("");
        else if (isdigit((u8)x.count[0])) for (int i = 0; i < atoi(x.count.c_str()); i++) places.push_back("[" + std::to_string(i) + "]");
        else for (auto& n : lists[x.count]) places.push_back("[" + n + "]");
        for (auto& p : places) if (parts.count(x.type)) each(x.type, before + x.name + p + ".", f); else f(before + x.name + p);
    }
}

static int owner = -1;                                                          // slot of the player
void* person() {
    void* e = owner < 0 ? nullptr : at<void*>(at<u8*>(engine, 0x2E92548) + (owner + 1) * 0x38, 0x30);
    return e ? call(e, 5) : nullptr;
}
void saveProfile(int slot) {
    if (owner < 0 || slot >= 0 && slot != owner || !call<bool>(host(), 200, slot = owner)) return;
    if (parts.empty()) define();
    std::string text;
    auto add = [&](const std::string& name) {
        i64 id; char v[80] = ""; if (!call<bool>(host(), 201, slot, name.c_str(), &id)) return;
        int kind = call<int>(host(), 202, slot, id), n = 0; float real; const char* s;
        if (kind == BOOL_ || kind == INT_) { n = kind ? call<int>(host(), 204, slot, id) : call<bool>(host(), 203, slot, id); if (n) sprintf(v, "%d", n); }
        else if (kind == FLOAT_) { real = call<float>(host(), 205, slot, id); if (real) sprintf(v, "%g", real); }
        else if ((s = call<const char*>(host(), kind == STRING_ ? 206 : 207, slot, id))) snprintf(v, sizeof v, "%s", s);
        if (*v) text += name + " " + v + "\n";
    };
    each("", "", add);
    if (FILE* f = open("profile.new", "wb")) {                                  // written to a second file first: never incomplete
        fwrite(text.data(), 1, text.size(), f); fclose(f);
        char from[MAX_PATH], to[MAX_PATH]; snprintf(from, sizeof from, "%s\\profile.new", home); snprintf(to, sizeof to, "%s\\profile.txt", home);
        MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING);
    }
}

// Writes one line of the file into the data of a player
static void put(u8* block, const char* name, const char* v) {
    u8* names = engine + 0x310D2B0; i64 id, found;
    if (!((bool (*)(void*, const char*, i64*))(engine + 0x216740))(names, name, &id)) return;
    u8 *type = at<u8*>(engine, 0x3116FE0 + id * 0x20), *to = block + at<i64>(engine, 0x3116FE8 + id * 0x20);
    switch (at<int>(type, 8)) {
    case BOOL_: *to = atoi(v) != 0; break;
    case INT_: *(int*)to = atoi(v); break;
    case FLOAT_: *(float*)to = (float)atof(v); break;
    case STRING_: snprintf((char*)to, at<i64>(type, 0x28), "%s", v); break;
    default: ((bool (*)(void*, i64, u8*, i64, const char*, i64*))(engine + 0x216290))(names, at<i64>(type, 0x28), block, to - block, v, &found);
    }
}

// The engine asks for the data of everyone who joins. Bots have none. The player gets the saved profile, or an empty one that the scripts fill.
static bool fetch(u8* client) {
    u8* block = client + 0x2B896; memset(block, 0, 0x8800); at<int>(client, 0x2B83C) = 4;
    bool person = !call<bool>(client + 8, 33);
    if (!person) return true;
    owner = (int)((client - engine - 0x2966340) / 0x45B00);
    char line[256]; FILE* f = open("profile.txt", "rb");
    while (f && fgets(line, sizeof line, f)) if (char* v = strchr(line, ' ')) *v++ = 0, v[strcspn(v, "\r\n")] = 0, put(block, line, v);
    if (f) fclose(f);
    put(block, "xp", "900000"); put(block, "gen", "9");                         // level 50, generation 10: everything is unlocked from the first menu on
    return true;
}
void profiles() { jump(engine + 0x2116F0, (void*)fetch); }
