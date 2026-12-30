// Undress Jacket Fix 0.10 (was Open Coat up to 0.7): Lucia's open biker jacket stops hiding the body it does not cover.
// The jacket has no list of its own of the body zones it hides, it goes by the lists of the bomber jacket it is derived
// from. So this gives the bomber jacket's entry, in memory only, the lists of the open denim jacket. In the game's files
// only the biker jackets are derived from it. Some zones can be left visible (ShowZones), also for the cropped denim jackets.
// The cropped tanks (Thin Strap, Striped, ...) had no bust below the neckline, seen from above (CroppedTank).
// 0.10: no more searching through memory. The game keeps all clothing in one list, and this looks the three entries up in
// it, the way the game does. While that list doesn't exist (main menu), one number is read ten times a second.
// No game function is hooked or called. An entry is only changed when its contents are exactly those of the game's files.
// Only for build 1.0.2.1, with any other it does nothing.
#include "natives.h"
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

typedef uint64_t u64; typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;

static ULONGLONG g_begun;
static bool g_dev = false;                           // Dev=1
static void sayv(const char* f, va_list a) {
    static int lines = 0;
    if (++lines > 200) return;
    char b[400];
    const int n = snprintf(b, sizeof b, "[UndressJacketFix] %.1f s: ", (GetTickCount64() - g_begun) / 1000.0);
    vsnprintf(b + n, sizeof b - n, f, a);
    logLine(b);
}
static void say(const char* f, ...) { va_list a; va_start(a, f); sayv(f, a); va_end(a); }
static void more(const char* f, ...) { if (!g_dev) return; va_list a; va_start(a, f); sayv(f, a); va_end(a); }  // details

// What was not to be expected, in a file that stays: only made when there is something to write, never overwritten.
static const char* const kVersion = "0.10";
static wchar_t g_events[MAX_PATH];
static std::atomic<u64> g_model{0};                  // who is played
static std::atomic<ULONGLONG> g_switched{0};                   // when that last changed
static bool isLucia(u64 m) { return m == 0x6B13B6B43F959856ull || static_cast<u32>(m) == 0xE472B687; }
static void event(int kind, const char* f, ...) {
    static const int kKinds = 8, kPerSession = 20; static const long kMost = 200 * 1024;
    static int seen[kKinds], written = 0;
    const int n = ++seen[kind];
    bool round = false;                              // the same again: only the 10th, 100th, ... time
    for (int p = 10; p <= n && p < 1000000; p *= 10) round |= p == n;
    if ((n > 1 && !round) || written >= kPerSession) return;
    FILE* file = _wfopen(g_events, L"ab");
    if (!file) return;
    fseek(file, 0, SEEK_END);
    if (ftell(file) < kMost) {
        ++written;
        SYSTEMTIME t; GetLocalTime(&t);
        const ULONGLONG now = GetTickCount64();
        const unsigned up = static_cast<unsigned>((now - g_begun) / 1000);
        fprintf(file, "%04d-%02d-%02d %02d:%02d:%02d  v%s Dev=%d  after %u min %u s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, kVersion, g_dev, up / 60, up % 60);
        char b[500]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
        fprintf(file, "  %s\r\n", b);
        if (n > 1) fprintf(file, "  This happened %d times in this session\r\n", n);
        if (const u64 m = g_model) {
            if (isLucia(m)) fprintf(file, "  Playing Lucia"); else fprintf(file, "  Not playing Lucia (%llX)", static_cast<unsigned long long>(m));
            if (g_switched) fprintf(file, ", last switch %.0f s ago", (now - g_switched.load()) / 1000.0);
            fprintf(file, "\r\n");
        }
        fprintf(file, "\r\n");
    }
    fclose(file);
}

// ---- one way of wearing a garment, as the game's clothing files hold it (184 bytes) ------------------------------------
enum { kWay = 0xB8, kModel = 0x08, kLayer = 0x40, kZones = 0x60, kZonesN = 0x68, kLevels = 0x78, kLevelsN = 0x80 };
static const u64 kBase = 0x44E21C90;                 // the way "base"
static const u32 kBody = 0xB4D9D470;                 // the layer of the bare body
static const u32 kJacketLayer = 0x8DCE12C6, kTopLayer = 0x15793985;
struct Lists { const char* name; u32 id; u64 model; int zones, levels; u64 zonesSum, levelsSum; u32 layer; u64 way2; };  // entries of its two lists and what they add up to
static const Lists kBomber = {"bomber", 0x04B35827, 0x77770031C2662762ull, 12, 6, 0xA1D2ADD6E101E3E0ull, 0xCBC01346A1202CBCull, kJacketLayer, kBase};
static const Lists kDenim = {"denim", 0xB283ECDC, 0xFE34DCECE3898CBEull, 11, 6, 0x9F600CFE90E2A542ull, 0x8996F5AD0826D48Full, kJacketLayer, kBase};
static const Lists kTank = {"tank", 0x38F08F13, 0x61E58D8EF92D6FDCull, 1, 1, 0x2E8A0DBCFA871293ull, 0x9C7AA5DE70ACBC14ull, kTopLayer, 0xFA675A1E};  // two ways side by side, same lists
enum { kAll = 3 };
static const Lists* const kEntries[kAll] = {&kBomber, &kDenim, &kTank};
static bool isWay(const Lists& l, u64 way) { return way == kBase || way == l.way2; }
enum { kEntry = 36, kLevel = 32 };                   // a layer and its 256 zones; a layer and its items per level

static bool readMem(const void* at, void* to, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), at, to, n, &got) && got == n;
}
static u64 q(const u8* p) { u64 v; memcpy(&v, p, 8); return v; }
static u32 d(const u8* p) { u32 v; memcpy(&v, p, 4); return v; }
static u16 w(const u8* p) { u16 v; memcpy(&v, p, 2); return v; }
static u64 sum(const void* p, size_t n, u64 h) {
    for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const u8*>(p)[i]) * 0x100000001B3ull;
    return h;
}
static const u64 kSeed = 0xCBF29CE484222325ull;

