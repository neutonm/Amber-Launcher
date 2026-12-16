-- COMMAND:     InstallPatch
-- DESCRIPTION: Installs GrayFace and MMExtension for MM7.

local function _DetectMod(destination)

    local manifest = FS.PathResolveCaseInsensitive(destination, "Scripts/manifest.lua")
    if not manifest then return false end
    local ok, info = pcall(dofile, manifest)
    if not ok or type(info) ~= "table" or info.game ~= "mm7" or type(info.version) ~= "string" then
        return false
    end
    local build = AL_InstalledGameBuild(destination, manifest, info.version)
    AL_print("[Game] Detected MM7 "..info.version.." (build "..build..")")
    return true, info.version, info.updated, build
end

local function _InstallPatch()

    local archivesDir = FS.PathJoin("Data", "Launcher", "Archives")

    for _, name in ipairs({"_mm7_grayfacePatch257.zip", "_mm7.zip"}) do
        local path = FS.PathResolveCaseInsensitive(archivesDir, name)
        if not path then
            AL_print("[Game] Failed to find archive: "..FS.PathJoin(archivesDir, name))
            return false
        end
        if name == "_mm7.zip" and not AL_ClearGameRevision(GAME_DESTINATION_PATH) then return false end
        AL_print("[Game] Installing "..name.."...")
        if not AL.ArchiveExtract(path, GAME_DESTINATION_PATH) then
            AL_print("[Game] Failed to extract "..name)
            return false
        end
    end

    return AL_DetectMod(GAME_DESTINATION_PATH, true) and AL_EnsureConfig(INI_PATH_GAME,
        "[Settings]\nPlayMP3=1\nMusicLoopsCount=0\nDataFiles=1\n")
end

function events.GameActivated(gameID)

    if gameID ~= MODID.MM7 then return end
    GAME_CURRENT.detectMod = _DetectMod
    AL.CommandAdd("InstallPatch", _InstallPatch, -90)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.MM7 then return end
    AL.CommandRemove("InstallPatch")
    GAME_CURRENT.detectMod = nil
end
