// Stand-in for ViceHook and the game. 1 the rules, 2 script changed by something else, 3 hook refused, 4 only watching, 5 the switches,
// 6 every outfit check from real logs (replay.txt), 7 random outfits and a full log, 8 script changed by something else later on, 9 switched off, 10 unknown game version, 11 no ini,
// 12 the script unloaded, loaded elsewhere, loaded in pieces, 13 two copies of it, one broken,
// 16 body armor and the jacket,
// 14 version and game code known late, 15 the plugin loaded twice, and one script after the other
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "noted.h"
typedef uint64_t u64; typedef uint32_t u32; typedef uint8_t u8;
#define X extern "C" __declspec(dllexport)
struct Piece { u32 id, way; }; struct List { u32 room, n; Piece* p; };
struct Ped { u8 b[0x400], draw[0x100], info[0x100], comp[0x400], grp[32][160], items[96][32], meta[0x100]; u32 name; };
static u8 *G, *code, *prog; static uint16_t cells[64]; static struct { u8 a[0x70]; u8* first; u64 size; } table_; static void (*mainf)(); static int part, fails, step; static DWORD t0; static double nextT; static u64 ret[8], id;
static Ped* P[5]; static int who_ = 3;                 // Lucia, preview, stranger, placeholder while loading, Jason; who_: the player
enum : u32 { GUNDIES = 0x41102F7B, SBRIEFS = 0xA08C4EE2, BALBRA = 0x39D4343A, WTANK = 0x62D2E13B, BRA = 0x101, TANK, TEE, JEANS, SHORTS, SKIRT, DRESS, JACKET, HAT, BRIEFS, UNDIES,
             TOP = 0x3F50F104, BRAS = 0xA997270C, PANTS = 0x1D4C528A, HOTP = 0x917311A8, DRESSES = 0xE067789F, JACKETS = 0xB82D0DBA, HATS = 0x77, UNDER = 0x768BC00A };
