/* What the functions of the messages database hold while they use it. */
#ifndef MAIL_MIDDLEWARE_MESSAGES_DB_GUARD_H
#define MAIL_MIDDLEWARE_MESSAGES_DB_GUARD_H

#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_common.h>
#include <kernel/processmgr.h>
#include <sqlite3.h>
#include <std/string>
#include "mw_sqlite.h"
#include "mw_types.h"
#include "user_session.h"
#include "user_storage.h"

namespace msgmw {

/* what the messages database leaves for the next start to see */
inline void MarkCorrupt(UserSession *session)
{
	sceIoClose(sceIoOpen(session->m_storage->GetCorruptMarkPath().c_str(),
			     SCE_O_RDWR | SCE_O_CREAT, 0600));
}

/* closes the database for good after an error that a retry does not help against */
class DbErrorGuard : public HeapObj {
public:
	DbErrorGuard(IntrusivePtr<SqliteDb> db, bool *opened, UserSession *session) :
		m_session(session), m_db(db), m_opened(opened)
	{
	}

	virtual ~DbErrorGuard()
	{
		switch (m_db->GetErrorCode()) {
		case SQLITE_OK:
		case SQLITE_ABORT:
		case SQLITE_BUSY:
		case SQLITE_LOCKED:
		case SQLITE_NOMEM:
		case SQLITE_READONLY:
		case SQLITE_INTERRUPT:
		case SQLITE_ROW:
		case SQLITE_DONE:
			break;
		default: {
			paf::string path = m_session->m_storage->GetCorruptMarkPath();

			sceIoClose(sceIoOpen(path.c_str(), SCE_O_RDWR | SCE_O_CREAT, 0600));
			*m_opened = false;
			break;
		}
		}
	}

	UserSession *m_session;			/* +0x04 */
	IntrusivePtr<SqliteDb> m_db;		/* +0x08 */
	bool *m_opened;				/* +0x0C */
};

/* keeps the system awake while a long transaction runs */
class PowerLock {
public:
	PowerLock() { sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT); }
	~PowerLock() { sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT); }
};

}

#endif
