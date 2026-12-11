/*
 * The stream library's players and streams. A player (LsPlayer) holds the playback settings and
 * a list of streams; a stream (LsStream) owns the ring buffer its sessions fill with transport
 * stream data, the spans that describe what each part of the buffer holds, and the streamlist
 * thread that runs its sessions one after the other.
 *
 * Sony's binary keeps no names for this library beyond the semaphore and thread names
 * ("LSStreamlistQueueSema", "LSStreamlistThread"); every type, field and function name here is
 * ours, from the fields' users. Fields named reserved* ("no user found") were not reached by any function
 * of this build that takes a player or a stream.
 */
#ifndef LS_STREAM_H
#define LS_STREAM_H

#include <scetypes.h>
#include "ls_globals.h"

struct LsSession;
struct LsStream;

/* The playback settings of the streams it holds, set through the player calls. */
typedef struct LsPlayer {
	struct LsPlayer *prev;		/* in g_lsGlobals' player list */
	struct LsPlayer *next;
	struct LsStream *streamHead;
	struct LsStream *streamTail;
	int adaptive;			/* the streams switch variants by bandwidth */
	int switchMode;
	int bufferLevelsInPercent;	/* bufferLowPercent/bufferHighPercent apply, not the thresholds */
	int variantMode;		/* never 2 */
	SceUInt32 bandwidthLimit;	/* bit/s, 0: none */
	SceUInt32 reservedLimit;		/* no user found */
	int variantArg;			/* given with variantMode */
	SceUInt32 minimumBandwidth;	/* kbit/s, 64 by default */
	SceUInt32 maximumBandwidth;	/* kbit/s, 20000 by default */
	SceUInt32 startThreshold;	/* what a stream buffers before it starts */
	SceUInt32 restartThreshold;	/* the same after a stall */
	char closing;
	char reservedFlag;			/* no user found */
	SceUInt8 bufferLowPercent;	/* 1 to 99 */
	SceUInt8 bufferHighPercent;	/* 2 to 100 */
} LsPlayer;

/* What one buffer span carries: a session fills it in for each segment it delivers. */
typedef struct LsSegmentInfo {
	SceInt64 pts;
	int sequence;
	int number;
	SceUInt32 flags;		/* LS_SEGMENT_INFO_* */
	int bandwidth;			/* the variant's */
	int bitrate;			/* measured from the segment when LS_SEGMENT_INFO_BITRATE */
	int dataIndex;			/* the demuxer's first index entry, in LS_SEGMENT_INFO_DATA spans */
} LsSegmentInfo;

/*
 * A segment as lsStreamDescribeSegment gives it; the strings and the IV it asks for follow the
 * structure in the caller's buffer.
 */
typedef struct LsStreamSegment {
	char *url;			/* with LS_STREAM_SEGMENT_URL */
	char *keyUrl;			/* with LS_STREAM_SEGMENT_KEY_URL, when the segment has a key */
	SceUInt32 reserved[2];
	int sequence;
	int number;
	SceUInt32 duration;		/* milliseconds */
	int start;			/* milliseconds from the playlist's start */
	int bandwidth;			/* kbit/s */
	char encrypted;
	char discontinuity;
	char local;
} LsStreamSegment;

/* lsStreamDescribeSegment's flags */
#define LS_STREAM_SEGMENT_BY_SEQUENCE	0x01	/* number is a media sequence number */
#define LS_STREAM_SEGMENT_URL		0x02
#define LS_STREAM_SEGMENT_KEY_URL	0x04
#define LS_STREAM_SEGMENT_IV		0x08

#define LS_SEGMENT_NONE			0x0FFFFFFF	/* a span's sequence and number before it is written */

#define LS_SEGMENT_INFO_NO_PTS		0x01
#define LS_SEGMENT_INFO_HAS_PTS		0x02
#define LS_SEGMENT_INFO_KEYED		0x04
#define LS_SEGMENT_INFO_NEW		0x08	/* starts a new run of segments */
#define LS_SEGMENT_INFO_LOCAL		0x10
#define LS_SEGMENT_INFO_SEEK		0x20
#define LS_SEGMENT_INFO_DATA		0x40	/* a span of data packets, not media */
#define LS_SEGMENT_INFO_BITRATE		0x80

