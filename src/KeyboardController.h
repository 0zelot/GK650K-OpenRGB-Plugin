#pragma once

#include <atomic>
#include <mutex>
#include <thread>

#include "Keyboard.h"
#include "OpenRGBPluginInterface.h"

/*---------------------------------------------------------*\
| Makes the keyboard appear in OpenRGB as a regular device  |
| and passes on what the user does with it                  |
\*---------------------------------------------------------*/
class KeyboardController
{
public:
    KeyboardController(OpenRGBPluginAPIInterface* api);
    ~KeyboardController();

    /*-----------------------------------------------------*\
    | Returns false if there is no keyboard to control      |
    \*-----------------------------------------------------*/
    bool    Create();

    /*-----------------------------------------------------*\
    | Adds the keyboard to OpenRGB's device list            |
    \*-----------------------------------------------------*/
    void    AddToDeviceList();

    /*-----------------------------------------------------*\
    | Removes it again. Don't call this from the UI thread, |
    | because it waits for the UI to refresh the list.      |
    \*-----------------------------------------------------*/
    void    RemoveFromDeviceList();

private:
    OpenRGBPluginAPIInterface*  api;
    RGBControllerInterface*     controller          = nullptr;
    RGBController_Setup         setup               = {};
    Keyboard                    keyboard;

    /*-----------------------------------------------------*\
    | Guards showing_live_colors together with whatever is  |
    | being sent, so that a late reminder can't bring live  |
    | colors back right after they were turned off          |
    \*-----------------------------------------------------*/
    std::mutex                  live_colors_mutex;
    bool                        showing_live_colors = false;

    std::atomic<bool>           stop_reminding      { false };
    std::thread                 reminder_thread;

    void                        DescribeKeyboard();
    void                        AddModes(const LightingSettings& current);
    void                        AddKeys();
    void                        RemindKeyboardOfLiveColors();

    mode                        GetSelectedMode();
    std::vector<RGBColor>       GetColors();
    void                        LoadCustomColors(uint8_t slot);

    void                        OnColorsChanged();
    void                        OnColorChanged(int key);
    void                        OnModeChanged();
    void                        OnSave();
};
