-- FILE:        mm7/Localisation.lua

function events.GameActivated(gameID)

    if gameID ~= MODID.MM7 then return end
    GAME_LOCALES = AL_CreateGameLocales(GAME_CURRENT.baseGame)
    local assets = FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Assets")
    for _, locale in ipairs(GAME_LOCALES) do
        locale.core = FS.PathResolveCaseInsensitive(assets,
            "local-mm7-"..locale.code:sub(1, 2).."-core.jpg") or locale.core
    end
    AL.CommandAdd("Localisation", AL_ConfigureLocalisation, -40)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.MM7 then return end
    AL.CommandRemove("Localisation")
    GAME_LOCALES = {}
end
