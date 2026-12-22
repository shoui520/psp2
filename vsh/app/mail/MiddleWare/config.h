/* A user's settings of the message middleware, kept in mwconfig.bin. */
#ifndef MAIL_MIDDLEWARE_CONFIG_H
#define MAIL_MIDDLEWARE_CONFIG_H

#include <scetypes.h>
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

class UserSession;

class Config : public HeapObj {
public:
	enum {
		FLAG_WELCOMED	= 1	/* the first message is there */
	};

	explicit Config(UserSession *session);
	virtual ~Config();

	int Load();
	int Save();
	void GetCheckDates(SceUInt64 *groupDate, SceUInt64 *offerDate, SceUInt64 *smapsDate);

	UserSession *m_session;		/* +0x04 */
	Mutex m_mutex;			/* +0x08 */
	int m_flags;			/* +0x30 */
	/* when the servers last gave each kind of message */
	SceUInt64 m_groupCheckDate;	/* +0x38 */
	SceUInt64 m_offerCheckDate;	/* +0x40 */
	SceUInt64 m_smapsCheckDate;	/* +0x48 */
};

}

#endif
