/* Swim and climb speed, One Hit Kill and the damage multiplier. Included by cheats.h after cheats3.h.
 * Where the game computes these was learned from research published with Hyrule Cheat Menu by fxbii.dev;
 * the code here is Wayfarer's own. */

#define FN_SWIM_VEL     0x3019c50ull   /* (link actor, history, mode, special, float target, float step) */
#define FN_CLIMB_VEL    0x320b1e0ull   /* (controller, request) */
#define DAMAGE_BACK     0x489a00ull    /* main: the instruction after the damage queue's add */

/* The game sets how fast Link should swim: raise that target. */
void wf_swim(u64 actor, void *history, u32 mode, u32 special, float target, float step)
{
    if (actor && actor == g_link_a) {
        g_swim_ms = now_ms();
        target *= speed_mul[g_speed & 3];
    }
    ((void (*)(u64, void *, u32, u32, float, float))(g_base + FN_SWIM_VEL))(actor, history, mode, special, target, step);
}

/* A climbing step: request +0 is the owner's physics handle, +0x18 the kind, +0x1c the translation. */
void wf_climb(u64 controller, u8 *request)
{
    void (*submit)(u64, u8 *) = (void (*)(u64, u8 *))(g_base + FN_CLIMB_VEL);
    u64 a = g_link_a, c = a ? *(u64 *)(a + 0x270) : 0;
    c = c ? *(u64 *)(c + 0x50) : 0;
    c = c ? *(u64 *)(c + 0x20) : 0;
    u64 handle = c ? *(u64 *)(c + 0x10) : 0;
    u32 kind = handle && request ? *(u32 *)(request + 0x18) : 99;
    if (!handle || *(u64 *)request != handle || (kind != 0 && kind != 1 && kind != 4)) {
        submit(controller, request);
        return;
    }
    g_climb_ms = now_ms();
    float *v = (float *)(request + 0x1c), keep[3] = {v[0], v[1], v[2]}, m = speed_mul[g_speed & 3];
    for (int i = 0; i < 3; i++) v[i] *= m;
    submit(controller, request);
    for (int i = 0; i < 3; i++) v[i] = keep[i];   /* the game keeps using its own numbers */
}

/* The damage about to be added to a target's queue (state = the target's damage calculator, request = the hit).
 * Returns the amount to add. Only hits whose attacker is Link, on actors named Enemy_*, are changed: never
 * Link himself, people, objects or bosses. */
int wf_damage(u64 state, u64 request, int amount)
{
    int mul = 1 << (g_dmg & 3), ohk = g_cheat[8];
    if ((!ohk && mul == 1) || amount <= 0 || amount > 1000000 || !state || !request) return amount;
    if (*(const u32 *)(request + 0x14) != 2) return amount;      /* a contact hit */
    u64 link = g_link_a, target = *(u64 *)(state + 8);
    if (!link || !target || target == link) return amount;
    u32 gen = *(const u32 *)(request + 0x30);
    u64 handle = *(u64 *)(request + 0x28);
    if (gen == 0xffffffffu || !handle || *(const u32 *)(handle + 0x48) != gen || *(u64 *)(handle + 0x40) != link) return amount;
    const char *name = (const char *)*(u64 *)(target + 0x20);
    if (!name || name[0] != 'E' || name[1] != 'n' || name[2] != 'e' || name[3] != 'm' || name[4] != 'y' || name[5] != '_') return amount;
    u64 comps = *(u64 *)(target + 0x270);
    u64 life = comps ? *(u64 *)(comps + 0x2b8) : 0;
    if (!life || life + 0x210 != state || *(u64 *)(life + 0x18) != target) return amount;
    u64 cur = *(u64 *)(life + 0x1c10);
    int health = cur ? *(const int *)(cur + 8) : 0;
    if (health <= 0 || health > 1000000) return amount;
    long long out = (long long)amount * mul;
    if (ohk) out = amount > health ? amount : health;
    if (*(const u8 *)(request + 0x1c) == 1) {   /* the hit has its own maximum: keep it */
        int cap = *(const int *)(request + 0x18);
        if (cap < amount) return amount;
        if (out > cap) out = cap;
    }
    int queued = *(const int *)(state + 0x18);
    if (queued < 0 || out > 0x7fffffffll - queued) return amount;
    g_hit_name = name;
    return (int)out;
}