// ---- the game's list of all clothing ---------------------------------------------------------------------------------------
// The game looks an item up by its number like this. The exe says where the list is; no list yet: the number of lists is 0.
static const u32 kBuild = 0x6AF783D4;
enum : u32 { kStores = 0xAB566BC, kFirstStore = 0xAB566C0 };  // how many lists there are, and where the first one is
struct Store { u32 a[3], items; const u8* first; u32 groups, used; const u8* table; u8 ready, b[7]; };
struct Group { u8 mark[16]; struct { u32 id, index, uses; } item[16]; };  // mark: the low 7 bits of the number, 0x80 = free
struct Garment { u32 id, parent, room, ways; const u8* way; u8 b[0x40]; };
static_assert(sizeof(Store) == 0x30 && sizeof(Group) == 0xD0 && sizeof(Garment) == 0x58, "as in the game");
static const u8* g_base;
template <class T> static bool readTo(T& to, const void* at) { return readMem(at, &to, sizeof to); }

static bool store(Store& s) {
    u32 n = 0; const u8* at = nullptr;
    return readTo(n, g_base + kStores) && n && readTo(at, g_base + kFirstStore) && at && readTo(s, at) && s.items && s.first && s.table && s.groups && !(s.groups & (s.groups - 1));
}
static bool garment(const Store& s, u32 id, Garment& g) {
    Group x;
    for (u32 n = 0, k = id >> 7; n < s.groups; ++n, ++k) {
        if (!readTo(x, s.table + static_cast<u64>(k & (s.groups - 1)) * sizeof x)) return false;
        bool room = false;
        for (int i = 0; i < 16; ++i) {
            room |= x.mark[i] == 0x80;
            if (x.mark[i] == (id & 0x7F) && x.item[i].id == id)
                return x.item[i].index < s.items && readTo(g, s.first + static_cast<u64>(x.item[i].index) * sizeof g) && g.id == id && g.way;
        }
        if (room) return false;                      // it would be here
    }
    return false;
}
static std::vector<u8*> waysOf(const Store& s, const Lists& l) {  // of this entry, only those with its model and name
    std::vector<u8*> r; Garment g; u8 way[kWay];
    if (garment(s, l.id, g))
        for (u32 i = 0; i < g.ways && i < 16; ++i) {
            const u8* at = g.way + i * kWay;
            if (readMem(at, way, kWay) && isWay(l, q(way)) && q(way + kModel) == l.model) r.push_back(const_cast<u8*>(at));
        }
    return r;
}

