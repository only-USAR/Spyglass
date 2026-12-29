// The start window
#pragma once
#include <string>

struct Settings { std::wstring name; int difficulty = 1, language = 0; bool intros = true, window = true; };
inline const wchar_t* const difficulties[] = { L"Easy", L"Normal", L"Hard" };
inline const wchar_t* const languages[][2] = {                                  // start option of the game, text
    { L"english", L"English" }, { L"french", L"French" }, { L"german", L"German" }, { L"italian", L"Italian" }, { L"japanese", L"Japanese" }, { L"korean", L"Korean" },
    { L"polish", L"Polish" }, { L"portuguese", L"Portuguese" }, { L"russian", L"Russian" }, { L"spanish", L"Spanish" }, { L"tchinese", L"Traditional Chinese" } };

bool ask(Settings& s);                                                          // false = the player closed the window
void tell(const wchar_t* text);                                                 // shows what happens now, nullptr = closes the window
