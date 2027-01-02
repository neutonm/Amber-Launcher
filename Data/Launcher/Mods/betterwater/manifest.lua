return {
    id          = "betterwater",
    games       = {"AMBER", "AMBERBETA", "MM7"},
    name        = "Better Water",
    version     = "1.2.0",
    website     = "https://mightandmagicmod.com",
    author      = "Henrik Chukhran",
    category    = {"visual"},
    impact      = "minor",
    download    = false,
    description = "Replaces outdoor terrain water with rolling waves in Direct3D. Works with the original sky and leaves fountains unchanged.",
    exclusive   = {"Scripts/General/ModWater.lua", "Data/terrainwater.bitmaps.lwd"},
    install     = {
        {src = "Assets/terrainwater.bitmaps.lwd", dst = "Data/terrainwater.bitmaps.lwd", autoclear = true},
        {src = "Assets/ModWater.lua", dst = "Scripts/General/ModWater.lua", autoclear = true},
    },
    options = {
        {
            id      = "terrainWater", title = "Terrain water",
            tooltip = "Use animated water outdoors. Turn this off to restore the original water and disable vertex waves.",
            type    = UIWIDGET.CHECKBOX, default = true,
        },
        {
            id      = "waterWaves", title = "Vertex waves",
            tooltip = "Raise and lower the surface of nearby open water. Shorelines stay fixed.",
            type    = UIWIDGET.CHECKBOX, default = true,
        },
    },
}
