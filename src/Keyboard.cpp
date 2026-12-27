/*---------------------------------------------------------*\
| USB protocol of the SPC Gear GK650K                       |
|                                                           |
| The keyboard uses the "EVision V2" protocol. What is      |
| known about it comes from OpenRGB's EVision V2 driver by  |
| Le Philousophe and from KRtekTM's work on the GK650K.     |
|                                                           |
| Every message is 64 bytes long, and the keyboard answers  |
| each one with a message of the same shape:                |
|                                                           |
|   byte 0      always 4                                    |
|   byte 1-2    checksum: sum of bytes 3 to 63              |
|   byte 3      command                                     |
|   byte 4      number of data bytes                        |
|   byte 5-6    address to read from or write to            |
|   byte 7      0, or an error code in the answer           |
|   byte 8-63   data                                        |
|                                                           |
| Numbers that take two bytes are stored low byte first.    |
|                                                           |
| SPDX-License-Identifier: GPL-2.0-or-later                 |
\*---------------------------------------------------------*/

#include "Keyboard.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "KeyLayout.h"

/*---------------------------------------------------------*\
| The keyboard shows up as several USB devices at once.     |
| Lighting is controlled through this one.                  |
\*---------------------------------------------------------*/
constexpr unsigned short    USB_VENDOR              = 0x3299;
constexpr unsigned short    USB_PRODUCT             = 0x4E93;
constexpr int               USB_INTERFACE           = 1;
constexpr unsigned short    USB_USAGE_PAGE          = 0xFF1C;

constexpr std::size_t       MESSAGE_SIZE            = 64;
constexpr std::size_t       MESSAGE_HEADER_SIZE     = 8;
constexpr std::size_t       MESSAGE_DATA_SIZE       = MESSAGE_SIZE - MESSAGE_HEADER_SIZE;
constexpr uint8_t           MESSAGE_ID              = 4;

constexpr std::chrono::milliseconds REPLY_TIMEOUT(1000);
constexpr std::chrono::milliseconds RECONNECT_INTERVAL(2000);

enum Command : uint8_t
{
    COMMAND_BEGIN_CHANGES           = 0x01,
    COMMAND_END_CHANGES             = 0x02,
    COMMAND_READ_INFO               = 0x03,
    COMMAND_READ_SETTINGS           = 0x05,
    COMMAND_WRITE_SETTINGS          = 0x06,
    COMMAND_READ_CUSTOM_COLORS      = 0x0A,
    COMMAND_WRITE_CUSTOM_COLORS     = 0x0B,
    COMMAND_SHOW_LIVE_COLORS        = 0x12,
    COMMAND_STOP_LIVE_COLORS        = 0x13,
};

/*---------------------------------------------------------*\
| Settings memory: the number of the active profile (0-2),  |
| followed by the profiles, 64 bytes each                   |
\*---------------------------------------------------------*/
constexpr uint16_t          ADDRESS_ACTIVE_PROFILE  = 0;
constexpr uint16_t          ADDRESS_FIRST_PROFILE   = 1;
constexpr uint16_t          PROFILE_SIZE            = 64;
constexpr uint8_t           PROFILE_COUNT           = 3;

/*---------------------------------------------------------*\
| Where things are inside a profile                         |
\*---------------------------------------------------------*/
enum ProfileOffset
{
    PROFILE_EFFECT                  = 0x00,
    PROFILE_BRIGHTNESS              = 0x01,
    PROFILE_SPEED                   = 0x02,
    PROFILE_DIRECTION               = 0x03,
    PROFILE_RANDOM_COLOR            = 0x04,
    PROFILE_RED                     = 0x05,
    PROFILE_GREEN                   = 0x06,
    PROFILE_BLUE                    = 0x07,
    PROFILE_SURMOUNT_COLOR          = 0x11,
    PROFILE_EFFECT_SETTINGS_SIZE    = 0x12,
    PROFILE_CUSTOM_SLOT             = 0x19,
};

/*---------------------------------------------------------*\
| Colors are stored as red, green, blue for each position.  |
| There are a few more positions than keys.                 |
\*---------------------------------------------------------*/
constexpr std::size_t       POSITION_COUNT          = 126;
constexpr std::size_t       COLOR_DATA_SIZE         = POSITION_COUNT * 3;
constexpr uint16_t          CUSTOM_SLOT_SIZE        = 512;

