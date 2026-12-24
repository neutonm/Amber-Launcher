local foliage   = {src = "Assets/dav.SPRITES.LOD",      dst = "Data/dav.SPRITES.LOD",   autoclear = true}
local trees     = {src = "Assets/dav2.SPRITES.LOD",     dst = "Data/dav2.SPRITES.LOD",  autoclear = true}

return {
    id          = "davidsprites",
    games       = {"AMBER", "AMBERBETA", "MM7"},
    name        = "DaveHern's Foliage Overhaul",
    version     = "1.1.0",
    website     = "https://www.celestialheavens.com/forum/10",
    author      = "DaveHern",
    category    = {"visual"},
    impact      = "minor",
    description = "Complete overhaul of foliage sprites: trees, flowers, plant pots, etc.",
    install     = {
        foliage, trees,
        {src = "Assets/DavidSpriteOverrides.txt",   dst = "Data/Tables/DavidSpriteOverrides.txt",   autoclear = true},
        {src = "Assets/david.lua",                  dst = "Scripts/General/david.lua",              autoclear = true},
    },
    options = {
        {id = "trees",      title = "New trees",    tooltip = "Use DaveHern's replacement tree sprites.", type = UIWIDGET.CHECKBOX, default = true},
        {id = "foliage",    title = "New foliage",  tooltip = "Use DaveHern's replacement plants and foliage sprites.", type = UIWIDGET.CHECKBOX, default = true},
    },
    onApply = function(ctx)
        for id, file in pairs({trees = trees, foliage = foliage}) do
            if not ctx.options[id] then
                if ctx.force or ctx.previous[id] then
                    local ok, err = ctx.remove(file.dst)
                    if not ok then return nil, err end
                end
            elseif not ctx.force and not ctx.previous[id] then
                local ok, err = ctx.copy(file.src, file.dst)
                if not ok then return nil, err end
            end
        end
        return true
    end,
}
