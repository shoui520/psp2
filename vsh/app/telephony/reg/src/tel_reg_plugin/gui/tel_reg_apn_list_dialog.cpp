/*
 * tel_reg_apn_list_dialog.cpp: TelRegApnListDialog (3.650.011-CEX: 0x81027408..0x81027733).
 */
#include <stddef.h>
#include <plugin.h>
#include <popup_list_view.h>
#include "tel_reg_apn_list_dialog.h"

/* the item list grows through an out-of-line push_back (0x8104C5D4) and goes through an
   out-of-line destructor (0x8104C458) */
PAF_VECTOR_NOINLINE_PUSH_BACK(PopupListItemData, paf::allocator<PopupListItemData>)
PAF_VECTOR_NOINLINE_DTOR_TYPE(PopupListItemData)

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* how far the popup reaches up and down the screen, and its size */
const float kTopLimit = 240.0f;
const float kBottomLimit = -240.0f;
const float kPopupWidth = 760.0f;
const float kPopupHeight = 440.0f;

/* the popup closed: the APN picked, none when it was canceled, handed to the listener */
class TelRegApnListCloseCallback : public PopupListCloseCallback {
public:
	TelRegApnListCloseCallback(TelObjectList<TelOperatorApnInfo> &apnList,
		TelRegApnListDialogListener *listener)
		: m_apnList(apnList), m_listener(listener)
	{
	}
	virtual ~TelRegApnListCloseCallback() {}

	virtual void Invoke(int32_t selectedIndex)
	{
		TelObjectList<TelOperatorApnInfo> picked;

		if (selectedIndex >= 0)
			picked.push_back(m_apnList.at(selectedIndex));
		if (m_listener != NULL)
			m_listener->OnApnListPushed(picked);
	}

private:
	TelObjectList<TelOperatorApnInfo> m_apnList;
	TelRegApnListDialogListener *m_listener;
};

/* a list's entries, read through the list's vector base */
inline paf::vector<TelOperatorApnInfo> *Entries(TelObjectList<TelOperatorApnInfo> *list)
{
	return list;
}

} /* namespace */

/* 0x81027408 */
int32_t TelRegApnListDialog::Open(paf::Plugin *plugin, const paf::wstring &title,
				  TelObjectList<TelOperatorApnInfo> *apnList,
				  TelObjectList<TelOperatorApnInfo> *currentApn,
				  TelRegApnListDialogListener *listener)
{
	int32_t selected = -1;

	if (Entries(currentApn)->size() != 0) {
		paf::vector<TelOperatorApnInfo>::iterator it;

		for (it = Entries(apnList)->begin(); it != Entries(apnList)->end(); ++it) {
			++selected;
			if (*it == (*Entries(currentApn))[0])
				break;
		}
		if (it == Entries(apnList)->end())
			selected = -1;
	}

	paf::vector<PopupListItemData> labels;

	for (paf::vector<TelOperatorApnInfo>::iterator it = Entries(apnList)->begin();
	     it != Entries(apnList)->end(); ++it) {
		PopupListItemData item;

		item.label = TelApnInfoListUtil::GetContractName(*it, plugin);
		item.hasSubMenu = false;
		item.disabled = false;
		labels.push_back(item);
	}

	PopupListViewConfig config;

	config.topLimit = kTopLimit;
	config.bottomLimit = kBottomLimit;
	config.plugin = plugin;
	config.titleText = title;
	config.itemCount = Entries(apnList)->size();
	config.initialSelectIndex = selected;
	config.items = labels;
	config.minSize = paf::math::v4(kPopupWidth, kPopupHeight, 0.0f, 0.0f);
	config.maxSize = paf::math::v4(kPopupWidth, kPopupHeight, 0.0f, 0.0f);
	config.closeCb = new (telGetAllocator()) TelRegApnListCloseCallback(*apnList, listener);
	return PopupListViewOpen(config, 0, 0);
}

/* 0x81027728 */
void TelRegApnListDialog::Close(int32_t handle)
{
	PopupListViewPopTo(0);
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
