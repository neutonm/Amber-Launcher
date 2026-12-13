-- FILE:        GamesLocalisation.lua

function AL_LocalisationArchive(prefix, code)

    return FS.PathResolveCaseInsensitive(
        FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Archives"), prefix.."-"..code..".zip")
end

local profiles = {
    MM7 = {
        {name = "English", code = "en_en"},
        {name = "Polish",  code = "pl_pl"},
        {name = "Russian", code = "ru_ru", coreRequires = {"cyrillic"}},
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

local function _Install(context, which, key, item)

    local root, folder, files = context.root, item.folder, item.files
    local active = FS.PathJoin(folder, "active")
    local pending = FS.PathJoin(folder, "pending")
    local previous = FS.PathJoin(folder, "previous")
    if not _Clear(pending) then return false end

    local old, backups
    if not lfs.attributes(active) and lfs.attributes(previous) and not os.rename(previous, active) then
        return false
    end
    local legacy = not lfs.attributes(active)
    if not legacy then
        old, backups = _ReadManifest(active)
    elseif which == "shared" then
        old, backups = {}, {}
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
        if not dest or not FS.FileCopyTo(item.sources[i], dest) then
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

local scopes = {"core", "mod", "shared"}
local keys = {core = "Core", mod = "Mod", shared = "Shared"}

local function _Folder(root, which)
    local folder = root
    for _, part in ipairs({"Data", "Launcher", "Backups", "Localisation", which}) do
        folder = FS.PathJoin(folder, FS.DirectoryFindCaseInsensitive(folder, part) or part)
        local mode = lfs.symlinkattributes(folder, "mode")
        if mode and mode ~= "directory" then return nil end
    end
    return folder
end

-- Resolve the union once, including the other language when only one option
-- changed. Each shared archive contributes to a single shared installation.
local function _Plan(context, selected, force)
    local plan, required = {}, {}
    for _, which in ipairs({"core", "mod"}) do
        local key = keys[which]
        local applied = context:Get("project", "Localisation", "Applied"..key, "")
        local locale = selected[which] or _FindLocale(context.locales, which, applied)
        if not locale and applied ~= "" then return nil end
        if locale then
            for _, id in ipairs(locale[which.."Requires"] or {}) do
                if not id:match("^[a-z0-9_-]+$") then return nil end
                required[id] = true
            end
            local archives, hash = {}, "default"
            if locale.code ~= "en_en" then
                archives[1] = locale[which.."Archive"]
                hash = archives[1] and AL.SHA256HashFile(archives[1])
                if not hash then return nil end
            end
            if force[which] or applied ~= locale.name or
                context:Get("project", "Localisation", "Applied"..key.."Hash") ~= hash then
                plan[which] = {archives = archives, name = locale.name, hash = hash}
            end
        end
    end

    local ids, archives, hashes = {}, {}, {}
    for id in pairs(required) do ids[#ids + 1] = id end
    table.sort(ids)
    for i, id in ipairs(ids) do
        archives[i] = AL_LocalisationArchive(context.game.baseGame:lower().."_shared", id)
        local hash = archives[i] and AL.SHA256HashFile(archives[i])
        if not hash then
            AL_print("[Game] Missing shared localisation: "..id)
            return nil
        end
        hashes[i] = id..":"..hash
    end
    local signature = #ids > 0 and table.concat(hashes, ",") or "none"
    local previous = context:Get("project", "Localisation", "AppliedShared")
    local folder = _Folder(context.root, "shared")
    if not folder then return nil end
    if not previous and not lfs.attributes(folder) then previous = "none" end
    if #ids > 0 and previous == signature then
        local installed = _ReadManifest(FS.PathJoin(folder, "active"))
        if not installed or #installed == 0 then previous = nil end
        for _, path in ipairs(installed or {}) do
            local dest = _Destination(context.root, path)
            if not dest or not lfs.attributes(dest) then previous = nil; break end
        end
    end
    if previous ~= signature or (force.shared and #ids > 0) then
        plan.shared = {archives = archives, name = signature}
    end
    return plan
end

-- Stage every changed archive before restoring any live files. Reject path
-- collisions between scopes, including those with unchanged installations.
local function _Stage(context, plan, temporary)
    local paths = {}
    for _, which in ipairs(scopes) do
        local folder = _Folder(context.root, which)
        if not folder then return false end
        local item = plan[which]
        local files = {}
        if item then
            item.folder, item.files, item.sources = folder, files, {}
            if not FS.DirectoryEnsure(folder) then return false end
            for index, archive in ipairs(item.archives) do
                local stage = FS.PathJoin(folder, index == 1 and "stage" or "stage"..index)
                temporary[#temporary + 1] = stage
                if not _Clear(stage) or not FS.DirectoryEnsure(stage) then return false end
                local names = AL.ArchiveManifest(archive, stage)
                if not names or #names == 0 then
                    AL_print("[Game] Invalid localisation archive: "..archive)
                    return false
                end
                for i, name in ipairs(names) do
                    files[#files + 1] = name
                    item.sources[#files] = FS.PathJoin(stage, tostring(i))
                end
            end
        else
            local active = FS.PathJoin(folder, "active")
            if lfs.attributes(active) then
                files = _ReadManifest(active)
                if not files then return false end
            end
        end
        for _, path in ipairs(files) do paths[#paths + 1] = path end
    end
    return _Validate(context.root, paths)
end

local function _Apply(context, selected, force)
    local plan = _Plan(context, selected, force)
    if not plan then return false end
    if not next(plan) then return true, false end
    local temporary = {}
    local ok, success = pcall(function()
        if not _Stage(context, plan, temporary) then return false end
        for _, which in ipairs(scopes) do
            local item = plan[which]
            if item then
                local key = keys[which]
                if not _Install(context, which, key, item) then return false end
                if which ~= "shared" and
                    (not context:Set("project", "Localisation", key, item.name) or
                     not context:Set("project", "Localisation", "Applied"..key.."Hash", item.hash)) then
                    return false
                end
                if not context:Set("project", "Localisation", "Applied"..key, item.name) then return false end
            end
        end
        -- A single revision invalidates optional mod overlays for the whole change.
        local revision = tonumber(context:Get("project", "Localisation", "Revision", "0")) or 0
        return context:Set("project", "Localisation", "Revision", revision + 1)
    end)
    for _, stage in ipairs(temporary) do _Clear(stage) end
    if not ok then AL_print(tostring(success)) end
    if not ok or not success then AL_print("[Game] Failed to apply localisation.") end
    return ok and success, true
end

function AL_SetLocalisation(context, which, value)

    assert(which == "core" or which == "mod", "Unknown localisation scope")
    if context.game ~= GAME_CURRENT or context.locales ~= GAME_LOCALES then return false end
    local locale = _FindLocale(context.locales, which, value)
    if not locale then return false end
    local success = _Apply(context, {[which] = locale}, {[which] = true})
    return success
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
        local core = _FindLocale(context.locales, "core", response.core)
        local mod = response.mod and _FindLocale(context.locales, "mod", response.mod)
        if not core or (response.mod and not mod) then return false end
        return _Apply(context, {core = core, mod = mod}, {core = true, mod = true})
    end)
    local saved = context:Close(true)
    if not ok then AL_print("[Game] Failed to configure localisation: "..tostring(success)) end
    return ok and success and saved and AL_SyncModLanguages()
end

-- The updater can run before a game is configured. Refresh only languages
-- already applied to this installation, leaving initial selection to setup.
function AL_RefreshAppliedLocalisation(gameUpdate)
    local context = AL_ConfigContext()
    local ok, success, changed = pcall(_Apply, context, {}, {mod = gameUpdate, shared = gameUpdate})
    local saved = context:Close(true)
    if not ok then AL_print("[Updater] "..tostring(success)) end
    return ok and success and saved, changed
end

function AL_SyncLocalisation()

    local context = AL_ConfigContext()
    local ok, success = pcall(function()
        local selected = {}
        for _, which in ipairs({"core", "mod"}) do
            local key       = which == "core" and "Core" or "Mod"
            local preferred = context:Get("project", "Localisation", key,
                context:Get("launcher", "Settings", "DefaultLanguage", "English"))
            selected[which] = _FindLocale(context.locales, which, preferred) or
                _FindLocale(context.locales, which, "English")
        end
        return _Apply(context, selected, {})
    end)
    local saved = context:Close(true)
    if not ok then AL_print("[Game] Failed to synchronize localisation: "..tostring(success)) end
    return ok and success and saved and AL_SyncModLanguages()
end
