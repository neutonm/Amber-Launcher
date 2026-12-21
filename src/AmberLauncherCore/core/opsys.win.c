#include <core/opsys.h>

#if defined(_WIN32) || defined(_WIN64)

#define COBJMACROS
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include <windows.h>
#include <direct.h>
#include <shlobj.h>

CAPI CBOOL
AmberLauncher_CreateDesktopLink(
    const char *sName,
    const char *sTarget,
    const char *sIcon,
    const char *sArguments,
    const char *sWorkingDirectory)
{
    WCHAR pLinkPath[MAX_PATH], pName[MAX_PATH], pTarget[MAX_PATH];
    WCHAR pIcon[MAX_PATH], pArguments[1024], pWorkingDirectory[MAX_PATH];
    IShellLinkW *pLink = NULL;
    IPersistFile *pFile = NULL;
    HRESULT eInit, eResult;

    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, sName, -1, pName, MAX_PATH) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, sTarget, -1, pTarget, MAX_PATH) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, sIcon, -1, pIcon, MAX_PATH) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, sArguments, -1, pArguments, 1024) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, sWorkingDirectory, -1, pWorkingDirectory, MAX_PATH) ||
        FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, SHGFP_TYPE_CURRENT, pLinkPath)) ||
        wcslen(pLinkPath) + wcslen(pName) + 6 > MAX_PATH)
    {
        return CFALSE;
    }

    wcscat(pLinkPath, L"\\");
    wcscat(pLinkPath, pName);
    wcscat(pLinkPath, L".lnk");

    eInit = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(eInit) && eInit != RPC_E_CHANGED_MODE)
    {
        return CFALSE;
    }

    eResult = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
        &IID_IShellLinkW, (void **)&pLink);
    if (SUCCEEDED(eResult))
    {
        if (SUCCEEDED(eResult = IShellLinkW_SetPath(pLink, pTarget)) &&
            SUCCEEDED(eResult = IShellLinkW_SetArguments(pLink, pArguments)) &&
            SUCCEEDED(eResult = IShellLinkW_SetWorkingDirectory(pLink, pWorkingDirectory)) &&
            SUCCEEDED(eResult = IShellLinkW_SetIconLocation(pLink, pIcon, 0)) &&
            SUCCEEDED(eResult = IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
        {
            eResult = IPersistFile_Save(pFile, pLinkPath, TRUE);
            IPersistFile_Release(pFile);
        }
        IShellLinkW_Release(pLink);
    }
    if (SUCCEEDED(eInit))
    {
        CoUninitialize();
    }
    return SUCCEEDED(eResult) ? CTRUE : CFALSE;
}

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
    SYSTEM_INFO si;
    DWORD size;
    char computerName[MAX_COMPUTERNAME_LENGTH + 1];
    char architecture[32];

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

    /** Determine architecture */
    switch (si.wProcessorArchitecture) 
    {
        case PROCESSOR_ARCHITECTURE_AMD64:
            strcpy(architecture, "x64 (AMD or Intel)");
            break;
        case PROCESSOR_ARCHITECTURE_ARM:
            strcpy(architecture, "ARM");
            break;
#ifdef PROCESSOR_ARCHITECTURE_ARM64
        case PROCESSOR_ARCHITECTURE_ARM64:
            strcpy(architecture, "ARM64");
            break;
#endif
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

#define MM7_KEY "New World Computing\\Might and Magic VII\\1.0"
static const char gameRegistryPath[] = "Software\\" MM7_KEY;
/* Legacy 32-bit MM7 and MM7Setup can see per-user overrides that the
 * 64-bit launcher doesn't see through HKLM, even after setup grants access. */
static const char virtualGamePath[] =
    "Software\\Classes\\VirtualStore\\MACHINE\\SOFTWARE\\WOW6432Node\\" MM7_KEY;

static int WriteGameValue(const char *name, DWORD type, const BYTE *data, DWORD size)
{
    HKEY handle;
    LONG result = RegOpenKeyExA(HKEY_LOCAL_MACHINE, gameRegistryPath, 0,
                                KEY_SET_VALUE | KEY_WOW64_32KEY, &handle);
    if (result == ERROR_FILE_NOT_FOUND)
        result = RegCreateKeyExA(HKEY_LOCAL_MACHINE, gameRegistryPath, 0, NULL, 0,
                                 KEY_SET_VALUE | KEY_WOW64_32KEY, NULL, &handle, NULL);
    if (result == ERROR_SUCCESS)
    {
        result = RegSetValueExA(handle, name, 0, type, data, size);
        RegCloseKey(handle);
    }
    if (result != ERROR_SUCCESS)
    {
        fprintf(stderr, "[Launcher] Cannot write MM7 HKLM value '%s': %ld\n", name, result);
        return 1;
    }

    /* Keep existing overrides in sync without creating new ones. */
    result = RegOpenKeyExA(HKEY_CURRENT_USER, virtualGamePath, 0,
                           KEY_QUERY_VALUE | KEY_SET_VALUE, &handle);
    if (result == ERROR_FILE_NOT_FOUND) return 0;
    if (result == ERROR_SUCCESS)
    {
        result = RegQueryValueExA(handle, name, NULL, NULL, NULL, NULL);
        if (result == ERROR_SUCCESS)
        {
            result = RegSetValueExA(handle, name, 0, type, data, size);
            if (result == ERROR_SUCCESS)
                fprintf(stderr, "[Launcher] Updated MM7 VirtualStore value '%s'.\n", name);
        }
        else if (result == ERROR_FILE_NOT_FOUND)
            result = ERROR_SUCCESS;
        RegCloseKey(handle);
    }
    if (result != ERROR_SUCCESS)
        fprintf(stderr, "[Launcher] Cannot sync MM7 VirtualStore value '%s': %ld\n", name, result);
    return result != ERROR_SUCCESS;
}

static void ReadBindings(HKEY root, const char *path, REGSAM view,
                         GameBindingVisitor visit, void *context)
{
    HKEY handle;
    DWORD i;
    if (RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE | view, &handle) != ERROR_SUCCESS)
        return;
    for (i = 0; ; ++i)
    {
        char name[128], key[64];
        DWORD size = sizeof(key) - 1, length = sizeof(name), type;
        LONG result = RegEnumValueA(handle, i, name, &length, NULL, &type, (BYTE*)key, &size);
        if (result == ERROR_MORE_DATA) continue;
        if (result != ERROR_SUCCESS) break;
        if (type == REG_SZ && strncmp(name, "KEY_", 4) == 0)
        {
            key[size] = 0;
            visit(context, name, key);
        }
    }
    RegCloseKey(handle);
}

CAPI void
AmberLauncher_ReadGameBindings(GameBindingVisitor visit, void *context)
{
    ReadBindings(HKEY_LOCAL_MACHINE, gameRegistryPath, KEY_WOW64_32KEY, visit, context);
    ReadBindings(HKEY_CURRENT_USER, virtualGamePath, 0, visit, context);
}

CAPI int
AmberLauncher_WriteGameBinding(const char *name, const char *key)
{
    return WriteGameValue(name, REG_SZ, (const BYTE*)key, (DWORD)strlen(key) + 1);
}

CAPI int
AmberLauncher_SetRegistryKey(const char* sValueName, uint32 dValueData)
{
    return WriteGameValue(sValueName, REG_DWORD, (const BYTE*)&dValueData, sizeof(DWORD));
}

CAPI int
AmberLauncher_GetRegistryKey(const char* sValueName, uint32* pValueData)
{
    DWORD dataType, valueData;
    DWORD dataSize = sizeof(valueData);
    LONG result = RegGetValueA(HKEY_CURRENT_USER, virtualGamePath, sValueName,
                               RRF_RT_REG_DWORD, &dataType, &valueData, &dataSize);
    if (result == ERROR_FILE_NOT_FOUND)
    {
        dataSize = sizeof(valueData);
        result = RegGetValueA(HKEY_LOCAL_MACHINE, gameRegistryPath, sValueName,
                              RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6432KEY,
                              &dataType, &valueData, &dataSize);
    }
    if (result != ERROR_SUCCESS)
    {
        fprintf(stderr, "[Launcher] Error querying registry value '%s': %ld\n", sValueName, result);
        return 1;
    }

    if (dataType != REG_DWORD || dataSize != sizeof(DWORD)) 
    {
        fprintf(stderr, "[Launcher] Registry value '%s' has unexpected type or size.\n", sValueName);
        return 1;
    }

    *pValueData = valueData;

    fprintf(stderr, "[Launcher] Registry value '%s' retrieved successfully: %lu.\n", sValueName, valueData);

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
