/*
 * MemberListView: the list of a group's members or of the players in a game session
 * (view 6, 0x810095A8..0x8100ACA4).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_MEMBER_LIST_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_MEMBER_LIST_VIEW_H

#include <std/memory>
#include <std/vector>
#include <widget/w_list_view.h>
#include "view/include/view_stack.h"

namespace mail {

class MemberListView : public MailView {
public:
	enum {
		VIEW_ID = 6
	};

	enum Mode {
		MODE_GROUP = 0,
		MODE_SESSION = 1	/* the players in the session an invitation is for */
	};

	MemberListView();
	virtual ~MemberListView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

private:
	class ItemFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ItemFactory(MemberListView *view) : m_view(view) {}
		virtual ~ItemFactory() {}
		virtual paf::ui::ListItem *Create(CreateParam &param)
		{
			return param.m_segment == 1 ? m_view->CreateItem(param) : NULL;
		}

		MemberListView *m_view;
	};
	friend class ItemFactory;

	void UpdateMemberItem(paf::intrusive_ptr<Address> member);
	void UpdateMemberList();
	paf::intrusive_ptr<Address> GetMember(uint32_t index);
	paf::ui::ListItem *CreateItem(paf::ui::listview::ItemFactory::CreateParam &param);

	paf::ui::ListView *m_list;				/* +0x1C */
	paf::intrusive_ptr<paf::common::RefObj> m_returnData;	/* +0x20 */
	paf::vector<paf::intrusive_ptr<Address> > m_members;	/* +0x24 */
	int32_t m_mode;						/* +0x34 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_MEMBER_LIST_VIEW_H */
