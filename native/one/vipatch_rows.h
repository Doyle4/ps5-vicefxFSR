/* vipatch_rows.h - VI-Patch's entries as the menu's VI-Patch page shows them (ps5-fsr4-lite THIET-KE-VIPATCH-MENU.md,
 * sections 1.2-1.4 and 4.3). Pure C, no game access, no I/O: the payload (native/one/user_patches.inc), the module's
 * menu (native/m3b3) and the host tests (native/one/tests/vipatch_rows_test.c) include it.
 *
 * VI-Patch (github.com/ZiZc3/VI-Patch, by ZiZc3 and its contributors) is not part of this repository: the player brings
 * its own PPSA38500.xml and the payload runs it. This table holds our names for its entries only - never its bytes.
 *
 *   slot     our stable key for an entry: its pick is /data/viceFx/ps5-fg-vp-<slot>, whatever the entry's id (a hash of its
 *            name and lines), so a newer VI-Patch file keeps the picks. [a-z0-9-], at most VP_SLOT_MAX - 1.
 *   name     VI-Patch's entry name; compared normalised (vp_norm: ASCII lower case, only letters and digits), so
 *            "No Camera Shake" = "No camera-shake" and both spellings of "PS5 Preset on PS5 Pro with TAA" match.
 *   group    the hub's group (VP_G_*); VP_G_OTHER = "Built in or not usable".
 *   family   one-of-N entries (VP_FAMILIES): one selector row writes one slot flag and clears its siblings. An entry
 *            the table does not know whose name has a family's stem ("Ultrawide ...", "Dismemberment ...",
 *            "... replaces Lucia") joins it as a new value: slot = <family id>-<the rest, normalised>, label = the rest
 *            in upper case (vp_lookup) - so "Dismemberment 75%" of a later version just appears.
 *   label    the menu row's text (at most VP_LABEL_MAX - 1 = 20 characters, beside an OFF / ON pill); for a family
 *            member, its value's text.
 *   help     help line 1 (at most 54 characters, as the menu's other help lines); NULL for the built-in and the
 *            blocked rows (the menu says which of its own rows it is, or why it cannot be used).
 *   builtin  the built-in patch (game_patches.h id) the entry is byte for byte. Claimed here, proven by the payload
 *            (every line inside a line of that built-in with the same bytes); not proven = the entry is listed as a
 *            new one, and the loader's usual rule (the built-in, when on, wins) still protects the game.
 *   flags    VP_F_U: untested with frame generation (every entry with code in the game's padding until its console
 *            round passes; the menu shows it greyed UNTESTED unless /data/viceFx/ps5-fg-vp-untested, and the payload applies
 *            it only then); VP_F_X: blocked - it sets the frame rate or the resolution (the mod sets these).
 *
 * A file is VI-Patch's when at least VP_DETECT_MIN of its entries hit a row that is VI-Patch's own (vp_detect_hit:
 * not a built-in, not blocked). Our own patches/PPSA38500.xml names 9 rows (60 FPS and the 8 built-in ones), none of
 * them VI-Patch's own: it is never taken for VI-Patch's file. Author and Title are not used (they differ per entry). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define VP_SLOT_MAX 24
#define VP_LABEL_MAX 21
#define VP_HELP_MAX 54
#define VP_DETECT_MIN 5

/* all39e (owner 12-20, "giong PC"): the PC's VI-Patch page sections, in its order (larp settings_tab_rows.rs PATCHES) */
/* the PC's Gyro aim section is the Camera group's last row here: the hub holds 10 rows (menu_draw.h MD_MAX_ITEMS) */
enum { VP_G_NONE, VP_G_CAMERA, VP_G_GORE, VP_G_WORLD, VP_G_PICTURE, VP_G_CHARS, VP_G_OTHER, VP_G_N };
#define VP_G_LAST VP_G_CHARS /* the last group with pickable rows (VP_G_CAMERA .. VP_G_LAST) */
/* the hub's rows (1.2) and the group pages' titles after "VI-PATCH · " */
static const struct {
    const char *row, *title;
} VP_GROUPS[VP_G_N] = {
    {"", ""},
    {"Camera", "CAMERA"},
    {"Gore", "GORE"},
    {"World", "WORLD"},
    {"Picture", "PICTURE"},
    {"Character", "CHARACTER"},
    {"Built in or not usable", "BUILT IN"},
};

