/*
 * The stream library's M3U8 playlists: the list of loaded playlists under "lsM3U8Lock" and the
 * parse buffer (names ours).
 */
#include <kernel/processmgr.h>
#include "ls_globals.h"
#include "ls_mem.h"
#include "ls_m3u8.h"
#include "ls_session.h"
#include "ls_cache.h"

#define LS_M3U8_DIGITS_MAX	20	/* digits an integer value may have */
#define LS_M3U8_HEX_DIGITS_MAX	32	/* digits a hexadecimal value may have */
#define LS_M3U8_HOST_SLASHES	3	/* slashes before a URL's path: "scheme://host/" */

#define LS_M3U8_SEGMENT_SLOTS	64	/* per arena block */
#define LS_M3U8_DATE_TIME_SLOTS	32
#define LS_M3U8_KEY_SLOTS	16
#define LS_M3U8_URL_SLACK	32	/* the arena slots' URL room beyond the first URL */
#define LS_M3U8_KEY_URL_GAP	8	/* between the base URL and a key URI in the parse buffer */
#define LS_PLAYLIST_RETRY_LIMIT	3
#define LS_M3U8_VERSION_MAX	3	/* the protocol version the library reads */
#define LS_M3U8_DURATION_MAX	20	/* characters of an #EXTINF duration */
#define LS_M3U8_DURATION_SLACK	10000	/* milliseconds a duration may exceed the target duration by */
#define LS_M3U8_VALUE_MAX	16	/* characters of a numeric attribute value */
#define LS_M3U8_NUMBER_MAX	256	/* digits of a resolution's number */

/* Playlist flags (names ours). */
#define LS_PLAYLIST_DATE_TIMES	0x01	/* number the segments by their #EXT-X-PROGRAM-DATE-TIME */

/* An #EXT tag: its name after "#EXT", the name's length and its id. */
struct LsM3u8Tag {
	const char *name;
	SceSize length;
	int id;
};

struct LsPlaylist *g_lsPlaylistHead;
struct LsPlaylist *g_lsPlaylistTail;
LsMutex *g_lsM3u8Lock;
char *g_lsM3u8Buffer;
SceSize g_lsM3u8BufferSize;
char g_lsM3u8MediaTimes;
char g_lsM3u8MasterTimes;

static LsM3u8Tag s_lsM3u8Tags[] = {
	{"M3U", 3, LS_M3U8_TAG_M3U},
	{"-X-VERSION", 10, LS_M3U8_TAG_VERSION},
	{"INF", 3, LS_M3U8_TAG_INF},
	{"-X-TARGETDURATION", 17, LS_M3U8_TAG_TARGET_DURATION},
	{"-X-MEDIA-SEQUENCE", 17, LS_M3U8_TAG_MEDIA_SEQUENCE},
	{"-X-KEY", 6, LS_M3U8_TAG_KEY},
	{"-X-PROGRAM-DATE-TIME", 20, LS_M3U8_TAG_PROGRAM_DATE_TIME},
	{"-X-ENDLIST", 10, LS_M3U8_TAG_ENDLIST},
	{"-X-STREAM-INF", 13, LS_M3U8_TAG_STREAM_INF},
	{"-X-DISCONTINUITY", 16, LS_M3U8_TAG_DISCONTINUITY},
	{"-X-ALLOW-CACHE", 14, LS_M3U8_TAG_ALLOW_CACHE},
	{0, 0, LS_M3U8_TAG_NONE}
};

static LsM3u8Tag s_lsM3u8Attributes[] = {
	{"BANDWIDTH", 9, LS_M3U8_ATTRIBUTE_BANDWIDTH},
	{"PROGRAM-ID", 10, LS_M3U8_ATTRIBUTE_PROGRAM_ID},
	{"CODECS", 6, LS_M3U8_ATTRIBUTE_CODECS},
	{"RESOLUTION", 10, LS_M3U8_ATTRIBUTE_RESOLUTION},
	{0, 0, LS_M3U8_ATTRIBUTE_NONE}
};

/* Whether the playlist is one of the library's loaded playlists. */
int lsPlaylistExists(const LsPlaylist *playlist)
{
	const LsPlaylist *loaded;

	if (playlist == 0)
		return 0;
	loaded = g_lsPlaylistHead;
	if (loaded == 0)
		return 0;
	for (;;) {
		if (playlist == loaded)
			return 1;
		loaded = loaded->next;
		if (loaded == 0)
			return 0;
	}
}

/*
 * Fetches a playlist: through the URL's request hook when one is registered, or the I/O plugins
 * when there is none or the hook leaves the URL to them. Runs with the playlist lock released and
 * the globals locked, keeping the request statistics of the session's host record.
 */
int lsPlaylistFetch(const char *url, char **data, SceUInt32 *size, char *freeData, LsIoNode **io,
	LsHttpHandle **handle, LsSession *session, LsPlaylist *playlist)
{
	LsRequestHook hook;
	void *hookArg;
	LsHost *host;
	char useFiles = 1;
	int result;

	if (session == 0 || playlist->reloadStop)
		return -11;
	lsMutexUnlock(g_lsM3u8Lock);
	lsMutexLock(g_lsGlobals.mutex, 0);
	hookArg = 0;
	result = -9;
	hook = lsFindRequestHook(url, &hookArg);
	host = lsSessionFindPlaylistHost(session, url);
	if (hook != 0) {
		LsIoNode *savedIo = *io;
		SceUInt64 start = 0;
		LsHttpHandle *savedHandle = *handle;
		int error;

		*io = 0;
		*handle = 0;
		if (host != 0) {
			host->hookRequests++;
			start = sceKernelGetProcessTimeWide();
		}
		error = lsCallRequestHook(hook, hookArg, url, (void **)data, size, freeData);
		if (*size != 0) {
			if (host != 0) {
				SceUInt64 elapsed = sceKernelGetProcessTimeWide() - start;
				SceUInt64 bytes = *size;
				float rate = (float)(bytes * 8 * 1000000 / elapsed) / 1000.0f;

				host->hookRateMinimum = (host->hookRateMinimum == 0.0f || rate <= host->hookRateMinimum) ?
					rate : host->hookRateMinimum;
				host->hookRateMaximum = (rate >= host->hookRateMaximum) ? rate : host->hookRateMaximum;
				host->hookRateAverage = (host->hookRateAverage != 0.0f) ?
					(host->hookRateAverage + rate) * 0.5f : rate;
			}
		} else if (error == 0) {
			error = LS_ERROR_HOOK_REFUSED;
		}
		if (error != 0 && host != 0)
			host->hookFailures++;
		switch (error) {
		case 0:
			result = 0;
			break;
		case LS_ERROR_NO_MEMORY:
			result = -12;
			break;
		case LS_ERROR_HOOK_FALLBACK:
			if (host != 0)
				host->hookErrors++;
			result = -7;
			break;
		case LS_ERROR_HOOK_ABORTED:
			if (host != 0)
				host->hookAborted++;
			result = -16;
			break;
		case LS_ERROR_HOOK_FORBIDDEN:
		case LS_ERROR_HOOK_UNAUTHORIZED:
			if (host != 0)
				host->hookForbidden++;
			result = -18;
			break;
		case LS_ERROR_HOOK_NOT_FOUND_URL:
			if (host != 0)
				host->hookNotFound++;
			result = -14;
			break;
		case LS_ERROR_HOOK_CANCELLED:
			result = -11;
			break;
		case LS_ERROR_HOOK_TIMEOUT:
			if (host != 0)
				host->hookTimeouts++;
			result = -23;
			break;
		case LS_ERROR_HOOK_REFUSED:
			if (host != 0)
				host->hookRefused++;
			result = -24;
			break;
		case LS_ERROR_HOOK_BAD_STATUS:
			if (host != 0)
				host->hookBadStatus++;
			result = -10;
			break;
		default:
			if (host != 0)
				host->hookErrors++;
			break;
		}
		*io = savedIo;
		*handle = savedHandle;
		useFiles = error == LS_ERROR_HOOK_FALLBACK;
	}
	if (useFiles) {
		if (*data != 0 && *freeData) {
			lsFree(*data);
			*data = 0;
			*size = 0;
		}
		result = lsIoGetFile(session, url, data, size, g_lsGlobals.fileSizeMax, &host->stats, io, handle);
		*freeData = 1;
	}
	if (result == -14 || result == -13 || result == -12) {
		int error = LS_ERROR_HOOK_NOT_FOUND_URL;

		if (result != -14) {
			error = LS_ERROR_NO_MEMORY;
			session->fatalError = error;
		}
		lsReportError(error, session->stream->player, session->stream, session);
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	if (playlist->reloadStop)
		result = -11;
	lsMutexLock(g_lsM3u8Lock, 0);
	return result;
}

/* Reads the #EXT tag at the position and moves past its name; a line that is no tag answers tag none. */
int lsM3u8ParseTag(const char *buffer, int *position, int *tag)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (buffer != 0 && position != 0 && tag != 0) {
		*tag = LS_M3U8_TAG_NONE;
		if (sceClibStrncasecmp(&buffer[*position], "#EXT", 4) == 0) {
			int start = *position + 4;
			int index;

			for (index = 0; s_lsM3u8Tags[index].name != 0; index++) {
				if (sceClibStrncasecmp(&buffer[start], s_lsM3u8Tags[index].name, s_lsM3u8Tags[index].length) == 0) {
					*tag = s_lsM3u8Tags[index].id;
					*position = start + s_lsM3u8Tags[index].length;
					return 0;
				}
			}
			return 0;
		}
		if (buffer[*position] != 0)
			return 0;
	}
	return result;
}

/* Moves to the start of the next line, past blank space; answers 0 at the end of the buffer. */
__attribute__((noinline)) int lsM3u8NextLine(const char *buffer, int *position)
{
	int lineEnd = 0;
	int found = 0;
	char character;

	if (buffer == 0 || position == 0)
		return 0;
	character = buffer[*position];
	while (character != 0) {
		if (lineEnd) {
			if (!lsUtilIsSpace(character)) {
				found = 1;
				break;
			}
			(*position)++;
			character = buffer[*position];
		} else if (character == '\n' || character == '\r') {
			lineEnd = 1;
		} else {
			(*position)++;
			character = buffer[*position];
		}
	}
	return found;
}

/* Reads the first decimal integer on the line. */
int lsM3u8ParseInteger(const char *buffer, int *position, int *value)
{
	char digits[LS_M3U8_DIGITS_MAX + 1];
	int result = LS_M3U8_ERROR_FAILED;

	if (buffer != 0 && position != 0 && value != 0) {
		char character;
		char *digit;
		int count;

		*value = 0;
		character = buffer[*position];
		while (character != 0 && character != '\n' && character != '\r' && !lsUtilIsDigit(character)) {
			(*position)++;
			character = buffer[*position];
		}
		character = buffer[*position];
		digit = digits;
		count = 0;
		while (character != 0 && lsUtilIsDigit(character) && count < LS_M3U8_DIGITS_MAX) {
			*digit++ = character;
			(*position)++;
			character = buffer[*position];
			count++;
		}
		if (count > 0) {
			result = 0;
			digits[count] = 0;
			*value = lsUtilAtoi(digits);
		}
	}
	return result;
}

void lsM3u8SegmentAppend(LsM3u8Segment **head, LsM3u8Segment **tail, LsM3u8Segment *segment)
{
	if (*head != 0) {
		(*tail)->next = segment;
		segment->prev = *tail;
	} else {
		*head = segment;
	}
	*tail = segment;
}

/* A copy of a segment for the recorded list, sharing its key and stamp. */
int lsM3u8SegmentCopy(LsPlaylist *playlist, const LsM3u8Segment *source, LsM3u8Segment **copy)
{
	LsM3u8Segment *segment;
	LsM3u8Key *key;
	LsM3u8DateTime *dateTime;
	SceSize length;

	if (playlist == 0 || source == 0 || copy == 0)
		return LS_M3U8_ERROR_FAILED;
	*copy = 0;
	length = lsUtilStrlen(source->url);
	if (source->flags & LS_M3U8_SEGMENT_ALLOCATED) {
		segment = (LsM3u8Segment *)lsAlloc(4, sizeof(LsM3u8Segment) + length + 1);
		if (segment == 0)
			return LS_M3U8_ERROR_MEMORY;
	} else {
		segment = (LsM3u8Segment *)lsArenaAlloc(&playlist->segmentArena, LS_M3U8_SEGMENT_SLOTS, 4,
			playlist->segmentUrlMax + sizeof(LsM3u8Segment));
		if (segment == 0)
			return LS_M3U8_ERROR_MEMORY;
	}
	segment->next = 0;
	segment->prev = 0;
	segment->url = segment->data;
	sceClibMemcpy_safe(segment->data, source->url, length);
	segment->url[length] = 0;
	key = source->key;
	if (key != 0)
		key->refCount++;
	segment->key = key;
	dateTime = source->dateTime;
	if (dateTime != 0)
		dateTime->refCount++;
	segment->recordIndex = 0;
	segment->dateTime = source->dateTime;
	segment->sequence = source->sequence;
	segment->number = source->number;
	segment->duration = source->duration;
	segment->start = source->start;
	segment->bandwidth = source->bandwidth;
	segment->flags = source->flags;
	*copy = segment;
	return 0;
}

/* Gives the segment the key #EXT-X-KEY set last. */
int lsM3u8SegmentSetKey(LsM3u8Segment *segment, const LsM3u8Parser *parser)
{
	LsM3u8Key *key;

	if (segment == 0 || parser == 0)
		return LS_M3U8_ERROR_FAILED;
	key = parser->key;
	if (key != 0)
		key->refCount++;
	segment->key = key;
	segment->flags |= parser->ivSet != 0;
	return 0;
}

void lsM3u8KeyRelease(LsPlaylist *playlist, LsM3u8Key *key)
{
	SceUInt16 refCount = key->refCount;

	if (refCount != 0) {
		refCount--;
		key->refCount = refCount;
	}
	if (refCount == 0) {
		if (key->allocated)
			lsFree(key);
		else
			lsArenaFree(&playlist->keyArena, key);
	}
}

void lsM3u8SegmentDestroy(LsPlaylist *playlist, LsM3u8Segment *segment)
{
	if (segment != 0) {
		LsM3u8DateTime *dateTime = segment->dateTime;

		if (dateTime != 0 && dateTime->refCount != 0)
			dateTime->refCount--;
		if (segment->recordIndex != 0)
			lsFree(segment->recordIndex);
		if (segment->key != 0)
			lsM3u8KeyRelease(playlist, segment->key);
		if (segment->flags & LS_M3U8_SEGMENT_ALLOCATED)
			lsFree(segment);
		else
			lsArenaFree(&playlist->segmentArena, segment);
	}
}

void lsM3u8SegmentListDestroy(LsPlaylist *playlist, LsM3u8Segment *segment)
{
	while (segment != 0) {
		LsM3u8Segment *next = segment->next;

		lsM3u8SegmentDestroy(playlist, segment);
		segment = next;
	}
}

/* The first occurrence of the character within the length, or null. */
static inline const char *lsM3u8FindChar(const char *string, char character, SceSize length)
{
	char current = *string;

	if (current != 0) {
		do {
			if (current == character)
				break;
			if (length == 0)
				break;
			current = *++string;
			length--;
		} while (current != 0);
	}
	if (length == 0 || current != character)
		return 0;
	return string;
}

/* The length of a URL's "scheme://host" part, or 0 when it has fewer slashes. */
static inline SceSize lsM3u8HostLength(const char *url, SceSize length)
{
	const char *cursor = url;
	SceSize offset = 0;
	int slashes = LS_M3U8_HOST_SLASHES;

	while (cursor != 0 && slashes-- != 0) {
		cursor = lsM3u8FindChar(cursor, '/', length - offset);
		if (cursor != 0) {
			offset = cursor - url;
			cursor++;
		}
	}
	if (cursor == 0)
		return 0;
	return offset;
}

/*
 * A segment for a URI line: the URI itself when it has a scheme, else resolved against the base
 * URL (a URI starting with '/' keeps only the base's "scheme://host"). Short URLs go into the
 * segment arena, whose slots the first segment sizes; longer ones get their own allocation.
 */
int lsM3u8SegmentCreate(LsPlaylist *playlist, const char *baseUrl, const char *uri, SceSize length,
	LsM3u8Segment **created)
{
	const char *scheme;
	const char *slash = 0;
	SceSize baseLength = 0;
	SceSize urlLength;
	SceSize slotUrl;
	LsM3u8Segment *segment;
	LsSession **sessions;

	if (playlist == 0 || created == 0 || baseUrl == 0 || uri == 0)
		return LS_M3U8_ERROR_FAILED;
	*created = 0;
	scheme = lsM3u8FindChar(uri, ':', length);
	if (scheme != 0) {
		urlLength = length;
		slotUrl = playlist->segmentUrlMax;
	} else {
		SceSize host;

		slash = sceClibStrrchr(baseUrl, '/');
		if (slash != 0)
			baseLength = slash - baseUrl + 1;
		else
			baseLength = lsUtilStrlen(baseUrl);
		slotUrl = playlist->segmentUrlMax;
		if (*uri == '/' && slash != 0) {
			host = lsM3u8HostLength(baseUrl, baseLength);
			if (host != 0) {
				baseLength = host;
			} else {
				uri++;
				length--;
			}
		}
		urlLength = baseLength + length;
		if (slash == 0)
			urlLength++;
	}
	if (slotUrl == 0) {
		slotUrl = urlLength + 32;
		playlist->segmentUrlMax = slotUrl;
	}
	if (urlLength >= slotUrl) {
		segment = (LsM3u8Segment *)lsAlloc(4, sizeof(LsM3u8Segment) + urlLength + 1);
		if (segment == 0)
			return LS_M3U8_ERROR_MEMORY;
		segment->flags = LS_M3U8_SEGMENT_ALLOCATED;
	} else {
		segment = (LsM3u8Segment *)lsArenaAlloc(&playlist->segmentArena, LS_M3U8_SEGMENT_SLOTS, 4,
			slotUrl + sizeof(LsM3u8Segment));
		if (segment == 0)
			return LS_M3U8_ERROR_MEMORY;
		segment->flags = 0;
	}
	segment->next = 0;
	segment->prev = 0;
	segment->url = segment->data;
	if (scheme != 0) {
		sceClibStrncpy(segment->data, uri, length);
		segment->url[length] = '\0';
	} else {
		sceClibStrncpy(segment->data, baseUrl, baseLength);
		if (slash == 0)
			segment->url[baseLength++] = '/';
		sceClibStrncpy(&segment->url[baseLength], uri, length);
		segment->url[baseLength + length] = '\0';
	}
	sessions = playlist->listenerSessions;
	if (sessions != 0 && sessions[0] != 0 && sessions[0]->stream->local)
		segment->flags |= LS_M3U8_SEGMENT_LOCAL;
	segment->key = 0;
	segment->dateTime = 0;
	segment->recordIndex = 0;
	segment->bandwidth = -1;
	*created = segment;
	return 0;
}

/* Points at a URI line (one that is no tag) and answers its length. */
int lsM3u8ParseUri(const char *buffer, int *position, const char **uri, int *length)
{
	int index = *position;
	int count = 0;
	char character = buffer[index];
	int result = LS_M3U8_ERROR_FAILED;

	if (character != '#') {
		const char *cursor = &buffer[index];

		*uri = cursor;
		if (character != 0) {
			do {
				if (character == '\n')
					break;
				if (character == '\r')
					break;
				*position = ++index;
				count++;
				character = *++cursor;
			} while (character != 0);
		}
	}
	*length = count;
	if (count > 0)
		result = 0;
	return result;
}

