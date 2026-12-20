/* wf_words.h - the PC's words for the WindyFilm rows' values (ps5-fsr4-lite THIET-KE-PCTAB-1217.md 1.1, P2): each
 * row's names once, letter for letter as the PC's rows file has them (larp settings_tab_rows.rs, English), in the order
 * of the row's values (the index the files and the picks keep). The game's Settings tab shows them as they are
 * (stab.inc); the ViceFX menu's pills are made from them when the code is compiled (WF_PILL_TABLE: ASCII to capitals,
 * the pill face has no lower case; the value that means "nothing" too, the owner's Q1 (b): "Off" -> "OFF"). A row's
 * one exception to the pill rule is said where it is made (wf_menu.h).
 * Pure: no console code. tests/stab_test.cpp checks the tables against the PC's lists typed out again, and the tab's
 * labels made from them; tests/menu_test.cpp the pills. The console build has it flat in /tmp (setup.sh). */
#pragma once
#include <stddef.h>

#define WF_NW(w) ((int)(sizeof(w) / sizeof((w)[0])))

/* ---- the PC's words, by row (THIET-KE-PCTAB-1217.md table 1.2: the row's number there) ---- */
static constexpr const char *const WFW_STR[] = {"30 %", "50 %", "70 %", "85 %", "100 %"};    /* 4 Film colour strength */
static constexpr const char *const WFW_CON[] = {"0 %", "25 %", "50 %", "75 %", "100 %"};     /* 5 Film contrast */
static constexpr const char *const WFW_HDR[] = {"70 %", "80 %", "85 %", "90 %", "100 %"};    /* 6 HDR contrast */
static constexpr const char *const WFW_EI[] = {"-1 EV",   "-2/3 EV", "-1/3 EV", "0",       "+1/3 EV", /* 7 Film exposure */
                                               "+2/3 EV", "+1 EV",   "+4/3 EV", "+5/3 EV", "+2 EV"};
static constexpr const char *const WFW_INPUT[] = {"sRGB", "Neutral"};                         /* 8 Film colour input */
static constexpr const char *const WFW_HAL[] = {"Off", "Wide", "Tight", "Wrap", "Lab"}; /* 9 Halation */
static constexpr const char *const WFW_HSTR[] = {"0.25", "0.5", "0.75", "1", "1.5", "2", "3"}; /* 10 Halation strength */
static constexpr const char *const WFW_BLOOM[] = {"Off", "Low", "Normal", "Strong", "Lab"};    /* 11 Film bloom */
static constexpr const char *const WFW_MIST[] = {"Off",       "White 1/8", "White 1/4", "White 1/2", "White 1", /* 12 */
                                                 "Black 1/8", "Black 1/4", "Black 1/2", "Black 1"}; /* Mist filter */
static constexpr const char *const WFW_GRAIN[] = {"Off",        "Fine",         "Normal",       "Strong", /* 13 Film grain */
                                                  "Even, fine", "Even, normal", "Even, strong", "Lab"};
static constexpr const char *const WFW_GRAINHL[] = {"Kept", "25 %", "50 %", "75 %", "100 %"}; /* Even grain in highlights */
static constexpr const char *const WFW_GAUGE[] = {"8 mm", "16 mm", "35 mm", "65 mm"};          /* 14 Film gauge */
static constexpr const char *const WFW_STREAK[] = {"Off", "Short", "Normal", "Long", /* 19 Anamorphic streak */
                                                   "Lens flare, UDS style"};
/* 15 Lens: its "nothing" value (film.rs); then the looks and every other lens by name (wf_menu.h wfl_simple_*) */
static constexpr const char *const WFW_LENSNONE[] = {"None, round bokeh"};
static constexpr const char *const WFW_ANA[] = {"Off", "1.33x", "1.5x", "1.8x", "2x"};         /* 16 Anamorphic */
static constexpr const char *const WFW_FOV[] = {"70 %",  "80 %",  "90 %",  "100 %",            /* 18 Third-person view */
                                                "110 %", "120 %", "130 %", "140 %"};
static constexpr const char *const WFW_AMT[] = {"25 %", "50 %", "75 %", "100 %", "150 %", "200 %"}; /* 20 Lens amount */
/* 21 Depth of field: the PC's three (DOF_CHOICES); Cinematics only by fsr4/wd_cine.h's test (THIET-KE-PCTAB 3, #21 D3) */
static constexpr const char *const WFW_DOF[] = {"Off", "Cinematics only", "Whole game"};
/* 17 The lens's own view: the PC's three (lens_view); Cinematics only by the same test (#17, THIET-KE-LENSVIEW-1218) */
static constexpr const char *const WFW_LVIEW[] = {"Off", "Cinematics only", "Whole game"};
static constexpr const char *const WFW_STOP[] = {"As the lens", "f/0.95", "f/1.4", "f/2",  "f/2.8", /* 22 Aperture */
                                                 "f/4",         "f/5.6",  "f/8",   "f/11", "f/16"};
static constexpr const char *const WFW_FOCUS[] = {"Auto", "The character", "1 m",  "1.5 m", "2 m", "3 m", /* 23 Focus */
                                                  "5 m",  "8 m",           "12 m", "20 m",  "50 m"};
