/*
 * The stream library's sessions: one transfer of an HLS stream for an LsStream, from the playlist
 * through the segments' download, decryption and transport-stream checks to the data the player
 * reads, with the session's statistics and the information lsGetSessionInfo copies out.
 *
 * Sony's binary keeps no names for this library; every type, field and function name here is
 * ours. The fields the transfer code and the statistics use are named from their users (most
 * from one or two functions); treat the names of the timing and transport-stream fields as
 * provisional until those functions are written.
 */
#ifndef LS_SESSION_H
#define LS_SESSION_H

#include <scetypes.h>
#include "ls_globals.h"
#include "ls_m3u8.h"
#include "ls_stream.h"

/* Transfer statistics, kept per transport and per host. */
typedef struct LsIoStats {
	SceUInt32 opens;
	SceUInt32 openFailures;
	SceUInt32 openErrors[7];	/* by the plugin's error: -7, -9, -10, -14, -18, -21 and -23 */
	SceUInt32 lengthFailures;
	SceUInt32 lengthsUnknown;	/* chunked transfers */
	SceUInt32 emptyFiles;
	SceUInt32 reads;
	SceUInt32 readFailures;
	SceUInt32 readTimeouts;
	SceUInt32 emptyReads;
	SceUInt32 requestMinimum;	/* bytes asked for by one read */
	SceUInt32 requestMaximum;
	SceUInt32 requestAverage;
	SceUInt32 readMaximum;		/* bytes one read returned */
	SceUInt32 readAverage;
	float rateMinimum;		/* kbit/s of one read */
	float rateMaximum;
	float rateAverage;
} LsIoStats;

/* An I/O plugin registered for a URL scheme. */
struct LsIoNode : LsListNode {
	const LsHttpPlugin *plugin;
	SceUInt64 lastReadTime;		/* microseconds */
	SceUInt64 lastReadSize;
	SceUInt64 totalReadTime;
	SceUInt64 totalReadSize;
	LsIoStats stats;
};

/* The statistics of one host a session reached, kept when the session counts hosts. */
typedef struct LsHost {
	LsIoStats stats;
	char *name;			/* the scheme and host part of the URL */
	SceUInt32 hookRequests;		/* through a request hook, for playlists and keys */
	SceUInt32 hookFailures;
	SceUInt32 hookErrors;		/* the hook's error made a generic one */
	SceUInt32 hookBadStatus;	/* 0x80010022 */
	SceUInt32 hookNotFound;		/* 0x8001001A */
	SceUInt32 hookForbidden;	/* 0x80010017 and 0x80010018 */
	SceUInt32 hookTimeouts;		/* 0x8001001D */
	SceUInt32 hookAborted;		/* 0x80010013 */
	SceUInt32 hookRefused;		/* 0x80010021 */
	float hookRateMinimum;		/* kbit/s of one hook request */
	float hookRateMaximum;
	float hookRateAverage;
	struct LsHost *next;
	char data[] __attribute__((aligned(4)));
} LsHost;

/* The statistics of one host keys came from (names ours). */
typedef struct LsKeyHost {
	LsIoStats stats;
	char *name;			/* the scheme and host part of the URL */
	SceUInt32 hookRequests;		/* through a request hook */
	SceUInt32 hookFailures;
	SceUInt32 hookErrors;
	SceUInt32 hookBadStatus;
	SceUInt32 hookNotFound;
	SceUInt32 hookForbidden;
	SceUInt32 hookTimeouts;
	SceUInt32 hookAborted;
	SceUInt32 hookRefused;
	float hookRateMinimum;
	float hookRateMaximum;
	float hookRateAverage;
	struct LsKeyHost *next;
	int firstSegment;		/* the segment number it was first reached for */
	char data[] __attribute__((aligned(4)));
} LsKeyHost;

/* The statistics of one host segments came from (names ours). */
typedef struct LsSegmentHost {
	LsIoStats stats;
	char *name;			/* the scheme and host part of the URL */
	struct LsSegmentHost *next;
	int firstSegment;		/* the segment number it was first reached for */
	char data[] __attribute__((aligned(4)));
} LsSegmentHost;

