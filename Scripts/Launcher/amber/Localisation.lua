-- FILE:        amber/Localisation.lua

local _ModLocalisationFiles = {
    "Scripts/Localization/Quests.lua",
    "Scripts/Localization/Common.lua",
    "Scripts/Localization/Scripts.lua",
    "Data/koc3.ICONS.LOD"
}

local function _FreeMod(locale, root)

    for _, relative in ipairs(_ModLocalisationFiles) do
        local path = FS.PathResolveCaseInsensitive(root, relative)
        if path and not os.remove(path) then
            AL_print("[Game] Failed to remove localisation file: "..path)
            return false
        end
    end
    return true
end

local function _LocaliseMod(locale, root)

    if locale.code == "en_en" then return true end
    local archive = AL_LocalisationArchive("amber_mod", locale.code)
    return archive and FS.DirectoryEnsure(root) and AL.ArchiveExtract(archive, root) or false
end

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    GAME_LOCALES = AL_CreateGameLocales(GAME_CURRENT.baseGame)
    for _, locale in ipairs(GAME_LOCALES) do
        locale.core = FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Assets",
            "local-amber-"..locale.code:sub(1, 2).."-core.png")
        if locale.code == "en_en" or AL_LocalisationArchive("amber_mod", locale.code) then
            locale.modCb        = _LocaliseMod
            locale.modAvailable = true
            locale.mod          = ""
            if locale.code == "en_en" then
                locale.modFreeCb = _FreeMod
                locale.mod       = FS.PathJoin(LAUNCHER_PATH, "Data", "Launcher", "Assets", "local-amber-en-mod.png")
            end
        end
    end
    AL.CommandAdd("Localisation", AL_ConfigureLocalisation, -40)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandRemove("Localisation")
    GAME_LOCALES = {}
end
