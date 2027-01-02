return {
    id          = "skydome",
    games       = {"AMBER", "AMBERBETA", "MM7"},
    name        = "Sky Dome",
    version     = "1.1.0",
    website     = "https://mightandmagicmod.com",
    author      = "Henrik Chukhran",
    category    = {"visual"},
    impact      = "minor",
    download    = false,
    description = "Adds dawn and dusk. Direct3D also adds drifting clouds and stars.",
    exclusive   = {"Scripts/General/ModSky.lua"},
    install     = {
        {src = "Assets/ModSky.lua", dst = "Scripts/General/ModSky.lua", autoclear = true},
    },
    options = {
        {
            id      = "sunAndMoon", title = "Sun and moon",
            tooltip = "Show the sun and moon as they move across the sky. All other sky effects stay visible.",
            type    = UIWIDGET.CHECKBOX, default = true,
        },
        {
            id      = "waterLighting", title = "Water lighting",
            tooltip = "Reflect the sky, sun and moon on outdoor water, including along the shore. Requires Direct3D.",
            type    = UIWIDGET.CHECKBOX, default = true,
        },
    },
}
