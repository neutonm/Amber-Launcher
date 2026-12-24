-- COMMAND:     ConfigTweaks
-- DESCRIPTION: Tweaks grayface's MM config for best gameplay experience

local _TweakerWizardEntries = {
    {
        tag = "windowmode",
        default = 1,
        {}, {}, {}
    },
    {
        tag = "rendermode",
        {},
        {}
    },
    {
        tag = "keyboard",
        default = 0,
        { imagePath = "Data/Launcher/Assets/tweak-mm7-modern.png" },
        { imagePath = "Data/Launcher/Assets/tweak-mm7-classical.png" }
    },
    {
        tag = "strafe",
        default = 0,
        { imagePath = "Data/Launcher/Assets/tweak-mm7-strafe-a.gif" },
        { imagePath = "Data/Launcher/Assets/tweak-mm7-strafe-b.gif" },
    },
    {
        tag = "gui",
        default = 0,
        { imagePath = "Data/Launcher/Assets/tweak-mm7-gui-a.jpg" },
        { imagePath = "Data/Launcher/Assets/tweak-mm7-gui-b.jpg" }
    },
    {
        tag = "david",
        default = 1,
        { imagePath = "Data/Launcher/Assets/tweak-mm7-daveher-a.jpg" },
        { imagePath = "Data/Launcher/Assets/tweak-mm7-daveher-b.jpg" }
    },
    {
        tag = "desktoplink",
        default = 0,
        {},
        {}
    }
}

local function _ConfigTweaks()

    AL_print("[Game] Tweaking mm7 config...")

    local ini = AL.INILoad(INI_PATH_GAME)
    if not ini then
        AL_print("[Game] Failed to load INI file: "..INI_PATH_GAME)
        return false
    end

    -- Necessary changes
    AL.INISet(ini, "Settings", "NoIntro",         "0")
    AL.INISet(ini, "Settings", "ViewDistanceD3D", "16000")

    local uiResponse = AL.UICall(UIEVENT.MODAL_TWEAKER, AL_TweakerText(_TweakerWizardEntries))
    if not uiResponse or uiResponse.status ~= true then
        AL.INIClose(ini)
        return false
    end

    if not AL_ApplyDisplaySettings(ini, uiResponse) then
        AL.INIClose(ini)
        return false
    end

    if not AL_ApplyKeyboardLayout(ini, uiResponse.keyboard, uiResponse.strafe) then
        AL.INIClose(ini)
        return false
    end

    if uiResponse.gui then
        AL.INISet(ini, "Settings", "UILayout", uiResponse.gui == 0 and "UI" or "0")
    end

    if uiResponse.david then
        AL_UninstallMod("davidsprites")

        if uiResponse.david == 0 then
            local ok, err = AL_InstallMod("davidsprites")
            if not ok then
                AL_print("[Game] Failed to install foliage: "..tostring(err))
                AL.INIClose(ini)
                return false
            end
        end
    end

    if not AL_IsModActive("coloredbarrels") then
        local ok, err = AL_InstallMod("coloredbarrels")
        if not ok then
            AL_print("[Game] Failed to install colored barrels: "..tostring(err))
        end
    end

    if uiResponse.desktoplink then

        if uiResponse.desktoplink == 0 then
            local exe    = FS.PathJoin(LAUNCHER_PATH, LAUNCHER_EXECUTABLE)
            if not FS.CreateDesktopLink(GAME_MOD_ID_TITLE, exe, FS.PathJoin(LAUNCHER_PATH, LAUNCHER_ICON),
                "-game "..GAME_MOD_ID_NAME) then
                AL_print("[Game] Failed to create desktop shortcut")
            end
        end
    end

    local saved = AL.INISave(ini, INI_PATH_GAME)

    AL_print("[Game] Tweaking done!")
    AL.INIClose(ini)

    sleep(1) -- give that ui time to close

    return saved and true or false
end

function events.GameActivated(gameID)

    if gameID ~= MODID.MM7 then return end
    AL.CommandAdd("ConfigTweaks", _ConfigTweaks, -50)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.MM7 then return end
    AL.CommandRemove("ConfigTweaks")
end
