// Spyglass.exe: the first start builds the folder of the mod from our files and the player's copy of Titanfall Online, every start runs Titanfall with it.
// It downloads nothing but the files in data/online.txt, and only if the player agrees. Neither installation is changed.
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <bcrypt.h>
#include <shobjidl.h>
#include <winhttp.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "window.h"
namespace fs = std::filesystem;
typedef std::string Text;                                                       // raw bytes
typedef long long i64;

[[noreturn]] static void fail(const std::wstring& why) { MessageBoxW(nullptr, why.c_str(), L"Spyglass", MB_ICONERROR); ExitProcess(1); }
static Text load(const fs::path& p) {
    std::ifstream f(p, std::ios::binary); if (!f) fail(L"Cannot read " + p.wstring());
    std::stringstream s; s << f.rdbuf(); return s.str();
}
static void save(const fs::path& p, const Text& t) {
    fs::create_directories(p.parent_path()); std::ofstream f(p, std::ios::binary); f.write(t.data(), t.size());
    if (!f) fail(L"Cannot write " + p.wstring());
}
static Text lower(Text t) { for (char& c : t) c = c == '\\' ? '/' : (char)tolower((unsigned char)c); return t; }
template <class T> T& at(Text& t, size_t offset) { return *(T*)(&t[0] + offset); }

static Text checksum(const wchar_t* kind, const Text& data) {                   // as hexadecimal text
    BCRYPT_ALG_HANDLE a; BCRYPT_HASH_HANDLE h; UCHAR sum[32]; ULONG size, done; Text hex; char two[3];
    BCryptOpenAlgorithmProvider(&a, kind, nullptr, 0); BCryptGetProperty(a, BCRYPT_HASH_LENGTH, (PUCHAR)&size, sizeof size, &done, 0);
    BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0); BCryptHashData(h, (PUCHAR)data.data(), (ULONG)data.size(), 0); BCryptFinishHash(h, sum, size, 0);
    BCryptDestroyHash(h); BCryptCloseAlgorithmProvider(a, 0);
    for (ULONG i = 0; i < size; i++) sprintf(two, "%02x", sum[i]), hex += two;
    return hex;
}

// Packages of Titanfall Online: a list of files, then the files, both encrypted with a key made from the name
static Text key(const char* salt, const Text& name) { return checksum(BCRYPT_MD5_ALGORITHM, salt + lower(name)).substr(0, 16); }
static void decrypt(Text key, char* data, size_t n) {
    static BCRYPT_ALG_HANDLE aes; if (!aes) BCryptOpenAlgorithmProvider(&aes, BCRYPT_AES_ALGORITHM, nullptr, 0);      // CBC is the default
    BCRYPT_KEY_HANDLE k; unsigned char start[16] = {}; ULONG done;
    BCryptGenerateSymmetricKey(aes, &k, nullptr, 0, (PUCHAR)&key[0], 16, 0);
    BCryptDecrypt(k, (PUCHAR)data, (ULONG)n, nullptr, start, 16, (PUCHAR)data, (ULONG)n, &done, 0); BCryptDestroyKey(k);
}
struct File { fs::path package; i64 at, stored, size; bool locked; };
static std::map<Text, File> list(const fs::path& data) {
    std::map<Text, File> files;
    for (auto& p : fs::directory_iterator(data)) {
        if (p.path().extension() != L".pkg") continue;
        std::ifstream f(p.path(), std::ios::binary); Text head(16, 0), k = key("lkgui781kl789sd!@#%89&^sd", p.path().filename().string());
        f.seekg(0x21); f.read(&head[0], 16); decrypt(k, &head[0], 16);
        i64 n = at<i64>(head, 4); if (!f || at<int>(head, 0) || n < 1 || n > 1 << 20) continue;
        Text all(n * 0x120, 0); f.read(&all[0], all.size());
        for (i64 i = 0; i < n; i++) {
            char* e = &all[i * 0x120]; decrypt(k, e, 0x120); i64* place = (i64*)(e + 0x105);
            files[lower(e)] = { p.path(), 0x31 + n * 0x120 + place[0], place[1], place[2], e[0x11E] == 1 };
        }
    }
    return files;
}
static Text unpack(const Text& name, const File& file) {
    std::ifstream f(file.package, std::ios::binary); Text t(file.stored, 0); f.seekg(file.at); f.read(&t[0], t.size());
    if (file.locked) for (size_t i = 0; i < t.size(); i += 65536) decrypt(key("^9gErg2Sx7bnk7@#sdfjnh@", name.substr(name.rfind('/') + 1)), &t[i], min(65536, t.size() - i));
    t.resize(file.size); return t;
}
static bool like(const char* p, const char* s) {                                // * = any name
    if (*p != '*') return *p == *s && (!*p || like(p + 1, s + 1));
    for (;; s++) { if (like(p + 1, s)) return true; if (!*s || *s == '/') return false; }
}

