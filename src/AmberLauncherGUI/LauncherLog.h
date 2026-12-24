#ifndef AL_LAUNCHER_LOG_H
#define AL_LAUNCHER_LOG_H

#include <sewer/types.hxx>

#define AL_LOG_DIR  "Data/Launcher/Logs"
#define AL_LOG_FILE AL_LOG_DIR "/al_log.txt"

/** @brief Capture stdout and stderr in a new numbered session log. */
void
LauncherLog_Start(void);

/**
 * @brief Restore the original streams and finalize the session log.
 * @param bUpdateFailed Keep the numbered file if an update failed.
 */
void
LauncherLog_Finish(bool_t bUpdateFailed);

void
LauncherLog_PrepareStreams(void);

int
LauncherLog_CreateFile(const char *sPath);

bool_t
LauncherLog_Redirect(int dFile, int *pSavedOut, int *pSavedErr);

void
LauncherLog_Restore(int dSaved, int dTarget);

void
LauncherLog_Replace(const char *sPath);

#endif
