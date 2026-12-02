"""Render the menu on the host, to check how it looks without the console.

usage: python tools/uitest.py [scale] [outdir]      (default scale 2, outdir build/ui)

Compiles src/ui.h with a small host program, using the real state tables from src/wayfarer.c and the
art in build/art (run tools/build.py or the generators once first), and writes one PNG per
scenario: each tab, and the warning dialog. Needs zig (as the build does) and Pillow.
"""
import os
import re
import subprocess
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCALE = int(sys.argv[1]) if len(sys.argv) > 1 else 2
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "build", "ui")
os.makedirs(OUT, exist_ok=True)

src = open(os.path.join(ROOT, "src", "wayfarer.c"), encoding="utf-8").read()
a = src.index('#include "destinations.h"')
state = src[a:src.index("/* ---- the controller hook")]
version = re.search(r'#define WF_VERSION "([^"]*)"', src).group(1)

main = r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef unsigned long long u64;
typedef unsigned int u32;
typedef unsigned char u8;
#include "font.h"
#include "panel.h"
#include "logo.h"
#include "icons.h"
static const u8 *wf_font_blob, *wf_panel_blob, *wf_icon_blob, *wf_logo_blob;
#define WF_VERSION "%(version)s"
static void dbg(const char *s) { (void)s; }
static void dbgx(const char *s, u64 v) { (void)s; (void)v; }
static int world_running(void) { return 1; }
static int sd_load(unsigned *d) { (void)d; return 0; }
static void sd_save(const unsigned *d) { (void)d; }
%(state)s
#include "ui.h"

