// Undress Everything: lets the game take off the last top, the last bottom and one-piece clothes by itself.
// ViceHook plugin, GTA VI build 1.0.2.1. Changes the running game only.
// 1. Three numbers in the wardrobe script: "may this piece come off?" says yes where it says no for Lucia.
//    And a top or one-piece the script noted for a layer doesn't come along while she wears neither (noted.h, written by noted.py).
// 2. One hook on the engine's outfit check: the top or bottom it adds to an outfit without one is taken out again.
//    So are the game's undies and the premade underwear and nightwear, if the ini says so.
// 0.4: finds the wardrobe script by itself, in memory by its header. No game function is called for that.
// 0.4.1: looks for the script only until it is found, and again when it is gone. Checks the game version before the hook.
//    Loaded twice, the second copy does nothing.
// 0.4.2: the nightwear stays as in the game unless the ini says UnderwearNude=1 (was the other way round).
// 0.4.3: a jacket the game takes off for body armor comes back when only the armor is taken off.
// Nothing is saved: what she wears is in the game's own save.
#include "natives.h"
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>
#include "noted.h"

#define VERSION "0.4.3"
typedef uint64_t u64; typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;
static HMODULE g_module; static u8* g_base;
static wchar_t g_ini[MAX_PATH], g_file[MAX_PATH];
static bool grab(const void* from, void* to, size_t n) {  // all reading goes through here: a bad address fails instead of crashing
    SIZE_T got = 0;
    return from && ReadProcessMemory(GetCurrentProcess(), from, to, n, &got) && got == n;
}
template <class T> static T look(const u8* p) { T v{}; if (!grab(p, &v, sizeof v)) v = T{}; return v; }