static constexpr const char *const WFW_SCALE[] = {"0.5", "1", "1.5", "2", "2.5", "3", "4", "6"}; /* 24 Amount of blur */
static constexpr const char *const WFW_BOOST[] = {"Off", "1", "2", "3", "4", "6"};               /* 25 Bokeh boost */
static constexpr const char *const WFW_BOOSTAT[] = {"0.1", "0.3", "0.5", "1", "2"};             /* 26 Boost threshold */
static constexpr const char *const WFW_DQUAL[] = {"Auto", "Quarter", "Half"}; /* dofhalf: DOF quality (PS5 only) */
static constexpr const char *const WFW_SSTR[] = {"0.25", "0.5", "1", "1.5", "2", "3"};          /* 28 Streak strength */
static constexpr const char *const WFW_SCOL[] = {"Blue", "The light's", "Amber"};            /* 29 Streak colour */
static constexpr const char *const WFW_CA[] = {"Off", "0.25", "0.5", "1", "2"};          /* 30 Chromatic aberration */
static constexpr const char *const WFW_SOFT[] = {"Off", "0.08", "0.10", "0.12", "0.15", "0.18"}; /* 31 Lens softness */
static constexpr const char *const WFW_VIG[] = {"Off", "0.25", "0.30", "0.35", "0.45"};  /* 32 Lens vignette */
static constexpr const char *const WFW_NATVIG[] = {"Off", "0.5", "1"};                   /* 33 Natural vignetting */
static constexpr const char *const WFW_RADIAL[] = {"Off", "0.1", "0.25", "0.5"};         /* 34 Radial blur */
static constexpr const char *const WFW_DISTORT[] = {"Off", "0.03", "0.06", "0.1"};       /* 35 Barrel distortion */
/* car gloss (O7 / O9; the PC's settings_tab_rows.rs section Cars, its words letter for letter) */
/* Car preset (the PC's car_gloss_preset, agreed 12-19); Glossy cars (the mode row) is its first four */
static constexpr const char *const WFW_CGPRESET[] = {"Off", "Glossy", "Very glossy", "Mirror", "INI", "Custom", "Params file"};
static constexpr const char *const WFW_CGAMT[] = {"As the mode", "25 %", "50 %", "75 %", "100 %"};    /* Gloss amount */
static constexpr const char *const WFW_CGSMOOTH[] = {"As the mode", "0.85", "0.9", "0.94", "0.97", "0.99"}; /* sharpness */
static constexpr const char *const WFW_CGFRES[] = {"As the mode", "0.04", "0.08", "0.12", /* Reflection strength */
                                                   "0.16",        "0.25", "0.35", "0.5"};
static constexpr const char *const WFW_CGMETAL[] = {"As the mode", "0", "0.2", "0.4", "0.6", "0.8", "1"}; /* Metallic */
static constexpr const char *const WFW_CGREACH[] = {"As the mode", "Glossy parts only", "Medium", "Wide", "Widest"}; /* Reach */
/* O17 Exposure (EV), settings.rs: the 13 words in one blob, no table of pointers (a static pointer is a 24 B relocation
 * in the module's last page, which all37 left 120 B of, 12-19); wfw_ev(i) or a wfw_ev_list on the stack hand them out */
#define WFW_NEV 13
static constexpr char WFW_EV_BLOB[] = "-2.0\0-1.5\0-1.0\0-0.75\0-0.5\0-0.25\0"
                                      "0.0\0+0.25\0+0.5\0+0.75\0+1.0\0+1.5\0+2.0";
static_assert(sizeof(WFW_EV_BLOB) == 68, "the 13 EV words, each with its 0");
static inline const char *wfw_ev(int i)
{
    const char *p = WFW_EV_BLOB;
    for (i = i < 0 ? 0 : i >= WFW_NEV ? WFW_NEV - 1 : i; i > 0; i--)
        while (*p++)
            ;
    return p;
}
struct wfw_ev_list /* the 13 pointers, made where they are used (stack), never stored statically */
{
    const char *s[WFW_NEV];
    wfw_ev_list()
    {
        for (int i = 0; i < WFW_NEV; i++)
            s[i] = wfw_ev(i);
    }
};

/* ---- the pills: a table of words in capitals, in one constant object (its pointers point into its own text) ---- */
static constexpr char wf_cap(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}
/* at, alt: the one value whose pill is not the capitals of its word (wf_menu.h says why), -1 none */
template <int N> constexpr size_t wf_words_bytes(const char *const (&w)[N], int at = -1, const char *alt = nullptr)
{
    size_t b = 0;
    for (int i = 0; i < N; i++)
    {
        const char *p = i == at && alt ? alt : w[i];
        do
            b++;
        while (*p++);
    }
    return b;
}
template <int N, size_t B> struct wf_pills
{
    char text[B];
    const char *s[N];
    constexpr wf_pills(const char *const (&w)[N], int at = -1, const char *alt = nullptr) : text{}, s{}
    {
        size_t o = 0;
        for (int i = 0; i < N; i++)
        {
            s[i] = text + o;
            const char *p = i == at && alt ? alt : w[i];
            do
                text[o++] = wf_cap(*p);
            while (*p++);
        }
    }
};
/* name: the pill table (an array of N strings, as the hand-typed tables before it), from the words */
#define WF_PILL_TABLE(name, words)                                                                                     \
    static constexpr wf_pills<WF_NW(words), wf_words_bytes(words)> name##_PILLS{words};                               \
    static constexpr const char *const(&name)[WF_NW(words)] = name##_PILLS.s
/* ... with value at's pill alt (in capitals too) */
#define WF_PILL_TABLE_BUT(name, words, at, alt)                                                                        \
    static constexpr wf_pills<WF_NW(words), wf_words_bytes(words, at, alt)> name##_PILLS{words, at, alt};             \
    static constexpr const char *const(&name)[WF_NW(words)] = name##_PILLS.s