/* What a session reports through lsGetSessionInfo. */
typedef struct LsSessionInfo {
	int variant;			/* the variant being read */
	int segmentNumber;		/* of the segment being read */
	SceUInt32 segmentSize;		/* of the last segment opened through a transport */
	int segmentCount;
	float bufferedSeconds;
	float lastRate;			/* kbit/s */
	float sessionRate;
	float segmentRate;
	SceUInt32 retryWaits;		/* waits before retrying a segment */
	int openError;			/* with the plugin's error of the same failure */
	int openPluginError;
	int lengthError;
	int lengthPluginError;
	SceUInt32 stalls;
	int readError;
	int readPluginError;
	int segmentError;
	int segmentPluginError;
	int parseError;
	int decryptError;
	SceInt64 firstVideoPts;		/* the last segment read: its video PTS range */
	SceInt64 lastVideoPts;
	SceInt64 firstPts;		/* and its whole PTS range */
	SceInt64 lastPts;
	float videoDuration;		/* milliseconds, of its video */
	SceUInt32 keyFrames;		/* lsSessionIndexPackets' counts */
	SceUInt32 keyFramePackets;	/* the most packets from a scan's first key frame to its next */
	SceUInt32 audioPesPackets;	/* the most packets from a scan's first audio PES to its next */
	SceUInt32 headerlessKeyFrames;	/* IDR slices without an SPS and a PPS before them */
	SceUInt32 otherPackets;		/* packets of PIDs not followed */
	SceUInt32 unsyncedPackets;
	float seekStartOffset;		/* milliseconds the matched switch started after the old variant's first PTS */
	float seekEndOffset;		/* and its key frame after the old variant's last PTS */
	int seekRetries;		/* the segments the matched switch moved by */
	SceUInt32 resyncs;
	SceUInt32 restarts;
} LsSessionInfo;

/* The parameters the cache thread opens a recording with. */
typedef struct LsRecordParam {
	int type;			/* LS_RECORD_TYPE_* */
	int flags;			/* nothing in this build sets it */
	int startTime;			/* milliseconds, of the segment in the playlist */
	int reservedTime;			/* always 0 */
	const char *url;
	int keyMethod;			/* 0: the data is recorded decrypted */
	const void *key;
	const void *iv;
	int discontinuity;
	int bandwidth;			/* the variant's */
	int sequence;			/* the media sequence, or the recorded index in a timeshift */
	int duration;			/* milliseconds */
	int dateTime;			/* always 0 */
	SceUInt32 reserved[5];		/* nothing in this build touches them */
} LsRecordParam;

#define LS_RECORD_TYPE_SEGMENT	4

/* A PTS with the stream position of the packet that carried it. */
typedef struct LsPtsEntry {
	SceInt64 pts;
	SceUInt32 packet;		/* in the segment, or in its recorded file */
	SceUInt16 size;
	SceUInt16 flags;		/* LS_PTS_ENTRY_* */
} LsPtsEntry;

#define LS_PTS_ENTRY_AUDIO		0x0001	/* an audio PES */
#define LS_PTS_ENTRY_KEY		0x0002	/* a key frame, which may go into a recorded segment's index */

#define LS_SESSION_PTS_ENTRIES		2048
#define LS_SESSION_PTS_TABLES		4	/* after the session, before its read buffer */
#define LS_SESSION_VARIANTS		32	/* the variants a session tracks per program */
#define LS_SESSION_QUERIES		4
#define LS_SESSION_MODE_EXACT		1	/* start at the time asked for, not its segment */
#define LS_SESSION_SEEK_RESTART		1	/* the switch restarts the new variant's playlist */
#define LS_SESSION_SEEK_MATCH		2	/* the new variant is read for the PTS range the old one played */
#define LS_SESSION_SEEK_KEY		3	/* the new variant is read up to the key frame at the old PTS */
#define LS_SESSION_SEEK_PCR		4	/* the seek waits for the PCR index */
#define LS_SESSION_SEEK_READ_SIZE	(384 * LS_TS_PACKET_SIZE)	/* the reads while matching */
#define LS_SESSION_QUERY_SHARED		0	/* also for playlists with LS_SESSION_FLAG_QUERY_PLAYLIST */
#define LS_SESSION_QUERY_PLAYLIST	1
#define LS_SESSION_QUERY_KEY		2	/* appended to key URLs; else the segment or shared query, by the flags */
#define LS_SESSION_QUERY_SEGMENT	3	/* appended to segment URLs without a query; else the same */
#define LS_SESSION_ERROR_STALLED	(-12)	/* nothing delivered for the stall timeout */
#define LS_TS_PACKET_SIZE		188

/*
 * The conversion of a packed audio segment (ID3 tags, the first with Apple's PRIV timestamp, then
 * ADTS frames) to a transport stream, kept between reads.
 */
typedef struct LsPackedAudio {
	SceInt64 pts;			/* 90 kHz, of the next PES */
	double frameDuration;		/* microseconds, of the frames gathered for the next PES */
	const SceUInt8 *metadata;	/* the ID3 APIC frame still to send */
	SceUInt32 metadataLeft;		/* its bytes still to send */
	SceUInt32 metadataHeader;	/* the bytes before the picture */
	SceUInt32 metadataCrc;		/* of the picture */
	char state;			/* LS_PACKED_AUDIO_STATE_* */
	char timestampFound;
	char syncFound;			/* an ADTS frame was found */
} LsPackedAudio;

