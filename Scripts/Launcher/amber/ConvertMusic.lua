-- FILE:        ConvertMusic.lua

local function _ConvertMusic()

    return AL_ConvertGameMusic(FS.PathJoin(GAME_DESTINATION_PATH, "Music"))
end

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandAdd("ConvertMusic", _ConvertMusic, -70)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandRemove("ConvertMusic")
end

function events.AfterUpdate()

    if GAME_MOD_ID ~= MODID.AMBER and GAME_MOD_ID ~= MODID.AMBERBETA then return end
    local directory = FS.PathJoin(GAME_DESTINATION_PATH, "Music")
    if lfs.attributes(directory, "mode") == "directory" then
        AL_ConvertGameMusic(directory)
    end
end
