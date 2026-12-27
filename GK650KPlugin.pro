# SPC Gear GK650K plugin for OpenRGB

# Also update the version in src/Plugin.json
VERSION     = 1.0.0

TEMPLATE    = lib
TARGET      = GK650KPlugin
QT         += core gui widgets
CONFIG     += plugin c++17 silent release skip_target_version_ext
CONFIG     -= debug_and_release
DEFINES    += PLUGIN_VERSION=\\\"$$VERSION\\\"

INCLUDEPATH +=                      \
    src                             \
    OpenRGB                         \
    OpenRGB/RGBController           \
    OpenRGB/dependencies/json

HEADERS +=                          \
    src/Keyboard.h                  \
    src/KeyboardController.h        \
    src/KeyLayout.h                 \
    src/Plugin.h

SOURCES +=                          \
    src/Keyboard.cpp                \
    src/KeyboardController.cpp      \
    src/KeyLayout.cpp               \
    src/Plugin.cpp

DISTFILES +=                        \
    src/Plugin.json

# Use the same USB library as OpenRGB. Its DLL comes with OpenRGB, so there is
# no need to ship it with the plugin.
win32 {
    INCLUDEPATH += OpenRGB/dependencies/hidapi-hotplug-win/include
    LIBS        += -L$$PWD/OpenRGB/dependencies/hidapi-hotplug-win/x64 -lhidapi-hotplug
    DEFINES     += NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS
}
