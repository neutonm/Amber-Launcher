-- FILE:        GamesLocalisation.lua

function AL_LocalisationArchive(prefix, code)

    return FS.PathResolveCaseInsensitive(
        FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Archives"), prefix.."-"..code..".zip")
end

local profiles = {
    MM7 = {
        {name = "English", code = "en_en"},
        {name = "Polish",  code = "pl_pl"},
        {name = "Russian", code = "ru_ru"},
        {name = "German",  code = "de_de"},
        {name = "Czech",   code = "cs_cz"},
        {name = "French",  code = "fr_fr"}
    }
}

-- Both ZIP names and saved manifests are relative to the game root. Resolve
-- existing directory components even when the final file doesn't exist yet.
local function _Destination(root, path)

    if path == "" or path:find("[%c:\\]") or path:find("//", 1, true) or
        path:sub(1, 1) == "/" or path:sub(-1) == "/" or
        (path:lower().."/"):find("^data/launcher/") then return nil end
    local current = root
    for part, slash in path:gmatch("([^/]+)(/?)") do
        if part:find("[. ]$") then return nil end
        current = FS.PathJoin(current, FS.DirectoryFindCaseInsensitive(current, part) or part)
        local mode = lfs.symlinkattributes(current, "mode")
        if mode == "link" or (slash == "/" and mode and mode ~= "directory") then return nil end
    end
    local mode = lfs.attributes(current, "mode")
    if not mode or mode == "file" then return current end
end

local function _Validate(root, files)

    local seen = {}
    for _, path in ipairs(files) do
        local key = path:lower()
        if seen[key] or not _Destination(root, path) then return false end
        seen[key] = true
    end
    for key in pairs(seen) do
        for i in key:gmatch("()/") do
            if seen[key:sub(1, i - 1)] then return false end
        end
    end
    return true
end

-- A manifest line records whether the file had an original, followed by
-- its relative path. Originals are numbered by line, independent of casing.
local function _ReadManifest(folder)

    local file = io.open(FS.PathJoin(folder, "manifest"), "rb")
    if not file then return nil end
    local count = tonumber(file:read("*l"))
    local files, backups = {}, {}
    for line in file:lines() do
        local flag, path = line:match("^([01])\t(.+)$")
        if not flag then file:close(); return nil end
        files[#files + 1] = path
        if flag == "1" then backups[#files] = FS.PathJoin(folder, tostring(#files)) end
    end
    file:close()
    if count ~= #files then return nil end
    return files, backups
end

local function _SaveManifest(root, folder, files)

    if not FS.DirectoryEnsure(folder) then return false end
    local lines = {}
    for i, path in ipairs(files) do
        local dest = _Destination(root, path)
        if not dest then return false end
        local exists = lfs.attributes(dest, "mode") == "file"
        if exists and not FS.FileCopyTo(dest, FS.PathJoin(folder, tostring(i))) then return false end
        lines[i] = (exists and "1" or "0").."\t"..path.."\n"
    end
    local file = io.open(FS.PathJoin(folder, "manifest"), "wb")
    if not file then return false end
    local ok = file:write(tostring(#files), "\n", table.concat(lines))
    return file:close() and ok
end

local function _Restore(root, files, backups)

    if not files or not _Validate(root, files) then return false end
    for _, backup in pairs(backups) do
        if lfs.attributes(backup, "mode") ~= "file" then return false end
    end
    for i, path in ipairs(files) do
        local dest = _Destination(root, path)
        if backups[i] then
            if not FS.FileCopyTo(backups[i], dest) then return false end
        elseif lfs.attributes(dest) and not os.remove(dest) then
            return false
        end
    end
    return true
end

-- Frozen inventory for installations made before manifests existed. The ZIP
-- may already have been updated, so its current contents cannot identify what
-- the old installer wrote. Only French audio had an original backup.
local function _Legacy(which, applied, base)

    if not applied or applied == "" or applied == "English" or applied == "en_en" then return {}, {} end
    if which == "mod" then
        return {"Scripts/Localization/Quests.lua", "Scripts/Localization/Common.lua",
            "Scripts/Localization/Scripts.lua", "Data/koc3.ICONS.LOD"}, {}
    end
    local files = {"Data/loc.ICONS.LOD", "Data/loc.Events.lod", "Data/koc.ICONS.LOD"}
    local backups = {}
    if applied == "French" or applied == "fr_fr" then
        files[4] = "SOUNDS/Audio.snd"
        backups[4] = FS.PathResolveCaseInsensitive(base, files[4])
        if not backups[4] then return nil end
    elseif applied ~= "Czech" and applied ~= "cs_cz" then
        files[4] = "SOUNDS/loc.Audio.snd"
        if applied == "Russian" or applied == "ru_ru" then
            files[5], files[6], files[7] = "mm6text.cas", "mm6text.non", "mm7text.dll"
        end
    end
    return files, backups
end

-- These private directories only contain numbered files and a manifest.
local function _Clear(path)
    local mode = lfs.symlinkattributes(path, "mode")
    if not mode then return true end
    if mode ~= "directory" then return false end
    for _, name in ipairs(FS.DirectoryList(path)) do
        if name ~= "manifest" and not name:match("^%d+$") then return false end
        if not os.remove(FS.PathJoin(path, name)) then return false end
    end
    return lfs.rmdir(path)
end

local function _Install(context, which, key, locale, folder)

    local root = context.root
    local stage = FS.PathJoin(folder, "stage")
    local active = FS.PathJoin(folder, "active")
    local pending = FS.PathJoin(folder, "pending")
    local previous = FS.PathJoin(folder, "previous")
    if not _Clear(stage) or not _Clear(pending) or not FS.DirectoryEnsure(stage) then return false end
    local files = {}
    if locale.code ~= "en_en" then
        local archive = locale[which.."Archive"]
        files = archive and AL.ArchiveManifest(archive, stage)
        if not files or #files == 0 or not _Validate(root, files) then return false end
    end

    local old, backups
    if not lfs.attributes(active) and lfs.attributes(previous) and not os.rename(previous, active) then
        return false
    end
    local legacy = not lfs.attributes(active)
    if not legacy then
        old, backups = _ReadManifest(active)
    else
        local applied = context:Get("project", "Localisation", "Applied"..key)
        old, backups = _Legacy(which, applied, FS.PathGetDirectory(folder))
    end
    if not old then return false end
    -- Keep the old locale available for a migration retry until its files
    -- have been restored. Later retries can use the persistent manifest.
    if legacy and not _Restore(root, old, backups) then return false end
    if not context:Set("project", "Localisation", "Applied"..key, "") then return false end
    if not legacy and not _Restore(root, old, backups) then return false end
    if not _SaveManifest(root, pending, files) then return false end

    -- Publish the recovery information before writing any new payload.
    if not _Clear(previous) then return false end
    if lfs.attributes(active) and not os.rename(active, previous) then return false end
    if not os.rename(pending, active) then return false end
    _Clear(previous)
    if legacy then
        for _, backup in pairs(backups) do os.remove(backup) end
    end
    for i, path in ipairs(files) do
        local dest = _Destination(root, path)
        if not dest or not FS.FileCopyTo(FS.PathJoin(stage, tostring(i)), dest) then
            _Restore(root, _ReadManifest(active))
            return false
        end
    end
    return true
end

function AL_CreateGameLocales(baseGame)

    local result  = {}
    local profile = profiles[baseGame]
    if not profile then return result end
    local assets = FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Assets")
    for _, source in ipairs(profile) do
        local locale = {}
        for key, value in pairs(source) do locale[key] = value end
        locale.baseGame      = baseGame
        locale.core          = FS.PathResolveCaseInsensitive(assets,
            "local-"..baseGame:lower().."-"..locale.code:sub(1, 2).."-core.jpg") or ""
        locale.coreArchive   = AL_LocalisationArchive(baseGame:lower().."_core", locale.code)
        locale.coreAvailable = locale.code == "en_en" or not not locale.coreArchive
        result[#result + 1]   = locale
    end
    return result
end

local function _FindLocale(locales, which, value)

    for _, locale in ipairs(locales) do
        if locale[which.."Available"] and (locale.name == value or locale.code == value) then
            return locale
        end
    end
end

function AL_ContentLanguages()

    local context   = AL_ConfigContext()
    local languages = {launcher = AL_UILanguage()}
    for _, which in ipairs({"core", "mod"}) do
        local key = which == "core" and "Core" or "Mod"
        local applied = context:Get("project", "Localisation", "Applied"..key, "")
        for _, locale in ipairs(context.locales) do
            if locale.name == applied or locale.code == applied then languages[which] = locale.code; break end
        end
    end
    local revision = tonumber(context:Get("project", "Localisation", "Revision", "0")) or 0
    context:Close(false)
    return languages, revision
end

function AL_SetLocalisation(context, which, value)

    assert(which == "core" or which == "mod", "Unknown localisation scope")
    if context.game ~= GAME_CURRENT or context.locales ~= GAME_LOCALES then return false end
    local locale = _FindLocale(context.locales, which, value)
    if not locale then return false end
    local key = which == "core" and "Core" or "Mod"
    local folder = context.root
    for _, part in ipairs({"Data", "Launcher", "Backups", "Localisation", which}) do
        folder = FS.PathJoin(folder, FS.DirectoryFindCaseInsensitive(folder, part) or part)
        local mode = lfs.symlinkattributes(folder, "mode")
        if mode and mode ~= "directory" then return false end
    end
    local ok, applied = pcall(_Install, context, which, key, locale, folder)
    _Clear(FS.PathJoin(folder, "stage"))
    if not ok then AL_print(tostring(applied)) end
    if not ok or not applied then
        AL_print("[Game] Failed to apply "..which.." localisation: "..locale.name)
        return false
    end
    -- Reapplying the same locale can also overwrite optional mod files.
    local revision = tonumber(context:Get("project", "Localisation", "Revision", "0")) or 0
    return context:Set("project", "Localisation", key, locale.name) and
        context:Set("project", "Localisation", "Applied"..key, locale.name) and
        context:Set("project", "Localisation", "Revision", revision + 1)
end

function AL_ConfigureLocalisation()

    local context  = AL_ConfigContext()
    local choices  = {}
    local language = AL_UILanguage():sub(1, 2):lower()
    for _, locale in ipairs(context.locales) do
        local entry = {}
        for key, value in pairs(locale) do entry[key] = value end
        local selected = locale.code:sub(1, 2):lower() == language
        entry.coreSelected = locale.coreAvailable and selected
        entry.modSelected  = locale.modAvailable and selected
        choices[#choices + 1] = entry
    end
    context:Close(false)
    local response = AL.UICall(UIEVENT.MODAL_LOCALISATION, choices)
    if not response or response.status ~= true or context.game ~= GAME_CURRENT or
        context.locales ~= GAME_LOCALES then
        return false
    end
    local ok, success = pcall(function()
        if not AL_SetLocalisation(context, "core", response.core) then return false end
        return not response.mod or AL_SetLocalisation(context, "mod", response.mod)
    end)
    local saved = context:Close(true)
    if not ok then AL_print("[Game] Failed to configure localisation: "..tostring(success)) end
    return ok and success and saved and AL_SyncModLanguages()
end

function AL_SyncLocalisation()

    local context = AL_ConfigContext()
    local ok, success = pcall(function()
        for _, which in ipairs({"core", "mod"}) do
            local key       = which == "core" and "Core" or "Mod"
            local preferred = context:Get("project", "Localisation", key,
                context:Get("launcher", "Settings", "DefaultLanguage", "English"))
            local locale = _FindLocale(context.locales, which, preferred) or
                _FindLocale(context.locales, which, "English")
            if locale and context:Get("project", "Localisation", "Applied"..key) ~= locale.name and
                not AL_SetLocalisation(context, which, locale.code) then
                return false
            end
        end
        return true
    end)
    local saved = context:Close(true)
    if not ok then AL_print("[Game] Failed to synchronize localisation: "..tostring(success)) end
    return ok and success and saved and AL_SyncModLanguages()
end
