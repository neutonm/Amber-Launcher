-- FILE:        DetectAndInstallMod.lua

local function _RevisionPath(destination)
    return FS.PathJoin(destination, "Data", "Launcher", "Updates", ".downloaded")
end

-- Only a build installed for this exact release script is current.
-- Archives and legacy two-line markers start at build zero.
local function _InstalledBuild(destination, manifest, version)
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

local function _DetectMod(destination)

    local manifest = FS.PathResolveCaseInsensitive(destination, "Scripts/manifest.lua")
    if manifest then
        local ok, info = pcall(dofile, manifest)
        if ok and type(info) == "table" and info.name == "Amber Island" and
            type(info.version) == "string" then
            local build = _InstalledBuild(destination, manifest, info.version)
            AL_print("[Game] Detected Amber Island "..info.version.." (build "..build..")")
            return true, info.version, info.updated, build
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
