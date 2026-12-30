-- FILE:        Uninstall.lua
-- DESCRIPTION: One backup per managed game, shared by Uninstall and Autoconfig.

local join = FS.PathJoin
local function mode(path)
    return lfs.symlinkattributes(path, "mode")
end

-- Folders use the option ID in Backup. Files retain their game-relative path.
local function _Key(option)
    local settings = "al_"..GAME_CURRENT.name..".ini"
    assert(option.id:match("^[%w_-]+$"), "Invalid backup ID")
    if option.id == "settings" then
        assert(not option.file and not option.folder, "Reserved backup ID")
        return settings, "file"
    end
    if option.file then
        local key = option.file:gsub("\\", "/")
        assert(not option.folder and key:lower() ~= settings:lower() and
            not key:find('[%c:*?"<>|]'), "Invalid backup file")
        for part in (key.."/"):gmatch("(.-)/") do
            assert(part ~= "" and not part:find("[. ]$"), "Invalid backup file")
        end
        return (key:gsub("/", FS.OS_FILE_SEPARATOR)), "file"
    end
    assert(option.folder:match("^[%w_ -]+$"), "Invalid backup folder")
    return option.id, "directory"
end

-- Check each parent before looking up the next component, including on restore.
local function _Resolve(root, relative, ignoreCase)
    for part in relative:gmatch("[^/\\]+") do
        local kind = mode(root)
        assert(not kind or kind == "directory", root)
        local path = join(root, part)
        if ignoreCase and kind and not mode(path) then
            path = join(root, FS.DirectoryFindCaseInsensitive(root, part) or part)
        end
        root = path
    end
    return root
end

local function _GamePath(option, key)
    if option.id == "settings" then return INI_PATH_PROJECT end
    return _Resolve(GAME_DESTINATION_PATH, option.folder or key, true)
end

local backupPath = join("Data", "Launcher", "Backup")

local function _BackupRoot()
    return _Resolve(LAUNCHER_PATH, backupPath)
end

local function _BackupEntry(folder, option)
    local key, kind = _Key(option)
    local path = _Resolve(folder, key)
    if mode(path) == kind then return path, key end
end

function AL_AvailableBackup()
    if GAME_LAYOUT ~= "managed" then return end
    local valid, parent = pcall(_BackupRoot)
    if not valid or mode(parent) ~= "directory" then return end
    local folder = join(parent, GAME_CURRENT.name)
    if mode(folder) ~= "directory" then return end
    for _, option in ipairs(GAME_CURRENT.uninstall or {}) do
        local ok, path = pcall(_BackupEntry, folder, option)
        if ok and path then return join(backupPath, GAME_CURRENT.name) end
    end
end

