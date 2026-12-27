#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <hidapi.h>

#include "RGBControllerInterface.h"

/*---------------------------------------------------------*\
| Lighting effects built into the keyboard                  |
\*---------------------------------------------------------*/
enum KeyboardEffect : uint8_t
{
    EFFECT_COLOR_WAVE_SHORT     = 0x01,
    EFFECT_COLOR_WAVE_LONG      = 0x02,
    EFFECT_COLOR_WHEEL          = 0x03,
    EFFECT_SPECTRUM_CYCLE       = 0x04,
    EFFECT_BREATHING            = 0x05,
    EFFECT_STATIC               = 0x06,
    EFFECT_REACTIVE             = 0x07,
    EFFECT_REACTIVE_RIPPLE      = 0x08,
    EFFECT_REACTIVE_LINE        = 0x09,
    EFFECT_STARLIGHT            = 0x0A,
    EFFECT_BLOOMING             = 0x0B,
    EFFECT_RAINBOW_VERTICAL     = 0x0C,
    EFFECT_HURRICANE            = 0x0D,
    EFFECT_ACCUMULATE           = 0x0E,
    EFFECT_STARLIGHT_SLOW       = 0x0F,
    EFFECT_VISOR                = 0x10,
    EFFECT_SURMOUNT             = 0x11,
    EFFECT_RAINBOW_CIRCLE       = 0x12,
    EFFECT_CUSTOM               = 0x14,
};

/*---------------------------------------------------------*\
| Surmount can't use any color, only one of these four      |
\*---------------------------------------------------------*/
enum SurmountColor : uint8_t
{
    SURMOUNT_RED                = 0,
    SURMOUNT_YELLOW             = 1,
    SURMOUNT_GREEN              = 2,
    SURMOUNT_CYAN               = 3,
};

constexpr uint8_t BRIGHTNESS_OFF        = 0;
constexpr uint8_t BRIGHTNESS_MAX        = 4;

/*---------------------------------------------------------*\
| The keyboard counts speed backwards: 0 is the fastest     |
\*---------------------------------------------------------*/
constexpr uint8_t SPEED_SLOWEST         = 5;
constexpr uint8_t SPEED_DEFAULT         = 3;
constexpr uint8_t SPEED_FASTEST         = 0;

constexpr uint8_t CUSTOM_SLOT_COUNT     = 10;

struct LightingSettings
{
    uint8_t     effect          = EFFECT_STATIC;
    uint8_t     brightness      = BRIGHTNESS_MAX;
    uint8_t     speed           = SPEED_DEFAULT;
    uint8_t     direction       = 0;
    bool        random_color    = false;
    RGBColor    color           = 0;
    uint8_t     surmount_color  = SURMOUNT_RED;
    uint8_t     custom_slot     = 0;
};

/*---------------------------------------------------------*\
| Talks to the keyboard over USB.                           |
|                                                           |
| There are two ways of lighting it up:                     |
|  - built-in effects, which the keyboard remembers even    |
|    after it is unplugged                                  |
|  - live colors, which the keyboard shows only as long as  |
|    we keep reminding it, and then forgets                 |
|                                                           |
| If the keyboard gets unplugged, the next call after it is |
| plugged back in reconnects on its own.                    |
|                                                           |
| All functions are safe to call from different threads and |
| return false if the keyboard did not do what was asked.   |
\*---------------------------------------------------------*/
class Keyboard
{
public:
    ~Keyboard();

    bool            Connect();
    void            Disconnect();

    /*-----------------------------------------------------*\
    | Goes up by one with every successful connection, so   |
    | that a reconnected keyboard can be noticed            |
    \*-----------------------------------------------------*/
    unsigned int    GetConnectionCount();

    std::string     GetLocation();
    std::string     GetFirmwareVersion();

    bool            ReadSettings(LightingSettings& settings);
    bool            WriteSettings(const LightingSettings& settings);

    bool            ReadCustomColors(uint8_t slot, std::vector<RGBColor>& colors);
    bool            WriteCustomColors(uint8_t slot, const std::vector<RGBColor>& colors);

    bool            ShowLiveColors(const std::vector<RGBColor>& colors);
    bool            ShowLiveColor(unsigned int key, RGBColor color);
    bool            KeepLiveColors();
    bool            StopLiveColors();

private:
    std::recursive_mutex    mutex;
    hid_device*             device              = nullptr;
    unsigned int            connection_count    = 0;
    std::string             location;
    std::string             firmware_version;
    std::chrono::steady_clock::time_point
                            last_connect_attempt;

    bool            OpenDevice();
    bool            ReconnectIfNeeded();

    bool            Send(uint8_t command, uint16_t address = 0, const uint8_t* data = nullptr, uint8_t size = 0, uint8_t* reply = nullptr);
    bool            Read(uint8_t command, uint16_t address, uint8_t* data, std::size_t size);
    bool            Write(uint8_t command, uint16_t address, const uint8_t* data, std::size_t size);

    bool            ReadActiveProfile(uint8_t& profile);
    bool            WriteSettingsToActiveProfile(const LightingSettings& settings);
};