// Changes to the original server scripts, see patches.txt
typedef std::vector<Text> Lines;
static Lines lines(const Text& t) { Lines l; std::istringstream s(t); for (Text x; std::getline(s, x);) { while (!x.empty() && x.back() == '\r') x.pop_back(); l.push_back(x); } return l; }
static Text bare(const Text& t) { size_t a = t.find_first_not_of(" \t"), b = t.find_last_not_of(" \t"); return a == Text::npos ? "" : t.substr(a, b - a + 1); }
static std::vector<std::pair<Text, Text>> words;
static std::map<Text, std::vector<std::pair<Lines, Lines>>> changes;
static void readChanges(const fs::path& p) {
    Text file; char last = 0;
    for (Text& l : lines(load(p))) {
        char c = l.empty() ? 0 : l[0]; Text rest = l.size() > 2 ? l.substr(2) : "";
        if (c == '~') { size_t i = rest.find(" -> "); words.push_back({ rest.substr(0, i), rest.substr(i + 4) }); }
        if (c == '@') file = bare(rest);
        if (c == '-') { if (last != '-') changes[file].push_back({}); changes[file].back().first.push_back(bare(rest)); }
        if (c == '+') changes[file].back().second.push_back(rest);
        last = c;
    }
}
static Text changed(const Text& name, Text t) {
    for (auto& w : words) for (size_t i = 0; (i = t.find(w.first, i)) != Text::npos; i += w.second.size()) t.replace(i, w.first.size(), w.second);
    Lines l = lines(t);
    for (auto& [before, after] : changes[name]) {
        bool found = false;
        for (int i = (int)(l.size() - before.size()); i >= 0; i--) {
            size_t k = 0; while (k < before.size() && bare(l[i + k]) == before[k]) k++;
            if (k < before.size()) continue;
            Text margin = l[i].substr(0, l[i].find_first_not_of(" \t")); Lines put; for (const Text& x : after) put.push_back(margin + x);
            l.erase(l.begin() + i, l.begin() + i + k); l.insert(l.begin() + i, put.begin(), put.end()); found = true;
        }
        if (!found) fail(L"This is another version of Titanfall Online: " + fs::path(name).wstring() + L" is different.");
    }
    changes.erase(name); t.clear(); for (Text& x : l) t += x + "\n";
    return t;
}

// Copies a library of Titanfall Online and redirects its imports to server.dll
static void adopt(const fs::path& from, const fs::path& to, std::initializer_list<const char*> foreign) {
    Text t = load(from); auto nt = (IMAGE_NT_HEADERS64*)&at<char>(t, at<IMAGE_DOS_HEADER>(t, 0).e_lfanew); auto s = IMAGE_FIRST_SECTION(nt);
    auto place = [&](DWORD rva) { auto x = s; while (rva >= x->VirtualAddress + x->SizeOfRawData) x++; return &t[0] + rva - x->VirtualAddress + x->PointerToRawData; };
    auto d = (IMAGE_IMPORT_DESCRIPTOR*)place(nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress); DWORD ours = 0;
    for (auto i = d; i->Name; i++) if (!_stricmp(place(i->Name), "libtcmalloc_minimal.dll")) strncpy(place(ours = i->Name), "server.dll", 22);
    for (auto i = d; i->Name; i++) for (const char* n : foreign) if (!_stricmp(place(i->Name), n)) i->Name = ours;
    save(to, t);
}

