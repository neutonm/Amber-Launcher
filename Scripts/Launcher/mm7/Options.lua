-- FILE:        mm7/Options.lua

local options = {
    "windowmode",
    "windowwidth",
    "windowheight",
    "rendermode",
    "languagecore",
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

    if gameID ~= MODID.MM7 then return end
    for _, id in ipairs(options) do
        AL_RegisterOption(GAME_OPTIONS[id])
    end
    AL_RegisterGameBindings()
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.MM7 then return end
    for _, id in ipairs(options) do
        AL_UnregisterOption(id)
    end
    AL_UnregisterGameBindings()
end
