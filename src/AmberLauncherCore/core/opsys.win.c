#include <core/opsys.h>

#if defined(_WIN32) || defined(_WIN64)

#include <stdio.h>
#include <stdlib.h>

#include <windows.h>
#include <direct.h>

CAPI void
AmberLauncher_Sleep(unsigned int dMilliseconds)
{
    Sleep(dMilliseconds);
}

/******************************************************************************
 * HEADER FUNCTION DEFINITIONS
 ******************************************************************************/

CAPI void 
AmberLauncher_GetApplicationPath(char *pOutPath, size_t dSize)
{
    if (GetModuleFileNameA(NULL, pOutPath, (DWORD)dSize) == 0) 
    {
        fprintf(
            stderr,    
            "[Launcher] AmberLauncher_GetApplicationPath(char* pOutPath, size_t dSize) -> "
            "Error getting application path\n"
        );
    }
}

CAPI void 
AmberLauncher_GetApplicationFolder(char *pOutPath, size_t dSize)
{
    char path[1024];
    char* last_separator;
    AmberLauncher_GetApplicationPath(path, sizeof(path));

    last_separator = strrchr(path, '\\');

    if (last_separator != NULL) 
    {
        size_t len = (size_t)last_separator - (size_t)path;
        if (len < dSize) 
        {
            strncpy(pOutPath, path, len);
            pOutPath[len] = '\0';
        } 
        else 
        {
            fprintf(
                stderr, 
                "[Launcher] S_GetApplicationFolder(char* pPath,  size_t dSize) -> "
                "Buffer too small\n"
            );
        }
    } 
    else 
    {
        fprintf(
            stderr, 
            "[Launcher] AmberLauncher_GetApplicationFolder(char* pPath,  size_t dSize) -> "
            "No directory separator found in path\n"
        );
    }
}

CAPI void 
AmberLauncher__GetApplicationWorkingFolder(char *pOutPath, size_t dSize)
{
    if (_getcwd(pOutPath, (int)dSize) == NULL) 
    {
        fprintf(
            stderr, 
            "[Launcher] AmberLauncher_GetApplicationWorkingFolder(char* pOutPath,  size_t dSize) ->"
            "Error getting working folder\n"
        );
    }
}

CAPI CBOOL
AmberLauncher_IsRunningUnderWine(void)
{
    HKEY hKey;
    LONG result = RegOpenKeyEx(HKEY_CURRENT_USER, L"Software\\Wine", 0, KEY_READ, &hKey);
    if (result == ERROR_SUCCESS) 
    {
        RegCloseKey(hKey);
        return CTRUE; 
    }

    return CFALSE;
}

CAPI unsigned long
AmberLauncher_GetThreadID(void)
{
    return GetCurrentThreadId();
}

