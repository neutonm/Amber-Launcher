#include <commands/pe.h>

#if defined(__unix__) || defined(__APPLE__)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/stat.h>
#include <unistd.h>

CAPI CBOOL
PE_WriteCopy(const char *sPath, const unsigned char *pData, long dSize, const char *sSource)
{
    char *sTemp = malloc(strlen(sPath) + 8);
    CBOOL bOK;
    struct stat tStat;
    int dFile;

    if (!sTemp)
        return CFALSE;
    sprintf(sTemp, "%s.XXXXXX", sPath);
    dFile = mkstemp(sTemp);
    if (dFile < 0)
    {
        free(sTemp);
        return CFALSE;
    }
    bOK = stat(sSource, &tStat) == 0 &&
          write(dFile, pData, (size_t)dSize) == dSize &&
          fchmod(dFile, tStat.st_mode & 0777) == 0;
    bOK = close(dFile) == 0 && bOK && rename(sTemp, sPath) == 0;
    if (!bOK)
        remove(sTemp);
    free(sTemp);
    return bOK;
}

#endif
