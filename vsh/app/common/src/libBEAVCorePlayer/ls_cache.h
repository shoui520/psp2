/*
 * The stream library's cache: a plugin the host registers keeps playlists, keys and segments by
 * URL, and a shared worker thread carries out the streams' write requests to it in order.
 *
 * Sony's binary keeps no names for this library beyond its object names ("LSCacheSema",
 * "LSCacheMutex", "LSCacheThread"); every type, field and function name here is ours, from what
 * the code does with them.
 */
#ifndef LS_CACHE_H
#define LS_CACHE_H

#include <scetypes.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_stream.h"

/* What a file is looked up by: the stream's URL, the file's URL and its segment number. */
#define LS_CACHE_KEY_VERSION	3
#define LS_CACHE_FILE_SEGMENT	4
#define LS_CACHE_FILE_OTHER	5	/* no caller in this build asks for it */

typedef struct LsCacheKey {
	int version;			/* LS_CACHE_KEY_VERSION */
	int type;			/* LS_CACHE_FILE_* */
	const char *streamUrl;		/* the session's */
	int reserved;			/* never set */
	const char *url;
	int number;
} LsCacheKey;

/* The plugin's own parameters, copied as they are given. */
typedef struct LsCacheParam {
	SceUInt32 data[5];
	SceUInt32 recordLimit;		/* seconds of segments a recording keeps */
	SceUInt32 flags;		/* LS_CACHE_PARAM_FLAG_* */
	SceUInt32 reserved;
} LsCacheParam;

#define LS_CACHE_PARAM_FLAG_KEEP	0x00000001	/* a closed session's files stay cached */

/* Every slot must be set (LS_CACHE_PLUGIN_SIZE); errors are the plugin's negative codes. */
typedef struct LsCachePlugin {
	int (*init)(const LsCacheParam *param);		/* 1: initialized with a warning */
	int (*open)(const char *url, SceUInt64 offset, SceUInt32 timeoutMs, void **handle);
	int (*openFile)(const LsCacheKey *key, SceUInt64 offset, SceUInt32 timeoutMs, void **handle);
	int (*getLength)(void *handle, SceUInt64 *length);
	int (*reservedLength)(void);			/* no user found */
	int (*seek)(void *handle, SceUInt64 position, int whence);
	int (*read)(void *handle, void *buffer, SceUInt32 size, SceUInt32 timeoutMs, SceUInt32 *readSize);
	int (*create)(const char *url, SceUInt64 size, const LsRecordParam *param, SceUInt32 timeoutMs,
		void **handle);
	int (*write)(void *handle, const void *data, SceUInt32 size, SceUInt32 timeoutMs, SceUInt32 *written);
	int (*truncate)(void *handle, SceUInt64 length, int whence);
	int (*abort)(void *handle);
	int (*close)(void **handle);
	int (*remove)(const char *url);			/* LS_CACHE_ERROR_BUSY: try again later */
	int (*removeFile)(const LsCacheKey *key);
	int (*reservedRemove)(void);			/* no user found */
	int (*removeAll)(void);
	int (*removeMatching)(const char *url);
	int (*term)(void);
	int (*getLastError)(void *handle, int *error);
} LsCachePlugin;

#define LS_CACHE_PLUGIN_SIZE	76

/* The plugin's errors the library tells apart. */
#define LS_CACHE_ERROR_NOT_FOUND	(-11)
#define LS_CACHE_ERROR_ABORTED		(-16)
#define LS_CACHE_ERROR_TOO_LARGE	(-17)
#define LS_CACHE_ERROR_NO_MEMORY	(-18)
#define LS_CACHE_ERROR_END		(-27)	/* the file ended */
#define LS_CACHE_ERROR_BUSY		(-41)
#define LS_CACHE_ERROR_NO_LENGTH	(-42)	/* still being written */
#define LS_CACHE_ERROR_EMPTY		(-43)
#define LS_CACHE_ERROR_SIZE		(-6)	/* not the size asked for */

#define LS_CACHE_WARNING		((int)0x81000001)
#define LS_CACHE_ERROR_PLUGIN_NOT_FOUND	((int)0xC1000000)

/* The registered plugin, laid out like the I/O plugins' nodes (the links go unused). */
struct LsCache : LsListNode {
	const LsCachePlugin *plugin;
	LsCacheParam param;
	SceUInt64 readTime;		/* microseconds in the plugin's read */
	SceUInt64 readBytes;
	SceUInt64 writeTime;
	SceUInt64 writtenBytes;
};

