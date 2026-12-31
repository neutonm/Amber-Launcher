#ifndef __AMBER_LAUNCHER_GUI_H
#define __AMBER_LAUNCHER_GUI_H

#include "core/appcore.h"
#include "core/common.h"
#include "gui/gui.hxx"
#include <core/core.hxx>
#include <nappgui.h>

/******************************************************************************
 * FORWARD DECLARATION
 ******************************************************************************/

struct AppCore;
struct SObserver;
struct GUIOperation;
struct GUIDownload;

/******************************************************************************
 * MACROS
 ******************************************************************************/

#define APP_MAX_ELEMENTS 8
#define APP_MAX_LOCALES  8
#define MAX_OPT_ELEMS    98 /* 96 manifest options plus the mod language selector and divider */
#define MAX_OPT_CHOICES  32
#define MAX_TOOL_ELEMS   16
#define MAX_MOD_ELEMS    32

/******************************************************************************
 * ENUMS
 ******************************************************************************/
typedef enum
{
    UI_WIDGET_NULL,
    UI_WIDGET_RADIO,
    UI_WIDGET_CHECKBOX,
    UI_WIDGET_POPUP,
    UI_WIDGET_EDIT,
    UI_WIDGET_LISTBOX,
    UI_WIDGET_LINE,
    UI_WIDGET_KEY,
    UI_WIDGET_MAX
} EUIWidgetType;

typedef enum
{
    CPANEL_NULL,
    CPANEL_AUTOCONFIG,
    CPANEL_UNINSTALL,
    CPANEL_MAIN,
    CPANEL_IMAGEDEMO,
    CPANEL_MODAL,
    CPANEL_MAX
} EPanelType;

typedef enum
{
    CSIDEBUTTON_NULL,
    CSIDEBUTTON_MAIN,
    CSIDEBUTTON_SETTINGS,
    CSIDEBUTTON_MODS,
    CSIDEBUTTON_TOOLS,
    CSIDEBUTTON_UPDATE,
    CSIDEBUTTON_WEB_HOMEPAGE,
    CSIDEBUTTON_WEB_DISCORD,
    CSIDEBUTTON_MAX
} ESidebarButton;

typedef uint32_t FPanelFlags;
enum
{
    FLAG_PANEL_NONE      = 0U,
    FLAG_PANEL_STATE_END = 1U << 0,
    FLAG_PANEL_FAILED    = 1U << 1
};

typedef enum
{
    UIEVENT_NULL,
    UIEVENT_DEBUG,
    UIEVENT_PRINT,
    UIEVENT_MAIN,
    UIEVENT_PLAY,
    UIEVENT_EXITAPP,
    UIEVENT_AUTOCONFIG,
    UIEVENT_MODAL_CLOSE,
    UIEVENT_MODAL_MESSAGE,
    UIEVENT_MODAL_QUESTION,
    UIEVENT_MODAL_GAMENOTFOUND,
    UIEVENT_MODAL_TWEAKER,
    UIEVENT_MODAL_LOCALISATION,
    UIEVENT_MODAL_OPTIONS,
    UIEVENT_MODAL_MODS,
    UIEVENT_MODAL_TOOLS,
    UIEVENT_MODAL_UPDATER,
    UIEVENT_LANGUAGE,
    UIEVENT_STATUSBAR,
    UIEVENT_PROGRESS,
    UIEVENT_DOWNLOAD,
    UIEVENT_UNINSTALL,
    UIEVENT_MAX
} EUIEventType;

typedef enum
{
    LOC_CORE,
    LOC_MOD,
    LOC_MAX
} ELocTier;

/******************************************************************************
 * VARIABLES
 ******************************************************************************/

extern const char *EUserEventTypeStrings[];

/******************************************************************************
 * STRUCTS
 ******************************************************************************/

typedef struct _GUIDebugData
{
    String             *sInputString;
    TextView           *pConsoleTextView;
    Edit               *pConsoleInput;
} GUIDebugData;

