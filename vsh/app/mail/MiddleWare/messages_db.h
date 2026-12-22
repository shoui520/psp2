/* The database of a user's messages. */
#ifndef MAIL_MIDDLEWARE_MESSAGES_DB_H
#define MAIL_MIDDLEWARE_MESSAGES_DB_H

#include <scetypes.h>
#include <std/string>
#include "mw_sqlite.h"
#include "mw_sync.h"
#include "mw_types.h"
#include "mw_util.h"

namespace msgmw {

class UserSession;

class MessagesDb : public HeapObj {
public:
	explicit MessagesDb(UserSession *session);
	virtual ~MessagesDb();

	int Open();
	int Init();
	void Close();
	int Term();
	void Flush();

	/* a new attachment's file, for the caller to write */
	int CreateAttachment(SceUInt64 groupId, SceUInt64 uid, const char *name, const char *type,
			     SceUInt32 size, IntrusivePtr<Stream> *stream);
	/* after the file was written */
	int FinishAttachment(SceUInt64 groupId, SceUInt64 uid, const char *name, SceUInt64 size);
	int GetInvitationId(SceUInt64 rowId, paf::string *invitationId);

	UserSession *m_session;			/* +0x04 */
	IntrusivePtr<SqliteDb> m_db;		/* +0x08 */
	Mutex m_mutex;				/* +0x10 */
	bool m_opened;				/* +0x38: false after an error, too */
};

}

#endif
