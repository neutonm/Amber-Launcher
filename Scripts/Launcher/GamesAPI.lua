-- FILE:        GamesAPI.lua
-- DESCRIPTION: Shared game detection, copying and file normalization.

local function _RevisionPath(destination)
    return FS.PathJoin(destination, "Data", "Launcher", "Updates", ".downloaded")
end

-- Only a build installed for this exact release script is current.
-- Archives and legacy two-line markers start at build zero.
function AL_InstalledGameBuild(destination, manifest, version)
    local file = io.open(_RevisionPath(destination), "r")
    if not file then return 0 end
    local packed, build, hash = file:read("*l", "*l", "*l")
    file:close()
    local major, minor, patch = AL_ParseVersion(version)
    build = tonumber(build)
    if tonumber(packed) == major * 2^24 + minor * 2^12 + patch and
        build and build % 1 == 0 and build >= 0 and build <= 2147483647 and
        hash and AL.SHA256HashFile(manifest) == hash:lower() then
        return build
    end
    return 0
end

function AL_ClearGameRevision(destination)
    -- The bundled archive can contain the same manifest as a later update.
    local revision = _RevisionPath(destination)
    if lfs.attributes(revision) and not os.remove(revision) then
        AL_print("[Game] Failed to clear update revision: "..revision)
        return false
    end
    return true
end

local function _NormalizePaths(files)

    local result = {}
    for i, path in ipairs(files) do
        result[i] = FS.PathNormalize(path)
    end
    return result
end

function AL_DetectGameFiles(options)

    local destination = options.destination
    local files       = _NormalizePaths(options.files)
    local searchPaths = options.searchPaths or {}

    AL_print("[Game] Detecting game...")
    AL_print("[Game] Search path: "..dump(searchPaths))

    if FS.PathResolveCaseInsensitive(destination, options.exeName) then
        if FS.FilesCheck(destination, files, options.localAlternatives) then
            return destination, "local"
        end
        AL_print("[Game] Game in destination is incomplete; continuing search.")
    end

    for _, candidate in ipairs(searchPaths) do
        local path = FS.PathNormalize(candidate)
        local attr = lfs.attributes(path)
        if attr then
            local root = attr.mode == "directory" and path or FS.PathGetDirectory(path)
            if FS.PathResolveCaseInsensitive(root, options.exeName) then
                -- In-place configuration may already have converted the base game's music.
                local alternatives = root == LAUNCHER_PATH and options.localAlternatives
                if FS.FilesCheck(root, files, alternatives) then
                    AL_print("[Game] Found valid installation at "..root)
                    if alternatives then
                        for i, file in ipairs(files) do
                            if alternatives[i] and not FS.PathResolveCaseInsensitive(root, file) then
                                files[i] = FS.PathNormalize(alternatives[i])
                            end
                        end
                    end
                    return root, "external", files
                end
                AL_print("[Game] Game data files are incomplete at "..root)
            end
        end
    end

    return nil, "notfound"
end

