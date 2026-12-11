/*
 * The stream library's transport stream demuxer: PAT and PMT parsing, PES timestamps and the
 * state a session keeps across segments (names ours).
 */
#include "ls_globals.h"
#include "ls_session.h"

/* Forgets where a resumed segment read stopped; without keepPids also the PIDs and key index. */
void lsSessionClearResume(LsSession *session, char keepPids)
{
	session->resumePosition = -1;
	if (!keepPids) {
		session->recordPacketEnd = 0;
		session->programNumber = 0xFFFF;
		session->pmtPid = 0xFFFF;
		session->videoPid = 0xFFFF;
		session->recordPacketBase = 0;
		session->recordPacketStart = 0;
	}
	session->resumeDiscontinuity = 0;
	session->resumeKeyed = 0;
	session->resumeRecorded = 0;
	session->resumeLocal = 0;
	session->resumeSeek = 0;
	session->resumePending = 0;
	session->resumeSegment = 0;
}
