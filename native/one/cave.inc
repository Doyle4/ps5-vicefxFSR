/* cave.inc (included by ps5fg.c after patches.inc) - where frame generation's code goes in the game's text padding at
 * this launch (v0.6, 2026-12-01; the rules are cave_layout.h's). Three pieces: m2inj's reghook blob (usually 0x8f6a000),
 * m3b3c's threadblob (usually 0x8f6b000) and the two world-wait counting stubs (usually 0x8f6af80). Decided once a
 * game process, when m2inj is about to hook it - after the built-in and the players' XML patches are written - so our
 * code goes around everything already there. Before v0.6 any byte in 0x8f6a000..0x8f6c000 made frame generation
 * refuse ("code cave NOT EMPTY"): game packages with VI-Patch fixes baked in (Blossy's 13.60 Pro: the Weather fix at
 * 0x8f6a400) could not use it at all.
 * VI-Patch step 2 (ps5-fsr4-lite THIET-KE-VIPATCH-STEP2.md): a fourth needed piece, the first stage (usually
 * 0x8f6b400), and the pieces by code memory's mode at this launch (g_codemem_mode, vp_room.h vp_mode_sizes):
 *   OFF     step 1 exactly: the three pieces, placed as before, no stage;
 *   TRIAL   step 1's three placed as in mode OFF, then the stage after them (it never moves them), so their places
 *           stay free: the fallback (one_cave_fallback) puts the launch hook and the module loader there;
 *   PROVEN  the counters and the stage; the launch hook and the module loader run from code memory (length 0 here).
 * With no room for the pieces of TRIAL or PROVEN but room for step 1's, code memory is not used at this launch
 * (g_codemem_mode becomes OFF), so step 2 never costs a launch that step 1 would have started. */
#include "cave_layout.h"
#include "vp_room.h" /* the needed pieces, their order and usual places, the sizes by mode */

unsigned one_reghook_len(void);    /* part_m2inj.c */
unsigned one_threadblob_len(void); /* part_m3b3c.c */
#define CL_STUBS_LEN (VA_STUB_PSSR - VA_STUB + STUB_LEN) /* both stubs, one after the other */
/* the first stage's size in the padding: its budget until the stage's blob is built (native/m2r); the build defines
 * this as the blob's length then */
#ifndef ONE_STAGE_LEN
#define ONE_STAGE_LEN VP_STAGE_LEN_DEFAULT
#endif
/* the module loader's offset in code memory's block (native/m2r stage_shared.h STG_LOADER_OFF; the image's layout,
 * THIET-KE-VIPATCH-STEP2.md 2.6) */
#define ONE_CM_LOADER_OFF 0x1000u

/* code memory at this launch (THIET-KE-VIPATCH-STEP2.md 4.1), set by codemem.inc:
 *   g_codemem_mode   VP_CM_*, when the game process appears, before any patch is written (the room gate in
 *                    user_patches.inc and the placement here follow it). VP_CM_OFF (the default) is step 1 exactly.
 *                    one_cave_compute lowers it to VP_CM_OFF when only step 1's pieces have room (a launch that counts
 *                    neither good nor bad; g_codemem_why says so);
 *   g_codemem_why    the reason the VI-Patch list's #codemem line gives ("" = none);
 *   g_codemem_block  the block's address in the game once the launch hook and the module loader run from it (the
 *                    stage's target read back), 0 = not in use: one_cave_thread then gives block + 0x1000. */
static int g_codemem_mode = VP_CM_OFF;
static char g_codemem_why[160];
static uintptr_t g_codemem_block;
/* for user_patches.inc (included before this file) */
static int one_codemem_mode(void) {
    return g_codemem_mode;
}
static const char *one_codemem_why(void) {
    return g_codemem_why;
}