#define LS_PACKED_AUDIO_STATE_START	0
#define LS_PACKED_AUDIO_STATE_TIMESTAMP	1	/* looking for the timestamp */
#define LS_PACKED_AUDIO_STATE_METADATA	2	/* sending the picture */
#define LS_PACKED_AUDIO_STATE_FIRST	3	/* looking for the first frame */
#define LS_PACKED_AUDIO_STATE_TABLES	4	/* sending the PAT, PMT and first PES */
#define LS_PACKED_AUDIO_STATE_FRAMES	5

#define LS_PRIV_COMPARE_SIZE		54	/* of s_privTimestamp, the frame's size and flags not compared */

/* Where the timestamp search stopped when a read ended inside it. */
typedef struct LsPackedAudioStatus {
	int error;			/* LS_ERROR_AUDIO_INCOMPLETE while incomplete */
	SceUInt32 privLeft;		/* of the PRIV frame's header still to compare */
	SceUInt32 skip;			/* of the ID3 tag still to skip */
} LsPackedAudioStatus;

/* A recording session's index of a recorded segment: its PTS range, the PAT and PMT to start it
 * with, and its entries (LsRecordIndexEntry), freed with the segment. */
typedef struct LsRecordIndex {
	SceUInt64 firstPts;
	SceUInt64 lastPts;
	SceUInt64 duration;
	SceUInt32 entryCount;
	int bandwidth;			/* kbit/s, of the variant recorded */
	int number;			/* the recorded segment's */
	int sequence;
	SceUInt8 pat[LS_TS_PACKET_SIZE];
	SceUInt8 pmt[LS_TS_PACKET_SIZE];
	LsPtsEntry entries[];
} LsRecordIndex;


/* Session flags (from the stream's open call). */
#define LS_SESSION_STATE_IDLE		0
#define LS_SESSION_STATE_START		1	/* to open the playlist and its first segment */
#define LS_SESSION_STATE_PLAY		2

#define LS_SESSION_READ_MAX	(512 * LS_TS_PACKET_SIZE)	/* the most one read asks a transport for */

#define LS_SESSION_FLAG_QUERY_PLAYLIST	0x00000002	/* append the stream's queries to key URLs */
#define LS_SESSION_FLAG_QUERY_SEGMENT	0x00000004
#define LS_SESSION_FLAG_LOCAL		0x00000008
#define LS_SESSION_FLAG_COUNT_HOSTS	0x00000010
#define LS_SESSION_FLAG_SPLIT_SEGMENTS	0x00000020	/* no segment is read as continuing the one before */
#define LS_SESSION_FLAG_NO_CACHE	0x00000040
#define LS_SESSION_FLAG_TIMESHIFT	0x00000080	/* records the segments played into the cache with a PTS index */
#define LS_SESSION_FLAG_RECORDING	0x00000100
#define LS_SESSION_FLAG_WAIT_RELOAD	0x00000800	/* a live playlist without new segments is waited for past the deadline */
#define LS_SESSION_FLAG_SPLIT_CATCH_UP	0x00001000	/* the same while catching up with a live playlist */
#define LS_SESSION_FLAG_LIVE_EDGE	0x00002000	/* a live start one segment nearer the end */
/* What a session is asked to do next. */
#define LS_SESSION_REQUEST_START	1
#define LS_SESSION_REQUEST_SEEK		2
#define LS_SESSION_REQUEST_SEEK_LIVE	3

#define LS_SESSION_FLAG_UNALIGNED	0x00000200	/* segments are not cut on packet boundaries */