static void build(const fs::path& home, const fs::path& game, const fs::path& online) {
    if (fs::file_size(online / L"Bin/server_local.dll") != 19505480) fail(L"This version of Titanfall Online is not known.");
    fs::path data = home / L"data", bin = game / L"bin/x64_retail";
    for (const wchar_t* old : { L"scripts", L"cfg", L"maps", L"playlists.txt" }) fs::remove_all(game / old);
    fs::create_directories(bin); fs::copy(home / L"server.dll", bin / L"server.dll", fs::copy_options::overwrite_existing);
    adopt(online / L"Bin/server_local.dll", bin / L"server_local.dll", { "tier0.dll", "kernel32.dll", "gbclient.dll" });
    adopt(online / L"Bin/engine.dll", bin / L"engine_local.dll", { "tier0.dll", "bugtrap-x64.dll", "nmcogame64.dll" });

    readChanges(data / L"patches.txt"); auto files = list(online / L"Data"); std::set<fs::path> used = { L"Bin/server_local.dll", L"Bin/engine.dll" };
    for (Text& pattern : lines(load(data / L"import.txt"))) {
        if (pattern.empty() || pattern[0] == '#') continue;
        bool script = pattern.find("vscripts/") != Text::npos, any = false;
        for (auto& [name, file] : files) if (like(("r1/" + pattern).c_str(), name.c_str())) {
            Text t = unpack(name, file); if (script) t = changed(name.substr(strlen("r1/scripts/vscripts/")), t);
            save(game / name.substr(3), t); any = true; used.insert(L"Data" / file.package.filename());
        }
        if (!any) fail(L"This copy of Titanfall Online is incomplete: " + fs::path(pattern).wstring());
    }
    if (!changes.empty()) fail(L"This copy of Titanfall Online is incomplete: " + fs::path(changes.begin()->first).wstring());
    for (const wchar_t* own : { L"scripts", L"cfg", L"maps", L"GameInfo_spyglass.txt", L"playlist_changes.txt" }) fs::copy(data / own, game / own, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
    fs::path kept = game / L"online"; if (online == kept) return;               // the next update needs these files again
    for (auto& f : used) save(kept / f, load(online / f));
}

static fs::path choose(const wchar_t* title, const wchar_t* sign) {             // folder with this file in it
    for (;;) {
        IFileOpenDialog* d; IShellItem* item; PWSTR p; CoInitialize(nullptr);
        if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) fail(L"No folder can be chosen.");
        d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(title);
        if (FAILED(d->Show(nullptr)) || FAILED(d->GetResult(&item))) ExitProcess(0);
        item->GetDisplayName(SIGDN_FILESYSPATH, &p); if (fs::exists(fs::path(p) / sign)) return p;
        MessageBoxW(nullptr, (std::wstring(L"There is no ") + sign + L" in this folder.").c_str(), L"Spyglass", MB_ICONWARNING);
    }
}
// Titanfall: the folder around us, the installed copy, or chosen by the player
static fs::path findGame(const fs::path& home) {
    const wchar_t* sign = L"Titanfall.exe"; wchar_t p[MAX_PATH]; DWORD n = sizeof p;
    for (fs::path up = home; up != up.parent_path(); up = up.parent_path()) if (fs::exists(up / sign)) return up;
    if (!RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Respawn\\Titanfall", L"Install Dir", RRF_RT_REG_SZ, nullptr, p, &n) && fs::exists(fs::path(p) / sign)) return p;
    return choose(L"Where is Titanfall? Choose the folder with Titanfall.exe", sign);
}
static Text fetch(const std::wstring& address) {                                // empty = failed
    wchar_t host[128], path[512]; URL_COMPONENTS u = { sizeof u }; u.lpszHostName = host; u.dwHostNameLength = 128; u.lpszUrlPath = path; u.dwUrlPathLength = 512;
    Text all; if (!WinHttpCrackUrl(address.c_str(), 0, 0, &u)) return all;
    HINTERNET net = WinHttpOpen(L"Mozilla/5.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0), server = WinHttpConnect(net, host, u.nPort, 0);
    HINTERNET file = WinHttpOpenRequest(server, L"GET", path, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE); WinHttpSetTimeouts(file, 30000, 30000, 30000, 300000);
    if (WinHttpSendRequest(file, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(file, nullptr)) {
        static char part[1 << 16]; DWORD n; MSG m;
        while (WinHttpReadData(file, part, sizeof part, &n) && n) { all.append(part, n); while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); }
    }
    for (HINTERNET h : { file, server, net }) WinHttpCloseHandle(h);
    return all;
}
static bool download(const fs::path& list, const fs::path& to) {                // only files with the right checksum; if a source fails, the next one is used
    std::vector<std::wstring> sources; size_t source = 0; int n = 0;
    for (Text& l : lines(load(list))) {
        std::istringstream s(l); Text name, sum; s >> name >> sum; if (name.empty() || name[0] == '#') continue;
        if (sum.empty()) { sources.push_back(fs::path(name).wstring()); continue; }
        auto right = [&](const Text& t) { return checksum(BCRYPT_SHA256_ALGORITHM, t) == sum; };
        n++; if (fs::exists(to / name) && right(load(to / name))) continue;
        tell((L"Downloading files of Titanfall Online: " + std::to_wstring(n) + L" of 10").c_str()); Text t; bool ok = false;
        for (size_t i = 0; i < sources.size() && !ok; i++) if (!(ok = right(t = fetch(sources[source] + fs::path(name).wstring())))) source = (source + 1) % sources.size();
        if (!ok) return false;
        save(to / name, t);
    }
    return true;
}
// Titanfall Online: the files kept from last time, near Spyglass, near Titanfall, at the top of a drive, downloaded, or chosen by the player
static fs::path findOnline(const fs::path& home, const fs::path& titanfall, const fs::path& game) {
    const wchar_t* sign = L"Bin\\server_local.dll"; std::vector<fs::path> near_ = { home, titanfall, titanfall.parent_path() };
    fs::path kept = game / L"online", part = game / L"download"; if (fs::exists(kept / sign)) return kept;
    for (wchar_t drive[] = L"C:\\"; *drive <= L'Z'; ++*drive) if (GetDriveTypeW(drive) == DRIVE_FIXED) near_.push_back(drive);
    for (auto& p : near_) for (auto& f : fs::directory_iterator(p, fs::directory_options::skip_permission_denied)) if (std::error_code e; fs::exists(f.path() / sign, e)) return f.path();
    if (MessageBoxW(nullptr, L"Spyglass needs ten files of Titanfall Online (41 MB).\n\nYes: download them from the Internet Archive\nNo: choose a folder with Titanfall Online", L"Spyglass", MB_YESNO | MB_ICONQUESTION) == IDYES) {
        if (download(home / L"data/online.txt", part)) return fs::remove_all(kept), fs::rename(part, kept), kept;
        MessageBoxW(nullptr, L"The download failed. Start Spyglass again later, or choose a folder with Titanfall Online now.", L"Spyglass", MB_ICONWARNING);
    }
    return choose(L"Where is Titanfall Online? Choose the folder with Bin and Data in it", sign);
}
// Folder of the mod: next to Spyglass.exe, or C:\ProgramData\Spyglass if that is write-protected. The engine accepts only plain ASCII paths without spaces
static fs::path findPlace(const fs::path& home, const fs::path& titanfall, std::wstring& path) {
    wchar_t shared[MAX_PATH], brief[MAX_PATH]; GetEnvironmentVariableW(L"ProgramData", shared, MAX_PATH); std::error_code e;
    for (fs::path game : { home / L"game", fs::path(shared) / L"Spyglass" }) {
        fs::create_directories(game, e); HANDLE f = CreateFileW((game / L"test").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (f == INVALID_HANDLE_VALUE) continue;
        CloseHandle(f); *brief = 0; GetShortPathNameW(game.c_str(), brief, MAX_PATH);
        for (std::wstring p : { fs::relative(game, titanfall, e).wstring(), game.wstring(), std::wstring(brief) }) {
            bool plain = !p.empty() && p[0] != '.'; for (wchar_t c : p) if (c > 126 || c == ' ') plain = false;
            if (plain) return path = p, game;
        }
    }
    fail(L"Spyglass finds no folder it may write to.");
}
static void check(const fs::path& titanfall) {                                  // server.dll contains addresses in these two files: only this build fits
    for (auto& [file, built] : std::map<Text, DWORD>{ { "bin/x64_retail/engine.dll", 0x55038DAC }, { "r1/bin/x64_retail/client.dll", 0x55038DB8 } }) {
        Text t = load(titanfall / file);
        if (t.size() < 4096 || at<IMAGE_NT_HEADERS64>(t, at<IMAGE_DOS_HEADER>(t, 0).e_lfanew).FileHeader.TimeDateStamp != built)
            fail(L"Spyglass needs Titanfall 1.0.10.1. The game in " + titanfall.wstring() + L" is another version: update it, then start Spyglass again.");
    }
}

static Text version(const fs::path& home) {                                    // changes with every update of Spyglass
    Text all = load(home / L"server.dll"); for (auto& f : fs::recursive_directory_iterator(home / L"data")) if (f.is_regular_file()) all += load(f.path());
    return key("", all);
}
// settings.txt: one "name value" per line, server.dll reads the name and the difficulty
static Settings readSettings(const fs::path& p) {
    Settings s; if (!fs::exists(p)) return s;
    for (Text& l : lines(load(p))) {
        size_t i = min(l.find(' '), l.size()); Text what = l.substr(0, i), value = i < l.size() ? l.substr(i + 1) : "";
        if (what == "name") s.name = fs::u8path(value).wstring(); if (what == "intros") s.intros = value != "off"; if (what == "window") s.window = value != "off";
        for (int k = 0; k < (int)std::size(difficulties); k++) if (what == "difficulty" && value == lower(fs::path(difficulties[k]).string())) s.difficulty = k;
        for (int k = 0; k < (int)std::size(languages); k++) if (what == "language" && value == fs::path(languages[k][0]).string()) s.language = k;
    }
    return s;
}
static void writeSettings(const fs::path& p, const Settings& s) {
    save(p, "name " + fs::path(s.name).u8string() + "\ndifficulty " + lower(fs::path(difficulties[s.difficulty]).string()) + "\nlanguage " + fs::path(languages[s.language][0]).string() +
        "\nintros " + (s.intros ? "on" : "off") + "\nwindow " + (s.window ? "on" : "off") + "\n");
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR more, int) {
    wchar_t me[MAX_PATH]; GetModuleFileNameW(nullptr, me, MAX_PATH); fs::path home = fs::path(me).parent_path();
    try {
        fs::path titanfall = findGame(home); check(titanfall);
        std::wstring path; fs::path game = findPlace(home, titanfall, path), sign = game / L"built.txt";
        Settings s = readSettings(game / L"settings.txt"); if ((s.window || GetAsyncKeyState(VK_SHIFT) < 0) && !ask(s)) return 0;
        writeSettings(game / L"settings.txt", s);
        if (!fs::exists(sign) || load(sign) != version(home)) {
            tell(L"Spyglass is being prepared. This happens once.");
            fs::path online = findOnline(home, titanfall, game);
            tell(L"Spyglass is being prepared. This happens once."); build(home, game, online); save(sign, version(home));
        }
        std::wstring options = more;                                            // of the player: they come first
        if (options.find(L"-language ") == options.npos) options += std::wstring(L" -language ") + languages[s.language][0];
        if (!s.intros && options.find(L"-novid") == options.npos) options += L" -novid";
        std::wstring line = L"\"" + (titanfall / L"Titanfall.exe").wstring() + L"\" " + options + L" -game " + path + L" -gameinfo spyglass -listenServer -sharedservervpk vpk/client_mp_common.bsp +mp_gamemode at";
        STARTUPINFOW start = { sizeof start }; PROCESS_INFORMATION p;
        if (!CreateProcessW(nullptr, &line[0], nullptr, nullptr, FALSE, 0, nullptr, titanfall.c_str(), &start, &p)) fail(L"Titanfall does not start.");
        tell(L"Titanfall is starting"); for (int i = 0; i < 300 && !FindWindowW(L"Respawn001", nullptr); i++) Sleep(100), tell(L"Titanfall is starting");
        tell(nullptr);
    } catch (const std::exception& e) { fail(L"Something went wrong: " + fs::path(e.what()).wstring()); }
    return 0;
}
