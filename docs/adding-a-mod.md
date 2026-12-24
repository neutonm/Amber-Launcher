# Add a mod to AmberLauncher

Want your mod to appear alongside **Extra Map Icons** and **DaveHern’s HD Texture Pack**? This guide takes a mod you already have and gives it a checkbox in **Mods**.

**Already see the mod in the list?** Select your game, open **Mods**, click the mod’s name and choose **Download** if offered. Tick its box and click **Accept**. Downloading alone leaves it switched off.

## 1. Find out where the files go

Close the game and launcher. Unzip the mod and read its installation instructions. For this example, imagine they say “Put `myicons.ICONS.LOD` in the game’s `Data` folder.” Keep the file handy. AmberLauncher will do the copying for you.

Use the actual filenames and locations from your mod’s instructions. If the mod needs an installer or asks you to edit a file by hand, the copying steps below won’t perform those extra tasks.

## 2. Make a home for the mod

Open the folder containing AmberLauncher. Go into `Data` → `Launcher` → `Mods`. Create a folder called `myicons`, then create an `Assets` folder inside it. Put the unzipped mod file there.

Here's how it should look after the next step.

```text
Data/Launcher/Mods/
└── myicons/
    ├── manifest.lua
    └── Assets/
        └── myicons.ICONS.LOD
```

If the mod already comes with its own AmberLauncher `manifest.lua`, copy its whole folder into `Mods` and skip to step 4. Check that the folder isn’t nested twice. Only use mods you trust, as the launcher runs this file when it reads the list.

## 3. Tell the launcher what to copy

Open Notepad or another plain text editor. Paste the following and save it inside `myicons` as **manifest.lua**. In Notepad, choose **All files** under **Save as type** to avoid adding `.txt`.

```lua
return {
    id = "myicons",
    name = "My Map Icons",
    author = "Your Name",
    version = "1.0.0",
    description = "Adds new icons to the world map.",
    games = {"AMBER"},
    category = {"interface", "qol"},
    impact = "minor",
    download = false,
    install = {
        {src = "Assets/myicons.ICONS.LOD", dst = "Data/myicons.ICONS.LOD", autoclear = true},
    },
}
```

Change the example to match your mod. Keep the quotes, commas and braces in place.

- **id** is a unique short name. Use the same name for the folder. Stick to letters, numbers, underscores and hyphens.
- **name**, **author**, **version** and **description** tell players what they’re choosing.
- **games** controls where the mod appears. Use `"AMBER"` for Amber Island, `"AMBERBETA"` for its beta or `"MM7"` for Might and Magic VII. For both Amber editions, write `games = {"AMBER", "AMBERBETA"},`. Only list games the mod supports.
- **category** lists one or more kinds of change: `"gameplay"` (mechanics, skills, spells, combat rules), `"balance"` (number tweaks to creatures, costs or damage), `"visual"` (textures, sprites, models, animations), `"interface"` (HUD, menus, hotkeys), `"audio"` (music, sounds, voiceovers), `"content"` (new creatures, items, classes, factions or towns), `"maps"` (new scenarios, quests or storylines), `"ai"` (how the computer plays), `"fixes"` (bug fixes and compatibility patches), `"qol"` (quality of life) or `"locale"` (translations).
- **impact** says how much the mod changes the game. `"minor"` only adds things such as NPCs, lore or small extras. `"major"` noticeably changes difficulty or power. `"overhaul"` replaces or rewrites existing content such as the story, towns, classes or core rules. Both fields are optional and appear under the author's name in **Mods**.
- **download = false** tells the launcher you’ve supplied the files.
- **src** says where to find the file inside your mod folder. **dst** says where to put it inside the game folder. Use forward slashes. For more files, repeat the entire `{src = ...},` line once per file and change both paths.
- **autoclear = true** removes the copied file when you switch the mod off.

**Replacing an existing file?** Protect the original before you first enable the mod. Add this line just above `install = {`, using the exact `dst` of each file you’re replacing.

```lua
    exclusive = {"Data/myicons.ICONS.LOD"},
```

The launcher will back up the original and restore it when you switch the mod off. Without this line, automatic cleanup can delete the replacement and leave you without the original. If you already copied files by hand, restore the originals first.

For a preview, put a picture named `preview.jpg` beside `manifest.lua`. You can also add `readme.txt` there for player instructions.

## 4. Try it and check that it comes off cleanly

1. Start AmberLauncher, select the game and open **Mods**.
2. Tick **My Map Icons** and click **Accept**. Start the game and check the world map, or wherever your change should appear.
3. Close the game. Open **Mods**, untick the mod and click **Accept**. Check that the added files are gone and any originals are back.
4. Tick it again and click **Accept** to keep playing. To remove it permanently, leave it unticked after step 3 and delete only your mod’s folder from `Data/Launcher/Mods`.

Switch the mod off and click **Accept** before changing its files or editing its install instructions. Then enable it again to test the changes.

## If something goes wrong

- **Missing from the list?** Check the selected game, the folder layout and the spelling of `manifest.lua`. Look for a hidden `.txt` ending or a missing comma. Reopen **Mods** after fixing it.
- **Unexpected Download button?** Check that `download = false,` is in the file exactly as shown.
- **“Source missing”?** Compare `src` with the file in `Assets`, including its extension.
- **Another mod owns the file?** Switch that mod off and click **Accept** before trying yours.

## Share your mod

Zip the whole `myicons` folder, including `Assets` and `manifest.lua`. Ask players to extract it into `Data/Launcher/Mods` and follow step 4.

For a launcher-hosted download, see [Content downloads](downloads.md#optional-mods). For working examples, see [Extra Map Icons](../Data/Launcher/Mods/extramapicons/manifest.lua) for multiple files and [DaveHern’s HD Texture Pack](../Data/Launcher/Mods/davidtextures/manifest.lua) for optional checkboxes.
