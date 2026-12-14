/* Serialized signature verification request. */
#include <kernel/threadmgr_driver.h>
#include "gcauth_errors.h"
#include "adhoc.h"

extern SceUID gcAuthAdhocSemaphore;
extern const GcAuthAdhocPublicKey160 gcAuthAdhocPublicKey160Key0;
extern const GcAuthAdhocPublicKey160 gcAuthAdhocPublicKey160Fixed;

int GcAuthAdhocVerifyRequest160(const GcAuthAdhocSign160Request *request)
{
	int result;

	if (request->keyId != 0)
		return SCE_GCAUTHMGR_ERROR_DRMBB_INVALID_ARGUMENT;
	if (sceKernelWaitSema(gcAuthAdhocSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_DRMBB_SEMAPHORE;
	result = SCE_GCAUTHMGR_ERROR_DRMBB_VERIFY;
	if (GcAuthAdhocVerify160(&gcAuthAdhocPublicKey160Key0, request->digest,
			request->signature) == 0)
		result = 0;
	if (sceKernelSignalSema(gcAuthAdhocSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_DRMBB_SEMAPHORE;
	return result;
}

int GcAuthAdhocVerifyFixed160(const GcAuthAdhocVerifyPair160 *request)
{
	const unsigned char *digest = request->digest;
	const GcAuthAdhocSignature160 *signature = request->signature;
	int result;

	if (sceKernelWaitSema(gcAuthAdhocSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_DRMBB_SEMAPHORE;
	if (digest == NULL || signature == NULL ||
			GcAuthAdhocVerify160(&gcAuthAdhocPublicKey160Fixed,
				digest, signature) != 0)
		result = SCE_GCAUTHMGR_ERROR_ADHOC_VERIFY_FIXED;
	else
		result = 0;
	if (sceKernelSignalSema(gcAuthAdhocSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_DRMBB_SEMAPHORE;
	return result;
}
