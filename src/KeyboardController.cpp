/*---------------------------------------------------------*\
| Connects the keyboard with OpenRGB                        |
|                                                           |
| SPDX-License-Identifier: GPL-2.0-or-later                 |
\*---------------------------------------------------------*/

#include "KeyboardController.h"

#include <algorithm>

#include "KeyLayout.h"
#include "LogManager.h"

/*---------------------------------------------------------*\
| The keyboard drops live colors when it doesn't hear from  |
| us for a while                                            |
\*---------------------------------------------------------*/
constexpr std::chrono::milliseconds REMINDER_INTERVAL(200);

/*---------------------------------------------------------*\
| Every OpenRGB mode has a number we can choose freely.     |
| Built-in effects use their own number, custom modes have  |
| their slot added on top.                                  |
\*---------------------------------------------------------*/
constexpr int   MODE_DIRECT             = 0xFF;

static int CustomMode(uint8_t slot)
{
    return EFFECT_CUSTOM | (slot << 8);
}

static uint8_t EffectOfMode(int mode_value)
{
    return mode_value & 0xFF;
}

static uint8_t SlotOfMode(int mode_value)
{
    return (mode_value >> 8) & 0xFF;
}

/*---------------------------------------------------------*\
| What can be adjusted in each effect                       |
\*---------------------------------------------------------*/
constexpr unsigned int SPEED            = MODE_FLAG_HAS_SPEED;
constexpr unsigned int LEFT_RIGHT       = MODE_FLAG_HAS_DIRECTION_LR;
constexpr unsigned int UP_DOWN          = MODE_FLAG_HAS_DIRECTION_UD;
constexpr unsigned int COLOR            = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
constexpr unsigned int COLOR_OR_RANDOM  = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR | MODE_FLAG_HAS_RANDOM_COLOR;

struct EffectDescription
{
    const char*     name;
    KeyboardEffect  effect;
    unsigned int    options;
};

static const EffectDescription EFFECTS[] =
{
    { "Static",                 EFFECT_STATIC,              COLOR_OR_RANDOM                         },
    { "Breathing",              EFFECT_BREATHING,           COLOR_OR_RANDOM | SPEED                 },
    { "Spectrum Cycle",         EFFECT_SPECTRUM_CYCLE,      SPEED                                   },
    { "Color Wave Short",       EFFECT_COLOR_WAVE_SHORT,    COLOR_OR_RANDOM | SPEED | LEFT_RIGHT    },
    { "Color Wave Long",        EFFECT_COLOR_WAVE_LONG,     COLOR_OR_RANDOM | SPEED | LEFT_RIGHT    },
    { "Color Wheel",            EFFECT_COLOR_WHEEL,         COLOR_OR_RANDOM | SPEED | LEFT_RIGHT    },
    { "Rainbow Wave Vertical",  EFFECT_RAINBOW_VERTICAL,    SPEED | UP_DOWN                         },
    { "Rainbow Circle",         EFFECT_RAINBOW_CIRCLE,      LEFT_RIGHT                              },
    { "Reactive",               EFFECT_REACTIVE,            COLOR_OR_RANDOM | SPEED                 },
    { "Reactive Ripple",        EFFECT_REACTIVE_RIPPLE,     COLOR_OR_RANDOM | SPEED                 },
    { "Reactive Line",          EFFECT_REACTIVE_LINE,       COLOR_OR_RANDOM | SPEED                 },
    { "Starlight",              EFFECT_STARLIGHT,           COLOR_OR_RANDOM | SPEED                 },
    { "Starlight Slow",         EFFECT_STARLIGHT_SLOW,      COLOR_OR_RANDOM | SPEED                 },
    { "Blooming",               EFFECT_BLOOMING,            SPEED                                   },
    { "Hurricane",              EFFECT_HURRICANE,           COLOR_OR_RANDOM | SPEED                 },
    { "Accumulate",             EFFECT_ACCUMULATE,          COLOR_OR_RANDOM | SPEED                 },
    { "Visor",                  EFFECT_VISOR,               COLOR_OR_RANDOM | SPEED                 },
    { "Surmount",               EFFECT_SURMOUNT,            COLOR                                   },
};

/*---------------------------------------------------------*\
| In the same order as the SurmountColor numbers            |
\*---------------------------------------------------------*/
static const RGBColor SURMOUNT_COLORS[] =
{
    ToRGBColor(255,   0,   0),
    ToRGBColor(255, 255,   0),
    ToRGBColor(  0, 255,   0),
    ToRGBColor(  0, 255, 255),
};

