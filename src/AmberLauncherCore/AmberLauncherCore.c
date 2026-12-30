#include "core/luacommon.h"
#include "version.h"
#include <AmberLauncherCore.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>

#include <core/common.h>
#include <core/observer.h>
#include <core/vector.h>
#include <core/appcore.h>
#include <core/command.h>
#include <core/luainc.h>
#include <core/luastate.h>
#include <core/opsys.h>

#include <commands/archive.h>
#include <commands/config.h>
#include <commands/regedit.h>
#include <commands/music.h>
#include <commands/pe.h>

#include <ext/sha256.h>

static const char* STR_AL_GLOBAL    = "AL";
static const char* STR_AL_APPCORE   = "AL.AppCore";

#define AL_SHA_BUF 65536U

/******************************************************************************
 * STATIC DECLARATIONS
 ******************************************************************************/

static int
_LUA_LaunchGame(lua_State *L);

static CBOOL
_SCommand_Callback_Null(const SCommand* pSelf, const SVar* pArgs, const unsigned int dNumArgs)
{
    UNUSED(pSelf);
    UNUSED(pArgs);
    UNUSED(dNumArgs);

    printf("[Launcher] Null command call\n");

    return CTRUE;
}

static const CommandFunc 
SVector_DefaultCommandCallbacks[] =
{
    _SCommand_Callback_Null,
    /* SCommand_Callback_Archive, */
    /* SCommand_Callback_ConvertMusic, */
    /* SCommand_Callback_RegEdit, */
    /* SCommand_Callback_TweakConfig */
};

static const char* 
SVector_DefaultCommandCallbackNames[] =
{
    "Null",
    /* "ExtractArchives", */
    /* "ConvertMusic", */
    /* "RegistryTweaks", */
    /* "ConfigTweaks" */
};

static const size_t SVector_DefaultCommandCallbacks_Size = 
    sizeof(SVector_DefaultCommandCallbacks) / sizeof(SVector_DefaultCommandCallbacks[0]);

#define SVECTOR_MAX_COMMANDS 32
static SVector tConfigureCommandList;

static int 
_predicate(const void* pElement, const void* pCtx)
{
    SCommand* pObject = (SCommand*)pElement;
    const char* sName = (const char*)pCtx;
    const int dResult = strcmp(pObject->sName, sName);
    return dResult == 0;
}

static CBOOL
_SCommand_Callback_LuaCall(const SCommand* pSelf, const SVar* pArgs, const unsigned int dNumArgs)
{
    const int dLuaRef   = pSelf->dLuaRef;
    struct lua_State *L = NULL;
    CBOOL bResult       = CFALSE;

    UNUSED(dNumArgs);

    if (IS_VALID(pArgs) && pArgs->eType == CTYPE_VOID)
    {
        L = (lua_State*)pArgs->uData._void;
        assert(IS_VALID(L));
    }

    /* Push the Lua function onto the stack using the reference */
    lua_rawgeti(L, LUA_REGISTRYINDEX, dLuaRef);

    if (lua_pcall(L, 0, 1, 0) != LUA_OK)
    {
        /* Handle error */
        fprintf
        (
            stderr, 
            "[Launcher] Error calling Lua command '%s': %s\n", pSelf->sName,
            lua_tostring(L, -1)
        );
        lua_pop(L, 1);
        return CFALSE;
    }

    /* Handle 'bool' return from lua call */
    if (lua_isboolean(L, -1))
    {
        bResult = (CBOOL)lua_toboolean(L, -1);
    }
    lua_pop(L, 1);

    return bResult;
}

static void
_SCommand_Dispose(const SCommand* pCommand)
{
    if (SCommand_IsFlagSet(pCommand, SCOMMAND_FLAG_LUA))
    {
        AppCore* pAppCore = (AppCore*)pCommand->pOwner;
        luaL_unref(pAppCore->pLuaState->pState, LUA_REGISTRYINDEX, pCommand->dLuaRef);
    }
    free((void*)pCommand->sName);
}

static CBOOL
_SCommand_AddToList(const char* sName, CommandFunc cbCmdFunction, void* pOwner, int dLuaRef, int dPriority)
{
    long dSVecFoundIndex;
    SCommand tCommand;
    char* sNameCopy = (char*)malloc(strlen(sName) + 1);

    if (!sNameCopy)
    {
        return CFALSE;
    }
    strcpy(sNameCopy, sName);

    tCommand.sName          = sNameCopy;
    tCommand.dFlags         = dLuaRef > 0 ? SCOMMAND_FLAG_LUA : SCOMMAND_FLAG_NULL;
    tCommand.dLuaRef        = dLuaRef;
    tCommand.dPriority      = dPriority;
    tCommand.dNumArgs       = 0;
    tCommand.pOwner         = pOwner;
    tCommand.cbExecuteFunc  = cbCmdFunction;

    /* Overwrite existing */
    dSVecFoundIndex = SVector_FindByPredicate(&tConfigureCommandList, _predicate, sName);
    if (dSVecFoundIndex != -1)
    {
        SCommand* pObj = (SCommand*)SVector_Get(&tConfigureCommandList, (size_t)dSVecFoundIndex);
        _SCommand_Dispose(pObj);
        *pObj = tCommand;
        return CTRUE;
    }

    /* Add new element */
    if (SVector_Reserve(&tConfigureCommandList, SVector_GetSize(&tConfigureCommandList) + 1) != 0)
    {
        free(sNameCopy);
        return CFALSE;
    }
    SVector_PushBack(&tConfigureCommandList, &tCommand);

    return CTRUE;
}

