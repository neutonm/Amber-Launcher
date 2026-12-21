-- FILE:        GamesOptions.lua
-- DESCRIPTION: Shared game option definitions.

local function _LocaleNames(context, which)

    local names = {}
    for _, locale in ipairs(context.locales) do
        if locale[which.."Available"] then names[#names + 1] = locale.name end
    end
    return names
end

local function _Language(which, title)

    local key = which == "core" and "Core" or "Mod"
    return {
        id       = "language"..which,
        section  = "General",
        title    = title,
        type     = UIWIDGET.POPUP,
        default  = function(context)
            for i, name in ipairs(_LocaleNames(context, which)) do
                if name == "English" then return i - 1 end
            end
            return 0
        end,
        optTitle = function(context)
            return _LocaleNames(context, which)
        end,
        read     = function(context)
            local name = context:Get("project", "Localisation", "Applied"..key,
                context:Get("project", "Localisation", key, "English"))
            for i, available in ipairs(_LocaleNames(context, which)) do
                if available == name then return i - 1 end
            end
            return 0
        end,
        callback = function(option, context)
            return AL_SetLocalisation(context, which, option.optTitle[option.value + 1])
        end
    }
end

local function _GameINI(id, section, title, widgetType, key, fallback, choices, decode, encode)

    return {
        id       = id,
        section  = section,
        title    = title,
        type     = widgetType,
        optTitle = choices,
        default  = decode and decode(fallback) or fallback,
        read     = function(context)
            local value = context:Get("game", "Settings", key, fallback)
            if decode then
                return decode(value)
            end
            return value
        end,
        callback = function(option, context)
            local value = encode and encode(option.value) or option.value
            if widgetType == UIWIDGET.EDIT then
                local number = tonumber(value)
                if not number or not (number >= 0 and number < math.huge) or
                    key == "QuickSavesCount" and number % 1 ~= 0 then return false end
            end
            return context:Set("game", "Settings", key, value)
        end
    }
end

local function _EnabledByDefault(value)

    return tonumber(value) == 0 and 0 or 1
end

-- Alternative mode starts with mouse look off.
local function _MouseLookStartup(value)
    return tonumber(value) == 1 and 0 or 1
end

local FULLSCREEN, BORDERLESS, WINDOWED = 0, 1, 2

-- GrayFace uses 2 for its alternate borderless taskbar workaround.
local function _WindowSettings(mode, current)
    if mode == WINDOWED then return 1, nil end
    if mode == FULLSCREEN then return 0, "0" end
    assert(mode == BORDERLESS, "Invalid window mode")
    return 0, tonumber(current) == 2 and "2" or "1"
end

-- The wizard already has mm7.ini open. Keep its edits on that same handle.
function AL_ApplyDisplaySettings(ini, response)
    local windowed, borderless = _WindowSettings(response.windowmode,
        AL.INIGet(ini, "Settings", "BorderlessFullscreen"))
    if borderless and not AL.INISet(ini, "Settings", "BorderlessFullscreen", borderless) then
        return false
    end
    local registry = {startinwindow = windowed}
    if response.rendermode ~= nil then
        registry["2dacceloff"] = response.rendermode
        registry["Use D3D"] = response.rendermode
    end
    return AL_SetGameRegistryValues(registry)
end

local widths = {640, 800, 1024, 1152, 1280, 1366, 1440, 1600, 1680, 1920, 2048, 2560, 3440, 3840}
local heights = {480, 600, 720, 768, 800, 864, 900, 1024, 1050, 1080, 1200, 1440, 1600, 2160}

local function _Dimension(section, title, key, presets, fallback, allowAuto)
    local labels = allowAuto and {"Auto"} or {}
    local indices = allowAuto and {[-1] = 0} or {}
    for _, pixels in ipairs(presets) do
        indices[pixels] = #labels
        labels[#labels + 1] = tostring(pixels)
    end

    local function current(context)
        local value = tonumber(context:Get("game", "Settings", key, tostring(fallback)))
        if not value or value % 1 ~= 0 or (allowAuto and value < 1 and value ~= -1) then
            return fallback
        end
        return value
    end

    return {
        id       = key:lower(),
        section  = section,
        title    = title,
        type     = UIWIDGET.POPUP,
        default  = indices[fallback],
        optTitle = function(context)
            local value = current(context)
            if indices[value] then return labels end
            -- Keep a custom value selectable without changing the shared preset list.
            local choices = {}
            for i, label in ipairs(labels) do choices[i] = label end
            choices[#choices + 1] = tostring(value)
            return choices
        end,
        read     = function(context)
            return indices[current(context)] or #labels
        end,
        callback = function(option, context)
            local value = allowAuto and option.value == 0 and "-1" or option.optTitle[option.value + 1]
            return context:Set("game", "Settings", key, value)
        end
    }
end

GAME_OPTIONS = {
    windowmode         = {
        id       = "windowmode",
        section  = "General",
        title    = "Window Mode:",
        default  = BORDERLESS,
        type     = UIWIDGET.POPUP,
        optTitle = {"Fullscreen", "Borderless Fullscreen", "Windowed"},
        read     = function(context)
            if tonumber(context:Get("project", "Registry", "startinwindow", "0")) == 1 then
                return WINDOWED
            end
            return tonumber(context:Get("game", "Settings", "BorderlessFullscreen", "1")) == 0
                and FULLSCREEN or BORDERLESS
        end,
        callback = function(option, context)
            local windowed, borderless = _WindowSettings(option.value,
                context:Get("game", "Settings", "BorderlessFullscreen", "1"))
            if borderless and not context:Set("game", "Settings", "BorderlessFullscreen", borderless) then
                return false
            end
            return AL_SetGameRegistryValues({startinwindow = windowed}, context)
        end
    },
    windowwidth        = _Dimension("General", "Window Width (px):", "WindowWidth", widths, -1, true),
    windowheight       = _Dimension("General", "Window Height (px):", "WindowHeight", heights, 480, true),
    rendermode         = {
        id       = "rendermode",
        section  = "General",
        title    = "Rendering Mode:",
        default  = 1,
        type     = UIWIDGET.RADIO,
        optTitle = {"Software", "Hardware"},
        read     = function(context)
            return tonumber(context:Get("project", "Registry", "Use D3D", "1")) == 1 and 1 or 0
        end,
        callback = function(option, context)
            return AL_SetGameRegistryValues({["2dacceloff"] = option.value, ["Use D3D"] = option.value}, context)
        end
    },
    languagecore       = _Language("core", "Language (Core Game):"),
    languagemod        = _Language("mod",  "Language (Mod):"),
    ui                 = _GameINI("ui", "Gameplay", "User Interface:",
        UIWIDGET.RADIO, "UILayout", "0", {"Modern (HD)", "Original"},
        function(value) return value == "UI" and 0 or 1 end,
        function(value) return value == 0 and "UI" or "0" end),
    strafe             = _GameINI("strafe", "Gameplay", "Side Movement Behavior:",
        UIWIDGET.RADIO, "AlwaysStrafe", "1", {"Turn", "Move (strafe)"}, _EnabledByDefault),
    standardstrafe     = _GameINI("standardstrafe", "Gameplay", "Use Side Movement Behavior with Mouse Look:",
        UIWIDGET.CHECKBOX, "StandardStrafe", "0", nil, function(value) return tonumber(value) == 1 and 1 or 0 end),
    mouselook          = _GameINI("mouselook", "Gameplay", "Mouse Look Mode:",
        UIWIDGET.CHECKBOX, "MouseLook", "1", nil, _EnabledByDefault),
    mouselookstart     = _GameINI("mouselookstart", "Gameplay", "Mouse Look on Startup:",
        UIWIDGET.CHECKBOX, "MouseLookUseAltMode", "0", nil, _MouseLookStartup, _MouseLookStartup),
    mouselookcaps      = _GameINI("mouselookcaps", "Gameplay", "Toggle Mouse Look with Caps Lock:",
        UIWIDGET.CHECKBOX, "CapsLockToggleMouseLook", "1", nil, _EnabledByDefault),
    quicksave          = _GameINI("quicksave", "Controls", "Quick Save:",
        UIWIDGET.KEY, "QuickSavesKey", "116", nil, tonumber),
    quickload          = _GameINI("quickload", "Controls", "Quick Load:",
        UIWIDGET.KEY, "QuickLoadKey", "119", nil, tonumber),
    rendermaxwidth     = _Dimension("Tweaks", "Max Render Width (px):", "RenderMaxWidth", widths, 1920),
    rendermaxheight    = _Dimension("Tweaks", "Max Render Height (px):", "RenderMaxHeight", heights, 1080),
    tviewdist          = _GameINI("tviewdist", "Tweaks", "View Distance:",
        UIWIDGET.EDIT, "ViewDistanceD3D", "16000"),
    treehints          = _GameINI("treehints", "Tweaks", "Decoration Hints:",
        UIWIDGET.POPUP, "TreeHints", "2", {"Off", "On", "Always"},
        function(value)
            local mode = tonumber(value)
            if mode == 0 or mode == 1 then return mode end
            return 2
        end),
    mouselookkey       = _GameINI("mouselookkey", "Controls", "Toggle Mouse Look:",
        UIWIDGET.KEY, "MouseLookChangeKey", "4", nil, tonumber),
    doublespeedkey     = _GameINI("doublespeedkey", "Controls", "Double Speed:",
        UIWIDGET.KEY, "DoubleSpeedKey", "113", nil, tonumber),
    autorunkey         = _GameINI("autorunkey", "Controls", "Autorun:",
        UIWIDGET.KEY, "AutorunKey", "114", nil, tonumber),
    inventorykey       = _GameINI("inventorykey", "Controls", "Open Inventory:",
        UIWIDGET.KEY, "InventoryKey", "73", nil, tonumber),
    characterscreenkey = _GameINI("characterscreenkey", "Controls", "Toggle Character Screen:",
        UIWIDGET.KEY, "ToggleCharacterScreenKey", "192", nil, tonumber),
    mousewheelfly      = _GameINI("mousewheelfly", "Gameplay", "Fly with Mouse Wheel:",
        UIWIDGET.CHECKBOX, "MouseWheelFly", "1", nil, _EnabledByDefault),
    quicksavescount    = _GameINI("quicksavescount", "Gameplay", "Quick Saves to Keep:",
        UIWIDGET.EDIT, "QuickSavesCount", "3"),
    nodeathmovie       = _GameINI("nodeathmovie", "Gameplay", "Skip Death Movie:",
        UIWIDGET.CHECKBOX, "NoDeathMovie", "0", nil, _EnabledByDefault),
    nointro            = _GameINI("nointro", "Gameplay", "Skip Startup Intro:",
        UIWIDGET.CHECKBOX, "NoIntro", "0", nil, _EnabledByDefault),
    blockedshots       = _GameINI("blockedshots", "Gameplay", "Fix Blocked Monster Shots:",
        UIWIDGET.CHECKBOX, "FixMonstersBlockingShots", "0", nil, _EnabledByDefault),
    unconsciousinfo    = _GameINI("unconsciousinfo", "Gameplay", "Item Info While Unconscious:",
        UIWIDGET.CHECKBOX, "DeadPlayerShowItemInfo", "0", nil, _EnabledByDefault),
    rightclickexit     = _GameINI("rightclickexit", "Gameplay", "Close Dialogs with Right Click:",
        UIWIDGET.CHECKBOX, "ExitDialogsWithRightButton", "0", nil, _EnabledByDefault),
    turnspeed          = _GameINI("turnspeed", "Tweaks", "Normal Turn Speed:",
        UIWIDGET.EDIT, "TurnSpeedNormal", "100"),
    fastturnspeed      = _GameINI("fastturnspeed", "Tweaks", "Double-Speed Turn Speed:",
        UIWIDGET.EDIT, "TurnSpeedDouble", "120"),
    partyturnspeed     = _GameINI("partyturnspeed", "Tweaks", "Party Turn Speed Multiplier:",
        UIWIDGET.EDIT, "TurnBasedPartySpeed", "1"),
    monsterturnspeed   = _GameINI("monsterturnspeed", "Tweaks", "Monster Turn Speed Multiplier:",
        UIWIDGET.EDIT, "TurnBasedSpeed", "1")
}

local function _ReadLAA(context)

    return _EnabledByDefault(context:Get("project", "Settings", "LargeAddressAware", "1"))
end

local function _ApplyLAA(value)

    local path = FS.PathResolveCaseInsensitive(GAME_DESTINATION_PATH, GAME_EXECUTABLE_NAME)
    if not path then return true end
    local backup = FS.PathJoin(GAME_DESTINATION_PATH, "mm7.bak.exe")
    if not AL.SetLargeAddressAware or not AL.SetLargeAddressAware(path, backup, value == 1) then
        AL_print("[Game] Failed to set Large Address Aware: "..path)
        return false
    end
    return true
end

local function _SupportsLAA(gameID)

    return gameID == MODID.MM7 or gameID == MODID.AMBER or gameID == MODID.AMBERBETA
end

local function _SyncLAA()

    if not _SupportsLAA(GAME_MOD_ID) then return end
    local context = AL_ConfigContext()
    local value = _ReadLAA(context)
    context:Close(false)
    return _ApplyLAA(value)
end

GAME_OPTIONS.laa = {
    id       = "laa",
    section  = "General",
    title    = "Large Address Aware (4 GB):",
    type     = UIWIDGET.CHECKBOX,
    default  = 1,
    read     = _ReadLAA,
    callback = function(option, context)
        return _ApplyLAA(option.value) and context:Set("project", "Settings", "LargeAddressAware", option.value)
    end
}

function events.GameActivated(gameID)
    if _SupportsLAA(gameID) then AL.CommandAdd("LargeAddressAware", _SyncLAA, -30) end
end

function events.GameDeactivated(gameID)
    if _SupportsLAA(gameID) then AL.CommandRemove("LargeAddressAware") end
end

function events.AfterUpdate()
    _SyncLAA()
end

function events.PlayGame()
    _SyncLAA()
end

-- These bindings are shared by all games using MM7's registry key.
-- Registry name, Modern key, Classical key, label.
local bindings = {
    {"KEY_FORWARD",        87,  38, "Move Forward:"},
    {"KEY_BACKWARD",       83,  40, "Move Backward:"},
    {"KEY_LEFT",           65,  37, "Turn or Move Left:"},
    {"KEY_RIGHT",          68,  39, "Turn or Move Right:"},
    {"KEY_JUMP",           32,  88, "Jump:"},
    {"KEY_ALWAYSRUN",      85,  85, "Toggle Always Run:"},
    {"KEY_LOOKUP",         34,  34, "Look Up:"},
    {"KEY_LOOKDOWN",       46,  46, "Look Down:"},
    {"KEY_CENTERVIEWPT",   35,  35, "Center View:"},
    {"KEY_FLYUP",          33,  33, "Fly Up:"},
    {"KEY_FLYDOWN",        45,  45, "Fly Down:"},
    {"KEY_LAND",           36,  36, "Land:"},
    {"KEY_ATTACK",         70,  65, "Attack:"},
    {"KEY_EVENTTRIGGER",   69,  32, "Interact:"},
    {"KEY_CAST",           66,  67, "Cast Spell:"},
    {"KEY_CASTREADY",      67,  83, "Cast Quick Spell:"},
    {"KEY_COMBAT",         81,  13, "Toggle Turn-Based Combat:"},
    {"KEY_PASS",           86,  66, "Pass Turn:"},
    {"KEY_CHARCYCLE",       9,   9, "Next Character:"},
    {"KEY_YELL",           89,  89, "Yell:"},
    {"KEY_REST",           82,  82, "Rest:"},
    {"KEY_QUEST",          74,  81, "Quest Log:"},
    {"KEY_AUTONOTES",      78,  78, "Autonotes:"},
    {"KEY_MAPBOOK",        77,  77, "Map:"},
    {"KEY_TIMECAL",        84,  84, "Calendar:"},
    {"KEY_QUICKREF",       90,  90, "Quick Reference:"},
    {"KEY_ZOOMIN",        107, 107, "Zoom In:"},
    {"KEY_ZOOMOUT",       109, 109, "Zoom Out:"},
}

local function _Classical(context)
    return context:Get("launcher", "Settings", "KeyboardLayout", "Modern") == "Classical"
end

function AL_ApplyKeyboardLayout(ini, choice, strafe)
    if (choice ~= 0 and choice ~= 1) or (strafe ~= 0 and strafe ~= 1) then return false end
    local classical = choice == 1
    -- Mouse look otherwise forces strafing even when the player selects Turn.
    if not AL.INISet(ini, "Settings", "AlwaysStrafe", tostring(1 - strafe)) or
       not AL.INISet(ini, "Settings", "StandardStrafe", strafe == 1 and "1" or "0") or
       not AL.INISet(ini, "Settings", "MouseLook", "1") or
       not AL.INISet(ini, "Settings", "MouseLookUseAltMode", classical and "1" or "0") then return false end

    local current = AL.GetGameBindings()
    for _, binding in ipairs(bindings) do
        local id, key = binding[1], binding[2 + choice]
        if current[id] ~= key and not AL.SetGameBinding(id, key) then
            AL_print("[Game] Cannot apply keyboard binding "..id)
            return false
        end
    end
    local context = AL_ConfigContext()
    local saved = context:Set("launcher", "Settings", "KeyboardLayout", classical and "Classical" or "Modern")
    return context:Close(saved) and saved
end

local function _LayoutDefault(context)
    return _Classical(context) and 0 or 1
end

GAME_OPTIONS.strafe.default = _LayoutDefault
GAME_OPTIONS.mouselookstart.default = _LayoutDefault

function AL_RegisterGameBindings()
    AL_RegisterOptionLine("gameKeysLine", "Controls")
    for _, binding in ipairs(bindings) do
        local id, modern, classical, title = table.unpack(binding)
        local function default(context)
            return _Classical(context) and classical or modern
        end
        AL_RegisterOption({
            id = id, section = "Controls", title = title,
            type = UIWIDGET.KEY, default = default,
            read = function(context)
                context.bindings = context.bindings or AL.GetGameBindings()
                return context.bindings[id] or default(context)
            end,
            callback = function(option)
                return AL.SetGameBinding(id, option.value)
            end
        })
    end
end

function AL_UnregisterGameBindings()
    AL_UnregisterOption("gameKeysLine")
    for _, binding in ipairs(bindings) do
        AL_UnregisterOption(binding[1])
    end
end