// ---- reading an entry's lists ---------------------------------------------------------------------------------------------
enum { kMaxZones = 16, kMaxLevels = 8, kMaxItems = 8 };
struct Copy { u8 zones[kMaxZones * kEntry], levels[kMaxLevels * kLevel], items[kMaxLevels][kMaxItems * kEntry]; };

// The entry is exactly the one in the game's files (its lists too); a raw copy of the file fails, its pointers lead nowhere.
static bool readLists(const u8* way, const Lists& l, Copy& c) {
    u8 s[kWay];
    memset(&c, 0, sizeof c);
    if (!readMem(way, s, kWay) || !isWay(l, q(s)) || q(s + kModel) != l.model || d(s + kLayer) != l.layer) return false;
    if (w(s + kZonesN) != l.zones || w(s + kLevelsN) != l.levels) return false;
    if (!readMem(reinterpret_cast<void*>(q(s + kZones)), c.zones, l.zones * kEntry) || sum(c.zones, l.zones * kEntry, kSeed) != l.zonesSum) return false;
    if (!readMem(reinterpret_cast<void*>(q(s + kLevels)), c.levels, l.levels * kLevel)) return false;
    u64 h = kSeed;
    for (int i = 0; i < l.levels; ++i) {
        const u8* e = c.levels + i * kLevel; const u16 n = w(e + 0x18);
        if (!n || n > kMaxItems || !readMem(reinterpret_cast<void*>(q(e + 0x10)), c.items[i], n * kEntry)) return false;
        h = sum(c.items[i], n * kEntry, sum(e, 4, h));
    }
    return h == l.levelsSum;
}

// ---- the lists the entry gets, made once in memory of our own ---------------------------------------------------------------
static int g_hide = 1;                               // 1 what the denim jacket hides, 0 nothing of the body
static bool g_second = true;                         // SecondList=1
static u8 g_show[32], g_showTank[32];                // never hidden, zone n is bit n - 1: ShowZones for the jackets, CroppedTank for the tanks
// CroppedTank=1: what these tanks hide and the white Thin Strap Cropped Tank, a separate one, doesn't. 2: also what bras and bikini tops hide.
static const u8 kTank1[] = {19, 20, 21, 30, 61, 62, 63, 71, 72, 107, 121, 126, 136, 137, 138, 139, 142, 145, 146, 147, 148, 222, 235, 241, 249, 250, 251, 252, 254, 255};
static const u8 kTank2[] = {143, 149, 236, 237, 238, 239, 240, 242, 243, 244, 245, 246, 247, 248};
struct Fixed { u8* at; u64 zones, levels; bool theirs; };  // a changed entry and the lists the game had there; theirs: another mod has changed it since
struct Target { const Lists* entry; const char* name; bool on; const u8* show; bool second; Copy* own; int zonesN, levelsN; std::vector<Fixed> fixed; int shown; };
static Target g_targets[kAll] = {{&kBomber, "biker jackets", true, g_show, true, nullptr, 0, 0, {}, 0}, {&kDenim, "cropped denim jackets", false, g_show, true, nullptr, 0, 0, {}, 0},
                                 {&kTank, "cropped tanks", false, g_showTank, false, nullptr, 0, 0, {}, 0}};  // the tanks' second list has none of these zones: left as it is

