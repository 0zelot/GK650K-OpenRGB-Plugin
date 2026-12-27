/*---------------------------------------------------------*\
| SPC Gear GK650K plugin for OpenRGB                        |
|                                                           |
| SPDX-License-Identifier: GPL-2.0-or-later                 |
\*---------------------------------------------------------*/

#include "Plugin.h"

#include <atomic>
#include <thread>

#include <QCoreApplication>

#include "LogManager.h"
#include "ResourceManagerCallback.h"

/*---------------------------------------------------------*\
| OpenRGB gives every plugin a tab. This one has nothing to |
| put there, and an unknown location means "no tab".        |
\*---------------------------------------------------------*/
constexpr unsigned int NO_TAB = 0xFFFFFFFF;

OpenRGBPluginInfo Plugin::GetPluginInfo()
{
    OpenRGBPluginInfo info;

    info.Name               = "SPC Gear GK650K";
    info.Description        = "Adds support for the SPC Gear GK650K keyboard";
    info.Version            = PLUGIN_VERSION;
    info.URL                = "https://github.com/0zelot/GK650K-OpenRGB-Plugin";
    info.Location           = NO_TAB;
    info.Label              = "GK650K";
    info.ProtocolVersion    = 0;

    return info;
}

unsigned int Plugin::GetPluginAPIVersion()
{
    return OPENRGB_PLUGIN_API_VERSION;
}

void Plugin::Load(OpenRGBPluginAPIInterface* plugin_api)
{
    api = plugin_api;

    LookForKeyboard();
}

void Plugin::Unload()
{
    if(keyboard)
    {
        RemoveKeyboardFromDeviceList();
        keyboard.reset();
    }
}

void Plugin::ResourceManagerUpdated(unsigned int update_reason)
{
    /*-----------------------------------------------------*\
    | "Rescan Devices" was clicked. If there was no         |
    | keyboard before, maybe there is one now. This runs    |
    | outside of the UI thread, so pass it over there.      |
    \*-----------------------------------------------------*/
    if(update_reason == RESOURCEMANAGER_UPDATE_REASON_DETECTION_COMPLETE)
    {
        QMetaObject::invokeMethod(this, [this] { LookForKeyboard(); }, Qt::QueuedConnection);
    }
}

void Plugin::LookForKeyboard()
{
    if(keyboard)
    {
        return;
    }

    std::unique_ptr<KeyboardController> found = std::make_unique<KeyboardController>(api);

    if(!found->Create())
    {
        api->LogEntry(__FILE__, __LINE__, LL_INFO, "[GK650K] Keyboard not found");
        return;
    }

    keyboard = std::move(found);
    keyboard->AddToDeviceList();
}

/*---------------------------------------------------------*\
| Changing OpenRGB's device list makes it (and some other   |
| plugins) wait for the UI thread to refresh. Doing that on |
| the UI thread itself could freeze OpenRGB, so do it on    |
| another thread and keep the UI running in the meantime.   |
|                                                           |
| We can't leave before it is done, because OpenRGB removes |
| the plugin from memory right after Unload().              |
\*---------------------------------------------------------*/
void Plugin::RemoveKeyboardFromDeviceList()
{
    std::atomic<bool> done { false };

    std::thread thread([&]
    {
        keyboard->RemoveFromDeviceList();
        done = true;
    });

    while(!done)
    {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    thread.join();
}
