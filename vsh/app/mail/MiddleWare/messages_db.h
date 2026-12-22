/* The database of a user's messages. */
#ifndef MAIL_MIDDLEWARE_MESSAGES_DB_H
#define MAIL_MIDDLEWARE_MESSAGES_DB_H

#include <scetypes.h>
#include "mw_sqlite.h"
#include "mw_sync.h"
#include "mw_types.h"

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

	UserSession *m_session;			/* +0x04 */
	IntrusivePtr<SqliteDb> m_db;		/* +0x08 */
	Mutex m_mutex;				/* +0x10 */
	bool m_opened;				/* +0x38: false after an error, too */
};

}

#endif