function AL_CopyGameFiles(options)

    AL_print("[Game] Copying game from '"..options.source.."'...")
    if not FS.DirectoryEnsure(options.destination) then
        AL_print("[Game] Failed to create game directory: "..options.destination)
        return false
    end

    for i, path in ipairs(options.files) do
        local function progress(copied, size)
            AL_ConfigProgress((i - 1 + copied / math.max(size, 1)) / #options.files)
        end
        if not FS.FileCopy(options.source, options.destination, FS.PathNormalize(path), progress) then
            AL_print("[Game] Failed to copy: "..path)
            return false
        end
    end

    AL_print("[Game] Copy succeeded.")
    return true
end

-- The MM7 stereo MP3s carry the frame count in their Xing header. Include
-- the header frame itself, which the launcher also decodes to 16-bit PCM.
local function _WavSize(path, bytes)
    local file = io.open(path, "rb")
    if file then
        local header = file:read(8192) or ""
        file:close()
        local pos = header:find("Xing", 1, true) or header:find("Info", 1, true)
        if pos and pos + 11 <= #header and header:byte(pos + 7) % 2 == 1 then
            local a, b, c, d = header:byte(pos + 8, pos + 11)
            local frames = ((a * 256 + b) * 256 + c) * 256 + d
            if frames > 0 and frames < bytes / 24 then
                return 44 + (frames + 1) * 1152 * 4
            end
        end
    end
    return bytes * 12 -- allow for a 128 kbps replacement track
end

local defaultMods = {"coloredbarrels", "davidsort", "skydome", "betterwater"}

function AL_InstallDefaultMods()
    for _, id in ipairs(defaultMods) do
        if not AL_IsModActive(id) then
            local ok, err = AL_InstallMod(id)
            if not ok then AL_print("[Game] Failed to install "..id..": "..tostring(err)) end
        end
    end
end

local function _CheckSetupSpace(destination, source, files)
    -- Older launcher binaries may still be running during a script update.
    if not AL.AvailableSpace or not AL.ArchiveEntries then return true end
    local folder = destination
    while folder ~= "" and not lfs.attributes(folder, "mode") do
        folder = FS.PathGetDirectory(folder)
    end
    local available = AL.AvailableSpace(folder)
    if not available then
        AL_print("[Game] Cannot query available space at "..folder)
        return true
    end

    local MiB = 1024 * 1024
    local current, peak = 0, 0
    local planned, tracks = {}, {}
    local function size(path)
        return path and lfs.attributes(path, "size") or 0
    end
    -- A later write replaces the last planned version, not necessarily
    -- the file currently on disk. Keep the high point before any shrink.
    local function previous(relative)
        local key = relative:gsub("\\", "/"):lower()
        return planned[key] or size(FS.PathResolveCaseInsensitive(destination, relative))
    end
    local function write(relative, bytes)
        local key = relative:gsub("\\", "/"):lower()
        current = current + bytes - previous(relative)
        peak = math.max(peak, current)
        planned[key] = bytes
    end
    for _, relative in ipairs(files) do
        local path = FS.PathResolveCaseInsensitive(source, relative)
        if path then
            local bytes = size(path)
            if source ~= destination then write(relative, bytes) end
            if relative:lower():match("%.mp3$") then
                tracks[relative:gsub("\\", "/"):lower()] = _WavSize(path, bytes)
            end
        end
    end

    local archives = FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Archives")
    local amber = GAME_CURRENT.requiresMod
    for _, name in ipairs({"_mm7_grayfacePatch257.zip", amber and "_amber.zip" or "_mm7.zip"}) do
        local path = FS.PathResolveCaseInsensitive(archives, name)
        local entries = path and AL.ArchiveEntries(path)
        for _, entry in ipairs(entries or {}) do
            write(entry.path, entry.size)
            local key = entry.path:gsub("\\", "/"):lower()
            if key:match("^music/%d+%.mp3$") then
                -- Amber tracks 21-26 are 320 kbps, 44.1 kHz stereo.
                tracks[key] = math.ceil(entry.size * 176400 / 40000) + 44
            end
        end
    end

    -- MusicConversion writes the WAV before removing each MP3.
    local order = {}
    for path in pairs(tracks) do order[#order + 1] = path end
    table.sort(order, function(a, b) return a > b end)
    for _, path in ipairs(order) do
        write(path:sub(1, -4).."wav", tracks[path])
        write(path, 0)
    end

    local gamePeak = peak
    local offered = {davidsprites = true, extramapicons = amber}
    for _, id in ipairs(defaultMods) do offered[id] = true end
    for _, mod in ipairs(AL_ScanMods()) do
        if offered[mod.id] then
            for _, rule in ipairs(mod.install or {}) do
                local path = FS.PathJoin(mod.root, FS.PathNormalize(rule.src))
                if FS.IsFilePresent(path) then write(rule.dst or rule.src, size(path)) end
            end
        end
    end
    -- Language choices come later. Reserve the largest bundled choice for
    -- each scope, including the package cache and temporary rollback data.
    local function languageSpace(path)
        local total = 0
        local entries = path and AL.ArchiveEntries(path)
        for _, entry in ipairs(entries or {}) do
            -- Cache the new file, save the original and rollback snapshot,
            -- then overwrite the live file. A smaller replacement may be last.
            local old = previous(entry.path)
            total = total + entry.size + 2 * old + math.max(0, entry.size - old)
        end
        return total
    end
    local core, mod = 0, 0
    for _, locale in ipairs(GAME_LOCALES or {}) do
        core = math.max(core, languageSpace(locale.coreArchive))
        mod = math.max(mod, languageSpace(locale.modArchive))
    end
    local required = math.max(peak, current + core + mod) + 32 * MiB
    local needed, free = math.ceil(required / MiB), math.floor(available / MiB)
    AL_print(("[Game] Additional space: game peak %d MiB, with wizard options and margin %d MiB, available %d MiB at %s")
        :format(math.ceil(gamePeak / MiB), needed, free, folder))
    if available >= required then return true end
    AL.UICall(UIEVENT.MODAL_MESSAGE, AL_Text("launcher", "configSpace"):format(destination, needed, free))
    return false
end

function AL_DetectAndCopyGameFiles(options)

    if GAME_CURRENT.download then return AL_DownloadGame(true) end

    local detection = {
        destination = options.destination,
        exeName     = options.exeName,
        searchPaths = options.searchPaths,
        files       = options.files,
        localAlternatives = options.localAlternatives
    }

    while true do
        local source, location, files = AL_DetectGameFiles(detection)
        if source then
            if not _CheckSetupSpace(options.destination, source, files or options.files) then return false end
            if location == "local" then
                AL_print("[Game] No copy needed - game verified in destination folder.")
                return true
            end

            sleep(1)
            return AL_CopyGameFiles({
                source      = source,
                destination = options.destination,
                files       = files
            })
        end

        AL_print("[Game] Failed to find the game!")
        local currentDir = FS.CurrentDir()
        local response   = AL.UICall(UIEVENT.MODAL_GAMENOTFOUND)
        local restored   = lfs.chdir(currentDir)
        if not restored then
            AL_print("[Game] Failed to restore launcher directory: "..currentDir)
            return false
        end
        if not response or response.status ~= true or not response.path or response.path == "" then
            return false
        end
        detection.searchPaths = {response.path}
    end
end

function AL_VerifyGameFiles(destination, files, alternatives)

    if not FS.FilesCheck(destination, _NormalizePaths(files), alternatives) then
        AL_print("[Game] Game file verification failed!")
        return false
    end

    AL_print("[Game] Game file verification succeeded!")
    return true
end

local function _GroupNames(directory, mode)

    local groups = {}
    for _, name in ipairs(FS.DirectoryList(directory)) do
        if lfs.attributes(FS.PathJoin(directory, name), "mode") == mode then
            local key = name:lower()
            groups[key] = groups[key] or {}
            table.insert(groups[key], name)
        end
    end
    return groups
end

local function _FindVariants(names, expected, destination, mode)

    local found    = false
    local variants = {}
    for _, name in ipairs(names or {}) do
        if name == expected then
            found = true
        else
            table.insert(variants, name)
        end
    end
    -- On case-insensitive volumes DATA already resolves as Data. A rename
    -- can fail, and treating aliases as separate files risks deleting data.
    if not found and #variants == 1 and lfs.attributes(destination, "mode") == mode then
        return true, {}
    end
    return found, variants
end

local function _NormalizeFolders(directory, names)

    local groups = _GroupNames(directory, "directory")
    for _, name in ipairs(names) do
        local destination     = FS.PathJoin(directory, name)
        local found, variants = _FindVariants(groups[name:lower()], name, destination, "directory")

        if not found then
            if #variants > 0 then
                local source = FS.PathJoin(directory, variants[1])
                local ok, err = os.rename(source, destination)
                if not ok then
                    AL_print("[Game] Failed to rename folder '"..source.."': "..tostring(err))
                    return false
                end
                table.remove(variants, 1)
            elseif not FS.DirectoryEnsure(destination) then
                AL_print("[Game] Failed to create folder: "..destination)
                return false
            end
        end

        for _, variant in ipairs(variants) do
            local source = FS.PathJoin(directory, variant)
            if not FS.FilesMove(source, destination) then
                AL_print("[Game] Failed to merge folder: "..source)
                return false
            end
            if not lfs.rmdir(source) then
                AL_print("[Game] Failed to remove merged folder: "..source)
                return false
            end
        end
    end
    return true
end

local function _MoveFile(source, destination, overwrite)

    if os.rename(source, destination) then
        return true
    end
    if not overwrite then
        return false
    end

    -- Windows cannot rename over an existing file.
    local input = io.open(source, "rb")
    if not input then return false end
    local contents = input:read("*all")
    input:close()
    if not contents then return false end

    local output = io.open(destination, "wb")
    if not output then return false end
    local written = output:write(contents)
    local closed  = output:close()
    if not written or not closed then return false end

    return os.remove(source) and true or false
end

local function _NormalizeFiles(directory, names)

    local groups = _GroupNames(directory, "file")
    for _, name in ipairs(names) do
        local destination     = FS.PathJoin(directory, name)
        local found, variants = _FindVariants(groups[name:lower()], name, destination, "file")

        if not found and #variants == 0 then
            AL_print("[Game] File is missing: "..destination)
            return false
        end

        for _, variant in ipairs(variants) do
            local source = FS.PathJoin(directory, variant)
            if not _MoveFile(source, destination, found) then
                AL_print("[Game] Failed to rename file '"..source.."' to '"..destination.."'")
                return false
            end
            found = true
        end
    end
    return true
end

function AL_NormalizeGameFiles(options)

    AL_print("[Game] Merging/Renaming files...")
    if not _NormalizeFolders(options.destination, options.folderNames) or
        not _NormalizeFiles(options.destination, options.fileNames) then
        return false
    end

    AL_print("[Game] Done!")
    return true
end
