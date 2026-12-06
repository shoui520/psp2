/*
 * Additional SceNpUtility community wrappers used by SceNpMessage / SceNpMessageDialogImpl.
 */
#include <stddef.h>
#include <scetypes.h>
#include <np/np_error.h>
#include "np/np_utility/np_utility_internal.h"
#include "np/np_community/np_community.h"
#include "np_community_ext.h"

int npCommunityInitWithMem(SceSize size, void *memblock)
{
	return npCommunityInit(NP_COMMUNITY_INIT_PARAM, NULL, NULL, size, memblock);
}

int npCommunityIsInitialized(int *isInitialized)
{
	if (isInitialized != NULL)
		*isInitialized = SceNpUtility_16954FFF();
	return 0;
}

int npCommunitySetTimeout(SceInt32 reqId, int resolveRetry, int resolveTimeout,
			  int connTimeout, int sendTimeout, int recvTimeout)
{
	if (SceNpUtility_16954FFF() != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	return SceNpUtility_A0991531(reqId, resolveRetry, resolveTimeout, connTimeout,
				     sendTimeout, recvTimeout);
}