/*---------------------------------------------------------*\
| A position with no key behind it, so writing to it        |
| changes nothing you could see                             |
\*---------------------------------------------------------*/
constexpr uint8_t           UNUSED_POSITION         = 1;

static std::vector<uint8_t> ColorsToKeyboardData(const std::vector<RGBColor>& colors)
{
    std::vector<uint8_t> data(COLOR_DATA_SIZE, 0);

    for(std::size_t key = 0; key < std::min<std::size_t>(colors.size(), KEY_COUNT); key++)
    {
        uint8_t* rgb = &data[KEYS[key].position * 3];

        rgb[0] = RGBGetRValue(colors[key]);
        rgb[1] = RGBGetGValue(colors[key]);
        rgb[2] = RGBGetBValue(colors[key]);
    }

    return data;
}

Keyboard::~Keyboard()
{
    Disconnect();
}

/*---------------------------------------------------------*\
| Connection                                                |
\*---------------------------------------------------------*/
bool Keyboard::Connect()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    Disconnect();

    last_connect_attempt = std::chrono::steady_clock::now();

    if(!OpenDevice())
    {
        return false;
    }

    /*-----------------------------------------------------*\
    | Make sure this really is a keyboard we understand     |
    | before anything gets written to it                    |
    \*-----------------------------------------------------*/
    uint8_t info[7];

    if(!Read(COMMAND_READ_INFO, 0, info, sizeof(info))
    || info[0] != 0xAA
    || info[1] != 0x55
    || info[5] != POSITION_COUNT)
    {
        Disconnect();
        return false;
    }

    connection_count++;
    return true;
}

void Keyboard::Disconnect()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    if(device)
    {
        hid_close(device);
        device = nullptr;
    }
}

bool Keyboard::OpenDevice()
{
    hid_device_info* devices = hid_enumerate(USB_VENDOR, USB_PRODUCT);

    for(hid_device_info* info = devices; info && !device; info = info->next)
    {
        if(info->interface_number != USB_INTERFACE || info->usage_page != USB_USAGE_PAGE)
        {
            continue;
        }

        device = hid_open_path(info->path);

        if(device)
        {
            /*---------------------------------------------*\
            | The version is written the way it reads in    |
            | hex: 0x0104 means 1.04                        |
            \*---------------------------------------------*/
            char version[8];
            snprintf(version, sizeof(version), "%x.%02x", info->release_number >> 8, info->release_number & 0xFF);

            location            = std::string("HID: ") + info->path;
            firmware_version    = version;
        }
    }

    hid_free_enumeration(devices);
    return device != nullptr;
}

bool Keyboard::ReconnectIfNeeded()
{
    if(device)
    {
        return true;
    }

    /*-----------------------------------------------------*\
    | Looking for USB devices takes a moment, so don't do   |
    | it for every single color update                      |
    \*-----------------------------------------------------*/
    if(std::chrono::steady_clock::now() - last_connect_attempt < RECONNECT_INTERVAL)
    {
        return false;
    }

    return Connect();
}

unsigned int Keyboard::GetConnectionCount()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);
    return connection_count;
}

std::string Keyboard::GetLocation()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);
    return location;
}

std::string Keyboard::GetFirmwareVersion()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);
    return firmware_version;
}

