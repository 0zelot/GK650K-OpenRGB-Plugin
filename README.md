# SPC Gear GK650K plugin for OpenRGB

Control the lighting of the **SPC Gear GK650K** keyboard from [OpenRGB](https://openrgb.org), together with the rest of your RGB gear. You don't need the SPC Gear software.

## What works

- A separate color for every key, including effects from other OpenRGB plugins
- All 18 effects built into the keyboard, with color, speed, direction and brightness
- 10 custom layouts saved in the keyboard's memory

The LED strips on the sides are not supported. They keep playing their own rainbow.

## Requirements

- Windows, 64-bit
- OpenRGB 1.1 (plugin API version 5). OpenRGB 0.9 is too old.
- An SPC Gear GK650K with USB ID `3299:4E93`

You can find the USB ID in Device Manager: open the keyboard's *Properties*, go to *Details* and choose *Hardware Ids*. Look for `VID_3299&PID_4E93`.

## Installation

1. Download `GK650KPlugin.dll` from [Releases](https://github.com/0zelot/GK650K-OpenRGB-Plugin/releases).
2. Close the SPC Gear software if it is running.
3. In OpenRGB, go to **Settings > Plugins**, click **Install Plugin** and pick the downloaded file.

The keyboard will show up on the **Devices** tab.

## Which mode to use

| Mode | Color for each key | Stays after unplugging |
| --- | --- | --- |
| **Direct** | yes | no, only while OpenRGB is running |
| **Custom 1-10** | yes | yes, after you click *Save To Device* |
| **Static** and other effects | no | yes, saved automatically |

If you just want one color all the time, use **Static**. The keyboard will remember it even without OpenRGB.

Effects made by other OpenRGB plugins use **Direct** mode.

## Troubleshooting

**The keyboard is not on the list.** Plug it in and click **Rescan Devices**. If that doesn't help, check that its USB ID is the one listed above.

**Programs that connect to the OpenRGB SDK server don't see the keyboard.** By default the server doesn't share devices added by plugins. Close OpenRGB, open `%APPDATA%\OpenRGB\OpenRGB.json` and set `all_controllers` to `true` in the `Server` section.

## Building

You need Visual Studio 2022 with C++ tools and Qt 6.8.3 (MSVC 2022 64-bit), the version OpenRGB 1.1 is built with.

Get the code together with the OpenRGB submodule:

```
git clone --recurse-submodules https://github.com/0zelot/GK650K-OpenRGB-Plugin.git
```

The `OpenRGB` folder is a [Git submodule](https://git-scm.com/book/en/v2/Git-Tools-Submodules): a link to the official OpenRGB source code, fixed at version 1.1. The plugin needs some of its files to build. This repository only stores the link, not a copy of the code.

If the folder is empty, because you cloned without `--recurse-submodules`, run this inside the repository:

```
git submodule update --init
```

Then, in the *x64 Native Tools Command Prompt for VS 2022*, with Qt's `bin` folder in `PATH`:

```
cd GK650K-OpenRGB-Plugin
mkdir build
cd build
qmake ..\GK650KPlugin.pro
nmake
```

This creates `build\GK650KPlugin.dll`.

### Where things are

| File | What it does |
| --- | --- |
| `src/Keyboard.cpp` | Talks to the keyboard over USB. The protocol is described at the top. |
| `src/KeyboardController.cpp` | Connects the keyboard with OpenRGB: modes, colors, saving |
| `src/KeyLayout.cpp` | Names and positions of the keys |
| `src/Plugin.cpp` | Loading and unloading the plugin |

## Credits

- Le Philousophe, for the EVision V2 driver in OpenRGB. The GK650K speaks the same protocol.
- [KRtekTM](https://github.com/KRtekTM/OpenRGB-SPC-Gear-GK650K), for figuring out how it applies to the GK650K
- [OpenRGB](https://openrgb.org) and everyone behind it

This is an unofficial project, not affiliated with SPC Gear or OpenRGB.

## License

[GNU GPL v2](LICENSE) or later, same as OpenRGB.
