/*
 * Wayfarer: an in-game cheat menu for Ocarina of Time Remake 1.1.1, by melianluthien. Loads as a
 * Switch ExeFS module (subsdk8), finds the game's `main`, hooks the controller and the graphics
 * present call, and shows the menu on R3.
 *
 * The hook plumbing (IPS trampolines + bridge table in main's bss) follows the layout
 * reverse-engineered from the Hyrule Cheat Menu rc1; see docs/RESEARCH.md.
 * GPL-3.0.
 */
typedef unsigned long long u64;
typedef unsigned int u32;
typedef unsigned char u8;

#include "font.h"
#include "panel.h"
#include "logo.h"
#include "icons.h"
#include "iconblob.h"
#include "blobs.h"

#define TITLE_ID        0x0400486024DEC000ull
#define MAIN_RX_SIZE    0x3c47000ull   /* size of main's executable region */
#define MAIN_MOD0_WORD  0x3c4705cu     /* word at main+4: offset of MOD0 */
#define BRIDGE_OFFSET   0x4E9F800ull   /* bridge table inside main's bss */
#define BRIDGE_BYTES    0x80ull

/* Where the IPS puts the actor trampoline's fallback (memory offset from main). build.py passes
 * mkips.ACTOR_FALLBACK so the module and the patch always agree on the cave layout. */
#ifndef WF_ACTOR_FALLBACK
#error "WF_ACTOR_FALLBACK comes from tools/build.py (mkips.ACTOR_FALLBACK)"
#endif
#define NVN_LOADER      0x129E290ull   /* main: fn(device, getProcAddress) */
#define NVN_TABLE       0x4c8dde8ull   /* main: pointers to the game's NVN function slots */

void *memset(void *d, int c, unsigned long n)
{
    u8 *p = d;
    while (n--) *p++ = (u8)c;
    return d;
}

void *memcpy(void *d, const void *s, unsigned long n)
{
    u8 *p = d;
    const u8 *q = s;
    while (n--) *p++ = *q++;
    return d;
}

/* ---- supervisor calls ------------------------------------------------- */

static void dbg(const char *s)
{
    u64 n = 0;
    while (s[n]) n++;
    register u64 x0 __asm__("x0") = (u64)s;
    register u64 x1 __asm__("x1") = n;
    __asm__ volatile("svc #0x27"
                     : "+r"(x0), "+r"(x1)
                     :
                     : "x2", "x3", "x4", "x5", "x6", "x7", "memory");
}

static void dbgx(const char *label, u64 v)
{
    char b[96];
    int n = 0;
    b[n++] = '[';
    for (const char *p = "wayfarer] "; *p; p++) b[n++] = *p;
    for (; *label && n < 70; label++) b[n++] = *label;
    b[n++] = ' ';
    b[n++] = '0';
    b[n++] = 'x';
    for (int i = 60; i >= 0; i -= 4) b[n++] = "0123456789abcdef"[(v >> i) & 15];
    b[n++] = '\n';
    b[n] = 0;
    dbg(b);
}

typedef struct {
    u64 base, size;
    u32 type, attr, perm, ipc, dev, pad;
} MemInfo;

static int query_memory(u64 addr, MemInfo *mi)
{
    register u64 x0 __asm__("x0") = (u64)mi;
    register u64 x1 __asm__("x1") = 0;
    register u64 x2 __asm__("x2") = addr;
    __asm__ volatile("svc #6"
                     : "+r"(x0), "+r"(x1)
                     : "r"(x2)
                     : "x3", "x4", "x5", "x6", "x7", "memory");
    return (int)x0;
}

static int get_program_id(u64 *out)
{
    register u64 x0 __asm__("x0") = 0;
    register u64 x1 __asm__("x1") = 0x12;            /* InfoType_ProgramId */
    register u64 x2 __asm__("x2") = 0xFFFF8001ull;   /* current process */
    register u64 x3 __asm__("x3") = 0;
    __asm__ volatile("svc #0x29"
                     : "+r"(x0), "+r"(x1)
                     : "r"(x2), "r"(x3)
                     : "x4", "x5", "x6", "x7", "memory");
    *out = x1;
    return (int)x0;
}

/* ---- time and "is the world running" ------------------------------------ */

/* Bumped with every build (vYYMMDD.N). */
#define WF_VERSION "v1.2.0"

static u64 now_ms(void)
{
    u64 t, f;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(t));
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
    f /= 1000;
    return f ? t / f : 0;
}

/* Stamped every time Link's update runs. The menu only opens (and stays open) while this is fresh,
 * which rules out the title screen, loading screens and the game's own menus. */
static volatile u64 g_link_tick;
#define WORLD_FRESH_MS 450
#define WORLD_STALE_CLOSE_MS 2500

static volatile int g_paused;     /* 1 while our pause request is held */

static int world_running(void)
{
    if (g_paused) return 1;
    u64 t = g_link_tick;
    return t && now_ms() - t < WORLD_FRESH_MS;
}

/* ---- menu state ------------------------------------------------------- */

#include "sdfile.h"
#include "destinations.h"
#include "spots.h"

#define TABS 5
enum { TAB_PLAYER, TAB_MOVES, TAB_ITEMS, TAB_WORLD, TAB_TELEPORT };
/* Player and Movement each hold seven rows: four in the left column, three in the right one. */
#define TAB_ROWS 7
#define LEFT_ROWS 4
/* No static pointer tables anywhere: the module has no relocations, so any
 * absolute address stored in data would be wrong at runtime. */
/* Strings live in one blob and are found by walking it: a chain of ifs can be
 * compiled into a table of pointers, which would need relocations. */
/* Rows 0..6 are the Player tab, 7..13 the Movement tab. */
static const char labels_blob[] =
    "God Mode\0Infinite Magic\0Infinite Rupees\0Infinite Ammo\0One Hit Kill\0Damage Mult\0Switch Age\0"
    "Chicken Gravity\0No Fall Damage\0Flight\0Noclip\0Movement Speed\0Jump Height\0Flight Speed";
static const char descs_blob[] =
    "Replenish your hearts automatically.\0"
    "Your magic never runs out.\0"
    "Your wallet is always full.\0"
    "Your ammo never runs out.\0"
    "Your hits kill ordinary enemies. Bosses are not affected.\0"
    "Left / Right: your hits do more damage to enemies.\0"
    "Switch between child and adult Link.\0"
    "Fall slowly, like carrying a chicken.\0"
    "Landing from any height does not hurt.\0"
    "Stick moves, ZR rises, ZL descends.\0"
    "Walk or fly through walls. Switch it off if Link drifts.\0"
    "Left / Right: run, swim and climb faster.\0"
    "Left / Right: jump higher.\0"
    "Left / Right: fly faster.";
/* What each row does, as the number activate() takes: 0..4 and 6..9 flip that cheat; 61 / 63 / 65 / 67 step
 * speed / jump / flight speed / damage up (one less steps down); 103 switches age. */
static const u8 row_what[2 * TAB_ROWS] = {0, 3, 1, 2, 8, 67, 103, 6, 7, 4, 9, 61, 63, 65};
static const char tabs_blob[] = "Player\0Movement\0Items\0World\0Teleport";
static const char wlabels_blob[] = "Save Position\0Return to Position\0Time of Day\0Free Camera";
static const char wdescs_blob[] =
    "Remember where you are standing.\0"
    "Go back to your saved spot.\0"
    "Left / Right: pick an hour. A: apply it.\0"
    "Fly the camera. Sticks move, ZR/ZL rise and descend, A speeds up.";
