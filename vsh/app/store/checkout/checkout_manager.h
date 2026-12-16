/*
 * SceStoreCheckoutPlugin: CheckoutManager class layout
 * (0x81005318..0x8100BD90, vtable 0x810A7B5C).
 */
#ifndef STORE_CHECKOUT_MANAGER_H
#define STORE_CHECKOUT_MANAGER_H

#include <stddef.h>
#include <stdint.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>

namespace paf {
namespace memory {
class HeapAllocator;
}
namespace graph {
class SurfacePool;
}
}

class CheckoutCommerceClient;
class CheckoutDrmClient;
class CheckoutPageController;
class CheckoutImageLoader;
class CheckoutEventJobManager;
class CheckoutStoreXmlParser;

struct CheckoutStartParam {
	uint32_t sdkVersion;					/* +0x00 */
	uint32_t flags;						/* +0x04 */
	int32_t type;						/* +0x08 */
	const char **skuIds;					/* +0x0C */
	uint32_t skuCount;					/* +0x10 */
	const char **productIds;				/* +0x14 */
	uint32_t productCount;					/* +0x18 */
	int32_t *entitlementIds;				/* +0x1C */
	void *flagPtr;						/* +0x20 */
	void *stringPtr;					/* +0x24 */
	const char *serviceId;					/* +0x28 */
	const char *extraA;					/* +0x2C */
	const char *extraB;					/* +0x30 */
	const char *extraC;					/* +0x34 */
};

typedef char CheckoutStartParamSizeCheck[sizeof(CheckoutStartParam) == 0x38 ? 1 : -1];

struct CheckoutCallbackSlot {
	void *handler;
	void *userData;
	uint32_t flags;
	uint32_t reserved;
};

void CheckoutPageControllerNotifyImageLoaded(CheckoutPageController *ctrl);

class CheckoutLegalDialogCallbackBase {
public:
	CheckoutLegalDialogCallbackBase() {}
	virtual ~CheckoutLegalDialogCallbackBase() {}
	virtual void OnAccept() {}
	virtual void OnCancel() {}
};

class CheckoutManager {
public:
	CheckoutManager(paf::Plugin *plugin, uint32_t ctxId, uint32_t sessionId,
			paf::memory::HeapAllocator *heapAllocator,
			paf::graph::SurfacePool *surfacePool,
			paf::graph::SurfacePool *textSurfacePool,
			void *heapBuf, int32_t heapBufSize, int32_t mode);
	virtual ~CheckoutManager();

	void Cleanup();
	void ReportError(int32_t errorCode);
	void StartJob(int32_t jobIndex);
	void Start(int32_t action, CheckoutStartParam *param);
	void ClosePasswordDialog();
	void FinishSession();
	void CancelCurrentJob();
	void Abort(int32_t reason, bool flag);
	void Stop();
	void DispatchAction();
	void EnqueueJob(paf::common::SharedPtr<paf::job::JobItem> job);
	bool IsRunningJob11();
	bool OnExit();
	bool HasPasswordDialog();
	void ReportErrorWrapper(int32_t errorCode);
	void ShowAddFundsPrompt();

	static void OnClosePasswordDialogCallback(void *userData);

	int32_t m_state;					/* +0x04 */
	int32_t m_subState;					/* +0x08 */
	int32_t m_lastError;					/* +0x0C */
	bool m_isCanceling;					/* +0x10 */
	bool m_isAborted;					/* +0x11 */
	void *m_requestData;					/* +0x14 */
	void *m_responseData;					/* +0x18 */
	void *m_resultCallback;					/* +0x1C */
	paf::math::v4 m_bgColor;				/* +0x20 */
	paf::math::v4 m_dimmerColor;				/* +0x30 */
	CheckoutCommerceClient *m_commerceClient;		/* +0x40 */
	CheckoutDrmClient *m_drmClient;				/* +0x44 */
	CheckoutPageController *m_pageController;		/* +0x48 */
	CheckoutImageLoader *m_imageLoader;			/* +0x4C */
	CheckoutEventJobManager *m_eventJobManager;		/* +0x50 */
	CheckoutStoreXmlParser *m_storeXmlParser;		/* +0x54 */
	paf::common::SharedPtr<paf::job::JobItem> m_activeJob;	/* +0x58 */
	paf::job::JobQueue m_jobQueue;				/* +0x60 */
	bool m_flagA;						/* +0x8C */
	bool m_flagB;						/* +0x8D */
	bool m_flagC;						/* +0x8E */
	bool m_flagD;						/* +0x8F */
	paf::memory::HeapAllocator *m_imageAllocator;		/* +0x90 */
	paf::graph::SurfacePool *m_surfacePool;			/* +0x94 */
	paf::graph::SurfacePool *m_textSurfacePool;		/* +0x98 */
	int32_t m_resultCode;					/* +0x9C */
};

typedef char CheckoutManagerSizeCheck[sizeof(CheckoutManager) == 0xA0 ? 1 : -1];

#endif
