/*
 * The stream library's M3U8 playlists: the list of loaded playlists under "lsM3U8Lock" and the
 * parse buffer (names ours).
 */
#include "ls_globals.h"
#include "ls_mem.h"
#include "ls_m3u8.h"

#define LS_M3U8_ERROR_FAILED		(-1)
#define LS_M3U8_ERROR_URL_TOO_LONG	(-5)
#define LS_M3U8_ERROR_MEMORY		(-9)
#define LS_M3U8_ERROR_STRING_TOO_LONG	(-17)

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
int lsM3u8NextLine(const char *buffer, int *position)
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
	segment->buffer = 0;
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
		if (segment->buffer != 0)
			lsFree(segment->buffer);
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
			return LS_M3U8_ERROR_URL_TOO_LONG;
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
			return LS_M3U8_ERROR_URL_TOO_LONG;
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
				SceInt64 sign = -1;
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
			int index = *position + 3;

			*position = index;
			if (lsM3u8LineLength(buffer, index) > 0) {
				result = lsM3u8ParseHex(&buffer[index], parser->key->iv);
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
	if (length >= urlMax) {
		key = (LsM3u8Key *)lsAlloc(4, sizeof(LsM3u8Key) + length + 1);
		if (key == 0)
			return result;
		key->allocated = 1;
	} else {
		key = (LsM3u8Key *)lsArenaAlloc(&playlist->keyArena, LS_M3U8_KEY_SLOTS, 4, urlMax + sizeof(LsM3u8Key));
		if (key == 0)
			return result;
		key->allocated = 0;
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
	return 0;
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
	program->numberLimit = -1;
	program->recordedNumber = -1;
	program->switchNumber = -1;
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
	tail = playlist->programTail;
	program->next = 0;
	program->prev = tail;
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
	LsM3u8Variant *prev;
	LsM3u8Variant *next;
	LsPlaylist *playlist;

	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	prev = variant->activePrev;
	next = variant->activeNext;
	playlist = variant->playlist;
	if (prev == 0 && next == 0 && variant != playlist->activeHead)
		return 0;
	if (prev != 0)
		prev->activeNext = next;
	else
		playlist->activeHead = next;
	if (next != 0)
		next->activePrev = prev;
	else
		playlist->activeTail = prev;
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
		SceSize length;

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

void lsPlaylistDestroy(LsPlaylist *playlist)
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
	current = lsM3u8ProgramCreate(id);
	if (current == 0)
		return LS_M3U8_ERROR_MEMORY;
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
	LsM3u8Variant *prev;
	LsM3u8Variant *next;

	if (variant == 0)
		return LS_M3U8_ERROR_FAILED;
	prev = variant->prev;
	next = variant->next;
	if (prev == 0 && next == 0 && variant != program->variantHead)
		return 0;
	if (prev != 0)
		prev->next = next;
	else
		program->variantHead = next;
	if (next != 0)
		next->prev = prev;
	else
		program->variantTail = prev;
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

	if (playlist != 0 && variant != 0) {
		result = lsPlaylistGetProgram(playlist, programId, &program);
		if (program != 0) {
			if (lsM3u8ProgramFindVariant(program, bandwidth, codecs, url, width, height, &found) != 0) {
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
			} else {
				result = 0;
				*variant = found;
			}
		}
		if (codecs != 0)
			lsFree(codecs);
		return result;
	}
	if (codecs != 0)
		lsFree(codecs);
	return LS_M3U8_ERROR_FAILED;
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
