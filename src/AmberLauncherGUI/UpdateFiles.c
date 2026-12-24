#ifndef _WIN32
#define _GNU_SOURCE
#endif

#include "UpdateFiles.h"

#include <string.h>
#include <stdio.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#endif

#define WORK            ".al-update"
#define DONE            ".al-update-done"
#define JOURNAL WORK    "/pending"
#define COMPLETE WORK   "/complete"

void
UpdateFiles_Restart(const char *sGame)
{
    /* -game is the launcher's startup option. Use the current selection
     * even if the user switched games after starting the old process. */
    if (strspn(sGame, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != strlen(sGame))
        sGame = "";
#ifdef _WIN32
    {
        STARTUPINFOW tStartup = {0};
        PROCESS_INFORMATION tProcess;
        WCHAR sCommand[512];
        tStartup.cb = sizeof(tStartup);
        swprintf(sCommand, 512, L"\"%hs\"%hs%hs", AL_EXECUTABLE, *sGame ? " -game " : "", sGame);
        if (CreateProcessW(L".\\" AL_EXECUTABLE, sCommand, NULL, NULL, FALSE, 0, NULL, NULL, &tStartup, &tProcess))
        {
            CloseHandle(tProcess.hThread);
            CloseHandle(tProcess.hProcess);
            return;
        }
        MessageBoxW(NULL, L"Could not restart the launcher. Please start it manually.", L"AmberLauncher", MB_ICONERROR);
    }
#else
    execl("./" AL_EXECUTABLE, AL_EXECUTABLE, *sGame ? "-game" : NULL, sGame, (char *)NULL);
    perror("[Updater] Cannot restart " AL_EXECUTABLE);
#endif
}

/******************************************************************************
 * STATIC DECLARATIONS
 ******************************************************************************/

static bool_t
_ValidPath(const char *sPath, bool_t bInternal);

static bool_t
_EnsureParent(const char *sPath);

static bool_t
_Exists(const char *sPath, bool_t *bExists);

static bool_t
_Backup(const char *sPath, const char *sBackup, const char *sStaged);

static bool_t
_Replace(const char *sFrom, const char *sTo);

static bool_t
_Sync(void);

static bool_t
_FlushFile(const char *sPath);

static bool_t
_Finish(void);

static int
_ComparePaths(const String *pLeft, const String *pRight);

#ifdef _WIN32
static HANDLE _tUpdateLock = INVALID_HANDLE_VALUE;
#else
static int _tUpdateLock = -1;
#endif

static bool_t
_ValidPath(const char *sPath, bool_t bInternal)
{
    const char *sCursor = sPath;

    if (sCursor == NULL || *sCursor == '\0' || *sCursor == '/' || *sCursor == '\\')
    {
        return FALSE;
    }
    while (*sCursor != '\0')
    {
        const char *sPart = sCursor;
        size_t dLength;
        while (*sCursor != '\0' && *sCursor != '/' && *sCursor != '\\')
        {
            if (*sCursor == ':' || (unsigned char)*sCursor < 32)
            {
                return FALSE;
            }
            ++sCursor;
        }
        if (sCursor == sPart || (sCursor - sPart == 1 && sPart[0] == '.') ||
            (sCursor - sPart == 2 && sPart[0] == '.' && sPart[1] == '.'))
        {
            return FALSE;
        }
#ifdef _WIN32
        if (sCursor[-1] == '.' || sCursor[-1] == ' ')
        {
            return FALSE;
        }
#endif
        dLength = (size_t)(sCursor - sPart);
        if (dLength < 16)
        {
            char sFirst[16];
            memcpy(sFirst, sPart, dLength);
            sFirst[dLength] = '\0';
            if (str_equ_nocase(sFirst, ".al-download") || (str_equ_nocase(sFirst, ".downloaded") &&
                (!bInternal || *sCursor != '\0')) ||
                str_equ_nocase(sFirst, ".al-update") || str_equ_nocase(sFirst, ".al-update-done") ||
                str_equ_nocase(sFirst, ".al-update-lock"))
            {
                return FALSE;
            }
        }
        if (*sCursor != '\0')
        {
            ++sCursor;
        }
    }
    return TRUE;
}

bool_t
UpdateFiles_ValidPath(const char *sPath)
{
    return _ValidPath(sPath, FALSE);
}

bool_t
UpdateFiles_EnsureDirectory(const char *sPath)
{
    String *sParent = NULL;
    bool_t bSuccess;

    if (sPath[0] == '\0' || hfile_dir(sPath))
    {
        return TRUE;
    }
    str_split_pathname(sPath, &sParent, NULL);
    bSuccess = strcmp(tc(sParent), sPath) != 0 && UpdateFiles_EnsureDirectory(tc(sParent));
    str_destroy(&sParent);
    return bSuccess && bfile_dir_create(sPath, NULL);
}

bool_t
UpdateFiles_Lock(void)
{
#ifdef _WIN32
    _tUpdateLock = CreateFileW(L".al-update-lock", GENERIC_READ | DELETE, 0, NULL, OPEN_ALWAYS,
        FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    return _tUpdateLock != INVALID_HANDLE_VALUE;
#else
    _tUpdateLock = open(".", O_RDONLY | O_CLOEXEC);
    if (_tUpdateLock >= 0 && flock(_tUpdateLock, LOCK_EX | LOCK_NB) == 0)
    {
        return TRUE;
    }
    if (_tUpdateLock >= 0)
    {
        close(_tUpdateLock);
    }
    return FALSE;
#endif
}

void
UpdateFiles_Unlock(void)
{
#ifdef _WIN32
    CloseHandle(_tUpdateLock);
#else
    close(_tUpdateLock);
#endif
}

static bool_t
_Exists(const char *sPath, bool_t *bExists)
{
    file_type_t eType;
    ferror_t eError;

    *bExists = bfile_lstat(sPath, &eType, NULL, NULL, &eError);
    return *bExists ? eType == ekARCHIVE : eError == ekFNOPATH || eError == ekFNOFILE;
}

static bool_t
_EnsureParent(const char *sPath)
{
    String *sParent = NULL;
    bool_t bSuccess;

    str_split_pathname(sPath, &sParent, NULL);
    bSuccess = UpdateFiles_EnsureDirectory(tc(sParent));
    str_destroy(&sParent);
    return bSuccess;
}

static bool_t
_Backup(const char *sPath, const char *sBackup, const char *sStaged)
{
#ifdef _WIN32
    WCHAR pSource[MAX_PATH];
    WCHAR pDestination[MAX_PATH];
    (void)sStaged;
    return MultiByteToWideChar(CP_UTF8, 0, sPath, -1, pSource, MAX_PATH) &&
        MultiByteToWideChar(CP_UTF8, 0, sBackup, -1, pDestination, MAX_PATH) &&
        CopyFileW(pSource, pDestination, TRUE) && _FlushFile(sBackup);
#else
    struct stat tStat;
    if (stat(sPath, &tStat) != 0)
        return FALSE;
    if (strcmp(sPath, AL_EXECUTABLE) == 0)
        tStat.st_mode |= S_IXUSR;
    return chmod(sStaged, tStat.st_mode & 0777) == 0 && link(sPath, sBackup) == 0;
#endif
}

static bool_t
_Replace(const char *sFrom, const char *sTo)
{
#ifdef _WIN32
    WCHAR pSource[MAX_PATH];
    WCHAR pDestination[MAX_PATH];
    DWORD dFlags = MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH;
    if (!MultiByteToWideChar(CP_UTF8, 0, sFrom, -1, pSource, MAX_PATH) ||
        !MultiByteToWideChar(CP_UTF8, 0, sTo, -1, pDestination, MAX_PATH))
        return FALSE;
    if (MoveFileExW(pSource, pDestination, dFlags))
        return TRUE;

    /* A mapped Windows image can be renamed but cannot be overwritten.
     * Keep the running image separate from the journal's rollback copy.
     * DONE cleanup retries on the next launch once the image is released. */
    if (str_equ_nocase(sTo, AL_EXECUTABLE) && GetFileAttributesW(pSource) != INVALID_FILE_ATTRIBUTES)
    {
        WCHAR sRunning[MAX_PATH];
        swprintf(sRunning, MAX_PATH, L".al-update\\running-%lu.exe", GetCurrentProcessId());
        if (MoveFileExW(pDestination, sRunning, MOVEFILE_WRITE_THROUGH))
        {
            if (MoveFileExW(pSource, pDestination, MOVEFILE_WRITE_THROUGH))
                return TRUE;
            if (!MoveFileExW(sRunning, pDestination, MOVEFILE_WRITE_THROUGH))
                fprintf(stderr, "[Updater] Could not restore " AL_EXECUTABLE ".\n");
        }
    }
    return FALSE;
#else
    return rename(sFrom, sTo) == 0;
#endif
}

static bool_t
_Sync(void)
{
#ifdef __linux__
    return syncfs(_tUpdateLock) == 0;
#else
    return TRUE;
#endif
}

static bool_t
_FlushFile(const char *sPath)
{
#ifdef _WIN32
    WCHAR pName[MAX_PATH];
    HANDLE hFile;
    BOOL bSuccess;

    if (!MultiByteToWideChar(CP_UTF8, 0, sPath, -1, pName, MAX_PATH))
    {
        return FALSE;
    }
    hFile = CreateFileW(pName, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        return FALSE;
    }
    bSuccess = FlushFileBuffers(hFile);
    CloseHandle(hFile);
    return bSuccess != 0;
#else
    (void)sPath;
    return TRUE; /* _Sync flushes the installation filesystem as a whole. */
#endif
}

static int
_ComparePaths(const String *pLeft, const String *pRight)
{
#ifdef _WIN32
    /* Minimize the time the running image is held under its old name. */
    int dLeft = str_equ_nocase(tc(pLeft), AL_EXECUTABLE);
    int dRight = str_equ_nocase(tc(pRight), AL_EXECUTABLE);
    return dLeft != dRight ? dLeft - dRight : _stricmp(tc(pLeft), tc(pRight));
#else
    return strcmp(tc(pLeft), tc(pRight));
#endif
}

bool_t
UpdateFiles_Prepare(ArrPt(String) *pPaths, const char **sFailedPath)
{
    uint64_t dWritten;
    Stream  *pPlan    = stm_memory(256);
    bool_t   bSuccess = !hfile_dir(DONE) && UpdateFiles_EnsureDirectory(WORK) &&
        (!hfile_dir(WORK "/old") || hfile_dir_destroy(WORK "/old", NULL));

    arrpt_sort(pPaths, _ComparePaths, String);
    arrpt_foreach_const(sPath, pPaths, String)
        String *sBackup = str_cpath(WORK "/old/%s", tc(sPath));
        String *sStaged = str_cpath(UPDATE_STAGE "/%s", tc(sPath));
        bool_t  bExists = FALSE;

        bSuccess = bSuccess && _FlushFile(tc(sStaged)) && _ValidPath(tc(sPath), TRUE) &&
            (sPath_i == 0 || _ComparePaths(sPath, arrpt_get(pPaths, sPath_i - 1, String)) != 0) &&
            _Exists(tc(sPath), &bExists);
        if (bSuccess && bExists)
        {
            bSuccess = _EnsureParent(tc(sBackup)) && _Backup(tc(sPath), tc(sBackup), tc(sStaged));
        }
#ifndef _WIN32
        if (bSuccess && !bExists && strcmp(tc(sPath), AL_EXECUTABLE) == 0)
            bSuccess = chmod(tc(sStaged), 0755) == 0;
#endif
        stm_printf(pPlan, "%c%s\n", bExists ? 'O' : 'N', tc(sPath));
        str_destroy(&sBackup);
        str_destroy(&sStaged);
        if (!bSuccess)
        {
            *sFailedPath = tc(sPath);
            break;
        }
    arrpt_end()
    stm_writef(pPlan, "END\n");
    bSuccess = bSuccess && hfile_from_data(WORK "/plan", stm_buffer(pPlan), stm_buffer_size(pPlan), NULL) &&
        bfile_lstat(WORK "/plan", NULL, &dWritten, NULL, NULL) && dWritten == stm_buffer_size(pPlan) &&
        _FlushFile(WORK "/plan") && _Sync() && _Replace(WORK "/plan", JOURNAL) && _Sync();
    stm_close(&pPlan);
    return bSuccess;
}

/* Keep interrupted cleanup separate from new downloads. */
static bool_t
_DiscardWorkspace(void)
{
    if (!_Sync() || !_Replace(WORK, DONE))
    {
        return FALSE;
    }
    if (_Sync() && !hfile_dir_destroy(DONE, NULL))
    {
        fprintf(stderr, "[Updater] Will retry update cleanup at startup.\n");
    }
    return TRUE;
}

static bool_t
_Finish(void)
{
#ifdef _WIN32
    /* The running launcher can still be mapped inside WORK. Windows may
     * refuse to rename that directory, even after a successful rollback.
     * Retire the journal atomically before attempting directory cleanup. */
    if (!_Replace(JOURNAL, COMPLETE))
        return FALSE;
    if (!_DiscardWorkspace())
        fprintf(stderr, "[Updater] Will retry workspace cleanup at startup.\n");
    return TRUE;
#else
    return _DiscardWorkspace();
#endif
}

bool_t
UpdateFiles_Apply(ArrPt(String) *pPaths, const char **sFailedPath)
{
    return UpdateFiles_ApplyInterruptible(pPaths, sFailedPath, NULL, NULL);
}

bool_t
UpdateFiles_ApplyInterruptible(ArrPt(String) *pPaths, const char **sFailedPath,
    bool_t (*allow)(void *, bool_t), void *context)
{
    arrpt_foreach_const(sPath, pPaths, String)
        String *sStaged = str_cpath(UPDATE_STAGE "/%s", tc(sPath));
        bool_t  bSuccess = (allow == NULL || allow(context, FALSE)) &&
            _EnsureParent(tc(sPath)) && _Replace(tc(sStaged), tc(sPath));

        str_destroy(&sStaged);
        if (!bSuccess)
        {
            *sFailedPath = tc(sPath);
            return FALSE;
        }
    arrpt_end()
    return (allow == NULL || allow(context, TRUE)) && _Finish();
}

bool_t
UpdateFiles_Recover(void)
{
    String *sPlan;
    ArrPt(String) *pLines;
    bool_t bSuccess;
    bool_t bExists;
    uint32_t dCount;

    if (hfile_dir(DONE) && !hfile_dir_destroy(DONE, NULL))
    {
        fprintf(stderr, "[Updater] Could not remove completed update workspace.\n");
    }
    if (!_Exists(JOURNAL, &bExists))
    {
        return FALSE;
    }
    if (!bExists)
    {
#ifdef _WIN32
        if (hfile_exists(COMPLETE, NULL))
            _DiscardWorkspace();
#endif
        return TRUE;
    }
    sPlan = hfile_string(JOURNAL, NULL);
    if (sPlan == NULL)
    {
        return FALSE;
    }
    pLines = str_splits(tc(sPlan), "\n", FALSE, FALSE);
    dCount = arrpt_size(pLines, String);
    bSuccess = dCount > 0 && str_equ(arrpt_last(pLines, String), "END");
    while (bSuccess && --dCount > 0)
    {
        const char *sEntry = tc(arrpt_get(pLines, dCount - 1, String));
        const char *sPath  = sEntry + 1;
        String     *sStaged;
        String     *sBackup;

        if ((*sEntry != 'O' && *sEntry != 'N') || !_ValidPath(sPath, TRUE))
        {
            bSuccess = FALSE;
            break;
        }
        sStaged = str_cpath(UPDATE_STAGE "/%s", sPath);
        sBackup = str_cpath(WORK "/old/%s", sPath);

        bSuccess = _Exists(tc(sStaged), &bExists);
#ifdef _WIN32
        /* A failed image swap can leave the staged file intact even though
         * the original name has already moved. Restore the journal copy. */
        if (bSuccess && bExists && *sEntry == 'O' && str_equ_nocase(sPath, AL_EXECUTABLE))
            bSuccess = _Exists(sPath, &bExists);
#endif
        if (bSuccess && !bExists)
        {
            if (*sEntry == 'O')
            {
                bSuccess = _Exists(tc(sBackup), &bExists) && (!bExists || _Replace(tc(sBackup), sPath));
            }
            else
            {
                bSuccess = _Exists(sPath, &bExists) && (!bExists || bfile_delete(sPath, NULL));
            }
        }
        str_destroy(&sStaged);
        str_destroy(&sBackup);
    }
    arrpt_destroy(&pLines, str_destroy, String);
    str_destroy(&sPlan);
    return bSuccess && _Finish();
}
