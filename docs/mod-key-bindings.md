# Key bindings for MMExtension mods

Declare a `UIWIDGET.KEY` option in the launcher and register the matching
action once in a General script. The shared `Scripts/Modules/ModAPI.lua` handles
saved overrides, keyboard and mouse input, and shortcut labels.

## Game script

For example, a bag mod can use the same action for a shortcut and a button.

```lua
local Mod      = require("ModAPI")
local settings = Mod.Settings("bags")

local function activate(action)
    if Game.CurrentScreen ~= const.Screens.Inventory then return false end
    if action.id == "nextBag" then
        NextBag()  -- The mod's existing function
        return true
    end
    return false
end

local actions = Mod.BindKeys(settings, {
    {id = "nextBag", default = const.Keys.N, hint = "Next bag"},
}, activate)
```

- Use `actions[1].hint` for the button and call `activate(actions[1])` on click.
  The hint can come from `Mod.Localize`. With F5 selected it reads **Next bag (F5)**.
- Each returned action is a copy with a resolved `key` and an optional updated
  `hint`. Extra fields such as icon positions are preserved.
- Missing or invalid overrides use the action's default. Zero disables the
  shortcut and leaves the hint unchanged. Buttons can still invoke the action.
- The callback receives the action and the MMExtension event. Return `true` to
  consume the input. Returning `false` or nothing lets the next matching action
  or mod try it. Actions sharing a key run in declaration order until one succeeds.
- ModAPI skips repeats and handled input, and maps left, right and middle mouse
  presses. Keep screen, text entry and game state checks in your callback.
  Register once at script load to avoid duplicate handlers.

## Launcher manifest

Place the script at `Assets/Scripts/General/Bags.lua` alongside this mod's
`manifest.lua`. Manual installs also need a shared `Scripts/Modules/ModAPI.lua`
that provides `BindKeys`.

```lua
return {
    id       = "bags",
    name     = "Bags",
    games    = {"AMBER"},
    download = false,
    install  = {
        {src = "Assets/Scripts/General/Bags.lua", dst = "Scripts/General/Bags.lua", autoclear = true},
    },
    options  = {
        {id = "nextBag", section = "Controls", title = "Next bag",
         type = UIWIDGET.KEY, default = string.byte("N")},
    },
}
```

- Match the manifest's games to those you support. Keep the mod ID and option
  ID stable. They determine the settings filename and table field.
- Use Windows virtual-key numbers. Uppercase N is 78 in both environments.
  For special keys use the matching numeric code, such as 116 for F5.
  The launcher runs separately from MMExtension and lacks `const.Keys`.
- Avoid the `KEY_` prefix on option IDs. The picker reserves it for game
  bindings and restricts which keys can be captured. Pick defaults that
  avoid existing shortcuts. The widget captures one input at a time.
- Leave the settings file out of the distribution. AmberLauncher writes it
  when applying settings. Only load trusted Lua files. For manual configuration,
  players can create `Scripts/ModSettings/bags_settings.lua` containing
  `return { nextBag = 66 }` to select B.

With the game closed, open the mod's settings, change **Next bag** under
**Controls**, and accept both dialogs. Start the game and check the new key.
Resetting the option should restore N. Test a fresh manual install without
the settings file as well.