CAPI void
AmberLauncher_PrintDefaultSystemInformation(void)
{
    LPOSVERSIONINFO osvi;
    SYSTEM_INFO si;
    DWORD size;
    char computerName[MAX_COMPUTERNAME_LENGTH + 1];
    char versionStr[128];
    char architecture[32];

    ZeroMemory(&osvi, sizeof(LPOSVERSIONINFO));
    osvi->dwOSVersionInfoSize = sizeof(LPOSVERSIONINFO);
    if (!GetVersionEx(osvi)) 
    {
        fprintf(stderr, "[Launcher] Failed to retrieve OS version information\n");
        return;
    }

    ZeroMemory(&si, sizeof(SYSTEM_INFO));
    GetSystemInfo(&si);

    size = sizeof(computerName) / sizeof(computerName[0]);
    if (!GetComputerNameA(computerName, &size)) 
    {
        fprintf(stderr, "[Launcher] Failed to retrieve computer name\n");
        return;
    }

    /** Print the retrieved information */
    fprintf(stderr, "[Launcher] System name: \t%s\n", "Windows");  /** Windows doesn't have a direct equivalent to sysname */
    fprintf(stderr, "[Launcher] Node name: \t\t%s\n", computerName);
    fprintf(stderr, "[Launcher] Release: \t\t%s\n",   "-");
    fprintf(stderr, "[Launcher] Version: \t\t%s\n",   "-");
    fprintf(stderr, "[Launcher] Machine: \t\t%s\n",   "-");

    /** Construct version string */
    sprintf(versionStr, "Version %ld.%ld (Build %ld)", osvi->dwMajorVersion, osvi->dwMinorVersion, osvi->dwBuildNumber);
    fprintf(stderr, "[Launcher] OS Version: \t%s\n", versionStr);

    /** Determine architecture */
    switch (si.wProcessorArchitecture) 
    {
        case PROCESSOR_ARCHITECTURE_AMD64:
            strcpy(architecture, "x64 (AMD or Intel)");
            break;
        case PROCESSOR_ARCHITECTURE_ARM:
            strcpy(architecture, "ARM");
            break;
        case PROCESSOR_ARCHITECTURE_IA64:
            strcpy(architecture, "Intel Itanium-based");
            break;
        case PROCESSOR_ARCHITECTURE_INTEL:
            strcpy(architecture, "x86");
            break;
        default:
            strcpy(architecture, "Unknown architecture");
            break;
    }
    fprintf(stderr, "[Launcher] Architecture: \t%s\n", architecture);
}

CAPI int
AmberLauncher_ProcessLaunch(const char *sCommand, const char *sWorkingDirectory, SProcess *pProcess)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD dError;
    char *cmdLine = (char *)malloc(strlen(sCommand) + 1);

    if (cmdLine == NULL)
    {
        return 0;
    }
    strcpy(cmdLine, sCommand);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));


    if (CreateProcessA(
        NULL,
        cmdLine,
        NULL, NULL,
        FALSE, 0,
        NULL, sWorkingDirectory,
        &si, &pi))
    {
        free(cmdLine);
        CloseHandle(pi.hThread);
        pProcess->pHandle = pi.hProcess;
        return 1;
    }

    dError = GetLastError();
    free(cmdLine);
    fprintf(stderr, "[Game] CreateProcess failed (%lu): %s\n", (unsigned long)dError, sCommand);
    return 0;
}

CAPI int
AmberLauncher_ProcessPoll(SProcess *pProcess, unsigned long *pExitCode)
{
    DWORD dResult = WaitForSingleObject(pProcess->pHandle, 0);
    DWORD dExitCode;

    if (dResult == WAIT_TIMEOUT)
    {
        return 0;
    }
    if (dResult != WAIT_OBJECT_0 || !GetExitCodeProcess(pProcess->pHandle, &dExitCode))
    {
        return -1;
    }
    *pExitCode = dExitCode;
    return 1;
}

CAPI void
AmberLauncher_ProcessClose(SProcess *pProcess)
{
    CloseHandle(pProcess->pHandle);
}

CAPI int
AmberLauncher_SetRegistryKey(const char* sValueName, uint32 dValueData)
{
    HKEY hKey;
    const char* subKey = "Software\\New World Computing\\Might and Magic VII\\1.0";
    LONG result;

    result = RegOpenKeyExA(
        HKEY_LOCAL_MACHINE,
        subKey, 
        0, 
        KEY_SET_VALUE, 
        &hKey
    );

    if (result != ERROR_SUCCESS) 
    {
        fprintf(
            stderr, 
            "[Launcher] Failed to open 64-bit registry key, trying 32-bit view: %ld\n",
            result
        );
        
        /* Try opening the 32-bit view if 64-bit access fails */
        result = RegOpenKeyExA(
            HKEY_LOCAL_MACHINE,
            subKey,
            0,
            KEY_SET_VALUE | KEY_WOW64_32KEY,
            &hKey
        );

        if (result != ERROR_SUCCESS) 
        {
            fprintf(stderr, "[Launcher] Error opening 32-bit registry key: %ld\n", result);
            return 1; 
        }
    }

    result = RegSetValueExA(
        hKey,
        sValueName,
        0,
        REG_DWORD,
        (const BYTE*)&dValueData,
        sizeof(DWORD)
    );

    if (result != ERROR_SUCCESS) 
    {
        fprintf(
            stderr, 
            "[Launcher] Error setting registry value '%s': %ld\n",
            sValueName, 
            result
        );

        RegCloseKey(hKey);
        return 1;
    }

    fprintf(stderr, "[Launcher] Registry value '%s' changed successfully.\n", sValueName);

    RegCloseKey(hKey);
    return 0;
}