/* activate() numbers of the World rows: 100 time, 101 mark, 102 return, 104 free camera (105, last location, is on Teleport). */
static const u8 world_what[4] = {101, 102, 100, 104};
#include "items.h"
#define WORLD_ROWS 4
#define WORLD_LEFT 2          /* rows in the left column */
#define ITEM_BOTTLE 33        /* "Empty Bottle": stands for all five bottles */
#define BOTTLES 5
#define BOTTLE_KINDS 13       /* contents, in the order of the game's list and of the bottle icons */
#define BOTTLE_ITEM 200       /* inventory-edit "items" 200..204 set one bottle */
/* X / Y change the amount; the bottles are cycled with A instead, and Y opens their contents. */
#define ITEM_HAS_XY(i) (ITEM_IS_QTY(i) && (i) != ITEM_BOTTLE)
static const char bottle_blob[] =
    "Empty\0Red Potion\0Green Potion\0Blue Potion\0Blue Fire\0Fish\0Ruto's Letter\0Big Poe\0Poe\0Bugs\0Fairy\0Milk\0Half Milk";

static const char *nth(const char *blob, int i)
{
    while (i-- > 0) while (*blob++) {}
    return blob;
}
#define row_label(i) nth(labels_blob, (i))
#define row_desc(i) nth(descs_blob, (i))

static volatile int g_gen;       /* bumped whenever what the menu shows changes */
static volatile int g_cnt_gen;   /* bumped when only item counts changed: a much smaller repaint */
static volatile int g_open;      /* menu visible */
static volatile int g_sel;       /* selected row */
static volatile int g_dlg;       /* dialog shown: 0 none, 1 experimental warning, 2 first teleport, 3 replace the saved position */
static volatile int g_warned;    /* warning accepted this session */
static volatile int g_tpwarned;  /* the first-teleport notice was accepted this session */
static volatile int g_pending;   /* row waiting for the warning */
static volatile int g_tab;       /* one of TAB_* */
static volatile int g_tsel = 1;  /* selected row of the Teleport list; starts on the first place */
static volatile int g_tsub;      /* 1: showing the arrival spots of the selected place */
static volatile int g_ssel;      /* selected spot in that list */
static volatile int g_child_now = 1;   /* Link's age, refreshed by the actor update */
static volatile int g_has_back;  /* 1 once a teleport has stored where it started from */
static volatile int g_back_place = -1;   /* the place that is in, for the World tab; -1 unknown */
static volatile int g_tsort;     /* 0 alphabetical, 1 order of discovery */
static volatile u32 g_tfav;      /* bit n: destination n is a favorite (kept for this session only) */
#define TP_ROWS (TP_COUNT + 1)
#define TP_LAST 255              /* the first row of the Teleport list: Last Location, not a destination */
static u8 g_tlist[TP_ROWS];      /* the Teleport list: TP_LAST, then destination numbers in the order shown */
static int g_tl_ok;
static volatile int g_wsel;      /* selected World row */
static volatile int g_marked;   /* 1 once a position is saved (the World tab shows a green gem) */
static volatile int g_hour = 12; /* hour chosen on the World tab */
static volatile int g_isel;      /* selected inventory item */
static u32 g_icnt_tick;          /* the game thread recounts the pouch every so often */
static volatile int g_icnt_dirty;   /* ... or at once */
static volatile int g_bsub;      /* bottle picker: 0 closed, 1 choosing the bottle, 2 choosing its contents */
static volatile int g_bslot;     /* the bottle, 0..4 */
static volatile int g_bsel;      /* the contents under the cursor */
static volatile int g_bottle[BOTTLES] = {-1, -1, -1, -1, -1};   /* contents, -1 not owned, BOTTLE_KINDS unknown */
volatile int g_world_req;        /* 1 time, 2 mark, 3 return, 4 age, 6 last location: served on the game thread */
volatile int g_item_req;         /* (item * 256 + op) + 1: served on the game thread */
static volatile int g_icount[ITEM_COUNT];   /* what the pouch holds, refreshed while the Items tab is open */
extern volatile int g_tp_req;    /* set here, served on the game thread (cheats.h) */
static volatile int g_cheat[10]; /* God, Rupees, Items, Magic, Flight, Free camera, Chicken gravity, No fall damage, One Hit Kill, Noclip */
/* The four steppers' positions, in the order of their rows. One array, because picking between separate
 * variables made the compiler build a table of their addresses, which is wrong once the module is moved. */
static volatile int g_step[4];
#define g_speed  g_step[0]   /* 0..3: 1x, 1.5x, 2x, 3x */
#define g_jump   g_step[1]   /* 0..3: 1x, 2x, 3x, 5x */
#define g_fspeed g_step[2]   /* flight speed, 0..3: 1x, 2x, 3x, 5x */
#define g_dmg    g_step[3]   /* damage multiplier, 0..3: 1x, 2x, 4x, 8x */
static const char *volatile g_hit_name;   /* the last enemy whose damage was changed, for the log */
static volatile int g_msel;      /* selected Movement row */
static volatile int g_stk[4];    /* raw sticks: left x, y, right x, y (before the game sees them) */
static volatile u64 g_held;      /* raw buttons held */

enum { B_A = 0, B_B = 1, B_X = 2, B_Y = 3, B_R3 = 5, B_L = 6, B_R = 7, B_LEFT = 12, B_UP = 13, B_RIGHT = 14, B_DOWN = 15 };
#define BIT(n) (1ull << (n))

static void menu_input_inner(u64 e);
static void menu_input(u64 e)
{
    /* X / Y on an amount changes nothing on screen until the game has the new count (g_cnt_gen), and
     * repainting the whole panel on every held step cost the frame rate dearly. */
    int amount = g_open && !g_dlg && g_tab == TAB_ITEMS && !g_bsub && ITEM_HAS_XY(g_isel) &&
                 !(e & (BIT(B_A) | BIT(B_B) | BIT(B_R3) | BIT(B_L) | BIT(B_R) | BIT(B_LEFT) | BIT(B_UP) | BIT(B_RIGHT) | BIT(B_DOWN)));
    menu_input_inner(e);
    if (!amount || g_dlg) g_gen++;
}

/* what: 0..4 flip that cheat; 5 and 61 speed up, 60 slow down; 50 teleport to the selected destination;
 * 100 + n a World action (n: 0 time, 1 mark, 2 return, 3 age, 4 free camera);
 * 1000 + item * 256 + op an inventory edit. */
/* The order a first playthrough reaches the places (child dungeons, then the temples), after the usual walkthroughs. */
static const u8 tp_discovery[TP_COUNT] = {0, 19, 1, 3, 4, 31, 2, 9, 20, 11, 12, 13, 7, 14, 21, 5, 6, 8, 22, 10, 23, 28, 24, 15, 16, 17, 18, 25, 27, 26, 29, 30};

static int tp_before(const char *a, const char *b)
{
    for (;; a++, b++) {
        int x = *a >= 'a' && *a <= 'z' ? *a - 32 : *a, y = *b >= 'a' && *b <= 'z' ? *b - 32 : *b;
        if (x != y) return x < y;
        if (!x) return 0;
    }
}