static int g_cl_pid = -1, g_cl_ok = 0;
static uint8_t g_cl_pad = 0; /* the padding byte of this game process (cl_pad_byte) */
/* the needed pieces in vp_room.h's order (VP_NEEDED_P): the launch hook, the module loader, the world-wait counters,
 * the first stage; one of length 0 is not in the padding at this launch (place 0) */
static struct cl_piece g_cl[VP_NEEDED];
/* the ranges they were placed around (besides the padding's bytes): the fallback keeps clear of the same ones */
static struct cl_range g_cl_x[CL_MAX_EXTRA];
static int g_cl_nx;
/* the Graphics settings tab's code (gfxtab.inc, V0.10 TEST 5V): a fourth piece, wanted only with its switch. It is
 * placed after ours and around them, so where ours go never depends on it; no room for it = no tab (g_gt_va 0). Its
 * usual place is clear of our pieces' usual places, of the built-in patches' code and of every VI-Patch piece.
 * GT_LEN / GT_PREF: gfxtab_build.h (the tab's copy and the text lookup's instructions, one piece). */
#include "gfxtab_build.h"
static uint32_t g_gt_va;
/* F4z: the graphics settings probe's code (gfxprobe.inc, 36 bytes): a fifth piece, placed after the tab's, around
 * all the others; no room = no probe (g_gpb_va 0) */
#include "gfxprobe_build.h"
static uint32_t g_gpb_va;
/* F4z2: the Series S settings piece (seriess.inc): a sixth, placed after the probe's, around all the others - the tab's
 * and the probe's places count only when their switches are on at this launch (on the owner's base PS5 the room left
 * beside them is 190 bytes for 181, F4z2 critique 2 M3); with no room clear of every line of the PS Patch System's
 * file, tried again clear of only the ones it writes at this launch; no room = no Series S settings (g_ss_va 0) */
#include "seriess_build.h"
static uint32_t g_ss_va;
/* F4z3: the Series X key's net (seriess.inc, 51 bytes, ssk_build.h): placed after the Series S piece, around all the
 * others, only when /data/viceFx/ps5-fg-test-preset-key-x is wanted at this launch; no room = no key swap (g_ssk_va 0) */
#include "ssk_build.h"
static uint32_t g_ssk_va;

/* the pieces' sizes in vp_room.h's order (VP_P_*) in this launch's mode: the room gate before an XML entry goes into
 * the padding (user_patches.inc up_room_ok) and the VI-Patch list's #pieces line, which the menu's Code room row uses */
_Static_assert(VA_STUB == VP_PREF_COUNTERS, "vp_room.h: the world-wait counters' usual place is ps5fg.c VA_STUB");
static void one_cave_sizes(uint32_t *len) {
    len[VP_P_HOOK] = one_reghook_len();
    len[VP_P_LOADER] = one_threadblob_len();
    len[VP_P_COUNTERS] = CL_STUBS_LEN;
    len[VP_P_TAB] = GT_LEN;
    len[VP_P_PROBE] = GPB_LEN;
    len[VP_P_SERIESS] = SS_LEN;
    len[VP_P_KEYNET] = SSK_LEN;
    len[VP_P_STAGE] = ONE_STAGE_LEN;
    vp_mode_sizes(g_codemem_mode, len);
}

/* the needed pieces p[] around extra[0..ne) and the PS Patch System's lines in the padding: clear of all np of them
 * (pva / plen) when there is room, else of the non it writes at this launch (ova / olen). extra[ne..] gets the lines
 * used. Returns -1 (*psp_clear: 1 = clear of all) or the piece with no place (*refuse: 1 = only the switched-on lines
 * are in the way). No log: one_cave_compute says what came of it. */
