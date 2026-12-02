/* Inventory editor, time, mark/return position and age switch. Included by cheats.h after do_teleport.
 * These follow Hookshot's cheats (GPL-3.0); its offsets minus 0x80020000 are the ones used here. */

#define OFF_PS          0x4c7e0d0ull   /* -> holder -> pouch singleton */
#define OFF_ACTORINFO   0x4e6c060ull
#define OFF_WORLD       0x4c7e898ull   /* -> holder -> world manager */
#define FN_POUCH_EDIT   0x28b4a70ull   /* OneShotAddOrRemovePouchContent(event) */
#define SCRIPT_VT       0x3eea6d8ull
#define FN_SET_TIME     0x34522d0ull   /* (world manager, seconds since midnight) */
#define FN_GD_STRING    0xcb0ea0ull    /* (gd, u64 *out, hash) -> found; out = text pointer */
#define FN_CHANGE_POS   0x6b2530ull    /* (controller, float[4]) */
#define CTL_VT          0x4c34f10ull
#define H_BANC          0x1d6189dau    /* Sequence_CurrentBanc */

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int seq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* No cutscene playing and no map loading. */
static int game_ready(void)
{
    u64 b = g_base;
    u64 gh = *(u64 *)(b + OFF_GD_HOLDER), eh = *(u64 *)(b + OFF_EV_HOLDER);
    if (!gh || !eh || !*(u64 *)(b + OFF_PM)) return 0;
    void *gd = *(void **)gh, *em = *(void **)eh;
    if (!gd || !em) return 0;
    if (((FnEvent)(b + FN_EVENT))(em, 0)) return 0;
    u8 loading = 1;
    if (!((FnBoolGet)(b + FN_BOOLGET))(gd, &loading, H_LOADING) || loading) return 0;
    return 1;
}

static u8 g_ev[0x100 + 16] __attribute__((aligned(16)));

/* Adds (delta > 0) or removes (delta < 0) pouch content by name, as the game's own event does. -1 when not ready. */
static int pouch_change(const char *name, int delta)
{
    u64 b = g_base;
    u64 ps = *(u64 *)(b + OFF_PS), st = *(u64 *)(b + OFF_STATE);
    if (!ps || !*(u64 *)ps || !st || !*(u64 *)st || !*(u64 *)(b + OFF_ACTORDB) || !*(u64 *)(b + OFF_ACTORINFO) ||
        !delta || slen(name) >= 0x60) return -1;
    u8 *ev = g_ev;
    for (int i = 0; i < 0xe0; i++) ev[i] = 0;
    cpy((char *)ev + 0x80, name, 0x60);
    *(u64 *)(ev + 0x20) = (u64)ev + 0x60;
    *(u64 *)(ev + 0x30) = (u64)ev + 0x70;
    *(u64 *)(ev + 0x38) = (u64)ev + 0x68;
    *(u64 *)(ev + 0x48) = (u64)ev + 0x74;
    *(u64 *)(ev + 0x50) = (u64)ev + 0x74;
    *(u64 *)(ev + 0x60) = (u64)ev + 0x80;
    *(u64 *)(ev + 0x68) = b + SCRIPT_VT;
    *(u32 *)(ev + 0x70) = (u32)delta;
    ((void (*)(void *))(b + FN_POUCH_EDIT))(ev);
    return (int)(*(u32 *)(ev + 0x18) >> 30);
}

static int pouch_count_name(const char *name)
{
    void *pm = *(void **)(g_base + OFF_PM);
    if (!pm || slen(name) >= 0x60) return -1;
    const char *np[2];
    np[0] = np[1] = name;
    return ((FnCount)(g_base + FN_POUCH_COUNT))(pm, np, 0, 0);
}

/* Masks share one slot; the game takes "Item_Mask_X" when adding one and may keep it as "Armor_Child_Mask_X". */
static int mask_alias(const char *name, char *alias)
{
    static const char pre[] = "Armor_Child_Mask_";
    for (int i = 0; i < 17; i++) if (name[i] != pre[i]) return 0;
    cpy(alias, "Item_Mask_", 64);
    cpy(alias + 10, name + 17, 54);
    return 1;
}

