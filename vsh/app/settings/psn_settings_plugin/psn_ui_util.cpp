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

void *psnImageCacheGetHandle(void *cache)
{
	return cache;
}

void psnImageCacheClear(void *)
{
}

namespace {

class PsnGridListItemFactory : public paf::ui::listview::ItemFactory {
public:
	explicit PsnGridListItemFactory(const PsnGridListViewParam &param)
		: m_param(param) {}
	virtual ~PsnGridListItemFactory() {}
	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		(void)param;
		return NULL;
	}

	PsnGridListViewParam m_param;
};

static bool s_gridListActive = false;

} /* anonymous namespace */

void psnSetupImageGridListView(const PsnGridListViewParam *param)
{
	if (param == NULL || param->listView == NULL)
		return;
	paf::ui::ListView *lv = param->listView;
	lv->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
	lv->SetItemFactory(new PsnGridListItemFactory(*param));
	lv->Clear();
	lv->DeleteSegment(0, 1);
	lv->InsertSegment(0, 1);
	lv->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_GRID);
	paf::math::v4 cellSize(param->cellWidth, param->cellHeight, 0.0f, 0.0f);
	lv->SetCellSizeDefault(0, cellSize);
	lv->InsertCell(0, 0, static_cast<SceUInt32>(param->itemCount));
	lv->ScePafWidget_27EB2AEB(0, param->columns);
	s_gridListActive = true;
}

void psnTermImageGridListView(void)
{
	s_gridListActive = false;
}