static int
_LUA_CommandAdd(struct lua_State* L)
{
    int dPriority           = 0;
    int dLuaFuncRef         = 0;
    void* pAppCore          = NULL; /*!< AppCore */
    const char* sCmdName    = luaL_checkstring(L, 1);

    luaL_checktype(L, 2, LUA_TFUNCTION);
    dPriority = (int)luaL_optinteger(L, 3, 0);

    lua_pushvalue(L, 2);
    dLuaFuncRef = luaL_ref(L, LUA_REGISTRYINDEX);

    lua_getfield(L, LUA_REGISTRYINDEX, STR_AL_APPCORE);
    pAppCore = lua_touserdata(L, -1);
    lua_pop(L, 1);

    if (!_SCommand_AddToList(sCmdName, _SCommand_Callback_LuaCall, pAppCore, dLuaFuncRef, dPriority))
    {
        luaL_unref(L, LUA_REGISTRYINDEX, dLuaFuncRef);
        return luaL_error(L, "Failed to register command: %s", sCmdName);
    }

    return 0;
}

static int
_LUA_CommandRemove(lua_State* L)
{
    const char* sName = luaL_checkstring(L, 1);
    long dIndex      = SVector_FindByPredicate(&tConfigureCommandList, _predicate, sName);

    if (dIndex == -1)
    {
        lua_pushboolean(L, CFALSE);
        return 1;
    }

    _SCommand_Dispose((SCommand*)SVector_Get(&tConfigureCommandList, (size_t)dIndex));
    lua_pushboolean(L, SVector_Erase(&tConfigureCommandList, (size_t)dIndex) == 0);
    return 1;
}

static int 
_LUA_GetTableOfCommands(struct lua_State* L)
{
    int dLuaIndex = 1;

    lua_newtable(L);

    SVector_ForEach(&tConfigureCommandList)
    {
        SVector_InitIterator(SCommand, &tConfigureCommandList);

        lua_newtable(L);

        lua_pushstring(L, SVECTOR_ITERATOR->sName);
        lua_setfield(L, -2, "name");

        lua_pushinteger(L, SVECTOR_ITERATOR->dPriority);
        lua_setfield(L, -2, "priority");

        lua_rawseti(L, -2, dLuaIndex);
        dLuaIndex++;
    }

    return 1;
}

static void
_DisposeRecursive(lua_State *L, SVar *pVar)
{
    size_t i;
    assert(IS_VALID(pVar));

    switch (pVar->eType)
    {
        case CTYPE_CONST_CHAR:
            if (pVar->dFlags & SVAR_FLAG_OWNED)
            {
                free((void*)SVAR_GET_CONSTCHAR(*pVar));
            }
            break;
        case CTYPE_LUAREF:
            luaL_unref(L, LUA_REGISTRYINDEX, SVAR_GET_LUAREF(*pVar));
            break;

        case CTYPE_LUATABLE:
        {
            SVarTable *pTable = pVar->uData._void;
            assert(IS_VALID(pTable));

            for (i = 0; i < pTable->dCount; ++i)
            {
                _DisposeRecursive(L,&pTable->pEntries[i].tKey);
                _DisposeRecursive(L,&pTable->pEntries[i].tValue);
            }

            if (pTable->dLuaRef != LUA_REFNIL)
            {
                luaL_unref(L, LUA_REGISTRYINDEX, pTable->dLuaRef);
            }

            free(pTable->pEntries);
            free(pTable);
        }
        break;

        default:
            break;
    }
    pVar->eType = CTYPE_NULL;
}