/* Songs are not counted by the pouch: the game keeps one "learned" flag per song in its game-data bool table
 * (found by watching what changes when a song is added). The slots follow the flags' alphabetical order. */
static const unsigned short song_flag[12] = {0x22d3, 0x22c7, 0x22cb, 0x22d0, 0x22d1, 0x22cf, 0x22c9, 0x22c8, 0x22d2, 0x22cd, 0x22ce, 0x22ca};

static u8 *song_flag_ptr(int item)
{
    u64 gh = *(u64 *)(g_base + OFF_GD_HOLDER);
    u64 gd = gh ? *(u64 *)gh : 0;
    if (!gd || !*(u64 *)(gd + 24)) return 0;
    u32 idx = song_flag[item - 70];
    if (idx >= *(u32 *)(gd + 16)) return 0;
    return (u8 *)(*(u64 *)(gd + 24) + idx * 24ull + 22);
}

/* Looks a hash up in one of the game-data maps (8-byte entries {hash, index}, open addressing). -1 if absent. */
static int gd_index(u64 mgr, u32 map_off, u32 size_off, u32 count_off, u32 hash)
{
    u64 table = *(u64 *)(mgr + map_off);
    u32 size = *(u32 *)(mgr + size_off);
    if (!table || !size) return -1;
    for (u32 probe = 0, slot = hash % size; probe < size; probe++, slot = (slot + 1) % size) {
        u32 key = *(u32 *)(table + slot * 8ull);
        if (!key) return -1;
        if (key != hash) continue;
        u32 index = *(u32 *)(table + slot * 8ull + 4);
        return index < *(u32 *)(mgr + count_off) ? (int)index : -1;
    }
    return -1;
}

/* The five bottles are save values, not pouch entries: PlayerStatus.AssignableItem.BottleInfo.Bottle{A..E}
 * .IsValid (bool: Link has it) and .BottleItem (enum: murmur3 of the content's name). */
static const u32 bottle_valid_key[BOTTLES] = {0xf39ce410, 0x000ff6ea, 0xf63b1194, 0xb7f052ce, 0xe27b136d};
static const u32 bottle_item_key[BOTTLES] = {0x7d48df76, 0x1edd164a, 0xb80c70a8, 0xe4c1b1fc, 0x365e1953};
static const u32 bottle_kind_code[BOTTLE_KINDS] = {
    0xbe69de49, 0xeaba6067, 0x049d37c1, 0xf383d6e5, 0x1c293517, 0x1e834ef8, 0x0f24e808,   /* Empty .. Letter */
    0xcdc21471, 0x02084f9e, 0x74d62ecb, 0x6f49e357, 0x73356827, 0xeef6e4b0};              /* BigPoe .. HalfMilk */

static int bottle_ptrs(int slot, u8 **valid, u32 **item)
{
    u64 gh = *(u64 *)(g_base + OFF_GD_HOLDER);
    u64 gd = gh ? *(u64 *)gh : 0;
    if (!gd || !*(u64 *)(gd + 24) || !*(u64 *)(gd + 0x258)) return 0;
    int b = gd_index(gd, 32, 44, 16, bottle_valid_key[slot]);
    int e = gd_index(gd, 0x260, 0x26c, 0x250, bottle_item_key[slot]);
    if (b < 0 || e < 0) return 0;
    *valid = (u8 *)(*(u64 *)(gd + 24) + b * 24ull + 22);
    *item = (u32 *)(*(u64 *)(gd + 0x258) + e * 0x38ull + 0x1c);
    return 1;
}

/* Contents of one bottle: -1 not owned (or unreadable), BOTTLE_KINDS for a value we do not know. */
static int bottle_read(int slot)
{
    u8 *valid;
    u32 *item;
    if (!bottle_ptrs(slot, &valid, &item) || !*valid) return -1;
    for (int k = 0; k < BOTTLE_KINDS; k++) if (bottle_kind_code[k] == *item) return k;
    return BOTTLE_KINDS;
}

/* kind 0..12 fills the bottle (giving it to Link if need be); BOTTLE_KINDS takes it away. */
static void bottle_write(int slot, int kind)
{
    u8 *valid;
    u32 *item;
    if (!bottle_ptrs(slot, &valid, &item)) { dbg("[wayfarer] bottle: save values not found\n"); return; }
    int keep = kind < BOTTLE_KINDS;
    *item = bottle_kind_code[keep ? kind : 0];
    *valid = (u8)keep;
    dbgx(keep ? "bottle filled, slot" : "bottle removed, slot", (u64)slot);
    g_icnt_dirty = 1;
}