/* Makes a URI absolute against the base URL, into the caller's buffer or a new one. */
int lsM3u8ResolveUrl(const char *base, SceSize baseLength, const char *uri, SceSize uriLength, char **url,
	SceSize *size)
{
	char *buffer = *url;
	SceSize length;

	if (base == 0 || uri == 0 || url == 0)
		return LS_M3U8_ERROR_FAILED;
	if (lsM3u8FindChar(uri, ':', uriLength) != 0) {
		if (buffer == 0) {
			buffer = (char *)lsAlloc(1, uriLength + 1);
			if (buffer == 0)
				return LS_M3U8_ERROR_MEMORY;
		} else if (uriLength + 1 >= *size) {
			return LS_M3U8_ERROR_INVALID;
		}
		sceClibMemmove(buffer, uri, uriLength);
		buffer[uriLength] = 0;
		length = uriLength;
	} else {
		const char *slash = sceClibStrrchr(base, '/');

		if (slash != 0)
			baseLength = slash - base + 1;
		if (*uri == '/' && slash != 0) {
			SceSize hostLength = lsM3u8HostLength(base, baseLength);

			if (hostLength != 0) {
				baseLength = hostLength;
			} else {
				uri++;
				uriLength--;
			}
		}
		length = baseLength + uriLength;
		if (slash == 0)
			length++;
		if (buffer == 0) {
			buffer = (char *)lsAlloc(1, length + 1);
			if (buffer == 0)
				return LS_M3U8_ERROR_MEMORY;
		} else if (length >= *size) {
			return LS_M3U8_ERROR_INVALID;
		}
		sceClibMemcpy_safe(buffer, base, baseLength);
		if (slash == 0)
			buffer[baseLength++] = '/';
		sceClibMemmove(&buffer[baseLength], uri, uriLength);
		buffer[length] = 0;
	}
	*size = length;
	if (*url == 0)
		*url = buffer;
	return 0;
}

/* #EXT-X-ALLOW-CACHE: NO keeps the segments out of the cache. */
int lsM3u8ParseAllowCache(const char *buffer, int *position, LsM3u8Parser *parser)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (buffer != 0 && position != 0 && parser != 0) {
		if (!parser->headerSeen) {
			lsM3u8NextLine(buffer, position);
			return LS_M3U8_ERROR_FAILED;
		}
		if (buffer[*position] == ':') {
			int index = *position;

			*position = index + 1;
			if (buffer[index + 1] != 0) {
				if (sceClibStrncasecmp(&buffer[*position], "NO", 2) == 0)
					parser->noCache = 1;
				result = 0;
				if (buffer[*position] != 0)
					lsM3u8NextLine(buffer, position);
			}
		} else if (buffer[*position] != 0) {
			lsM3u8NextLine(buffer, position);
		}
	}
	return result;
}

/* Reads "YYYY-MM-DDThh:mm:ss"; answers how many of the six fields it read. */
int lsM3u8ParseDateTime(const char *text, int *year, int *month, int *day, int *hour, int *minute, int *second)
{
	if (text == 0 || year == 0 || month == 0 || day == 0 || hour == 0 || minute == 0 || second == 0)
		return 0;
	if (lsUtilParseDecimal(text, 4, year) == -1)
		return 0;
	if (text[4] != '-' || lsUtilParseDecimal(&text[5], 2, month) == -1)
		return 1;
	if (text[7] != '-' || lsUtilParseDecimal(&text[8], 2, day) == -1)
		return 2;
	if (text[10] != 'T' || lsUtilParseDecimal(&text[11], 2, hour) == -1)
		return 3;
	if (text[13] != ':' || lsUtilParseDecimal(&text[14], 2, minute) == -1)
		return 4;
	if (text[16] != ':' || lsUtilParseDecimal(&text[17], 2, second) == -1)
		return 5;
	return 6;
}

/* Reads a time zone's "hh:mm" after its sign. */
static inline int lsM3u8ParseZone(const char *text, int *hour, int *minute)
{
	if (text == 0)
		return 0;
	if (lsUtilParseDecimal(text, 2, hour) == -1 || text[2] != ':' || lsUtilParseDecimal(&text[3], 2, minute) == -1)
		return 0;
	return 1;
}

/* Appends an #EXT-X-PROGRAM-DATE-TIME stamp to the list, its time in milliseconds or -1 when unreadable. */
int lsM3u8DateTimeCreate(const char *text, SceSize length, LsM3u8DateTime **head, LsM3u8DateTime **tail,
	LsM3u8Parser *parser)
{
	LsM3u8DateTime *dateTime;
	int year;
	int month;
	int day;
	int hour;
	int minute;
	int second;
	int result = LS_M3U8_ERROR_MEMORY;

	if ((int)length >= LS_M3U8_DATE_TIME_MAX)
		return LS_M3U8_ERROR_FAILED;
	dateTime = (LsM3u8DateTime *)lsArenaAlloc(&parser->playlist->dateTimeArena, LS_M3U8_DATE_TIME_SLOTS, 8,
		sizeof(LsM3u8DateTime));
	if (dateTime != 0) {
		SceInt64 time;

		dateTime->length = length;
		dateTime->text = dateTime->data;
		sceClibMemcpy_safe(dateTime->data, text, length);
		dateTime->text[length] = 0;
		time = -1;
		if (lsM3u8ParseDateTime(dateTime->text, &year, &month, &day, &hour, &minute, &second) == 6) {
			SceInt64 seconds = (((((SceInt64)year * 12 + month) * 31 + day) * 24 + hour) * 60 + minute) * 60
				+ second;
			const char *zone = sceClibStrchr(dateTime->text, 'T');

			if (zone != 0) {
				int sign = -1;
				const char *offset;

				zone++;
				offset = sceClibStrchr(zone, '-');
				if (offset == 0) {
					sign = 1;
					offset = sceClibStrchr(zone, '+');
				}
				if (offset != 0 && lsM3u8ParseZone(offset + 1, &hour, &minute))
					seconds += sign * 60 * ((SceInt64)hour * 60 + minute);
			}
			time = seconds * 1000;
		}
		dateTime->time = time;
		dateTime->refCount = 0;
		dateTime->next = 0;
		dateTime->prev = *tail;
		if (*tail != 0)
			(*tail)->next = dateTime;
		else
			*head = dateTime;
		result = 0;
		*tail = dateTime;
	}
	return result;
}

/* The length of the rest of the line. */
int lsM3u8LineLength(const char *buffer, int position)
{
	const char *cursor = &buffer[position];
	char character = *cursor;
	int length = 0;

	while (character != 0 && character != '\n' && character != '\r') {
		character = *++cursor;
		length++;
	}
	return length;
}

/* #EXT-X-PROGRAM-DATE-TIME: the stamp of the segments that follow. */
int lsM3u8ParseProgramDateTime(const char *buffer, int *position, LsM3u8Parser *parser)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (buffer != 0 && position != 0 && parser != 0) {
		int index;

		if (!parser->headerSeen) {
			lsM3u8NextLine(buffer, position);
			return LS_M3U8_ERROR_FAILED;
		}
		index = *position;
		if (buffer[index] == ':') {
			int length;

			*position = ++index;
			length = lsM3u8LineLength(buffer, index);
			if (length > 0) {
				result = lsM3u8DateTimeCreate(&buffer[index], length, &parser->dateTimeHead,
					&parser->dateTimeTail, parser);
				index = *position;
			}
			if (buffer[index] != 0)
				lsM3u8NextLine(buffer, position);
		} else if (buffer[*position] != 0) {
			lsM3u8NextLine(buffer, position);
		}
	}
	return result;
}

/* Reads a "0x" hexadecimal value into bytes, the last digits into the last byte. */
int lsM3u8ParseHex(const char *text, SceUInt8 *bytes)
{
	char *end = 0;
	char octet[5];
	int result = LS_M3U8_ERROR_FAILED;

	if (text != 0 && bytes != 0 && sceClibStrncasecmp(text, "0x", 2) == 0) {
		const char *digits;
		const char *digit;
		int count;
		int index;

		octet[4] = 0;
		octet[0] = '0';
		octet[1] = 'x';
		digits = &text[2];
		digit = digits;
		for (count = 0; count < LS_M3U8_HEX_DIGITS_MAX; count++) {
			if (!lsUtilIsAlnum(*digit))
				break;
			digit++;
		}
		if (count > 0) {
			for (index = count - 1; index >= 0; index -= 2) {
				if (index > 0) {
					octet[2] = digits[index - 1];
					octet[3] = digits[index];
				} else {
					octet[2] = digits[index];
					octet[3] = 0;
				}
				bytes[index >> 1] = lsUtilParseHexOctet(octet, &end, 0);
			}
			result = 0;
		}
	}
	return result;
}

/* Skips blank space up to the end of the line. */
int lsM3u8SkipSpace(const char *buffer, int *position)
{
	if (buffer == 0 || position == 0)
		return LS_M3U8_ERROR_FAILED;
	while (lsUtilIsSpace(buffer[*position])) {
		char character = buffer[*position];

		if (character == '\r' || character == '\n')
			break;
		(*position)++;
	}
	return 0;
}

/* An #EXT-X-KEY attribute list's "IV=0x..." into the current key. */
int lsM3u8ParseIv(const char *buffer, int *position, LsM3u8Parser *parser)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (buffer != 0 && position != 0 && parser != 0) {
		lsM3u8SkipSpace(buffer, position);
		if (sceClibStrncasecmp(&buffer[*position], "IV=", 3) == 0) {
			int index = *position;

			*position = index + 3;
			if (lsM3u8LineLength(buffer, index + 3) > 0) {
				result = lsM3u8ParseHex(&buffer[index + 3], parser->key->iv);
				if (result == 0)
					parser->ivSet = 1;
			}
		}
	}
	return result;
}

/* Adds a key to the parser's list and makes it the current one. */
int lsM3u8KeyCreate(const char *url, SceSize length, int method, LsM3u8Parser *parser)
{
	LsPlaylist *playlist = parser->playlist;
	SceSize urlMax = playlist->keyUrlMax;
	LsM3u8Key *key;
	int result = LS_M3U8_ERROR_MEMORY;

	if (urlMax == 0) {
		urlMax = length + LS_M3U8_URL_SLACK;
		playlist->keyUrlMax = urlMax;
	}
	if (length < urlMax) {
		key = (LsM3u8Key *)lsArenaAlloc(&playlist->keyArena, LS_M3U8_KEY_SLOTS, 4, urlMax + sizeof(LsM3u8Key));
		if (key == 0)
			return result;
		key->allocated = 0;
	} else {
		key = (LsM3u8Key *)lsAlloc(4, sizeof(LsM3u8Key) + length + 1);
		if (key == 0)
			return result;
		key->allocated = 1;
	}
	key->method = method;
	key->next = 0;
	key->url = key->data;
	sceClibMemcpy_safe(key->data, url, length);
	key->url[length] = 0;
	key->refCount = 0;
	if (parser->keyHead != 0)
		parser->keyTail->next = key;
	else
		parser->keyHead = key;
	parser->keyTail = key;
	parser->lastKey = key;
	parser->key = key;
	result = 0;
	return result;
}

/* Reads a quoted string into the caller's buffer of the given size or a new one; answers the size used. */
int lsM3u8ParseQuoted(const char *buffer, int *position, char **string, SceSize size, SceSize *length)
{
	int result;

	*length = 0;
	result = LS_M3U8_ERROR_FAILED;
	if (buffer != 0 && position != 0 && string != 0) {
		lsM3u8SkipSpace(buffer, position);
		if (buffer[*position] == '"') {
			const char *start;
			const char *cursor;
			char character;
			int index;
			int count;

			index = *position + 1;
			*position = index;
			character = buffer[index];
			start = &buffer[index];
			cursor = start;
			count = 0;
			if (character != 0) {
				do {
					if (character == '\n')
						break;
					if (character == '\r')
						break;
					if (character == '"')
						break;
					*position = ++index;
					count++;
					character = *++cursor;
				} while (character != 0);
			}
			if (character == '"') {
				if (count > 0) {
					SceSize needed = count + 1;
					char *copy = *string;

					*length = needed;
					if (copy != 0) {
						if (needed > size)
							return LS_M3U8_ERROR_STRING_TOO_LONG;
					} else {
						result = LS_M3U8_ERROR_MEMORY;
						copy = (char *)lsAlloc(1, needed);
					}
					if (copy != 0) {
						sceClibMemcpy_safe(copy, start, count);
						copy[count] = 0;
						*string = copy;
						result = 0;
					}
				}
				(*position)++;
			}
		}
	}
	return result;
}

/* #EXT-X-KEY: METHOD=AES-128 with a URI and an optional IV, or no key. */
int lsM3u8ParseKey(const char *buffer, int *position, LsM3u8Parser *parser)
{
	char *uri = 0;
	int noKey = 1;
	int noIv = 1;
	int result;

	if (buffer == 0 || position == 0 || parser == 0)
		return LS_M3U8_ERROR_FAILED;
	if (!parser->headerSeen) {
		lsM3u8NextLine(buffer, position);
		return LS_M3U8_ERROR_FAILED;
	}
	if (buffer[*position] != ':') {
		if (buffer[*position] != 0)
			lsM3u8NextLine(buffer, position);
		return LS_M3U8_ERROR_FAILED;
	}
	(*position)++;
	lsM3u8SkipSpace(buffer, position);
	if (sceClibStrncasecmp(&buffer[*position], "METHOD=", 7) != 0) {
		result = 0;
		noIv = 1;
	} else {
		*position += 7;
		if (sceClibStrncasecmp(&buffer[*position], "AES-128", 7) != 0) {
			/* METHOD=NONE and the methods the library does not know alike: no key */
			if (sceClibStrncasecmp(&buffer[*position], "NONE", 4) != 0) {
				result = 0;
				noIv = 1;
			} else {
				result = 0;
				noIv = 1;
			}
		} else {
			*position += 7;
			if (sceClibStrncasecmp(&buffer[*position], ",URI=", 5) != 0) {
				result = 0;
				noIv = 0;
			} else {
				const char *slash;
				SceSize baseLength;
				SceSize uriLength;

				*position += 5;
				baseLength = lsUtilStrlen(parser->baseUrl);
				slash = sceClibStrrchr(parser->baseUrl, '/');
				if (slash != 0)
					baseLength = slash - parser->baseUrl + 1;
				uri = &g_lsM3u8Buffer[baseLength + LS_M3U8_KEY_URL_GAP];
				uriLength = 0;
				result = lsM3u8ParseQuoted(buffer, position, &uri, g_lsM3u8BufferSize - baseLength, &uriLength);
				if (result == LS_M3U8_ERROR_STRING_TOO_LONG)
					return result;
				if (result == 0 && uri != 0) {
					char *url = g_lsM3u8Buffer;
					SceSize size = g_lsM3u8BufferSize;

					result = lsM3u8ResolveUrl(parser->baseUrl, baseLength, uri, uriLength, &url, &size);
					if (result != 0)
						return result;
					if (url != 0)
						uri = url;
					result = lsM3u8KeyCreate(uri, size, LS_M3U8_METHOD_AES_128, parser);
					if (result != 0)
						return result;
					noKey = 0;
				}
				lsM3u8SkipSpace(buffer, position);
				if (buffer[*position] == ',') {
					(*position)++;
					result = lsM3u8ParseIv(buffer, position, parser);
					noIv = 0;
				}
			}
		}
	}
	if (noKey)
		parser->key = 0;
	if (noIv)
		parser->ivSet = 0;
	if (buffer[*position] != 0)
		lsM3u8NextLine(buffer, position);
	return result;
}

/* #EXT-X-MEDIA-SEQUENCE: the sequence number of the first segment. */
int lsM3u8ParseMediaSequence(const char *buffer, int *position, LsM3u8Parser *parser)
{
	int sequence;
	int result = LS_M3U8_ERROR_FAILED;

	if (buffer != 0 && position != 0 && parser != 0) {
		if (!parser->headerSeen) {
			lsM3u8NextLine(buffer, position);
			return LS_M3U8_ERROR_FAILED;
		}
		if (buffer[*position] == ':') {
			(*position)++;
			result = lsM3u8ParseInteger(buffer, position, &sequence);
			if (result == 0)
				parser->sequence = sequence;
		}
		if (buffer[*position] != 0)
			lsM3u8NextLine(buffer, position);
	}
	return result;
}

/* #EXTINF: the segment's duration, its title skipped, and the tags up to its URI; the segment
 * gets the library's number, kept across reloads of a live playlist. */
