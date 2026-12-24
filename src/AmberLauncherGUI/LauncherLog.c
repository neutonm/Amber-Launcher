#define _POSIX_C_SOURCE 200809L

#include "LauncherLog.h"

#include <errno.h>
#include <stdio.h>
#include <time.h>

/******************************************************************************
 * STATIC DECLARATIONS
 ******************************************************************************/

static int
_OpenSessionLog(void);

static void
_RestoreStreams(void);

static char _sSessionPath[128];
static int  _dSavedOut = -1;
static int  _dSavedErr = -1;

/******************************************************************************
 * STATIC DEFINITIONS
 ******************************************************************************/

static int
_OpenSessionLog(void)
{
    time_t     tNow   = time(NULL);
    struct tm *pLocal = localtime(&tNow);
    char       sDate[16];
    unsigned   dIndex;
    int        dFile;

    if (pLocal == NULL ||
        strftime(sDate, sizeof(sDate), "%d_%m_%Y", pLocal) == 0)
    {
        return -1;
    }

    /* Reserve the numbered file before startup so a crash needs no cleanup. */
    for (dIndex = 1; dIndex != 0; ++dIndex)
    {
        snprintf(_sSessionPath, sizeof(_sSessionPath),
            AL_LOG_DIR "/al_log_%s_%u.txt", sDate, dIndex);
        dFile = LauncherLog_CreateFile(_sSessionPath);
        if (dFile >= 0 || errno != EEXIST)
        {
            return dFile;
        }
    }

    return -1;
}

static void
_RestoreStreams(void)
{
    fflush(stdout);
    fflush(stderr);

    if (_dSavedOut >= 0)
    {
        LauncherLog_Restore(_dSavedOut, 1);
        _dSavedOut = -1;
    }

    if (_dSavedErr >= 0)
    {
        LauncherLog_Restore(_dSavedErr, 2);
        _dSavedErr = -1;
    }
}

/******************************************************************************
 * HEADER FUNCTION DEFINITIONS
 ******************************************************************************/

void
LauncherLog_Start(void)
{
    int dFile;

    LauncherLog_PrepareStreams();
    dFile = _OpenSessionLog();
    if (dFile < 0)
    {
        perror("[Launcher] Cannot create session log");
        return;
    }

    fflush(stdout);
    fflush(stderr);
    if (!LauncherLog_Redirect(dFile, &_dSavedOut, &_dSavedErr))
    {
        _RestoreStreams();
        remove(_sSessionPath);
        return;
    }

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
}

void
LauncherLog_Finish(bool_t bUpdateFailed)
{
    if (_dSavedOut < 0)
    {
        return;
    }

    _RestoreStreams();
    if (!bUpdateFailed)
    {
        LauncherLog_Replace(_sSessionPath);
    }
}
