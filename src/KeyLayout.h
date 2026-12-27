#pragma once

#include <cstdint>

/*---------------------------------------------------------*\
| Physical layout of the SPC Gear GK650K (full size, ANSI)  |
\*---------------------------------------------------------*/
constexpr unsigned int KEY_COUNT        = 104;
constexpr unsigned int LAYOUT_ROWS      = 6;
constexpr unsigned int LAYOUT_COLUMNS   = 21;

struct Key
{
    const char* name;

    /*-----------------------------------------------------*\
    | Where this key's color lives in the keyboard's memory |
    \*-----------------------------------------------------*/
    uint8_t     position;
};

extern const Key    KEYS[KEY_COUNT];

/*---------------------------------------------------------*\
| Which key sits in which spot of the keyboard, as an index |
| into KEYS. Spots without a key are NO_KEY.                |
\*---------------------------------------------------------*/
constexpr unsigned int NO_KEY = 0xFFFFFFFF;

extern unsigned int LAYOUT[LAYOUT_ROWS][LAYOUT_COLUMNS];
