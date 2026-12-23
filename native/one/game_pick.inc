/* game_pick.inc (included by ps5fg.c) - which of the known game builds is running (game_build.h). Asked first in
 * one_patch_game, before a byte is written. The title id is the process's (find_game); the build is told by the code:
 * both import stubs the hooks need (RegisterBuffers2, SetFlip) must be a jump through the slot of the same build. A
 * backport patches bytes elsewhere, so it is still known. Anything else is refused, with the reason in the log. */
#define GB_PICK_TRIES 100 /* x 30 ms (m2inj's poll): code that is readable but no known build's, before it is refused */
static int g_gb_refused; /* 1: refused for this reason (the message on screen) */

/* the build whose stubs are there: >= 0, -1 = readable but none, -2 = not readable yet. seen: the bytes at build 0's stub */
static int gb_by_code(pid_t pid, uintptr_t base, uint8_t seen[2][6]) {
    static const uint32_t STUB[2] = {0x8f678e0u, 0x8f69210u}, SLOT[2] = {0xa3eaa28u, 0xa3eb6c0u};
    int some = 0;
    for (int b = 0; b < GB_COUNT; b++) {
        int ok = 0;
        for (int k = 0; k < 2; k++) {
            uint8_t s[6];
            const uint32_t at = gb_va_in(b, STUB[k]);
            int32_t d;
            if (rd(pid, base + at, s, sizeof(s)) != 0)
                return -2;
            if (b == GB_0102)
                memcpy(seen[k], s, sizeof(s));
            for (size_t i = 0; i < sizeof(s); i++)
                some |= s[i];
            memcpy(&d, s + 2, 4);
            ok += s[0] == 0xff && s[1] == 0x25 && at + 6u + (uint32_t)d == gb_va_in(b, SLOT[k]);
        }
        if (ok == 2)
            return b;
    }
    return some ? -1 : -2;
}

/* 1: known (g_gb set, said once a game process); 0: not readable yet; -1: refused */
static int gb_pick(pid_t pid, uintptr_t base) {
    static pid_t known, odd;
    static int tries;
    if (known == pid)
        return 1;
    uint8_t seen[2][6] = {{0}};
    const int b = gb_by_code(pid, base, seen);
    if (b == -2)
        return 0;
    if (b < 0) {
        if (odd != pid)
            odd = pid, tries = 0;
        if (++tries < GB_PICK_TRIES)
            return 0;
        g_gb_refused = 1;
        out("game check: %s runs a build this payload does not know - it knows " GB_KNOWN_TEXT GB_KNOWN_MORE
            ". Nothing is written and frame generation stays off. (The code at %#x reads %02x %02x %02x %02x %02x %02x, "
            "at %#x %02x %02x %02x %02x %02x %02x.)\n", gb_title(), 0x8f678e0u, seen[0][0], seen[0][1], seen[0][2],
            seen[0][3], seen[0][4], seen[0][5], 0x8f69210u, seen[1][0], seen[1][1], seen[1][2], seen[1][3], seen[1][4],
            seen[1][5]);
        return -1;
    }
    g_gb = b;
    g_gb_refused = 0;
    known = pid;
    out("game check: %s, build %s (told by its code)%s\n", gb_title(), gb_version(),
        g_gb == GB_0102 ? "" : " - places of our own code and data are named below as on 01.002.001");
    return 1;
}
