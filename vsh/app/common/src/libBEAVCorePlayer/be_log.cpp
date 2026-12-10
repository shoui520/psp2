/*
 * BECore's log.
 */
#include <stdarg.h>
#include "be_log.h"
#include "be_os.h"

int g_beLogMask = 0;

void beLog(int level, const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	if ((level & g_beLogMask) != 0)
		g_beOsClib.vprintf(format, arguments);
	va_end(arguments);
}
