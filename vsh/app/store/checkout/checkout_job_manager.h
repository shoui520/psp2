/*
 * SceStoreCheckoutPlugin: JobManagerBase, EventJobManager, and ImageLoader
 * (0x8100FA20..0x8100FB94, 0x81010750..0x81011A18).
 */
#ifndef STORE_CHECKOUT_JOB_MANAGER_H
#define STORE_CHECKOUT_JOB_MANAGER_H

#include <stddef.h>
#include <stdint.h>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <image/image.h>
#include <graphics/surface/surface.h>
#include "checkout_string.h"

class CheckoutManager;
class CheckoutHttpClient;

class CheckoutJobTask {
public:
	virtual ~CheckoutJobTask() {}
};

class CheckoutJobManagerBase {
public:
	CheckoutJobManagerBase(CheckoutManager *manager);
	virtual ~CheckoutJobManagerBase();

	virtual void OnRun() = 0;
	virtual void OnFinish();

	void Enqueue(CheckoutJobTask *task);
	void Cancel();

	CheckoutManager *m_manager;				/* +0x04 */
	CheckoutHttpClient *m_httpClient;			/* +0x08 */
	paf::common::SharedPtr<paf::job::JobItem> m_jobItem;	/* +0x0C */
	CheckoutJobTask *m_currentTask;				/* +0x14 */
	paf::vector<CheckoutJobTask *> m_pendingTasks;		/* +0x18 */
};

typedef char CheckoutJobManagerBaseSizeCheck[sizeof(CheckoutJobManagerBase) == 0x28 ? 1 : -1];

class CheckoutEventTask : public CheckoutJobTask {
public:
	CheckoutEventTask(int32_t eventId, const char *querySuffix)
		: m_eventId(eventId), m_querySuffix(paf::string(querySuffix))
	{
	}
	virtual ~CheckoutEventTask() {}

	int32_t m_eventId;
	CheckoutSecureString m_querySuffix;
};

typedef char CheckoutEventTaskSizeCheck[sizeof(CheckoutEventTask) == 0x14 ? 1 : -1];

class CheckoutEventJobManager : public CheckoutJobManagerBase {
public:
	CheckoutEventJobManager(CheckoutManager *manager);
	virtual ~CheckoutEventJobManager() {}

	void SendEvent(int32_t eventId, const char *querySuffix);

	virtual void OnRun();
	virtual void OnFinish();
};

typedef char CheckoutEventJobManagerSizeCheck[sizeof(CheckoutEventJobManager) == 0x28 ? 1 : -1];

class CheckoutImageTask : public CheckoutJobTask {
public:
	CheckoutImageTask(const char *url, int32_t width, int32_t height, float scale)
		: m_url(paf::string(url)), m_width(width), m_height(height), m_scale(scale), m_surface()
	{
	}
	virtual ~CheckoutImageTask() {}

	CheckoutSecureString m_url;				/* +0x04 */
	int32_t m_width;					/* +0x10 */
	int32_t m_height;					/* +0x14 */
	float m_scale;						/* +0x18 */
	paf::intrusive_ptr<paf::graph::Surface> m_surface;	/* +0x1C */
};

typedef char CheckoutImageTaskSizeCheck[sizeof(CheckoutImageTask) == 0x20 ? 1 : -1];

class CheckoutImageLoader : public CheckoutJobManagerBase {
public:
	CheckoutImageLoader(CheckoutManager *manager);
	virtual ~CheckoutImageLoader();

	paf::intrusive_ptr<paf::graph::Surface> RequestImage(const char *url, int32_t width,
		int32_t height, float scale, int32_t *outStatus);
	void ClearCache(bool forceAll);

	virtual void OnRun();
	virtual void OnFinish();

	static bool DecodeCancelCallback(void *userData);

	paf::common::SharedPtr<paf::image::Image> m_image;	/* +0x28 */
	paf::image::ImageBuffer m_imageBuf;			/* +0x30 */
	paf::image::ImageBuffer m_clutBuf;			/* +0x38 */
	paf::vector<CheckoutJobTask *> m_cache;			/* +0x40 */
};

typedef char CheckoutImageLoaderSizeCheck[sizeof(CheckoutImageLoader) == 0x50 ? 1 : -1];

#endif