/* Favorites and sort live in a small file on the SD card (src/sdfile.h): 'WFAV', favorites, sort, check. */
#define FAV_MAGIC 0x56414657u
static int g_fav_loaded;
static void fav_load(void)
{
    u32 d[4];
    g_fav_loaded = 1;
    if (!sd_load(d) || d[0] != FAV_MAGIC || (d[1] ^ d[2] ^ FAV_MAGIC) != d[3]) return;
    g_tfav = d[1] & (u32)((1ull << TP_COUNT) - 1);
    g_tsort = d[2] ? 1 : 0;
    g_tl_ok = 0;
}
static void fav_save(void)
{
    u32 d[4] = {FAV_MAGIC, g_tfav, (u32)g_tsort, 0};
    d[3] = d[1] ^ d[2] ^ FAV_MAGIC;
    sd_save(d);
}

/* Builds g_tlist: Last Location, then favorites, then the rest, each group in the chosen sort; keeps the same destination selected. */
static void tp_rebuild(void)
{
    int keep = g_tl_ok ? g_tlist[g_tsel] : -1;
    u8 base[TP_COUNT];
    for (int i = 0; i < TP_COUNT; i++) base[i] = g_tsort ? tp_discovery[i] : (u8)i;
    if (!g_tsort)
        for (int i = 1; i < TP_COUNT; i++) {
            u8 v = base[i];
            int j = i - 1;
            while (j >= 0 && tp_before(nth(tp_names, v), nth(tp_names, base[j]))) { base[j + 1] = base[j]; j--; }
            base[j + 1] = v;
        }
    int n = 0;
    g_tlist[n++] = TP_LAST;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < TP_COUNT; i++)
            if (((g_tfav >> base[i]) & 1) == (u32)(pass == 0)) g_tlist[n++] = base[i];
    g_tl_ok = 1;
    if (keep >= 0)
        for (int i = 0; i < TP_ROWS; i++) if (g_tlist[i] == keep) g_tsel = i;
}

/* The k-th arrival spot of a place for Link's age (index into the spot tables), or -1. */
static int spot_at(int place, int k)
{
    int age = g_child_now ? 0 : 1;
    for (int i = 0; i < SPOT_COUNT; i++)
        if (spot_place[i] == place && spot_age[i] == age && !k--) return i;
    return -1;
}

static int spot_count(int place)
{
    int n = 0;
    while (spot_at(place, n) >= 0) n++;
    return n;
}

#define TP_SPOT 1000     /* g_tp_req above this is a spot, not a place */

/* The right pane of Teleport lists every way into a place at Link's age. That is the named spots,
 * plus the place's usual entrance (its "base" destination) when none of them is that one. */
#define TP_BASE (-2)     /* tp_item: the usual entrance, which is not one of the spots */

/* Which spot of the place is its usual entrance: its position among the spots, or -1. */
static int base_among_spots(int place)
{
    int d = place * 6 + (g_child_now ? 0 : 3), s;
    const char *map = nth(tp_dest, d), *start = nth(tp_dest, d + 1);
    for (int k = 0; (s = spot_at(place, k)) >= 0; k++) {
        const char *m = nth(spot_dest, s * 3), *p = nth(spot_dest, s * 3 + 1);
        if (!tp_before(m, map) && !tp_before(map, m) && !tp_before(p, start) && !tp_before(start, p)) return k;
    }
    return -1;
}

/* 1 when the list needs the extra entrance row (never for a place this age cannot visit). */
static int base_extra(int place)
{
    return *nth(tp_dest, place * 6 + (g_child_now ? 0 : 3)) && base_among_spots(place) < 0;
}

/* Rows in the right pane. Last Location has one, once a teleport has stored where it started. */
static int tp_items(int place) { return place == TP_LAST ? g_has_back : spot_count(place) + base_extra(place); }

/* Row k of the list: a spot index, TP_BASE, or -1. */
static int tp_item(int place, int k)
{
    int extra = base_extra(place);
    if (extra && !k) return TP_BASE;
    return spot_at(place, k - extra);
}

/* The row the cursor starts on: the usual entrance, so A twice goes there. */
static int tp_base_row(int place)
{
    int k = base_among_spots(place);
    return k < 0 ? 0 : k;
}

static void activate(int what)
{
    if (what == 51) {
        int s = tp_item(g_tlist[g_tsel], g_ssel);
        if (s == TP_BASE) {
            g_tp_req = g_tlist[g_tsel] + 1;
            dbgx("teleport chosen", (u64)g_tlist[g_tsel]);
        } else if (s >= 0) {
            g_tp_req = TP_SPOT + s + 1;
            dbgx("teleport chosen, spot", (u64)s);
        } else {
            return;
        }
        g_open = 0;
    } else if (what >= 1000) {
        g_item_req = what - 1000 + 1;
    } else if (what == 104) {
        g_cheat[5] = !g_cheat[5];
        if (g_cheat[5]) g_open = 0;   /* look around with the menu closed; R3 reopens it */
    } else if (what >= 100) {
        g_world_req = what - 100 + 1;
        if (what != 101) g_open = 0;   /* the game is paused under the menu: close it so the change happens */
    } else if (what == 5 || what == 61) {
        g_speed = (g_speed + 1) & 3;
    } else if (what == 60) {
        g_speed = (g_speed + 3) & 3;
    } else if (what == 62) {
        g_jump = (g_jump + 3) & 3;
    } else if (what == 63) {
        g_jump = (g_jump + 1) & 3;
    } else if (what == 64) {
        g_fspeed = (g_fspeed + 3) & 3;
    } else if (what == 65) {
        g_fspeed = (g_fspeed + 1) & 3;
    } else if (what == 66) {
        g_dmg = (g_dmg + 3) & 3;
    } else if (what == 67) {
        g_dmg = (g_dmg + 1) & 3;
    } else {
        g_cheat[what] = !g_cheat[what];
    }
}

/* The first game-changing action of a session shows the warning. */
/* The dialog a request needs after the experimental warning, or 0. */
static int dialog_for(int what)
{
    if (what == 51 && !g_tpwarned) return 2;
    if (what == 101 && g_marked) return 3;
    return 0;
}

static void request(int what)
{
    int d = !g_warned ? 1 : dialog_for(what);
    if (d) { g_pending = what; g_dlg = d; }
    else activate(what);
}

static int is_stepper(int what) { return what > 60 && what < 100; }

/* The position (0..3) of the stepper that `what` raises. */
static int step_value(int what)
{
    return g_step[((what - 61) >> 1) & 3] & 3;   /* rows 61, 63, 65, 67 */
}

/* The bottle picker: the five bottles on the left, what to put in the chosen one on the right (5 a row). */
static void bottle_input(u64 e)
{
    if (g_bsub == 1) {
        if (e & (BIT(B_B) | BIT(B_LEFT))) g_bsub = 0;
        if (e & BIT(B_UP)) g_bslot = (g_bslot + BOTTLES - 1) % BOTTLES;
        if (e & BIT(B_DOWN)) g_bslot = (g_bslot + 1) % BOTTLES;
        if ((e & BIT(B_X)) && g_bottle[g_bslot] > 0) request(1000 + (BOTTLE_ITEM + g_bslot) * 256);   /* pour it out */
        else if (e & (BIT(B_A) | BIT(B_RIGHT))) {
            int k = g_bottle[g_bslot];
            g_bsel = k >= 0 && k < BOTTLE_KINDS ? k : 0;
            g_bsub = 2;
        }
        return;
    }
    int s = g_bsel;
    if ((e & BIT(B_B)) || ((e & BIT(B_LEFT)) && s % 5 == 0)) { g_bsub = 1; return; }
    if (e & BIT(B_LEFT)) s--;
    if ((e & BIT(B_RIGHT)) && s % 5 < 4 && s + 1 < BOTTLE_KINDS) s++;
    if ((e & BIT(B_UP)) && s >= 5) s -= 5;
    if ((e & BIT(B_DOWN)) && s / 5 < (BOTTLE_KINDS - 1) / 5) s = s + 5 < BOTTLE_KINDS ? s + 5 : BOTTLE_KINDS - 1;
    g_bsel = s;
    if (e & BIT(B_A)) request(1000 + (BOTTLE_ITEM + g_bslot) * 256 + s);
}