typedef struct LsSession {
	/* the session thread's timing, microseconds */
	SceUInt64 stallTime;
	SceUInt64 callbackTime;		/* in the error and event callbacks */
	SceUInt64 recordTime;		/* in the recording calls */
	SceUInt64 readTime;		/* microseconds spent reading, less the waits */
	SceUInt64 deliverTime;
	SceUInt64 loopTime;		/* when the session thread last ran */
	SceUInt64 parseTime;
	SceUInt64 decryptTime;
	SceUInt64 idleTime;
	SceUInt64 copyTime;
	SceUInt64 seekTime;
	SceUInt64 switchTime;		/* when the variant last changed */
	SceUInt64 receiveTime;		/* microseconds the current segment took */
	SceUInt64 startTime;
	SceInt64 firstPts;		/* -1 before */
	SceInt64 lastPts;
	/* the segment being read, bytes */
	SceUInt64 writePosition;
	SceUInt64 segmentPosition;
	SceUInt64 segmentSize;
	SceUInt64 recordStart;
	SceUInt64 recordPosition;
	SceUInt64 recordWritten;
	SceUInt64 segmentOffset;
	SceUInt64 segmentLength;
	SceUInt64 segmentEnd;
	SceUInt64 deliveredPosition;
	SceUInt64 openPosition;		/* where the segment was opened, 0 at its start */
	SceInt64 framePts;		/* the video frame being indexed; -1: none */
	LsPtsEntry *frameEntry;		/* its index entry, which counts its packets */
	char keyFrameSeen;
	char keyFrame;			/* the frame has an IDR slice after an SPS and a PPS */
	char sliceSeen;			/* the frame's NAL units seen so far */
	char spsSeen;
	char ppsSeen;
	char audSeen;
	int deliverMode;
	/* the PTS bookkeeping of the transport streams, -1 before */
	SceInt64 videoPts;
	SceInt64 audioPts;
	SceInt64 deliveredPts;
	SceInt64 segmentFirstPts;
	SceInt64 segmentLastPts;
	SceInt64 segmentFirstVideoPts;
	SceInt64 segmentLastVideoPts;
	SceInt64 previousSegmentFirstPts;	/* of the segment before, kept for its recording */
	SceInt64 previousSegmentLastPts;
	SceInt64 previousFirstPts;
	SceInt64 previousLastPts;
	SceInt64 previousFirstVideoPts;
	SceInt64 previousLastVideoPts;
	SceInt64 firstVideoPts;
	SceInt64 firstAudioPts;
	SceInt64 lastVideoPts;
	SceInt64 lastAudioPts;
	SceInt64 videoDts;
	SceInt64 audioDts;
	SceInt64 seekPts;
	SceInt64 seekVideoPts;
	SceInt64 syncPts;
	SceInt64 syncVideoPts;
	SceInt64 syncAudioPts;
	SceInt64 pcrBase;
	SceInt64 pcrPts;
	SceInt64 pcr;
	SceInt64 pcrPosition;
	SceInt64 deliveredVideoPts;
	SceInt64 deliveredAudioPts;
	SceInt64 outputPts;
	SceInt64 outputVideoPts;
	SceInt64 outputAudioPts;
	SceUInt64 seekWindow;		/* 90 kHz, how near a PCR entry places a seek; 0: a second */
	SceUInt64 ptsOffset;		/* the shortest step between audio PES, 90 kHz */
	SceInt64 segmentPtsOffset;
	SceUInt64 videoPtsBase;		/* and between video PES */
	SceInt64 previousPtsBase;
	SceInt64 firstPcr;
	SceUInt64 videoPosition;	/* bytes, whole packets */
	SceUInt64 audioPosition;
	SceInt64 videoKeyPts;
	SceUInt64 videoKeyPosition;
	SceUInt64 audioKeyPosition;
	SceUInt32 videoPacketBytes;
	SceUInt32 audioPacketBytes;
	SceUInt64 seekOffset;
	SceUInt64 seekTarget;		/* 90 kHz */
	SceInt64 videoLimitPts;
	SceInt64 audioLimitPts;
	SceUInt64 lastReadTime;
	SceUInt64 switchDuration;	/* microseconds the last variant switch took */
	SceUInt64 nextSegmentTime;	/* when the next segment is due, microseconds */
	SceInt64 trickPts;		/* of the index entry a trick play starts at */
	SceUInt64 trickPosition;	/* its packet's offset in the segment */
	struct LsSession *streamPrev;	/* in the stream's queue */
	struct LsSession *streamNext;
	LsStream *stream;
	/* hosts reached, by what was fetched (LS_SESSION_FLAG_COUNT_HOSTS) */
	LsHost *playlistHostHead;
	LsHost *playlistHostTail;
	LsKeyHost *keyHostHead;
	LsKeyHost *keyHostTail;
	LsSegmentHost *segmentHostHead;
	LsSegmentHost *segmentHostTail;
	LsSegmentHost *segmentHost;	/* of the segment being read */
	LsSessionInfo info;
	char *url;
	char *queries[LS_SESSION_QUERIES];	/* appended to key URLs, by the flags */
	SceSize queryLengths[LS_SESSION_QUERIES];	/* with the terminator */
	char hasQuery[LS_SESSION_QUERIES];
	SceUInt32 segmentBytes;
	SceUInt32 lastReadRate;
	SceUInt32 lastReadSize;
	SceUInt32 decryptSkip;		/* leading bytes of the next decrypted block already delivered */
	int startPosition;		/* milliseconds to start at, negative: the playlist's default */
	int state;			/* LS_SESSION_STATE_* */
	int requestedVariant;
	int requestTarget;		/* for LS_SESSION_REQUEST_SEEK and _SEEK_LIVE */
	int mode;
	SceUInt32 flags;		/* LS_SESSION_FLAG_* */
	SceUInt32 deliveredTime;	/* milliseconds of media delivered to the stream */
	SceUInt32 targetDuration;	/* seconds, of the current variant */
	SceUInt32 duration;		/* milliseconds, of the playlist's segments */
	SceUInt32 safeDuration;		/* of those a live stream can still start in */
	struct LsPlaylist *playlist;
	int programCount;
	int pendingProgram;
	/* the programs of the playlist, and per program its variants (the stream's variant calls) */
	int *programIds;
	SceUInt32 listedPrograms;
	SceUInt32 *variantMasks;	/* per program, variant n's bit set by lsStreamDisableVariant */
	int **variantBandwidths;	/* per program, its variants' bandwidths in bit/s (the magnitude) */
	SceUInt32 *variantCounts;
	const char *heldData;		/* a block held back while the old variant ends with LS_FLAG_PTS_SWITCH */
	SceSize heldSize;
	int previousSequence;
	int previousBandwidth;
	SceUInt32 variantBandwidth;	/* kbit/s, of the variant playing */
	SceUInt32 switchBandwidth;	/* kbit/s, of the variant switched to */
	int variantIndex;		/* of the program's variants, the one playing */
	int previousVariant;		/* before the last variant selection */
	int switchVariant;		/* the variant to switch to; variantIndex when none */
	SceUInt32 programIndex;		/* into the per-program lists; 0 when past their end */
	int failoverVariant;		/* the variant lsSessionFailOver tries next */
	int failoverDirection;		/* 1: up the program's variants, -1: down, 0: not chosen yet */
	int failoverTries;		/* variants left to try */
	int failoverCount;		/* failovers since the start */
	/* per variant of the program: what the last playlist listener call reported */
	int variantFirstSequences[LS_SESSION_VARIANTS];
	int variantSequences[LS_SESSION_VARIANTS];	/* of the segment to start from */
	int variantFirstNumbers[LS_SESSION_VARIANTS];
	int variantNumbers[LS_SESSION_VARIANTS];	/* of the segment to start from */
	int variantLastNumbers[LS_SESSION_VARIANTS];
	SceUInt32 variantCounters[LS_SESSION_VARIANTS];	/* reset to 0x80808080 */
	int currentSequence;
	int currentNumber;
	int segmentNumber;
	int segmentSequence;
	int switchSegment;
	int segmentIndex;
	int underrunNumber;		/* the segment a reader underrun started at, -1: none */
	int seekOriginSequence;		/* where the seek started: the sequence and the variant */
	int seekOriginVariant;
	int seekOriginPrevious;		/* previousVariant when the seek started */
	SceUInt32 variantSegments;	/* played since the variant was switched to */
	void *cacheEntry;
	void *recordHandle;
	int recordError;
	struct LsIoNode *io;		/* the segment transfer */
	LsHttpHandle *handle;
	const LsCryptoNode *crypto;
	int cryptoHandle;
	LsSegmentInfo segmentInfo;	/* the current segment's, for the buffer spans */
	LsRecordParam recordParam;
	void *keyRecordHandle;
	int keyRecordError;
	const struct LsRecordIndex *recordIndex;	/* of the recorded segment being played */
	int recordOpen;
	LsRecordParam keyRecordParam;
	struct LsIoNode *keyIo;		/* the key transfer */
	LsHttpHandle *keyHandle;
	int indexCount;
	SceUInt32 indexDropped;
	SceUInt32 indexSkipped;
	int audioOverhead;		/* what converting packed audio added to the segment's bytes */
	SceUInt32 metadataSize;		/* of the ID3 picture sent ahead of a packed audio segment */
	SceUInt32 metadataBytes;	/* of the transport packets carrying it */
	SceUInt32 metadataCrc;		/* of the last picture sent, to send each one once; -1 for none */
	/* PTS tables, LS_SESSION_PTS_ENTRIES each, after the session */
	LsPtsEntry *pcrIndex;
	LsPtsEntry *videoIndex;
	SceUInt32 pcrIndexCount;
	SceUInt32 videoIndexRead;
	SceUInt32 videoIndexWrite;
	SceUInt32 videoIndexCount;
	SceUInt32 recordPacketStart;
	SceUInt32 recordPacketEnd;
	SceUInt32 recordPacketBase;
	LsPtsEntry *audioIndex;
	LsPtsEntry *previousIndex;
	SceUInt32 audioIndexCount;
	SceUInt32 previousIndexCount;
	SceUInt32 indexReserved;	/* nothing in this build touches it */
	SceUInt32 indexCapacity;	/* LS_SESSION_PTS_ENTRIES */
	SceUInt32 indexFlags;		/* nothing in this build touches it */
	int speed;			/* percent; 0 and 100 play at normal speed */
	int direction;
	SceUInt32 trickSize;
	int trickTime;			/* where the trick play starts; negative: at the start position */
	SceUInt32 stallCount;		/* the reader stalled */
	SceUInt32 slowCount;		/* measurements in a row below the variant's bandwidth */
	int lastPluginError;		/* of the last plugin call that failed */
	int retries;
	int retryErrors;
	int retryTimeouts;
	int switchSequence;		/* the sequence number the last switch started from */
	int segmentStart;		/* milliseconds, of the segment before the current one */
	SceUInt32 segmentDuration;	/* milliseconds */
	SceUInt32 nextDuration;		/* of the segment after it */
	SceUInt32 segmentCountTotal;
	int fatalError;
	SceSize ivSize;			/* of iv, 0 when the segments have none */
	SceSize keySize;		/* of key, 0 before it is known */
	int keyPending;			/* nothing in this build touches it */
	LsPackedAudio audioConverter;
	LsPackedAudioStatus audioStatus;
	SceUInt16 videoType;		/* the PMT's stream type of the video */
	SceUInt16 videoPid;		/* 0xFFFF before the PMT gives it */
	SceUInt16 audioPid;
	SceUInt16 pmtPid;
	SceUInt16 previousVideoPid;	/* the PIDs of the segment before */
	SceUInt16 previousAudioPid;
	SceUInt16 previousPmtPid;
	SceUInt8 iv[LS_M3U8_IV_SIZE];	/* the playlist's IV of the segment */
	SceUInt8 ivSpare[4];		/* nothing in this build touches it */
	SceUInt8 nextIv[LS_M3U8_IV_SIZE];	/* the IV the next decryption continues from */
	SceUInt8 ivState[4];		/* nothing in this build touches it */
	SceUInt8 key[LS_KEY_SIZE];
	SceUInt8 keyState[6];		/* nothing in this build touches it */
	char *readBuffer;		/* g_lsGlobals.readBufferSize bytes, after the PTS tables */
	SceSize readBufferSize;
	SceUInt8 pat[LS_TS_PACKET_SIZE];
	SceUInt8 pmt[LS_TS_PACKET_SIZE];
	SceUInt8 previousPat[LS_TS_PACKET_SIZE];
	SceUInt8 previousPmt[LS_TS_PACKET_SIZE];
	char abort;			/* the session is being closed */
	char request;			/* LS_SESSION_REQUEST_*, 0: none */
	char live;			/* the playlist has no end tag */
	char numberJumped;		/* the playlist skipped segment numbers */
	char reset;
	char started;
	char paused;
	char endOfStream;
	char cacheAllowed;		/* the playlist allows caching its segments and keys */
	char switching;
	char seekState;			/* LS_SESSION_SEEK_*, 0: none */
	char seeking;
	char segmentDone;
	char variantDone;
	char loadPending;
	char seekStep;			/* -1 or 1: the matching switch last moved a segment back or on */
	SceUInt8 seekRetries;		/* the segments it moved by, at most 5 */
	char patSaved;			/* pat holds the last PAT packet */
	char pmtSaved;
	char previousPatSaved;
	char previousPmtSaved;
	char resyncPending;
	char pcrFound;
	char repositioned;		/* restarts from a set number, with the restart threshold */
	char syncDone;
	char packedAudio;		/* the segments are ADTS audio with ID3 timestamps, converted to TS */
	char metadataSent;
	char switchedUp;		/* the last check picked a higher variant */
	char switchedDown;		/* ... or a lower one */
	char failingOver;		/* lsSessionFailOver is trying other variants */
	char catchingUp;
	char failoverExhausted;	/* every variant was tried */
	char segmentRead;
	char recordFailed;
	char segmentOpen;
	char recording;
	char keyRecorded;
	char draining;
	char data[] __attribute__((aligned(8)));
} LsSession;

