/*
 * OnlineIdInputView: the page an online ID is entered on to add its owner to the recipients
 * (view 5, 0x810086A0..0x810095A8).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_ONLINE_ID_INPUT_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_ONLINE_ID_INPUT_VIEW_H

#include <std/string>
#include "view/include/view_stack.h"

namespace mail {

class NetworkRequest;

class OnlineIdInputView : public MailView {
public:
	enum {
		VIEW_ID = 5
	};

	OnlineIdInputView();
	virtual ~OnlineIdInputView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	void ClearOnlineId();

private:
	void OnRecipientChecked(paf::intrusive_ptr<NetworkRequest> request);
	void CheckRecipient(const paf::string &onlineId);
	void SlideDown();
	void SlideUp();

	paf::wstring m_onlineId;	/* +0x1C */
	bool m_keepsOnlineId;		/* +0x28 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_ONLINE_ID_INPUT_VIEW_H */