/* Holding X or Y on an item with an amount repeats it: nothing for a second, then a step every tenth. */
#define HOLD_FIRST_MS 1000
#define HOLD_NEXT_MS 100
static u64 g_hold_at[5];

/* e: the buttons just pressed, b: those down, on input reader idx. Returns e plus any repeat that is due. */
static u64 hold_repeat(u64 e, u64 b, u64 now, u64 idx)
{
    u64 xy = BIT(B_X) | BIT(B_Y);
    /* a new press, or moving the cursor, starts the wait again */
    if (e & (xy | BIT(B_LEFT) | BIT(B_UP) | BIT(B_RIGHT) | BIT(B_DOWN))) g_hold_at[idx] = now + HOLD_FIRST_MS;
    else if ((b & xy) && g_open && !g_dlg && g_tab == TAB_ITEMS && !g_bsub && ITEM_HAS_XY(g_isel) && now >= g_hold_at[idx]) {
        g_hold_at[idx] = now + HOLD_NEXT_MS;
        e |= b & xy;
    }
    return e;
}

static void menu_input_inner(u64 e)
{
    if (e & BIT(B_R3)) {
        if (!g_open && !world_running()) { dbg("[wayfarer] R3 ignored: the game is not running right now\n"); return; }
        g_open = !g_open;
        g_dlg = 0;
        g_ssel = 0;
        g_bsub = 0;
        if (g_open && !g_fav_loaded) fav_load();
        if (g_open) dbg("[wayfarer] menu open\n"); else dbg("[wayfarer] menu closed\n");
        return;
    }
    if (!g_open) return;
    if (g_dlg) {
        if (e & BIT(B_A)) {
            if (g_dlg == 1) g_warned = 1;
            if (g_dlg == 2) g_tpwarned = 1;
            g_dlg = g_dlg == 3 ? 0 : dialog_for(g_pending);
            if (!g_dlg) activate(g_pending);
        } else if (e & BIT(B_B)) {
            g_dlg = 0;
        }
        return;
    }
    if (e & BIT(B_L)) g_tab = (g_tab + TABS - 1) % TABS;
    if (e & BIT(B_R)) g_tab = (g_tab + 1) % TABS;
    if (e & (BIT(B_L) | BIT(B_R))) g_bsub = 0;
    if (g_tab == TAB_ITEMS && g_bsub) {
        bottle_input(e);
        return;
    }
    if (g_tab == TAB_TELEPORT && g_tsub) {
        int n = tp_items(g_tlist[g_tsel]);
        if (e & (BIT(B_B) | BIT(B_LEFT))) g_tsub = 0;
        else if (n) {
            if (e & BIT(B_UP)) g_ssel = (g_ssel + n - 1) % n;
            if (e & BIT(B_DOWN)) g_ssel = (g_ssel + 1) % n;
            if (e & BIT(B_A)) request(g_tlist[g_tsel] == TP_LAST ? 105 : 51);
        }
        return;
    }
    if (e & BIT(B_B)) { g_open = 0; return; }
    if (g_tab == TAB_PLAYER || g_tab == TAB_MOVES) {
        volatile int *sel = g_tab == TAB_PLAYER ? &g_sel : &g_msel;
        int s = *sel;
        if (e & BIT(B_UP)) s = (s + TAB_ROWS - 1) % TAB_ROWS;
        if (e & BIT(B_DOWN)) s = (s + 1) % TAB_ROWS;
        int what = row_what[g_tab * TAB_ROWS + s];
        /* the steppers are in the right column: Left lowers the value, and at 1x goes back across */
        if (is_stepper(what) && step_value(what)) {
            if (e & BIT(B_LEFT)) request(what - 1);
        } else if ((e & BIT(B_LEFT)) && s >= LEFT_ROWS) {
            *sel = s - LEFT_ROWS;
            return;
        }
        if (is_stepper(what)) {
            if (e & BIT(B_RIGHT)) request(what);
        } else if ((e & BIT(B_RIGHT)) && s < LEFT_ROWS) {
            s += LEFT_ROWS;
            if (s >= TAB_ROWS) s = TAB_ROWS - 1;
        }
        *sel = s;
        if (e & BIT(B_A)) request(row_what[g_tab * TAB_ROWS + s]);
    } else if (g_tab == TAB_ITEMS) {
        int s = g_isel;
        if (e & BIT(B_LEFT)) s = s > 0 ? s - 1 : ITEM_COUNT - 1;
        if (e & BIT(B_RIGHT)) s = s < ITEM_COUNT - 1 ? s + 1 : 0;
        if ((e & BIT(B_UP)) && s >= 12) s -= 12;
        if ((e & BIT(B_DOWN)) && s + 12 < ITEM_COUNT) s += 12;
        g_isel = s;
        if (s == ITEM_BOTTLE && (e & BIT(B_Y))) {
            g_bsub = 1;
            g_bslot = 0;
            g_icnt_dirty = 1;
            return;
        }
        if (e & BIT(B_A)) request(1000 + s * 256 + 200);
        if (ITEM_HAS_XY(s)) {
            if (e & BIT(B_X)) request(1000 + s * 256 + 65);
            if (e & BIT(B_Y)) request(1000 + s * 256 + 63);
        }
    } else if (g_tab == TAB_WORLD) {
        if (e & BIT(B_UP)) g_wsel = (g_wsel + WORLD_ROWS - 1) % WORLD_ROWS;
        if (e & BIT(B_DOWN)) g_wsel = (g_wsel + 1) % WORLD_ROWS;
        /* the first WORLD_LEFT rows are the left column; on the time stepper Left and Right set the hour */
        if (world_what[g_wsel] == 100) {
            if (e & BIT(B_LEFT)) g_hour = (g_hour + 23) % 24;
            if (e & BIT(B_RIGHT)) g_hour = (g_hour + 1) % 24;
        } else if ((e & BIT(B_RIGHT)) && g_wsel < WORLD_LEFT) {
            g_wsel += WORLD_LEFT;
        } else if ((e & BIT(B_LEFT)) && g_wsel >= WORLD_LEFT) {
            g_wsel -= WORLD_LEFT;
        }
        if (e & BIT(B_A)) request(world_what[g_wsel]);
    } else if (g_tab == TAB_TELEPORT) {
        if (!g_tl_ok) tp_rebuild();
        if (e & BIT(B_UP)) g_tsel = (g_tsel + TP_ROWS - 1) % TP_ROWS;
        if (e & BIT(B_DOWN)) g_tsel = (g_tsel + 1) % TP_ROWS;
        if ((e & (BIT(B_A) | BIT(B_RIGHT))) && tp_items(g_tlist[g_tsel])) {
            g_tsub = 1;
            g_ssel = g_tlist[g_tsel] == TP_LAST ? 0 : tp_base_row(g_tlist[g_tsel]);
            return;
        }
        if ((e & BIT(B_X)) && g_tlist[g_tsel] != TP_LAST) { g_tfav ^= 1u << g_tlist[g_tsel]; tp_rebuild(); fav_save(); }
        if (e & BIT(B_Y)) { g_tsort = !g_tsort; tp_rebuild(); fav_save(); }
    }
}

