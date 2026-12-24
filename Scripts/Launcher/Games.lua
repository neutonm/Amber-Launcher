-- FILE:        Games.lua
-- DESCRIPTION: Games & global mod management
------------------------------------------------------------------------

local launcherScriptsRoot = FS.PathJoin("Scripts", "Launcher")
local loadedGameScripts   = {}
local lastSelectedGame
local configurationGame

local function _RegisterGame(def)

    local idx = #GAMEID + 1

    GAMEID[idx]     = def
    GAMEID[def.key] = def
    def.id          = idx
    def.name        = MODID_NAMES[MODID[def.key]]

    return idx
end

local function _ValidateGameDef(def, sourcePath)

    if type(def) ~= "table" then
        return false, "return value is not a table"
    end

    local requiredStrings = {
        "key",
        "baseGame",
        "title",
        "exeName",
        "iniName"
    }

    for _, k in ipairs(requiredStrings) do
        if type(def[k]) ~= "string" or def[k] == "" then
            return false, ("field '%s' must be a non-empty string"):format(k)
        end
    end

    local modID = MODID[def.key]
    if not modID or modID <= MODID.NULL or modID >= MODID.MAX or not MODID_NAMES[modID] then
        return false, "key must identify a supported game"
    end

    if type(def.folderNames) ~= "function" then
        return false, "folderNames must be a function"
    end

    if type(def.basePaths) ~= "function" then
        return false, "basePaths must be a function"
    end

    -- test functions
    local ok1, folders = pcall(def.folderNames)
    if not ok1 or type(folders) ~= "table" then
        return false, "folderNames() must return a table"
    end

    local ok2, bases = pcall(def.basePaths)
    if not ok2 or type(bases) ~= "table" then
        return false, "basePaths() must return a table"
    end

    return true
end

local function _LoadGameDef(filePath)

    local chunk, err = loadfile(filePath)
    if not chunk then
        return nil, "loadfile failed: " .. tostring(err)
    end

    if setfenv then
        local env = setmetatable({}, { __index = _G })
        setfenv(chunk, env)
    end

    local ok, result = pcall(chunk)
    if not ok then
        return nil, "runtime error: " .. tostring(result)
    end

    return result
end

