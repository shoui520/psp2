/*
 * MessagingSettingView: the page to choose how often new messages are fetched
 * (view 10, 0x81026278..0x810276B0).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGING_SETTING_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGING_SETTING_VIEW_H

#include <std/memory>
#include <std/string>
#include <std/vector>
#include <widget/w_list_view.h>
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

namespace mail {

class MessagingSettingView : public MailView, public PopupMenuListener {
public:
	enum {
		VIEW_ID = 10
	};

	MessagingSettingView();
	virtual ~MessagingSettingView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	virtual void OnMenuItemBind(paf::ui::Widget *anchor, paf::ui::Widget *item, int32_t index,
				    const PopupListItemData *data);
	virtual void OnMenuItemSelect(paf::ui::Widget *anchor, int32_t index,
				      const PopupListItemData *data);
	virtual void OnMenuClose(paf::ui::Widget *, int32_t, int32_t) {}

private:
	class ItemFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ItemFactory(MessagingSettingView *view) : m_view(view) {}
		virtual ~ItemFactory() {}
		virtual paf::ui::ListItem *Create(CreateParam &param);

		MessagingSettingView *m_view;
	};
	friend class ItemFactory;

	paf::ui::ListView *m_list;				/* +0x20 */
	uint32_t m_returnViewId;				/* +0x24 */
	paf::intrusive_ptr<paf::common::RefObj> m_returnData;	/* +0x28 */
	int32_t m_interval;					/* +0x2C */
	paf::vector<paf::wstring> m_intervalNames;		/* +0x30 */
	bool m_isIntervalChosen;				/* +0x40 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGING_SETTING_VIEW_H */
