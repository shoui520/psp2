/*
 * ImageSurfacePool: SceGrpMsgImageSurfacePool wrapper around paf::cache::CacheManager
 * (0x8103CC98..0x8103D09C).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_IMAGE_SURFACE_POOL_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_IMAGE_SURFACE_POOL_H

#include <stdint.h>
#include <std/string>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <cache/cache_manager.h>
#include <graphics/surface/surface_pool.h>
#include <widget/core/widget.h>

namespace mail {

class ImageSurfacePool : public paf::common::RefObj {
public:
	typedef paf::common::SharedPtr<paf::File> (*OpenFileCB)(
		const char *path, void *userdata, int32_t *outErr);

	ImageSurfacePool();
	virtual ~ImageSurfacePool();

	int32_t Initialize();
	void Finalize();
	int32_t RequestImage(paf::ui::Widget *widget, int32_t kind,
			     const paf::string &key, OpenFileCB openCb);
	int32_t ClearCache(int32_t kind, const paf::string &key);
	paf::string ExtractKey(const char *cacheKey);
	int32_t MakeSpace();

	uint32_t m_objectId;				/* +0x08 */
	paf::cache::CacheManager *m_cacheMgr;		/* +0x0C */
	void *m_poolMem;				/* +0x10 */
	paf::graph::SurfacePool *m_surfacePool;		/* +0x14 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_IMAGE_SURFACE_POOL_H */
