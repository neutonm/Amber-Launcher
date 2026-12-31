-- FILE:        ModalMods.lua
-- DESCRIPTION: Compatible mods, persistent options and installation.

local Localisation = require("Scripts.Launcher._modlocalisation")
local modsRoot     = FS.PathJoin("Data", "Launcher", "Mods")

local function _Serialize(t, indent)
    indent = indent or ""
    local pad, out = indent.."    ", {"{\n"}
    for k, v in pairs(t) do
        local key = type(k) == "number" and ("[%s]"):format(k) or ("[%q]"):format(k)
        local value = type(v) == "table" and _Serialize(v, pad) or
            type(v) == "string" and ("%q"):format(v) or tostring(v)
        out[#out + 1] = pad..key.." = "..value..",\n"
    end
    out[#out + 1] = indent.."}"
    return table.concat(out)
end

local function _TablesEqual(a, b)
    for k, v in pairs(a) do
        if type(v) == "table" then
            if type(b[k]) ~= "table" or not _TablesEqual(v, b[k]) then return false end
        elseif b[k] ~= v then
            return false
        end
    end
    for k in pairs(b) do
        if a[k] == nil then return false end
    end
    return true
end

local function _LoadTable(path)
    if path and FS.IsFilePresent(path) then
        local ok, values = pcall(dofile, path)
        if ok and type(values) == "table" then return values end
    end
    return {}
end

local function _SaveTable(path, values)
    if not FS.DirectoryEnsure(FS.PathGetDirectory(path)) then return nil, "Cannot create settings directory" end
    local file, err = io.open(path, "w")
    if not file then return nil, err end
    local written, writeError = file:write("return ", _Serialize(values))
    local closed, closeError = file:close()
    if not written or not closed then return nil, writeError or closeError end
    return true
end

local function _SettingsPath(id, kind)
    return FS.PathJoin(GAME_DESTINATION_PATH, "Scripts", "ModSettings", id.."_"..(kind or "settings")..".lua")
end

local function _GetCompatibleGames(manifest)
    if manifest.games ~= nil then return manifest.games end
    if type(manifest.game) == "string" then
        for key, id in pairs(MODID) do
            if id > MODID.NULL and id < MODID.MAX and
                (manifest.game == key or manifest.game == MODID_NAMES[id]) then return {key} end
        end
    end
end

local modTags = {
    category = {gameplay = true, balance = true, visual = true, interface = true, audio = true,
        content = true, maps = true, ai = true, fixes = true, qol = true, locale = true},
    impact   = {minor = true, major = true, overhaul = true}
}

local function _ModTags(mod)
    local names = {}
    local categories = type(mod.category) == "table" and mod.category or {mod.category}
    for _, id in ipairs(categories) do
        if modTags.category[id] then
            names[#names + 1] = AL_Text("launcher", "mods.category."..id)
        else
            AL_print("[Mods] "..mod.id..": unknown category "..tostring(id))
        end
    end
    local text = table.concat(names, ", ")
    if modTags.impact[mod.impact] then
        local impact = AL_Text("launcher", "mods.impact."..mod.impact)
        text = text == "" and impact or text.." · "..impact
    elseif mod.impact ~= nil then
        AL_print("[Mods] "..mod.id..": unknown impact "..tostring(mod.impact))
    end
    return text
end

function AL_ScanMods()
    local list = {}
    if GAME_CURRENT == GAME_NULL or not FS.IsFilePresent(modsRoot) then return list end
    local languages = AL_ContentLanguages()
    for _, dir in ipairs(FS.DirectoryList(modsRoot) or {}) do
        local path = FS.PathJoin(modsRoot, dir, "manifest.lua")
        if FS.IsFilePresent(path) then
            local directory = FS.PathJoin(modsRoot, dir)
            local chunk = loadfile(path)
            local ok, manifest = false, nil
            if chunk then
                ok, manifest = pcall(chunk, {languages = languages,
                    text = function(key, fallback) return AL_Text(directory, key, fallback) end})
            end
            if ok and type(manifest) == "table" and AL_IsGameCompatible(_GetCompatibleGames(manifest)) then
                manifest.games = _GetCompatibleGames(manifest)
                manifest.id    = manifest.id or dir
                if manifest.download == nil then manifest.download = true end
                if type(manifest.id) == "string" and manifest.id:match("^[%w_-]+$") then
                    manifest.root       = FS.PathJoin(modsRoot, dir)
                    manifest.preview    = FS.PathJoin(manifest.root, "preview.jpg")
                    list[#list + 1]      = manifest
                end
            end
        end
    end
    table.sort(list, function(a, b) return a.id < b.id end)
    local positions = {}
    for i, mod in ipairs(list) do mod.defaultOrder = i end
    for i, id in ipairs(_LoadTable(FS.PathJoin(FS.PathGetDirectory(MOD_ACTIVE_PATH), "_order.lua"))) do
        positions[id] = i
    end
    table.sort(list, function(a, b)
        local first, second = positions[a.id] or math.huge, positions[b.id] or math.huge
        return first < second or first == second and a.defaultOrder < b.defaultOrder
    end)
    return list
end

local function _FindMod(id, mods)
    assert(type(id) == "string", "modId must be a string")
    for _, mod in ipairs(mods or AL_ScanMods()) do
        if mod.id == id then return mod end
    end
    return nil, "Unknown or incompatible mod: "..id
end

local function _DownloadManifest(mod)
    return type(mod.download) == "string" and mod.download or
        FS.PathJoin("Mods", mod.id, mod.id.."_manifest.json")
end

local function _Downloaded(mod)
    if not mod.download then return true end
    local file = io.open(FS.PathJoin(mod.root, ".downloaded"), "r")
    local stamp
    if file then
        stamp = file:read("*a")
        file:close()
        if stamp ~= tostring(mod.version or "").."\n".._DownloadManifest(mod) then return false, nil, true end
    elseif not (mod.install and mod.install[1]) then
        return false
    end
    for _, rule in ipairs(mod.install or {}) do
        local path = FS.PathResolveCaseInsensitive(mod.root, rule.src)
        if not path or lfs.attributes(path, "mode") ~= "file" then return false end
    end
    return true, stamp
end

function AL_HasModUpdates()
    for _, mod in ipairs(AL_ScanMods()) do
        local _, _, update = _Downloaded(mod)
        if update then return true end
    end
    return false
end

local function _WidgetValue(option, value)
    if option.type == UIWIDGET.CHECKBOX then
        if type(value) == "boolean" then return value and 1 or 0 end
    elseif option.type == UIWIDGET.KEY then
        if AL_ValidateOptionValue(option, value) then return value end
    elseif option.type == UIWIDGET.EDIT then
        if type(value) == "string" then return value end
    elseif option.type == UIWIDGET.LISTBOX then
        if type(value) ~= "table" then return nil end
        local bits, selected = 0, {}
        for _, item in ipairs(value) do selected[item] = true end
        for i, choice in ipairs(option.values or option.optTitle or {}) do
            if selected[choice] then
                bits = bits + 2^(i - 1)
                selected[choice] = nil
            end
        end
        if next(selected) then return nil end
        return bits
    else
        for i, choice in ipairs(option.values or option.optTitle or {}) do
            if choice == value then return i - 1 end
        end
    end
end

local function _RuntimeValue(option, value)
    if option.type == UIWIDGET.LINE then return nil end
    if option.type == UIWIDGET.CHECKBOX then return value == 1 end
    if option.type == UIWIDGET.EDIT or option.type == UIWIDGET.KEY then return value end
    local choices = option.values or option.optTitle
    if option.type == UIWIDGET.LISTBOX then
        local selected = {}
        for i, choice in ipairs(choices) do
            if math.floor(value / 2^(i - 1)) % 2 == 1 then selected[#selected + 1] = choice end
        end
        return selected
    end
    return choices[value + 1]
end

local function _Options(mod, overrides, saved)
    local values = {}
    for _, option in ipairs(mod.options or {}) do
        local value = overrides and overrides[option.id]
        if value == nil then value = saved[option.id] end
        if option.type == UIWIDGET.LINE then value = nil end
        local widget = _WidgetValue(option, value)
        if widget == nil then widget = _WidgetValue(option, option.default) end
        assert(AL_ValidateOptionValue(option, widget, option.optTitle), "Invalid mod option: "..tostring(option.id))
        assert(not option.values or option.optTitle and #option.values == #option.optTitle,
            "Option labels and values must match")
        values[option.id] = _RuntimeValue(option, widget)
    end
    return values
end

local function _ActiveIndex(active, id)
    for i, installed in ipairs(active) do
        if installed == id then return i end
    end
end

local function _RelativePath(path)
    if type(path) ~= "string" or path:find(":", 1, true) or path:match("^[/\\]") then
        return nil, AL_Text("launcher", "mods.exclusive.path"):format(tostring(path))
    end
    local parts = {}
    for part in path:gmatch("[^/\\]+") do
        if part == ".." then
            return nil, AL_Text("launcher", "mods.exclusive.path"):format(path)
        end
        if part ~= "." then parts[#parts + 1] = part end
    end
    if #parts == 0 then return nil, AL_Text("launcher", "mods.exclusive.path"):format(path) end
    return table.concat(parts, "/")
end

local function _BackupRoot(mod)
    return FS.PathJoin(FS.PathGetDirectory(MOD_ACTIVE_PATH), "_backup", mod.id)
end

local function _LoadBackups(mod)
    local path = _SettingsPath(mod.id, "backup")
    if not FS.IsFilePresent(path) then return {} end
    local ok, records = pcall(dofile, path)
    if ok and type(records) == "table" then
        for key, record in pairs(records) do
            local relative = type(record) == "table" and _RelativePath(record.path)
            if not relative or relative:lower() ~= key or type(record.existed) ~= "boolean" then
                ok = false
                break
            end
        end
    else
        ok = false
    end
    if not ok then return nil, AL_Text("launcher", "mods.backup.read"):format(path) end
    return records
end

local function _ExclusiveFiles(mod, records)
    local files = {}
    if mod.exclusive ~= nil and type(mod.exclusive) ~= "table" then
        return nil, AL_Text("launcher", "mods.exclusive.path"):format(tostring(mod.exclusive))
    end
    for _, path in ipairs(mod.exclusive or {}) do
        local relative, err = _RelativePath(path)
        if not relative then return nil, err end
        files[relative:lower()] = relative
    end
    for key, record in pairs(records) do files[key] = record.path end
    return files
end

local function _CheckOwner(mod, relative, owners)
    local key = relative:lower()
    for path, owner in pairs(owners) do
        if owner ~= mod.id and (path == key or path:sub(1, #key + 1) == key.."/" or
            key:sub(1, #path + 1) == path.."/") then
            return nil, AL_Text("launcher", "mods.exclusive.conflict"):format(relative, owner, mod.id)
        end
    end
    return true
end

local function _ExclusiveOwners(mods, active)
    local owners = {["data/launcher/mods/_backup"] = "[Launcher]"}
    owners["scripts/modules/modapi.lua"] = "[Launcher]"
    local byID = {}
    for _, mod in ipairs(mods) do
        byID[mod.id] = mod
        owners["scripts/modsettings/"..mod.id:lower().."_backup.lua"] = "[Launcher]"
        if mod.localisation then
            owners["scripts/modsettings/"..mod.id:lower().."_text.lua"] = "[Launcher]"
        end
    end
    for _, id in ipairs(active) do
        local mod = byID[id] or {id = id}
        owners["scripts/modsettings/"..id:lower().."_backup.lua"] = "[Launcher]"
        local records, err = _LoadBackups(mod)
        if not records then return nil, err end
        local files
        files, err = _ExclusiveFiles(mod, records)
        if not files then return nil, err end
        for key, relative in pairs(files) do
            local ok
            ok, err = _CheckOwner(mod, relative, owners)
            if not ok then return nil, err end
            owners[key] = mod.id
        end
    end
    for _, mod in ipairs(mods) do
        if _ActiveIndex(active, mod.id) then
            for _, rule in ipairs(mod.install or {}) do
                local relative, err = _RelativePath(rule.dst or rule.src)
                if not relative then return nil, err end
                local ok
                ok, err = _CheckOwner(mod, relative, owners)
                if not ok then return nil, err end
            end
        end
    end
    return owners
end

local function _CopyFile(source, destination)
    if lfs.attributes(source, "mode") ~= "file" then return nil, "Cannot copy: "..source end
    if lfs.attributes(source, "size") == lfs.attributes(destination, "size") then
        local hash = AL.SHA256HashFile(source)
        if hash and hash == AL.SHA256HashFile(destination) then return true, nil, false end
    end
    if not FS.DirectoryEnsure(FS.PathGetDirectory(destination)) then return nil, "Cannot create directory: "..destination end
    local input, err = io.open(source, "rb")
    if not input then return nil, err end
    local output, openError = io.open(destination, "wb")
    if not output then input:close(); return nil, openError end
    local success = true
    while true do
        local chunk, readError = input:read(65536)
        if not chunk then success = readError == nil; break end
        if not output:write(chunk) then success = false; break end
    end
    local readClosed, writeClosed = input:close(), output:close()
    if not success or not readClosed or not writeClosed then return nil, "Cannot copy: "..destination end
    return true, nil, true
end

local function _BackupFiles(mod, records, installed)
    local files, err = _ExclusiveFiles(mod, records)
    if not files then return nil, err end
    for key, relative in pairs(files) do
        local record = records[key]
        local backup = FS.PathJoin(_BackupRoot(mod), FS.PathNormalize(relative))
        if record then
            if record.existed and lfs.attributes(backup, "mode") ~= "file" then
                return nil, AL_Text("launcher", "mods.backup.missing"):format(backup)
            end
        else
            if installed then
                return nil, AL_Text("launcher", "mods.backup.installed"):format(relative)
            end
            if FS.PathResolveCaseInsensitive(_BackupRoot(mod), relative) then
                return nil, AL_Text("launcher", "mods.backup.failed"):format(relative)
            end
            local original = FS.PathResolveCaseInsensitive(GAME_DESTINATION_PATH, relative)
            if original then
                relative = original:sub(#GAME_DESTINATION_PATH + 2):gsub("\\", "/")
                backup = FS.PathJoin(_BackupRoot(mod), FS.PathNormalize(relative))
                if lfs.attributes(original, "mode") ~= "file" then
                    return nil, AL_Text("launcher", "mods.backup.failed"):format(relative)
                end
                if not _CopyFile(original, backup) then
                    os.remove(backup)
                    return nil, AL_Text("launcher", "mods.backup.failed"):format(relative)
                end
            end
            records[key] = {path = relative, existed = original and true or false}
            local saved
            saved, err = _SaveTable(_SettingsPath(mod.id, "backup"), records)
            if not saved then return nil, err end
        end
    end
    return true
end

local function _CopyRule(mod, rule, owners)
    local relative, err = _RelativePath(rule.dst or rule.src)
    if not relative then return nil, err end
    local ok
    ok, err = _CheckOwner(mod, relative, owners)
    if not ok then return nil, err end
    local source = FS.PathResolveCaseInsensitive(mod.root, assert(rule.src, "Install rule needs src"))
    local destination = FS.PathResolveCaseInsensitive(GAME_DESTINATION_PATH, relative) or
        FS.PathJoin(GAME_DESTINATION_PATH, FS.PathNormalize(relative))
    if not source then return nil, "Source missing: "..rule.src end
    local copied
    ok, err, copied = _CopyFile(source, destination)
    if not ok then return nil, err end
    if copied then AL_print("[Mods] "..mod.id..": Copied "..relative) end
    return true
end

local function _Delete(mod, relative, owners)
    local err
    relative, err = _RelativePath(relative)
    if not relative then return nil, err end
    local ok
    ok, err = _CheckOwner(mod, relative, owners)
    if not ok then return nil, err end
    local path = FS.PathResolveCaseInsensitive(GAME_DESTINATION_PATH, relative)
    if not path then return true end
    if not FS.PathDelete(path) then return nil, "Cannot remove: "..relative end
    return true
end

local function _RestoreFiles(mod, records, owners)
    for _, record in pairs(records) do
        local destination = FS.PathResolveCaseInsensitive(GAME_DESTINATION_PATH, record.path) or
            FS.PathJoin(GAME_DESTINATION_PATH, FS.PathNormalize(record.path))
        local ok, err = _CheckOwner(mod, record.path, owners)
        if not ok then return nil, err end
        if record.existed then
            ok = _CopyFile(FS.PathJoin(_BackupRoot(mod), FS.PathNormalize(record.path)), destination)
        else
            ok = _Delete(mod, record.path, owners)
        end
        if not ok then return nil, AL_Text("launcher", "mods.backup.restore"):format(record.path) end
    end
    return true
end

local function _ClearBackups(mod, records)
    if next(records) == nil then return true end
    for _, path in ipairs({_BackupRoot(mod), _SettingsPath(mod.id, "backup")}) do
        if FS.IsFilePresent(path) and not FS.PathDelete(path) then
            return nil, AL_Text("launcher", "mods.backup.cleanup"):format(path)
        end
    end
    return true
end

local function _MakeCtx(mod, options, previous, force, languages, previousLanguages, owners)
    local context = {FS = FS, gameRoot = GAME_DESTINATION_PATH, modRoot = mod.root,
                     options = options, previous = previous or {}, force = force or false,
                     languages = languages, previousLanguages = previousLanguages}
    context.log = function(message) AL_print("[Mods] "..mod.id..": "..tostring(message)) end
    context.copy = function(src, dst)
        local ok, err = _CopyRule(mod, {src = src, dst = dst}, owners)
        if not ok then context.error = err end
        return ok, err
    end
    context.remove = function(path)
        local ok, err = _Delete(mod, path, owners)
        if not ok then context.error = err end
        return ok, err
    end
    return context
end

local function _CallHook(mod, name, context)
    if type(mod[name]) ~= "function" then return true end
    local ok, result, err = pcall(mod[name], context)
    if not ok then return nil, result end
    if result == false or (result == nil and err ~= nil) or context.error then return nil, context.error or err or (mod.id..": "..name.." failed") end
    return true
end

local function _InstallManifest(mod, context, owners)
    for _, rule in ipairs(mod.install or {}) do
        if not rule.option or context.options[rule.option] then
            local ok, err = _CopyRule(mod, rule, owners)
            if not ok then return nil, err end
        end
    end
    local ok, err = _CallHook(mod, "onInstall", context)
    if not ok then return nil, err end
    return _CallHook(mod, "onApply", context)
end

local function _UninstallManifest(mod, context, records, owners)
    local ok, err = _CallHook(mod, "onUninstall", context)
    if not ok then return nil, err end
    for _, rule in ipairs(mod.install or {}) do
        local relative
        relative, err = _RelativePath(rule.dst or rule.src)
        if not relative then return nil, err end
        if rule.autoclear and not records[relative:lower()] then
            ok, err = _Delete(mod, relative, owners)
            if not ok then return nil, err end
        end
    end
    return _RestoreFiles(mod, records, owners)
end

function AL_LoadActiveMods()
    return _LoadTable(MOD_ACTIVE_PATH)
end

-- Only replace the known pre-bindings module (LF or CRLF). Game updates
-- and manual installations may supply their own newer copy.
local legacyModAPI = {
    ["30cce6b6154959cf229f78804b7039ae0012bc8f0a44f9e1f8d8ec8c4e875e13"] = true,
    ["edbd7d22d6ee2ba6e257126501d70656db63665e85dbccb8579f428e88d4cbc9"] = true,
}

local function _EnsureModAPI()
    local source = FS.PathJoin("Data", "Launcher", "Modules", "ModAPI.lua")
    local target = FS.PathResolveCaseInsensitive(GAME_DESTINATION_PATH, "Scripts/Modules/ModAPI.lua")
    if not target then
        target = FS.PathJoin(GAME_DESTINATION_PATH, "Scripts", "Modules", "ModAPI.lua")
        if not FS.FileCopyTo(source, target) then return nil, "Cannot install "..target end
        return true
    end
    if not AL.SHA256HashFile or not legacyModAPI[AL.SHA256HashFile(target)] then return true end

    local backup = target..".previous"
    if FS.IsFilePresent(backup) or not os.rename(target, backup) then return nil, "Cannot back up "..target end
    if not FS.FileCopyTo(source, target) then
        local restored, err = os.rename(backup, target)
        return nil, restored and "Cannot update "..target or err
    end
    return os.remove(backup)
end

local function _SyncModText(mod, active, content)
    local path = _SettingsPath(mod.id, "text")
    if not active then
        if FS.IsFilePresent(path) then return os.remove(path) end
        return true
    end
    local catalogue = Localisation.Catalogue(mod, content)
    if _TablesEqual(_LoadTable(path), catalogue) then return true end
    return _SaveTable(path, catalogue)
end

local function _ChangeMod(mod, enabled, overrides, force, active, mods, request)
    request                   = request or {}
    local path                = _SettingsPath(mod.id)
    local saved               = _LoadTable(path)
    local previous            = _Options(mod, nil, saved)
    local values              = overrides and _Options(mod, overrides, saved) or previous
    local index               = _ActiveIndex(active, mod.id)
    local changed             = enabled ~= nil and enabled ~= (index ~= nil)
    local ready, stamp        = _Downloaded(mod)
    local downloadChanged     = stamp ~= nil and _LoadTable(_SettingsPath(mod.id, "download")).stamp ~= stamp
    if request.languageOnly and (not ready or downloadChanged) then return true end
    local willBeActive        = enabled == true or (enabled == nil and index ~= nil)
    if willBeActive and not ready then
        return nil, AL_Text("launcher", "mods.download.required")
    end
    force                     = force or downloadChanged
    local languages, revision = AL_ContentLanguages()
    local localePath          = _SettingsPath(mod.id, "languages")
    local previousLanguages   = _LoadTable(localePath)
    local content             = {core = languages.core, mod = languages.mod, revision = revision}
    if not willBeActive then
        -- Preserve the last applied game languages when editing an inactive mod.
        content = {core = previousLanguages.core, mod = previousLanguages.mod, revision = previousLanguages.revision}
    end
    if mod.localisation then
        local selection = request.selection or previousLanguages.selection
        if selection ~= "auto" then content.selection = selection end
    end
    local planned             = {}
    for _, id in ipairs(active) do
        if id ~= mod.id or enabled ~= false then planned[#planned + 1] = id end
    end
    if enabled and not index then planned[#planned + 1] = mod.id end
    local owners, err = _ExclusiveOwners(mods or AL_ScanMods(), planned)
    if not owners then return nil, err end
    if willBeActive then
        local installed, apiError = _EnsureModAPI()
        if not installed then return nil, apiError end
    end
    local records
    records, err = _LoadBackups(mod)
    if not records then return nil, err end
    if enabled or index then
        local backedUp
        backedUp, err = _BackupFiles(mod, records, index ~= nil)
        if not backedUp then return nil, err end
    end
    local context             = _MakeCtx(mod, values, previous, enabled ~= false and (changed or force), languages, previousLanguages, owners)
    local function failed(reason)
        if enabled and not index then
            local restored, restoreError = _RestoreFiles(mod, records, owners)
            if not restored then return nil, restoreError end
            local cleared, clearError = _ClearBackups(mod, records)
            if not cleared then return nil, clearError end
        end
        return nil, reason
    end
    local ok, err             = true
    if willBeActive and (changed or force) then
        ok, err = _InstallManifest(mod, context, owners)
    elseif changed then
        context.options = previous
        ok, err = _UninstallManifest(mod, context, records, owners)
    elseif index and (not _TablesEqual(previous, values) or previousLanguages.core ~= content.core or
                      previousLanguages.mod ~= content.mod or previousLanguages.revision ~= content.revision) then
        ok, err = _CallHook(mod, "onApply", context)
    end
    if not ok then return failed(err) end
    if #(mod.options or {}) > 0 and not _TablesEqual(saved, values) then
        ok, err = _SaveTable(path, values)
        if not ok then return failed(err) end
    end
    if mod.localisation and (willBeActive or changed) then
        ok, err = _SyncModText(mod, willBeActive, content)
        if not ok then return failed(err) end
    end
    if not _TablesEqual(previousLanguages, content) then
        ok, err = _SaveTable(localePath, content)
        if not ok then return failed(err) end
    end
    if downloadChanged and willBeActive then
        ok, err = _SaveTable(_SettingsPath(mod.id, "download"), {stamp = stamp})
        if not ok then return failed(err) end
    end
    if changed then
        if not enabled then
            ok, err = _ClearBackups(mod, records)
            if not ok then return nil, err end
        end
        if enabled then active[#active + 1] = mod.id else table.remove(active, index) end
        ok, err = _SaveTable(MOD_ACTIVE_PATH, active)
        if not ok then return failed(err) end
    end
    return true
end

local function _UpdateMod(id, enabled, overrides, force)
    local mods = AL_ScanMods()
    local mod, err = _FindMod(id, mods)
    if not mod then return nil, err end
    return _ChangeMod(mod, enabled, overrides, force, AL_LoadActiveMods(), mods)
end

function AL_IsModActive(id)
    return _FindMod(id) ~= nil and _ActiveIndex(AL_LoadActiveMods(), id) ~= nil
end

function AL_LoadModOptions(id)
    local mod, err = _FindMod(id)
    if not mod then return nil, err end
    return _Options(mod, nil, _LoadTable(_SettingsPath(id)))
end

function AL_SetModOptions(id, overrides)
    return _UpdateMod(id, nil, overrides)
end

function AL_InstallMod(id, overrides)
    return _UpdateMod(id, true, overrides)
end

function AL_UninstallMod(id, overrides)
    return _UpdateMod(id, false, overrides)
end

function AL_ReinstallMod(id, overrides)
    return _UpdateMod(id, true, overrides, true)
end

function AL_SyncModLanguages()
    local active = AL_LoadActiveMods()
    if #active == 0 then return true end
    local mods = AL_ScanMods()
    for _, mod in ipairs(mods) do
        if _ActiveIndex(active, mod.id) then
            local ok, err = _ChangeMod(mod, nil, nil, false, active, mods, {languageOnly = true})
            if not ok then AL_print("[Mods] "..mod.id..": "..tostring(err)); return false end
        end
    end
    return true
end

local function _ReadmePath(root)

    for _, relative in ipairs({FS.PathJoin("Locales", AL_UILanguage(), "readme.txt"), "readme.txt"}) do
        local path = FS.PathResolveCaseInsensitive(root, relative)
        if path and lfs.attributes(path, "mode") == "file" then
            return path
        end
    end
end

function ModalShowModManager()
    if GAME_CURRENT == GAME_NULL then return false end
    local game   = GAME_CURRENT
    local mods   = AL_ScanMods()
    local active = AL_LoadActiveMods()
    local prepared, available = {}, {}
    local ok, err = pcall(function()
        for _, mod in ipairs(mods) do
            local values                    = _Options(mod, nil, _LoadTable(_SettingsPath(mod.id)))
            local form, displayed           = AL_BuildOptions(mod.options or {}, values, _WidgetValue, mod.root)
            local saved                     = mod.localisation and _LoadTable(_SettingsPath(mod.id, "languages")).selection
            local readLanguage              = Localisation.AddSelector(mod, form, saved)
            local downloaded, stamp, update = _Downloaded(mod)
            local activeMod                 = _ActiveIndex(active, mod.id) ~= nil
            prepared[mod.id]                = {mod = mod, values = values, original = _Options(mod, nil, values),
                                              displayed = displayed, readLanguage = readLanguage}
            available[#available + 1] = {
                id = mod.id, root = mod.root, name = AL_Text(mod.root, "name", mod.name or mod.id),
                version = tostring(mod.version or ""), tags = _ModTags(mod),
                author = mod.author or "", description = AL_Text(mod.root, "description", mod.description or ""),
                website = mod.website or "", preview = mod.preview, settings = form,
                readme = _ReadmePath(mod.root),
                download = mod.download and _DownloadManifest(mod) or "",
                downloaded = downloaded, update = update == true,
                contentChanged = activeMod and stamp ~= nil and
                    _LoadTable(_SettingsPath(mod.id, "download")).stamp ~= stamp,
                defaultOrder = mod.defaultOrder,
                active = activeMod
            }
        end
    end)
    if not ok then
        AL.UICall(UIEVENT.MODAL_MESSAGE, AL_Text("launcher", "mods.settings.read").."\n\n"..tostring(err))
        return false
    end
    local response = AL.UICall(UIEVENT.MODAL_MODS, available)
    AL_RefreshUI()
    if not response or not response.status or GAME_CURRENT ~= game then return false end
    ok, err = pcall(function()
        for _, mod in ipairs(mods) do
            local values = response.options and response.options[mod.id]
            if values then
                prepared[mod.id].selection = prepared[mod.id].readLanguage(values)
                local widgetValues         = AL_ReadOptionValues(prepared[mod.id].displayed, values)
                for _, shown in ipairs(prepared[mod.id].displayed) do
                    local option = shown.definition
                    prepared[mod.id].values[option.id] = _RuntimeValue(option, widgetValues[option.id])
                end
            end
        end
        local ordered, seen = {}, {}
        assert(type(response.order) == "table" and #response.order == #mods, "Invalid mod order")
        for _, id in ipairs(response.order) do
            assert(prepared[id] and not seen[id], "Invalid mod order")
            seen[id] = true
            ordered[#ordered + 1] = prepared[id].mod
        end
        local enabled = {}
        for _, mod in ipairs(ordered) do
            if response.active[mod.id] then
                enabled[#enabled + 1] = mod.id
            end
        end
        for _, id in ipairs(active) do
            if not prepared[id] then enabled[#enabled + 1] = id end
        end
        local previousIndex = {}
        for i, id in ipairs(active) do previousIndex[id] = i end
        local owners, conflict = _ExclusiveOwners(ordered, enabled)
        assert(owners, conflict)
        local byPath, lastIndex, reapply, pending = {}, {}, {}, {}
        local function enqueue(mod)
            if reapply[mod.id] then return end
            reapply[mod.id] = true
            pending[#pending + 1] = mod
        end
        for _, mod in ipairs(ordered) do
            if response.active[mod.id] then
                local entry               = prepared[mod.id]
                local _, stamp = _Downloaded(mod)
                if not previousIndex[mod.id] or not _TablesEqual(entry.original, entry.values) or
                    (stamp and stamp ~= _LoadTable(_SettingsPath(mod.id, "download")).stamp) then
                    enqueue(mod)
                end
                for _, rule in ipairs(mod.install or {}) do
                    local key = _RelativePath(rule.dst or rule.src):lower()
                    byPath[key] = byPath[key] or {}
                    table.insert(byPath[key], mod)
                    -- Only relative order among writers of the same file matters.
                    local index = previousIndex[mod.id]
                    if index then
                        if lastIndex[key] and index < lastIndex[key] then enqueue(mod) end
                        lastIndex[key] = index
                    end
                end
            elseif previousIndex[mod.id] then
                -- Uninstall can remove a file still supplied by another mod.
                enqueue(mod)
            end
        end
        -- Reapply overlapping install rules in the player's load order.
        for _, mod in ipairs(pending) do
            for _, rule in ipairs(mod.install or {}) do
                local key = _RelativePath(rule.dst or rule.src):lower()
                for _, other in ipairs(byPath[key] or {}) do
                    enqueue(other)
                end
            end
        end
        for _, mod in ipairs(ordered) do
            if response.active[mod.id] == false then
                local entry               = prepared[mod.id]
                local applied, applyError = _ChangeMod(mod, false, entry.values, false, active, mods, {selection = entry.selection})
                if not applied then error(mod.id..": "..tostring(applyError)) end
            end
        end
        for _, mod in ipairs(ordered) do
            if response.active[mod.id] then
                local entry               = prepared[mod.id]
                local applied, applyError = _ChangeMod(mod, true, entry.values, reapply[mod.id], active, mods, {selection = entry.selection})
                if not applied then error(mod.id..": "..tostring(applyError)) end
            end
        end
        local saved, saveError = _SaveTable(MOD_ACTIVE_PATH, enabled)
        assert(saved, saveError)
        saved, saveError = _SaveTable(FS.PathJoin(FS.PathGetDirectory(MOD_ACTIVE_PATH), "_order.lua"), response.order)
        assert(saved, saveError)
    end)
    if not ok then
        AL_print("[Mods] "..tostring(err))
        AL.UICall(UIEVENT.MODAL_MESSAGE, AL_Text("launcher", "mods.settings.apply").."\n\n"..tostring(err))
    end
    return ok
end

local function _ShowModsInfo()
    local image = FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Assets", "autoconfig-mods.png")
    AL.UICall(UIEVENT.MODAL_TWEAKER, {{
        tag       = "mods",
        info      = AL_Text("launcher", "wizard.mods.info"),
        imagePath = FS.IsFilePresent(image) and image or nil
    }})
    return true
end

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA and gameID ~= MODID.MM7 then return end
    AL.CommandAdd("ModsInfo", _ShowModsInfo, -35)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA and gameID ~= MODID.MM7 then return end
    AL.CommandRemove("ModsInfo")
end