static int one_cave_place_psp(const uint8_t *area, uint8_t pad, struct cl_range *extra, int ne, const uint32_t *pva,
                              const uint32_t *plen, int np, const uint32_t *ova, const uint32_t *olen, int non,
                              struct cl_piece *p, int *psp_clear, int *refuse) {
    for (int i = 0; i < np; i++)
        extra[ne + i].va = pva[i], extra[ne + i].len = plen[i];
    int bad = vp_place_needed(area, pad, extra, ne + np, p);
    *psp_clear = np > 0, *refuse = 0;
    if (bad >= 0 && np) {
        *psp_clear = 0;
        for (int i = 0; i < non; i++)
            extra[ne + i].va = ova[i], extra[ne + i].len = olen[i];
        bad = vp_place_needed(area, pad, extra, ne + non, p);
        *refuse = bad >= 0 && non && vp_place_needed(area, pad, extra, ne, p) < 0;
    }
    return bad;
}

/* 1 = every piece has a place in this game process (computed once a pid); 0 = no room, or the code is not readable
 * yet (then not remembered: asked again at the next try) */
static int one_cave_compute(pid_t pid, uintptr_t base) {
    if (g_cl_pid == (int)pid)
        return g_cl_ok;
    static uint8_t area[CL_HI - CL_LO];
    if (rd(pid, base + GB(CL_LO), area, sizeof(area)) != 0)
        return 0;
    g_cl_pid = (int)pid;
    g_codemem_block = 0; /* a new game process: its block is known only after its first stage asked */
    static struct cl_range extra[CL_MAX_EXTRA];
    const char *who[CL_NKNOWN];
    const uint8_t pad = cl_pad_byte(area);
    g_cl_pad = pad;
    const int nk = cl_known_present(area, pad, extra, (int)CL_NKNOWN, who);
    int ne = nk;
    {
        static uint32_t va[CL_MAX_EXTRA], len[CL_MAX_EXTRA];
        const int nx = up_written_ranges(va, len, CL_MAX_EXTRA - ne, CL_LO, CL_HI);
        for (int i = 0; i < nx; i++)
            extra[ne].va = va[i], extra[ne].len = len[i], ne++;
    }
    /* test switch /data/viceFx/ps5-fg-test-cavemove: the launch hook's usual place counts as taken, so it moves as it does
     * around a baked-in mod - the moved hook can be tried on a console without one */
    {
        struct stat st;
        if (stat("/data/viceFx/ps5-fg-test-cavemove", &st) == 0 && ne < CL_MAX_EXTRA) {
            extra[ne].va = 0x8f6a000u, extra[ne].len = 0x40u, ne++;
            out("code area: TEST /data/viceFx/ps5-fg-test-cavemove - the launch hook's usual place counts as taken\n");
        }
    }
    uint32_t sz[VP_NPIECES];
    one_cave_sizes(sz); /* this launch's mode: a needed piece of length 0 is not in the padding */
    g_cl[0] = (struct cl_piece){"the launch hook (m2inj)", VP_PREF_HOOK, sz[VP_P_HOOK], 0};
    g_cl[1] = (struct cl_piece){"the module loader (m3b3c)", VP_PREF_LOADER, sz[VP_P_LOADER], 0};
    g_cl[2] = (struct cl_piece){"the world-wait counters", VA_STUB, CL_STUBS_LEN, 0};
    g_cl[3] = (struct cl_piece){"the first stage", VP_PREF_STAGE, sz[VP_P_STAGE], 0};
    /* what already uses the padding: the used runs as fwprobe reports them, named when they are a known VI-Patch piece */
    uint32_t used = 0;
    for (uint32_t i = 0; i < sizeof(area); i++)
        used += area[i] != pad;
    if (used) {
        out("code area: %u bytes of the game's code padding are already in use (other patches)\n", used);
        for (int k = 0; k < nk; k++)
            out("  %#x..%#x = %s\n", extra[k].va, extra[k].va + extra[k].len, who[k]);
    }
    /* what the PS Patch System may still write into the padding: it writes the entries switched on in its own settings
     * after this, so they are not in the area yet (user_patches.inc, up_psp_padding_ranges). Last in extra[], so that
     * when they leave no room the pieces can be placed again around fewer of them.
     * np: every such line; non: the lines of the entries it really writes at this launch (switched on in its
     * settings, up_psp_writes) - those must stay clear, or nothing is written: issue #2 (base PS5 13.42) had 17 lines
     * and no room around them, our code went under them and the game crashed at its display registration. */
    static uint32_t pva[CL_MAX_EXTRA], plen[CL_MAX_EXTRA], ova[CL_MAX_EXTRA], olen[CL_MAX_EXTRA];
    const int np = up_psp_padding_ranges(pva, plen, CL_MAX_EXTRA - ne, CL_LO, CL_HI, 0);
    const int non = up_psp_padding_ranges(ova, olen, CL_MAX_EXTRA - ne, CL_LO, CL_HI, 1);
    if (ne + np >= CL_MAX_EXTRA)
        out("code area: the list of ranges to keep clear is full (%d) - any more are not "
            "(only bytes already there count)\n",
            CL_MAX_EXTRA);
    int psp_clear, refuse; /* psp_clear 1: clear of every line; 0 and non: clear of the switched-on ones */
    int bad = one_cave_place_psp(area, pad, extra, ne, pva, plen, np, ova, olen, non, g_cl, &psp_clear, &refuse);
    if (bad >= 0 && g_codemem_mode != VP_CM_OFF) {
        /* no room for this mode's pieces: if step 1's have room, code memory is not used at this launch */
        struct cl_piece s1[VP_NEEDED] = {g_cl[0], g_cl[1], g_cl[2], g_cl[3]};
        s1[0].len = one_reghook_len(), s1[1].len = one_threadblob_len(), s1[3].len = 0;
        int c1, r1;
        if (one_cave_place_psp(area, pad, extra, ne, pva, plen, np, ova, olen, non, s1, &c1, &r1) < 0) {
            out("code area: no room for frame generation's %s (%u bytes) between the other patches in the game's code "
                "padding: code memory is not used at this launch, frame generation's code goes into the padding as "
                "before\n",
                VP_PIECE_NAME[VP_NEEDED_P[bad]], g_cl[bad].len);
            snprintf(g_codemem_why, sizeof(g_codemem_why), "no room for the %s (%u bytes) in the code padding at "
                     "this launch", VP_PIECE_NAME[VP_NEEDED_P[bad]], g_cl[bad].len);
            g_codemem_mode = VP_CM_OFF;
            memcpy(g_cl, s1, sizeof(g_cl));
            bad = -1, psp_clear = c1, refuse = r1;
        } /* else step 1's have no room either: this mode's answer stands (nothing below reads extra[ne..] then) */
    }
    if (refuse) {
        /* only the switched-on entries are in the way: refuse - nothing is written, the game plays without frame
         * generation (before #2's fix our code went under them) */
        static char names[512];
        up_psp_on_names(names, sizeof(names), CL_LO, CL_HI);
        out("code area: NO ROOM for frame generation's code beside the PS Patch System's entries switched on with "
            "code in the game's padding (%d line(s)): %s. It writes them after frame generation's code goes in, "
            "over it, and the game would crash at its display registration. Switch them off in the PS Patch "
            "System and launch again: Field of view and the Story Mode Weather Fix are on the menu's Game "
            "patches page, and any other entry can go on its Your XML patches page instead (written before "
            "frame generation's code, which then goes around it).\n",
            non, names[0] ? names : "(names not read)");
        g_cl_ok = 0;
        return 0;
    }
    if (bad < 0 && np && !psp_clear) {
        if (non)
            out("code area: no room around all %d code line(s) of the PS Patch System's file in the padding: kept "
                "clear of the %d of the entries it writes at this launch (the others are switched off there)\n",
                np, non);
        else
            out("code area: no room around the %d code line(s) of the PS Patch System's file in the padding: it "
                "writes none of them at this launch (switched off in its settings), so frame generation's code may "
                "go there. Checked again at every launch.\n",
                np);
    }
    if (bad < 0 && (psp_clear || non))
        for (int i = 0; i < (psp_clear ? np : non); i++)
            out("code area: kept clear for the PS Patch System's file: %#x..%#x\n", extra[ne + i].va,
                extra[ne + i].va + extra[ne + i].len);
    if (bad >= 0) {
        out("code area: NO ROOM for frame generation's %s (%u bytes) between the other patches in the game's code "
            "padding. Turn one of them off (your XML patches page, or the mod that added it) and launch again.\n",
            g_cl[bad].name, g_cl[bad].len);
        g_cl_ok = 0;
        return 0;
    }
    /* the pieces in the padding at this launch (the first stage always named: it is new) */
    struct cl_piece ours[VP_NEEDED];
    int nours = 0;
    for (int k = 0; k < VP_NEEDED; k++) {
        if (!g_cl[k].len)
            continue;
        ours[nours++] = g_cl[k];
        if (g_cl[k].va != g_cl[k].pref || used || k == 3)
            out("code area: %s at %#x..%#x%s\n", g_cl[k].name, g_cl[k].va, g_cl[k].va + g_cl[k].len,
                g_cl[k].va == g_cl[k].pref ? " (its usual place)" : " (moved: its usual place is taken)");
    }
    g_cl_nx = ne + (psp_clear ? np : non);
    memcpy(g_cl_x, extra, sizeof(g_cl_x[0]) * (size_t)g_cl_nx);
    g_cl_ok = 1;
    g_gt_va = 0;
    {
        const int n2 = ne + (psp_clear ? np : non); /* the switched-on lines stay clear for these too (#2) */
        struct cl_piece gt = {"the Graphics settings tab", GT_PREF, GT_LEN, 0};
        if (n2 + nours <= CL_MAX_EXTRA && cl_place_one_more(area, pad, extra, n2, ours, nours, &gt))
            g_gt_va = gt.va;
    }
    g_gpb_va = 0;
    {
        const int n2 = ne + (psp_clear ? np : non); /* the switched-on lines stay clear for these too (#2) */
        struct cl_piece placed[VP_NEEDED + 1];
        memcpy(placed, ours, sizeof(ours[0]) * (size_t)nours);
        int npl = nours;
        if (g_gt_va)
            placed[npl++] = (struct cl_piece){"the Graphics settings tab", g_gt_va, GT_LEN, g_gt_va};
        struct cl_piece gp = {"the graphics settings probe", GPB_PREF, GPB_LEN, 0};
        if (n2 + npl <= CL_MAX_EXTRA && cl_place_one_more(area, pad, extra, n2, placed, npl, &gp))
            g_gpb_va = gp.va;
    }
    g_ss_va = 0;
    {
        int n2 = ne + (psp_clear ? np : non); /* the switched-on lines stay clear for these too (#2) */
        struct cl_piece placed[VP_NEEDED + 2];
        memcpy(placed, ours, sizeof(ours[0]) * (size_t)nours);
        int npl = nours;
        if (g_gt_va && gt_wanted())
            placed[npl++] = (struct cl_piece){"the Graphics settings tab", g_gt_va, GT_LEN, g_gt_va};
        if (g_gpb_va && gpb_wanted())
            placed[npl++] = (struct cl_piece){"the graphics settings probe", g_gpb_va, GPB_LEN, g_gpb_va};
        struct cl_piece sp = {"the Series S settings", SS_PREF, SS_LEN, 0};
        if (n2 + npl <= CL_MAX_EXTRA && cl_place_one_more(area, pad, extra, n2, placed, npl, &sp))
            g_ss_va = sp.va;
        else if (psp_clear && non < np) { /* again, clear of only the lines it writes at this launch */
            for (int i = 0; i < non; i++)
                extra[ne + i].va = ova[i], extra[ne + i].len = olen[i];
            n2 = ne + non;
            sp.va = 0;
            if (n2 + npl <= CL_MAX_EXTRA && cl_place_one_more(area, pad, extra, n2, placed, npl, &sp)) {
                g_ss_va = sp.va;
                out("code area: the Series S settings at %#x, over a line of the PS Patch System's file that it does "
                    "not write at this launch (switched off there)\n", sp.va);
            }
        }
    }
    g_ssk_va = 0;
    {
        int64_t mib = 0;
        if (g_ss_va && ss_keyx_wanted(gp_model(&mib))) {
            struct cl_piece placed[VP_NEEDED + 3];
            memcpy(placed, ours, sizeof(ours[0]) * (size_t)nours);
            int npl = nours;
            if (g_gt_va && gt_wanted())
                placed[npl++] = (struct cl_piece){"the Graphics settings tab", g_gt_va, GT_LEN, g_gt_va};
            if (g_gpb_va && gpb_wanted())
                placed[npl++] = (struct cl_piece){"the graphics settings probe", g_gpb_va, GPB_LEN, g_gpb_va};
            placed[npl++] = (struct cl_piece){"the Series S settings", g_ss_va, SS_LEN, g_ss_va};
            struct cl_piece kp = {"the Series X key's net", SSK_PREF, SSK_LEN, 0};
            /* clear of every line of the PS Patch System's file, else of the ones it writes at this launch */
            for (int pass = 0; pass < 2 && !g_ssk_va; pass++) {
                const int nl = pass ? non : np;
                if (pass && non >= np)
                    break;
                for (int i = 0; i < nl; i++)
                    extra[ne + i].va = pass ? ova[i] : pva[i], extra[ne + i].len = pass ? olen[i] : plen[i];
                kp.va = 0;
                if (ne + nl + npl <= CL_MAX_EXTRA && cl_place_one_more(area, pad, extra, ne + nl, placed, npl, &kp))
                    g_ssk_va = kp.va;
            }
        }
    }
    return 1;
}