static int bottle_count(void)
{
    u8 *valid;
    u32 *item;
    int n = 0;
    for (int i = 0; i < BOTTLES; i++) {
        if (!bottle_ptrs(i, &valid, &item)) return -1;
        n += *valid != 0;
    }
    return n;
}

static int item_count_of(int item)
{
    if (item == ITEM_BOTTLE) return bottle_count();
    const char *name = nth(item_pouch, item);
    char alias[64];
    int n = pouch_count_name(name);
    if (item >= 70 && item < 82) { u8 *f = song_flag_ptr(item); return f ? (*f ? 1 : 0) : 0; }
    if (!mask_alias(name, alias)) return n;
    int m = pouch_count_name(alias);
    return n > m ? n : m;
}

static void refresh_counts(void)
{
    if (!game_ready()) return;
    for (int i = 0; i < ITEM_COUNT; i++) {
        int c = item_count_of(i);
        if (c != g_icount[i]) { g_icount[i] = c; g_cnt_gen++; }
    }
    for (int i = 0; i < BOTTLES; i++) {
        int k = bottle_read(i);
        if (k == g_bottle[i]) continue;
        g_bottle[i] = k;
        g_gen++;
        dbgx("bottle slot", (u64)i);
        dbgx("  holds (14 = none)", (u64)(k < 0 ? 14 : k));
    }
}

/* op 200: unlock (add one) or relock (remove all); op 0..127: add op - 64. */
static void item_edit(int item, int op)
{
    if (item >= BOTTLE_ITEM && item < BOTTLE_ITEM + BOTTLES) {
        if (op <= BOTTLE_KINDS) bottle_write(item - BOTTLE_ITEM, op);
        return;
    }
    if (item < 0 || item >= ITEM_COUNT) return;
    const char *name = nth(item_pouch, item);
    char alias[64];
    int is_mask = mask_alias(name, alias);
    int have = item_count_of(item);
    int delta = 0;
    if (item == ITEM_BOTTLE && op == 200) delta = have < BOTTLES ? 1 : -have;   /* 1, 2, 3, 4, 5, none, ... */
    else if (op == 200) delta = have > 0 ? -have : 1;
    else if (op < 128) delta = op - 64;
    if (!delta || have < 0) return;
    if (item == ITEM_BOTTLE) {   /* add fills the first missing bottle, remove takes the last one */
        for (int k = 0; k < BOTTLES && delta > 0; k++)
            if (bottle_read(k) < 0) { bottle_write(k, 0); delta--; }
        for (int k = BOTTLES - 1; k >= 0 && delta < 0; k--)
            if (bottle_read(k) >= 0) { bottle_write(k, BOTTLE_KINDS); delta++; }
        return;
    }
    if (is_mask && delta > 0) {   /* give back whichever mask is in the slot first */
        for (int i = 0; i < ITEM_COUNT; i++) {
            const char *on = nth(item_pouch, i);
            char oa[64];
            if (i == item || !mask_alias(on, oa)) continue;
            const char *sp[2];
            sp[0] = on;
            sp[1] = oa;
            for (int k = 0; k < 2; k++) {
                int held = pouch_count_name(sp[k]);
                if (held > 0) pouch_change(sp[k], -held);
            }
        }
        delta = 1;
    }
    int result = -1;
    if (item >= 70 && item < 82) {   /* songs: add through the game's own event, remove by clearing the flag */
        u8 *f = song_flag_ptr(item);
        if (delta < 0) { if (f) *f = 0; result = 0; }
        else { result = pouch_change(name, 1); f = song_flag_ptr(item); if (f) *f = 1; }
        g_icnt_dirty = 1;
        return;
    }
    if (is_mask && delta < 0) {
        const char *sp[2];
        sp[0] = name;
        sp[1] = alias;
        for (int k = 0; k < 2; k++) {
            int held = pouch_count_name(sp[k]);
            if (held > 0) result = pouch_change(sp[k], -held);
        }
    } else {
        result = pouch_change(is_mask ? alias : name, delta);
    }
    (void)result;
    g_icnt_dirty = 1;
}