CAPI int
AmberLauncher_GetRegistryKey(const char* sValueName, uint32* pValueData)
{
    HKEY hKey;
    const char* subKey = "Software\\New World Computing\\Might and Magic VII\\1.0";
    LONG result;

    result = RegOpenKeyExA(
        HKEY_LOCAL_MACHINE,
        subKey,
        0,
        KEY_QUERY_VALUE,
        &hKey
    );

    if (result != ERROR_SUCCESS) 
    {
        fprintf(stderr, "[Launcher] Failed to open 64-bit registry key, trying 32-bit view: %ld\n", result);
        
        /* Try opening the 32-bit view if 64-bit access fails */
        result = RegOpenKeyExA(
            HKEY_LOCAL_MACHINE,
            subKey,
            0,
            KEY_QUERY_VALUE | KEY_WOW64_32KEY,
            &hKey
        );

        if (result != ERROR_SUCCESS) 
        {
            fprintf(stderr, "[Launcher] Error opening 32-bit registry key: %ld\n", result);
            return 1; 
        }
    }

    DWORD dataType = REG_DWORD;
    DWORD dataSize = sizeof(DWORD);
    DWORD valueData = 0;

    result = RegQueryValueExA(
        hKey,
        sValueName,
        NULL,
        &dataType,
        (LPBYTE)&valueData,
        &dataSize
    );

    if (result != ERROR_SUCCESS) 
    {
        fprintf(stderr, "[Launcher] Error querying registry value '%s': %ld\n", sValueName, result);
        RegCloseKey(hKey);
        return 1;
    }

    if (dataType != REG_DWORD || dataSize != sizeof(DWORD)) 
    {
        fprintf(stderr, "[Launcher] Registry value '%s' has unexpected type or size.\n", sValueName);
        RegCloseKey(hKey);
        return 1;
    }

    *pValueData = valueData;

    fprintf(stderr, "[Launcher] Registry value '%s' retrieved successfully: %u.\n", sValueName, valueData);

    RegCloseKey(hKey);
    return 0;
}

CAPI int
AmberLauncher_RunSystemCommand(const char* sCmd)
{
    STARTUPINFOA        tStartupInfo;
    PROCESS_INFORMATION tProcessInfo;
    DWORD               dExitCode = 0;
    char                sBuffer[SYSTEM_CMD_BUFFER_SIZE];

    if (!sCmd)
    {
        return -1;
    }

    lstrcpynA(sBuffer, sCmd, sizeof(sBuffer));

    ZeroMemory(&tStartupInfo, sizeof(tStartupInfo));
    ZeroMemory(&tProcessInfo, sizeof(tProcessInfo));

    tStartupInfo.cb             = sizeof(tStartupInfo);
    tStartupInfo.dwFlags        = STARTF_USESHOWWINDOW;
    tStartupInfo.wShowWindow    = SW_HIDE;

    if (!CreateProcessA(
        NULL,
        sBuffer,
        NULL, NULL,
        FALSE,
        CREATE_NO_WINDOW,
        NULL, NULL,
        &tStartupInfo, &tProcessInfo))
    {
        return -1;
    }

    WaitForSingleObject(tProcessInfo.hProcess, INFINITE);

    if (!GetExitCodeProcess(tProcessInfo.hProcess, &dExitCode))
    {
        dExitCode = (DWORD)-1;
    }

    CloseHandle(tProcessInfo.hProcess);
    CloseHandle(tProcessInfo.hThread);

    return (int)dExitCode;
}

#endif
