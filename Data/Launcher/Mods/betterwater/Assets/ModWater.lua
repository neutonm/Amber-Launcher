-- MM7 terrain water for GrayFace 2.5.7. Game.TerrainWater = false
-- restores the game's own waves without touching any shared bitmap.
-- Game.WaterWaves = true adds gentle motion to the open-water mesh.
if Game.Version ~= 7 or not ffi then return end

local haveAPI, Mod = pcall(require, "ModAPI")
local settings = haveAPI and Mod.Settings("betterwater") or {}
Game.TerrainWater = settings.terrainWater ~= false
Game.WaterWaves = settings.waterWaves == true

local u4, i4 = mem.u4, mem.i4
local floor, sin, cos = math.floor, math.sin, math.cos
local min, max = math.min, math.max
local terrain, frames = 0x47A70D, 32
local material, ids
local wave, mask, heights
local function enabled()
    return Game.TerrainWater ~= false and Game.RendererD3D ~= 0
        and Map.IsOutdoor() and Map.Name ~= "out15.odm" and Game.ArmageddonTimeLeft <= 0
end

-- The bitmap manager owns the surfaces, including device resets. Store
-- bitmap indices across draws, never a texture pointer across frames.
local function loadFrames()
    -- A missing optional archive should leave the stock animation intact.
    local archive = io.open("Data/terrainwater.bitmaps.lwd","rb")
    if not archive then return end
    archive:close()
    local lod = Game.BitmapsLod
    if lod.BitmapsCount + frames > 1000 then return end
    local result = {}
    for i = 0, frames-1 do
        local name = ("twave%02d"):format(i)
        local id = lod:LoadBitmap(name)
        if id < 0 or id >= lod.BitmapsCount or lod.Bitmaps[id].Name:lower() ~= name then return end
        result[i] = id
    end
    return result
end

function events.AfterLoadMap()
    ids, mask = nil, nil
    if material and Map.IsOutdoor() and Map.Name ~= "out15.odm" then
        local ok, result = pcall(loadFrames)
        if ok then ids = result end
    end
end

-- A vertex belongs to four tiles. Keep the entire shore mask, including
-- the corners of beach tiles, at its original height.
local function waterMask()
    local wet = ffi.new("uint8_t[256]")
    local bin = Game.CurrentTileBin
    for id = 0,233 do
        local index = id
        if id >= 90 then
            index = Map.Tilesets[floor((id-90)/36)].Offset + (id-90)%36
        end
        local tile = index >= 0 and index < bin.count and bin[index]
        if tile and tile.Water and not tile.WaterTransition then wet[id] = 1 end
    end
    local map = ffi.cast("const uint8_t *", Map.TileMap["?ptr"])
    local result = ffi.new("float[16384]")
    for row = 1,127 do
        for col = 1,127 do
            local i = row*128+col
            result[i] = wet[map[i]]*wet[map[i-1]]*wet[map[i-128]]*wet[map[i-129]]
        end
    end
    -- Ease the first moving ring into the fixed shoreline.
    for row = 1,127 do
        for col = 1,127 do
            local i = row*128+col
            if result[i] ~= 0 and (col == 127 or row == 127 or result[i-1] == 0
                or result[i+1] == 0 or result[i-128] == 0 or result[i+128] == 0) then
                result[i] = 0.6
            end
        end
    end
    return result
end

-- Sample long swells on the native 512-unit grid. The phase is fixed to
-- the map. Only the fade from 8 to 14 tiles follows the camera.
local function prepareWaves(t, ox, oy, sp, cp)
    mask = mask or waterMask()
    heights = heights or ffi.new("float[16384]")
    ffi.fill(heights, ffi.sizeof(heights))
    local x, y = 64+ox/512, 64-oy/512
    for row = max(1,floor(y)-13),min(127,floor(y)+14) do
        local dy = row-y
        for col = max(1,floor(x)-13),min(127,floor(x)+14) do
            local i = row*128+col
            local dx = col-x
            local d2 = dx*dx+dy*dy
            if mask[i] ~= 0 and d2 < 196 then
                local fade = mask[i]*min(1,(196-d2)/132)
                -- Rows increase southward. Follow the texture's rotated V axis.
                heights[i] = fade*(22*sin(0.97*col-0.50*row-1.5*t)
                    + 10*sin(0.51*col+1.28*row-1.9*t)
                    + 4*sin(1.45*col-0.91*row-2.2*t))
            end
        end
    end
    mem.r4[wave+4], mem.r4[wave+8] = sp, cp
    u4[wave] = tonumber(ffi.cast("uintptr_t", heights))
end

-- MM7 traverses either rows or columns. Each iteration transforms two
-- vertices at offset ESI, one in each strip buffer. Apply world vertical
-- motion in camera space before clipping and projection. Leave world Z
-- intact for the engine's planar quad test and all gameplay queries.
local function displace(rows)
    local col = rows and "ebp-0x2c" or "edi+0x76DA48"
    local row = rows and "edi+0x76D848" or "ebp-0x2c"
    return ([[
        pushfd
        cmp dword [%d], 0
        je inactive
        pushad
        mov eax, [%s]
        mov edx, [%s]
        mov edi, %d
        mov ebx, [edi]
        mov ecx, 0x801888
    nextpoint:
        cmp eax, 127
        ja skipvertex
        cmp edx, 127
        ja skipvertex
        mov ebp, edx
        shl ebp, 7
        add ebp, eax
        cmp dword [ebx+ebp*4], 0
        je skipvertex
        fld dword [ebx+ebp*4]
        mov ebp, [ecx]
        add ebp, esi
        fld st0
        fmul dword [edi+4]
        fadd dword [ebp+12]
        fstp dword [ebp+12]
        fmul dword [edi+8]
        fadd dword [ebp+20]
        fstp dword [ebp+20]
    skipvertex:
        inc %s
        sub ecx, 4
        cmp ecx, 0x801884
        jae nextpoint
        popad
    inactive:
        popfd
    ]]):format(wave, col, row, wave, rows and "edx" or "eax")
