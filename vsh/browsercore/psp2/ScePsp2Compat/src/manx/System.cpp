#include <manx/System.h>

namespace Manx {

namespace System {

const char *osName()
{
	return "PlayStation Vita";
}

int defaultThreadPriority()
{
	return -1;
}

void setDefaultThreadPriority(int)
{
}

} // namespace System

} // namespace Manx
