return {
    id          = "coloredbarrels",
    games       = {"AMBER", "AMBERBETA", "MM7"},
    name        = "Colored Barrels",
    version     = "1.0.0",
    website     = "https://mightandmagicmod.com",
    author      = "Henrik Chukhran",
    category    = {"visual", "interface"},
    impact      = "minor",
    download    = false,
    description = "Colors full barrels by attribute. Turn off enhanced hints to keep the original barrel names.",
    install = {
        {src = "Assets/xbarrels.BITMAPS.lod", dst = "Data/xbarrels.BITMAPS.lod", autoclear = true},
        {src = "Assets/xbarrels.SPRITES.lod", dst = "Data/xbarrels.SPRITES.lod", autoclear = true},
        {src = "Assets/ColoredBarrels.lua", dst = "Scripts/General/ColoredBarrels.lua", autoclear = true},
    },
    options = {
        {id = "enhancedHints", title = "Enhanced hints", tooltip = "Show the attribute each barrel raises in its name.", type = UIWIDGET.CHECKBOX, default = true},
    },
}
