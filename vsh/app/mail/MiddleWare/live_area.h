/* What the middleware shows of the messages on the home screen. */
#ifndef MAIL_MIDDLEWARE_LIVE_AREA_H
#define MAIL_MIDDLEWARE_LIVE_AREA_H

#include <scetypes.h>
#include <std/string>
#include "mw_types.h"

namespace msgmw {

class UserSession;

class LiveArea : public HeapObj {
public:
	explicit LiveArea(UserSession *session);
	virtual ~LiveArea();

	int Init();
	void Term();
	int NotifySendFailed(const char *sentMessageId);
	int NotifySent(const char *sentMessageId);

	/* the notification of several new messages */
	int NotifyMessages();
	/* that of one: the message's ID, its text and who sent it */
	int NotifyMessage(const paf::string &messageUid, const paf::string &text,
			  const char *sender, bool isPartyInvitation);
	/* the frame that the message application's LiveArea has with unread messages */
	int Update(int unreadCount);

private:
	int SendEvent(const char *titleId, const char *text, const char *uri, const char *eventKey,
		      bool popup);
	int LoadTemplate(int hasUnread, paf::string *frame);

	UserSession *m_session;		/* +0x04 */
	int m_hasUnread;		/* +0x08: -1 before the first update */
};

}

#endif
