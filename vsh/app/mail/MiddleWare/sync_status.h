/* What a synchronization brought that the user has not seen. */
#ifndef MAIL_MIDDLEWARE_SYNC_STATUS_H
#define MAIL_MIDDLEWARE_SYNC_STATUS_H

#include <scetypes.h>
#include <std/string>
#include "mw_types.h"

namespace msgmw {

/* the new messages of the groups; what the notification shows when there is one */
struct NewMessages {
	NewMessages() : count(0), isSingle(false), date(0) {}

	int count;			/* +0x00 */
	bool isSingle;			/* +0x04 */
	SceUInt64 date;			/* +0x08 */
	paf::string uid;		/* +0x10 */
	paf::string text;		/* +0x1C */
	paf::string sender;		/* +0x28 */
	paf::string titleId;		/* +0x34 */
	paf::string npCommId;		/* +0x40 */
};

struct SyncStatus {
	SyncStatus() : m_groupCount(0), m_offerCount(0), m_smapsCount(0), m_localCount(0) {}

	int m_groupCount;		/* +0x00 */
	NewMessages m_messages;		/* +0x08 */
	int m_offerCount;		/* +0x58 */
	int m_smapsCount;		/* +0x5C */
	int m_localCount;		/* +0x60: messages that were in files */
};

/* the status as an event has it */
class SyncStatusData : public RefObj, public HeapObj {
public:
	explicit SyncStatusData(const SyncStatus &status) : m_status(status) {}
	virtual ~SyncStatusData() {}

	SyncStatus m_status;		/* +0x10 */
};

}

#endif
