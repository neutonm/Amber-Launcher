local install = {
    {
        src       = "Assets/01 david.bitmaps.lwd",
        dst       = "Data/01 david.bitmaps.lwd",
        option    = "textures",
        autoclear = true
    },
    {
        src       = "Assets/01 water2.bitmaps.lwd",
        dst       = "Data/01 water2.bitmaps.lwd",
        option    = "water",
        autoclear = true
    }
}

return {
    id          = "davidtextures",
    games       = {"AMBER", "AMBERBETA", "MM7"},
    name        = "DaveHern's HD Texture Pack",
    version     = "1.0.0",
    website     = "https://www.celestialheavens.com/forum/10",
    author      = "DaveHern",
    category    = {"visual"},
    impact      = "minor",
    description = "High-resolution replacement textures for scenery and water.",
    install     = install,

    options = {
        { id = "textures", title = "HD textures",       tooltip = "Use high-resolution scenery textures.", type = UIWIDGET.CHECKBOX, default = true },
        { id = "water",    title = "HD water textures", tooltip = "Use high-resolution water textures.", type = UIWIDGET.CHECKBOX, default = true }
    },

    onApply = function(ctx)
        for _, file in ipairs(install) do
            local id = file.option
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
    end
}
