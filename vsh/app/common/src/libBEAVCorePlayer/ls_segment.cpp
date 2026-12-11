/*
 * The stream library's segment files: a session reads each segment through a transport or from
 * the cache, and records what it read into the cache (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_cache.h"

/*
 * Ends the segment being read. Unless keep is set, the recording of it is closed, cut back to
 * whole packets first when truncate is set and it stopped short of the segment's end; then the
 * cached copy and the transport handle are closed.
 */
int lsSessionCloseSegment(LsSession *session, char keep, char truncate)
{
	if (!keep && !session->draining && !session->recordPending && session->recording) {
		SceUInt64 position = session->recordPosition;
		LsStream *stream = session->stream;

		if (position < session->segmentPosition && truncate) {
			SceUInt32 unit = LS_TS_PACKET_SIZE;
			SceUInt32 minimum = LS_TS_PACKET_SIZE;

			if (session->keySize != 0 && !(session->flags & LS_SESSION_FLAG_UNALIGNED)) {
				unit = session->keySize;
				minimum = session->keySize + LS_TS_PACKET_SIZE;
			}
			if (position >= minimum) {
				position -= position % unit;
				session->recordPosition = position;
				session->segmentPosition = position;
				session->recordWritten = 0;
				if (!session->abort) {
					int error = lsCacheRequestTruncate(stream, &session->recordHandle, position,
						&session->recordError);

					stream = session->stream;
					if (error == 0) {
						session->recordPosition = position;
						session->recordStart = position;
					}
				}
			}
		}
		if (lsCacheRequestClose(stream, &session->recordHandle) == 0) {
			if (session->recording && !session->abort) {
				SceUInt64 start = sceKernelGetProcessTimeWide();

				lsCacheWaitHandle(session->stream, &session->recordHandle);
				session->recordTime += sceKernelGetProcessTimeWide() - start;
			}
			session->recording = 0;
			session->recordHandle = 0;
		}
	}
	if (session->cacheEntry != 0) {
		lsCacheCloseUnlocked(g_lsGlobals.cache, &session->cacheEntry);
		session->cacheEntry = 0;
		if (!(session->flags & LS_SESSION_FLAG_RECORDING))
			session->segmentOpen = 0;
	}
	if (session->handle != 0) {
		lsIoClose(session->io, &session->handle);
		session->handle = 0;
	}
	return 0;
}

/* Has the cache thread remove a recorded segment's file. */
int lsSessionRemoveRecorded(LsSession *session, const char *url, int number)
{
	return lsCacheRequestRemoveFile(session->stream, session, url, number, 0);
}