-- Plan children before parents. Never descend through links or junctions.
local function _Plan(root)
    local files = {}
    local device = lfs.symlinkattributes(root, "dev")
    local function collect(path)
        local kind = mode(path)
        assert(kind == "file" or (kind == "directory" and lfs.symlinkattributes(path, "dev") == device),
            "Unsupported entry: "..path)
        if kind == "directory" then
            for _, entry in ipairs(FS.DirectoryList(path)) do
                collect(join(path, entry))
            end
        end
        files[#files + 1] = {path, kind == "directory" and lfs.rmdir or os.remove}
    end
    collect(root)
    return files
end

local function _Remove(files, progress)
    for i, file in ipairs(files) do
        local ok, err = file[2](file[1])
        if not ok then error(file[1].." - "..tostring(err), 0) end
        if progress and (i % 32 == 0 or i == #files) then
            AL.UICall(UIEVENT.PROGRESS, 0.1 + 0.9 * i / #files)
        end
    end
end

-- Publish only complete copies. Windows rename requires an absent destination.
local function _Replace(temp, dest)
    local old = dest..".old"
    local exists = mode(dest)
    if exists then
        assert(not mode(old), old)
        assert(os.rename(dest, old))
    end
    local ok, err = os.rename(temp, dest)
    if not ok then
        if exists then assert(os.rename(old, dest)) end
        error(err, 0)
    end
    if exists then _Remove(_Plan(old)) end
end

local function _Copy(src, dest, restore)
    local kind = mode(src)
    local existing = mode(dest)
    assert(not existing or existing == kind, dest)
    if kind == "directory" then
        if not existing then assert(lfs.mkdir(dest)) end
        for _, entry in ipairs(FS.DirectoryList(src)) do
            _Copy(join(src, entry), join(dest, entry), restore)
        end
    else
        assert(kind == "file", src)
        local target = restore and dest..".new" or dest
        assert(not mode(target) and FS.FileCopyTo(src, target), target)
        if restore then
            local ok, err = pcall(_Replace, target, dest)
            if not ok then
                os.remove(target)
                error(err, 0)
            end
        end
    end
end

local function _Backup(items)
    local parent = _BackupRoot()
    assert(FS.DirectoryEnsure(parent) and mode(parent) == "directory", parent)
    local folder = join(parent, GAME_CURRENT.name)
    if mode(folder) then
        assert(mode(folder) == "directory", folder)
        _Plan(folder)
    end
    local temp = folder..".new"
    assert(lfs.mkdir(temp))
    local ok, err = pcall(function()
        for _, item in ipairs(items) do
            _Copy(item.path, join(temp, item.key))
        end
        _Replace(temp, folder)
    end)
    if not ok then
        if mode(temp) == "directory" then _Remove(_Plan(temp)) end
        error(err, 0)
    end
    AL_print("[Backup] "..folder)
end

function AL_RestoreBackup()
    local relative = assert(AL_AvailableBackup(), "Backup unavailable")
    local folder = join(LAUNCHER_PATH, relative)
    assert(mode(join(LAUNCHER_PATH, GAMES_FOLDER)) == "directory" and
        mode(GAME_DESTINATION_PATH) == "directory", GAME_DESTINATION_PATH)
    _Plan(folder)
    for _, option in ipairs(GAME_CURRENT.uninstall) do
        local src, key = _BackupEntry(folder, option)
        if src then
            _Copy(src, _GamePath(option, key), true)
            if option.id == "settings" then assert(AL_InitProjectConfig()) end
        end
    end
    AL_print("[Backup] "..AL_Text("launcher", "backup.restore").." "..folder)
end

local function _Uninstall(choices)
    local options = GAME_CURRENT.uninstall or {}
    assert(choices:match("^[01]*$") and #choices == #options, "Invalid uninstall options")
    local name = MODID_NAMES[GAME_MOD_ID]
    local games = join(LAUNCHER_PATH, GAMES_FOLDER)
    local root = join(games, name)
    assert(GAME_LAYOUT == "managed" and GAME_CURRENT.layout == "managed" and
        GAME_CURRENT.name == name and GAME_DESTINATION_PATH == root and
        mode(games) == "directory" and mode(root) == "directory", "Invalid game folder")
    AL_print("[Uninstall] "..root)
    local files = _Plan(root)
    assert(GAME_CURRENT.detectInstalled(root), "Game not found in "..root)

    local items = {}
    for i, option in ipairs(options) do
        local key, kind = _Key(option)
        local path = _GamePath(option, key)
        local selected = choices:sub(i, i) == "1"
        local present = mode(path)
        if present then
            assert(present == kind, path)
            if option.id == "settings" then
                assert(path == join(LAUNCHER_PATH, key), path)
                files[#files + 1] = {path, os.remove}
            end
        end
        if selected then
            -- A fresh install may not have created the selected data yet.
            if not present or (kind == "directory" and #FS.DirectoryList(path) == 0) then
                path = _Resolve(_BackupRoot(), join(name, key))
                present = mode(path) == kind
            end
            if present then items[#items + 1] = {path = path, key = key} end
        end
    end
    if #items > 0 then _Backup(items) end
    AL.UICall(UIEVENT.PROGRESS, 0.1)
    _Remove(files, true)
end

function OnUninstall(choices)
    local success, err = pcall(_Uninstall, choices)
    if not success then AL_print("[Uninstall] "..tostring(err)) end

    local installed = {}
    for i, game in ipairs(AL_GetSelectableGames()) do
        if game ~= GAME_CURRENT and game.detectInstalled then
            local ok, found = pcall(game.detectInstalled, game.destinationPath)
            if ok and found then installed[#installed + 1] = i end
        end
    end
    AL.UICall(UIEVENT.UNINSTALL, success, installed)
end

function OnUninstallGame(index)

    local game = AL_GetSelectableGames()[index]
    if game and game ~= GAME_CURRENT and game.detectInstalled(game.destinationPath) and
        AL.SwitchGame(MODID[game.key]) then return end
    AL_print("[Uninstall] "..AL_Text("launcher", "uninstall.switchFailed"))
end