-- PUBLIC
function AL_GetSelectableGames()

    local games = {}
    for _, key in ipairs({"AMBER", "AMBERBETA", "MM7"}) do
        if GAMEID[key] then games[#games + 1] = GAMEID[key] end
    end
    return games
end

function OnAutoConfigGame(index)

    local game = AL_GetSelectableGames()[index]
    if not game or game == GAME_CURRENT then return false end
    AL_BeginGameConfiguration()
    if not AL.SwitchGame(MODID[game.key]) then return false end
    AL.UICall(UIEVENT.AUTOCONFIG)
    return true
end

-- Compatibility lists use game keys, e.g. {"AMBER", "MM7"}, or {"*"} for all games.
function AL_IsGameCompatible(games, game)

    game = game or GAME_CURRENT
    if type(games) ~= "table" or type(game) ~= "table" or
        game == GAME_NULL or game.key == nil or game.key == GAME_NULL.key then
        return false
    end

    local compatible = false
    local count      = 0
    for index, key in pairs(games) do
        if type(index) ~= "number" or index < 1 or index % 1 ~= 0 then
            return false
        end
        local modID = MODID[key]
        if key ~= "*" and (type(key) ~= "string" or modID == nil or
            modID <= MODID.NULL or modID >= MODID.MAX) then
            return false
        end
        compatible = compatible or key == "*" or key == game.key
        count      = count + 1
    end

    for index = 1, count do
        if games[index] == nil then
            return false
        end
    end

    return compatible
end

-- Startup arguments take precedence over local games and launcher.ini.
function AL_SelectCurrentGame()

    GAME_CURRENT = GAME_NULL
    local gamesByModID = {}
    for _, game in ipairs(GAMEID) do
        if game ~= GAME_NULL then gamesByModID[MODID[game.key]] = game end
    end

    -- Resolve every destination once, independently of the selected game.
    -- Expansions share their base executable, so only the first match owns the root.
    local localGame, firstGame
    for id = MODID.NULL + 1, MODID.MAX - 1 do
        local game = gamesByModID[id]
        if game then
            firstGame = firstGame or game
            if not localGame and type(game.detectInstalled) == "function" and
                game.detectInstalled(LAUNCHER_PATH) then
                localGame = game
            end
            game.layout = game == localGame and "local" or "managed"
            game.destinationFolder = game == localGame and "" or FS.PathJoin(GAMES_FOLDER, game.name)
            game.destinationPath = game == localGame and LAUNCHER_PATH or
                FS.PathJoin(LAUNCHER_PATH, game.destinationFolder)
        end
    end

    local requestedGame
    for index, argument in ipairs(_ARGV or {}) do
        if argument == "-game" then
            local name = _ARGV[index + 1]
            for _, game in ipairs(GAMEID) do
                if game ~= GAME_NULL and game.name == name then requestedGame = game end
            end
            if not requestedGame then AL_print("[Game] Ignoring invalid -game argument: "..tostring(name)) end
            break
        end
    end

    local configuredKey
    local ini = AL.INILoad(INI_PATH_LAUNCHER)
    if ini then
        configuredKey = AL.INIGet(ini, "Settings", "CurrentGame")
        AL.INIClose(ini)
    end

    local configuredGame = GAMEID[configuredKey]
    if configuredGame == GAME_NULL then configuredGame = nil end
    local game = requestedGame or localGame or configuredGame or GAMEID[GAME_DEFAULT_KEY] or firstGame
    if game then
        GAME_CURRENT = game
        GAME_LAYOUT = game.layout
        lastSelectedGame = game
        AL_print(("[Game] Selected game: %s (%s)"):format(game.title, game.key))
        return true
    end

    AL.EventCall("GamesNotFound")
    return false
end

function AL_ApplyCurrentGame()

    local game  = GAME_CURRENT
    assert(game ~= GAME_NULL, "No game selected")

    LOCALISATION_PACKAGES   = ""
    GAME_LAYOUT             = game.layout
    GAME_DESTINATION_FOLDER = game.destinationFolder
    GAME_DESTINATION_PATH   = game.destinationPath
    AL_print(("[Game] %s (%s): %s"):format(game.key, game.layout, game.destinationPath))

    GAME_MOD_ID             = MODID[game.key]
    GAME_MOD_ID_NAME        = game.name
    GAME_MOD_ID_TITLE       = game.title
    GAME_MOD_VERSION        = 0
    GAME_MOD_BUILD          = 0
    GAME_MOD_VERSION_STR    = "0.0.0"
    GAME_MOD_VERSION_LABEL  = ""
    GAME_EXECUTABLE_NAME    = game.exeName
    GAME_FOLDER_NAME        = game.folderNames()
    GAME_BASE_PATHS         = game.basePaths()
    GAME_EXECUTABLE_FOLDERS = {}

    -- A managed expansion can use a base game installed beside the launcher.
    local base = GAMEID[game.baseGame]
    if base and base ~= game and base.layout == "local" then
        table.insert(GAME_EXECUTABLE_FOLDERS, base.destinationPath)
    end
    for _, basePath in ipairs(GAME_BASE_PATHS) do
        for _, folderName in ipairs(GAME_FOLDER_NAME) do
            local root = basePath:gsub("[/\\]+$", "")
            local path = FS.PathJoin(root, folderName, GAME_EXECUTABLE_NAME)
            table.insert(GAME_EXECUTABLE_FOLDERS, FS.PathNormalize(path))
        end
    end

    INI_PATH_GAME           = FS.PathJoin(GAME_DESTINATION_PATH, game.iniName)
    INI_PATH_MOD            = game.modIniName and FS.PathJoin(GAME_DESTINATION_PATH, game.modIniName) or nil
    INI_PATH_PROJECT        = FS.PathJoin(LAUNCHER_PATH, "al_"..game.name..".ini")
    MOD_ACTIVE_PATH         = FS.PathJoin(GAME_DESTINATION_PATH, "Data", "Launcher", "Mods", "_active.lua")

    AL.SetLaunchCommand("%command%")
end

function AL_ResetCurrentGame()

    GAME_CURRENT.detectGame = nil
    GAME_CURRENT.detectMod  = nil
    GAME_CURRENT            = GAME_NULL
    GAME_LAYOUT             = nil
    GAME_DESTINATION_FOLDER = nil
    GAME_DESTINATION_PATH   = nil
    GAME_MOD_ID             = MODID.NULL
    GAME_MOD_ID_NAME        = GAME_NULL.name
    GAME_MOD_ID_TITLE       = GAME_NULL.title
    GAME_MOD_VERSION        = 0
    GAME_MOD_BUILD          = 0
    GAME_MOD_VERSION_STR    = "0.0.0"
    GAME_MOD_VERSION_LABEL  = ""
    GAME_EXECUTABLE_NAME    = GAME_NULL.exeName
    GAME_FOLDER_NAME        = {}
    GAME_BASE_PATHS         = {}
    GAME_EXECUTABLE_FOLDERS = {}
    GAME_LOCALES            = {}
    INI_PATH_GAME           = nil
    INI_PATH_MOD            = nil
    INI_PATH_PROJECT        = nil
    MOD_ACTIVE_PATH         = nil
    AL.SetLaunchCommand("")
end

function AL_DetectGame(searchFolder, flags)

    flags = flags or {}
    assert(type(flags) == "table", "Detection flags must be a table")
    if not GAME_CURRENT.detectGame then return nil, "notfound" end
    return GAME_CURRENT.detectGame(searchFolder, flags)
end

function AL_DetectMod(destination, bSetModVersion)

    destination = destination or GAME_DESTINATION_PATH
    if bSetModVersion then
        GAME_MOD_VERSION       = 0
        GAME_MOD_BUILD         = 0
        GAME_MOD_VERSION_STR   = "0.0.0"
        GAME_MOD_VERSION_LABEL = ""
    end
    if not destination or not GAME_CURRENT.detectMod then return false, 0, 0, 0 end
    local found, version, updated, build = GAME_CURRENT.detectMod(destination)
    if not found then return false, 0, 0, 0 end
    version = type(version) == "string" and version or "0.0.0"
    local major, minor, patch = AL_ParseVersion(version)
    if bSetModVersion then
        GAME_MOD_VERSION       = major * 2^24 + minor * 2^12 + patch
        GAME_MOD_BUILD         = build or 0
        GAME_MOD_VERSION_STR   = version
        GAME_MOD_VERSION_LABEL = "v"..version:gsub("^v", "").." ("..GAME_MOD_BUILD..")"
        local day, month, year = tostring(updated):match("^(%d%d)[.%-](%d%d)[.%-](%d%d%d%d)$")
        if year then
            GAME_MOD_VERSION_LABEL = GAME_MOD_VERSION_LABEL.." ("..day.."."..month.."."..year..")"
        end
    end
    return true, major, minor, patch
end

function AL_BeginGameConfiguration()

    -- The saved preference can differ from the game selected at startup.
    configurationGame = configurationGame or lastSelectedGame or GAME_CURRENT
end

function AL_EndGameConfiguration(success)

    local previous = configurationGame
    configurationGame = nil
    if success then
        if AL_SaveCurrentGame() then return true end
        configurationGame = previous
        return false
    end
    return not previous or previous == GAME_CURRENT or AL.SwitchGame(MODID[previous.key])
end

function AL_SaveCurrentGame()

    if configurationGame then return true end

    local ini = AL.INILoad(INI_PATH_LAUNCHER)
    if not ini then
        return false
    end
    local saved = AL.INISet(ini, "Settings", "CurrentGame", GAME_CURRENT.key) and
        AL.INISave(ini, INI_PATH_LAUNCHER)
    AL.INIClose(ini)
    if saved then lastSelectedGame = GAME_CURRENT end
    return saved and true or false
end

function AL_LoadGameScripts(folder)

    if loadedGameScripts[folder] ~= nil then
        if not loadedGameScripts[folder] then
            AL_print("[Game] Game scripts unavailable until launcher restart: "..folder)
        end
        return loadedGameScripts[folder]
    end

    -- A failed load may already have registered handlers; never retry it.
    loadedGameScripts[folder] = false
    local listed, files = pcall(FS.FilesList, folder)
    if not listed then
        AL_print("[Game] Failed to read "..folder..": "..tostring(files))
        return false
    end
    table.sort(files)

    for _, file in ipairs(files) do
        if file:lower():match("%.lua$") and file ~= "_game.lua" then
            local full = FS.PathJoin(folder, file)

            local chunk, err = loadfile(full)
            if not chunk then
                AL_print("[Game] Failed to load "..full..": "..tostring(err))
                return false
            end
            local ok, runtimeErr = pcall(chunk)
            if not ok then
                AL_print("[Game] Error running "..full..": "..tostring(runtimeErr))
                return false
            end
            AL_print("[Game] Loaded script: "..full)
        end
    end

    loadedGameScripts[folder] = true
    return true
end

function AL_DiscoverGames()

    local dirs = FS.DirectoryList(launcherScriptsRoot) or {}

    for _, dirName in ipairs(dirs) do

        local fullDir = FS.PathJoin(launcherScriptsRoot, dirName)

        local attr = lfs.attributes(fullDir)
        if attr and attr.mode == "directory" and dirName ~= "Locales" then
            local gameFile = FS.PathJoin(fullDir, "_game.lua")

            if FS.IsFilePresent(gameFile) == false then
                AL_print("[Game] Skipping "..fullDir..": missing _game.lua")
            else
                local def, loadErr = _LoadGameDef(gameFile)
                if not def then
                    AL_print(("[Game] Skipping %s: %s"):format(gameFile, loadErr))
                else
                    local ok, why = _ValidateGameDef(def, gameFile)
                    if not ok then
                        AL_print(("[Game] Skipping %s: invalid _game.lua (%s)"):format(gameFile, why))
                    elseif GAMEID[def.key] ~= nil then
                        AL_print(("[Game] Skipping %s: duplicate key '%s'"):format(gameFile, def.key))
                    else
                        def.scriptsPath = def.scriptsPath or fullDir
                        local idx = _RegisterGame(def)
                        AL_print(("[Game] Loaded GAMEID[%d] / GAMEID['%s'] from %s"):format(idx, def.key, gameFile))
                    end
                end
            end
        end
    end

end

function events.GamesNotFound()
    -- Placeholder UI notification until the missing-games screen is implemented.
    AL_print("[Game] No supported games were found. Add a valid game definition under Scripts/Launcher.")
end
