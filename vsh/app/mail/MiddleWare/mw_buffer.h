/* A block of memory with a reference count. */
#ifndef MAIL_MIDDLEWARE_MW_BUFFER_H
#define MAIL_MIDDLEWARE_MW_BUFFER_H

#include <stddef.h>
#include <scetypes.h>
#include "mw_types.h"

namespace msgmw {

class Buffer : public RefObj, public HeapObj {
public:
	static const SceUInt64 FLAG_NO_ALLOC = 1;	/* the memory is not the buffer's own */

	explicit Buffer(SceSize size, SceUInt64 flags = 0);
	virtual ~Buffer();

	void *m_data;			/* +0x0C */
	SceSize m_size;			/* +0x10 */
	SceUInt64 m_flags;		/* +0x18 */
};

}

#endif
