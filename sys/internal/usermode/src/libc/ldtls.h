#ifndef SCE_LIBC_LDTLS_H
#define SCE_LIBC_LDTLS_H

#include <scetypes.h>

/* what __tls_get_addr is passed: a module index and an offset in its block */
typedef struct LdTlsIndex {
	unsigned int index;
	unsigned int offset;
} LdTlsIndex;

/* the LdTlsIndex entries of a module, from its start-up code */
typedef struct LdTlsDescRegionInfo {
	SceSize size;
	LdTlsIndex *start;
	LdTlsIndex *end;
} LdTlsDescRegionInfo;

int _sceLdTlsRegisterModuleInfo(const void *module, const LdTlsDescRegionInfo *region, int isMain);
int _sceLdTlsUnregisterModuleInfo(const void *module);

#endif
