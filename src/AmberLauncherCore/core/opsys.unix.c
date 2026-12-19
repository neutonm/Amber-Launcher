#define _GNU_SOURCE /* temp: fix this bs and remove nappgui.h from common.h*/
#include <core/opsys.h>

#if defined(__unix__)

#if defined(__linux__)

#include <sys/types.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#endif

#include <pthread.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <limits.h>
#include <unistd.h>

#include <stdio.h> 
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>

CAPI void
AmberLauncher_Sleep(unsigned int dMilliseconds)
{
    struct timespec tDelay;

    tDelay.tv_sec  = dMilliseconds / 1000;
    tDelay.tv_nsec = (long)(dMilliseconds % 1000) * 1000000L;
    while (nanosleep(&tDelay, &tDelay) != 0 && errno == EINTR)
    {
    }
}

#include <spawn.h>

extern char **environ;

#if defined(__GLIBC__)
#include <execinfo.h>
#endif

#define UT_DOMAINNAME domainname

/******************************************************************************
 * STATIC FUNCTION DECLARATIONS
 ******************************************************************************/

/* static int
_AmberLauncher_ConcatCharArray(
    char* dest, 
    char **pArray, 
    int dNum, 
    int dSize, 
    char sSpaceChar
); */

static int 
_AmberLauncher_IsWinePrefix64bit(const char* winePrefix);

/******************************************************************************
 * HEADER FUNCTION DEFINITIONS
 ******************************************************************************/

CAPI CBOOL
AmberLauncher_CreateDesktopLink(
    const char *sName,
    const char *sTarget,
    const char *sIcon,
    const char *sArguments,
    const char *sWorkingDirectory)
{
    const char *sHome = getenv("HOME");
    char sPath[PATH_MAX], *sSeparator;
    int dLength, dFile;
    CBOOL bSaved;

    if (!sHome || !*sHome || !*sName || strchr(sName, '/'))
    {
        return CFALSE;
    }

    dLength = snprintf(sPath, sizeof(sPath), "%s/Desktop/%s.desktop", sHome, sName);
    if (dLength < 0 || (size_t)dLength >= sizeof(sPath))
    {
        return CFALSE;
    }

    sSeparator = strrchr(sPath, '/');
    *sSeparator = '\0';
    if (mkdir(sPath, 0755) != 0 && errno != EEXIST)
    {
        return CFALSE;
    }
    *sSeparator = '/';

    dFile = open(sPath, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0755);
    if (dFile < 0)
    {
        return CFALSE;
    }

    bSaved = dprintf(dFile, "[Desktop Entry]\nType=Application\nName=%s\nExec=\"%s\" %s\n"
        "Path=%s\nIcon=%s\nTerminal=false\nCategories=Game;\n",
        sName, sTarget, sArguments, sWorkingDirectory, sIcon) >= 0 && fchmod(dFile, 0755) == 0;
    return close(dFile) == 0 && bSaved;
}

CAPI void 
AmberLauncher_GetApplicationPath(char *pOutPath, size_t dSize)
{
    ssize_t len = readlink("/proc/self/exe", pOutPath, dSize - 1);
    if (len == -1) 
    {
        fprintf(stderr, "[Launcher] Error getting application path\n");
    }
    pOutPath[len] = '\0';
}

CAPI void 
AmberLauncher_GetApplicationFolder(char *pOutPath, size_t dSize)
{
    char path[1024];
    char* last_separator;
    AmberLauncher_GetApplicationPath(path, sizeof(path));

    last_separator = strrchr(path, '/');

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
                "[Launcher] AmberLauncher_GetApplicationFolder(char* pPath,  size_t dSize"
                "Buffer too small\n"
            );
        }
    } 
    else 
    {
        fprintf(
            stderr,    
            "[Launcher] AmberLauncher_GetApplicationFolder(char* pPath,  size_t dSize"
            "No directory separator found in path\n"
        );
    }
}

CAPI void 
AmberLauncher_GetApplicationWorkingFolder(char *pOutPath, size_t dSize)
{
    if (getcwd(pOutPath, dSize) == NULL) 
    {
        fprintf(stderr,    
            "[Launcher] AmberLauncher_GetApplicationWorkingFolder(char* pOutPath,  size_t dSize) ->"
            "Error getting working folder\n"
        );
    }
}

CAPI CBOOL
AmberLauncher_IsRunningUnderWine(void)
{
    return CFALSE;
}

CAPI unsigned long
AmberLauncher_GetThreadID(void)
{
    #if defined(__linux__)
    return (unsigned long)syscall(SYS_gettid);
    #endif

    return (unsigned long)pthread_self();
}