static void set_time_hour(int hour)
{
    u64 b = g_base;
    u64 h = *(u64 *)(b + OFF_WORLD);
    u64 world = h ? *(u64 *)h : 0;
    if (!world || !*(u64 *)(world + 0x510) || hour < 0 || hour > 23) { dbg("[wayfarer] world clock unavailable\n"); return; }
    ((void (*)(u64, u64))(b + FN_SET_TIME))(world, (u64)hour * 3600);
    dbgx("time set to hour", (u64)hour);
}

/* Link's movement controller, found the way OneShotPhysicsCctChangePosition does. */
static u64 link_controller(u64 a)
{
    static const u8 off[4] = {80, 32, 16, 8};
    u64 c = *(u64 *)(a + 0x270);
    for (int i = 0; i < 4 && c; i++) c = *(u64 *)(c + off[i]);
    if (!c) return 0;
    u64 vt = *(u64 *)c;
    if (vt != g_base + CTL_VT || *(u64 *)(vt + 0xe8) != g_base + FN_CHANGE_POS) return 0;
    return c;
}

static u32 g_mark[4] __attribute__((aligned(16)));
static u64 g_mark_ctl;

static void do_mark(u64 a)
{
    u64 c = link_controller(a);
    if (!c) { dbg("[wayfarer] mark: controller not found\n"); return; }
    for (int i = 0; i < 3; i++) g_mark[i] = *(u32 *)(a + 796 + i * 4);
    g_mark[3] = 0;
    g_mark_ctl = c;
    g_marked = 1;
    dbg("[wayfarer] position marked\n");
    dbgx("mark x bits", g_mark[0]); dbgx("mark y bits", g_mark[1]); dbgx("mark z bits", g_mark[2]);
}

static void do_return(u64 a)
{
    u64 c = link_controller(a);
    if (!c || c != g_mark_ctl) { g_marked = 0; dbg("[wayfarer] return: no mark on this map\n"); return; }
    static u32 arg[4] __attribute__((aligned(16)));
    for (int i = 0; i < 4; i++) arg[i] = g_mark[i];
    ((void (*)(u64, u32 *))(g_base + FN_CHANGE_POS))(c, arg);
    dbg("[wayfarer] returned to the mark\n");
}

/* ---- return to the last location --------------------------------------- */

/* Where a teleport started from: map, position and age. Kept for this session only. */
typedef struct { char banc[80]; u32 pos[4]; int child; } BackSpot;
static BackSpot g_back, g_back_to;
static int g_back_phase;        /* 0 idle, 1 requested, 2 the map change is under way */
static u64 g_back_ms, g_back_ok_ms;

static int current_banc(char *out, int cap)
{
    u64 gh = *(u64 *)(g_base + OFF_GD_HOLDER);
    void *gd = gh ? *(void **)gh : 0;
    u64 text = 0;
    out[0] = 0;
    if (!gd || !((int (*)(void *, u64 *, u32))(g_base + FN_GD_STRING))(gd, &text, H_BANC) || !text) return 0;
    return cpy(out, (const char *)text, cap) && out[0];
}

static int back_capture(u64 a, BackSpot *s)
{
    if (!game_ready() || !current_banc(s->banc, 80)) return 0;
    for (int i = 0; i < 3; i++) s->pos[i] = *(u32 *)(a + 796 + i * 4);
    s->pos[3] = 0;
    s->child = link_is_child();
    return 1;
}

/* The Teleport place a map belongs to, or -1. */
static int place_of(const char *banc)
{
    for (int i = 0; i < SPOT_COUNT; i++)
        if (seq(nth(spot_dest, i * 3), banc)) return spot_place[i];
    return -1;
}