static int
_LUA_UICall(lua_State* L)
{
    AppCore *pAppCore       = NULL;
    SVar    *pVarArgs       = NULL;
    uint32   dID            = 0;
    unsigned int i          = 0;
    unsigned int dNumArgs   = 0;
    SVarKeyBundle tRetVal;

    /* AppCore struct */
    lua_getfield(L, LUA_REGISTRYINDEX, STR_AL_APPCORE);
    pAppCore = lua_touserdata(L, -1);
    lua_pop(L, 1);

    if (pAppCore->cbUIEvent == NULL)
    {
        return luaL_error(L, "Appcore->cbUIEvent is NULL");
    }

    /* Ensure first argument as event name */
    dID = (uint32)luaL_checkinteger(L, 1);

    /* Acquire variadic args from lua */
    /** @todo this code repeats twice here, refactor */
    {
        unsigned int    dTop;

        dTop            = lua_gettop(L);
        pVarArgs        = (SVar*)calloc(dTop, sizeof(SVar));

        assert(pVarArgs);

        /* Loop through variadic args */
        for(i = 2; i <= dTop; i++)
        {
            if (lua_isnumber(L, i))
            {
                lua_Number fNum = lua_tonumber(L, i);
                SVAR_DOUBLE(pVarArgs[dNumArgs], fNum);
                dNumArgs++;
            }
            else if (lua_isboolean(L, i))
            {
                int bArg = lua_toboolean(L, i);
                printf("%s\n", bArg ? "true" : "false");
                SVAR_BOOL(pVarArgs[dNumArgs], bArg);
                dNumArgs++;
            }
            else if (lua_isstring(L, i))
            {
                const char* sArg = lua_tostring(L, i);
                printf("%s\n", sArg);
                SVAR_CONSTCHAR(pVarArgs[dNumArgs], sArg);
                dNumArgs++;
            }
            else
            {
                if (!SLuaState_LuaObjectToSVar(pAppCore->pLuaState, &pVarArgs[dNumArgs],i,  0)) {
                    printf("unsupported\n");
                }
                else
                {
                    printf("marshal[%d]: type %d\n", i, pVarArgs[dNumArgs].eType);
                    ++dNumArgs;
                }
            }
        }
    }

    /* Return Variable */
    tRetVal = pAppCore->cbUIEvent(pAppCore, dID, pVarArgs, dNumArgs);

    lua_createtable(L, 0, (int)tRetVal.dCount);
    for (i = 0; i < tRetVal.dCount; ++i)
    {
        SLuaState_PushVariable(pAppCore->pLuaState, &tRetVal.tKeys[i].tVar);
        lua_setfield(L, -2, tRetVal.tKeys[i].sKey); /* t[key] = value */
        if (tRetVal.tKeys[i].tVar.dFlags & SVAR_FLAG_OWNED)
        {
            _DisposeRecursive(L, &tRetVal.tKeys[i].tVar);
        }
    }

    /* Cleanup */
    for(i = 0; i < dNumArgs; i++)
    {
        _DisposeRecursive(L, &pVarArgs[i]);
    }
    free(pVarArgs);

    return 1;
}

/* Call any event from lua */
static int
_LUA_EventCall(lua_State* L)
{
    const char     *sEventName;
    AppCore        *pAppCore = NULL;
    SVar           *pVarArgs = NULL;
    unsigned int    dNumArgs = 0;
    unsigned int    i;

    /* AppCore struct */
    lua_getfield(L, LUA_REGISTRYINDEX, STR_AL_APPCORE);
    pAppCore = lua_touserdata(L, -1);
    lua_pop(L, 1);

    /* Ensure first argument as event name */
    sEventName = luaL_checkstring(L, 1);

    /* Acquire variadic args from lua */
    {
        unsigned int    dTop;
        unsigned int    dType;

        dTop            = lua_gettop(L);
        dType           = 0;
        pVarArgs        = (SVar*)calloc(dTop, sizeof(SVar));

        assert(pVarArgs);

        /* Loop through variadic args */
        for(i = 2; i <= dTop; i++)
        {
            dType = lua_type(L, i);
            printf("[Launcher] Arg[%d]: %s -> ", i, lua_typename(L, dType));

            if (lua_isnumber(L, i))
            {
                lua_Number fNum = lua_tonumber(L, i);
                printf("%.2f\n", fNum);
                SVAR_DOUBLE(pVarArgs[dNumArgs], fNum);
                dNumArgs++;
            }
            else if (lua_isboolean(L, i))
            {
                int bArg = lua_toboolean(L, i);
                printf("%s\n", bArg ? "true" : "false");
                SVAR_BOOL(pVarArgs[dNumArgs], bArg);
                dNumArgs++;
            }
            else if (lua_isstring(L, i))
            {
                const char* sArg = lua_tostring(L, i);
                printf("%s\n", sArg);
                SVAR_CONSTCHAR(pVarArgs[dNumArgs], sArg);
                dNumArgs++;
            }
            else
            {
                switch (dType)
                {
                    case LUA_TTABLE:
                    case LUA_TFUNCTION:
                    case LUA_TUSERDATA:
                        {
                            const void* pLuaObj;

                            /* Get pointer to lua object (debug) */
                            lua_pushvalue(L, i);
                            pLuaObj = lua_topointer(L, -1);
                            lua_pop(L, 1);
                            printf("%p\n", pLuaObj);

                            /* Store reference */
                            SVAR_LUAREF(pVarArgs[dNumArgs], L, i);
                            dNumArgs++;
                        }
                        break;

                    default:
                        printf("???\n");
                        break;
                }
            }
        }
    }

    SSubject_Notify(pAppCore->pOnUserEventNotifier, 0, (void*)sEventName);
    SLuaState_CallEventArgs(pAppCore->pLuaState, sEventName, pVarArgs, dNumArgs);

    /* Cleanup */
    for(i = 0; i < dNumArgs; i++)
    {
        if (pVarArgs[i].eType == CTYPE_LUAREF)
        {
            luaL_unref(L, LUA_REGISTRYINDEX, SVAR_GET_LUAREF(pVarArgs[i]));
        }
    }
    free(pVarArgs);

    return 0;
}

