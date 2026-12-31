#include "UpdateFiles.h"
#include "LauncherLog.h"
#include "core/core.hxx"
#include <core/stdint.h>
#include "core/hfile.h"
#include <core/keybuf.h>
#include "draw2d/draw2d.hxx"
#include "draw2d/guictx.hxx"
#include <ext/miniz.h>
#include "gui/gui.hxx"
#include "osbs/osbs.hxx"
#include "sewer/types.hxx"
#include "version.h"
#include <commands/regedit.h>
#include <AmberLauncherGUI.h>
#include <AmberLauncherCore.h>

#include <inet/inet.h>
#include <inet/httpreq.h>
#include <encode/json.h>
#include <encode/url.h>
#include <core/common.h>
#include <core/appcore.h>
#include <osbs/bmutex.h>
#include <osbs/bthread.h>
#include <osbs/btime.h>
#include <sewer/bstd.h>
#include <sewer/sewer.h>

#include <nappgui.h>
#include <res_app.h>

#include <assert.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#ifdef __linux__
#include <gio/gio.h>
#include <gdk/gdk.h>
#endif

/* Keep NAppGUI's member type check unevaluated under UBSan. */
#undef CHECK_STRUCT_MEMBER_TYPE
#define CHECK_STRUCT_MEMBER_TYPE(type, member, mtype) \
    ((void)sizeof(&((type*)0)->member == (mtype*)&((type*)0)->member))

/******************************************************************************
 * WINDOWS
 ******************************************************************************/

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <fcntl.h>
#include <io.h>
#endif

/******************************************************************************
 * CONSTANTS
 ******************************************************************************/

static const char *_sDefaultUpdaterURL = "https://mightandmagicmod.com/updater/";

static const char *_sLua_LAUNCHER_VERSION =
    "LAUNCHER_VERSION";
static const char *_sLua_MOD_VERSION =
    "GAME_MOD_VERSION";
static const char *_sLua_MOD_BUILD =
    "GAME_MOD_BUILD";

const char* EUIEventTypeStrings[] = {
    "NULL",
    "DEBUG",
    "PRINT",
    "MAIN",
    "PLAY",
    "EXITAPP",
    "AUTOCONFIG",
    "MODAL_CLOSE",
    "MODAL_MESSAGE",
    "MODAL_QUESTION",
    "MODAL_GAMENOTFOUND",
    "MODAL_TWEAKER",
    "MODAL_LOCALISATION",
    "MODAL_OPTIONS",
    "MODAL_MODS",
    "MODAL_TOOLS",
    "MODAL_UPDATER",
    "LANGUAGE",
    "STATUSBAR",
    "PROGRESS",
    "DOWNLOAD",
    "UNINSTALL",
    NULL
};

#define AL_PRINTF_BUFFER_SIZE               2048

#define PANEL_DEFAULT_W                     640.f
#define PANEL_DEFAULT_H                     480.f
#define LAYOUT_DEFAULT_MARGIN               4.f
#define TITLE_PNG_W                         672.f
#define TITLE_PNG_H                         200.f
#define ICO_PNG_W                           32.f
#define ICO_PNG_H                           32.f
#define IMAGE_DEFAULT_W                     480.f
#define IMAGE_DEFAULT_H                     320.f

/* shortcut */
static const real32_t _fDefMarg             = 4.0f;
static const real32_t _fMinBtnWidth         = 128.f;

#define MODAL_OPT_NULL                      1000
#define MODAL_OPT_A                         1001
#define MODAL_OPT_B                         1002
#define MODAL_OPT_MAX                       (MODAL_OPT_A + MAX_OPT_ELEMS)
#define MODAL_CANCEL                        (MODAL_OPT_MAX + 1)
#define MODAL_ACCEPT                        (MODAL_OPT_MAX + 2)
#define MODAL_BROWSE                        (MODAL_OPT_MAX + 3)
#define MODAL_PREVIOUS                      (MODAL_OPT_MAX + 4)
#define MODAL_NEXT                          (MODAL_OPT_MAX + 5)
#define MODAL_UPDATE_APP                    (MODAL_OPT_MAX + 6)
#define MODAL_UPDATE_CHECK                  (MODAL_OPT_MAX + 7)

typedef enum
{
    GUIOP_CONFIGURE,
    GUIOP_UNINSTALL,
    GUIOP_SWITCH_GAME,
    GUIOP_MODS,
    GUIOP_SETTINGS,
    GUIOP_UPDATE,
    GUIOP_CHECK_UPDATES
} EGUIOperation;

enum
{
    UPDATE_CHECK_AVAILABLE = 1,
    UPDATE_CHECK_FAILED    = 2,
    UPDATE_CHECK_PARTIAL   = 4
};

typedef struct
{
    Window             *pWindow;
    GUIOptElement      *pElement;
} GUIKeyCapture;

static const struct
{
    vkey_t              eKey;
    unsigned int        dCode;
} _tOptionKeys[] = {
    {ekKEY_A, 65}, {ekKEY_B, 66}, {ekKEY_C, 67}, {ekKEY_D, 68},
    {ekKEY_E, 69}, {ekKEY_F, 70}, {ekKEY_G, 71}, {ekKEY_H, 72},
    {ekKEY_I, 73}, {ekKEY_J, 74}, {ekKEY_K, 75}, {ekKEY_L, 76},
    {ekKEY_M, 77}, {ekKEY_N, 78}, {ekKEY_O, 79}, {ekKEY_P, 80},
    {ekKEY_Q, 81}, {ekKEY_R, 82}, {ekKEY_S, 83}, {ekKEY_T, 84},
    {ekKEY_U, 85}, {ekKEY_V, 86}, {ekKEY_W, 87}, {ekKEY_X, 88},
    {ekKEY_Y, 89}, {ekKEY_Z, 90}, {ekKEY_0, 48}, {ekKEY_1, 49},
    {ekKEY_2, 50}, {ekKEY_3, 51}, {ekKEY_4, 52}, {ekKEY_5, 53},
    {ekKEY_6, 54}, {ekKEY_7, 55}, {ekKEY_8, 56}, {ekKEY_9, 57},
    {ekKEY_F1, 112}, {ekKEY_F2, 113}, {ekKEY_F3, 114}, {ekKEY_F4, 115},
    {ekKEY_F5, 116}, {ekKEY_F6, 117}, {ekKEY_F7, 118}, {ekKEY_F8, 119},
    {ekKEY_F9, 120}, {ekKEY_F10, 121}, {ekKEY_F11, 122}, {ekKEY_F12, 123},
    {ekKEY_F13, 124}, {ekKEY_F14, 125}, {ekKEY_F15, 126}, {ekKEY_F16, 127},
    {ekKEY_F17, 128}, {ekKEY_F18, 129}, {ekKEY_F19, 130}, {ekKEY_NUM0, 96},
    {ekKEY_NUM1, 97}, {ekKEY_NUM2, 98}, {ekKEY_NUM3, 99}, {ekKEY_NUM4, 100},
    {ekKEY_NUM5, 101}, {ekKEY_NUM6, 102}, {ekKEY_NUM7, 103}, {ekKEY_NUM8, 104},
    {ekKEY_NUM9, 105}, {ekKEY_RETURN, 13}, {ekKEY_NUMRET, 13}, {ekKEY_SPACE, 32},
    {ekKEY_TAB, 9}, {ekKEY_BACK, 8}, {ekKEY_HOME, 36}, {ekKEY_END, 35},
    {ekKEY_PAGEUP, 33}, {ekKEY_PAGEDOWN, 34}, {ekKEY_INSERT, 45}, {ekKEY_SUPR, 46},
    {ekKEY_LEFT, 37}, {ekKEY_UP, 38}, {ekKEY_RIGHT, 39}, {ekKEY_DOWN, 40},
    {ekKEY_NUMMULT, 106}, {ekKEY_NUMADD, 107}, {ekKEY_NUMMINUS, 109}, {ekKEY_NUMDECIMAL, 110},
    {ekKEY_NUMDIV, 111}, {ekKEY_NUMLOCK, 144}, {ekKEY_CAPS, 20}, {ekKEY_BSLASH, 220},
    {ekKEY_RCURLY, 221}, {ekKEY_LCURLY, 219}, {ekKEY_SEMICOLON, 186}, {ekKEY_QUEST, 222},
    {ekKEY_COMMA, 188}, {ekKEY_MINUS, 189}, {ekKEY_PERIOD, 190}, {ekKEY_GTLT, 226},
    {ekKEY_GRAVE, 192}, {ekKEY_PLUS, 187},
};

typedef struct GUIOperation
{
    struct GUIUpdateCheck *pAcceptedUpdate;
    AppGUI             *pApp;
    Mutex              *pMutex;
    String             *sLog;
    String             *sPreviousStatus;
    TextView           *pTextView;
    Progress           *pProgress;
    Window             *pWindow;
    EGUIOperation       eType;
    real32_t            fProgress;
    Label              *pFilePath;
    Label              *pFileBytes;
    String             *sPendingPath;
    uint64_t            dProcessedBytes;
    uint64_t            dDownloadStart;
    uint32_t            dDisplayedSeconds;
    uint64_t            dTotalBytes;
    bool_t              bProgressChanged;
    bool_t              bRestore;
    String             *sCommand;
    bool_t              bCancelled;
    bool_t              bCommitting;
    bool_t              bUIWaiting;
    bool_t              bUIProcessing;
    bool_t              bUIReady;
    EUIEventType        eUIEvent;
    const SVar         *pUIArgs;
    unsigned int        dUIArgs;
    SVarKeyBundle       tUIResult;
} GUIOperation;

typedef struct GUIDownload
{
    GUIOperation        tOperation;
    String             *sURL;
    const char         *sManifest;
    const char         *sDestination;
    const char         *sRevision;
    bool_t              bLocalisation;
    bool_t              bInstalling;
    Cell               *pNext;
    Cell               *pCancel;
    bool_t              bCloseOnSuccess;
    bool_t              bDone;
    bool_t              bSuccess;
} GUIDownload;

typedef struct LocaleUpdate
{
    String               *sURL;
    String               *sDestination;
    String               *sIndex;
    InetUpdaterJSONData  *pManifest;
    struct LocaleUpdate  *pNext;
} LocaleUpdate;

typedef struct
{
    InetUpdaterJSONData *pLauncher;
    InetUpdaterJSONData *pMod;
    LocaleUpdate       *pLocales;
    Http               *pHttp;
    String             *sOrigin;
    AppGUI             *pApp;
    bool_t              bStopped;
    uint64_t            dDeadline;
    GUIOperation       *pOutput;
    GUIOperation       *pCancelOperation;
    ArrPt(String)      *pUpdatePaths;
    uint64_t            dVerifiedBytes;
    uint64_t            dTotalBytes;
} InetUpdaterSession;

typedef struct
{
    InetUpdaterSession *pSession;
    uint64_t            dFileSize;
} FileVerification;

typedef struct GUIUpdateCheck
{
    InetUpdaterSession  tSession;
    uint32_t            dResult;
    AppGUI             *pApp;
    String             *sLauncherURL;
    String             *sModURL;
    ArrPt(String)      *pPackages;
    int32_t             dLauncherVersion;
    int32_t             dModVersion;
    int32_t             dModBuild;
    unsigned int        dGameID;
    unsigned int        dGeneration;
    bool_t              bOfferUpdate;
    uint64_t            dDeadline;
} GUIUpdateCheck;

static struct
{
    Mutex              *pMutex;
    String             *sCooldownPath;
    uint64_t            dCooldownUntil;
    uint32_t            dDelayMS;
    uint32_t            dCooldownSeconds;
    uint32_t            dConfigTimeoutMS;
    bool_t              bConfigured;
    bool_t              bUpdateFailed;
} _tUpdater;

/******************************************************************************
 * STATIC DECLARATIONS
 ******************************************************************************/

 /**
  * @relatedalso GUI
  * @brief       Prints text to stdout and to currently active textview widget
  *
  * @param       fmt
  * @param       ...
  */
static void
_al_printf(AppGUI *pApp, const char* fmt, ...);

static void
_TitleImage_Set(AppGUI *pApp);

static Panel*
_Panel_GetLaunchError(AppGUI *pApp);

/**
 * @relatedalso Window
 * @brief       Centers window on screen
 *
 * @param       pWindow
 */
static void
_window_center(Window* pWindow);

/**
 * @relatedalso Panel
 * @brief       Returns root panel of the launcher
 * 
 * @param       pApp 
 * @return      Panel* 
 */
static Panel*
_Panel_GetRoot(AppGUI *pApp);

/**
 * @relatedalso GUI
 * @brief       Initializes NappGUI instance
 * 
 * @return      App* 
 */
static AppGUI*
_Nappgui_Start(void);

/**
 * @relatedalso GUI
 * @brief       Terminates and cleans up NappGUI instance
 *
 * @param       pApp
 */
static void 
_Nappgui_End(AppGUI **pApp);

/**
 * @relatedalso GUI
 * @brief       Shows modal window
 *
 * @param       pApp
 * @param       pPanel
 * @param       sTitle
 */
static uint32_t
_Nappgui_ShowModal( AppGUI *pApp, Panel *pPanel, const char* sTitle);

static unsigned int
_RowForPage(unsigned int dPage, unsigned int dPageMax);

static Panel*
_Panel_TweakerDescription(AppGUI *pApp);

static Panel*
_Panel_TweakerOptionsSelector(AppGUI *pApp);

static Panel*
_Panel_TweakerButtons(AppGUI *pApp);

static void
_LocalisationFillPopup(AppGUI *pApp, PopUp *pPop, ELocTier eTier);

static bool_t
_Operation_Start(AppGUI *pApp, EGUIOperation eType);

static void
_Operation_Progress(AppGUI *pApp, real32_t fProgress);

static void
_Operation_SetProgress(GUIOperation *pOperation, real32_t fProgress);

static void
_Operation_Log(GUIOperation *pOperation, const char *sText);

static bool_t
_Operation_Cancelled(GUIOperation *pOperation);

static void
_Transfer_Log(AppGUI *pApp, GUIOperation *pOutput, const char *sFormat, ...);

static bool_t
_Download_Show(AppGUI *pApp, const char *sManifest, const char *sDestination,
    const char *sRevision, bool_t bCloseOnSuccess, const char *sTitle);

static void
_Nappgui_Update(AppGUI *pApp, const real64_t prtime, const real64_t crtime);

static SVarTable*
_SVar_TableNew(size_t dInitialCap);

static void
_SVar_TableAdd(SVarTable *pTable, const char *sKey, const SVar *pVal);

#ifdef _WIN32
static void
_Win32_SetupConsole(void);
#endif

static uint32_t
_LocalisationIndex(const AppGUI *pApp, ELocTier eTier, uint32_t dChoice);

static const SVar *
_SVar_Field(const SVarTable *pTable, const char *sKey);

static const SVar *
_SVar_Index(const SVarTable *pTable, size_t dIndex);

static void
_SVar_String(SVar *pValue, const char *sText);

static void
_Options_Free(GUIOptions **pOptions);

static GUIOptions *
_Options_Load(AppGUI *pApp, const SVarTable *pTable);

static bool_t
_Options_Show(GUIOptions *pOptions, const char *sTitle);

static SVarTable *
_Options_Values(const GUIOptions *pOptions);

static Panel*
_Panel_GetModalOptionSubpanel(GUIOptions *pOptions, unsigned int dFirst, unsigned int dEnd, real32_t fHeight);

static void
_Mods_Clear(AppGUI *pApp);

static String *
_Mod_Text(const SVarTable *pTable, const char *sKey);

static Panel*
_Panel_GetModalModManagerSubpanel(AppGUI *pApp, const unsigned int dModIndex);

static Panel*
_Panel_GetModalToolsSubpanel(AppGUI *pApp);

static Panel*
_Panel_GetModalUpdaterSubpanel(AppGUI *pApp);

static const char *
_AutoUpdate_NetworkError(ierror_t eError);

static void
_AutoUpdate_InitLimiter(AppGUI *pApp);

static uint64_t
_AutoUpdate_RetryAfter(const char *sValue);

static void
_AutoUpdate_SetCooldown(InetUpdaterSession *pSession, uint32_t dStatus, const char *sRetryAfter);

/**
 * @relatedalso GUIOperation
 * @brief       Creates the file details row above the progress bar.
 *
 * @param       bar    Overall progress bar.
 * @param       path   Receives the filename label.
 * @param       bytes  Receives the processed byte count label.
 * @return      Layout containing the file details and progress bar.
 */
static Layout *
_FileProgress(Progress *bar, Label **path, Label **bytes);

static Stream *
_AutoUpdate_Get(InetUpdaterSession *pSession, const char *sURL,
    uint32_t *pStatus, ierror_t *pError);

static InetUpdaterJSONData *
_AutoUpdate_LoadManifest(AppGUI *pApp, InetUpdaterSession *pSession, const char *sURL);

static void
_AutoUpdate_CheckVersions(
    int32_t dLauncherVersion,
    int32_t dModVersion,
    int32_t dModBuild,
    const InetUpdaterJSONData *pLauncher,
    const InetUpdaterJSONData *pMod,
    bool_t *bLauncherUpdate,
    bool_t *bModUpdate);

static void
_AutoUpdate_LogModVersion(AppGUI *pApp, const char *sLabel, int32_t dVersion);

static void
_AutoUpdate_RecordFailure(void);

static uint32_t
_AutoUpdate_CheckForUpdates(AppGUI *pApp, InetUpdaterSession *pSession, const GUIUpdateCheck *pCheck);

static String *
_AutoUpdate_FileURL(const char *sManifestURL, const char *sPath);

/**
 * @relatedalso InetUpdaterSession
 * @brief       Publishes completed bytes plus the current verification offset.
 *
 * @param       pSession  Active update.
 * @param       dOffset   Bytes processed in the current file.
 */
static void
_AutoUpdate_Progress(InetUpdaterSession *pSession, uint64_t dOffset);

/**
 * @relatedalso FileVerification
 * @brief       Reports partial progress until the digest has been checked.
 *
 * @param       pContext  Current verification.
 * @param       dBytes    Bytes hashed so far.
 */
static void
_AutoUpdate_HashProgress(void *pContext, uint64 dBytes);

/**
 * @relatedalso InetUpdaterSession
 * @brief       Checks the file size and digest, optionally reporting verification.
 *
 * @param       sPath     File to read, including a possible staging directory.
 * @param       pFile     Expected manifest entry.
 * @param       pSession  Active update, or NULL for a silent check.
 * @param       sLocal    Destination shown in the log.
 * @return      TRUE when the file matches the manifest.
 */
static bool_t
_AutoUpdate_FileMatches(const char *sPath, const InetUpdaterFile *pFile,
    InetUpdaterSession *pSession, const char *sLocal);

/**
 * @relatedalso InetUpdaterSession
 * @brief       Sums file sizes before verification starts.
 *
 * @param       pManifest  Manifest selected for this update.
 * @return      Total size in bytes, including reusable files.
 */
static uint64_t
_AutoUpdate_ManifestSize(InetUpdaterJSONData *pManifest);

static bool_t
_AutoUpdate_Update_DownloadFiles(
    AppGUI *pApp,
    InetUpdaterSession *pSession,
    InetUpdaterJSONData *pJson,
    const char *sManifestURL,
    const char *sDestination,
    bool_t bGameFiles,
    bool_t bForceDownload);

static bool_t
_AutoUpdate_Update(AppGUI *pApp, InetUpdaterSession *pSession, bool_t bForceDownload, const GUIUpdateCheck *pCheck);

static void
_UpdateCheck_Clear(GUIUpdateCheck *pCheck);

static uint32_t
_AutoUpdate_Run(AppGUI *pApp, bool_t bDownload, bool_t bForceDownload, GUIUpdateCheck *pCheck);

static void
_Operation_DispatchUI(GUIOperation *pOperation, Event *e);

static void
_Operation_Update(GUIOperation *pOperation);

static uint32_t
_Operation_Main(GUIOperation *pOperation);

static void
_Operation_Controls(AppGUI *pApp, bool_t bEnabled);

static void
_Operation_End(GUIOperation *pOperation, const uint32_t dResult);

static SVarKeyBundle
_Operation_UIRequest(GUIOperation *pOperation, EUIEventType eEvent,
    const SVar *pArgs, unsigned int dNumArgs);

static SVarKeyBundle
_ProcessUIEvent(AppCore *pAppCore, EUIEventType eEventType,
    const SVar *pUserData, const unsigned int dNumArgs);

static void
_StatusSet(AppGUI *pApp, const ResId sText);

static void
_StatusBar_Show(AppGUI *pApp, bool_t bVisible);

static void
_UpdateCheck_Result(AppGUI *pApp, uint32_t dResult);

static void
_UpdateCheck_Init(AppGUI *pApp, GUIUpdateCheck *pCheck);

static void
_UpdateCheck_Icon(AppGUI *pApp, bool_t bAvailable);

static uint32_t
_UpdateCheck_Main(GUIUpdateCheck *pCheck);

static void
_UpdateCheck_End(GUIUpdateCheck *pCheck, const uint32_t dResult);

static void
_ConfigUpdate_Complete(AppGUI *pApp);

static void
_UpdateCheck_Start(AppGUI *pApp);

/******************************************************************************
 * STATIC CALLBACK DECLARATIONS
 ******************************************************************************/

static void
_OptionKey_Label(GUIOptElement *pElem);

static void
_Callback_OptionDefaults(GUIOptions *pOptions, Event *e);

static unsigned int
_Option_Choice(const GUIOptElement *pElem);

static void
_Options_Update(GUIOptions *pOptions);

static void
_Mods_Update(AppGUI *pApp);

static void
_Callback_ModOrder(AppGUI *pApp, Event *e);

static void
_Callback_OptionKeyCapture(GUIKeyCapture *pCapture, Event *e);

static void
_Callback_OptionMouseCapture(GUIKeyCapture *pCapture, Event *e);

static void
_Callback_OptionKeySelect(GUIOptions *pOptions, Event *e);

static void
_Callback_StartUpdate(AppGUI *pApp, Event *e);

static void
_Callback_OfferUpdate(AppGUI *pApp, Event *e);

static void
_Callback_Log(AppCore *pAppCore, const char *sMessage);

/**
 * @relatedalso GUI
 * @brief       Callback for sidebar buttons on main menu
 *
 * @param       pApp
 * @param       e
 */
static void
_Callback_OnButtonMainWindow(AppGUI* pApp, Event* e);

/**
 * @relatedalso GUI
 * @brief       Invokes cleanup on manual closing of the main window
 *
 * @param       pApp
 * @param       e
 */
static void
_Callback_OnCloseMainWindow(AppGUI* pApp, Event* e);

/**
 * @relatedalso GUI
 * @brief       Invokes cleanup on manual closing of the main window
 *
 * @param       pApp
 * @param       e
 */
static void
_Callback_OnCloseModalWindow(AppGUI* pApp, Event* e);

/**
 * @relatedalso GUI
 * @brief       Related to various UI events called from (mostly) Lua
 *
 * @param       pApp
 * @param       dEventID
 * @param       pUserData
 */
static SVarKeyBundle
_Callback_UIEvent(
    AppCore *pAppCore,
    uint32 dEventID,
    const SVar *pUserData,
    const unsigned int dNumArgs);


static void
_Callback_LocalisationPopupSelector(AppGUI *pApp, Event *e);

static void
_Callback_AutoConfigSelector(AppGUI *pApp, Event *e);

static void
_Callback_Uninstall(AppGUI *pApp, Event *e);

static void
_Callback_OnButtonModalModManager(AppGUI *pApp, Event *e);

static void
_Callback_OptionTabSelect(GUIOptions *pOptions, Event *e);

static void
_Callback_OnLabelModManagerSubpanel(String *pLabelText, Event *e);

static void
_Callback_ModSettings(GUIModElement *pMod, Event *e);

static void
_Callback_ModReadme(AppGUI *pApp, Event *e);

static void
_Mods_SetIcon(AppGUI *pApp);

static void
_Mods_SetRow(ListBox *pList, uint32_t dIndex, const GUIModElement *pMod);

static void
_Callback_ModDownload(AppGUI *pApp, Event *e);

static void
_Callback_ModDownloadRefresh(AppGUI *pApp, Event *e);

static void
_Download_Cancel(GUIDownload *pDownload);

static void
_Callback_DownloadButton(GUIDownload *pDownload, Event *e);

static void
_Callback_DownloadStart(GUIDownload *pDownload, Event *e);

static uint32_t
_Download_Main(GUIDownload *pDownload);

static void
_Download_Update(GUIDownload *pDownload);

static void
_Download_End(GUIDownload *pDownload, const uint32_t dResult);

static void
_Callback_OnModManagerListbox(AppGUI *pApp, Event *e);

static void
_Callback_OnButtonModalToolsLuaCall(GUIToolElement *pElem, Event *e);

/******************************************************************************
 * HEADER DEFINITIONS
 ******************************************************************************/

Panel *
Panel_Set(AppGUI *pApp, const EPanelType eType, FPanelFlags dFlags)
{
    Panel *pPanel       = NULL;
    const SVar tVersion = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAME_MOD_VERSION_LABEL");
    const SVar tGameID  = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAME_MOD_ID_NAME");
    const SVar tStatusBar = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "LAUNCHER_SHOW_STATUSBAR");

    if (pApp->pWidgets->pStatusVersion != NULL)
    {
        const char *sVersion = SVAR_IS_CONSTCHAR(tVersion) ? SVAR_GET_CONSTCHAR(tVersion) : "";
        String     *sLabel   = str_printf("%s%s%s", SVAR_IS_CONSTCHAR(tGameID) ? SVAR_GET_CONSTCHAR(tGameID) : "",
            str_empty_c(sVersion) ? "" : " ", sVersion);
        label_text(pApp->pWidgets->pStatusVersion, tc(sLabel));
        str_destroy(&sLabel);
    }

    pApp->pWidgets->pConfigureCell = NULL;
    pApp->pWidgets->pUILanguageCell = NULL;
    pApp->pWidgets->pPlayCell      = NULL;
    pApp->pWidgets->pProgressbar   = NULL;
    pApp->pWidgets->pConfigIntro   = NULL;
    pApp->pWidgets->pGamePopup     = NULL;
    pApp->pWidgets->pRestoreCheck  = NULL;
    pApp->eCurrentPanel = eType;
    _TitleImage_Set(pApp);

    if (IS_VALID(pApp->pWindows->pLayoutWindow))
    {
        layout_show_col(pApp->pWindows->pLayoutWindow, 0, TRUE);
    }

    switch (eType)
    {
    case CPANEL_NULL:
        pPanel = Panel_GetNull(pApp);
        break;

    case CPANEL_AUTOCONFIG:
    case CPANEL_UNINSTALL:
        if (IS_VALID(pApp->pWindows->pLayoutWindow))
        {
            layout_show_col(pApp->pWindows->pLayoutWindow, 0, FALSE);
        }
        pPanel = Panel_GetWizard(pApp,dFlags);
        break;

    case CPANEL_MAIN:
        pPanel = Panel_GetMain(pApp);
        break;

    case CPANEL_IMAGEDEMO:
        pPanel = Panel_GetImageDemo(pApp);
        break;

    case CPANEL_MODAL:
        pPanel = Panel_GetNull(pApp);
        break;

    case CPANEL_MAX:
    default:
        pPanel = Panel_GetNull(pApp);
        break;
    }

    pApp->pWindows->pPanelMain = pPanel;
    layout_panel_replace(pApp->pWindows->pLayoutMain, pPanel, 0, 1);
    _StatusBar_Show(pApp, !SVAR_IS_BOOL(tStatusBar) || SVAR_GET_BOOL(tStatusBar));

    return pPanel;
}

Panel* 
Panel_GetNull(AppGUI* pApp)
{
    Panel   *pPanelMain  = panel_create();
    Layout  *pLayoutMain = layout_create(1, 1);
    Label   *pLabelNull  = label_create();

    /* Label: Null */
    label_text(pLabelNull, "Null");
    label_multiline(pLabelNull, TRUE);

    /* Layout: Main */
    layout_hsize(pLayoutMain, 0, TITLE_PNG_W);
    layout_halign(pLayoutMain, 0, 0, ekCENTER);
    layout_valign(pLayoutMain, 0, 0, ekTOP);
    layout_margin(pLayoutMain, 4);
    layout_label(pLayoutMain, pLabelNull,0, 0);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    unref(pApp);
    return pPanelMain;
}

static void
_Uninstall_Options(AppGUI *pApp, Layout *pMain, bool_t bEnd)
{
    unsigned int i, rows = bEnd ? 2 : pApp->dBackupCount;
    Layout *pOptions = layout_create(1, rows);
    AppGUIWidgets *pWidgets = pApp->pWidgets;

    if (!bEnd)
    {
        for (i = 0; i < rows; ++i)
        {
            Button *pCheck = button_check();
            button_text(pCheck, tc(pApp->sBackupLabels[i]));
            button_state(pCheck, ekGUI_ON);
            layout_button(pOptions, pCheck, 0, i);
            pWidgets->pBackupChecks[i] = pCheck;
        }
    }
    else
    {
        Label *pLabel = label_create();
        label_text(pLabel, tc(pApp->tUIGame.sTitle));
        layout_label(pOptions, pLabel, 0, 0);
        pWidgets->pGamePopup = popup_create();
        for (i = 0; i < pApp->dInstalledCount; ++i)
        {
            unsigned int dIndex = pApp->dInstalledGames[i];
            popup_add_elem(pWidgets->pGamePopup, tc(pApp->tUIGame.sOptTitle[dIndex]), NULL);
        }
        popup_selected(pWidgets->pGamePopup, 0);
        layout_popup(pOptions, pWidgets->pGamePopup, 0, 1);
    }
    for (i = 1; i < rows; ++i)
        layout_vmargin(pOptions, i - 1, 8.f);
    layout_margin2(pOptions, 8.f, 16.f);
    layout_layout(pMain, pOptions, 0, 1);
    pWidgets->pUILanguageCell = layout_cell(pMain, 0, 1);
}

Panel*
Panel_GetWizard(AppGUI* pApp, FPanelFlags dFlags)
{
    Panel       *pPanelMain  = panel_create();
    Layout      *pLayoutMain = layout_create(1,5);
    Layout      *pLayoutTxt  = layout_create(1,1);
    Label       *pLabelGreet = label_create();
    Button      *pButtonCfg  = button_push();
    TextView    *pConsole    = textview_create();
    Progress    *pProgress   = progress_create();
    Font        *pFontGreet  = font_system(18, ekFNORMAL);
    Font        *pFontCfg    = font_system(24, ekFNORMAL);
    bool_t      bIsStateEnd  = FLAG_HAS(dFlags, FLAG_PANEL_STATE_END);
    bool_t      bUninstall   = pApp->eCurrentPanel == CPANEL_UNINSTALL;
    bool_t      bFailed      = FLAG_HAS(dFlags, FLAG_PANEL_FAILED);
    EGameText   eText        = bIsStateEnd ? GAME_TEXT_CONFIG_SUCCESS : GAME_TEXT_CONFIG_INTRO;

    if (gui_resolution().height <= 768.f)
    {
        /* Leave room for the action buttons when replacing the shorter main panel. */
        if (pApp->pWindows->pWindow != NULL && !bIsStateEnd)
        {
            V2Df origin = window_get_origin(pApp->pWindows->pWindow);
            if (origin.y > 16.f)
                window_origin(pApp->pWindows->pWindow, v2df(origin.x, 16.f));
        }
        textview_size(pConsole, s2df(TITLE_PNG_W - 32.f, 80.f));
    }

    if (bIsStateEnd)
    {
        if (IS_VALID(pApp->pWidgets->pTextView))
        {
            const char_t *sPreviousLog = textview_get_text(pApp->pWidgets->pTextView);
            textview_printf(pConsole, "%s", sPreviousLog);
        }
    }
    
    pApp->pWidgets->pTextView    = pConsole;
    pApp->pWidgets->pProgressbar = pProgress;
    progress_width(pProgress, TITLE_PNG_W - 32.f);
    progress_value(pProgress, bIsStateEnd && !bFailed ? 1.f : 0.f);

    /* Label: Greetings Text */
    if (bUninstall && bIsStateEnd)
        label_text(pLabelGreet, bFailed ? TXT_UNINSTALL_FAILED : TXT_UNINSTALL_DONE);
    else if (bUninstall)
    {
        const SVar tTitle = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAME_MOD_ID_TITLE");
        const SVar tFolder = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAME_DESTINATION_FOLDER");
        String *sIntro = str_printf(gui_text(TXT_UNINSTALL_INTRO),
            SVAR_GET_CONSTCHAR(tTitle), SVAR_GET_CONSTCHAR(tFolder));
        label_text(pLabelGreet, tc(sIntro));
        str_destroy(&sIntro);
    }
    else
    {
        label_text(pLabelGreet, pApp->sGameText[eText] ? tc(pApp->sGameText[eText]) :
            (bIsStateEnd ? TXT_CONFIGSUCCESS : TXT_CONFIGINTRO));
        if (bIsStateEnd && pApp->dConfigCheckDeadline != 0)
        {
            label_text(pLabelGreet, TXT_STATUS_CHECKING_UPDATES);
        }
    }
    pApp->pWidgets->pConfigIntro = pLabelGreet;
    label_multiline(pLabelGreet, TRUE);
    label_font(pLabelGreet, pFontGreet);

    /* Layout: Text */
    layout_margin2(pLayoutTxt, 12.f, 16.f);
    layout_valign(pLayoutTxt, 0, 0, ekTOP);
    layout_hsize(pLayoutTxt, 0, TITLE_PNG_W - 32.f);
    layout_label(pLayoutTxt, pLabelGreet, 0, 0);

    if (bUninstall && (bIsStateEnd ? pApp->dInstalledCount : pApp->dBackupCount))
    {
        _Uninstall_Options(pApp, pLayoutMain, bIsStateEnd);
    }
    else if (!bUninstall && !bIsStateEnd && pApp->tUILanguage.dNumOfOptions > 0)
    {
        unsigned int count = pApp->sRestoreTitle != NULL ? 3 : 2;
        Layout *pSelectorLayout = layout_create(2, count);
        unsigned int i, j;

        for (j = 0; j < 2; ++j)
        {
            GUIOptElement *pSelector = j == 0 ? &pApp->tUILanguage : &pApp->tUIGame;
            Label *pLabel = label_create();
            PopUp *pPopup = popup_create();

            label_text(pLabel, tc(pSelector->sTitle));
            view_tooltip((View*)pLabel, pSelector->sTooltip ? tc(pSelector->sTooltip) : NULL);
            popup_tooltip(pPopup, pSelector->sTooltip ? tc(pSelector->sTooltip) : NULL);
            for (i = 0; i < pSelector->dNumOfOptions; ++i)
            {
                popup_add_elem(pPopup, tc(pSelector->sOptTitle[i]), NULL);
            }
            popup_selected(pPopup, pSelector->dChoice);
            popup_OnSelect(pPopup, listener(pApp, _Callback_AutoConfigSelector, AppGUI));
            layout_label(pSelectorLayout, pLabel, 0, j);
            layout_popup(pSelectorLayout, pPopup, 1, j);
            if (j > 0)
                layout_vmargin(pSelectorLayout, j - 1, 8.f);
            if (j == 1)
            {
                pApp->pWidgets->pGamePopup = pPopup;
            }
        }
        if (pApp->sRestoreTitle != NULL)
        {
            Button *pCheck = button_check();
            button_text(pCheck, tc(pApp->sRestoreTitle));
            button_state(pCheck, ekGUI_OFF);
            layout_button(pSelectorLayout, pCheck, 1, 2);
            layout_halign(pSelectorLayout, 1, 2, ekLEFT);
#if defined(__GTK3_TOOLKIT__)
            /* Align the visible GTK check indicator with the popup borders. */
            cell_padding4(layout_cell(pSelectorLayout, 1, 2), 0.f, 4.f, 0.f, -4.f);
#endif
            cell_enabled(layout_cell(pSelectorLayout, 1, 2), pApp->bBackupAvailable);
            layout_vmargin(pSelectorLayout, 1, 8.f);
            pApp->pWidgets->pRestoreCheck = pCheck;
        }
        layout_margin2(pSelectorLayout, 8.f, 16.f);
        layout_hmargin(pSelectorLayout, 0, 12.f);
        layout_hexpand(pSelectorLayout, 1);
        layout_layout(pLayoutMain, pSelectorLayout, 0, 1);
        pApp->pWidgets->pUILanguageCell = layout_cell(pLayoutMain, 0, 1);
    }
    else
    {
        layout_show_row(pLayoutMain, 1, FALSE);
    }

    /* Layout: Main */
    layout_valign(pLayoutMain, 0, 0, ekTOP);
    layout_valign(pLayoutMain, 0, 1, ekTOP);
    layout_valign(pLayoutMain, 0, 4, ekBOTTOM);
    layout_layout(pLayoutMain, pLayoutTxt, 0, 0);
    layout_textview(pLayoutMain, pConsole, 0, 2);
    layout_vexpand(pLayoutMain, 2);
    cell_padding2(layout_cell(pLayoutMain, 0, 2), 8.f, 16.f);
    layout_progress(pLayoutMain, pProgress, 0, 3);
    cell_padding2(layout_cell(pLayoutMain, 0, 3), 8.f, 16.f);
    button_font(pButtonCfg, pFontCfg);
    button_vpadding(pButtonCfg, 16);
    button_tag(pButtonCfg, dFlags);
    if (bUninstall)
    {
        button_OnClick(pButtonCfg, listener(pApp, _Callback_Uninstall, AppGUI));
        button_text(pButtonCfg, bIsStateEnd ? TXT_BTN_RESTART : TXT_BTN_UNINSTALL);
        if (!bIsStateEnd || pApp->dInstalledCount > 0)
        {
            Layout *pActions = layout_create(2, 1);
            Button *pOther = button_push();
            button_text(pOther, bIsStateEnd ? TXT_BTN_SWITCH : TXT_BTN_CANCEL);
            button_font(pOther, pFontCfg);
            button_vpadding(pOther, 16);
            button_tag(pOther, bIsStateEnd ? MODAL_NEXT : MODAL_CANCEL);
            button_OnClick(pOther, listener(pApp, _Callback_Uninstall, AppGUI));
            layout_button(pActions, pOther, 0, 0);
            layout_button(pActions, pButtonCfg, 1, 0);
            layout_hmargin(pActions, 0, 8.f);
            layout_layout(pLayoutMain, pActions, 0, 4);
        }
        else
            layout_button(pLayoutMain, pButtonCfg, 0, 4);
    }
    else
    {
        button_text(pButtonCfg, bIsStateEnd ? TXT_BTN_NEXT : TXT_BTN_CONFIGURE);
        button_OnClick(pButtonCfg, listener(pApp, Callback_OnButtonConfigure, AppGUI));
        layout_button(pLayoutMain, pButtonCfg, 0, 4);
    }
    pApp->pWidgets->pConfigureCell = layout_cell(pLayoutMain, 0, 4);
    cell_enabled(pApp->pWidgets->pConfigureCell, !bIsStateEnd || pApp->dConfigCheckDeadline == 0);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    /* Cleanup */
    font_destroy(&pFontGreet);
    font_destroy(&pFontCfg);

    return pPanelMain;
}

Panel* 
Panel_GetMain(AppGUI* pApp)
{
    Panel   *pPanelMain  = panel_create();
    Layout  *pLayoutMain = layout_create(1, 3);
    Layout  *pLayoutTxt  = layout_create(1,1);
    Label   *pLabelTemp  = label_create();
    Button  *pButtonPlay = button_push();
    Font    *pFontPlay   = font_system(24, ekFNORMAL);

    pApp->pWidgets->pTextView = NULL;

    /* Label: Temp */
    label_text(pLabelTemp, pApp->sGameText[GAME_TEXT_MAIN] ? tc(pApp->sGameText[GAME_TEXT_MAIN]) : TXT_MAININTRO);
    label_multiline(pLabelTemp, TRUE);

    /* Button: Play */
    button_text(pButtonPlay, TXT_BTN_PLAY);
    button_font(pButtonPlay, pFontPlay);
    button_vpadding (pButtonPlay, 16);
    button_OnClick(pButtonPlay, listener(pApp, Callback_OnButtonPlay, AppGUI));
    
    /* Layout: Text */
    layout_margin(pLayoutTxt, 4);
    layout_valign(pLayoutTxt, 0, 0, ekTOP);
    layout_hsize(pLayoutTxt, 0, TITLE_PNG_W);
    layout_label(pLayoutTxt, pLabelTemp, 0, 0);

    /* Layout: Main */
    layout_valign(pLayoutMain, 0, 0, ekTOP);
    layout_valign(pLayoutMain, 0, 1, ekJUSTIFY);
    layout_valign(pLayoutMain, 0, 2, ekBOTTOM);
    layout_hsize(pLayoutMain, 0, TITLE_PNG_W);
    layout_vsize(pLayoutMain, 1, 32);

    layout_layout(pLayoutMain, pLayoutTxt, 0, 0);
    layout_button(pLayoutMain, pButtonPlay, 0, 2);
    pApp->pWidgets->pPlayCell = layout_cell(pLayoutMain, 0, 2);

    panel_layout(pPanelMain, pLayoutMain);

    /* Cleanup */
    font_destroy(&pFontPlay);

    unref(pApp);
    return pPanelMain;
}

Panel*
Panel_GetImageDemo(AppGUI *pApp)
{
    Panel       *pPanelMain     = panel_create();
    Layout      *pLayoutMain    = layout_create(1, 1);
    ImageView   *pImageView     = imageview_create();
    Image       *pImage         = NULL;
    ferror_t    eError          = 0;

    /* Image */
    if (IS_VALID(pApp->pWidgets->pString))
    {
        pImage = image_from_file(tc(pApp->pWidgets->pString), &eError);
        assert(eError == ekFOK);
    }

    /* Image View */
    imageview_scale(pImageView, ekGUI_SCALE_AUTO);
    imageview_size(pImageView, s2df(IMAGE_DEFAULT_W,IMAGE_DEFAULT_H));
    imageview_image(pImageView, eError == ekFOK ? pImage : NULL);

    /* Layout: Main */
    layout_imageview(pLayoutMain, pImageView, 0, 0);

    panel_layout(pPanelMain, pLayoutMain);

    if (IS_VALID(pImage))
    {
        image_destroy(&pImage);
    }

    unref(pApp);
    return pPanelMain;
}

Panel*
Panel_GetModalDebug(AppGUI* pApp)
{
    Panel       *pPanelMain     = panel_create();
    Layout      *pLayoutMain    = layout_create(1,2);
    Layout      *pLayoutConsole = layout_create(2,1);
    TextView    *pTextView      = textview_create();
    Edit        *pEditInput     = edit_create();
    Button      *pButtonSubmit  = button_push();

    pApp->pDebugData->pConsoleTextView  = pTextView;
    pApp->pDebugData->pConsoleInput     = pEditInput;

    /* Text View: Console */
    textview_wrap(pTextView, TRUE);

    /* Button: Submit */
    button_text(pButtonSubmit, TXT_BTN_SUBMIT);
    button_tag(pButtonSubmit, MODAL_ACCEPT);
    button_OnClick(pButtonSubmit, listener(pApp, Callback_OnButtonModalDebug, AppGUI));

    /* Layout: Console */
    layout_hsize(pLayoutConsole, 0, 384);
    layout_hsize(pLayoutConsole, 1, 128);
    layout_edit(pLayoutConsole, pEditInput, 0, 0);
    layout_button(pLayoutConsole, pButtonSubmit, 1, 0);

    /* Layout: Main */
    layout_hsize(pLayoutMain, 0, 512);
    layout_textview(pLayoutMain, pTextView, 0, 0);
    layout_layout(pLayoutMain, pLayoutConsole, 0,1);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    unref(pApp);

    return pPanelMain;
}

static void
_Callback_OnButtonModalModManager(AppGUI *pApp, Event *e)
{
    Button *pButton             = event_sender(e, Button);
    const uint32_t dButtonTag   = button_get_tag(pButton);

    /* Gather all data from ui widgets */
    if (dButtonTag == MODAL_ACCEPT)
    {
        const ListBox *pListbox = (const ListBox*)pApp->pWidgets->pListBox;
        unsigned int i;

        for(i = 0; i < MAX_MOD_ELEMS; i++)
        {
            GUIModElement *pElem = &pApp->pElementSets->pModElementArray[i];

            if (str_empty(pElem->sID))
            {
                continue;
            }

            pElem->bActive = listbox_checked(pListbox, i);
        }
    }

    pApp->pWindows->pLayoutExtra  = NULL;
    pApp->pWidgets->pListBox      = NULL;
    pApp->pWidgets->pModsAccept   = NULL;
    pApp->pWidgets->pModsUp       = NULL;
    pApp->pWidgets->pModsDown     = NULL;
    window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);
}

Panel*
Panel_GetModalMessage(AppGUI* pApp)
{
    Panel   *pPanelMain     = panel_create();
    Layout  *pLayoutMain    = layout_create(1,2);
    Label   *pLabelMessage  = label_create();
    Button  *pButtonOK      = button_push();

    /* Label: Message */
    label_text(pLabelMessage, TXT_NULL);
    label_multiline(pLabelMessage, TRUE);
    if (pApp)
    {
        if (pApp->pWidgets->pString)
        {
            label_text(pLabelMessage, tc(pApp->pWidgets->pString));
        }
    }

    /* Button: OK */
    button_text(pButtonOK, TXT_BTN_OK);
    button_width(pButtonOK, 96.f);
    button_tag(pButtonOK, MODAL_ACCEPT);
    button_OnClick(pButtonOK, listener(pApp, Callback_OnButtonModalMessage, AppGUI));

    /* Layout: Main */
    layout_label(pLayoutMain, pLabelMessage, 0, 0);
    layout_button(pLayoutMain, pButtonOK, 0, 1);
    layout_margin(pLayoutMain, 16.f);
    layout_hsize(pLayoutMain, 0, 360.f);
    layout_vsize(pLayoutMain, 0, 120.f);
    layout_vexpand(pLayoutMain, 0);
    layout_vmargin(pLayoutMain, 0, 16.f);
    layout_valign(pLayoutMain, 0, 0, ekTOP);
    layout_halign(pLayoutMain, 0, 1, ekRIGHT);
    layout_valign(pLayoutMain, 0, 1, ekBOTTOM);

    panel_layout(pPanelMain, pLayoutMain);

    unref(pApp);

    return pPanelMain;
}

static Panel*
_Panel_GetLaunchError(AppGUI *pApp)
{
    Panel    *pPanel  = panel_create();
    Layout   *pLayout = layout_create(1, 3);
    Label    *pIntro  = label_create();
    TextView *pReason = textview_create();
    Button   *pOK     = button_push();

    label_text(pIntro, TXT_ERROR_LAUNCH_INTRO);
    label_multiline(pIntro, TRUE);
    textview_size(pReason, s2df(464, 176));
    textview_wrap(pReason, TRUE);
    textview_editable(pReason, FALSE);
    textview_scroll_visible(pReason, FALSE, TRUE);
    textview_writef(pReason, tc(pApp->pWidgets->pString));
    button_text(pOK, TXT_BTN_OK);
    button_width(pOK, 96.f);
    button_tag(pOK, MODAL_ACCEPT);
    button_OnClick(pOK, listener(pApp, Callback_OnButtonModalMessage, AppGUI));

    layout_label(pLayout, pIntro, 0, 0);
    layout_textview(pLayout, pReason, 0, 1);
    layout_button(pLayout, pOK, 0, 2);
    layout_margin(pLayout, 16.f);
    layout_hsize(pLayout, 0, 480.f);
    layout_vsize(pLayout, 1, 192.f);
    layout_vexpand(pLayout, 1);
    layout_vmargin(pLayout, 0, 12.f);
    layout_vmargin(pLayout, 1, 12.f);
    cell_padding(layout_cell(pLayout, 0, 1), 8.f);
    layout_halign(pLayout, 0, 2, ekRIGHT);
    layout_valign(pLayout, 0, 2, ekBOTTOM);
    panel_layout(pPanel, pLayout);
    return pPanel;
}

Panel*
Panel_GetModalQuestion(AppGUI* pApp)
{
    Panel   *pPanelMain     = panel_create();
    Layout  *pLayoutMain    = layout_create(1,2);
    Layout  *pLayoutMessage = layout_create(1,1);
    Layout  *pLayoutButtons = layout_create(4,1);
    Label   *pLabelMessage  = label_create();
    Button  *pButtonContinue= button_push();
    Button  *pButtonCancel  = button_push();

    /* Label: Message */
    label_text(pLabelMessage, TXT_NULL);
    label_multiline(pLabelMessage, TRUE);
    if (pApp)
    {
        if (pApp->pWidgets->pString)
        {
            label_text(pLabelMessage, tc(pApp->pWidgets->pString));
        }
    }

    /* Button: OK */
    button_text(pButtonContinue, TXT_BTN_ACCEPT);
    button_tag(pButtonContinue, MODAL_ACCEPT);
    button_OnClick(pButtonContinue, listener(pApp, Callback_OnButtonModalQuestion, AppGUI));

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_OnClick(pButtonCancel, listener(pApp, Callback_OnButtonModalQuestion, AppGUI));

    /* Layout: Message */
    layout_hsize(pLayoutMessage, 0, IMAGE_DEFAULT_W / 2.f);
    layout_vsize(pLayoutMessage, 0, IMAGE_DEFAULT_H / 3.f);
    layout_valign(pLayoutMessage, 0, 0, ekTOP);
    layout_margin(pLayoutMessage, LAYOUT_DEFAULT_MARGIN);
    layout_label(pLayoutMessage, pLabelMessage,0,0);

    /* Layout: Buttons */
    layout_margin4(pLayoutButtons, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    layout_halign(pLayoutButtons, 0, 0, ekLEFT);
    layout_halign(pLayoutButtons, 3, 0, ekRIGHT);
    layout_button(pLayoutButtons, pButtonCancel, 0, 0);
    layout_button(pLayoutButtons, pButtonContinue, 3, 0);

    /* Layout: Main */
    layout_hsize(pLayoutMain, 0, IMAGE_DEFAULT_W / 2.f);
    layout_vsize(pLayoutMain, 0, IMAGE_DEFAULT_H / 3.f);
    layout_margin(pLayoutMain, LAYOUT_DEFAULT_MARGIN);
    layout_layout(pLayoutMain, pLayoutMessage,0,0);
    layout_layout(pLayoutMain, pLayoutButtons, 0, 1);

    panel_layout(pPanelMain, pLayoutMain);

    unref(pApp);

    return pPanelMain;
}

Panel*
Panel_GetModalGameNotFound(AppGUI* pApp)
{
    Panel       *pPanelMain     = panel_create();
    Layout      *pLayoutMain    = layout_create(1,3);
    Layout      *pLayoutPath    = layout_create(2,1);
    Layout      *pLayoutTxt     = layout_create(1,1);
    Layout      *pLayoutButtons = layout_create(4, 1);
    Layout      *pLayoutEdit    = layout_create(1,1);
    Layout      *pLayoutBrowse  = layout_create(1,1);
    Edit        *pEditPath      = edit_create();
    Label       *pLabelInfo     = label_create();
    Button      *pButtonSubmit  = button_push();
    Button      *pButtonCancel  = button_push();
    Button      *pButtonBrowse  = button_push();
    Font        *pFontInfo      = font_system(18, ekFNORMAL);
    Font        *pFontSubmit    = font_system(20, ekFNORMAL);

    /* Label: Greetings Text */
    label_text(pLabelInfo, pApp->sGameText[GAME_TEXT_NOT_FOUND] ? tc(pApp->sGameText[GAME_TEXT_NOT_FOUND]) : TXT_GAMENOTFOUND);
    label_multiline(pLabelInfo, TRUE);
    label_font(pLabelInfo, pFontInfo);

    /* Edit: Game Path */
    pApp->pWidgets->pEdit = pEditPath;

    /* Button: Submit */
    button_text(pButtonSubmit, TXT_BTN_SUBMIT);
    button_font(pButtonSubmit, pFontSubmit);
    button_vpadding (pButtonSubmit, 16);
    button_tag(pButtonSubmit, MODAL_ACCEPT);
    button_width(pButtonSubmit, _fMinBtnWidth);
    button_OnClick(pButtonSubmit, listener(pApp, Callback_OnButtonModalGameNotFound, AppGUI));

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_font(pButtonCancel, pFontSubmit);
    button_vpadding (pButtonCancel, 16);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_width(pButtonCancel, _fMinBtnWidth);
    button_OnClick(pButtonCancel, listener(pApp, Callback_OnButtonModalGameNotFound, AppGUI));

    /* Button: Browse (file) */
    button_text(pButtonBrowse, TXT_BTN_BROWSE);
    button_font(pButtonBrowse, pFontInfo);
    button_tag(pButtonBrowse, MODAL_BROWSE);
    button_OnClick(pButtonBrowse, listener(pApp, Callback_OnButtonModalGameNotFound, AppGUI));

    /* Layout: Text */
    layout_hsize(pLayoutTxt, 0, IMAGE_DEFAULT_W);
    layout_vsize(pLayoutTxt, 0, IMAGE_DEFAULT_H / 2.f);
    layout_valign(pLayoutTxt, 0, 0, ekTOP);
    layout_margin(pLayoutTxt, 4);
    layout_label(pLayoutTxt, pLabelInfo, 0, 0);

    /* Layout: Game Path Edit widget */
    layout_margin4(pLayoutEdit, _fDefMarg, _fDefMarg, _fDefMarg, 0.f);
    layout_edit(pLayoutEdit, pEditPath, 0,0);

    /* Layout: Game Path Browse Button widget */
    layout_margin4(pLayoutBrowse, _fDefMarg, 0.f, _fDefMarg, _fDefMarg);
    layout_button(pLayoutBrowse, pButtonBrowse, 0, 0);

    /* Layout: Game Path */
    layout_hsize(pLayoutPath, 0, IMAGE_DEFAULT_W / 2.f);
    layout_margin(pLayoutPath, LAYOUT_DEFAULT_MARGIN);
    layout_layout(pLayoutPath, pLayoutEdit, 0,0);
    layout_layout(pLayoutPath, pLayoutBrowse, 1, 0);

    /* Layout: Buttons */
    layout_margin4(pLayoutButtons, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    layout_halign(pLayoutButtons, 0, 0, ekLEFT);
    layout_halign(pLayoutButtons, 3, 0, ekRIGHT);
    layout_button(pLayoutButtons, pButtonCancel, 0, 0);
    layout_button(pLayoutButtons, pButtonSubmit, 3, 0);

    /* Layout: Main */
    layout_hsize(pLayoutMain, 0, IMAGE_DEFAULT_W);
    layout_vsize(pLayoutMain, 0, IMAGE_DEFAULT_H / 2.f);
    layout_layout(pLayoutMain, pLayoutTxt, 0, 0);
    layout_layout(pLayoutMain, pLayoutPath, 0, 1);
    layout_layout(pLayoutMain,pLayoutButtons,0, 2);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    if (pApp->pWindows->pWindowModal != NULL)
    {
        window_defbutton(pApp->pWindows->pWindowModal, pButtonSubmit);
    }

    /* Cleanup */
    font_destroy(&pFontInfo);
    font_destroy(&pFontSubmit);

    return pPanelMain;
}

static Panel*
_Panel_TweakerDescription(AppGUI *pApp)
{
    const GUITweaker* pTweaker;
    Panel       *pPanelMain         = panel_create();
    Layout      *pLayoutMain        = layout_create(1,1);
    Label       *pLabelDescription  = label_create();

    pTweaker = &pApp->tGUITweaker[pApp->dPage];
    assert(IS_VALID(pTweaker));

    /* Label: Feature Description */
    label_multiline(pLabelDescription, TRUE);
    label_text(pLabelDescription, tc(pTweaker->sTweakerInfo));

    /* Layout: Main */
    layout_vexpand(pLayoutMain, 0);
    layout_valign(pLayoutMain, 0, 0, ekTOP);
    layout_margin(pLayoutMain, LAYOUT_DEFAULT_MARGIN);
    layout_hsize(pLayoutMain, 0, PANEL_DEFAULT_W - (_fDefMarg * 2.f));
    layout_vsize(pLayoutMain, 0, PANEL_DEFAULT_H / 5.f);
    layout_label(pLayoutMain, pLabelDescription, 0, 0);

    /* Panel: Main */
    panel_size(pPanelMain, s2df(
        PANEL_DEFAULT_W - (_fDefMarg * 2.f), 
        (PANEL_DEFAULT_H / 5.f) - (_fDefMarg * 4.f))
    );
    panel_layout(pPanelMain, pLayoutMain);

    return pPanelMain;
}

static Panel*
_Panel_TweakerOptionsSelector(AppGUI *pApp)
{
    const GUITweaker* pTweaker;
    Panel       *pPanelMain         = panel_create();
    Layout      *pLayoutMain        = layout_create(APP_MAX_ELEMENTS,1);
    Label       *pLabelError;
    Button      *pButtonOpt[APP_MAX_ELEMENTS];
    unsigned int i;

    pTweaker = &pApp->tGUITweaker[pApp->dPage];
    assert(IS_VALID(pTweaker));

    /* Buttons: Tweak Options */
    for (i = 0; i < pTweaker->dMaxOptions; i++)
    {
        if (!str_empty(pTweaker->sImageTitle[i]))
        {
            pButtonOpt[i] = button_radio();
            button_text(pButtonOpt[i], tc(pTweaker->sImageTitle[i]));
            button_tag(pButtonOpt[i], (MODAL_OPT_A + i) );
            button_OnClick(pButtonOpt[i], listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
        }
    }

    /* Layout: Selector */
    for (i = 0; i < pTweaker->dMaxOptions; i++)
    {
        if (!str_empty(pTweaker->sImageTitle[i]))
        {
            layout_button(pLayoutMain, pButtonOpt[i], i,0);
            if (pTweaker->dMaxOptions <= 2)
                layout_hsize(pLayoutMain, i, 150);
            else if (i > 0)
                layout_hmargin(pLayoutMain, i - 1, 15);
            layout_halign(pLayoutMain, i, 0, ekLEFT);
        }
    }
    if (pTweaker->dMaxOptions <= 2)
        layout_hmargin(pLayoutMain, 0, 5);
    layout_margin4(pLayoutMain, 5, 10, 10, 10);
    layout_skcolor(pLayoutMain, gui_line_color());

    /* Label: Error about option absence */
    if (pTweaker->dMaxOptions > 0 && str_empty(pTweaker->sImageTitle[0]))
    {
        pLabelError = label_create();
        label_text(pLabelError, TXT_ERROR_NO_OPTIONS);
        layout_label(pLayoutMain, pLabelError, 0, 0);
    }

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    /* Select after layout so NAppGUI can update the whole radio group. */
    if (pTweaker->dSelectedOption < pTweaker->dMaxOptions &&
        !str_empty(pTweaker->sImageTitle[pTweaker->dSelectedOption]))
        button_state(pButtonOpt[pTweaker->dSelectedOption], ekGUI_ON);

    return pPanelMain;
}

/* 0 = single page, 1 = first, 2 = middle, 3 = last               */
static unsigned int
_RowForPage(unsigned int dPage, unsigned int dPageMax)
{
    if (dPageMax == 1)              return 0;       /* single page  */
    if (dPage == 0)                 return 1;       /* first page   */
    if (dPage == dPageMax - 1)      return 3;       /* last page    */
    return 2;                                       /* middle page  */
}

static Panel*
_Panel_TweakerButtons(AppGUI *pApp)
{
    Panel       *pPanelMain             = panel_create();
    Layout      *pLayoutMain            = layout_create(2,1);
    Layout      *pLayoutDynamicButtons  = layout_create(1,4);
    Layout      *pLayoutSinglePage      = layout_create(6,1);
    Layout      *pLayoutFirstPage       = layout_create(6,1);
    Layout      *pLayoutNPage           = layout_create(6,1);
    Layout      *pLayoutLastPage        = layout_create(6,1);
    Button      *pButtonCancel          = button_push();
    Button      *pButtonPrev            = button_push();
    Button      *pButtonLastPrev        = button_push();
    Button      *pButtonFirstNext       = button_push();
    Button      *pButtonNext            = button_push();
    Button      *pButtonConfirm         = button_push();
    Button      *pButtonFirstConfirm    = button_push();
    const unsigned int dRowForPage = 
        _RowForPage(pApp->dPage, pApp->dPageMax);
    unsigned int dRow;

    pApp->pWindows->pLayoutExtra  = pLayoutDynamicButtons;

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_OnClick(pButtonCancel, listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
    button_width(pButtonCancel, _fMinBtnWidth);

    /* Button: Confirm */
    button_text(pButtonConfirm, TXT_BTN_ACCEPT);
    button_tag(pButtonConfirm, MODAL_ACCEPT);
    button_OnClick(pButtonConfirm, listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
    button_width(pButtonConfirm, _fMinBtnWidth);

    button_text(pButtonFirstConfirm, TXT_BTN_ACCEPT);
    button_tag(pButtonFirstConfirm, MODAL_ACCEPT);
    button_OnClick(pButtonFirstConfirm, listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
    button_width(pButtonFirstConfirm, _fMinBtnWidth);

    /* Button: Previous */
    button_text(pButtonPrev, TXT_BTN_PREVIOUS);
    button_tag(pButtonPrev, MODAL_PREVIOUS);
    button_OnClick(pButtonPrev, listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
    button_width(pButtonPrev, _fMinBtnWidth);

    button_text(pButtonLastPrev, TXT_BTN_PREVIOUS);
    button_tag(pButtonLastPrev, MODAL_PREVIOUS);
    button_OnClick(pButtonLastPrev, listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
    button_width(pButtonLastPrev, _fMinBtnWidth);

    /* Button: Next */
    button_text(pButtonFirstNext, TXT_BTN_NEXT);
    button_tag(pButtonFirstNext, MODAL_NEXT);
    button_OnClick(pButtonFirstNext, listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
    button_width(pButtonFirstNext, _fMinBtnWidth);

    button_text(pButtonNext, TXT_BTN_NEXT);
    button_tag(pButtonNext, MODAL_NEXT);
    button_OnClick(pButtonNext, listener(pApp, Callback_OnButtonModalTweaker, AppGUI));
    button_width(pButtonNext, _fMinBtnWidth);

    /* Layout: Single Page */
    layout_button(pLayoutSinglePage, pButtonFirstConfirm, 5,0);

    /* Layout: First Page */
    layout_button(pLayoutFirstPage, pButtonFirstNext, 5, 0);

    /* Layout: N Page */
    layout_button(pLayoutNPage, pButtonPrev, 4, 0);
    layout_button(pLayoutNPage, pButtonNext, 5, 0);

    /* Layout: Last Page */
    layout_button(pLayoutLastPage, pButtonLastPrev, 4, 0);
    layout_button(pLayoutLastPage, pButtonConfirm, 5, 0);

    /* Layout: Dynamic Buttons */
    layout_hsize(pLayoutDynamicButtons, 0, IMAGE_DEFAULT_W - _fMinBtnWidth);
    layout_layout(pLayoutDynamicButtons, pLayoutSinglePage, 0, 0);
    layout_layout(pLayoutDynamicButtons, pLayoutFirstPage, 0, 1);
    layout_layout(pLayoutDynamicButtons, pLayoutNPage, 0, 2);
    layout_layout(pLayoutDynamicButtons, pLayoutLastPage, 0, 3);

    /* Layout: Main */
    layout_margin(pLayoutMain, LAYOUT_DEFAULT_MARGIN);
    layout_button(pLayoutMain, pButtonCancel, 0, 0);
    layout_layout(pLayoutMain, pLayoutDynamicButtons, 1, 0);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    /* Show appropriate button layout */
    for (dRow = 0; dRow < 4; ++dRow)
    {
        layout_show_row(pApp->pWindows->pLayoutExtra, dRow, dRow == dRowForPage);
    }

    return pPanelMain;
}

Panel*
Panel_GetModalTweaker(AppGUI *pApp)
{
    Panel       *pPanelMain         = panel_create();
    Panel       *pPanelDescription  = _Panel_TweakerDescription(pApp);
    Panel       *pPanelSelector     = _Panel_TweakerOptionsSelector(pApp);
    Panel       *pPanelImage        = Panel_GetImageDemo(pApp);
    Panel       *pPanelButtons      = _Panel_TweakerButtons(pApp);
    Layout      *pLayoutMain        = layout_create(1,5);

    pApp->pWindows->pLayoutModalMain = pLayoutMain;

    /* Layout: Main */
    /* layout_hsize(pLayoutMain, 0, TITLE_PNG_W);
    layout_vsize(pLayoutMain, 0, TITLE_PNG_H);
    layout_halign(pLayoutMain, 0, 0, ekJUSTIFY);
    layout_valign(pLayoutMain, 0, 0, ekJUSTIFY);*/
    layout_halign(pLayoutMain, 0, 0, ekJUSTIFY);
    layout_valign(pLayoutMain, 0, 0, ekJUSTIFY);

    /* Panels */
    layout_panel(pLayoutMain, pPanelDescription, 0, 0);
    layout_panel(pLayoutMain, pPanelSelector, 0, 1);
    layout_panel(pLayoutMain, pPanelImage, 0, 2);
    layout_panel(pLayoutMain, pPanelButtons, 0, 3);
    layout_show_row(pLayoutMain, 1, pApp->tGUITweaker[pApp->dPage].dMaxOptions > 0);

    /* Panel: Main */
    panel_size(pPanelMain, s2df(PANEL_DEFAULT_W, PANEL_DEFAULT_H));
    panel_layout(pPanelMain, pLayoutMain);

    return pPanelMain;
}

/* Pop-up indices count only languages available for that tier. */
static uint32_t
_LocalisationIndex(const AppGUI *pApp, ELocTier eTier, uint32_t dChoice)
{
    uint32_t i;
    for (i = 0; i < pApp->pLocalizations->dLocaleCount; ++i)
    {
        const LangInfo *pLocale = &pApp->pLocalizations->tLocale[i];
        if ((eTier == LOC_CORE && pLocale->bCore) ||
            (eTier == LOC_MOD && pLocale->bMod))
        {
            if (dChoice == 0)
                return i;
            --dChoice;
        }
    }
    return UINT32_MAX;
}

static void
_Callback_AutoConfigSelector(AppGUI *pApp, Event *e)
{
    PopUp *pPopup = event_sender(e, PopUp);
    uint32_t dIndex = popup_get_selected(pPopup);
    bool_t bGame = pPopup == pApp->pWidgets->pGamePopup;
    GUIOptElement *pSelector = bGame ? &pApp->tUIGame : &pApp->tUILanguage;

    if (pApp->pOperation == NULL && dIndex < pSelector->dNumOfOptions && dIndex != pSelector->dChoice)
    {
        String *sCommand = str_printf("%s(%u)", bGame ? "OnAutoConfigGame" : "OnAutoConfigLanguage", dIndex + 1);
        AmberLauncher_ExecuteLua(pApp->pAppCore, tc(sCommand));
        str_destroy(&sCommand);
    }
}

static void
_Callback_LocalisationPopupSelector(AppGUI *pApp, Event *e)
{
    /* Since there's no way to "tag" popups, just acquire data from all widgets */
    pApp->pLocalizations->dLocaleSelected[LOC_CORE] =
        _LocalisationIndex(pApp, LOC_CORE, popup_get_selected(pApp->pWidgets->pPopupCore));
    if (pApp->pWidgets->pPopupMod)
        pApp->pLocalizations->dLocaleSelected[LOC_MOD] =
            _LocalisationIndex(pApp, LOC_MOD, popup_get_selected(pApp->pWidgets->pPopupMod));

    view_update(pApp->pWidgets->pLocaleView);

    unref(e);

    /* gui_language(lang); */
}

static void 
_LocalisationFillPopup(AppGUI *pApp, PopUp *pPop, ELocTier eTier)
{
    size_t i;
    uint32_t dChoice   = 0;
    uint32_t dSelected = 0;

    popup_clear(pPop);
    for (i = 0; i < pApp->pLocalizations->dLocaleCount; ++i)
    {
        const LangInfo *li = &pApp->pLocalizations->tLocale[i];
        bool_t bOk = (eTier == LOC_CORE  && li->bCore ) ||
                 (eTier == LOC_MOD   && li->bMod  );

        if (bOk)
        {
            popup_add_elem(pPop, li->sCode, NULL);
            if (i == pApp->pLocalizations->dLocaleSelected[eTier])
            {
                dSelected = dChoice;
            }
            ++dChoice;
        }
    }
    pApp->pLocalizations->dLocaleSelected[eTier] = _LocalisationIndex(pApp, eTier, dSelected);
    if (pApp->pLocalizations->dLocaleSelected[eTier] != UINT32_MAX)
    {
        popup_selected(pPop, dSelected);
    }
}

Panel*
Panel_GetModalLocalisation(AppGUI *pApp)
{
    const bool_t bHasMod            = _LocalisationIndex(pApp, LOC_MOD, 0) != UINT32_MAX;
    Panel       *pPanelMain         = panel_create();
    /* Panel       *pPanelImage        = Panel_GetImageDemo(pApp); */
    Layout      *pLayoutMain        = layout_create(1,6);
    Layout      *pLayoutDescription = layout_create(1,1);
    Layout      *pLayoutPopups      = layout_create(bHasMod ? 2 : 1, 2);
    Layout      *pLayoutButtons     = layout_create(4,1);
    Label       *pLabelDescription  = label_create();
    Label       *pLabelLocCore      = label_create();
    Label       *pLabelLocMod       = bHasMod ? label_create() : NULL;
    View        *pViewPreview       = view_create();
    Button      *pButtonAccept      = button_push();
    Button      *pButtonCancel      = button_push();
    PopUp       *pPopUpCore         = popup_create();
    PopUp       *pPopUpMod          = bHasMod ? popup_create() : NULL;

    pApp->pWidgets->pPopupCore      = pPopUpCore;
    pApp->pWidgets->pPopupMod       = pPopUpMod;
    pApp->pWidgets->pLocaleView     = pViewPreview;

    /* Label: Description */
    label_multiline(pLabelDescription, TRUE);
    label_text(pLabelDescription, bHasMod ? TXT_LOCALISATION : TXT_LOCALISATION_CORE);

    /* Label: Languages */
    label_text(pLabelLocCore, TXT_LOC_CORE);
    if (bHasMod)
        label_text(pLabelLocMod, TXT_LOC_MOD);
    label_align(pLabelLocCore, ekLEFT);
    if (bHasMod)
        label_align(pLabelLocMod, ekLEFT);

    /* Popups: Languages */
    _LocalisationFillPopup(pApp, pPopUpCore,  LOC_CORE);
    if (bHasMod)
        _LocalisationFillPopup(pApp, pPopUpMod, LOC_MOD);

    /* gui_image(USA_PNG) */
    /* popup_add_elem(pPopUpCore, TXT_LOC_ENGLISH, NULL);
    popup_add_elem(pPopUpCore, TXT_LOC_SPANISH, NULL);
    popup_add_elem(pPopUpCore, TXT_LOC_FRENCH, NULL);
    popup_add_elem(pPopUpCore, TXT_LOC_POLISH, NULL);
    popup_add_elem(pPopUpCore, TXT_LOC_CZECH, NULL);
    popup_add_elem(pPopUpCore, TXT_LOC_HUNGARIAN, NULL);
    popup_add_elem(pPopUpCore, TXT_LOC_UKRAINIAN, NULL);
    popup_add_elem(pPopUpCore, TXT_LOC_RUSSIAN, NULL); */

    popup_OnSelect(pPopUpCore, listener(pApp, _Callback_LocalisationPopupSelector, AppGUI));

    /* popup_add_elem(pPopUpMod, TXT_LOC_ENGLISH, NULL); */
    if (bHasMod)
        popup_OnSelect(pPopUpMod, listener(pApp, _Callback_LocalisationPopupSelector, AppGUI));

    /* View: Localisation image preview */
    view_size(pViewPreview, s2df(640, 360));
    view_OnDraw(pViewPreview, listener(pApp, Callback_OnDrawLocalisation, AppGUI));

    /* Button: Accept */
    button_text(pButtonAccept, TXT_BTN_ACCEPT);
    button_tag(pButtonAccept, MODAL_ACCEPT);
    button_width(pButtonAccept, _fMinBtnWidth);
    button_OnClick(pButtonAccept, listener(pApp, Callback_OnButtonModalLocalisation, AppGUI));

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_width(pButtonCancel, _fMinBtnWidth);
    button_OnClick(pButtonCancel, listener(pApp, Callback_OnButtonModalLocalisation, AppGUI));

    /* Layout: Description */
    layout_margin(pLayoutDescription, LAYOUT_DEFAULT_MARGIN);
    layout_hsize(pLayoutDescription, 0, PANEL_DEFAULT_W - (LAYOUT_DEFAULT_MARGIN * 2.f));
    layout_valign(pLayoutDescription, 0, 0, ekTOP);
    layout_label(pLayoutDescription, pLabelDescription, 0, 0);

    /* Layout: Popups */
    layout_margin(pLayoutPopups, LAYOUT_DEFAULT_MARGIN);
    layout_halign(pLayoutPopups, 0, 0, ekLEFT);
    if (bHasMod)
        layout_halign(pLayoutPopups, 1, 0, ekLEFT);
    layout_hsize(pLayoutPopups, 0, PANEL_DEFAULT_W / 2.f);
    if (bHasMod)
        layout_hsize(pLayoutPopups, 1, PANEL_DEFAULT_W / 2.f);
    layout_label(pLayoutPopups, pLabelLocCore, 0, 0);
    if (bHasMod)
        layout_label(pLayoutPopups, pLabelLocMod, 1, 0);
    layout_popup(pLayoutPopups, pPopUpCore, 0, 1);
    if (bHasMod)
        layout_popup(pLayoutPopups, pPopUpMod, 1, 1);

    /* Layout: Buttons */
    layout_margin4(pLayoutButtons, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    layout_halign(pLayoutButtons, 0, 0, ekLEFT);
    layout_halign(pLayoutButtons, 3, 0, ekRIGHT);
    layout_button(pLayoutButtons, pButtonCancel, 0, 0);
    layout_button(pLayoutButtons, pButtonAccept, 3, 0);

    /* Layout: Main */
    layout_hsize(pLayoutMain, 0, PANEL_DEFAULT_W);

    layout_layout(pLayoutMain, pLayoutDescription, 0, 0);
    layout_layout(pLayoutMain, pLayoutPopups, 0,1);
    layout_view(pLayoutMain, pViewPreview, 0, 4);
    layout_layout(pLayoutMain, pLayoutButtons, 0, 5);
    /* layout_panel(pLayoutMain, pPanelImage, 0, 4); */

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    return pPanelMain;
}

static const SVar *
_SVar_Field(const SVarTable *pTable, const char *sKey)
{
    size_t i;
    for (i = 0; i < pTable->dCount; ++i)
    {
        const SVarTableEntry *pEntry = &pTable->pEntries[i];
        if (SVAR_IS_CONSTCHAR(pEntry->tKey) && strcmp(SVAR_GET_CONSTCHAR(pEntry->tKey), sKey) == 0)
        {
            return &pEntry->tValue;
        }
    }
    return NULL;
}

static const SVar *
_SVar_Index(const SVarTable *pTable, size_t dIndex)
{
    size_t i;
    for (i = 0; i < pTable->dCount; ++i)
    {
        const SVarTableEntry *pEntry = &pTable->pEntries[i];
        if (SVAR_IS_DOUBLE(pEntry->tKey) && SVAR_GET_DOUBLE(pEntry->tKey) == (double)dIndex)
        {
            return &pEntry->tValue;
        }
    }
    return NULL;
}

static void
_SVar_String(SVar *pValue, const char *sText)
{
    char *sCopy = (char*)malloc(strlen(sText) + 1);
    cassert_no_null(sCopy);
    strcpy(sCopy, sText);
    SVAR_CONSTCHAR(*pValue, sCopy);
    pValue->dFlags |= SVAR_FLAG_OWNED;
}

static void
_Options_Free(GUIOptions **pOptions)
{
    unsigned int i, j;
    if (*pOptions == NULL)
    {
        return;
    }
    for (i = 0; i < (*pOptions)->dCount; ++i)
    {
        GUIOptElement *pElem = &(*pOptions)->tElements[i];
        str_destopt(&pElem->sKeyID);
        str_destopt(&pElem->sTitle);
        str_destopt(&pElem->sTooltip);
        str_destopt(&pElem->sOutputString);
        str_destopt(&pElem->sResetString);
        str_destopt(&pElem->sInitialString);
        for (j = 0; j < MAX_OPT_CHOICES; ++j)
        {
            str_destopt(&pElem->sOptTitle[j]);
        }
    }
    for (i = 0; i < (*pOptions)->dSectionCount; ++i)
    {
        str_destopt(&(*pOptions)->tSections[i].sTitle);
        str_destopt(&(*pOptions)->tSections[i].sGameFolder);
        str_destopt(&(*pOptions)->tSections[i].sBrowseTitle);
    }
    heap_delete(pOptions, GUIOptions);
}

static GUIOptions *
_Options_Load(AppGUI *pApp, const SVarTable *pTable)
{
    GUIOptions *pOptions = heap_new0(GUIOptions);
    size_t i, j, k;
    pOptions->pApp = pApp;
    for (i = 1; i <= pTable->dCount; ++i)
    {
        const SVar          *pSection = _SVar_Index(pTable, i);
        const SVarTable     *pGroup;
        const SVar          *pName, *pTab;
        GUIOptionSection *pPage;

        if (pSection == NULL || pSection->eType != CTYPE_LUATABLE)
        {
            continue;
        }
        pGroup = (SVarTable*)SVAR_GET_LUATABLE(*pSection);
        pName  = _SVar_Field(pGroup, "sectionName");
        pTab   = _SVar_Field(pGroup, "tab");

        if (pName == NULL || !SVAR_IS_CONSTCHAR(*pName) ||
            (pTab != NULL && !SVAR_IS_BOOL(*pTab)) || pOptions->dSectionCount == MAX_OPT_ELEMS)
        {
            goto invalid;
        }
        pPage               = &pOptions->tSections[pOptions->dSectionCount++];
        pPage->sTitle       = str_c(SVAR_GET_CONSTCHAR(*pName));
        pPage->sGameFolder  = _Mod_Text(pGroup, "gameFolder");
        pPage->sBrowseTitle = _Mod_Text(pGroup, "browseTitle");
        pPage->dFirst       = pOptions->dCount;
        pPage->bTabbed      = pTab == NULL || SVAR_GET_BOOL(*pTab);

        if (pPage->bTabbed)
        {
            ++pOptions->dTabCount;
        }
        else if (pOptions->dSectionCount - pOptions->dTabCount > 1)
        {
            goto invalid;
        }
        for (j = 1; j <= pGroup->dCount; ++j)
        {
            const SVar *pEntry = _SVar_Index(pGroup, j);
            const SVarTable *pWidget;
            const SVar *pID, *pTitle, *pTooltip, *pType, *pDefault, *pChoices, *pReset, *pDisabled;
            GUIOptElement *pElem;
            double fType, fValue;
            unsigned int dLimit;
            if (pEntry == NULL || pEntry->eType != CTYPE_LUATABLE)
            {
                continue;
            }
            if (pOptions->dCount == MAX_OPT_ELEMS)
            {
                goto invalid;
            }
            pWidget   = (SVarTable*)SVAR_GET_LUATABLE(*pEntry);
            pID       = _SVar_Field(pWidget, "id");
            pTitle    = _SVar_Field(pWidget, "title");
            pTooltip  = _SVar_Field(pWidget, "tooltip");
            pType     = _SVar_Field(pWidget, "type");
            pDefault  = _SVar_Field(pWidget, "default");
            pReset    = _SVar_Field(pWidget, "reset");
            pDisabled = _SVar_Field(pWidget, "disabled");
            pChoices  = _SVar_Field(pWidget, "optTitle");
            if (pID == NULL || !SVAR_IS_CONSTCHAR(*pID) || pTitle == NULL ||
                !SVAR_IS_CONSTCHAR(*pTitle) || pType == NULL || !SVAR_IS_DOUBLE(*pType) || pDefault == NULL)
            {
                goto invalid;
            }
            fType = SVAR_GET_DOUBLE(*pType);
            if (!(fType > UI_WIDGET_NULL && fType < UI_WIDGET_MAX) || fType != (unsigned int)fType)
            {
                goto invalid;
            }
            pElem         = &pOptions->tElements[pOptions->dCount++];
            pElem->sKeyID = str_c(SVAR_GET_CONSTCHAR(*pID));
            pElem->sTitle = str_c(SVAR_GET_CONSTCHAR(*pTitle));
            if (pTooltip != NULL)
            {
                if (!SVAR_IS_CONSTCHAR(*pTooltip))
                {
                    goto invalid;
                }
                pElem->sTooltip = str_c(SVAR_GET_CONSTCHAR(*pTooltip));
            }
            pElem->eType     = (EUIWidgetType)fType;
            pElem->bDisabled = pDisabled != NULL && SVAR_IS_BOOL(*pDisabled) && SVAR_GET_BOOL(*pDisabled);
            if (pChoices != NULL && pChoices->eType == CTYPE_LUATABLE)
            {
                const SVarTable *pLabels = (SVarTable*)SVAR_GET_LUATABLE(*pChoices);
                if (pLabels->dCount > MAX_OPT_CHOICES)
                {
                    goto invalid;
                }
                for (k = 1; k <= pLabels->dCount; ++k)
                {
                    const SVar *pLabel = _SVar_Index(pLabels, k);
                    if (pLabel == NULL || !SVAR_IS_CONSTCHAR(*pLabel))
                    {
                        goto invalid;
                    }
                    pElem->sOptTitle[pElem->dNumOfOptions++] = str_c(SVAR_GET_CONSTCHAR(*pLabel));
                }
            }
            if (pElem->eType == UI_WIDGET_LINE)
            {
                continue;
            }
            if (pElem->eType == UI_WIDGET_EDIT)
            {
                if (!SVAR_IS_CONSTCHAR(*pDefault))
                {
                    goto invalid;
                }
                if (pReset != NULL && !SVAR_IS_CONSTCHAR(*pReset))
                {
                    goto invalid;
                }
                pElem->bReset = pReset != NULL;
                pElem->sResetString = pReset ? str_c(SVAR_GET_CONSTCHAR(*pReset)) : NULL;
                pElem->sOutputString = str_c(SVAR_GET_CONSTCHAR(*pDefault));
                continue;
            }
            if (!SVAR_IS_DOUBLE(*pDefault) ||
                (pElem->eType != UI_WIDGET_CHECKBOX && pElem->eType != UI_WIDGET_KEY && pElem->dNumOfOptions == 0))
            {
                goto invalid;
            }
            dLimit = pElem->eType == UI_WIDGET_KEY ? 255 : pElem->eType == UI_WIDGET_CHECKBOX ? 1 :
                pElem->eType == UI_WIDGET_LISTBOX ? (pElem->dNumOfOptions == 32 ? UINT32_MAX :
                    (1U << pElem->dNumOfOptions) - 1) : pElem->dNumOfOptions - 1;
            fValue = SVAR_GET_DOUBLE(*pDefault);
            if (!(fValue >= 0 && fValue <= dLimit) || fValue != (unsigned int)fValue)
            {
                goto invalid;
            }
            pElem->dChoice = (unsigned int)fValue;
            if (pReset != NULL)
            {
                if (!SVAR_IS_DOUBLE(*pReset))
                {
                    goto invalid;
                }
                fValue = SVAR_GET_DOUBLE(*pReset);
                if (!(fValue >= 0 && fValue <= dLimit) || fValue != (unsigned int)fValue)
                {
                    goto invalid;
                }
                pElem->bReset = TRUE;
                pElem->dReset = (unsigned int)fValue;
            }
        }
        pPage->dEnd = pOptions->dCount;
    }
    for (i = 0; i < pOptions->dCount; ++i)
    {
        GUIOptElement *pElem = &pOptions->tElements[i];
        pElem->dInitialChoice = pElem->dChoice;
        pElem->sInitialString = pElem->sOutputString ? str_copy(pElem->sOutputString) : NULL;
    }
    return pOptions;

invalid:
    _al_printf(pApp, "[Launcher] Invalid settings form.\n");
    _Options_Free(&pOptions);
    return NULL;
}

static bool_t
_Options_Show(GUIOptions *pOptions, const char *sTitle)
{
    bool_t bAccepted;
    pOptions->pApp->pActiveOptions = pOptions;
    bAccepted = _Nappgui_ShowModal(pOptions->pApp, Panel_GetModalOptions(pOptions), sTitle) == MODAL_ACCEPT;
    pOptions->pApp->pActiveOptions = NULL;
    pOptions->pAccept = NULL;
    return bAccepted;
}

static unsigned int
_Option_Choice(const GUIOptElement *pElem)
{
    unsigned int i, dValue = 0;
    switch (pElem->eType)
    {
        case UI_WIDGET_RADIO:
            for (i = 0; i < pElem->dNumOfOptions; ++i)
            {
                if (button_get_state(layout_get_button((Layout*)pElem->pElement, (i % 3) * 2 + 1, i / 3)) == ekGUI_ON)
                {
                    return i;
                }
            }
            return pElem->dChoice;
        case UI_WIDGET_CHECKBOX:
            return button_get_state((Button*)pElem->pElement) == ekGUI_ON ? 1 : 0;
        case UI_WIDGET_POPUP:
            return popup_get_selected((PopUp*)pElem->pElement);
        case UI_WIDGET_LISTBOX:
            for (i = 0; i < pElem->dNumOfOptions; ++i)
            {
                if (listbox_checked((ListBox*)pElem->pElement, i))
                {
                    dValue |= 1U << i;
                }
            }
            return dValue;
        case UI_WIDGET_KEY:
            return pElem->dPendingChoice;
        case UI_WIDGET_NULL:
        case UI_WIDGET_EDIT:
        case UI_WIDGET_LINE:
        case UI_WIDGET_MAX:
        default:
            return pElem->dChoice;
    }
}

static void
_Options_WindowSize(GUIOptions *pOptions)
{
    /* Windowed is the third entry in the shared window mode popup. */
    if (pOptions->pWindowMode)
    {
        bool_t bWindowed = popup_get_selected(pOptions->pWindowMode) == 2;
        if (pOptions->pWindowWidth)
            cell_enabled(layout_cell(pOptions->pWindowWidth, 1, 0), bWindowed);
        if (pOptions->pWindowHeight)
            cell_enabled(layout_cell(pOptions->pWindowHeight, 1, 0), bWindowed);
    }
}

static void
_Callback_WindowSize(GUIOptions *pOptions, Event *e)
{
    /* Auto needs a fixed opposite dimension. The first numeric presets are 640 and 480. */
    if (pOptions->pWindowWidth && pOptions->pWindowHeight)
    {
        PopUp *pWidth = layout_get_popup(pOptions->pWindowWidth, 1, 0);
        PopUp *pHeight = layout_get_popup(pOptions->pWindowHeight, 1, 0);
        if (popup_get_selected(pWidth) == 0 && popup_get_selected(pHeight) == 0)
            popup_selected(event_sender(e, PopUp) == pWidth ? pHeight : pWidth, 1);
    }
}

static void
_Options_Update(GUIOptions *pOptions)
{
    unsigned int i;
    bool_t bChanged = FALSE;
    for (i = 0; i < pOptions->dCount; ++i)
    {
        const GUIOptElement *pElem = &pOptions->tElements[i];
        if (pElem->eType == UI_WIDGET_EDIT)
        {
            const char *sValue = edit_get_text((Edit*)pElem->pElement);
            bChanged = strcmp(sValue, tc(pElem->sOutputString)) != 0;
        }
        else
        {
            bChanged = _Option_Choice(pElem) != pElem->dChoice;
        }
        if (bChanged)
        {
            break;
        }
    }
    _Options_WindowSize(pOptions);
    cell_enabled(pOptions->pAccept, bChanged);
}

static SVarTable *
_Options_Values(const GUIOptions *pOptions)
{
    SVarTable *pValues = _SVar_TableNew(pOptions->dCount);
    unsigned int i;
    for (i = 0; i < pOptions->dCount; ++i)
    {
        const GUIOptElement *pElem = &pOptions->tElements[i];
        SVar tValue;
        if (pElem->eType == UI_WIDGET_LINE)
        {
            continue;
        }
        if (pElem->eType == UI_WIDGET_EDIT)
        {
            _SVar_String(&tValue, tc(pElem->sOutputString));
        }
        else
        {
            SVAR_INT(tValue, (int)pElem->dChoice);
        }
        _SVar_TableAdd(pValues, tc(pElem->sKeyID), &tValue);
    }
    return pValues;
}

static Panel*
_Panel_GetModalOptionSubpanel(GUIOptions *pOptions, unsigned int dFirst, unsigned int dEnd, real32_t fHeight)
{
    Panel       *pPanelMain  = panel_scroll(FALSE,TRUE);
    Layout      *pLayoutMain = layout_create(1, (dEnd - dFirst) * 2 + 1);
    Font        *pFontBold   = font_system(16, ekFBOLD);

    unsigned int i      = 0;
    unsigned int j      = 0;
    unsigned int dRow   = 0;

    const unsigned int dCorruptedRow = 999;

    GUIOptElement *pElem;


    /* Layout: Main */
    layout_skcolor(pLayoutMain, gui_line_color());
    layout_margin4(pLayoutMain, _fDefMarg, _fDefMarg * 4.f, _fDefMarg, _fDefMarg);

    for(i = dFirst; i < dEnd; i ++)
    {
        Label           *pLabel;
        Layout          *pLayoutLabelRow;
        unsigned int     dCurRow;
        const char      *sTooltip;

        pElem = &pOptions->tElements[i];
        assert(IS_VALID(pElem));
        sTooltip = pElem->sTooltip ? tc(pElem->sTooltip) : NULL;

        if (pElem->eType == UI_WIDGET_NULL)
        {
            continue;
        }

        if (pElem->eType == UI_WIDGET_LINE)
        {
            layout_vsize(pLayoutMain, dRow, _fDefMarg * 2.f + 1.f);
            layout_line(pLayoutMain, line_horizontal(), 0, dRow++);
            continue;
        }

        pLabel          = label_create();
        pLayoutLabelRow = layout_create(2, 1);
        dCurRow         = dRow;

        /* Default row widgets */
        label_font(pLabel, pFontBold);
        label_text(pLabel, tc(pElem->sTitle));
        view_tooltip((View*)pLabel, sTooltip);

        layout_halign(pLayoutLabelRow, 0, 0, ekLEFT);
        layout_hexpand(pLayoutLabelRow, 0);
        layout_hsize(pLayoutLabelRow, 0, 384.f);
        layout_margin4(pLayoutLabelRow, dRow > 0 ? _fDefMarg : 0.f, 0.f, _fDefMarg, 0.f);
        layout_label(pLayoutLabelRow, pLabel, 0, 0);

        /* Custom widgets */
        switch(pElem->eType)
        {
            case UI_WIDGET_RADIO:
                {
                    unsigned int dColumns   = pElem->dNumOfOptions < 3 ? pElem->dNumOfOptions : 3;
                    Layout *pLayoutButton   = layout_create(dColumns * 2, (pElem->dNumOfOptions + 2) / 3);
                    Layout *pLayoutExtraRow = layout_create(1,1);

                    /* Store layout instead of button because there are multiple buttons present there */
                    pElem->pElement = pLayoutButton;

                    layout_margin4(pLayoutButton, 0.f, LAYOUT_DEFAULT_MARGIN, 0.f, 0.f);

                    for(j = 0; j < pElem->dNumOfOptions; j++)
                    {
                        Label *pLabelOpt    = label_create();
                        Button *pButton     = button_radio();
                        unsigned int pos    = (j % 3) * 2;
                        unsigned int row    = j / 3;

                        label_text(pLabelOpt, tc(pElem->sOptTitle[j]));
                        view_tooltip((View*)pLabelOpt, sTooltip);
                        button_tooltip(pButton, sTooltip);
                        label_align(pLabelOpt, ekLEFT);

                        button_tag(pButton, (MODAL_OPT_A + i) );
                        if (pElem->dChoice == j)
                        {
                            button_state(pButton, ekGUI_ON);
                        }

                        layout_label(pLayoutButton, pLabelOpt, pos, row);
                        layout_button(pLayoutButton, pButton, pos + 1, row);

                        layout_hexpand(pLayoutButton, pos);
                        layout_hexpand(pLayoutButton, pos+1);
                        layout_halign(pLayoutButton, pos, row, ekLEFT);
                        layout_halign(pLayoutButton, pos+1, row, ekLEFT);
                        layout_hsize(pLayoutButton, pos, 128);
                        layout_hsize(pLayoutButton, pos+1, 64);
                    }

                    
                    layout_margin(pLayoutButton, LAYOUT_DEFAULT_MARGIN);
                    layout_skcolor(pLayoutButton, gui_line_color());

                    layout_layout(pLayoutExtraRow, pLayoutButton, 0, 0);
                    layout_layout(pLayoutMain, pLayoutExtraRow, 0, dRow+1);

                    dRow += 2;
                }
                break;
            case UI_WIDGET_CHECKBOX:
                {
                    Button *pCheckbox  = button_check();

                    pElem->pElement    = pCheckbox;

                    button_text(pCheckbox, tc(pElem->sOptTitle[0]));
                    button_tooltip(pCheckbox, sTooltip);

                    layout_halign(pLayoutLabelRow, 1, 0, ekRIGHT);
                    layout_button(pLayoutLabelRow, pCheckbox, 1, 0);

                    if (pElem->dChoice > 0)
                    {
                        button_state(pCheckbox, ekGUI_ON);
                    }

                    dRow++;
                }
                break;
            case UI_WIDGET_POPUP:
                {
                    PopUp *pPopup = popup_create();

                    pElem->pElement = pPopup;

                    for(j = 0; j < pElem->dNumOfOptions; j++)
                    {
                        popup_add_elem(pPopup, tc(pElem->sOptTitle[j]), NULL);
                    }

                    popup_selected(pPopup, pElem->dChoice);
                    popup_tooltip(pPopup, sTooltip);
                    layout_popup(pLayoutLabelRow, pPopup, 1, 0);
                    layout_hsize(pLayoutLabelRow, 1, 192.f);
                    if (str_equ(pElem->sKeyID, "windowmode"))
                        pOptions->pWindowMode = pPopup;
                    else if (str_equ(pElem->sKeyID, "windowwidth") || str_equ(pElem->sKeyID, "windowheight"))
                    {
                        if (str_equ(pElem->sKeyID, "windowwidth"))
                            pOptions->pWindowWidth = pLayoutLabelRow;
                        else
                            pOptions->pWindowHeight = pLayoutLabelRow;
                        popup_OnSelect(pPopup, listener(pOptions, _Callback_WindowSize, GUIOptions));
                    }

                    dRow++;
                }
                break;
            case UI_WIDGET_KEY:
                {
                    Button *pButton = button_push();

                    pElem->pElement = pButton;
                    pElem->dPendingChoice = pElem->dChoice;
                    _OptionKey_Label(pElem);
                    button_width(pButton, 96.f);
                    button_tag(pButton, i);
                    button_tooltip(pButton, sTooltip);
                    button_OnClick(pButton, listener(pOptions, _Callback_OptionKeySelect, GUIOptions));
                    layout_button(pLayoutLabelRow, pButton, 1, 0);
                    layout_halign(pLayoutLabelRow, 1, 0, ekRIGHT);
                    dRow++;
                }
                break;
            case UI_WIDGET_EDIT:
                {
                    Edit  *pEdit    = edit_create();

                    pElem->pElement = pEdit;

                    edit_text(pEdit, tc(pElem->sOutputString));
                    edit_tooltip(pEdit, sTooltip);

                    layout_edit(pLayoutLabelRow, pEdit, 1, 0);
                    layout_hsize(pLayoutLabelRow, 1, 192.f);

                    dRow++;
                }
                break;
            case UI_WIDGET_LISTBOX:
                {
                    ListBox *pListbox        = listbox_create();
                    Layout  *pLayoutExtraRow = layout_create(1,1);

                    pElem->pElement = pListbox;

                    listbox_checkbox(pListbox, TRUE);
                    view_tooltip((View*)pListbox, sTooltip);
                    for(j = 0; j < pElem->dNumOfOptions; j++)
                    {
                        const bool_t bCheckbox = (pElem->dChoice & (1U << j)) != 0;

                        listbox_add_elem(pListbox, tc(pElem->sOptTitle[j]), NULL);
                        listbox_check(pListbox, j, bCheckbox);
                    }

                    layout_hsize(pLayoutExtraRow, 0, 256.f);
                    layout_listbox(pLayoutExtraRow, pListbox, 0, 0);
                    layout_layout(pLayoutMain, pLayoutExtraRow, 0, dRow+1);

                    dRow += 2;
                }
                break;
            case UI_WIDGET_LINE:
            case UI_WIDGET_NULL:
            case UI_WIDGET_MAX:
            default:
                dCurRow = dCorruptedRow; /* wrong/corrupted widget */
                break;
        }

        if (dCurRow != dCorruptedRow)
        {
            layout_layout(pLayoutMain, pLayoutLabelRow, 0, dCurRow);
            if (pElem->bDisabled)
            {
                for (j = dCurRow; j < dRow; ++j)
                    cell_enabled(layout_cell(pLayoutMain, 0, j), FALSE);
            }
        }
    }

    layout_vexpand(pLayoutMain, dRow);

    /* Panel: Main */
    panel_size(pPanelMain, s2df(0.f, fHeight));
    panel_layout(pPanelMain, pLayoutMain);

    /* cleanup */
    font_destroy(&pFontBold);

    return pPanelMain;
}

static void
_Callback_OptionTabSelect(GUIOptions *pOptions, Event *e)
{
    const EvButton *pButton = event_params(e, EvButton);
    if (pButton->index < pOptions->dTabCount)
    {
        panel_visible_layout(pOptions->pPages, pButton->index);
        panel_update(pOptions->pPages);
    }
}

static void
_Callback_BrowseGameFolder(GUIOptionSection *pSection, Event *e)
{
    const char *path = tc(pSection->sGameFolder);
#ifdef _WIN32
    wchar_t folder[32768];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, folder, 32768))
        ShellExecuteW(NULL, L"open", folder, NULL, NULL, SW_SHOWNORMAL);
#elif defined(__linux__)
    GFile *file = g_file_new_for_path(path);
    char *uri = g_file_get_uri(file);
    g_app_info_launch_default_for_uri(uri, NULL, NULL);
    g_free(uri);
    g_object_unref(file);
#endif
    (void)e;
}

Panel*
Panel_GetModalOptions(GUIOptions *pOptions)
{
    Panel       *pPanelMain         = panel_create();
    Layout      *pLayoutMain        = layout_create(1,4);
    Layout      *pLayoutButtons     = layout_create(4,1);
    Button      *pButtonAccept      = button_push();
    Button      *pButtonCancel      = button_push();
    Tabs        *pTabs              = NULL;
    const GUIOptionSection *pCommon = NULL;
    real32_t fHeight = PANEL_DEFAULT_H - PANEL_DEFAULT_H / 8.f - (pOptions->dTabCount > 1 ? 32.f : 0.f);
    real32_t fCommonHeight = 0.f;
    unsigned int i;

    for (i = 0; i < pOptions->dSectionCount; ++i)
    {
        if (!pOptions->tSections[i].bTabbed)
        {
            pCommon = &pOptions->tSections[i];
        }
    }
    if (pCommon != NULL && pOptions->dTabCount > 0)
    {
        fCommonHeight = _fDefMarg * 2.f;
        for (i = pCommon->dFirst; i < pCommon->dEnd; ++i)
        {
            EUIWidgetType eType = pOptions->tElements[i].eType;
            fCommonHeight += eType == UI_WIDGET_LINE ? _fDefMarg * 2.f + 1.f :
                eType == UI_WIDGET_RADIO || eType == UI_WIDGET_LISTBOX ? 80.f : 40.f;
        }
        if (fCommonHeight > fHeight / 3.f)
        {
            fCommonHeight = fHeight / 3.f;
        }
        fHeight -= fCommonHeight + _fDefMarg;
    }
    if (pCommon != NULL || pOptions->dTabCount == 0)
    {
        Panel *pContent = _Panel_GetModalOptionSubpanel(pOptions,
            pCommon ? pCommon->dFirst : 0, pCommon ? pCommon->dEnd : 0,
            pOptions->dTabCount ? fCommonHeight : fHeight);
        layout_panel(pLayoutMain, pContent, 0, 0);
        layout_vmargin(pLayoutMain, 0, _fDefMarg);
    }
    pOptions->pPages = pOptions->dTabCount ? panel_create() : NULL;
    if (pOptions->dTabCount > 1)
    {
        pTabs = tabs_create(ekGUI_POS_TOP);
        tabs_length(pTabs, PANEL_DEFAULT_W - _fDefMarg * 4.f);
        layout_tabs(pLayoutMain, pTabs, 0, 1);
        layout_vmargin(pLayoutMain, 1, _fDefMarg);
    }
    for (i = 0; i < pOptions->dSectionCount; ++i)
    {
        GUIOptionSection *pSection = &pOptions->tSections[i];
        if (pSection->bTabbed)
        {
            bool_t browse = !str_empty(pSection->sGameFolder) && !str_empty(pSection->sBrowseTitle);
            Layout *pPage = layout_create(1, browse ? 2 : 1);
            Panel *pContent = _Panel_GetModalOptionSubpanel(pOptions, pSection->dFirst, pSection->dEnd, fHeight);
            layout_panel(pPage, pContent, 0, 0);
            if (browse)
            {
                Button *button = button_push();
                button_text(button, tc(pSection->sBrowseTitle));
                button_OnClick(button, listener(pSection, _Callback_BrowseGameFolder, GUIOptionSection));
                layout_button(pPage, button, 0, 1);
                layout_vmargin(pPage, 0, _fDefMarg);
                layout_vexpand(pPage, 0);
            }
            panel_layout(pOptions->pPages, pPage);
            if (pTabs != NULL)
            {
                tabs_add_elem(pTabs, tc(pSection->sTitle), NULL);
            }
        }
    }
    if (pTabs != NULL)
    {
        /* The first tab and layout are already active. In NAppGUI 1.6.3
           tabs_selected() leaves GTK selection events disabled. */
        tabs_OnSelect(pTabs, listener(pOptions, _Callback_OptionTabSelect, GUIOptions));
    }

    /* Button: Accept */
    button_text(pButtonAccept, TXT_BTN_ACCEPT);
    button_tag(pButtonAccept, MODAL_ACCEPT);
    button_OnClick(pButtonAccept, listener(pOptions, Callback_OnButtonModalOptions, GUIOptions));
    button_width(pButtonAccept, 128.f);

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_OnClick(pButtonCancel, listener(pOptions, Callback_OnButtonModalOptions, GUIOptions));
    button_width(pButtonCancel, 128.f);

    /* Layout: Buttons */
    layout_margin4(pLayoutButtons, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    for (i = 0; i < pOptions->dCount; ++i)
    {
        if (pOptions->tElements[i].bReset)
        {
            Button *pButtonDefaults = button_push();
            button_text(pButtonDefaults, TXT_BTN_DEFAULTS);
            button_OnClick(pButtonDefaults, listener(pOptions, _Callback_OptionDefaults, GUIOptions));
            layout_button(pLayoutButtons, pButtonDefaults, 0, 0);
            break;
        }
    }
    layout_hexpand(pLayoutButtons, 1);
    layout_hmargin(pLayoutButtons, 2, 8.f);
    layout_halign(pLayoutButtons, 0, 0, ekLEFT);
    layout_halign(pLayoutButtons, 3, 0, ekRIGHT);
    layout_button(pLayoutButtons, pButtonCancel, 2, 0);
    layout_button(pLayoutButtons, pButtonAccept, 3, 0);
    pOptions->pAccept = layout_cell(pLayoutButtons, 3, 0);
    cell_enabled(pOptions->pAccept, FALSE);
    _Options_WindowSize(pOptions);
    
    /* Layout: Main */
    layout_margin(pLayoutMain, LAYOUT_DEFAULT_MARGIN);
    layout_vexpand(pLayoutMain, pOptions->dTabCount ? 2 : 0);
    layout_valign(pLayoutMain, 0, 3, ekBOTTOM);
    if (pOptions->pPages != NULL)
    {
        layout_panel(pLayoutMain, pOptions->pPages, 0, 2);
    }
    layout_layout(pLayoutMain, pLayoutButtons, 0, 3);
    layout_show_row(pLayoutMain, 0, pCommon != NULL || pOptions->dTabCount == 0);
    layout_show_row(pLayoutMain, 1, pTabs != NULL);
    layout_show_row(pLayoutMain, 2, pOptions->dTabCount > 0);

    /* Panel: Main */
    panel_size(pPanelMain,s2df(PANEL_DEFAULT_W, PANEL_DEFAULT_H));
    panel_layout(pPanelMain, pLayoutMain);

    return pPanelMain;
}

static void
_Callback_OnLabelModManagerSubpanel(String *pLabelText, Event *e)
{
    osapp_open_url(tc(pLabelText));
    unref(e);
}

static void
_Mods_Clear(AppGUI *pApp)
{
    unsigned int i;
    for (i = 0; i < MAX_MOD_ELEMS; ++i)
    {
        GUIModElement *pMod = &pApp->pElementSets->pModElementArray[i];
        str_destopt(&pMod->sID);
        str_destopt(&pMod->sRoot);
        str_destopt(&pMod->sName);
        str_destopt(&pMod->sAuthor);
        str_destopt(&pMod->sDescription);
        str_destopt(&pMod->sVersion);
        str_destopt(&pMod->sTags);
        str_destopt(&pMod->sWebsite);
        str_destopt(&pMod->sPreview);
        str_destopt(&pMod->sReadme);
        str_destopt(&pMod->sDownload);
        _Options_Free(&pMod->pOptions);
    }
    memset(pApp->pElementSets->pModElementArray, 0, sizeof(GUIModElement) * MAX_MOD_ELEMS);
}

static String *
_Mod_Text(const SVarTable *pTable, const char *sKey)
{
    const SVar *pValue = _SVar_Field(pTable, sKey);
    return str_c(pValue != NULL && SVAR_IS_CONSTCHAR(*pValue) ? SVAR_GET_CONSTCHAR(*pValue) : "");
}

static void
_Callback_ModSettings(GUIModElement *pMod, Event *e)
{
    if (pMod->pOptions != NULL)
    {
        _Options_Show(pMod->pOptions, tc(pMod->sName));
        _Mods_Update(pMod->pOptions->pApp);
    }
    unref(e);
}

static void
_Callback_ModReadme(AppGUI *pApp, Event *e)
{
    const unsigned int dIndex = button_get_tag(event_sender(e, Button));
    const GUIModElement *pMod = &pApp->pElementSets->pModElementArray[dIndex];
    String   *sText   = hfile_string(tc(pMod->sReadme), NULL);
    String   *sTitle  = str_printf("%s - %s", tc(pMod->sName), TXT_BTN_README);
    Panel    *pPanel  = panel_create();
    Layout   *pLayout = layout_create(1, 2);
    TextView *pText   = textview_create();
    Button   *pClose  = button_push();

    if (sText == NULL)
    {
        _al_printf(pApp, "[Mods] Cannot read %s\n", tc(pMod->sReadme));
    }
    textview_size(pText, s2df(PANEL_DEFAULT_W, PANEL_DEFAULT_H - 80.f));
    textview_wrap(pText, TRUE);
    textview_editable(pText, FALSE);
    textview_scroll_visible(pText, FALSE, TRUE);
    textview_writef(pText, sText ? tc(sText) : TXT_ERROR_README);

    button_text(pClose, TXT_BTN_CLOSE);
    button_width(pClose, 96.f);
    button_tag(pClose, MODAL_ACCEPT);
    button_OnClick(pClose, listener(pApp, Callback_OnButtonModalMessage, AppGUI));

    layout_textview(pLayout, pText, 0, 0);
    layout_button(pLayout, pClose, 0, 1);
    layout_margin(pLayout, 16.f);
    layout_vmargin(pLayout, 0, 16.f);
    layout_vexpand(pLayout, 0);
    cell_padding(layout_cell(pLayout, 0, 0), 8.f);
    layout_halign(pLayout, 0, 1, ekRIGHT);
    layout_valign(pLayout, 0, 1, ekBOTTOM);
    panel_layout(pPanel, pLayout);

    _Nappgui_ShowModal(pApp, pPanel, tc(sTitle));
    str_destroy(&sTitle);
    str_destopt(&sText);
}

static void
_Mods_SetIcon(AppGUI *pApp)
{
    if (pApp->pWidgets->pModsButton != NULL)
    {
        const Image *pIcon = gui_dark_mode() ? (const Image*)ICO_PUZZLE_DARK_PNG : (const Image*)ICO_PUZZLE_PNG;
        button_image(pApp->pWidgets->pModsButton, pApp->pWidgets->bModUpdates && !pApp->pWidgets->bHideModUpdateIcon ?
            (const Image*)ICO_PUZZLE_AVAILABLE_PNG : pIcon);
    }
}

static void
_Mods_SetRow(ListBox *pList, uint32_t dIndex, const GUIModElement *pMod)
{
    String *sName = pMod->bDownloaded ? str_copy(pMod->sName) : str_printf("↓  %s", tc(pMod->sName));
    if (pMod->bModUpdate)
    {
        str_cat(&sName, " — ");
        str_cat(&sName, gui_text(TXT_BTN_DOWNLOAD_UPDATE));
    }
    listbox_set_elem(pList, dIndex, tc(sName), NULL);
    listbox_color(pList, dIndex, pMod->bDownloaded ? kCOLOR_DEFAULT :
        color_gray(gui_dark_mode() ? 175 : 105));
    str_destroy(&sName);
}

static void
_Callback_ModDownloadRefresh(AppGUI *pApp, Event *e)
{
    ListBox *pList = pApp->pWidgets->pListBox;
    unref(e);

    if (pApp->eCurrentUIEvent == UIEVENT_MODAL_MODS && pList != NULL)
    {
        uint32_t dIndex = listbox_get_selected(pList);
        if (dIndex < listbox_count(pList))
        {
            layout_panel_replace(pApp->pWindows->pLayoutExtra,
                _Panel_GetModalModManagerSubpanel(pApp, dIndex), 1, 0);
        }
    }
}

static void
_Callback_ModDownload(AppGUI *pApp, Event *e)
{
    unsigned int dIndex = button_get_tag(event_sender(e, Button));
    GUIModElement *pMod = &pApp->pElementSets->pModElementArray[dIndex];
    const String *sRoot = pMod->sRoot;
    String *sTitle;
    bool_t bSuccess;

    if (pMod->bDownloaded)
    {
        return;
    }
    _Mods_Update(pApp);
    sTitle = str_printf("%s - %s (%s)", gui_text(TXT_TITLE_MOD_DOWNLOAD), tc(pMod->sName), tc(pMod->sVersion));
    bSuccess = _Download_Show(pApp, tc(pMod->sDownload), tc(sRoot), tc(pMod->sVersion), TRUE, tc(sTitle));
    str_destroy(&sTitle);
    if (bSuccess)
    {
        String *sReadme = str_cpath("%s/Locales/%s/readme.txt", tc(sRoot),
            pApp->sUILanguage ? tc(pApp->sUILanguage) : "en_US");
        pMod->bModUpdate = FALSE;
        pMod->bDownloaded = TRUE;
        _Mods_SetRow(pApp->pWidgets->pListBox, dIndex, pMod);
        pMod->bContentChanged = pMod->bActive;
        if (hfile_exists(tc(sReadme), NULL))
        {
            str_upd(&pMod->sReadme, tc(sReadme));
        }
        else if (str_empty(pMod->sReadme))
        {
            str_destroy(&sReadme);
            sReadme = str_cpath("%s/readme.txt", tc(sRoot));
            if (hfile_exists(tc(sReadme), NULL))
            {
                str_upd(&pMod->sReadme, tc(sReadme));
            }
        }
        str_destroy(&sReadme);
        /* GTK still uses the Download button after its click callback returns. */
        gui_OnIdle(listener(pApp, _Callback_ModDownloadRefresh, AppGUI));
    }
    _Mods_Update(pApp);
}

static Panel*
_Panel_GetModalModManagerSubpanel(AppGUI *pApp, const unsigned int dModIndex)
{
    Panel       *pPanelMain         = panel_create();
    Panel       *pPanelPreview      = panel_scroll(FALSE,TRUE);
    Layout      *pLayoutMain        = layout_create(1,2);
    Layout      *pLayoutScreen      = layout_create(1,1);
    Layout      *pLayoutModPreview  = layout_create(1, 7);
    Layout      *pLayoutDescription = layout_create(1,1);
    Layout      *pLayoutButtons;
    Label       *pLabelModTitle     = label_create();
    Label       *pLabelModAuthor    = label_create();
    Label       *pLabelModDesc      = label_create();
    Label       *pLabelModVersion   = label_create();
    Label       *pLabelModTags      = label_create();
    Label       *pLabelModWebsite   = label_create();
    ImageView   *pImageViewScreen   = imageview_create();
    Font        *pFontBold          = font_system(16, ekFBOLD);
    Font        *pFontItalic        = font_system(16, ekFITALIC );
    Image       *pImage;
    ferror_t    eError;

    GUIModElement *pElem;

    cassert_no_null(pApp->pElementSets->pModElementArray);
    pElem = &pApp->pElementSets->pModElementArray[dModIndex];
    cassert_no_null(pElem);

    /* Labels: Mod credentials */
    label_text(pLabelModTitle, tc(pElem->sName));
    label_font(pLabelModTitle, pFontBold);
    label_text(pLabelModAuthor, tc(pElem->sAuthor));
    label_font(pLabelModAuthor, pFontItalic);
    label_text(pLabelModDesc, tc(pElem->sDescription));
    label_text(pLabelModVersion, tc(pElem->sVersion));
    label_font(pLabelModVersion, pFontItalic);
    label_text(pLabelModTags, tc(pElem->sTags));
    label_text(pLabelModWebsite, tc(pElem->sWebsite));
    label_multiline(pLabelModWebsite, TRUE);
    label_multiline(pLabelModDesc, TRUE);
    label_style_over(pLabelModWebsite, ekFUNDERLINE);
    label_OnClick(pLabelModWebsite, listener(pElem->sWebsite, _Callback_OnLabelModManagerSubpanel, String));

    /* Image View: Mod Preview */
    pImage = image_from_file(tc(pElem->sPreview), &eError);
    imageview_image(pImageViewScreen, eError == ekFOK ? pImage : (const Image*)TITLE_JPG);
    imageview_size(pImageViewScreen, s2df(PANEL_DEFAULT_W / 2.f, 240));
    imageview_scale(pImageViewScreen, ekGUI_SCALE_ADJUST);

    /* Layout: Screenshot */
    layout_margin(pLayoutScreen, 0.f);
    layout_hsize(pLayoutScreen, 0, PANEL_DEFAULT_W / 2.f);
    layout_imageview(pLayoutScreen, pImageViewScreen, 0, 0);

    /* Layout: Mod Description */
    layout_hsize(pLayoutDescription, 0, (PANEL_DEFAULT_W / 2.f) - (_fDefMarg * 2.f));
    layout_margin4(pLayoutDescription, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    layout_skcolor(pLayoutDescription, gui_line_color());
    layout_valign(pLayoutDescription, 0, 0, ekTOP);
    layout_label(pLayoutDescription, pLabelModDesc, 0, 0);

    /* Layout: Mod Preview */
    layout_hsize(pLayoutModPreview, 0, PANEL_DEFAULT_W / 2.f);
    layout_vsize(pLayoutModPreview, 0, 240);
    layout_vexpand(pLayoutModPreview, 6);
    layout_vmargin(pLayoutModPreview, 0, _fDefMarg);
    layout_vmargin(pLayoutModPreview, 1, _fDefMarg);
    layout_vmargin(pLayoutModPreview, 2, _fDefMarg);
    layout_vmargin(pLayoutModPreview, 3, _fDefMarg);
    layout_vmargin(pLayoutModPreview, 4, str_empty(pElem->sTags) ? 0.f : _fDefMarg);
    layout_vmargin(pLayoutModPreview, 5, _fDefMarg);
    layout_valign(pLayoutModPreview, 0, 0, ekTOP);
    layout_valign(pLayoutModPreview, 0, 1, ekTOP);
    layout_valign(pLayoutModPreview, 0, 2, ekTOP);
    layout_valign(pLayoutModPreview, 0, 3, ekTOP);
    layout_halign(pLayoutModPreview, 0, 0, ekLEFT);
    layout_halign(pLayoutModPreview, 0, 1, ekLEFT);
    layout_halign(pLayoutModPreview, 0, 2, ekLEFT);
    layout_halign(pLayoutModPreview, 0, 3, ekLEFT);
    layout_halign(pLayoutModPreview, 0, 4, ekLEFT);
    layout_halign(pLayoutModPreview, 0, 5, ekLEFT);
    
    
    layout_layout(pLayoutModPreview, pLayoutScreen, 0, 0);
    layout_label(pLayoutModPreview, pLabelModTitle, 0, 1);
    layout_label(pLayoutModPreview, pLabelModVersion, 0, 2);
    layout_label(pLayoutModPreview, pLabelModAuthor, 0, 3);
    layout_label(pLayoutModPreview, pLabelModTags, 0, 4);
    layout_label(pLayoutModPreview, pLabelModWebsite, 0, 5);
    layout_layout(pLayoutModPreview, pLayoutDescription, 0, 6);
    layout_show_row(pLayoutModPreview, 4, !str_empty(pElem->sTags));

    if (pElem->bDownloaded)
    {
        Button *pReadme   = button_push();
        Button *pSettings = button_push();

        pLayoutButtons = layout_create(3, 1);
        button_text(pReadme, TXT_BTN_README);
        button_tag(pReadme, dModIndex);
        button_OnClick(pReadme, listener(pApp, _Callback_ModReadme, AppGUI));
        button_text(pSettings, TXT_TOOLTIP_SETTINGS);
        button_OnClick(pSettings, listener(pElem, _Callback_ModSettings, GUIModElement));
        layout_hexpand(pLayoutButtons, 0);
        layout_hmargin(pLayoutButtons, 1, _fDefMarg);
        layout_button(pLayoutButtons, pReadme, 1, 0);
        layout_button(pLayoutButtons, pSettings, 2, 0);
        cell_enabled(layout_cell(pLayoutButtons, 1, 0), !str_empty(pElem->sReadme));
        cell_visible(layout_cell(pLayoutButtons, 2, 0), pElem->pOptions != NULL && pElem->pOptions->dCount > 0);
    }
    else
    {
        Button *pDownload = button_push();
        String *sMarker   = str_cpath("%s/.downloaded", tc(pElem->sRoot));

        pLayoutButtons = layout_create(1, 1);
        button_text(pDownload, pElem->bInitialActive || hfile_exists(tc(sMarker), NULL) ? TXT_BTN_DOWNLOAD_UPDATE : TXT_BTN_DOWNLOAD);
        button_tag(pDownload, dModIndex);
        button_OnClick(pDownload, listener(pApp, _Callback_ModDownload, AppGUI));
        layout_button(pLayoutButtons, pDownload, 0, 0);
        layout_halign(pLayoutButtons, 0, 0, ekJUSTIFY);
        str_destroy(&sMarker);
    }

    panel_size(pPanelPreview, s2df(0.f, PANEL_DEFAULT_H - 32.f - _fDefMarg * 4.f));
    panel_layout(pPanelPreview, pLayoutModPreview);

    /* Layout: Main */
    layout_margin4(pLayoutMain, 0, _fDefMarg, 0, _fDefMarg);
    layout_vexpand(pLayoutMain, 0);
    layout_vmargin(pLayoutMain, 0, _fDefMarg * 2.f);
    layout_vsize(pLayoutMain, 1, 32.f);
    layout_valign(pLayoutMain, 0, 1, ekCENTER);
    layout_panel(pLayoutMain, pPanelPreview, 0, 0);
    layout_layout(pLayoutMain, pLayoutButtons, 0, 1);

    /* Panel: Main */
    panel_size(pPanelMain, 
        s2df((PANEL_DEFAULT_W / 2.f), PANEL_DEFAULT_H));
    panel_layout(pPanelMain, pLayoutMain);

    /* cleanup */
    font_destroy(&pFontBold);
    font_destroy(&pFontItalic);
    if (IS_VALID(pImage))
    {
        image_destroy(&pImage);
    }

    return pPanelMain;
}

static void
_Mods_Update(AppGUI *pApp)
{
    const ListBox *pListbox = pApp->pWidgets->pListBox;
    unsigned int i, dCount = listbox_count(pListbox);
    unsigned int dSelected = listbox_get_selected(pListbox);
    bool_t bChanged = FALSE;
    for (i = 0; i < dCount; ++i)
    {
        GUIModElement *pMod = &pApp->pElementSets->pModElementArray[i];
        if (!pMod->bDownloaded && !pMod->bActive)
        {
            listbox_check((ListBox*)pListbox, i, FALSE);
        }
        pMod->bActive = listbox_checked(pListbox, i);
        bChanged |= pMod->bActive != pMod->bInitialActive || pMod->dInitialOrder != i ||
            (pMod->bActive && pMod->bContentChanged) ||
            (pMod->pOptions != NULL && pMod->pOptions->bChanged);
    }
    cell_enabled(pApp->pWidgets->pModsAccept, bChanged);
    cell_enabled(pApp->pWidgets->pModsUp, dSelected < dCount && dSelected > 0);
    cell_enabled(pApp->pWidgets->pModsDown, dSelected < dCount && dSelected + 1 < dCount);
}

static void
_Callback_ModOrder(AppGUI *pApp, Event *e)
{
    ListBox *pListbox = pApp->pWidgets->pListBox;
    GUIModElement *pMods = pApp->pElementSets->pModElementArray;
    unsigned int dAction = button_get_tag(event_sender(e, Button));
    unsigned int dCount = listbox_count(pListbox), dSelected = listbox_get_selected(pListbox);
    unsigned int i, j;
    String *sSelected = dSelected < dCount ? pMods[dSelected].sID : NULL;

    _Mods_Update(pApp);
    if (dAction == 2)
    {
        for (i = 0; i < dCount; ++i)
        {
            for (j = i + 1; j < dCount; ++j)
            {
                if (pMods[j].dDefaultOrder < pMods[i].dDefaultOrder)
                {
                    GUIModElement tMod = pMods[i];
                    pMods[i] = pMods[j];
                    pMods[j] = tMod;
                }
            }
        }
    }
    else if (dSelected < dCount && (dAction == 0 ? dSelected > 0 : dSelected + 1 < dCount))
    {
        unsigned int dOther = dAction == 0 ? dSelected - 1 : dSelected + 1;
        GUIModElement tMod = pMods[dSelected];
        pMods[dSelected] = pMods[dOther];
        pMods[dOther] = tMod;
    }
    for (i = 0; i < dCount; ++i)
    {
        _Mods_SetRow(pListbox, i, &pMods[i]);
        listbox_check(pListbox, i, pMods[i].bActive);
        if (pMods[i].sID == sSelected)
        {
            dSelected = i;
        }
    }
    if (dSelected < dCount)
    {
        listbox_select(pListbox, dSelected, TRUE);
        layout_panel_replace(pApp->pWindows->pLayoutExtra,
            _Panel_GetModalModManagerSubpanel(pApp, dSelected), 1, 0);
    }
    _Mods_Update(pApp);
}

static void
_Callback_OnModManagerListbox(AppGUI *pApp, Event *e)
{
    const EvButton *p = event_params(e, EvButton);

    if (p->index >= MAX_MOD_ELEMS)
    {
        return;
    }

    if (str_empty(pApp->pElementSets->pModElementArray[p->index].sID))
    {
        return;
    }

    layout_panel_replace(
        pApp->pWindows->pLayoutExtra,
        _Panel_GetModalModManagerSubpanel(pApp,p->index),
        1, 0);
    _Mods_Update(pApp);
    unref(e);
}

Panel*
Panel_GetModalModManager(AppGUI* pApp)
{
    Panel       *pPanelMain         = panel_create();
    Panel       *pPanelModPreview   = _Panel_GetModalModManagerSubpanel(pApp, 0);
    Layout      *pLayoutMain        = layout_create(1,2);
    Layout      *pLayoutButtons     = layout_create(2,1);
    Layout      *pLayoutCore        = layout_create(2,1);
    Layout      *pLayoutListboxes   = layout_create(1,2);
    Layout      *pLayoutOrder       = layout_create(4,1);
    Button      *pButtonCancel      = button_push();
    Button      *pButtonOK          = button_push();
    ListBox     *pListboxMods       = listbox_create();

    unsigned int i;

    pApp->pWindows->pLayoutExtra    = pLayoutCore;
    pApp->pWidgets->pListBox        = pListboxMods;

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_OnClick(pButtonCancel, listener(pApp, _Callback_OnButtonModalModManager, AppGUI));
    button_width(pButtonCancel, 128.f);

    /* Button: OK */
    button_text(pButtonOK, TXT_BTN_ACCEPT);
    button_tag(pButtonOK, MODAL_ACCEPT);
    button_OnClick(pButtonOK, listener(pApp, _Callback_OnButtonModalModManager, AppGUI));
    button_width(pButtonOK, 128.f);

    /* Listboxes: */
    listbox_checkbox(pListboxMods, TRUE);
    listbox_size(pListboxMods, s2df((PANEL_DEFAULT_W / 2.f) - 16.f, PANEL_DEFAULT_H - 32.f - _fDefMarg));
    listbox_OnSelect(pListboxMods, listener(pApp, _Callback_OnModManagerListbox, AppGUI));
    for(i = 0; i < MAX_MOD_ELEMS;i++)
    {
        const GUIModElement *pElem = &pApp->pElementSets->pModElementArray[i];

        if (str_empty(pElem->sID))
        {
            continue;
        }

        listbox_add_elem(pListboxMods, "", NULL);
        _Mods_SetRow(pListboxMods, i, pElem);
        listbox_check(pListboxMods, i, pElem->bActive);
    }

    if (listbox_count(pListboxMods) > 0)
    {
        listbox_select(pListboxMods, 0, TRUE);
    }

    /* Layout: Listboxes */
    layout_listbox(pLayoutListboxes, pListboxMods, 0, 0);
    for (i = 0; i < 3; ++i)
    {
        Button *pButton = button_push();
        button_text(pButton, i == 0 ? "\xE2\x86\x91" : i == 1 ? "\xE2\x86\x93" : TXT_BTN_DEFAULTS);
        if (i < 2)
        {
            button_width(pButton, 32.f);
        }
        button_tooltip(pButton, i == 0 ? TXT_MOD_ORDER_UP : i == 1 ? TXT_MOD_ORDER_DOWN : TXT_MOD_ORDER_DEFAULT);
        button_tag(pButton, i);
        button_OnClick(pButton, listener(pApp, _Callback_ModOrder, AppGUI));
        layout_button(pLayoutOrder, pButton, i == 2 ? 3 : i, 0);
    }
    layout_hexpand(pLayoutOrder, 2);
    layout_hmargin(pLayoutOrder, 0, 8.f);
    layout_vexpand(pLayoutListboxes, 0);
    layout_vmargin(pLayoutListboxes, 0, _fDefMarg);
    layout_vsize(pLayoutListboxes, 1, 32.f);
    layout_valign(pLayoutListboxes, 0, 1, ekCENTER);
    layout_layout(pLayoutListboxes, pLayoutOrder, 0, 1);
    pApp->pWidgets->pModsUp   = layout_cell(pLayoutOrder, 0, 0);
    pApp->pWidgets->pModsDown = layout_cell(pLayoutOrder, 1, 0);

    /* Layout: Core */
    layout_hsize(pLayoutCore, 0, (PANEL_DEFAULT_W / 2.f) - 16.f);
    /* layout_hsize(pLayoutCore, 1, PANEL_DEFAULT_W / 2.f); */
    layout_valign(pLayoutCore, 0, 0, ekJUSTIFY);
    layout_valign(pLayoutCore, 1, 0, ekJUSTIFY);
    layout_layout(pLayoutCore, pLayoutListboxes, 0, 0);
    layout_panel(pLayoutCore, pPanelModPreview, 1, 0);

    /* Layout: Buttons */
    layout_margin4(pLayoutButtons, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    layout_button(pLayoutButtons, pButtonCancel, 0, 0);
    layout_button(pLayoutButtons, pButtonOK, 1, 0);
    pApp->pWidgets->pModsAccept = layout_cell(pLayoutButtons, 1, 0);
    _Mods_Update(pApp);
    layout_halign(pLayoutButtons, 0, 0, ekLEFT);
    layout_halign(pLayoutButtons, 1, 0, ekRIGHT);

    /* Layout: Main */
    layout_margin(pLayoutMain, LAYOUT_DEFAULT_MARGIN);
    layout_layout(pLayoutMain, pLayoutCore,0, 0);
    layout_layout(pLayoutMain, pLayoutButtons, 0, 1);

    /* Panel: Main */
    panel_size(pPanelMain,
        s2df(
            PANEL_DEFAULT_W + (LAYOUT_DEFAULT_MARGIN * 2.f), 
            PANEL_DEFAULT_H + (PANEL_DEFAULT_H / 8.f)));
    panel_layout(pPanelMain, pLayoutMain);

    unref(pApp);

    return pPanelMain;
}

static void
_Callback_OnButtonModalToolsLuaCall(GUIToolElement *pElem, Event *e)
{
    AppGUI *pApp = (AppGUI*)pElem->pAppCore->pOwner;
    if (pApp->pOperation != NULL)
    {
        return;
    }
    AmberLauncher_ExecuteSVarLuaFunction(
        pElem->pAppCore,
        &pElem->tLuaRef
    );
    unref(e);
}

static Panel*
_Panel_GetModalToolsSubpanel(AppGUI *pApp)
{
    Panel       *pPanelMain  = panel_scroll(FALSE,TRUE);
    Layout      *pLayoutMain = layout_create(1,MAX_TOOL_ELEMS);
    Font        *pFontBold   = font_system(18, ekFBOLD);

    unsigned int i = 0;

    GUIToolElement *pElem;
    cassert_no_null(pApp->pElementSets->pToolElementArray);

    for(i = 0; i < MAX_TOOL_ELEMS; i ++)
    {
        Image       *pImageIco;
        Image       *pImageIcoDark;
        ImageView   *pImageViewIco;
        Button      *pButtonLaunch;
        Label       *pLabelTitle;
        Label       *pLabelDescription;
        Layout      *pLayoutImage;
        Layout      *pLayoutCell;
        Layout      *pLayoutLabels;
        ferror_t    eError;

        pElem = &pApp->pElementSets->pToolElementArray[i];
        assert(IS_VALID(pElem));

        if (pElem->dID <= 0)
        {
            /* Empty ID */
            break;
        }
        pElem->pAppCore     = pApp->pAppCore;

        pImageViewIco       = imageview_create();
        pButtonLaunch       = button_flat();
        pLabelTitle         = label_create();
        pLabelDescription   = label_create();
        pLayoutImage        = layout_create(1,1);
        pLayoutCell         = layout_create(3, 1);
        pLayoutLabels       = layout_create(1, 2);

        /* Image */
        pImageIco = image_from_file(tc(pElem->sIcon), &eError);
        assert(eError == ekFOK);
        pImageIcoDark = image_from_file(tc(pElem->sIconDark), &eError);

        /* Setup widgets */
        imageview_image(pImageViewIco, gui_dark_mode() ?
            (eError == ekFOK ? pImageIcoDark : pImageIco) : pImageIco);
        imageview_size(pImageViewIco, s2df(48.f, 48.f));

        button_image(pButtonLaunch, gui_dark_mode() ? 
        (const Image*)ICO_RUN_DARK_PNG : (const Image*)ICO_RUN_PNG);
        button_OnClick(
            pButtonLaunch,
            listener(
                pElem,
                _Callback_OnButtonModalToolsLuaCall,
                GUIToolElement
            )
        );

        label_text(pLabelTitle, tc(pElem->sTitle));
        label_font(pLabelTitle, pFontBold);

        label_text(pLabelDescription, tc(pElem->sDescription));
        label_multiline(pLabelDescription, TRUE);

        /* Layout: Image */
        layout_margin4(pLayoutImage, 0, 8, 0, 0);
        layout_valign(pLayoutImage, 0, 0, ekTOP);
        layout_imageview(pLayoutImage, pImageViewIco, 0, 0);

        /* Layout: Label */
        layout_valign(pLayoutLabels, 0, 0, ekTOP);
        layout_valign(pLayoutLabels, 0, 1, ekTOP);
        layout_hsize(pLayoutLabels, 0, TITLE_PNG_W);
        layout_label(pLayoutLabels, pLabelTitle, 0,0);
        layout_label(pLayoutLabels, pLabelDescription, 0,1);

        /* Layout: Cell */
        layout_valign(pLayoutCell, 0, 0, ekJUSTIFY);
        layout_margin(pLayoutCell, 8);
        layout_skcolor(pLayoutCell, gui_line_color());
        layout_layout(pLayoutCell, pLayoutImage, 0, 0);
        layout_layout(pLayoutCell, pLayoutLabels, 1, 0);
        layout_button(pLayoutCell, pButtonLaunch, 2, 0);

        /* Layout: Main */
        layout_layout(pLayoutMain, pLayoutCell, 0, i);

        if (IS_VALID(pImageIco))
        {
            image_destroy(&pImageIco);
        }
        if (IS_VALID(pImageIcoDark))
        {
            image_destroy(&pImageIcoDark);
        }
    }

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    unref(pApp);
    font_destroy(&pFontBold);

    return pPanelMain;
}

Panel*
Panel_GetModalTools(AppGUI *pApp)
{
    Panel       *pPanelMain         = panel_create();
    Panel       *pPanelSubpanel     = _Panel_GetModalToolsSubpanel(pApp);
    Layout      *pLayoutMain        = layout_create(1,2);
    Layout      *pLayoutButtons     = layout_create(4,1);
    Button      *pButtonCancel      = button_push();

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_OnClick(pButtonCancel, listener(pApp, Callback_OnButtonModalTools, AppGUI));
    button_width(pButtonCancel, 128.f);

    /* Layout: Buttons */
    layout_margin4(pLayoutButtons, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    layout_halign(pLayoutButtons, 0, 0, ekLEFT);
    /* layout_halign(pLayoutButtons, 3, 0, ekRIGHT); */
    layout_button(pLayoutButtons, pButtonCancel, 0, 0);

    /* Layout: Main */
    layout_panel(pLayoutMain, pPanelSubpanel, 0,0);
    layout_layout(pLayoutMain, pLayoutButtons, 0, 1);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    return pPanelMain;
}

static Layout *
_FileProgress(Progress *bar, Label **path, Label **bytes)
{
    Layout *layout  = layout_create(1, 2);
    Layout *row     = layout_create(2, 1);
    *path           = label_create();
    *bytes          = label_create();

    label_width(*path, 1.f);
    label_trim(*path, ekELLIPBEGIN);
    label_size_text(*bytes, "88:88  (8888.8 / 8888.8 MB)");
    label_align(*bytes, ekRIGHT);
    layout_label(row, *path, 0, 0);
    layout_label(row, *bytes, 1, 0);
    layout_halign(row, 0, 0, ekJUSTIFY);
    layout_halign(row, 1, 0, ekJUSTIFY);
    layout_hexpand(row, 0);
    layout_hmargin(row, 0, 8.f);
    layout_layout(layout, row, 0, 0);
    layout_progress(layout, bar, 0, 1);
    layout_vmargin(layout, 0, 4.f);

    return layout;
}


static Panel*
_Panel_GetModalUpdaterSubpanel(AppGUI *pApp)
{
    Panel    *pPanelMain           = panel_create();
    Layout   *pLayoutMain          = layout_create(1,3);
    Layout   *pLayoutText          = layout_create(1,3);
    Layout   *pLayoutTextView      = layout_create(1,1);
    Layout   *pLayoutProgressbar   = layout_create(1,1);
    Label    *pLabelTitle          = label_create();
    Label    *pLabelInfo           = label_create();
    TextView *pTextView            = textview_create();
    Progress *pProgressbar         = progress_create();
    Font     *pFontLog             = font_monospace(font_regular_size(), ekFNORMAL);

    pApp->pWidgets->pProgressbar   = pProgressbar;

    /* Labels */
    label_text(pLabelTitle, TXT_LABEL_UPDATER_TITLE);
    label_text(pLabelInfo, TXT_UPDATERINFO);

    /* Text View: Log */
    pApp->pWidgets->pTextView = pTextView;
    textview_family(pTextView, font_family(pFontLog));
    textview_size(pTextView, s2df(480, 128));

    /* Progress: Download */
    progress_value(pProgressbar, 0.0f);

    /* Layout: Text */
    layout_margin(pLayoutText, LAYOUT_DEFAULT_MARGIN);
    layout_label(pLayoutText,pLabelTitle, 0, 0);
    layout_label(pLayoutText,pLabelInfo, 0, 2);

    /* Layout: Text View */
    layout_margin(pLayoutTextView, LAYOUT_DEFAULT_MARGIN);
    layout_textview(pLayoutTextView, pTextView, 0, 0);

    /* Layout: Progressbar */
    layout_margin(pLayoutProgressbar, LAYOUT_DEFAULT_MARGIN);
    layout_layout(pLayoutProgressbar, _FileProgress(pProgressbar, &pApp->pWidgets->pFilePath,
        &pApp->pWidgets->pFileBytes), 0, 0);

    /* Layout: Main */
    layout_layout(pLayoutMain, pLayoutText, 0, 0);
    layout_layout(pLayoutMain, pLayoutTextView, 0, 1);
    layout_layout(pLayoutMain, pLayoutProgressbar, 0, 2);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutMain);

    font_destroy(&pFontLog);
    unref(pApp);

    return pPanelMain;
}

Panel*
Panel_GetModalUpdater(AppGUI* pApp)
{
    Panel       *pPanelMain         = panel_create();
    Panel       *pPanelExt          = _Panel_GetModalUpdaterSubpanel(pApp);
    Layout      *pLayoutMain        = layout_create(1,3);
    Layout      *pLayoutExt         = layout_create(1,1);
    Layout      *pLayoutHeader      = layout_create(1,1);
    Layout      *pLayoutButtons     = layout_create(4,1);
    Button      *pButtonCancel      = button_push();
    Button      *pButtonCheck       = button_push();
    Button      *pButtonUpdate      = button_push();
    ImageView   *pImageViewHeader   = imageview_create();

    /* Image View: Header Image */
    imageview_scale(pImageViewHeader, ekGUI_SCALE_ADJUST);
    imageview_size(pImageViewHeader, s2df(480,240));
    imageview_image(pImageViewHeader, (const Image*)UPDATE_HEADER_JPG);

    /* Button: Cancel */
    button_text(pButtonCancel, TXT_BTN_CANCEL);
    button_tag(pButtonCancel, MODAL_CANCEL);
    button_OnClick(pButtonCancel, listener(pApp, Callback_OnButtonModalUpdater, AppGUI));
    button_width(pButtonCancel, 128.f);

    button_text(pButtonCheck, TXT_BTN_UPDATE_CHECK);
    button_tag(pButtonCheck, MODAL_UPDATE_CHECK);
    button_OnClick(pButtonCheck, listener(pApp, Callback_OnButtonModalUpdater, AppGUI));
    button_width(pButtonCheck, 128.f);

    /* Button: Update App */
    button_text(pButtonUpdate, TXT_BTN_UPDATE_APP);
    button_tag(pButtonUpdate, MODAL_UPDATE_APP);
    button_OnClick(pButtonUpdate, listener(pApp, Callback_OnButtonModalUpdater, AppGUI));
    button_width(pButtonUpdate, 128.f);

    /* Layout: External */
    layout_panel(pLayoutExt, pPanelExt, 0, 0);

    /* Layout: Header */
    layout_margin4(pLayoutHeader, LAYOUT_DEFAULT_MARGIN, 0.f, 0.f, 0.f);
    layout_imageview(pLayoutHeader, pImageViewHeader, 0, 0);

    /* Layout: Buttons */
    layout_margin4(pLayoutButtons, _fDefMarg * 2.f, _fDefMarg, _fDefMarg, _fDefMarg);
    layout_halign(pLayoutButtons, 0, 0, ekLEFT);
    layout_halign(pLayoutButtons, 2, 0, ekRIGHT);
    layout_halign(pLayoutButtons, 3, 0, ekRIGHT);
    layout_hexpand(pLayoutButtons, 1);
    layout_button(pLayoutButtons, pButtonCancel, 0, 0);
    layout_button(pLayoutButtons, pButtonCheck, 2, 0);
    layout_button(pLayoutButtons, pButtonUpdate, 3, 0);
    pApp->pWidgets->pUpdateCell       = layout_cell(pLayoutButtons, 3, 0);
    pApp->pWidgets->pUpdateCheckCell  = layout_cell(pLayoutButtons, 2, 0);
    pApp->pWidgets->pUpdateCancelCell = layout_cell(pLayoutButtons, 0, 0);

    /* Layout: Main */
    layout_layout(pLayoutMain, pLayoutHeader, 0, 0);
    layout_layout(pLayoutMain, pLayoutExt, 0, 1);
    layout_layout(pLayoutMain, pLayoutButtons, 0, 2);

    panel_layout(pPanelMain, pLayoutMain);

    unref(pApp);

    return pPanelMain;
}

void
AutoUpdate_Init(void)
{
    dbind(InetUpdaterFile, String*, path);
    dbind(InetUpdaterFile, String*, platform);
    dbind(InetUpdaterFile, String*, sha256);
    dbind(InetUpdaterFile, uint32_t, size);

    dbind(InetUpdaterLauncherData, int32_t, version);
    dbind(InetUpdaterLauncherData, int32_t, build);
    dbind_default(InetUpdaterLauncherData, int32_t, version, -1);

    dbind(InetUpdaterJSONData, String*, schema);
    dbind(InetUpdaterJSONData, String*, generated);
    dbind(InetUpdaterJSONData, InetUpdaterLauncherData*, launcher);
    dbind(InetUpdaterJSONData, ArrSt(InetUpdaterFile)*, files);
}

static const char *
_AutoUpdate_NetworkError(ierror_t eError)
{
    switch (eError)
    {
        case ekINONET:
            return "No network connection";
        case ekINOHOST:
            return "Host unavailable";
        case ekITIMEOUT:
            return "Request timed out";
        case ekISTREAM:
            return "Stream error";
        case ekISERVER:
            return "Request failed";
        case ekINOIMPL:
            return "Not implemented";
        case ekIOK:
            return "None";
        case ekIUNDEF:
        default:
            return "Unknown error";
    }
}

static void
_AutoUpdate_InitLimiter(AppGUI *pApp)
{
    const SVar tDelay = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "UPDATER_REQUEST_DELAY_MS");
    const SVar tCooldown = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "UPDATER_COOLDOWN_SECONDS");
    const SVar tTimeout = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "UPDATER_CONFIG_TIMEOUT_MS");
    const SVar tPath = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "LAUNCHER_PATH");
    Stream *pFile;
    double fDelay = SVAR_IS_DOUBLE(tDelay) ? SVAR_GET_DOUBLE(tDelay) : 0;
    double fCooldown = SVAR_IS_DOUBLE(tCooldown) ? SVAR_GET_DOUBLE(tCooldown) : 0;
    double fTimeout = SVAR_IS_DOUBLE(tTimeout) ? SVAR_GET_DOUBLE(tTimeout) : 0;

    _tUpdater.pMutex = bmutex_create();
    _tUpdater.bConfigured = fDelay >= 1 && fDelay <= 60000 && fDelay == (uint32_t)fDelay &&
        fCooldown >= 1 && fCooldown <= 86400 && fCooldown == (uint32_t)fCooldown &&
        fTimeout >= 1 && fTimeout <= 60000 && fTimeout == (uint32_t)fTimeout && SVAR_IS_CONSTCHAR(tPath);
    if (!_tUpdater.bConfigured)
    {
        _al_printf(pApp, "[Updater] Invalid updater timing in _const.lua. Updating disabled.\n");
        return;
    }
    _tUpdater.dDelayMS = (uint32_t)fDelay;
    _tUpdater.dCooldownSeconds = (uint32_t)fCooldown;
    _tUpdater.dConfigTimeoutMS = (uint32_t)fTimeout;
    _tUpdater.sCooldownPath = str_cpath("%s/.updater-cooldown", SVAR_GET_CONSTCHAR(tPath));
    pFile = stm_from_file(tc(_tUpdater.sCooldownPath), NULL);
    if (pFile != NULL)
    {
        uint64_t dUntil = stm_read_u64(pFile);
        if (stm_state(pFile) == ekSTOK)
        {
            _tUpdater.dCooldownUntil = dUntil;
        }
        stm_close(&pFile);
    }
}

static uint64_t
_AutoUpdate_RetryAfter(const char *sValue)
{
    static const unsigned int dMonthStart[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
    unsigned int dDay, dYear, dHour, dMinute, dSecond, dMonth;
    unsigned int dLeap, dLastYear;
    char sMonth[4], sZone[4];
    const char *sMonths = "JanFebMarAprMayJunJulAugSepOctNovDec";
    uint64_t dNow = btime_now() / 1000000;
    uint64_t dDays;

    if (sValue == NULL || *sValue == '\0')
    {
        return 0;
    }
    if (strspn(sValue, "0123456789") == strlen(sValue))
    {
        uint64_t dSeconds = 0;
        while (*sValue != '\0')
        {
            unsigned int dDigit = (unsigned int)(*sValue++ - '0');
            if (dSeconds > (UINT64_MAX - dDigit) / 10)
            {
                return UINT64_MAX;
            }
            dSeconds = dSeconds * 10 + dDigit;
        }
        return dSeconds > UINT64_MAX - dNow ? UINT64_MAX : dNow + dSeconds;
    }
    if (sscanf(sValue, "%*[^,], %u %3s %u %u:%u:%u %3s", &dDay, sMonth, &dYear,
        &dHour, &dMinute, &dSecond, sZone) != 7 || strcmp(sZone, "GMT") != 0)
    {
        if (sscanf(sValue, "%*[^,], %u-%3s-%u %u:%u:%u GMT", &dDay, sMonth, &dYear,
            &dHour, &dMinute, &dSecond) == 6)
        {
            dYear += dYear < 70 ? 2000 : 1900;
        }
        else if (sscanf(sValue, "%*s %3s %u %u:%u:%u %u", sMonth, &dDay,
            &dHour, &dMinute, &dSecond, &dYear) != 6)
        {
            return 0;
        }
    }
    for (dMonth = 0; dMonth < 12 && strncmp(sMonths + dMonth * 3, sMonth, 3) != 0; ++dMonth)
    {
    }
    if (dMonth == 12 || dYear < 1970 || dYear > 9999 || dDay < 1 || dDay > 31 ||
        dHour > 23 || dMinute > 59 || dSecond > 59)
    {
        return 0;
    }
    dLeap = dYear % 4 == 0 && (dYear % 100 != 0 || dYear % 400 == 0);
    if (dDay > dMonthStart[dMonth + 1] - dMonthStart[dMonth] + (dMonth == 1 ? dLeap : 0))
    {
        return 0;
    }
    /* Count leap days in completed years since the Unix epoch. */
    dLastYear = dYear - 1;
    dDays = (dYear - 1970) * 365 + (dLastYear / 4 - 1969 / 4)
        - (dLastYear / 100 - 1969 / 100) + (dLastYear / 400 - 1969 / 400);
    dDays += dMonthStart[dMonth] + (dMonth > 1 ? dLeap : 0) + dDay - 1;
    return dDays * 86400 + dHour * 3600 + dMinute * 60 + dSecond;
}

/* C89 printf has no length modifier for a 64-bit value on Win64. */
static const char *
_FormatUInt64(char buffer[21], uint64_t value)
{
    char *digit = buffer + 20;
    *digit = '\0';
    do
    {
        *--digit = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);
    return digit;
}

static void
_AutoUpdate_SetCooldown(InetUpdaterSession *pSession, uint32_t dStatus, const char *sRetryAfter)
{
    char sSeconds[21];
    uint64_t dUntil = _AutoUpdate_RetryAfter(sRetryAfter);
    uint64_t dNow = btime_now() / 1000000;
    uint64_t dMinimum = dNow + _tUpdater.dCooldownSeconds;
    Stream *pFile;
    bool_t bSaved = FALSE;

    _tUpdater.dCooldownUntil = dUntil > dMinimum ? dUntil : dMinimum;
    pSession->bStopped = TRUE;
    if (hfile_exists(tc(_tUpdater.sCooldownPath), 0))
    {
        bfile_delete(tc(_tUpdater.sCooldownPath), NULL);
    }
    pFile = stm_to_file(tc(_tUpdater.sCooldownPath), NULL);
    if (pFile != NULL)
    {
        stm_write_u64(pFile, _tUpdater.dCooldownUntil);
        bSaved = stm_state(pFile) == ekSTOK;
        stm_close(&pFile);
    }
    _Transfer_Log(pSession->pApp, pSession->pOutput, "[Updater] Requests stopped (HTTP %u). Cooldown: %s seconds.\n",
        dStatus, _FormatUInt64(sSeconds, _tUpdater.dCooldownUntil - dNow));
    if (!bSaved)
    {
        _Transfer_Log(pSession->pApp, pSession->pOutput, "[Updater] Couldn't save cooldown: %s\n", tc(_tUpdater.sCooldownPath));
    }
}

static Stream *
_AutoUpdate_Get(InetUpdaterSession *pSession, const char *sURL,
    uint32_t *pStatus, ierror_t *pError)
{
    Url        *pURL     = url_parse(sURL);
    const char *sScheme  = url_scheme(pURL);
    const char *sHost    = url_host(pURL);
    bool_t      bSecure  = str_equ_nocase(sScheme, "https");
    uint16_t    dPort    = url_port(pURL);
    String     *sOrigin;
    String     *sResource;
    Stream     *pStream  = NULL;

    *pStatus = 0;
    *pError  = ekIOK;
    if (pSession->bStopped || _Operation_Cancelled(pSession->pCancelOperation))
    {
        *pError = ekISERVER;
        url_destroy(&pURL);
        return NULL;
    }
    bmutex_lock(_tUpdater.pMutex);
    if (_Operation_Cancelled(pSession->pCancelOperation))
    {
        *pError = ekIUNDEF;
        bmutex_unlock(_tUpdater.pMutex);
        url_destroy(&pURL);
        return NULL;
    }
    if (pSession->dDeadline != 0 && btime_now() >= pSession->dDeadline)
    {
        pSession->bStopped = TRUE;
        *pError = ekITIMEOUT;
        bmutex_unlock(_tUpdater.pMutex);
        url_destroy(&pURL);
        return NULL;
    }
    if (!_tUpdater.bConfigured || _tUpdater.dCooldownUntil > btime_now() / 1000000)
    {
        pSession->bStopped = TRUE;
        *pError = ekISERVER;
        if (_tUpdater.bConfigured)
        {
            char sSeconds[21];
            _Transfer_Log(pSession->pApp, pSession->pOutput, "[Updater] Cooldown active: %s seconds remaining. No request sent.\n",
                _FormatUInt64(sSeconds, _tUpdater.dCooldownUntil - btime_now() / 1000000));
        }
        else
        {
            _Transfer_Log(pSession->pApp, pSession->pOutput, "[Updater] Request blocked: invalid settings in _const.lua.\n");
        }
        bmutex_unlock(_tUpdater.pMutex);
        url_destroy(&pURL);
        return NULL;
    }
    if (str_empty_c(sHost) || (!bSecure && !str_equ_nocase(sScheme, "http")))
    {
        *pError = ekINOHOST;
        bmutex_unlock(_tUpdater.pMutex);
        url_destroy(&pURL);
        return NULL;
    }
    if (dPort == UINT16_MAX)
    {
        dPort = bSecure ? 443 : 80;
    }
    sOrigin = str_printf("%s://%s:%u", sScheme, sHost, (unsigned int)dPort);
    if (pSession->pHttp == NULL || !str_equ_nocase(tc(pSession->sOrigin), tc(sOrigin)))
    {
        if (pSession->pHttp != NULL)
        {
            http_destroy(&pSession->pHttp);
        }
        str_upd(&pSession->sOrigin, tc(sOrigin));
        pSession->pHttp = bSecure ? http_secure(sHost, dPort) : http_create(sHost, dPort);
        http_cookies_policy(pSession->pHttp, ekCOOKIES_OFF);
        http_add_header(pSession->pHttp, "Cache-Control", "no-cache");
    }
    sResource = url_resource(pURL);
    if (http_get(pSession->pHttp, tc(sResource), NULL, 0, pError))
    {
        *pStatus = http_response_status(pSession->pHttp);
        pStream  = stm_memory(2048);
        if (!http_response_body(pSession->pHttp, pStream, pError))
        {
            stm_close(&pStream);
        }
    }
    if (*pStatus == 403 || *pStatus == 429 || *pStatus >= 500 || *pError != ekIOK)
    {
        _AutoUpdate_SetCooldown(pSession, *pStatus,
            *pStatus != 0 ? http_response_header(pSession->pHttp, "Retry-After") : NULL);
    }
    if (pSession->dDeadline != 0 && btime_now() >= pSession->dDeadline)
    {
        pSession->bStopped = TRUE;
        *pError = ekITIMEOUT;
        if (pStream != NULL)
        {
            stm_close(&pStream);
        }
    }
    /* Keep the shared gate closed through the pause after the response. */
    AmberLauncher_Sleep(_tUpdater.dDelayMS);
    bmutex_unlock(_tUpdater.pMutex);
    str_destroy(&sResource);
    str_destroy(&sOrigin);
    url_destroy(&pURL);
    return pStream;
}

static InetUpdaterJSONData *
_AutoUpdate_LoadManifest(AppGUI *pApp, InetUpdaterSession *pSession, const char *sURL)
{
    uint32_t            dResult    = 0;
    ierror_t            eInetError = ekIOK;
    Stream              *pStream   = NULL;
    InetUpdaterJSONData *pJson     = NULL;

    if (sURL == NULL || sURL[0] == '\0')
    {
        _Transfer_Log(pApp, pSession->pOutput, "[Updater] No manifest URL is configured.\n");
        return NULL;
    }

    _Transfer_Log(pApp, pSession->pOutput, "[Updater] Fetching manifest:\n\t%s\n", sURL);
    pStream = _AutoUpdate_Get(pSession, sURL, &dResult, &eInetError);
    if (pStream == NULL || eInetError != ekIOK || dResult < 200 || dResult >= 300)
    {
        _Transfer_Log(pApp, pSession->pOutput,
            "[Updater] Couldn't fetch manifest: %s\n"
            "\tHTTP status: %u\n\tNetwork error: %s\n",
            sURL, dResult, _AutoUpdate_NetworkError(eInetError));
        if (pStream != NULL)
        {
            stm_close(&pStream);
        }
        return NULL;
    }

    pJson = json_read(pStream, NULL, InetUpdaterJSONData);
    stm_close(&pStream);

    if (pJson == NULL || pJson->files == NULL || (pSession->pOutput == NULL &&
        (pJson->launcher == NULL || pJson->launcher->version < 0 || pJson->launcher->build < 0)))
    {
        _Transfer_Log(pApp, pSession->pOutput, "[Updater] Invalid manifest: %s\n", sURL);
        if (pJson != NULL)
        {
            json_destroy(&pJson, InetUpdaterJSONData);
        }
        return NULL;
    }

    arrst_foreach(elem, pJson->files, InetUpdaterFile)
        elem->action = UPDATE_UNCHECKED;
        if (elem->path == NULL || !UpdateFiles_ValidPath(tc(elem->path)) ||
            elem->sha256 == NULL || str_len(elem->sha256) != 64 ||
            strspn(tc(elem->sha256), "0123456789abcdefABCDEF") != 64)
        {
            _Transfer_Log(pApp, pSession->pOutput, "[Updater] Invalid file entry in manifest: %s\n", sURL);
            json_destroy(&pJson, InetUpdaterJSONData);
            return NULL;
        }
    arrst_end()

    return pJson;
}

static void
_AutoUpdate_RemoveFile(InetUpdaterFile *pFile)
{
    dbind_remove(pFile, InetUpdaterFile);
}

/* Select once, before both the update check and the download pass. Never
 * interpret an untagged launcher from a legacy manifest as a shared file. */
static bool_t
_AutoUpdate_SelectPlatform(InetUpdaterJSONData *pJson)
{
    uint32_t i = arrst_size(pJson->files, InetUpdaterFile);
    bool_t bHasBinaries = FALSE, bSelected = FALSE;

    while (i > 0)
    {
        InetUpdaterFile *pFile = arrst_get(pJson->files, --i, InetUpdaterFile);
        const char *sPath = tc(pFile->path);
        bool_t bBinary = str_equ_nocase(sPath, "AmberLauncher") ||
            str_equ_nocase(sPath, "AmberLauncher.exe") ||
            str_equ_nocase(sPath, "AmberLauncher_arm64") ||
            str_equ_nocase(sPath, "AmberLauncher_arm64.exe");
        bool_t bTagged = pFile->platform != NULL && str_len(pFile->platform) != 0;

        if (bBinary)
            bHasBinaries = TRUE;
        if (bTagged && !str_equ(pFile->platform, AL_PLATFORM))
        {
            arrst_delete(pJson->files, i, _AutoUpdate_RemoveFile, InetUpdaterFile);
        }
        else if (bBinary)
        {
            if (!bTagged || bSelected || strcmp(sPath, AL_EXECUTABLE) != 0)
                return FALSE;
            bSelected = TRUE;
        }
    }
    return !bHasBinaries || bSelected;
}

static InetUpdaterJSONData *
_AutoUpdate_LoadLauncher(AppGUI *pApp, InetUpdaterSession *pSession, const char *sURL)
{
    InetUpdaterJSONData *pJson = _AutoUpdate_LoadManifest(pApp, pSession, sURL);
    if (pJson != NULL && !_AutoUpdate_SelectPlatform(pJson))
    {
        _al_printf(pApp, "[Updater] Missing or invalid launcher for " AL_PLATFORM ".\n");
        json_destroy(&pJson, InetUpdaterJSONData);
        return NULL;
    }
    return pJson;
}

static void
_AutoUpdate_CheckVersions(
    int32_t dLauncherVersion,
    int32_t dModVersion,
    int32_t dModBuild,
    const InetUpdaterJSONData *pLauncher,
    const InetUpdaterJSONData *pMod,
    bool_t *bLauncherUpdate,
    bool_t *bModUpdate)
{
    const int32_t dLauncherBuild = str_to_i32(BUILD_NUMBER, 10, NULL);

    *bLauncherUpdate = dLauncherVersion < pLauncher->launcher->version ||
        (dLauncherVersion == pLauncher->launcher->version && dLauncherBuild < pLauncher->launcher->build);
    *bModUpdate      = pMod != NULL && (dModVersion < pMod->launcher->version ||
        (dModVersion == pMod->launcher->version && dModBuild < pMod->launcher->build));
}

static void
_AutoUpdate_LogModVersion(AppGUI *pApp, const char *sLabel, int32_t dVersion)
{
    const uint32_t dPacked = (uint32_t)dVersion;

    _al_printf(pApp, "[Updater] • %-18sv%u.%u.%u (%d)\n", sLabel,
        dPacked >> 24, (dPacked >> 12) & 0xFFFu, dPacked & 0xFFFu, dVersion);
}

/* Publish the exact verified file list together with the cache payload. Old
 * files may remain on disk for reuse, but only listed paths get installed. */
static String *
_Locale_Index(InetUpdaterJSONData *pManifest)
{
    String *sIndex = str_c("");
    arrst_foreach(file, pManifest->files, InetUpdaterFile)
        str_cat(&sIndex, tc(file->sha256));
        str_cat(&sIndex, "\t");
        str_cat(&sIndex, tc(file->path));
        str_cat(&sIndex, "\n");
    arrst_end()
    return sIndex;
}

static bool_t
_StageMarker(InetUpdaterSession *pSession, const char *sDestination, const String *sStamp)
{
    String *sParent = str_cpath(UPDATE_STAGE "/%s", sDestination);
    String *sStaged = str_cpath("%s/.downloaded", tc(sParent));
    uint64_t dSize;
    bool_t bSuccess = UpdateFiles_EnsureDirectory(tc(sParent)) && hfile_from_string(tc(sStaged), sStamp, NULL) &&
        bfile_lstat(tc(sStaged), NULL, &dSize, NULL, NULL) && dSize == str_len(sStamp);
    if (bSuccess)
    {
        String *sMarker = str_cpath("%s/.downloaded", sDestination);
        arrpt_append(pSession->pUpdatePaths, sMarker, String);
    }
    str_destroy(&sStaged);
    str_destroy(&sParent);
    return bSuccess;
}

static bool_t
_Locale_Current(const LocaleUpdate *pLocale)
{
    String *sMarker = str_cpath("%s/.downloaded", tc(pLocale->sDestination));
    String *sSaved = hfile_exists(tc(sMarker), NULL) ? hfile_string(tc(sMarker), NULL) : NULL;
    bool_t bCurrent = sSaved != NULL && str_equ(sSaved, tc(pLocale->sIndex));
    str_destroy(&sMarker);
    str_destopt(&sSaved);
    if (bCurrent)
    {
        arrst_foreach(file, pLocale->pManifest->files, InetUpdaterFile)
            String *sPath   = str_cpath("%s/%s", tc(pLocale->sDestination), tc(file->path));
            bCurrent        = _AutoUpdate_FileMatches(tc(sPath), file, NULL, NULL);
            str_destroy(&sPath);
            if (!bCurrent)
                break;
        arrst_end()
    }
    return bCurrent;
}

static void
_Locale_Destroy(LocaleUpdate *pLocale)
{
    json_destroy(&pLocale->pManifest, InetUpdaterJSONData);
    str_destroy(&pLocale->sIndex);
    str_destroy(&pLocale->sDestination);
    str_destroy(&pLocale->sURL);
    heap_delete(&pLocale, LocaleUpdate);
}

static void
_Locale_Check(AppGUI *pApp, InetUpdaterSession *pSession, const GUIUpdateCheck *pCheck)
{
    uint32_t i;
    LocaleUpdate **pNext = &pSession->pLocales;
    for (i = 0; i < arrpt_size(pCheck->pPackages, String) && !pSession->bStopped; ++i)
    {
        const char *sPackage = tc(arrpt_get(pCheck->pPackages, i, String));
        String *sPath, *sURL;
        InetUpdaterJSONData *pManifest;
        LocaleUpdate *pLocale;
        if (!UpdateFiles_ValidPath(sPackage))
            continue;
        sPath = str_printf("Localisation/%s/manifest.json", sPackage);
        sURL = _AutoUpdate_FileURL(tc(pCheck->sLauncherURL), tc(sPath));
        str_destroy(&sPath);
        pManifest = _AutoUpdate_LoadManifest(pApp, pSession, tc(sURL));
        if (pManifest == NULL || arrst_size(pManifest->files, InetUpdaterFile) == 0)
        {
            if (pManifest != NULL)
                json_destroy(&pManifest, InetUpdaterJSONData);
            str_destroy(&sURL);
            _al_printf(pApp, "[Updater] Skipped unavailable localisation %s.\n", sPackage);
            continue;
        }
        pLocale = heap_new0(LocaleUpdate);
        pLocale->sURL = sURL;
        pLocale->sDestination = str_cpath("Data/Launcher/Localisation/%s", sPackage);
        pLocale->pManifest = pManifest;
        pLocale->sIndex = _Locale_Index(pManifest);
        if (_Locale_Current(pLocale))
            _Locale_Destroy(pLocale);
        else
        {
            *pNext = pLocale;
            pNext = &pLocale->pNext;
        }
    }
}

static void
_AutoUpdate_RecordFailure(void)
{
    /* Startup checks and manual downloads can overlap. */
    bmutex_lock(_tUpdater.pMutex);
    _tUpdater.bUpdateFailed = TRUE;
    bmutex_unlock(_tUpdater.pMutex);
}

static uint32_t
_AutoUpdate_CheckForUpdates(AppGUI *pApp, InetUpdaterSession *pSession, const GUIUpdateCheck *pCheck)
{
    uint32_t            dResult;
    bool_t              bUpdateRequired = FALSE;
    bool_t              bLauncherUpdate = FALSE;
    bool_t              bModUpdate      = FALSE;
    InetUpdaterJSONData *pJsonLauncher   = NULL;
    InetUpdaterJSONData *pJsonMod        = NULL;

    const int32_t dLauncherBuild   = str_to_i32(BUILD_NUMBER, 10, NULL);
    const int32_t dLauncherVersion = pCheck->dLauncherVersion;
    const int32_t dModVersion      = pCheck->dModVersion;

    pJsonLauncher = _AutoUpdate_LoadLauncher(pApp, pSession, tc(pCheck->sLauncherURL));
    if (pJsonLauncher == NULL)
    {
        return UPDATE_CHECK_FAILED;
    }

    pJsonMod = _AutoUpdate_LoadManifest(pApp, pSession, tc(pCheck->sModURL));
    if (pSession->bStopped)
    {
        json_destroy(&pJsonLauncher, InetUpdaterJSONData);
        return UPDATE_CHECK_FAILED;
    }
    if (pJsonMod == NULL)
    {
        _al_printf(pApp,
            "[Updater] Warning: mod manifest unavailable. Checking launcher updates only.\n");
    }

    _AutoUpdate_CheckVersions(dLauncherVersion, dModVersion, pCheck->dModBuild,
        pJsonLauncher, pJsonMod, &bLauncherUpdate, &bModUpdate);
    _Locale_Check(pApp, pSession, pCheck);
    bUpdateRequired = bLauncherUpdate || bModUpdate || pSession->pLocales != NULL;

    _al_printf(pApp, "[Updater] • %-18s%d\n", "App version:", dLauncherVersion);
    _al_printf(pApp, "[Updater] • %-18s%d\n", "Net version:", pJsonLauncher->launcher->version);
    _al_printf(pApp, "[Updater] • %-18s%d\n", "App build:", dLauncherBuild);
    _al_printf(pApp, "[Updater] • %-18s%d\n", "Net build:", pJsonLauncher->launcher->build);
    _AutoUpdate_LogModVersion(pApp, "Mod version:", dModVersion);
    if (pJsonMod != NULL)
    {
        _AutoUpdate_LogModVersion(pApp, "Mod Net version:", pJsonMod->launcher->version);
    }
    _al_printf(pApp, "[Updater] • %-18s%d\n", "Mod build:", pCheck->dModBuild);
    if (pJsonMod != NULL)
    {
        _al_printf(pApp, "[Updater] • %-18s%d\n", "Mod Net build:", pJsonMod->launcher->build);
    }
    _al_printf(pApp, "[Updater] Update required: %s\n", bUpdateRequired ? "true" : "false");
    if (bUpdateRequired)
    {
        const LocaleUpdate *pLocale;
        _al_printf(pApp, "[Updater] Update reasons:\n");
        if (bLauncherUpdate)
        {
            if (dLauncherVersion < pJsonLauncher->launcher->version)
                _al_printf(pApp, "[Updater] • Launcher version: %d -> %d\n", dLauncherVersion, pJsonLauncher->launcher->version);
            else
                _al_printf(pApp, "[Updater] • Launcher build: %d -> %d\n", dLauncherBuild, pJsonLauncher->launcher->build);
        }
        if (bModUpdate)
        {
            if (dModVersion < pJsonMod->launcher->version)
            {
                const uint32_t from = (uint32_t)dModVersion;
                const uint32_t to = (uint32_t)pJsonMod->launcher->version;
                _al_printf(pApp, "[Updater] • Mod version: v%u.%u.%u -> v%u.%u.%u\n",
                    from >> 24, (from >> 12) & 0xFFFu, from & 0xFFFu, to >> 24, (to >> 12) & 0xFFFu, to & 0xFFFu);
            }
            else
                _al_printf(pApp, "[Updater] • Mod build: %d -> %d\n", pCheck->dModBuild, pJsonMod->launcher->build);
        }
        for (pLocale = pSession->pLocales; pLocale != NULL; pLocale = pLocale->pNext)
            _al_printf(pApp, "[Updater] • Localisation: %s\n", tc(pLocale->sDestination));
    }

    dResult = (bUpdateRequired ? UPDATE_CHECK_AVAILABLE : 0) |
        (pJsonMod == NULL ? UPDATE_CHECK_PARTIAL : 0);
    /* Keep exactly the manifests that produced this decision until the
       offer is dismissed or the update finishes. */
    pSession->pLauncher = pJsonLauncher;
    pSession->pMod = pJsonMod;
    return dResult;
}

static String *
_AutoUpdate_FileURL(const char *sManifestURL, const char *sPath)
{
    const char          *sRootEnd = sManifestURL + strcspn(sManifestURL, "?#");
    const unsigned char *p        = (const unsigned char *)sPath;
    Stream              *pURL     = stm_memory(256);
    String              *sURL     = NULL;

    while (sRootEnd > sManifestURL && sRootEnd[-1] != '/')
    {
        --sRootEnd;
    }
    stm_write(pURL, (const byte_t *)sManifestURL, (uint32_t)(sRootEnd - sManifestURL));
    while (*p != '\0')
    {
        if (*p == '\\')
        {
            stm_write_u8(pURL, '/');
        }
        else if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9') || strchr("-._~/", *p) != NULL)
        {
            stm_write_u8(pURL, *p);
        }
        else
        {
            stm_printf(pURL, "%%%02X", (unsigned int)*p);
        }
        ++p;
    }
    sURL = stm_str(pURL);
    stm_close(&pURL);
    return sURL;
}

static void
_AutoUpdate_Progress(InetUpdaterSession *pSession, uint64_t dOffset)
{
    GUIOperation *pOperation = pSession->pCancelOperation;
    uint64_t      dProcessed = pSession->dVerifiedBytes + dOffset;
    real32_t      fProgress  = pSession->dTotalBytes != 0 ?
        (real32_t)((double)dProcessed / (double)pSession->dTotalBytes) : 1.f;

    if (pOperation != NULL)
    {
        bmutex_lock(pOperation->pMutex);
        pOperation->dTotalBytes      = pSession->dTotalBytes;
        pOperation->dProcessedBytes  = dProcessed;
        pOperation->fProgress        = fProgress;
        pOperation->bProgressChanged = TRUE;
        bmutex_unlock(pOperation->pMutex);
    }
    else
    {
        _Operation_Progress(pSession->pApp, fProgress);
    }
}

static void
_AutoUpdate_HashProgress(void *pContext, uint64 dBytes)
{
    FileVerification *pCheck = pContext;

    /* Only the caller can commit the final buffer after a matching digest. */
    if (dBytes < pCheck->dFileSize)
    {
        _AutoUpdate_Progress(pCheck->pSession, dBytes);
    }
}

static bool_t
_AutoUpdate_FileMatches(const char *sPath, const InetUpdaterFile *pFile,
    InetUpdaterSession *pSession, const char *sLocal)
{
    FileVerification tCheck;
    uint64_t         dSize;
    char            *sHash;
    bool_t           bMatches;

    if (!bfile_lstat(sPath, NULL, &dSize, NULL, NULL) || dSize != pFile->size)
    {
        return FALSE;
    }
    if (pSession != NULL)
    {
        _Transfer_Log(pSession->pApp, pSession->pOutput, "[Updater] Verifying %s (%.1f %s)...\n", sLocal,
            (double)dSize / (dSize < 1000000 ? 1000. : 1000000.), dSize < 1000000 ? "KB" : "MB");
        tCheck.pSession  = pSession;
        tCheck.dFileSize = dSize;
        sHash            = AmberLauncher_SHA256_HashFileProgress(sPath, _AutoUpdate_HashProgress, &tCheck);
    }
    else
    {
        sHash = AmberLauncher_SHA256_HashFile(sPath);
    }
    bMatches = sHash != NULL && str_equ_nocase(tc(pFile->sha256), sHash);
    free(sHash);
    if (!bMatches && pSession != NULL)
    {
        _AutoUpdate_Progress(pSession, 0);
    }
    return bMatches;
}

/* MusicConversion.lua records the source hash only after conversion. The
 * ledger is append-only, so the last valid entry for a track wins. */
static bool_t
_ConvertedTrackMatches(const char *sRoot, const InetUpdaterFile *pFile)
{
    const char *sPath = tc(pFile->path);
    const char *sNumber;
    size_t length;
    String *sDirectory, *sWav, *sLedger;
    uint64_t size;
    bool_t matches = FALSE;
    FILE *file;
    char line[256], track[64], hash[65];

    if (strncmp(sPath, "Music/", 6) != 0)
        return FALSE;
    sNumber = sPath + 6;
    length = strspn(sNumber, "0123456789");
    if (length == 0 || length >= sizeof(track) || strcmp(sNumber + length, ".mp3") != 0)
        return FALSE;
    sDirectory = *sRoot ? str_cpath("%s/Music", sRoot) : str_c("Music");
    sWav = str_cpath("%s/%.*s.wav", tc(sDirectory), (int)length, sNumber);
    sLedger = str_cpath("%s/tracks.sha256", tc(sDirectory));
    if (bfile_lstat(tc(sWav), NULL, &size, NULL, NULL) && size > 44)
    {
        file = fopen(tc(sLedger), "r");
        if (file != NULL)
        {
            while (fgets(line, sizeof(line), file) != NULL)
            {
                char extra;
                if (sscanf(line, "%63[0-9] %64[0-9a-fA-F] %c", track, hash, &extra) == 2 &&
                    strlen(hash) == 64 && strlen(track) == length && strncmp(track, sNumber, length) == 0)
                    matches = str_equ_nocase(hash, tc(pFile->sha256));
            }
            fclose(file);
        }
    }
    str_destroy(&sLedger);
    str_destroy(&sWav);
    str_destroy(&sDirectory);
    return matches;
}

/* Commit the build with the game files and bind it to the release script. */
static bool_t
_StageGameRevision(InetUpdaterSession *pSession, const char *sRoot, InetUpdaterJSONData *pManifest)
{
    bool_t success = TRUE;
    arrst_foreach(file, pManifest->files, InetUpdaterFile)
        if (str_equ_nocase(tc(file->path), "Scripts/manifest.lua"))
        {
            String *sDirectory = *sRoot ? str_cpath("%s/Data/Launcher/Updates", sRoot) :
                str_cpath("Data/Launcher/Updates");
            String *sStamp = str_printf("%d\n%d\n%s", pManifest->launcher->version,
                pManifest->launcher->build, tc(file->sha256));
            success = _StageMarker(pSession, tc(sDirectory), sStamp);
            str_destroy(&sStamp);
            str_destroy(&sDirectory);
            break;
        }
    arrst_end()
    return success;
}

static uint64_t
_AutoUpdate_ManifestSize(InetUpdaterJSONData *pManifest)
{
    uint64_t dTotal = 0;

    arrst_foreach(elem, pManifest->files, InetUpdaterFile)
        dTotal += elem->size;
    arrst_end()
    return dTotal;
}

static EUpdateAction
_AutoUpdate_SelectFile(InetUpdaterSession *pSession, const InetUpdaterFile *pFile,
    const char *sLocal, const char *sTemporary, const char *sDestination, bool_t bGameFiles, bool_t bForce)
{
    if (bForce)
        return UPDATE_FETCH;
    if (_AutoUpdate_FileMatches(sLocal, pFile, pSession, sLocal) ||
        (bGameFiles && _ConvertedTrackMatches(sDestination, pFile)))
        return UPDATE_CURRENT;
    if (_AutoUpdate_FileMatches(sTemporary, pFile, pSession, sLocal))
        return UPDATE_STAGED;
    return UPDATE_FETCH;
}

typedef struct
{
    uint64_t download;
    uint64_t required;
} UpdateSpace;

/* Staging and commit share the update lock. Keep the verification result
 * for the transfer pass so large unchanged files are only hashed once. */
static bool_t
_AutoUpdate_PlanFiles(InetUpdaterSession *pSession, InetUpdaterJSONData *pManifest,
    const char *sDestination, bool_t bGameFiles, bool_t bForce, UpdateSpace *pSpace)
{
    arrst_foreach(elem, pManifest->files, InetUpdaterFile)
        String *sLocal, *sTemporary;
        uint64_t dSize = 0;
        if (_Operation_Cancelled(pSession->pCancelOperation))
            return FALSE;
        sLocal = *sDestination ? str_cpath("%s/%s", sDestination, tc(elem->path)) : str_cpath("%s", tc(elem->path));
        sTemporary = str_cpath(UPDATE_STAGE "/%s", tc(sLocal));
        elem->action = _AutoUpdate_SelectFile(pSession, elem, tc(sLocal), tc(sTemporary),
            sDestination, bGameFiles, bForce);
        if (elem->action == UPDATE_CURRENT)
        {
            pSession->dVerifiedBytes += elem->size;
            _AutoUpdate_Progress(pSession, 0);
        }
        else
        {
            if (elem->action == UPDATE_FETCH)
            {
                /* An invalid partial file is deleted before writing its replacement. */
                if (!bfile_lstat(tc(sTemporary), NULL, &dSize, NULL, NULL))
                    dSize = 0;
                pSpace->download += elem->size;
                if (elem->size > dSize)
                    pSpace->required += elem->size - dSize;
            }
#ifdef _WIN32
            /* UpdateFiles_Prepare copies originals on Windows. POSIX uses hard links. */
            if (bfile_lstat(tc(sLocal), NULL, &dSize, NULL, NULL))
                pSpace->required += dSize;
#endif
            pSpace->required += 4096 + str_len(sLocal); /* allocation slack and journal entry */
        }
        str_destroy(&sTemporary);
        str_destroy(&sLocal);
    arrst_end()
    return !_Operation_Cancelled(pSession->pCancelOperation);
}

static String *
_UpdateSize(uint64_t bytes)
{
    if (bytes < 1000)
        return str_printf("%u B", (unsigned int)bytes);
    if (bytes >= 1000000000)
        return str_printf("%.2f GB", (double)bytes / 1000000000.);
    if (bytes >= 1000000)
        return str_printf("%.2f MB", (double)bytes / 1000000.);
    return str_printf("%.2f KB", (double)bytes / 1000.);
}

static bool_t
_AutoUpdate_CheckSpace(AppGUI *pApp, const UpdateSpace *pSpace)
{
    uint64 available;
    String *sDownload, *sRequired, *sAvailable;
    const char *sRoot = hfile_dir(UPDATE_STAGE) ? UPDATE_STAGE : (hfile_dir(".al-update") ? ".al-update" : ".");
    if (!AmberLauncher_AvailableSpace(sRoot, &available))
    {
        _al_printf(pApp, "[Updater] Could not check free disk space in %s.\n", sRoot);
        return FALSE;
    }
    sDownload = _UpdateSize(pSpace->download);
    sRequired = _UpdateSize(pSpace->required);
    sAvailable = _UpdateSize(available);
    _al_printf(pApp, "[Updater] Download: %s. Disk space required: %s. Available: %s.\n",
        tc(sDownload), tc(sRequired), tc(sAvailable));
    str_destroy(&sDownload);
    str_destroy(&sRequired);
    str_destroy(&sAvailable);
    if (available < pSpace->required)
    {
        uint64_t dMissing = pSpace->required - available;
        uint64_t dStep = dMissing >= 1000000000 ? 10000000 : (dMissing >= 1000000 ? 10000 : 10);
        String *sShortfall = _UpdateSize(((dMissing - 1) / dStep + 1) * dStep);
        _al_printf(pApp, "[Updater] Insufficient disk space. Free at least %s and retry.\n", tc(sShortfall));
        str_destroy(&sShortfall);
        return FALSE;
    }
    return TRUE;
}

static bool_t
_AutoUpdate_Update_DownloadFiles(
    AppGUI *pApp,
    InetUpdaterSession *pSession,
    InetUpdaterJSONData *pJson,
    const char *sManifestURL,
    const char *sDestination,
    bool_t bGameFiles,
    bool_t bForceDownload)
{
    GUIOperation *pOperation = pSession->pCancelOperation;

    arrst_foreach(elem, pJson->files, InetUpdaterFile)
        String *sLocal, *sTemporary, *sLink;
        String *sParent = NULL;
        const char *sFailure = NULL;
        bool_t bSuccess = !_Operation_Cancelled(pSession->pCancelOperation);

        if (elem->action == UPDATE_CURRENT)
            continue;
        sLocal = *sDestination ? str_cpath("%s/%s", sDestination, tc(elem->path)) : str_cpath("%s", tc(elem->path));
        sTemporary = pSession->pUpdatePaths != NULL ? str_cpath(UPDATE_STAGE "/%s", tc(sLocal)) :
            str_cpath("%s/.al-download/%s", sDestination, tc(elem->path));
        sLink = _AutoUpdate_FileURL(sManifestURL, tc(elem->path));

        if (bSuccess && pOperation != NULL)
        {
            bmutex_lock(pOperation->pMutex);
            str_upd(&pOperation->sPendingPath, tc(sLocal));
            pOperation->dTotalBytes      = pSession->dTotalBytes;
            pOperation->bProgressChanged = TRUE;
            bmutex_unlock(pOperation->pMutex);
        }

        /* Standalone content downloads select files here without an update plan. */
        if (bSuccess && elem->action == UPDATE_UNCHECKED)
            elem->action = _AutoUpdate_SelectFile(pSession, elem, tc(sLocal), tc(sTemporary),
                sDestination, bGameFiles, bForceDownload);
        if (bSuccess && elem->action != UPDATE_CURRENT)
        {
            if (elem->action == UPDATE_FETCH)
            {
                Stream *pBody, *pFile = NULL;
                uint32_t dStatus = 0;
                ierror_t eError = ekIOK;

                _Transfer_Log(pApp, pSession->pOutput, "[Updater] Downloading %s (%.1f %s)...\n", tc(sLocal),
                    (double)elem->size / (elem->size < 1000000 ? 1000. : 1000000.), elem->size < 1000000 ? "KB" : "MB");
                /* NAppGUI returns the complete body. Time the wait separately from hashing. */
                if (pOperation != NULL)
                {
                    bmutex_lock(pOperation->pMutex);
                    pOperation->dDownloadStart   = btime_now();
                    pOperation->bProgressChanged = TRUE;
                    bmutex_unlock(pOperation->pMutex);
                }
                pBody = _AutoUpdate_Get(pSession, tc(sLink), &dStatus, &eError);
                if (pOperation != NULL)
                {
                    bmutex_lock(pOperation->pMutex);
                    pOperation->dDownloadStart   = 0;
                    pOperation->bProgressChanged = TRUE;
                    bmutex_unlock(pOperation->pMutex);
                }
                bSuccess = pBody != NULL && eError == ekIOK && dStatus >= 200 && dStatus < 300;
                if (!bSuccess)
                {
                    if (!_Operation_Cancelled(pSession->pCancelOperation))
                    {
                        _Transfer_Log(pApp, pSession->pOutput,
                            "[Updater] Couldn't download %s (HTTP %u, network error: %s).\n",
                            tc(sLink), dStatus, _AutoUpdate_NetworkError(eError));
                    }
                }
                else if ((uint64_t)stm_buffer_size(pBody) != elem->size)
                {
                    char sSize[21];
                    sFailure = "Download size mismatch";
                    bSuccess = FALSE;
                    _Transfer_Log(pApp, pSession->pOutput,
                        "[Updater] Expected %s bytes, received %u bytes.\n",
                        _FormatUInt64(sSize, elem->size), (unsigned int)stm_buffer_size(pBody));
                }
                else
                {
                    sFailure = "Could not write temporary file for";
                    str_split_pathname(tc(sTemporary), &sParent, NULL);
                    bSuccess = UpdateFiles_EnsureDirectory(tc(sParent));
                    if (bSuccess && hfile_exists(tc(sTemporary), NULL))
                    {
                        bSuccess = bfile_delete(tc(sTemporary), NULL);
                    }
                    if (bSuccess)
                    {
                        pFile = stm_to_file(tc(sTemporary), NULL);
                    }
                    bSuccess = pFile != NULL;
                    if (pFile != NULL)
                    {
                        stm_write(pFile, stm_buffer(pBody), stm_buffer_size(pBody));
                        bSuccess = stm_state(pFile) == ekSTOK;
                        stm_close(&pFile);
                    }
                }
                if (pBody != NULL)
                {
                    stm_close(&pBody);
                }
                if (bSuccess)
                {
                    sFailure = "Could not verify downloaded file";
                    bSuccess = _AutoUpdate_FileMatches(tc(sTemporary), elem, pSession, tc(sLocal));
                }
            }
            bSuccess = bSuccess && !_Operation_Cancelled(pSession->pCancelOperation);
            if (bSuccess && pSession->pUpdatePaths != NULL)
            {
                arrpt_append(pSession->pUpdatePaths, str_copy(sLocal), String);
            }
            else if (bSuccess)
            {
                sFailure = "Could not install verified file";
                str_destopt(&sParent);
                str_split_pathname(tc(sLocal), &sParent, NULL);
                bSuccess = UpdateFiles_EnsureDirectory(tc(sParent));
                if (bSuccess && hfile_exists(tc(sLocal), NULL))
                {
                    bSuccess = bfile_delete(tc(sLocal), NULL);
                }
                if (bSuccess)
                {
                    bSuccess = bfile_rename(tc(sTemporary), tc(sLocal), NULL);
                }
            }
            if (!bSuccess && sFailure != NULL && !_Operation_Cancelled(pSession->pCancelOperation))
            {
                _Transfer_Log(pApp, pSession->pOutput, "[Updater] %s: %s.\n", sFailure, tc(elem->path));
            }
        }
        str_destroy(&sLocal);
        str_destroy(&sTemporary);
        str_destroy(&sLink);
        str_destopt(&sParent);
        if (!bSuccess)
        {
            return FALSE;
        }
        pSession->dVerifiedBytes += elem->size;
        _AutoUpdate_Progress(pSession, 0);
    arrst_end()
    return !_Operation_Cancelled(pSession->pCancelOperation);
}

static uint32_t
_Download_Main(GUIDownload *pDownload)
{
    AppGUI *pApp = pDownload->tOperation.pApp;
    InetUpdaterSession tSession = {0};
    InetUpdaterJSONData *pManifest;
    bool_t bSuccess;
    bool_t bLocked = FALSE;
    const char *sFailedPath = UPDATE_STAGE;

    if (pDownload->sRevision != NULL || pDownload->bLocalisation)
    {
        bLocked = UpdateFiles_ValidPath(pDownload->sDestination) && UpdateFiles_Lock();
        if (!bLocked || !UpdateFiles_Recover())
        {
            if (bLocked)
            {
                UpdateFiles_Unlock();
            }
            return FALSE;
        }
        tSession.pUpdatePaths = arrpt_create(String);
    }
    tSession.pApp = pApp;
    tSession.pOutput = &pDownload->tOperation;
    tSession.pCancelOperation = tSession.pOutput;
    pManifest = _AutoUpdate_LoadManifest(pApp, &tSession, tc(pDownload->sURL));
    bSuccess = pManifest != NULL && arrst_size(pManifest->files, InetUpdaterFile) > 0;
    if (bSuccess)
    {
        tSession.dTotalBytes = _AutoUpdate_ManifestSize(pManifest);
        bSuccess             = _AutoUpdate_Update_DownloadFiles(pApp, &tSession, pManifest, tc(pDownload->sURL),
            pDownload->sDestination, FALSE, FALSE);
    }
    if (bSuccess && bLocked)
    {
        String *sStamp = pDownload->bLocalisation ? _Locale_Index(pManifest) :
            str_printf("%s\n%s", pDownload->sRevision, pDownload->sManifest);
        bSuccess = _StageMarker(&tSession, pDownload->sDestination, sStamp);
        str_destroy(&sStamp);
    }
    if (bLocked)
    {
        bmutex_lock(pDownload->tOperation.pMutex);
        bSuccess = bSuccess && !pDownload->tOperation.bCancelled;
        pDownload->bInstalling = bSuccess;
        bmutex_unlock(pDownload->tOperation.pMutex);

        if (bSuccess)
        {
            bSuccess = UpdateFiles_Prepare(tSession.pUpdatePaths, &sFailedPath) &&
                UpdateFiles_Apply(tSession.pUpdatePaths, &sFailedPath);
            if (!bSuccess)
            {
                _Transfer_Log(pApp, tSession.pOutput, "[Mods] Could not install %s.\n", sFailedPath);
                if (!UpdateFiles_Recover())
                {
                    _Transfer_Log(pApp, tSession.pOutput, "[Mods] Rollback incomplete. Restart the launcher.\n");
                }
            }
        }
        arrpt_destroy(&tSession.pUpdatePaths, str_destroy, String);
        UpdateFiles_Unlock();
    }
    if (pManifest != NULL)
    {
        json_destroy(&pManifest, InetUpdaterJSONData);
    }
    if (tSession.pHttp != NULL)
    {
        http_destroy(&tSession.pHttp);
    }
    str_destopt(&tSession.sOrigin);
    return bSuccess ? 1 : 0;
}

static void
_Download_Update(GUIDownload *pDownload)
{
    GUIOperation *pOutput = &pDownload->tOperation;
    bool_t bInstalling;
    _Operation_Update(pOutput);
    bmutex_lock(pOutput->pMutex);
    bInstalling = pDownload->bInstalling;
    bmutex_unlock(pOutput->pMutex);
    if (bInstalling)
    {
        cell_enabled(pDownload->pCancel, FALSE);
    }
}

/* Stop the modal from its message loop after NAppGUI retires the task.
 * The user may already have dismissed the stack-owned download by then. */
static void
_Callback_DownloadClose(AppGUI *pApp, Event *e)
{
    GUIDownload *pDownload = pApp->pDownload;
    unref(e);
    if (pDownload != NULL && pDownload->bDone &&
        pDownload->tOperation.pWindow == pApp->pWindows->pWindowModal &&
        (_Operation_Cancelled(&pDownload->tOperation) ||
         (pDownload->bSuccess && pDownload->bCloseOnSuccess) || pApp->bExitRequested))
    {
        window_stop_modal(pDownload->tOperation.pWindow, pDownload->bSuccess ? MODAL_ACCEPT : MODAL_CANCEL);
    }
}

static void
_Download_End(GUIDownload *pDownload, const uint32_t dResult)
{
    GUIOperation *pOutput = &pDownload->tOperation;
    bool_t bCancelled = _Operation_Cancelled(pOutput);

    _Download_Update(pDownload);
    pDownload->bDone = TRUE;
    pDownload->bSuccess = dResult != 0 && !bCancelled;
    if (!bCancelled && !pDownload->bSuccess)
    {
        _AutoUpdate_RecordFailure();
    }
    if (pDownload->sRevision != NULL)
    {
        _al_printf(pOutput->pApp, "[Mods] Download %s: %s\n", pDownload->sManifest,
            bCancelled ? "cancelled" : pDownload->bSuccess ? "succeeded" : "failed");
    }
    textview_printf(pOutput->pTextView, "%s\n", gui_text(bCancelled ? TXT_DOWNLOAD_CANCELLED :
        pDownload->bSuccess ? TXT_DOWNLOAD_COMPLETE : TXT_DOWNLOAD_FAILED));
    textview_scroll_caret(pOutput->pTextView);
    cell_enabled(pDownload->pNext, pDownload->bSuccess);
    cell_enabled(pDownload->pCancel, TRUE);
    if (bCancelled || (pDownload->bSuccess && pDownload->bCloseOnSuccess) || pOutput->pApp->bExitRequested)
    {
        gui_OnIdle(listener(pOutput->pApp, _Callback_DownloadClose, AppGUI));
    }
}

static void
_Callback_DownloadStart(GUIDownload *pDownload, Event *e)
{
    pDownload->tOperation.pWindow = pDownload->tOperation.pApp->pWindows->pWindowModal;
    osapp_task(pDownload, .04f, _Download_Main, _Download_Update, _Download_End, GUIDownload);
    unref(e);
}

static void
_Download_Cancel(GUIDownload *pDownload)
{
    bmutex_lock(pDownload->tOperation.pMutex);
    if (pDownload->tOperation.bCancelled || pDownload->bInstalling)
    {
        bmutex_unlock(pDownload->tOperation.pMutex);
        return;
    }
    pDownload->tOperation.bCancelled = TRUE;
    bmutex_unlock(pDownload->tOperation.pMutex);
    cell_enabled(pDownload->pCancel, FALSE);
    textview_printf(pDownload->tOperation.pTextView, "%s\n", gui_text(TXT_DOWNLOAD_CANCELLING));
}

static void
_Callback_DownloadButton(GUIDownload *pDownload, Event *e)
{
    if (pDownload->bDone)
    {
        window_stop_modal(pDownload->tOperation.pWindow, button_get_tag(event_sender(e, Button)));
    }
    else
    {
        _Download_Cancel(pDownload);
    }
}

static bool_t
_Download_Show(AppGUI *pApp, const char *sManifest, const char *sDestination,
    const char *sRevision, bool_t bCloseOnSuccess, const char *sTitle)
{
    GUIDownload tDownload = {0};
    GUIUpdateCheck tCheck = {0};
    Panel *pPanel;
    Layout *pLayout, *pButtons;
    Button *pCancel, *pNext;
    uint32_t dResult;

    if (pApp->pDownload != NULL || pApp->bExitRequested ||
        !UpdateFiles_ValidPath(sManifest) || str_empty_c(sDestination))
    {
        return FALSE;
    }
    /* Lua can request content during AmberLauncher_Start, once the
       updater settings are available but before normal GUI startup ends. */
    if (_tUpdater.pMutex == NULL)
        _AutoUpdate_InitLimiter(pApp);
    _UpdateCheck_Init(pApp, &tCheck);
    tDownload.sURL = _AutoUpdate_FileURL(tc(tCheck.sLauncherURL), sManifest);
    _UpdateCheck_Clear(&tCheck);
    tDownload.sManifest = sManifest;
    tDownload.sDestination = sDestination;
    tDownload.sRevision = sRevision;
    tDownload.bLocalisation = strncmp(sManifest, "Localisation/", 13) == 0;
    tDownload.bCloseOnSuccess = bCloseOnSuccess;
    tDownload.tOperation.pApp = pApp;
    tDownload.tOperation.pMutex = bmutex_create();
    tDownload.tOperation.pTextView = textview_create();
    tDownload.tOperation.pProgress = progress_create();

    pPanel = panel_create();
    pLayout = layout_create(1, 3);
    pButtons = layout_create(3, 1);
    pCancel = button_push();
    pNext = button_push();
    textview_size(tDownload.tOperation.pTextView, s2df(480.f, sRevision != NULL ? 64.f : 160.f));
    textview_editable(tDownload.tOperation.pTextView, FALSE);
    textview_wrap(tDownload.tOperation.pTextView, TRUE);
    textview_scroll_visible(tDownload.tOperation.pTextView, FALSE, TRUE);
    progress_value(tDownload.tOperation.pProgress, 0.f);
    button_text(pCancel, TXT_BTN_CANCEL);
    button_tag(pCancel, MODAL_CANCEL);
    button_width(pCancel, 96.f);
    button_OnClick(pCancel, listener(&tDownload, _Callback_DownloadButton, GUIDownload));
    button_text(pNext, TXT_BTN_NEXT);
    button_tag(pNext, MODAL_ACCEPT);
    button_width(pNext, 96.f);
    button_OnClick(pNext, listener(&tDownload, _Callback_DownloadButton, GUIDownload));
    layout_button(pButtons, pCancel, 0, 0);
    layout_button(pButtons, pNext, 2, 0);
    if (sRevision != NULL || tDownload.bLocalisation)
    {
        layout_show_col(pButtons, 2, FALSE);
    }
    layout_hexpand(pButtons, 1);
    tDownload.pCancel = layout_cell(pButtons, 0, 0);
    tDownload.pNext = layout_cell(pButtons, 2, 0);
    cell_enabled(tDownload.pNext, FALSE);
    layout_textview(pLayout, tDownload.tOperation.pTextView, 0, 0);
    layout_layout(pLayout, _FileProgress(tDownload.tOperation.pProgress, &tDownload.tOperation.pFilePath,
        &tDownload.tOperation.pFileBytes), 0, 1);
    layout_layout(pLayout, pButtons, 0, 2);
    layout_margin(pLayout, 16.f);
    layout_vmargin(pLayout, 0, 12.f);
    layout_vmargin(pLayout, 1, 16.f);
    layout_vexpand(pLayout, 0);
    panel_layout(pPanel, pLayout);

    pApp->pDownload = &tDownload;
    gui_OnIdle(listener(&tDownload, _Callback_DownloadStart, GUIDownload));
    dResult = _Nappgui_ShowModal(pApp, pPanel, sTitle);
    pApp->pDownload = NULL;
    str_destroy(&tDownload.sURL);
    str_destopt(&tDownload.tOperation.sLog);
    bmutex_close(&tDownload.tOperation.pMutex);
    if (pApp->bExitRequested && pApp->pOperation == NULL && !pApp->bStartupCheckRunning)
    {
        osapp_finish();
    }
    return dResult == MODAL_ACCEPT && tDownload.bSuccess;
}

/* Accept Stop until the journal is about to be committed. */
static bool_t
_UpdateAllow(void *context, bool_t bCommit)
{
    GUIOperation *pOperation = context;
    bool_t bAllow;
    if (pOperation == NULL)
        return TRUE;
    bmutex_lock(pOperation->pMutex);
    bAllow = !pOperation->bCancelled;
    pOperation->bCommitting = bCommit && bAllow;
    bmutex_unlock(pOperation->pMutex);
    return bAllow;
}

static bool_t
_AutoUpdate_Update(AppGUI *pApp, InetUpdaterSession *pSession, bool_t bForceDownload, const GUIUpdateCheck *pCheck)
{
    InetUpdaterJSONData *pJsonLauncher   = pSession->pLauncher;
    InetUpdaterJSONData *pJsonMod        = pSession->pMod;
    LocaleUpdate       *pLocale;
    bool_t              bSuccess        = TRUE;
    bool_t              bLauncherUpdate = FALSE;
    bool_t              bModUpdate      = FALSE;
    UpdateSpace         space           = {0, 65536}; /* update directories and revision marker */

    const char *sLauncherManifestURL = tc(pCheck->sLauncherURL);
    const char *sModManifestURL      = tc(pCheck->sModURL);

    const char *sFailedPath = ".al-update";
    const SVar  tGameFolder = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAME_DESTINATION_FOLDER");
    const char *sGameFolder = SVAR_IS_CONSTCHAR(tGameFolder) ? SVAR_GET_CONSTCHAR(tGameFolder) : NULL;

    pApp->bUpdaterModSkipped      = FALSE;
    pApp->bUpdaterLauncherUpdated = FALSE;

    if (pJsonMod == NULL)
    {
        pApp->bUpdaterModSkipped = TRUE;
        _al_printf(pApp,
            "[Updater] Warning: mod manifest unavailable. Updating launcher only; mod update skipped.\n");
    }

    _AutoUpdate_CheckVersions(pCheck->dLauncherVersion, pCheck->dModVersion, pCheck->dModBuild,
        pJsonLauncher, pJsonMod, &bLauncherUpdate, &bModUpdate);
    pSession->pUpdatePaths = arrpt_create(String);

    if (bLauncherUpdate)
    {
        pSession->dTotalBytes += _AutoUpdate_ManifestSize(pJsonLauncher);
    }
    if (bModUpdate)
    {
        pSession->dTotalBytes += _AutoUpdate_ManifestSize(pJsonMod);
    }
    for (pLocale = pSession->pLocales; pLocale != NULL; pLocale = pLocale->pNext)
    {
        pSession->dTotalBytes += _AutoUpdate_ManifestSize(pLocale->pManifest);
    }
    _Operation_Progress(pApp, 0.0f);

    _al_printf(pApp, "[Updater] Checking files and disk space...\n");
    if (bLauncherUpdate)
        bSuccess = _AutoUpdate_PlanFiles(pSession, pJsonLauncher, "", FALSE, bForceDownload, &space);
    if (bSuccess && bModUpdate)
        bSuccess = sGameFolder != NULL && (*sGameFolder == '\0' || UpdateFiles_ValidPath(sGameFolder)) &&
            _AutoUpdate_PlanFiles(pSession, pJsonMod, sGameFolder, TRUE, bForceDownload, &space);
    for (pLocale = pSession->pLocales; bSuccess && pLocale != NULL; pLocale = pLocale->pNext)
    {
#ifdef _WIN32
        String *sMarker = str_cpath("%s/.downloaded", tc(pLocale->sDestination));
        uint64_t dOldSize;
        if (bfile_lstat(tc(sMarker), NULL, &dOldSize, NULL, NULL))
            space.required += dOldSize;
        str_destroy(&sMarker);
#endif
        space.required += str_len(pLocale->sIndex) + 4096;
        bSuccess = _AutoUpdate_PlanFiles(pSession, pLocale->pManifest, tc(pLocale->sDestination),
            FALSE, FALSE, &space);
    }
    bSuccess = bSuccess && _AutoUpdate_CheckSpace(pApp, &space);

    if (bSuccess && bLauncherUpdate)
    {
        bSuccess = _AutoUpdate_Update_DownloadFiles(
            pApp, pSession, pJsonLauncher, sLauncherManifestURL, "", FALSE, bForceDownload);
        /* Only launcher files are staged at this point. */
        bLauncherUpdate = arrpt_size(pSession->pUpdatePaths, String) > 0;
    }
    if (bSuccess && bModUpdate)
    {
        bSuccess = _AutoUpdate_Update_DownloadFiles(
                pApp, pSession, pJsonMod, sModManifestURL, sGameFolder, TRUE, bForceDownload) &&
            _StageGameRevision(pSession, sGameFolder, pJsonMod);
    }

    for (pLocale = pSession->pLocales; bSuccess && pLocale != NULL; pLocale = pLocale->pNext)
    {
        bSuccess = _AutoUpdate_Update_DownloadFiles(pApp, pSession, pLocale->pManifest, tc(pLocale->sURL),
            tc(pLocale->sDestination), FALSE, FALSE) &&
            _StageMarker(pSession, tc(pLocale->sDestination), pLocale->sIndex);
    }

    bSuccess = bSuccess && !_Operation_Cancelled(pSession->pCancelOperation);
    if (bSuccess)
    {
        bSuccess = UpdateFiles_Prepare(pSession->pUpdatePaths, &sFailedPath);
        if (!bSuccess)
        {
            _al_printf(pApp, "[Updater] Could not prepare update: %s.\n", sFailedPath);
        }
        else
        {
            if (!_Operation_Cancelled(pSession->pCancelOperation))
                AmberLauncher_Update(pApp->pAppCore, CFALSE, bModUpdate);
            bSuccess = UpdateFiles_ApplyInterruptible(pSession->pUpdatePaths, &sFailedPath,
                _UpdateAllow, pSession->pCancelOperation);
            if (!bSuccess)
            {
                if (_Operation_Cancelled(pSession->pCancelOperation))
                    _al_printf(pApp, "[Updater] Rolling back.\n");
                else
                    _al_printf(pApp, "[Updater] Could not install update: %s. Rolling back.\n", sFailedPath);
                if (!UpdateFiles_Recover())
                {
                    _AutoUpdate_RecordFailure();
                    _al_printf(pApp, "[Updater] Rollback incomplete. Close the game and restart the launcher.\n");
                }
            }
        }
    }
    arrpt_destroy(&pSession->pUpdatePaths, str_destroy, String);
    if (!bSuccess)
    {
        if (!_Operation_Cancelled(pSession->pCancelOperation))
            _al_printf(pApp, "[Updater] Update failed.\n");
        return FALSE;
    }

    _Operation_Progress(pApp, 1.0f);
    _al_printf(pApp, pApp->bUpdaterModSkipped ?
        "[Updater] Launcher update done. Mod update was skipped.\n" :
        "[Updater] Update done!\n");
    pApp->bUpdaterLauncherUpdated = bLauncherUpdate;
    AmberLauncher_Update(pApp->pAppCore, CTRUE, bModUpdate);

    return TRUE;
}

static void
_UpdateCheck_Clear(GUIUpdateCheck *pCheck)
{
    InetUpdaterSession *pSession = &pCheck->tSession;
    if (pSession->pLauncher != NULL)
        json_destroy(&pSession->pLauncher, InetUpdaterJSONData);
    if (pSession->pMod != NULL)
        json_destroy(&pSession->pMod, InetUpdaterJSONData);
    while (pSession->pLocales != NULL)
    {
        LocaleUpdate *pLocale = pSession->pLocales;
        pSession->pLocales = pLocale->pNext;
        _Locale_Destroy(pLocale);
    }
    if (pSession->pHttp != NULL)
        http_destroy(&pSession->pHttp);
    str_destopt(&pSession->sOrigin);
    str_destroy(&pCheck->sLauncherURL);
    str_destroy(&pCheck->sModURL);
    arrpt_destroy(&pCheck->pPackages, str_destroy, String);
}

static void
_UpdateCheck_Destroy(GUIUpdateCheck **ppCheck)
{
    if (*ppCheck != NULL)
    {
        _UpdateCheck_Clear(*ppCheck);
        heap_delete(ppCheck, GUIUpdateCheck);
    }
}

static uint32_t
_AutoUpdate_Run(AppGUI *pApp, bool_t bDownload, bool_t bForceDownload, GUIUpdateCheck *pCheck)
{
    GUIUpdateCheck     tCheck = {0};
    InetUpdaterSession *pSession;
    uint32_t           dResult;
    bool_t             bFailed;

    if (pCheck == NULL)
    {
        _UpdateCheck_Init(pApp, &tCheck);
        pCheck = &tCheck;
    }
    pSession = &pCheck->tSession;
    pSession->pApp = pApp;
    if (bDownload)
        pSession->pCancelOperation = pApp->pOperation;
    /* The setup deadline applies only to the background check. */
    pSession->dDeadline = bDownload ? 0 : pCheck->dDeadline;
    if (pSession->pLauncher == NULL)
    {
        pCheck->dResult = _AutoUpdate_CheckForUpdates(pApp, pSession, pCheck);
        if (pSession->bStopped)
            pCheck->dResult = UPDATE_CHECK_FAILED;
    }
    else
    {
        _al_printf(pApp, "[Updater] Using manifests from the setup check.\n");
    }
    dResult = pCheck->dResult;
    bFailed = (dResult & (UPDATE_CHECK_FAILED | UPDATE_CHECK_PARTIAL)) != 0;
    if (bDownload)
    {
        bool_t bAvailable = (dResult & UPDATE_CHECK_AVAILABLE) != 0;
        if (UpdateFiles_Lock())
        {
            if (!UpdateFiles_Recover())
            {
                bFailed = TRUE;
                _al_printf(pApp, "[Updater] Could not recover the previous update. Close the game and restart the launcher.\n");
                dResult = 0;
            }
            else
            {
                dResult = bAvailable &&
                    _AutoUpdate_Update(pApp, pSession, bForceDownload, pCheck) ? 1 : 0;
                if (bAvailable && (!dResult || pApp->bUpdaterModSkipped))
                {
                    bFailed = TRUE;
                }
            }
            UpdateFiles_Unlock();
        }
        else
        {
            bFailed = TRUE;
            _al_printf(pApp, "[Updater] Could not lock the installation for update.\n");
            dResult = 0;
        }
    }
    if (bFailed && !_Operation_Cancelled(pSession->pCancelOperation))
    {
        _AutoUpdate_RecordFailure();
    }
    if (pCheck == &tCheck)
        _UpdateCheck_Clear(&tCheck);
    return dResult;
}

bool_t
AutoUpdate_CheckForUpdates(AppGUI *pApp)
{
    return (_AutoUpdate_Run(pApp, FALSE, FALSE, NULL) & UPDATE_CHECK_AVAILABLE) != 0;
}

bool_t
AutoUpdate_Update(AppGUI *pApp, bool_t bForceDownload)
{
    return _AutoUpdate_Run(pApp, TRUE, bForceDownload, NULL) != 0;
}

void
Callback_OnWindowHotkeyF6(AppGUI* pApp, Event *e)
{
    if (pApp->pOperation != NULL)
    {
        return;
    }
    _Callback_UIEvent(pApp->pAppCore, UIEVENT_DEBUG, NULL, 0);
    unref(e);
}

static bool_t
_UpdateCheck_Enabled(AppGUI *pApp)
{
    const SVar tCheck = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "LAUNCHER_CHECK_UPDATES");
    return !SVAR_IS_BOOL(tCheck) || SVAR_GET_BOOL(tCheck);
}

static void
_Callback_Uninstall(AppGUI *pApp, Event *e)
{
    uint32_t dTag = button_get_tag(event_sender(e, Button));

    if (pApp->pOperation != NULL || pApp->bPanelPending || pApp->bExitRequested)
        return;

    if (dTag == MODAL_CANCEL)
        GUIThread_SchedulePanelSet(pApp, CPANEL_MAIN, FLAG_PANEL_NONE);
    else if (dTag == MODAL_NEXT)
        _Operation_Start(pApp, GUIOP_SWITCH_GAME);
    else if (FLAG_HAS(dTag, FLAG_PANEL_STATE_END))
    {
        pApp->bRestartLauncher = TRUE;
        _ProcessUIEvent(pApp->pAppCore, UIEVENT_EXITAPP, NULL, 0);
    }
    else if (pApp->pAppCore->pGameLaunches != NULL)
        _al_printf(pApp, "%s", gui_text(TXT_UNINSTALL_RUNNING));
    else if (_Operation_Start(pApp, GUIOP_UNINSTALL))
        label_text(pApp->pWidgets->pConfigIntro, TXT_UNINSTALL_PROGRESS);
}

void
Callback_OnButtonConfigure(AppGUI *pApp, Event *e)
{
    Button *pButton     = event_sender(e, Button);
    FPanelFlags dFlags  = button_get_tag(pButton);

    if (pApp->pOperation != NULL)
    {
        return;
    }

    if (FLAG_HAS(dFlags, FLAG_PANEL_STATE_END))
    {
        if (pApp->dConfigCheckDeadline != 0)
        {
            return;
        }
        pApp->bOfferUpdate = FALSE;
        ++pApp->dUpdateCheckGeneration;
        pApp->bCheckUpdates = _UpdateCheck_Enabled(pApp);
        GUIThread_SchedulePanelSet(pApp, CPANEL_MAIN, FLAG_PANEL_NONE);
        return;
    }

    _Operation_Start(pApp, GUIOP_CONFIGURE);
}

void
Callback_OnButtonModalDebug(AppGUI *pApp, Event *e)
{
    const char *sEditText;

    if (pApp->pOperation != NULL)
    {
        return;
    }

    cassert_no_null(pApp->pDebugData->pConsoleTextView);

    sEditText = edit_get_text(pApp->pDebugData->pConsoleInput);

    _al_printf(pApp, "[Launcher] > %s\n", sEditText);

    AmberLauncher_ExecuteLua(pApp->pAppCore, sEditText);

    edit_text(pApp->pDebugData->pConsoleInput,"");
    unref(e);
}

void
Callback_OnButtonModalMessage(AppGUI *pApp, Event *e)
{
    Button *pButton = event_sender(e, Button);
    uint32_t dButtonTag = button_get_tag(pButton);
    window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);
    unref(pButton);
    unref(e);
}

void
Callback_OnButtonModalQuestion(AppGUI *pApp, Event *e)
{
    Button *pButton = event_sender(e, Button);
    uint32_t dButtonTag = button_get_tag(pButton);
    window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);
    unref(pButton);
    unref(e);
}

void
Callback_OnButtonModalGameNotFound(AppGUI *pApp, Event *e)
{
    const char *sFileFormat[] = {
        "exe",
    };
    Button *pButton     = event_sender(e, Button);
    uint32_t dButtonTag = button_get_tag(pButton);

    /* Button clicked: Submit or Cancel */
    if (dButtonTag != MODAL_BROWSE)
    {
        window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);
        return;
    }

    /* Button clicked: Browse */
    {
        const char *sBrowserPath = comwin_open_file(pApp->pWindows->pWindowModal, NULL, sFileFormat, 1, NULL, NULL);
        str_upd(&pApp->pWidgets->pString, sBrowserPath ? sBrowserPath : "");
    }
    
    if (pApp->pWidgets->pEdit)
    {
        edit_text(pApp->pWidgets->pEdit, tc(pApp->pWidgets->pString));
    }

    _al_printf(pApp, "[Game] Game path: %s\n", tc(pApp->pWidgets->pString));
}

void
Callback_OnButtonModalTweaker(AppGUI *pApp, Event *e)
{
    Button *pButton         = event_sender(e, Button);
    uint32_t dButtonTag     = button_get_tag(pButton);
    uint32_t dImageIndex    = (dButtonTag - MODAL_OPT_NULL) - 1;
    bool_t bPageSwitch      = FALSE;
    GUITweaker *pTweaker    = &pApp->tGUITweaker[pApp->dPage];

    /* assign option */
    if (dButtonTag < MODAL_OPT_MAX)
    {
        /* Suggest strafe for WASD and turn for arrows. The next page remains editable. */
        if (pTweaker->dSelectedOption != dImageIndex && pApp->dPage + 1 < pApp->dPageMax &&
            str_equ(pTweaker->sTag, "keyboard") && str_equ(pTweaker[1].sTag, "strafe"))
            pTweaker[1].dSelectedOption = dImageIndex;
        pTweaker->dSelectedOption = dImageIndex;
    }

    switch(dButtonTag)
    {
        case MODAL_CANCEL:
        case MODAL_ACCEPT:
            window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);
            return;
        case MODAL_PREVIOUS:
        case MODAL_NEXT:
            {
                const int dStep = (dButtonTag == MODAL_NEXT) ? 1 : -1;
                pApp->dPage     = (unsigned int)bmath_clampd((int)pApp->dPage + dStep, 0, (int)pApp->dPageMax - 1);
                bPageSwitch     = TRUE;
                break;
            }
        default:
            break;
    }

    if (bPageSwitch == TRUE)
    {
        const int unsigned dRowForPage = _RowForPage(pApp->dPage, pApp->dPageMax);
        unsigned int dRow;

        pTweaker    = &pApp->tGUITweaker[pApp->dPage];
        dImageIndex = pApp->tGUITweaker[pApp->dPage].dSelectedOption;
        layout_panel_replace(pApp->pWindows->pLayoutModalMain, _Panel_TweakerDescription(pApp), 0, 0);
        layout_panel_replace(pApp->pWindows->pLayoutModalMain, _Panel_TweakerOptionsSelector(pApp), 0, 1);
        layout_show_row(pApp->pWindows->pLayoutModalMain, 1, pTweaker->dMaxOptions > 0);
        /* layout_panel_replace(pApp->pLayoutModalMain, _Panel_TweakerButtons(pApp), 0, 4); */

        /* Show appropriate button layout */
        for (dRow = 0; dRow < 4; ++dRow)
        {
            layout_show_row(pApp->pWindows->pLayoutExtra, dRow, dRow == dRowForPage);
        }
    }

    str_destopt(&pApp->pWidgets->pString);
    pApp->pWidgets->pString = NULL;
    if (pTweaker->sImagePath[dImageIndex])
    {
        pApp->pWidgets->pString = str_copy(pTweaker->sImagePath[dImageIndex]);
    }
    layout_panel_replace(pApp->pWindows->pLayoutModalMain, Panel_GetImageDemo(pApp), 0, 2);

    layout_update(pApp->pWindows->pLayoutModalMain);
}

void
Callback_OnButtonModalLocalisation(AppGUI *pApp, Event *e)
{
    Button *pButton     = event_sender(e, Button);
    uint32_t dButtonTag = button_get_tag(pButton);

    pApp->pLocalizations->dLocaleSelected[LOC_CORE] =
        _LocalisationIndex(pApp, LOC_CORE, popup_get_selected(pApp->pWidgets->pPopupCore));
    if (pApp->pWidgets->pPopupMod)
        pApp->pLocalizations->dLocaleSelected[LOC_MOD] =
            _LocalisationIndex(pApp, LOC_MOD, popup_get_selected(pApp->pWidgets->pPopupMod));

    window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);

    unref(pButton);
    unref(e);
}

static void
_Callback_OptionDefaults(GUIOptions *pOptions, Event *e)
{
    unsigned int i, j;

    for (i = 0; i < pOptions->dCount; ++i)
    {
        GUIOptElement *pElem = &pOptions->tElements[i];
        if (!pElem->bReset)
        {
            continue;
        }
        switch (pElem->eType)
        {
            case UI_WIDGET_RADIO:
                for (j = 0; j < pElem->dNumOfOptions; ++j)
                {
                    Button *pButton = layout_get_button((Layout*)pElem->pElement, (j % 3) * 2 + 1, j / 3);
                    button_state(pButton, j == pElem->dReset ? ekGUI_ON : ekGUI_OFF);
                }
                break;
            case UI_WIDGET_CHECKBOX:
                button_state((Button*)pElem->pElement, pElem->dReset ? ekGUI_ON : ekGUI_OFF);
                break;
            case UI_WIDGET_POPUP:
                popup_selected((PopUp*)pElem->pElement, pElem->dReset);
                break;
            case UI_WIDGET_EDIT:
                edit_text((Edit*)pElem->pElement, tc(pElem->sResetString));
                break;
            case UI_WIDGET_LISTBOX:
                for (j = 0; j < pElem->dNumOfOptions; ++j)
                {
                    listbox_check((ListBox*)pElem->pElement, j, (pElem->dReset & (1U << j)) != 0);
                }
                break;
            case UI_WIDGET_KEY:
                pElem->dPendingChoice = pElem->dReset;
                _OptionKey_Label(pElem);
                break;
            case UI_WIDGET_NULL:
            case UI_WIDGET_LINE:
            case UI_WIDGET_MAX:
            default:
                break;
        }
    }
    window_update(pOptions->pApp->pWindows->pWindowModal);
    _Options_Update(pOptions);
    unref(e);
}

static void
_OptionKey_Label(GUIOptElement *pElem)
{
    unsigned int i;
    char sCode[8];

    if (pElem->dPendingChoice == 1 || pElem->dPendingChoice == 2 || pElem->dPendingChoice == 4)
    {
        button_text((Button*)pElem->pElement, pElem->dPendingChoice == 1 ? TXT_KEY_MOUSE_LEFT :
            pElem->dPendingChoice == 2 ? TXT_KEY_MOUSE_RIGHT : TXT_KEY_MOUSE_MIDDLE);
        return;
    }
    for (i = 0; i < sizeof(_tOptionKeys) / sizeof(_tOptionKeys[0]); ++i)
    {
        if (_tOptionKeys[i].dCode == pElem->dPendingChoice)
        {
            button_text((Button*)pElem->pElement, keybuf_str(_tOptionKeys[i].eKey));
            return;
        }
    }
    bstd_sprintf(sCode, sizeof(sCode), "0x%02X", pElem->dPendingChoice);
    button_text((Button*)pElem->pElement, sCode);
}

static void
_Callback_OptionKeyCapture(GUIKeyCapture *pCapture, Event *e)
{
    const EvKey *pKey = event_params(e, EvKey);
    unsigned int i;

    if (pKey->key == ekKEY_ESCAPE)
    {
        window_stop_modal(pCapture->pWindow, MODAL_CANCEL);
        return;
    }
    if (pKey->modifiers != 0)
    {
        return;
    }
    for (i = 0; i < sizeof(_tOptionKeys) / sizeof(_tOptionKeys[0]); ++i)
    {
        if (_tOptionKeys[i].eKey == pKey->key)
        {
            if (strncmp(tc(pCapture->pElement->sKeyID), "KEY_", 4) == 0 &&
                !GameBinding_KeyName(_tOptionKeys[i].dCode))
                return;
            pCapture->pElement->dPendingChoice = _tOptionKeys[i].dCode;
            window_stop_modal(pCapture->pWindow, MODAL_ACCEPT);
            return;
        }
    }
}

static void
_Callback_OptionMouseCapture(GUIKeyCapture *pCapture, Event *e)
{
    const EvMouse *pMouse = event_params(e, EvMouse);

    if (strncmp(tc(pCapture->pElement->sKeyID), "KEY_", 4) == 0)
        return;
    if (pMouse->button != ekGUI_MOUSE_LEFT && pMouse->button != ekGUI_MOUSE_RIGHT &&
        pMouse->button != ekGUI_MOUSE_MIDDLE)
    {
        return;
    }
    pCapture->pElement->dPendingChoice = pMouse->button == ekGUI_MOUSE_LEFT ? 1 :
        pMouse->button == ekGUI_MOUSE_RIGHT ? 2 : 4;
    window_stop_modal(pCapture->pWindow, MODAL_ACCEPT);
}

static void
_Callback_OptionKeySelect(GUIOptions *pOptions, Event *e)
{
    GUIOptElement *pElem = &pOptions->tElements[button_get_tag(event_sender(e, Button))];
    GUIKeyCapture tCapture;
    Window *pParent = pOptions->pApp->pWindows->pWindowModal;
    Panel  *pPanel  = panel_create();
    Layout *pLayout = layout_create(1, 2);
    Label  *pLabel  = label_create();
    View   *pView   = view_custom(FALSE, TRUE);

    tCapture.pWindow  = window_create(ekWINDOW_STD | ekWINDOW_CLOSE | ekWINDOW_ESC);
    tCapture.pElement = pElem;
    label_text(pLabel, TXT_KEY_CAPTURE);
    label_multiline(pLabel, TRUE);
    view_size(pView, s2df(320.f, 64.f));
    view_allow_tab(pView, TRUE);
    view_OnKeyDown(pView, listener(&tCapture, _Callback_OptionKeyCapture, GUIKeyCapture));
    view_OnDown(pView, listener(&tCapture, _Callback_OptionMouseCapture, GUIKeyCapture));
    layout_label(pLayout, pLabel, 0, 0);
    layout_view(pLayout, pView, 0, 1);
    layout_tabstop(pLayout, 0, 1, TRUE);
    layout_vmargin(pLayout, 0, 12.f);
    layout_margin(pLayout, 16.f);
    layout_hsize(pLayout, 0, 320.f);
    panel_layout(pPanel, pLayout);
    window_panel(tCapture.pWindow, pPanel);
    window_OnClose(tCapture.pWindow, listener(pOptions->pApp, _Callback_OnCloseModalWindow, AppGUI));
    window_title(tCapture.pWindow, tc(pElem->sTitle));
    _window_center(tCapture.pWindow);
    window_focus(tCapture.pWindow, (GuiControl*)pView);
    pOptions->pApp->pWindows->pWindowModal = tCapture.pWindow;
    window_modal(tCapture.pWindow, pParent);
    pOptions->pApp->pWindows->pWindowModal = pParent;
    window_destroy(&tCapture.pWindow);
    _OptionKey_Label(pElem);
    _Options_Update(pOptions);
}

void
Callback_OnButtonModalOptions(GUIOptions *pOptions, Event *e)
{
    Button *pButton             = event_sender(e, Button);
    const uint32_t dButtonTag   = button_get_tag(pButton);

    if (dButtonTag > MODAL_OPT_MAX)
    {
        /* Gather all data from ui widgets */
        if (dButtonTag == MODAL_ACCEPT)
        {
            unsigned int i;
            pOptions->bChanged = FALSE;
            for (i = 0; i < pOptions->dCount; ++i)
            {
                GUIOptElement *pElem = &pOptions->tElements[i];
                if (pElem->eType == UI_WIDGET_EDIT)
                {
                    str_upd(&pElem->sOutputString, edit_get_text((Edit*)pElem->pElement));
                    pOptions->bChanged |= !str_equ(pElem->sOutputString, tc(pElem->sInitialString));
                }
                else
                {
                    pElem->dChoice = _Option_Choice(pElem);
                    pOptions->bChanged |= pElem->dChoice != pElem->dInitialChoice;
                }
            }
        }

        window_stop_modal(pOptions->pApp->pWindows->pWindowModal, dButtonTag);
        return;
    }
}

void
Callback_OnButtonModalUpdater(AppGUI* pApp, Event *e)
{
    Button *pButton     = event_sender(e, Button);
    uint32_t dButtonTag = button_get_tag(pButton);

    if (pApp->pOperation != NULL)
    {
        GUIOperation *pOperation = pApp->pOperation;
        if (dButtonTag == MODAL_CANCEL && pOperation->eType == GUIOP_UPDATE)
        {
            bmutex_lock(pOperation->pMutex);
            if (!pOperation->bCommitting)
                pOperation->bCancelled = TRUE;
            bmutex_unlock(pOperation->pMutex);
            cell_enabled(pApp->pWidgets->pUpdateCancelCell, FALSE);
        }
        return;
    }
    if (dButtonTag == MODAL_UPDATE_APP)
    {
        _Operation_Start(pApp, GUIOP_UPDATE);
    }
    else if (dButtonTag == MODAL_UPDATE_CHECK)
    {
        _Operation_Start(pApp, GUIOP_CHECK_UPDATES);
    }
    else
    {
        pApp->pWidgets->pTextView = NULL;
        window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);
    }
    unref(e);
}

void
Callback_OnButtonModalTools(AppGUI *pApp, Event *e)
{
    Button *pButton             = event_sender(e, Button);
    const uint32_t dButtonTag   = button_get_tag(pButton);

    if (dButtonTag > MODAL_OPT_MAX)
    {
        window_stop_modal(pApp->pWindows->pWindowModal, dButtonTag);
        return;
    }
}

void 
Callback_OnButtonPlay(AppGUI *pApp, Event *e)
{
    if (pApp->pOperation != NULL)
    {
        return;
    }
    AmberLauncher_Play(pApp->pAppCore);
    unref(e);
}

void
Callback_OnDrawLocalisation(AppGUI *pApp, Event *e)
{
    ferror_t                    eError1;
    ferror_t                    eError2;
    Image                      *pImageBG   = NULL;
    Image                      *pImageFG   = NULL;
    const EvDraw               *pEvDraw    = event_params(e, EvDraw);
    DCtx                       *pCtx       = pEvDraw ? pEvDraw->ctx : NULL;
    const AppGUILocalization   *pLocs      = pApp->pLocalizations;

    const uint32_t dCore = pLocs->dLocaleSelected[LOC_CORE];
    const uint32_t dMod  = pLocs->dLocaleSelected[LOC_MOD];

    if (dCore < pLocs->dLocaleCount && pLocs->tLocale[dCore].bCore &&
        !str_empty_c(pLocs->tLocale[dCore].sCorePath))
    {
        pImageBG = image_from_file(pLocs->tLocale[dCore].sCorePath, &eError1);
    }
    if (dMod < pLocs->dLocaleCount && pLocs->tLocale[dMod].bMod &&
        !str_empty_c(pLocs->tLocale[dMod].sModPath))
    {
        pImageFG = image_from_file(pLocs->tLocale[dMod].sModPath, &eError2);
    }

    draw_clear(pCtx, color_rgb(0, 0, 0));

    if (IS_VALID(pImageBG))
    {
        draw_image(pCtx, pImageBG, 0, 0);
        image_destroy(&pImageBG);
    }
    if (IS_VALID(pImageFG))
    {
        draw_image(pCtx, pImageFG, 0, 0);
        image_destroy(&pImageFG);
    }
    unref(pApp);
}


static void
_StatusSet(AppGUI *pApp, const ResId sText)
{
    if (pApp->pWidgets->pStatus != NULL)
    {
        label_text(pApp->pWidgets->pStatus, sText);
    }
}

static void
_StatusBar_Show(AppGUI *pApp, bool_t bVisible)
{
    if (pApp->pWindows->pLayoutRoot != NULL)
    {
        layout_show_row(pApp->pWindows->pLayoutRoot, 1, bVisible &&
            pApp->eCurrentPanel != CPANEL_AUTOCONFIG && pApp->eCurrentPanel != CPANEL_UNINSTALL);
        if (pApp->pWindows->pWindow != NULL)
        {
            window_update(pApp->pWindows->pWindow);
        }
    }
}

static void
_UpdateCheck_Result(AppGUI *pApp, uint32_t dResult)
{
    ResId sText = TXT_STATUS_UP_TO_DATE;

    if (dResult & UPDATE_CHECK_FAILED)
    {
        sText = TXT_STATUS_CHECK_FAILED;
    }
    else
    {
        _UpdateCheck_Icon(pApp, (dResult & UPDATE_CHECK_AVAILABLE) != 0);
        if (dResult & UPDATE_CHECK_PARTIAL)
        {
            sText = dResult & UPDATE_CHECK_AVAILABLE ? TXT_STATUS_PARTIAL_AVAILABLE : TXT_STATUS_PARTIAL_CHECK;
        }
        else if (dResult & UPDATE_CHECK_AVAILABLE)
        {
            sText = TXT_STATUS_UPDATES_AVAILABLE;
        }
    }
    _StatusSet(pApp, sText);
}

static void
_UpdateCheck_Init(AppGUI *pApp, GUIUpdateCheck *pCheck)
{
    const SVar tURL             = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "UPDATER_URL");
    const SVar tPackages        = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "LOCALISATION_PACKAGES");
    const SVar tGamesFolder     = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAMES_FOLDER");
    const SVar tGameName        = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAME_MOD_ID_NAME");
    const SVar tLauncherVersion = AmberLauncher_GetGlobalVariable(pApp->pAppCore, _sLua_LAUNCHER_VERSION);
    const SVar tModBuild        = AmberLauncher_GetGlobalVariable(pApp->pAppCore, _sLua_MOD_BUILD);
    const SVar tModVersion      = AmberLauncher_GetGlobalVariable(pApp->pAppCore, _sLua_MOD_VERSION);
    const char *sRoot           = SVAR_IS_CONSTCHAR(tURL) ? SVAR_GET_CONSTCHAR(tURL) : "";
    const char *sGamesFolder    = SVAR_IS_CONSTCHAR(tGamesFolder) ? SVAR_GET_CONSTCHAR(tGamesFolder) : "Games";
    Url        *pURL            = url_parse(sRoot);
    const char *sScheme         = url_scheme(pURL);
    const char *sHost           = url_host(pURL);
    const char *sAuthority      = strstr(sRoot, "://");
    const char *sPort;
    const char *sEnd;
    String     *sBase;
    uint32_t    dLength;
    bool_t bValid = sAuthority != NULL && !str_empty_c(sHost) &&
        (str_equ_nocase(sScheme, "https") || str_equ_nocase(sScheme, "http")) &&
        str_empty_c(url_user(pURL)) && str_empty_c(url_pass(pURL)) &&
        strpbrk(sRoot, " \t\r\n\\?#") == NULL &&
        strspn(sHost, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-") == strlen(sHost) &&
        sHost[0] != '.' && sHost[0] != '-' && sHost[strlen(sHost) - 1] != '.' &&
        sHost[strlen(sHost) - 1] != '-' && strstr(sHost, "..") == NULL;

    if (bValid)
    {
        sAuthority += 3;
        sEnd = strchr(sAuthority, '/');
        if (sEnd == NULL)
        {
            sEnd = sRoot + strlen(sRoot);
        }
        sPort = strchr(sAuthority, ':');
        if (sPort != NULL && sPort < sEnd)
        {
            String *sNumber = str_cn(sPort + 1, (uint32_t)(sEnd - sPort - 1));
            bool_t bError;
            uint16_t dPort = str_to_u16(tc(sNumber), 10, &bError);
            bValid = !bError && dPort != 0 && !str_empty(sNumber) &&
                strspn(tc(sNumber), "0123456789") == strlen(tc(sNumber));
            str_destroy(&sNumber);
        }
    }
    if (!bValid)
    {
        sRoot = _sDefaultUpdaterURL;
    }
    dLength = str_len_c(sRoot);
    while (dLength > 0 && sRoot[dLength - 1] == '/')
    {
        --dLength;
    }
    sBase = str_cn(sRoot, dLength);
    pCheck->pApp             = pApp;
    pCheck->pPackages = str_splits(SVAR_IS_CONSTCHAR(tPackages) ? SVAR_GET_CONSTCHAR(tPackages) : "", ",", FALSE, FALSE);
    pCheck->sLauncherURL     = str_printf("%s/al_manifest.json", tc(sBase));
    pCheck->sModURL          = pApp->pAppCore->dActiveGameID != 0 && SVAR_IS_CONSTCHAR(tGameName) ?
        str_printf("%s/%s/%s/%s_manifest.json", tc(sBase), sGamesFolder,
            SVAR_GET_CONSTCHAR(tGameName), SVAR_GET_CONSTCHAR(tGameName)) : str_c("");
    pCheck->dLauncherVersion = SVAR_IS_DOUBLE(tLauncherVersion) ? (int32_t)SVAR_GET_DOUBLE(tLauncherVersion) : 0;
    pCheck->dModBuild        = SVAR_IS_DOUBLE(tModBuild) ? (int32_t)SVAR_GET_DOUBLE(tModBuild) : 0;
    pCheck->dModVersion      = SVAR_IS_DOUBLE(tModVersion) ? (int32_t)SVAR_GET_DOUBLE(tModVersion) : 0;
    pCheck->dGameID          = pApp->pAppCore->dActiveGameID;
    pCheck->dGeneration      = pApp->dUpdateCheckGeneration;
    str_destroy(&sBase);
    url_destroy(&pURL);
}

static void
_UpdateCheck_Icon(AppGUI *pApp, bool_t bAvailable)
{
    const Image *pIcon;
    pApp->pWidgets->bUpdateAvailable = bAvailable;
    bAvailable = bAvailable && !pApp->pWidgets->bHideUpdateIcon;
    if (gui_dark_mode())
    {
        pIcon = bAvailable ? (const Image*)ICO_UPDATE_AVAILABLE_DARK_PNG : (const Image*)ICO_UPDATE_DARK_PNG;
    }
    else
    {
        pIcon = bAvailable ? (const Image*)ICO_UPDATE_AVAILABLE_PNG : (const Image*)ICO_UPDATE_PNG;
    }
    button_image(pApp->pWidgets->pUpdateButton, pIcon);
}

static uint32_t
_UpdateCheck_Main(GUIUpdateCheck *pCheck)
{
    /* The background check uses only copied data and console logging. */
    return _AutoUpdate_Run(NULL, FALSE, FALSE, pCheck);
}

static void
_UpdateCheck_End(GUIUpdateCheck *pCheck, const uint32_t dResult)
{
    AppGUI *pApp = pCheck->pApp;

    pApp->bStartupCheckRunning = FALSE;
    if (pCheck->bOfferUpdate && pApp->dUpdateCheckGeneration == pCheck->dGeneration &&
        pApp->dConfigCheckDeadline != 0 && btime_now() < pApp->dConfigCheckDeadline)
    {
        _ConfigUpdate_Complete(pApp);
    }
    if (!pApp->bExitRequested && pApp->pOperation == NULL &&
        pApp->pAppCore->dActiveGameID == pCheck->dGameID && pApp->dUpdateCheckGeneration == pCheck->dGeneration &&
        (pCheck->dDeadline == 0 || btime_now() < pCheck->dDeadline))
    {
        const SVar tVersion = AmberLauncher_GetGlobalVariable(pApp->pAppCore, _sLua_MOD_VERSION);
        int32_t dVersion = SVAR_IS_DOUBLE(tVersion) ? (int32_t)SVAR_GET_DOUBLE(tVersion) : 0;
        const SVar tBuild = AmberLauncher_GetGlobalVariable(pApp->pAppCore, _sLua_MOD_BUILD);
        int32_t dBuild = SVAR_IS_DOUBLE(tBuild) ? (int32_t)SVAR_GET_DOUBLE(tBuild) : 0;
        if (dVersion == pCheck->dModVersion && dBuild == pCheck->dModBuild)
        {
            _UpdateCheck_Result(pApp, dResult);
            if (pCheck->bOfferUpdate && (dResult & UPDATE_CHECK_AVAILABLE) && !(dResult & UPDATE_CHECK_FAILED))
            {
                _UpdateCheck_Destroy(&pApp->pOfferedUpdate);
                pApp->pOfferedUpdate = pCheck;
                pCheck = NULL;
                gui_OnIdle(listener(pApp, _Callback_OfferUpdate, AppGUI));
            }
        }
        else
        {
            _StatusSet(pApp, TXT_STATUS_READY);
        }
    }
    _UpdateCheck_Destroy(&pCheck);
    if (pApp->bExitRequested && pApp->pOperation == NULL && pApp->pDownload == NULL)
    {
        osapp_finish();
    }
}

static void
_ConfigUpdate_Complete(AppGUI *pApp)
{
    pApp->dConfigCheckDeadline = 0;
    if (pApp->eCurrentPanel == CPANEL_AUTOCONFIG && pApp->pWidgets->pConfigIntro != NULL)
    {
        label_text(pApp->pWidgets->pConfigIntro, pApp->sGameText[GAME_TEXT_CONFIG_SUCCESS] ?
            tc(pApp->sGameText[GAME_TEXT_CONFIG_SUCCESS]) : TXT_CONFIGSUCCESS);
        cell_enabled(pApp->pWidgets->pConfigureCell, TRUE);
        window_update(pApp->pWindows->pWindow);
    }
}

static void
_UpdateCheck_Start(AppGUI *pApp)
{
    GUIUpdateCheck *pCheck = heap_new0(GUIUpdateCheck);
    _UpdateCheck_Init(pApp, pCheck);
    pCheck->bOfferUpdate = pApp->bOfferUpdate;
    pCheck->dDeadline = pCheck->bOfferUpdate ? pApp->dConfigCheckDeadline : 0;
    pApp->bOfferUpdate = FALSE;
    pApp->bStartupCheckRunning = TRUE;
    _StatusSet(pApp, TXT_STATUS_CHECKING_UPDATES);
    osapp_task(pCheck, .04f, _UpdateCheck_Main, NULL, _UpdateCheck_End, GUIUpdateCheck);
}

static void
_Callback_StartUpdate(AppGUI *pApp, Event *e)
{
    if (!pApp->bExitRequested && pApp->eCurrentUIEvent == UIEVENT_MODAL_UPDATER &&
        pApp->pWindows->pWindowModal != NULL && pApp->pOperation == NULL)
    {
        _Operation_Start(pApp, GUIOP_UPDATE);
    }
    unref(e);
}

static void
_Callback_OfferUpdate(AppGUI *pApp, Event *e)
{
    uint32_t dResult;

    unref(e);
    if (pApp->bExitRequested || pApp->pOperation != NULL || pApp->pWindows->pWindowModal != NULL ||
        pApp->bPanelPending || pApp->pOfferedUpdate == NULL ||
        pApp->pOfferedUpdate->dGeneration != pApp->dUpdateCheckGeneration ||
        pApp->dStatusGameID != pApp->pAppCore->dActiveGameID)
    {
        _UpdateCheck_Destroy(&pApp->pOfferedUpdate);
        return;
    }
    str_upd(&pApp->pWidgets->pString, gui_text(TXT_CONFIG_UPDATE));
    dResult = _Nappgui_ShowModal(pApp, Panel_GetModalQuestion(pApp), TXT_TITLE_QUESTION);
    if (dResult == MODAL_ACCEPT || dResult == ekGUI_CLOSE_INTRO)
    {
        AmberLauncher_ExecuteLua(pApp->pAppCore, "ModalShowUpdater(true)");
    }
    _UpdateCheck_Destroy(&pApp->pOfferedUpdate);
}

static void
_Operation_DispatchUI(GUIOperation *pOperation, Event *e)
{
    AppGUI *pApp = pOperation->pApp;
    SVarKeyBundle tResult = _ProcessUIEvent(pApp->pAppCore,
        pOperation->eUIEvent, pOperation->pUIArgs, pOperation->dUIArgs);

    bmutex_lock(pOperation->pMutex);
    pOperation->tUIResult     = tResult;
    pOperation->bUIProcessing = FALSE;
    pOperation->bUIReady      = TRUE;
    bmutex_unlock(pOperation->pMutex);
    unref(e);
}

static void
_Operation_Update(GUIOperation *pOperation)
{
    String   *sLog;
    bool_t    bProgressChanged;
    real32_t  fProgress;
    bool_t    bRequest;
    uint64_t  dStart;
    uint32_t  dSeconds = 0;
    uint64_t  dProcessed;
    uint64_t  dTotal;
    String   *sPath;

    bmutex_lock(pOperation->pMutex);
    sLog                         = pOperation->sLog;
    pOperation->sLog             = NULL;
    bProgressChanged             = pOperation->bProgressChanged;
    fProgress                    = pOperation->fProgress;
    dStart                       = pOperation->dDownloadStart;
    dProcessed                   = pOperation->dProcessedBytes;
    dTotal                       = pOperation->dTotalBytes;
    sPath                        = pOperation->sPendingPath;
    pOperation->sPendingPath     = NULL;
    pOperation->bProgressChanged = FALSE;
    bRequest                     = pOperation->bUIWaiting && !pOperation->bUIProcessing && !pOperation->bUIReady;
    if (bRequest)
    {
        pOperation->bUIProcessing = TRUE;
    }
    bmutex_unlock(pOperation->pMutex);

    if (sLog != NULL)
    {
        if (pOperation->pTextView != NULL)
        {
            textview_printf(pOperation->pTextView, "%s", tc(sLog));
            textview_scroll_caret(pOperation->pTextView);
        }
        str_destroy(&sLog);
    }
    if (bProgressChanged && pOperation->pProgress != NULL)
    {
        progress_value(pOperation->pProgress, fProgress);
    }
    if (dStart != 0)
    {
        uint64_t dNow = btime_now();

        if (dNow > dStart)
        {
            dSeconds = (uint32_t)((dNow - dStart) / 1000000);
        }
    }
    if (pOperation->pFileBytes != NULL && (bProgressChanged || dSeconds != pOperation->dDisplayedSeconds))
    {
        double  dUnit  = dTotal < 1000000 ? 1000. : 1000000.;
        String *sBytes = str_printf("(%.1f / %.1f %s)", (double)dProcessed / dUnit,
            (double)dTotal / dUnit, dUnit == 1000. ? "KB" : "MB");

        if (sPath != NULL)
        {
            label_text(pOperation->pFilePath, str_filename(tc(sPath)));
        }
        if (dStart != 0)
        {
            String *sTimed = str_printf("%02u:%02u  %s", dSeconds / 60, dSeconds % 60, tc(sBytes));

            str_destroy(&sBytes);
            sBytes = sTimed;
        }
        pOperation->dDisplayedSeconds = dSeconds;
        label_text(pOperation->pFileBytes, tc(sBytes));
        str_destroy(&sBytes);
    }
    str_destopt(&sPath);
    if (bRequest)
    {
        /* Keep nested modal loops outside the task scheduler's timer callback. */
        gui_OnIdle(listener(pOperation, _Operation_DispatchUI, GUIOperation));
    }
}

static uint32_t
_Operation_Main(GUIOperation *pOperation)
{
    AppGUI *pApp = pOperation->pApp;

    switch (pOperation->eType)
    {
        case GUIOP_CONFIGURE:
            AmberLauncher_ExecuteLua(pApp->pAppCore, pOperation->bRestore ?
                "RESTORE_BACKUP = true" : "RESTORE_BACKUP = false");
            AmberLauncher_ConfigureStart(pApp->pAppCore);
            return 1;
        case GUIOP_UNINSTALL:
        case GUIOP_SWITCH_GAME:
            AmberLauncher_ExecuteLua(pApp->pAppCore, tc(pOperation->sCommand));
            str_destroy(&pOperation->sCommand);
            return 1;
        case GUIOP_SETTINGS:
            AmberLauncher_ProcessUISideButton(pApp->pAppCore, CSIDEBUTTON_SETTINGS);
            return 1;
        case GUIOP_MODS:
            AmberLauncher_ProcessUISideButton(pApp->pAppCore, CSIDEBUTTON_MODS);
            return 1;
        case GUIOP_UPDATE:
            return _AutoUpdate_Run(pApp, TRUE, FALSE, pOperation->pAcceptedUpdate);
        case GUIOP_CHECK_UPDATES:
            return _AutoUpdate_Run(pApp, FALSE, FALSE, NULL);
        default:
            return 0;
    }
}

static void
_Operation_Controls(AppGUI *pApp, bool_t bEnabled)
{
    cell_enabled(layout_cell(pApp->pWindows->pLayoutWindow, 0, 0), bEnabled);
    if (pApp->pWidgets->pUILanguageCell != NULL)
    {
        cell_enabled(pApp->pWidgets->pUILanguageCell, bEnabled);
    }
    if (pApp->pWidgets->pConfigureCell != NULL)
    {
        cell_enabled(pApp->pWidgets->pConfigureCell, bEnabled);
    }
    if (pApp->pWidgets->pPlayCell != NULL)
    {
        cell_enabled(pApp->pWidgets->pPlayCell, bEnabled);
    }
    if (pApp->pWidgets->pUpdateCell != NULL)
    {
        bool_t bStop = !bEnabled && pApp->pOperation->eType == GUIOP_UPDATE;
        cell_enabled(pApp->pWidgets->pUpdateCell, bEnabled);
        cell_enabled(pApp->pWidgets->pUpdateCheckCell, bEnabled);
        button_text(cell_button(pApp->pWidgets->pUpdateCancelCell), bStop ? TXT_BTN_STOP : TXT_BTN_CANCEL);
        cell_enabled(pApp->pWidgets->pUpdateCancelCell, bEnabled || bStop);
    }
}

static void
_Callback_UpdateSuccess(AppGUI *pApp, Event *e)
{
    unref(e);
    if (!pApp->bExitRequested && pApp->bUpdaterCompleted &&
        pApp->eCurrentUIEvent == UIEVENT_MODAL_UPDATER && pApp->pOperation == NULL)
    {
        String *sCommand = str_printf("AL_ShowUpdateSuccess(%s, %s, false)",
            pApp->bUpdaterModSkipped ? "true" : "false",
            pApp->bUpdaterLauncherUpdated ? "true" : "false");
        AmberLauncher_ExecuteLua(pApp->pAppCore, tc(sCommand));
        str_destroy(&sCommand);
    }
}

static void
_Operation_End(GUIOperation *pOperation, const uint32_t dResult)
{
    AppGUI *pApp = pOperation->pApp;

    _Operation_Update(pOperation);
    if (pOperation->eType == GUIOP_UPDATE && pOperation->bCancelled)
    {
        progress_value(pOperation->pProgress, 0.f);
        textview_printf(pOperation->pTextView, "[Updater] Update stopped.\n");
        textview_scroll_caret(pOperation->pTextView);
    }
    _Operation_Controls(pApp, TRUE);
    pApp->pOperation = NULL;
    if (pOperation->sPreviousStatus != NULL)
    {
        _StatusSet(pApp, tc(pOperation->sPreviousStatus));
        str_destroy(&pOperation->sPreviousStatus);
    }
    if (pOperation->eType == GUIOP_UNINSTALL && !pApp->bPanelPending)
    {
        /* A Lua error must never leave an active Uninstall button. */
        GUIThread_SchedulePanelSet(pApp, CPANEL_UNINSTALL, FLAG_PANEL_STATE_END | FLAG_PANEL_FAILED);
    }
    else if (pOperation->eType == GUIOP_CHECK_UPDATES)
    {
        _UpdateCheck_Result(pApp, dResult);
    }
    else if (pOperation->eType == GUIOP_UPDATE && (dResult != 0 || pApp->bExitRequested))
    {
        if (dResult != 0)
        {
            _UpdateCheck_Result(pApp, pApp->bUpdaterModSkipped ? UPDATE_CHECK_PARTIAL : 0);
        }
        if (pApp->bExitRequested || pApp->bUpdaterAutoConfig)
        {
            pApp->pWidgets->pTextView = NULL;
            window_stop_modal(pOperation->pWindow, pApp->bExitRequested ? MODAL_CANCEL : MODAL_UPDATE_APP);
        }
        else
        {
            pApp->bUpdaterCompleted = TRUE;
            if (pApp->bUpdaterLauncherUpdated)
            {
                cell_enabled(pApp->pWidgets->pUpdateCell, FALSE);
                cell_enabled(pApp->pWidgets->pUpdateCheckCell, FALSE);
            }
            /* NAppGUI removes the finished task after this callback returns.
             * Opening a modal here can re-enter the same task on Windows. */
            gui_OnIdle(listener(pApp, _Callback_UpdateSuccess, AppGUI));
        }
    }
    _UpdateCheck_Destroy(&pOperation->pAcceptedUpdate);
    bmutex_close(&pOperation->pMutex);
    heap_delete(&pOperation, GUIOperation);
    if (pApp->bExitRequested && !pApp->bStartupCheckRunning && pApp->pDownload == NULL)
    {
        osapp_finish();
    }
}

static bool_t
_Operation_Start(AppGUI *pApp, EGUIOperation eType)
{
    GUIOperation *pOperation;
    bool_t bWizard = eType == GUIOP_CONFIGURE || eType == GUIOP_UNINSTALL;

    if (pApp->pOperation != NULL || pApp->pDownload != NULL || pApp->bExitRequested)
    {
        return FALSE;
    }
    if (bWizard)
    {
        pApp->dConfigCheckDeadline = 0;
        if (pApp->bOfferUpdate)
        {
            pApp->bCheckUpdates = FALSE;
            pApp->bOfferUpdate = FALSE;
        }
    }
    pOperation = heap_new0(GUIOperation);
    /* Transfer ownership once. Manual retries always perform a fresh check. */
    if (eType == GUIOP_UPDATE && pApp->bUpdaterAutoConfig && pApp->pOfferedUpdate != NULL &&
        pApp->pOfferedUpdate->dGeneration == pApp->dUpdateCheckGeneration &&
        pApp->pOfferedUpdate->dGameID == pApp->pAppCore->dActiveGameID)
    {
        pOperation->pAcceptedUpdate = pApp->pOfferedUpdate;
        pApp->pOfferedUpdate = NULL;
    }
    if (eType == GUIOP_CHECK_UPDATES || eType == GUIOP_UPDATE || bWizard || pApp->bStartupCheckRunning)
    {
        ++pApp->dUpdateCheckGeneration;
        _StatusSet(pApp, eType == GUIOP_CHECK_UPDATES ? TXT_STATUS_CHECKING_UPDATES : TXT_STATUS_READY);
    }
    pOperation->pApp      = pApp;
    pOperation->pMutex    = bmutex_create();
    pOperation->eType     = eType;
    pOperation->pWindow   = pApp->pWindows->pWindowModal;
    pOperation->pTextView = eType == GUIOP_CHECK_UPDATES && pOperation->pWindow == NULL ?
        NULL : pApp->pWidgets->pTextView;
    pOperation->pProgress = eType == GUIOP_UPDATE || bWizard ?
        pApp->pWidgets->pProgressbar : NULL;
    if (pOperation->pProgress != NULL)
    {
        progress_value(pOperation->pProgress, 0.f);
    }
    if (eType == GUIOP_CONFIGURE && pApp->bBackupAvailable && pApp->pWidgets->pRestoreCheck != NULL)
        pOperation->bRestore = button_get_state(pApp->pWidgets->pRestoreCheck) == ekGUI_ON;
    if (eType == GUIOP_UNINSTALL)
    {
        unsigned int i;
        char choices[MAX_OPT_CHOICES + 1] = {0};
        textview_clear(pOperation->pTextView);
        for (i = 0; i < pApp->dBackupCount; ++i)
            choices[i] = button_get_state(pApp->pWidgets->pBackupChecks[i]) == ekGUI_ON ? '1' : '0';
        pOperation->sCommand = str_printf("OnUninstall('%s')", choices);
    }
    else if (eType == GUIOP_SWITCH_GAME)
    {
        unsigned int i = popup_get_selected(pApp->pWidgets->pGamePopup);
        pOperation->sCommand = str_printf("OnUninstallGame(%u)", i < pApp->dInstalledCount ?
            pApp->dInstalledGames[i] + 1 : 0);
    }
    if (eType == GUIOP_UPDATE)
    {
        pOperation->pFilePath  = pApp->pWidgets->pFilePath;
        pOperation->pFileBytes = pApp->pWidgets->pFileBytes;
    }
    pApp->pOperation      = pOperation;
    _Operation_Controls(pApp, FALSE);
    osapp_task(pOperation, .04f, _Operation_Main, _Operation_Update, _Operation_End, GUIOperation);
    return TRUE;
}

static SVarKeyBundle
_Operation_UIRequest(GUIOperation *pOperation, EUIEventType eEvent,
    const SVar *pArgs, unsigned int dNumArgs)
{
    SVarKeyBundle tResult;

    /* The worker retains the arguments until the GUI returns a response. */
    bmutex_lock(pOperation->pMutex);
    pOperation->eUIEvent   = eEvent;
    pOperation->pUIArgs    = pArgs;
    pOperation->dUIArgs    = dNumArgs;
    pOperation->bUIWaiting = TRUE;
    bmutex_unlock(pOperation->pMutex);
    for (;;)
    {
        bmutex_lock(pOperation->pMutex);
        if (pOperation->bUIReady)
        {
            tResult                   = pOperation->tUIResult;
            pOperation->bUIReady      = FALSE;
            pOperation->bUIWaiting    = FALSE;
            bmutex_unlock(pOperation->pMutex);
            return tResult;
        }
        bmutex_unlock(pOperation->pMutex);
        bthread_sleep(10);
    }
}

static void
_Operation_SetProgress(GUIOperation *pOperation, real32_t fProgress)
{
    if (pOperation != NULL)
    {
        bmutex_lock(pOperation->pMutex);
        pOperation->fProgress = fProgress;
        pOperation->bProgressChanged = TRUE;
        bmutex_unlock(pOperation->pMutex);
    }
}

static bool_t
_Operation_Cancelled(GUIOperation *pOperation)
{
    bool_t bCancelled = FALSE;
    if (pOperation != NULL)
    {
        bmutex_lock(pOperation->pMutex);
        bCancelled = pOperation->bCancelled;
        bmutex_unlock(pOperation->pMutex);
    }
    return bCancelled;
}

static void
_Operation_Log(GUIOperation *pOperation, const char *sText)
{
    if (pOperation != NULL)
    {
        bmutex_lock(pOperation->pMutex);
        if (pOperation->sLog == NULL)
        {
            pOperation->sLog = str_c(sText);
        }
        else
        {
            str_cat(&pOperation->sLog, sText);
        }
        if (sText[0] != '\0' && sText[strlen(sText) - 1] != '\n')
        {
            str_cat(&pOperation->sLog, "\n");
        }
        bmutex_unlock(pOperation->pMutex);
    }
}

static void
_Transfer_Log(AppGUI *pApp, GUIOperation *pOutput, const char *sFormat, ...)
{
    char sBuffer[AL_PRINTF_BUFFER_SIZE];
    va_list args;
    va_start(args, sFormat);
    bstd_vsprintf(sBuffer, sizeof(sBuffer), sFormat, args);
    va_end(args);
    _al_printf(pApp, "%s", sBuffer);
    if (pOutput != NULL)
    {
        _Operation_Log(pOutput, sBuffer);
    }
}

static void
_Operation_Progress(AppGUI *pApp, real32_t fProgress)
{
    GUIOperation *pOperation = pApp->pOperation;

    if (bthread_current_id() == pApp->dGUIThreadID)
    {
        if (pApp->pWidgets->pProgressbar != NULL)
        {
            progress_value(pApp->pWidgets->pProgressbar, fProgress);
        }
        return;
    }
    _Operation_SetProgress(pOperation, fProgress);
}

bool_t
GUIThread_SchedulePanelSet(AppGUI *pApp, EPanelType eType, FPanelFlags dFlags)
{
    cassert(bthread_current_id() == pApp->dGUIThreadID);
    pApp->ePendingPanel      = eType;
    pApp->dPendingPanelFlags = dFlags;
    pApp->bPanelPending      = TRUE;
    return TRUE;
}

static void
_Nappgui_Update(AppGUI *pApp, const real64_t prtime, const real64_t crtime)
{
    /* A startup modal can dispatch timer ticks before NAppGUI stores
       the AppGUI returned by _Nappgui_Start. */
    if (pApp == NULL)
        return;

    if (pApp->pActiveOptions != NULL)
    {
        _Options_Update(pApp->pActiveOptions);
    }
    else if (pApp->pWidgets->pModsAccept != NULL)
    {
        _Mods_Update(pApp);
    }
    if (pApp->dStatusGameID != pApp->pAppCore->dActiveGameID)
    {
        pApp->bCheckUpdates = pApp->pAppCore->dActiveGameID != 0 && _UpdateCheck_Enabled(pApp);
        pApp->bOfferUpdate = FALSE;
        pApp->dConfigCheckDeadline = 0;
        pApp->dStatusGameID = pApp->pAppCore->dActiveGameID;
        ++pApp->dUpdateCheckGeneration;
        _StatusSet(pApp, TXT_STATUS_READY);
        _UpdateCheck_Icon(pApp, FALSE);
    }
    if (AmberLauncher_PollGameLaunches(pApp->pAppCore, crtime) &&
        !pApp->bExitRequested && !pApp->pAppCore->bLaunchError)
    {
        _ProcessUIEvent(pApp->pAppCore, UIEVENT_EXITAPP, NULL, 0);
    }
    if (!pApp->bExitRequested && pApp->pOperation == NULL)
    {
        if (pApp->dConfigCheckDeadline != 0 && btime_now() >= pApp->dConfigCheckDeadline)
        {
            _ConfigUpdate_Complete(pApp);
            pApp->bCheckUpdates = FALSE;
            pApp->bOfferUpdate = FALSE;
            ++pApp->dUpdateCheckGeneration;
            _StatusSet(pApp, TXT_STATUS_READY);
            _al_printf(pApp, "[Updater] Configuration update check timed out.\n");
        }
        if (pApp->pAppCore->bLaunchError && pApp->pWindows->pWindowModal == NULL)
        {
            unsigned long dExitCode = pApp->pAppCore->dLaunchExitCode;
            str_destopt(&pApp->pWidgets->pString);
            pApp->pWidgets->pString = dExitCode ?
                str_printf(gui_text(TXT_ERROR_LAUNCH_EXIT), dExitCode) : str_c(gui_text(TXT_ERROR_LAUNCH));
            _Nappgui_ShowModal(pApp, _Panel_GetLaunchError(pApp), TXT_TITLE_ERROR);
            pApp->pAppCore->bLaunchError = CFALSE;
        }
        if (pApp->bPanelPending)
        {
            EPanelType ePanel = pApp->ePendingPanel;
            pApp->bPanelPending = FALSE;
            Panel_Set(pApp, ePanel, pApp->dPendingPanelFlags);
        }
        /* Setup schedules its own check once the installed version is known. */
        if (pApp->bCheckUpdates && (pApp->eCurrentPanel != CPANEL_AUTOCONFIG || pApp->bOfferUpdate) &&
            !pApp->bStartupCheckRunning && pApp->pWindows->pWindowModal == NULL)
        {
            pApp->bCheckUpdates = FALSE;
            _UpdateCheck_Start(pApp);
        }
    }
    unref(prtime);
}

/******************************************************************************
 * STATIC DEFINITIONS
 ******************************************************************************/
#ifdef _WIN32
static void
_Win32_SetupConsole(void)
{
    if (AttachConsole(ATTACH_PARENT_PROCESS))
    {
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
        freopen("CONIN$", "r", stdin);

        setvbuf(stdout, NULL, _IONBF, 0);
    }
}
#endif

static void
_al_printf(AppGUI *pApp, const char* fmt, ...)
{
    char buffer[AL_PRINTF_BUFFER_SIZE];
    va_list args;

    va_start(args, fmt);
    bstd_vsprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    fputs(buffer, stdout);
    if (pApp == NULL)
    {
        return;
    }

    if (bthread_current_id() != pApp->dGUIThreadID)
    {
        _Operation_Log(pApp->pOperation, buffer);
        return;
    }

    cassert_no_null(pApp);
    cassert_no_null(pApp->pWidgets);

    if (pApp->pWidgets->pTextView)
    {
        textview_printf(pApp->pWidgets->pTextView, "%s\n", buffer);
        textview_scroll_caret(pApp->pWidgets->pTextView);
    }
    if (pApp->pDebugData->pConsoleTextView != NULL)
    {
        textview_printf(pApp->pDebugData->pConsoleTextView, "%s\n", buffer);
        textview_scroll_caret(pApp->pDebugData->pConsoleTextView);
    }
}

static void
_Callback_Log(AppCore *pAppCore, const char *sMessage)
{
    _al_printf((AppGUI*)pAppCore->pOwner, "%s", sMessage);
}

static void
_window_center(Window *pWindow)
{
    S2Df tScreenSize;
    S2Df tWindowSize;
    V2Df tScreenPos;
    V2Df tWindowPos;
    V2Df tCenterPos;

    tScreenSize = gui_resolution();
    tWindowSize = window_get_size(pWindow);

    tScreenPos = v2df(tScreenSize.width, tScreenSize.height);
    tWindowPos = v2df(tWindowSize.width, tWindowSize.height);

    tScreenPos = v2d_mulf(&tScreenPos, 0.5f);
    tWindowPos = v2d_mulf(&tWindowPos, 0.5f);
    tCenterPos = v2d_subf(&tScreenPos, &tWindowPos);

    window_origin(pWindow, tCenterPos);
}

static void
_TitleImage_Set(AppGUI *pApp)
{
    const SVar tRoot = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "LAUNCHER_PATH");
    const SVar tID   = AmberLauncher_GetGlobalVariable(pApp->pAppCore, "GAME_MOD_ID_NAME");
    Image     *pImage = NULL;

    if (pApp->pWidgets->pTitleImage == NULL)
    {
        return;
    }
    if (SVAR_IS_CONSTCHAR(tRoot) && SVAR_IS_CONSTCHAR(tID))
    {
        String *sPath = str_printf("%s/Data/Launcher/Assets/title_%s.jpg", SVAR_GET_CONSTCHAR(tRoot), SVAR_GET_CONSTCHAR(tID));
        if (hfile_exists(tc(sPath), NULL))
        {
            pImage = image_from_file(tc(sPath), NULL);
        }
        str_destroy(&sPath);
    }
    imageview_image(pApp->pWidgets->pTitleImage, pImage ? pImage : (const Image*)TITLE_JPG);
    if (pImage != NULL)
    {
        image_destroy(&pImage);
    }
}

static Panel*
_Panel_GetRoot(AppGUI *pApp)
{
    Panel       *pPanelMain         = panel_create();
    Panel       *pPanelExt          = panel_create();
    Layout      *pLayoutRoot        = layout_create(1,2);
    Layout      *pLayoutStatus      = layout_create(2,1);
    Layout      *pLayoutCore        = layout_create(2,1);
    Layout      *pLayoutMain        = layout_create(1,2);
    Layout      *pLayoutButtons     = layout_create(1,3);
    Layout      *pLayoutButtonsTop  = layout_create(1,4);
    Layout      *pLayoutButtonsBot  = layout_create(1,4);
    Layout      *pLayoutImage       = layout_create(1,1);
    Layout      *pLayoutExt         = layout_create(1,1);
    ImageView   *pImageView         = imageview_create();
    Button      *pButtonSettings    = button_flat();
    Button      *pButtonMods        = button_flat();
    Button      *pButtonTools       = button_flat();
    Button      *pButtonWebHomepage = button_flat();
    Button      *pButtonWebDiscord  = button_flat();
    Button      *pButtonUpdate      = button_flat();
    Label       *pStatus            = label_create();
    Label       *pStatusVersion     = label_create();

    bool_t bUpdateAvailable = FALSE;

    static const real32_t dButtonIconWidth   = ICO_PNG_W + (ICO_PNG_W / 2);
    static const real32_t dButtonIconHeight  = ICO_PNG_H + (ICO_PNG_H / 2);

    pApp->pWindows->pLayoutMain     = pLayoutMain;
    pApp->pWindows->pLayoutWindow   = pLayoutCore;
    pApp->pWindows->pLayoutRoot     = pLayoutRoot;

    /* Buttons */
    button_image(pButtonSettings, gui_dark_mode() ?
    (const Image*)ICO_GEAR_DARK_PNG : (const Image*)ICO_GEAR_PNG);
    button_tag(pButtonSettings, CSIDEBUTTON_SETTINGS);
    button_tooltip(pButtonSettings, TXT_TOOLTIP_SETTINGS);
    button_OnClick(pButtonSettings, listener(pApp, _Callback_OnButtonMainWindow, AppGUI) );

    pApp->pWidgets->pModsButton = pButtonMods;
    _Mods_SetIcon(pApp);
    button_tag(pButtonMods, CSIDEBUTTON_MODS);
    button_tooltip(pButtonMods, TXT_TOOLTIP_MODS);
    button_OnClick(pButtonMods, listener(pApp, _Callback_OnButtonMainWindow, AppGUI) );

    button_image(pButtonTools, gui_dark_mode() ?
    (const Image*)ICO_WRENCH_DARK_PNG : (const Image*)ICO_WRENCH_PNG);
    button_tag(pButtonTools, CSIDEBUTTON_TOOLS);
    button_tooltip(pButtonTools, TXT_TOOLTIP_TOOLS);
    button_OnClick(pButtonTools, listener(pApp, _Callback_OnButtonMainWindow, AppGUI) );

    button_image(pButtonWebHomepage, gui_dark_mode() ?
        (const Image*)ICO_WEB_DARK_PNG : (const Image*)ICO_WEB_PNG);
    button_tag(pButtonWebHomepage, CSIDEBUTTON_WEB_HOMEPAGE);
    button_tooltip(pButtonWebHomepage, TXT_TOOLTIP_HOMEPAGE);
    button_OnClick(pButtonWebHomepage, listener(pApp, _Callback_OnButtonMainWindow, AppGUI) );

    button_image(pButtonWebDiscord, gui_dark_mode() ?
        (const Image*)ICO_DISCORD_DARK_PNG : (const Image*)ICO_DISCORD_PNG);
    button_tag(pButtonWebDiscord, CSIDEBUTTON_WEB_DISCORD);
    button_tooltip(pButtonWebDiscord, TXT_TOOLTIP_DISCORD);
    button_OnClick(pButtonWebDiscord, listener(pApp, _Callback_OnButtonMainWindow, AppGUI) );

    if (gui_dark_mode())
    {
        button_image(pButtonUpdate, bUpdateAvailable ?
            (const Image*)ICO_UPDATE_AVAILABLE_DARK_PNG :
            (const Image*)ICO_UPDATE_DARK_PNG);
    }
    else
    {
        button_image(pButtonUpdate, bUpdateAvailable ?
            (const Image*)ICO_UPDATE_AVAILABLE_PNG :
            (const Image*)ICO_UPDATE_PNG);
    }

    pApp->pWidgets->pUpdateButton = pButtonUpdate;
    button_tag(pButtonUpdate, CSIDEBUTTON_UPDATE);
    button_tooltip(pButtonUpdate, TXT_TOOLTIP_UPDATE);
    button_OnClick(pButtonUpdate, listener(pApp, _Callback_OnButtonMainWindow, AppGUI) );

    /* Image: Header */
    imageview_scale(pImageView, ekGUI_SCALE_AUTO);
    imageview_size(pImageView, s2df(TITLE_PNG_W,TITLE_PNG_H));
    pApp->pWidgets->pTitleImage = pImageView;

    /* Layout: Image */
    layout_hsize(pLayoutImage, 0, TITLE_PNG_W);
    layout_vsize(pLayoutImage, 0, TITLE_PNG_H);
    layout_imageview(pLayoutImage, pImageView, 0, 0);
    
    /* Layout: External */
    layout_hsize(pLayoutExt, 0, TITLE_PNG_W);
    layout_halign(pLayoutExt, 0, 0, ekLEFT);
    layout_valign(pLayoutExt, 0, 0, ekTOP);
    panel_layout(pPanelExt, pLayoutExt);

    /* Layout: Buttons Top */
    layout_valign(pLayoutButtonsTop, 0, 0, ekTOP);
    layout_hsize(pLayoutButtonsTop, 0, dButtonIconWidth);

    layout_button(pLayoutButtonsTop, pButtonSettings, 0, 0);
    layout_button(pLayoutButtonsTop, pButtonMods, 0, 1);
    layout_button(pLayoutButtonsTop, pButtonTools, 0, 2);
    unref(dButtonIconHeight);

    /* Layout: Buttons Bottom */
    layout_valign(pLayoutButtonsBot, 0, 0, ekBOTTOM);
    layout_hsize(pLayoutButtonsBot, 0, dButtonIconWidth);
    layout_button(pLayoutButtonsBot, pButtonWebDiscord, 0, 0);
    layout_button(pLayoutButtonsBot, pButtonWebHomepage, 0, 1);
    layout_button(pLayoutButtonsBot, pButtonUpdate, 0, 2);

    /* Layout: Buttons (Main) */
    layout_margin4(pLayoutButtons, 0, 4, 0, 0);
    layout_valign(pLayoutButtons, 0, 0, ekTOP);
    layout_valign(pLayoutButtons, 0, 1, ekJUSTIFY);
    layout_valign(pLayoutButtons, 0, 2, ekBOTTOM);
    layout_layout(pLayoutButtons, pLayoutButtonsTop,0, 0);
    layout_cell(pLayoutButtons, 0, 1);
    layout_vexpand(pLayoutButtons, 1);
    layout_layout(pLayoutButtons, pLayoutButtonsBot,0, 2);

    /* Layout: Main */
    layout_margin(pLayoutMain, 4);
    layout_hsize(pLayoutMain, 0, TITLE_PNG_W);
    layout_vsize(pLayoutMain, 0, TITLE_PNG_H);
    layout_valign(pLayoutMain, 0, 0, ekTOP);
    layout_halign(pLayoutMain, 0, 0, ekJUSTIFY);

    layout_layout(pLayoutMain, pLayoutImage, 0, 0);
    layout_panel(pLayoutMain, pPanelExt, 0, 1);

    /* Layout: Core */
    layout_valign(pLayoutCore, 0, 0, ekJUSTIFY);
    layout_valign(pLayoutCore, 1, 0, ekTOP);
    layout_hsize(pLayoutCore, 0, dButtonIconWidth);
    layout_hsize(pLayoutCore, 1, TITLE_PNG_W);
    layout_layout(pLayoutCore, pLayoutButtons, 0, 0);
    layout_layout(pLayoutCore, pLayoutMain, 1, 0);

    pApp->pWidgets->pStatus        = pStatus;
    pApp->pWidgets->pStatusVersion = pStatusVersion;
    pApp->dStatusGameID            = pApp->pAppCore->dActiveGameID;
    label_text(pStatus, TXT_STATUS_READY);
    label_width(pStatus, 1.f);
    label_trim(pStatus, ekELLIPEND);
    label_size_text(pStatusVersion, "amber-beta v000.000.000 (0000) (00.00.0000)");
    label_align(pStatusVersion, ekRIGHT);
    label_trim(pStatusVersion, ekELLIPEND);
    layout_label(pLayoutStatus, pStatus, 0, 0);
    layout_label(pLayoutStatus, pStatusVersion, 1, 0);
    layout_halign(pLayoutStatus, 0, 0, ekJUSTIFY);
    layout_halign(pLayoutStatus, 1, 0, ekJUSTIFY);
    layout_hmargin(pLayoutStatus, 0, 12.f);
    layout_hexpand(pLayoutStatus, 0);
    layout_layout(pLayoutRoot, pLayoutCore, 0, 0);
    layout_layout(pLayoutRoot, pLayoutStatus, 0, 1);
    layout_halign(pLayoutRoot, 0, 1, ekJUSTIFY);
    layout_vsize(pLayoutRoot, 1, 28.f);
    layout_vexpand(pLayoutRoot, 0);
    cell_padding2(layout_cell(pLayoutRoot, 0, 1), 4.f, 8.f);

    /* Panel: Main */
    panel_layout(pPanelMain, pLayoutRoot);

    /* Center the window using the size of the actual startup panel. */
    if (pApp->bPanelPending && pApp->ePendingPanel == CPANEL_AUTOCONFIG)
    {
        pApp->bPanelPending = FALSE;
        Panel_Set(pApp, CPANEL_AUTOCONFIG, pApp->dPendingPanelFlags);
    }
    else
        Panel_Set(pApp, CPANEL_MAIN, FLAG_PANEL_NONE);

    return pPanelMain;
}

#ifdef __linux__
static void
_SetDesktopName(const char *sAppID)
{
    /* NAppGUI regenerates this entry from the executable name before startup. */
    const char *sName   = "Amber Launcher";
    gchar *sPath        = g_strdup_printf("%s/.local/share/applications/%s.desktop",
                                   g_get_home_dir(), sAppID);
    GKeyFile *pEntry    = g_key_file_new();

    g_set_application_name(sName);
    if (g_key_file_load_from_file(pEntry, sPath,
                                  G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS, NULL))
    {
        g_key_file_set_string(pEntry, G_KEY_FILE_DESKTOP_GROUP, G_KEY_FILE_DESKTOP_KEY_NAME, sName);
        if (!g_key_file_save_to_file(pEntry, sPath, NULL))
            g_warning("Cannot update desktop entry %s", sPath);
    }
    g_key_file_unref(pEntry);
    g_free(sPath);
}
#endif

static void
_UpdateWindowTitle(AppGUI *pApp)
{
    String *sTitle = str_printf("%s - v%s (build %s)", gui_text(TXT_TITLE_LAUNCHER),
                                AL_VERSION_STRING, BUILD_NUMBER);
    window_title(pApp->pWindows->pWindow, tc(sTitle));
    str_destroy(&sTitle);
}

static AppGUI*
_Nappgui_Start(void)
{
    AppGUI *pApp;
    Panel *pPanel;

#ifdef _WIN32
    WCHAR sProbe[64];
    HANDLE hProbe;
    static WCHAR sExecutable[32768];
    DWORD dLength       = GetModuleFileNameW(NULL, sExecutable, 32768);
    WCHAR *pSeparator   = dLength && dLength < 32768 ? wcsrchr(sExecutable, L'\\') : NULL;
    if (pSeparator)
    {
        /* Keep the trailing separator for drive roots. */
        pSeparator[1] = L'\0';
    }
    if (!pSeparator || !SetCurrentDirectoryW(sExecutable))
    {
        MessageBoxW(NULL, L"Cannot access the folder containing AmberLauncher.exe.",
            L"AmberLauncher", MB_OK | MB_ICONERROR);
        exit(EXIT_FAILURE);
    }
    _Win32_SetupConsole();
    swprintf(sProbe, 64, L".al-write-%lu.tmp", GetCurrentProcessId());
    hProbe = CreateFileW(sProbe, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (hProbe == INVALID_HANDLE_VALUE)
    {
        MessageBoxW(NULL, L"Cannot write to the launcher folder. Install Amber Island in a new folder "
            L"using Setup, or extract the portable ZIP to a folder you can modify.",
            L"AmberLauncher", MB_OK | MB_ICONERROR);
        exit(EXIT_FAILURE);
    }
    CloseHandle(hProbe);
#endif

#ifdef __linux__
    const char *sAppID = g_application_get_application_id(g_application_get_default());
    g_set_prgname(sAppID);
    gdk_set_program_class(sAppID);
    _SetDesktopName(sAppID);
#endif

    if (UpdateFiles_EnsureDirectory(AL_LOG_DIR))
    {
        LauncherLog_Start();
    }
    else
    {
        fprintf(stderr, "[Launcher] Cannot create " AL_LOG_DIR ".\n");
    }

    if (hfile_dir(".al-update") || hfile_dir(".al-update-done"))
    {
        if (!UpdateFiles_Lock() || !UpdateFiles_Recover())
        {
            fprintf(stderr, "[Updater] Cannot recover the update. Close other launcher or game instances and retry.\n");
            exit(EXIT_FAILURE);
        }
        UpdateFiles_Unlock();
    }

    /* Core initialization */
    AmberLauncher_PrintDefaultSystemInformation();
    fprintf(stderr, "[Launcher] NAppGUI version: \t%s\n", sewer_nappgui_version(TRUE));
    pApp = heap_new0(AppGUI);
    cassert_no_null(pApp);
    pApp->dGUIThreadID  = bthread_current_id();

    pApp->pAppCore            = AppCore_create();
    AppCore_init(pApp->pAppCore);
    pApp->pAppCore->pOwner    = (void*)pApp;
    pApp->pAppCore->cbUIEvent = _Callback_UIEvent;

    /* Debug */
    pApp->pDebugData     = heap_new0(GUIDebugData);
    cassert_no_null(pApp->pDebugData);

    /* AppGUI ... */
    pApp->pWindows       = heap_new0(AppGUIWindows);
    cassert_no_null(pApp->pWindows);

    pApp->pWidgets       = heap_new0(AppGUIWidgets);
    cassert_no_null(pApp->pWidgets);
    pApp->pAppCore->cbLog = _Callback_Log;

    pApp->pElementSets   = heap_new0(AppGUIElementDB);
    cassert_no_null(pApp->pElementSets);

    pApp->pLocalizations = heap_new0(AppGUILocalization);
    cassert_no_null(pApp->pLocalizations);

    /* AppGUI > AppGUIElementDB */

    pApp->pElementSets->pToolElementArray   = heap_new_n0(MAX_TOOL_ELEMS, GUIToolElement);
    cassert_no_null(pApp->pElementSets->pToolElementArray);

    pApp->pElementSets->pModElementArray    = heap_new_n0(MAX_MOD_ELEMS, GUIModElement);
    cassert_no_null(pApp->pElementSets->pModElementArray);

    /* NappGUI */
    inet_start();
    gui_respack(res_app_respack);
    gui_language("");

    /* Push argc/argv */
    {
        uint32_t    i;
        uint32_t    argc;
        SVar        tArgc;
        SVar        tArgv;
        SVarTable  *pArgvTable;

        argc        = osapp_argc();
        pArgvTable  = _SVar_TableNew(argc);

        for (i = 0; i < argc; ++i)
        {
            char_t      sArgbuf[128];
            char       *sHeapStr;
            size_t      n;
            SVar        tArg;

            osapp_argv(i, sArgbuf, sizeof(sArgbuf));

            n           = strlen(sArgbuf) + 1;
            sHeapStr    = (char_t*)malloc(n);
            assert(IS_VALID(sHeapStr));
            memcpy(sHeapStr, sArgbuf, n);

            SVAR_CONSTCHAR(tArg, sHeapStr);
            _SVar_TableAdd(pArgvTable, NULL, &tArg);
        }

        SVAR_UINT32(tArgc, argc);
        AmberLauncher_SetGlobalVariable(pApp->pAppCore, "_ARGC", &tArgc);

        SVAR_LUATABLE(tArgv, pArgvTable);
        AmberLauncher_SetGlobalVariable(pApp->pAppCore, "_ARGV", &tArgv);

        /* Clean Heap strings */
        for (i = 0; i < (uint32_t)pArgvTable->dCount; ++i)
        {
            SVar *pVar = &pArgvTable->pEntries[i].tValue;

            if (pVar->eType == CTYPE_CONST_CHAR && pVar->uData._constchar != NULL)
            {
                free((void*)pVar->uData._constchar);
                pVar->uData._constchar  = NULL;
                pVar->dSize             = 0;
            }
        }

        free(pArgvTable->pEntries);
        free(pArgvTable);
    }

    /* AmberLauncher */
    AutoUpdate_Init();
    AmberLauncher_Start(pApp->pAppCore);
    if (_tUpdater.pMutex == NULL)
        _AutoUpdate_InitLimiter(pApp);
    pApp->bCheckUpdates = _UpdateCheck_Enabled(pApp);

    /* Main Window */
    pPanel                  = _Panel_GetRoot(pApp);
    pApp->pWindows->pWindow = window_create(
        ekWINDOW_TITLE |
        ekWINDOW_EDGE |
        ekWINDOW_CLOSE |
        ekWINDOW_ESC |
        ekWINDOW_RETURN
    );

    window_hotkey(pApp->pWindows->pWindow, ekKEY_F6, 0,
                  listener(pApp, Callback_OnWindowHotkeyF6, AppGUI));
    window_panel(pApp->pWindows->pWindow, pPanel);
    _UpdateWindowTitle(pApp);
    /* window_origin(pApp->pWindow, v2df(800, 400)); */
    window_OnClose(pApp->pWindows->pWindow,
                   listener(pApp, _Callback_OnCloseMainWindow, AppGUI));
    window_show(pApp->pWindows->pWindow);
    _window_center(pApp->pWindows->pWindow);

    return pApp;
}

static void 
_Nappgui_End(AppGUI **pApp)
{
    size_t i;
    size_t j;

    char sGame[128] = "";
    bool_t bRestart = (*pApp)->bUpdaterLauncherUpdated || (*pApp)->bRestartLauncher;
    if (bRestart && !(*pApp)->bRestartLauncher)
    {
        const SVar tGame = AmberLauncher_GetGlobalVariable((*pApp)->pAppCore, "GAME_MOD_ID_NAME");
        if (SVAR_IS_CONSTCHAR(tGame))
            str_copy_c(sGame, sizeof(sGame), SVAR_GET_CONSTCHAR(tGame));
    }

    /* AppGUI > Tweaker */
    for(i = 0; i < APP_MAX_ELEMENTS; i++)
    {
        GUITweaker *pTweaker = &(*pApp)->tGUITweaker[i];
        str_destopt(&pTweaker->sTag);
        str_destopt(&pTweaker->sTweakerInfo);

        for(j = 0; j < APP_MAX_ELEMENTS; j++)
        {
            str_destopt(&pTweaker->sImageTitle[j]);
            str_destopt(&pTweaker->sImagePath[j]);
        }
    }

    _UpdateCheck_Destroy(&(*pApp)->pOfferedUpdate);
    bmutex_close(&_tUpdater.pMutex);
    str_destopt(&_tUpdater.sCooldownPath);

    /* NappGUI ... */
    inet_finish();

    /* Amber Launcher ... */
    AmberLauncher_End((*pApp)->pAppCore);

    /* AppGUI > Localisation */
    if (IS_VALID((*pApp)->pLocalizations))
    {
        heap_delete(&(*pApp)->pLocalizations, AppGUILocalization);
    }

    /* AppGUI > Element Sets */
    if (IS_VALID((*pApp)->pElementSets))
    {
        /* Tools */
        for (i = 0; i < MAX_TOOL_ELEMS; ++i)
        {
            GUIToolElement *pElem = &(*pApp)->pElementSets->pToolElementArray[i];

            str_destopt(&pElem->sIcon);
            str_destopt(&pElem->sIconDark);
            str_destopt(&pElem->sTitle);
            str_destopt(&pElem->sDescription);
        }
        heap_delete_n(&(*pApp)->pElementSets->pToolElementArray, MAX_TOOL_ELEMS, GUIToolElement);
        (*pApp)->pElementSets->pToolElementArray = NULL;

        /* Mods */
        _Mods_Clear(*pApp);
        heap_delete_n(&(*pApp)->pElementSets->pModElementArray, MAX_MOD_ELEMS, GUIModElement);
        (*pApp)->pElementSets->pModElementArray = NULL;

        /* DB */
        heap_delete(&(*pApp)->pElementSets, AppGUIElementDB);
    }

    /* AppGUI > Widgets */
    if (IS_VALID((*pApp)->pWidgets))
    {
        str_destopt(&(*pApp)->pWidgets->pString);
        heap_delete(&(*pApp)->pWidgets, AppGUIWidgets);
    }

    /* AppGUI > Windows */
    if (IS_VALID((*pApp)->pWindows))
    {
        if ((*pApp)->pWindows->pWindowModal)
        {
            window_destroy(&(*pApp)->pWindows->pWindowModal);
        }
        window_destroy(&(*pApp)->pWindows->pWindow);

        heap_delete(&(*pApp)->pWindows, AppGUIWindows);
    }

    /* Debug Data */
    str_destopt(&(*pApp)->pDebugData->sInputString);
    heap_delete(&(*pApp)->pDebugData, GUIDebugData);
    (*pApp)->pDebugData = NULL;

    str_destopt(&(*pApp)->sUILanguage);
    str_destopt(&(*pApp)->tUILanguage.sTitle);
    str_destopt(&(*pApp)->tUILanguage.sTooltip);
    str_destopt(&(*pApp)->tUIGame.sTitle);
    str_destopt(&(*pApp)->tUIGame.sTooltip);
    str_destopt(&(*pApp)->sRestoreTitle);
    for (i = 0; i < MAX_OPT_CHOICES; ++i)
    {
        str_destopt(&(*pApp)->tUILanguage.sOptTitle[i]);
        str_destopt(&(*pApp)->tUIGame.sOptTitle[i]);
        str_destopt(&(*pApp)->sBackupLabels[i]);
    }
    for (i = 0; i < GAME_TEXT_MAX; ++i)
    {
        str_destopt(&(*pApp)->sGameText[i]);
    }

    /* Finalize */
    AppCore_free(&(*pApp)->pAppCore);
    heap_delete(pApp, AppGUI);
    LauncherLog_Finish(_tUpdater.bUpdateFailed);
    if (bRestart)
        UpdateFiles_Restart(sGame);
}

static uint32_t
_Nappgui_ShowModal( AppGUI *pApp, Panel *pPanel, const char* sTitle)
{
    uint32_t dRet;
    Window  *pParent      = pApp->pWindows->pWindowModal;
    Panel   *pParentPanel = pApp->pWindows->pPanelModal;

    pApp->pWindows->pWindowModal = window_create(
        ekWINDOW_STD | ekWINDOW_CLOSE | ekWINDOW_ESC | ekWINDOW_RETURN);
    pApp->pWindows->pPanelModal = pPanel;

    window_panel(pApp->pWindows->pWindowModal, pPanel);
    window_title(pApp->pWindows->pWindowModal, sTitle);
    window_OnClose(pApp->pWindows->pWindowModal,
                   listener(pApp, _Callback_OnCloseModalWindow, AppGUI));
    _window_center(pApp->pWindows->pWindowModal);
    dRet = window_modal(pApp->pWindows->pWindowModal, pParent ? pParent : pApp->pWindows->pWindow);
    window_destroy(&pApp->pWindows->pWindowModal);
    pApp->pWindows->pWindowModal = pParent;
    pApp->pWindows->pPanelModal  = pParentPanel;

    return dRet;
}

/******************************************************************************
 * STATIC CALLBACK DEFINITIONS
 ******************************************************************************/

static void
_Callback_OnButtonMainWindow(AppGUI* pApp, Event* e)
{
    Button *pButton     = event_sender(e, Button);
    ESidebarButton dTag = (ESidebarButton)button_get_tag(pButton);
    bool_t bVarRet;

    if (pApp->pOperation != NULL)
    {
        return;
    }

    if (dTag == CSIDEBUTTON_MODS || dTag == CSIDEBUTTON_SETTINGS)
    {
        _Operation_Start(pApp, dTag == CSIDEBUTTON_MODS ? GUIOP_MODS : GUIOP_SETTINGS);
        return;
    }
    bVarRet = (bool_t)AmberLauncher_ProcessUISideButton(pApp->pAppCore, dTag);
    if (bVarRet == FALSE)
    {
        return;
    }

    switch(dTag)
    {
        case CSIDEBUTTON_MAIN:
            Panel_Set(pApp, CPANEL_MAIN, FLAG_PANEL_NONE);
            break;
        case CSIDEBUTTON_MODS:
            break;
        case CSIDEBUTTON_SETTINGS:
            break;
        case CSIDEBUTTON_TOOLS:
            break;
        case CSIDEBUTTON_UPDATE:
            break;
        case CSIDEBUTTON_WEB_HOMEPAGE:
            osapp_open_url("https://mightandmagicmod.com");
            break;
        case CSIDEBUTTON_WEB_DISCORD:
            osapp_open_url("https://discord.gg/MhmZGrGxV4");
            break;
        case CSIDEBUTTON_NULL:
        case CSIDEBUTTON_MAX:
        default:
            break;
    }
}

static void 
_Callback_OnCloseMainWindow(AppGUI *pApp, Event *e)
{
    const EvWinClose *p = event_params(e, EvWinClose);

    if (pApp->pOperation != NULL || pApp->pDownload != NULL)
    {
        bool_t *pResult = event_result(e, bool_t);
        *pResult = FALSE;
        return;
    }
    cassert_no_null(pApp);

    switch (p->origin)
    {
        case ekGUI_CLOSE_ESC:
        case ekGUI_CLOSE_INTRO:
        case ekGUI_CLOSE_BUTTON:
        case ekGUI_CLOSE_DEACT:
        default:
            pApp->bExitRequested = TRUE;
            if (pApp->bStartupCheckRunning)
            {
                bool_t *pResult = event_result(e, bool_t);
                *pResult = FALSE;
                window_hide(pApp->pWindows->pWindow);
                return;
            }
            osapp_finish();
            break;
    }
}

static void 
_Callback_OnCloseModalWindow(AppGUI *pApp, Event *e)
{
    const EvWinClose *p = event_params(e, EvWinClose);
    bool_t *pResult     = event_result(e, bool_t);
    cassert_no_null(pApp);

    if (event_sender(e, Window) != pApp->pWindows->pWindowModal)
    {
        *pResult = FALSE;
        return;
    }
    if (pApp->pDownload != NULL && !pApp->pDownload->bDone &&
        (pApp->pDownload->tOperation.pWindow == NULL ||
         event_sender(e, Window) == pApp->pDownload->tOperation.pWindow))
    {
        if (p->origin == ekGUI_CLOSE_ESC || p->origin == ekGUI_CLOSE_BUTTON)
        {
            _Download_Cancel(pApp->pDownload);
        }
        *pResult = FALSE;
        return;
    }
    if (pApp->pOperation != NULL &&
        pApp->pWindows->pWindowModal == pApp->pOperation->pWindow)
    {
        *pResult = FALSE;
        return;
    }
    switch (p->origin)
    {
        case ekGUI_CLOSE_ESC:
        case ekGUI_CLOSE_BUTTON:

            if (pApp->eCurrentUIEvent == UIEVENT_MODAL_UPDATER)
            {
                pApp->pWidgets->pTextView = NULL;
            }
            break;

        case ekGUI_CLOSE_INTRO:

            if (pApp->eCurrentUIEvent == UIEVENT_DEBUG)
            {
                *pResult = FALSE; /* prevents from closing window */

                Callback_OnButtonModalDebug(pApp, e);
                return;
            }
            break;
            
        case ekGUI_CLOSE_DEACT:
        default:
            *pResult = FALSE; /* prevents from closing window */
            break;
    }
}

static SVarTable*
_SVar_TableNew(size_t dInitialCap)
{
    SVarTable *pTable = (SVarTable*)calloc(1, sizeof(SVarTable));
    assert(IS_VALID(pTable));
    pTable->dLuaRef  = SVAR_LUA_REF_NONE;
    pTable->pEntries = (SVarTableEntry*)calloc(dInitialCap ? dInitialCap : 1, sizeof(SVarTableEntry));
    assert(IS_VALID(pTable->pEntries));
    return pTable;
}

static void
_SVar_TableAdd(SVarTable *pTable, const char *sKey, const SVar *pVal)
{
    if (sKey != NULL)
    {
        _SVar_String(&pTable->pEntries[pTable->dCount].tKey, sKey);
    }
    else
    {
        SVAR_NULL(pTable->pEntries[pTable->dCount].tKey);
    }
    pTable->pEntries[pTable->dCount].tValue = *pVal;
    ++pTable->dCount;
}

static SVarKeyBundle
_Callback_UIEvent(AppCore *pAppCore, uint32 dEventID,
    const SVar *pUserData, const unsigned int dNumArgs)
{
    AppGUI            *pApp       = (AppGUI*)pAppCore->pOwner;
    const EUIEventType eEventType = (EUIEventType)dEventID;
    SVarKeyBundle      tResult;

    SVARKEYB_INIT(tResult);
    if (eEventType == UIEVENT_PROGRESS)
    {
        bool_t bValid = pUserData != NULL && dNumArgs > 0 && SVAR_IS_DOUBLE(pUserData[0]) &&
            pApp->pOperation != NULL && (pApp->pOperation->eType == GUIOP_CONFIGURE ||
            pApp->pOperation->eType == GUIOP_UNINSTALL);
        if (bValid)
        {
            double fProgress = SVAR_GET_DOUBLE(pUserData[0]);
            bValid = fProgress >= 0 && fProgress <= 1;
            if (bValid)
            {
                _Operation_Progress(pApp, (real32_t)fProgress);
            }
        }
        SVARKEYB_BOOL(tResult, "status", bValid);
        return tResult;
    }
    if (eEventType == UIEVENT_PRINT)
    {
        bool_t bValid = pUserData != NULL && dNumArgs > 0 && SVAR_IS_CONSTCHAR(pUserData[0]);
        if (bValid)
        {
            _al_printf(pApp, "%s\n", SVAR_GET_CONSTCHAR(pUserData[0]));
        }
        SVARKEYB_BOOL(tResult, "status", bValid);
        return tResult;
    }
    if (bthread_current_id() != pApp->dGUIThreadID)
    {
        if (pApp->pOperation == NULL || eEventType == UIEVENT_DEBUG ||
            eEventType == UIEVENT_PLAY || eEventType == UIEVENT_MODAL_CLOSE ||
            eEventType == UIEVENT_MODAL_TOOLS ||
            eEventType == UIEVENT_MODAL_UPDATER)
        {
            SVARKEYB_BOOL(tResult, "status", CFALSE);
            return tResult;
        }
        return _Operation_UIRequest(pApp->pOperation, eEventType, pUserData, dNumArgs);
    }
    return _ProcessUIEvent(pAppCore, eEventType, pUserData, dNumArgs);
}

static SVarKeyBundle
_ProcessUIEvent(
    AppCore *pAppCore,
    EUIEventType eEventType,
    const SVar *pUserData,
    const unsigned int dNumArgs)
{
    AppGUI *pApp;
    SVarKeyBundle tRetVal;
    uint32_t dModalRetVal;
    const char *sStatusKey = "status";
    EUIEventType ePreviousEvent;

    SVARKEYB_INIT(tRetVal);

    assert(IS_VALID(pAppCore));
    pApp = (AppGUI*)pAppCore->pOwner;

    assert(eEventType >= 0);

    #ifdef __DEBUG__
    if (eEventType < UIEVENT_MAX)
    {
        _al_printf(pApp,"[Launcher] UI EVENT: %s\n", EUIEventTypeStrings[eEventType]);
    }
    #endif

    if (pApp->pWidgets->pString)
    {
        str_destroy(&pApp->pWidgets->pString);
    }

    cassert(bthread_current_id() == pApp->dGUIThreadID);
    ePreviousEvent = pApp->eCurrentUIEvent;
    pApp->eCurrentUIEvent = eEventType;

    switch(eEventType)
    {
        case UIEVENT_NULL:
        case UIEVENT_PROGRESS:
            break;
        case UIEVENT_MODAL_CLOSE:
            window_stop_modal(pApp->pWindows->pWindowModal, ekGUI_CLOSE_ESC);
            break;
        case UIEVENT_DEBUG:
            {
                TextView *pConsoleTextView = pApp->pDebugData->pConsoleTextView;
                Edit     *pConsoleInput    = pApp->pDebugData->pConsoleInput;
                _Nappgui_ShowModal
                (
                    pApp,
                    Panel_GetModalDebug(pApp),
                    TXT_TITLE_DEBUG
                );
                pApp->pDebugData->pConsoleTextView = pConsoleTextView;
                pApp->pDebugData->pConsoleInput    = pConsoleInput;
            }
            break;
        case UIEVENT_PRINT:
            {
                const char* sMessage;

                assert(pUserData);
                assert(dNumArgs >= 1);

                if (!SVAR_IS_CONSTCHAR(pUserData[0]))
                {
                    _al_printf(pApp, "[Launcher] Bad UIEVENT_PRINT argument\n");
                    SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                    break;
                }

                sMessage = SVAR_GET_CONSTCHAR(pUserData[0]);
                if (str_empty_c(sMessage))
                {
                    SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                    break;
                }

                _al_printf(pApp,"%s\n", sMessage);
                SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
            }
            break;

        case UIEVENT_STATUSBAR:
            if (pUserData != NULL && dNumArgs == 1 && SVAR_IS_BOOL(pUserData[0]))
            {
                _StatusBar_Show(pApp, SVAR_GET_BOOL(pUserData[0]));
                SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
            }
            break;

        case UIEVENT_LANGUAGE:
            {
                static const char *sKeys[] = {"mainIntro", "configIntro", "configSuccess", "gameNotFound"};
                const SVarTable *pTexts;
                const SVar *pChoices, *pTitle, *pTooltip, *pChoice;
                const char *sLanguage;
                unsigned int i, j;
                static const char *sSelectorKeys[2][4] = {
                    {"uiLanguages", "uiLanguageTitle", "uiLanguageTooltip", "uiLanguageChoice"},
                    {"uiGames", "uiGameTitle", "uiGameTooltip", "uiGameChoice"}
                };
                SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                if (dNumArgs != 2 || !SVAR_IS_CONSTCHAR(pUserData[0]) || pUserData[1].eType != CTYPE_LUATABLE)
                {
                    break;
                }
                pTexts = (SVarTable*)SVAR_GET_LUATABLE(pUserData[1]);
                pChoice = _SVar_Field(pTexts, "showUpdateIcon");
                pApp->pWidgets->bHideUpdateIcon = pChoice && SVAR_IS_BOOL(*pChoice) && !SVAR_GET_BOOL(*pChoice);
                pChoice = _SVar_Field(pTexts, "showModUpdateIcon");
                pApp->pWidgets->bHideModUpdateIcon = pChoice && SVAR_IS_BOOL(*pChoice) && !SVAR_GET_BOOL(*pChoice);
                if (pApp->pWidgets->pUpdateButton != NULL)
                {
                    _UpdateCheck_Icon(pApp, pApp->pWidgets->bUpdateAvailable);
                }
                pChoice = _SVar_Field(pTexts, "modUpdates");
                pApp->pWidgets->bModUpdates = pChoice && SVAR_IS_BOOL(*pChoice) && SVAR_GET_BOOL(*pChoice);
                _Mods_SetIcon(pApp);
                for (i = 0; i < GAME_TEXT_MAX; ++i)
                {
                    const SVar *pText = _SVar_Field(pTexts, sKeys[i]);
                    if (pText == NULL || !SVAR_IS_CONSTCHAR(*pText))
                    {
                        break;
                    }
                }
                if (i != GAME_TEXT_MAX)
                {
                    break;
                }
                pChoice = _SVar_Field(pTexts, "uiBackupAvailable");
                pApp->bBackupAvailable = pChoice && SVAR_IS_BOOL(*pChoice) && SVAR_GET_BOOL(*pChoice);
                pTitle = _SVar_Field(pTexts, "uiBackupTitle");
                str_destopt(&pApp->sRestoreTitle);
                if (pTitle && SVAR_IS_CONSTCHAR(*pTitle))
                    pApp->sRestoreTitle = str_c(SVAR_GET_CONSTCHAR(*pTitle));
                for (j = 0; j < 2; ++j)
                {
                    GUIOptElement *pSelector = j == 0 ? &pApp->tUILanguage : &pApp->tUIGame;
                    pChoices  = _SVar_Field(pTexts, sSelectorKeys[j][0]);
                    pTitle    = _SVar_Field(pTexts, sSelectorKeys[j][1]);
                    pTooltip  = _SVar_Field(pTexts, sSelectorKeys[j][2]);
                    pChoice   = _SVar_Field(pTexts, sSelectorKeys[j][3]);
                    if (pChoices != NULL && pChoices->eType == CTYPE_LUATABLE &&
                        pTitle != NULL && SVAR_IS_CONSTCHAR(*pTitle) &&
                        pChoice != NULL && SVAR_IS_DOUBLE(*pChoice))
                    {
                        const SVarTable *pNames = (SVarTable*)SVAR_GET_LUATABLE(*pChoices);
                        for (i = 0; i < MAX_OPT_CHOICES; ++i)
                        {
                            str_destopt(&pSelector->sOptTitle[i]);
                        }
                        pSelector->dNumOfOptions = 0;
                        str_upd(&pSelector->sTitle, SVAR_GET_CONSTCHAR(*pTitle));
                        str_upd(&pSelector->sTooltip, pTooltip && SVAR_IS_CONSTCHAR(*pTooltip) ?
                            SVAR_GET_CONSTCHAR(*pTooltip) : "");
                        for (i = 1; i <= pNames->dCount && i <= MAX_OPT_CHOICES; ++i)
                        {
                            const SVar *pName = _SVar_Index(pNames, i);
                            if (pName == NULL || !SVAR_IS_CONSTCHAR(*pName))
                            {
                                break;
                            }
                            pSelector->sOptTitle[pSelector->dNumOfOptions++] = str_c(SVAR_GET_CONSTCHAR(*pName));
                        }
                        {
                            double fChoice = SVAR_GET_DOUBLE(*pChoice);
                            pSelector->dChoice = 0;
                            if (fChoice >= 0 && fChoice < pSelector->dNumOfOptions && fChoice == (unsigned int)fChoice)
                            {
                                pSelector->dChoice = (unsigned int)fChoice;
                            }
                        }
                    }
                }
                for (i = 0; i < GAME_TEXT_MAX; ++i)
                {
                    const SVar *pText = _SVar_Field(pTexts, sKeys[i]);
                    str_upd(&pApp->sGameText[i], SVAR_GET_CONSTCHAR(*pText));
                }
                sLanguage = SVAR_GET_CONSTCHAR(pUserData[0]);
                if (pApp->sUILanguage == NULL || strcmp(tc(pApp->sUILanguage), sLanguage) != 0)
                {
                    str_upd(&pApp->sUILanguage, sLanguage);
                    gui_language(sLanguage);
                    if (pApp->pWindows->pWindow != NULL)
                        _UpdateWindowTitle(pApp);
                }
                if (pApp->pWindows->pWindow != NULL && pApp->pWindows->pWindowModal == NULL &&
                    pApp->eCurrentPanel == CPANEL_MAIN)
                {
                    GUIThread_SchedulePanelSet(pApp, CPANEL_MAIN, FLAG_PANEL_NONE);
                }
                SVAR_BOOL(tRetVal.tKeys[0].tVar, CTRUE);
            }
            break;

        case UIEVENT_MAIN:
            {
                GUIThread_SchedulePanelSet(pApp, CPANEL_MAIN, FLAG_PANEL_NONE);
                SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
            }
            break;

        case UIEVENT_PLAY:
            {
                AmberLauncher_Play(pApp->pAppCore);
                SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
            }
            break;
        case UIEVENT_EXITAPP:
            {
                pApp->bExitRequested = TRUE;
                if (pApp->pOperation == NULL && pApp->pDownload == NULL && !pApp->bStartupCheckRunning)
                {
                    osapp_finish();
                }
                else if (pApp->bStartupCheckRunning)
                {
                    window_hide(pApp->pWindows->pWindow);
                }
            }
            break;

        case UIEVENT_UNINSTALL:
            if (dNumArgs == 1 && pUserData[0].eType == CTYPE_LUATABLE && pApp->pOperation == NULL)
            {
                const SVarTable *pLabels = (SVarTable*)SVAR_GET_LUATABLE(pUserData[0]);
                unsigned int i;
                if (pLabels->dCount > MAX_OPT_CHOICES)
                    break;
                for (i = 0; i < pLabels->dCount; ++i)
                {
                    const SVar *pLabel = _SVar_Index(pLabels, i + 1);
                    if (!pLabel || !SVAR_IS_CONSTCHAR(*pLabel))
                        break;
                    str_upd(&pApp->sBackupLabels[i], SVAR_GET_CONSTCHAR(*pLabel));
                }
                if (i != pLabels->dCount)
                    break;
                pApp->dBackupCount = i;
                pApp->dInstalledCount = 0;
                GUIThread_SchedulePanelSet(pApp, CPANEL_UNINSTALL, FLAG_PANEL_NONE);
            }
            else if (pApp->pOperation != NULL && pApp->pOperation->eType == GUIOP_UNINSTALL &&
                dNumArgs == 2 && SVAR_IS_BOOL(pUserData[0]) && pUserData[1].eType == CTYPE_LUATABLE)
            {
                const SVarTable *pGames = (SVarTable*)SVAR_GET_LUATABLE(pUserData[1]);
                unsigned int i;
                FPanelFlags dFlags = FLAG_PANEL_STATE_END;
                pApp->dInstalledCount = 0;
                if (!SVAR_GET_BOOL(pUserData[0]))
                    FLAG_SET(dFlags, FLAG_PANEL_FAILED);
                for (i = 1; i <= pGames->dCount && i <= MAX_OPT_CHOICES; ++i)
                {
                    const SVar *pIndex = _SVar_Index(pGames, i);
                    if (pIndex && SVAR_IS_DOUBLE(*pIndex) && SVAR_GET_DOUBLE(*pIndex) >= 1 &&
                        SVAR_GET_DOUBLE(*pIndex) <= pApp->tUIGame.dNumOfOptions)
                    {
                        pApp->dInstalledGames[pApp->dInstalledCount++] = (unsigned int)SVAR_GET_DOUBLE(*pIndex) - 1;
                    }
                }
                GUIThread_SchedulePanelSet(pApp, CPANEL_UNINSTALL, dFlags);
            }
            break;

        case UIEVENT_AUTOCONFIG:
            {
                FPanelFlags dFlags = FLAG_PANEL_NONE;

                /* Button state - "Configure" or "Next"? */
                if (IS_VALID(pUserData) && dNumArgs >= 1)
                {
                    bool_t bButtonNext = (bool_t)SVAR_GET_BOOL(pUserData[0]);
                    if (bButtonNext)
                    {
                        FLAG_SET(dFlags, FLAG_PANEL_STATE_END);
                        if (pApp->pOperation != NULL && pApp->pOperation->eType == GUIOP_CONFIGURE)
                        {
                            pApp->bCheckUpdates = TRUE;
                            pApp->bOfferUpdate = TRUE;
                            pApp->dConfigCheckDeadline = btime_now() + (uint64_t)_tUpdater.dConfigTimeoutMS * 1000;
                        }
                    }
                }

                GUIThread_SchedulePanelSet(pApp, CPANEL_AUTOCONFIG, dFlags);
                SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
            }
            break;

        case UIEVENT_MODAL_MESSAGE:
            {
                assert(pUserData);
                assert(dNumArgs >= 1);

                pApp->pWidgets->pString = str_c(SVAR_GET_CONSTCHAR(pUserData[0]));

                dModalRetVal = _Nappgui_ShowModal
                (
                    pApp,
                    Panel_GetModalMessage(pApp),
                    TXT_TITLE_MESSAGE
                );
                switch (dModalRetVal)
                {
                    default:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
                        break;
                }
            }
            break;

        case UIEVENT_MODAL_QUESTION:
            {
                assert(pUserData);
                assert(dNumArgs >= 1);

                pApp->pWidgets->pString = str_c(SVAR_GET_CONSTCHAR(pUserData[0]));

                dModalRetVal = _Nappgui_ShowModal
                (
                    pApp,
                    Panel_GetModalQuestion(pApp),
                    TXT_TITLE_QUESTION
                );
                switch (dModalRetVal)
                {
                    case ekGUI_CLOSE_BUTTON:
                    case ekGUI_CLOSE_ESC:
                    case MODAL_CANCEL:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                        break;
                    default:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
                        break;
                }
            }
            break;

        case UIEVENT_MODAL_GAMENOTFOUND:
            {
                const char *sPathKey = "path";

                dModalRetVal = _Nappgui_ShowModal
                (
                    pApp,
                    Panel_GetModalGameNotFound(pApp),
                    TXT_TITLE_GAMENOTFOUND
                );
                switch (dModalRetVal)
                {
                    case ekGUI_CLOSE_BUTTON:
                    case ekGUI_CLOSE_ESC:
                    case MODAL_CANCEL:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                        SVARKEYB_NULL(tRetVal, sPathKey);
                        break;
                    default:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
                        if (pApp->pWidgets->pString)
                        {
                            const char* pGamePath = tc(pApp->pWidgets->pString);
                            SVARKEYB_CONSTCHAR(tRetVal, sPathKey, pGamePath);
                            break;
                        }
                        SVARKEYB_NULL(tRetVal, sPathKey);
                        break;
                }
            }
            break;

        case UIEVENT_MODAL_TWEAKER:
            {
                size_t i;
                SVarTable *pTable = NULL;
                char sCount[21];
                unsigned int dGroupCount = 0;

                assert(pUserData);
                assert(dNumArgs == 1);
                assert(pUserData[0].eType == CTYPE_LUATABLE);

                /* Idea: Process multidata lua table as argument */
                pTable = (SVarTable *)SVAR_GET_LUATABLE(pUserData[0]);

                _al_printf(pApp, "[Launcher] Processing %s groups\n", _FormatUInt64(sCount, pTable->dCount));

                /* Process each group */
                for (i = 0; i < pTable->dCount && i < APP_MAX_ELEMENTS; ++i)
                {
                    const SVar *pGroup = _SVar_Index(pTable, i + 1);
                    const SVarTable *pGroupTable;
                    const SVar *pInfo, *pTag, *pDefault;
                    GUITweaker *pStep = &pApp->tGUITweaker[i];
                    unsigned int k;

                    if (!pGroup || pGroup->eType != CTYPE_LUATABLE)
                        break;

                    pGroupTable = (const SVarTable*)SVAR_GET_LUATABLE(*pGroup);
                    pInfo = _SVar_Field(pGroupTable, "info");
                    pTag = _SVar_Field(pGroupTable, "tag");
                    pDefault = _SVar_Field(pGroupTable, "default");
                    str_destopt(&pStep->sTweakerInfo);
                    str_destopt(&pStep->sTag);
                    pStep->sTweakerInfo = str_c(pInfo && SVAR_IS_CONSTCHAR(*pInfo) ? SVAR_GET_CONSTCHAR(*pInfo) : "");
                    pStep->sTag = str_c(pTag && SVAR_IS_CONSTCHAR(*pTag) ? SVAR_GET_CONSTCHAR(*pTag) : "");
                    for (k = 0; k < APP_MAX_ELEMENTS; ++k)
                    {
                        str_destopt(&pStep->sImageTitle[k]);
                        str_destopt(&pStep->sImagePath[k]);
                    }

                    /* Lua's iteration order is unspecified. Keep the displayed choices
                       in array order so the selected index matches the Lua callback. */
                    for (k = 0; k < APP_MAX_ELEMENTS; ++k)
                    {
                        const SVar *pOption = _SVar_Index(pGroupTable, k + 1);
                        const SVarTable *pOptionTable;
                        const SVar *pName, *pImage;
                        if (!pOption || pOption->eType != CTYPE_LUATABLE)
                            break;
                        pOptionTable = (const SVarTable*)SVAR_GET_LUATABLE(*pOption);
                        pName = _SVar_Field(pOptionTable, "optionName");
                        pImage = _SVar_Field(pOptionTable, "imagePath");
                        if (pName && SVAR_IS_CONSTCHAR(*pName))
                            pStep->sImageTitle[k] = str_c(SVAR_GET_CONSTCHAR(*pName));
                        if (pImage && SVAR_IS_CONSTCHAR(*pImage))
                            pStep->sImagePath[k] = str_c(SVAR_GET_CONSTCHAR(*pImage));

                        _al_printf(pApp, "[Launcher] Group %u - Option %u: %s, Asset: %s\n",
                                   (unsigned int)i + 1, k + 1,
                                   pStep->sImageTitle[k] ? tc(pStep->sImageTitle[k]) : "Unknown",
                                   pStep->sImagePath[k] ? tc(pStep->sImagePath[k]) : "No image");
                    }
                    pStep->dMaxOptions = k;
                    if (k == 0)
                    {
                        const SVar *pImage = _SVar_Field(pGroupTable, "imagePath");
                        if (pImage && SVAR_IS_CONSTCHAR(*pImage))
                        {
                            pStep->sImagePath[0] = str_c(SVAR_GET_CONSTCHAR(*pImage));
                        }
                    }
                    pStep->dSelectedOption = 0;
                    if (pDefault && SVAR_IS_DOUBLE(*pDefault) &&
                        SVAR_GET_DOUBLE(*pDefault) >= 0 && SVAR_GET_DOUBLE(*pDefault) < k)
                        pStep->dSelectedOption = (unsigned int)SVAR_GET_DOUBLE(*pDefault);

                    _al_printf(pApp, "[Launcher] Group %u Info: %s (%u options)\n",
                               (unsigned int)i + 1, tc(pStep->sTweakerInfo), k);
                    dGroupCount++;
                }

                /* Set the current page to first group */
                pApp->dPage     = 0;
                pApp->dPageMax  = dGroupCount;

                str_destopt(&pApp->pWidgets->pString);
                pApp->pWidgets->pString = NULL;
                if (dGroupCount > 0)
                {
                    const GUITweaker *pFirst = &pApp->tGUITweaker[0];
                    if (pFirst->sImagePath[pFirst->dSelectedOption])
                        pApp->pWidgets->pString = str_copy(pFirst->sImagePath[pFirst->dSelectedOption]);
                }

                _al_printf(pApp, "[Launcher] Total groups processed: %u\n", dGroupCount);

                /* Show modal dialog */
                dModalRetVal = _Nappgui_ShowModal(
                    pApp,
                    Panel_GetModalTweaker(pApp),
                    TXT_TITLE_TWEAKER
                );

                switch (dModalRetVal)
                {
                    case ekGUI_CLOSE_BUTTON:
                    case ekGUI_CLOSE_ESC:
                    case MODAL_CANCEL:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                        break;
                    default:
                        {
                            const char *sOptName[APP_MAX_ELEMENTS] =
                            {
                                "opt1",
                                "opt2",
                                "opt3",
                                "opt4",
                                "opt5",
                                "opt6",
                                "opt7",
                                "opt8",
                            };

                            SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
                            for(i = 0; i < pApp->dPageMax; i++)
                            {
                                const bool_t bIsEmpty = !str_empty(pApp->tGUITweaker[i].sTag);
                                SVARKEYB_INT(tRetVal, 
                                    bIsEmpty ? 
                                        tc(pApp->tGUITweaker[i].sTag) : 
                                        sOptName[i], 
                                    (int)pApp->tGUITweaker[i].dSelectedOption);
                            }
                        }
                        break;
                }
            }
            break;

        case UIEVENT_MODAL_LOCALISATION:
            {
                size_t i, k;
                SVarTable *pTable;

                assert(pUserData);
                assert(dNumArgs == 1);
                assert(pUserData[0].eType == CTYPE_LUATABLE);

                pTable = (SVarTable *)SVAR_GET_LUATABLE(pUserData[0]);

                /* Reset */
                pApp->pLocalizations->dLocaleCount = 0;
                pApp->pLocalizations->dLocaleSelected[LOC_CORE] = UINT32_MAX;
                pApp->pLocalizations->dLocaleSelected[LOC_MOD]  = UINT32_MAX;

                /* Fill pApp->tLocale[] from Lua */
                for (i = 0; i < pTable->dCount && i < APP_MAX_LOCALES; ++i)
                {
                    SVarTable *pLoc;
                    const char_t *sCode     = NULL;
                    const char_t *sCorePath = "";
                    const char_t *sModPath  = "";
                    int dCoreAvailable     = -1;
                    int dModAvailable      = -1;
                    bool_t bCoreSelected   = FALSE;
                    bool_t bModSelected    = FALSE;

                    if (pTable->pEntries[i].tValue.eType != CTYPE_LUATABLE)
                    {
                        continue;
                    }

                    pLoc = (SVarTable *)SVAR_GET_LUATABLE(
                                            pTable->pEntries[i].tValue);

                    /* read one localisation record */
                    for (k = 0; k < pLoc->dCount; ++k)
                    {
                        const char *key =
                            SVAR_GET_CONSTCHAR(pLoc->pEntries[k].tKey);

                        if (strcmp(key, "code") == 0)
                        {
                            sCode = SVAR_GET_CONSTCHAR(pLoc->pEntries[k].tValue);
                        }
                        else if (strcmp(key, "core") == 0)
                        {
                            sCorePath = SVAR_GET_CONSTCHAR(pLoc->pEntries[k].tValue);
                        }
                        else if (strcmp(key, "mod") == 0)
                        {
                            sModPath = SVAR_GET_CONSTCHAR(pLoc->pEntries[k].tValue);
                        }
                        else if (strcmp(key, "coreAvailable") == 0)
                        {
                            dCoreAvailable = SVAR_GET_BOOL(pLoc->pEntries[k].tValue);
                        }
                        else if (strcmp(key, "modAvailable") == 0)
                        {
                            dModAvailable = SVAR_GET_BOOL(pLoc->pEntries[k].tValue);
                        }
                        else if (strcmp(key, "coreSelected") == 0)
                        {
                            bCoreSelected = SVAR_GET_BOOL(pLoc->pEntries[k].tValue);
                        }
                        else if (strcmp(key, "modSelected") == 0)
                        {
                            bModSelected = SVAR_GET_BOOL(pLoc->pEntries[k].tValue);
                        }
                    }

                    if (sCode)
                    {
                        LangInfo* dst = &pApp->pLocalizations
                                             ->tLocale[pApp->pLocalizations
                                                           ->dLocaleCount++];
                        dst->sCode      = sCode;
                        dst->sCorePath  = sCorePath;
                        dst->sModPath   = sModPath;
                        dst->bCore      = dCoreAvailable < 0 ? !str_empty_c(sCorePath) : (bool_t)dCoreAvailable;
                        dst->bMod       = dModAvailable < 0 ? !str_empty_c(sModPath) : (bool_t)dModAvailable;
                        if (dst->bCore && bCoreSelected)
                        {
                            pApp->pLocalizations->dLocaleSelected[LOC_CORE] = pApp->pLocalizations->dLocaleCount - 1;
                        }
                        if (dst->bMod && bModSelected)
                        {
                            pApp->pLocalizations->dLocaleSelected[LOC_MOD] = pApp->pLocalizations->dLocaleCount - 1;
                        }

                        _al_printf(pApp,
                            "[Game] Language detected: %s\n\tCore path: %s\n\tMod Path: %s\n",
                            sCode,sCorePath,sModPath);
                    }
                }

                /* note: pop-ups will be filled from tLocale[] */
                dModalRetVal = _Nappgui_ShowModal(
                                    pApp,
                                    Panel_GetModalLocalisation(pApp),
                                    TXT_TITLE_LOCALISATION );

                switch (dModalRetVal)
                {
                    case ekGUI_CLOSE_BUTTON:
                    case ekGUI_CLOSE_ESC:
                    case MODAL_CANCEL:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                        break;

                    default:
                    {
                        /* gather what the user picked */
                        uint32_t dCore  = pApp->pLocalizations->dLocaleSelected[LOC_CORE];
                        uint32_t dMod   = pApp->pLocalizations->dLocaleSelected[LOC_MOD];
                        SVARKEYB_BOOL(tRetVal,sStatusKey, CTRUE);
                        if (dCore < pApp->pLocalizations->dLocaleCount)
                            SVARKEYB_CONSTCHAR(tRetVal,"core", pApp->pLocalizations->tLocale[dCore].sCode);
                        if (dMod < pApp->pLocalizations->dLocaleCount)
                            SVARKEYB_CONSTCHAR(tRetVal,"mod", pApp->pLocalizations->tLocale[dMod].sCode);
                    }
                        break;
                }
            }
            break;

        case UIEVENT_DOWNLOAD:
            {
                const SVarTable *pRequest;
                const SVar *pManifest, *pDestination, *pClose;
                bool_t bSuccess = FALSE;
                if (dNumArgs == 1 && pUserData[0].eType == CTYPE_LUATABLE)
                {
                    pRequest = (SVarTable*)SVAR_GET_LUATABLE(pUserData[0]);
                    pManifest = _SVar_Field(pRequest, "manifest");
                    pDestination = _SVar_Field(pRequest, "destination");
                    pClose = _SVar_Field(pRequest, "closeOnSuccess");
                    if (pManifest != NULL && SVAR_IS_CONSTCHAR(*pManifest) &&
                        pDestination != NULL && SVAR_IS_CONSTCHAR(*pDestination))
                    {
                        bSuccess = _Download_Show(pApp, SVAR_GET_CONSTCHAR(*pManifest),
                            SVAR_GET_CONSTCHAR(*pDestination), NULL,
                            pClose != NULL && SVAR_IS_BOOL(*pClose) && SVAR_GET_BOOL(*pClose), TXT_TITLE_DOWNLOAD);
                    }
                }
                SVARKEYB_BOOL(tRetVal, sStatusKey, bSuccess);
            }
            break;

        case UIEVENT_MODAL_OPTIONS:
            {
                GUIOptions *pOptions = NULL;
                SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                if (dNumArgs > 0 && pUserData[0].eType == CTYPE_LUATABLE)
                {
                    pOptions = _Options_Load(pApp, (SVarTable*)SVAR_GET_LUATABLE(pUserData[0]));
                }
                if (pOptions != NULL && _Options_Show(pOptions, TXT_TITLE_OPTIONS))
                {
                    SVAR_BOOL(tRetVal.tKeys[0].tVar, CTRUE);
                    if (pApp->pOperation != NULL && pApp->pOperation->eType == GUIOP_SETTINGS &&
                        pApp->pWidgets->pStatus != NULL && pApp->pOperation->sPreviousStatus == NULL)
                    {
                        pApp->pOperation->sPreviousStatus = str_c(label_get_text(pApp->pWidgets->pStatus));
                        _StatusSet(pApp, TXT_STATUS_APPLYING_SETTINGS);
                    }
                    SVARKEYB_LUATABLE(tRetVal, "values", _Options_Values(pOptions));
                    tRetVal.tKeys[tRetVal.dCount - 1].tVar.dFlags |= SVAR_FLAG_OWNED;
                }
                _Options_Free(&pOptions);
            }
            break;

        case UIEVENT_MODAL_MODS:
            {
                const SVarTable *pMods;
                unsigned int dCount = 0;
                size_t i;
                SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                if (dNumArgs != 1 || pUserData[0].eType != CTYPE_LUATABLE)
                {
                    break;
                }
                _Mods_Clear(pApp);
                pMods = (SVarTable*)SVAR_GET_LUATABLE(pUserData[0]);
                for (i = 1; i <= pMods->dCount && dCount < MAX_MOD_ELEMS; ++i)
                {
                    const SVar *pEntry = _SVar_Index(pMods, i);
                    const SVarTable *pMod;
                    const SVar *pSettings, *pActive, *pDefaultOrder, *pDownloaded, *pContentChanged;
                    GUIModElement *pDst;
                    if (pEntry == NULL || pEntry->eType != CTYPE_LUATABLE)
                    {
                        continue;
                    }
                    pMod               = (SVarTable*)SVAR_GET_LUATABLE(*pEntry);
                    pDst               = &pApp->pElementSets->pModElementArray[dCount++];
                    pDst->sID          = _Mod_Text(pMod, "id");
                    pDst->sRoot        = _Mod_Text(pMod, "root");
                    pDst->sName        = _Mod_Text(pMod, "name");
                    pDst->sAuthor      = _Mod_Text(pMod, "author");
                    pDst->sDescription = _Mod_Text(pMod, "description");
                    pDst->sVersion     = _Mod_Text(pMod, "version");
                    pDst->sTags        = _Mod_Text(pMod, "tags");
                    pDst->sWebsite     = _Mod_Text(pMod, "website");
                    pDst->sPreview     = _Mod_Text(pMod, "preview");
                    pDst->sReadme      = _Mod_Text(pMod, "readme");
                    pDst->sDownload    = _Mod_Text(pMod, "download");
                    pDownloaded       = _SVar_Field(pMod, "downloaded");
                    pDst->bDownloaded  = str_empty(pDst->sDownload) ||
                        (pDownloaded != NULL && SVAR_IS_BOOL(*pDownloaded) && SVAR_GET_BOOL(*pDownloaded));
                    pContentChanged = _SVar_Field(pMod, "update");
                    pDst->bModUpdate = pContentChanged && SVAR_IS_BOOL(*pContentChanged) && SVAR_GET_BOOL(*pContentChanged);
                    pContentChanged = _SVar_Field(pMod, "contentChanged");
                    pDst->bContentChanged = pContentChanged != NULL && SVAR_IS_BOOL(*pContentChanged) &&
                        SVAR_GET_BOOL(*pContentChanged);
                    pSettings          = _SVar_Field(pMod, "settings");
                    if (pSettings != NULL && pSettings->eType == CTYPE_LUATABLE)
                    {
                        pDst->pOptions = _Options_Load(pApp, (SVarTable*)SVAR_GET_LUATABLE(*pSettings));
                    }
                    pActive       = _SVar_Field(pMod, "active");
                    pDst->bActive  = pActive != NULL && SVAR_IS_BOOL(*pActive) && SVAR_GET_BOOL(*pActive);
                    pDst->bInitialActive = pDst->bActive;
                    pDst->dInitialOrder = dCount - 1;
                    pDefaultOrder = _SVar_Field(pMod, "defaultOrder");
                    pDst->dDefaultOrder = pDefaultOrder != NULL && SVAR_IS_DOUBLE(*pDefaultOrder) ?
                        (unsigned int)SVAR_GET_DOUBLE(*pDefaultOrder) : dCount;
                }
                if (dCount == 0)
                {
                    _Mods_Clear(pApp);
                    break;
                }
                dModalRetVal = _Nappgui_ShowModal(pApp, Panel_GetModalModManager(pApp), TXT_TITLE_MODS);
                if (dModalRetVal == MODAL_ACCEPT)
                {
                    SVarTable *pActiveValues  = _SVar_TableNew(dCount);
                    SVarTable *pOptionValues  = _SVar_TableNew(dCount);
                    SVarTable *pOrderValues   = _SVar_TableNew(dCount);
                    if (pApp->pOperation != NULL && pApp->pOperation->eType == GUIOP_MODS &&
                        pApp->pWidgets->pStatus != NULL)
                    {
                        pApp->pOperation->sPreviousStatus = str_c(label_get_text(pApp->pWidgets->pStatus));
                        _StatusSet(pApp, TXT_STATUS_APPLYING_MODS);
                    }
                    SVAR_BOOL(tRetVal.tKeys[0].tVar, CTRUE);
                    for (i = 0; i < dCount; ++i)
                    {
                        const GUIModElement *pMod = &pApp->pElementSets->pModElementArray[i];
                        SVar tValue;
                        SVAR_BOOL(tValue, pMod->bActive);
                        _SVar_TableAdd(pActiveValues, tc(pMod->sID), &tValue);
                        _SVar_String(&tValue, tc(pMod->sID));
                        _SVar_TableAdd(pOrderValues, NULL, &tValue);
                        if (pMod->pOptions != NULL)
                        {
                            SVAR_LUATABLE(tValue, _Options_Values(pMod->pOptions));
                            _SVar_TableAdd(pOptionValues, tc(pMod->sID), &tValue);
                        }
                    }
                    SVARKEYB_LUATABLE(tRetVal, "active", pActiveValues);
                    tRetVal.tKeys[tRetVal.dCount - 1].tVar.dFlags |= SVAR_FLAG_OWNED;
                    SVARKEYB_LUATABLE(tRetVal, "options", pOptionValues);
                    tRetVal.tKeys[tRetVal.dCount - 1].tVar.dFlags |= SVAR_FLAG_OWNED;
                    SVARKEYB_LUATABLE(tRetVal, "order", pOrderValues);
                    tRetVal.tKeys[tRetVal.dCount - 1].tVar.dFlags |= SVAR_FLAG_OWNED;
                }
                pApp->pWidgets->pListBox = NULL;
                pApp->pWidgets->pModsAccept = NULL;
                pApp->pWidgets->pModsUp = NULL;
                pApp->pWidgets->pModsDown = NULL;
                pApp->pWindows->pLayoutExtra = NULL;
                _Mods_Clear(pApp);
            }
            break;

        case UIEVENT_MODAL_TOOLS:
            {
                static const char *sKeyID       = "id";
                static const char *sKeyIcon     = "iconPath";
                static const char *sKeyIconDark = "iconDarkPath";
                static const char *sKeyTitle    = "title";
                static const char *sKeyDesc     = "description";
                static const char *sKeyOnClick  = "onClick";
                unsigned int dToolCount         = 0U;
                unsigned int m;

                cassert_no_null(pUserData);
                assert(dNumArgs == 1);
                assert(pUserData[0].eType == CTYPE_LUATABLE);

                for (m = 0; m < MAX_TOOL_ELEMS; ++m)
                {
                    GUIToolElement *pElem = &pApp->pElementSets->pToolElementArray[m];

                    str_destopt(&pElem->sIcon);
                    str_destopt(&pElem->sIconDark);
                    str_destopt(&pElem->sTitle);
                    str_destopt(&pElem->sDescription);
                }
                memset(pApp->pElementSets->pToolElementArray, 0, sizeof(GUIToolElement) * MAX_TOOL_ELEMS);

                /* parse Lua table */
                {
                    SVarTable *pRoot;
                    size_t     i;

                    pRoot = (SVarTable *)SVAR_GET_LUATABLE(pUserData[0]);
                    for (i = 0; i < pRoot->dCount && dToolCount < MAX_TOOL_ELEMS; ++i)
                    {
                        if (pRoot->pEntries[i].tValue.eType == CTYPE_LUATABLE)
                        {
                            SVarTable       *pEntry;
                            GUIToolElement  *pDst;
                            size_t           k;

                            pEntry = (SVarTable *)SVAR_GET_LUATABLE(pRoot->pEntries[i].tValue);
                            pDst   = &pApp->pElementSets->pToolElementArray[dToolCount];
                            memset(pDst, 0, sizeof(GUIToolElement));

                            for (k = 0; k < pEntry->dCount; ++k)
                            {
                                const char *sKey =
                                    SVAR_GET_CONSTCHAR(pEntry->pEntries[k].tKey);

                                if (strcmp(sKey, sKeyID) == 0)
                                {
                                    pDst->dID = (uint32_t)SVAR_GET_DOUBLE(pEntry->pEntries[k].tValue);
                                }
                                else if (strcmp(sKey, sKeyIcon) == 0)
                                {
                                    pDst->sIcon =
                                        str_c(SVAR_GET_CONSTCHAR(pEntry->pEntries[k].tValue));
                                }
                                else if (strcmp(sKey, sKeyIconDark) == 0)
                                {
                                    pDst->sIconDark =
                                        str_c(SVAR_GET_CONSTCHAR(pEntry->pEntries[k].tValue));
                                }
                                else if (strcmp(sKey, sKeyTitle) == 0)
                                {
                                    pDst->sTitle =
                                        str_c(SVAR_GET_CONSTCHAR(pEntry->pEntries[k].tValue));
                                }
                                else if (strcmp(sKey, sKeyDesc) == 0)
                                {
                                    pDst->sDescription =
                                        str_c(SVAR_GET_CONSTCHAR(pEntry->pEntries[k].tValue));
                                }
                                else if (strcmp(sKey, sKeyOnClick) == 0)
                                {
                                    if (SVAR_IS_LUAREF(pEntry->pEntries[k].tValue))
                                    {
                                        pDst->tLuaRef = pEntry->pEntries[k].tValue;
                                    }
                                }
                            }

#ifdef __DEBUG__
                            _al_printf(pApp,
                                "[Launcher] Tool %u: id=%u title='%s' icon='%s' iconDark='%s' onClick='%d'\n",
                                dToolCount,
                                (unsigned)pDst->dID,
                                pDst->sTitle    ? tc(pDst->sTitle) : "(null)",
                                pDst->sIcon     ? tc(pDst->sIcon)  : "(null)",
                                pDst->sIconDark ? tc(pDst->sIconDark)  : "(null)",
                                SVAR_GET_LUAREF(pDst->tLuaRef));
#endif
                            ++dToolCount;
                        }
                    }
                }

                dModalRetVal = _Nappgui_ShowModal(
                    pApp,
                    Panel_GetModalTools(pApp),
                    TXT_TITLE_TOOLS
                );

                SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
            }
            break;

        case UIEVENT_MODAL_UPDATER:
            {
                pApp->bUpdaterLauncherUpdated = FALSE;
                pApp->bUpdaterCompleted = FALSE;
                pApp->bUpdaterAutoConfig = pUserData != NULL && dNumArgs > 0 &&
                    SVAR_IS_BOOL(pUserData[0]) && SVAR_GET_BOOL(pUserData[0]);
                if (pApp->bUpdaterAutoConfig)
                {
                    gui_OnIdle(listener(pApp, _Callback_StartUpdate, AppGUI));
                }
                dModalRetVal = _Nappgui_ShowModal(
                    pApp,
                    Panel_GetModalUpdater(pApp),
                    TXT_TITLE_UPDATER
                );
                pApp->pWidgets->pTextView         = NULL;
                pApp->pWidgets->pProgressbar      = NULL;
                pApp->pWidgets->pUpdateCell       = NULL;
                pApp->pWidgets->pUpdateCheckCell  = NULL;
                pApp->pWidgets->pUpdateCancelCell = NULL;
                if (pApp->bUpdaterCompleted && !pApp->bExitRequested)
                {
                    dModalRetVal = MODAL_UPDATE_APP;
                }
                switch (dModalRetVal)
                {
                    case MODAL_UPDATE_APP:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CTRUE);
                        SVARKEYB_BOOL(tRetVal, "modSkipped", pApp->bUpdaterModSkipped);
                        SVARKEYB_BOOL(tRetVal, "launcherUpdated", pApp->bUpdaterLauncherUpdated);
                        break;
                    case ekGUI_CLOSE_BUTTON:
                    case ekGUI_CLOSE_ESC:
                    case MODAL_CANCEL:
                    default:
                        SVARKEYB_BOOL(tRetVal, sStatusKey, CFALSE);
                        break;
                }
            }
            break;

        case UIEVENT_MAX:
        default:
            SVARKEYB_NULL(tRetVal, sStatusKey);

            _al_printf(pApp,
                "[Launcher] Behavior for %s (%d) is not defined!\n",
                eEventType < UIEVENT_MAX ? EUIEventTypeStrings[eEventType] : "?", eEventType);
            break;
    }

    pApp->eCurrentUIEvent = ePreviousEvent;

    UNUSED(pUserData);

    return tRetVal;
}


/******************************************************************************
 * MAIN FUNCTION
 ******************************************************************************/

#include <osapp/osmain.h>
osmain_sync(.04, _Nappgui_Start, _Nappgui_End, _Nappgui_Update, "", AppGUI)

/* #include <osmain.h> */
/* osmain(_Nappgui_Start, _Nappgui_End, "", AppGUI) */

/* int main(int argc, char *argv[])
{
    _argc = argc;
    _argv = argv;
    FUNC_CHECK_APP_CREATE(_Nappgui_Start, AppGUI);
    FUNC_CHECK_DESTROY(_Nappgui_End, AppGUI);
    osmain_imp(
        (uint32_t)argc, (char_t **)argv, NULL, 0.,
        (FPtr_app_create)_Nappgui_Start,
        (FPtr_app_update)NULL,
        (FPtr_destroy)_Nappgui_End,
        (char_t *)"");
        
    return 0;
}
 */