/* One span of the stream buffer, kept in a ring after the buffer (72 bytes). */
typedef struct LsBufferSpan {
	SceUInt64 limit;		/* the session's stream position the span may grow to */
	SceUInt64 readBytes;
	SceUInt64 writtenBytes;
	LsSegmentInfo info;
	int startTime;			/* milliseconds, of the segment written into it */
	SceUInt32 duration;		/* milliseconds, of that segment; 0 when not paced */
	char *start;			/* in the buffer */
	SceUInt32 reserved;		/* no user found */
} LsBufferSpan;

/* Events a stream reports (values from Sony's code, names ours). */
#define LS_EVENT_STREAM_START		0x00040000
#define LS_EVENT_STREAM_END		0x00040001
#define LS_EVENT_VARIANT_SWITCHING	0x00040002
#define LS_EVENT_VARIANT_SWITCHED	0x00040003
#define LS_EVENT_SESSION_OPENED		0x00080000	/* the master playlist listed its programs */
#define LS_EVENT_SESSION_START		0x00080001
#define LS_EVENT_BUFFER_DATA		0x00100001	/* data was written into the buffer */
#define LS_EVENT_BUFFER_FULL		0x00100002
#define LS_EVENT_BUFFER_EMPTY		0x00100003	/* the reader took the last data */
#define LS_EVENT_BUFFER_SEEK		0x00100004	/* the reader moved back into kept data */
#define LS_EVENT_SEGMENT_INDEXED	0x00080002	/* a segment's PCRs were indexed */
#define LS_EVENT_SESSION_READY		0x00080003	/* a request from its callback does not abort the session */
#define LS_EVENT_PLAYLIST_UPDATED	0x00080004	/* a live playlist reloaded */
#define LS_EVENT_PLAYLIST_LOADING	0x00080009
#define LS_EVENT_PLAYLIST_END		0x00080005	/* a finished playlist has no segment left */
#define LS_EVENT_FIRST_PTS		0x00080006	/* the session's first PTS is known */
#define LS_EVENT_TRICK_PLAY_END		0x00080007	/* a trick play reached the playlist's end */

struct LsStream;

/* The stream callback lsStreamSetCallback registers (argument meanings ours). */
typedef void (*LsStreamCallback)(struct LsPlayer *player, struct LsStream *stream, struct LsSession *session,
	int variant, int value, void *data, void *callbackArg);

/* LsStream's two event slots, one per thread that may report: the streamlist thread or another. */
#define LS_STREAM_EVENT_SLOTS		2

#define LS_ERROR_PLAYER_CLOSING		((int)0x80020001)	/* lsPlayerPoll: the player was being closed */

/* What lsStreamGetStats reports of a stream (names ours). */
typedef struct LsStreamStats {
	/* the bandwidth measured from segment reads, kbit/s, and as a share of the player's */
	float rateMin;
	float rateMax;
	float rate;
	SceUInt32 segmentCount;
	float measuredMin;
	float measuredMax;
	float measuredLast;
	float sharePercentMin;
	float sharePercentMax;
	float sharePercent;
	SceUInt32 playlistLoads;
	SceUInt32 playlistsNotLoaded;
	SceUInt32 reservedLoadCounter;		/* no user found */
	SceUInt32 variantFailovers;	/* variants a failing one was left for */
	SceUInt32 playlistsMissing;	/* loads the server had no playlist for */
	SceUInt32 playlistsInvalid;
	SceUInt32 reservedErrorCounters[2];	/* no user found */
	SceUInt32 deliveredSegments;
	SceUInt32 deliveredLocalSegments;
	SceUInt32 reservedDelivery;		/* no user found */
	SceUInt32 deliveryErrors;	/* reported as 0x80080019 */
	SceUInt32 retries;
	SceUInt32 timeouts;		/* key loads and segment opens that timed out (0x80080012, 0x80080013) */
	SceUInt32 segmentSizeMinimum;	/* bytes, of the segments opened through a transport */
	SceUInt32 segmentSizeMaximum;
	SceUInt32 segmentSizeAverage;
	SceUInt32 reservedSize;		/* no user found */
	float rateMinimum;		/* kbit/s */
	float rateMaximum;
	float rateAverage;
	float bufferPeakPercent;
	float bufferAveragePercent;
	SceUInt32 reservedCallback[2];		/* no user found */
} LsStreamStats;

