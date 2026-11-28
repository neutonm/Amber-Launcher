-- FILE:        ConvertMusic.lua

local _MusicHashes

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
    _MusicHashes = nil
end

function events.BeforeUpdate()

    if GAME_MOD_ID ~= MODID.AMBER and GAME_MOD_ID ~= MODID.AMBERBETA then return end
    _MusicHashes = AL_SnapshotGameMusic(FS.PathJoin(GAME_DESTINATION_PATH, "Music"))
end

function events.AfterUpdate()

    if (GAME_MOD_ID ~= MODID.AMBER and GAME_MOD_ID ~= MODID.AMBERBETA) or not _MusicHashes then return end
    AL_ConvertUpdatedGameMusic(FS.PathJoin(GAME_DESTINATION_PATH, "Music"), _MusicHashes)
    _MusicHashes = nil
end