/* part_m2inj.c / part_m3b3c.c (M2INJ_CAVE / M3B3C_CAVE): the runtime address, 0 = no room (or, in mode PROVEN, not
 * in the padding: code memory holds it, unless one_cave_fallback placed it) */
uintptr_t one_cave_reghook(int pid, uintptr_t base);
uintptr_t one_cave_reghook(int pid, uintptr_t base) {
    return one_cave_compute((pid_t)pid, base) && g_cl[0].va ? base + GB(g_cl[0].va) : 0;
}
/* VI-Patch step 2: the first stage's place at this launch, 0 = none (mode OFF, or no room) */
uintptr_t one_cave_stage(int pid, uintptr_t base);
uintptr_t one_cave_stage(int pid, uintptr_t base) {
    return one_cave_compute((pid_t)pid, base) && g_cl[3].va ? base + GB(g_cl[3].va) : 0;
}
/* the fallback (THIET-KE-VIPATCH-STEP2.md 4.2): code memory cannot be used at this launch after the first stage asked,
 * so the launch hook and the module loader go into the padding by step 1's rule, around what is in it now (the
 * patches, the optional pieces) and the ranges the placement kept clear (the PS Patch System's lines), beside the first
 * stage and the counters where they are (our own pieces, without a margin, as at the placement). In mode TRIAL that
 * gives the places one_cave_compute left free for them (the room gate kept that room). Returns the launch hook's
 * address - one_cave_reghook and one_cave_thread give both places from then on - or 0: no room (mode PROVEN, when the
 * picks use the room), no first stage at this launch, or the padding cannot be read. */
