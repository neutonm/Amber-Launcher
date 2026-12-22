if Game.Version ~= 7 then return end

-- MM7 dispatches global event 380 + Map.Vars[sprite.EventVariable].
-- Value 3 means empty. The other values are not in attribute order.
local barrels = {
    {value = 4,  name = "dec32a", stat = "Might"},
    {value = 7,  name = "dec32b", stat = "Intellect"},
    {value = 6,  name = "dec32c", stat = "Personality"},
    {value = 8,  name = "dec32d", stat = "Endurance"},
    {value = 5,  name = "dec32e", stat = "Accuracy"},
    {value = 9,  name = "dec32f", stat = "Speed"},
    {value = 10, name = "dec32g", stat = "Luck"},
}

local function registerFrames()
    local frames = Game.SFTBin.Frames
    local base = Game.DecListBin[34].SFTIndex
    local last = barrels[#barrels]
    if last.id and last.id < frames.Count and frames[last.id].GroupName == last.name then
        return
    end

    local first, size = frames.Count, frames[base]["?size"]
    mem.reallocMM(frames, first * size, (first + #barrels) * size)
    frames.Count = first + #barrels

    for i, barrel in ipairs(barrels) do
        local id = first + i - 1
        local frame = frames[id]
        mem.copy(frame["?ptr"], frames[base]["?ptr"], size)
        frame.GroupName, frame.SpriteName = barrel.name, barrel.name
        frame.PaletteId, frame.PaletteIndex, frame.Loaded = 8000, 0, false
        barrel.id = id
    end
    -- Reallocation invalidates the pointers for the original groups too.
    DataTables.UpdateSFTGroups()
end

-- Keep decoration 34 intact for native interaction, refills and saves.
-- Replace only the SFT index passed to GetFrame. ESI points to the
-- MapSprite indoors and to its Y coordinate (offset 8) outdoors.
local function patchRenderer(address, offset, lookup)
    mem.asmpatch(address, ([[
        movsx eax, word [ebx+0x48]
        pushfd
        cmp word [esi+%d], 34
        jne original
        cmp word [esi+%d], 0
        jne original
        movzx eax, word [esi+%d]
        sub eax, 75
        cmp eax, 124
        ja fallback
        movzx eax, byte [eax+%d]
        sub eax, 4
        cmp eax, 6
        ja fallback
        mov eax, [eax*4+%d]
        jmp original
    fallback:
        movsx eax, word [ebx+0x48]
    original:
        popfd
        push eax
    ]]):format(-offset, 0x16-offset, 0x1C-offset, Map.Vars["?ptr"] + 75, lookup), 5)
end

function events.GameInitialized2()
    -- Do not overwrite another renderer's code.
    local loadFrame = "\15\191\67\72\80"
    if mem.string(0x43FBB0, 5, true) ~= loadFrame or mem.string(0x47AA88, 5, true) ~= loadFrame
        or Game.DecListBin[34].Name:lower() ~= "dec32" then
        return
    end

    local lookup = mem.StaticAlloc(#barrels * 4)
    patchRenderer(0x43FBB0, 0, lookup)
    patchRenderer(0x47AA88, 8, lookup)

    local path = AppPath .. "Scripts/ModSettings/coloredbarrels_settings.lua"
    local settings = loadfile(path)
    if not settings or settings().enhancedHints ~= false then
        for _, barrel in ipairs(barrels) do
            local topic = 380 + barrel.value
            local stat = Game.StatsNames[const.Stats[barrel.stat]]
            Game.NPCTopic[topic] = Game.NPCTopic[topic] .. " (" .. stat .. ")"
        end
    end

    -- Amber reloads the SFT in InternalBeforeLoadMap when switching difficulty
    -- assets. Never publish a colored index until its sprite has loaded.
    local function resetLookup()
        for _, barrel in ipairs(barrels) do
            mem.u4[lookup + (barrel.value - 4) * 4] = Game.DecListBin[34].SFTIndex
        end
    end
    resetLookup()
    events.DataTablesUpdate1 = resetLookup
    function events.BeforeLoadMap()
        resetLookup()
        registerFrames()
    end

    function events.AfterLoadMap()
        for _, barrel in ipairs(barrels) do
            local frame = Game.SFTBin.Frames[barrel.id]
            Game.SFTBin:LoadGroup(barrel.id)
            local index = frame.SpriteIndex[0]
            local sprites = Game.SpritesLod.SpritesSW
            if frame.Loaded and index >= 0 and index < sprites.Count
                and sprites[index].Name:lower() == barrel.name then
                mem.u4[lookup + (barrel.value - 4) * 4] = barrel.id
            end
        end
    end
end