/* ls_io.cpp */
int lsIoOpen(LsSession *session, struct LsIoNode *io, const char *url, SceUInt64 offset, SceUInt32 timeoutMs,
	LsHttpHandle **handle, LsIoStats *stats);
int lsIoGetLength(LsSession *session, struct LsIoNode *io, LsHttpHandle *handle, SceUInt64 *length,
	LsIoStats *stats);
int lsIoRead(LsSession *session, struct LsIoNode *io, LsHttpHandle *handle, void *buffer, SceUInt32 size,
	SceUInt32 timeoutMs, SceUInt32 *readSize, LsIoStats *stats);
int lsIoGetFile(LsSession *session, const char *url, char **buffer, SceUInt32 *size, SceUInt32 maxSize,
	LsIoStats *stats, struct LsIoNode **io, LsHttpHandle **handle);
void lsSessionClearKey(LsSession *session);
void lsSessionResetKey(LsSession *session);
int lsSessionLoadKey(LsSession *session, const char *url, const char *method, const SceUInt8 *iv, SceSize ivSize);
int lsSessionSetIv(LsSession *session, const SceUInt8 *iv, SceSize size);
void lsSessionCloseCrypto(LsSession *session);

/* ls_segment.cpp */
int lsSessionCloseSegment(LsSession *session, char keep, char truncate);
int lsSessionRemoveRecorded(LsSession *session, const char *url, int number);
void lsSessionClearResume(LsSession *session, char keepPids);
void lsSessionIndexPackets(LsSession *session, SceUInt8 *data, SceSize size, LsPtsEntry **ptsIndex,
	SceUInt32 *ptsCount, LsPtsEntry **keyIndex, SceUInt32 *keyCount, char keyOnly);
