#include <kernel/iofilemgr_driver.h>
#include <sbl/sblaimgr.h>
#include <kernel/sysmem/cpu.h>
#include <sbl/sm_comm.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/sysmem/sysmem.h>
#include "update_internal.h"
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/qafmgr.h>
#include <sbl/sblpostssmgr.h>
#include <sbl/ss_mgr.h>

static const char pupMagic[8] = "SCEUF";
static const uint32_t pupFallbackVersion = SCE_PSP2_SDK_VERSION;

int PupUtilVerifyPupHeaderAsync(SceSize arglen, PupVerifyThreadArgs *args)
{
	SceKernelPAVector *dataVector, *vectorVector;
	PupHeader *buffer;
	void *packet;
	SceUID fd, heapId;
	uint32_t serviceResult, version, platform;
	unsigned char updateFlag;
	int result, ioFlags, loadSm, residentSm, isDex, attributes, hardwareIndex;

	if (arglen != sizeof(*args)) {
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		goto exit;
	}
	fd = args->fd;
	serviceResult = 0;
	dataVector = NULL;
	loadSm = args->load_sm;
	residentSm = args->resident_sm;
	vectorVector = NULL;
	packet = NULL;
	version = 0;
	heapId = UpdateUtilGetHeapId();
	updateFlag = 0;
	ioFlags = SceThreadmgrForDriver_56C18B11();
	if (ioFlags >= 0)
		ioFlags = SceThreadmgrForDriver_84EB1EA4(ioFlags | 1);
	if (fd < 0) {
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		goto cleanup;
	}
	if (sceIoLseek(fd, 0, SCE_SEEK_SET) < 0)
		goto readError;
	result = UpdateUtilIoRead(fd, 0, sizeof(pupFileHeader), &pupFileHeader);
	if (result)
		goto cleanup;
	if (timingsafe_memcmp(&pupFileHeader, pupMagic, 7) ||
	    pupFileHeader.m_segment_num >= 161) {
		result = SCE_SBL_US_ERROR_BAD_MAGIC;
		goto cleanup;
	}
	pupFileBufferSize = (sizeof(PupSegment) + sizeof(PupSegmentSignature)) *
		(uint32_t)pupFileHeader.m_segment_num + sizeof(PupHeader) + sizeof(PupHeaderDigest);
	if (pupFileBuffer) {
		buffer = pupFileBuffer;
		UpdateUtilReleaseBuffer(buffer, sceKernelGetProcessId());
		pupFileBuffer = NULL;
	}
	result = UpdateUtilCreatePacketPayloadWithBuffer(&packet, &dataVector,
		&vectorVector, (void **)&pupFileBuffer, pupFileBufferSize);
	if (result)
		goto cleanup;
	if (sceIoLseek(fd, 0, SCE_SEEK_SET) < 0)
		goto readError;
	result = UpdateUtilIoRead(fd, 0, pupFileBufferSize, pupFileBuffer);
	if (result)
		goto cleanup;
	sceKernelDcacheCleanRange(pupFileBuffer, (pupFileBufferSize + 63) & ~63);
	if (loadSm) {
		pupSmId = -1;
		result = UpdateUtilSetupSm(0, &pupSmId, 0);
		if (result)
			goto cleanup;
	}
	result = sceSblSmCommCallFunc(pupSmId, 0x10002, &serviceResult, packet, 4032);
	if (result)
		goto cleanup;
	result = serviceResult;
	if (result)
		goto cleanup;
	if (timingsafe_memcmp(pupFileBuffer, &pupFileHeader, sizeof(PupHeader)) ||
	    ((pupFileHeader.m_attribute[0] & 1) &&
	     !SceQafMgrForDriver_3CB55F98() && !SceSblPostSsMgrForDriver_7ACCAA50() &&
	     !SceSblPostSsMgrForDriver_9D1D8EE5() && !SceSblPostSsMgrForDriver_9D2E2D39())) {
		result = SCE_SBL_US_ERROR_MISMATCH;
		goto cleanup;
	}
	if (SceSblSsMgrForKernel_sceSblPmMgrGetProductMode(&updateFlag))
		updateFlag = 0;
	attributes = pupFileHeader.m_attribute[0];
	if ((attributes & 2) && !updateFlag) {
		result = SCE_SBL_US_ERROR_INVALID_STATE;
		goto cleanup;
	}
	platform = pupFileHeader.platform;
	if (platform && !(SceSblAIMgrForDriver_D78B04A2() && platform == 2) &&
	    !((isDex = SceSblAIMgrForDriver_F4B98F66()) && platform == 4) &&
	    !((SceSblAIMgrForDriver_274663A0() || SceSblAIMgrForDriver_3B638885()) &&
	      (platform == 1 || (SceQafMgrForDriver_3CB55F98() && (attributes & 1)))) &&
	    !(isDex && platform == 2 && SceQafMgrForDriver_3CB55F98() && (attributes & 1))) {
		result = SCE_SBL_US_ERROR_PLATFORM;
		goto cleanup;
	}
	if (SpkgInfoUtilGetHardwareIndex(&hardwareIndex))
		hardwareIndex = 0;
	if (!(SpkgInfoUtilGetHardwareSupportMask(hardwareIndex) & pupFileHeader.m_support_list))
		goto versionError;
	if (updateUseSysconNvsService) {
		if (SpkgInfoUtilGetVersion(1, 16, &version, 0, pupSmId))
			version = pupFallbackVersion;
		if (SpkgInfoUtilIsBelowMinimumVersion(1, pupFileHeader.m_format_version, version))
			goto versionError;
	}
	if ((pupFileHeader.m_attribute[0] & 4) && pupFileHeader.m_base_version)
		result = pupFileHeader.m_base_version == version ? 0 : SCE_SBL_US_ERROR_BAD_VERSION;
cleanup:
	SceThreadmgrForDriver_84EB1EA4(ioFlags);
	if (dataVector)
		sceKernelFreeHeapMemory(heapId, dataVector);
	if (vectorVector)
		sceKernelFreeHeapMemory(heapId, vectorVector);
	if (packet)
		sceKernelFreeHeapMemory(heapId, packet);
	if (!residentSm && pupSmId != -1) {
		UpdateUtilStopSm(&pupSmId);
		pupSmId = -1;
	}
exit:
	return sceKernelExitThread(result);
readError:
	result = SCE_SBL_US_ERROR_IO;
	goto cleanup;
versionError:
	result = SCE_SBL_US_ERROR_BAD_VERSION;
	goto cleanup;
}
