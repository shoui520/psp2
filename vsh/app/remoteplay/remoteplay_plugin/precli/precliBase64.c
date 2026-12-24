/* Base64. */
#include "precli.h"

static const char s_encode[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* the value of each character, -1 for those Base64 does not use */
static const signed char s_decode[256] = {
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 62, -1, -1, -1, 63,
	52, 53, 54, 55, 56, 57, 58, 59, 60, 61, -1, -1, -1, -1, -1, -1,
	-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
	15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, -1, -1, -1, -1, -1,
	-1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
	41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1
};

int precliBase64Encode(const void *data, char *text, int size)
{
	const uint8_t *in = data;
	char *out = text;
	unsigned int bits = 0;

	while (size >= 3) {
		bits = (in[0] << 16) | (in[1] << 8) | in[2];
		in += 3;
		size -= 3;
		out[0] = s_encode[(bits >> 18) & 0x3F];
		out[1] = s_encode[(bits >> 12) & 0x3F];
		out[2] = s_encode[(bits >> 6) & 0x3F];
		out[3] = s_encode[bits & 0x3F];
		out += 4;
	}
	if (size > 0)
		bits = in[0] << 16;
	if (size > 1)
		bits |= in[1] << 8;
	if (size > 0) {
		out[0] = s_encode[(bits >> 18) & 0x3F];
		out[1] = s_encode[(bits >> 12) & 0x3F];
		out[2] = size > 1 ? s_encode[(bits >> 6) & 0x3F] : '=';
		out[3] = '=';
		out += 4;
	}
	*out = '\0';
	return out - text;
}

int precliBase64Decode(const char *text, int size, void *data, int max)
{
	uint8_t *out = data;
	unsigned int bits;
	int value;
	int shift;
	int written = 0;

	if (size == 0)
		return written;
	if (size % 4 != 0)
		return PREMO_ERROR_BASE64_SIZE;

	value = s_decode[(int)text[0]];
	while (size > 4 && max > 3) {
		if (value == -1)
			return PREMO_ERROR_BASE64_CHAR;
		bits = value << 18;
		value = s_decode[(int)text[1]];
		if (value == -1)
			return PREMO_ERROR_BASE64_CHAR;
		bits |= value << 12;
		value = s_decode[(int)text[2]];
		if (value == -1)
			return PREMO_ERROR_BASE64_CHAR;
		bits |= value << 6;
		value = s_decode[(int)text[3]];
		if (value == -1)
			return PREMO_ERROR_BASE64_CHAR;
		bits |= value;
		out[2] = bits;
		out[0] = bits >> 16;
		out[1] = bits >> 8;
		size -= 4;
		text += 4;
		out += 3;
		written += 3;
		max -= 3;
		value = s_decode[(int)text[0]];
	}

	if (value == -1)
		return PREMO_ERROR_BASE64_CHAR;
	bits = value << 18;
	value = s_decode[(int)text[1]];
	if (value == -1)
		return PREMO_ERROR_BASE64_CHAR;
	bits |= value << 12;

	if (text[2] == '=') {
		if (text[3] != '=')
			return PREMO_ERROR_BASE64_CHAR;
		if (max > 0) {
			*out = bits >> 16;
			written++;
		}
		return written;
	}
	value = s_decode[(int)text[2]];
	if (value == -1)
		return PREMO_ERROR_BASE64_CHAR;
	bits |= value << 6;

	if (text[3] == '=') {
		for (shift = 16; shift >= 8 && max != 0; shift -= 8) {
			*out++ = bits >> shift;
			written++;
			max--;
		}
		return written;
	}
	value = s_decode[(int)text[3]];
	if (value == -1)
		return PREMO_ERROR_BASE64_CHAR;
	bits |= value;
	for (shift = 16; shift >= 0 && max != 0; shift -= 8) {
		*out++ = bits >> shift;
		written++;
		max--;
	}
	return written;
}
