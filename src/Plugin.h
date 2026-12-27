#pragma once

#include <memory>

#include <QObject>

#include "KeyboardController.h"
#include "OpenRGBPluginInterface.h"

/*---------------------------------------------------------*\
| What OpenRGB sees when it loads the plugin                |
\*---------------------------------------------------------*/
class Plugin : public QObject, public OpenRGBPluginInterface
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID OpenRGBPluginInterface_IID FILE "Plugin.json")
    Q_INTERFACES(OpenRGBPluginInterface)

public:
    OpenRGBPluginInfo   GetPluginInfo() override;
    unsigned int        GetPluginAPIVersion() override;

    void                Load(OpenRGBPluginAPIInterface* plugin_api) override;
    void                Unload() override;

    void                ResourceManagerUpdated(unsigned int update_reason) override;

    /*-----------------------------------------------------*\
    | Not needed: the plugin has no window of its own, and  |
    | OpenRGB takes care of profiles for us                 |
    \*-----------------------------------------------------*/
    QWidget*            GetWidget() override                                                { return nullptr; }
    QMenu*              GetTrayMenu() override                                              { return nullptr; }
    void                OnProfileAboutToLoad() override                                     {}
    void                OnProfileLoad(nlohmann::json) override                              {}
    nlohmann::json      OnProfileSave() override                                            { return {}; }
    unsigned char*      OnSDKCommand(unsigned int, unsigned char*, unsigned int*) override  { return nullptr; }
    void                ProfileManagerUpdated(unsigned int) override                        {}
    void                SettingsManagerUpdated(unsigned int) override                       {}

private:
    OpenRGBPluginAPIInterface*          api = nullptr;
    std::unique_ptr<KeyboardController> keyboard;

    void                LookForKeyboard();
    void                RemoveKeyboardFromDeviceList();
};
