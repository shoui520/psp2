/*
 * The stream library's M3U8 playlists (names ours).
 *
 * A playlist loaded by URL keeps its programs; a program keeps its variant streams sorted by
 * bandwidth (one for a media playlist, one per #EXT-X-STREAM-INF of a master playlist); a
 * variant keeps the segments and #EXT-X-PROGRAM-DATE-TIME stamps of its last load. Segments,
 * stamps and keys come from the playlist's arenas unless their URL outgrows the arena's slot.
 */
#ifndef LS_M3U8_H
#define LS_M3U8_H

#include <scetypes.h>
#include "ls_plugin.h"

struct LsPlaylist;
struct LsM3u8Program;
struct LsM3u8Variant;
struct LsArenaBlock;
struct LsSession;
struct LsIoNode;
struct LsRecordIndex;

/* The #EXT tags the parser knows. */
enum {
	LS_M3U8_TAG_NONE,
	LS_M3U8_TAG_M3U,
	LS_M3U8_TAG_VERSION,
	LS_M3U8_TAG_INF,
	LS_M3U8_TAG_TARGET_DURATION,
	LS_M3U8_TAG_MEDIA_SEQUENCE,
	LS_M3U8_TAG_KEY,
	LS_M3U8_TAG_PROGRAM_DATE_TIME,
	LS_M3U8_TAG_ENDLIST,
	LS_M3U8_TAG_STREAM_INF,
	LS_M3U8_TAG_DISCONTINUITY,
	LS_M3U8_TAG_ALLOW_CACHE
};

/* The #EXT-X-STREAM-INF attributes the parser knows. */
enum {
	LS_M3U8_ATTRIBUTE_NONE,
	LS_M3U8_ATTRIBUTE_BANDWIDTH,
	LS_M3U8_ATTRIBUTE_PROGRAM_ID,
	LS_M3U8_ATTRIBUTE_CODECS,
	LS_M3U8_ATTRIBUTE_RESOLUTION
};

/* #EXT-X-KEY methods. */
#define LS_M3U8_METHOD_AES_128	1

#define LS_M3U8_IV_SIZE		16
#define LS_M3U8_DATE_TIME_MAX	32	/* a stamp's text with its terminator */

/* A segment key: its URL and initialization vector, shared by the segments it encrypts. */
typedef struct LsM3u8Key {
	struct LsM3u8Key *next;
	char *url;
	SceUInt8 iv[LS_M3U8_IV_SIZE];
	int method;
	SceUInt16 refCount;
	char allocated;			/* from lsAlloc, the URL too long for the key arena */
	char data[] __attribute__((aligned(4)));
} LsM3u8Key;

/* An #EXT-X-PROGRAM-DATE-TIME stamp, in milliseconds. */
typedef struct LsM3u8DateTime {
	SceInt64 time;
	struct LsM3u8DateTime *next;
	struct LsM3u8DateTime *prev;
	char *text;
	SceSize length;
	SceUInt16 refCount;
	char data[LS_M3U8_DATE_TIME_MAX] __attribute__((aligned(8)));
} LsM3u8DateTime;

/* Segment flags. */
#define LS_M3U8_SEGMENT_IV		0x01	/* the key has an explicit IV */
#define LS_M3U8_SEGMENT_DISCONTINUITY	0x02
#define LS_M3U8_SEGMENT_FRACTIONAL	0x04	/* the #EXTINF duration had a fraction */
#define LS_M3U8_SEGMENT_ALLOCATED	0x08	/* from lsAlloc, the URL too long for the segment arena */
#define LS_M3U8_SEGMENT_PENDING		0x10	/* recorded, its file not complete */
#define LS_M3U8_SEGMENT_LOCAL		0x20	/* the session reads from local storage */

/* A media segment of a playlist. */
struct LsM3u8Segment {
	LsM3u8Segment *next;
	LsM3u8Segment *prev;
	char *url;
	LsM3u8Key *key;
	LsM3u8DateTime *dateTime;
	struct LsRecordIndex *recordIndex;	/* a recorded segment's, freed with it */
	int sequence;			/* #EXT-X-MEDIA-SEQUENCE numbering */
	SceUInt32 number;		/* the library's numbering, kept across reloads */
	SceUInt32 duration;		/* milliseconds */
	int start;			/* milliseconds from the playlist's start */
	SceInt16 bandwidth;		/* kbit/s of the variant a recorded segment came from */
	SceUInt16 flags;
	char data[] __attribute__((aligned(4)));
};

