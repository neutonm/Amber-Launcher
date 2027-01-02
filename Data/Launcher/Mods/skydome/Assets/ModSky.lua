-- Outdoor skies for Amber Island and MM7, GrayFace 2.5.7 + MMExtension.
-- Set Game.SkyDome = false to use the game's original renderer.
if Game.Version ~= 7 or not ffi then return end

-- Amber Launcher stores a separate checkbox for each game. The standalone
-- script also works without the launcher's ModAPI module.
local haveAPI, Mod = pcall(require, "ModAPI")
local settings = haveAPI and Mod.Settings("skydome") or {}
Game.SunAndMoon = settings.sunAndMoon ~= false
Game.WaterLighting = settings.waterLighting ~= false

local call, u4, i4 = mem.call, mem.u4, mem.i4
local sin, cos, sqrt = math.sin, math.cos, math.sqrt
local min, max, floor = math.min, math.max, math.floor
local angle = math.pi / 1024
local skyCall = 0x47A703
local afterSoftwareSky = 0x47A741
local width, height = 28, 18
local stride = 2*(width + 1) + 2
local vertex = ffi.typeof("struct {float x,y,z,w; unsigned int diffuse,specular; float u,v;}")
local mesh = ffi.typeof("$[?]", vertex)
local clouds, wisps = mesh(stride*height), mesh(stride*height)
local glow = mesh(stride*height)

local function address(array)
    return tonumber(ffi.cast("uintptr_t", array))
end

local function rgb(r, g, b)
    return floor(min(255,r))*65536 + floor(min(255,g))*256 + floor(min(255,b))
end

local function clamp(x)
    return min(1, max(0, x))
end

-- Use the same world clock after resting, loading or crossing midnight.
-- Hold the warm colors through the change in MM7's terrain lighting.
local function twilight(hour)
    local t
    if hour < 12 then
        t = min((hour - 4)/1.5, (8 - hour)/1.75)
    else
        t = min((hour - 17)/2, (22 - hour)/1.5)
    end
    t = clamp(t)
    local strength = 0.78*t*t*(3 - 2*t)
    if Game.Weather.Fog then strength = strength*0.47 end
    return strength, hour < 12 and 1 or -1
end

-- A broad pink band surrounds the whole horizon. The low golden light
-- follows east at dawn and west at dusk, even when the party turns.
local function skyColor(h, facing, east)
    local band = 1/(1 + 9*h*h)
    local gold = max(0, facing)^4/(1 + 24*h*h)
    if east > 0 then
        return 25 + 201*band + 70*gold,
               56 + 91*band + 102*gold,
               101 + 54*band + 29*gold
    end
    return 48 + 190*band + 66*gold,
           48 + 74*band + 99*gold,
           68 + 25*band + 14*gold
end

local function horizonDip()
    return clamp(i4[0x507B68]/max(1, i4[0x6BDEFC]))*0.8
end

-- Follow the same east and west horizons as twilight. The noon arc bends
-- south so that even the highest part is visible with MM7's limited pitch.
local function bodyDirection(hour)
    local moon = hour < 5.5 or hour >= 20.5
    local t = moon and ((hour - 20.5)%24)/9 or (hour - 5.5)/15
    local arc = t*math.pi
    local altitude = moon and 0.44 or 0.71
    local dx, dy, dz = cos(arc), -sin(arc)*cos(altitude), sin(arc)*sin(altitude)
    local visibility = clamp(dz/0.055)*(Game.Weather.Fog and 0.19 or 1-clamp(Game.Weather.Shade*0.23))
    return moon, dx, dy, dz, visibility
end

local function projectBody(hour, sy, cyaw, sp, cp, cx, cy, f, left, top, right, bottom)
    if not Game.SunAndMoon then return end
    local moon, dx, dy, dz, visibility = bodyDirection(hour)
    local forward = dx*cyaw + dy*sy
    local depth = forward*cp + dz*sp
    if depth < 0.25 then return end
    local x = cx + f*(dx*sy - dy*cyaw)/depth
    local y = cy - f*(dz*cp - forward*sp)/depth
    local radius = f*(moon and 0.057 or 0.038)/depth
    local extent = 4*radius
    if x+extent < left or x-extent > right or y+extent < top or y-extent > bottom then return end
    if visibility <= 0 then return end
    return {moon=moon, x=x, y=y, radius=radius, extent=extent, visibility=visibility}
