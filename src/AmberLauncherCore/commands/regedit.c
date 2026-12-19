#include <commands/regedit.h>

#include <core/command.h>
#include <core/opsys.h>

#include <string.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

CAPI CBOOL
SCommand_Callback_RegEdit(const SCommand* pSelf, const SVar* pArgs, const unsigned int dNumArgs)
{
    CBOOL bResult;
    UNUSED(pSelf);
    UNUSED(pArgs);
    UNUSED(dNumArgs);

    bResult = AmberLauncher_SetRegistryKey("2dacceloff",      0);
    bResult = AmberLauncher_SetRegistryKey("3DSoundAvailable",1);
    bResult = AmberLauncher_SetRegistryKey("D3DAvailable",    1);
    bResult = AmberLauncher_SetRegistryKey("Colored Lights",  0);
    bResult = AmberLauncher_SetRegistryKey("Use D3D",         1);
    bResult = AmberLauncher_SetRegistryKey("Disable3DSound",  0);
    bResult = AmberLauncher_SetRegistryKey("startinwindow",   0);

    return bResult;
}

CAPI int 
LUA_SetRegistryKey(lua_State *L)
{
    const char      *sKey   = luaL_checkstring(L, 1);
    const uint32    dValue  = (uint32)luaL_checkinteger(L, 2);
    CBOOL bResult;

    bResult = AmberLauncher_SetRegistryKey(sKey, dValue) == 0;
    if (!bResult)
    {
        return luaL_error(L, 
            "AmberLauncher_SetRegistryKey:%s,%d failed to execute properly",
            sKey, dValue);
    }

    lua_pushboolean(L, (CBOOL)bResult);
    return 1;
}

CAPI int 
LUA_GetRegistryKey(lua_State *L)
{
    const char *sKey   = luaL_checkstring(L, 1);
    uint32      dValue = 0;

    if (AmberLauncher_GetRegistryKey(sKey, &dValue) != 0)
    {
        return luaL_error(L, "AmberLauncher_GetRegistryKey failed to execute properly");
    }

    lua_pushinteger(L, dValue);
    return 1;
}


// MM7 stores key names as REG_SZ, while the capture widget uses virtual key codes.
static const char *const gameKeys[256] = {
    [8] = "BACKSPACE", [9] = "TAB", [13] = "RETURN", [17] = "CONTROL",
    [32] = "SPACE", [33] = "PAGE_UP", [34] = "PAGE_DOWN", [35] = "END",
    [36] = "HOME", [37] = "LEFT", [38] = "UP", [39] = "RIGHT", [40] = "DOWN",
    [45] = "INSERT", [46] = "DELETE",
    [48] = "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    [65] = "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
           "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    [107] = "+", [109] = "-", [110] = "DECIMAL",
    [112] = "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"
};

CAPI const char *GameBinding_KeyName(unsigned int code)
{
    return code < 256 ? gameKeys[code] : NULL;
}

static void ReadBinding(void *context, const char *name, const char *key)
{
    lua_State *L = context;
    for (unsigned int i = 0; i < 256; ++i)
    {
        if (gameKeys[i] && strcmp(gameKeys[i], key) == 0)
        {
            lua_pushinteger(L, i);
            lua_setfield(L, -2, name);
            return;
        }
    }
}

CAPI int LUA_GetGameBindings(lua_State *L)
{
    lua_newtable(L);
    AmberLauncher_ReadGameBindings(ReadBinding, L);
    return 1;
}

CAPI int LUA_SetGameBinding(lua_State *L)
{
    const char *name = luaL_checkstring(L, 1);
    const char *key = GameBinding_KeyName((unsigned int)luaL_checkinteger(L, 2));
    luaL_argcheck(L, strncmp(name, "KEY_", 4) == 0, 1, "Invalid game binding");
    luaL_argcheck(L, key != NULL, 2, "Unsupported game key");
    lua_pushboolean(L, AmberLauncher_WriteGameBinding(name, key) == 0);
    return 1;
}
