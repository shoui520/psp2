#include <sm_comm/sm_comm.h>
#include "update_internal.h"

int UpdateUtilStopSm(int *smId)
{
	SceSblSmCommPair stopResult;
	int result;

	if (!smId || *smId == -1)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	result = UpdateUtilStopSmWithResult(smId, &stopResult);
	*smId = -1;
	return result;
}
