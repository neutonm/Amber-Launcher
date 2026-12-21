#include <commands/pe.h>
#include <core/luainc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PE_LAA 0x20

static long
_ReadCharacteristics(FILE *pFile, CBOOL *pEnabled)
{
    unsigned char sHeader[64];
    long dOffset;

    if (fread(sHeader, 1, 64, pFile) != 64 || memcmp(sHeader, "MZ", 2) != 0 ||
        sHeader[63] >= 128)
        return -1;
    dOffset = sHeader[60] + 256L * sHeader[61] + 65536L * sHeader[62] + 16777216L * sHeader[63];
    if (dOffset < 64 || fseek(pFile, dOffset, SEEK_SET) != 0 ||
        fread(sHeader, 1, 26, pFile) != 26 || memcmp(sHeader, "PE\0\0\x4c\x01", 6) != 0 ||
        sHeader[24] != 0x0b || sHeader[25] != 1)
        return -1;
    *pEnabled = (sHeader[22] & PE_LAA) != 0;
    return dOffset + 22;
}

CAPI int
LUA_SetLargeAddressAware(lua_State *L)
{
    const char *sPath = luaL_checkstring(L, 1);
    const char *sBackup = luaL_checkstring(L, 2);
    CBOOL bEnable = lua_toboolean(L, 3) ? CTRUE : CFALSE;
    CBOOL bEnabled, bOK = CFALSE;
    FILE *pFile = fopen(sPath, "rb");
    unsigned char *pData = NULL;
    long dOffset, dSize;

    if (!pFile)
        goto done;
    dOffset = _ReadCharacteristics(pFile, &bEnabled);
    if (dOffset < 0)
        goto done;
    if (bEnabled == bEnable)
    {
        bOK = CTRUE;
        goto done;
    }

    if (fseek(pFile, 0, SEEK_END) != 0 || (dSize = ftell(pFile)) < 0 ||
        dOffset >= dSize || fseek(pFile, 0, SEEK_SET) != 0)
        goto done;
    pData = malloc((size_t)dSize);
    if (!pData)
        goto done;
    bOK = fread(pData, 1, (size_t)dSize, pFile) == (size_t)dSize;
    fclose(pFile);
    pFile = NULL;
    if (bOK && bEnable)
        bOK = PE_WriteCopy(sBackup, pData, dSize, sPath);
    if (bOK)
    {
        if (bEnable)
            pData[dOffset] |= PE_LAA;
        else
            pData[dOffset] &= ~PE_LAA;
        bOK = PE_WriteCopy(sPath, pData, dSize, sPath);
    }

done:
    if (pFile)
        fclose(pFile);
    free(pData);
    lua_pushboolean(L, bOK);
    return 1;
}
