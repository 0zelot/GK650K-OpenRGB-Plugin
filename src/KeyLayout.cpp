#include "KeyLayout.h"

/*---------------------------------------------------------*\
| Key names match the ones OpenRGB uses for every other     |
| keyboard, so effects and profiles recognize them          |
\*---------------------------------------------------------*/
const Key KEYS[KEY_COUNT] =
{
    /* Function row */
    { "Key: Escape",              0 },
    { "Key: F1",                  2 },
    { "Key: F2",                  3 },
    { "Key: F3",                  4 },
    { "Key: F4",                  5 },
    { "Key: F5",                  6 },
    { "Key: F6",                  7 },
    { "Key: F7",                  8 },
    { "Key: F8",                  9 },
    { "Key: F9",                 10 },
    { "Key: F10",                11 },
    { "Key: F11",                12 },
    { "Key: F12",                13 },
    { "Key: Print Screen",       14 },
    { "Key: Scroll Lock",        15 },
    { "Key: Pause/Break",        16 },

    /* Number row */
    { "Key: `",                  21 },
    { "Key: 1",                  22 },
    { "Key: 2",                  23 },
    { "Key: 3",                  24 },
    { "Key: 4",                  25 },
    { "Key: 5",                  26 },
    { "Key: 6",                  27 },
    { "Key: 7",                  28 },
    { "Key: 8",                  29 },
    { "Key: 9",                  30 },
    { "Key: 0",                  31 },
    { "Key: -",                  32 },
    { "Key: =",                  33 },
    { "Key: Backspace",          34 },
    { "Key: Insert",             35 },
    { "Key: Home",               36 },
    { "Key: Page Up",            37 },
    { "Key: Num Lock",           38 },
    { "Key: Number Pad /",       39 },
    { "Key: Number Pad *",       40 },
    { "Key: Number Pad -",       41 },

    /* Tab row */
    { "Key: Tab",                42 },
    { "Key: Q",                  43 },
    { "Key: W",                  44 },
    { "Key: E",                  45 },
    { "Key: R",                  46 },
    { "Key: T",                  47 },
    { "Key: Y",                  48 },
    { "Key: U",                  49 },
    { "Key: I",                  50 },
    { "Key: O",                  51 },
    { "Key: P",                  52 },
    { "Key: [",                  53 },
    { "Key: ]",                  54 },
    { "Key: \\ (ANSI)",          55 },
    { "Key: Delete",             56 },
    { "Key: End",                57 },
    { "Key: Page Down",          58 },
    { "Key: Number Pad 7",       59 },
    { "Key: Number Pad 8",       60 },
    { "Key: Number Pad 9",       61 },
    { "Key: Number Pad +",       62 },

    /* Caps Lock row */
    { "Key: Caps Lock",          63 },
    { "Key: A",                  64 },
    { "Key: S",                  65 },
    { "Key: D",                  66 },
    { "Key: F",                  67 },
    { "Key: G",                  68 },
    { "Key: H",                  69 },
    { "Key: J",                  70 },
    { "Key: K",                  71 },
    { "Key: L",                  72 },
    { "Key: ;",                  73 },
    { "Key: '",                  74 },
    { "Key: Enter",              76 },
    { "Key: Number Pad 4",       80 },
    { "Key: Number Pad 5",       81 },
    { "Key: Number Pad 6",       82 },

    /* Shift row */
    { "Key: Left Shift",         84 },
    { "Key: Z",                  86 },
    { "Key: X",                  87 },
    { "Key: C",                  88 },
    { "Key: V",                  89 },
    { "Key: B",                  90 },
    { "Key: N",                  91 },
    { "Key: M",                  92 },
    { "Key: ,",                  93 },
    { "Key: .",                  94 },
    { "Key: /",                  95 },
    { "Key: Right Shift",        97 },
    { "Key: Up Arrow",           99 },
    { "Key: Number Pad 1",      101 },
    { "Key: Number Pad 2",      102 },
    { "Key: Number Pad 3",      103 },
    { "Key: Number Pad Enter",  104 },

    /* Bottom row */
    { "Key: Left Control",      105 },
    { "Key: Left Windows",      106 },
    { "Key: Left Alt",          107 },
    { "Key: Space",             111 },
    { "Key: Right Alt",         115 },
    { "Key: Right Fn",          116 },
    { "Key: Menu",              117 },
    { "Key: Right Control",     118 },
    { "Key: Left Arrow",        119 },
    { "Key: Down Arrow",        120 },
    { "Key: Right Arrow",       121 },
    { "Key: Number Pad 0",      123 },
    { "Key: Number Pad .",      124 },
};

#define NA NO_KEY

unsigned int LAYOUT[LAYOUT_ROWS][LAYOUT_COLUMNS] =
{
    {   0,  NA,   1,   2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  12,  13,  14,  15,  NA,  NA,  NA,  NA },
    {  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,  32,  33,  34,  35,  36 },
    {  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  52,  53,  54,  55,  56,  57 },
    {  58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  NA,  70,  NA,  NA,  NA,  71,  72,  73,  NA },
    {  74,  NA,  75,  76,  77,  78,  79,  80,  81,  82,  83,  84,  85,  NA,  NA,  86,  NA,  87,  88,  89,  90 },
    {  91,  92,  93,  NA,  NA,  NA,  94,  NA,  NA,  NA,  95,  96,  97,  98,  99, 100, 101, 102,  NA, 103,  NA },
};

#undef NA
