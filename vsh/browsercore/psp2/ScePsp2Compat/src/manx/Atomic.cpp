#include <manx/util.h>

namespace Manx {

int atomicAdd(volatile int *ptr, int delta)
{
	int oldVal;
	int newVal;
	do {
		oldVal = __ldrex(ptr);
		newVal = oldVal + delta;
	} while (__strex(newVal, ptr) != 0);
	return newVal;
}

} // namespace Manx
