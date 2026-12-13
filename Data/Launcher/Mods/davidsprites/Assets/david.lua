-- MMExtension loads Amber's own SFT before firing DataTablesUpdate1.
-- Empty cells in the mod table preserve the current frame's field.
local function readOverrides()
    local active = {
        foliage = path.FindFirst(AppPath .. "Data/dav.SPRITES.LOD"),
        trees   = path.FindFirst(AppPath .. "Data/dav2.SPRITES.LOD"),
    }
    local overrides = {}
    local data = io.load(AppPath .. "Data/Tables/DavidSpriteOverrides.txt")
    for line in data:gmatch("[^\r\n]+") do
        local category, group, sprite, scale, palette = unpack(line:split("\t"))
        if active[category] then
            overrides[group] = {
                sprite  = sprite ~= "" and sprite or nil,
                scale   = tonumber(scale),
                palette = tonumber(palette),
            }
        end
    end
    return overrides
end

function events.DataTablesUpdate1()
    local overrides = readOverrides()
    for _, frame in Game.SFTBin.Frames do
        if frame.GroupStart then
            local patch = overrides[frame.GroupName:lower()]
            if patch then
                if patch.sprite then frame.SpriteName = patch.sprite end
                if patch.scale then frame.Scale = patch.scale end
                if patch.palette then frame.PaletteId = patch.palette end
            end
        end
    end
end
