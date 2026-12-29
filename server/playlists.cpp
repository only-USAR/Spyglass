// List of modes: the game's own playlists.txt with playlist_changes.txt applied, saved in the folder of the mod
#include "bridge.h"
#include <string>
#include <vector>
typedef std::wstring Wide;

static size_t block(const Wide& t, const Wide& name, size_t& end) {             // finds "name" { ... }
    for (size_t i = 0; (i = t.find(L"\"" + name + L"\"", i)) != Wide::npos; i++) {
        size_t line = t.rfind(L'\n', i) + 1, open = t.find_first_not_of(L" \t\r\n", i + name.size() + 2);
        if (t.find_first_not_of(L" \t", line) != i || t[open] != L'{') continue;
        int depth = 0; end = open; do depth += t[end] == L'{' ? 1 : t[end] == L'}' ? -1 : 0; while (end++, depth);
        return line;
    }
    return Wide::npos;
}
static int set(Wide& t, const Wide& key, const Wide& value) {                   // replaces every occurrence, returns their number
    int n = 0; Wide k = L"\"" + key + L"\"";
    for (size_t i = 0; (i = t.find(k, i)) != Wide::npos;) {
        size_t a = t.find_first_not_of(L" \t", i += k.size()); if (a == i || t[a] != L'"') continue;
        t.replace(a + 1, t.find(L'"', a + 1) - a - 1, value); n++;
    }
    return n;
}
static void add(Wide& t, const Wide& key, const Wide& value) {                  // adds it to all blocks of variables
    for (size_t i = 0; (i = t.find(L"\"vars\"", i)) != Wide::npos;) i = t.find(L'{', i) + 1, t.insert(i, L"\r\n\t\t\t\"" + key + L"\"\t\"" + value + L"\"");
}
static std::vector<Wide> words(const char* s) {                                 // "two words" count as one
    std::vector<Wide> w; Wide x; bool in = false, any = false;
    for (;; s++) {
        if (*s == '"') in = !in, any = true;
        else if (in ? *s : (u8)*s > ' ') x += (wchar_t)*s, any = true;
        else { if (any) w.push_back(x); x.clear(); any = false; if (!*s) return w; }
    }
}

void playlists() {
    char mine[MAX_PATH], theirs[MAX_PATH], line[1024]; snprintf(mine, sizeof mine, "%s\\playlists.txt", home); snprintf(theirs, sizeof theirs, "%s\\playlist_changes.txt", home);
    if (GetFileAttributesA(mine) != INVALID_FILE_ATTRIBUTES) return;
    u8 *archive = *at<u8**>(get("filesystem_stdio.dll", "VFileSystem017"), 0x3A8), *file = at<u8*>(archive, 0x240);                // the common archive
    for (int n = at<int>(archive, 0x230); n > 1 && at<u32>(file, 0x30) != 0xAAF7F046; n--) file += 0x50;
    at<u8>(file, 0x40) |= 1; bool read = ((bool (*)())(engine + 0x160170))(); at<u8>(file, 0x40) &= ~1;                            // the file is hidden, because the online service sent the list. It is hidden again, otherwise it would replace ours
    FILE* f = fopen(theirs, "r"); if (!f || !read) return note("no playlists");
    Wide t(at<wchar_t*>(engine, 0x2ED7700));
    while (fgets(line, sizeof line, f)) {
        auto w = words(line); if (w.empty() || w[0][0] == L'#') continue;
        if (w[0] == L"*") { for (size_t i = 1; i + 1 < w.size(); i += 2) if (!set(t, w[i], w[i + 1])) add(t, w[i], w[i + 1]); continue; }
        bool same = w[1] == L"+"; size_t end, from = block(t, w[same ? 0 : 1], end); if (from == Wide::npos) { note("playlist %ls is missing", w[1].c_str()); continue; }
        Wide b = t.substr(from, end - from);
        if (!same) { b.replace(b.find(L'"'), w[1].size() + 2, L"\"" + w[0] + L"\""); for (int i = 0; set(b, L"gamemode" + std::to_wstring(i), w[0]); i++); }
        for (size_t i = 2; i + 1 < w.size(); i += 2) if (!set(b, w[i], w[i + 1])) add(b, w[i], w[i + 1]);
        if (same) t.replace(from, end - from, b); else t.insert(block(t, L"LocalizedStrings", end), b + L"\r\n");
    }
    fclose(f);
    char half[MAX_PATH]; snprintf(half, sizeof half, "%s.%lu", mine, GetCurrentProcessId());                                         // several servers may start at once: write to a file of our own first
    if ((f = fopen(half, "wb"))) fwrite(t.data(), 2, t.size(), f), fclose(f), MoveFileExA(half, mine, MOVEFILE_REPLACE_EXISTING);
}