typedef struct _GUIOptElement
{
    String             *sOptTitle[MAX_OPT_CHOICES];
    String             *sKeyID;
    String             *sOutputString;
    String             *sResetString;
    String             *sInitialString;
    String             *sTitle;
    String             *sTooltip;
    void               *pElement;

    EUIWidgetType       eType;
    unsigned int        dNumOfOptions;
    unsigned int        dChoice;
    unsigned int        dReset;
    unsigned int        dInitialChoice;
    unsigned int        dPendingChoice;
    bool_t              bReset;
    bool_t              bDisabled;
} GUIOptElement;

typedef struct _GUIOptionSection
{
    String             *sGameFolder;
    String             *sBrowseTitle;
    String             *sTitle;
    unsigned int        dFirst;
    unsigned int        dEnd;
    bool_t              bTabbed;
} GUIOptionSection;

typedef struct _GUIOptions
{
    struct _AppGUI     *pApp;
    GUIOptElement       tElements[MAX_OPT_ELEMS];
    GUIOptionSection    tSections[MAX_OPT_ELEMS];
    unsigned int        dCount;
    unsigned int        dSectionCount;
    unsigned int        dTabCount;
    Panel              *pPages;
    PopUp              *pWindowMode;
    Layout             *pWindowWidth;
    Layout             *pWindowHeight;
    Cell               *pAccept;
    bool_t              bChanged;
} GUIOptions;

typedef struct _GUIToolElement
{
    SVar                tLuaRef;

    String             *sIcon;
    String             *sIconDark;
    String             *sTitle;
    String             *sDescription;
    AppCore            *pAppCore;

    uint32_t            dID;
} GUIToolElement;

typedef struct _GUIModElement
{
    String             *sID;
    String             *sRoot;
    String             *sName;
    String             *sAuthor;
    String             *sDescription;
    String             *sVersion;
    String             *sTags;
    String             *sWebsite;
    String             *sPreview;
    String             *sReadme;
    String             *sDownload;
    GUIOptions         *pOptions;

    bool_t              bActive;
    bool_t              bModUpdate;
    bool_t              bDownloaded;
    bool_t              bContentChanged;
    bool_t              bInitialActive;
    unsigned int        dInitialOrder;
    unsigned int        dDefaultOrder;
} GUIModElement;

typedef struct _GUITweaker
{
    String             *sImageTitle[APP_MAX_ELEMENTS];
    String             *sImagePath[APP_MAX_ELEMENTS];
    String             *sTweakerInfo;
    String             *sTag;

    unsigned int        dSelectedOption;
    unsigned int        dMaxOptions;
} GUITweaker;

typedef struct _LangInfo
{
    const char_t       *sCode;
    const char_t       *sDisplay;
    const char_t       *sCorePath;
    const char_t       *sModPath;

    bool_t              bCore;
    bool_t              bMod;
} LangInfo;

typedef struct _AppGUIWindows
{
    Window             *pWindow;
    Window             *pWindowModal;
    Panel              *pPanelMain;
    Panel              *pPanelModal;
    Layout             *pLayoutWindow;
    Layout             *pLayoutRoot;
    Layout             *pLayoutModalMain;
    Layout             *pLayoutMain;
    Layout             *pLayoutExtra;
} AppGUIWindows;

typedef struct _AppGUIWidgets
{
    Edit               *pEdit;
    TextView           *pTextView;
    ImageView          *pImageView;
    ImageView          *pTitleImage;
    ListBox            *pListBox;
    Progress           *pProgressbar;
    Label              *pFilePath;
    Label              *pFileBytes;
    String             *pString;
    PopUp              *pGamePopup;
    Button             *pBackupChecks[MAX_OPT_CHOICES];
    Button             *pRestoreCheck;
    PopUp              *pPopupCore;
    PopUp              *pPopupMod;
    View               *pLocaleView;
    Button             *pModsButton;
    bool_t              bModUpdates;
    bool_t              bHideUpdateIcon;
    bool_t              bHideModUpdateIcon;
    bool_t              bUpdateAvailable;
    Button             *pUpdateButton;
    Label              *pStatus;
    Label              *pStatusVersion;
    Label              *pConfigIntro;
    Cell               *pConfigureCell;
    Cell               *pUILanguageCell;
    Cell               *pPlayCell;
    Cell               *pUpdateCell;
    Cell               *pUpdateCheckCell;
    Cell               *pUpdateCancelCell;
    Cell               *pModsAccept;
    Cell               *pModsUp;
    Cell               *pModsDown;
} AppGUIWidgets;

