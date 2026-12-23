#include <stddef.h>
#include <std/string.h>
#include "pub_hmac.h"
#include "pub_param.h"
#include "pub_tool_info.h"

#define TOOL_TIME_TEXT_LENGTH	30
#define TOOL_TIME_VERSION	2
#define CONTENT_ID_SIZE		48

/* the "asa" item: a content's time and the start of its digest with the content's ID */
struct ToolTime {
	uint8_t version;
	uint8_t time[8];
	uint8_t digest[6];
};

static const uint8_t s_toolTimeKey[SHA1_BLOCK_SIZE] = {
	0xa5, 0x01, 0x1d, 0x77, 0x9d, 0x3a, 0x8d, 0x63, 0xf8, 0x68, 0x3d, 0x6e, 0x67, 0xcb, 0x32,
	0x6f, 0x80, 0x75, 0x5d, 0xf3, 0xa2, 0x94, 0xec, 0xd1, 0x8d, 0xa2, 0x07, 0xc5, 0x09, 0x23,
	0x08, 0x34, 0x86, 0x77, 0xa9, 0x34, 0xd0, 0xe2, 0x69, 0x58, 0xb8, 0xa0, 0xec, 0x82, 0x71,
	0x06, 0x88, 0x67, 0xdb, 0x78, 0xca, 0x15, 0xb7, 0xf8, 0x54, 0x52, 0x37, 0x9c, 0x06, 0x3a,
	0xb3, 0xba, 0xef, 0x19,
};

int GetToolInfo(const char *info, const char *key, char *value)
{
	if (key == NULL || value == NULL || *key == 0)
		return -1;
	*value = 0;

	int keyLength = sce_paf_strlen(key);
	if (info == NULL)
		return -1;
	for (;;) {
		const char *equal = sce_paf_strchr(info, '=');
		if (equal == NULL)
			return -2;

		const char *start = equal + 1;
		const char *comma = sce_paf_strchr(start, ',');
		if (equal - info == keyLength && sce_paf_strncmp(info, key, keyLength) == 0) {
			int length = comma - start;
			if (comma == NULL)
				length = sce_paf_strlen(start);
			if (length >= TOOL_INFO_VALUE_SIZE)
				return -4;
			sce_paf_strncpy(value, start, length);
			value[length] = 0;
			return 0;
		}
		if (comma == NULL)
			return -3;
		info = comma + 1;
	}
}

static inline int GetHexDigit(char character)
{
	if (character >= '0' && character <= '9')
		return character - '0';
	if (character >= 'A' && character <= 'F')
		return character - 'A' + 10;
	if (character >= 'a' && character <= 'f')
		return character - 'a' + 10;
	return -1;
}

static inline int ParseHex(const char *text, uint8_t *data)
{
	if (text == NULL || data == NULL)
		return -1;

	int digit = GetHexDigit(text[0]);
	if (digit < 0)
		return -1;
	uint8_t high = digit;
	*data = high << 4;
	digit = GetHexDigit(text[1]);
	if (digit < 0)
		return -1;
	*data = (high << 4) + digit;
	return 0;
}

int GetToolTime(const char *info, const char *contentId, uint64_t *time)
{
	char text[TOOL_INFO_VALUE_SIZE];
	ToolTime toolTime;

	*time = 0;
	if (info == NULL)
		return 0;
	if (GetToolInfo(info, "asa", text) != 0)
		return 0;
	if (sce_paf_strlen(text) != TOOL_TIME_TEXT_LENGTH)
		return -1;
	for (int i = 0; i < (int)sizeof(toolTime); i++) {
		if (ParseHex(&text[i * 2], &((uint8_t *)&toolTime)[i]) != 0)
			return -1;
	}
	if (toolTime.version != TOOL_TIME_VERSION)
		return -1;

	CHmacSha1 hmac;
	char id[CONTENT_ID_SIZE];
	uint8_t digest[SHA1_DIGEST_SIZE];

	sce_paf_memset(id, 0, sizeof(id));
	if (contentId == NULL)
		return -1;
	sce_paf_strncpy(id, contentId, sizeof(id));
	hmac.setKey(s_toolTimeKey, sizeof(s_toolTimeKey));
	hmac.update(id, sizeof(id));
	hmac.update(toolTime.time, sizeof(toolTime.time));
	hmac.final(digest);
	if (sce_paf_memcmp(digest, toolTime.digest, sizeof(toolTime.digest)) != 0)
		return -1;
	*time = PubGetBigU64(toolTime.time);
	return 0;
}