void lsPtsCopyIndex(LsPtsEntry *entries, SceUInt32 capacity, const LsPtsEntry *index, SceUInt32 count,
	char recordedOnly, SceUInt32 *copied);
int lsSessionRecordIndex(LsSession *session, const LsPtsEntry *entries, SceUInt32 count, SceInt64 firstPts,
	SceInt64 lastPts, SceInt64 base, const SceUInt8 *pat, const SceUInt8 *pmt, int bandwidth, int sequence);
int lsSessionRecordSegment(LsSession *session, char previous);
int lsSessionLoadSwitchVariant(LsSession *session, const int *bandwidths);

/* ls_session.cpp */
int lsSessionStart(int priority);
void lsSessionStopThread(void);
LsHost *lsSessionFindPlaylistHost(LsSession *session, const char *url);
LsKeyHost *lsSessionFindKeyHost(LsSession *session, const char *url);
LsSegmentHost *lsSessionFindSegmentHost(LsSession *session, const char *url);
void lsSessionInfoInit(LsSessionInfo *info);
int lsGetIoStats(const char *scheme, LsIoStats *stats);
int lsStreamGetStats(LsStream *stream, LsStreamStats *stats);
int lsStreamClearStats(LsStream *stream);
int lsStreamGetSessionInfo(LsStream *stream, LsSessionInfo *info);
int lsStreamGetPlaylistHostCount(LsStream *stream, SceUInt32 *count);
int lsStreamGetPlaylistHost(LsStream *stream, SceUInt32 index, LsHost **host);
int lsStreamGetKeyHostCount(LsStream *stream, SceUInt32 *count);
int lsStreamGetKeyHost(LsStream *stream, SceUInt32 index, LsKeyHost **host);
int lsStreamGetSegmentHostCount(LsStream *stream, SceUInt32 *count);
int lsStreamGetSegmentHost(LsStream *stream, SceUInt32 index, LsSegmentHost **host);
int lsStreamGetTransportInfo(LsStream *stream, void *info);
int lsSessionOpenRecord(LsSession *session, const SceUInt64 *position, const int *start, const SceUInt32 *duration);
void lsSessionWaitRecord(LsSession *session, const char *data, SceUInt32 size);
int lsSessionCloseRecord(LsSession *session);
int lsSessionTruncateRecord(LsSession *session, SceUInt64 length);
SceUInt32 lsRecordIndexFindTime(const LsRecordIndex *index, SceUInt32 seconds, SceInt64 *pts, SceUInt32 *size);
SceUInt64 lsRecordIndexFindAfter(const LsRecordIndex *index, SceInt64 pts, SceInt64 *found, SceUInt32 *size);
SceUInt64 lsRecordIndexFindBefore(const LsRecordIndex *index, SceInt64 pts, SceInt64 *found, SceUInt32 *size);
int lsSessionOpenSegment(LsSession *session, const char *url);
int lsSessionSeekSegment(LsSession *session, SceUInt64 offset);
int lsSessionReadSegment(LsSession *session, char *data, SceUInt32 size, SceUInt32 *read);
int lsSessionWriteRecord(LsSession *session, const char *data, SceUInt32 size, SceUInt64 position);
int lsSessionSeekData(LsSession *session, char *data, SceSize size, SceSize *kept);
int lsSessionSeekRecord(LsSession *session, SceUInt64 position);
void lsSessionSetRecordedDuration(LsSession *session);
int lsSessionFindRequestedProgram(const LsStream *stream, const LsSession *session, SceUInt32 *index);
LsPlaylist *lsSessionOpenPlaylist(LsSession *session, char first, const char *url, const char *abort);
int lsSessionStart(LsStream *stream, LsSession *session);
int lsSessionGetNextSegment(LsSession *session, char *url, SceSize urlSize, char live, SceUInt32 *wait);
int lsSessionCheckRequestedVariant(const LsStream *stream, const LsSession *session);
char lsSessionNextSegmentContinues(LsSession *session);
void lsSessionPlaylistListener(SceUInt32 programId, SceUInt32 variant, int bandwidth, int sequence, int number,
	int firstSequence, int firstNumber, int lastNumber, LsSession *session);