/* A variant stream: the media playlist of one bandwidth. */
typedef struct LsM3u8Variant {
	SceUInt64 loadTime;
	SceUInt64 reloadTime;		/* when the playlist is due again */
	struct LsM3u8Variant *next;	/* in the program, by bandwidth */
	struct LsM3u8Variant *prev;
	struct LsM3u8Variant *activeNext;	/* in the playlist's reloaded variants */
	struct LsM3u8Variant *activePrev;
	LsM3u8Segment *segmentHead;
	LsM3u8Segment *segmentTail;
	LsM3u8DateTime *dateTimeHead;
	LsM3u8DateTime *dateTimeTail;
	struct LsPlaylist *playlist;
	struct LsM3u8Program *program;
	char *uri;			/* as the master playlist gave it */
	char *url;			/* resolved against the master playlist's */
	char *codecs;
	char *query;			/* appended to the URL when it has none */
	struct LsIoNode *io;		/* the transport of the load in progress */
	LsHttpHandle *handle;
	int bandwidth;
	int width;
	int height;
	SceUInt32 targetDuration;	/* milliseconds */
	SceUInt32 duration;		/* milliseconds, all segments */
	int reloadCount;		/* reloads without a change */
	SceUInt32 failureCount;
	int index;			/* in the program */
	int masterIndex;		/* in the master playlist */
	int numberOffset;
	char loaded;
	char failed;
	char reloading;
	char reloadRequested;
	char stopRequested;
	char flushRequested;
	char cacheAllowed;
	char endList;
	char changed;			/* the last load moved the segments */
	char updated;
	char segmentsUpdated;
	char timedOut;
	char loading;
	char stopped;
	char numberOffsetSet;
} LsM3u8Variant;

/* A program: the variants of one PROGRAM-ID. */
typedef struct LsM3u8Program {
	SceUInt64 updateTime;		/* of the variant's last load */
	SceInt64 firstTime;		/* the first stamp seen, -1 before */
	SceInt64 firstStart;		/* the first stamp's segment start, -1 before */
	SceUInt64 loadTime;
	SceUInt64 dateTimeOffset;
	struct LsM3u8Program *next;
	struct LsM3u8Program *prev;
	LsM3u8Variant *variantHead;
	LsM3u8Variant *variantTail;
	LsM3u8Variant *variant;		/* the one being played */
	int id;
	int firstSequence;
	int lastSequence;
	int firstNumber;
	int lastNumber;
	int servedNumber;		/* the last one lsPlaylistGetSegment gave, -1 before */
	int recordedNumber;		/* the last one recorded */
	int recordedServedNumber;	/* the last recorded one given */
	int numberedVariant;
	char numberJumped;		/* a load skipped numbers */
} LsM3u8Program;

/* The listeners told about each load: at most two. */
#define LS_PLAYLIST_LISTENERS	2

typedef void (*LsPlaylistListener)(SceUInt32 programId, SceUInt32 variant, int bandwidth, int sequence,
	int number, int firstSequence, int firstNumber, int lastNumber, struct LsSession *session);

/* A playlist loaded by URL. */
typedef struct LsPlaylist {
	struct LsPlaylist *next;
	struct LsPlaylist *prev;
	char *url;
	LsM3u8Program *programHead;
	LsM3u8Program *programTail;
	LsM3u8Program *program;		/* the one being played */
	LsM3u8Variant *activeHead;
	LsM3u8Variant *activeTail;
	LsPlaylistListener listeners[LS_PLAYLIST_LISTENERS];
	struct LsSession *listenerSessions[LS_PLAYLIST_LISTENERS];
	struct LsArenaBlock *segmentArena;
	struct LsArenaBlock *dateTimeArena;
	struct LsArenaBlock *keyArena;
	SceSize segmentUrlMax;		/* the arena slots' URL room, set by the first */
	SceSize keyUrlMax;
	LsM3u8Segment *recordedHead;
	LsM3u8Segment *recordedTail;
	SceUInt32 recordedDuration;
	LsThread *reloadThread;
	SceUID reloadSema;
	SceUInt32 reloadInterval;	/* milliseconds */
	volatile int reloadStop;
	int reloadExited;
	SceUInt32 retryLimit;
	int gapCount;
	int clipCount;
	int listenerCount;
	struct LsSession *session;
	struct LsIoNode *io;
	LsHttpHandle *handle;
	SceUInt32 reloadMinimum;	/* milliseconds */
	SceUInt32 flags;
	int id;
	char data[] __attribute__((aligned(4)));
} LsPlaylist;

