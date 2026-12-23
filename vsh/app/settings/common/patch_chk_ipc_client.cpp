/*
 * SceShellSvc PatchCheck cache IPMI client (0x81189708..0x81189798 CEX).
 */
#include <scetypes.h>
#include <vsh/lowlayer/src/shell_svc/shell_svc_client.h>

struct GameUpdateCacheEntry {
	SceUInt64 networkTick;
	SceInt32 status;
	SceUInt32 flags;
};

namespace {

/* 0x81189720 */
static __attribute__((noinline)) SceInt32 invokeSetPatchCheckCache(
	IPMI::Client *client, const char *titleId,
	const GameUpdateCacheEntry *entry, int updateMask)
{
	int res = 0;
	int maskVal = updateMask;
	IPMI::DataInfo inData[3];
	inData[0].pData = &maskVal;
	inData[0].dataSize = sizeof(maskVal);
	inData[1].pData = titleId;

	const char *p = titleId;
	SceUInt32 len = 0;
	while (*p != '\0') {
		++p;
		++len;
	}
	inData[1].dataSize = len + 1;
	inData[2].pData = entry;
	inData[2].dataSize = sizeof(*entry);

	SceInt32 err = client->invokeSyncMethod(0x00190002u, inData, 3, &res, NULL, 0);
	if (err == 0)
		err = res;
	return err;
}

} /* namespace */

/* 0x81189708 */
int shellGameUpdateEnqueueCacheWrite(const char *titleId, const GameUpdateCacheEntry *entry,
				     int updateMask)
{
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return invokeSetPatchCheckCache(client, titleId, entry, updateMask);
}