CAPI void
AmberLauncher_PrintDefaultSystemInformation(void)
{
    struct utsname buffer;

    if (uname(&buffer) != 0) 
    {
        fprintf(stderr, "[Launcher] Failed to retrieve info via \"uname\"\n");
        return;
    }

    fprintf(stderr, "[Launcher] System name: \t%s\n",   buffer.sysname);
    fprintf(stderr, "[Launcher] Node name: \t\t%s\n",   buffer.nodename);
    fprintf(stderr, "[Launcher] Release: \t\t%s\n",     buffer.release);
    fprintf(stderr, "[Launcher] Version: \t\t%s\n",     buffer.version);
    fprintf(stderr, "[Launcher] Machine: \t\t%s\n",     buffer.machine);

    #ifdef _GNU_SOURCE
    fprintf(stderr, "[Launcher] Domain name: \t%s\n",   buffer.UT_DOMAINNAME);
    #endif
}

CAPI int
AmberLauncher_ProcessLaunch(const char *sCommand, const char *sWorkingDirectory, SProcess *pProcess)
{
    char *pArguments[] = {"sh", "-c", NULL, NULL};
    posix_spawn_file_actions_t tActions;
    int   dError;

    pArguments[2] = (char *)sCommand;
    dError = posix_spawn_file_actions_init(&tActions);
    if (dError == 0)
    {
        if (sWorkingDirectory != NULL)
        {
            dError = posix_spawn_file_actions_addchdir_np(&tActions, sWorkingDirectory);
        }
        if (dError == 0)
        {
            pid_t dPID;
            dError = posix_spawn(&dPID, "/bin/sh", &tActions, NULL, pArguments, environ);
            if (dError == 0)
            {
                pProcess->dPID = (int)dPID;
            }
        }
        posix_spawn_file_actions_destroy(&tActions);
    }
    if (dError != 0)
    {
        fprintf(stderr, "[Game] Failed to start %s: %s\n", sCommand, strerror(dError));
    }
    return dError == 0;
}

CAPI int
AmberLauncher_ProcessPoll(SProcess *pProcess, unsigned long *pExitCode)
{
    int dStatus;
    pid_t dResult = waitpid((pid_t)pProcess->dPID, &dStatus, WNOHANG);

    if (dResult == 0 || (dResult == -1 && errno == EINTR))
    {
        return 0;
    }
    if (dResult == -1)
    {
        return -1;
    }
    *pExitCode = WIFEXITED(dStatus) ? (unsigned long)WEXITSTATUS(dStatus) :
        (unsigned long)(128 + WTERMSIG(dStatus));
    return 1;
}

CAPI void
AmberLauncher_ProcessClose(SProcess *pProcess)
{
    UNUSED(pProcess);
}


CAPI void
AmberLauncher_ReadGameBindings(GameBindingVisitor visit, void *context)
{
    const char *prefix = getenv("WINEPREFIX");
    const char *home = getenv("HOME");
    char path[PATH_MAX], line[1024], name[128], key[64];
    const char *section = "[Software\\\\New World Computing\\\\Might and Magic VII\\\\1.0]";
    FILE *file;
    int active = 0;
    if (!prefix && !home) return;
    snprintf(path, sizeof(path), "%s%s/system.reg", prefix ? prefix : home, prefix ? "" : "/.wine");

    /* Read all bindings in one pass without starting Wine when opening Settings. */
    file = fopen(path, "r");
    if (!file) return;
    while (fgets(line, sizeof(line), file))
    {
        if (strncmp(line, "#arch=win64", 11) == 0)
            section = "[Software\\\\Wow6432Node\\\\New World Computing\\\\Might and Magic VII\\\\1.0]";
        if (line[0] == '[')
        {
            if (active) break;
            active = strncasecmp(line, section, strlen(section)) == 0;
        }
        else if (active && sscanf(line, "\"%127[A-Z_]\"=\"%63[^\"]\"", name, key) == 2 &&
                 strncmp(name, "KEY_", 4) == 0)
            visit(context, name, key);
    }
    fclose(file);
}

CAPI int
AmberLauncher_WriteGameBinding(const char *name, const char *key)
{
    char *args[] = {"wine", "reg", "add",
        "HKLM\\Software\\New World Computing\\Might and Magic VII\\1.0",
        "/v", NULL, "/t", "REG_SZ", "/d", NULL, "/f", "/reg:32", NULL};
    pid_t pid;
    int status;
    args[5] = (char *)name;
    args[9] = (char *)key;
    if (posix_spawnp(&pid, "wine", NULL, NULL, args, environ) != 0) return 1;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR) return 1;
    return !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}