// ---- log: a few lines in vise.log, the rest in undresseverything_log.txt with Log=1 ----
static std::atomic<bool> g_log{false}, g_watch{false};  // g_watch: OnlyWatch=1, log what the game does and change nothing
static CRITICAL_SECTION g_lock; static std::vector<std::string> g_lines; static size_t g_bytes = 0;
static void say(const char* f, ...) {
    static std::atomic<int> count{0};
    if (++count > 200) return;
    char b[400]; va_list a; va_start(a, f);
    const int n = snprintf(b, sizeof b, "[UndressEverything] ");
    vsnprintf(b + n, sizeof b - n, f, a); va_end(a);
    logLine(b);
}
static void note(const std::string& s) {              // from any thread, written by the script's loop
    if (!g_log) return;
    char b[20]; SYSTEMTIME t; GetLocalTime(&t);
    snprintf(b, sizeof b, "%02d:%02d:%02d.%03d  ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    EnterCriticalSection(&g_lock);
    if (g_bytes < 4u << 20) { g_lines.push_back(b + s); g_bytes += s.size() + 16; if (g_bytes >= 4u << 20) g_lines.push_back("==== the log is full (4 MB), nothing more until the next start ===="); }
    LeaveCriticalSection(&g_lock);
}
static void writeLog() {
    static bool begun = false;
    std::vector<std::string> l;
    EnterCriticalSection(&g_lock); l.swap(g_lines); LeaveCriticalSection(&g_lock);
    if (l.empty()) return;
    if (FILE* f = _wfopen(g_file, begun ? L"a" : L"w")) {
        if (!begun) fputs("; Undress Everything " VERSION ". Only since the last start of the game.\n", f);
        begun = true;
        for (const std::string& s : l) fprintf(f, "%s\n", s.c_str());
        fclose(f);
    }
}
static std::string hex(u32 v) { char b[12]; snprintf(b, sizeof b, " %08X", v); return b; }

// ---- the game ----
struct Piece { u32 id, way; };
struct List { u32 room, n; Piece* p; };
typedef bool (*CheckFn)(u32, u8*, Piece*, Piece*, Piece*, u32);
typedef List* (*ListFn)(u32);
typedef bool (*RemoveFn)(u32, u32);                  // piece, list
typedef bool (*InsertFn)(const Piece*, u32, bool, bool);
typedef u8* (*ResolveFn)(const u64*);
typedef u8* (*IndexFn)(u32);
typedef void (*PlayerFn)(u64*);
typedef void (*KindFn)(u32*, u32);
static CheckFn oCheck; static ListFn listOf; static RemoveFn removeFrom; static InsertFn insertInto; static ResolveFn resolve;
static IndexFn modelInfo, metadata; static PlayerFn playerRef; static KindFn kindOf;
struct Site { u32 at; u8 b[8]; const char* what; };
static const Site kSites[] = {
    {0x2772770, {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41}, "outfit check"},
    {0x1143140, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D}, "outfit list"},
    {0x2777040, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x89}, "take out of a list"},
    {0x1D8E120, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54}, "put into a list"},
    {0x5172940, {0xC5, 0xF8, 0x57, 0xC0, 0x48, 0x89, 0xCA, 0xC5}, "player"},
    {0x4E59150, {0x89, 0xC8, 0x25, 0, 0, 0x3E, 0, 0x3D}, "metadata"},
    {0x4E929D0, {0x81, 0xE1, 0xFF, 0xFF, 0x3F, 0, 0x81, 0xF9}, "model"},
    {0x3EB11F0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89}, "kind"},
};
static u8* player() {
    alignas(16) u64 ref[2] = {};
    if (look<u64>(g_base + 0xAB56E38)) playerRef(ref);  // 0: no player yet
    return ref[0] || ref[1] ? resolve(ref) : nullptr;
}
struct Person { u64 model = 0; u32 name = 0; };
static Person person(u8* ped) {
    Person p;
    if (!ped) return p;
    if (u8* draw = look<u8*>(ped + 0x20)) if (u8* m = modelInfo(look<u32>(draw + 0x5C))) p.model = look<u64>(m + 0x60);
    if (u8* m = metadata(look<u32>(ped + 0x9C))) p.name = look<u32>(look<u8*>(m + 0x58));
    return p;
}
static bool lead(u32 name) { return name == 0xD058819F || name == 0x072B3FF4; }  // Lucia, Jason
static bool onePiece(u32 k) { return k == 0xE067789F || k == 0xAC82AD6B || k == 0x596DBAB8 || k == 0x1FA32872; }  // dress, romper, onesie, swimsuit
static bool outer(u32 k) { return k == 0xB82D0DBA || k == 0x70D4BE6A; }                  // jackets, hoodies
struct Kinds {                                        // the game's own lists: which kinds cover the top and the bottom, and the exceptions
    std::vector<u32> top, notTop, bottom, notBottom;
    Kinds() : top(list(0xAB568BC)), notTop(list(0xAB568DC)), bottom(list(0xAB568CC)), notBottom(list(0xAB568EC)) {}
    static std::vector<u32> list(u32 at) {
        const u32 n = std::min(look<u32>(g_base + at), 256u);
        std::vector<u32> v(n);
        if (n && !grab(look<u8*>(g_base + at + 4), v.data(), n * 4)) v.clear();
        return v;
    }
    static bool in(const std::vector<u32>& v, u32 k) { return std::find(v.begin(), v.end(), k) != v.end(); }
    bool isTop(u32 k) const { return in(top, k) && !in(notTop, k) && !onePiece(k); }
    bool isBottom(u32 k) const { return in(bottom, k) && !in(notBottom, k) && !onePiece(k) && k != 0x768BC00A; }  // not underwear
};
static u32 kind(u32 id) { u32 k = 0; if (id) kindOf(&k, id); return k; }
// What a character's model has on now, straight from the game's table of dressed models: her number leads to a line, the line to groups of three pieces.
static std::vector<u32> worn(u8* ped) {
    struct Slot { u64 a; const u8* piece; u64 b[3]; };
    struct { u32 n, pad; const Slot* three[22]; } dressed;
    struct { const u8* first; u64 size; } lines;
    std::vector<u32> ids;
    const u32 number = ped ? look<u32>(ped + 0x9C) : 0;
    if ((number >> 17 & 31) != 3) return ids;         // not a number of this table
    const u8* cells = look<u8*>(g_base + 0xABBEED8); const u8* table = look<u8*>(g_base + 0xABBEEE8);
    const u32 cell = (number & 0x1FFFF) * look<u32>(g_base + 0xABBEECC) + 7;
    u16 line;
    if (!cells || !table || !grab(cells + cell * 2ull, &line, 2) || line == 0xFFFF || !grab(table + 0x70, &lines, sizeof lines) || !lines.first) return ids;
    if (!grab(lines.first + line * lines.size + 0x160, &dressed, sizeof dressed)) return ids;
    u32 left = std::min(dressed.n, 64u);
    for (const Slot* group : dressed.three) {
        Slot s[3]; const u32 here = std::min(left, 3u);
        if (!here) break;
        left -= here;
        if (grab(group, s, here * sizeof(Slot))) for (u32 i = 0; i < here; ++i) if (const u32 id = look<u32>(s[i].piece)) ids.push_back(id);
    }
    return ids;
}
static std::vector<Piece> full(u32 list) {
    List* l = listOf(list);
    return l && l->p && l->n <= 255 ? std::vector<Piece>(l->p, l->p + l->n) : std::vector<Piece>();
}
static std::vector<u32> pieces(u32 list) {
    std::vector<u32> v;
    for (const Piece& p : full(list)) v.push_back(p.id);
    return v;
}
// The game's own undies (it adds them under skirts and dresses), and the premade underwear (briefs, bra) and nightwear (the same briefs, white tank).
// The tank is a normal piece too: it only goes with those briefs and nothing over them.
static std::atomic<bool> g_undies{true}, g_nude{false}, g_asLeft{true};  // HideUndies, UnderwearNude, CompanionAsLeft
static const u32 kUndies = 0x41102F7B, kBriefs = 0xA08C4EE2, kBra = 0x39D4343A, kNightTank = 0x62D2E13B;
static bool overUnderwear(u32 k) { return k == 0x1D4C528A || k == 0x917311A8 || k == 0xA0E3AB7F || k == 0x4E347DC1 || onePiece(k); }  // pants, shorts, skirts, leggings
static bool alwaysOff(u32 id, const std::vector<u32>& all) {
    if (id == kUndies) return g_undies;
    if (!g_nude) return false;
    if (id == kBriefs || id == kBra) return true;
    if (id != kNightTank) return false;
    bool briefs = false;
    for (u32 x : all) { if (x == kBriefs) briefs = true; if (overUnderwear(kind(x))) return false; }
    return briefs;
}
static bool topless(const std::vector<u32>& v) {       // these clothes: no top and no one-piece, jackets and hoodies don't count
    const Kinds all;
    for (u32 id : v) { const u32 k = kind(id); if (!outer(k) && (onePiece(k) || all.isTop(k))) return false; }
    return v.size() > 1;                              // no clothes at all known: she is just being loaded
}
static bool has(const std::vector<u32>& v, u32 id) { for (u32 x : v) if (x == id) return true; return false; }
static std::string text(const std::vector<u32>& v) { std::string s; for (u32 x : v) s += hex(x); return s.empty() ? " none" : s; }