/* The requests the cache thread carries out, in a ring of LS_CACHE_REQUESTS. */
#define LS_CACHE_REQUESTS		128
#define LS_CACHE_REQUEST_CREATE		1
#define LS_CACHE_REQUEST_WRITE		2
#define LS_CACHE_REQUEST_SEEK		3
#define LS_CACHE_REQUEST_TRUNCATE	4
#define LS_CACHE_REQUEST_CLOSE		5
#define LS_CACHE_REQUEST_REMOVE		6
#define LS_CACHE_REQUEST_REMOVE_FILE	7
#define LS_CACHE_REQUEST_ABORT		8
#define LS_CACHE_REQUEST_CLEAR		9

struct LsCacheRequest {
	int type;			/* LS_CACHE_REQUEST_*, 0: none or cancelled */
	void **handle;			/* the file the request works on */
	int *result;			/* receives the first error */
	LsStream *stream;		/* that queued it */
	int running;			/* the type the thread is carrying out */
	union {
		struct {
			SceUInt64 size;
			char *url;	/* a copy, freed by the thread */
			const LsRecordParam *param;
		} create;
		struct {
			const char *data;
			SceUInt32 size;
		} write;
		SceUInt64 position;	/* LS_CACHE_REQUEST_SEEK and _TRUNCATE */
		char *url;		/* LS_CACHE_REQUEST_REMOVE and _CLEAR: a copy, 0 clears all */
		struct {
			LsSession *session;
			char *url;	/* a copy */
			int number;
			char other;
		} removeFile;
	};
};

int lsCacheInitUnlocked(LsCache *cache, const LsCacheParam *param);
int lsCacheTermUnlocked(LsCache *cache);
int lsCacheRegisterPlugin(const LsCachePlugin *plugin, const LsCacheParam *param);
int lsCacheOpenUnlocked(LsSession *session, LsCache *cache, const char *url, SceUInt64 offset,
	SceUInt32 timeoutMs, void **handle);
int lsCacheOpenFileUnlocked(LsSession *session, LsCache *cache, const char *url, int number, char other,
	SceUInt64 offset, SceUInt32 timeoutMs, void **handle);
int lsCacheGetLengthUnlocked(LsSession *session, LsCache *cache, void *handle, SceUInt64 *length);
int lsCacheReadUnlocked(LsSession *session, LsCache *cache, void *handle, void *buffer, SceUInt32 size,
	SceUInt32 timeoutMs, SceUInt32 *readSize);
int lsCacheSeek(LsCache *cache, void *handle, SceUInt64 position, int whence);
int lsCacheTruncate(LsCache *cache, void *handle, SceUInt64 length, int whence);
int lsCacheAbortUnlocked(LsCache *cache, void *handle);
int lsCacheCloseUnlocked(LsCache *cache, void **handle);
int lsCacheCreate(LsCache *cache, const char *url, SceUInt64 size, const LsRecordParam *param,
	SceUInt32 timeoutMs, void **handle);
int lsCacheWrite(LsCache *cache, void *handle, const void *data, SceUInt32 size, SceUInt32 timeoutMs,
	SceUInt32 *written);
int lsCacheAbort(LsCache *cache, void *handle);
int lsCacheClose(LsCache *cache, void **handle);
int lsCacheRemove(LsCache *cache, const char *url);
int lsCacheRemoveFile(LsSession *session, LsCache *cache, const char *url, int number, char other);
int lsCacheRemoveAll(LsCache *cache);
int lsCacheRemoveMatching(LsCache *cache, const char *url);
int lsCacheGetFile(LsSession *session, const char *url, const int *number, char other, SceUInt64 offset,
	char **buffer, SceUInt32 *size, SceUInt32 maxSize, char terminate);
void lsCacheFreeRequests(void);
void lsCacheWaitStream(LsStream *stream);
int lsCacheCancelRequests(LsStream *stream, void **handle);
void lsCacheStopThread(void);
int lsCacheStartThread(int priority);
int lsCacheRequestCreate(LsStream *stream, const char *url, SceUInt64 size, const LsRecordParam *param,
	void **handle, int *result);
int lsCacheRequestWrite(LsStream *stream, void **handle, const char *data, SceUInt32 size, int *result);
int lsCacheRequestSeek(LsStream *stream, void **handle, SceUInt64 position, int *result);
int lsCacheRequestTruncate(LsStream *stream, void **handle, SceUInt64 length, int *result);
int lsCacheRequestClose(LsStream *stream, void **handle);
void lsCacheWaitHandle(LsStream *stream, void **handle);
void lsCacheWaitWrites(LsStream *stream, const char *data, SceUInt32 size);
int lsCacheCancelPending(void);
int lsCacheRequestRemove(LsStream *stream, const char *url);
int lsCacheRequestRemoveFile(LsStream *stream, LsSession *session, const char *url, int number, char other);
int lsCacheRequestClear(LsStream *stream, const char *url);
int lsCacheStoreFile(LsStream *stream, const char *url, const char *data, SceUInt32 size, void **handle,
	int *result);

#endif
