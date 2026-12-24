/*
 * GroupListView: the list of the account's groups, with an item to begin a new message on top
 * (view 3, 0x810012B0..0x81005B10).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_GROUP_LIST_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_GROUP_LIST_VIEW_H

#include <std/memory>
#include <std/vector>
#include <versatileparam/idparam.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

namespace mail {

class GroupListView : public MailView, public PopupMenuListener {
public:
	enum {
		VIEW_ID = 3
	};

	enum Mode {
		MODE_NORMAL = 0,
		MODE_SELECT = 1		/* the groups are checked to be deleted */
	};

	GroupListView();
	virtual ~GroupListView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual paf::ui::Widget *GetHeaderWidget() { return m_header; }
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnOpenDone();
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	virtual void OnMenuItemBind(paf::ui::Widget *anchor, paf::ui::Widget *item, int32_t index,
				    const PopupListItemData *data);
	virtual void OnMenuItemSelect(paf::ui::Widget *, int32_t, const PopupListItemData *) {}
	virtual void OnMenuClose(paf::ui::Widget *anchor, int32_t index, int32_t value);

	/* an item of the list and whether it is checked */
	struct Item {
		enum {
			FLAG_CHECKED = 1
		};

		Item() : group(), flags(0) {}

		paf::intrusive_ptr<GroupInfo> group;
		uint32_t flags;
	};

private:
	class ItemFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ItemFactory(GroupListView *view) : m_view(view) {}
		virtual ~ItemFactory() {}
		virtual paf::ui::ListItem *Create(CreateParam &param);
		virtual void Start(StartParam &) {}
		virtual void Stop(StopParam &) {}
		virtual void Dispose(DisposeParam &param)
		{
			paf::ui::listview::ItemFactory::Dispose(param);
		}

		GroupListView *m_view;
	};
	friend class ItemFactory;

	void UpdateNewMessageItem(paf::ui::Widget *item);
	void UpdateGroupItem(paf::ui::Widget *item, paf::intrusive_ptr<GroupInfo> group);
	void UpdateGroupList();
	void UpdateButtons();
	void LayoutGroupItem(paf::ui::ListItem *item);
	void SetItemsCheckable(bool checkable);
	void SetButtonHeld(paf::ui::Widget *button, bool held);
	void SetItemButtonsHeld(bool held);
	void SetMode(int32_t mode);
	int32_t DeleteCheckedGroups();
	void UpdateMemberAvatars(paf::intrusive_ptr<Address> member);
	void ToggleItem(paf::ui::ListItem *item);
	void RestoreFocus();
	static void LinkOptionButtonFocus(paf::ui::Widget *item, const paf::IDParam &buttonId);

	paf::ui::Widget *m_header;			/* +0x20 */
	paf::ui::Widget *m_selectHeader;		/* +0x24 */
	paf::ui::Widget *m_footer;			/* +0x28 */
	paf::ui::ListView *m_list;			/* +0x2C */
	bool m_isUpdating;				/* +0x30 */
	int32_t m_mode;					/* +0x34 */
	paf::intrusive_ptr<GroupInfo> m_newMessageGroup;	/* +0x38 */
	paf::vector<Item> m_items;			/* +0x3C */
	paf::IDParam m_progressDialogId;		/* +0x4C */
	paf::ui::ButtonBase *m_deleteMenuItem;		/* +0x5C */
};

} /* namespace mail */

PAF_VECTOR_NOINLINE_PUSH_BACK(mail::GroupListView::Item,
			      paf::allocator<mail::GroupListView::Item>)

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_GROUP_LIST_VIEW_H */
