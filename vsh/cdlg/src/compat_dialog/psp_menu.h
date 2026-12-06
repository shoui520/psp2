/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * PSP emulator menu, touch screen mapping, right-stick/color-space popups,
 * QA/SVN info, and parameter file deletion (0x8101EB94..0x81026062).
 */
#ifndef PSP_MENU_H
#define PSP_MENU_H

#include <scetypes.h>
#include <std/string>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_list_view.h>

class CompatMenuRoot;
struct PageHistoryEntry;

class PspTopMenuItemFactory : public paf::ui::listview::ItemFactory {
public:
	PspTopMenuItemFactory() {}
	virtual ~PspTopMenuItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);

private:
	paf::ui::Widget *AttachHintIcon(paf::ui::Widget *textWidget);
};

class PspRightStickPopupItemFactory : public paf::ui::listview::ItemFactory {
public:
	PspRightStickPopupItemFactory() {}
	virtual ~PspRightStickPopupItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
};

static inline paf::ui::listview::ItemFactory *PspMenuCreateTopItemFactory(void)
{
	return new PspTopMenuItemFactory();
}

SceInt32 PspMenuInitQaInfo(CompatMenuRoot *root);
SceInt32 PspMenuGetTopItemCount(void);
void PspMenuShowHidePrevListView(CompatMenuRoot *root, SceInt32 hide);
void PspMenuShowDeleteParamDialog(SceInt32 status);
SceInt32 PspMenuGetTouchAssign(SceInt32 zone);
SceInt32 PspMenuSetTouchAssign(SceInt32 zone, SceUInt32 assignId);
void PspMenuOpenTouchScreenPage(CompatMenuRoot *root, const paf::string &pageId);
void PspMenuOpenColorSpacePopup(paf::ui::Widget *listItem);
void PspMenuOpenRightStickPopup(paf::ui::Widget *listItem);
SceBool PspMenuIsItemVisible(SceUInt32 index);
SceInt32 PspMenuGetItemIdByRow(SceInt32 row);
void PspMenuClosePageById(CompatMenuRoot *root, const paf::string &pageId);

#endif /* PSP_MENU_H */