// Body armor: the game takes the jacket off for it and forgets it. Remembered here, in memory only, until the armor goes or she changes her clothes.
static bool armor(u32 id) { return id == 0xAA9DECEF || id == 0x63EEBFA8 || id == 0xCF6B169F; }  // black (Lucia, Jason), brown
static struct { u32 name = 0; std::vector<Piece> jackets; std::vector<u32> rest; } g_under;     // whose, what came off, the other clothes. Under g_lock
static std::vector<Piece> jacketsBack(u32 name, u32 pick, const std::vector<Piece>& before, const std::vector<u32>& now) {  // what has to be put into this list
    const Kinds all; std::vector<Piece> jackets, back; std::vector<u32> rest; bool on = false, over = false;
    for (const Piece& p : before) if (!armor(p.id) && outer(kind(p.id))) jackets.push_back(p);
    for (u32 id : now) {
        const u32 k = kind(id);
        if (armor(id)) on = true;
        else if (outer(k)) over = true;
        else if (onePiece(k) || all.isTop(k) || all.isBottom(k)) rest.push_back(id);
    }
    std::sort(rest.begin(), rest.end());
    EnterCriticalSection(&g_lock);
    if (on) { if (armor(pick) && !jackets.empty()) { g_under.name = name; g_under.jackets = jackets; g_under.rest = rest; } }
    else if (!pick && !over && g_under.name == name && g_under.rest == rest) back = g_under.jackets;  // kept: the game may ask again before it dresses her
    else g_under.jackets.clear();
    LeaveCriticalSection(&g_lock);
    return back;
}

