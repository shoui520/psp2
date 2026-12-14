/* Adhoc 160-bit initial key exchange. */
#include <kernel/threadmgr_driver.h>
#include "gcauth_errors.h"
#include "adhoc.h"

extern SceUID gcAuthAdhocSemaphore;
extern int gcAuthAdhocInitialized;
extern GcAuthAdhocCertificate gcAuthAdhocCertificate;
extern GcAuthAdhocWorkspace gcAuthAdhocWorkspace;
extern GcAuthAdhocGeneratedKeyPair gcAuthAdhocGeneratedKeyPair;
int GcAuthExecuteKirkCommand(void *output, const void *input, int command,
		size_t size, int keyId);

int GcAuthAdhocCreateContext160(const GcAuthAdhocCreateContext160Request *request)
{
	GcAuthAdhocContext160 *context = request->context;
	unsigned char *packet = request->packet;
	const unsigned char *source;
	const unsigned char *end;
	int result;

	if (sceKernelWaitSema(gcAuthAdhocSemaphore, 1, NULL) != 0)
		return SCE_GCAUTHMGR_ERROR_ADHOC_SEMAPHORE;
	if (context == NULL || packet == NULL) {
		result = SCE_GCAUTHMGR_ERROR_ADHOC_INVALID_ARGUMENT;
		goto finish;
	}
	result = SCE_GCAUTHMGR_ERROR_ADHOC_NOT_INITIALIZED;
	if (!gcAuthAdhocInitialized)
		goto finish;
	result = GcAuthAdhocReadCertificate160();
	if (result != 0)
		goto finish;
	if (GcAuthExecuteKirkCommand(&gcAuthAdhocGeneratedKeyPair, NULL,
			12, 0, 0) != 0) {
		result = SCE_GCAUTHMGR_ERROR_ADHOC_RNG;
		goto finish;
	}
	GcAuthAdhocBuildMessage((unsigned char *)context,
		(const unsigned char *)&gcAuthAdhocGeneratedKeyPair, 60,
		(const unsigned char *)&gcAuthAdhocCertificate, 16,
		NULL, 0, NULL, 0);
	result = GcAuthAdhocEncryptPacket(
		gcAuthAdhocGeneratedKeyPair.key160.publicKey.serialized, 40,
		(const unsigned char *)&gcAuthAdhocCertificate, 96,
		NULL, 0, NULL, 0, NULL, 0, NULL, 0);
	if (result == 0) {
		source = (const unsigned char *)gcAuthAdhocWorkspace.counterStream.blocks;
		end = source + 160;
		do {
			*packet++ = *source++;
		} while (source != end);
	}
finish:
	if (sceKernelSignalSema(gcAuthAdhocSemaphore, 1) != 0)
		result = SCE_GCAUTHMGR_ERROR_ADHOC_SEMAPHORE;
	return result;
}
