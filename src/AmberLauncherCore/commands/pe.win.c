#include <commands/pe.h>

#if defined(_WIN32) || defined(_WIN64)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

CAPI CBOOL
PE_WriteCopy(const char *sPath, const unsigned char *pData, long dSize, const char *sSource)
{
    char *sTemp = malloc(strlen(sPath) + 12);
    CBOOL bOK;
    HANDLE hFile;
    DWORD dWritten;
    (void)sSource;

    if (!sTemp)
        return CFALSE;
    sprintf(sTemp, "%s.%lu", sPath, (unsigned long)GetCurrentProcessId());
    hFile = CreateFileA(sTemp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        free(sTemp);
        return CFALSE;
    }
    bOK = WriteFile(hFile, pData, (DWORD)dSize, &dWritten, NULL) && dWritten == (DWORD)dSize;
    bOK = CloseHandle(hFile) && bOK && MoveFileExA(sTemp, sPath, MOVEFILE_REPLACE_EXISTING);
    if (!bOK)
        remove(sTemp);
    free(sTemp);
    return bOK;
}

#endif