/* What one load of a playlist gathers before it replaces the variant's. */
typedef struct LsM3u8Parser {
	SceInt64 time;			/* the start of the next segment, milliseconds */
	SceUInt64 loadTime;
	SceInt64 firstStart;
	LsPlaylist *playlist;
	LsM3u8Segment *segmentHead;
	LsM3u8Segment *segmentTail;
	LsM3u8DateTime *dateTimeHead;
	LsM3u8DateTime *dateTimeTail;
	const char *baseUrl;
	LsM3u8Key *keyHead;
	LsM3u8Key *keyTail;
	LsM3u8Key *lastKey;
	LsM3u8Key *key;			/* the one #EXT-X-KEY gave last */
	int version;
	int segmentCount;
	int sequence;			/* of the next segment */
	int number;			/* of the next segment */
	int numberOffset;
	int firstSequence;
	int lastSequence;
	int firstNumber;
	int lastNumber;
	int servedNumber;
	SceUInt32 flags;		/* the playlist's */
	SceUInt32 targetDuration;	/* milliseconds */
	SceUInt32 duration;		/* milliseconds, all segments */
	int variantCount;
	int numberedVariant;
	int gapCount;
	int clipCount;
	char headerSeen;
	char hasSegments;
	char endList;
	char ivSet;
	char noCache;
	char discontinuity;
	char numberJumped;
	char isMaster;
	char local;
	char numberOffsetSet;
} LsM3u8Parser;

/* A segment as lsPlaylistDescribeSegment gives it. */
typedef struct LsM3u8SegmentDesc {
	int sequence;
	int number;
	SceUInt8 iv[LS_M3U8_IV_SIZE];
	int keyMethod;
	SceUInt32 duration;		/* milliseconds */
	int start;			/* milliseconds from the playlist's start */
	SceInt16 bandwidth;		/* kbit/s */
	char discontinuity;
	char local;
} LsM3u8SegmentDesc;

/* What the playlist calls return besides 0. */
#define LS_M3U8_ERROR_FAILED		(-1)
#define LS_M3U8_ERROR_NOT_LOADED	(-2)
#define LS_M3U8_ERROR_END		(-3)	/* past the end of a finished playlist */
#define LS_M3U8_ERROR_LOAD		(-4)
#define LS_M3U8_ERROR_INVALID		(-5)	/* a bad playlist, or a URL too long */
#define LS_M3U8_ERROR_NOT_FOUND		(-6)	/* the server has no such playlist */
#define LS_M3U8_ERROR_TIMEOUT		(-7)
#define LS_M3U8_ERROR_NO_SESSION	(-8)
#define LS_M3U8_ERROR_MEMORY		(-9)
#define LS_M3U8_ERROR_REFUSED		(-13)
#define LS_M3U8_ERROR_CANCELLED		(-15)
#define LS_M3U8_ERROR_RETRY		(-16)	/* a load to retry at once */
#define LS_M3U8_ERROR_STRING_TOO_LONG	(-17)

extern struct LsPlaylist *g_lsPlaylistHead;
extern struct LsPlaylist *g_lsPlaylistTail;
extern LsMutex *g_lsM3u8Lock;
extern char *g_lsM3u8Buffer;
extern SceSize g_lsM3u8BufferSize;
extern char g_lsM3u8MediaTimes;
extern char g_lsM3u8MasterTimes;

int lsM3u8ParseTag(const char *buffer, int *position, int *tag);
int lsM3u8NextLine(const char *buffer, int *position);
int lsM3u8ParseInteger(const char *buffer, int *position, int *value);
void lsM3u8SegmentAppend(LsM3u8Segment **head, LsM3u8Segment **tail, LsM3u8Segment *segment);
int lsM3u8ParseUri(const char *buffer, int *position, const char **uri, int *length);
int lsM3u8ResolveUrl(const char *base, SceSize baseLength, const char *uri, SceSize uriLength, char **url,
	SceSize *size);
int lsM3u8ParseDateTime(const char *text, int *year, int *month, int *day, int *hour, int *minute, int *second);
int lsM3u8LineLength(const char *buffer, int position);
int lsM3u8ParseHex(const char *text, SceUInt8 *bytes);
int lsM3u8SkipSpace(const char *buffer, int *position);
int lsM3u8ParseQuoted(const char *buffer, int *position, char **string, SceSize size, SceSize *length);
int lsPlaylistDestroy(struct LsPlaylist *playlist);
int lsPlaylistExists(const LsPlaylist *playlist);
int lsPlaylistFetch(const char *url, char **data, SceUInt32 *size, char *freeData, struct LsIoNode **io,
	LsHttpHandle **handle, struct LsSession *session, LsPlaylist *playlist);
