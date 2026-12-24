/*
 * ImageSurfacePool implementation (0x8103CC98..0x8103D09C).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <graphics/graphmem/graphmem.h>
#include "manager/include/image_surface_pool.h"
#include "common/include/mail_types.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

namespace mail {

ImageSurfacePool::ImageSurfacePool()
	: RefObj()
	, m_objectId(0)
	, m_cacheMgr(NULL)
	, m_poolMem(NULL)
	, m_surfacePool(NULL)
{
}

ImageSurfacePool::~ImageSurfacePool()
{
}

int32_t ImageSurfacePool::Initialize()
{
	m_poolMem = paf::GraphMem::AllocOSMemory(
		paf::GraphMem::DeviceType_SystemMemory, 0x80000,
		"SceGrpMsgImageSurfacePoolMem", NULL);
	if (m_poolMem == NULL)
		return MAIL_ERROR_GENERIC;

	m_surfacePool = new paf::graph::SurfacePool(
		m_poolMem, 0x80000, "SceGrpMsgImageSurfacePool",
		NULL, paf::graph::SurfacePool::MemoryType_Normal);
	if (m_surfacePool == NULL)
		return MAIL_ERROR_GENERIC;

	paf::cache::CacheManager::Params params;
	params.name = "messages_image_cache_manager";
	params.surface_pool = m_surfacePool;
	params.cache_longlife_heap = false;

	m_cacheMgr = new paf::cache::CacheManager(&params);
	if (m_cacheMgr == NULL)
		return MAIL_ERROR_GENERIC;

	return 0;
}

void ImageSurfacePool::Finalize()
{
	if (m_cacheMgr != NULL)
		m_cacheMgr->Destroy();
	if (m_surfacePool != NULL) {
		delete m_surfacePool;
		m_surfacePool = NULL;
	}
	if (m_poolMem != NULL) {
		paf::GraphMem::FreeOSMemory(paf::GraphMem::DeviceType_SystemMemory, m_poolMem);
		m_poolMem = NULL;
	}
}

int32_t ImageSurfacePool::RequestImage(Widget *widget, int32_t kind,
				       const string &key, OpenFileCB openCb)
{
	paf::cache::CacheImage::Option opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.auto_delete = true;
	opt.retry = true;
	opt.retry_count = 1;
	opt.reserved = true;
	opt.open_func = (paf::cache::CacheBase::OpenFunc)openCb;
	opt.direct_load = true;
	opt.image_order = (ImageOrder)-1;

	paf::math::v4 *sz = widget->GetSize(0);
	opt.scale.w = (int32_t)sz->extract_x();
	opt.scale.h = (int32_t)sz->extract_y();

	char buf[2048];
	if (openCb != NULL)
		sce_paf_snprintf(buf, sizeof(buf), "%d_%s", kind, key.c_str());
	else
		sce_paf_snprintf(buf, sizeof(buf), "%s", key.c_str());

	intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
	string cachePath(buf);
	int32_t ret = m_cacheMgr->CreateCache(cachePath, cacheImg, &opt, NULL, NULL);
	if (ret >= 0 && cacheImg.get() != NULL) {
		intrusive_ptr<graph::Surface> surf = cacheImg->GetImage();
		if (surf.get() != NULL)
			widget->SetTexture(surf, 0, 0);
	}
	return ret;
}

int32_t ImageSurfacePool::ClearCache(int32_t kind, const string &key)
{
	char buf[2048];
	sce_paf_snprintf(buf, sizeof(buf), "%d_%s", kind, key.c_str());
	string cachePath(buf);
	return m_cacheMgr->ClearCache(cachePath);
}

string ImageSurfacePool::ExtractKey(const char *cacheKey)
{
	char buf[2048];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (sce_paf_strlen(cacheKey) >= 3)
		sce_paf_strncpy(buf, cacheKey + 2, sizeof(buf) - 1);
	return string(buf);
}

int32_t ImageSurfacePool::MakeSpace()
{
	m_cacheMgr->MakeSpaceSurfacePool();
	return 0;
}

} /* namespace mail */