end

-- Additive light, sampled on concentric rings in D3D and directly inside
-- the small visible rectangle in software. Both paths use the same colors.
local function bodyLight(moon, u, v, r)
    local halo = clamp(1 - r/4)^2
    if moon then
        local disc = clamp((1.04-r)*12.5)
        local light = 0
        if disc > 0 then
            -- Irregular darker seas and a bright rim on the lunar surface.
            local maria = sin(5*u+2*sin(5*v))*sin(7*v-3*u)
                + 0.45*cos(13*u-4*sin(6*v))*sin(14*v+u) + 0.2*sin(23*u+19*v)
            local rim = clamp((r-0.79)*6)
            light = disc*(0.77 + 0.19*rim - 0.42*clamp(maria+0.18)*(1-rim))
        end
        return 215*light+52*halo, 218*light+48*halo, 238*light+106*halo
    end
    local disc = clamp((1.35-r)*2)
    return 213*disc+154*halo, 182*disc+117*halo, 123*disc+62*halo
end

local rings = {0, 0.14, 0.28, 0.42, 0.56, 0.70, 0.84, 0.96, 1.04, 1.35, 1.8, 2.5, 3.2, 4}
local sectors = 40
local bodyCount = (#rings-1)*(2*sectors+2)
local bodyMesh = mesh(bodyCount)
local cachedMoon, cachedLight
local function prepareBody(body)
    local n = 0
    for j = 1, #rings-1 do
        for i = 0, sectors do
            local a = i*2*math.pi/sectors
            local x, y = cos(a), -sin(a)
            for k = j, j+1 do
                local r = rings[k]
                local u, v = r*x, r*y
                local p = bodyMesh[n]
                -- This pass is untextured. Cache unit positions in the unused UVs.
                p.u, p.v = u, v
                p.z, p.w = 0.9999, 1
                local red, green, blue = bodyLight(body.moon, u, v, r)
                local a = body.visibility
                p.diffuse = rgb(red*a, green*a, blue*a)
                n = n + 1
            end
        end
        -- Last outer vertex coincides with the next inner vertex.
    end
    cachedMoon, cachedLight = body.moon, body.visibility
end

local function drawBody(body, dev, primitive)
    if body.moon ~= cachedMoon or body.visibility ~= cachedLight then prepareBody(body) end
    local o = Game.PatchOptions
    for i = 0, bodyCount-1 do
        local p = bodyMesh[i]
        p.x = max(o.RenderRectLeft, min(o.RenderRectRight, body.x + p.u*body.radius))
        p.y = max(o.RenderRectTop, min(o.RenderRectBottom, body.y + p.v*body.radius))
    end
    call(primitive, 0, dev, 5, 452, address(bodyMesh), bodyCount, 24)
end

-- Keep stars fixed in world space and leave MM7's random sequence alone.
local stars, points = {}, mesh(480*6)
local function makeStars()
    local seed = 71
    local function sample()
        seed = (seed*16807)%2147483647
        return seed/2147483647
    end
    for i = 1, 480 do
        local a, z = sample()*2*math.pi, sample()
        local r = sqrt(1 - z*z)
        stars[i] = {x = cos(a)*r, y = sin(a)*r, z = z, power = sample()^3}
    end
end

local function point(n, x, y, light)
    local v = points[n]
    v.x, v.y, v.z, v.w = x, y, 0.9999, 1
    v.diffuse = rgb(light*0.84, light*0.91, light)
end

local function projectStars(intensity, sy, cyaw, sp, cp, cx, cy, f, o, body)
    if intensity <= 0 then return 0 end
    if not stars[1] then makeStars() end
    local n = 0
    for _, s in ipairs(stars) do
        local forward = s.x*cyaw + s.y*sy
        local depth = forward*cp + s.z*sp
        if depth > 0.1 then
            local x = cx + f*(s.x*sy - s.y*cyaw)/depth
            local y = cy - f*(s.z*cp - forward*sp)/depth
            if x > o.RenderRectLeft and x < o.RenderRectRight
                and y > o.RenderRectTop and y < o.RenderRectBottom
                and (not body or (x-body.x)^2 + (y-body.y)^2 > body.radius^2) then
                local size = 0.44 + s.power*0.36
                local light = (40 + s.power*135)*intensity*clamp(s.z*5)
                point(n, x-size, y, light)
                point(n+1, x, y+size, light)
                point(n+2, x+size, y, light)
                points[n+3], points[n+4] = points[n], points[n+2]
                point(n+5, x, y-size, light)
                n = n + 6
            end
        end
    end
    return n
end

-- A single strip per layer. Repeat the end points to join rows without
-- drawing across the view. GrayFace scales DrawPrimitive to the actual window.
local function stitch(layer)
    for j = 0, height - 1 do
        layer[j*stride] = layer[j*stride + 1]
        layer[(j+1)*stride - 1] = layer[(j+1)*stride - 2]
    end
end

-- Inverse projection onto a shallow dome. Its X/Y coordinates are continuous
-- through north and across the zenith, with no seam or squeezed pole.
local fogColor = mem.StaticAlloc(4)
local function build(dev, vt)
    local o = Game.PatchOptions
    local left, top = o.RenderRectLeft - 1, o.RenderRectTop - 1
    local right, bottom = o.RenderRectRight + 1, o.RenderRectBottom + 1
    -- MM7 renders in logical coordinates even with GrayFace's widescreen UI.
    -- Read the current camera, including look angles during movement.
    local cx, cy, f = i4[0xF8BABC], i4[0xF8BAC0], Game.OutdoorViewMul
    local yaw, pitch = i4[0x507B78]*angle, i4[0x507B74]*angle
    local sy, cyaw, sp, cp = sin(yaw), cos(yaw), sin(pitch), cos(pitch)
    local phase = Game.Time/const.Day
    local du, dv = (phase*7)%1, (phase*2)%1
    local drift = (phase*4)%1
    -- Lower the haze band toward the far edge of the water during flight.
    local dip = horizonDip()
    local hour = (Game.Time % const.Day)/const.Hour
    local sun = min(hour - 5, 21 - hour)
    local day = clamp((sun + 0.5)/2)
    local fog = clamp(Game.Weather.Shade*0.25)
    local fr, fg, fb
    if Game.Weather.Fog then
        if call(u4[vt+84], 0, dev, 34, fogColor) ~= 0 then return end
        local color = u4[fogColor]
        fr, fg, fb = floor(color/65536)%256, floor(color/256)%256, color%256
        fog = 0.82
    end
    local warmth, east = twilight(hour)
    local base = 1 - warmth

    for j = 0, height do
        local y = top + (bottom - top)*j/height
        local up = (cy - y)/f
        local forward = cp - up*sp
        for i = 0, width do
            local x = left + (right - left)*i/width
            local side = (x - cx)/f
            local inv = 1/sqrt(1 + up*up + side*side)
            local dx = (forward*cyaw + side*sy)*inv
            local dy = (forward*sy - side*cyaw)*inv
            local h = max(0, (sp + up*cp)*inv + dip)
            local scale = 0.84/(0.48 + h)
            local haze = 1/(1 + 5*h)
            local opacity = (1 - haze)*(1 - fog)
            local light = opacity*(0.13 + 0.87*day)*(1 - 0.45*warmth)
            local mist = 1 - opacity
            local idx = j*stride + 2*i + 1
            if j == height then idx = idx - stride + 1 end
            local a, b = clouds[idx], wisps[idx]
            a.x, a.y, a.z, a.w = x, y, 0.9999, 1
            a.u, a.v = dx*scale + du, dy*scale + dv
            a.diffuse = rgb((120 + 62*day + 86*warmth)*light, 185*light, 179*light)
            if fr then
                a.specular = rgb(fr*mist*base, fg*mist*base, fb*mist*base)
            else
                a.specular = rgb((3 + 20*mist + day*(7 + 170*mist))*base,
                                 (6 + 28*mist + day*(37 + 143*mist))*base,
                                 (14 + 39*mist + day*(44 + 133*mist))*base)
            end
            if warmth > 0 then
                local r, g, blue = skyColor(h, dx*east, east)
                local v = glow[idx]
                v.x, v.y, v.z, v.w = x, y, 0.9999, 1
                v.diffuse = rgb(r*warmth, g*warmth, blue*warmth)
                if j > 0 and j < height then glow[idx - stride + 1] = v end
            end
            b.x, b.y, b.z, b.w = x, y, 0.9999, 1
            b.u, b.v = dy*scale*1.62 - drift, -dx*scale*1.62 + 0.4
            b.diffuse = rgb(56*light, 60*light, 55*light)
            if j > 0 and j < height then
                clouds[idx - stride + 1], wisps[idx - stride + 1] = a, b
            end
        end
    end
    stitch(clouds)
    stitch(wisps)
    if warmth > 0 then stitch(glow) end
    local body = projectBody(hour, sy, cyaw, sp, cp, cx, cy, f, left, top, right, bottom)
    return projectStars((1-day)^2*(1-fog), sy, cyaw, sp, cp, cx, cy, f, o, body), warmth, body
end

-- IDirect3DDevice3, using the same transformed vertices as the original sky.
-- GetTexture adds a COM reference. Release it even if a draw fails.
local states = {14, 19, 20, 27, 28, 29} -- Z write, source/dest blend, blending, fog, specular
local saved = mem.StaticAlloc(4*(#states + 3))
local function render(dev, vt, texture, count, warmth, body)
    local set, bind, stage = u4[vt+88], u4[vt+152], u4[vt+160]
    local primitive = u4[vt+112]
    for i, id in ipairs(states) do
        if call(u4[vt+84], 0, dev, id, saved + i*4) ~= 0 then return false end
    end
    for i = 1, 2 do
        if call(u4[vt+156], 0, dev, 0, 12+i, saved + (#states+i)*4) ~= 0 then return false end
    end
    if call(u4[vt+148], 0, dev, 0, saved) ~= 0 then return false end
    local previous = u4[saved]
    local ok = call(bind, 0, dev, 0, texture) == 0
        and call(stage, 0, dev, 0, 12, 1) == 0 -- wrap both axes
        and call(set, 0, dev, 14, 0) == 0
        and call(set, 0, dev, 28, 0) == 0
        and call(set, 0, dev, 27, 0) == 0
        and call(set, 0, dev, 29, 1) == 0 -- add the atmospheric gradient
        and call(primitive, 0, dev, 5, 452, address(clouds)+32, stride*height-2, 24) == 0
        and call(set, 0, dev, 29, 0) == 0
        and call(set, 0, dev, 19, 2) == 0
        and call(set, 0, dev, 20, 2) == 0
        and call(set, 0, dev, 27, 1) == 0
        and call(primitive, 0, dev, 5, 452, address(wisps)+32, stride*height-2, 24) == 0
    if ok and (warmth > 0 or count > 0 or body) then
        ok = call(bind, 0, dev, 0, 0) == 0
    end
    -- Draw the warm band with diffuse colors like the stars. This avoids
    -- depending on a driver's handling of specular colors on textured vertices.
    if ok and warmth > 0 then
        ok = call(primitive, 0, dev, 5, 452, address(glow)+32, stride*height-2, 24) == 0
    end
    if ok and count > 0 then
        call(primitive, 0, dev, 4, 452, address(points), count, 24)
    end
    if ok and body then drawBody(body, dev, primitive) end
    for i, id in ipairs(states) do
        call(set, 0, dev, id, u4[saved + i*4])
    end
    for i = 1, 2 do
        call(stage, 0, dev, 0, 12+i, u4[saved + (#states+i)*4])
    end
    call(bind, 0, dev, 0, previous)
    if previous ~= 0 then call(u4[u4[previous]+8], 0, previous) end
    return ok
end

local function enabled()
    return Game.SkyDome ~= false and Map.IsOutdoor()
        and Map.Name ~= "out15.odm" and Game.ArmageddonTimeLeft <= 0
end

-- Reflect the dome in the terrain draw itself. MM7 renders the water below
-- each beach *before* the land mask. A later overlay cannot separate them.
-- Keep the texture and UVs chosen by MM7 or Terrain Water in either case.
local water, specState
local function prepareWater()
    local hour = (Game.Time % const.Day)/const.Hour
    local moon, lx, ly, lz, visibility = bodyDirection(hour)
    if not Game.SunAndMoon then visibility = 0 end
    local yaw, pitch = i4[0x507B78]*angle, i4[0x507B74]*angle
    local sy, cy, sp, cp = sin(yaw), cos(yaw), sin(pitch), cos(pitch)
    local front, side = lx*cy + ly*sy, ly*cy - lx*sy
    local m = mem.r4
    -- View-space reflection direction, transverse axis and world vertical.
    m[water+4], m[water+8], m[water+12] = front*cp-lz*sp, side, -front*sp-lz*cp
    m[water+16], m[water+20], m[water+24] = -side*cp, front, side*sp
    m[water+28], m[water+32] = sp, cp
    m[water+36], m[water+40], m[water+44] = 128, 2048, 2.5

    -- Two small color tables shared by every vertex in this frame. Limit
    -- their summed channels to 255 so adding the packed colors is safe.
    local day = clamp(min(hour-4.5,21.5-hour)/2)
    local warmth = twilight(hour)
    local clear = Game.Weather.Fog and 0.32 or 1-clamp(Game.Weather.Shade*0.16)
    for i = 0,128 do
        local haze = day*clear*(1-i/128)^3
        u4[water+48+4*i] = rgb(3+36*haze+warmth*21, 5+40*haze+warmth*8, 9+42*haze)
    end
    for i = 0,511 do
        local halo = visibility/(1+i/98)^2
        local core = visibility/(1+i/22)^2
        u4[water+564+4*i] = rgb((moon and 34 or 101)*halo+(moon and 40 or 85)*core,
            (moon and 43 or 56)*halo+(moon and 55 or 77)*core, (moon and 83 or 12)*halo+63*core)
    end
end

-- Use MM7's clipped view-space vectors, including offscreen vertices. This
-- keeps highlights continuous across shared edges without a Lua callback
-- for every polygon. D3DTLVERTEX.specular stores fog in its high byte.
local function waterShader()
    return ([[
        pushfd
        pushad
        mov edi, %d
        cmp dword [edi], 0
        je done
        mov eax, [ebp+4]
        cmp eax, 0x4811E5
        je shade
        cmp eax, 0x480D76
        je tile
        cmp eax, 0x481172
        jne done
    tile:
        mov eax, [ebp+12]
        test byte [eax+48], 2
        jz done
    shade:
        mov ecx, [ebp+8]
        cmp ecx, 3
        jb done
        cmp ecx, 12
        ja done
        mov esi, 0x50AA9C
        mov ebx, 0x77E45C
        sub esp, 4
    vertex:
        fld dword [esi]
        fmul st0, st0
        fld dword [esi+4]
        fmul st0, st0
        faddp
        fld dword [esi+8]
        fmul st0, st0
        faddp
        fsqrt
        fld1
        fdivrp
        fld dword [esi]
        fmul dword [edi+28]
        fld dword [esi+8]
        fmul dword [edi+32]
        faddp
        fmul st0, st1
        fabs
        fmul dword [edi+36]
        fistp dword [esp]
        mov eax, [esp]
        cmp eax, 128
        jbe ambient
        mov eax, 128
    ambient:
        mov edx, [edi+48+eax*4]
        fld dword [esi]
        fmul dword [edi+4]
        fld dword [esi+4]
        fmul dword [edi+8]
        faddp
        fld dword [esi+8]
        fmul dword [edi+12]
        faddp
        fmul st0, st1
        fld1
        fsubrp
        fld dword [esi]
        fmul dword [edi+16]
        fld dword [esi+4]
        fmul dword [edi+20]
        faddp
        fld dword [esi+8]
        fmul dword [edi+24]
        faddp
        fmul st0, st2
        fmul st0, st0
        fmul dword [edi+44]
        faddp
        fmul dword [edi+40]
        fabs
        fistp dword [esp]
        fstp st0
        mov eax, [esp]
        cmp eax, 511
        ja applylight
        add edx, [edi+564+eax*4]
    applylight:
        and dword [ebx], 0xFF000000
        or [ebx], edx
        add esi, 48
        add ebx, 32
        dec ecx
        jnz vertex
        add esp, 4
    done:
        popad
        popfd
    ]]):format(water)
end

local function lightTerrain(_, original)
    if not Game.WaterLighting or Game.RendererD3D == 0 or not enabled() then return original() end
    local dev = u4[Game.RendererD3D+56]
    if dev == 0 or not pcall(prepareWater) then return original() end
    local vt = u4[dev]
    local set = u4[vt+88]
    if call(u4[vt+84],0,dev,29,specState) ~= 0 then return original() end
    local old = u4[specState]
    if old == 0 and call(set,0,dev,29,1) ~= 0 then return original() end
    u4[water] = 1
    local result = original()
    u4[water] = 0
    if old == 0 then call(set,0,dev,29,old) end
    return result
end

local function installWater()
    local terrain = 0x47F5CA
    if u4[terrain] ~= 0x83EC8B55 or mem.u2[terrain+4] ~= 0x68EC then return end
    for _,site in ipairs{0x480D71,0x48116D,0x4811E0,0x48120E} do
        if mem.u1[site] ~= 0xE8 or site+5+i4[site+1] ~= 0x4A264C then return end
    end
    for _,site in ipairs{0x4A297B,0x4A2CA8} do
        if mem.u1[site] ~= 0x68 or u4[site+1] ~= 0x77E448 or u4[site+6] ~= 452 then return end
    end
    water = mem.StaticAlloc(564 + 512*4)
    u4[water] = 0
    specState = mem.StaticAlloc(4)
    local code = waterShader()
    mem.asmhook(0x4A297B,code)
    mem.asmhook(0x4A2CA8,code)
    mem.hookfunction(terrain,0,0,lightTerrain)
end

local function sampleSky(x, cx, f, up, forward, z, sy, cyaw, dip, east)
    local side = (x - cx)/f
    local inv = 1/sqrt(1 + up*up + side*side)
    local h = max(0, z*inv + dip)
    local dx = (forward*cyaw + side*sy)*inv
    return skyColor(h, dx*east, east)
end

local function draw()
    if Game.RendererD3D == 0 or not enabled() then return false end
    local id = Map.LoadedSkyBitmap
    local lod = Game.BitmapsLod
    if id < 0 or id >= lod.BitmapsCount then return false end
    local texture = lod.D3D_Textures[id]
    local dev = u4[Game.RendererD3D + 56]
    if texture == 0 or dev == 0 or Game.OutdoorViewMul <= 0 then return false end
    local vt = u4[dev]
    local count, warmth, body = build(dev, vt)
    return count and render(dev, vt, texture, count, warmth, body)
end

local function softwareBody(body, pixels, depth, left, top, right, bottom, green, redStep)
    local scale = body.visibility/255
    local first = max(left, floor(body.x - body.extent))
    local last = min(right, floor(body.x + body.extent))
    for y = max(top, floor(body.y-body.extent)), min(bottom, floor(body.y+body.extent)) do
        local v = (y-body.y)/body.radius
        for x = first, last do
            local i = y*640 + x
            if depth[i] == 0xFFFF0000 then
                local u = (x-body.x)/body.radius
                local r = sqrt(u*u + v*v)
                if r < 4 then
                    local dr, dg, db = bodyLight(body.moon, u, v, r)
                    local c = pixels[i]
                    local d = 0.25 + 0.5*((x+y)%2)
                    pixels[i] = min(31, floor(c/redStep)%32 + floor(dr*scale*31+d))*redStep
                        + min(green, floor(c/32)%(green+1) + floor(dg*scale*green+d))*32
                        + min(31, c%32 + floor(db*scale*31+d))
                end
            end
        end
    end
end

-- In software mode the sky and terrain have just been rasterized. Only
-- untouched depth entries are sky. Preserve the texture, depth and picks.
local function softwareSky()
    if not enabled() then return end
    local hour = (Game.Time % const.Day)/const.Hour
    local warmth, east = twilight(hour)
    if warmth == 0 and not Game.SunAndMoon then return end
    local s = Game.Screen
    if s.IsD3D or s.Buffer == 0 or s.ObjectByPixel == 0 or s.Width ~= 640
        or s.Height ~= 480 or s.Pitch ~= 640 or s.BlueMask ~= 31 then return end
    local green = s.GreenMask == 0x7E0 and 63 or 31
    local redStep = (green + 1)*32
    if s.RedMask ~= 31*redStep or s.GreenMask ~= green*32 then return end
    local left, top = i4[0xF8BAA4], i4[0xF8BAA8]
    local right, bottom = i4[0xF8BAAC], i4[0xF8BAB0]
    local cx, cy, f = i4[0xF8BABC], i4[0xF8BAC0], Game.OutdoorViewMul
    if left < 0 or right >= 640 or top < 0 or bottom >= 480 or f <= 0 then return end
    local pixels = ffi.cast("uint16_t*", s.Buffer)
    local depth = ffi.cast("const uint32_t*", s.ObjectByPixel)
    local yaw, pitch = i4[0x507B78]*angle, i4[0x507B74]*angle
    local sy, cyaw, sp, cp = sin(yaw), cos(yaw), sin(pitch), cos(pitch)
    local body = projectBody(hour, sy, cyaw, sp, cp, cx, cy, f, left, top, right, bottom)
    if warmth == 0 then
        if body then softwareBody(body, pixels, depth, left, top, right, bottom, green, redStep) end
        return
    end
    local dip, keep = horizonDip(), 1 - warmth*0.84
    for y = top, bottom do
        local up = (cy - y)/f
        local forward = cp - up*sp
        local z = sp + up*cp
        -- Interpolate short spans and dither to the native 565 or 555 format.
        local r, g, b = sampleSky(left, cx, f, up, forward, z, sy, cyaw, dip, east)
        for x = left, right, 24 do
            local r2, g2, b2 = sampleSky(x+24, cx, f, up, forward, z, sy, cyaw, dip, east)
            local dr, dg, db = (r2-r)/24, (g2-g)/24, (b2-b)/24
            for k = 0, min(23, right-x) do
                local i = y*640 + x + k
                if depth[i] == 0xFFFF0000 then
                    local c = pixels[i]
                    local d = 0.25 + 0.5*((x+k+y)%2)
                    local red = floor(c/redStep)%32*keep + (r + k*dr)*warmth*31/255
                    local grn = floor(c/32)%(green+1)*keep + (g + k*dg)*warmth*green/255
                    local blue = c%32*keep + (b + k*db)*warmth*31/255
                    pixels[i] = min(31, floor(red+d))*redStep
                        + min(green, floor(grn+d))*32 + min(31, floor(blue+d))
                end
            end
            r, g, b = r2, g2, b2
        end
    end
    if body then softwareBody(body, pixels, depth, left, top, right, bottom, green, redStep) end
end

function events.GameInitialized2()
    if not Game.IsD3D then
        if mem.u1[afterSoftwareSky] == 0xA1 and u4[afterSoftwareSky+1] == 0x71FE94
            and u4[afterSoftwareSky-4] == 0xCC4C then
            mem.autohook(afterSoftwareSky, function() pcall(softwareSky) end)
        end
        return
    end
    if not Game.PatchOptions.Present("RenderRectLeft") then return end
    if mem.u1[skyCall] ~= 0xE8 or skyCall + 5 + i4[skyCall+1] ~= 0x479547 then return end
    installWater()
    mem.hookcall(skyCall, 0, 0, function(_, original)
        local ok, drawn = pcall(draw)
        if ok and drawn then return 0 end
        return original()
    end)
end
