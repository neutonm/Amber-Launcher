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

GAME_OPTIONS = {
    windowmode         = {
        id       = "windowmode",
        section  = "General",
        title    = "Window Mode:",
        default  = 0,
        type     = UIWIDGET.RADIO,
        optTitle = {"Fullscreen", "Windowed"},
        read     = function(context)
            return tonumber(context:Get("project", "Registry", "startinwindow", "0")) == 1 and 1 or 0
        end,
        callback = function(option, context)
            return AL_SetGameRegistryValues({startinwindow = option.value}, context)
        end
    },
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