end

-- Transform clipped view-space coordinates directly to world UVs. Both
-- triangles of each tile, and vertices shared across tiles, agree exactly.
local function prepare()
    if not ids or not enabled() then return end
    local t = timeGetTime()/1000
    local id = ids[floor(t*13)%frames]
    local lod = Game.BitmapsLod
    if id >= lod.BitmapsCount then return end
    local texture = lod.D3D_Textures[id]
    if texture == 0 then return end
    local yaw, pitch = i4[0x507B78]*math.pi/1024, i4[0x507B74]*math.pi/1024
    local ox, oy = i4[0x507B60], i4[0x507B64]
    local sp,cp = sin(pitch),cos(pitch)
    if wave and Game.WaterWaves then pcall(prepareWaves,t,ox,oy,sp,cp) end
    local scale = 1/1560
    local direction = 1.12
    ox,oy = cos(direction)*ox-sin(direction)*oy, sin(direction)*ox+cos(direction)*oy
    yaw = yaw+direction
    local a,b = cos(yaw)*scale,sin(yaw)*scale
    local m = mem.r4
    m[material+4],m[material+8],m[material+12] = cp*a,-b,-sp*a
    m[material+16] = ox*scale
    m[material+20],m[material+24],m[material+28] = cp*b,a,-sp*b
    m[material+32] = oy*scale
    -- Bend long crests across the grid, then drift the texture. Wrapping
    -- the drift after the bend avoids a discontinuity at the end of a cycle.
    m[material+36],m[material+40],m[material+44] = 3.9,0.059,4.5
    m[material+48],m[material+52] = (t*0.012)%1, (t*0.004)%1
    u4[material] = texture
end

-- At both terrain draw sites MM7 has built D3DTLVERTEX data but has
-- not bound the texture yet. Replace only this call's texture and UVs.
-- 4811E0 draws water under the shore. Its following land mask (48120E)
-- and every model/fountain draw keep the original source UVs and texture.
local function surface()
    return ([[
        pushfd
        pushad
        mov edi, %d
        mov eax, [edi]
        test eax, eax
        jz done
        mov ecx, [ebp+4]
        cmp ecx, 0x4811E5
        je water
        cmp ecx, 0x480D76
        je tile
        cmp ecx, 0x481172
        jne done
    tile:
        mov ecx, [ebp+12]
        test byte [ecx+48], 2
        jz done
    water:
        mov edx, [ebp+8]
        cmp edx, 3
        jb done
        cmp edx, 12
        ja done
        mov [ebp+16], eax
        mov esi, 0x50AA9C
        mov ebx, 0x77E460
    vertex:
        fld dword [esi]
        fmul dword [edi+4]
        fld dword [esi+4]
        fmul dword [edi+8]
        faddp
        fld dword [esi+8]
        fmul dword [edi+12]
        faddp
        fadd dword [edi+16]
        fstp dword [ebx]
        fld dword [esi]
        fmul dword [edi+20]
        fld dword [esi+4]
        fmul dword [edi+24]
        faddp
        fld dword [esi+8]
        fmul dword [edi+28]
        faddp
        fadd dword [edi+32]
        fstp dword [ebx+4]
        fld dword [ebx]
        fmul dword [edi+36]
        fsin
        fmul dword [edi+40]
        fadd dword [ebx+4]
        fstp dword [ebx+4]
        fld dword [ebx+4]
        fmul dword [edi+44]
        fsin
        fmul dword [edi+40]
        fadd dword [ebx]
        fadd dword [edi+48]
        fstp dword [ebx]
        fld dword [ebx+4]
        fadd dword [edi+52]
        fstp dword [ebx+4]
        add esi, 48
        add ebx, 32
        dec edx
        jnz vertex
    done:
        popad
        popfd
    ]]):format(material)
end

local function calls(site, target)
    return mem.u1[site] == 0xE8 and site+5+i4[site+1] == target
end

function events.GameInitialized2()
    if not Game.TerrainWater or not Game.IsD3D or not Game.PatchOptions.Present("RenderRectLeft") then return end
    if not calls(terrain,0x47F5CA) then return end
    for _,site in ipairs{0x480D71,0x48116D,0x4811E0,0x48120E} do
        if not calls(site,0x4A264C) then return end
    end
    if u4[0x4A2795] ~= 0x0088878B or mem.u2[0x4A2799] ~= 4
        or mem.u1[0x4A2C86] ~= 0xA1 or u4[0x4A2C87] ~= 0xE31AF0 then return end
    material = mem.StaticAlloc(56)
    u4[material] = 0
    local code = surface()
    mem.asmhook(0x4A2795,code)
    mem.asmhook(0x4A2C86,code)
    if mem.u1[0x480098] == 0xA1 and u4[0x480099] == 0x801888
        and mem.u1[0x48028A] == 0xA1 and u4[0x48028B] == 0x801888 then
        wave = mem.StaticAlloc(12)
        u4[wave] = 0
        mem.asmhook(0x480098,displace(true))
        mem.asmhook(0x48028A,displace(false))
    end
    mem.hookcall(terrain,0,0,function(_,original)
        pcall(prepare)
        local result = original()
        u4[material] = 0
        if wave then u4[wave] = 0 end
        return result
    end)
end