int lsM3u8ParseInf(const char *buffer, int *position, LsM3u8Parser *parser)
{
	char text[LS_M3U8_DURATION_MAX + 4];
	float seconds;
	LsM3u8Segment *segment;
	const char *uri;
	SceUInt32 duration;
	SceUInt32 targetDuration;
	char character;
	char fractional = 0;
	char skipLine = 1;
	char complete;
	int length = 0;
	int index;
	int result;

	if (buffer == 0 || position == 0 || parser == 0)
		return LS_M3U8_ERROR_FAILED;
	if (!parser->headerSeen) {
		lsM3u8NextLine(buffer, position);
		return LS_M3U8_ERROR_FAILED;
	}
	if (buffer[*position] != ':') {
		if (buffer[*position] != 0)
			lsM3u8NextLine(buffer, position);
		return LS_M3U8_ERROR_FAILED;
	}
	index = *position + 1;
	*position = index;
	character = buffer[index];
	result = LS_M3U8_ERROR_FAILED;
	complete = 0;
	for (;;) {
		if (character == 0 || character == '\n' || character == '\r' || character == ',') {
			complete = skipLine;
			break;
		}
		*position = ++index;
		text[length++] = character;
		character = buffer[index];
		if (length >= LS_M3U8_DURATION_MAX)
			break;
	}
	if (length <= 0 || !complete)
		return result;
	uri = 0;
	text[length] = 0;
	seconds = 0.0f;
	if (sceClibStrchr(text, '.') != 0)
		fractional = 1;
	lsUtilAtof(text, 0, &seconds);
	targetDuration = parser->targetDuration;
	duration = (SceUInt32)(seconds * 1000.0f);
	if (targetDuration != 0 && (duration == 0 || duration > targetDuration + LS_M3U8_DURATION_SLACK))
		duration = targetDuration;
	if (character == ',') {
		/* the title */
		index = *position + 1;
		*position = index;
		character = buffer[index];
		length = 0;
		if (character == 0)
			return result;
		while (character != '\n' && character != '\r') {
			*position = ++index;
			length++;
			character = buffer[index];
			if (character == 0)
				return result;
		}
	}
	if (character == 0)
		return result;
	lsM3u8NextLine(buffer, position);
	for (;;) {
		int line = *position;
		int tag;
		int stop = 0;
		int tagResult;

		character = buffer[line];
		if (character != '#' && character != '\n' && character != '\r') {
			/* the URI */
			uri = &buffer[line];
			length = 0;
			while (character != 0 && character != '\n' && character != '\r') {
				*position = ++line;
				length++;
				character = buffer[line];
			}
			break;
		}
		tagResult = lsM3u8ParseTag(buffer, &line, &tag);
		if (tagResult != 0)
			break;
		switch (tag) {
		case LS_M3U8_TAG_NONE:
			lsM3u8NextLine(buffer, &line);
			break;
		case LS_M3U8_TAG_MEDIA_SEQUENCE:
			tagResult = lsM3u8ParseMediaSequence(buffer, &line, parser);
			break;
		case LS_M3U8_TAG_KEY:
			tagResult = lsM3u8ParseKey(buffer, &line, parser);
			break;
		case LS_M3U8_TAG_PROGRAM_DATE_TIME:
			tagResult = lsM3u8ParseProgramDateTime(buffer, &line, parser);
			break;
		case LS_M3U8_TAG_DISCONTINUITY:
			parser->discontinuity = 1;
			lsM3u8NextLine(buffer, &line);
			break;
		case LS_M3U8_TAG_ALLOW_CACHE:
			tagResult = lsM3u8ParseAllowCache(buffer, &line, parser);
			break;
		default:
			stop = 1;
			break;
		}
		if (tagResult != 0)
			break;
		*position = line;
		if (stop)
			break;
	}
	if (length <= 0) {
		skipLine = 0;
	} else if (lsM3u8SegmentCreate(parser->playlist, parser->baseUrl, uri, length, &segment) == 0) {
		int count = parser->segmentCount;

		targetDuration = parser->targetDuration;
		parser->hasSegments = 1;
		if (count == 0) {
			SceUInt32 flags = g_lsGlobals.flags;
			SceUInt32 playlistFlags = parser->flags;
			int lastNumber;

			if ((flags & LS_FLAG_SEQUENCE_NUMBERS) && !parser->numberOffsetSet) {
				parser->numberOffsetSet = 1;
				parser->numberOffset = 1 - parser->sequence;
			}
			if (((playlistFlags & LS_PLAYLIST_DATE_TIMES) && parser->dateTimeHead != 0)
				|| (lastNumber = parser->lastNumber) < 0) {
				parser->number = 0;
			} else {
				int numberedVariant;
				int delta = parser->sequence - parser->firstSequence;

				if (!(flags & LS_FLAG_NUMBER_BY_TIME) || (numberedVariant = parser->numberedVariant) < 0
					|| parser->variantCount == numberedVariant) {
					if (delta != 0) {
						int span = parser->lastSequence - parser->firstSequence + 1;

						if (delta <= -span || span <= delta)
							delta = (parser->loadTime - parser->firstStart) / (1000 * targetDuration);
						if (delta > 0) {
							int firstNumber = parser->firstNumber;

							parser->numberJumped = 1;
							if (delta > lastNumber - firstNumber) {
								int limit = lastNumber;

								if (parser->servedNumber >= 0)
									limit = parser->servedNumber;
								parser->number = limit + 1;
							} else {
								parser->number = firstNumber + delta;
							}
							parser->time += (SceUInt32)(delta * targetDuration);
						} else if (delta < 0) {
							if (parser->firstNumber < 0)
								parser->number++;
							else
								parser->number = parser->firstNumber + delta;
						}
					}
				} else {
					parser->number = parser->firstNumber
						+ (int)((parser->loadTime - parser->firstStart) / (1000 * targetDuration));
				}
			}
			if (segment == 0) {
				parser->sequence++;
				lsM3u8NextLine(buffer, position);
				return result;
			}
			if (parser->number >= 0) {
				parser->firstSequence = parser->sequence;
				parser->firstNumber = parser->number;
			}
		}
		if (segment != 0) {
			int number = parser->number;

			if (number < 0) {
				lsM3u8SegmentDestroy(parser->playlist, segment);
				result = 0;
			} else {
				SceUInt32 total = parser->duration;
				int sequence = parser->sequence;
				LsM3u8DateTime *dateTime;

				segment->duration = duration;
				segment->start = (SceUInt32)parser->time + total;
				segment->sequence = sequence;
				segment->number = number;
				segment->flags |= parser->discontinuity ? LS_M3U8_SEGMENT_DISCONTINUITY : 0;
				segment->flags |= fractional ? LS_M3U8_SEGMENT_FRACTIONAL : 0;
				dateTime = parser->dateTimeTail;
				if (dateTime != 0)
					dateTime->refCount++;
				segment->dateTime = dateTime;
				result = lsM3u8SegmentSetKey(segment, parser);
				if (result == LS_M3U8_ERROR_MEMORY)
					return result;
				lsM3u8SegmentAppend(&parser->segmentHead, &parser->segmentTail, segment);
				parser->lastSequence = sequence;
				parser->lastNumber = number;
				parser->duration = total + duration;
			}
			parser->discontinuity = 0;
			parser->number++;
			parser->segmentCount = count + 1;
		}
		parser->sequence++;
	}
	if (skipLine)
		lsM3u8NextLine(buffer, position);
	return result;
}

/* #EXT-X-TARGETDURATION, in seconds. */
int lsM3u8ParseTargetDuration(const char *buffer, int *position, LsM3u8Parser *parser)
{
	char headerSeen = parser->headerSeen;
	int index = *position;
	int seconds = 10;
	int result = LS_M3U8_ERROR_FAILED;

	if (!headerSeen) {
		lsM3u8NextLine(buffer, position);
		return LS_M3U8_ERROR_FAILED;
	}
	if (buffer[index] == ':') {
		*position = index + 1;
		result = lsM3u8ParseInteger(buffer, position, &seconds);
		if (result == 0)
			parser->targetDuration = seconds * 1000;
	}
	if (buffer[*position] != 0)
		lsM3u8NextLine(buffer, position);
	return result;
}

/* #EXT-X-VERSION: a version beyond the library's fails when the host asked for the check. */
int lsM3u8ParseVersion(const char *buffer, int *position, LsM3u8Parser *parser)
{
	int version;
	int result = LS_M3U8_ERROR_FAILED;

	if (buffer != 0 && position != 0 && parser != 0) {
		if (!parser->headerSeen) {
			lsM3u8NextLine(buffer, position);
			return LS_M3U8_ERROR_FAILED;
		}
		if (buffer[*position] == ':') {
			(*position)++;
			result = lsM3u8ParseInteger(buffer, position, &version);
			if (result == 0 && version > LS_M3U8_VERSION_MAX && (g_lsGlobals.flags & LS_FLAG_CHECK_VERSION))
				return LS_M3U8_ERROR_FAILED;
		}
		if (buffer[*position] != 0)
			lsM3u8NextLine(buffer, position);
	}
	return result;
}

/* Frees the stamps no segment holds. */
void lsM3u8DateTimeRelease(LsPlaylist *playlist, LsM3u8DateTime *dateTime)
{
	while (dateTime != 0) {
		LsM3u8DateTime *next = dateTime->next;

		if (dateTime->refCount == 0)
			lsArenaFree(&playlist->dateTimeArena, dateTime);
		dateTime = next;
	}
}

int lsM3u8VariantClearDateTimes(LsPlaylist *playlist, LsM3u8Variant *variant)
{
	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	lsM3u8DateTimeRelease(playlist, variant->dateTimeHead);
	variant->dateTimeHead = 0;
	variant->dateTimeTail = 0;
	return 0;
}

int lsM3u8VariantAlloc(LsM3u8Variant **variant)
{
	LsM3u8Variant *created;
	int result;

	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	created = (LsM3u8Variant *)lsAlloc(8, sizeof(LsM3u8Variant));
	result = LS_M3U8_ERROR_MEMORY;
	if (created != 0) {
		sceClibMemset(created, 0, sizeof(LsM3u8Variant));
		*variant = created;
		return 0;
	}
	return result;
}

int lsM3u8VariantClearSegments(LsPlaylist *playlist, LsM3u8Variant *variant)
{
	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	lsM3u8SegmentListDestroy(playlist, variant->segmentHead);
	variant->segmentHead = 0;
	variant->segmentTail = 0;
	return 0;
}

int lsM3u8VariantDestroy(LsM3u8Variant *variant)
{
	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	if (variant->uri != 0)
		lsFree(variant->uri);
	if (variant->url != 0)
		lsFree(variant->url);
	if (variant->codecs != 0)
		lsFree(variant->codecs);
	lsM3u8SegmentListDestroy(variant->playlist, variant->segmentHead);
	variant->segmentHead = 0;
	variant->segmentTail = 0;
	lsM3u8VariantClearDateTimes(variant->playlist, variant);
	lsFree(variant);
	return LS_M3U8_ERROR_FAILED;
}

int lsM3u8ProgramInit(LsM3u8Program *program, int id)
{
	sceClibMemset(program, 0, sizeof(LsM3u8Program));
	program->id = id;
	program->firstNumber = -1;
	program->lastNumber = -1;
	program->servedNumber = -1;
	program->recordedNumber = -1;
	program->recordedServedNumber = -1;
	program->firstTime = -1;
	program->firstStart = -1;
	return LS_M3U8_ERROR_FAILED;
}

LsM3u8Program *lsM3u8ProgramCreate(int id)
{
	LsM3u8Program *program = (LsM3u8Program *)lsAlloc(8, sizeof(LsM3u8Program));

	if (program != 0)
		lsM3u8ProgramInit(program, id);
	return program;
}

int lsPlaylistAppendProgram(LsPlaylist *playlist, LsM3u8Program *program)
{
	LsM3u8Program *tail;

	if (playlist == 0 || program == 0)
		return LS_M3U8_ERROR_FAILED;
	program->next = 0;
	program->prev = playlist->programTail;
	tail = playlist->programTail;
	if (tail != 0)
		tail->next = program;
	else
		playlist->programHead = program;
	playlist->programTail = program;
	return 0;
}

/* Takes the variant off the playlist's reloaded ones. */
int lsM3u8VariantDeactivate(LsM3u8Variant *variant)
{
	LsPlaylist *playlist;

	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	playlist = variant->playlist;
	if (variant->activePrev == 0 && variant->activeNext == 0 && variant != playlist->activeHead)
		return 0;
	if (variant->activePrev != 0)
		variant->activePrev->activeNext = variant->activeNext;
	else
		playlist->activeHead = variant->activeNext;
	if (variant->activeNext != 0)
		variant->activeNext->activePrev = variant->activePrev;
	else
		playlist->activeTail = variant->activePrev;
	variant->activeNext = 0;
	variant->activePrev = 0;
	return 0;
}

/* Stops reloading the variant: a reload in progress is aborted and leaves it when it ends. */
int lsM3u8VariantStop(LsM3u8Variant *variant)
{
	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	if (variant->reloading) {
		variant->stopRequested = 1;
		variant->stopped = 1;
		if (variant->io != 0 && variant->handle != 0)
			lsIoAbort(variant->io, variant->handle);
		variant->io = 0;
		variant->handle = 0;
	} else {
		lsM3u8VariantDeactivate(variant);
	}
	return 0;
}

int lsM3u8ProgramDestroy(LsM3u8Program *program)
{
	LsM3u8Variant *variant = program->variantHead;

	while (variant != 0) {
		LsM3u8Variant *next = variant->next;

		lsM3u8VariantStop(variant);
		lsM3u8VariantDestroy(variant);
		variant = next;
	}
	lsFree(program);
	return LS_M3U8_ERROR_FAILED;
}

/* The last program of the id. */
int lsPlaylistFindProgram(const LsPlaylist *playlist, int id, LsM3u8Program **program)
{
	LsM3u8Program *current;
	int result;

	if (playlist == 0 || program == 0)
		return LS_M3U8_ERROR_FAILED;
	*program = 0;
	result = LS_M3U8_ERROR_FAILED;
	for (current = playlist->programHead; current != 0; current = current->next) {
		if (id == current->id) {
			*program = current;
			result = 0;
		}
	}
	return result;
}

int lsPlaylistCreate(const char *url, LsPlaylist **playlist)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist != 0) {
		int length;

		*playlist = 0;
		length = lsUtilStrlen(url);
		if (length >= 3) {
			LsPlaylist *created = (LsPlaylist *)lsAlloc(4, sizeof(LsPlaylist) + length + 1);

			if (created != 0) {
				LsPlaylist *tail;

				sceClibMemset(created, 0, sizeof(LsPlaylist));
				created->url = created->data;
				sceClibStrncpy(created->data, url, length);
				created->url[length] = 0;
				created->retryLimit = LS_PLAYLIST_RETRY_LIMIT;
				tail = g_lsPlaylistTail;
				created->next = 0;
				created->prev = tail;
				if (g_lsPlaylistTail != 0)
					g_lsPlaylistTail->next = created;
				else
					g_lsPlaylistHead = created;
				g_lsPlaylistTail = created;
				result = 0;
				*playlist = created;
			}
		}
	}
	return result;
}

int lsPlaylistDestroy(LsPlaylist *playlist)
{
	if (playlist != 0) {
		LsM3u8Program *program = playlist->programHead;

		while (program != 0) {
			LsM3u8Program *next = program->next;

			lsM3u8ProgramDestroy(program);
			program = next;
		}
		lsM3u8SegmentListDestroy(playlist, playlist->recordedHead);
		lsArenaFreeAll(&playlist->segmentArena);
		lsArenaFreeAll(&playlist->dateTimeArena);
		lsArenaFreeAll(&playlist->keyArena);
		if (playlist->prev != 0)
			playlist->prev->next = playlist->next;
		else
			g_lsPlaylistHead = playlist->next;
		if (playlist->next != 0)
			playlist->next->prev = playlist->prev;
		else
			g_lsPlaylistTail = playlist->prev;
		lsFree(playlist);
	}
	return LS_M3U8_ERROR_FAILED;
}

/* The program of the id, a new one at the end when there is none. */
int lsPlaylistGetProgram(LsPlaylist *playlist, int id, LsM3u8Program **program)
{
	LsM3u8Program *current;

	if (program == 0)
		return LS_M3U8_ERROR_FAILED;
	*program = 0;
	for (current = playlist->programHead; current != 0; current = current->next) {
		if (current->id == id) {
			*program = current;
			return 0;
		}
	}
	current = (LsM3u8Program *)lsAlloc(8, sizeof(LsM3u8Program));
	if (current == 0)
		return LS_M3U8_ERROR_MEMORY;
	lsM3u8ProgramInit(current, id);
	*program = current;
	lsPlaylistAppendProgram(playlist, current);
	return 0;
}

/* Strings alike, or both absent. */
static inline int lsM3u8StringsEqual(const char *string, const char *other)
{
	if (string == 0 && other == 0)
		return 1;
	return string != 0 && other != 0 && sceClibStrcmp(string, other) == 0;
}

int lsM3u8ProgramFindVariant(const LsM3u8Program *program, int bandwidth, const char *codecs, const char *url,
	int width, int height, LsM3u8Variant **variant)
{
	LsM3u8Variant *current;
	int result;

	if (program == 0 || variant == 0)
		return LS_M3U8_ERROR_FAILED;
	*variant = 0;
	result = LS_M3U8_ERROR_FAILED;
	for (current = program->variantHead; current != 0; current = current->next) {
		if (current->bandwidth == bandwidth && lsM3u8StringsEqual(current->codecs, codecs)
			&& lsM3u8StringsEqual(current->url, url) && current->width == width && current->height == height) {
			result = 0;
			*variant = current;
			break;
		}
	}
	return result;
}

int lsM3u8ProgramFindBandwidth(const LsM3u8Program *program, int bandwidth, LsM3u8Variant **variant)
{
	LsM3u8Variant *current;
	int result;

	if (program == 0 || variant == 0)
		return LS_M3U8_ERROR_FAILED;
	*variant = 0;
	result = LS_M3U8_ERROR_FAILED;
	for (current = program->variantHead; current != 0; current = current->next) {
		if (current->bandwidth == bandwidth) {
			*variant = current;
			return 0;
		}
	}
	return result;
}

int lsM3u8ProgramGetVariant(const LsM3u8Program *program, int index, LsM3u8Variant **variant)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (program != 0 && variant != 0) {
		LsM3u8Variant *current;

		*variant = 0;
		current = program->variantHead;
		while (index != 0 && current != 0) {
			index--;
			current = current->next;
		}
		if (current != 0) {
			*variant = current;
			return 0;
		}
	}
	return result;
}

/* Inserts the variant after those of no higher bandwidth. */
int lsM3u8ProgramInsertVariant(LsM3u8Program *program, LsM3u8Variant *variant)
{
	LsM3u8Variant *current;
	LsM3u8Variant *prev;

	if (program == 0 || variant == 0)
		return LS_M3U8_ERROR_FAILED;
	variant->program = program;
	prev = 0;
	for (current = program->variantHead; current != 0; current = current->next) {
		if (variant->bandwidth < current->bandwidth)
			break;
	}
	if (current != 0) {
		if (current == program->variantHead)
			program->variantHead = variant;
		else
			prev = current->prev;
		variant->next = current;
		current->prev = variant;
		if (prev != 0) {
			prev->next = variant;
			variant->prev = prev;
		}
	} else {
		LsM3u8Variant *tail = program->variantTail;

		if (tail != 0) {
			tail->next = variant;
			variant->prev = tail;
		} else {
			program->variantHead = variant;
		}
		program->variantTail = variant;
	}
	return 0;
}

int lsM3u8ProgramRemoveVariant(LsM3u8Program *program, LsM3u8Variant *variant)
{
	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	if (variant->prev == 0 && variant->next == 0 && variant != program->variantHead)
		return 0;
	if (variant->prev != 0)
		variant->prev->next = variant->next;
	else
		program->variantHead = variant->next;
	if (variant->next != 0)
		variant->next->prev = variant->prev;
	else
		program->variantTail = variant->prev;
	variant->next = 0;
	variant->prev = 0;
	return 0;
}

/* The variant of a #EXT-X-STREAM-INF: an alike one of the program, or a new one; the codecs are the
 * variant's from then on, freed when it already had them. */
int lsPlaylistAddVariant(LsPlaylist *playlist, int programId, int bandwidth, int masterIndex, char *codecs,
	const char *url, int width, int height, LsM3u8Variant **variant)
{
	LsM3u8Program *program = 0;
	LsM3u8Variant *found = 0;
	int result;

	if (playlist == 0 || variant == 0) {
		if (codecs != 0)
			lsFree(codecs);
		return LS_M3U8_ERROR_FAILED;
	}
	result = lsPlaylistGetProgram(playlist, programId, &program);
	if (program != 0) {
		if (lsM3u8ProgramFindVariant(program, bandwidth, codecs, url, width, height, &found) == 0) {
			result = 0;
			*variant = found;
		} else {
			lsM3u8VariantAlloc(&found);
			if (found != 0) {
				found->bandwidth = bandwidth;
				found->codecs = codecs;
				found->width = width;
				found->height = height;
				found->playlist = playlist;
				found->masterIndex = masterIndex;
				lsM3u8ProgramInsertVariant(program, found);
				*variant = found;
				return 0;
			}
		}
	}
	if (codecs != 0)
		lsFree(codecs);
	return result;
}

/* Puts the variant on the playlist's reloaded ones. */
int lsM3u8VariantActivate(LsM3u8Variant *variant)
{
	LsPlaylist *playlist;
	LsM3u8Variant *tail;

	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	playlist = variant->playlist;
	if (variant->activePrev != 0 || variant->activeNext != 0 || playlist->activeHead == variant)
		return 0;
	variant->activeNext = 0;
	variant->activePrev = 0;
	tail = playlist->activeTail;
	if (tail != 0) {
		variant->activePrev = tail;
		tail->activeNext = variant;
	} else {
		playlist->activeHead = variant;
	}
	playlist->activeTail = variant;
	return 0;
}

#define LS_M3U8_TRIM_VARIANTS	32	/* variants a trim sorts */

