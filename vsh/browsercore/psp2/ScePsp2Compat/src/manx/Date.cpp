#include <manx/Date.h>
#include <kernel.h>

namespace Manx {

double monotonicallyIncreasingTime()
{
	return (double)sceKernelGetProcessTimeWide() / 1000000.0;
}

} // namespace Manx
