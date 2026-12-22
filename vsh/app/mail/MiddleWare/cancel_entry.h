/* A request that a client canceled before it arrived. */
#ifndef MAIL_MIDDLEWARE_CANCEL_ENTRY_H
#define MAIL_MIDDLEWARE_CANCEL_ENTRY_H

#include <scetypes.h>
#include <std/list>
#include "mw_types.h"

namespace msgmw {

class CancelEntry : public HeapObj {
public:
	CancelEntry(SceUInt64 sessionId, int id) : m_sessionId(sessionId), m_id(id) {}

	SceUInt64 m_sessionId;		/* +0x08 */
	int m_id;			/* +0x10 */
};

typedef paf::list<CancelEntry> CancelList;

/* what COMMAND_CANCEL takes */
struct CancelParam {
	enum {
		FLAG_RESPOND_NOW	= 1,
		FLAG_DETACH		= 0x10000
	};

	int id;				/* +0x00 */
	SceUInt64 flags;		/* +0x08 */
};

/* what the progress methods return */
struct ProgressResult {
	int id;				/* +0x00 */
	SceUInt32 progress;		/* +0x04 */
};

}

#endif
