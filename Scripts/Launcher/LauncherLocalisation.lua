-- FILE:        LauncherLocalisation.lua

local _Language   = "en_US"
local _Catalogues = {}
local _Root       = FS.PathJoin("Scripts", "Launcher")

function AL_LoadCatalogue(root, language)
    local path = FS.PathJoin(root, "Locales", language..".lua")
    if not _Catalogues[path] then
        local ok, texts = false, nil
        if FS.IsFilePresent(path) then ok, texts = pcall(dofile, path) end
        _Catalogues[path] = ok and type(texts) == "table" and texts or {}
    end
    return _Catalogues[path]
end

function AL_UILanguage()
    return _Language
end

function AL_GetUILanguages()
    local languages = {}
    for _, file in ipairs(FS.FilesList(FS.PathJoin(_Root, "Locales"))) do
        local code = file:match("^(%l%l_%u%u)%.lua$")
        if code then
            languages[#languages + 1] = {code = code, name = AL_LoadCatalogue(_Root, code).name or code}
        end
    end
    table.sort(languages, function(a, b) return a.code < b.code end)
    return languages
end

function AL_InitUILanguage()
    local ini = AL.INILoad(INI_PATH_LAUNCHER)
    local code = ini and AL.INIGet(ini, "Settings", "UILanguage")
    if ini then AL.INIClose(ini) end
    _Language = "en_US"
    for _, language in ipairs(AL_GetUILanguages()) do
        if language.code == code then _Language = code; break end
    end
end

function AL_Text(scope, key, fallback)
    local directory = scope == "launcher" and _Root or
        scope == "game" and GAME_CURRENT.scriptsPath or scope
    local text = directory and (AL_LoadCatalogue(directory, _Language)[key] or AL_LoadCatalogue(directory, "en_US")[key])
    if text then return text end
    if scope == "game" then return AL_Text("launcher", key, fallback) end
    return fallback or key
end

function AL_GameChoiceTitle(game)
    if game.layout == "local" then
        return game.title.." ("..AL_Text("launcher", "game.local")..")"
    end
    return game.title
end

function AL_RefreshUI(invalidate)
    if invalidate then _Catalogues = {} end
    local texts = {}
    for _, key in ipairs({"mainIntro", "configIntro", "configSuccess", "gameNotFound"}) do
        texts[key] = AL_Text("game", key)
    end
    texts.showUpdateIcon    = LAUNCHER_SHOW_UPDATE_ICON ~= false
    texts.showModUpdateIcon = LAUNCHER_SHOW_MOD_UPDATE_ICON ~= false
    texts.modUpdates         = GAME_CURRENT and GAME_CURRENT ~= GAME_NULL and AL_HasModUpdates() or false
    texts.uiLanguageTitle   = AL_Text("launcher", "uilanguage.title")
    texts.uiLanguageTooltip = AL_Text("launcher", "uilanguage.tooltip", "")
    texts.uiLanguages       = {}
    texts.uiLanguageChoice  = 0
    for i, language in ipairs(AL_GetUILanguages()) do
        texts.uiLanguages[i] = language.name
        if language.code == _Language then texts.uiLanguageChoice = i - 1 end
    end
    texts.uiGameTitle   = AL_Text("launcher", "game.title")
    texts.uiGameTooltip = AL_Text("launcher", "game.tooltip")
    texts.uiGames       = {}
    texts.uiGameChoice  = 0
    for i, game in ipairs(AL_GetSelectableGames()) do
        texts.uiGames[i] = AL_GameChoiceTitle(game)
        if game == GAME_CURRENT then texts.uiGameChoice = i - 1 end
    end
    texts.uiBackupTitle = AL_Text("launcher", "backup.restore")
    texts.uiBackupAvailable = not not AL_AvailableBackup()
    local response = AL.UICall(UIEVENT.LANGUAGE, _Language, texts)
    return response and response.status == true
end

function OnAutoConfigLanguage(index)
    local language = AL_GetUILanguages()[index]
    if not language then return false end
    local context = AL_ConfigContext()
    local saved = context:Set("launcher", "Settings", "UILanguage", language.code)
    saved = context:Close(saved) and saved
    if not saved then return false end
    AL_InitUILanguage()
    if not AL_RefreshUI() then return false end
    AL.UICall(UIEVENT.AUTOCONFIG)
    return true
end

function AL_TweakerText(entries)
    local result = {}
    for _, entry in ipairs(entries) do
        local item = {tag = entry.tag, default = entry.default, info = AL_Text("game", "wizard."..entry.tag..".info", entry.info)}
        for i, option in ipairs(entry) do
            item[i] = {imagePath = option.imagePath,
                optionName = AL_Text("game", "wizard."..entry.tag..".choice."..i, option.optionName)}
        end
        result[#result + 1] = item
    end
    return result
end
