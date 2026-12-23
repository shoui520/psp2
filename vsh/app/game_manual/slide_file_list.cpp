#include <float.h>
#include <math/math.h>
#include <widget/w_scroll_view_base.h>
#include "slide_file_list.h"

using namespace paf;

static const char s_slideFileListTypeName[] = "slide_file_list";

bool SlideFileList::IsInherit(const char *type) const
{
	if (type == s_slideFileListTypeName)
		return true;
	return FileList::IsInherit(type);
}

char *SlideFileList::GetTypeName() const
{
	return const_cast<char *>(s_slideFileListTypeName);
}

const char *SlideFileList::TypeName()
{
	return s_slideFileListTypeName;
}

ui::listview::ListPos SlideFileList::GetCurrentPos()
{
	ui::listview::ListPos pos;
	math::v2 focus = GetViewFocusTarget();
	ui::ListItem *nearest = NULL;
	float distance = -1.0f;
	int32_t num = GetGeneratedNum();

	for (int32_t i = 0; i < num; i++) {
		ui::listview::ListPos itemPos = GetGeneratedPos(i);
		ui::ListItem *item = GetListItem(itemPos.m_segment, itemPos.m_cell);

		if (item == NULL)
			continue;

		math::v2 center(item->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f))
					.getImpl().getXY());
		if (((focus.getImpl().getX() == center.getImpl().getX()) &
		     (focus.getImpl().getY() == center.getImpl().getY())).getAsBool()) {
			pos.m_segment = item->GetSegmentIndex();
			pos.m_cell = item->GetCellIndex();
			return pos;
		}

		float dx = center.extract_x() - focus.extract_x();
		float dy = center.extract_y() - focus.extract_y();
		float d = dx * dx + dy * dy;
		if (d < distance || distance == -1.0f) {
			nearest = item;
			distance = d;
		}
	}

	if (distance == -1.0f) {
		pos.m_segment = -1;
		pos.m_cell = -1;
		return pos;
	}
	pos.m_segment = nearest->GetSegmentIndex();
	pos.m_cell = nearest->GetCellIndex();
	return pos;
}

ui::ListItem *SlideFileList::GetCurrentItem()
{
	ui::listview::ListPos pos = GetCurrentPos();

	return GetListItem(pos.m_segment, pos.m_cell);
}

bool SlideFileList::IsItemShown(ui::ListItem *item)
{
	math::rect viewRect(GetFocusedViewPos(), math::v2(GetSize(0)->getImpl().getXY()));
	math::rect itemRect(0.0f, 0.0f, 0.0f, 0.0f);

	for (ui::listview::CellMap::iterator it = m_cell_map->begin(); it != m_cell_map->end(); ++it) {
		ui::listview::Cell *cell = *it;

		if (cell != NULL && item == cell->m_item) {
			itemRect = math::rect(cell->GetPos(false),
					      math::v2(
						      GetCellSizeDefault(cell->GetSegmentIndex())
							      .getImpl().getXY()));
			break;
		}
	}
	return viewRect.hit(itemRect) ? true : false;
}

SlideFileList::~SlideFileList()
{
}

static ui::Widget *NewSlideFileList(ui::Widget *parent)
{
	return new SlideFileList(parent, NULL);
}

static ui::WidgetParam *NewSlideFileListParam()
{
	return new ui::ListViewParam();
}

static VersatileParam *NewSlideFileListLayoutParam()
{
	return new ui::WidgetLayoutParam();
}

static VersatileParam *NewSlideFileListFocusParam()
{
	return new ui::WidgetFocusParam();
}

static VersatileParam *NewSlideFileListStyleParam()
{
	return new ui::ListViewStyleParam();
}

static VersatileParam *NewSlideFileListHandlerParam()
{
	return new ui::WidgetHandlerParam();
}

static VersatileParam *NewSlideFileListSoundParam()
{
	return new ui::ScrollViewBaseSoundParam();
}

ui::FactoryFuncTable g_factorySlideFileList = {
	SlideFileList::TypeName(),
	NewSlideFileList,
	NewSlideFileListParam,
	NewSlideFileListLayoutParam,
	NewSlideFileListFocusParam,
	NewSlideFileListStyleParam,
	NewSlideFileListHandlerParam,
	NewSlideFileListSoundParam,
};
