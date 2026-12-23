/* The list of the manual's pages: a file list that scrolls sideways, a page a cell. */
#ifndef GAME_MANUAL_SLIDE_FILE_LIST_H
#define GAME_MANUAL_SLIDE_FILE_LIST_H

#include <widget/factory.h>
#include <widget/w_file_list.h>

class SlideFileList : public paf::ui::FileList {
public:
	static const char *TypeName();

	SlideFileList(paf::ui::Widget *parent, CreateParam *param)
		: FileList(parent, param)
	{
		m_shownPos.m_segment = -1;
		m_shownPos.m_cell = -1;
	}
	virtual ~SlideFileList();

	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;

	/* the cell the view stops nearest to, -1 and -1 for none */
	paf::ui::listview::ListPos GetCurrentPos();
	paf::ui::ListItem *GetCurrentItem();
	/* the item is, at least in part, where the view stops */
	bool IsItemShown(paf::ui::ListItem *item);

	paf::ui::listview::ListPos m_shownPos;
};

extern paf::ui::FactoryFuncTable g_factorySlideFileList;

#endif