int lsSessionApplyQuery(LsSession *session, int index, char **url);
void lsSessionSetStartPosition(LsSession *session, int position);
void lsStreamFinishVariantSwitch(LsStream *stream, LsSession *session, SceUInt32 bandwidth);
int lsStreamSetProgram(LsStream *stream, int program);
int lsStreamSetVariant(LsStream *stream, int variant);
int lsStreamFindVariant(LsStream *stream, int variant, struct LsPlaylist **playlist, int *programId, int *index);
int lsStreamGetVariantUri(LsStream *stream, int variant, char *uri, SceSize *size);
int lsStreamGetVariantResolution(LsStream *stream, int variant, int *width, int *height);
int lsStreamGetVariantCodecs(LsStream *stream, int variant, char *codecs, SceSize *size);
void lsSessionFreeHosts(LsSession *session);

/* ls_transfer.cpp */
void lsSessionSetStartNumber(LsSession *session, int number, char fromSequence);
int lsSessionRequestStart(LsSession *session, int variant, int mode);
int lsSessionRequestSeek(LsSession *session, int target);
int lsSessionRequestSeekLive(LsSession *session, int target);
int lsSessionRequestPlay(LsSession *session, int speed, int direction, int variant, int mode);
char lsSessionExists(const LsSession *session);
int lsSessionSetQuery(LsSession *session, int index, const char *query);
LsSession *lsSessionCreate(LsStream *stream, const char *url, int variant, int mode, SceUInt32 flags);
void lsSessionCloseTransfers(LsSession *session, char all);
void lsSessionDestroy(LsSession *session);
void lsSessionReset(LsSession *session);
int lsSessionRun(LsStream *stream, LsSession *session);
void lsSessionAbort(LsSession *session);
SceUInt32 lsStreamClampBandwidth(const LsStream *stream, SceUInt32 bandwidth);
int lsSessionSelectVariantBelow(LsSession *session, SceUInt32 bandwidth);
int lsSessionEndSeek(LsSession *session, char success, char reload);
int lsSessionSwitchVariant(LsSession *session, char seek);
int lsSessionUpdateDuration(LsSession *session, char withSegment);
void lsSessionCancelSeek(LsSession *session, char reload);
int lsSessionDisableFailingVariant(LsSession *session, int variant);

