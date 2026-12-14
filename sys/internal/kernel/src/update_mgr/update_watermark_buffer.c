#include <kernel/threadmgr_driver.h>
#include "update_internal.h"
#include "update_packet.h"

int UpdateUtilCreatePacketPayloadPupWMWithBuffer(void **packet,
		SceKernelPAVector **dataVector, SceKernelPAVector **vectorVector,
		const PupHeaderDigest *headerDigest, void **bufferOut, SceSize size)
{
	void *buffer = NULL;
	int result;

	if (!dataVector || !packet)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!headerDigest || !vectorVector)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!size || !bufferOut)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (UpdateUtilAllocateBuffer(size, &buffer, sceKernelGetProcessId())) {
		result = SCE_SBL_US_ERROR_NO_MEMORY;
		goto release;
	}
	if (!buffer)
		return SCE_SBL_US_ERROR_NO_MEMORY;
	result = UpdateUtilCreatePacketPayloadPupWM((UpdateDigestPacketPayload **)packet,
			dataVector, vectorVector, headerDigest, buffer, size);
	if (!result) {
		*bufferOut = buffer;
		return result;
	}
release:
	{
		void *releaseBuffer = buffer;

		if (releaseBuffer)
			UpdateUtilReleaseBuffer(releaseBuffer, sceKernelGetProcessId());
	}
	return result;
}
