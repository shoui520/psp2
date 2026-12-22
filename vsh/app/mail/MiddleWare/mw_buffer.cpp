/* A block of memory with a reference count. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "mw_buffer.h"

namespace msgmw {

Buffer::Buffer(SceSize size, SceUInt64 flags) : m_data(NULL), m_size(size), m_flags(flags)
{
	if (size != 0 && (m_flags & FLAG_NO_ALLOC) == 0) {
		m_data = sce_paf_malloc(size);
		if (m_data != NULL)
			sce_paf_memset(m_data, 0, size);
	}
}

Buffer::~Buffer()
{
	if ((m_flags & FLAG_NO_ALLOC) == 0 && m_data != NULL) {
		sce_paf_free(m_data);
		m_data = NULL;
	}
}

}
