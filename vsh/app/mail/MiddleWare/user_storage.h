/* Where a user's data of the message middleware is. */
#ifndef MAIL_MIDDLEWARE_USER_STORAGE_H
#define MAIL_MIDDLEWARE_USER_STORAGE_H

#include <kernel/pfsmgr.h>
#include <std/string>
#include "mw_types.h"

namespace msgmw {

class UserSession;

class UserStorage : public HeapObj {
public:
	explicit UserStorage(UserSession *session);
	virtual ~UserStorage();

	int Init();
	int Term();

	paf::string GetDbPath() const;
	/* the file that marks the database as broken */
	paf::string GetCorruptMarkPath() const;
	paf::string GetConfigPath() const;
	paf::string GetConfigTempPath() const;
	paf::string GetResendListPath() const;
	paf::string GetResendDataPath() const;

private:
	UserSession *m_session;			/* +0x04 */
	paf::string m_path;			/* +0x08 */
	ScePfsRndDriveId *m_mountPoint;		/* +0x14 */
};

}

#endif
