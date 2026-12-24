#define _POSIX_C_SOURCE 200809L

#include "LauncherLog.h"

#if defined(__unix__) || defined(__APPLE__)

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

void
LauncherLog_PrepareStreams(void)
{
    if (fcntl(STDOUT_FILENO, F_GETFD) < 0)
    {
        freopen("/dev/null", "w", stdout);
    }
    if (fcntl(STDERR_FILENO, F_GETFD) < 0)
    {
        freopen("/dev/null", "w", stderr);
    }
}

int
LauncherLog_CreateFile(const char *sPath)
{
    return open(sPath, O_WRONLY | O_CREAT | O_EXCL, 0600);
}

bool_t
LauncherLog_Redirect(int dFile, int *pSavedOut, int *pSavedErr)
{
    bool_t bSuccess;

    *pSavedOut = fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 3);
    *pSavedErr = fcntl(STDERR_FILENO, F_DUPFD_CLOEXEC, 3);
    bSuccess = *pSavedOut >= 0 && *pSavedErr >= 0 &&
        dup2(dFile, STDOUT_FILENO) >= 0 && dup2(dFile, STDERR_FILENO) >= 0;
    close(dFile);
    return bSuccess;
}

void
LauncherLog_Restore(int dSaved, int dTarget)
{
    dup2(dSaved, dTarget);
    close(dSaved);
}

void
LauncherLog_Replace(const char *sPath)
{
    if (rename(sPath, AL_LOG_FILE) != 0)
    {
        perror("[Launcher] Cannot replace al_log.txt");
    }
}

#endif