/* ---- the controller hook ---------------------------------------------- */

static u64 g_base;          /* runtime address of main */

/* Pausing while the menu is open uses the game's own "GameOverPause" request, which stops actors,
 * physics and timers but not the music. Requests are counted, so ours is released exactly once. */
#define FN_PAUSE_REQUEST 0xafb980ull   /* (name hash) -> nonzero when this is the only holder */
#define FN_PAUSE_RELEASE 0xafba70ull
#define H_GAME_PAUSE     0xb5b0a658u
static int g_pause_refused;

static void pause_sync(void)
{
    int (*req)(u32) = (int (*)(u32))(g_base + FN_PAUSE_REQUEST);
    void (*rel)(u32) = (void (*)(u32))(g_base + FN_PAUSE_RELEASE);
    int want = g_open;
    if (want && !g_paused && !g_pause_refused && world_running()) {
        if (req(H_GAME_PAUSE)) {
            g_paused = 1;
            dbg("[wayfarer] game paused\n");
        } else {   /* unknown or already held: take our request back and leave the game running */
            rel(H_GAME_PAUSE);
            g_pause_refused = 1;
            dbg("[wayfarer] pause refused; the game keeps running under the menu\n");
        }
    } else if (!want) {
        g_pause_refused = 0;
        if (g_paused) {
            rel(H_GAME_PAUSE);
            g_paused = 0;
            dbg("[wayfarer] game resumed\n");
        }
    }
}

static void paused_step(void);   /* cheats.h: what the menu still does while Link's update is stopped */
static u64 g_prev[5];       /* previous buttons per hooked input function */

/* The buttons the menu reacts to, and the ones that repeat while held. */
#define DPAD_BITS (BIT(B_LEFT) | BIT(B_UP) | BIT(B_RIGHT) | BIT(B_DOWN))
#define MENU_BITS (DPAD_BITS | BIT(B_A) | BIT(B_B) | BIT(B_X) | BIT(B_Y) | BIT(B_R3) | BIT(B_L) | BIT(B_R))
#define REPEAT_FIRST_MS 300
#define REPEAT_NEXT_MS 90
static u64 g_repeat_at[5];  /* when a held direction acts again */

/* Offsets (from main) of the five input functions the hooks call through to. */
const u64 wf_npad_fn[5] = {0x3c427f0, 0x3c42810, 0x3c42820, 0x3c42800, 0x3c42830};

/*
 * Replaces a call to one of the game's pad-state readers
 *   long fn(State *out, int count, const u32 *npad_id)
 * Calls the original, feeds button edges to the menu, and hides all input from
 * the game while the menu is open. State layout: u64 sample, u64 buttons,
 * s32 stickL[2], s32 stickR[2], u32 attributes, stride 0x28.
 */
long wf_npad(void *out, int count, const u32 *id, u64 fn_off, u64 idx)
{
    long (*orig)(void *, int, const u32 *) = (long (*)(void *, int, const u32 *))(g_base + fn_off);
    long n = orig(out, count, id);
    if (n >= 1 && id && (*id == 0 || *id == 0x20)) {
        u8 *o = (u8 *)out;
        int was_open = g_open;
        if (*(u32 *)(o + 0x20) & 1) {   /* connected */
            u64 b = *(u64 *)(o + 8);
            u64 e = b & ~g_prev[idx];
            g_prev[idx] = b;
            g_stk[0] = *(int *)(o + 0x10); g_stk[1] = *(int *)(o + 0x14);
            g_stk[2] = *(int *)(o + 0x18); g_stk[3] = *(int *)(o + 0x1c);
            g_held = b;
            if (e & DPAD_BITS) {
                g_repeat_at[idx] = now_ms() + REPEAT_FIRST_MS;
            } else if (g_open && (b & DPAD_BITS) && now_ms() >= g_repeat_at[idx]) {
                g_repeat_at[idx] = now_ms() + REPEAT_NEXT_MS;
                e |= b & DPAD_BITS;
            }
            e = hold_repeat(e, b, now_ms(), idx);
            if (e & MENU_BITS) menu_input(e);
        } else {
            g_prev[idx] = 0;
        }
        if (g_open && !g_paused && now_ms() - g_link_tick > WORLD_STALE_CLOSE_MS) {
            g_open = 0;
            g_dlg = 0;
            g_gen++;
            dbg("[wayfarer] menu closed: the game stopped running\n");
        }
        pause_sync();
        if (g_paused) paused_step();
        if (was_open || g_open) {
            g_stk[0] = g_stk[1] = g_stk[2] = g_stk[3] = 0;   /* the menu is not a joystick for the cheats */
            g_held = 0;
        }
        if (was_open || g_open || g_cheat[5]) {   /* menu or free camera: the game sees no input */
            for (long i = 0; i < n; i++) {
                u8 *s = o + i * 0x28;
                *(u64 *)(s + 8) = 0;
                *(u64 *)(s + 0x10) = 0;
                *(u64 *)(s + 0x18) = 0;
            }
        } else if (g_cheat[4]) {   /* flight: the stick and ZL/ZR steer the flight, not Link */
            for (long i = 0; i < n; i++) {
                u8 *s = o + i * 0x28;
                *(u64 *)(s + 8) &= ~(BIT(8) | BIT(9));
                *(u64 *)(s + 0x10) = 0;
            }
        }
    }
    return n;
}

#define THUNK(i, off)                              \
    ".global wf_thunk" #i "\nwf_thunk" #i ":\n"    \
    "  adrp x5, wf_npad_fn\n"                      \
    "  add  x5, x5, :lo12:wf_npad_fn\n"            \
    "  ldr  x3, [x5, #" #off "]\n"                 \
    "  mov  x4, #" #i "\n"                         \
    "  b    wf_npad\n"

__asm__(".section .text.thunks,\"ax\"\n" THUNK(0, 0) THUNK(1, 8) THUNK(2, 16) THUNK(3, 24) THUNK(4, 32) ".text\n");

extern char wf_thunk0[], wf_thunk1[], wf_thunk2[], wf_thunk3[], wf_thunk4[];

#include "cheats.h"

/* ---- NVN (graphics API) ----------------------------------------------- */

typedef void *(*GetProc)(void *, const char *);

