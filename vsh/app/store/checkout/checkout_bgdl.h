#ifndef CHECKOUT_BGDL_H
#define CHECKOUT_BGDL_H

#include <scetypes.h>

struct CheckoutBgdlConnectParam {
	SceUInt32 reserved[4];
	int budgetMode;
};

struct CheckoutBgdlDispatcherState {
	SceUInt32 status;
	SceUInt32 progress;
	SceUInt32 reserved;
	SceInt32 errorCode;
};

int CheckoutBgdlInit(const CheckoutBgdlConnectParam *param);
int CheckoutBgdlTerm(void);
int CheckoutBgdlCancelAll(void);
int CheckoutBgdlRegisterDownload(const void *req, void *outInfo, SceUInt32 *outTaskId);
int CheckoutBgdlGetDispatcherState(SceUInt32 taskId, CheckoutBgdlDispatcherState *outState,
				   int *outParam);
int CheckoutBgdlGetSpaceInfo(SceUInt32 type, void *outSpaceInfo);
int CheckoutBgdlRequestFgdlTitle(const void *req, int *outParam);
int CheckoutBgdlStartAutoDownload(const void *param);
int CheckoutBgdlStartTitleDownload(const void *param);
int CheckoutBgdlWaitDispatcher(SceUInt32 taskId, int *outParam);

#endif /* CHECKOUT_BGDL_H */
