// Shared by all files of server.dll, the bridge between the retail game (2015) and the original server (2017)
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <initializer_list>
#include <string>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int64_t i64;
typedef void* (*Factory)(const char*, int*);

extern u8 *engine, *server;                 // base addresses of engine.dll and of the original server
extern char home[MAX_PATH];                 // folder of the mod

void note(const char* fmt, ...);            // writes a line to spyglass.log
void write(void* to, const void* bytes, size_t n);              // writes to read-only memory
void jump(void* from, void* to);                                // overwrites the start of a function with a 14-byte jump
void* hook(void* from, void* to, int whole);                    // whole = length of the replaced instructions; returns the original function
u8* load(const char* file);                                     // loads a library from our folder
std::string chosen(const char* name);       // a setting of the start window, settings.txt
void* get(const char* dll, const char* name);                   // interface of a loaded module

template <class R = void*, class... A> R call(void* object, int slot, A... a) {
    return (*(R(***)(void*, A...))object)[slot](object, a...);
}
template <class T> T& at(void* p, i64 offset) { return *(T*)((u8*)p + offset); }

// Allocator shared by all modules
extern "C" void* heapAlloc(HANDLE, DWORD, size_t);
extern "C" BOOL heapFree(HANDLE, DWORD, void*);
extern "C" u64 zero();
extern "C" void* nexonObject();

// Object for the original server: entry n of its table calls entry place(n) of the game's object, -1 = return 0
void** adapt(void* game, int count, int (*place)(int));

void change(const char* name, const char* value);  // server.cpp
void* settings();                           // cvar.cpp: ICvar
void* scripts(void* manager);               // script.cpp: IScriptManager
void ownScripts();
Factory adapted(Factory game);              // iface.cpp: argument of DLLInit
void offline();                             // offline.cpp: changes to the running game
void offlineClient();
void bots();                                                                    // bots.cpp
void playlists();                                                               // playlists.cpp
void profiles();                                                                // profile.cpp
void* person();                             // the player, nullptr = not here
void saveProfile(int slot = -1);

struct Person { int rank, burnCard; float nextTitan; };                         // fields that only retail players have
Person& person(void* player);                                                   // natives.cpp
void nobody();
void levels();
int xpOf(int level);
enum { XP = 0x18B4, LEVEL = 0x18B8, GENERATION = 0x18BC };                      // offsets in a player
void weapons();                                                                 // weapons.cpp
u8* entity(u32 handle);
void looksOfTeams();                                                            // looks.cpp
void readLooks(const char* file, int size);
void network();                                                                 // net.cpp
void* beginMessage(void*, void* to, int, const char* name, bool sure);
void endMessage(void*);