/* A variant in the trim's list, newest load first. */
typedef struct LsM3u8VariantAge {
	struct LsM3u8VariantAge *prev;
	struct LsM3u8VariantAge *next;
	SceUInt64 loadTime;
	LsM3u8Variant *variant;
} LsM3u8VariantAge;

/* Keeps the segments of the variants loaded last and frees the rest; a variant being reloaded is
 * flushed by the reload thread. */
void lsM3u8ProgramTrimVariants(LsM3u8Program *program)
{
	LsM3u8VariantAge ages[LS_M3U8_TRIM_VARIANTS];
	SceUInt32 keep = g_lsGlobals.loadedVariantsMax;
	LsM3u8Variant *current;

	if (keep != 0 && !(g_lsGlobals.flags & LS_FLAG_KEEP_VARIANTS) && (current = program->variant) != 0) {
		LsM3u8VariantAge *head = 0;
		LsM3u8VariantAge *tail = 0;
		LsM3u8VariantAge *age;
		LsM3u8Variant *variant;
		SceUInt32 count = 0;

		for (variant = program->variantHead; variant != 0; variant = variant->next) {
			LsM3u8VariantAge *position;

			if (count >= LS_M3U8_TRIM_VARIANTS || variant == current || variant->segmentHead == 0)
				continue;
			age = &ages[count++];
			age->prev = 0;
			age->next = 0;
			age->loadTime = variant->loadTime;
			age->variant = variant;
			for (position = head; position != 0; position = position->next) {
				if (position->loadTime <= variant->loadTime)
					break;
			}
			if (position != 0) {
				if (position->prev != 0)
					position->prev->next = age;
				else
					head = age;
				age->prev = position->prev;
				age->next = position;
				position->prev = age;
			} else {
				age->prev = tail;
				age->next = 0;
				if (tail != 0)
					tail->next = age;
				else
					head = age;
				tail = age;
			}
		}
		keep--;
		for (age = head; age != 0; age = age->next) {
			if (keep != 0) {
				keep--;
				continue;
			}
			variant = age->variant;
			if (!variant->reloading) {
				lsM3u8VariantDeactivate(variant);
				lsM3u8VariantClearSegments(variant->playlist, variant);
				lsM3u8VariantClearDateTimes(variant->playlist, variant);
			} else {
				variant->stopRequested = 1;
				variant->flushRequested = 1;
			}
		}
	}
}

#define LS_RELOAD_INTERVAL_DEFAULT	1000	/* milliseconds */
#define LS_RELOAD_DELAY_DEFAULT		1000
#define LS_RELOAD_TARGET_DURATIONS	3	/* the longest wait for a reload, in target durations */

/* The reload thread's polling interval: the delay's divisor nearest a 2000th of it, or a second. */
void lsPlaylistSetReloadInterval(LsPlaylist *playlist, int delay)
{
	int interval = playlist->reloadInterval;
	SceUInt32 fixed = g_lsGlobals.reloadIntervalMs;
	int value = interval;

	if (delay > 2000) {
		int candidate = delay / 2000 - 1000;

		if (candidate > 2000) {
			if (interval > candidate)
				value = candidate;
		} else {
			value = LS_RELOAD_INTERVAL_DEFAULT;
		}
	} else {
		value = LS_RELOAD_INTERVAL_DEFAULT;
	}
	if (delay % value != 0)
		value = LS_RELOAD_INTERVAL_DEFAULT;
	if (fixed != 0)
		value = fixed;
	if (interval != value)
		playlist->reloadInterval = value;
}

/* How long to wait before reloading: the last segment's duration, at most three target durations. */
int lsM3u8VariantGetReloadDelay(LsM3u8Variant *variant, SceUInt32 *delay)
{
	SceUInt32 value = 0;
	SceUInt32 target;
	SceUInt32 targetDuration;
	LsM3u8Segment *tail;
	LsPlaylist *playlist;

	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	target = LS_RELOAD_DELAY_DEFAULT;
	targetDuration = variant->targetDuration;
	tail = variant->segmentTail;
	playlist = variant->playlist;
	if (targetDuration != 0)
		target = targetDuration;
	target *= LS_RELOAD_TARGET_DURATIONS;
	if (tail != 0) {
		value = tail->duration;
		if (g_lsGlobals.flags & LS_FLAG_RELOAD_MINIMUM) {
			SceUInt32 minimum = playlist->reloadMinimum;

			if (minimum != 0 && minimum < targetDuration)
				value = minimum;
		}
	}
	if (value >= target)
		value = target;
	if (value == 0)
		value = LS_RELOAD_DELAY_DEFAULT;
	*delay = value;
	lsPlaylistSetReloadInterval(playlist, value);
	return 0;
}

/* Sets when the variant is due again: an unchanged playlist is retried at a growing share of the
 * target duration. */
int lsM3u8VariantScheduleReload(LsM3u8Variant *variant, SceUInt64 now)
{
	SceUInt32 delay = 0;
	int count;
	SceUInt32 fixed;
	SceUInt32 percent;

	lsM3u8VariantGetReloadDelay(variant, &delay);
	count = variant->reloadCount;
	fixed = g_lsGlobals.reloadIntervalMs;
	switch (count) {
	case 0:
		percent = 100;
		break;
	case 1:
		percent = 10;
		break;
	case 2:
		percent = 25;
		break;
	case 3:
		percent = 50;
		break;
	case 4:
		percent = 150;
		break;
	default:
		percent = 300;
		break;
	}
	if (count != 0) {
		if (fixed == 0)
			fixed = percent * variant->targetDuration / 100;
		variant->reloadTime = now + 1000 * fixed;
	} else {
		SceUInt32 wait = LS_RELOAD_TARGET_DURATIONS * variant->targetDuration;

		if (delay <= wait)
			wait = delay;
		variant->reloadTime = now + 1000 * wait + 1000 * g_lsGlobals.reloadExtraMs;
	}
	return LS_M3U8_ERROR_FAILED;
}

/* A load that moved the segments starts the count of unchanged reloads over. */
int lsM3u8VariantCountReload(LsM3u8Variant *variant, const LsM3u8Parser *parser)
{
	int count;

	if (variant == 0 || parser == 0)
		return LS_M3U8_ERROR_FAILED;
	if (parser->segmentCount != 0 && variant->changed)
		count = 0;
	else
		count = variant->reloadCount + 1;
	variant->reloadCount = count;
	return 0;
}

int lsM3u8VariantReloaded(LsM3u8Variant *variant, const LsM3u8Parser *parser, SceUInt64 now)
{
	LsM3u8Program *program;

	lsM3u8VariantCountReload(variant, parser);
	program = variant->program;
	program->updateTime = now;
	return lsM3u8VariantScheduleReload(variant, now);
}

bool lsM3u8VariantIsDue(const LsM3u8Variant *variant, SceUInt64 now)
{
	bool due = false;

	if (variant != 0 && !variant->endList && !variant->stopped) {
		if (!variant->loaded)
			return true;
		return now >= variant->reloadTime;
	}
	return due;
}

/* Frees what a failed or finished load gathered. */
int lsM3u8ParserClear(LsM3u8Parser *parser)
{
	LsPlaylist *playlist;

	if (parser == 0)
		return LS_M3U8_ERROR_FAILED;
	parser->keyHead = 0;
	parser->keyTail = 0;
	parser->lastKey = 0;
	parser->key = 0;
	playlist = parser->playlist;
	lsM3u8SegmentListDestroy(playlist, parser->segmentHead);
	lsM3u8DateTimeRelease(parser->playlist, parser->dateTimeHead);
	parser->segmentHead = 0;
	parser->segmentTail = 0;
	parser->dateTimeHead = 0;
	parser->dateTimeTail = 0;
	return 0;
}

#define LS_RELOAD_THREAD_STACK	0x8000
#define LS_RELOAD_POLL_DEFAULT	2000	/* milliseconds */
#define LS_RELOAD_POLL_BUSY	250
#define LS_RELOAD_WAIT_SLACK	100

int lsPlaylistReloadThread(void *arg);

/* Starts the thread that reloads the playlist's live variants. */
int lsPlaylistStartReload(LsPlaylist *playlist)
{
	if (playlist->reloadThread != 0)
		return 0;
	playlist->reloadSema = lsSemaCreate(256, "lsM3U8ReloadSema");
	if (playlist->reloadSema == 0)
		return LS_M3U8_ERROR_FAILED;
	playlist->reloadInterval = LS_RELOAD_POLL_DEFAULT;
	playlist->reloadStop = 0;
	playlist->reloadThread = lsThreadCreate(lsPlaylistReloadThread, playlist, LS_THREAD_PRIORITY_SAME,
		LS_RELOAD_THREAD_STACK, "lsM3U8ReloadThread");
	if (playlist->reloadThread == 0) {
		lsSemaDestroy(&playlist->reloadSema);
		return LS_M3U8_ERROR_FAILED;
	}
	return 0;
}

/* Takes what a load gathered: the segments replace the variant's unless the load went backwards
 * or brought the same ones. */
int lsM3u8VariantUpdate(LsM3u8Variant *variant, LsM3u8Parser *parser, SceUInt64 now)
{
	SceUInt32 lastSequence = 0;
	SceUInt32 lastNumber = 0;
	LsM3u8Segment *head;
	LsM3u8Segment *tail;
	LsM3u8Segment *newTail;
	LsM3u8DateTime *dateTimes;
	LsM3u8Program *program;
	SceUInt64 loadTime;
	char changed = 0;
	char wasEnded;

	if (variant == 0 || parser == 0)
		return LS_M3U8_ERROR_FAILED;
	head = variant->segmentHead;
	tail = variant->segmentTail;
	newTail = parser->segmentTail;
	program = variant->program;
	loadTime = parser->loadTime;
	if (tail != 0) {
		lastSequence = tail->sequence;
		lastNumber = tail->number;
	}
	dateTimes = variant->dateTimeHead;
	if (newTail != 0 && (newTail->number < lastNumber || newTail->sequence < lastSequence)) {
		SceUInt32 firstSequence = 0;
		SceUInt32 firstNumber = 0;
		LsM3u8Segment *newHead = parser->segmentHead;

		if (head != 0) {
			firstSequence = head->sequence;
			firstNumber = head->number;
		}
		if (newHead != 0 && newHead->number == firstNumber && newHead->sequence == firstSequence) {
			program->loadTime = loadTime;
			lsM3u8VariantReloaded(variant, parser, now);
			return 0;
		}
	}
	program->loadTime = loadTime;
	program->numberedVariant = parser->variantCount;
	wasEnded = 1;
	if (tail != 0)
		wasEnded = variant->endList;
	if (newTail != 0 && (newTail->number != lastNumber || newTail->sequence != lastSequence))
		changed = 1;
	variant->changed = changed;
	if (parser->targetDuration == 0 && variant->targetDuration == 0 && head != 0)
		variant->targetDuration = head->duration;
	else if (parser->targetDuration != 0)
		variant->targetDuration = parser->targetDuration;
	variant->updated = 1;
	variant->endList = parser->endList;
	if (parser->numberJumped)
		program->numberJumped = 1;
	variant->cacheAllowed = parser->noCache == 0;
	variant->segmentsUpdated = 1;
	variant->segmentHead = parser->segmentHead;
	variant->segmentTail = newTail;
	parser->segmentHead = 0;
	parser->segmentTail = 0;
	if (parser->dateTimeHead != 0) {
		variant->dateTimeHead = parser->dateTimeHead;
		variant->dateTimeTail = parser->dateTimeTail;
		parser->dateTimeHead = 0;
		parser->dateTimeTail = 0;
	}
	variant->duration = parser->duration;
	variant->numberOffset = parser->numberOffset;
	variant->numberOffsetSet = parser->numberOffsetSet;
	lsM3u8VariantReloaded(variant, parser, now);
	variant->loaded = 1;
	if (!variant->endList) {
		lsPlaylistStartReload(variant->playlist);
	} else if (!wasEnded) {
		LsPlaylist *playlist = variant->playlist;

		if (playlist->reloadThread != 0)
			playlist->reloadStop = 1;
	}
	if (head != 0)
		lsM3u8SegmentListDestroy(variant->playlist, head);
	if (dateTimes != 0)
		lsM3u8DateTimeRelease(variant->playlist, dateTimes);
	return 0;
}

/* Whether a load left the variant without segments to play. */
bool lsM3u8ParserIsEmpty(const LsM3u8Variant *variant, const LsM3u8Parser *parser)
{
	if (variant == 0 || parser == 0)
		return false;
	return !parser->hasSegments || (parser->endList && variant->segmentHead == 0 && parser->segmentHead == 0);
}

/* Reads "YYYYMMDDhhmmss"; answers how many of the six fields it read. The time fields all come
 * from the hour's digits. */
int lsM3u8ParseCompactDateTime(const char *text, int *year, int *month, int *day, int *hour, int *minute,
	int *second)
{
	const char *time;

	if (text == 0 || year == 0 || month == 0 || day == 0 || hour == 0 || minute == 0 || second == 0)
		return 0;
	if (lsUtilParseDecimal(text, 4, year) == -1)
		return 0;
	if (lsUtilParseDecimal(&text[4], 2, month) == -1)
		return 1;
	if (lsUtilParseDecimal(&text[6], 2, day) == -1)
		return 2;
	time = &text[8];
	if (lsUtilParseDecimal(time, 2, hour) == -1)
		return 3;
	if (lsUtilParseDecimal(time, 2, minute) == -1)
		return 4;
	if (lsUtilParseDecimal(time, 2, second) == -1)
		return 5;
	return 6;
}

#define LS_M3U8_URL_TIME_DIGITS	14	/* "YYYYMMDDhhmmss" before a segment URL's extension */

/* The time a segment URL names before its extension, in milliseconds of a calendar of 31-day
 * months; -1 when it names none. */
SceInt64 lsM3u8UrlTime(const char *url)
{
	const char *end;
	SceInt64 time;
	int year;
	int month;
	int day;
	int hour;
	int minute;
	int second;

	end = sceClibStrstr(url, ".ts");
	if (end == 0) {
		end = sceClibStrstr(url, ".TS");
		if (end == 0)
			end = url + lsUtilStrlen(url);
	}
	if (end == 0) {
		end = sceClibStrstr(url, ".aac");
		if (end == 0) {
			end = sceClibStrstr(url, ".AAC");
			if (end == 0) {
				end = sceClibStrstr(url, ".ac3");
				if (end == 0) {
					end = sceClibStrstr(url, ".AC3");
					if (end == 0)
						end = url + lsUtilStrlen(url);
				}
			}
		}
	}
	if (end == 0)
		return -1;
	time = -1;
	if (end - url < LS_M3U8_URL_TIME_DIGITS)
		return time;
	end -= LS_M3U8_URL_TIME_DIGITS;
	if (lsM3u8ParseCompactDateTime(end, &year, &month, &day, &hour, &minute, &second) == 6) {
		SceUInt32 count = 0;

		while (*end >= '0' && *end <= '9') {
			count++;
			end++;
			if (count >= LS_M3U8_URL_TIME_DIGITS) {
				time = ((((((SceInt64)year * 12 + month) * 31 + day) * 24 + hour) * 60 + minute) * 60 + second)
					* 1000;
				break;
			}
		}
	}
	return time;
}

/* Places the loaded segments in time: by their #EXT-X-PROGRAM-DATE-TIME stamps, counting the
 * segments a gap skipped, or by the times their URLs name. */
int lsM3u8ProgramUpdateTimes(LsM3u8Program *program, LsM3u8Parser *parser)
{
	LsM3u8Segment *head = parser->segmentHead;

	if (head == 0)
		return 0;
	if (program != 0) {
		program->lastSequence = parser->lastSequence;
		program->firstNumber = parser->firstNumber;
		program->firstSequence = parser->firstSequence;
		program->lastNumber = parser->lastNumber;
	}
	if ((parser->flags & LS_PLAYLIST_DATE_TIMES) && parser->dateTimeHead != 0) {
		SceInt64 first = 0;
		SceInt64 latest;
		SceInt64 previous;
		SceInt64 origin;
		SceUInt64 limit;
		LsM3u8Segment *segment;
		SceUInt32 total;
		SceUInt32 run;

		if (head->dateTime == 0) {
			SceUInt32 offset = 0;
			LsM3u8DateTime *dateTime;

			segment = head;
			while ((dateTime = segment->dateTime) == 0 && segment->next != 0) {
				offset += segment->duration;
				segment = segment->next;
			}
			if (segment != 0 && dateTime != 0 && dateTime->time > (SceInt64)offset)
				first = dateTime->time - offset;
		} else {
			first = head->dateTime->time;
			if (parser->numberJumped && parser->time > program->firstTime) {
				program->firstTime = parser->time;
				if (first > program->firstStart)
					program->firstStart = first;
			}
		}
		if (program != 0) {
			if (program->firstTime < 0)
				program->firstTime = parser->time;
			if (program->firstStart < 0)
				program->firstStart = first;
		}
		latest = first;
		head->start = 0;
		previous = first;
		origin = first;
		if (program != 0 && program->firstStart >= 0) {
			latest = program->firstStart;
			head->start = first - program->firstStart;
		}
		limit = head->duration + 1000;
		run = 1;
		segment = head->next;
		if (segment != 0) {
			int skipped = 0;

			do {
				LsM3u8DateTime *dateTime = segment->dateTime;
				LsM3u8Segment *prev = segment->prev;

				if (dateTime != 0) {
					SceInt64 time = dateTime->time;
					SceUInt64 span;

					if (prev != 0) {
						int gap = 0;

						if (prev->dateTime != 0 && prev->dateTime != dateTime) {
							if (!(segment->flags & LS_M3U8_SEGMENT_DISCONTINUITY)) {
								SceUInt64 half = parser->targetDuration >> 1;
								SceInt64 delta = time - previous;

								if ((SceInt64)(half * run) > delta
									|| (SceInt64)limit < delta) {
									gap = 1;
									parser->gapCount++;
								}
							}
							previous = time;
						}
						if (gap || (segment->flags & LS_M3U8_SEGMENT_DISCONTINUITY) || time <= latest
							|| prev->dateTime == dateTime) {
							int start = prev->duration + prev->start;

							segment->start = start;
							if ((segment->flags & LS_M3U8_SEGMENT_DISCONTINUITY) && prev->dateTime != 0
								&& prev->dateTime != dateTime) {
								SceInt64 missing = time - origin - start;

								if (missing < 0) {
									parser->gapCount++;
								} else if (missing > 0) {
									segment->start = start + missing;
									skipped += missing / segment->duration;
								}
							}
							span = segment->duration + 1000;
							if (prev->dateTime != dateTime)
								latest = time;
						} else {
							segment->start = time - origin;
							span = segment->duration + 1000;
						}
					} else {
						segment->start = time - origin;
						span = segment->duration + 1000;
					}
					if (prev != 0 && prev->dateTime != dateTime) {
						run = 1;
						limit = span;
					} else {
						run++;
						limit += span;
					}
				} else if (prev != 0) {
					segment->start = prev->duration + prev->start;
				}
				segment->number += skipped;
				segment = segment->next;
			} while (segment != 0);
		}
		total = 0;
		for (segment = head; segment != 0; segment = segment->next) {
			LsM3u8Segment *next = segment->next;

			if (next != 0 && !(segment->flags & LS_M3U8_SEGMENT_FRACTIONAL)
				&& !(next->flags & LS_M3U8_SEGMENT_DISCONTINUITY)) {
				SceUInt32 maximum;

				segment->duration = next->start - segment->start;
				maximum = LS_RELOAD_TARGET_DURATIONS * parser->targetDuration;
				if (segment->duration > maximum) {
					parser->clipCount++;
					segment->duration = maximum;
					next->start = segment->start + maximum;
				}
			}
			total += segment->duration;
			if (next != 0 && (next->flags & LS_M3U8_SEGMENT_DISCONTINUITY))
				total = next->start;
		}
		parser->duration = total;
	} else if ((!parser->endList && g_lsM3u8MediaTimes) || (parser->endList && g_lsM3u8MasterTimes)) {
		SceInt64 time = lsM3u8UrlTime(head->url);

		if (time >= 0) {
			LsM3u8Segment *segment = parser->segmentHead;
			SceUInt32 total;

			segment->start = 0;
			if (program != 0) {
				if (program->dateTimeOffset == 0) {
					program->dateTimeOffset = time / 1000;
					program->firstTime = time;
				} else {
					segment->start = time - program->firstTime;
					time = program->firstTime;
				}
			}
			for (segment = segment->next; segment != 0; segment = segment->next) {
				SceInt64 named = lsM3u8UrlTime(segment->url);

				if ((named < 0 || named <= time) && segment->prev != 0)
					segment->start = segment->prev->start + segment->prev->duration;
				else
					segment->start = named - time;
			}
			total = 0;
			for (segment = parser->segmentHead; segment != 0; segment = segment->next) {
				if (segment->next != 0)
					segment->duration = segment->next->start - segment->start;
				total += segment->duration;
			}
			parser->duration = total;
		}
	} else if (program != 0 && parser->time > program->firstTime) {
		program->firstTime = parser->time;
	}
	return 0;
}

