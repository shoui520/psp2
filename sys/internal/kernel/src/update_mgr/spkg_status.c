#include "update_internal.h"

int SpkgUtilGetStatus(int nodeType, uint32_t requestId, uint32_t *seq_no,
		uint32_t *result, uint32_t *progress, uint32_t *written_rates)
{
	UpdateUtilNodeStatus status;
	int error;

	if (!seq_no || !result)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!progress || !written_rates)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	error = UpdateUtilGetNodeStatusLocked(nodeType, &status);
	if (error)
		return error;
	if (status.requestId != requestId && requestId)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	*seq_no = status.seq_no;
	*progress = status.progress;
	*written_rates = status.written_rates;
	if (!requestId)
		*result = updateLastResult;
	else
		*result = status.result;
	return error;
}
