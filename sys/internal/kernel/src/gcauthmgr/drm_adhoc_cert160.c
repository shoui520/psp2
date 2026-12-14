/* Adhoc 160-bit device certificate. */
#include <kernel/threadmgr_driver.h>
#include "gcauth_errors.h"
#include "adhoc.h"
#include <kernel/idstorage.h>

extern GcAuthAdhocCertificate gcAuthAdhocCertificate;

int GcAuthExecuteKirkCommand(void *output, const void *input, int command,
		size_t size, int keyId);

int GcAuthAdhocReadCertificate160(void)
{
	int permission;
	int result;

	permission = sceKernelSetThreadAccessLevel(128);
	if (permission < 0)
		return permission;
	if (sceIdStorageLookup(0x42, 264,
		&gcAuthAdhocCertificate.certificate160, 184) >= 0 ||
	    sceIdStorageLookup(0x42, 264,
		&gcAuthAdhocCertificate.certificate160, 184) >= 0) {
		if (GcAuthExecuteKirkCommand(NULL,
			&gcAuthAdhocCertificate.certificate160, 18, 184, 0) != 0)
			result = SCE_GCAUTHMGR_ERROR_ADHOC_CERT_VERIFY;
		else
			result = 0;
	} else {
		result = SCE_GCAUTHMGR_ERROR_ADHOC_CERT_READ;
	}
	sceKernelSetThreadAccessLevel(permission);
	return result;
}