// ---- the one hook ----
static std::atomic<bool> g_on{false};
static std::atomic<u8*> g_preview{nullptr}; static std::atomic<u32> g_previewAt{0};  // only for the log
static thread_local int t_inside = 0;                 // the check can call itself
static bool onCheck(u32 list, u8* ped, Piece* chosen, Piece* top, Piece* bottom, u32 settings) {
    const u64 from = reinterpret_cast<u64>(__builtin_return_address(0)) - reinterpret_cast<u64>(g_base);
    // Whose clothes? The player, the copy in the wardrobe, while loading (the player is still a placeholder) Lucia or Jason by name, or the one of them who isn't played.
    const char* whose = nullptr; u8* me = nullptr;
    if (g_on && !t_inside && ped && (list & 0xFFFF) != 0xFFFF) {
        me = player();
        const Person it = person(ped), mine = person(me); const bool hero = lead(it.name);
        if (ped == me) whose = "PLAYER";
        else if (it.model && it.model == mine.model) whose = "preview";
        else if (hero && !lead(mine.name)) whose = "LOADING";
        else if (hero) whose = "COMPANION";
    }
    if (!whose) { ++t_inside; const bool r = oCheck(list, ped, chosen, top, bottom, settings); --t_inside; return r; }

    const std::vector<Piece> whole = full(list);
    std::vector<u32> before; for (const Piece& p : whole) before.push_back(p.id);
    const u32 pick = chosen ? chosen->id : 0;         // 0: something is being taken off, or a whole outfit
    ++t_inside; const bool ok = oCheck(list, ped, chosen, top, bottom, settings); --t_inside;
    const std::vector<u32> after = pieces(list);
    const bool fillers = *whose != 'C' || g_asLeft;   // take out what the game adds? For the companion only with CompanionAsLeft=1
    std::vector<u32> added, out; const Kinds all;
    for (u32 id : after) {
        const bool isNew = !has(before, id);
        if (isNew) added.push_back(id);
        if (!ok) continue;
        if (alwaysOff(id, after)) { out.push_back(id); continue; }
        if (!isNew || id == pick || !fillers) continue;
        const u32 k = kind(id);
        if (all.isTop(k) || all.isBottom(k)) out.push_back(id);
    }
    const bool watch = g_watch;
    if (!watch) for (u32 id : out) removeFrom(id, list);
    std::vector<u32> back;
    if (*whose == 'L') { EnterCriticalSection(&g_lock); g_under.jackets.clear(); LeaveCriticalSection(&g_lock); }  // another save
    if (*whose == 'P' && ok && !watch) for (const Piece& p : jacketsBack(person(me).name, pick, whole, pieces(list))) if (insertInto(&p, list, false, false)) back.push_back(p.id);
    if (*whose == 'p') { g_previewAt = look<u32>(ped + 0x9C); g_preview = ped; }
    if (g_log) {
        char b[160]; snprintf(b, sizeof b, "check %s (list %X, from %llX, settings %u, picked %08X): %s", whose, list,
                              static_cast<unsigned long long>(from), settings, pick, ok ? "yes" : "REFUSED");
        note(std::string(b) + "\n                before:" + text(before) + "\n                added:" + text(added) + (watch ? "\n                would be taken out:" : "\n                taken out again:") + text(out) +
             (back.empty() ? "" : "\n                back after the body armor:" + text(back)) +
             (watch || out.empty() ? "" : "\n                left:" + text(pieces(list))));  // must not have the pieces taken out any more
    }
    return ok;
}