static void *g_dev;
static void (*n_present)(void *, void *, int);
static void (*n_setTex)(void *, int, void *const *);
static int (*n_winInit)(void *, void *);
static void (*n_winFini)(void *);
static void (*n_getCrop)(void *, int *);
static int (*n_texW)(void *);
static int (*n_texH)(void *);
static int (*n_texFmt)(void *);
static int (*n_texTarget)(void *);
static int (*n_texSamples)(void *);
static void (*n_mpbDefaults)(void *);
static void (*n_mpbDev)(void *, void *);
static void (*n_mpbStorage)(void *, void *, u64);
static void (*n_mpbFlags)(void *, int);
static int (*n_mpInit)(void *, void *);
static u64 (*n_mpAddr)(void *);
static void *(*n_mpMap)(void *);
static void (*n_mpFlush)(void *, u64, u64);
static void (*n_mpInval)(void *, u64, u64);
static int (*n_syncInit)(void *, void *);
static int (*n_syncWait)(void *, u64);
static int (*n_cbInit)(void *, void *);
static void (*n_cbAddCmd)(void *, void *, u64, u64);
static void (*n_cbAddCtl)(void *, void *, u64);
static void (*n_cbBegin)(void *);
static u64 (*n_cbEnd)(void *);
static void (*n_qSubmit)(void *, int, u64 *);
static void (*n_qFlush)(void *);
static void (*n_cbFence)(void *, void *, int, int);
static void (*n_cbStride)(void *, long);
static void (*n_cbT2B)(void *, void *, void *, const int *, u64, int);
static void (*n_cbB2T)(void *, u64, void *, void *, const int *, int);
static void (*n_cbBarrier)(void *, int);
static u64 (*n_cbUsed)(void *);     /* optional: only for the log */

#define R(name, var)                                                          \
    do {                                                                       \
        *(void **)&var = gp(dev, name);                                        \
        if (!var) { dbg("[wayfarer] missing NVN function " name "\n"); return 0; } \
    } while (0)

static int resolve_nvn(void *dev, GetProc gp)
{
    R("nvnQueuePresentTexture", n_present);
    R("nvnWindowBuilderSetTextures", n_setTex);
    R("nvnWindowInitialize", n_winInit);
    R("nvnWindowFinalize", n_winFini);
    R("nvnWindowGetCrop", n_getCrop);
    R("nvnTextureGetWidth", n_texW);
    R("nvnTextureGetHeight", n_texH);
    R("nvnTextureGetFormat", n_texFmt);
    R("nvnTextureGetTarget", n_texTarget);
    R("nvnTextureGetSamples", n_texSamples);
    R("nvnMemoryPoolBuilderSetDefaults", n_mpbDefaults);
    R("nvnMemoryPoolBuilderSetDevice", n_mpbDev);
    R("nvnMemoryPoolBuilderSetStorage", n_mpbStorage);
    R("nvnMemoryPoolBuilderSetFlags", n_mpbFlags);
    R("nvnMemoryPoolInitialize", n_mpInit);
    R("nvnMemoryPoolGetBufferAddress", n_mpAddr);
    R("nvnMemoryPoolMap", n_mpMap);
    R("nvnMemoryPoolFlushMappedRange", n_mpFlush);
    R("nvnMemoryPoolInvalidateMappedRange", n_mpInval);
    R("nvnSyncInitialize", n_syncInit);
    R("nvnSyncWait", n_syncWait);
    R("nvnCommandBufferInitialize", n_cbInit);
    R("nvnCommandBufferAddCommandMemory", n_cbAddCmd);
    R("nvnCommandBufferAddControlMemory", n_cbAddCtl);
    R("nvnCommandBufferBeginRecording", n_cbBegin);
    R("nvnCommandBufferEndRecording", n_cbEnd);
    R("nvnQueueSubmitCommands", n_qSubmit);
    R("nvnQueueFlush", n_qFlush);
    R("nvnCommandBufferFenceSync", n_cbFence);
    R("nvnCommandBufferSetCopyRowStride", n_cbStride);
    R("nvnCommandBufferCopyTextureToBuffer", n_cbT2B);
    R("nvnCommandBufferCopyBufferToTexture", n_cbB2T);
    R("nvnCommandBufferBarrier", n_cbBarrier);
    *(void **)&n_cbUsed = gp(dev, "nvnCommandBufferGetCommandMemoryUsed");
    return 1;
}

/* Swapchain bookkeeping, filled by the wrapped window calls. */
#define MAXTEX 8
static void *g_win;
static void *g_tex[MAXTEX];
static int g_ntex;
static void *g_bld;
static void *g_bldtex[MAXTEX];
static int g_bldn;

static void wf_setTex(void *builder, int count, void *const *tex)
{
    n_setTex(builder, count, tex);
    g_bld = builder;
    g_bldn = count > MAXTEX ? MAXTEX : count;
    for (int i = 0; i < g_bldn; i++) g_bldtex[i] = tex[i];
}

static int wf_winInit(void *win, void *builder)
{
    int r = n_winInit(win, builder);
    if (builder == g_bld) {
        g_win = win;
        g_ntex = g_bldn;
        for (int i = 0; i < g_ntex; i++) g_tex[i] = g_bldtex[i];
    }
    return r;
}

static void wf_winFini(void *win)
{
    if (win == g_win) { g_win = 0; g_ntex = 0; }
    n_winFini(win);
}

/* GPU-visible scratch: command memory in the first 0x10000, then the panel pixels. */
#define POOL_BYTES 0x980000
#define BUF_OFF    0x10000
static u8 g_poolmem[POOL_BYTES] __attribute__((aligned(4096)));
static u8 g_pool[0x400] __attribute__((aligned(64)));
static u8 g_mpb[0x100] __attribute__((aligned(64)));
static u8 g_sync[0x100] __attribute__((aligned(64)));
static u8 g_cb[2][0x400] __attribute__((aligned(64)));
static u8 g_ctl[2][0x4000] __attribute__((aligned(16)));
static int g_ready, g_fail, g_logged;
#if WF_READBACK
static int g_timeouts;
#endif
static u8 *g_cpu;
static u64 g_gpu;

static int nvn_prepare(void)
{
    if (g_ready) return 1;
    n_mpbDefaults(g_mpb);
    n_mpbDev(g_mpb, g_dev);
    n_mpbStorage(g_mpb, g_poolmem, POOL_BYTES);
    n_mpbFlags(g_mpb, 0x24);               /* CPU cached | GPU cached */
    if (!n_mpInit(g_pool, g_mpb)) { dbg("[wayfarer] pool init failed\n"); return 0; }
    g_cpu = (u8 *)n_mpMap(g_pool);
    if (!g_cpu) g_cpu = g_poolmem;
    g_gpu = n_mpAddr(g_pool);
    if (!n_syncInit(g_sync, g_dev)) { dbg("[wayfarer] sync init failed\n"); return 0; }
    for (int i = 0; i < 2; i++)
        if (!n_cbInit(g_cb[i], g_dev)) { dbg("[wayfarer] cmdbuf init failed\n"); return 0; }
    g_ready = 1;
    dbg("[wayfarer] overlay ready\n");
    return 1;
}

/* Command memory inside the pool, below BUF_OFF. The second buffer records one copy per rectangle of
 * the frame's shape (at most 256 of them), so it is the big one. Every frame records the same commands
 * over the same memory. */
static void rec_begin(int i)
{
    n_cbAddCmd(g_cb[i], g_pool, i ? 0x4000 : 0, i ? 0xC000 : 0x1000);
    n_cbAddCtl(g_cb[i], g_ctl[i], 0x4000);
    n_cbBegin(g_cb[i]);
}

static void rec_submit(void *queue, int i)
{
    u64 h = n_cbEnd(g_cb[i]);
    n_qSubmit(queue, 1, &h);
}

/* ---- software drawing into the panel buffer ---------------------------- */

/* 1 = read the game pixels back and blend (translucent panel); needs the GPU fence to
 * work in the emulator, which it did not in the first try, so 0 = opaque panel. */
#ifndef WF_READBACK
#define WF_READBACK 0
#endif
#include "ui.h"

