/*
 * initialsetup_plugin's cached image manager singleton.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/list>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include "initialsetup_plugin.h"

using namespace paf;

namespace {

struct ImageCacheEntry {
	ImageCacheEntry() : surface(NULL)
	{
	}
	~ImageCacheEntry();

	string url;
	intrusive_ptr<graph::Surface> surface;
	list<ImageManagerListener *> listeners;
};

ImageCacheEntry::~ImageCacheEntry()
{
	if (listeners.size() != 0) {
		list<ImageManagerListener *>::iterator it = listeners.begin();
		while (it != listeners.end()) {
			ImageManagerListener *listener = *it;
			it = listeners.erase(it);
			if (listener != NULL)
				delete listener;
			++it;
		}
	}
}

class ImageManager : public ImageLoaderListener {
public:
	ImageManager();
	virtual ~ImageManager();
	virtual void OnImageLoaded(intrusive_ptr<graph::Surface> *surface, void *userdata);

	void NotifyListeners(ImageCacheEntry *entry, int32_t result);
	void Request(const char *url, ImageManagerListener *listener, const ImageSizeParam *size);
	void CancelPending();
	void ClearAll();

	list<ImageCacheEntry *> m_loadedList;
	list<ImageCacheEntry *> m_loadingList;
	thread::RMutex m_mutex;
};

ImageManager *g_imageManager = NULL;

ImageManager::ImageManager() : m_mutex("SceInitialsetupImageManager", false)
{
}

ImageManager::~ImageManager()
{
	m_mutex.Lock();
	while (m_loadedList.size() != 0) {
		ImageCacheEntry *entry = m_loadedList.front();
		m_loadedList.pop_front();
		if (entry != NULL)
			delete entry;
	}
	while (m_loadingList.size() != 0) {
		ImageCacheEntry *entry = m_loadingList.front();
		m_loadingList.pop_front();
		if (entry != NULL)
			delete entry;
	}
	m_mutex.Unlock();
}

void ImageManager::NotifyListeners(ImageCacheEntry *entry, int32_t result)
{
	m_mutex.Lock();
	while (entry->listeners.size() != 0) {
		ImageManagerListener *listener = entry->listeners.front();
		entry->listeners.pop_front();
		if (listener != NULL) {
			listener->OnImageReady(entry->url.c_str(), result, &entry->surface);
			delete listener;
		}
	}
	m_mutex.Unlock();
}

void ImageManager::Request(const char *url, ImageManagerListener *listener,
			   const ImageSizeParam *size)
{
	m_mutex.Lock();
	for (list<ImageCacheEntry *>::iterator it = m_loadedList.begin();
	     it != m_loadedList.end(); ++it) {
		if (sce_paf_strcmp(url, (*it)->url.c_str()) == 0) {
			if (listener != NULL) {
				(*it)->listeners.push_back(listener);
				NotifyListeners(*it, 0);
			}
			m_mutex.Unlock();
			return;
		}
	}
	for (list<ImageCacheEntry *>::iterator it = m_loadingList.begin();
	     it != m_loadingList.end(); ++it) {
		if (sce_paf_strcmp(url, (*it)->url.c_str()) == 0) {
			if (listener != NULL)
				(*it)->listeners.push_back(listener);
			m_mutex.Unlock();
			return;
		}
	}
	ImageCacheEntry *entry = new ImageCacheEntry();
	if (entry != NULL) {
		entry->url = url;
		if (listener != NULL)
			entry->listeners.push_back(listener);
		m_loadingList.push_back(entry);
		ImageLoadRequest req;
		initImageLoadRequest(&req);
		req.width = size->width;
		req.height = size->height;
		req.url = url;
		req.listener = this;
		req.userdata = entry;
		submitImageLoadRequest(&req);
	}
	m_mutex.Unlock();
}

void ImageManager::CancelPending()
{
	cancelAllImageLoads();
	while (m_loadingList.size() != 0) {
		ImageCacheEntry *entry = m_loadingList.front();
		m_loadingList.pop_front();
		while (entry->listeners.size() != 0) {
			ImageManagerListener *listener = entry->listeners.front();
			entry->listeners.pop_front();
			if (listener != NULL)
				delete listener;
		}
		if (entry != NULL)
			delete entry;
	}
}

void ImageManager::ClearAll()
{
	m_mutex.Lock();
	while (m_loadedList.size() != 0) {
		ImageCacheEntry *entry = m_loadedList.front();
		m_loadedList.pop_front();
		if (entry != NULL)
			delete entry;
	}
	CancelPending();
	m_mutex.Unlock();
}

void ImageManager::OnImageLoaded(intrusive_ptr<graph::Surface> *surface, void *userdata)
{
	m_mutex.Lock();
	ImageCacheEntry *entry = static_cast<ImageCacheEntry *>(userdata);
	for (list<ImageCacheEntry *>::iterator it = m_loadingList.begin();
	     it != m_loadingList.end(); ++it) {
		if (*it == entry) {
			m_loadingList.erase(it);
			break;
		}
	}
	if (surface->get() != NULL) {
		entry->surface = *surface;
		m_loadedList.push_back(entry);
		NotifyListeners(entry, 0);
	} else {
		NotifyListeners(entry, -1);
		if (entry != NULL)
			delete entry;
	}
	m_mutex.Unlock();
}

} /* namespace */

void initResourceLoader()
{
	g_imageManager = new ImageManager();
	initImageLoader();
}

void termResourceLoader()
{
	termImageLoader();
	if (g_imageManager != NULL) {
		delete g_imageManager;
		g_imageManager = NULL;
	}
}

void requestManagedImage(const char *url, ImageManagerListener *listener,
			 const ImageSizeParam *size)
{
	if (g_imageManager != NULL)
		g_imageManager->Request(url, listener, size);
}

void clearManagedImages()
{
	if (g_imageManager != NULL)
		g_imageManager->ClearAll();
}
