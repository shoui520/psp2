#include <sm_comm/sm_comm.h>
#include <update_mgr/update_mgr.h>

int UpdateUtilStopSmWithResult(int *smId, SceSblSmCommPair *result)
{
	if (!result || !smId)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	result->result = -1;
	result->additionalResult = -1;
	return sceSblSmCommStopSm(*smId, result);
}