// ---- the wardrobe script ----
static const u32 kProgram = 147944264u, kCodeLength = 10298695u;
struct Spot { u32 at; const char* what; std::vector<u8> before, after; };
static std::vector<Spot> g_spots; static u8* g_page;  // g_page: read by the changed script
static bool prepare() {
    g_page = static_cast<u8*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!g_page) return false;
    const std::vector<u8> no = {0xDD, 0x0B}, yes = {0x1A, 0x90};  // "return 0" becomes "return 1": the number before the return
    g_spots = {{0x5E6D47, "one-piece", no, yes}, {0x5E6D5E, "undies", no, yes}, {0x5E6FDC, "last top or bottom", no, yes},
               {kNoted, "noted top", {kNotedBefore, kNotedBefore + kNotedLen}, {kNotedAfter, kNotedAfter + kNotedLen}}};
    u8* o = g_spots[3].after.data() + kNotedAddress;  // the script's "push this 64-bit number"
    const u64 v = reinterpret_cast<u64>(g_page);
    o[0] = 112; o[1] = 203;
    for (int i = 0; i < 8; ++i) o[2 + i] = static_cast<u8>(static_cast<u8>((v >> (i * 8)) * 101) ^ (133 ^ (17 * i)));
    return true;
}
// The game keeps each script in memory of its own that begins with this header, at a round address.
struct Header { u8 a[0x10]; u32 id; u8 b[0xD4]; u8* code; u64 c; u32 length, d; };
static_assert(offsetof(Header, id) == 0x10 && offsetof(Header, code) == 0xE8 && offsetof(Header, length) == 0xF8, "the header");
static u8* codeOf(const u8* header) {                 // null: not (or no longer) the wardrobe script
    Header h;
    return grab(header, &h, sizeof h) && h.id == kProgram && h.length == kCodeLength ? h.code : nullptr;
}
static std::vector<const u8*> g_scripts;              // where it is, under g_lock: normally one place
static std::atomic<bool> g_lost{true}, g_over{false}; // look for it now; not needed any more
static void lookFor(u64 step) {
    std::vector<const u8*> all;
    EnterCriticalSection(&g_lock); all = g_scripts; LeaveCriticalSection(&g_lock);
    all.erase(std::remove_if(all.begin(), all.end(), [](const u8* h) { return !codeOf(h); }), all.end());
    MEMORY_BASIC_INFORMATION m;
    for (u64 p = 0; VirtualQuery(reinterpret_cast<void*>(p), &m, sizeof m);) {
        const u64 from = reinterpret_cast<u64>(m.BaseAddress), to = from + m.RegionSize;
        if (m.State == MEM_COMMIT && m.Type != MEM_IMAGE && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            for (u64 at = (from + step - 1) / step * step; at + sizeof(Header) <= to; at += step) {
                const u8* h = reinterpret_cast<const u8*>(at);
                if (codeOf(h) && std::find(all.begin(), all.end(), h) == all.end()) all.push_back(h);
            }
        if (to <= p) break;
        p = to;
    }
    if (!all.empty()) g_lost = false;
    EnterCriticalSection(&g_lock); g_scripts = all; LeaveCriticalSection(&g_lock);
}
static DWORD WINAPI searcher(LPVOID) {                // every second until it is found, and again when it is gone: every loaded save puts it somewhere else
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (int tries = 0; !g_over; Sleep(1000)) {
        if (g_lost) lookFor(++tries % 10 == 0 ? 0x10000 : 0x100000);  // now and then more closely
        else tries = 0;
    }
    return 0;
}

enum State { DONE, TO_DO, OTHER, AWAY };              // OTHER: something else is there. AWAY: can't be read now
static State state(const u8* code, bool on, const char** what) {
    State s = DONE;
    for (const Spot& p : g_spots) {
        std::vector<u8> now(p.before.size());
        if (!grab(code + p.at, now.data(), now.size())) return AWAY;
        if (now == (on ? p.after : p.before)) continue;
        if (now != (on ? p.before : p.after)) { *what = p.what; return OTHER; }
        s = TO_DO;
    }
    return s;
}
static bool write(u8* to, const std::vector<u8>& bytes) {
    DWORD was = 0, ignored = 0;
    if (!VirtualProtect(to, bytes.size(), PAGE_READWRITE, &was)) return false;
    std::copy(bytes.begin(), bytes.end(), to);
    VirtualProtect(to, bytes.size(), was, &ignored);
    return true;
}
static bool undo(u8* code) {                          // put back what is ours, leave the rest
    bool ok = true;
    for (const Spot& p : g_spots) {
        std::vector<u8> now(p.after.size());
        if (grab(code + p.at, now.data(), now.size()) && now == p.after) ok &= write(code + p.at, p.before);
    }
    return ok;
}
static bool change(u8* code, bool on) {
    if (!on) return undo(code);
    for (const Spot& p : g_spots) if (!write(code + p.at, p.after)) { const DWORD e = GetLastError(); undo(code); SetLastError(e); return false; }
    return true;
}

// ---- start ----
static void idle() { g_on = false; g_over = true; for (;;) WAIT(1000); }
static void readIni() {                               // only if the file has changed
    static FILETIME last = {}; static bool read = false;
    WIN32_FILE_ATTRIBUTE_DATA a = {}; GetFileAttributesExW(g_ini, GetFileExInfoStandard, &a);
    if (read && !CompareFileTime(&a.ftLastWriteTime, &last)) return;
    read = true; last = a.ftLastWriteTime;
    g_undies = GetPrivateProfileIntW(L"UndressEverything", L"HideUndies", 1, g_ini) != 0;
    g_nude = GetPrivateProfileIntW(L"UndressEverything", L"UnderwearNude", 0, g_ini) != 0;
    g_asLeft = GetPrivateProfileIntW(L"UndressEverything", L"CompanionAsLeft", 1, g_ini) != 0;
    static int was = -1;
    const bool watch = GetPrivateProfileIntW(L"UndressEverything", L"OnlyWatch", 0, g_ini) != 0;
    const bool on = watch || GetPrivateProfileIntW(L"UndressEverything", L"Log", 0, g_ini) != 0;
    if (on != g_log) { g_log = on; say("log %s", on ? "on" : "off"); }
    if (watch == was) return;
    was = g_watch = watch;
    note(watch ? "==== only watching, nothing is changed ====" : "==== on ====");
    say(watch ? "only watching, nothing is changed" : "on");
}
static std::atomic<int> g_hook{0};                    // 1: in, -1: not possible
static std::atomic<ULONGLONG> g_running{0};           // since when the game's scripts run
static bool there(const Site& s, bool* foreign) {
#ifdef TESTBUILD                                      // the stand-in for the game can't have the real first bytes
    return look<u8>(g_base + s.at + 11) == 0xE0;
#else
    u8 b[8] = {}; SIZE_T got = 0;
    ReadProcessMemory(GetCurrentProcess(), g_base + s.at, b, 8, &got);
    if (!memcmp(b, s.b, 8)) return true;
    return *foreign = b[0] == 0xE9 || (b[0] == 0xFF && b[1] == 0x25);
#endif
}
static DWORD WINAPI early(LPVOID) {                   // the game dresses her while loading, before its scripts start
    say(VERSION " started");
    if (!GetPrivateProfileIntW(L"UndressEverything", L"Enabled", 1, g_ini)) { say("off (undresseverything.ini)"); g_hook = -1; return 0; }
    const ULONGLONG begun = GetTickCount64();
    const Site* missing = nullptr; bool foreign = false;
    for (;; Sleep(5)) {                               // early on neither the version nor the code may be there yet: "no" only counts once the scripts run
        const ULONGLONG running = g_running;
        const u32 build = getGameVersion();
        g_base = static_cast<u8*>(getGameBase()); missing = kSites;
        if (build == 0x6AF783D4u && g_base) {
            missing = nullptr;
            for (const Site& s : kSites) if (!there(s, &foreign)) { missing = &s; break; }
            if (!missing) break;
        }
        if (!running || GetTickCount64() - running < 5000) continue;
        if (build != 0x6AF783D4u) say("NOTE: unknown game version (%08X), doing nothing", build);
        else say("NOTE: \"%s\" isn't as expected, doing nothing", missing->what);
        g_hook = -1;
        return 0;
    }
    for (const Site& s : kSites) { foreign = false; there(s, &foreign); if (foreign) say("another mod hooks \"%s\" too, going on", s.what); }
    listOf = reinterpret_cast<ListFn>(g_base + 0x1143140); removeFrom = reinterpret_cast<RemoveFn>(g_base + 0x2777040); insertInto = reinterpret_cast<InsertFn>(g_base + 0x1D8E120);
    resolve = reinterpret_cast<ResolveFn>(g_base + 0x526E340);
    modelInfo = reinterpret_cast<IndexFn>(g_base + 0x4E929D0); playerRef = reinterpret_cast<PlayerFn>(g_base + 0x5172940);
    kindOf = reinterpret_cast<KindFn>(g_base + 0x3EB11F0); metadata = reinterpret_cast<IndexFn>(g_base + 0x4E59150);
    readIni();
    const int id = hookInstall(g_module, g_base + 0x2772770, reinterpret_cast<void*>(&onCheck), reinterpret_cast<void**>(&oCheck), nullptr, 0);
    if (id <= 0) { say("NOTE: can't hook the outfit check, doing nothing"); g_hook = -1; return 0; }
    g_on = true; g_hook = 1;
    say("outfit check hooked after %.1f s", (GetTickCount64() - begun) / 1000.0);
    note("outfit check hooked");
    return 0;
}
static void scriptMain() {
    g_running = GetTickCount64();
    note("the game's scripts started");
    while (!g_hook) WAIT(0);
    if (g_hook < 0) idle();
    const HANDLE search = prepare() ? CreateThread(nullptr, 0, searcher, nullptr, 0, nullptr) : nullptr;
    if (!search) { say("NOTE: can't look for the wardrobe script, doing nothing"); idle(); }
    CloseHandle(search);

    u64 model = 0; bool ready = false; ULONGLONG nextScript = 0, nextLook = 0, nextIni = 0; std::vector<u32> was[2], clothes;
    std::map<const u8*, int> strange;                 // how often in a row something else was in a script
    for (;; WAIT(0)) {
        const ULONGLONG now = GetTickCount64();
        if (u8* me = player()) {                      // every frame, the script needs it right after a change of clothes
            std::vector<u32> w = worn(me);
            if (w != clothes || now >= nextLook) { clothes.swap(w); *reinterpret_cast<volatile u64*>(g_page + kNotedFlag) = topless(clothes); }
        }
        if (now >= nextIni) { nextIni = now + 2000; const bool w = g_watch; readIni(); if (w != g_watch) nextScript = 0; }
        if (now >= nextLook) {
            nextLook = now + 200;
            if (g_log) {
                if (const u64 m = person(player()).model) if (m != model) { model = m; char b[60]; snprintf(b, sizeof b, "now playing %s", m == 0x6B13B6B43F959856ull ? "Lucia" : "someone else (Jason?)"); note(b); }
                u8* peds[2] = {player(), g_preview.load()};
                if (peds[1] && look<u32>(peds[1] + 0x9C) != g_previewAt) peds[1] = nullptr;  // gone in the meantime
                for (int i = 0; i < 2; ++i) if (peds[i]) {
                    const std::vector<u32> w = worn(peds[i]);
                    if (w != was[i]) { was[i] = w; note(std::string(i ? "preview wears:" : "PLAYER wears:") + text(w)); }
                }
            }
            writeLog();
        }
        if (now < nextScript || !player()) continue;
        nextScript = now + 2000;
        std::vector<const u8*> scripts;
        EnterCriticalSection(&g_lock); scripts = g_scripts; LeaveCriticalSection(&g_lock);
        const bool on = !g_watch; int there_ = 0, good = 0, given = 0;
        for (const u8* s : scripts) {
            u8* code = codeOf(s); const char* what = "";
            if (!code) { strange.erase(s); continue; }
            ++there_;
            const State is = state(code, on, &what);
            if (is == AWAY) continue;                 // being loaded or unloaded: again in 2 s
            if (is == OTHER) {                        // it may still be loading, so not at the first look
                const int n = ++strange[s];
                if (n == 5) { undo(code); say("NOTE: another mod changes the wardrobe script too (%s), leaving it alone", what); }
                given += n >= 5;
                continue;
            }
            strange.erase(s); ++good;
            if (is == DONE) continue;
            if (!change(code, on)) { say("NOTE: can't write to the wardrobe script (error %lu), doing nothing", GetLastError()); idle(); }
            if (!on) { ready = false; say("wardrobe script put back as it was"); continue; }
            say(ready ? "wardrobe script was loaded again, changed again" : "ready: the game may take the last piece off");
            ready = true;
        }
        if (!good) g_lost = true;                     // gone, or none that can be used
        if (given && !good) idle();
    }
}

static HANDLE g_only;                                 // there may be only one of these in a game: two would undo each other's changes
static DWORD WINAPI second(LPVOID) { say("NOTE: " VERSION " is loaded twice, this copy does nothing"); return 0; }
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    static bool active = false;
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        InitializeCriticalSection(&g_lock);
        wchar_t name[64]; swprintf(name, 64, L"Local\\UndressEverything-%lu", GetCurrentProcessId());
        g_only = CreateMutexW(nullptr, FALSE, name);
        active = !(g_only && GetLastError() == ERROR_ALREADY_EXISTS);
        if (active) {
            DWORD n = GetModuleFileNameW(module, g_ini, MAX_PATH - 30);
            while (n && g_ini[n - 1] != L'\\' && g_ini[n - 1] != L'/') --n;
            g_ini[n] = 0; wcscpy(g_file, g_ini);
            wcscat(g_ini, L"undresseverything.ini"); wcscat(g_file, L"undresseverything_log.txt");
            scriptRegister(module, scriptMain);
        }
        if (const HANDLE t = CreateThread(nullptr, 0, active ? early : second, nullptr, 0, nullptr)) CloseHandle(t);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (active) scriptUnregister(module);
        if (g_only) CloseHandle(g_only);
    }
    return TRUE;
}
