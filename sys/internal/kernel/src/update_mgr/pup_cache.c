#include <kernel/sysmem/sysclib.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/threadmgr_driver.h>
#include "update_internal.h"

int PupUtilPupGetCachedHeader(PupCachedHeader *header)
{
	PupSegment *segments, *fileSegments;
	PupSegmentSignature *fileSignatures;
	PupSegmentSignature *signatures;
	PupHeader *fileHeader;
	SceUID heapId;
	uint32_t count;

	heapId = UpdateUtilGetHeapId();
	if (!header)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	UpdateUtilLockPupHeader();
	memcpy(&header->header, &pupFileHeader, sizeof(PupHeader));
	count = pupFileHeader.m_segment_num;
	segments = sceKernelAllocHeapMemory(heapId,
		(sizeof(PupSegment) + sizeof(PupSegmentSignature)) * count + sizeof(PupHeaderDigest));
	if (!segments) {
		UpdateUtilUnlockPupHeader();
		return SCE_SBL_US_ERROR_NO_MEMORY;
	}
	header->allocation = segments;
	fileHeader = pupFileBuffer;
	header->segments = segments;
	fileSegments = (PupSegment *)(fileHeader + 1);
	memcpy(header->segments, fileSegments, sizeof(PupSegment) * count);
	signatures = (PupSegmentSignature *)(segments + count);
	header->signatures = signatures;
	fileSignatures = (PupSegmentSignature *)(fileSegments + count);
	memcpy(signatures, fileSignatures, sizeof(PupSegmentSignature) * count);
	header->headerDigest = (PupHeaderDigest *)(signatures + count);
	*header->headerDigest = *(PupHeaderDigest *)(fileSignatures + count);
	UpdateUtilUnlockPupHeader();
	return 0;
}

int PupUtilPupFreeCachedHeader(void)
{
	PupHeader *buffer;

	UpdateUtilLockPupHeader();
	buffer = pupFileBuffer;
	pupFileBufferSize = 0;
	if (buffer)
		UpdateUtilReleaseBuffer(buffer, sceKernelGetProcessId());
	pupFileBuffer = NULL;
	return UpdateUtilUnlockPupHeader();
}