typedef struct LsStream {
	SceUInt64 reservedTime;		/* no user found */
	SceUInt64 readPosition;		/* in the current span, 0 with the ring empty */
	SceUInt64 deliverInterval;	/* microseconds between deliveries, 0: 10 seconds */
	SceUInt64 deliverDeadline;	/* 0: none */
	SceUInt64 playTimeStamp;	/* when playTime was set */
	SceUInt64 stallStart;		/* when the reader last stalled */
	SceUInt64 stallDuration;	/* how long that stall lasted */
	SceUInt64 waitTime;		/* spent waiting on the buffer, microseconds */
	struct LsStream *prev;		/* in the player's list */
	struct LsStream *next;
	LsPlayer *player;		/* the callbacks' id */
	struct LsSession *sessionHead;	/* queued for the streamlist thread */
	struct LsSession *sessionTail;
	struct LsSession *session;	/* being run */
	SceUID queueSema;
	LsThread *thread;		/* the streamlist thread, with LS_VERSION 2 */
	LsStreamStats stats;
	LsStreamCallback callback;
	void *callbackArg;
	int requestedProgram;		/* program ID the player asked for */
	int requestedVariant;		/* -1: none */
	int requestedBandwidth;
	SceUInt32 minimumBandwidth;	/* the player's, when the stream was created */
	SceUInt32 maximumBandwidth;
	SceUInt32 bandwidthLimit;
	SceUInt32 reservedMeasure;		/* no user found */
	SceUInt32 measuredBandwidth;
	SceUInt32 estimatedBandwidth;	/* kbit/s, preferred for transfer time estimates */
	SceUInt32 bandwidth;
	SceUInt32 bandwidthHistory[LS_BANDWIDTH_HISTORY_MAX];
	SceUInt32 bandwidthSamples;
	SceUInt32 reportedBandwidth;	/* kbit/s, of the last segment read */
	SceUInt32 duration;		/* milliseconds, the session's playlist duration */
	SceUID notEmptySema;
	SceUID notFullSema;
	char *spareChunks[3];		/* the buffer's last three chunks */
	char *buffer;
	char *bufferEnd;		/* after the last whole transport packet */
	char *writePointer;
	char *readPointer;		/* where the reader reads next */
	char *keptStart;		/* the oldest byte kept for rewinding, 0: none */
	char *writeStart;		/* the room lsStreamBufferBeginWrite gave out */
	char *readStart;		/* the data lsStreamBufferBeginRead gave out */
	LsBufferSpan *spans;
	LsBufferSpan *spansEnd;
	LsBufferSpan *spanRead;
	LsBufferSpan *spanCurrent;
	LsBufferSpan *spanKept;
	SceUInt32 sessionBytes;		/* cleared by the session reset */
	SceSize chunkBytes;		/* a whole number of 16-packet groups */
	SceSize bufferSize;
	SceSize bufferedBytes;
	SceSize freeBytes;
	SceSize keptBytes;
	SceSize writeSize;
	SceSize readSize;
	SceUInt32 spanCount;
	SceUInt32 spansUsed;
	SceUInt32 spansFree;
	SceUInt32 reservedSpans;		/* no user found */
	SceUInt32 keepTime;		/* milliseconds of played data kept for rewinding, 0: none */
	SceUInt32 reservedKeep;		/* no user found */
	SceUInt32 playTime;		/* milliseconds, the player's position */
	SceUInt32 syncedPlayTime;	/* the playTime and the session's deliveredTime the deadline was last set from */
	SceUInt32 syncedDeliveredTime;
	SceUInt32 startPosition;
	SceUInt32 startThreshold;	/* the player's start or restart threshold */
	int events[LS_STREAM_EVENT_SLOTS];	/* being reported, by lsThreadIsCurrent(thread) */
	SceUInt32 reservedEvent;		/* no user found */
	SceSize urlLength;		/* of the segment URL in readBuffer, before an appended query */
	char *readBuffer;		/* g_lsGlobals.readBufferSize bytes after the spans */
	char reading;
	char writing;
	char notEmptyWaiting;
	char notFullWaiting;
	char flushed;
	char closing;
	char threadExit;
	char paused;
	char inCallback;		/* in the stream callback */
	char inErrorCallback;
	char inEventCallback;
	char inSessionHook;		/* in a session hook fetching a key */
	char bandwidthChanged;
	char variantChanged;
	char queueWaiting;
	char buffering;			/* reads wait until the buffer fills to the start level */
	char playTimeSet;
	char stalled;			/* the player reported running dry */
	char underrun;			/* reads wait until the session is two segments ahead */
	char sharedWorkers;		/* holds a reference on the shared worker thread */
	char pausePending;
	char stopped;
	char reservedFlag;			/* no user found */
	SceUInt8 local;			/* its segments are read from local storage (LS_M3U8_SEGMENT_LOCAL) */
	char data[] __attribute__((aligned(8)));	/* the buffer, the spans, the read buffer */
} LsStream;