static int
_LUA_CommandCall(lua_State* L)
{
    long dSVecFoundIndex     = 0;
    const char      *sKey    = luaL_checkstring(L, 1);
    CBOOL           bResult  = CTRUE;

    dSVecFoundIndex = SVector_FindByPredicate(&tConfigureCommandList, _predicate, sKey);
    if (dSVecFoundIndex != -1)
    {
        SCommand tCommand = *(SCommand*)SVector_Get(&tConfigureCommandList, (size_t)dSVecFoundIndex);
        SVar tArg;

        /* Keep the running command valid if its callback changes the registry. */
        tCommand.sName = sKey;
        SVAR_VOID(tArg, L, sizeof(lua_State*));
        bResult = tCommand.cbExecuteFunc(&tCommand, &tArg, 1);
        printf("[Launcher] Calling [%s]: %s\n", sKey, bResult ? "success!" : "fail.");
    }
    else
    {
        return luaL_error(L, "LUA_CallCommand failed to find element %s", sKey);
    }

    lua_pushboolean(L, (int)bResult);

    return 1;
}

static int
_LUA_SetLaunchCommand(lua_State* L)
{
    const char     *sNewLaunchCmd;
    AppCore        *pAppCore = NULL;

    /* AppCore struct */
    lua_getfield(L, LUA_REGISTRYINDEX, STR_AL_APPCORE);
    pAppCore = lua_touserdata(L, -1);
    lua_pop(L, 1);

    sNewLaunchCmd = luaL_checkstring(L, 1);
    AppCore_SetLaunchCommand(pAppCore, sNewLaunchCmd);

    return 0;
}

static int
_LUA_LaunchGame(lua_State *L)
{
    const char  *sCommand   = luaL_checkstring(L, 1);
    const char  *sDirectory = luaL_checkstring(L, 2);
    AppCore     *pAppCore   = AmberLauncher_LuaAppCore(L);
    SGameLaunch *pLaunch    = calloc(1, sizeof(*pLaunch));

    if (pLaunch == NULL)
    {
        return luaL_error(L, "Failed to allocate game launch");
    }
    pLaunch->bCloseOnLaunch = lua_toboolean(L, 3) ? CTRUE : CFALSE;
    pLaunch->fDeadline      = -1;
    if (!AmberLauncher_ProcessLaunch(sCommand, sDirectory, &pLaunch->tProcess))
    {
        pAppCore->bLaunchError    = CTRUE;
        pAppCore->dLaunchExitCode = 0;
        free(pLaunch);
        lua_pushboolean(L, 0);
        return 1;
    }
    pLaunch->pNext          = pAppCore->pGameLaunches;
    pAppCore->pGameLaunches = pLaunch;
    lua_pushboolean(L, 1);
    return 1;
}

static int
_LUA_GetLaunchCommand(lua_State* L)
{
    AppCore        *pAppCore = NULL;

    /* AppCore struct */
    lua_getfield(L, LUA_REGISTRYINDEX, STR_AL_APPCORE);
    pAppCore = lua_touserdata(L, -1);
    lua_pop(L, 1);

    lua_pushstring(L, pAppCore->sLaunchCmd);

    return 1;
}

static int
_LUA_SystemCall(struct lua_State* L)
{
    const char* sCmd    = luaL_checkstring(L, 1);
    int         dResult = 0;

    dResult             = AmberLauncher_RunSystemCommand(sCmd);

    lua_pushnumber(L, (int)dResult);

    return 1;
}

static int
_LUA_SwitchGame(lua_State* L)
{
    lua_Integer dGameID = luaL_checkinteger(L, 1);
    AppCore* pAppCore   = NULL;

    if (dGameID <= 0 || (lua_Unsigned)dGameID > UINT_MAX)
    {
        lua_pushboolean(L, CFALSE);
        return 1;
    }
    lua_getfield(L, LUA_REGISTRYINDEX, STR_AL_APPCORE);
    pAppCore = (AppCore*)lua_touserdata(L, -1);
    lua_pop(L, 1);
    lua_pushboolean(L, AmberLauncher_SwitchGame(pAppCore, (unsigned int)dGameID));
    return 1;
}

static int
_LUA_SHA256HashFile(lua_State* L)
{
    const char* sPath = luaL_checkstring(L, 1);
    char* sHash       = AmberLauncher_SHA256_HashFile(sPath);

    lua_pushstring(L, sHash);
    free(sHash);
    return 1;
}

static int
_LUA_Sleep(lua_State* L)
{
    lua_Number fSeconds = luaL_checknumber(L, 1);

    luaL_argcheck(L, fSeconds >= 0 && fSeconds <= (lua_Number)UINT_MAX / 1000, 1, "invalid duration");
    AmberLauncher_Sleep((unsigned int)(fSeconds * 1000));
    return 0;
}

static int
_LUA_CreateDesktopLink(lua_State *L)
{
    lua_pushboolean(L, AmberLauncher_CreateDesktopLink(
        luaL_checkstring(L, 1), luaL_checkstring(L, 2), luaL_checkstring(L, 3),
        luaL_checkstring(L, 4), luaL_checkstring(L, 5)));
    return 1;
}