CAPI int
AmberLauncher_SetRegistryKey(const char* sValueName, uint32 dValueData)
{
    const char *SECTION_64 = 
    "HKEY_LOCAL_MACHINE\\\\Software\\\\WOW6432Node\\\\New World Computing\\\\Might and Magic VII\\\\1.0";
    const char *SECTION_32 = 
    "HKEY_LOCAL_MACHINE\\\\Software\\\\New World Computing\\\\Might and Magic VII\\\\1.0";
    
    char *winePrefix;
    char regFilePath[MAX_LINE_LENGTH];
    char command[2048];

    int ret;

    winePrefix = getenv("WINEPREFIX");
    if (winePrefix == NULL) {
        winePrefix = getenv("HOME");
        if (winePrefix == NULL) {
            fprintf(stderr, "[Launcher] Unable to determine the user's home directory.\n");
            return 1;
        }
        snprintf(regFilePath, sizeof(regFilePath), "%s/.wine/", winePrefix);
        winePrefix = regFilePath;
    }

     snprintf(command, sizeof(command),
             "WINEPREFIX=\"%s\" wine reg add \"%s\" /v \"%s\" /t REG_DWORD /d %u /f",
             winePrefix,
             _AmberLauncher_IsWinePrefix64bit(winePrefix) ? SECTION_64 : SECTION_32,
             sValueName,
             dValueData);
    
    /* Execute the command */
    ret = system(command);
    
    if (ret != 0) 
    {
        fprintf(stderr, "[Launcher] Failed to set registry key. Command executed: %s\n", command);
        return -1;
    }
    
    return 0;
}

CAPI int
AmberLauncher_GetRegistryKey(const char* sValueName, uint32* pValueData)
{
    const char *SECTION_64 = 
    "HKEY_LOCAL_MACHINE\\Software\\WOW6432Node\\New World Computing\\Might and Magic VII\\1.0";
    const char *SECTION_32 = 
    "HKEY_LOCAL_MACHINE\\Software\\New World Computing\\Might and Magic VII\\1.0";
    
    char *winePrefix;
    char regFilePath[MAX_LINE_LENGTH];
    char command[2048];
    char line[1024];
    char name[256], type[256], data[256];
    const char* registrySection;
    FILE* fp;
    uint32 valueData = 0;
    int found = 0;

    winePrefix = getenv("WINEPREFIX");
    if (winePrefix == NULL) {
        winePrefix = getenv("HOME");
        if (winePrefix == NULL) {
            fprintf(stderr, "[Launcher] Unable to determine the user's home directory.\n");
            return 1;
        }
        snprintf(regFilePath, sizeof(regFilePath), "%s/.wine", winePrefix);
        winePrefix = regFilePath;
    }

    registrySection = _AmberLauncher_IsWinePrefix64bit(winePrefix) ? SECTION_64 : SECTION_32;

    snprintf(command, sizeof(command),
             "WINEPREFIX=\"%s\" wine reg query \"%s\" /v \"%s\" 2>/dev/null",
             winePrefix,
             registrySection,
             sValueName);

    /* Execute the command and read the output */
    fp = popen(command, "r");
    if (!fp) {
        fprintf(stderr, "[Launcher] Failed to run command: %s\n", command);
        return 1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {

        char *p;
        char *pType;
        char *pNameEnd;
        char *pTypeEnd;
        char *pData;
        size_t nameLen;
        size_t typeLen;

        /* Remove the newline character at the end, if any */
        line[strcspn(line, "\n")] = '\0';

        /* Skip lines that don't contain "REG_" */
        if (strstr(line, "REG_") == NULL) {
            continue;
        }

        /* Trim leading whitespace */
        p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }

        /* Find the "REG_" in the line */
        pType = strstr(p, "REG_");
        if (pType == NULL) {
            continue; /* Should not happen, since we checked earlier */
        }

        /* The "name" is from p to pType - 1, trimming trailing whitespace */
        pNameEnd = pType;
        while (pNameEnd > p && (*(pNameEnd - 1) == ' ' || *(pNameEnd - 1) == '\t')) {
            pNameEnd--;
        }
        nameLen = pNameEnd - p;
        if (nameLen >= sizeof(name)) {
            nameLen = sizeof(name) - 1;
        }
        strncpy(name, p, nameLen);
        name[nameLen] = '\0';

        /* The "type" is from pType to the next whitespace or end of string */
        pTypeEnd = pType;
        while (*pTypeEnd != ' ' && *pTypeEnd != '\t' && *pTypeEnd != '\0') {
            pTypeEnd++;
        }
        typeLen = pTypeEnd - pType;
        if (typeLen >= sizeof(type)) {
            typeLen = sizeof(type) - 1;
        }
        strncpy(type, pType, typeLen);
        type[typeLen] = '\0';

        /* The "data" is the rest of the line after pTypeEnd, skipping leading whitespace */
        pData = pTypeEnd;
        while (*pData == ' ' || *pData == '\t') {
            pData++;
        }
        strncpy(data, pData, sizeof(data) - 1);
        data[sizeof(data) - 1] = '\0';

        /* Now you have name, type, and data */
        if (strcmp(name, sValueName) == 0 && strcmp(type, "REG_DWORD") == 0) {
            valueData = (uint32)strtoul(data, NULL, 0);
            *pValueData = valueData;
            found = 1;
            break;
        }
    }

    pclose(fp);

    if (!found) {
        fprintf(stderr, "[Launcher] Failed to retrieve registry value '%s'.\n", sValueName);
        return 1;
    }

    fprintf(stderr, "[Launcher] Registry value '%s' retrieved successfully: %u.\n", sValueName, valueData);

    return 0;
}

