-- FILE:        MergeAndRename.lua

local function _MergeAndRename()

    if not AL_NormalizeGameFiles({
        destination = GAME_DESTINATION_PATH,
        folderNames = MM7_GAME_FILES.folderNames,
        fileNames   = MM7_GAME_FILES.fileNames
    }) then
        return false
    end

    return AL_VerifyGameFiles(GAME_DESTINATION_PATH, MM7_GAME_FILES.copyFiles, MM7_GAME_FILES.convertedTracks)
end

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandAdd("MergeAndRename", _MergeAndRename, -80)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandRemove("MergeAndRename")
end
