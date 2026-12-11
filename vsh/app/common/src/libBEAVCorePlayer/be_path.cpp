/*
 * The local path check.
 */
#include "be_path.h"
#include "be_os.h"

bool beIsLocalPath(const char *path)
{
	if (g_beClibStrncasecmp(path, "ux0:", 4) == 0 ||
	    g_beClibStrncasecmp(path, "host0:", 6) == 0 ||
	    g_beClibStrncasecmp(path, "app0:", 5) == 0 ||
	    g_beClibStrncasecmp(path, "launch:", 7) == 0 ||
	    g_beClibStrncasecmp(path, "cache0:", 7) == 0)
		return true;
	return false;
}
