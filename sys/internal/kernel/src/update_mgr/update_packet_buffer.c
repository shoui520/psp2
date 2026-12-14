#include <kernel/threadmgr_driver.h>
#include "update_internal.h"
#include "update_packet.h"

int UpdateUtilCreatePacketPayloadWithBuffer(void **packet,
		SceKernelPAVector **dataVector, SceKernelPAVector **vectorVector,
		void **bufferOut, SceSize size)
{
	void *buffer = NULL;
	void *releaseBuffer;
	int result;

	if (!packet || !dataVector)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!vectorVector || !bufferOut)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!size)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (UpdateUtilAllocateBuffer(size, &buffer, sceKernelGetProcessId())) {
		result = SCE_SBL_US_ERROR_NO_MEMORY;
		goto release;
	}
	if (!buffer)
		return SCE_SBL_US_ERROR_NO_MEMORY;
	result = UpdateUtilCreatePacketPayload((UpdatePacketPayload **)packet,
			dataVector, vectorVector, buffer, size);
	if (!result) {
		*bufferOut = buffer;
		return result;
	}
release:
	releaseBuffer = buffer;
	if (releaseBuffer)
		UpdateUtilReleaseBuffer(releaseBuffer, sceKernelGetProcessId());
	return result;
}
