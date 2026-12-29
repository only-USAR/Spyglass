// Values and additional functions of the script engine
#pragma once
enum Type { tNone = 0, tFloat = 1, tVector = 3, tInt = 5, tBool = 6, tString = 0x20, tObject = 0x21, tAny = 0x22 };     // value types of the game
struct Value { u64 v; short type; u16 flags; u32 pad; };
typedef bool (*Native)(void* target, void* self, Value* args, int count, Value* result);
struct Extra { const char *cls, *name, *types; Native f; };                    // types: result, then arguments (v none, f float, x vector, i int, b bool, s string, h object, a any)
extern const Extra extras[];
void* entityOf(u64 object);                                                     // entity of a script object