#define VP_F_U 1u /* untested with frame generation (cave entries, until their console round) */
#define VP_F_X 2u /* blocked: it sets the frame rate or the resolution */

enum { VP_FAM_NONE = -1, VP_FAM_UW, VP_FAM_DISM, VP_FAM_CHAR, VP_FAM_N };
struct vp_family {
    const char *id;        /* the slot prefix of its members: <id>-<value> */
    const char *stem_pre;  /* a name that starts with this (case ignored) ... */
    const char *stem_post; /* ... or ends with this joins the family; the rest is the value */
    const char *label;     /* the selector row */
    const char *none;      /* the selector's value with no member picked */
    int group;
    const char *help;
    unsigned flags;        /* a joined member's flags */
};
static const struct vp_family VP_FAMILIES[VP_FAM_N] = {
    {"uw", "Ultrawide ", NULL, "Ultrawide", "OFF", VP_G_PICTURE, "For ultrawide monitors set to stretch 16:9.", VP_F_U},
    {"dism", "Dismemberment ", NULL, "Dismemberment", "THE GAME'S", VP_G_GORE, /* the PC's "Dismemberment chance": too wide for the row */
     "How readily a shot takes a limb off.", VP_F_U},
    {"char", NULL, " replaces Lucia", "Replace Lucia with", "OFF", VP_G_CHARS,
     "Mandy or Vicky in Lucia's place (a model swap).", VP_F_U},
};

