-- FILE:        MusicConversion.lua
-- DESCRIPTION: Converts numbered MP3 tracks to looping WAV files.

local function _SaveHash(path, track, hash)
    local file, err = io.open(path, "a")
    if not file then return nil, err end
    local written, writeError = file:write("\n", track, " ", hash, "\n")
    local closed, closeError = file:close()
    return written and closed, writeError or closeError
end

function AL_ConvertGameMusic(directory)

    if lfs.attributes(directory, "mode") ~= "directory" then
        AL_print("[Game] Music directory not found: "..directory)
        return false
    end

    local hashPath = FS.PathJoin(directory, "tracks.sha256")
    local hashes = {}
    local file = io.open(hashPath, "r")
    if file then
        for line in file:lines() do
            local track, hash = line:match("^(%d+) (%x+)$")
            if hash and #hash == 64 then hashes[track] = hash end
        end
        file:close()
    end

    local files = {}
    for _, name in ipairs(FS.FilesList(directory)) do
        if name:match("^%d+%.mp3$") or name:match("^%d+%.bak%.mp3$") then
            files[#files + 1] = name
        end
    end
    -- Process 17.mp3 before 17.bak.mp3 when both exist.
    table.sort(files, function(a, b) return a > b end)
    for i, name in ipairs(files) do
        local track = name:match("^%d+")
        local path = FS.PathJoin(directory, name)
        local wav = FS.PathJoin(directory, track..".wav")
        local backup = name ~= track..".mp3"
        local hasWav = (lfs.attributes(wav, "size") or 0) > 44
        -- A newer MP3 takes precedence over its legacy backup.
        if not backup or (hasWav and not FS.IsFilePresent(FS.PathJoin(directory, track..".mp3"))) then
            local hash = backup and hashes[track] or AL.SHA256HashFile(path)
            if not hash then
                AL_print("[Game] Failed to hash "..path)
                return false
            end
            if not backup and (hash ~= hashes[track] or not hasWav) and not AL.ConvertMP3ToWAV(path) then
                AL_print("[Game] Failed to convert "..path)
                return false
            end
            if hash ~= hashes[track] then
                local saved, err = _SaveHash(hashPath, track, hash)
                if not saved then
                    AL_print("[Game] Failed to save music hash: "..tostring(err))
                    return false
                end
                hashes[track] = hash
            end
            local removed, err = os.remove(path)
            if not removed then AL_print("[Game] Kept music source: "..tostring(err)) end
        end
        AL_ConfigProgress(i / #files)
    end
    return true
end