static const 
luaL_Reg AL[] = 
{
    {"SystemCall",                  _LUA_SystemCall             },
    {"CommandAdd",                  _LUA_CommandAdd             },
    {"CommandRemove",               _LUA_CommandRemove          },
    {"SwitchGame",                  _LUA_SwitchGame             },
    {"CommandCall",                 _LUA_CommandCall            },
    {"GetTableOfCommands",          _LUA_GetTableOfCommands     },
    {"EventCall",                   _LUA_EventCall              },
    {"UICall",                      _LUA_UICall                 },
    {"SetLaunchCommand",            _LUA_SetLaunchCommand       },
    {"GetLaunchCommand",            _LUA_GetLaunchCommand       },
    {"LaunchGame",                  _LUA_LaunchGame             },
    {"SetLargeAddressAware",        LUA_SetLargeAddressAware    },
    {"GetGameBindings",             LUA_GetGameBindings         },
    {"SetGameBinding",              LUA_SetGameBinding          },
    {"SetRegistryKey",              LUA_SetRegistryKey          },
    {"GetRegistryKey",              LUA_GetRegistryKey          },
    {"ConvertMP3ToWAV",             LUA_ConvertMP3ToWAV         },
    {"SHA256HashFile",              _LUA_SHA256HashFile         },
    {"Sleep",                       _LUA_Sleep                  },
    {"CreateDesktopLink",           _LUA_CreateDesktopLink      },
    {"ArchiveExtract",              LUA_ArchiveExtract          },
    {"AvailableSpace",              LUA_AvailableSpace           },
    {"ArchiveEntries",              LUA_ArchiveEntries           },
    {"ArchiveManifest",             LUA_ArchiveManifest         },
    {"INILoad",                     LUA_INILoad                 },
    {"INISave",                     LUA_INISave                 },
    {"INIClose",                    LUA_INIClose                },
    {"INIGet",                      LUA_INIGet                  },
    {"INISet",                      LUA_INISet                  },
    {NULL, NULL}
};

static void
_SHA256toHex(const unsigned char *sDigestIn, char *sHexOut)
{
    static const char tbl[] = "0123456789abcdef";
    size_t i;

    for (i = 0; i < SHA256_HASH_SIZE; ++i)
    {
        sHexOut[i * 2]     = tbl[sDigestIn[i] >> 4];
        sHexOut[i * 2 + 1] = tbl[sDigestIn[i] & 0x0F];
    }
    sHexOut[SHA256_HASH_SIZE * 2] = '\0';
}

CAPI void
AmberLauncher_Start(AppCore* pAppCore)
{
    size_t i = 0;
    SVar tScriptsLoaded;
    SVar tGameID;

    /* Register C functions to lua */
    luaL_newlib(pAppCore->pLuaState->pState, AL);
    lua_setglobal(pAppCore->pLuaState->pState, STR_AL_GLOBAL);

    /* Debug const */
#if defined(NDEBUG)
    lua_pushboolean(pAppCore->pLuaState->pState, 0);
#else
    lua_pushboolean(pAppCore->pLuaState->pState, 1);
#endif
    lua_setglobal(pAppCore->pLuaState->pState, "_DEBUG");

    /* Build */
    lua_pushstring(pAppCore->pLuaState->pState, BUILD_NUMBER);
    lua_setglobal(pAppCore->pLuaState->pState, "_BUILD_NUMBER");

    lua_pushliteral(pAppCore->pLuaState->pState, AL_PLATFORM);
    lua_setglobal(pAppCore->pLuaState->pState, "LAUNCHER_PLATFORM");
    lua_pushliteral(pAppCore->pLuaState->pState, AL_LAUNCHER_NAME);
    lua_setglobal(pAppCore->pLuaState->pState, "LAUNCHER_NAME");
    lua_pushliteral(pAppCore->pLuaState->pState, AL_EXECUTABLE);
    lua_setglobal(pAppCore->pLuaState->pState, "LAUNCHER_EXECUTABLE");

    /* OS */
#if defined(_WIN32) || defined(_WIN64)
    lua_pushstring(pAppCore->pLuaState->pState, "Windows");
#elif defined(__linux__)
    lua_pushstring(pAppCore->pLuaState->pState, "Linux");
#else
    lua_pushstring(pAppCore->pLuaState->pState, "Unknown");
#endif
    lua_setglobal(pAppCore->pLuaState->pState, "_OS_NAME");

    /* Register pAppCore */
    lua_pushlightuserdata(pAppCore->pLuaState->pState, (void*)pAppCore);
    lua_setfield(pAppCore->pLuaState->pState, LUA_REGISTRYINDEX, STR_AL_APPCORE);

    LUA_REGISTER_INIConfig(pAppCore->pLuaState->pState);

    /* Command database */
    SVector_Init(&tConfigureCommandList, sizeof(SCommand));
    SVector_Reserve(&tConfigureCommandList, SVECTOR_MAX_COMMANDS);
    for (i = 0; i < SVector_DefaultCommandCallbacks_Size; i++)
    {
        _SCommand_AddToList(
            SVector_DefaultCommandCallbackNames[i],
            SVector_DefaultCommandCallbacks[i],
            pAppCore,
            0,
            (int)i);
    }

    /* Lua State */
    if (!SLuaState_Init(pAppCore->pLuaState))
    {
        return;
    }

    /* Prepare the selected game before dispatching its initialization handlers. */
    if (!SLuaState_CallReferencedFunction(
            pAppCore->pLuaState, SLUA_FUNC_APP_SCRIPTS_LOADED, &tScriptsLoaded) ||
        !SVAR_IS_BOOL(tScriptsLoaded) || !SVAR_GET_BOOL(tScriptsLoaded))
    {
        SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_GAME_RESET, NULL);
        return;
    }

    SLuaState_CallEvent(pAppCore->pLuaState, ELuaFunctionEventTypeStrings[SLUA_EVENT_INIT]);
    tGameID = AmberLauncher_GetGlobalVariable(pAppCore, "GAME_MOD_ID");
    if (!SVAR_IS_DOUBLE(tGameID) ||
        !AmberLauncher_ActivateGame(pAppCore, (unsigned int)SVAR_GET_DOUBLE(tGameID)))
    {
        AmberLauncher_DeactivateGame(pAppCore);
        return;
    }
    SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_POST_APPINIT,NULL);
}