struct vp_row {
    const char *slot, *name;
    int group, family;
    const char *label, *help, *builtin;
    unsigned flags;
};
/* VI-Patch v1.9.5's 33 entries, in the menu's order: the groups of 1.3, then "Built in or not usable" */
static const struct vp_row VP_ROWS[] = {
    /* all39e: the PC's sections, order and names (larp settings_tab_rows.rs PATCHES); `name` stays VI-Patch's */
    /* Camera */
    {"firstperson", "First person", VP_G_CAMERA, VP_FAM_NONE, "First-person view",
     "In game: R3 + D-pad Right, first / third person.", NULL, VP_F_U},
    {"freecam", "Freecam", VP_G_CAMERA, VP_FAM_NONE, "Free camera", "In game: R3 + D-pad Left. Sticks move and look.", NULL,
     VP_F_U},
    {"nocamerashake", "No Camera Shake", VP_G_CAMERA, VP_FAM_NONE, "No camera shake",
     "No shake from shots, explosions and speed.", NULL, 0},
    /* (the PC's Gyro aim section) */
    {"gyroaim", "Gyro aim", VP_G_CAMERA, VP_FAM_NONE, "Gyro aim", "In game: hold L2 and turn the controller to aim.", NULL,
     VP_F_U},
    /* Gore */
    {"dism-25", "Dismemberment 25%", VP_G_GORE, VP_FAM_DISM, "25%", "How readily a shot takes a limb off.", NULL, VP_F_U},
    {"dism-50", "Dismemberment 50%", VP_G_GORE, VP_FAM_DISM, "50%", "How readily a shot takes a limb off.", NULL, VP_F_U},
    {"dism-100", "Dismemberment 100%", VP_G_GORE, VP_FAM_DISM, "100%", "How readily a shot takes a limb off.", NULL, VP_F_U},
    {"blastdism", "Explosion dismemberment", VP_G_GORE, VP_FAM_NONE, "Explosions dismember",
     "A close explosion always does, not by chance.", NULL, 0},
    {"goredeadbodies", "Gore dead bodies", VP_G_GORE, VP_FAM_NONE, "Gore on dead bodies",
     "Dead bodies can still lose limbs.", NULL, 0},
    /* World */
    {"nocriminalprofile", "No criminal profile", VP_G_WORLD, VP_FAM_NONE, "No criminal profile",
     "Crimes no longer lower your criminal profile.", NULL, VP_F_U},
    /* Picture */
    {"nobloom", "No Bloom", VP_G_PICTURE, VP_FAM_NONE, "No bloom", "No glow around bright lights, the sun and the sky.",
     NULL, VP_F_U},
    {"uw-219", "Ultrawide 21:9", VP_G_PICTURE, VP_FAM_UW, "21:9", "For ultrawide monitors set to stretch 16:9.", NULL,
     VP_F_U},
    {"uw-329", "Ultrawide 32:9", VP_G_PICTURE, VP_FAM_UW, "32:9", "For ultrawide monitors set to stretch 16:9.", NULL,
     VP_F_U},
    /* Character */
    {"noclothing", "No clothing", VP_G_CHARS, VP_FAM_NONE, "No clothing", "In game: hold D-pad Down + press R3.", NULL,
     0}, /* tested beside frame generation on the owner's base PS5 10.40, all4 2026-12-14 */
    {"char-mandy", "Mandy replaces Lucia", VP_G_CHARS, VP_FAM_CHAR, "MANDY", "Mandy or Vicky in Lucia's place (a model swap).",
     NULL, VP_F_U},
    {"char-vicky", "Vicky replaces Lucia", VP_G_CHARS, VP_FAM_CHAR, "VICKY", "Mandy or Vicky in Lucia's place (a model swap).",
     NULL, VP_F_U},
    {"uncensored", "Uncensored", VP_G_CHARS, VP_FAM_NONE, "Uncensored", "AU / NZ copies: the uncut game. Story mode only.",
     NULL, 0},
    /* Built in or not usable: the 11 that are byte for byte a built-in patch, then the 5 that set frame rate or size */
    {"nomotionblur", "No Motion Blur", VP_G_OTHER, VP_FAM_NONE, "No Motion Blur", NULL, "noblur", 0},
    {"novignette", "No Vignette", VP_G_OTHER, VP_FAM_NONE, "No Vignette", NULL, "novignette", 0},
    {"nodarkedges", "No Dark Edges", VP_G_OTHER, VP_FAM_NONE, "No Dark Edges", NULL, "nodarkedges", 0},
    {"nodof", "No depth of field", VP_G_OTHER, VP_FAM_NONE, "No depth of field", NULL, "nodof", 0},
    {"nolensflare", "No lens flare", VP_G_OTHER, VP_FAM_NONE, "No lens flare", NULL, "nolensflare", 0},
    {"skipintro", "Skip intro logos", VP_G_OTHER, VP_FAM_NONE, "Skip intro logos", NULL, "skipintro", 0},
    {"closefix", "Close game fix", VP_G_OTHER, VP_FAM_NONE, "Close game fix", NULL, "closefix", 0},
    {"weatherfix", "Weather fix", VP_G_OTHER, VP_FAM_NONE, "Weather fix", NULL, "weather-story", 0},
    {"weatherclassic", "Weather fix Classic", VP_G_OTHER, VP_FAM_NONE, "Weather fix Classic", NULL, "weather", 0},
    {"ps5pro-pssr", "PS5 preset on PS5 Pro with PSSR", VP_G_OTHER, VP_FAM_NONE, "PS5 Pro preset PSSR", NULL, "ps5-preset",
     0},
    {"ps5pro-taa", "PS5 Preset on PS5 Pro with TAA", VP_G_OTHER, VP_FAM_NONE, "PS5 Pro preset TAA", NULL,
     "ps5-preset-taa", 0},
    {"unlockfps", "Unlock FPS", VP_G_OTHER, VP_FAM_NONE, "Unlock FPS", NULL, NULL, VP_F_X},
    {"fps60", "60 FPS", VP_G_OTHER, VP_FAM_NONE, "60 FPS", NULL, NULL, VP_F_X},
    {"fps40", "40 FPS", VP_G_OTHER, VP_FAM_NONE, "40 FPS", NULL, NULL, VP_F_X},
    {"res1080p", "1080p", VP_G_OTHER, VP_FAM_NONE, "1080p", NULL, NULL, VP_F_X},
    {"res720p", "720p", VP_G_OTHER, VP_FAM_NONE, "720p", NULL, NULL, VP_F_X},
};
#define VP_NROWS ((int)(sizeof(VP_ROWS) / sizeof(VP_ROWS[0])))