typedef struct _AppGUIElementDB
{
    GUIToolElement     *pToolElementArray;
    GUIModElement      *pModElementArray;
} AppGUIElementDB;

typedef struct _AppGUILocalization
{
    LangInfo            tLocale[APP_MAX_LOCALES];
    unsigned int        dLocaleCount;
    unsigned int        dLocaleSelected[LOC_MAX];
} AppGUILocalization;

typedef enum
{
    GAME_TEXT_MAIN,
    GAME_TEXT_CONFIG_INTRO,
    GAME_TEXT_CONFIG_SUCCESS,
    GAME_TEXT_NOT_FOUND,
    GAME_TEXT_MAX
} EGameText;

typedef struct _AppGUI
{
    struct AppCore*     pAppCore;
    GUIDebugData       *pDebugData;

    AppGUIWindows      *pWindows;
    AppGUIWidgets      *pWidgets;
    AppGUIElementDB    *pElementSets;
    AppGUILocalization *pLocalizations;

    GUITweaker          tGUITweaker[APP_MAX_ELEMENTS];
    unsigned int        dPage;
    unsigned int        dPageMax;

    String             *sUILanguage;
    GUIOptions         *pActiveOptions;
    GUIOptElement       tUILanguage;
    GUIOptElement       tUIGame;
    String             *sRestoreTitle;
    bool_t              bBackupAvailable;
    String             *sBackupLabels[MAX_OPT_CHOICES];
    unsigned int        dBackupCount;
    String             *sGameText[GAME_TEXT_MAX];
    EPanelType          eCurrentPanel;
    EUIEventType        eCurrentUIEvent;
    unsigned int        dInstalledGames[MAX_OPT_CHOICES];
    unsigned int        dInstalledCount;
    bool_t              bRestartLauncher;
    bool_t              bUpdaterAutoConfig;
    bool_t              bUpdaterCompleted;
    bool_t              bUpdaterModSkipped;
    bool_t              bUpdaterLauncherUpdated;
    struct GUIOperation *pOperation;
    struct GUIDownload *pDownload;
    int                 dGUIThreadID;
    EPanelType          ePendingPanel;
    FPanelFlags         dPendingPanelFlags;
    bool_t              bPanelPending;
    bool_t              bCheckUpdates;
    bool_t              bOfferUpdate;
    unsigned int        dOfferUpdateGeneration;
    uint64_t            dConfigCheckDeadline;
    bool_t              bStartupCheckRunning;
    unsigned int        dUpdateCheckGeneration;
    unsigned int        dStatusGameID;
    bool_t              bExitRequested;
} AppGUI;

/******************************************************************************
 * STRUCTS (JSON)
 ******************************************************************************/
/* Json names must coincide with names of C struct */

typedef struct _InetUpdaterLauncherData
{
    int32_t             version;
    int32_t             build;
} InetUpdaterLauncherData;

typedef enum
{
    UPDATE_UNCHECKED,
    UPDATE_CURRENT,
    UPDATE_STAGED,
    UPDATE_FETCH
} EUpdateAction;

typedef struct _InetUpdaterFile
{
    String             *path;
    String             *platform;
    String             *sha256;
    uint32_t            size;
    EUpdateAction       action; /* Local decision, never bound to JSON. */
} InetUpdaterFile;

typedef struct _InetUpdaterJSONData
{
    String                  *schema;
    String                  *generated;
    InetUpdaterLauncherData *launcher;
    ArrSt(InetUpdaterFile)  *files;
} InetUpdaterJSONData;