static uint8_t ClosestSurmountColor(RGBColor color)
{
    uint8_t closest             = SURMOUNT_RED;
    int     closest_distance    = INT32_MAX;

    for(uint8_t i = 0; i < 4; i++)
    {
        const int red       = (int)RGBGetRValue(color) - (int)RGBGetRValue(SURMOUNT_COLORS[i]);
        const int green     = (int)RGBGetGValue(color) - (int)RGBGetGValue(SURMOUNT_COLORS[i]);
        const int blue      = (int)RGBGetBValue(color) - (int)RGBGetBValue(SURMOUNT_COLORS[i]);
        const int distance  = red * red + green * green + blue * blue;

        if(distance < closest_distance)
        {
            closest             = i;
            closest_distance    = distance;
        }
    }

    return closest;
}

KeyboardController::KeyboardController(OpenRGBPluginAPIInterface* api) : api(api)
{
}

/*---------------------------------------------------------*\
| Setting up                                                |
\*---------------------------------------------------------*/
bool KeyboardController::Create()
{
    LightingSettings current;

    if(!keyboard.Connect() || !keyboard.ReadSettings(current))
    {
        return false;
    }

    DescribeKeyboard();
    AddModes(current);
    AddKeys();

    /*-----------------------------------------------------*\
    | OpenRGB calls these from its own thread, one at a     |
    | time                                                  |
    \*-----------------------------------------------------*/
    setup.object_ptr            = this;
    setup.DeviceUpdateLEDs      = [](void* self)            { ((KeyboardController*)self)->OnColorsChanged();   };
    setup.DeviceUpdateZoneLEDs  = [](void* self, int)       { ((KeyboardController*)self)->OnColorsChanged();   };
    setup.DeviceUpdateSingleLED = [](void* self, int key)   { ((KeyboardController*)self)->OnColorChanged(key); };
    setup.DeviceUpdateMode      = [](void* self)            { ((KeyboardController*)self)->OnModeChanged();     };
    setup.DeviceSaveMode        = [](void* self)            { ((KeyboardController*)self)->OnSave();            };

    controller = api->CreateVirtualRGBController(&setup);

    if(current.effect == EFFECT_CUSTOM)
    {
        LoadCustomColors(current.custom_slot);
    }

    reminder_thread = std::thread(&KeyboardController::RemindKeyboardOfLiveColors, this);

    return true;
}

void KeyboardController::DescribeKeyboard()
{
    setup.name          = "SPC Gear GK650K";
    setup.vendor        = "SPC Gear";
    setup.description   = "SPC Gear GK650K keyboard";
    setup.version       = keyboard.GetFirmwareVersion();
    setup.location      = keyboard.GetLocation();
    setup.type          = DEVICE_TYPE_KEYBOARD;
}

void KeyboardController::AddModes(const LightingSettings& current)
{
    /*-----------------------------------------------------*\
    | Direct: every key has its own color, nothing is saved |
    \*-----------------------------------------------------*/
    mode direct;

    direct.name         = "Direct";
    direct.value        = MODE_DIRECT;
    direct.flags        = MODE_FLAG_HAS_PER_LED_COLOR;
    direct.color_mode   = MODE_COLORS_PER_LED;

    setup.modes.push_back(direct);

    /*-----------------------------------------------------*\
    | Built-in effects                                      |
    \*-----------------------------------------------------*/
    for(const EffectDescription& description : EFFECTS)
    {
        mode effect;

        effect.name             = description.name;
        effect.value            = description.effect;
        effect.flags            = description.options | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_AUTOMATIC_SAVE;
        effect.brightness_min   = BRIGHTNESS_OFF;
        effect.brightness_max   = BRIGHTNESS_MAX;
        effect.brightness       = BRIGHTNESS_MAX;
        effect.color_mode       = MODE_COLORS_NONE;

        if(description.options & SPEED)
        {
            effect.speed_min    = SPEED_SLOWEST;
            effect.speed_max    = SPEED_FASTEST;
            effect.speed        = SPEED_DEFAULT;
        }

        if(description.options & UP_DOWN)
        {
            effect.direction    = MODE_DIRECTION_UP;
        }

        if(description.options & COLOR)
        {
            const bool random   = current.random_color && (description.options & MODE_FLAG_HAS_RANDOM_COLOR);

            effect.colors_min   = 1;
            effect.colors_max   = 1;
            effect.color_mode   = random ? MODE_COLORS_RANDOM : MODE_COLORS_MODE_SPECIFIC;
            effect.colors       = { current.random_color ? ToRGBColor(255, 255, 255) : current.color };
        }

        setup.modes.push_back(effect);
    }

    /*-----------------------------------------------------*\
    | Custom: every key has its own color, saved in one of  |
    | the keyboard's slots                                  |
    \*-----------------------------------------------------*/
    for(uint8_t slot = 0; slot < CUSTOM_SLOT_COUNT; slot++)
    {
        mode custom;

        custom.name             = "Custom " + std::to_string(slot + 1);
        custom.value            = CustomMode(slot);
        custom.flags            = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
        custom.color_mode       = MODE_COLORS_PER_LED;
        custom.brightness_min   = BRIGHTNESS_OFF;
        custom.brightness_max   = BRIGHTNESS_MAX;
        custom.brightness       = BRIGHTNESS_MAX;

        setup.modes.push_back(custom);
    }

    /*-----------------------------------------------------*\
    | Start with what the keyboard is showing right now     |
    \*-----------------------------------------------------*/
    const int current_value = (current.effect == EFFECT_CUSTOM) ? CustomMode(current.custom_slot) : current.effect;

    for(std::size_t i = 0; i < setup.modes.size(); i++)
    {
        mode& selected = setup.modes[i];

        if(selected.value != current_value)
        {
            continue;
        }

        setup.active_mode   = (int)i;
        selected.brightness = std::min(current.brightness, BRIGHTNESS_MAX);

        if(selected.flags & SPEED)
        {
            selected.speed = std::min(current.speed, SPEED_SLOWEST);
        }

        /*-------------------------------------------------*\
        | The keyboard stores 1 for left and up, and 0 for  |
        | right and down                                    |
        \*-------------------------------------------------*/
        if(selected.flags & LEFT_RIGHT)
        {
            selected.direction = current.direction ? MODE_DIRECTION_LEFT : MODE_DIRECTION_RIGHT;
        }
        else if(selected.flags & UP_DOWN)
        {
            selected.direction = current.direction ? MODE_DIRECTION_UP : MODE_DIRECTION_DOWN;
        }

        if(current.effect == EFFECT_SURMOUNT && current.surmount_color <= SURMOUNT_CYAN)
        {
            selected.colors[0] = SURMOUNT_COLORS[current.surmount_color];
        }
    }
}

