/*
 * SceStoreCheckoutPlugin: asynchronous icon/image downloader & surface cache
 * (0x81010750..0x810113F8, vtable 0x810A7CF8).
 */
#include "checkout_job_manager.h"
#include "checkout_page_controller.h"
#include "checkout_manager.h"
#include "checkout_http.h"

#include <std/string.h>

CheckoutImageLoader::CheckoutImageLoader(CheckoutManager *manager)
	: CheckoutJobManagerBase(manager)
{
}

CheckoutImageLoader::~CheckoutImageLoader()
{
	for (paf::vector<CheckoutJobTask *>::iterator it = m_cache.begin();
	     it != m_cache.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
}

paf::intrusive_ptr<paf::graph::Surface> CheckoutImageLoader::RequestImage(
	const char *url, int32_t width, int32_t height, float scale, int32_t *outStatus)
{
	for (paf::vector<CheckoutJobTask *>::iterator it = m_cache.begin();
	     it != m_cache.end(); ++it) {
		CheckoutImageTask *cached = static_cast<CheckoutImageTask *>(*it);
		if (sce_paf_strcmp(url, cached->m_url.c_str()) == 0 &&
		    width <= cached->m_width &&
		    height <= cached->m_height &&
		    scale <= cached->m_scale) {
			m_cache.erase(it);
			m_cache.push_back(cached);
			*outStatus = 3;
			return cached->m_surface;
		}
	}

	for (paf::vector<CheckoutJobTask *>::iterator it = m_pendingTasks.begin();
	     it != m_pendingTasks.end(); ++it) {
		CheckoutImageTask *pending = static_cast<CheckoutImageTask *>(*it);
		if (sce_paf_strcmp(url, pending->m_url.c_str()) == 0 &&
		    width <= pending->m_width &&
		    height <= pending->m_height &&
		    scale <= pending->m_scale) {
			*outStatus = 2;
			return paf::intrusive_ptr<paf::graph::Surface>();
		}
	}

	if (m_jobItem.get() != NULL && !m_jobItem->IsCanceled()) {
		CheckoutImageTask *curr = static_cast<CheckoutImageTask *>(m_currentTask);
		if (sce_paf_strcmp(url, curr->m_url.c_str()) == 0 &&
		    width <= curr->m_width &&
		    height <= curr->m_height &&
		    scale <= curr->m_scale) {
			*outStatus = 1;
			return paf::intrusive_ptr<paf::graph::Surface>();
		}
	}

	CheckoutImageTask *task = new CheckoutImageTask(url, width, height, scale);
	if (task != NULL) {
		*outStatus = (m_currentTask != NULL) ? 2 : 1;
		Enqueue(task);
		return paf::intrusive_ptr<paf::graph::Surface>();
	}

	*outStatus = 0;
	return paf::intrusive_ptr<paf::graph::Surface>();
}

void CheckoutImageLoader::ClearCache(bool forceAll)
{
	paf::vector<CheckoutJobTask *>::iterator it = m_cache.begin();
	while (it != m_cache.end()) {
		CheckoutImageTask *item = static_cast<CheckoutImageTask *>(*it);
		if (forceAll || item->m_surface.get() == NULL || item->m_surface->GetRefCount() <= 1) {
			it = m_cache.erase(it);
			if (item != NULL)
				delete item;
		} else {
			++it;
		}
	}
}

void CheckoutImageLoader::OnRun()
{
	CheckoutImageTask *task = static_cast<CheckoutImageTask *>(m_currentTask);
	void *dataBuf;
	uint32_t dataSize;
	if (m_httpClient->Get(task->m_url.c_str(), &dataBuf, &dataSize, 0, true) < 0)
		return;

	if (m_jobItem.get() == NULL || !m_jobItem->IsCanceled()) {
		m_image = paf::image::Image::Open(dataBuf, dataSize, m_manager->m_imageAllocator,
			paf::image::ImageFormat_None);
		if (m_image.get() != NULL) {
			paf::image::ImageExtent ext = m_image->GetExtent();
			if (ext.w > 0 && ext.h > 0) {
				if (task->m_scale > 0.0f) {
					ext.w = (int32_t)((float)ext.w * task->m_scale);
					ext.h = (int32_t)((float)ext.h * task->m_scale);
				} else if (task->m_width > 0) {
					if (task->m_height > 0) {
						ext.w = task->m_width;
						ext.h = task->m_height;
					} else {
						ext.h = ext.h * task->m_width / ext.w;
						ext.w = task->m_width;
					}
				} else {
					ext.w = ext.w * task->m_height / ext.h;
					ext.h = task->m_height;
				}

				paf::common::SharedPtr<paf::image::Image> srcImg;
				paf::common::SharedPtr<paf::image::Image> convImg;
				switch (m_image->GetMode()) {
				case ImageMode_index4:
				case ImageMode_index8:
					srcImg = m_image;
					m_image.reset();
					convImg = srcImg->ConvertMode(ImageMode_RGBA8888,
						paf::image::ImageConvertModeType_Default);
					if (convImg.get() != NULL)
						m_image = convImg->Resize(ext, paf::image::ImageResizeType_Lanczos3Filter);
					break;
				case ImageMode_index16:
				case ImageMode_index32:
					m_image->SetDecExtent(ext, paf::image::ImageResizeType_NearestNeighbor);
					break;
				default:
					m_image->SetDecExtent(ext, paf::image::ImageResizeType_Lanczos3Filter);
					break;
				}

				if (m_image.get() != NULL) {
					m_image->SetDecodeCancelFunc(DecodeCancelCallback, this);
					switch (m_image->GetMode()) {
					case ImageMode_index4:
					case ImageMode_index8:
					case ImageMode_index16:
					case ImageMode_index32:
						m_clutBuf = m_image->ToCLUTBuffer(true);
						if (m_clutBuf.buff != NULL)
							m_imageBuf = m_image->ToBuffer(true);
						break;
					default:
						m_imageBuf = m_image->ToBuffer(true);
						break;
					}
				}
			}
		}
	}

	CheckoutFree(dataBuf);
}

void CheckoutImageLoader::OnFinish()
{
	if (m_jobItem.get() == NULL || m_jobItem->IsCanceled()) {
		if (m_currentTask != NULL)
			delete m_currentTask;
	} else {
		if (m_image.get() != NULL && m_imageBuf.buff != NULL) {
			paf::image::ImageExtent ext = m_image->GetExtent();
			if (ext.w > 0 && ext.h > 0) {
				paf::vector<CheckoutJobTask *>::iterator it = m_cache.begin();
				for (;;) {
					paf::intrusive_ptr<paf::graph::Surface> surf(new paf::graph::Surface(
						m_manager->m_surfacePool, ext.w, ext.h,
						m_image->GetMode(), ImageOrder_Linear,
						m_image->GetArraySize().y, 1, false));
					if (surf.get() == NULL)
						break;

					if (surf->GetMemory() != NULL) {
						if (m_clutBuf.buff == NULL) {
							surf->Copy(0, m_imageBuf.buff, m_image->GetOrder(),
								surf->PixelsToBytes(ext.w), -1);
							static_cast<CheckoutImageTask *>(m_currentTask)->m_surface = surf;
							break;
						}

						paf::intrusive_ptr<paf::graph::SurfaceCLUT> clut;
						switch (m_image->GetCLUTMode()) {
						case ImageMode_XBGR0565:
						case ImageMode_ABGR1555:
						case ImageMode_ABGR4444:
							clut = paf::intrusive_ptr<paf::graph::SurfaceCLUT>(
								new paf::graph::SurfaceCLUT(NULL, m_image->GetCLUTMode(),
									(int32_t)(m_clutBuf.size >> 1)));
							break;
						case ImageMode_ABGR8888:
							clut = paf::intrusive_ptr<paf::graph::SurfaceCLUT>(
								new paf::graph::SurfaceCLUT(NULL, m_image->GetCLUTMode(),
									(int32_t)(m_clutBuf.size >> 2)));
							break;
						default:
							break;
						}

						if (clut.get() == NULL)
							break;

						if (clut->GetCLUT() != NULL) {
							ScePafGraphics_F4986A3A(clut.get(), m_clutBuf.buff);
							surf->AttachCLUT(clut);
							surf->Copy(0, m_imageBuf.buff, m_image->GetOrder(),
								surf->PixelsToBytes(ext.w), -1);
							static_cast<CheckoutImageTask *>(m_currentTask)->m_surface = surf;
							break;
						}
					}

					if (it == m_cache.end())
						break;

					CheckoutImageTask *evict = static_cast<CheckoutImageTask *>(*it);
					if (evict->m_surface.get() != NULL && evict->m_surface->GetRefCount() <= 1) {
						it = m_cache.erase(it);
						if (evict != NULL)
							delete evict;
					} else {
						++it;
					}
				}
			}
		}
		m_cache.push_back(m_currentTask);
	}

	if (m_image.get() != NULL) {
		m_image.reset();
		m_imageBuf.buff = NULL;
		m_imageBuf.size = 0;
		m_clutBuf.buff = NULL;
		m_clutBuf.size = 0;
	}

	if (m_jobItem.get() != NULL && !m_jobItem->IsCanceled())
		m_manager->m_pageController->EnqueueUpdate();

	CheckoutJobManagerBase::OnFinish();
}

bool CheckoutImageLoader::DecodeCancelCallback(void *userData)
{
	if (userData != NULL)
		return static_cast<CheckoutImageLoader *>(userData)->m_jobItem->IsCanceled();
	return false;
}
