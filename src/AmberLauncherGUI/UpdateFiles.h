#ifndef AL_UPDATE_FILES_H
#define AL_UPDATE_FILES_H

#include <nappgui.h>

#define UPDATE_STAGE ".al-update/new"

void
UpdateFiles_Restart(const char *sGame);

bool_t
UpdateFiles_ValidPath(const char *sPath);

bool_t
UpdateFiles_EnsureDirectory(const char *sPath);

bool_t
UpdateFiles_Lock(void);

void
UpdateFiles_Unlock(void);

bool_t
UpdateFiles_Recover(void);

bool_t
UpdateFiles_Prepare(ArrPt(String) *pPaths, const char **sFailedPath);

bool_t
UpdateFiles_Apply(ArrPt(String) *pPaths, const char **sFailedPath);

bool_t
UpdateFiles_ApplyInterruptible(ArrPt(String) *pPaths, const char **sFailedPath,
    bool_t (*allow)(void *, bool_t), void *context);

#endif