/* ls_stream.cpp */
#define LS_STREAM_BUFFER_MINIMUM	0x2F000	/* one chunk of the stream buffer */
#define LS_STREAM_CHUNKS_MINIMUM	4
#define LS_STREAM_THREAD_STACK		0x8000

int lsPlayerCreate(LsPlayer **player);
void lsPlayerClearClosing(LsPlayer *player);
int lsPlayerClose(LsPlayer *player);
int lsPlayerDestroy(LsPlayer **player);
int lsPlayerSetAdaptive(LsPlayer *player, int adaptive);
int lsPlayerSetSwitchMode(LsPlayer *player, int mode);
int lsPlayerSetThresholds(LsPlayer *player, SceUInt32 start, SceUInt32 restart);
int lsPlayerSetBufferPercent(LsPlayer *player, SceUInt8 low, SceUInt8 high);
void lsPlayerUpdateStreams(LsPlayer *player);
int lsPlayerSetVariantMode(LsPlayer *player, int mode, int arg, SceUInt32 minimum, SceUInt32 maximum);
int lsPlayerSetBandwidthLimit(LsPlayer *player, SceUInt32 limit);
int lsPlayerPause(LsPlayer *player);
int lsPlayerResume(LsPlayer *player);
int lsPlayerRequestStart(LsPlayer *player, int variant, int mode);
int lsPlayerRequestSeek(LsPlayer *player, int target);
int lsPlayerRequestSeekLive(LsPlayer *player, int target);
int lsPlayerRequestPlay(LsPlayer *player, int speed, int direction, int variant, int mode);
char lsPlayerExists(const LsPlayer *player);
int lsPlayerPoll(LsPlayer *player);
SceUInt32 lsPlayerGetMinimumBandwidth(const LsPlayer *player);
SceUInt32 lsPlayerGetMaximumBandwidth(const LsPlayer *player);
SceUInt32 lsPlayerGetBandwidthLimit(const LsPlayer *player);
void lsStreamUpdateSettings(LsStream *stream);
void lsStreamStopWorkers(LsStream *stream);
int lsStreamStartThread(LsStream *stream, int priority);
int lsStreamCreate(LsPlayer *player, SceSize chunkSize, SceUInt32 chunkCount, LsStream **stream);
void lsStreamFlushQueue(LsStream *stream);
void lsStreamStop(LsStream *stream);
int lsStreamDestroy(LsStream **stream);
int lsStreamSetCallback(LsStream *stream, LsStreamCallback callback, void *arg);
int lsStreamQueueUrl(LsStream *stream, const char *url, int variant, int mode, SceUInt16 flags,
	struct LsSession **session);
void lsStreamSkip(LsStream *stream);
int lsStreamOpenUrl(LsStream *stream, const char *url, int variant, int mode, SceUInt16 flags,
	struct LsSession **session);