/* The GPU reads the pool, so the emulator watches it: every CPU write there costs far more than a
 * write to ordinary memory, and painting straight into it stalled a frame for over 100 ms. The panel
 * is therefore painted into g_work and only the 64-byte pieces that changed are copied to the pool;
 * g_mirror remembers what the pool holds, so the pool is never read back. */
#define SHADOW_BYTES 0x2D4000   /* 1080 x 680 at scale 2; a larger scale paints into the pool */
static u8 g_work[SHADOW_BYTES] __attribute__((aligned(64)));
static u8 g_mirror[SHADOW_BYTES] __attribute__((aligned(64)));

/* Copies what changed in g_work to the pool; returns the number of bytes written. */
static u64 upload_changes(u64 from, u64 bytes, int all)
{
    u64 *pool = (u64 *)(g_cpu + BUF_OFF), *work = (u64 *)g_work, *mirror = (u64 *)g_mirror;
    u64 first = bytes, last = 0, wrote = 0;
    for (u64 at = from; at < bytes; at += 64) {
        u64 *w = work + at / 8, *m = mirror + at / 8, differ = (u64)all;
        for (int i = 0; i < 8; i++) differ |= w[i] ^ m[i];
        if (!differ) continue;
        for (int i = 0; i < 8; i++) { m[i] = w[i]; pool[at / 8 + i] = w[i]; }
        if (at < first) first = at;
        last = at + 64;
        wrote += 64;
    }
    if (wrote) n_mpFlush(g_pool, BUF_OFF + first, last - first);
    return wrote;
}

/* counts_only: nothing but item counts changed since the last repaint. */
static void repaint(long stride, int S, int w, int h, int counts_only)
{
    static int mirrored_stride;   /* 0 while the pool holds something g_mirror does not know */
    static int told, told_part;
    u64 bytes = ((u64)stride * h + 63) & ~63ull;
    int shadow = bytes <= SHADOW_BYTES;
    u64 start = now_ms();
    g_px = shadow ? g_work : g_cpu + BUF_OFF;
    g_pitch = (int)stride;
    g_S = S;
    g_wpx = w;
    g_hpx = h;
    if (counts_only && mirrored_stride == (int)stride) {
        int y0, y1;
        if (!paint_counts(&y0, &y1)) return;
        if (y1 > PH) y1 = PH;
        u64 from = (u64)stride * y0 * S, to = ((u64)stride * y1 * S + 63) & ~63ull;
        u64 painted_at = now_ms();
        upload_changes(from, to, 0);   /* rows start on a 64-byte boundary: stride is a multiple of 64 */
        if (told_part < 6) {
            told_part++;
            dbgx("count paint ms", painted_at - start);
            dbgx("count upload ms", now_ms() - painted_at);
        }
        return;
    }
    paint_panel();
    u64 painted_at = now_ms(), wrote = bytes;
    if (shadow) {
        wrote = upload_changes(0, bytes, mirrored_stride != (int)stride);
        mirrored_stride = (int)stride;
    } else {
        n_mpFlush(g_pool, BUF_OFF, (u64)stride * h);
        mirrored_stride = 0;
    }
    if (told < 12) {
        told++;
        dbgx("paint ms", painted_at - start);
        dbgx("upload ms", now_ms() - painted_at);
        dbgx("upload bytes", wrote);
    }
}

static void draw_menu(void *queue, void *tex, void *win)
{
    if (g_fail) return;
    int fmt = n_texFmt(tex), tw = n_texW(tex), th = n_texH(tex);
    if (!g_logged) {
        g_logged = 1;
        dbgx("swapchain format", (u64)fmt);
        dbgx("swapchain width", (u64)tw);
        dbgx("swapchain height", (u64)th);
    }
    if (n_texTarget(tex) != 1 || n_texSamples(tex) > 1 || !(fmt == 37 || fmt == 55 || fmt == 56)) {
        dbg("[wayfarer] swapchain format unsupported; no overlay\n");
        g_fail = 1;
        return;
    }
    g_ri = fmt == 55 ? 2 : 0;
    g_bi = fmt == 55 ? 0 : 2;
    if (!nvn_prepare()) { g_fail = 1; return; }

    int crop[4] = {0, 0, tw, th};
    n_getCrop(win, crop);
    if (crop[2] <= 0 || crop[3] <= 0 || crop[0] < 0 || crop[1] < 0 || crop[0] + crop[2] > tw || crop[1] + crop[3] > th) {
        crop[0] = 0; crop[1] = 0; crop[2] = tw; crop[3] = th;
    }

    int S = (crop[3] + 135) / 540;
    if (S < 1) S = 1;
    for (;; S--) {
        int w = PW * S, h = PH * S;
        long stride = ((long)w * 4 + 0x3f) & ~0x3fL;
        if (w <= crop[2] && h <= crop[3] && stride * h <= POOL_BYTES - BUF_OFF) break;
        if (S <= 1) return;
    }
    int w = PW * S, h = PH * S;
    long stride = ((long)w * 4 + 0x3f) & ~0x3fL;
    int region[6] = {crop[0] + (crop[2] - w) / 2, crop[1] + (crop[3] - h) / 2, 0, w, h, 1};
    u64 buf = g_gpu + BUF_OFF;

#if WF_READBACK
    /* 1: copy the game's pixels under the panel into the buffer, wait for it. */
    rec_begin(0);
    n_cbBarrier(g_cb[0], 3);
    n_cbStride(g_cb[0], stride);
    n_cbT2B(g_cb[0], tex, 0, region, buf, 0);
    n_cbFence(g_cb[0], g_sync, 0, 0);
    rec_submit(queue, 0);
    n_qFlush(queue);   /* the emulator only runs queued work after a flush */
    if (n_syncWait(g_sync, 20000000ull) >= 2) {
        dbg("[wayfarer] copy wait failed\n");
        if (++g_timeouts >= 3) { g_fail = 1; dbg("[wayfarer] overlay disabled after repeated timeouts\n"); }
        return;
    }
    n_mpInval(g_pool, BUF_OFF, (u64)stride * h);

#endif
    /* 2: paint the panel into the buffer, but only when it changed: the GPU reads
     * this buffer every frame and nothing synchronises with it. */
    static int painted = -1, painted_cnt;
    if (painted != g_gen) {
        painted = g_gen;
        painted_cnt = g_cnt_gen;
        repaint(stride, S, w, h, 0);
    } else if (painted_cnt != g_cnt_gen) {
        painted_cnt = g_cnt_gen;
        repaint(stride, S, w, h, 1);
    }

    /* 3: copy it onto the screen. */
    rec_begin(1);
    n_cbStride(g_cb[1], stride);
    /* only the carved shape, so the game shows around and between the frame's curls */
    for (int i = 0; i < PANEL_RECT_COUNT; i++) {
        int x = panel_rects[i][0] * S, y = panel_rects[i][1] * S;
        int part[6] = {region[0] + x, region[1] + y, 0, panel_rects[i][2] * S, panel_rects[i][3] * S, 1};
        n_cbB2T(g_cb[1], buf + (u64)((long)y * stride + (long)x * 4), tex, 0, part, 0);
    }
    n_cbBarrier(g_cb[1], 3);
    static int told;
    if (!told && n_cbUsed) { told = 1; dbgx("overlay command bytes", n_cbUsed(g_cb[1])); }
    rec_submit(queue, 1);
}

