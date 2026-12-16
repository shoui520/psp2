#ifndef MANX_MEMBLOCK_H
#define MANX_MEMBLOCK_H

#include <stddef.h>

namespace Manx {

class Memblock {
public:
	static void cacheFlush(void *addr, size_t size);
	static void setWritable(bool writable);
	static void *allocate(size_t alignment, size_t size, bool executable);
	static void deallocate(void *addr, size_t size);
};

} // namespace Manx

#endif /* MANX_MEMBLOCK_H */
