#ifndef __AMBER_LAUNCHER_OPERATING_SYSTEM_H_
#define __AMBER_LAUNCHER_OPERATING_SYSTEM_H_

#include <core/common.h>
#include <stddef.h>

/******************************************************************************
 * PREPROCESSOR
 ******************************************************************************/

#define STR_DEFAULT_BUFFER_SIZE 512
#define MAX_LINE_LENGTH         1024
#define SYSTEM_CMD_BUFFER_SIZE  1024

typedef union
{
    void *pHandle;
    int   dPID;
} SProcess;

/******************************************************************************
 * HEADER FUNCTION DECLARATIONS
 ******************************************************************************/

__EXTERN_C

/**
 * @relatedalso AmberLauncher
 * @brief       Returns bitness value of this app
 * 
 * @return      int 
 */
extern CAPI int 
AmberLauncher_GetApplicationBitness(void);

/**
 * @relatedalso AmberLauncher
 * @brief       Get full path to application
 * 
 * @param pPath Return path
 * @param dSize 
 */
extern CAPI void 
AmberLauncher_GetApplicationPath(char *pOutPath, size_t dSize);

/**
 * @relatedalso AmberLauncher
 * @brief       Get full path to application folder
 * 
 * @param pPath Return path
 * @param dSize 
 */
extern CAPI void 
AmberLauncher_GetApplicationFolder(char *pOutPath, size_t dSize);

/**
 * @relatedalso AmberLauncher
 * @brief       Get full working directory path
 * 
 * @param pPath Return path
 * @param dSize 
 */
extern CAPI void 
AmberLauncher_GetApplicationWorkingFolder(char *pOutPath, size_t dSize);

/**
 * @relatedalso AmberLauncher
 * @brief       Returns true if system is little-endian
 * 
 * @return      CBOOL 
 */
extern CAPI CBOOL 
AmberLauncher_IsLittleEndian(void);

/**
 * @relatedalso AmberLauncher
 * @brief       Checks if application is running via WINE (unix systems)
 * 
 * @return      CBOOL 
 */
extern CAPI CBOOL
AmberLauncher_IsRunningUnderWine(void);

/**
 * @relatedalso AmberLauncher
 * @brief       Returns OS-specific main thread ID
 * 
 * @return      unsigned long 
 */
extern CAPI unsigned long
AmberLauncher_GetThreadID(void);

/**
 * @relatedalso AmberLauncher
 * @brief       Default OS-Specific system information dump
 * 
 */
extern CAPI void
AmberLauncher_PrintDefaultSystemInformation(void);

/**
 * @relatedalso AmberLauncher
 * @brief       Launches separate process
 * 
 * @param       sCommand Launch command.
 * @param       sWorkingDirectory Child process directory; launcher cwd is unchanged.
 * @param       pProcess Receives the process handle or PID.
 * @return      int Nonzero on success.
 */
extern CAPI int
AmberLauncher_ProcessLaunch(
    const char *sCommand,
    const char *sWorkingDirectory,
    SProcess *pProcess
);

/* Returns 0 while running, 1 when exited, or -1 on failure. */
extern CAPI int
AmberLauncher_ProcessPoll(SProcess *pProcess, unsigned long *pExitCode);

extern CAPI void
AmberLauncher_ProcessClose(SProcess *pProcess);

typedef void (*GameBindingVisitor)(void *context, const char *name, const char *key);

extern CAPI void
AmberLauncher_ReadGameBindings(GameBindingVisitor visit, void *context);

extern CAPI int
AmberLauncher_WriteGameBinding(const char *name, const char *key);

extern CAPI int
AmberLauncher_SetRegistryKey(const char* sValueName, uint32 dValueData);

extern CAPI int
AmberLauncher_GetRegistryKey(const char* sValueName, uint32* pValueData);

/**
 * @relatedalso AmberLauncher
 * @brief       Run shell/system command silently
 *
 * @param       sCmd
 * @return      int Success
 */
extern CAPI int
AmberLauncher_RunSystemCommand(const char *sCmd);

extern CAPI void
AmberLauncher_Sleep(unsigned int dMilliseconds);

extern CAPI CBOOL
AmberLauncher_CreateDesktopLink(
    const char *sName,
    const char *sTarget,
    const char *sIcon,
    const char *sArguments,
    const char *sWorkingDirectory);

__END_C

#endif