static void wf_present(void *queue, void *win, int idx)
{
    if (g_open && win == g_win && idx >= 0 && idx < g_ntex) draw_menu(queue, g_tex[idx], win);
    n_present(queue, win, idx);
}

/*
 * Replaces the call to the game's NVN loader fn(device, getProcAddress): run it,
 * then (once) look up the functions we need and swap our wrappers into the
 * game's function-pointer slots.
 */
u64 wf_nvn_load(void *dev, GetProc gp)
{
    u64 r = ((u64 (*)(void *, void *))(g_base + NVN_LOADER))(dev, (void *)gp);
    static int done;
    if (!dev || !gp || done) return r;
    done = 1;

    if (!resolve_nvn(dev, gp)) return r;
    g_dev = dev;

    u64 offs[4];
    offs[0] = 0x0; offs[1] = 0x20; offs[2] = 0xa8; offs[3] = 0xb0;
    void *orig[4], *wrap[4];
    orig[0] = (void *)n_present; orig[1] = (void *)n_setTex; orig[2] = (void *)n_winInit; orig[3] = (void *)n_winFini;
    wrap[0] = (void *)wf_present; wrap[1] = (void *)wf_setTex; wrap[2] = (void *)wf_winInit; wrap[3] = (void *)wf_winFini;
    u64 *slot[4];
    for (int i = 0; i < 4; i++) {
        MemInfo mi;
        slot[i] = (u64 *)*(u64 *)(g_base + NVN_TABLE + offs[i]);
        if (!slot[i] || query_memory((u64)slot[i], &mi) != 0 || (mi.perm & 3) != 3 || *slot[i] != (u64)orig[i]) {
            dbgx("NVN slot mismatch, index", (u64)i);
            return r;
        }
    }
    for (int i = 0; i < 4; i++) *slot[i] = (u64)wrap[i];
    __asm__ volatile("dmb ish" ::: "memory");
    dbg("[wayfarer] NVN wrappers installed\n");
    return r;
}

/* ---- entry ------------------------------------------------------------ */

/* Bisecting builds: 0 = empty init, 1 = log one line only, 2 = full (default). */
#ifndef WF_VARIANT
#define WF_VARIANT 2
#endif
#if WF_VARIANT == 0
#define WF_INIT_SYM "_start"
#else
#define WF_INIT_SYM "wf_init"
#endif

void wf_init(void)
{
    if (WF_VARIANT == 1) {
        dbg("[wayfarer] variant B alive\n");
        return;
    }
    u64 pid = 0;
    if (get_program_id(&pid) != 0 || pid != TITLE_ID) {
        dbg("[wayfarer] not the expected title; idle\n");
        return;
    }

    MemInfo mi;
    u64 addr = (u64)(void *)&wf_init;
    u64 base = 0;
    for (int i = 0; i < 64; i++) {
        if (query_memory(addr, &mi) != 0) break;
        if (mi.perm == 5 && mi.size == MAIN_RX_SIZE && *(const u32 *)(mi.base + 4) == MAIN_MOD0_WORD) {
            base = mi.base;
            break;
        }
        if (mi.base == 0) break;
        addr = mi.base - 1;
    }
    if (!base) {
        dbg("[wayfarer] main not found; idle\n");
        return;
    }
    g_base = base;

    u64 slots = base + BRIDGE_OFFSET;
    if (query_memory(slots, &mi) != 0 || (mi.perm & 3) != 3 || mi.base + mi.size < slots + BRIDGE_BYTES) {
        dbg("[wayfarer] bridge table not writable; idle\n");
        return;
    }
    volatile u64 *t = (volatile u64 *)slots;
    for (int i = 0; i < (int)(BRIDGE_BYTES / 8); i++) {
        if (t[i]) {
            dbg("[wayfarer] bridge table occupied (another mod?); idle\n");
            return;
        }
    }

    t[0] = (u64)wf_thunk0;   /* 0x800 */
    t[1] = (u64)wf_thunk1;   /* 0x808 */
    t[2] = (u64)wf_thunk2;   /* 0x810 */
    t[3] = (u64)wf_thunk3;   /* 0x818 */
    t[4] = (u64)wf_thunk4;   /* 0x820 */
    t[5] = (u64)wf_nvn_load; /* 0x828 */
    t[6] = (u64)wf_fall;     /* 0x830 */
    t[10] = (u64)wf_swim;    /* 0x850 */
    t[11] = (u64)wf_climb;   /* 0x858 */
    wf_damage_back = base + DAMAGE_BACK;
    t[12] = (u64)wf_damage_thunk;   /* 0x860 */
    wf_actor_orig = base + WF_ACTOR_FALLBACK;   /* the actor trampoline's "pacibsp; b body" tail */
    t[9] = (u64)wf_actor_thunk; /* 0x848 */
    t[15] = (u64)wf_cam_hook;   /* 0x878 */
    __asm__ volatile("dmb ish" ::: "memory");
    /* size test for the embedded art: if the module loaded, these lines show the blob is mapped and readable */
    dbgx("icons bytes", (u64)(wf_icon_blob_end - wf_icon_blob));
    dbgx("icons count", ICON_COUNT);
    dbgx("icons checksum", icons_checksum());
    dbg("[wayfarer] " WF_VERSION " loaded; press R3 for the menu\n");
}

/* ---- module header: entry stub, MOD0, dynamic section ------------------ */

__asm__(
    ".section .text.entry,\"ax\"\n"
    ".global _start\n"
    "_start:\n"
    "  ret\n"
    "  .word mod0\n"                /* offset of MOD0 from the module base (base is 0) */

    ".section .data.mod0,\"aw\"\n"
    ".balign 8\n"
    "mod0:\n"
    "  .ascii \"MOD0\"\n"
    "  .word dynamic - mod0\n"
    "  .word __bss_start - . + 8\n"   /* bss start, relative to MOD0 */
    "  .word __bss_end - . + 8\n"
    "  .word 0\n"                      /* eh_frame_hdr start */
    "  .word 0\n"                      /* eh_frame_hdr end */
    "  .word __bss_start - . + 0x18\n" /* runtime module object: first bytes of bss, written by rtld */
    ".balign 8\n"
    "dynamic:\n"
    "  .quad 7,  wf_rela\n"            /* DT_RELA */
    "  .quad 8,  0\n"                  /* DT_RELASZ */
    "  .quad 9,  24\n"                 /* DT_RELAENT */
    "  .quad 0x6ffffff9, 0\n"          /* DT_RELACOUNT */
    "  .quad 6,  wf_symtab\n"          /* DT_SYMTAB */
    "  .quad 11, 24\n"                 /* DT_SYMENT */
    "  .quad 5,  wf_strtab\n"          /* DT_STRTAB */
    "  .quad 10, 4\n"                  /* DT_STRSZ */
    "  .quad 4,  wf_hash\n"            /* DT_HASH */
    "  .quad 12, " WF_INIT_SYM "\n"    /* DT_INIT */
    "  .quad 0,  0\n"                  /* DT_NULL */

    ".section .bss.modobj,\"aw\",@nobits\n"
    ".balign 16\n"
    "  .zero 0x400\n"
    ".section .rodata.dyn,\"a\"\n"
    ".balign 8\n"
    "wf_symtab:\n  .zero 24\n"
    "wf_strtab:\n  .zero 4\n"
    "wf_hash:\n  .word 1, 1, 0, 0\n"
    "wf_rela:\n"
    ".text\n");
