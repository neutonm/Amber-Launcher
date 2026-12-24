-- FILE:        ModalOptions.lua
-- DESCRIPTION: Shared Settings registry and INI lifetime.

local _Options      = {}
local _OptionsByID  = {}
local _Generation   = 0
local _NextLineID   = 0

-- Readers run when the modal opens.
function AL_RegisterOption(option)

    assert(type(option) == "table", "Option definition must be a table")
    for _, field in ipairs(option.type == UIWIDGET.LINE and {"id", "section"} or {"id", "section", "title"}) do
        assert(type(option[field]) == "string" and option[field] ~= "",
            "Option field '"..field.."' must be a non-empty string")
    end
    assert(option.id ~= "status", "Option ID 'status' is reserved by the GUI")
    assert(type(option.type) == "number" and option.type > UIWIDGET.NULL and
        option.type < UIWIDGET.MAX and option.type % 1 == 0, "Invalid option widget type")
    assert(option.type == UIWIDGET.LINE or type(option.read) == "function", "Option read must be a function")
    assert(option.type == UIWIDGET.LINE or type(option.callback) == "function", "Option callback must be a function")
    assert(option.optTitle == nil or type(option.optTitle) == "table" or
        type(option.optTitle) == "function", "Option optTitle must be a table or function")

    local entry = {}
    for key, value in pairs(option) do
        entry[key] = value
    end
    if type(option.optTitle) == "table" then
        entry.optTitle = {}
        for i, title in ipairs(option.optTitle) do
            entry.optTitle[i] = title
        end
    end

    local previous = _OptionsByID[entry.id]
    if previous then
        for i, existing in ipairs(_Options) do
            if existing == previous then
                _Options[i] = entry
                break
            end
        end
    else
        _Options[#_Options + 1] = entry
    end
    _OptionsByID[entry.id] = entry
    return entry.id
end

function AL_RegisterOptionLine(id, section, tab)

    local previous = _Options[#_Options]
    if id == nil then
        repeat
            _NextLineID = _NextLineID + 1
            id = "_line_".._NextLineID
        until not _OptionsByID[id]
    end
    section = section or (previous and previous.section) or "General"
    return AL_RegisterOption({id = id, section = section, tab = tab, type = UIWIDGET.LINE})
end

function AL_UnregisterOption(id)

    local entry = _OptionsByID[id]
    if not entry then
        return false
    end
    for i, existing in ipairs(_Options) do
        if existing == entry then
            table.remove(_Options, i)
            break
        end
    end
    _OptionsByID[id] = nil
    return true
end

function ModalShowOptions()

    if GAME_CURRENT == GAME_NULL then return false end

    local game       = GAME_CURRENT
    local generation = _Generation
    local context    = AL_ConfigContext()
    local ok, data, displayed = pcall(AL_BuildOptions, _Options, context)
    context:Close(false)
    if not ok then
        AL_print("[Launcher] failed to read settings: "..tostring(data))
        return false
    end

    local response = AL.UICall(UIEVENT.MODAL_OPTIONS, data)
    if not response or response.status ~= true or GAME_CURRENT ~= game or generation ~= _Generation then
        return false
    end

    -- Reopen after the modal, so unrelated edits made while it was open survive.
    local success = true
    local applied, err = pcall(function()
        local values = AL_ReadOptionValues(displayed, response.values)
        for _, shown in ipairs(displayed) do
            local option = shown.definition
            local widget = shown.widget
            local value  = values[option.id]
            if _OptionsByID[option.id] == option and
                value ~= nil and tostring(value) ~= tostring(widget.default) then
                widget.value    = value
                widget.optTitle = shown.choices
                if option.callback(widget, context) == false then
                    success = false
                end
            end
        end
    end)
    local saved = context:Close(applied)
    if not applied then
        AL_print("[Launcher] failed to apply settings: "..tostring(err))
    end
    if not applied or not saved then return false end
    AL_InitUILanguage()
    if not AL_RefreshUI() or not AL_SyncModLanguages() or not success then return false end
    return not context.switchGame or AL.SwitchGame(context.switchGame)
end

function events.GameDeactivated()

    _Generation = _Generation + 1
end

function events.InitLauncher()

    AL_RegisterOption({
        id       = "uilanguage",
        section  = "Launcher",
        title    = "Launcher Language:",
        default  = function()
            for i, language in ipairs(AL_GetUILanguages()) do
                if language.code == "en_US" then return i - 1 end
            end
            return 0
        end,
        type     = UIWIDGET.POPUP,
        optTitle = function()
            local names = {}
            for _, language in ipairs(AL_GetUILanguages()) do names[#names + 1] = language.name end
            return names
        end,
        read     = function()
            for i, language in ipairs(AL_GetUILanguages()) do
                if language.code == AL_UILanguage() then return i - 1 end
            end
            return 0
        end,
        callback = function(option, context)
            return context:Set("launcher", "Settings", "UILanguage", AL_GetUILanguages()[option.value + 1].code)
        end
    })
    AL_RegisterOption({
        id       = "game",
        section  = "Launcher",
        title    = "Game:",
        default  = 0,
        type     = UIWIDGET.POPUP,
        optTitle = function()
            local names = {}
            for _, game in ipairs(AL_GetSelectableGames()) do names[#names + 1] = AL_GameChoiceTitle(game) end
            return names
        end,
        read     = function()
            for i, game in ipairs(AL_GetSelectableGames()) do
                if game == GAME_CURRENT then return i - 1 end
            end
            return 0
        end,
        callback = function(option, context)
            context.switchGame = MODID[AL_GetSelectableGames()[option.value + 1].key]
        end
    })
    AL_RegisterOption({
        id       = "cmdargs",
        section  = "Launcher",
        title    = "Launch Command:",
        default  = AL_DefaultLaunchCommand,
        type     = UIWIDGET.EDIT,
        read     = function(context)
            return context:Get("project", "Settings", "LaunchCommand", AL.GetLaunchCommand())
        end,
        callback = function(option, context)
            local command = option.value:match("^%s*$") and AL_DefaultLaunchCommand() or option.value
            AL.SetLaunchCommand(command)
            return context:Set("project", "Settings", "LaunchCommand", command)
        end
    })
    AL_RegisterOptionLine("launcherSep1")
    AL_RegisterOption({
        id       = "closeonlaunch",
        section  = "Launcher",
        title    = "Close App On Game Launch:",
        default  = 0,
        type     = UIWIDGET.CHECKBOX,
        read     = function(context)
            return tonumber(context:Get("launcher", "Settings", "CloseOnLaunch", "0")) == 1 and 1 or 0
        end,
        callback = function(option, context)
            context:Set("launcher", "Settings", "CloseOnLaunch", option.value)
        end
    })
    AL_RegisterOption({
        id       = "checkupdates",
        section  = "Launcher",
        title    = "Check for Updates on Startup:",
        default  = 1,
        type     = UIWIDGET.CHECKBOX,
        read     = function(context)
            return tonumber(context:Get("launcher", "Settings", "CheckForUpdatesOnStartup", "1")) == 1 and 1 or 0
        end,
        callback = function(option, context)
            if not context:Set("launcher", "Settings", "CheckForUpdatesOnStartup", option.value) then return false end
            LAUNCHER_CHECK_UPDATES = option.value == 1
            return true
        end
    })
    for _, entry in ipairs({
        {"showupdateicon", "ShowUpdateIcon", "LAUNCHER_SHOW_UPDATE_ICON"},
        {"showmodupdateicon", "ShowModUpdateIcon", "LAUNCHER_SHOW_MOD_UPDATE_ICON"}
    }) do
        local id, key, global = table.unpack(entry)
        AL_RegisterOption({
            id       = id,
            section  = "Launcher",
            title    = AL_Text("launcher", id..".title"),
            default  = 1,
            type     = UIWIDGET.CHECKBOX,
            read     = function(context)
                return tonumber(context:Get("launcher", "Settings", key, "1")) == 1 and 1 or 0
            end,
            callback = function(option, context)
                if not context:Set("launcher", "Settings", key, option.value) then return false end
                _G[global] = option.value == 1
                return true
            end
        })
    end
    AL_RegisterOption({
        id       = "showstatusbar",
        section  = "Launcher",
        title    = "Show Status Bar:",
        default  = 1,
        type     = UIWIDGET.CHECKBOX,
        read     = function(context)
            return tonumber(context:Get("launcher", "Settings", "ShowStatusBar", "1")) == 1 and 1 or 0
        end,
        callback = function(option, context)
            if not context:Set("launcher", "Settings", "ShowStatusBar", option.value) then return false end
            LAUNCHER_SHOW_STATUSBAR = option.value == 1
            local response = AL.UICall(UIEVENT.STATUSBAR, LAUNCHER_SHOW_STATUSBAR)
            return response and response.status == true
        end
    })
end
