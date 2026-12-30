#ifndef __AMBER_LAUNCHER_CORE_H
#define __AMBER_LAUNCHER_CORE_H

#include "core/stdint.h"
#include <core/common.h>

/******************************************************************************
 * FORWARD DECLARATION
 ******************************************************************************/

struct AppCore;
struct lua_State;

/******************************************************************************
 * HEADER DECLARATIONS
 ******************************************************************************/

__EXTERN_C

extern CAPI CBOOL
AmberLauncher_AvailableSpace(const char *path, uint64 *bytes);

extern CAPI void
AmberLauncher_Start(struct AppCore* pApp);

extern CAPI void
AmberLauncher_End(struct AppCore* pApp);

extern CAPI CBOOL
AmberLauncher_ActivateGame(struct AppCore* pApp, unsigned int dGameID);

extern CAPI CBOOL
AmberLauncher_DeactivateGame(struct AppCore* pApp);

extern CAPI CBOOL
AmberLauncher_SwitchGame(struct AppCore* pApp, unsigned int dGameID);

extern CAPI void
AmberLauncher_Test(struct AppCore* pApp);

extern CAPI void
AmberLauncher_ConfigureStart(struct AppCore* pApp);

extern CAPI void
AmberLauncher_Play(struct AppCore* pApp);

extern CAPI CBOOL
AmberLauncher_PollGameLaunches(struct AppCore *pApp, double fTime);

extern CAPI void
AmberLauncher_Update(struct AppCore* pApp, CBOOL bIsPostUpdate, CBOOL bGameUpdate);

extern CAPI void
AmberLauncher_ExecuteLua(struct AppCore *pApp, const char *sCommand);

extern CAPI SVar
AmberLauncher_GetGlobalVariable(struct AppCore *pApp, const char *sVarName);

extern CAPI CBOOL
AmberLauncher_SetGlobalVariable(
    struct AppCore *pApp,
    const char *sVarName,
    const SVar *pVar);

extern CAPI CBOOL
AmberLauncher_ProcessUISideButton(struct AppCore *pApp, unsigned int dButtonTag);

extern CAPI CBOOL
AmberLauncher_ExecuteSVarLuaFunction(struct AppCore *pApp, const SVar *pVar);

/**
 * @relatedalso AmberLauncher
 * @brief       Hashes a file and reports the cumulative byte count after each buffer.
 *
 * @param       sPath       Local file path.
 * @param       fnProgress  Optional synchronous progress callback.
 * @param       pContext    Caller state passed to the callback.
 * @return      Hex digest to free with free(), or NULL on failure.
 */
extern char *
AmberLauncher_SHA256_HashFileProgress(const char *sPath,
    void (*fnProgress)(void *pContext, uint64 dBytes), void *pContext);

/**
 * @relatedalso AmberLauncher
 * @brief       Hashes a file without reporting progress.
 *
 * @param       sPath  Local file path.
 * @return      Hex digest to free with free(), or NULL on failure.
 */
extern char *
AmberLauncher_SHA256_HashFile(const char *sPath);

extern CAPI struct AppCore *
AmberLauncher_LuaAppCore(struct lua_State *L);

extern CAPI void
AmberLauncher_Log(struct AppCore *pApp, const char *sFormat, ...);

__END_C

#endif
