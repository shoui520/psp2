/*
 * Additional SceNpUtility community wrappers used by SceNpMessage / SceNpMessageDialogImpl.
 */
#ifndef NP_COMMUNITY_EXT_H
#define NP_COMMUNITY_EXT_H

#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

int npCommunityInitWithMem(SceSize size, void *memblock);
int npCommunityIsInitialized(int *isInitialized);
int npCommunitySetTimeout(SceInt32 reqId, int resolveRetry, int resolveTimeout,
			  int connTimeout, int sendTimeout, int recvTimeout);

#ifdef __cplusplus
}
#endif

#endif
