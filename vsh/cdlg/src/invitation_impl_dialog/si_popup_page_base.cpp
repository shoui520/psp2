/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * PopupPageBase (0x8101fc84..0x81020030).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

PopupPageBase::PopupPageBase()
	: m_popupAnchor(NULL),
	  m_selectedValue(0)
{
}

PopupPageBase::~PopupPageBase()
{
}

void PopupPageBase::StaticPopupSelect(int index, const ShellPopupListItem *item, void *ctx)
{
	(void)index;
	PopupPageBase *page = static_cast<PopupPageBase *>(ctx);
	if (page != NULL && item != NULL)
		page->m_selectedValue = item->value;
}

void PopupPageBase::StaticPopupClose(int result, void *ctx)
{
	PopupPageBase *page = static_cast<PopupPageBase *>(ctx);
	if (page != NULL)
		page->OnPopupResult(page->m_popupAnchor, result, page->m_selectedValue);
}

void PopupPageBase::OpenPopupList(paf::ui::Widget *anchor,
				  const paf::vector<ShellPopupListItem> &items,
				  SceInt32 popupMode, const wchar_t *title,
				  SceInt32 focusIndex, SceInt32 anchorOffsetY,
				  float anchorOffsetX)
{
	m_popupAnchor = anchor;
	m_selectedValue = 0;

	ShellPopupListParam param(0, GetApp()->GetPlugin());
	if (popupMode == 0) {
		param.type = 0;
		param.minSize[0] = 760.0f;
		param.minSize[1] = 440.0f;
		param.maxSize[0] = 760.0f;
		param.maxSize[1] = 440.0f;
		param.padding[0] = 0.0f;
		param.padding[1] = 0.0f;
		if (title != NULL)
			param.title = title;
	} else if (popupMode == 1) {
		param.type = 1;
		param.minSize[0] = 300.0f;
		param.maxSize[0] = 800.0f;
		param.padding[0] = 70.0f;
		param.padding[1] = 70.0f;
	} else {
		param.type = 3;
		param.checkMarkSide = 0;
		param.padding[0] = 20.0f;
		param.padding[1] = 20.0f;
		param.anchor = anchor;
		param.anchorOffset[0] = anchorOffsetX;
		param.anchorOffset[1] = static_cast<float>(anchorOffsetY);
		param.minSize[0] = 200.0f;
		param.maxSize[0] = 760.0f;
	}

	param.focus = focusIndex;
	param.items = items;
	param.SetSelectCallback(StaticPopupSelect, this);
	param.SetCloseCallback(StaticPopupClose, this);
	shellPopupListOpen(&param, 0, 0);
}

} /* namespace si_dlg */
