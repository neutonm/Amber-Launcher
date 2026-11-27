events = events or {}
local event_storage = {}

-- Events metatable, imitates MMEXT API calls (event.<whatever>)
setmetatable(events, {
    __index = function(t, key)
        -- When accessing events[key], return the stored value
        return event_storage[key]
    end,
    __newindex = function(t, key, value)
        if type(value) == 'function' then
            local prev = event_storage[key]
            if prev then
                -- Stack the new function with the existing one
                local old_func = prev
                local new_func = function(...)
                    old_func(...)
                    value(...)
                end
                event_storage[key] = new_func
            else
                -- Store the function directly
                event_storage[key] = value
            end
        else
            event_storage[key] = value
        end
    end
})

--- Dump helper function
--- @param o any
function dump(value, level)

    level = level or 0
    local indent      = string.rep('\t', level)
    local indentInner = string.rep('\t', level + 1)

    if type(value) ~= 'table' then
        return tostring(value)
    end

    local out = '{\n'
    for k, v in pairs(value) do
        local key = (type(k) == 'number') and k or ('"' .. k .. '"')
        out = out .. indentInner
                  .. '[' .. key .. '] = '
                  .. dump(v, level + 1)
                  .. ',\n'
    end
    return out .. indent .. '}'
end

--- os.sleep for short delays only
--- @param sec
function sleep(sec)
    AL.Sleep(sec)
end

---Prints to current textview and duplicates to stdout
function AL_print(...)
    local args = {}
    for i = 1, select("#", ...) do
        args[i] = tostring(select(i, ...))
    end
    AL.UICall(UIEVENT.PRINT, table.concat(args, "\t"))
end

print = AL_print

---Parses version: "major.minor.patch" or "major.minor"
---@param v string
function AL_ParseVersion(v)
    local maj, min, pat = v:match("^v?(%d+)%.(%d+)%.?(%d*)$")
    return tonumber(maj) or 0,
           tonumber(min) or 0,
           tonumber(pat) or 0
end

-- Includes
FS = require("Scripts.Launcher._filesystem")

-- Main launcher calls
function OnAppInit()

    print("[Launcher] App Init")
    if _DEBUG then
        AL_print("[Launcher] Running in debug mode")
    end
end

function OnAppScriptsLoaded()
    if not AL_InitLauncherConfig() then return false end
    AL_InitUILanguage()
    AL_DiscoverGames()
    if not AL_SelectCurrentGame() then
        return false
    end

    AL_ApplyCurrentGame()
    if not AL_InitProjectConfig() then return false end
    if not AL_LoadGameScripts(GAME_CURRENT.scriptsPath) then
        return false
    end
    return true
end

local function _GameByModID(gameID)

    if gameID <= MODID.NULL or gameID >= MODID.MAX then return nil end
    for key, id in pairs(MODID) do
        if id == gameID then return GAMEID[key] end
    end
end

function OnGameLoad(gameID)

    local game = _GameByModID(gameID)
    return game ~= nil and AL_LoadGameScripts(game.scriptsPath)
end

function OnGamePrepare(gameID)

    local game = _GameByModID(gameID)
    if not game then return false end
    GAME_CURRENT = game
    AL_ApplyCurrentGame()
    return AL_InitProjectConfig()
end

function OnGameReady()

    if GAME_CURRENT == GAME_NULL then return false end
    if not AL_RefreshUI() then return false end
    local src, how = AL_DetectGame()
    local modFound = AL_DetectMod(GAME_DESTINATION_PATH, true)
    if not AL_SaveCurrentGame() then
        AL_print("[Launcher] Failed to save launcher preferences.")
        return false
    end

    AL_print(("[Game] Active game: %s (%s)"):format(GAME_CURRENT.title, GAME_CURRENT.key))
    if not src or how ~= "local" or
        (GAME_CURRENT.isConfigured and not GAME_CURRENT.isConfigured()) or
        (GAME_CURRENT.requiresMod and not modFound) then
        AL.UICall(UIEVENT.AUTOCONFIG)
        return true
    end
    if not AL_SyncLocalisation() then
        AL_print("[Game] Failed to apply the selected localisation.")
    end
    AL.UICall(UIEVENT.MAIN)
    return true
