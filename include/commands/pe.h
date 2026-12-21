#ifndef __AMBER_LAUNCHER_COMMAND_PE_H
#define __AMBER_LAUNCHER_COMMAND_PE_H

#include <core/common.h>

struct lua_State;

__EXTERN_C

extern CAPI CBOOL
PE_WriteCopy(const char *sPath, const unsigned char *pData, long dSize, const char *sSource);

extern CAPI int
LUA_SetLargeAddressAware(struct lua_State *L);

__END_C

#endif
