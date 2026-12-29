// Models of pilots and Titans. A retail class names body and arms per team, the original server knows only one set:
// it gets the IMC one (iface.cpp), Militia players are changed here.
#include "bridge.h"
#include <string>

enum { TEAM = 0x484, MILITIA = 3, BODY = 0x1B0, SKIN = 0x1D0 };                 // offsets in a player and in a class

static struct Look { std::string imc, militia; int skin; } looks[64];
static int count;

static std::string value(const char* text, const char* key) {
    const char* p = strstr(text, key); if (!p || !(p = strchr(p, '"'))) return "";
    return std::string(p + 1, strcspn(p + 1, "\""));
}
void readLooks(const char* file, int size) {                                    // class file
    std::string all(file, size); auto text = all.c_str();
    for (auto part : { "bodymodel", "armsmodel" }) {
        std::string imc = value(text, (std::string(part) + "_imc").c_str()), militia = value(text, (std::string(part) + "_militia").c_str());
        size_t skin = militia.find(':'); Look l = { imc.substr(0, imc.find(':')), militia.substr(0, skin), skin == std::string::npos ? 0 : atoi(&militia[skin + 1]) };
        bool known = militia.empty() || count == 64;
        for (int i = 0; i < count; i++) known |= looks[i].imc == l.imc;
        if (!known) looks[count++] = l;
    }
}

static const char* text(u8* s) { return at<u64>(s, 0x18) > 15 ? at<char*>(s, 0) : (char*)s; }
static const Look* own(u8* player, u8* cls) {
    if (at<int>(player, TEAM) == MILITIA) for (int i = 0; i < count; i++) if (looks[i].imc == text(cls + BODY)) return looks + i;
    return nullptr;
}
static const char* body(u8* player, u8* cls) { auto l = own(player, cls); return l ? l->militia.c_str() : text(cls + BODY); }
static int skin(u8* player, u8* cls) { auto l = own(player, cls); return l ? l->skin : at<int>(cls, SKIN); }

static void (*loadModels)();
static void loadAllModels() {
    loadModels();
    for (int i = 0; i < count; i++) ((void (*)(const char*))(server + 0x695FA0))(looks[i].militia.c_str());
}

void looksOfTeams() {
    jump(server + 0x7F1F10, (void*)body); jump(server + 0x7F20F0, (void*)skin);
    loadModels = (void (*)())hook(server + 0x702620, (void*)loadAllModels, 15);
    static const u8 find = 0xB0, value = 0x28;                                  // breakable glass and its cracked material:
    write(server + 0x6C5B2D, &find, 1); write(server + 0x6C5B4E, &value, 1);    // both functions are one table entry earlier in retail
}
