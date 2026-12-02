-- FILE:        Downloads.lua

function AL_DownloadContent(manifest, destination, closeOnSuccess)

    local response = AL.UICall(UIEVENT.DOWNLOAD, {
        manifest       = manifest,
        destination    = destination,
        closeOnSuccess = closeOnSuccess == true
    })
    return response and response.status == true or false
end

function AL_DownloadGame(closeOnSuccess)

    local download = GAME_CURRENT.download
    if not download then return false end
    local manifest = type(download) == "string" and download or
        FS.PathJoin(GAMES_FOLDER, GAME_CURRENT.name, GAME_CURRENT.name.."_manifest.json")
    return AL_DownloadContent(manifest, GAME_DESTINATION_PATH, closeOnSuccess ~= false)
end