/*---------------------------------------------------------*\
| Messages                                                  |
\*---------------------------------------------------------*/
bool Keyboard::Send(uint8_t command, uint16_t address, const uint8_t* data, uint8_t size, uint8_t* reply)
{
    if(!device || size > MESSAGE_DATA_SIZE)
    {
        return false;
    }

    uint8_t message[MESSAGE_SIZE] = {};

    message[0] = MESSAGE_ID;
    message[3] = command;
    message[4] = size;
    message[5] = address & 0xFF;
    message[6] = address >> 8;

    if(data)
    {
        memcpy(&message[MESSAGE_HEADER_SIZE], data, size);
    }

    uint16_t checksum = 0;

    for(std::size_t i = 3; i < MESSAGE_SIZE; i++)
    {
        checksum += message[i];
    }

    message[1] = checksum & 0xFF;
    message[2] = checksum >> 8;

    if(hid_write(device, message, MESSAGE_SIZE) != (int)MESSAGE_SIZE)
    {
        Disconnect();
        return false;
    }

    /*-----------------------------------------------------*\
    | Wait for the answer to this message, skipping late    |
    | answers to any earlier ones. The answer repeats the   |
    | checksum and address of the message it belongs to.    |
    \*-----------------------------------------------------*/
    const auto deadline = std::chrono::steady_clock::now() + REPLY_TIMEOUT;

    while(true)
    {
        const auto time_left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());

        if(time_left.count() <= 0)
        {
            return false;
        }

        uint8_t     answer[MESSAGE_SIZE] = {};
        const int   received = hid_read_timeout(device, answer, MESSAGE_SIZE, (int)time_left.count());

        if(received < 0)
        {
            Disconnect();
            return false;
        }

        const bool  is_our_answer = received == (int)MESSAGE_SIZE
                                 && memcmp(answer, message, 4) == 0
                                 && memcmp(&answer[5], &message[5], 2) == 0;

        if(!is_our_answer)
        {
            continue;
        }

        if(answer[7] != 0)
        {
            return false;
        }

        if(reply)
        {
            if(answer[4] != size)
            {
                return false;
            }

            memcpy(reply, &answer[MESSAGE_HEADER_SIZE], size);
        }

        return true;
    }
}

bool Keyboard::Read(uint8_t command, uint16_t address, uint8_t* data, std::size_t size)
{
    for(std::size_t done = 0; done < size; )
    {
        const uint8_t part = (uint8_t)std::min(size - done, MESSAGE_DATA_SIZE);

        if(!Send(command, (uint16_t)(address + done), nullptr, part, data + done))
        {
            return false;
        }

        done += part;
    }

    return true;
}

bool Keyboard::Write(uint8_t command, uint16_t address, const uint8_t* data, std::size_t size)
{
    for(std::size_t done = 0; done < size; )
    {
        const uint8_t part = (uint8_t)std::min(size - done, MESSAGE_DATA_SIZE);

        if(!Send(command, (uint16_t)(address + done), data + done, part))
        {
            return false;
        }

        done += part;
    }

    return true;
}

/*---------------------------------------------------------*\
| Built-in effects                                          |
\*---------------------------------------------------------*/
bool Keyboard::ReadActiveProfile(uint8_t& profile)
{
    if(!Read(COMMAND_READ_SETTINGS, ADDRESS_ACTIVE_PROFILE, &profile, 1))
    {
        return false;
    }

    return profile < PROFILE_COUNT;
}

bool Keyboard::ReadSettings(LightingSettings& settings)
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    uint8_t profile;

    if(!ReconnectIfNeeded() || !ReadActiveProfile(profile))
    {
        return false;
    }

    const uint16_t  address = ADDRESS_FIRST_PROFILE + profile * PROFILE_SIZE;
    uint8_t         data[PROFILE_EFFECT_SETTINGS_SIZE];
    uint8_t         custom_slot;

    if(!Read(COMMAND_READ_SETTINGS, address, data, sizeof(data))
    || !Read(COMMAND_READ_SETTINGS, address + PROFILE_CUSTOM_SLOT, &custom_slot, 1))
    {
        return false;
    }

    settings.effect         = data[PROFILE_EFFECT];
    settings.brightness     = data[PROFILE_BRIGHTNESS];
    settings.speed          = data[PROFILE_SPEED];
    settings.direction      = data[PROFILE_DIRECTION];
    settings.random_color   = data[PROFILE_RANDOM_COLOR] != 0;
    settings.color          = ToRGBColor(data[PROFILE_RED], data[PROFILE_GREEN], data[PROFILE_BLUE]);
    settings.surmount_color = data[PROFILE_SURMOUNT_COLOR];
    settings.custom_slot    = custom_slot;

    return true;
}

bool Keyboard::WriteSettings(const LightingSettings& settings)
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    if(!ReconnectIfNeeded() || !Send(COMMAND_BEGIN_CHANGES))
    {
        return false;
    }

    const bool written  = WriteSettingsToActiveProfile(settings);
    const bool finished = Send(COMMAND_END_CHANGES);

    return written && finished;
}