CAPI CBOOL
AmberLauncher_ActivateGame(AppCore* pAppCore, unsigned int dGameID)
{
    SVar tGameID;
    CBOOL bSuccess;

    if (pAppCore->bChangingGame || dGameID == 0)
    {
        return CFALSE;
    }
    if (pAppCore->dActiveGameID == dGameID)
    {
        return CTRUE;
    }
    if (pAppCore->dActiveGameID != 0)
    {
        return CFALSE;
    }

    pAppCore->dActiveGameID = dGameID;
    pAppCore->bChangingGame = CTRUE;
    SVAR_UINT(tGameID, dGameID);
    bSuccess = SLuaState_CallEventArgs(
        pAppCore->pLuaState,
        ELuaFunctionEventTypeStrings[SLUA_EVENT_GAME_ACTIVATED],
        &tGameID,
        1
    );
    pAppCore->bChangingGame = CFALSE;
    return bSuccess;
}

CAPI CBOOL
AmberLauncher_DeactivateGame(AppCore* pAppCore)
{
    SVar tGameID;
    CBOOL bSuccess;

    if (pAppCore->bChangingGame || pAppCore->dActiveGameID == 0)
    {
        return CFALSE;
    }

    pAppCore->bChangingGame = CTRUE;
    SVAR_UINT(tGameID, pAppCore->dActiveGameID);
    bSuccess = SLuaState_CallEventArgs(
        pAppCore->pLuaState,
        ELuaFunctionEventTypeStrings[SLUA_EVENT_GAME_DEACTIVATED],
        &tGameID,
        1
    );
    if (!SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_GAME_RESET, NULL))
    {
        bSuccess = CFALSE;
    }
    pAppCore->dActiveGameID = 0;
    pAppCore->bChangingGame = CFALSE;
    return bSuccess;
}

static CBOOL
_CallGameFunction(AppCore* pAppCore, ELuaFunctionRefType eFunction, unsigned int dGameID)
{
    SVar tGameID;
    SVar tResult;
    CBOOL bSuccess;

    SVAR_UINT(tGameID, dGameID);
    pAppCore->bChangingGame = CTRUE;
    bSuccess = SLuaState_CallReferencedFunctionArgs(pAppCore->pLuaState, eFunction, &tResult, &tGameID, 1);
    pAppCore->bChangingGame = CFALSE;
    return bSuccess && SVAR_IS_BOOL(tResult) && SVAR_GET_BOOL(tResult);
}

CAPI CBOOL
AmberLauncher_SwitchGame(AppCore* pAppCore, unsigned int dGameID)
{
    unsigned int dPrevious = pAppCore->dActiveGameID;

    if (pAppCore->bChangingGame || dGameID == 0)
    {
        return CFALSE;
    }
    if (dPrevious == dGameID)
    {
        return CTRUE;
    }
    if (pAppCore->pGameLaunches != NULL)
    {
        AmberLauncher_Log(pAppCore, "[Game] Close the running game before switching games.\n");
        return CFALSE;
    }
    if (!_CallGameFunction(pAppCore, SLUA_FUNC_GAME_LOAD, dGameID))
    {
        return CFALSE;
    }
    if (dPrevious != 0 && !AmberLauncher_DeactivateGame(pAppCore))
    {
        return CFALSE;
    }
    if (_CallGameFunction(pAppCore, SLUA_FUNC_GAME_PREPARE, dGameID) &&
        AmberLauncher_ActivateGame(pAppCore, dGameID) &&
        _CallGameFunction(pAppCore, SLUA_FUNC_GAME_READY, dGameID))
    {
        return CTRUE;
    }

    if (pAppCore->dActiveGameID != 0)
    {
        if (!AmberLauncher_DeactivateGame(pAppCore))
        {
            return CFALSE;
        }
    }
    else
    {
        SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_GAME_RESET, NULL);
    }
    if (dPrevious != 0 && _CallGameFunction(pAppCore, SLUA_FUNC_GAME_PREPARE, dPrevious) &&
        AmberLauncher_ActivateGame(pAppCore, dPrevious))
    {
        _CallGameFunction(pAppCore, SLUA_FUNC_GAME_READY, dPrevious);
        return CFALSE;
    }
    if (pAppCore->dActiveGameID != 0)
    {
        AmberLauncher_DeactivateGame(pAppCore);
    }
    else
    {
        SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_GAME_RESET, NULL);
    }
    return CFALSE;
}