static int g_cl_fb_pid = -1; /* the game process the fallback placed for */
uintptr_t one_cave_fallback(int pid, uintptr_t base);
uintptr_t one_cave_fallback(int pid, uintptr_t base) {
    if (!one_cave_compute((pid_t)pid, base) || !g_cl[3].va)
        return 0;
    if (g_cl_fb_pid == pid) /* once a game process: the launch hook may be written there by now */
        return g_cl[0].va ? base + GB(g_cl[0].va) : 0;
    static uint8_t area[CL_HI - CL_LO];
    if (rd((pid_t)pid, base + GB(CL_LO), area, sizeof(area)) != 0)
        return 0;
    g_cl_fb_pid = pid;
    /* the first stage's and the counters' own bytes (written by now, or not yet): our pieces, given below */
    memset(area + (g_cl[3].va - CL_LO), g_cl_pad, g_cl[3].len);
    memset(area + (g_cl[2].va - CL_LO), g_cl_pad, g_cl[2].len);
    struct cl_piece p[4] = {
        {g_cl[3].name, g_cl[3].va, g_cl[3].len, 0},
        {g_cl[2].name, g_cl[2].va, g_cl[2].len, 0},
        {"the launch hook (m2inj)", VP_PREF_HOOK, one_reghook_len(), 0},
        {"the module loader (m3b3c)", VP_PREF_LOADER, one_threadblob_len(), 0},
    };
    const int bad = cl_place(area, g_cl_pad, g_cl_x, g_cl_nx, p, 4);
    if (bad >= 2)
        out("code area: NO ROOM for frame generation's %s (%u bytes) beside the patches and the first stage in the "
            "game's code padding at this launch\n",
            VP_PIECE_NAME[bad == 2 ? VP_P_HOOK : VP_P_LOADER], p[bad].len);
    else if (bad >= 0 || p[0].va != g_cl[3].va || p[1].va != g_cl[2].va)
        out("code area: the first stage's or the world-wait counters' place is no longer free (written since they "
            "were placed): the launch hook and the module loader are not placed\n");
    if (bad >= 0 || p[0].va != g_cl[3].va || p[1].va != g_cl[2].va) {
        g_cl[0].va = g_cl[1].va = 0;
        return 0;
    }
    g_cl[0] = p[2], g_cl[1] = p[3];
    for (int k = 0; k < 2; k++)
        out("code area: %s at %#x..%#x%s, code memory not used at this launch\n", g_cl[k].name, g_cl[k].va,
            g_cl[k].va + g_cl[k].len,
            g_cl[k].va == g_cl[k].pref ? " (its usual place)" : " (moved: its usual place is taken)");
    return base + GB(g_cl[0].va);
}
uintptr_t one_cave_thread(int pid, uintptr_t base);
uintptr_t one_cave_thread(int pid, uintptr_t base) {
    if (!one_cave_compute((pid_t)pid, base))
        return 0;
    /* code memory in use: the first stage read the module loader into the block with the launch hook, and nothing is
     * written into the game's code at the world */
    if (g_codemem_block)
        return g_codemem_block + ONE_CM_LOADER_OFF;
    if (!g_cl[1].va) {
        out("code area: the module loader has no place in the game's code padding at this launch\n");
        return 0;
    }
    /* written only now, at the world: make sure nothing landed there since the launch hook (still padding) */
    static uint8_t now[0x1000];
    const uint32_t n = g_cl[1].len < sizeof(now) ? g_cl[1].len : (uint32_t)sizeof(now);
    if (rd((pid_t)pid, base + GB(g_cl[1].va), now, n) != 0)
        return 0;
    for (uint32_t i = 0; i < n; i++)
        if (now[i] != g_cl_pad) {
            out("code area: the module loader's place %#x is no longer empty (written since the launch hook)\n",
                g_cl[1].va);
            return 0;
        }
    return base + GB(g_cl[1].va);
}
/* the world-wait counters (ps5fg.c wait_for_world): the first stub; the second follows at VA_STUB_PSSR - VA_STUB */
static uintptr_t one_cave_stubs(pid_t pid, uintptr_t base) {
    return one_cave_compute(pid, base) ? base + GB(g_cl[2].va) : 0;
}