void KeyboardController::AddKeys()
{
    zone keys;

    keys.name       = "Keyboard";
    keys.type       = ZONE_TYPE_MATRIX;
    keys.leds_count = KEY_COUNT;
    keys.leds_min   = KEY_COUNT;
    keys.leds_max   = KEY_COUNT;
    keys.matrix_map.Set(LAYOUT_ROWS, LAYOUT_COLUMNS, &LAYOUT[0][0]);

    setup.zones.push_back(keys);

    for(const Key& key : KEYS)
    {
        led key_led;

        key_led.name    = key.name;
        key_led.value   = key.position;

        setup.leds.push_back(key_led);
    }
}

void KeyboardController::AddToDeviceList()
{
    api->RegisterVirtualRGBControllerInThread(controller);

    /*-----------------------------------------------------*\
    | Right after loading plugins OpenRGB applies the       |
    | profile chosen for startup. Give the keyboard a       |
    | moment to get on the list, or it would be left out.   |
    \*-----------------------------------------------------*/
    for(int attempt = 0; attempt < 50; attempt++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));

        const std::vector<RGBControllerInterface*> devices = api->GetRGBControllers();

        if(std::find(devices.begin(), devices.end(), controller) != devices.end())
        {
            return;
        }
    }
}

void KeyboardController::RemoveFromDeviceList()
{
    api->UnregisterVirtualRGBController(controller);
}

KeyboardController::~KeyboardController()
{
    if(!controller)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | OpenRGB may hold on to its side of the device for a   |
    | bit longer (when it is closing, for example), so      |
    | don't delete it. Only make sure it never calls us     |
    | again.                                                |
    \*-----------------------------------------------------*/
    setup.object_ptr            = nullptr;
    setup.DeviceUpdateLEDs      = nullptr;
    setup.DeviceUpdateZoneLEDs  = nullptr;
    setup.DeviceUpdateSingleLED = nullptr;
    setup.DeviceUpdateMode      = nullptr;
    setup.DeviceSaveMode        = nullptr;

    api->UpdateVirtualRGBController(controller, &setup);

    stop_reminding = true;
    reminder_thread.join();

    /*-----------------------------------------------------*\
    | Go back to the effect saved in the keyboard           |
    \*-----------------------------------------------------*/
    std::lock_guard<std::mutex> lock(live_colors_mutex);

    if(showing_live_colors)
    {
        keyboard.StopLiveColors();
    }
}

void KeyboardController::RemindKeyboardOfLiveColors()
{
    unsigned int last_connection = keyboard.GetConnectionCount();

    while(!stop_reminding)
    {
        std::this_thread::sleep_for(REMINDER_INTERVAL);

        std::lock_guard<std::mutex> lock(live_colors_mutex);

        if(!showing_live_colors)
        {
            continue;
        }

        keyboard.KeepLiveColors();

        /*-------------------------------------------------*\
        | A keyboard that was unplugged has forgotten the   |
        | colors, so send them again                        |
        \*-------------------------------------------------*/
        const unsigned int connection = keyboard.GetConnectionCount();

        if(connection != last_connection && keyboard.ShowLiveColors(GetColors()))
        {
            last_connection = connection;
        }
    }
}