bool Keyboard::WriteSettingsToActiveProfile(const LightingSettings& settings)
{
    uint8_t profile;

    if(!ReadActiveProfile(profile))
    {
        return false;
    }

    uint8_t data[PROFILE_EFFECT_SETTINGS_SIZE] = {};

    data[PROFILE_EFFECT]            = settings.effect;
    data[PROFILE_BRIGHTNESS]        = settings.brightness;
    data[PROFILE_SPEED]             = settings.speed;
    data[PROFILE_DIRECTION]         = settings.direction;
    data[PROFILE_RANDOM_COLOR]      = settings.random_color ? 0xFF : 0;
    data[PROFILE_RED]               = RGBGetRValue(settings.color);
    data[PROFILE_GREEN]             = RGBGetGValue(settings.color);
    data[PROFILE_BLUE]              = RGBGetBValue(settings.color);
    data[PROFILE_SURMOUNT_COLOR]    = settings.surmount_color;

    const uint16_t address = ADDRESS_FIRST_PROFILE + profile * PROFILE_SIZE;

    if(!Write(COMMAND_WRITE_SETTINGS, address, data, sizeof(data)))
    {
        return false;
    }

    if(settings.effect == EFFECT_CUSTOM)
    {
        return Write(COMMAND_WRITE_SETTINGS, address + PROFILE_CUSTOM_SLOT, &settings.custom_slot, 1);
    }

    return true;
}

/*---------------------------------------------------------*\
| Custom colors saved in the keyboard                       |
\*---------------------------------------------------------*/
bool Keyboard::ReadCustomColors(uint8_t slot, std::vector<RGBColor>& colors)
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    uint8_t data[COLOR_DATA_SIZE];

    if(slot >= CUSTOM_SLOT_COUNT
    || !ReconnectIfNeeded()
    || !Read(COMMAND_READ_CUSTOM_COLORS, slot * CUSTOM_SLOT_SIZE, data, sizeof(data)))
    {
        return false;
    }

    colors.resize(KEY_COUNT);

    for(std::size_t key = 0; key < KEY_COUNT; key++)
    {
        const uint8_t* rgb = &data[KEYS[key].position * 3];

        colors[key] = ToRGBColor(rgb[0], rgb[1], rgb[2]);
    }

    return true;
}

bool Keyboard::WriteCustomColors(uint8_t slot, const std::vector<RGBColor>& colors)
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    if(slot >= CUSTOM_SLOT_COUNT || !ReconnectIfNeeded() || !Send(COMMAND_BEGIN_CHANGES))
    {
        return false;
    }

    const std::vector<uint8_t>  data        = ColorsToKeyboardData(colors);
    const bool                  written     = Write(COMMAND_WRITE_CUSTOM_COLORS, slot * CUSTOM_SLOT_SIZE, data.data(), data.size());
    const bool                  finished    = Send(COMMAND_END_CHANGES);

    return written && finished;
}

/*---------------------------------------------------------*\
| Live colors                                               |
\*---------------------------------------------------------*/
bool Keyboard::ShowLiveColors(const std::vector<RGBColor>& colors)
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    const std::vector<uint8_t> data = ColorsToKeyboardData(colors);

    return ReconnectIfNeeded() && Write(COMMAND_SHOW_LIVE_COLORS, 0, data.data(), data.size());
}

bool Keyboard::ShowLiveColor(unsigned int key, RGBColor color)
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    if(key >= KEY_COUNT)
    {
        return false;
    }

    const uint8_t rgb[3] =
    {
        (uint8_t)RGBGetRValue(color),
        (uint8_t)RGBGetGValue(color),
        (uint8_t)RGBGetBValue(color),
    };

    return ReconnectIfNeeded() && Write(COMMAND_SHOW_LIVE_COLORS, KEYS[key].position * 3, rgb, sizeof(rgb));
}

bool Keyboard::KeepLiveColors()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    const uint8_t nothing = 0;

    return ReconnectIfNeeded() && Write(COMMAND_SHOW_LIVE_COLORS, UNUSED_POSITION * 3, &nothing, 1);
}

bool Keyboard::StopLiveColors()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    return ReconnectIfNeeded() && Send(COMMAND_STOP_LIVE_COLORS);
}
