/*
 * SceSettings psn_settings_plugin — image cache & UI utility helpers
 * (0x81088730..0x8108a164 CEX).
 */
#include "psn_settings_internal.h"

namespace {

struct PsnImageCacheObj {
	paf::string name;
	SceSize memSize;
	SceSize poolSize;
	SceSize maxItems;
	SceSize totalSize;
};

} /* anonymous namespace */

void *psnImageCacheCreate(const PsnImageCacheParam *param)
{
	if (param == NULL)
		return NULL;
	PsnImageCacheObj *obj = new PsnImageCacheObj();
	if (param->name != NULL)
		obj->name = param->name;
	obj->memSize = param->memSize;
	obj->poolSize = param->poolSize;
	obj->maxItems = param->maxItems;
	obj->totalSize = param->totalSize;
	return obj;
}

void psnImageCacheDestroy(void *cache)
{
	PsnImageCacheObj *obj = static_cast<PsnImageCacheObj *>(cache);
	delete obj;
}
