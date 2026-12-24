/*
 * RecipientView: the page a message's recipients are chosen on, or a group's new members
 * (view 4, 0x81005B10..0x810086A0).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_RECIPIENT_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_RECIPIENT_VIEW_H

#include <std/memory>
#include <std/string>
#include <std/vector>
#include <widget/w_list_view.h>
#include "manager/include/mailto_parser.h"
#include "manager/include/network_mgr.h"
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

namespace mail {

class RecipientView : public MailView, public PopupMenuListener {
public:
	enum {
		VIEW_ID = 4,
		/* a group's members but for the account's own user */
		MAX_MEMBERS = 99
	};

	typedef ValueBox<MailtoParser> LaunchParam;

	RecipientView();
	virtual ~RecipientView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnOpenDone();
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	virtual void OnMenuItemBind(paf::ui::Widget *, paf::ui::Widget *, int32_t,
				    const PopupListItemData *) {}
	virtual void OnMenuItemSelect(paf::ui::Widget *, int32_t, const PopupListItemData *) {}
	virtual void OnMenuClose(paf::ui::Widget *anchor, int32_t index, int32_t value);

private:
	class ItemFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ItemFactory(RecipientView *view) : m_view(view) {}
		virtual ~ItemFactory() {}
		virtual paf::ui::ListItem *Create(CreateParam &param);

		RecipientView *m_view;
	};
	friend class ItemFactory;

	void UpdateMemberItem(paf::intrusive_ptr<Address> member);
	void UpdateOkButton();
	void OpenAddMenu();
	void AddMember(const paf::string &onlineId, paf::intrusive_ptr<Address> address);
	void ClosePickers();
	void ProcessLaunchParam(paf::intrusive_ptr<LaunchParam> param);
	paf::vector<paf::intrusive_ptr<Address> > GetOtherMembers(
		const paf::vector<paf::intrusive_ptr<Address> > &members);
	bool CanAddMember();
	void AddRecipient(const paf::string &onlineId, paf::intrusive_ptr<Address> address);
	void CheckRecipient(const paf::string &onlineId);
	void OnRecipientChecked(paf::intrusive_ptr<NetworkRequest> request);
	void AddMembersToGroup();
	void CreateGroup();
	void RemoveMember(int32_t index);

	paf::ui::ListView *m_list;					/* +0x20 */
	paf::vector<paf::intrusive_ptr<Address> > m_members;		/* +0x24 */
	paf::vector<paf::intrusive_ptr<Address> > m_groupMembers;	/* +0x34 */

public:
	/* the online ID its input view has checked */
	paf::string m_newOnlineId;					/* +0x44 */

private:
	bool m_isNewGroup;						/* +0x50 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_RECIPIENT_VIEW_H */
