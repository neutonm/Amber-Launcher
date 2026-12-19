-- FILE:        GamesLocalisation.lua

function AL_LocalisationArchive(prefix, code)

    return FS.PathResolveCaseInsensitive(
        FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Archives"), prefix.."-"..code..".zip")
end

local profiles = {
    MM7 = {
        {name = "English",      code = "en_en"                              },
        {name = "Polish",       code = "pl_pl"                              },
        {name = "Russian",      code = "ru_ru", coreRequires = {"cyrillic"} },
        {name = "German",       code = "de_de"                              },
        {name = "Czech",        code = "cs_cz"                              },
        {name = "French",       code = "fr_fr"                              },
        {name = "Ukrainian",    code = "uk_ua", coreRequires = {"cyrillic"} },
        {name = "Hungarian",    code = "hu_hu"                              }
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
    elseif applied ~= "Czech" and applied ~= "cs_cz" and applied ~= "Ukrainian" and applied ~= "uk_ua" then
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
        locale.coreAvailable = true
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

-- The native downloader commits this index and the verified files together.
-- Removed entries can stay in the cache but must never reach the game.
local function _CachedPackage(root)
    local marker = FS.PathJoin(root, ".downloaded")
    local file = io.open(marker, "rb")
    if not file then return nil end
    local package = {names = {}, sources = {}, hashes = {}}
    for line in file:lines() do
        local hash, path = line:match("^(%x+)\t(.+)$")
        if not path or #hash ~= 64 then file:close(); return nil end
        local i = #package.names + 1
        package.names[i] = path
        package.hashes[i] = hash:lower()
    end
    file:close()
    if #package.names == 0 or not _Validate(root, package.names) then return nil end
    for i, path in ipairs(package.names) do
        local source = FS.PathJoin(root, FS.PathNormalize(path))
        if AL.SHA256HashFile(source) ~= package.hashes[i] then return nil end
        package.sources[i] = source
    end
    package.hash = AL.SHA256HashFile(marker)
    if package.hash then return package end
end

-- Populate the same per-file cache as the downloader. Publish the index
-- last so interrupted extraction cannot be mistaken for a complete package.
local function _SeedCache(root, archive, archiveHash)
    local stage = FS.PathJoin(root, ".al-download")
    if not _Clear(stage) or not FS.DirectoryEnsure(stage) then return nil end
    local names = AL.ArchiveManifest(archive, stage)
    if not names or #names == 0 or not _Validate(root, names) then return nil end
    local rows = {}
    for i, path in ipairs(names) do
        if path:sub(1, 1) == "." then return nil end
        local source = FS.PathJoin(stage, tostring(i))
        local dest = FS.PathJoin(root, FS.PathNormalize(path))
        local hash = AL.SHA256HashFile(source)
        if not hash or not FS.DirectoryEnsure(FS.PathGetDirectory(dest)) then return nil end
        if lfs.attributes(dest) and not os.remove(dest) then return nil end
        if not os.rename(source, dest) then return nil end
        rows[i] = {path = path, line = hash.."\t"..path.."\n"}
    end
    table.sort(rows, function(a, b) return a.path < b.path end)
    local index = FS.PathJoin(stage, "manifest")
    local file = io.open(index, "wb")
    if not file then return nil end
    for _, row in ipairs(rows) do
        if not file:write(row.line) then file:close(); return nil end
    end
    if not file:close() then return nil end
    local digest = AL.SHA256HashFile(index)
    if not digest then return nil end
    local origin = io.open(FS.PathJoin(root, ".bundled"), "wb")
    if not origin then return nil end
    local written = origin:write(digest, "\n", archiveHash)
    if not origin:close() or not written then return nil end
    local marker = FS.PathJoin(root, ".downloaded")
    if lfs.attributes(marker) and not os.remove(marker) then return nil end
    if not os.rename(index, marker) then return nil end
    lfs.rmdir(stage)
    return _CachedPackage(root)
end

local function _Package(id, archive, allowDownload)
    local destination = "Data/Launcher/Localisation/"..id
    local root = FS.PathJoin(LAUNCHER_PATH, FS.PathNormalize(destination))
    local cached = _CachedPackage(root)
    -- A downloaded revision takes precedence over the bundled ZIP. While
    -- the cache still matches its seed, retain support for editing local ZIPs.
    local origin = io.open(FS.PathJoin(root, ".bundled"), "rb")
    local seed, bundled
    if origin then
        seed, bundled = origin:read("*l", "*l")
        origin:close()
    end
    if cached and cached.hash ~= seed then return cached end
    local hash = archive and AL.SHA256HashFile(archive)
    if cached and (not hash or hash == bundled) then
        cached.hash = bundled or cached.hash
        return cached
    end
    if hash then
        local package = _SeedCache(root, archive, hash)
        if package then
            package.hash = hash
            return package
        end
        return {archive = archive, hash = hash}
    end
    if allowDownload and AL_DownloadContent("Localisation/"..id.."/manifest.json", destination, true) then
        return _CachedPackage(root)
    end
end

-- Resolve the union once, including the other language when only one option
-- changed. Each shared archive contributes to a single shared installation.
local function _Plan(context, selected, force, old, refresh)
    local plan, required, missing, active = {}, {}, {}, {}
    local base = context.game.baseGame:lower()
    for _, record in pairs(old) do
        if not FS.PathResolveCaseInsensitive(context.root, record.path) then
            for _, owner in ipairs(record.owners) do
                missing[owner:match("^([^/]+)")] = true
            end
        end
    end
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
            local packages, hash = {}, "default"
            if locale.code ~= "en_en" then
                local id = (which == "core" and base or locale.modPackage).."/"..locale.code
                active[#active + 1] = id
                packages[1] = _Package(id, locale[which.."Archive"], not force.updating)
                if not packages[1] then return nil end
                hash = packages[1].hash
            end
            if refresh or missing[which] or force[which] or applied ~= locale.name or
                context:Get("project", "Localisation", "Applied"..key.."Hash") ~= hash then
                plan[which] = {packages = packages, ids = {locale.code}, name = locale.name, hash = hash}
            end
        end
    end

    local ids, packages, hashes = {}, {}, {}
    for id in pairs(required) do ids[#ids + 1] = id end
    table.sort(ids)
    for i, id in ipairs(ids) do
        local name = base.."/shared/"..id
        active[#active + 1] = name
        packages[i] = _Package(name, AL_LocalisationArchive(base.."_shared", id), not force.updating)
        if not packages[i] then
            AL_print("[Game] Missing shared localisation: "..id)
            return nil
        end
        hashes[i] = id..":"..packages[i].hash
    end
    local signature = #ids > 0 and table.concat(hashes, ",") or "none"
    local previous = context:Get("project", "Localisation", "AppliedShared", "none")
    if previous ~= signature or missing.shared or (refresh and next(old)) or
        (#ids > 0 and (refresh or force.shared)) then
        plan.shared = {packages = packages, ids = ids, name = signature}
    end
    return plan, table.concat(active, ",")
end

-- The active manifest has one row per case-insensitive game path. Each row
-- names all packages supplying the same bytes and at most one original.
local function _ReadOwners(root, folder)
    local file = io.open(FS.PathJoin(folder, "manifest"), "rb")
    if not file then return nil end
    local revision = tonumber(file:read("*l"))
    local count = tonumber(file:read("*l"))
    local records, paths = {}, {}
    for line in file:lines() do
        local flag, hash, owners, path = line:match("^([01])\t(%x+)\t([^\t]+)\t(.+)$")
        if not path or #hash ~= 64 then file:close(); return nil end
        local record = {path = path, hash = hash, owners = {}}
        for owner in owners:gmatch("[^,]+") do
            local scope = owner:match("^(%a+)/[%w_-]+$")
            if not keys[scope] then file:close(); return nil end
            record.owners[#record.owners + 1] = owner
        end
        if #record.owners == 0 then file:close(); return nil end
        paths[#paths + 1] = path
        if flag == "1" then
            record.backup = FS.PathJoin(folder, tostring(#paths))
            if lfs.symlinkattributes(record.backup, "mode") ~= "file" then file:close(); return nil end
        end
        records[path:lower()] = record
    end
    file:close()
    if revision and count == #paths and _Validate(root, paths) then return records, revision end
end

-- Import the original backups before replacing the separate scope manifests.
local function _Import(context, base)
    local records, retired = {}, {}
    for _, which in ipairs(scopes) do
        local folder = _Folder(context.root, which)
        if not folder then return nil end
        local active = FS.PathJoin(folder, "active")
        if not lfs.attributes(active) then active = FS.PathJoin(folder, "previous") end
        local files, backups = {}, {}
        if lfs.attributes(active) then
            files, backups = _ReadManifest(active)
            retired[#retired + 1] = active
        elseif which ~= "shared" then
            local applied = context:Get("project", "Localisation", "Applied"..keys[which])
            files, backups = _Legacy(which, applied, base)
        end
        if not files or not _Validate(context.root, files) then return nil end
        for i, path in ipairs(files) do
            local key = path:lower()
            if records[key] or (backups[i] and lfs.attributes(backups[i], "mode") ~= "file") then
                return nil
            end
            records[key] = {path = path, backup = backups[i], owners = {}}
        end
    end
    return records, retired
end

local function _Claim(records, path, hash, owner, source)
    local key = path:lower()
    local record = records[key]
    if not record then
        record = {path = path, hash = hash, owners = {}}
        records[key] = record
    elseif record.hash ~= hash then
        AL_print("[Game] Localisation conflict at "..path.." between "..record.owners[1].." and "..owner)
        return false
    end
    record.owners[#record.owners + 1] = owner
    record.source = record.source or source
    return true
end

local function _Stage(context, plan, old, temporary)
    local records = {}
    for _, record in pairs(old) do
        for _, owner in ipairs(record.owners) do
            if not plan[owner:match("^([^/]+)")] then
                _Claim(records, record.path, record.hash, owner)
            end
        end
    end
    for _, which in ipairs(scopes) do
        local item = plan[which]
        if item then
            local folder = _Folder(context.root, which)
            if not folder then return nil end
            for index, package in ipairs(item.packages) do
                local names, sources, hashes = package.names, package.sources, package.hashes
                if package.archive then
                    local stage = FS.PathJoin(folder, index == 1 and "stage" or "stage"..index)
                    temporary[#temporary + 1] = stage
                    if not _Clear(stage) or not FS.DirectoryEnsure(stage) then return nil end
                    names = AL.ArchiveManifest(package.archive, stage)
                    if not names or #names == 0 then return nil end
                    sources, hashes = {}, {}
                    for i in ipairs(names) do
                        sources[i] = FS.PathJoin(stage, tostring(i))
                        hashes[i] = AL.SHA256HashFile(sources[i])
                    end
                end
                if not _Validate(context.root, names) then return nil end
                local owner = which.."/"..item.ids[index]
                for i, path in ipairs(names) do
                    if not hashes[i] or not _Claim(records, path, hashes[i], owner, sources[i]) then return nil end
                end
            end
        end
    end
    return records
end

local function _SaveOwners(root, folder, records, old, revision)
    if not FS.DirectoryEnsure(folder) then return false end
    local paths, rows = {}, {}
    for _, record in pairs(records) do paths[#paths + 1] = record.path end
    if not _Validate(root, paths) then return false end
    table.sort(paths)
    for i, path in ipairs(paths) do
        local key = path:lower()
        local record = records[key]
        local backup
        if old[key] then
            backup = old[key].backup
        else
            backup = FS.PathResolveCaseInsensitive(root, path)
        end
        if backup and not FS.FileCopyTo(backup, FS.PathJoin(folder, tostring(i))) then return false end
        table.sort(record.owners)
        rows[i] = table.concat({backup and "1" or "0", record.hash, table.concat(record.owners, ","), path}, "\t").."\n"
    end
    local file = io.open(FS.PathJoin(folder, "manifest"), "wb")
    if not file then return false end
    local ok = file:write(tostring(revision), "\n", tostring(#rows), "\n", table.concat(rows))
    return file:close() and ok
end

-- A rollback snapshot exists before any live write. Renaming pending to
-- active commits the file changes. Interrupted writes are undone on retry.
local function _Recover(root, dirs)
    if lfs.attributes(dirs.rollback) and lfs.attributes(dirs.pending) then
        if not _Restore(root, _ReadManifest(dirs.rollback)) then return false end
    end
    if not lfs.attributes(dirs.active) and lfs.attributes(dirs.previous) then
        if not os.rename(dirs.previous, dirs.active) then return false end
    end
    return _Clear(dirs.pending) and _Clear(dirs.rollback) and _Clear(dirs.previous) and _Clear(dirs.snapshot)
end

local function _Install(root, dirs, records, old, revision)
    if not _SaveOwners(root, dirs.pending, records, old, revision) then return false end
    local changed = {}
    for key, record in pairs(old) do
        if not records[key] then changed[#changed + 1] = record.path end
    end
    for _, record in pairs(records) do
        if record.source then changed[#changed + 1] = record.path end
    end
    table.sort(changed)
    if not _SaveManifest(root, dirs.snapshot, changed) or not os.rename(dirs.snapshot, dirs.rollback) then
        return false
    end
    for _, path in ipairs(changed) do
        local key = path:lower()
        local dest = _Destination(root, path)
        local record = records[key]
        if record then
            if not FS.FileCopyTo(record.source, dest) or AL.SHA256HashFile(dest) ~= record.hash then return false end
        elseif old[key].backup then
            if not FS.FileCopyTo(old[key].backup, dest) then return false end
        elseif lfs.attributes(dest) and not os.remove(dest) then
            return false
        end
    end
    if lfs.attributes(dirs.active) and not os.rename(dirs.active, dirs.previous) then return false end
    return os.rename(dirs.pending, dirs.active)
end

local function _Apply(context, selected, force)
    local base = _Folder(context.root)
    if not base then return false end
    local dirs = {}
    for _, name in ipairs({"active", "previous", "pending", "snapshot", "rollback"}) do
        dirs[name] = FS.PathJoin(base, name)
        local mode = lfs.symlinkattributes(dirs[name], "mode")
        if mode and mode ~= "directory" then return false end
    end
    if not _Recover(context.root, dirs) then return false end
    local old, retired, installedRevision
    if lfs.attributes(dirs.active) then
        old, installedRevision = _ReadOwners(context.root, dirs.active)
    else
        old, retired = _Import(context, base)
    end
    if not old then return false end
    -- A crash after publishing files but before saving the project INI
    -- leaves different revisions. Rebuild from the saved selections.
    local revision = tonumber(context:Get("project", "Localisation", "Revision", "0")) or 0
    local plan, active = _Plan(context, selected, force, old, installedRevision ~= revision)
    if not plan then return false end
    if not next(plan) then
        LOCALISATION_PACKAGES = active
        return true, false
    end
    local temporary = {}
    local ok, success = pcall(function()
        local records = _Stage(context, plan, old, temporary)
        if not records or not _Install(context.root, dirs, records, old, revision + 1) then return false end
        for _, folder in ipairs(retired or {}) do _Clear(folder) end
        for _, which in ipairs(scopes) do
            local item = plan[which]
            if item then
                local key = keys[which]
                if which ~= "shared" and
                    (not context:Set("project", "Localisation", key, item.name) or
                     not context:Set("project", "Localisation", "Applied"..key.."Hash", item.hash)) then
                    return false
                end
                if not context:Set("project", "Localisation", "Applied"..key, item.name) then return false end
            end
        end
        -- A single revision invalidates optional mod overlays for the whole change.
        return context:Set("project", "Localisation", "Revision", revision + 1)
    end)
    for _, stage in ipairs(temporary) do _Clear(stage) end
    if not _Recover(context.root, dirs) then return false end
    if not ok then AL_print(tostring(success)) end
    if not ok or not success then AL_print("[Game] Failed to apply localisation.") end
    if ok and success then LOCALISATION_PACKAGES = active end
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
    local ok, success, changed = pcall(_Apply, context, {}, {mod = gameUpdate, shared = gameUpdate, updating = true})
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