/* Loads the stored map through one of its arrival spots; back_step() then moves Link to the position. */
static void do_back(u64 a)
{
    if (!g_has_back) { dbg("[wayfarer] last location: none stored yet\n"); return; }
    if (g_back.child != link_is_child()) { dbg("[wayfarer] last location: it was visited at the other age\n"); return; }
    int s = -1;
    for (int pass = 0; pass < 2 && s < 0; pass++)
        for (int i = 0; i < SPOT_COUNT; i++)
            if (!spot_xyz[i] && (pass || spot_age[i] == (g_back.child ? 0 : 1)) && seq(nth(spot_dest, i * 3), g_back.banc)) { s = i; break; }
    if (s < 0) { dbg("[wayfarer] last location: no way into that map\n"); return; }
    BackSpot from;
    int have = back_capture(a, &from);
    g_back_to = g_back;
    if (!do_teleport_spot(a, s)) return;
    if (have) { g_back = from; g_back_place = place_of(from.banc); }   /* so the same row goes back and forth */
    g_back_phase = 1;
    g_back_ms = now_ms();
}

static void back_step(u64 a)
{
    if (!g_back_phase) return;
    u64 now = now_ms();
    if (now - g_back_ms > 60000) { g_back_phase = 0; dbg("[wayfarer] last location: gave up waiting\n"); return; }
    if (g_back_phase == 1) {
        if (!game_ready()) { g_back_phase = 2; g_back_ok_ms = 0; }
        return;
    }
    char banc[80];
    if (!game_ready() || !current_banc(banc, 80) || !seq(banc, g_back_to.banc)) { g_back_ok_ms = 0; return; }
    if (!g_back_ok_ms) g_back_ok_ms = now;
    if (now - g_back_ok_ms < 700) return;        /* let the arrival settle */
    u64 c = link_controller(a);
    if (!c) return;
    static u32 arg[4] __attribute__((aligned(16)));
    for (int i = 0; i < 4; i++) arg[i] = g_back_to.pos[i];
    ((void (*)(u64, u32 *))(g_base + FN_CHANGE_POS))(c, arg);
    g_back_phase = 0;
    dbg("[wayfarer] back at the last location\n");
}

/* The game-data bool table: hash -> index at mgr+32 (size at +44), 24-byte entries at mgr+24 with the value at +22. */
static int gd_set_bool(void *gd, u32 hash, int value)
{
    u64 mgr = (u64)gd;
    u64 table = *(u64 *)(mgr + 32);
    u32 size = *(u32 *)(mgr + 44);
    if (!table || !size) return 0;
    for (u32 probe = 0, slot = hash % size; probe < size; probe++, slot = (slot + 1) % size) {
        u32 key = *(u32 *)(table + slot * 8ull);
        if (!key) return 0;
        if (key != hash) continue;
        u32 index = *(u32 *)(table + slot * 8ull + 4), count = *(u32 *)(mgr + 16);
        if (index >= count) return 0;
        *(u8 *)(*(u64 *)(mgr + 24) + index * 24ull + 22) = value ? 1 : 0;
        return 1;
    }
    return 0;
}

/* Age: flips Sequence_IsChildhood and reloads this map (or the Market) through the teleport. */
static void do_age(u64 a)
{
    u64 b = g_base;
    u64 gh = *(u64 *)(b + OFF_GD_HOLDER);
    void *gd = gh ? *(void **)gh : 0;
    if (!gd) return;
    u64 child_word = 1;
    if (!((FnBoolGet)(b + FN_BOOL2))(gd, (u8 *)&child_word, H_CHILD)) { dbg("[wayfarer] age: flag not found\n"); return; }
    int child = (child_word & 1) != 0;
    char current[80];
    current[0] = 0;
    u64 text = 0;
    if (((int (*)(void *, u64 *, u32))(b + FN_GD_STRING))(gd, &text, H_BANC) && text) cpy(current, (const char *)text, 80);
    int target = 3;   /* the Market holds the Temple of Time */
    for (int i = 0; i < TP_COUNT; i++) {
        const char *cb = nth(tp_dest, i * 6), *ab = nth(tp_dest, i * 6 + 3);
        const char *other = child ? ab : cb;
        if (*other && current[0] && (seq(cb, current) || seq(ab, current))) { target = i; break; }
    }
    if (!gd_set_bool(gd, H_CHILD, !child)) { dbg("[wayfarer] age: could not write the flag\n"); return; }
    dbgx("age switch, via destination", (u64)target);
    if (!do_teleport(a, target)) {
        gd_set_bool(gd, H_CHILD, child);
        dbg("[wayfarer] age switch undone: the map change was not requested\n");
    }
}
