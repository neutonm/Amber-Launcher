# Amber Launcher

Amber Launcher is a game launcher designed specifically for **[Might & Magic 7: Amber Island](https://github.com/neutonm/might-and-magic-amber-island-mod)** - a custom, expansion-like mod for *[Might & Magic 7: For Blood and Honor](https://www.gog.com/en/game/might_and_magic_7_for_blood_and_honor)* (1999) by New World Computing / 3DO.

![Amber Launcher Screenshot - Main Window](docs/Assets/5.jpg)

## Features

Amber Launcher offers:

- **Auto Configuration** - Copies the base game, adjusts settings, and applies tweaks to support the mod.
- **GrayFace Patch Integration** - Configure GrayFace patch features and choose the Modern (WASD) or Classical (arrow keys) keyboard layout.
- **Mod Support** - Includes a custom mod manager for feature expansion.
- **Localization Support** - Simplifies switching and managing localizations. Supports official localisations (en/de/fr/pl) and unofficial (cz/ua/hu).
- **Updates** - Keeps both the game and the launcher up to date without requiring manual downloads or patches.
- **Game Selection** - While the launcher is specifically tailored to the Amber Island mod, it also allows players to configure it for other games within the Might and Magic universe.
- **Cross-Platform** - Supports Windows (x86) and Linux (x86 and ARM) platforms.

---

## Game Requirement

To use Amber Launcher, you must own an original copy of **English** version of *Might & Magic 7: For Blood and Honor* (1999).  
The best way to get a working copy is through **[GOG.com](https://www.gog.com/en/game/might_and_magic_7_for_blood_and_honor)**.

Amber Launcher comes preconfigured with the **Might & Magic 7: Amber Island** mod (latest stable version).  
You don't need to download the mod separately - the launcher will automatically install and configure it for you during setup.

---

## Supported Games

While the launcher is specifically tailored to the Amber Island mod, it also allows players to configure it for other games within the Might and Magic universe. Currently, it supports the following games:

- **Amber Island** - official stable release of **[Amber Island](https://github.com/neutonm/might-and-magic-amber-island-mod)**.
- **Amber Island (Beta)** - An unstable release featuring the latest updates from the Amber Island project, which aims to deliver a full-fledged expansion for Might and Magic.
- **Might and Magic 7** - The vanilla game with the GrayFace patch, QoL improvements, and the option to install and configure small mods.

Other candidates for future releases include MM6, MM8, OpenEnroth, OpenYAMM, MAW, and MMerge.

### Game selection

Run `AmberLauncher.exe -game amber-beta` to select a game at startup (`amber`, `amber-beta`, or `mm7`).
This overrides the saved selection; invalid or missing game IDs use the normal selection.
Desktop shortcuts created during autoconfiguration include the selected game ID.

## Build Instructions

Amber Launcher is written in **C** (C89 standard), uses **[Lua](https://www.lua.org/)** as an embedded scripting language, and **[NappGUI](https://nappgui.com/)** for the user interface.

Install [Git](https://git-scm.com/) and [CMake](https://cmake.org/) (3.24 or newer recommended). Run the commands below from the repository root. The first build needs internet access to download Lua and NappGUI.

Both examples use `-DAL_AUTOVERSION=OFF` to keep the build from updating `include/version.h`.

### Windows

Install [Visual Studio 2022](https://visualstudio.microsoft.com/vs/community/) with the **Desktop development with C++** workload. With MSVC, CMake automatically downloads and builds both dependencies.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DAL_AUTOVERSION=OFF
cmake --build build --config Release
```

### Linux

On Debian or Ubuntu, install the build tools and development libraries.

```bash
sudo apt update
sudo apt install git build-essential cmake ninja-build pkg-config \
    libgtk-3-dev libcurl4-openssl-dev
```

Ninja selects the build type during configuration. The bundled options tell CMake to download and build Lua and NappGUI. Omit either option to use an installed copy of that dependency.

```bash
cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DAL_USE_BUNDLED_LUA=ON \
    -DAL_USE_BUNDLED_NAPPGUI=ON \
    -DAL_AUTOVERSION=OFF
cmake --build build --parallel
```

You need Wine to run the game. You can adjust the launch arguments in the launcher's Options window.

## License

MIT
 - feel free to use, modify, and contribute!
