-- COMMAND:     ConfigTweaks
-- DESCRIPTION: Tweaks grayface's MM config for best gameplay experience

local _TweakerWizardEntries = {
    {
        tag = "windowmode",
        default = 1,
        {}, {}, {}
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
        tag = "mapicons",
        default = 0,
        { imagePath = "Data/Launcher/Assets/tweak-amber-mapicons-a.jpg" },
        { imagePath = "Data/Launcher/Assets/tweak-amber-mapicons-b.jpg" }
    },
    {
        tag = "desktoplink",
        default = 0,
        {},
        {}
    }
}

-- Amber defaults for installations where the mod archive omits mm7.ini.
local _DefaultGameIni = [[
[Settings]
AddDescriptions=1
RenderMaxWidth=1920
RenderMaxHeight=1080
QuickSavesKey=116
QuickLoadKey=119
MouseLook=1
MouseLookChangeKey=4
MouseLookBorder=-1
AlwaysStrafe=1
StandardStrafe=0
CapsLockToggleRun=0
QuickSavesCount=3
NoDeathMovie=0
NoIntro=0
InventoryKey=73
ToggleCharacterScreenKey=192
PlayMP3=1
MusicLoopsCount=0
DoubleSpeedKey=113
TurnSpeedNormal=100
TurnSpeedDouble=120
FixChests=1
MouseSensitivityX=35
MouseSensitivityAltModeX=75
MouseLookTempKey=0
CapsLockToggleMouseLook=1
MouseLookUseAltMode=0
MouseLookWhileRightClick=0
MouseWheelFly=1
AutorunKey=114
PaletteSMul=1
PaletteVMul=1.1
TurnBasedSpeed=1
TurnBasedPartySpeed=1
WindowWidth=-1
WindowHeight=480
StretchWidth=1
StretchWidthFull=1
StretchHeight=1
StretchHeightFull=1.067
BorderlessFullscreen=1
MipmapsCount=2
TurnBasedWalkDelay=0
PaperDollInChests=1
TreeHints=2
TrueColorTextures=0
HDWTRCount=14
HDWTRDelay=15
UILayout=UI
BlasterRecovery=4
HigherCloseRingsButton=1
MouseSensitivityDirectMul=0
MouseLookPermKey=0
FixMonstersBlockingShots=0
ShooterMode=0
DeadPlayerShowItemInfo=0
ViewDistanceD3D=12000
ExitDialogsWithRightButton=0

[MipmapsBase]
hwtrdr*=128
hdwtr???=32

[UILayout=UI]
Scale=1
PartyScale=1.11
StatusbarScale=0
StatusbarPlace=0
HideStatusbar=1
ShrinkStatusbar=1
MouseShiftY=30
FOVMul=1
PortraitsDistance=17
FlyEtcOnTop=1
FloatingScreens=0
]]

local function _ConfigTweaks()

    AL_print("[Game] Tweaking mm7 config...")

    if not AL_EnsureConfig(INI_PATH_GAME, _DefaultGameIni) then return false end
    local ini = AL.INILoad(INI_PATH_GAME)
    if not ini then
        AL_print("[Game] Failed to load INI file: "..INI_PATH_GAME)
        return false
    end

    -- Necessary changes
    AL.INISet(ini, "Settings", "NoIntro",   "0")
    AL.INISet(ini, "Settings", "tviewdist", "1600")
    AL.INISet(ini, "Settings", "TreeHints", "2")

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
                print("[Game] Failed:", err)
            end
        end
    end

    if uiResponse.mapicons then
        AL_UninstallMod("extramapicons")

        if uiResponse.mapicons == 0 then
            local ok, err = AL_InstallMod("extramapicons")
            if not ok then
                print("[Game] Failed:", err)
            end
        end
    end

    if not AL_IsModActive("coloredbarrels") then
        local ok, err = AL_InstallMod("coloredbarrels")
        if not ok then
            print("[Game] Failed:", err)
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

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandAdd("ConfigTweaks", _ConfigTweaks, -50)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandRemove("ConfigTweaks")
end