/* Stores an #EXT-X-STREAM-INF attribute's value. */
int lsM3u8ParseAttribute(const char *buffer, int id, int offset, SceSize length, int *bandwidth, int *programId,
	char **codecs, int *width, int *height)
{
	char number[LS_M3U8_NUMBER_MAX + 1];
	char value[LS_M3U8_VALUE_MAX];

	if (buffer == 0 || bandwidth == 0 || programId == 0 || codecs == 0 || width == 0 || height == 0)
		return LS_M3U8_ERROR_FAILED;
	if (length == 0)
		return 0;
	if (id != LS_M3U8_ATTRIBUTE_CODECS) {
		if (length >= LS_M3U8_VALUE_MAX)
			return LS_M3U8_ERROR_FAILED;
		sceClibMemcpy_safe(value, &buffer[offset], length);
		value[length] = 0;
	}
	switch (id) {
	case LS_M3U8_ATTRIBUTE_BANDWIDTH:
		*bandwidth = lsUtilAtoi(value);
		break;
	case LS_M3U8_ATTRIBUTE_PROGRAM_ID:
		*programId = lsUtilAtoi(value);
		break;
	case LS_M3U8_ATTRIBUTE_CODECS: {
		const char *text;
		char *copy;

		if (*codecs != 0) {
			lsFree(*codecs);
			*codecs = 0;
		}
		text = &buffer[offset];
		if (*text == '"') {
			text++;
			length--;
		}
		if (text[length - 1] == '"')
			length--;
		copy = (char *)lsAlloc(1, length + 1);
		*codecs = copy;
		if (copy == 0)
			return LS_M3U8_ERROR_MEMORY;
		sceClibMemcpy_safe(copy, text, length);
		(*codecs)[length] = 0;
		break;
	}
	case LS_M3U8_ATTRIBUTE_RESOLUTION: {
		const char *cursor = value;
		char *digit = number;
		int count = 0;

		while (lsUtilIsDigit(*cursor)) {
			*digit++ = *cursor++;
			count++;
			if (count > LS_M3U8_NUMBER_MAX)
				return 0;
		}
		if (count > 0) {
			number[count] = 0;
			*width = lsUtilAtoi(number);
			if (*cursor++ == 'x') {
				digit = number;
				count = 0;
				while (lsUtilIsDigit(*cursor)) {
					*digit++ = *cursor++;
					count++;
					if (count > LS_M3U8_NUMBER_MAX)
						return 0;
				}
				if (count > 0) {
					number[count] = 0;
					*height = lsUtilAtoi(number);
				}
			}
		}
		break;
	}
	}
	return 0;
}

/* The id of the attribute name at the offset, none when it is unknown. */
int lsM3u8FindAttribute(const char *buffer, int offset, SceSize length, int *id)
{
	int index;
	int result;

	if (buffer == 0 || id == 0)
		return LS_M3U8_ERROR_FAILED;
	*id = LS_M3U8_ATTRIBUTE_NONE;
	result = LS_M3U8_ERROR_FAILED;
	for (index = 0; s_lsM3u8Attributes[index].name != 0; index++) {
		if (length >= s_lsM3u8Attributes[index].length
			&& sceClibStrncasecmp(&buffer[offset], s_lsM3u8Attributes[index].name,
				s_lsM3u8Attributes[index].length) == 0) {
			*id = s_lsM3u8Attributes[index].id;
			return 0;
		}
	}
	return result;
}

/* Reads an attribute list: NAME=value pairs separated by commas, quoted values keeping theirs. */
int lsM3u8ParseAttributes(const char *buffer, int *position, int *bandwidth, int *programId, char **codecs,
	int *width, int *height)
{
	enum { STATE_SPACE = 1, STATE_NAME, STATE_VALUE };
	int length = 0;
	int id = LS_M3U8_ATTRIBUTE_NONE;
	int skip = 0;
	int state;
	SceUInt32 start;
	char previous;
	char character;

	if (buffer == 0 || position == 0 || bandwidth == 0 || programId == 0 || codecs == 0)
		return LS_M3U8_ERROR_FAILED;
	state = STATE_NAME;
	character = buffer[*position];
	start = *position;
	previous = 0;
	if (character == 0)
		return LS_M3U8_ERROR_FAILED;
	while (character != '\n' && character != '\r') {
		int counted = 1;

		if (character == '=' && state == STATE_NAME) {
			if (length > 0) {
				int found;

				skip = 0;
				lsM3u8FindAttribute(buffer, start, length, &found);
				switch (found) {
				case LS_M3U8_ATTRIBUTE_BANDWIDTH:
				case LS_M3U8_ATTRIBUTE_PROGRAM_ID:
				case LS_M3U8_ATTRIBUTE_CODECS:
				case LS_M3U8_ATTRIBUTE_RESOLUTION:
					break;
				default:
					skip = 1;
					break;
				}
				start += length + 1;
				length = 0;
				id = found;
				state = STATE_VALUE;
			}
			counted = 0;
		}
		if (state == STATE_SPACE && !lsUtilIsSpace(character)) {
			state = STATE_NAME;
			start += length;
			length = 0;
		}
		if (character == ',' && state == STATE_VALUE
			&& (buffer[start] != '"' || (previous == '"' && start + 1 < (SceUInt32)*position))) {
			if (length > 0 && !skip)
				lsM3u8ParseAttribute(buffer, id, start, length, bandwidth, programId, codecs, width, height);
			state = STATE_SPACE;
		}
		if (counted)
			length++;
		(*position)++;
		previous = character;
		character = buffer[*position];
		if (character == 0)
			break;
	}
	if (state == STATE_VALUE && length > 0 && !skip)
		lsM3u8ParseAttribute(buffer, id, start, length, bandwidth, programId, codecs, width, height);
	return LS_M3U8_ERROR_FAILED;
}

/* #EXT-X-STREAM-INF: a variant of a master playlist, its URI on the next line. */
int lsM3u8ParseStreamInf(LsPlaylist *playlist, const char *buffer, int *position, LsM3u8Parser *parser)
{
	LsM3u8Variant *variant = 0;
	int bandwidth = 0;
	int programId = 0;
	int width = 0;
	int height = 0;
	char *codecs = 0;
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist != 0 && buffer != 0 && position != 0 && buffer[*position] == ':') {
		char character;

		(*position)++;
		lsM3u8SkipSpace(buffer, position);
		lsM3u8ParseAttributes(buffer, position, &bandwidth, &programId, &codecs, &width, &height);
		character = buffer[*position];
		if (character != 0) {
			const char *text;
			int length;

			lsM3u8NextLine(buffer, position);
			if (lsM3u8ParseUri(buffer, position, &text, &length) == 0) {
				char *uri = (char *)lsAlloc(1, length + 1);

				if (uri != 0) {
					char *url = 0;
					SceSize size = 0;

					sceClibStrncpy(uri, text, length);
					uri[length] = 0;
					lsM3u8ResolveUrl(playlist->url, lsUtilStrlen(playlist->url), uri, lsUtilStrlen(uri), &url,
						&size);
					if (url == 0) {
						url = (char *)lsAlloc(1, length + 1);
						sceClibStrncpy(url, uri, length);
						url[length] = 0;
					}
					if (lsPlaylistAddVariant(playlist, programId, bandwidth, parser->variantCount, codecs, url,
						width, height, &variant) != 0) {
						lsFree(uri);
						return result;
					}
					variant->uri = uri;
					variant->url = url;
					parser->isMaster = 1;
					parser->variantCount++;
					result = 0;
				} else {
					result = LS_M3U8_ERROR_MEMORY;
				}
			}
			lsM3u8NextLine(buffer, position);
		}
	}
	return result;
}

/* Handles the tag a line starts with. */
int lsM3u8ParseLine(LsPlaylist *playlist, const char *buffer, int *position, int tag, LsM3u8Parser *parser)
{
	int result = 0;

	if (playlist == 0 || buffer == 0 || position == 0 || parser == 0)
		return LS_M3U8_ERROR_FAILED;
	switch (tag) {
	case LS_M3U8_TAG_M3U:
		parser->headerSeen = 1;
		lsM3u8NextLine(buffer, position);
		break;
	case LS_M3U8_TAG_VERSION:
		result = lsM3u8ParseVersion(buffer, position, parser);
		break;
	case LS_M3U8_TAG_INF:
		result = lsM3u8ParseInf(buffer, position, parser);
		break;
	case LS_M3U8_TAG_TARGET_DURATION:
		result = lsM3u8ParseTargetDuration(buffer, position, parser);
		break;
	case LS_M3U8_TAG_MEDIA_SEQUENCE:
		result = lsM3u8ParseMediaSequence(buffer, position, parser);
		break;
	case LS_M3U8_TAG_KEY:
		result = lsM3u8ParseKey(buffer, position, parser);
		break;
	case LS_M3U8_TAG_PROGRAM_DATE_TIME:
		result = lsM3u8ParseProgramDateTime(buffer, position, parser);
		break;
	case LS_M3U8_TAG_ENDLIST:
		parser->numberJumped = 0;
		parser->endList = 1;
		lsM3u8NextLine(buffer, position);
		break;
	case LS_M3U8_TAG_STREAM_INF:
		result = lsM3u8ParseStreamInf(playlist, buffer, position, parser);
		break;
	case LS_M3U8_TAG_DISCONTINUITY:
		parser->discontinuity = 1;
		lsM3u8NextLine(buffer, position);
		break;
	case LS_M3U8_TAG_ALLOW_CACHE:
		result = lsM3u8ParseAllowCache(buffer, position, parser);
		break;
	default:
		lsM3u8NextLine(buffer, position);
		break;
	}
	return result;
}

int lsM3u8ParserInit(LsM3u8Parser *parser)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (parser != 0) {
		sceClibMemset(parser, 0, sizeof(LsM3u8Parser));
		parser->firstNumber = -1;
		parser->lastNumber = -1;
		parser->sequence = 0;
		parser->firstSequence = 0;
		parser->lastSequence = 0;
		parser->servedNumber = -1;
		parser->numberedVariant = -1;
		return 0;
	}
	return result;
}

/*
 * Parses a loaded playlist into the variant, or into a variant it adds when there is none and the
 * playlist has segments; a master playlist adds its variants and numbers them per program.
 */
