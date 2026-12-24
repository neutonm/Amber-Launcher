#include "LauncherLog.h"

#if defined(_WIN32) || defined(_WIN64)

#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <sys/stat.h>

void
LauncherLog_PrepareStreams(void)
{
    /* A GUI launch may have no console attached. */
    if (_fileno(stdout) < 0)
    {
        freopen("NUL", "w", stdout);
    }
    if (_fileno(stderr) < 0)
    {
        freopen("NUL", "w", stderr);
    }
}

int
LauncherLog_CreateFile(const char *sPath)
{
    return _open(sPath,
        _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY | _O_NOINHERIT,
        _S_IREAD | _S_IWRITE);
}

bool_t
LauncherLog_Redirect(int dFile, int *pSavedOut, int *pSavedErr)
{
    bool_t bSuccess;

    *pSavedOut = _dup(1);
    *pSavedErr = _dup(2);
    bSuccess = *pSavedOut >= 0 && *pSavedErr >= 0 &&
        _dup2(dFile, 1) >= 0 && _dup2(dFile, 2) >= 0;
    _close(dFile);
    return bSuccess;
}

void
LauncherLog_Restore(int dSaved, int dTarget)
{
    _dup2(dSaved, dTarget);
    _close(dSaved);
}

void
LauncherLog_Replace(const char *sPath)
{
    if (!MoveFileExA(sPath, AL_LOG_FILE, MOVEFILE_REPLACE_EXISTING))
    {
        fprintf(stderr,
            "[Launcher] Cannot replace al_log.txt (%lu). Kept %s.\n",
            GetLastError(), sPath);
    }
}

#endif
