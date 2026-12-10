/*
 * The stream library's helpers for its workers: an abortable sleep with the globals unlocked and
 * the extensions of segment URLs (names ours).
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_util.h"

/* Sleeps in steps of at most step µs with the globals unlocked, until the time passes or abort is set. */
int lsSleepUnlessAborted(const SceUInt8 *abort, SceUInt32 us, SceUInt32 step)
{
	if (*abort)
		return LS_ERROR_ABORTED;
	lsMutexUnlock(g_lsGlobals.mutex);
	while (*abort == 0 && us != 0) {
		SceUInt32 chunk = step;

		if (chunk >= us)
			chunk = us;
		lsThreadSleep(chunk);
		us -= chunk;
	}
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (*abort)
		return LS_ERROR_ABORTED;
	return 0;
}

/* Where a transport stream URL's extension starts, or its end. */
const char *lsFindTsExtension(const char *url)
{
	const char *extension;

	extension = sceClibStrstr(url, ".ts");
	if (extension == 0) {
		extension = sceClibStrstr(url, ".TS");
		if (extension == 0)
			return url + lsUtilStrlen(url);
	}
	return extension;
}

/* Where an audio elementary stream URL's extension starts, or its end. */
const char *lsFindAudioExtension(const char *url)
{
	const char *extension;

	extension = sceClibStrstr(url, ".aac");
	if (extension == 0) {
		extension = sceClibStrstr(url, ".AAC");
		if (extension == 0) {
			extension = sceClibStrstr(url, ".ac3");
			if (extension == 0) {
				extension = sceClibStrstr(url, ".AC3");
				if (extension == 0)
					return url + lsUtilStrlen(url);
			}
		}
	}
	return extension;
}
