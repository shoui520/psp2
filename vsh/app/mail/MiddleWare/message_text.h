/* The texts and images of the middleware's resource, in the system's language. */
#ifndef MAIL_MIDDLEWARE_MESSAGE_TEXT_H
#define MAIL_MIDDLEWARE_MESSAGE_TEXT_H

#include <scetypes.h>
#include <std/string>
#include "mw_buffer.h"
#include "mw_types.h"

namespace msgmw {

class UserSession;

class MessageText : public HeapObj {
public:
	enum Text {
		TEXT_NEW_MESSAGES	= 0,
		TEXT_PARTY_INVITATION	= 1,
		TEXT_NEW_MESSAGE	= 2,
		TEXT_WELCOME_SUBJECT	= 3,
		TEXT_WELCOME_BODY	= 4,
		TEXT_WELCOME_SENDER	= 5
	};

	explicit MessageText(UserSession *session);
	virtual ~MessageText();

	int Init();
	void Term();

	/* the text, with arg in place of its %1 */
	int GetText(int text, paf::string *out, const char *arg);
	int GetImage(SceUInt32 id, IntrusivePtr<Buffer> *image);

	int GetLanguage() const { return m_language; }

private:
	UserSession *m_session;			/* +0x04 */
	int m_language;				/* +0x08 */
	paf::wstring m_newMessages;		/* +0x0C */
	paf::wstring m_partyInvitation;		/* +0x18 */
	paf::wstring m_newMessage;		/* +0x24 */
	paf::wstring m_welcomeSubject;		/* +0x30 */
	paf::wstring m_welcomeBody;		/* +0x3C */
	paf::wstring m_welcomeSender;		/* +0x48 */
};

}

#endif