CAPI void
AmberLauncher_End(AppCore* pAppCore)
{
    /* Lua stuff */
    AmberLauncher_DeactivateGame(pAppCore);
    SLuaState_CallEvent(pAppCore->pLuaState, ELuaFunctionEventTypeStrings[SLUA_EVENT_DESTROY]);
    SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_APPDESTROY,NULL);
    SVector_ForEach(&tConfigureCommandList)
    {
        SVector_InitIterator(SCommand, &tConfigureCommandList);
        _SCommand_Dispose(SVECTOR_ITERATOR);
    }

    /* Other shit */
    SVector_Cleanup(&tConfigureCommandList);
    SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_POST_APPDESTROY,NULL);
}

CAPI void
AmberLauncher_Test(AppCore* pAppCore)
{
    UNUSED(pAppCore);
    /* if (pAppCore->pText)
    {
        textview_printf(pAppCore->pText, "Library call\n");
    } */

    /* SCommand_Callback_ConvertMusic(NULL,NULL); */
}

CAPI void
AmberLauncher_ConfigureStart(AppCore* pAppCore)
{
    SVar tRetVal;

    if (pAppCore->dActiveGameID == 0)
    {
        return;
    }

    SLuaState_CallEvent(
        pAppCore->pLuaState, 
        ELuaFunctionEventTypeStrings[SLUA_EVENT_CONFIGURE_BEFORE]
    );

    SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_APPCONFIGURE,&tRetVal);

    if (SVAR_IS_NULL(tRetVal))
    {
        SLuaState_CallEvent(
            pAppCore->pLuaState,
            ELuaFunctionEventTypeStrings[SLUA_EVENT_CONFIGURE_AFTER]
        );
        SLuaState_CallReferencedFunction(
            pAppCore->pLuaState,
            SLUA_FUNC_POST_APPCONFIGURE,
            NULL
        );
    }
    else
    {
        SLuaState_CallEventArgs(
            pAppCore->pLuaState,
            ELuaFunctionEventTypeStrings[SLUA_EVENT_CONFIGURE_AFTER],
            &tRetVal,
            1
        );
        SLuaState_CallReferencedFunctionArgs(
            pAppCore->pLuaState,
            SLUA_FUNC_POST_APPCONFIGURE,
            NULL,
            &tRetVal,
            1
        );
    }

    fflush(stderr);
}

CAPI void
AmberLauncher_Play(AppCore* pAppCore)
{
    if (pAppCore->dActiveGameID == 0)
    {
        return;
    }
    SLuaState_CallEvent(
        pAppCore->pLuaState, 
        ELuaFunctionEventTypeStrings[SLUA_EVENT_PLAY]
    );
    SLuaState_CallReferencedFunction(pAppCore->pLuaState, SLUA_FUNC_PLAY,NULL);
}

CAPI CBOOL
AmberLauncher_PollGameLaunches(AppCore *pAppCore, double fTime)
{
    SGameLaunch **ppLaunch = &pAppCore->pGameLaunches;
    CBOOL        bClose   = CFALSE;

    while (*ppLaunch != NULL)
    {
        SGameLaunch  *pLaunch   = *ppLaunch;
        unsigned long dExitCode = 0;
        int           dState    = AmberLauncher_ProcessPoll(&pLaunch->tProcess, &dExitCode);

        if (pLaunch->fDeadline < 0)
        {
            pLaunch->fDeadline = fTime + 2;
        }
        if (pLaunch->fDeadline > 0 && (dState != 0 || fTime >= pLaunch->fDeadline))
        {
            if (dState < 0 || dExitCode != 0)
            {
                pAppCore->bLaunchError    = CTRUE;
                pAppCore->dLaunchExitCode = dExitCode;
                if (dState < 0)
                {
                    AmberLauncher_Log(pAppCore, "[Game] Failed to monitor game startup.\n");
                }
                else
                {
                    AmberLauncher_Log(pAppCore, "[Game] Game launch failed (exit code %lu).\n", dExitCode);
                }
            }
            else if (pLaunch->bCloseOnLaunch)
            {
                bClose = CTRUE;
            }
            pLaunch->fDeadline = 0;
        }
        if (dState != 0)
        {
            *ppLaunch = pLaunch->pNext;
            AmberLauncher_ProcessClose(&pLaunch->tProcess);
            free(pLaunch);
        }
        else
        {
            ppLaunch = &pLaunch->pNext;
        }
    }
    return bClose;
}

CAPI void
AmberLauncher_Update(struct AppCore* pAppCore, CBOOL bIsPostUpdate, CBOOL bGameUpdate)
{
    SVar tGameUpdate;
    SVAR_BOOL(tGameUpdate, bGameUpdate);

    if (!bIsPostUpdate)
    {
        SLuaState_CallEventArgs(
            pAppCore->pLuaState, 
            ELuaFunctionEventTypeStrings[SLUA_EVENT_UPDATE_BEFORE], &tGameUpdate, 1
        );
    
        SLuaState_CallReferencedFunction(
            pAppCore->pLuaState, 
            SLUA_FUNC_UPDATE_START,
            NULL);

        return;
    }

    SLuaState_CallReferencedFunction(
        pAppCore->pLuaState, 
        SLUA_FUNC_UPDATE_END,
        NULL);
    
    SLuaState_CallEventArgs(
        pAppCore->pLuaState, 
        ELuaFunctionEventTypeStrings[SLUA_EVENT_UPDATE_AFTER], &tGameUpdate, 1
    );
}

