#ifndef __AMBER_LAUNCHER_COMMAND_REGEDIT_H
#define __AMBER_LAUNCHER_COMMAND_REGEDIT_H

#include <core/common.h>

/******************************************************************************
 * FORWARD DECLARATION
 ******************************************************************************/

struct SCommand;
struct lua_State;

/******************************************************************************
 * HEADER DECLARATIONS
 ******************************************************************************/

__EXTERN_C

/**
 * @relatedalso             Commands
 * @brief                   Tweaks WIN32 registry (affects linux wine as well)
 * 
 * @param pSelf 
 * @param pArg 
 */
extern CAPI CBOOL
SCommand_Callback_RegEdit(const struct SCommand* pSelf, const SVar* pArgs, const unsigned int dNumArgs);

/**
 * @brief                   Lua Function to register keys
 * 
 * @param                   L 
 */
extern CAPI int 
LUA_SetRegistryKey(struct lua_State* L);

/**
 * @brief                   Lua Function to register keys
 * 
 * @param                   L 
 */
extern CAPI int 
LUA_GetRegistryKey(struct lua_State* L);

extern CAPI int LUA_GetGameBindings(struct lua_State *L);
extern CAPI int LUA_SetGameBinding(struct lua_State *L);
extern CAPI const char *GameBinding_KeyName(unsigned int code);

__END_C

#endif
