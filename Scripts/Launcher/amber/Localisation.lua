-- FILE:        amber/Localisation.lua

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    GAME_LOCALES = AL_CreateGameLocales(GAME_CURRENT.baseGame)
    GAME_LOCALES[#GAME_LOCALES + 1] = {name = "Ukrainian", code = "uk_ua", coreAvailable = false}
    GAME_LOCALES[#GAME_LOCALES + 1] = {name = "Hungarian", code = "hu_hu", coreAvailable = false}
    for _, locale in ipairs(GAME_LOCALES) do
        if locale.code == "ru_ru" then locale.modRequires = {"cyrillic"} end
        if locale.code ~= "en_en" then
            locale.modArchive = AL_LocalisationArchive("amber_mod", locale.code) or
                FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Archives", "amber_mod-"..locale.code..".zip")
        end
        locale.modAvailable = locale.code == "en_en" or lfs.attributes(locale.modArchive, "mode") == "file"
        if locale.modAvailable then
            locale.mod          = FS.PathResolveCaseInsensitive(
                FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Assets"),
                "local-amber-"..locale.code:sub(1, 2).."-mod.png") or ""
        end
    end
    AL.CommandAdd("Localisation", AL_ConfigureLocalisation, -40)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandRemove("Localisation")
    GAME_LOCALES = {}
end