CAPI void
AmberLauncher_ExecuteLua(AppCore *pApp, const char *sCommand)
{
    SLuaState_ExecuteCode(pApp->pLuaState, sCommand);
}

CAPI SVar
AmberLauncher_GetGlobalVariable(AppCore *pApp, const char *sVarName)
{
    SLuaVar tLuaVar;
    SVar    tRetVar;

    assert(pApp);

    SLuaState_GetGlobalVariable(pApp->pLuaState, sVarName, &tLuaVar);

    /* Convert to Svar */
    switch(tLuaVar.type)
    {
        case SLUA_TYPE_BOOL:
            SVAR_BOOL(tRetVar, tLuaVar.data.boolean);
            break;
        case SLUA_TYPE_NUMBER:
            SVAR_DOUBLE(tRetVar, tLuaVar.data.num);
            break;
        case SLUA_TYPE_STRING:
            SVAR_CONSTCHAR(tRetVar, tLuaVar.data.str);
            break;
        default:
            SVAR_NULL(tRetVar);
            break;
    }

    return tRetVar;
}

CAPI CBOOL
AmberLauncher_SetGlobalVariable(
    AppCore *pApp,
    const char *sVarName,
    const SVar *pVar)
{
    CBOOL bResult;
    
    assert(pApp);
    assert(pVar);

    bResult = SLuaState_SetGlobalVariable(pApp->pLuaState, sVarName, pVar);

    return bResult;
}

CAPI CBOOL
AmberLauncher_ProcessUISideButton(AppCore *pApp, unsigned int dButtonTag)
{
    SVar tVarButtonTag;
    SVar tVarRet;

    assert(IS_VALID(pApp));

    SVAR_UINT32(tVarButtonTag, dButtonTag);
    SLuaState_CallReferencedFunctionArgs(
        pApp->pLuaState,
        SLUA_FUNC_SIDEBUTTON,
        &tVarRet,
        &tVarButtonTag,
        1
    );

    if (SVAR_IS_NULL(tVarRet))
    {
        return CFALSE;
    }

    return SVAR_GET_BOOL(tVarRet);
}

CAPI CBOOL
AmberLauncher_ExecuteSVarLuaFunction(struct AppCore *pApp, const SVar *pVar)
{
    assert(IS_VALID(pApp));
    assert(IS_VALID(pVar));

    if (!SVAR_IS_LUAREF(*pVar))
    {
        return CFALSE;
    }

    if (!SLuaState_ExecuteLuaFunction(pApp->pLuaState, SVAR_GET_LUAREF(*pVar)))
    {
        return CFALSE;
    }

    return CTRUE;
}

CAPI AppCore *
AmberLauncher_LuaAppCore(lua_State *L)
{
    AppCore *pApp;

    lua_getfield(L, LUA_REGISTRYINDEX, STR_AL_APPCORE);
    pApp = (AppCore*)lua_touserdata(L, -1);
    lua_pop(L, 1);
    return pApp;
}

CAPI void
AmberLauncher_Log(AppCore *pApp, const char *sFormat, ...)
{
    char sMessage[2048];
    va_list args;

    va_start(args, sFormat);
    vsnprintf(sMessage, sizeof(sMessage), sFormat, args);
    va_end(args);
    if (pApp != NULL && pApp->cbLog != NULL)
    {
        pApp->cbLog(pApp, sMessage);
    }
    else
    {
        fputs(sMessage, stdout);
    }
}

char *
AmberLauncher_SHA256_HashFile(const char *sPath)
{
    return AmberLauncher_SHA256_HashFileProgress(sPath, NULL, NULL);
}

char *
AmberLauncher_SHA256_HashFileProgress(const char *sPath,
    void (*fnProgress)(void *pContext, uint64 dBytes), void *pContext)
{
    FILE            *fp;
    unsigned char   sBuf[AL_SHA_BUF];
    size_t          dNread;
    uint64          dBytes = 0;
    SHA256_Context  tCtx;
    unsigned char   sDigest[SHA256_HASH_SIZE];
    char            *sHex;

    if (sPath == NULL)
    {
        errno = EINVAL;
        return NULL;
    }

    fp = fopen(sPath, "rb");
    if (fp == NULL)
    {
        return NULL;
    }

    sha256_initialize(&tCtx);

    while ((dNread = fread(sBuf, 1, AL_SHA_BUF, fp)) > 0) 
    {
        sha256_add_bytes(&tCtx, sBuf, dNread);
        if (fnProgress != NULL)
        {
            dBytes += dNread;
            fnProgress(pContext, dBytes);
        }
    }

    if (ferror(fp))
    {
        fclose(fp);
        return NULL;
    }
    fclose(fp);

    sha256_calculate(&tCtx, sDigest);

    sHex = (char *)malloc(SHA256_HASH_SIZE * 2 + 1);
    if (sHex == NULL)
    {
        return NULL;
    }

    _SHA256toHex(sDigest, sHex);
    return sHex;
}
