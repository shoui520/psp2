/*
 * The stream library's session transfers: a session reads one stream's playlist and segments
 * into its buffers for the player (names ours).
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_mem.h"
#include "ls_session.h"

/* Room for the session with its PTS tables; the read buffer follows. */
#define LS_SESSION_ALLOC_SIZE	(sizeof(LsSession) + LS_SESSION_PTS_TABLES * LS_SESSION_PTS_ENTRIES * sizeof(LsPtsEntry))
#define LS_SESSION_PTS_TABLE_SIZE	(LS_SESSION_PTS_ENTRIES * sizeof(LsPtsEntry))

/* Keeps a copy of the query to append to key URLs; an empty query only drops the old one. */
int lsSessionSetQuery(LsSession *session, int index, const char *query)
{
	session->hasQuery[index] = 1;
	if (session->queries[index] != 0) {
		lsFree(session->queries[index]);
		session->queries[index] = 0;
		session->queryLengths[index] = 0;
	}
	if (query != 0 && *query != '\0') {
		SceSize size = lsUtilStrlen(query) + 1;

		session->queries[index] = (char *)lsAlloc(1, size);
		if (session->queries[index] == 0)
			return LS_ERROR_NO_MEMORY;
		sceClibMemcpy_safe(session->queries[index], query, size);
		session->queryLengths[index] = size;
		session->hasQuery[index] = 1;
	}
	return 0;
}

/* A session reading url for the stream, with the URL's own query kept as the first one. */
LsSession *lsSessionCreate(struct LsStream *stream, const char *url, int variant, int mode, SceUInt32 flags)
{
	LsSession *session = (LsSession *)lsAlloc(4, g_lsGlobals.readBufferSize + LS_SESSION_ALLOC_SIZE);

	if (session != 0) {
		SceSize size;
		char *copy;
		const char *query;

		sceClibMemset(session, 0, sizeof(LsSession));
		session->pcrIndex = (LsPtsEntry *)&session->data[0];
		session->indexCapacity = LS_SESSION_PTS_ENTRIES;
		session->videoIndex = (LsPtsEntry *)&session->data[LS_SESSION_PTS_TABLE_SIZE];
		session->keyIndex = (LsPtsEntry *)&session->data[2 * LS_SESSION_PTS_TABLE_SIZE];
		session->audioIndex = (LsPtsEntry *)&session->data[3 * LS_SESSION_PTS_TABLE_SIZE];
		session->readBuffer = &session->data[LS_SESSION_PTS_TABLES * LS_SESSION_PTS_TABLE_SIZE];
		session->readBufferSize = g_lsGlobals.readBufferSize;
		size = lsUtilStrlen(url) + 1;
		copy = (char *)lsAlloc(1, size);
		if (copy == 0) {
			lsFree(session);
			return 0;
		}
		sceClibMemcpy_safe(copy, url, size);
		session->url = copy;
		session->stream = stream;
		session->requestedVariant = variant;
		session->mode = mode;
		session->flags = flags;
		session->active = 1;
		session->startTime = 0;
		session->firstPts = -1;
		session->lastPts = -1;
		session->initialVariant = variant;
		session->ready = 1;
		query = sceClibStrchr(url, '?');
		if (query == 0)
			query = sceClibStrchr(url, '&');
		if (query != 0) {
			if (lsSessionSetQuery(session, 0, query) != 0) {
				lsFree(session->url);
				lsFree(session);
				session = 0;
			}
			/* Sony's code clears the flag even after freeing the session */
			session->hasQuery[0] = 0;
		}
	}
	return session;
}
