/*
 * MessageView: a message and what is attached to it (view 8, 0x8101A4B0..0x810239DA).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGE_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGE_VIEW_H

#include <std/memory>
#include <std/string>
#include <graphics/surface/surface.h>
#include <versatileparam/idparam.h>
#include <widget/w_button.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "data/include/message_info.h"
#include "manager/include/network_mgr.h"
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

namespace mail {

class MessageView : public MailView, public PopupMenuListener {
public:
	enum {
		VIEW_ID = 8
	};

	MessageView();
	virtual ~MessageView();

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

	virtual void OnMenuItemBind(paf::ui::Widget *, paf::ui::Widget *, int32_t,
				    const PopupListItemData *) {}
	virtual void OnMenuItemSelect(paf::ui::Widget *anchor, int32_t index,
				      const PopupListItemData *data);
	virtual void OnMenuClose(paf::ui::Widget *, int32_t, int32_t) {}

	void RequestSessionDetail(const paf::string &sessionId);

private:
	void RequestGameDataDetail();
	void ChangeMessage(paf::intrusive_ptr<MessageInfo> msg);
	void UpdateGameIcon();
	void UpdateGameDataDetail();
	void UpdateGameInfo(const paf::IDParam &iconId, bool isOpening);
	void RefreshGameInfo();
	void UpdateSessionDetail();
	void SetExpired();
	bool CheckMessageExists();
	void SetAttachmentSurface(
		paf::intrusive_ptr<ValueBox<paf::intrusive_ptr<paf::graph::Surface> > > box);
	void UpdatePlayerAvatar(paf::intrusive_ptr<Address> member);
	void UpdateSender(paf::intrusive_ptr<Address> member);
	void SetVoiceTime(int32_t seconds);
	void SetInitialFocus(paf::ui::Widget *page, paf::intrusive_ptr<MessageInfo> msg,
			     bool isUpdating);
	bool HasDetail();
	bool IsOwnMessage();
	void LayoutPlayers();
	void OpenAttachmentPanel(const paf::IDParam &iconId, const paf::IDParam &panelId);
	void OpenAttachmentPanels();
	void LayoutSubject();
	int32_t UpdatePage();
	int32_t OpenHeader(paf::intrusive_ptr<MessageInfo> msg);

	static void OnVoiceTimeTimer(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev,
				     void *data);
	static void OnScroll(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev, void *data);
	static void OnGameIconLoaded(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev,
				     void *data);

	paf::ui::Widget *m_header;				/* +0x20 */
	paf::ui::Button *m_avatar;				/* +0x24 */
	paf::ui::Text *m_bodyText;				/* +0x28 */
	paf::ui::ScrollView *m_scrollView;			/* +0x2C */
	paf::intrusive_ptr<MessageInfo> m_message;		/* +0x30 */
	/* the picture of the attached data, being loaded */
	paf::intrusive_ptr<NetworkRequest> m_imageRequest;	/* +0x34 */
	float m_scrollPos;					/* +0x38 */
	paf::IDParam m_progressDialogId;			/* +0x3C */
	int32_t m_voiceDuration;				/* +0x4C: in milliseconds */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGE_VIEW_H */