/*---------------------------------------------------------*\
| What is selected in OpenRGB                               |
\*---------------------------------------------------------*/
mode KeyboardController::GetSelectedMode()
{
    const int   index       = controller->GetActiveMode();
    mode        selected    = setup.modes[index];

    selected.brightness     = controller->GetModeBrightness(index);
    selected.speed          = controller->GetModeSpeed(index);
    selected.direction      = controller->GetModeDirection(index);
    selected.color_mode     = controller->GetModeColorMode(index);

    if(!selected.colors.empty())
    {
        selected.colors[0]  = controller->GetModeColor(index, 0);
    }

    return selected;
}

std::vector<RGBColor> KeyboardController::GetColors()
{
    std::vector<RGBColor> colors(KEY_COUNT);

    for(unsigned int key = 0; key < KEY_COUNT; key++)
    {
        colors[key] = controller->GetColor(key);
    }

    return colors;
}

void KeyboardController::LoadCustomColors(uint8_t slot)
{
    std::vector<RGBColor> colors;

    if(!keyboard.ReadCustomColors(slot, colors))
    {
        return;
    }

    for(unsigned int key = 0; key < KEY_COUNT; key++)
    {
        controller->SetColor(key, colors[key]);
    }

    controller->SignalUpdate(RGBCONTROLLER_UPDATE_REASON_UPDATELEDS);
}

/*---------------------------------------------------------*\
| Reacting to changes made in OpenRGB                       |
\*---------------------------------------------------------*/
void KeyboardController::OnColorsChanged()
{
    std::lock_guard<std::mutex> lock(live_colors_mutex);

    /*-----------------------------------------------------*\
    | Built-in effects ignore the colors of single keys     |
    \*-----------------------------------------------------*/
    if(GetSelectedMode().color_mode != MODE_COLORS_PER_LED)
    {
        return;
    }

    keyboard.ShowLiveColors(GetColors());
    showing_live_colors = true;
}

void KeyboardController::OnColorChanged(int key)
{
    /*-----------------------------------------------------*\
    | The first change has to bring all the other keys      |
    | along                                                 |
    \*-----------------------------------------------------*/
    {
        std::lock_guard<std::mutex> lock(live_colors_mutex);

        if(showing_live_colors)
        {
            keyboard.ShowLiveColor(key, controller->GetColor(key));
            return;
        }
    }

    OnColorsChanged();
}

void KeyboardController::OnModeChanged()
{
    std::lock_guard<std::mutex> lock(live_colors_mutex);

    const mode selected = GetSelectedMode();

    /*-----------------------------------------------------*\
    | In Direct mode there is nothing to do until the       |
    | colors arrive                                         |
    \*-----------------------------------------------------*/
    if(selected.value == MODE_DIRECT)
    {
        return;
    }

    LightingSettings settings;

    settings.effect         = EffectOfMode(selected.value);
    settings.custom_slot    = SlotOfMode(selected.value);
    settings.brightness     = (uint8_t)selected.brightness;
    settings.speed          = (uint8_t)selected.speed;
    settings.direction      = (selected.direction == MODE_DIRECTION_LEFT || selected.direction == MODE_DIRECTION_UP) ? 1 : 0;
    settings.random_color   = selected.color_mode == MODE_COLORS_RANDOM;

    if(!selected.colors.empty())
    {
        settings.color      = selected.colors[0];
    }

    if(settings.effect == EFFECT_SURMOUNT)
    {
        settings.surmount_color = ClosestSurmountColor(settings.color);
    }

    if(!keyboard.WriteSettings(settings))
    {
        api->LogEntry(__FILE__, __LINE__, LL_WARNING, "[GK650K] The keyboard did not accept mode %s", selected.name.c_str());
    }

    if(showing_live_colors)
    {
        keyboard.StopLiveColors();
        showing_live_colors = false;
    }

    if(settings.effect == EFFECT_CUSTOM)
    {
        LoadCustomColors(settings.custom_slot);
    }
}

void KeyboardController::OnSave()
{
    std::lock_guard<std::mutex> lock(live_colors_mutex);

    const mode selected = GetSelectedMode();

    if(EffectOfMode(selected.value) != EFFECT_CUSTOM)
    {
        return;
    }

    if(!keyboard.WriteCustomColors(SlotOfMode(selected.value), GetColors()))
    {
        api->LogEntry(__FILE__, __LINE__, LL_WARNING, "[GK650K] Could not save colors in %s", selected.name.c_str());
    }
}
