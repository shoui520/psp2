#include <kernel/threadmgr_driver.h>
#include <kernel/update_mgr.h>
#include "spkg_peripherals.h"
#include <driver/dfmgr/cpup.h>

extern int updateCpupContext;
extern int updateCpupUpdateStarted;
extern int updateCpupUpdateTriggered;

int CpUtilWriteFirmware(const void *buffer, uint64_t size, uint32_t version,
	unsigned int nodeType, UpdateUtilNodeStatus *status)
{
	uint32_t result = 0, progress = 0, detail = 0;
	unsigned int total = size;
	unsigned int remaining, offset, chunkSize, context;
	const uint8_t *data = buffer;

	if (!updateCpupConnected)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if (sceDeci4pCpupStartUpdateForDriver(version, total,
		(uint32_t *)&updateCpupContext))
		return SCE_SBL_US_ERROR_IO;
	updateCpupUpdateStarted = 1;
	if (!buffer || !total) {
		SceDeci4pCpupForDriver_02CDA82C(updateCpupContext);
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	}
	remaining = total;
	offset = 0;
	context = updateCpupContext;
	do {
		chunkSize = remaining >= 65536 ? 65536 : remaining;
		if (sceDeci4pCpupTransferUpdatePackageForDriver(context, offset, chunkSize, data)) {
			SceDeci4pCpupForDriver_02CDA82C(updateCpupContext);
			return SCE_SBL_US_ERROR_IO;
		}
		remaining -= chunkSize;
		offset += chunkSize;
		data += chunkSize;
		if (status) {
			status->progress = 3;
			status->written_rates = 100 - 100 * remaining / total;
			status->seq_no++;
			UpdateUtilUpdateNodeStatus(nodeType, status);
		}
		sceKernelDelayThread(10000);
	} while (remaining);
	if (sceDeci4pCpupTriggerUpdateForDriver(updateCpupContext)) {
		SceDeci4pCpupForDriver_02CDA82C(updateCpupContext);
		return SCE_SBL_US_ERROR_IO;
	}
	updateCpupUpdateTriggered = 1;
	while (!sceDeci4pCpupGetProgressForDriver(updateCpupContext, &result,
		&progress, &detail)) {
		if (!result)
			return 0;
		if ((int32_t)result < 0)
			break;
		sceKernelDelayThread(100000);
	}
	return SCE_SBL_US_ERROR_IO;
}