end

function OnPostAppInit()

    print("[Launcher] Post App Init")
    return OnGameReady()
end

function OnGameReset()

    AL_ResetCurrentGame()
end

function OnAppDestroy()

    print("[Launcher] App Destroy")
end

function OnPostAppDestroy()

    print("[Launcher] Post App Destroy")
end

function OnAppConfigure()

    local configSuccessful = true

    FS.DirectoryEnsure(GAME_DESTINATION_PATH)

    -- Execute all available commands
    local commandTable = AL.GetTableOfCommands()
    table.sort(commandTable, function(a, b)
        return a.priority < b.priority
    end)
    print("[Game] List of commands: ")
    for _, cmd in ipairs(commandTable) do
        print("[Game] * "..cmd.name.." ["..cmd.priority.."]")
    end

    -- Execute all commands
    AL_print("[Game] Configuration start...")
    for _, cmd in ipairs(commandTable) do
        if not AL.CommandCall(cmd.name) then
            configSuccessful = false
            break
        end
    end
    --AL.CommandCall("DetectAndCopyGame")

    return configSuccessful
end

function OnPostAppConfigure(configSuccessful)
    AL_print("[Game] Configuration "..(configSuccessful and "is succesful!" or "failed."))
    if configSuccessful then
        AL_DetectMod(GAME_DESTINATION_PATH, true)
        AL.UICall(UIEVENT.AUTOCONFIG,true)
    end
end

function OnPlay()

    if GAME_CURRENT == GAME_NULL then return end
    local context       = AL_ConfigContext()
    local closeOnLaunch = tonumber(context:Get("launcher", "Settings", "CloseOnLaunch", "0")) or 0
    local command       = context:Get("project", "Settings", "LaunchCommand", "%command%")
    context:Close(false)

    local executable = FS.PathResolveCaseInsensitive(GAME_DESTINATION_PATH, GAME_EXECUTABLE_NAME) or
        FS.PathJoin(GAME_DESTINATION_PATH, GAME_EXECUTABLE_NAME)
    local quoted     = OS_NAME == "Windows" and ('"'..executable..'"') or
        ("'"..executable:gsub("'", "'\"'\"'").."'")

    command = command:gsub("%%command%%", function() return quoted end)
    AL_print("[Game] Starting game in "..GAME_DESTINATION_PATH..": "..command)

    if OS_NAME ~= "Windows" and not FS.IsFileExecutable(executable) then
        os.execute("chmod +x "..quoted.." 2>/dev/null")
    end
    if not AL.LaunchGame(command, GAME_DESTINATION_PATH, closeOnLaunch > 0) then
        AL_print("[Game] Failed to start game.")
    end
end

--- Processed side buttons
--- @param buttonID -Button ID (UISIDEBUTTON enum)
--- @return bool    -Proceed with built in button processing on success
function OnSidebuttonClick(buttonID)

    local retVal = true
    if (buttonID == UISIDEBUTTON.SETTINGS) then
        ModalShowOptions()
        retVal = false
    elseif (buttonID == UISIDEBUTTON.MODS) then
        ModalShowModManager()
        retVal = false
    elseif (buttonID == UISIDEBUTTON.TOOLS) then
        ModalShowTools()
        retVal = false
    elseif (buttonID == UISIDEBUTTON.UPDATE) then
        ModalShowUpdater()
        retVal = false
    end

    print("[Launcher] Sidebutton clicked: "..UISIDEBUTTON_NAMES[buttonID])
    return retVal
end

function OnUpdateStart()

end

function OnUpdateEnd()

end