static u8 *slurp(const char *dir, const char *name)
{
    char p[1024];
    snprintf(p, sizeof p, "%%s/%%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) { fprintf(stderr, "missing %%s\n", p); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    u8 *b = malloc(n);
    if (fread(b, 1, n, f) != (size_t)n) exit(2);
    fclose(f);
    return b;
}

static void shot(const char *dir, const char *name)
{
    char p[1024];
    snprintf(p, sizeof p, "%%s/%%s.rgba", dir, name);
    FILE *f = fopen(p, "wb");
    fwrite(g_px, 1, (size_t)g_pitch * g_hpx, f);
    fclose(f);
}

int main(int argc, char **argv)
{
    const char *art = argv[1], *out = argv[2];
    g_S = atoi(argv[3]);
    wf_font_blob = slurp(art, "fonts.bin");
    wf_panel_blob = slurp(art, "panel.bin");
    wf_icon_blob = slurp(art, "icons.bin");
    wf_logo_blob = slurp(art, "logo.bin");
    g_wpx = PW * g_S;
    g_hpx = PH * g_S;
    g_pitch = g_wpx * 4;
    g_px = calloc((size_t)g_pitch, g_hpx);
    g_ri = 0;
    g_bi = 2;
    g_cheat[0] = 1; g_cheat[1] = 1; g_cheat[3] = 1; g_cheat[5] = 1;
    g_speed = 2; g_jump = 1;
    for (int i = 0; i < ITEM_COUNT; i++) g_icount[i] = (i * 7) %% 5 == 0 ? 0 : (ITEM_IS_QTY(i) ? 10 + i : 1);

    g_tab = TAB_PLAYER; g_sel = 0; paint_panel(); shot(out, "tab0");
    g_sel = 6; paint_panel(); shot(out, "tab0b");
    g_tab = TAB_ITEMS; g_isel = 14; paint_panel(); shot(out, "tab1");
    g_isel = 62; paint_panel(); shot(out, "tab1b");
    g_tab = TAB_WORLD; g_wsel = 0; g_marked = 1; paint_panel(); shot(out, "tab2m");
    g_marked = 0; paint_panel(); shot(out, "tab2n");
    g_wsel = 2; paint_panel(); shot(out, "tab2");
    g_wsel = 3; paint_panel(); shot(out, "tab2b");
    g_tab = TAB_TELEPORT; g_tfav = (1u << 4) | (1u << 20); g_tsort = 1; g_tl_ok = 0; g_tsel = 2; paint_panel(); shot(out, "tab3");
    g_tsub = 1; g_ssel = 0; paint_panel(); shot(out, "spots");
    g_tsel = 3; g_ssel = 8; paint_panel(); shot(out, "spots2");
    g_tsub = 0; g_tab = TAB_MOVES; g_msel = 1; g_cheat[7] = 1; paint_panel(); shot(out, "fall");
    g_tab = TAB_TELEPORT; g_tsel = 2; g_tsub = 0; paint_panel(); shot(out, "tab3");
    g_tsub = 1; g_ssel = 1; paint_panel(); shot(out, "spots");
    /* a place whose only way in is the extra entrance row */
    for (int i = 0; i < TP_ROWS; i++) if (g_tlist[i] == 22) g_tsel = i;
    g_ssel = 0; paint_panel(); shot(out, "spots2");
    g_tsel = 0; g_tsub = 0; g_has_back = 0; paint_panel(); shot(out, "last0");
    g_has_back = 1; g_back_place = 4; g_tsub = 1; g_ssel = 0; paint_panel(); shot(out, "last1");
    g_tsel = 2;
    g_tsub = 0; g_tab = TAB_WORLD; g_wsel = 2; g_marked = 1; g_has_back = 1; g_back_place = 4; paint_panel(); shot(out, "tab2");
    g_tab = TAB_MOVES; g_msel = 4; g_speed = 1; g_fspeed = 2; g_cheat[9] = 1; paint_panel(); shot(out, "moves");
    g_tab = TAB_PLAYER; g_sel = 5; g_dmg = 2; g_cheat[8] = 1; paint_panel(); shot(out, "tab0b");
    g_sel = 0; paint_panel(); shot(out, "tab0");
    g_tab = TAB_ITEMS; g_isel = 12; paint_panel(); shot(out, "tab1");
    g_isel = ITEM_BOTTLE; g_icount[ITEM_BOTTLE] = 4; paint_panel(); shot(out, "bottle0");
    g_bottle[0] = 1; g_bottle[1] = 10; g_bottle[2] = 0; g_bottle[3] = 6; g_bsub = 1; g_bslot = 1; paint_panel(); shot(out, "bottle1");
    g_bsub = 2; g_bsel = 12; paint_panel(); shot(out, "bottle2");
    g_bsub = 1; g_bslot = 2; paint_panel(); shot(out, "bottle3");
    g_bsub = 0; g_isel = 12;
    g_dlg = 1; paint_panel(); shot(out, "dialog");
    g_dlg = 2; paint_panel(); shot(out, "dialog2");
    g_dlg = 3; paint_panel(); shot(out, "dialog3");
    g_dlg = 0;

    /* Repainting only the changed slots must give exactly the picture a full repaint gives. */
    {
        size_t n = (size_t)g_pitch * g_hpx;
        u8 *part = malloc(n), *work = g_px;
        static const int at[] = {0, 11, 18, 33, 47, 60, 84};
        double full_s = 0, part_s = 0;
        int bad = 0, runs = 0;
        for (unsigned k = 0; k < sizeof at / sizeof at[0]; k++)
            for (int step = 0; step < 4; step++) {
                static const int value[4] = {0, 7, 999, 1};
                int y0, y1;
                g_isel = at[k];
                g_icount[g_isel] = 50;
                paint_panel();
                g_icount[g_isel] = value[step];
                if (step == 1 && g_isel > 0) g_icount[g_isel - 1] += 1;   /* a neighbour changes too */
                clock_t t0 = clock();
                if (!paint_counts(&y0, &y1)) bad++;
                clock_t t1 = clock();
                memcpy(part, work, n);
                paint_panel();
                clock_t t2 = clock();
                part_s += (double)(t1 - t0);
                full_s += (double)(t2 - t1);
                runs++;
                if (memcmp(part, work, n)) { bad++; fprintf(stderr, "partial repaint differs: item %%d value %%d\n", g_isel, value[step]); }
            }
        printf("count repaint: %%d cases, %%d wrong, %%.1f ms against %%.1f ms for the whole panel\n", runs, bad,
               part_s * 1000.0 / CLOCKS_PER_SEC / runs, full_s * 1000.0 / CLOCKS_PER_SEC / runs);
        if (bad) return 1;
    }
    return 0;
}
''' % {"version": version, "state": state}

work = os.path.join(OUT, "work")
os.makedirs(work, exist_ok=True)
open(os.path.join(work, "uitest_main.c"), "w", encoding="utf-8", newline="\n").write(main)
art = os.path.join(ROOT, "build", "art")
exe = os.path.join(work, "uitest.exe" if os.name == "nt" else "uitest")
subprocess.run([os.environ.get("ZIG", "zig"), "cc", "-O1", "-Wall", "-Wno-unused-function", "-I", os.path.join(ROOT, "src"), "-I", art,
                "-o", exe, os.path.join(work, "uitest_main.c")], check=True)
subprocess.run([exe, art, OUT, str(SCALE)], check=True)
w, h = 540 * SCALE, 340 * SCALE
for n in ("tab0", "tab0b", "tab1", "tab1b", "tab2", "tab2b", "tab3", "spots", "spots2", "fall", "moves", "last0", "last1", "bottle0", "bottle1", "bottle2", "bottle3", "dialog", "dialog2", "dialog3"):
    d = open(os.path.join(OUT, n + ".rgba"), "rb").read()
    Image.frombytes("RGBA", (w, h), d).convert("RGB").save(os.path.join(OUT, n + ".png"))
    os.remove(os.path.join(OUT, n + ".rgba"))
# one screen over a flat backdrop, copying only the rectangles the module will copy
hdr = open(os.path.join(ROOT, "src", "panel.h"), encoding="utf-8").read()
cut = Image.new("RGB", (w, h), (90, 150, 90))
shot = Image.open(os.path.join(OUT, "tab0.png"))
for r in re.findall(r"\{(\d+), (\d+), (\d+), (\d+)\}", hdr):
    x, y, rw, rh = (int(v) * SCALE for v in r)
    cut.paste(shot.crop((x, y, x + rw, y + rh)), (x, y))
cut.save(os.path.join(OUT, "cutout.png"))
print("wrote", OUT)