static std::map<u32, u32> kinds = {{BRA, BRAS}, {TANK, TOP}, {TEE, TOP}, {JEANS, PANTS}, {SHORTS, HOTP}, {SKIRT, PANTS}, {DRESS, DRESSES}, {JACKET, JACKETS}, {HAT, HATS}, {BRIEFS, UNDER}, {UNDIES, UNDER}, {GUNDIES, UNDER}, {SBRIEFS, UNDER}, {BALBRA, BRAS}, {WTANK, TOP}};
static List L; static std::vector<Piece> store; static bool refuse = false, nested = false; static int checks = 0;
static void sync() { L.p = store.data(); L.n = (u32)store.size(); }
static bool in(u32 k) { for (auto& p : store) if (p.id == k) return true; return false; }
static List* f_list(u32 l) { sync(); return l == 0x10005 ? &L : 0; }
static bool f_remove(u32 k, u32 l) { if (l != 0x10005) return false; for (size_t i = 0; i < store.size(); ++i) if (store[i].id == k) { store.erase(store.begin() + i); sync(); return true; } sync(); return false; }
static bool f_insert(const Piece* p, u32 l, bool, bool) { if (l != 0x10005 || in(p->id)) return false; store.push_back(*p); sync(); return true; }
static const std::vector<u32>* given = nullptr;       // set: the check leaves exactly this list
static bool f_check(u32 l, u8* ped, Piece* c, Piece* a, Piece* b, u32 fl) {   // fills in what is missing, like the game
    ++checks;
    if (given) { store.clear(); for (u32 k : *given) store.push_back({k, 1}); sync(); return !refuse; }
    if (nested) { nested = false; return ((bool (*)(u32, u8*, Piece*, Piece*, Piece*, u32))(G + 0x2772770))(l, ped, 0, 0, 0, 128); }
    bool top = false, bottom = false, under = false;
    for (auto& p : store) { const u32 k = kinds[p.id]; top |= k == TOP || k == BRAS || k == DRESSES; bottom |= p.id == SBRIEFS || k == PANTS || k == HOTP || k == DRESSES; under |= k == UNDER; }
    if (!top) store.push_back({TANK, 1});
    if (!bottom) store.push_back({SHORTS, 1});
    if (in(SKIRT) && !under) store.push_back({GUNDIES, 1});
    sync(); return !refuse;
}
static void f_player(u64* o) { o[0] = 100; o[1] = 200; }
static u8* f_resolve(const u64* e) { return e[0] == 100 ? P[who_]->b : 0; }
static Ped* at(u32 i) { i &= 0x1FFFF; return i >= 1 && i <= 5 ? P[i - 1] : 0; }
static u8* f_meta(u32 i) { return at(i) ? at(i)->meta : 0; }
static u8* f_model(u32 i) { return at(i) ? at(i)->info : 0; }
static void f_kind(u32* o, u32 k) { *o = kinds.count(k) ? kinds[k] : 0; }
static void stub(u32 rva, void* f) { u8* a = G + rva; a[0] = 0x48; a[1] = 0xB8; memcpy(a + 2, &f, 8); a[10] = 0xFF; a[11] = 0xE0; }
static const u32 LENGTH = 10298695, PROGRAM = 147944264;
static u8* room(u64 where) {                           // the script's memory: header, then the code
    for (;; where += 0x2000000) if (u8* a = (u8*)VirtualAlloc((void*)where, 0x180 + LENGTH, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) return a;
}
static void place(u8* a) {
    prog = a; code = a + 0x180; *(u64*)(a + 0xE8) = (u64)code; *(u32*)(a + 0xF8) = LENGTH;
    for (u32 x : {0x5E6D47u, 0x5E6D5Eu, 0x5E6FDCu}) { code[x] = 0xDD; code[x + 1] = 0x0B; } memcpy(code + kNoted, kNotedBefore, kNotedLen);
}
static void loaded() { *(u32*)(prog + 0x10) = PROGRAM; }
static void dress(int n, std::vector<u32> w) {
    Ped* p = P[n]; memset(p->comp, 0, sizeof p->comp);
    for (size_t i = 0; i < w.size(); ++i) { *(u32*)p->items[i] = w[i]; *(u8**)(p->comp + 0x168 + (i / 3) * 8) = p->grp[i / 3]; *(u8**)(p->grp[i / 3] + (i % 3) * 40 + 8) = p->items[i]; }
    *(u32*)(p->comp + 0x160) = (u32)w.size();
}
static bool check(int n, std::vector<u32> w, u32 pick) {   // one dressing: this list, this selected piece
    store.clear(); for (u32 k : w) store.push_back({k, 1}); sync();
    Piece c{pick, 1};
    return ((bool (*)(u32, u8*, Piece*, Piece*, Piece*, u32))(G + 0x2772770))(0x10005, P[n]->b, &c, 0, 0, 128);
}
static bool is(std::vector<u32> w) { if (w.size() != store.size()) return false; for (u32 k : w) if (!in(k)) return false; return true; }
static u32 version = 0x6AF783D4; static int registered; static CRITICAL_SECTION cs; static std::string told;
static int said(const char* x) { EnterCriticalSection(&cs); int n = 0; for (size_t i = 0; (i = told.find(x, i)) != told.npos; ++i) ++n; LeaveCriticalSection(&cs); return n; }
static void ck(const char* w, bool ok) { printf("  %-70s %s\n", w, ok ? "OK" : "FAIL"); if (!ok) ++fails; }
static void next(double s) { nextT = (GetTickCount() - t0) / 1000.0 + s; ++step; }
static const u32 AT[3] = {0x5E6D47, 0x5E6D5E, 0x5E6FDC};
static bool all(u8 a, u8 b) { if ((a == 0xDD) != !memcmp(code + kNoted, kNotedBefore, kNotedLen) || (a != 0xDD) != !memcmp(code + kNoted, kNotedAfter, kNotedAddress)) return false; for (u32 x : AT) if (code[x] != a || code[x + 1] != b) return false; return true; }
static u64 flag() {                                    // what the changed script would read
    u64 v = 0; const u8* c = code + kNoted + kNotedAddress; if (c[0] != 112 || c[1] != 203) return 99;
    for (int i = 0; i < 8; ++i) v |= (u64)(u8)((u8)(c[2 + i] ^ (133 ^ (17 * i))) * 109) << (i * 8);
    return *(u64*)(v + kNotedFlag);
}
static bool hooked() { void* f = (void*)&f_check; return memcmp(G + 0x2772772, &f, 8) != 0; }
static void ini(const char* k, const char* v) { char d[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, d); strcat(d, "\\undresseverything.ini"); WritePrivateProfileStringA("UndressEverything", k, v, d); }
static void done() { printf("PART %d: %d failed\n", part, fails); fflush(stdout); ExitProcess(fails); }
static void part1() {
    switch (step) {
    case 0: ck("hooked before the wardrobe script is there", hooked() && all(0xDD, 0x0B)); who_ = 0; loaded(); next(3); break;
    case 1: ck("all three numbers changed", all(0x1A, 0x90));
        dress(0, {BRA, JEANS, HAT}); next(.3); break;
    case 2: ck("a bra on: a noted top may come along", flag() == 0); dress(0, {JACKET, JEANS, HAT}); next(.3); break;
    case 3: ck("only a jacket on: it may not", flag() == 1); dress(0, {DRESS, HAT}); next(.3); break;
    case 4: ck("a dress on: it may", flag() == 0);
        dress(0, {BRA, JEANS, HAT}); dress(1, {BRA, JEANS, HAT});
        ck("bra taken off, preview: no tank", check(1, {JEANS, HAT}, 0) && is({JEANS, HAT}));
        ck("then Lucia: no tank", check(0, {JEANS, HAT}, 0) && is({JEANS, HAT}));
        dress(0, {JEANS, HAT});
        ck("jeans taken off too: nothing added", check(1, {HAT}, 0) && is({HAT})); check(0, {HAT}, 0); dress(0, {HAT});
        ck("jacket selected: no tank, no shorts", check(1, {HAT, JACKET}, JACKET) && is({HAT, JACKET}));
        ck("tank selected by the player: stays, no shorts", check(1, {HAT, TANK}, TANK) && is({HAT, TANK}));
        ck("tank selected, only put in by the check: stays", check(1, {HAT}, TANK) && is({HAT, TANK}));
        ck("skirt selected: only the skirt", check(1, {HAT, SKIRT}, SKIRT) && is({HAT, SKIRT}));
        dress(0, {DRESS, HAT});
        ck("dress taken off: nothing added", check(1, {HAT}, 0) && is({HAT}));
        ck("dress, jeans selected: no top added", check(1, {HAT, JEANS}, JEANS) && is({HAT, JEANS}));
        ck("dress, bra selected: no pants added", check(1, {HAT, BRA}, BRA) && is({HAT, BRA}));
        ck("and Lucia gets that whole outfit", check(0, {HAT, JEANS, TANK}, 0) && is({HAT, JEANS, TANK}));
        dress(0, {HAT});
        who_ = 4; ck("playing Jason: Lucia stays as she is", check(0, {HAT}, 0) && is({HAT})); who_ = 0;
        ck("a stranger is filled in as always", check(2, {HAT}, 0) && is({HAT, TANK, SHORTS}));
        ck("complete outfit: nothing changes", check(0, {TEE, JEANS, JACKET}, 0) && is({TEE, JEANS, JACKET}));
        refuse = true; ck("refused: the answer and the list stay as they are", !check(1, {HAT}, 0) && is({HAT, TANK, SHORTS})); refuse = false;
        { nested = true; const int c = checks; ck("the check calling itself", check(1, {HAT}, 0) && is({HAT}) && checks == c + 2); }
        memcpy(code + kNoted, kNotedBefore, kNotedLen); for (u32 x : AT) { code[x] = 0xDD; code[x + 1] = 0x0B; } next(3); break;
    case 5: ck("script loaded again: changed again", all(0x1A, 0x90));
        { FILE* f = fopen("undresseverything_log.txt", "rb"); static char b[20000]; if (f) { fread(b, 1, 19999, f); fclose(f); } ck("log written", strstr(b, "check LOADING") && strstr(b, "check preview") && strstr(b, "taken out again: 00000102") && strstr(b, "PLAYER wears")); }
    default: done(); }
}
static void part5() {                                  // the three switches
    switch (step) {
    case 0: loaded(); ini("HideUndies", "1"); ini("UnderwearNude", "1"); ini("CompanionAsLeft", "1"); next(4.5); break;
    case 1: dress(0, {HAT, TEE, JEANS});
        ck("undies added under a skirt: off", check(0, {HAT, TEE, SKIRT}, 0) && is({HAT, TEE, SKIRT}));
        ck("undies already in the outfit: off", check(0, {HAT, TEE, SKIRT, GUNDIES}, 0) && is({HAT, TEE, SKIRT}));
        ck("underwear of your own stays", check(0, {HAT, TEE, SKIRT, BRIEFS}, 0) && is({HAT, TEE, SKIRT, BRIEFS}));
        ck("premade underwear: nude", check(0, {HAT, SBRIEFS, BALBRA}, 0) && is({HAT}));
        ck("premade nightwear: nude", check(0, {HAT, SBRIEFS, WTANK}, 0) && is({HAT}));
        ck("white tank with jeans stays", check(0, {HAT, WTANK, JEANS}, 0) && is({HAT, WTANK, JEANS}));
        ck("white tank with jeans over the briefs stays", check(0, {HAT, WTANK, JEANS, SBRIEFS}, 0) && is({HAT, WTANK, JEANS}));
        ck("white tank picked, nothing below: stays", check(0, {HAT, WTANK}, WTANK) && is({HAT, WTANK}));
        who_ = 4;
        ck("playing Jason, Lucia topless: stays so", check(0, {HAT, JEANS}, 0) && is({HAT, JEANS}));
        ck("playing Jason, Lucia's complete outfit: not touched", check(0, {HAT, TEE, JEANS, JACKET}, 0) && is({HAT, TEE, JEANS, JACKET}));
        ck("playing Jason, Lucia in underwear: nude", check(0, {HAT, SBRIEFS, BALBRA}, 0) && is({HAT}));
        ck("playing Jason, a stranger in it: not touched", check(2, {HAT, SBRIEFS, BALBRA}, 0) && is({HAT, SBRIEFS, BALBRA}));
        who_ = 0; ck("playing Lucia, Jason: the same", check(4, {HAT, JEANS}, 0) && is({HAT, JEANS}));
        ini("HideUndies", "0"); ini("UnderwearNude", "0"); ini("CompanionAsLeft", "0"); next(2.6); break;
    case 2: ck("HideUndies=0: undies stay", check(0, {HAT, TEE, SKIRT}, 0) && is({HAT, TEE, SKIRT, GUNDIES}));
        ck("UnderwearNude=0: both outfits as in the game", check(0, {HAT, SBRIEFS, WTANK}, 0) && is({HAT, SBRIEFS, WTANK}) && check(0, {HAT, SBRIEFS, BALBRA}, 0) && is({HAT, SBRIEFS, BALBRA}));
        ck("the bra the game puts on her in bed stays too", check(0, {HAT, JEANS, BALBRA}, 0) && is({HAT, JEANS, BALBRA}));
        ck("she herself still gets no fillers", check(0, {HAT}, 0) && is({HAT}));
        who_ = 4; ck("CompanionAsLeft=0: Lucia is filled in as always", check(0, {HAT}, 0) && is({HAT, TANK, SHORTS}));
    default: done(); }
}
static void part12() {
   
    switch (step) {
    case 0: *(u32*)(prog + 0x10) = PROGRAM + 1; next(3); break;
    case 1: ck("another script of the same length: left alone", all(0xDD, 0x0B)); *(u32*)(prog + 0x10) = PROGRAM; *(u32*)(prog + 0xF8) = LENGTH - 8; next(3); break;
    case 2: ck("the same script in another version: left alone", all(0xDD, 0x0B)); *(u32*)(prog + 0xF8) = LENGTH; next(4); break;
    case 3: ck("the right one: changed", all(0x1A, 0x90)); VirtualFree(prog, 0, MEM_RELEASE); next(3); break;
    case 4: place(room(0x3014000000)); memset(code + kNoted, 0, kNotedLen); code[AT[2]] = 0; loaded(); next(6); break;
    case 5: ck("loaded elsewhere, not complete yet: nothing written", code[AT[0]] == 0xDD && code[AT[2]] == 0); place(prog); next(3.5); break;
    case 6: ck("complete: changed", all(0x1A, 0x90)); dress(0, {HAT}); ck("and still on", check(0, {HAT}, 0) && is({HAT})); VirtualFree(prog, 0, MEM_RELEASE); next(3); break;
    case 7: place(room(0x4014030000)); loaded(); next(16); break;
    case 8: ck("at a less round address: found all the same", ((u64)prog & 0xFFFFF) && all(0x1A, 0x90));
    default: done(); }
}
static void part13() {
    static u8 *one, *two;
    switch (step) {
    case 0: one = prog; place(room(0x3014000000)); two = prog; memset(code + kNoted, 0x33, kNotedLen); loaded(); place(one); loaded(); next(4); break;
    case 1: ck("the good copy is changed", all(0x1A, 0x90)); next(10); break;
    case 2: ck("the broken copy is left alone", two[0x180 + AT[0]] == 0xDD && two[0x180 + AT[2]] == 0xDD && two[0x180 + kNoted] == 0x33); dress(0, {HAT}); ck("and the mod stays on", all(0x1A, 0x90) && check(0, {HAT}, 0) && is({HAT}));
        place(two); next(5); break;
    case 3: ck("the other copy is good later on: changed too", all(0x1A, 0x90));
    default: done(); }
}
static void part14() {
    switch (step) {
    case 0: loaded(); next(2); break;
    case 1: ck("version not known yet: nothing done, no complaint", !hooked() && all(0xDD, 0x0B) && !said("NOTE")); version = 0x6AF783D4; next(4); break;
    case 2: ck("known: hooked and changed", hooked() && all(0x1A, 0x90) && !said("NOTE"));
    default: done(); }
}
static void part15() {
    static u8 *one, *two;
    switch (step) {
    case 0: loaded(); next(4); break;
    case 1: ck("the second copy says so and does nothing", said("loaded twice, this copy does nothing") == 1 && said("outfit check hooked after") == 1 && said(" started") == 1 && registered == 1 && all(0x1A, 0x90));
        dress(0, {HAT}); ck("the first one works", check(0, {HAT}, 0) && is({HAT})); one = prog; place(room(0x3014000000)); loaded(); two = prog; next(12); break;
    case 2: ck("found: not searched for any more", all(0xDD, 0x0B)); VirtualFree(one, 0, MEM_RELEASE); next(5); break;
    case 3: ck("gone: the other one is found and changed", prog == two && all(0x1A, 0x90) && said("loaded again") == 1);
    default: done(); }
}
static void part16() {                                 // the lists as in the log of 2 January 2027
    const u32 VEST = 0xAA9DECEF, BROWN = 0xCF6B169F, HOODIE = 0x200; kinds[HOODIE] = 0x70D4BE6A; kinds[VEST] = JACKETS;  // in case the game counts it as one
    auto on = [&](std::vector<u32> w, u32 vest) { w.push_back(vest); return check(0, w, vest); };
    switch (step) {
    case 0: loaded(); next(3); break;
    case 1:
        ck("armor on: nothing added", on({JEANS, JACKET, BRA, HAT}, VEST) && is({JEANS, JACKET, BRA, HAT, VEST}));
        ck("dressed without the jacket", check(0, {JEANS, BRA, HAT, VEST}, 0) && is({JEANS, BRA, HAT, VEST}));
        store.clear(); ck("armor off: the jacket is back", check(0, {JEANS, BRA, HAT}, 0) && is({JEANS, JACKET, BRA, HAT}));
        ck("worn the way it was", store.back().id == JACKET && store.back().way == 1);
        ck("asked again without it: back too", check(0, {HAT, BRA, JEANS}, 0) && is({JEANS, JACKET, BRA, HAT}));
        ck("she is dressed in it", check(0, {JEANS, JACKET, BRA, HAT}, 0) && is({JEANS, JACKET, BRA, HAT}));
        ck("jacket taken off after that: stays off", check(0, {JEANS, BRA, HAT}, 0) && is({JEANS, BRA, HAT}));
        on({JEANS, BRA}, VEST); ck("no jacket before the armor: none after it", check(0, {JEANS, BRA}, 0) && is({JEANS, BRA}));
        on({JEANS, JACKET}, VEST); ck("topless under it: only the jacket is back", check(0, {JEANS}, 0) && is({JEANS, JACKET}));
        check(0, {JEANS, JACKET}, 0); on({JEANS, HOODIE, TEE}, VEST); on({JEANS, TEE}, BROWN); ck("other armor in between, hoodie", check(0, {JEANS, TEE}, 0) && is({JEANS, TEE, HOODIE}));
        check(0, {JEANS, TEE, HOODIE}, 0); on({JEANS, JACKET, BRA}, VEST); ck("other clothes on since then: not added", check(0, {JEANS, TEE}, 0) && is({JEANS, TEE}));
        ck("and forgotten", check(0, {JEANS, BRA}, 0) && is({JEANS, BRA}));
        on({JEANS, JACKET, BRA}, VEST); ck("something picked instead: not added", check(0, {JEANS, BRA, HAT}, HAT) && is({JEANS, BRA, HAT}));
        on({JEANS, JACKET, BRA}, VEST); ck("another jacket picked: only that one", check(0, {JEANS, BRA, HOODIE}, HOODIE) && is({JEANS, BRA, HOODIE}));
        on({JEANS, JACKET, BRA}, VEST); ck("the preview and strangers aren't touched", check(1, {JEANS, BRA}, 0) && is({JEANS, BRA}) && check(2, {JEANS, BRA}, 0) && is({JEANS, BRA}));
        who_ = 4; ck("playing Jason: he doesn't get her jacket", check(4, {JEANS, BRA}, 0) && is({JEANS, BRA}));
        check(4, {JEANS, TEE, JACKET, 0x63EEBFA8}, 0x63EEBFA8); ck("Jason's own comes back", check(4, {JEANS, TEE}, 0) && is({JEANS, TEE, JACKET}));
        who_ = 0; on({JEANS, JACKET, BRA}, VEST); who_ = 3; check(0, {HAT}, 0); who_ = 0; ck("another save loaded: forgotten", check(0, {JEANS, BRA}, 0) && is({JEANS, BRA}));
        on({JEANS, JACKET, BRA}, VEST); refuse = true; ck("refused: not touched", !check(0, {JEANS, BRA}, 0) && is({JEANS, BRA})); refuse = false;
        ini("OnlyWatch", "1"); next(4.5); break;
    case 2: on({JEANS, JACKET, BRA}, VEST); ck("only watching: not added", check(0, {JEANS, BRA}, 0) && is({JEANS, BRA}));
        { FILE* f = fopen("undresseverything_log.txt", "rb"); static char b[40000]; if (f) { fread(b, 1, 39999, f); fclose(f); } ck("in the log", strstr(b, "back after the body armor: 00000108")); }
    default: done(); }
}
static std::vector<u32> ids(const std::string& s) { std::vector<u32> v; for (size_t i = 0; i + 8 <= s.size(); i += 9) v.push_back((u32)strtoul(s.substr(i, 8).c_str(), 0, 16)); return v; }
static void part6() {                                  // lines: kind <id> <kind>, or <whose> <picked> <answer> | before | after | expected
    static int cases = 0, bad = 0;
    switch (step) {
    case 0: loaded(); next(3); break;
    case 1: {
        FILE* f = fopen("replay.txt", "r"); static char b[20000]; ck("replay.txt is there", f != 0); if (!f) done();
        while (fgets(b, sizeof b, f)) {
            std::string s(b); while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            if (s[0] == '#') continue;
            if (s.compare(0, 5, "kind ") == 0) { kinds[(u32)strtoul(s.c_str() + 5, 0, 16)] = (u32)strtoul(s.c_str() + 14, 0, 16); continue; }
            const size_t p = s.find('|'), q = s.find('|', p + 1), r = s.find('|', q + 1);
            const char w = s[0]; const u32 pick = (u32)strtoul(s.c_str() + 2, 0, 16); refuse = s[11] == 'n';
            const std::vector<u32> before = ids(s.substr(p + 1, q - p - 1)), after = ids(s.substr(q + 1, r - q - 1)), want = ids(s.substr(r + 1));
            who_ = w == 'C' ? 4 : w == 'L' ? 3 : 0; given = &after; ++cases;
            if (check(w == 'p' ? 1 : 0, before, pick) == refuse || !is(want)) { ++bad; if (bad < 4) printf("  FAIL %.300s\n", s.c_str()); }
        }
        fclose(f); given = nullptr; refuse = false; who_ = 0; printf("  %d checks from real logs, %d wrong\n", cases, bad); ck("all as expected", cases > 100 && !bad); }
    default: done(); }
}
static u32 rnd() { static u32 x = 2463534242u; x ^= x << 13; x ^= x >> 17; return x ^= x << 5; }
static void part7() {
    switch (step) {
    case 0: loaded(); next(3); break;
    case 1: {
        std::vector<u32> all; for (auto& k : kinds) all.push_back(k.first);
        all.push_back(0x900); all.push_back(0x901); int bad = 0;                       // two pieces nobody knows the kind of
        for (int n = 0; n < 30000 && bad < 5; ++n) {
            std::set<u32> b, a; for (u32 i = rnd() % 7; i--;) b.insert(all[rnd() % all.size()]);
            a = b; for (u32 i = rnd() % 4; i--;) a.insert(all[rnd() % all.size()]);
            const std::vector<u32> before(b.begin(), b.end()), after(a.begin(), a.end());
            const u32 pick = rnd() % 2 && !after.empty() ? after[rnd() % after.size()] : 0; const int who = rnd() % 4;   // player, preview, companion, stranger
            who_ = who == 2 ? 4 : 0; given = &after; check(who == 1 ? 1 : who == 3 ? 2 : 0, before, pick);
            bool under = a.count(SBRIEFS) != 0, over = false; for (u32 x : a) { const u32 k = kinds.count(x) ? kinds[x] : 0; over |= k == PANTS || k == HOTP || k == DRESSES; }
            for (u32 x : a) {
                const u32 k = kinds.count(x) ? kinds[x] : 0; bool stay = true;
                if (x == GUNDIES || x == SBRIEFS || x == BALBRA || (x == WTANK && under && !over)) stay = false;
                else if (!b.count(x) && x != pick && (k == TOP || k == BRAS || k == JACKETS || k == PANTS || k == HOTP)) stay = false;
                if (who == 3) stay = true;
                if (stay != in(x)) { ++bad; printf("  FAIL who %d piece %X should %s\n", who, x, stay ? "stay" : "go"); }
            }
            if (store.size() > a.size()) ++bad;
        }
        given = nullptr; ck("30000 random outfits", !bad); next(1); break; }
    case 2: { FILE* f = fopen("undresseverything_log.txt", "rb"); fseek(f, 0, SEEK_END); const long n = ftell(f); char b[200] = {}; fseek(f, -150, SEEK_END); fread(b, 1, 150, f); fclose(f);
        ck("the log stops at 4 MB and says so", n > 4000000 && n < 5000000 && strstr(b, "the log is full")); }
    default: done(); }
}
static void part8() {
    DWORD o;
    switch (step) {
    case 0: VirtualProtect(code + 0x5E6000, 0x1000, PAGE_NOACCESS, &o); loaded(); next(3); break;
    case 1: VirtualProtect(code + 0x5E6000, 0x1000, PAGE_READWRITE, &o); ck("script can't be read yet: not touched, still on", all(0xDD, 0x0B) && (dress(0, {HAT}), check(0, {HAT}, 0)) && is({HAT})); next(3); break;
    case 2: ck("readable: changed", all(0x1A, 0x90)); code[AT[1]] = 0x55; next(3); break;
    case 3: ck("not given up at the first look", code[AT[0]] == 0x1A); next(9); break;
    case 4: ck("changed by something else later: ours put back, that one left alone", code[AT[0]] == 0xDD && code[AT[1]] == 0x55 && code[AT[2]] == 0xDD && !memcmp(code + kNoted, kNotedBefore, kNotedLen));
        ck("and the check works as always", check(0, {HAT}, 0) && is({HAT, TANK, SHORTS}));
    default: done(); }
}
static void part9() {                                  // also 10: unknown version
    switch (step) {
    case 0: loaded(); next(3); break;
    case 1: ck("script not touched", all(0xDD, 0x0B)); ck("the check works as always", check(0, {HAT}, 0) && is({HAT, TANK, SHORTS}));
        ck("not even hooked", !hooked()); if (part == 9) done(); next(5); break;
    case 2: ck("unknown version: said once, still nothing done", said("unknown game version (00001234)") == 1 && !hooked() && all(0xDD, 0x0B));
    default: done(); }
}
static void part11() {
    switch (step) {
    case 0: loaded(); next(3); break;
    case 1: ck("on without an ini", all(0x1A, 0x90)); dress(0, {HAT});
        ck("undies off by default", check(0, {HAT, TEE, SKIRT, GUNDIES}, 0) && is({HAT, TEE, SKIRT}));
        ck("underwear and nightwear stay by default", check(0, {HAT, SBRIEFS, BALBRA}, 0) && is({HAT, SBRIEFS, BALBRA}) && check(0, {HAT, SBRIEFS, WTANK}, 0) && is({HAT, SBRIEFS, WTANK}));
        who_ = 4; ck("the companion stays as she was left", check(0, {HAT}, 0) && is({HAT})); who_ = 0;
        { FILE* f = fopen("undresseverything_log.txt", "rb"); ck("no log", !f); if (f) fclose(f); }
    default: done(); }
}
static void part2() {
    switch (step) {
    case 0: code[AT[1]] = 0x55; loaded(); next(12); break;
    case 1: ck("script changed by something else: not touched", code[AT[0]] == 0xDD && code[AT[2]] == 0xDD); dress(0, {HAT}); ck("and the check works as always", check(0, {HAT}, 0) && is({HAT, TANK, SHORTS}));
    default: done(); }
}
static void part3() {
    switch (step) {
    case 0: loaded(); next(3); break;
    case 1: ck("hook refused: the script isn't touched", all(0xDD, 0x0B));
    default: done(); }
}
static void part4() {                                  // OnlyWatch, Log=0
    switch (step) {
    case 0: loaded(); next(3); break;
    case 1: ck("only watching: script as it was", all(0xDD, 0x0B)); dress(0, {HAT});
        ck("only watching: the game's list stays", check(0, {HAT}, 0) && is({HAT, TANK, SHORTS})); ini("OnlyWatch", "0"); next(4.5); break;
    case 2: ck("switched to 0: script changed", all(0x1A, 0x90)); ck("and the additions go", check(0, {HAT}, 0) && is({HAT})); ini("OnlyWatch", "1"); next(4.5); break;
    case 3: ck("back to 1: script put back", all(0xDD, 0x0B)); ck("and the list stays", check(0, {HAT}, 0) && is({HAT, TANK, SHORTS}));
        { FILE* f = fopen("undresseverything_log.txt", "rb"); char b[4000] = {}; if (f) { fread(b, 1, 3999, f); fclose(f); } ck("logged although Log=0", strstr(b, "only watching") && strstr(b, "would be taken out: 00000102")); }
    default: done(); }
}
X void scriptRegister(HMODULE, void (*m)()) { mainf = m; ++registered; } X void scriptUnregister(HMODULE) {} X DWORD getGameVersion() { return version; } X void* getGameBase() { return G; }
X void logLine(const char* s) { EnterCriticalSection(&cs); told += s; told += '\n'; printf("%s\n", s); fflush(stdout); LeaveCriticalSection(&cs); }
X void nativeInit(u64 i) { id = i; } X void nativePush64(u64) {}
X u64* nativeCall() { memset(ret, 0, sizeof ret); return ret; }
X int hookInstall(HMODULE, void* t, void* d, void** o, const void*, int) { if (part == 3) return 0; memcpy(o, (u8*)t + 2, 8); memcpy((u8*)t + 2, &d, 8); return 1; }
X void scriptWait(DWORD ms) { Sleep(ms < 10 ? 10 : ms > 100 ? 100 : ms); const double t = (GetTickCount() - t0) / 1000.0; if (t < 1 || t < nextT) return; static void (*const all[])() = {part1, part2, part3, part4, part5, part6, part7, part8, part9, part9, part11, part12, part13, part14, part15, part16}; all[part - 1](); }
X void prepare(int p) { InitializeCriticalSection(&cs); if (p == 10) version = 0x1234; if (p == 14) version = 0; }
X void run(int p) {
    part = p; t0 = GetTickCount(); setvbuf(stdout, 0, _IONBF, 0);
    G = (u8*)VirtualAlloc(0, 0xB070000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    static Ped peds[5]; memset(cells, 0xFF, sizeof cells); table_.first = peds[0].comp; table_.size = sizeof(Ped);
    *(u32*)(G + 0xABBEECC) = 8; *(u64*)(G + 0xABBEED8) = (u64)cells; *(u64*)(G + 0xABBEEE8) = (u64)&table_;
    for (int i = 0; i < 5; ++i) { Ped* q = P[i] = peds + i; *(u32*)(q->b + 0x9C) = 0x60000 | (i + 1); cells[(i + 1) * 8 + 7] = (uint16_t)i; *(u8**)(q->b + 0x20) = q->draw; *(u32*)(q->draw + 0x5C) = i + 1; *(u64*)(q->info + 0x60) = i < 2 ? 0x6B13 : 0x999 + i; q->name = i < 2 ? 0xD058819F : i == 4 ? 0x072B3FF4 : 0x55; *(u32**)(q->meta + 0x58) = &q->name; }
    stub(0x2772770, (void*)f_check); stub(0x1143140, (void*)f_list); stub(0x2777040, (void*)f_remove); stub(0x1D8E120, (void*)f_insert); stub(0x526E340, (void*)f_resolve); 
    stub(0x4E929D0, (void*)f_model); stub(0x4E59150, (void*)f_meta); stub(0x5172940, (void*)f_player); stub(0x3EB11F0, (void*)f_kind);
    static u32 tops[] = {TOP, BRAS, JACKETS, DRESSES, 0xB7174333, 0x96B79275, 0x690FFEE0, 0x70D4BE6A}, bottoms[] = {PANTS, HOTP, UNDER, DRESSES, 0xA0E3AB7F, 0x4E347DC1}, none[] = {0x98};
    auto set = [](u32 a, u32* l, u32 n) { *(u32*)(G + a) = n; *(u32**)(G + a + 4) = l; };
    set(0xAB568BC, tops, 8); set(0xAB568CC, bottoms, 6); set(0xAB568DC, none, 1); set(0xAB568EC, none, 1);
    *(u64*)(G + 0xAB56E38) = 1;
    place(room(0x2012000000));                         // there, but its header isn't complete until loaded()
    if (p == 1) { for (int i = 0; i < 400 && !hooked(); ++i) Sleep(5); Sleep(100);
        ck("hooked before the game's scripts start", hooked());
        dress(3, {HAT}); ck("loading: Lucia known by her name, no T-shirt", check(0, {HAT, SKIRT}, 0) && is({HAT, SKIRT}));
        *(u64*)(G + 0xAB56E38) = 0; ck("also with no player at all", check(0, {HAT}, 0) && is({HAT})); *(u64*)(G + 0xAB56E38) = 1;
        ck("loading: a stranger is filled in as always", check(2, {HAT}, 0) && is({HAT, TANK, SHORTS})); }
    else who_ = 0;
    mainf();
}
