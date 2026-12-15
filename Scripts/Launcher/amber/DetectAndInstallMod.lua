-- FILE:        DetectAndInstallMod.lua

local function _RevisionPath(destination)
    return FS.PathJoin(destination, "Data", "Launcher", "Updates", ".downloaded")
end

local function _InstalledRevision(destination, manifest, version)
    local file = io.open(_RevisionPath(destination), "r")
    if not file then return version end
    local packed, hash = file:read("*l", "*l")
    file:close()
    packed = tonumber(packed)
    local major, minor, patch = AL_ParseVersion(version)
    if packed and packed % 1 == 0 and packed <= 2147483647 and
        packed > major * 2^24 + minor * 2^12 + patch and hash and
        AL.SHA256HashFile(manifest) == hash:lower() then
        return ("v%d.%d.%d"):format(math.floor(packed / 2^24), math.floor(packed / 2^12) % 4096, packed % 4096)
    end
    return version
end

local function _DetectMod(destination)

    local manifest = FS.PathResolveCaseInsensitive(destination, "Scripts/manifest.lua")
    if manifest then
        local ok, info = pcall(dofile, manifest)
        if ok and type(info) == "table" and info.name == "Amber Island" and
            type(info.version) == "string" then
            local version = _InstalledRevision(destination, manifest, info.version)
            AL_print("[Game] Detected Amber Island "..version)
            if version ~= info.version then return true, version end
            return true, version, info.updated
        end
    end

    local legacy = FS.PathResolveCaseInsensitive(destination, "Scripts/General/Mod.lua")
    local attr   = legacy and lfs.attributes(legacy)
    if not attr or attr.mode ~= "file" then return false end
    return true, attr.size > 4 * 1024 and "1.0.0" or "0.0.0"
end

local function InstallMod(destinationFolder)

    local archivesDir   = FS.PathJoin("Data", "Launcher", "Archives")
    local patchZipName  = "_mm7_grayfacePatch257.zip"
    local modZipName    = "_amber.zip"
    local patchZip      = FS.PathResolveCaseInsensitive(archivesDir, patchZipName)
    local modZip        = FS.PathResolveCaseInsensitive(archivesDir, modZipName)

    if not patchZip then
        AL_print('[Game] Failed to find archive: ' .. FS.PathJoin(archivesDir, patchZipName))
        return false
    end
    if not modZip then
        AL_print('[Game] Failed to find archive: ' .. FS.PathJoin(archivesDir, modZipName))
        return false
    end

    if not AL.ArchiveExtract(patchZip, destinationFolder) then
        AL_print("[Game] Failed to extract "..patchZipName)
        return false
    end
    -- The bundled archive can contain the same manifest as a later update.
    local revision = _RevisionPath(destinationFolder)
    if lfs.attributes(revision) and not os.remove(revision) then
        AL_print("[Game] Failed to clear update revision: "..revision)
        return false
    end
    if not AL.ArchiveExtract(modZip, destinationFolder) then
        AL_print("[Game] Failed to extract "..modZipName)
        return false
    end
    local obsolete = FS.PathResolveCaseInsensitive(destinationFolder, "mod.ini")
    if obsolete and not os.remove(obsolete) then
        AL_print("[Game] Failed to remove obsolete config: "..obsolete)
    end

    return true
end

local function _DetectAndInstallMod()

    AL_print("[Game] Installing Amber Island...")
    if not InstallMod(GAME_DESTINATION_PATH) then
        return false
    end
    if not AL_DetectMod(GAME_DESTINATION_PATH, true) then return false end

    AL_print("[Game] Done!")

    return true
end

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    GAME_CURRENT.detectMod = _DetectMod
    AL.CommandAdd("DetectAndInstallMod", _DetectAndInstallMod, -90)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandRemove("DetectAndInstallMod")
    GAME_CURRENT.detectMod = nil
end