/* ls_variant.cpp */
int lsSessionAdaptVariant(LsSession *session, SceUInt32 bandwidth, char jump, char hold, char seek);
SceUInt32 lsSessionVariantCount(const LsSession *session);
SceUInt32 lsSessionEnabledVariantCount(const LsSession *session, SceUInt32 limit);
SceUInt32 lsSessionVariantForBandwidth(const LsSession *session, SceUInt32 bandwidth);
SceUInt32 lsSessionVariantBandwidth(const LsSession *session, SceUInt32 variant);
char lsSessionIsLowestVariant(const LsSession *session);
void lsSessionClearCatchUp(LsSession *session);
char lsSessionAdaptsBandwidth(const LsSession *session);

/* ls_session_loop.cpp */
void lsSessionResetState(LsSession *session);
int lsSessionFailOver(LsSession *session, int error);
void lsSessionResetDemux(LsSession *session, char full);
SceUInt64 lsSessionReadTime(const LsSession *session);
SceUInt64 lsStreamMeasureBandwidth(LsStream *stream, LsSession *session);
SceUInt32 lsSessionTransferRate(const LsSession *session);
SceUInt32 lsSessionFindVariantBelow(const LsSession *session, SceUInt32 bandwidth, SceUInt32 *index);
void lsStreamLimitRate(const LsStream *stream, SceUInt32 *rate);
int lsSessionThrottle(LsStream *stream, LsSession *session);
SceUInt64 lsSessionTransferTime(const LsStream *stream, const LsSession *session);
void lsStreamSyncPlayTime(LsStream *stream, const LsSession *session, SceUInt64 now);
char lsStreamReadMissesDeadline(LsStream *stream, LsSession *session, SceUInt32 bandwidth, SceUInt32 duration,
	SceUInt32 size, SceUInt64 now, float margin);
int lsSessionWriteDemuxed(LsStream *stream, LsSession *session, const char **data, SceSize *size, char span);
int lsSessionWriteSegmentData(LsStream *stream, LsSession *session, const char **data, SceSize *size, char commit);
int lsSessionDeliverBlock(LsStream *stream, LsSession *session, const char *data, SceSize size, char last,
	char keepSpan);
int lsSessionProcessEncrypted(LsSession *session, char *data, SceSize size);
int lsSessionProcessData(LsSession *session, char *data, SceSize size);
int lsSessionPlay(LsStream *stream, LsSession *session);
int lsSessionWriteProgramTables(LsStream *stream, LsSession *session);
char lsSessionIsStalled(LsStream *stream, LsSession *session, SceUInt64 now, SceUInt32 timeout, int slack,
	char withStalls);
char lsSessionNextTrickSegment(LsStream *stream, LsSession *session);
int lsSessionOpenNextSegment(LsStream *stream, LsSession *session, char reload, char *done);
char lsSessionWaitWhilePaused(LsStream *stream, LsSession *session);
SceUInt32 lsSessionReadSize(LsStream *stream, LsSession *session, char *whole);
void lsSessionAlignReadSize(const LsStream *stream, const LsSession *session, SceUInt32 *size, char **buffer);

/* ls_packed_audio.cpp */
int lsSessionConvertPackedAudio(LsSession *session, const SceUInt8 *data, SceSize size, SceUInt8 *out,
	SceSize *written);

#endif