DeclSt(InetUpdaterFile);

/******************************************************************************
 * HEADER DECLARATIONS
 ******************************************************************************/

__EXTERN_C

/**
 * @relatedalso Panel
 * @brief       Sets subpanel for core panel
 *
 * @param       pApp
 * @param       eType
 * @return      Panel*
 */
extern Panel *
Panel_Set(AppGUI *pApp, const EPanelType eType,
          FPanelFlags dFlags);

/*---------------------------------------------------------------------------*/

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel with zero elements (for testing)
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetNull(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Builds the configuration or uninstall wizard
 *
 * @param       pApp
 * @param       dFlags (FPanelFlags)
 * @return      Panel*
 */
extern Panel *
Panel_GetWizard(AppGUI *pApp, FPanelFlags dFlags);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel responsible for core launcher options
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetMain(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel with single image view
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetImageDemo(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel for Modal Window related to Debug Console (Lua)
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalDebug(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel for Modal Window related to Message UI event
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalMessage(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel for Modal Window related to Yes/No style confirmation UI event.
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalQuestion(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel for Modal Window related to GameNotFound UI event
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalGameNotFound(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel for Modal Window related to Feature/Config tweaker
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalTweaker(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Returns predefined panel for Modal Window related to game/mod Localisation tweaks
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalLocalisation(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Shows options window (configure general, mods and tweaks in one place)
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalOptions(GUIOptions *pOptions);

/**
 * @relatedalso Panel
 * @brief       Shows mod manager window (game related)
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalModManager(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Shows tools window (custom scripts, external apps, etc)
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalTools(AppGUI *pApp);

/**
 * @relatedalso Panel
 * @brief       Shows auto update window
 *
 * @param       pApp
 * @return      Panel*
 */
extern Panel *
Panel_GetModalUpdater(AppGUI *pApp);

/**
 * @relatedalso Internet
 * @brief       Initialises amber laucnher related inet data
 */
extern void
AutoUpdate_Init(void);

/**
 * @relatedalso Internet
 * @brief       Checks for update
 *
 * @param       pApp
 * @return      bool_t TRUE if update is avaliable
 */
extern bool_t
AutoUpdate_CheckForUpdates(AppGUI *pApp);

/**
 * @relatedalso Internet
 * @brief       Executes update session
 *
 * @param       pApp
 * @param       bForceDownload
 * @return      bool_t TRUE On success
 */
extern bool_t
AutoUpdate_Update(AppGUI *pApp, bool_t bForceDownload);

/******************************************************************************
 * HEADER CALLBACK DECLARATIONS
 ******************************************************************************/

/**
 * @relatedalso Callback
 * @brief       Invokes full reconfiguration for the game
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnWindowHotkeyF6(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Invokes full reconfiguration for the game
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonConfigure(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Launches the game and closes AmberLauncher
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonPlay(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Callback for button for processing debug input strings
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalDebug(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for non-instrusive operations
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalMessage(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for aborting current operations
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalQuestion(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for acquring file paths via file browser
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalGameNotFound(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for processing tweaker wizard events
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalTweaker(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for processing localisation tweak window
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalLocalisation(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Draw callback for localisation window gui-view
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnDrawLocalisation(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for processing button signals from options window
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalOptions(GUIOptions *pOptions, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for processing external commands in tools modal window
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalTools(AppGUI *pApp, Event *e);

/**
 * @relatedalso Callback
 * @brief       Generic callback for (auto) updater modal window
 *
 * @param       pApp
 * @param       e
 */
extern void
Callback_OnButtonModalUpdater(AppGUI *pApp, Event *e);

/**
 * @relatedalso Async
 * @brief       Schedules task thread to replace main panel
 *
 * @param       pApp
 * @param       eType (EPanelType)
 * @param       dFlags (FPanelFlags)
 */
extern bool_t
GUIThread_SchedulePanelSet(AppGUI *pApp, EPanelType eType,
                           FPanelFlags dFlags);

__END_C

#endif