int lsPlaylistParse(const char *buffer, SceSize size, LsPlaylist *playlist, LsM3u8Variant *variant, SceUInt64 now);
int lsPlaylistLoad(const char *url, LsPlaylist *playlist, LsM3u8Variant *variant);
void lsPlaylistAbort(LsPlaylist *playlist);
void lsPlaylistAbortIo(LsPlaylist *playlist);
int lsPlaylistFindSequence(LsPlaylist *playlist, SceUInt32 sequence, SceUInt32 *found, int *number, int *start);
int lsPlaylistGetSegmentStart(LsPlaylist *playlist, int number, int *start);
int lsPlaylistClose(LsPlaylist *playlist, struct LsSession *session);
int lsPlaylistFindTime(LsPlaylist *playlist, int time, int *number, int *sequence, int *start, SceUInt32 *offset,
	float *fraction, char extrapolate, char recorded);
void lsM3u8VariantNotify(LsM3u8Variant *variant, int index, char recording);
int lsPlaylistGetSegment(LsPlaylist *playlist, int *number, char live, char *url, SceSize urlSize, int *sequence,
	int *keyMethod, const char **keyUrl, SceUInt8 *iv, bool *discontinuity, SceUInt32 *wait, char recorded,
	int *bandwidth, int direction, char nearEdge);
int lsPlaylistGetTargetDuration(LsPlaylist *playlist, SceUInt32 *duration);
int lsPlaylistIsCacheAllowed(LsPlaylist *playlist, char *allowed);
int lsPlaylistGetDuration(LsPlaylist *playlist, SceUInt32 *duration, SceUInt32 *safeDuration, char *endList,
	char *numberJumped, const int *number, SceUInt32 *segmentDuration, int *segmentStart,
	SceUInt32 *nextDuration, SceUInt32 *count, char recorded);
int lsPlaylistGetDiscontinuityCount(LsPlaylist *playlist, SceUInt32 *count);
int lsPlaylistGetStatus(LsPlaylist *playlist);
int lsPlaylistGetDateTime(LsPlaylist *playlist, SceUInt32 number, char *text, SceSize *size);
int lsPlaylistDescribeSegment(LsPlaylist *playlist, int number, char bySequence, LsM3u8SegmentDesc *desc,
	char *url, SceSize *urlSize, char *keyUrl, SceSize *keyUrlSize, char recorded);
int lsPlaylistGetVariantIndex(LsPlaylist *playlist, SceUInt32 *index);
int lsPlaylistGetReloadCount(LsPlaylist *playlist, SceUInt32 *count);
int lsPlaylistGetFailureCount(LsPlaylist *playlist, SceUInt32 *count);
int lsPlaylistSelectVariant(LsPlaylist *playlist, int programId, int index, int load, char *query);
int lsPlaylistGetDateTimeOffset(LsPlaylist *playlist, int programId, SceUInt64 *offset);
int lsPlaylistGetVariantInfo(LsPlaylist *playlist, int programId, int index, char *uri, SceSize *uriSize,
	int *bandwidth, char *codecs, SceSize *codecsSize, int *width, int *height);
int lsPlaylistOpen(const char *url, SceUInt32 flags, LsPlaylist **playlist, struct LsSession *session,
	LsPlaylistListener listener);
int lsPlaylistGetProgramIds(LsPlaylist *playlist, SceUInt32 *count, int **ids);
int lsPlaylistGetBandwidths(LsPlaylist *playlist, int programId, SceUInt32 *count, int **bandwidths);
int lsPlaylistAddListener(const char *url, LsPlaylist **playlist, struct LsSession *session,
	LsPlaylistListener listener);
int lsPlaylistCanPlayRecorded(LsPlaylist *playlist, int number, bool *playable);
int lsPlaylistIsRecorded(LsPlaylist *playlist, int number, bool *recorded);
int lsPlaylistRecordSegment(LsPlaylist *playlist, int number, int recordedNumber, char keepKey, char pending,
	char *full);
int lsPlaylistRemoveRecorded(LsPlaylist *playlist, int number);
int lsPlaylistSetRecordedDuration(LsPlaylist *playlist, int number, SceUInt32 duration);
int lsPlaylistGetFirstRecorded(LsPlaylist *playlist);
int lsPlaylistGetRecordedBandwidth(LsPlaylist *playlist, int *bandwidth);
const char *lsPlaylistGetRecordedUrl(LsPlaylist *playlist, int number);
int lsPlaylistSetRecordIndex(LsPlaylist *playlist, int number, struct LsRecordIndex *index);
struct LsRecordIndex *lsPlaylistGetRecordIndex(LsPlaylist *playlist, int number);
int lsPlaylistGetRecordedServedNumber(LsPlaylist *playlist);
int lsPlaylistSetReloadMinimum(LsPlaylist *playlist, SceUInt32 minimum);
int lsM3u8SegmentCreate(LsPlaylist *playlist, const char *baseUrl, const char *uri, SceSize length,
	LsM3u8Segment **segment);

#endif
