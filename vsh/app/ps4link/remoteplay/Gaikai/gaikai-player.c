#include <libc/ldtls.h>

static LdTlsIndex tlsIndex = { ~0U, 0 };
static const LdTlsDescRegionInfo tlsRegion = {
	(1U << 16) | sizeof(LdTlsDescRegionInfo), &tlsIndex, &tlsIndex + 1
};
const LdTlsDescRegionInfo *_sceLdTlsModuleInfo = &tlsRegion;
