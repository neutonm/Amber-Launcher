
-- Figure out OS through lua
function os.name()
	return _OS_NAME
end

-- enums
UIEVENT = {
    NULL                = 0,  -- Empty Window
    DEBUG               = 1,  -- Debug console
    PRINT               = 2,  -- Print text into currernt text-view widget
    MAIN                = 3,  -- Revert back to main window (ASYNC)
    PLAY                = 4,  -- Launch game
    EXITAPP             = 5,  -- Exits launcher
    AUTOCONFIG          = 6,  -- Autoconfig wizard (ASYNC)
    MODAL_CLOSE         = 7,  -- Closes current modal window
    MODAL_MESSAGE       = 8,  -- Modal: Show Message
    MODAL_QUESTION      = 9,  -- Modal: Ask question
    MODAL_GAMENOTFOUND  = 10,  -- Modal: game-not-found error + specify path
    MODAL_TWEAKER       = 11, -- Modal: Wizard for game tweaks
    MODAL_LOCALISATION  = 12, -- Modal: Select language for game and mod
    MODAL_OPTIONS       = 13, -- Modal: All in one options tweaker
    MODAL_MODS          = 14, -- Modal: Mod Manager
    MODAL_TOOLS         = 15, -- Modal: External App/Command launcher
    MODAL_UPDATER       = 16, -- Modal: Auto Update
    LANGUAGE            = 17, -- Launcher language and game UI texts
    STATUSBAR           = 18,
    PROGRESS            = 19,
    DOWNLOAD            = 20,
    UNINSTALL           = 21, -- Uninstall wizard (ASYNC)
    MAX                 = 22
}

UIWIDGET = {
    NULL                = 0,
    RADIO               = 1,
    CHECKBOX            = 2,
    POPUP               = 3,
    EDIT                = 4,
    LISTBOX             = 5,
    LINE                = 6,
    KEY                 = 7,
    MAX                 = 8
}

UISIDEBUTTON = {
    NULL                = 0,
    MAIN                = 1,
    SETTINGS            = 2,
    MODS                = 3,
    TOOLS               = 4,
    UPDATE              = 5,
    WEB_HOMEPAGE        = 6,
    WEB_DISCORD         = 7,
    MAX                 = 8
}
UISIDEBUTTON_NAMES = {}
for k, v in pairs(UISIDEBUTTON) do
    UISIDEBUTTON_NAMES[v] = k
end

GAME_NULL = {
    key             = "NULL",
    name            = "null",
    title           = "(null)",
    exeName         = "null.exe",
    iniName         = "null.ini",
    folderNames     = function()
        return {
            "(null)",
        }
    end,
    basePaths       = function()
        return {
            "(null)",
        }
    end
}
GAMEID                  = GAMEID or {}
local idx               = #GAMEID + 1
GAMEID[idx]             = GAME_NULL
GAMEID[GAME_NULL.key]   = GAME_NULL
GAME_NULL.id            = idx
GAME_CURRENT            = GAME_NULL
GAME_DEFAULT_KEY        = "AMBER"
GAMES_FOLDER            = "Games"

MODID = {
    NULL                = 0,
    AMBER               = 1,
    AMBERENROTH         = 2,
    AMBERMERGE          = 3,
    MM6                 = 4,
    MM7                 = 5,
    MM8                 = 6,
    OPENENROTH7         = 7,
    MMERGE              = 8,
    AMBERBETA           = 9,
    MAX                 = 10
}
MODID_NAMES = {
    [MODID.NULL]        = "null",
    [MODID.AMBER]       = "amber",
    [MODID.AMBERBETA]   = "amber-beta",
    [MODID.AMBERENROTH] = "amberenroth",
    [MODID.AMBERMERGE]  = "ambermerge",
    [MODID.MM6]         = "mm6",
    [MODID.MM7]         = "mm7",
    [MODID.MM8]         = "mm8",
    [MODID.OPENENROTH7] = "enroth7",
    [MODID.MMERGE]      = "mmerge",
}

MODID_TITLE = {
    [MODID.NULL]        = "(null)",
    [MODID.AMBER]       = "Amber Island",
    [MODID.AMBERBETA]   = "Amber Island Beta",
    [MODID.AMBERENROTH] = "Amber Island (Open Enroth)",
    [MODID.AMBERMERGE]  = "Amber Island (Merge Mod)",
    [MODID.MM6]         = "Might & Magic 6",
    [MODID.MM7]         = "Might & Magic 7",
    [MODID.MM8]         = "Might & Magic 8",
    [MODID.OPENENROTH7] = "Might & Magic 7 (Open Enroth)",
    [MODID.MMERGE]      = "Merge Mod",
}

-- Variables
OS_NAME                 = OS_NAME or os.name()
GAME_FOLDER_NAME        = {}
GAME_EXECUTABLE_FOLDERS = {}
GAME_BASE_PATHS         = {}
GAME_EXECUTABLE_NAME    = GAME_NULL.exeName
GAME_MOD_ID             = MODID.NULL
GAME_MOD_ID_NAME        = GAME_NULL.name
GAME_MOD_ID_TITLE       = GAME_NULL.title
GAME_MOD_VERSION        = 0
GAME_MOD_BUILD          = 0
GAME_MOD_VERSION_STR    = "0.0.0"
GAME_MOD_VERSION_LABEL  = ""

LAUNCHER_PATH           = lfs.currentdir() or ""
LAUNCHER_ICON           = OS_NAME == "Windows" and LAUNCHER_EXECUTABLE or LAUNCHER_NAME..".ico"
LAUNCHER_BUILD          = LAUNCHER_BUILD or _BUILD_NUMBER
LAUNCHER_VERSION        = LAUNCHER_VERSION or 100

UPDATER_REQUEST_DELAY_MS     = 1000
UPDATER_COOLDOWN_SECONDS     = 60
UPDATER_CONFIG_TIMEOUT_MS    = 5000
UPDATER_URL                  = "https://mightandmagicmod.com/updater/"

-- OS Separator
if OS_NAME == "Windows" then 
    OS_FILE_SEPARATOR = '\\'
else
    OS_FILE_SEPARATOR = '/'
end

GAME_LAYOUT             = nil
GAME_DESTINATION_FOLDER = nil
GAME_DESTINATION_PATH   = nil
GAME_LOCALES            = {}
MOD_ACTIVE_PATH         = nil

INI_PATH_LAUNCHER       = LAUNCHER_PATH..OS_FILE_SEPARATOR.."launcher.ini"
INI_PATH_PROJECT        = nil
INI_PATH_GAME           = nil
INI_PATH_MOD            = nil