int lsStreamEndSession(LsStream *stream, struct LsSession *session);
int lsStreamSetBandwidth(LsStream *stream, int bandwidth);
int lsStreamSetTimeShift(LsStream *stream, int enable);
int lsStreamGetTimeShift(LsStream *stream);
int lsStreamDisableVariant(LsStream *stream, SceUInt32 variant);
int lsStreamEnableVariant(LsStream *stream, SceUInt32 variant);
int lsStreamSetQuery(LsStream *stream, int index, const char *query);
char lsStreamExists(const LsStream *stream);
int lsStreamGetBufferedSegments(LsStream *stream, int *segments);
int lsStreamIsActive(LsStream *stream, char *active);
int lsStreamGetDiscontinuity(LsStream *stream, char *discontinuity);
int lsStreamGetWaitTime(LsStream *stream, SceUInt64 *time);
int lsStreamIsIdle(LsStream *stream, char *idle);
int lsStreamGetSession(LsStream *stream, struct LsSession **session);
int lsStreamGetProgramId(LsStream *stream, int *id);
int lsStreamGetProgramCount(LsStream *stream, SceUInt32 *count);
int lsStreamGetProgramIds(LsStream *stream, int *ids, SceSize size);
int lsStreamGetVariantCount(LsStream *stream, SceUInt32 *count);
int lsStreamGetVariant(LsStream *stream, int *variant);
int lsStreamIsVariantDisabled(LsStream *stream, SceUInt32 variant, char *disabled);
int lsStreamGetVariantBandwidth(LsStream *stream, int variant, SceUInt32 *kbps);
int lsStreamGetBandwidthShare(LsStream *stream, int variant, int *share);
int lsStreamGetBandwidthRank(LsStream *stream, int variant, int *rank);
int lsStreamGetVariantBandwidths(LsStream *stream, SceUInt32 *kbps, SceSize size);
int lsStreamGetTargetDuration(LsStream *stream, SceUInt32 *duration);
int lsStreamGetSegmentCount(LsStream *stream, SceUInt32 *count);
int lsStreamGetFirstNumber(LsStream *stream, int *number);
int lsStreamGetLastNumber(LsStream *stream, int *number);
int lsStreamGetFirstPts(LsStream *stream, SceInt64 *pts);
int lsStreamGetStartTime(LsStream *stream, SceUInt64 *time);
int lsStreamDescribeSegment(LsStream *stream, int number, char flags, LsStreamSegment *segment, SceSize *size);
int lsStreamGetQuery(LsStream *stream, int index, void *buffer, SceSize *size);
int lsStreamGetLastError(LsStream *stream, int *error);
int lsStreamGetDateTime(LsStream *stream, int number, char *text, SceSize size);
int lsStreamFindTime(LsStream *stream, int time, int *start, int *number, int *sequence, char extrapolate);
int lsStreamGetSpeed(LsStream *stream, int *speed);
int lsStreamFinishClose(LsStream *stream);
void lsStreamClose(LsStream *stream);
int lsStreamThread(void *arg);
int lsStreamRunQueue(LsStream *stream);
void lsStreamPause(LsStream *stream);
void lsStreamResume(LsStream *stream);
void lsStreamRequestStart(LsStream *stream, int variant, int mode);
void lsStreamRequestSeek(LsStream *stream, int target);
void lsStreamRequestSeekLive(LsStream *stream, int target);
void lsStreamNotify(LsPlayer *player, LsStream *stream, struct LsSession *session, int variant, int value, void *data);
void lsStreamRequestPlay(LsStream *stream, int speed, int direction, int variant, int mode);
int lsStreamSetLocal(LsStream *stream, char local);

/* ls_cache.cpp */
void lsStreamReleaseCache(LsStream *stream);
int lsStreamUnderrunOver(LsStream *stream);

/* ls_buffer.cpp */
#define LS_BUFFER_ERROR_NO_SPAN		((int)0x80100000)	/* nothing was written yet */
#define LS_BUFFER_ERROR_ABORTED		((int)0x80100001)
#define LS_BUFFER_ERROR_NO_SPACE	((int)0x80100002)
#define LS_BUFFER_ERROR_EMPTY		((int)0x80100003)	/* no data to read yet */
#define LS_BUFFER_ERROR_BUSY		((int)0x80100004)
#define LS_BUFFER_ERROR_NOT_PENDING	((int)0x80100005)	/* no read or write is under way */
#define LS_BUFFER_ERROR_TOO_SMALL	((int)0x80100007)
#define LS_BUFFER_ERROR_NO_KEEP		((int)0x80100009)	/* the stream keeps no played data */
#define LS_BUFFER_ERROR_NOT_KEPT	((int)0x8010000A)
#define LS_BUFFER_ERROR_NOT_DATA	((int)0x8010000B)	/* the span holds no data packets */
#define LS_BUFFER_ERROR_NOT_FOUND	((int)0x8010000C)

