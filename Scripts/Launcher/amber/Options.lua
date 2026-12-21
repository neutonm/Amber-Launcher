-- FILE:        amber/Options.lua

local options = {
    "windowmode",
    "windowwidth",
    "windowheight",
    "rendermode",
    "languagecore",
    "languagemod",
    "laa",
    "ui",
    "strafe",
    "standardstrafe",
    "mouselook",
    "mouselookstart",
    "mouselookcaps",
    "rendermaxwidth",
    "rendermaxheight",
    "tviewdist",
    "treehints",
    "quicksave",
    "quickload",
    "mouselookkey",
    "doublespeedkey",
    "autorunkey",
    "inventorykey",
    "characterscreenkey",
    "mousewheelfly",
    "quicksavescount",
    "nodeathmovie",
    "nointro",
    "blockedshots",
    "unconsciousinfo",
    "rightclickexit",
    "turnspeed",
    "fastturnspeed",
    "partyturnspeed",
    "monsterturnspeed"
}

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    for _, id in ipairs(options) do
        AL_RegisterOption(GAME_OPTIONS[id])
    end
    AL_RegisterGameBindings()
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    for _, id in ipairs(options) do
        AL_UnregisterOption(id)
    end
    AL_UnregisterGameBindings()
end