/* ASCII lower case, only letters and digits; returns the length (cut to cap - 1) */
static inline size_t vp_norm(const char *s, char *out, size_t cap) {
    size_t o = 0;
    for (; s && *s && o + 1 < cap; s++) {
        char c = *s;
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            out[o++] = c;
    }
    if (cap)
        out[o] = 0;
    return o;
}
static inline int vp_name_eq(const char *a, const char *b) {
    char x[128], y[128];
    return vp_norm(a, x, sizeof(x)) > 0 && vp_norm(b, y, sizeof(y)) > 0 && strcmp(x, y) == 0;
}
static inline const struct vp_row *vp_row_by_name(const char *name) {
    for (int i = 0; i < VP_NROWS; i++)
        if (vp_name_eq(VP_ROWS[i].name, name))
            return &VP_ROWS[i];
    return NULL;
}
static inline const struct vp_row *vp_row_by_slot(const char *slot) {
    for (int i = 0; slot && i < VP_NROWS; i++)
        if (strcmp(VP_ROWS[i].slot, slot) == 0)
            return &VP_ROWS[i];
    return NULL;
}
/* counts for the detection: a row of VI-Patch's own (not a built-in, not blocked) */
static inline int vp_detect_hit(const char *name) {
    const struct vp_row *r = vp_row_by_name(name);
    return r && !r->builtin && !(r->flags & VP_F_X);
}
static inline int vp_lower(int c) {
    return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}
/* a name the table does not know that joins a family by its stem: the family, *slot and *label filled; -1 none */
static inline int vp_family_join(const char *name, char *slot, size_t scap, char *label, size_t lcap) {
    const size_t n = strlen(name);
    for (int f = 0; f < VP_FAM_N; f++) {
        const char *rs = NULL, *re = NULL;
        if (VP_FAMILIES[f].stem_pre) {
            const size_t k = strlen(VP_FAMILIES[f].stem_pre);
            size_t i = 0;
            while (i < k && i < n && vp_lower((unsigned char)name[i]) == vp_lower((unsigned char)VP_FAMILIES[f].stem_pre[i]))
                i++;
            if (i == k && n > k)
                rs = name + k, re = name + n;
        } else {
            const size_t k = strlen(VP_FAMILIES[f].stem_post);
            size_t i = 0;
            while (i < k && i < n &&
                   vp_lower((unsigned char)name[n - 1 - i]) == vp_lower((unsigned char)VP_FAMILIES[f].stem_post[k - 1 - i]))
                i++;
            if (i == k && n > k)
                rs = name, re = name + n - k;
        }
        if (!rs)
            continue;
        while (rs < re && (*rs == ' ' || *rs == '\t'))
            rs++;
        while (re > rs && (re[-1] == ' ' || re[-1] == '\t'))
            re--;
        char rest[64], norm[64];
        const size_t rl = (size_t)(re - rs) < sizeof(rest) - 1 ? (size_t)(re - rs) : sizeof(rest) - 1;
        memcpy(rest, rs, rl);
        rest[rl] = 0;
        const size_t idl = strlen(VP_FAMILIES[f].id);
        if (!vp_norm(rest, norm, sizeof(norm)) || idl + 2 + strlen(norm) > scap)
            continue;
        memcpy(slot, VP_FAMILIES[f].id, idl);
        slot[idl] = '-';
        memcpy(slot + idl + 1, norm, strlen(norm) + 1);
        size_t o = 0;
        for (size_t i = 0; i < rl && o + 1 < lcap; i++)
            label[o++] = rest[i] >= 'a' && rest[i] <= 'z' ? (char)(rest[i] - 'a' + 'A') : rest[i];
        if (lcap)
            label[o] = 0;
        return f;
    }
    return VP_FAM_NONE;
}

/* what the table says about an entry name: 1 = known (a row, or a family's new member), 0 = not VI-Patch's as far as
 * this table knows ("New in this file") */
struct vp_hit {
    const struct vp_row *row; /* NULL for a family's new member */
    int family, group;
    char slot[VP_SLOT_MAX], label[VP_LABEL_MAX];
    const char *help, *builtin;
    unsigned flags;
};
static inline int vp_lookup(const char *name, struct vp_hit *h) {
    memset(h, 0, sizeof(*h));
    h->family = VP_FAM_NONE;
    const struct vp_row *r = vp_row_by_name(name);
    if (r) {
        h->row = r, h->family = r->family, h->group = r->group;
        snprintf(h->slot, sizeof(h->slot), "%s", r->slot);
        snprintf(h->label, sizeof(h->label), "%s", r->label);
        h->help = r->help, h->builtin = r->builtin, h->flags = r->flags;
        return 1;
    }
    const int f = vp_family_join(name, h->slot, sizeof(h->slot), h->label, sizeof(h->label));
    if (f == VP_FAM_NONE)
        return 0;
    h->family = f, h->group = VP_FAMILIES[f].group;
    h->help = VP_FAMILIES[f].help, h->flags = VP_FAMILIES[f].flags;
    return 1;
}