/* A read's LsSegmentInfo flags: bits 0 and 1 tell where in its span the read is. */
#define LS_READ_INFO_SPAN_START		0x01
#define LS_READ_INFO_SPAN_END		0x02

/* The PTS range lsStreamGetPcrIndex reports. */
typedef struct LsPtsRange {
	SceInt64 first;
	SceInt64 last;
	SceInt64 time;			/* last - first, plus the session's PTS offset */
} LsPtsRange;

int lsStreamBufferNextReadSpan(LsStream *stream, char reset);
int lsStreamBufferSeekKept(LsStream *stream, int time, int mode, SceUInt32 *start);
int lsStreamSeekKept(LsStream *stream, int time, int mode, SceUInt32 *start);
int lsStreamBufferReset(LsStream *stream);
int lsStreamBufferInit(LsStream *stream);
int lsStreamBufferRewindSpan(LsStream *stream);
int lsStreamBufferNextSpan(LsStream *stream);
int lsStreamBufferAbort(LsStream *stream);
int lsStreamBufferBeginWrite(LsStream *stream, struct LsSession *session, SceSize size, char **start, SceSize *available);
int lsStreamBufferEndWrite(LsStream *stream, struct LsSession *session, SceSize written, char paced);
int lsStreamBufferWaitSpace(LsStream *stream, struct LsSession *session, SceUInt32 timeoutMs);
void lsStreamBufferDropKept(LsStream *stream);
int lsStreamPeekRead(LsStream *stream, LsSegmentInfo *info);
int lsStreamBufferBeginRead(LsStream *stream, SceSize size, char **start, LsSegmentInfo *info, SceSize *available);
int lsStreamBeginRead(LsStream *stream, SceSize size, char **start, LsSegmentInfo *info, SceSize *available);
int lsStreamBufferEndRead(LsStream *stream);
int lsStreamEndRead(LsStream *stream);
int lsStreamRead(LsStream *stream, void *buffer, SceSize size, LsSegmentInfo *info, SceSize *read);
int lsStreamBufferWaitData(LsStream *stream);
int lsStreamWaitData(LsStream *stream);
int lsStreamGetSegmentPosition(LsStream *stream, SceUInt64 *position);
int lsStreamGetRecordedBytes(LsStream *stream, SceUInt64 *bytes);
int lsStreamGetSegmentNumber(LsStream *stream, int *number);
int lsStreamGetSegmentSequence(LsStream *stream, int *sequence);
int lsStreamGetDateTime(LsStream *stream, char *text, SceSize size);
int lsStreamGetBufferPercent(LsStream *stream, float *percent);
int lsStreamSetKeepTime(LsStream *stream, SceUInt32 time);
int lsStreamGetKeptStartTime(LsStream *stream, SceUInt32 time, SceUInt32 *start);
int lsStreamGetProgramTables(LsStream *stream, void *pat, SceSize *patSize, void *pmt, SceSize *pmtSize);
int lsStreamGetPcrIndex(LsStream *stream, LsPtsRange *range, struct LsPtsEntry *entries, SceUInt32 count, SceUInt32 *needed);
int lsStreamSetPlayTime(LsStream *stream, SceUInt32 time);
int lsStreamSetStalled(LsStream *stream, char stalled);
int lsStreamSeekSegment(LsStream *stream, int number, char bySequence);
int lsStreamBufferCancelRead(LsStream *stream);
int lsStreamReadData(LsStream *stream, char *buffer, SceSize size, SceSize *read, char *name, char *type);

/* ls_globals.cpp */
int lsReportError(int error, LsPlayer *player, LsStream *stream, struct LsSession *session);
void lsReportEvent(int event, LsPlayer *player, LsStream *stream, struct LsSession *session);

#endif