static bool needed(int k) { return k < 2 || g_targets[k].on; }  // the biker jackets need the denim jacket's entry too
static int show(u8* zones, const u8* visible) {  // takes the zones that stay visible out of a list, and says how many that were
    int n = 0;
    for (int i = 0; i < 32; ++i) { n += __builtin_popcount(zones[i] & visible[i]); zones[i] &= ~visible[i]; }
    return n;
}
static bool make(Target& t, const Copy& from, const Lists& l, bool nothing) {
    Copy* own = static_cast<Copy*>(VirtualAlloc(nullptr, sizeof(Copy), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!own) return false;
    memcpy(own, &from, sizeof from);
    for (int i = 0; i < l.zones; ++i) {
        u8* e = own->zones + i * kEntry;
        if (d(e) != kBody) continue;
        if (nothing) memset(e + 4, 0, kEntry - 4); else t.shown = show(e + 4, t.show);
    }
    for (int i = 0; i < l.levels; ++i) {
        u8* e = own->levels + i * kLevel;
        const u64 a = reinterpret_cast<u64>(own->items[i]); memcpy(e + 0x10, &a, 8);
        if (d(e) == kBody)
            for (int k = 0; k < w(e + 0x18); ++k) {
                if (nothing) memset(own->items[i] + k * kEntry + 4, 0, kEntry - 4); else show(own->items[i] + k * kEntry + 4, t.show);
            }
    }
    t.zonesN = l.zones; t.levelsN = l.levels; t.own = own;
    return true;
}

// ---- the entries -----------------------------------------------------------------------------------------------
static bool ours(const Target& t, const u8* s) {
    return t.own && isWay(*t.entry, q(s)) && q(s + kModel) == t.entry->model && q(s + kZones) == reinterpret_cast<u64>(t.own->zones) && w(s + kZonesN) == t.zonesN &&
           (!g_second || !t.second || (q(s + kLevels) == reinterpret_cast<u64>(t.own->levels) && w(s + kLevelsN) == t.levelsN));
}
static bool put(u8* way, int at, const u8* list, int n) {  // pointer first, then the count: our lists have room for either count
    DWORD old = 0;
    if (!VirtualProtect(way + at, 16, PAGE_READWRITE, &old)) return false;
    InterlockedExchange64(reinterpret_cast<LONG64*>(way + at), reinterpret_cast<LONG64>(list));
    InterlockedExchange(reinterpret_cast<LONG*>(way + at + 8), n | n << 16);
    VirtualProtect(way + at, 16, old, &old);
    return true;
}
static bool fix(const Target& t, u8* way) {
    if (g_second && t.second && !put(way, kLevels, t.own->levels, t.levelsN)) return false;
    return put(way, kZones, t.own->zones, t.zonesN);
}

static wchar_t g_ini[MAX_PATH];
// ---- the work ------------------------------------------------------------------------------------------------------------
static std::atomic<ULONGLONG> g_scripts{0};          // since when the game's scripts run

// One look at the list. Changes what isn't changed yet. True: every entry has what it should have (or belongs to another mod now).
static bool look(const Store& s) {
    static Copy c;
    std::vector<u8*> at[kAll];
    for (int k = 0; k < kAll; ++k) if (needed(k)) at[k] = waysOf(s, *kEntries[k]);
    const int from = g_hide ? 1 : 0;                 // the biker jackets get the denim jacket's lists
    if (!g_targets[0].own) for (u8* a : at[from]) if (readLists(a, *kEntries[from], c) && make(g_targets[0], c, *kEntries[from], !g_hide)) break;
    for (int k = 1; k < kAll; ++k)
        if (g_targets[k].on && !g_targets[k].own) for (u8* a : at[k]) if (readLists(a, *kEntries[k], c) && make(g_targets[k], c, *kEntries[k], false)) break;
    bool all = true;
    for (int k = 0; k < kAll; ++k) {
        Target& t = g_targets[k];
        if (!t.on) continue;
        if (at[k].empty() || !t.own) { all = false; continue; }
        const bool before = !t.fixed.empty();
        for (size_t i = t.fixed.size(); i--;) {      // the list was loaded again, somewhere else
            bool still = false;
            for (u8* a : at[k]) still |= a == t.fixed[i].at;
            if (!still) t.fixed.erase(t.fixed.begin() + i);
        }
        int changed = 0;
        for (u8* a : at[k]) {
            u8 way[kWay]; Fixed* f = nullptr;
            for (Fixed& x : t.fixed) if (x.at == a) f = &x;
            if (f && f->theirs) continue;
            if (!readMem(a, way, kWay)) { all = false; continue; }
            if (ours(t, way)) continue;
            if (!f) {
                if (readLists(a, *t.entry, c) && fix(t, a)) { ++changed; t.fixed.push_back({a, q(way + kZones), q(way + kLevels), false}); }
                else all = false;                    // still being loaded, or not what it should be
            } else if (q(way + kZones) == f->zones || (g_second && t.second && q(way + kLevels) == f->levels)) {
                const bool ok = fix(t, a);
                more("%s: the game's own list was back, %s", t.name, ok ? "changed again" : "can't change it again");
                event(k, "%s: the change was gone, the game's own list is back. %s", t.name, ok ? "changed again" : "can't change it again");
                all &= ok;
            } else {
                f->theirs = true;
                more("%s: another list now, left alone", t.name);
                event(3 + k, "%s: the change was gone, it has another list now, from the game or another mod. left alone", t.name);
            }
        }
        if (changed) say("%s: %s (%d found), %d zones left visible, second list %s", t.name, before ? "the clothing was loaded again, changed the entry they go by again" : "changed the entry they go by", changed, t.shown, g_second && t.second ? "too" : "left as it was");
    }
    return all;
}

static DWORD WINAPI worker(LPVOID) {
    if (!GetPrivateProfileIntW(L"UndressJacketFix", L"Enabled", 1, g_ini)) { say("off (undressjacketfix.ini)"); return 0; }
    g_dev = GetPrivateProfileIntW(L"UndressJacketFix", L"Dev", 0, g_ini) != 0;
    g_hide = GetPrivateProfileIntW(L"UndressJacketFix", L"Hide", 1, g_ini) != 0;
    g_second = GetPrivateProfileIntW(L"UndressJacketFix", L"SecondList", 1, g_ini) != 0;
    g_targets[1].on = GetPrivateProfileIntW(L"UndressJacketFix", L"CroppedDenim", 0, g_ini) != 0;
    const int tank = GetPrivateProfileIntW(L"UndressJacketFix", L"CroppedTank", 0, g_ini);
    g_targets[2].on = tank > 0;
    for (u8 z : kTank1) g_showTank[(z - 1) >> 3] |= 1 << ((z - 1) & 7);
    if (tank > 1) for (u8 z : kTank2) g_showTank[(z - 1) >> 3] |= 1 << ((z - 1) & 7);
    wchar_t list[512]; int zones = 0;
    GetPrivateProfileStringW(L"UndressJacketFix", L"ShowZones", L"26,31,84,128,129,143", list, 512, g_ini);
    for (const wchar_t* p = list; *p;) {
        wchar_t* end; const long z = wcstol(p, &end, 10);
        if (end == p) { ++p; continue; }
        if (z >= 1 && z <= 256 && !(g_show[(z - 1) >> 3] >> ((z - 1) & 7) & 1)) { g_show[(z - 1) >> 3] |= 1 << ((z - 1) & 7); ++zones; }
        p = end;
    }
    say("%s started%s, biker jackets: %s, cropped denim jackets: %s, %d zones stay visible, cropped tanks: %s", kVersion, g_dev ? " (Dev=1)" : "",
        g_hide ? "hide what the denim jacket hides" : "TEST, hide nothing of the body", g_targets[1].on ? "on" : "off", zones, tank > 1 ? "2" : tank > 0 ? "1" : "off");

    // 1. the right game? Early on ViceHook may not know yet, so "no" only counts once the game's scripts run
    for (;; Sleep(20)) {
        const ULONGLONG scripts = g_scripts;
        const u32 build = getGameVersion();
        g_base = static_cast<const u8*>(getGameBase());
        if (build == kBuild && g_base) break;
        if (!scripts || GetTickCount64() - scripts < 5000) continue;
        say("NOTE: unknown game version (%08X), doing nothing", build);
        event(6, "Unknown game version (%08X), this one is only for 1.0.2.1 (%08X). Nothing was changed", build, kBuild);
        return 0;
    }
    // 2. look until everything is changed and the game's scripts have run for a while with the list complete
    bool all = false, told = false; ULONGLONG ready = 0, begun = 0; Store s;
    for (;; Sleep(all ? 500 : 100)) {
        if (!store(s)) { ready = begun = 0; all = told = false; continue; }  // main menu
        const ULONGLONG now = GetTickCount64();
        if (!begun) { begun = now; more("the game's list of clothing is there"); }
        all = look(s);
        if (all && !told) { told = true; more("all changed %.1f s after the list was there, %s", (GetTickCount64() - begun) / 1000.0, g_scripts ? "the game's scripts run already" : "before the game's scripts started"); }
        if (s.ready != 1 || !g_scripts) { ready = 0; continue; }
        if (!ready) ready = now;
        if (now - ready >= 10000) break;
    }
    if (!all) {
        char missing[200] = "";
        for (int k = 0; k < kAll; ++k) if (needed(k)) {
            const int n = static_cast<int>(waysOf(s, *kEntries[k]).size());
            static Copy c; bool right = false;
            for (u8* a : waysOf(s, *kEntries[k])) right |= readLists(a, *kEntries[k], c);
            for (const Fixed& f : g_targets[k].fixed) right |= !f.theirs;
            if (!right) snprintf(missing + strlen(missing), sizeof missing - strlen(missing), "%s%s (%s)", *missing ? ", " : "", kEntries[k]->name, n ? "other contents than expected" : "not in the game's list");
        }
        say("NOTE: not everything could be changed: %s", missing);
        event(7, "Not everything could be changed: %s. Probably a game update or another mod. Left alone", missing);
    }
    if (!g_dev) { say("done"); return 0; }           // nothing is watched, the thread ends

    // 3. Dev=1: see that the entries stay changed
    say("watching from now on");
    for (;; Sleep(1000)) if (store(s)) look(s);
}

static void scriptMain() {
    g_scripts = GetTickCount64();
    for (;; WAIT(1000)) {                            // who is played, only for the events file
        const u64 m = static_cast<u64>(ENTITY::GET_ENTITY_MODEL(PLAYER::PLAYER_PED_ID()));
        if (m && g_model && m != g_model) g_switched = GetTickCount64();
        if (m) g_model = m;
    }
}

static HANDLE g_only;                                // there may be only one of these in a game
static DWORD WINAPI second(LPVOID) { say("NOTE: %s is loaded twice, this copy does nothing", kVersion); return 0; }
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    static bool active = false;
    if (reason == DLL_PROCESS_ATTACH) {
        g_begun = GetTickCount64();
        wchar_t name[64]; swprintf(name, 64, L"Local\\UndressJacketFix-%lu", GetCurrentProcessId());
        g_only = CreateMutexW(nullptr, FALSE, name);
        active = !(g_only && GetLastError() == ERROR_ALREADY_EXISTS);
        if (active) {
            DWORD n = GetModuleFileNameW(module, g_ini, MAX_PATH - 30);
            while (n && g_ini[n - 1] != L'\\' && g_ini[n - 1] != L'/') --n;
            g_ini[n] = 0; wcscpy(g_events, g_ini);
            wcscat(g_ini, L"undressjacketfix.ini"); wcscat(g_events, L"undressjacketfix_events.txt");
            scriptRegister(module, scriptMain);
        }
        if (const HANDLE t = CreateThread(nullptr, 0, active ? worker : second, nullptr, 0, nullptr)) CloseHandle(t);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (active) scriptUnregister(module);
        if (g_only) CloseHandle(g_only);
    }
    return TRUE;
}