/******************************************************************************
 * STATIC FUNCTION DEFINITIONS
 ******************************************************************************/



 #if 0
static int
_AmberLauncher_ConcatCharArray(
    char* dest, 
    char **pArray, 
    int dNum, 
    int dSize, 
    char sSpaceChar
)
{
    int i;
    size_t dCastSize = (size_t)dSize; /* for strlen */

    if (dest == NULL || pArray == NULL || dNum == 0 || dSize == 0)
    {
        return 1;
    }
    
    /* Init buffer */
    dest[0] = '\0';

    for (i = 0; i < dNum; ++i) {

        if (strlen(dest) + strlen(pArray[i]) + 1 >= dCastSize) 
        { 
            fprintf(stderr, "[Launcher] Error: concatenated arguments exceed buffer size!\n");
            return 1;
        }

        strcat(dest, pArray[i]);

        /* Add a space between arguments, but not after the last one */
        if (sSpaceChar != '\0' && i < dSize - 1) 
        {
            size_t len = strlen(dest);
            if (len + 1 >= dCastSize) 
            {
                fprintf(stderr, "[Launcher] Error: concatenated arguments exceed buffer size!\n");
                return 1;
            }
            dest[len] = sSpaceChar;
            dest[len + 1] = '\0';
        }
    }

    return 0;
}
#endif

static int 
_AmberLauncher_IsWinePrefix64bit(const char* winePrefix)
{
    FILE *regFile;
    char regFilePath[1024];
    char line[1024];

    /* Construct the path to the system.reg file */
    snprintf(regFilePath, sizeof(regFilePath), "%s/system.reg", winePrefix);

    /* Open the system.reg file */
    regFile = fopen(regFilePath, "r");
    if (regFile == NULL) {
        fprintf(stderr, "[Launcher] Unable to open Wine registry file for detection: %s\n", regFilePath);
        return 0; /* Default to 32-bit if detection fails */
    }

    /* Check for the #arch line to determine the architecture */
    while (fgets(line, sizeof(line), regFile) != NULL) {
        /* Look for the line containing '#arch' */
        if (strstr(line, "#arch") != NULL) {
            /* Extract the architecture value */
            if (strstr(line, "win64") != NULL) {
                fclose(regFile);
                return 1; /* 64-bit Wine prefix detected */
            } else if (strstr(line, "win32") != NULL) {
                fclose(regFile);
                return 0; /* 32-bit Wine prefix detected */
            }
        }
    }

    /* Close the file */
    fclose(regFile);

    /* Default to 32-bit if unable to detect the architecture */
    return 0;
}

CAPI int
AmberLauncher_RunSystemCommand(const char* sCmd)
{
    pid_t   tPID;
    int     dStatus;

    if (!sCmd)
    {
        return -1;
    }

    tPID = fork();
    if (tPID < 0) {
        return -1;
    }
    else if (tPID == 0) 
    {
        execl("/bin/sh", "sh", "-c", sCmd, (char*)0);
        _exit(127);
    }

    if (waitpid(tPID, &dStatus, 0) < 0) 
    {
        return -1;
    }

    if (WIFEXITED(dStatus)) 
    {
        return WEXITSTATUS(dStatus);
    }

    return -1;
}

#endif