int lsPlaylistParse(const char *buffer, SceSize size, LsPlaylist *playlist, LsM3u8Variant *variant, SceUInt64 now)
{
	int position;
	int tag;
	LsM3u8Variant *created;
	LsM3u8Program local;
	LsM3u8Parser parser;
	LsM3u8Program *program;
	SceUInt64 loadTime;
	int result;

	if (buffer == 0 || playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	if (playlist->session == 0)
		return LS_M3U8_ERROR_NO_SESSION;
	created = 0;
	position = 0;
	loadTime = sceKernelGetProcessTimeWide();
	lsM3u8ParserInit(&parser);
	parser.loadTime = loadTime;
	parser.playlist = playlist;
	parser.flags = playlist->flags;
	if (g_lsGlobals.cache != 0) {
		LsSession *session = playlist->session;

		if (session->cacheAllowed && (g_lsGlobals.flags & LS_FLAG_CACHE_PLAYLISTS) &&
			!(session->flags & LS_SESSION_FLAG_NO_CACHE))
			parser.local = 1;
	}
	lsM3u8ProgramInit(&local, 0);
	program = &local;
	if (variant != 0) {
		int sequence;
		int number;
		int lastSequence;
		int firstNumber;
		int lastNumber;
		int numberedVariant;

		program = variant->program;
		number = program->firstNumber;
		if (number < 0) {
			number = 0;
			firstNumber = -1;
			parser.time = 0;
			sequence = 0;
			lastNumber = -1;
			lastSequence = sequence;
			numberedVariant = lastNumber;
		} else {
			sequence = program->firstSequence;
			lastSequence = program->lastSequence;
			firstNumber = number;
			lastNumber = program->lastNumber;
			numberedVariant = program->numberedVariant;
			parser.firstStart = program->loadTime;
			parser.time = program->firstTime;
		}
		parser.sequence = sequence;
		parser.number = number;
		parser.firstSequence = sequence;
		parser.lastSequence = lastSequence;
		parser.firstNumber = firstNumber;
		parser.lastNumber = lastNumber;
		parser.variantCount = variant->masterIndex;
		parser.numberedVariant = numberedVariant;
		parser.numberOffset = variant->numberOffset;
		parser.servedNumber = program->servedNumber;
		parser.baseUrl = variant->url;
		parser.numberOffsetSet = variant->numberOffsetSet;
	}
	if (parser.baseUrl == 0)
		parser.baseUrl = playlist->url;
	lsMutexUnlock(g_lsM3u8Lock);
	result = LS_M3U8_ERROR_FAILED;
	while ((SceSize)position < size - 1 && lsM3u8ParseTag(buffer, &position, &tag) == 0 && !parser.endList) {
		result = lsM3u8ParseLine(playlist, buffer, &position, tag, &parser);
		if (result != 0) {
			lsMutexLock(g_lsM3u8Lock, 0);
			lsM3u8ParserClear(&parser);
			return result;
		}
	}
	lsM3u8ProgramUpdateTimes(program, &parser);
	if (parser.gapCount != 0 && playlist->gapCount == 0)
		playlist->gapCount = parser.gapCount;
	if (parser.clipCount != 0 && playlist->clipCount == 0)
		playlist->clipCount = parser.clipCount;
	if (playlist->reloadStop) {
		lsM3u8ParserClear(&parser);
		return LS_M3U8_ERROR_FAILED;
	}
	lsMutexLock(g_lsM3u8Lock, 0);
	if (parser.isMaster) {
		LsM3u8Program *each;

		for (each = playlist->programHead; each != 0; each = each->next) {
			LsM3u8Variant *entry = each->variantHead;
			int index;

			for (index = 0; entry != 0; entry = entry->next)
				entry->index = index++;
		}
	}
	if (variant != 0) {
		char empty = !parser.hasSegments ||
			(parser.endList && variant->segmentHead == 0 && parser.segmentHead == 0);

		result = 0;
		if (empty)
			result = LS_M3U8_ERROR_INVALID;
		lsM3u8VariantUpdate(variant, &parser, now);
	} else if (parser.segmentHead != 0) {
		if (lsPlaylistAddVariant(playlist, 0, 0, 0, 0, 0, 0, 0, &created) == 0 && created != 0)
			lsM3u8VariantUpdate(created, &parser, now);
	} else if (!parser.isMaster && !parser.hasSegments) {
		result = LS_M3U8_ERROR_INVALID;
	}
	lsM3u8ParserClear(&parser);
	return result;
}

/* Fetches and parses a playlist for the variant, or for the playlist itself without one. */
int lsPlaylistLoad(const char *url, LsPlaylist *playlist, LsM3u8Variant *variant)
{
	char *joined = 0;
	char *data;
	SceUInt32 size;
	char freeData;
	struct LsIoNode **io;
	LsHttpHandle **handle;
	SceUInt64 now;
	int error;
	int result;

	if (url == 0 || playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	if (playlist->session == 0)
		return LS_M3U8_ERROR_NO_SESSION;
	freeData = 1;
	data = 0;
	size = 0;
	now = sceKernelGetProcessTimeWide();
	if (variant != 0) {
		variant->loading = 1;
		if (variant->query != 0 && sceClibStrchr(url, '?') == 0 && sceClibStrchr(url, '&') == 0) {
			SceSize urlLength = lsUtilStrlen(url);
			SceSize queryLength = lsUtilStrlen(variant->query);

			joined = (char *)lsAlloc(1, queryLength + urlLength + 1);
			if (joined == 0)
				return LS_M3U8_ERROR_MEMORY;
			sceClibMemcpy_safe(joined, url, urlLength);
			sceClibMemcpy_safe(&joined[urlLength], variant->query, queryLength + 1);
			url = joined;
		}
	}
	io = &playlist->io;
	handle = &playlist->handle;
	if (variant != 0) {
		io = &variant->io;
		handle = &variant->handle;
	}
	error = lsPlaylistFetch(url, &data, &size, &freeData, io, handle, playlist->session, playlist);
	if (variant != 0)
		variant->loading = 0;
	if (error == -19 && size >= 64)
		error = 0;
	if (error == 0 && data != 0 && size != 0) {
		result = lsPlaylistParse(data, size, playlist, variant, now);
		if (result != 0) {
			if (variant != 0) {
				variant->loadTime = now;
				variant->failureCount = 0;
				variant->failed = 1;
				variant->timedOut = 0;
			}
			result = LS_M3U8_ERROR_INVALID;
		} else if (variant != 0) {
			variant->loadTime = now;
			variant->failed = 0;
			variant->failureCount = 0;
			variant->timedOut = 0;
		}
	} else {
		switch (error) {
		case -23:
			result = LS_M3U8_ERROR_REFUSED;
			break;
		case -18:
		case -10:
			result = LS_M3U8_ERROR_RETRY;
			break;
		case -16:
			result = LS_M3U8_ERROR_CANCELLED;
			break;
		case -14:
			result = LS_M3U8_ERROR_TIMEOUT;
			break;
		case -12:
			result = LS_M3U8_ERROR_MEMORY;
			break;
		case -11:
			result = LS_M3U8_ERROR_NO_SESSION;
			break;
		case -9:
		case -7:
			result = LS_M3U8_ERROR_NOT_FOUND;
			break;
		default:
			result = LS_M3U8_ERROR_LOAD;
			break;
		}
		if (variant != 0) {
			if (error == -14) {
				variant->timedOut = 1;
				variant->failureCount = playlist->retryLimit + 1;
			} else {
				variant->timedOut = 0;
				if (error != -11)
					variant->failureCount++;
			}
		}
	}
	if (joined != 0)
		lsFree(joined);
	if (data != 0 && freeData)
		lsFree(data);
	return result;
}

/*
 * Tells the session listening at index about the variant's load: the program, the variant, the
 * bandwidth and the numbers of the segment to start from (two target durations from a live
 * playlist's end), with the first and last ones loaded. A recording session hears only about the
 * recorded segments, other sessions only about the variant's.
 */
void lsM3u8VariantNotify(LsM3u8Variant *variant, int index, char recording)
{
	LsM3u8Program *program;
	LsPlaylist *playlist;
	LsSession *session;
	LsPlaylistListener listener;
	LsM3u8Segment *segment;
	char sessionRecording;

	if (variant == 0)
		return;
	program = variant->program;
	if (program == 0)
		return;
	playlist = variant->playlist;
	session = playlist->listenerSessions[index];
	if (session == 0)
		return;
	sessionRecording = 0;
	if (!variant->endList || playlist->recordedHead != 0) {
		if (session->flags & LS_SESSION_FLAG_RECORDING)
			sessionRecording = 1;
		if (sessionRecording != recording)
			return;
	}
	listener = playlist->listeners[index];
	if (listener == 0)
		return;
	segment = sessionRecording ? playlist->recordedTail : variant->segmentTail;
	if (!variant->endList) {
		LsM3u8Segment *previous;
		SceUInt32 duration;

		if (segment == 0)
			return;
		previous = segment->prev;
		duration = segment->duration;
		if (previous == 0)
			return;
		duration += previous->duration;
		segment = previous->prev;
		if (segment == 0)
			return;
		duration += segment->duration;
		if (segment->prev != 0) {
			SceUInt32 limit = 2 * variant->targetDuration / 1000;

			for (; duration / 1000 < limit; duration += segment->duration) {
				previous = segment->prev;
				if (previous == 0)
					break;
				segment = previous;
			}
		}
	}
	if (segment != 0) {
		int sequence = segment->sequence;
		int number = segment->number;
		int programId = program->id;
		int bandwidth = 0;
		int variantIndex = variant->index;
		int firstSequence;
		int firstNumber;
		int lastNumber;

		if (sessionRecording) {
			LsM3u8Segment *head = playlist->recordedHead;
			LsM3u8Segment *tail = playlist->recordedTail;

			firstSequence = head->sequence;
			firstNumber = head->number;
			lastNumber = tail->number;
			if (segment->bandwidth >= 0)
				bandwidth = segment->bandwidth;
		} else {
			LsM3u8Segment *head = variant->segmentHead;

			firstSequence = head->sequence;
			firstNumber = head->number;
			lastNumber = variant->segmentTail->number;
			bandwidth = variant->bandwidth;
		}
		lsMutexUnlock(g_lsM3u8Lock);
		listener(programId, variantIndex, bandwidth, sequence, number, firstSequence, firstNumber, lastNumber,
			session);
		lsMutexLock(g_lsM3u8Lock, 0);
	}
}

/* The URL a variant loads from: its resolved one, its URI, or the playlist's. */
static inline const char *lsM3u8VariantGetUrl(const LsM3u8Variant *variant)
{
	const char *url = variant->uri;

	if (variant->url != 0)
		url = variant->url;
	if (url == 0)
		url = variant->playlist->url;
	return url;
}

/* Tells every listener about the variant, starting over when one closes or opens meanwhile. */
static inline void lsPlaylistNotifyListeners(LsPlaylist *playlist, LsM3u8Variant *variant, char recording)
{
	SceUInt32 count = playlist->listenerCount;
	char changed = 0;

	do {
		SceUInt32 index;

		for (index = 0; index < count; index++) {
			SceUInt32 before = count;

			lsM3u8VariantNotify(variant, index, recording);
			count = playlist->listenerCount;
			changed = count != before;
			if (changed)
				break;
		}
	} while (changed);
}

/* Loads the variant and makes it the program's. */
int lsM3u8ProgramLoadVariant(LsM3u8Program *program, LsM3u8Variant *variant)
{
	const char *url;
	char reloading = 0;
	int result;

	if (variant == 0)
		return 0;
	url = lsM3u8VariantGetUrl(variant);
	if (variant->playlist->reloadThread != 0)
		reloading = 1;
	result = lsPlaylistLoad(url, variant->playlist, variant);
	if (result == 0) {
		LsM3u8Variant *previous = program->variant;

		if (previous != 0)
			result = lsM3u8VariantStop(previous);
		program->variant = variant;
		if (previous != 0)
			lsM3u8ProgramTrimVariants(program);
		if (reloading)
			lsSemaSignal(variant->playlist->reloadSema);
		lsPlaylistNotifyListeners(variant->playlist, variant, 0);
	}
	return result;
}

static inline void lsPlaylistMarkReloads(LsPlaylist *playlist, const volatile int *stop)
{
	LsM3u8Variant *variant;

	if (stop != 0 && *stop != 0)
		return;
	for (variant = playlist->activeHead; variant != 0; variant = variant->activeNext) {
		variant->reloading = 1;
		variant->reloadRequested = 1;
	}
}

/* Retires the variants a switch or a trim asked to stop once their reload is over. */
static inline void lsPlaylistFinishReloads(LsPlaylist *playlist, const volatile int *stop)
{
	LsM3u8Variant *variant;

	if (stop != 0 && *stop != 0)
		return;
	variant = playlist->activeHead;
	while (variant != 0) {
		LsPlaylist *owner;

		variant->reloading = 0;
		variant->reloadRequested = 0;
		if (variant->stopRequested && (owner = variant->playlist) != 0 && owner->program != 0
			&& owner->program->variant != variant) {
			LsM3u8Variant *stopped = variant;

			variant = variant->activeNext;
			stopped->stopRequested = 0;
			lsM3u8VariantDeactivate(stopped);
			stopped->stopped = 0;
			if (stopped->flushRequested) {
				lsM3u8VariantClearSegments(playlist, stopped);
				lsM3u8VariantClearDateTimes(playlist, stopped);
			}
		} else {
			variant->stopRequested = 0;
			variant->flushRequested = 0;
			variant->stopped = 0;
			variant = variant->activeNext;
		}
	}
}

/* Reloads the due variants; answers nonzero, the lock released, when the thread is to stop. */
static inline int lsPlaylistReloadVariants(LsPlaylist *playlist, SceUInt32 *timeout)
{
	do {
		LsM3u8Variant *variant;
		SceUInt64 now;

		for (variant = playlist->activeHead; variant != 0; variant = variant->activeNext) {
			if (variant->reloading && variant->reloadRequested)
				break;
		}
		if (variant == 0)
			break;
		variant->reloadRequested = 0;
		if (variant->failureCount > playlist->retryLimit)
			continue;
		now = sceKernelGetProcessTimeWide();
		if (!variant->endList && !variant->stopped && (!variant->loaded || now >= variant->reloadTime)) {
			const char *url = lsM3u8VariantGetUrl(variant);
			int result;

			*timeout = LS_RELOAD_POLL_BUSY;
			if (playlist->reloadStop) {
				lsMutexUnlock(g_lsM3u8Lock);
				return 1;
			}
			result = lsPlaylistLoad(url, variant->playlist, variant);
			if (result == 0) {
				lsPlaylistNotifyListeners(playlist, variant, 0);
			} else if (result == LS_M3U8_ERROR_RETRY
				|| (result == LS_M3U8_ERROR_LOAD && variant->failureCount < LS_PLAYLIST_RETRY_LIMIT)) {
				continue;
			}
		}
		now = sceKernelGetProcessTimeWide();
		if (now < variant->reloadTime)
			*timeout = (variant->reloadTime - now) / 1000 + LS_RELOAD_WAIT_SLACK;
	} while (!playlist->reloadStop);
	return 0;
}

int lsPlaylistReloadThread(void *arg)
{
	LsPlaylist *playlist = (LsPlaylist *)arg;
	SceUInt32 timeout = playlist->reloadInterval;

	playlist->reloadExited = 0;
	while (!playlist->reloadStop) {
		lsSemaWait(playlist->reloadSema, timeout);
		if (playlist->reloadStop)
			break;
		lsMutexLock(g_lsM3u8Lock, 0);
		lsPlaylistMarkReloads(playlist, &playlist->reloadStop);
		if (playlist->reloadStop) {
			lsMutexUnlock(g_lsM3u8Lock);
			break;
		}
		timeout = playlist->reloadInterval;
		if (lsPlaylistReloadVariants(playlist, &timeout))
			break;
		lsPlaylistFinishReloads(playlist, &playlist->reloadStop);
		lsMutexUnlock(g_lsM3u8Lock);
	}
	playlist->reloadStop = 0;
	playlist->reloadExited = 1;
	lsThreadExit(0);
	return 0;
}

/* Aborts the load of the variant being played. */
static inline void lsM3u8VariantAbortLoad(LsM3u8Variant *variant)
{
	variant->stopRequested = 1;
	variant->stopped = 1;
	if (variant->io != 0 && variant->handle != 0)
		lsIoAbort(variant->io, variant->handle);
	variant->io = 0;
	variant->handle = 0;
}

void lsPlaylistStopReload(LsPlaylist *playlist)
{
	LsM3u8Program *program;

	if (playlist->reloadThread == 0)
		return;
	program = playlist->program;
	if (program != 0 && program->variant != 0)
		lsM3u8VariantAbortLoad(program->variant);
	if (!playlist->reloadExited) {
		playlist->reloadStop = 1;
		lsMutexUnlock(g_lsM3u8Lock);
		lsSemaSignal(playlist->reloadSema);
		while (playlist->reloadStop)
			lsThreadSleep(1000);
		lsMutexLock(g_lsM3u8Lock, 0);
	}
	lsThreadDestroy(&playlist->reloadThread);
	playlist->reloadThread = 0;
	lsSemaDestroy(&playlist->reloadSema);
}

/* How many numbers from the first to the last are left from the given one on. */
SceUInt32 lsM3u8RangeCount(SceUInt32 number, SceUInt32 first, SceUInt32 last)
{
	SceUInt32 count = 0;

	if (number >= first) {
		if (number == first) {
			if (first != 0)
				return last - first + 1;
		} else if (number > first && number <= last) {
			return last - number + 1;
		}
	}
	return count;
}

int lsPlaylistGetCurrentVariant(const LsPlaylist *playlist, LsM3u8Variant **variant)
{
	LsM3u8Program *program;
	int result;

	if (playlist == 0 || variant == 0)
		return LS_M3U8_ERROR_FAILED;
	result = 0;
	*variant = 0;
	program = playlist->program;
	if (program == 0)
		return LS_M3U8_ERROR_FAILED;
	if (program->variant == 0)
		return LS_M3U8_ERROR_FAILED;
	*variant = program->variant;
	return result;
}

void lsPlaylistDestroyAll(void)
{
	lsMutexLock(g_lsM3u8Lock, 0);
	while (g_lsPlaylistHead != 0)
		lsPlaylistDestroy(g_lsPlaylistHead);
	lsMutexUnlock(g_lsM3u8Lock);
}

void lsM3u8ClearIv(SceUInt8 *iv)
{
	int index;

	for (index = 0; index < LS_M3U8_IV_SIZE; index++)
		iv[index] = 0;
}

void lsM3u8CopyIv(SceUInt8 *iv, const SceUInt8 *source)
{
	int index;

	for (index = 0; index < LS_M3U8_IV_SIZE; index++)
		iv[index] = source[index];
}

/* The IV of a key without one: the segment's sequence number, big-endian. */
void lsM3u8SequenceIv(int sequence, SceUInt8 *iv)
{
	SceUInt8 *byte;
	int shift;
	int count;

	lsM3u8ClearIv(iv);
	shift = 0;
	byte = &iv[LS_M3U8_IV_SIZE - 1];
	for (count = sizeof(sequence); count != 0; count--) {
		*byte-- = (sequence & (0xFF << shift)) >> shift;
		shift += 8;
	}
}

/* The outcome of the variant's loads; acknowledging clears a failure. */
int lsM3u8VariantGetStatus(LsM3u8Variant *variant, char acknowledge)
{
	LsPlaylist *playlist;
	int result;

	if (variant == 0)
		return LS_M3U8_ERROR_INVALID;
	playlist = variant->playlist;
	if (playlist == 0)
		return LS_M3U8_ERROR_INVALID;
	if (variant->failureCount > playlist->retryLimit) {
		result = LS_M3U8_ERROR_LOAD;
		if (variant->timedOut)
			result = LS_M3U8_ERROR_TIMEOUT;
		if (acknowledge) {
			variant->failureCount = 0;
			variant->timedOut = 0;
		}
		return result;
	}
	if (variant->failed) {
		if (acknowledge)
			variant->failed = 0;
		return LS_M3U8_ERROR_INVALID;
	}
	if (!variant->loaded)
		return LS_M3U8_ERROR_NOT_LOADED;
	return 0;
}

void lsM3u8SetMediaTimes(char enable)
{
	g_lsM3u8MediaTimes = enable;
}

void lsM3u8SetMasterTimes(char enable)
{
	g_lsM3u8MasterTimes = enable;
}

int lsM3u8Init(SceSize bufferSize)
{
	g_lsM3u8Lock = lsMutexCreate("lsM3U8Lock");
	if (g_lsM3u8Lock == 0)
		return LS_M3U8_ERROR_FAILED;
	g_lsPlaylistHead = 0;
	g_lsPlaylistTail = 0;
	g_lsM3u8Buffer = (char *)lsAlloc(1, bufferSize);
	if (g_lsM3u8Buffer == 0)
		return LS_M3U8_ERROR_MEMORY;
	g_lsM3u8BufferSize = bufferSize;
	g_lsM3u8MediaTimes = 0;
	g_lsM3u8MasterTimes = 0;
	return 0;
}

void lsM3u8Term(void)
{
	if (g_lsM3u8Lock != 0) {
		lsMutexLock(g_lsM3u8Lock, 0);
		while (g_lsPlaylistHead != 0)
			lsPlaylistDestroy(g_lsPlaylistHead);
		lsMutexUnlock(g_lsM3u8Lock);
		lsMutexDestroy(&g_lsM3u8Lock);
		if (g_lsM3u8Buffer != 0) {
			lsFree(g_lsM3u8Buffer);
			g_lsM3u8Buffer = 0;
		}
	}
}

/* Whether the playlist is one of the open ones. */
static inline bool lsPlaylistIsOpen(const LsPlaylist *playlist)
{
	const LsPlaylist *current;

	if (playlist == 0)
		return false;
	for (current = g_lsPlaylistHead; current != 0; current = current->next) {
		if (current == playlist)
			return true;
	}
	return false;
}

void lsPlaylistAbort(LsPlaylist *playlist)
{
	if (playlist == 0)
		return;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Program *program = playlist->program;

		if (program != 0 && program->variant != 0)
			lsM3u8VariantAbortLoad(program->variant);
	}
	lsMutexUnlock(g_lsM3u8Lock);
}

/* Aborts every transfer of the playlist's. */
void lsPlaylistAbortIo(LsPlaylist *playlist)
{
	if (playlist != 0 && lsPlaylistIsOpen(playlist) && !playlist->reloadStop) {
		LsM3u8Program *program;

		lsMutexLock(g_lsM3u8Lock, 0);
		for (program = playlist->programHead; program != 0; program = program->next) {
			LsM3u8Variant *variant;

			for (variant = program->variantHead; variant != 0; variant = variant->next) {
				if (variant->io != 0 && variant->handle != 0) {
					lsIoAbort(variant->io, variant->handle);
					variant->io = 0;
					variant->handle = 0;
				}
			}
		}
		if (playlist->io != 0 && playlist->handle != 0) {
			lsIoAbort(playlist->io, playlist->handle);
			playlist->io = 0;
			playlist->handle = 0;
		}
		lsMutexUnlock(g_lsM3u8Lock);
	}
}

/* Opens and loads a playlist for a session. */
int lsPlaylistOpen(const char *url, SceUInt32 flags, LsPlaylist **playlist, struct LsSession *session,
	LsPlaylistListener listener)
{
	LsPlaylist *created;
	int result;

	if (url == 0 || playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	*playlist = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	result = lsPlaylistCreate(url, &created);
	if (result != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	created->listeners[0] = listener;
	created->listenerSessions[0] = session;
	created->flags = flags;
	created->listenerCount = 1;
	created->session = session;
	result = lsPlaylistLoad(url, created, 0);
	if (result != 0)
		lsPlaylistDestroy(created);
	else
		*playlist = created;
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* Drops the session's listener; the last one closes the playlist. */
int lsPlaylistClose(LsPlaylist *playlist, struct LsSession *session)
{
	int count;
	int index;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (playlist->session == session) {
		lsPlaylistStopReload(playlist);
		playlist->session = 0;
	}
	count = playlist->listenerCount - 1;
	for (index = 0; index < LS_PLAYLIST_LISTENERS; index++) {
		if (playlist->listenerSessions[index] == session) {
			if (index >= count) {
				playlist->listeners[index] = 0;
				playlist->listenerSessions[index] = 0;
			} else {
				playlist->listeners[index] = playlist->listeners[count];
				playlist->listenerSessions[index] = playlist->listenerSessions[count];
			}
			break;
		}
	}
	playlist->listenerCount = count;
	if (count == 0)
		lsPlaylistDestroy(playlist);
	lsMutexUnlock(g_lsM3u8Lock);
	return 0;
}

/* The ids of the playlist's programs, in an array the caller frees. */
int lsPlaylistGetProgramIds(LsPlaylist *playlist, SceUInt32 *count, int **ids)
{
	int result = LS_M3U8_ERROR_FAILED;
	LsM3u8Program *program;
	SceUInt32 number;

	if (playlist == 0 || count == 0 || ids == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	*count = 0;
	number = 0;
	*ids = 0;
	for (program = playlist->programHead; program != 0; program = program->next)
		number++;
	if (number != 0) {
		int *list = (int *)lsAlloc(4, number * sizeof(int));

		*ids = list;
		if (list != 0) {
			*count = number;
			result = 0;
			for (program = playlist->programHead; program != 0; program = program->next)
				*list++ = program->id;
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* The bandwidths of a program's variants, in an array the caller frees. */
int lsPlaylistGetBandwidths(LsPlaylist *playlist, int programId, SceUInt32 *count, int **bandwidths)
{
	LsM3u8Program *program = 0;
	LsM3u8Variant *variant;
	SceUInt32 number = 0;
	int result = LS_M3U8_ERROR_FAILED;

	if (bandwidths == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	*count = 0;
	*bandwidths = 0;
	if (lsPlaylistFindProgram(playlist, programId, &program) != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	for (variant = program->variantHead; variant != 0; variant = variant->next)
		number++;
	if (number != 0) {
		int *list = (int *)lsAlloc(4, number * sizeof(int));

		*bandwidths = list;
		if (list != 0) {
			*count = number;
			for (variant = program->variantHead; variant != 0; variant = variant->next)
				*list++ = variant->bandwidth;
			result = 0;
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* Plays a variant of a program: one fully loaded is switched to at once, any other is loaded
 * first when asked to, and reloaded while it lives. */
int lsPlaylistSelectVariant(LsPlaylist *playlist, int programId, int index, int load, char *query)
{
	LsM3u8Program *program = 0;
	LsM3u8Program *current;
	LsM3u8Variant *variant;
	int result;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	for (current = playlist->programHead; current != 0; current = current->next) {
		if (programId == current->id)
			program = current;
	}
	if (program == 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	variant = program->variantHead;
	while (index != 0 && variant != 0) {
		index--;
		variant = variant->next;
	}
	if (variant == 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	playlist->program = program;
	if (variant->endList && !variant->failed && variant->loaded && variant->segmentHead != 0) {
		LsM3u8Variant *previous = program->variant;

		program->variant = variant;
		lsPlaylistNotifyListeners(playlist, variant, 0);
		if (previous != 0)
			lsM3u8ProgramTrimVariants(program);
		lsMutexUnlock(g_lsM3u8Lock);
		return 0;
	}
	result = lsM3u8VariantStop(variant);
	variant->query = query;
	if (result == 0) {
		if (load)
			result = lsM3u8ProgramLoadVariant(program, variant);
		if (result == 0 && !variant->endList)
			result = lsM3u8VariantActivate(variant);
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* The segment playing at a time, in milliseconds; past a live playlist's end the numbers can be
 * extrapolated from its last segment. */
int lsPlaylistFindTime(LsPlaylist *playlist, int time, int *number, int *sequence, int *start, SceUInt32 *offset,
	float *fraction, char extrapolate, char recorded)
{
	LsM3u8Program *program;
	LsM3u8Variant *variant;
	LsM3u8Segment *segment;
	int result;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	result = LS_M3U8_ERROR_FAILED;
	if (number == 0)
		return LS_M3U8_ERROR_FAILED;
	*number = 0;
	if (sequence != 0)
		*sequence = 0;
	if (start != 0)
		*start = 0;
	if (offset != 0)
		*offset = 0;
	if (fraction != 0)
		*fraction = 0.0f;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		program = playlist->program;
		result = LS_M3U8_ERROR_NOT_LOADED;
		if (program != 0 && (variant = program->variant) != 0) {
			LsM3u8Segment *found = 0;

			if (time >= 0) {
				segment = recorded ? playlist->recordedHead : variant->segmentHead;
				for (; segment != 0; segment = segment->next) {
					if (time < (int)(segment->start + segment->duration))
						break;
				}
				if (segment != 0
					&& ((variant->endList | extrapolate) || (segment->next != 0 && segment->next->next != 0)))
					found = segment;
			}
			if (found != 0) {
				if (sequence != 0)
					*sequence = found->sequence;
				if (start != 0)
					*start = found->start;
				*number = found->number;
				if (time > found->start) {
					if (offset != 0)
						*offset = time - found->start;
					if (fraction != 0)
						*fraction = (float)*offset / (float)found->duration;
				}
				result = 0;
			} else {
				segment = recorded ? playlist->recordedTail : variant->segmentTail;
				if (segment != 0 && !variant->endList && !extrapolate && segment->prev != 0) {
					segment = segment->prev;
					if (segment->prev != 0)
						segment = segment->prev;
				}
				if (segment != 0) {
					*number = segment->number;
					if (sequence != 0)
						*sequence = segment->sequence;
					if (start != 0)
						*start = segment->start;
					if (extrapolate && !variant->endList && segment == variant->segmentTail
						&& time >= (int)(segment->start + segment->duration)) {
						int skipped = (time - segment->start) / (int)segment->duration;

						*number += skipped;
						if (sequence != 0)
							*sequence += skipped;
						if (start != 0)
							*start = segment->start + skipped * segment->duration;
					}
					result = 0;
				} else {
					int status = lsM3u8VariantGetStatus(variant, 1);

					if (status != 0)
						result = status;
				}
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* The first segment from a media sequence number on. */
int lsPlaylistFindSequence(LsPlaylist *playlist, SceUInt32 sequence, SceUInt32 *found, int *number, int *start)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0 || found == 0 || number == 0 || start == 0)
		return LS_M3U8_ERROR_FAILED;
	*found = 0;
	*number = 0;
	*start = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Program *program = playlist->program;
		LsM3u8Variant *variant;

		result = LS_M3U8_ERROR_NOT_LOADED;
		if (program != 0 && (variant = program->variant) != 0) {
			LsM3u8Segment *segment;

			for (segment = variant->segmentHead; segment != 0; segment = segment->next) {
				if ((SceUInt32)segment->sequence >= sequence)
					break;
			}
			if (segment != 0) {
				*found = segment->sequence;
				result = 0;
				*number = segment->number;
				*start = segment->start;
			} else if (variant->endList) {
				int status;

				result = LS_M3U8_ERROR_FAILED;
				status = lsM3u8VariantGetStatus(variant, 1);
				if (status != 0)
					result = status;
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* Where the segment of a number starts. */
int lsPlaylistGetSegmentStart(LsPlaylist *playlist, int number, int *start)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0 || start == 0)
		return LS_M3U8_ERROR_FAILED;
	*start = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Program *program = playlist->program;
		LsM3u8Variant *variant;

		result = LS_M3U8_ERROR_NOT_LOADED;
		if (program != 0 && (variant = program->variant) != 0) {
			LsM3u8Segment *segment;

			for (segment = variant->segmentHead; segment != 0; segment = segment->next) {
				if (segment->number == number)
					break;
			}
			if (segment != 0) {
				result = 0;
				*start = segment->start;
			} else if (variant->endList) {
				int status;

				result = LS_M3U8_ERROR_FAILED;
				status = lsM3u8VariantGetStatus(variant, 1);
				if (status != 0)
					result = status;
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* The duration of the segments before the one of a number. */
int lsPlaylistGetSegmentOffset(LsPlaylist *playlist, int number, SceUInt32 *offset)
{
	SceUInt32 total = 0;
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0 || offset == 0)
		return LS_M3U8_ERROR_FAILED;
	*offset = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Program *program = playlist->program;
		LsM3u8Variant *variant;

		result = LS_M3U8_ERROR_NOT_LOADED;
		if (program != 0 && (variant = program->variant) != 0) {
			LsM3u8Segment *segment;

			for (segment = variant->segmentHead; segment != 0; segment = segment->next) {
				if (segment->number == number)
					break;
				total += segment->duration;
			}
			if (segment != 0) {
				*offset = total;
				result = 0;
			} else if (variant->endList) {
				int status;

				result = LS_M3U8_ERROR_FAILED;
				status = lsM3u8VariantGetStatus(variant, 1);
				if (status != 0)
					result = status;
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* The segment of a number in the playing variant or the recorded ones; a live playlist's edge stays
 * two segments back (one when nearEdge). */
static inline int lsPlaylistLocateSegment(LsPlaylist *playlist, LsM3u8Variant *variant, int *number, char live,
	char recorded, int direction, char nearEdge, LsM3u8Segment **found)
{
	LsM3u8Segment *segment;

	if (variant->segmentTail != 0) {
		SceUInt32 first = variant->segmentHead->number;
		int current = *number;
		SceUInt32 last;

		if (recorded) {
			first = 0;
			if (playlist->recordedHead != 0)
				first = playlist->recordedHead->number;
		}
		if (current >= 0 && current < first) {
			*number = first;
			current = first;
		}
		if (recorded) {
			last = 0;
			if (playlist->recordedTail != 0)
				last = playlist->recordedTail->number;
		} else {
			last = variant->segmentTail->number;
		}
		if (!variant->endList) {
			if (live && !recorded) {
				SceUInt32 edge = 0;

				if (last >= 2) {
					edge = last - 1;
					if (!nearEdge)
						edge = last - 2;
				}
				last = edge;
			}
			if (current < 0) {
				*number = last;
				current = last;
			}
			if ((SceUInt32)current > last)
				return LS_M3U8_ERROR_NOT_LOADED;
		} else {
			if (current < 0) {
				current = 0;
				*number = 0;
			}
			if ((SceUInt32)current > variant->segmentTail->number)
				return LS_M3U8_ERROR_END;
		}
	} else if (!variant->endList) {
		return LS_M3U8_ERROR_NOT_LOADED;
	}
	if (direction < 0) {
		for (segment = recorded ? playlist->recordedTail : variant->segmentTail; segment != 0;
			segment = segment->prev) {
			if ((SceUInt32)*number >= segment->number)
				break;
		}
	} else {
		for (segment = recorded ? playlist->recordedHead : variant->segmentHead; segment != 0;
			segment = segment->next) {
			if ((SceUInt32)*number <= segment->number)
				break;
		}
	}
	if (segment == 0)
		return LS_M3U8_ERROR_FAILED;
	if (segment->flags & LS_M3U8_SEGMENT_PENDING)
		return LS_M3U8_ERROR_NOT_LOADED;
	*found = segment;
	return 0;
}

/* The segment to play from a number on (back to it when direction is negative): its URL, key and IV.
 * A variant still loading gives how long to wait for its reload, in microseconds. */
int lsPlaylistGetSegment(LsPlaylist *playlist, int *number, char live, char *url, SceSize urlSize, int *sequence,
	int *keyMethod, const char **keyUrl, SceUInt8 *iv, bool *discontinuity, SceUInt32 *wait, char recorded,
	int *bandwidth, int direction, char nearEdge)
{
	LsM3u8Segment *segment = 0;
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	if (url != 0)
		*url = 0;
	if (sequence != 0)
		*sequence = 0;
	if (wait != 0)
		*wait = 0;
	if (iv != 0)
		lsM3u8ClearIv(iv);
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Program *program = playlist->program;
		LsM3u8Variant *variant;

		if (program == 0 || (variant = program->variant) == 0) {
			result = LS_M3U8_ERROR_NOT_LOADED;
		} else {
			result = lsPlaylistLocateSegment(playlist, variant, number, live, recorded, direction, nearEdge,
				&segment);
			if (result == 0 && *number != segment->number)
				*number = segment->number;
			if (result == 0 && url != 0) {
				SceSize length = lsUtilStrlen(segment->url);

				if (urlSize <= length) {
					result = LS_M3U8_ERROR_STRING_TOO_LONG;
				} else {
					sceClibMemcpy_safe(url, segment->url, length);
					url[length] = 0;
				}
			}
			if (result == 0) {
				LsM3u8Key *key = segment->key;

				if (sequence != 0)
					*sequence = segment->sequence;
				if (keyMethod != 0)
					*keyMethod = key != 0 ? key->method : 0;
				if (keyUrl != 0)
					*keyUrl = key != 0 ? key->url : 0;
				if (iv != 0) {
					if (key != 0 && key->method != 0) {
						if (segment->flags & LS_M3U8_SEGMENT_IV)
							lsM3u8CopyIv(iv, key->iv);
						else
							lsM3u8SequenceIv(segment->sequence, iv);
					} else {
						lsM3u8ClearIv(iv);
					}
				}
				if (discontinuity != 0)
					*discontinuity = (segment->flags & LS_M3U8_SEGMENT_DISCONTINUITY) != 0;
				if (bandwidth != 0) {
					if (segment->bandwidth < 0)
						*bandwidth = variant->bandwidth / 1000;
					else
						*bandwidth = segment->bandwidth;
				}
				if (recorded)
					variant->program->recordedServedNumber = *number;
			} else if (result != LS_M3U8_ERROR_END && result != LS_M3U8_ERROR_STRING_TOO_LONG) {
				if (recorded) {
					*wait = 0;
					result = LS_M3U8_ERROR_NOT_LOADED;
				} else {
					int status;

					if (wait != 0 && result == LS_M3U8_ERROR_NOT_LOADED && variant->reloadTime != 0) {
						SceUInt64 now = sceKernelGetProcessTimeWide();

						if (variant->reloadTime <= now)
							*wait = 0;
						else
							*wait = variant->reloadTime - now + 250000;
					}
					status = lsM3u8VariantGetStatus(variant, 1);
					if (status != 0) {
						result = status;
						if (status != LS_M3U8_ERROR_NOT_LOADED && wait != 0)
							*wait = 0;
					}
				}
			}
			if (!recorded) {
				LsM3u8Program *owner = variant->program;

				if (owner != 0 && result == 0) {
					owner->servedNumber = *number;
					if (segment != 0 && segment->bandwidth < 0)
						segment->bandwidth = variant->bandwidth / 1000;
				}
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

int lsPlaylistGetTargetDuration(LsPlaylist *playlist, SceUInt32 *duration)
{
	LsM3u8Variant *variant;
	int result;

	if (playlist == 0 || duration == 0)
		return LS_M3U8_ERROR_FAILED;
	*duration = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (lsPlaylistGetCurrentVariant(playlist, &variant) != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (variant->updated && variant->targetDuration != 0) {
		*duration = variant->targetDuration;
		lsMutexUnlock(g_lsM3u8Lock);
		return 0;
	}
	result = lsM3u8VariantGetStatus(variant, 1);
	if (result != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	*duration = variant->targetDuration;
	lsMutexUnlock(g_lsM3u8Lock);
	return 0;
}

int lsPlaylistIsCacheAllowed(LsPlaylist *playlist, char *allowed)
{
	LsM3u8Variant *variant;
	int result;

	if (playlist == 0 || allowed == 0)
		return LS_M3U8_ERROR_FAILED;
	*allowed = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (lsPlaylistGetCurrentVariant(playlist, &variant) != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (variant->segmentsUpdated) {
		*allowed = variant->cacheAllowed;
		lsMutexUnlock(g_lsM3u8Lock);
		return 0;
	}
	result = lsM3u8VariantGetStatus(variant, 1);
	if (result != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	*allowed = variant->cacheAllowed;
	lsMutexUnlock(g_lsM3u8Lock);
	return 0;
}

/* The duration of the playing variant's segments, or of the recorded ones, and the part of it before
 * the last two segments; with a number, that segment's duration and start and the next one's duration. */
int lsPlaylistGetDuration(LsPlaylist *playlist, SceUInt32 *duration, SceUInt32 *safeDuration, char *endList,
	char *numberJumped, const int *number, SceUInt32 *segmentDuration, int *segmentStart,
	SceUInt32 *nextDuration, SceUInt32 *count, char recorded)
{
	LsM3u8Variant *variant;
	LsM3u8Segment *head;
	LsM3u8Segment *tail;
	SceUInt32 total;
	int result;

	if (playlist == 0 || duration == 0 || safeDuration == 0)
		return LS_M3U8_ERROR_FAILED;
	*duration = 0;
	*safeDuration = 0;
	if (endList != 0)
		*endList = 0;
	if (numberJumped != 0)
		*numberJumped = 0;
	if (count != 0)
		*count = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (lsPlaylistGetCurrentVariant(playlist, &variant) != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (variant->endList && playlist->recordedHead == 0)
		recorded = 0;
	if (recorded) {
		head = playlist->recordedHead;
		tail = playlist->recordedTail;
	} else {
		head = variant->segmentHead;
		tail = variant->segmentTail;
	}
	if (count != 0) {
		LsM3u8Segment *segment;
		SceUInt32 segments = 0;

		for (segment = head; segment != 0; segment = segment->next)
			segments++;
		*count = segments;
	}
	result = 0;
	if (number != 0 && segmentDuration != 0 && segmentStart != 0 && nextDuration != 0) {
		LsM3u8Segment *segment;

		for (segment = head; segment != 0; segment = segment->next) {
			if (segment->number == *number)
				break;
		}
		if (segment != 0) {
			SceUInt32 next = 0;

			*segmentDuration = segment->duration;
			*segmentStart = segment->start;
			if (segment->next != 0)
				next = segment->next->duration;
			*nextDuration = next;
		} else {
			*segmentDuration = 0;
			*segmentStart = 0;
			*nextDuration = 0;
			result = LS_M3U8_ERROR_FAILED;
		}
	}
	total = recorded ? playlist->recordedDuration : variant->duration;
	if (total != 0) {
		if (endList != 0)
			*endList = variant->endList;
		if (numberJumped != 0)
			*numberJumped = variant->program->numberJumped;
		*duration = total;
		*safeDuration = total;
		if (tail != 0) {
			if (total < tail->duration) {
				*safeDuration = 0;
			} else {
				SceUInt32 rest = total - tail->duration;

				*safeDuration = rest;
				tail = tail->prev;
				if (tail != 0) {
					if (rest < tail->duration)
						*safeDuration = 0;
					else
						*safeDuration = rest - tail->duration;
				}
			}
		}
	} else {
		result = lsM3u8VariantGetStatus(variant, 1);
		if (result == 0)
			result = LS_M3U8_ERROR_NOT_LOADED;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

int lsPlaylistGetDiscontinuityCount(LsPlaylist *playlist, SceUInt32 *count)
{
	LsM3u8Variant *variant;
	int result;

	if (playlist == 0 || count == 0)
		return LS_M3U8_ERROR_FAILED;
	*count = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (lsPlaylistGetCurrentVariant(playlist, &variant) != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (variant->segmentHead != 0) {
		LsM3u8Segment *segment;
		SceUInt32 discontinuities = 0;

		for (segment = variant->segmentHead; segment != 0; segment = segment->next) {
			if (segment->flags & LS_M3U8_SEGMENT_DISCONTINUITY)
				discontinuities++;
		}
		*count = discontinuities;
		lsMutexUnlock(g_lsM3u8Lock);
		return 0;
	}
	result = lsM3u8VariantGetStatus(variant, 1);
	if (result != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return LS_M3U8_ERROR_NOT_LOADED;
}

int lsPlaylistGetStatus(LsPlaylist *playlist)
{
	LsM3u8Variant *variant;
	int result;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (lsPlaylistGetCurrentVariant(playlist, &variant) != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	result = lsM3u8VariantGetStatus(variant, 1);
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* The #EXT-X-PROGRAM-DATE-TIME stamp in force at a segment number (the first one for 0); without a
 * buffer, the size it needs. */
int lsPlaylistGetDateTime(LsPlaylist *playlist, SceUInt32 number, char *text, SceSize *size)
{
	LsMutex *lock;
	LsM3u8Variant *variant;
	int result;

	if (playlist == 0 || size == 0)
		return LS_M3U8_ERROR_FAILED;
	if (text == 0)
		*size = 0;
	lock = g_lsM3u8Lock;
	lsMutexLock(lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(lock);
		return LS_M3U8_ERROR_NOT_LOADED;
	}
	if (lsPlaylistGetCurrentVariant(playlist, &variant) != 0) {
		lsMutexUnlock(lock);
		return LS_M3U8_ERROR_NOT_LOADED;
	}
	result = lsM3u8VariantGetStatus(variant, 1);
	if (result != 0) {
		lsMutexUnlock(lock);
		return result;
	}
	result = LS_M3U8_ERROR_NOT_LOADED;
	if (variant->loaded) {
		LsM3u8DateTime *dateTime = variant->dateTimeHead;

		if (dateTime != 0) {
			SceSize length;

			if (number != 0 && variant->segmentHead != 0) {
				LsM3u8Segment *segment = variant->segmentHead->next;

				while (segment != 0 && segment->number < number) {
					LsM3u8DateTime *stamp = segment->dateTime;

					segment = segment->next;
					if (stamp != 0)
						dateTime = stamp;
				}
			}
			length = dateTime->length;
			if (text != 0) {
				if (*size <= length) {
					lsMutexUnlock(lock);
					return LS_M3U8_ERROR_INVALID;
				}
				sceClibMemcpy_safe(text, dateTime->text, length);
				text[dateTime->length] = 0;
			} else {
				*size = length + 1;
			}
		}
		result = 0;
	}
	lsMutexUnlock(lock);
	return result;
}

/* Describes the segment of a number or sequence number, searching back from a list's tail. */
static int lsM3u8SegmentDescribe(LsM3u8Segment *segment, int number, char bySequence, LsM3u8SegmentDesc *desc,
	char *url, SceSize *urlSize, char *keyUrl, SceSize *keyUrlSize, SceInt16 bandwidth)
{
	SceSize length;

	if (segment == 0)
		return LS_M3U8_ERROR_NOT_LOADED;
	while ((!bySequence || segment->sequence != number) && (bySequence || segment->number != number)) {
		segment = segment->prev;
		if (segment == 0)
			return LS_M3U8_ERROR_NOT_LOADED;
	}
	if (url != 0) {
		if (urlSize == 0)
			return LS_M3U8_ERROR_INVALID;
		if (segment->url != 0) {
			length = lsUtilStrlen(segment->url) + 1;
			if (*urlSize < length)
				return LS_M3U8_ERROR_INVALID;
			sceClibMemcpy_safe(url, segment->url, length);
		}
	} else if (urlSize != 0) {
		length = 0;
		if (segment->url != 0)
			length = lsUtilStrlen(segment->url) + 1;
		*urlSize = length;
	}
	if (keyUrl != 0) {
		if (segment->key != 0 && segment->key->url != 0) {
			length = lsUtilStrlen(segment->key->url) + 1;
			if (*keyUrlSize < length)
				return LS_M3U8_ERROR_INVALID;
			sceClibMemcpy_safe(keyUrl, segment->key->url, length);
		}
	} else if (keyUrlSize != 0) {
		if (segment->key != 0) {
			length = 0;
			if (segment->key->method != 0 && segment->key->url != 0)
				length = lsUtilStrlen(segment->key->url) + 1;
			*keyUrlSize = length;
		} else {
			*keyUrlSize = 0;
		}
	}
	if (desc != 0) {
		int keyMethod = 0;

		desc->sequence = segment->sequence;
		desc->number = segment->number;
		if ((segment->flags & LS_M3U8_SEGMENT_IV) && segment->key != 0)
			sceClibMemcpy_safe(desc->iv, segment->key->iv, LS_M3U8_IV_SIZE);
		else
			lsM3u8SequenceIv(segment->sequence, desc->iv);
		if (segment->key != 0)
			keyMethod = segment->key->method;
		desc->keyMethod = keyMethod;
		desc->duration = segment->duration;
		desc->start = segment->start;
		if (segment->bandwidth >= 0)
			desc->bandwidth = segment->bandwidth;
		else
			desc->bandwidth = bandwidth;
		desc->discontinuity = (segment->flags & LS_M3U8_SEGMENT_DISCONTINUITY) != 0;
		desc->local = (segment->flags & LS_M3U8_SEGMENT_LOCAL) ? 1 : 0;
	}
	return 0;
}

/* Describes a segment of the playing variant, or a recorded one first when asked. */
int lsPlaylistDescribeSegment(LsPlaylist *playlist, int number, char bySequence, LsM3u8SegmentDesc *desc,
	char *url, SceSize *urlSize, char *keyUrl, SceSize *keyUrlSize, char recorded)
{
	LsMutex *lock;
	LsM3u8Variant *variant;
	int result;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lock = g_lsM3u8Lock;
	lsMutexLock(lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(lock);
		return LS_M3U8_ERROR_FAILED;
	}
	if (lsPlaylistGetCurrentVariant(playlist, &variant) != 0) {
		lsMutexUnlock(lock);
		return LS_M3U8_ERROR_FAILED;
	}
	result = lsM3u8VariantGetStatus(variant, 1);
	if (result != 0) {
		lsMutexUnlock(lock);
		return result;
	}
	if (!recorded || playlist->recordedTail == 0 ||
		(result = lsM3u8SegmentDescribe(playlist->recordedTail, number, bySequence, desc, url, urlSize, keyUrl,
			keyUrlSize, -1)) == LS_M3U8_ERROR_NOT_LOADED)
		result = lsM3u8SegmentDescribe(variant->segmentTail, number, bySequence, desc, url, urlSize, keyUrl,
			keyUrlSize, variant->bandwidth / 1000);
	lsMutexUnlock(lock);
	return result;
}

/* The playing variant's place in its program. */
int lsPlaylistGetVariantIndex(LsPlaylist *playlist, SceUInt32 *index)
{
	int result = LS_M3U8_ERROR_FAILED;
	LsM3u8Program *program;

	if (playlist == 0 || index == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	*index = 0;
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	program = playlist->program;
	if (program != 0 && program->variant != 0) {
		LsM3u8Variant *variant;
		SceUInt32 count = 0;

		for (variant = program->variantHead; variant != 0; variant = variant->next) {
			if (variant == program->variant) {
				*index = count;
				result = 0;
				break;
			}
			count++;
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

int lsPlaylistGetReloadCount(LsPlaylist *playlist, SceUInt32 *count)
{
	int result = LS_M3U8_ERROR_FAILED;
	LsM3u8Program *program;

	if (playlist == 0 || count == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	*count = 0;
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	program = playlist->program;
	if (program != 0 && program->variant != 0) {
		*count = program->variant->reloadCount;
		result = 0;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

int lsPlaylistGetFailureCount(LsPlaylist *playlist, SceUInt32 *count)
{
	int result = LS_M3U8_ERROR_FAILED;
	LsM3u8Program *program;

	if (playlist == 0 || count == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	*count = 0;
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	program = playlist->program;
	if (program != 0 && program->variant != 0) {
		*count = program->variant->failureCount;
		result = 0;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* What a program's #EXT-X-PROGRAM-DATE-TIME stamps add to its segment starts. */
int lsPlaylistGetDateTimeOffset(LsPlaylist *playlist, int programId, SceUInt64 *offset)
{
	LsM3u8Program *program = 0;
	int result;

	if (playlist == 0 || offset == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	*offset = 0;
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	lsPlaylistFindProgram(playlist, programId, &program);
	if (program == 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	result = LS_M3U8_ERROR_NOT_LOADED;
	if (program->dateTimeOffset > 0) {
		*offset = program->dateTimeOffset;
		result = 0;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* A variant of a program by its place: its URI as given, bandwidth in kbit/s, codecs and resolution.
 * Without a buffer, the sizes the strings need. */
int lsPlaylistGetVariantInfo(LsPlaylist *playlist, int programId, int index, char *uri, SceSize *uriSize,
	int *bandwidth, char *codecs, SceSize *codecsSize, int *width, int *height)
{
	LsM3u8Program *program = 0;
	LsM3u8Variant *variant;
	SceSize length;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	do {
		if (!lsPlaylistIsOpen(playlist))
			break;
		lsPlaylistFindProgram(playlist, programId, &program);
		if (program == 0)
			break;
		variant = program->variantHead;
		while (index != 0 && variant != 0) {
			variant = variant->next;
			index--;
		}
		if (variant == 0)
			break;
		length = 0;
		if (variant->uri != 0)
			length = lsUtilStrlen(variant->uri) + 1;
		if (uri != 0) {
			if (uriSize == 0 || *uriSize < length)
				break;
			if (variant->uri != 0)
				sceClibMemcpy_safe(uri, variant->uri, length);
			else
				*uri = 0;
		} else if (uriSize != 0) {
			*uriSize = length;
		}
		if (bandwidth != 0)
			*bandwidth = variant->bandwidth / 1000;
		length = 0;
		if (variant->codecs != 0 && variant->codecs[0] != 0)
			length = lsUtilStrlen(variant->codecs) + 1;
		if (codecs != 0) {
			if (codecsSize == 0 || *codecsSize < length)
				break;
			if (length != 0)
				sceClibMemcpy_safe(codecs, variant->codecs, length);
			else
				*codecs = 0;
			*codecsSize = length;
		} else if (codecsSize != 0) {
			*codecsSize = length;
		}
		if (width != 0)
			*width = variant->width;
		if (height != 0)
			*height = variant->height;
		lsMutexUnlock(g_lsM3u8Lock);
		return 0;
	} while (0);
	lsMutexUnlock(g_lsM3u8Lock);
	return LS_M3U8_ERROR_FAILED;
}

/* Adds a recording session's listener to the open playlist of a URL that has recorded segments, and
 * tells it about them at once. */
int lsPlaylistAddListener(const char *url, LsPlaylist **found, LsSession *session, LsPlaylistListener listener)
{
	LsPlaylist *playlist;
	int result = LS_M3U8_ERROR_NOT_LOADED;

	lsMutexLock(g_lsM3u8Lock, 0);
	for (playlist = g_lsPlaylistHead; playlist != 0; playlist = playlist->next) {
		LsM3u8Program *program;

		if (sceClibStrcmp(playlist->url, url) != 0)
			continue;
		program = playlist->program;
		if (program == 0 || program->variant == 0 || program->variant->segmentHead == 0 ||
			playlist->recordedHead == 0)
			continue;
		if (playlist->listenerCount == LS_PLAYLIST_LISTENERS) {
			result = LS_M3U8_ERROR_MEMORY;
		} else {
			int index;

			playlist->listeners[playlist->listenerCount] = listener;
			playlist->listenerSessions[playlist->listenerCount] = session;
			index = playlist->listenerCount++;
			program = playlist->program;
			if (program != 0 && program->variant != 0)
				lsM3u8VariantNotify(program->variant, index, 1);
			result = 0;
		}
		break;
	}
	*found = playlist;
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* Whether a number can be played from the recording: recorded and not before the last one recorded but
 * one, or, with nothing recorded, not before the one last given. */
int lsPlaylistCanPlayRecorded(LsPlaylist *playlist, int number, bool *playable)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0 || playable == 0)
		return LS_M3U8_ERROR_FAILED;
	*playable = false;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Segment *segment = playlist->recordedHead;
		LsM3u8Program *program;

		if (segment == 0) {
			program = playlist->program;
			result = 0;
			if (program->variant != 0 && number >= program->servedNumber)
				*playable = true;
		} else {
			for (; segment != 0; segment = segment->next) {
				if (segment->number == number)
					break;
			}
			*playable = segment != 0;
			result = 0;
			program = playlist->program;
			if (program->variant != 0 && program->recordedNumber >= 0 && program->recordedNumber - 1 > number)
				*playable = false;
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

static inline LsM3u8Segment *lsPlaylistFindRecorded(const LsPlaylist *playlist, int number)
{
	LsM3u8Segment *segment;

	for (segment = playlist->recordedHead; segment != 0; segment = segment->next) {
		if (segment->number == number)
			break;
	}
	return segment;
}

int lsPlaylistIsRecorded(LsPlaylist *playlist, int number, bool *recorded)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0 || recorded == 0)
		return LS_M3U8_ERROR_FAILED;
	*recorded = false;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Segment *segment;

		for (segment = playlist->recordedHead; segment != 0; segment = segment->next) {
			if (segment->number == number)
				break;
		}
		*recorded = segment != 0;
		result = 0;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

/* Appends a copy of the playing variant's segment of a number to the recorded ones, under the number
 * the recording gives it, and drops the oldest past the cache's record limit. A segment recorded
 * already only has its pending flag set; full says whether the recording is at its limit. */
int lsPlaylistRecordSegment(LsPlaylist *playlist, int number, int recordedNumber, char keepKey, char pending,
	char *full)
{
	LsM3u8Segment *segment;
	LsM3u8Segment *source;
	LsM3u8Segment *copy;
	LsM3u8Segment *head;
	LsM3u8Program *program;
	LsM3u8Variant *variant;
	LsSession *session;
	SceUInt32 total;
	SceUInt32 limit;
	int result;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	program = playlist->program;
	segment = lsPlaylistFindRecorded(playlist, recordedNumber);
	if (segment != 0) {
		if (pending)
			segment->flags |= LS_M3U8_SEGMENT_PENDING;
		else
			segment->flags &= ~LS_M3U8_SEGMENT_PENDING;
		if (full != 0) {
			LsM3u8Segment *other;
			char atLimit = 0;

			total = 0;
			for (other = playlist->recordedHead; other != 0; other = other->next)
				total += segment->duration;
			if (total / 1000 >= g_lsGlobals.cache->param.recordLimit -
				2 * (program->variant->targetDuration / 1000))
				atLimit = 1;
			*full = atLimit;
		}
		lsMutexUnlock(g_lsM3u8Lock);
		return 0;
	}
	result = LS_M3U8_ERROR_FAILED;
	if (program == 0 || (variant = program->variant) == 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	session = playlist->session;
	result = 0;
	if (!session->cacheAllowed || (session->flags & LS_SESSION_FLAG_NO_CACHE)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	for (source = variant->segmentTail; source != 0; source = source->prev) {
		if (source->number == (SceUInt32)number)
			break;
	}
	if (source == 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	copy = 0;
	result = lsM3u8SegmentCopy(playlist, source, &copy);
	if (result != 0) {
		lsMutexUnlock(g_lsM3u8Lock);
		return result;
	}
	copy->number = recordedNumber;
	copy->bandwidth = playlist->program->variant->bandwidth / 1000;
	if (pending)
		copy->flags |= LS_M3U8_SEGMENT_PENDING;
	if (!keepKey && copy->key != 0) {
		LsM3u8Key *key = copy->key;

		if (key->refCount > 0)
			key->refCount--;
		if (key->refCount == 0) {
			if (key->allocated)
				lsFree(key);
			else
				lsArenaFree(&playlist->keyArena, key);
		}
		copy->key = 0;
	}
	copy->next = 0;
	if (playlist->recordedHead != 0) {
		playlist->recordedTail->next = copy;
		copy->prev = playlist->recordedTail;
		playlist->recordedTail = copy;
	} else {
		playlist->recordedHead = copy;
		playlist->recordedTail = copy;
		copy->prev = 0;
	}
	if (copy->prev != 0)
		copy->start = copy->prev->start + copy->prev->duration;
	playlist->program->recordedNumber = recordedNumber;
	head = playlist->recordedHead;
	limit = g_lsGlobals.cache->param.recordLimit + 2 * (variant->targetDuration / 1000);
	total = 0;
	for (source = head; source != 0; source = source->next)
		total += source->duration;
	while (total / 1000 > limit) {
		SceUInt32 rest = total - head->duration;
		LsM3u8Program *current;

		if (rest / 1000 < limit)
			break;
		current = playlist->program;
		if (current->variant->endList && head->number >= (SceUInt32)current->recordedServedNumber)
			break;
		total -= head->duration;
		lsMutexLock(g_lsGlobals.mutex, 0);
		lsSessionRemoveRecorded(playlist->session, head->url, head->number);
		lsMutexUnlock(g_lsGlobals.mutex);
		playlist->recordedHead = head->next;
		if (head->next != 0)
			head->next->prev = 0;
		lsM3u8SegmentDestroy(playlist, head);
		head = playlist->recordedHead;
	}
	playlist->recordedDuration = total;
	lsPlaylistNotifyListeners(playlist, playlist->program->variant, 1);
	lsMutexUnlock(g_lsM3u8Lock);
	return 0;
}

int lsPlaylistRemoveRecorded(LsPlaylist *playlist, int number)
{
	LsM3u8Program *program;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (!lsPlaylistIsOpen(playlist)) {
		lsMutexUnlock(g_lsM3u8Lock);
		return LS_M3U8_ERROR_FAILED;
	}
	program = playlist->program;
	if (program != 0 && program->variant != 0) {
		LsM3u8Segment *segment;

		for (segment = playlist->recordedHead; segment != 0; segment = segment->next) {
			if (segment->number != number)
				continue;
			lsMutexLock(g_lsGlobals.mutex, 0);
			lsSessionRemoveRecorded(playlist->session, segment->url, segment->number);
			lsMutexUnlock(g_lsGlobals.mutex);
			playlist->recordedDuration -= segment->duration;
			if (segment->prev != 0)
				segment->prev->next = segment->next;
			else
				playlist->recordedHead = segment->next;
			if (segment->next != 0)
				segment->next->prev = segment->prev;
			else
				playlist->recordedTail = segment->prev;
			lsM3u8SegmentDestroy(playlist, segment);
			lsPlaylistNotifyListeners(playlist, program->variant, 1);
			break;
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return 0;
}

/* Sets a recorded segment's duration once its file is complete, and moves the later starts. */
int lsPlaylistSetRecordedDuration(LsPlaylist *playlist, int number, SceUInt32 duration)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Segment *segment;
		SceUInt32 total = 0;

		result = 0;
		for (segment = playlist->recordedHead; segment != 0; segment = segment->next) {
			LsM3u8Segment *next = segment->next;
			LsM3u8Segment *prev = segment->prev;

			if (segment->number == number) {
				if (prev != 0)
					segment->start = prev->start + prev->duration;
				segment->duration = duration;
				for (segment = next; segment != 0; segment = segment->next)
					segment->start = segment->prev->start + segment->prev->duration;
				break;
			}
			if (prev != 0)
				segment->start = prev->start + prev->duration;
		}
		for (segment = playlist->recordedHead; segment != 0; segment = segment->next)
			total += segment->duration;
		playlist->recordedDuration = total;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

int lsPlaylistGetFirstRecorded(LsPlaylist *playlist)
{
	int number = LS_M3U8_ERROR_FAILED;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist) && playlist->recordedHead != 0)
		number = playlist->recordedHead->number;
	lsMutexUnlock(g_lsM3u8Lock);
	return number;
}

int lsPlaylistGetRecordedBandwidth(LsPlaylist *playlist, int *bandwidth)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0 || bandwidth == 0)
		return LS_M3U8_ERROR_FAILED;
	*bandwidth = 0;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Segment *segment = playlist->recordedHead;

		result = LS_M3U8_ERROR_NOT_LOADED;
		if (segment != 0 && segment->bandwidth >= 0) {
			*bandwidth = segment->bandwidth;
			result = 0;
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

const char *lsPlaylistGetRecordedUrl(LsPlaylist *playlist, int number)
{
	const char *url = 0;

	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Segment *segment;

		for (segment = playlist->recordedHead; segment != 0; segment = segment->next) {
			if (segment->number == number) {
				url = segment->url;
				break;
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return url;
}

/* Gives a recorded segment its index, made from the same variant and sequence. */
int lsPlaylistSetRecordIndex(LsPlaylist *playlist, int number, LsRecordIndex *index)
{
	int result = LS_M3U8_ERROR_FAILED;

	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Segment *segment;

		for (segment = playlist->recordedHead; segment != 0; segment = segment->next) {
			if (segment->number == number) {
				if ((SceInt16)index->bandwidth == segment->bandwidth && index->sequence == segment->sequence) {
					if (segment->recordIndex != 0)
						lsFree(segment->recordIndex);
					segment->recordIndex = index;
					result = 0;
				}
				break;
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}

LsRecordIndex *lsPlaylistGetRecordIndex(LsPlaylist *playlist, int number)
{
	LsRecordIndex *index = 0;

	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		LsM3u8Segment *segment;

		for (segment = playlist->recordedHead; segment != 0; segment = segment->next) {
			if (segment->number == number) {
				index = segment->recordIndex;
				break;
			}
		}
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return index;
}

int lsPlaylistGetRecordedServedNumber(LsPlaylist *playlist)
{
	int number = LS_M3U8_ERROR_FAILED;

	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist) && playlist->program != 0)
		number = playlist->program->recordedServedNumber;
	lsMutexUnlock(g_lsM3u8Lock);
	return number;
}

/* Lowers the shortest reload interval to a minimum, in milliseconds. */
int lsPlaylistSetReloadMinimum(LsPlaylist *playlist, SceUInt32 minimum)
{
	int result = LS_M3U8_ERROR_FAILED;

	if (playlist == 0)
		return LS_M3U8_ERROR_FAILED;
	lsMutexLock(g_lsM3u8Lock, 0);
	if (lsPlaylistIsOpen(playlist)) {
		if (playlist->reloadMinimum == 0 || minimum < playlist->reloadMinimum)
			playlist->reloadMinimum = minimum;
		result = 0;
	}
	lsMutexUnlock(g_lsM3u8Lock);
	return result;
}
