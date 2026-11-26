-- FILE:        GamesLaunch.lua

local function _Read(path)

    local file = path and io.open(path, "rb")
    if not file then return "" end
    local data = file:read(4096) or ""
    file:close()
    return data
end

local function _ExecutableHandler(path)

    local root = "/proc/sys/fs/binfmt_misc/"
    if not _Read(root.."status"):match("^enabled") then return nil end
    local header = _Read(path)
    if header == "" then header = "MZ" end
    for name in lfs.dir(root) do
        if name ~= "." and name ~= ".." and name ~= "register" and name ~= "status" then
            local entry = _Read(root..name)
            if entry:match("^enabled\n") then
                local extension = entry:match("\nextension ([^\n]+)")
                if extension then extension = extension:gsub("^%.", "") end
                local magic     = entry:match("\nmagic (%x+)")
                local mask      = entry:match("\nmask (%x+)")
                local offset    = tonumber(entry:match("\noffset (%d+)")) or 0
                local matches   = extension and path:sub(-#extension - 1) == "."..extension
                if magic then
                    matches = #header >= offset + #magic / 2
                    for i = 1, #magic, 2 do
                        if not matches then break end
                        local byte = header:byte(offset + (i + 1) / 2) or 0
                        local bits = mask and tonumber(mask:sub(i, i + 1), 16) or 255
                        local expected = tonumber(magic:sub(i, i + 1), 16)
                        while bits > 0 do
                            if bits % 2 == 1 and byte % 2 ~= expected % 2 then
                                matches = false
                                break
                            end
                            byte, expected, bits = math.floor(byte / 2), math.floor(expected / 2), math.floor(bits / 2)
                        end
                    end
                end
                if matches then return entry:match("\ninterpreter ([^\n]+)") end
            end
        end
    end
end

function AL_DefaultLaunchCommand()

    if OS_NAME == "Windows" then return "%command%" end
    local executable = FS.PathJoin(GAME_DESTINATION_PATH, GAME_EXECUTABLE_NAME)
    return _ExecutableHandler(executable) and "%command%" or "wine %command%"
end
