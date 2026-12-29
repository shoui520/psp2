/*
 * signup_image_manager.cpp: thread-safe URL-keyed image fetch and Surface LRU
 * cache (SceSignupImageManager, 0x81033c2c..0x81034486).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <image/image.h>
#include <job/job.h>
#include <std/list>
#include <std/string>
#include <std/string.h>
#include <thread/thread.h>
#include "signup_http.h"
#include "signup_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::image;
using namespace paf::job;
using namespace paf::thread;

class SignupImageCacheEntry {
public:
	SignupImageCacheEntry();
	~SignupImageCacheEntry();

	string m_url;
	intrusive_ptr<Surface> m_surface;
	list<SignupImageLoadCallback *> m_callbacks;
};

class SignupImageManager {
public:
	explicit SignupImageManager(SurfacePool *pool);
	virtual ~SignupImageManager();

	void NotifyEntry(SignupImageCacheEntry *entry, int32_t result);
	void RequestImage(const char *url, SignupImageLoadCallback *callback,
			  const SignupImageExtentRequest *extent);
	void CancelAll(Callback0 *onCanceled);
	void ClearAll();
	intrusive_ptr<Surface> CreateSurface(SurfacePool *pool, const SharedPtr<Image> &image,
					     int32_t imageType, void *userData);
	void OnImageFetched(SignupImageFetchJob *job, int32_t result,
			    SignupImageCacheEntry *entry);

private:
	SurfacePool *m_surfacePool;
	JobQueue *m_jobQueue;
	SignupImageClient *m_httpClient;
	list<SignupImageCacheEntry *> m_cachedEntries;
	list<SignupImageCacheEntry *> m_pendingEntries;
	RMutex m_mutex;
	Callback0 *m_cancelCallback;
};

static SignupImageManager *s_imageManager = NULL;

SignupImageCacheEntry::SignupImageCacheEntry()
	: m_url(), m_surface(), m_callbacks()
{
}

SignupImageCacheEntry::~SignupImageCacheEntry()
{
	while (m_callbacks.size() != 0) {
		SignupImageLoadCallback *cb = m_callbacks.front();
		m_callbacks.pop_front();
		if (cb != NULL)
			delete cb;
	}
}

SignupImageManager::SignupImageManager(SurfacePool *pool)
	: m_surfacePool(pool),
	  m_jobQueue(NULL),
	  m_httpClient(NULL),
	  m_cachedEntries(),
	  m_pendingEntries(),
	  m_mutex("SceSignupImageManager", 0),
	  m_cancelCallback(NULL)
{
	JobQueue::Option opt;
	opt.priority = GetPriority()->normal + 1;
	m_jobQueue = new JobQueue("SceSignupImageManager", &opt);
	m_httpClient = new SignupImageClient(m_jobQueue);
	m_httpClient->m_maxHttpsConns = 1;
}

SignupImageManager::~SignupImageManager()
{
	m_mutex.Lock();
	while (m_cachedEntries.size() != 0) {
		SignupImageCacheEntry *entry = m_cachedEntries.front();
		m_cachedEntries.pop_front();
		delete entry;
	}
	while (m_pendingEntries.size() != 0) {
		SignupImageCacheEntry *entry = m_pendingEntries.front();
		m_pendingEntries.pop_front();
		delete entry;
	}
	if (m_cancelCallback != NULL) {
		delete m_cancelCallback;
		m_cancelCallback = NULL;
	}
	if (m_httpClient != NULL) {
		delete m_httpClient;
		m_httpClient = NULL;
	}
	if (m_jobQueue != NULL) {
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
	m_mutex.Unlock();
}

void SignupImageManager::NotifyEntry(SignupImageCacheEntry *entry, int32_t result)
{
	m_mutex.Lock();
	while (entry->m_callbacks.size() != 0) {
		SignupImageLoadCallback *cb = entry->m_callbacks.front();
		entry->m_callbacks.pop_front();
		if (cb != NULL) {
			if (result != -1)
				cb->Invoke(entry->m_url.c_str(), result, entry->m_surface);
			delete cb;
		}
	}
	m_mutex.Unlock();
}

void SignupImageManager::RequestImage(const char *url, SignupImageLoadCallback *callback,
				      const SignupImageExtentRequest *extent)
{
	m_mutex.Lock();

	for (list<SignupImageCacheEntry *>::iterator it = m_cachedEntries.begin();
	     it != m_cachedEntries.end(); ++it) {
		if (sce_paf_strcmp(url, (*it)->m_url.c_str()) == 0) {
			if (callback != NULL) {
				(*it)->m_callbacks.push_back(callback);
				NotifyEntry(*it, 0);
			}
			m_mutex.Unlock();
			return;
		}
	}

	for (list<SignupImageCacheEntry *>::iterator it = m_pendingEntries.begin();
	     it != m_pendingEntries.end(); ++it) {
		if (sce_paf_strcmp(url, (*it)->m_url.c_str()) == 0) {
			if (callback != NULL)
				(*it)->m_callbacks.push_back(callback);
			m_mutex.Unlock();
			return;
		}
	}

	SignupImageCacheEntry *entry = new SignupImageCacheEntry();
	if (entry == NULL) {
		m_mutex.Unlock();
		return;
	}
	entry->m_url = url;
	if (callback != NULL)
		entry->m_callbacks.push_back(callback);
	m_pendingEntries.push_back(entry);

	SignupImageRequestOption opt;
	opt.width = extent->width;
	opt.height = extent->height;
	opt.surfacePool = m_surfacePool;
	opt.surfaceCreator = new MemberFuncCallback3<
		SignupImageManager, intrusive_ptr<Surface>,
		SurfacePool *, const SharedPtr<Image> &, int32_t>(
		this, &SignupImageManager::CreateSurface);

	Callback2<SignupImageFetchJob *, int32_t> *doneCb =
		new MemberCallback2<SignupImageManager, SignupImageFetchJob *, int32_t,
				    SignupImageCacheEntry *>(
			this, &SignupImageManager::OnImageFetched, entry);
	m_httpClient->EnqueueImage(url, doneCb, &opt);
	m_mutex.Unlock();
}

void SignupImageManager::CancelAll(Callback0 *onCanceled)
{
	m_mutex.Lock();
	m_cancelCallback = onCanceled;
	if (m_pendingEntries.size() == 0) {
		if (onCanceled != NULL) {
			m_cancelCallback = NULL;
			onCanceled->Invoke();
			delete onCanceled;
		}
		m_mutex.Unlock();
		return;
	}

	for (list<SignupImageCacheEntry *>::iterator it = m_pendingEntries.begin();
	     it != m_pendingEntries.end(); ++it) {
		SignupImageCacheEntry *entry = *it;
		while (entry->m_callbacks.size() != 0) {
			SignupImageLoadCallback *cb = entry->m_callbacks.front();
			entry->m_callbacks.pop_front();
			if (cb != NULL)
				delete cb;
		}
	}
	m_httpClient->CancelAll();
	m_mutex.Unlock();
}

void SignupImageManager::ClearAll()
{
	m_mutex.Lock();
	while (m_cachedEntries.size() != 0) {
		SignupImageCacheEntry *entry = m_cachedEntries.front();
		m_cachedEntries.pop_front();
		delete entry;
	}
	if (m_pendingEntries.size() != 0) {
		for (list<SignupImageCacheEntry *>::iterator it = m_pendingEntries.begin();
		     it != m_pendingEntries.end(); ++it) {
			SignupImageCacheEntry *entry = *it;
			while (entry->m_callbacks.size() != 0) {
				SignupImageLoadCallback *cb = entry->m_callbacks.front();
				entry->m_callbacks.pop_front();
				if (cb != NULL)
					delete cb;
			}
		}
		m_httpClient->CancelAll();
	}
	m_mutex.Unlock();
}

intrusive_ptr<Surface> SignupImageManager::CreateSurface(
	SurfacePool *pool, const SharedPtr<Image> &image, int32_t imageType, void *userData)
{
	(void)userData;
	m_mutex.Lock();

	for (;;) {
		intrusive_ptr<Surface> surf(new Surface(
			pool,
			image->GetExtent().w,
			image->GetExtent().h,
			image->GetMode(),
			image->GetOrder(),
			image->GetArraySize().x,
			imageType,
			false));
		if (surf.get() != NULL && surf->GetMemory() != NULL) {
			m_mutex.Unlock();
			return surf;
		}
		if (m_cachedEntries.size() == 0)
			break;
		SignupImageCacheEntry *oldest = m_cachedEntries.front();
		m_cachedEntries.pop_front();
		delete oldest;
	}

	m_mutex.Unlock();
	return intrusive_ptr<Surface>();
}

void SignupImageManager::OnImageFetched(SignupImageFetchJob *job, int32_t result,
					SignupImageCacheEntry *entry)
{
	m_mutex.Lock();

	for (list<SignupImageCacheEntry *>::iterator it = m_pendingEntries.begin();
	     it != m_pendingEntries.end(); ++it) {
		if (*it == entry) {
			m_pendingEntries.erase(it);
			break;
		}
	}

	if (result >= 0) {
		entry->m_surface = job->m_surface;
		m_cachedEntries.push_back(entry);
	}

	NotifyEntry(entry, result);

	if (result < 0)
		delete entry;

	if (result == -1 && m_pendingEntries.size() == 0 && m_cancelCallback != NULL) {
		Callback0 *cb = m_cancelCallback;
		m_cancelCallback = NULL;
		cb->Invoke();
		delete cb;
	}

	m_mutex.Unlock();
}

void SignupImageManagerCreate(SurfacePool *pool)
{
	s_imageManager = new SignupImageManager(pool);
}

void SignupImageManagerDestroy()
{
	if (s_imageManager != NULL) {
		delete s_imageManager;
		s_imageManager = NULL;
	}
}

void SignupImageRequest(const char *url, SignupImageLoadCallback *callback,
			const SignupImageExtentRequest *extent)
{
	if (s_imageManager != NULL)
		s_imageManager->RequestImage(url, callback, extent);
}

void SignupImageCancelAll(Callback0 *onCanceled)
{
	if (s_imageManager != NULL)
		s_imageManager->CancelAll(onCanceled);
}

void SignupImageClearAll()
{
	if (s_imageManager != NULL)
		s_imageManager->ClearAll();
}