u64 wf_damage_back;   /* main: where the game continues after the add */

/* Entered by a jump from the IPS trampoline with x20 = state, x19 = request, w8 = amount, x9 = the queue.
 * x16 and x17 are not used by that game function. */
__asm__(
    ".text\n"
    ".global wf_damage_thunk\n"
    "wf_damage_thunk:\n"
    "  sub  sp, sp, #0x2a0\n"
    "  stp  x0, x1, [sp]\n"
    "  stp  x2, x3, [sp, #0x10]\n"
    "  stp  x4, x5, [sp, #0x20]\n"
    "  stp  x6, x7, [sp, #0x30]\n"
    "  stp  x8, x9, [sp, #0x40]\n"
    "  stp  x10, x11, [sp, #0x50]\n"
    "  stp  x12, x13, [sp, #0x60]\n"
    "  stp  x14, x15, [sp, #0x70]\n"
    "  stp  x18, x30, [sp, #0x80]\n"
    "  stp  q0, q1, [sp, #0xa0]\n"
    "  stp  q2, q3, [sp, #0xc0]\n"
    "  stp  q4, q5, [sp, #0xe0]\n"
    "  stp  q6, q7, [sp, #0x100]\n"
    "  stp  q8, q9, [sp, #0x120]\n"
    "  stp  q10, q11, [sp, #0x140]\n"
    "  stp  q12, q13, [sp, #0x160]\n"
    "  stp  q14, q15, [sp, #0x180]\n"
    "  stp  q16, q17, [sp, #0x1a0]\n"
    "  stp  q18, q19, [sp, #0x1c0]\n"
    "  stp  q20, q21, [sp, #0x1e0]\n"
    "  stp  q22, q23, [sp, #0x200]\n"
    "  stp  q24, q25, [sp, #0x220]\n"
    "  stp  q26, q27, [sp, #0x240]\n"
    "  stp  q28, q29, [sp, #0x260]\n"
    "  stp  q30, q31, [sp, #0x280]\n"
    "  mov  x0, x20\n"
    "  mov  x1, x19\n"
    "  mov  w2, w8\n"
    "  bl   wf_damage\n"
    "  str  w0, [sp, #0x40]\n"
    "  ldp  q0, q1, [sp, #0xa0]\n"
    "  ldp  q2, q3, [sp, #0xc0]\n"
    "  ldp  q4, q5, [sp, #0xe0]\n"
    "  ldp  q6, q7, [sp, #0x100]\n"
    "  ldp  q8, q9, [sp, #0x120]\n"
    "  ldp  q10, q11, [sp, #0x140]\n"
    "  ldp  q12, q13, [sp, #0x160]\n"
    "  ldp  q14, q15, [sp, #0x180]\n"
    "  ldp  q16, q17, [sp, #0x1a0]\n"
    "  ldp  q18, q19, [sp, #0x1c0]\n"
    "  ldp  q20, q21, [sp, #0x1e0]\n"
    "  ldp  q22, q23, [sp, #0x200]\n"
    "  ldp  q24, q25, [sp, #0x220]\n"
    "  ldp  q26, q27, [sp, #0x240]\n"
    "  ldp  q28, q29, [sp, #0x260]\n"
    "  ldp  q30, q31, [sp, #0x280]\n"
    "  ldp  x0, x1, [sp]\n"
    "  ldp  x2, x3, [sp, #0x10]\n"
    "  ldp  x4, x5, [sp, #0x20]\n"
    "  ldp  x6, x7, [sp, #0x30]\n"
    "  ldp  x8, x9, [sp, #0x40]\n"
    "  ldp  x10, x11, [sp, #0x50]\n"
    "  ldp  x12, x13, [sp, #0x60]\n"
    "  ldp  x14, x15, [sp, #0x70]\n"
    "  ldp  x18, x30, [sp, #0x80]\n"
    "  add  sp, sp, #0x2a0\n"
    "  .inst 0xb8280128\n"                    /* ldadd w8, w8, [x9]: the replaced instruction */
    "  adrp x16, wf_damage_back\n"
    "  ldr  x16, [x16, :lo12:wf_damage_back]\n"
    "  br   x16\n");
extern char wf_damage_thunk[];
