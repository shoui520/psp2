#include <sm_comm/sm_comm.h>
#include "update_internal.h"
#include "snvs.h"

int SpkgInfoUtilSNVSEncryptSectors(int sectorIndex, const SpkgSnvsSector *input,
		SpkgSnvsSector *output, int loadSm, int existingSmId)
{
	SpkgSnvsSectorsRequest request;
	unsigned int serviceResult;
	int smId = -1;
	int result;

	if (!sectorIndex || (unsigned int)sectorIndex + 1 > 31) {
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		goto finish;
	}
	request.sectorIndex = sectorIndex;
	request.sectorCount = 1;
	request.sectors[0] = *input;
	if (loadSm) {
		result = UpdateUtilSetupSm(0, &smId, 0);
		if (result)
			goto cleanup;
	} else {
		smId = existingSmId;
	}
	result = sceSblSmCommCallFunc(smId, 0x60002, &serviceResult, &request, 40);
	if (result)
		result = serviceResult;
	else
		*output = request.sectors[0];
finish:
	if (!loadSm)
		return result;
cleanup:
	if (smId != -1)
		UpdateUtilStopSm(&smId);
	return result;
}
