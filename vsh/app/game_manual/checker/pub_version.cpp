#include "pub_crt.h"
#include "pub_version.h"

#define VERSION_DIGIT_NUM	9

static inline bool IsRight(const uint8_t *digits)
{
	for (int i = 0; i < VERSION_DIGIT_NUM; i++) {
		if (digits[i] > 9)
			return false;
	}
	return true;
}

/* the text's digits, two before the point */
static inline bool ParseDigits(const char *text, int length, int form, uint8_t *digits)
{
	switch (form) {
	case VERSION_TEXT_2:
		if (length != 5)
			return false;
		digits[1] = text[0] - '0';
		digits[2] = text[1] - '0';
		if (text[2] != '.')
			return false;
		digits[3] = text[3] - '0';
		digits[4] = text[4] - '0';
		break;
	case VERSION_TEXT_3:
		if (length != 6)
			return false;
		digits[1] = text[0] - '0';
		digits[2] = text[1] - '0';
		if (text[2] != '.')
			return false;
		digits[3] = text[3] - '0';
		digits[4] = text[4] - '0';
		digits[5] = text[5] - '0';
		break;
	case VERSION_TEXT_4:
		if (length != 7)
			return false;
		digits[1] = text[0] - '0';
		digits[2] = text[1] - '0';
		if (text[2] != '.')
			return false;
		digits[3] = text[3] - '0';
		digits[4] = text[4] - '0';
		digits[5] = text[5] - '0';
		digits[6] = text[6] - '0';
		break;
	case VERSION_TEXT_3_3:
		if (length != 10)
			return false;
		digits[1] = text[0] - '0';
		digits[2] = text[1] - '0';
		if (text[2] != '.')
			return false;
		digits[3] = text[3] - '0';
		digits[4] = text[4] - '0';
		digits[5] = text[5] - '0';
		if (text[6] != '.')
			return false;
		digits[6] = text[7] - '0';
		digits[7] = text[8] - '0';
		digits[8] = text[9] - '0';
		break;
	case VERSION_TEXT_DIGITS:
		if (length != 8)
			return false;
		for (int i = 0; i < 8; i++)
			digits[i] = text[i] - '0';
		break;
	case VERSION_TEXT_DIGITS_LOW:
		if (length != 8)
			return false;
		for (int i = 0; i < 8; i++)
			digits[i + 1] = text[i] - '0';
		break;
	case VERSION_TEXT_SHORT:
		if (length != 4)
			return false;
		digits[2] = text[0] - '0';
		if (text[1] != '.')
			return false;
		digits[3] = text[2] - '0';
		digits[4] = text[3] - '0';
		break;
	default:
		return false;
	}
	return true;
}

uint32_t ParseVersion(const char *text, int form, int origin, bool *failed)
{
	uint8_t digits[VERSION_DIGIT_NUM];
	int length = PubStrlen(text);
	uint32_t version = 0;

	*failed = true;
	if (text == NULL)
		return 0;
	for (int i = 0; i < VERSION_DIGIT_NUM; i++)
		digits[i] = 0;
	if (!ParseDigits(text, length, form, digits))
		return 0;
	if (!IsRight(digits))
		return 0;

	if (origin == VERSION_FROM_FIRST) {
		if (digits[8] != 0)
			return 0;
		version = (digits[0] << 28) | (digits[1] << 24) | (digits[2] << 20) |
			  (digits[3] << 16) | (digits[4] << 12) | (digits[5] << 8) |
			  (digits[6] << 4) | digits[7];
	} else if (origin == VERSION_FROM_SECOND) {
		if (digits[0] != 0)
			return 0;
		version = (digits[1] << 28) | (digits[2] << 24) | (digits[3] << 20) |
			  (digits[4] << 16) | (digits[5] << 12) | (digits[6] << 8) |
			  (digits[7] << 4) | digits[8];
	} else {
		return 0;
	}
	*failed = false;
	return version;
}

/* whether the digits fit the form; prints them */
static inline bool PrintDigits(char *text, int size, const uint8_t *digits, int form)
{
	switch (form) {
	case VERSION_TEXT_2:
		if (size < 6 || digits[0] != 0 || digits[5] != 0 || digits[6] != 0 ||
		    digits[7] != 0 || digits[8] != 0)
			return false;
		PubSnprintf(text, size, "%d%d.%d%d", digits[1], digits[2], digits[3], digits[4]);
		break;
	case VERSION_TEXT_3:
		if (size < 7 || digits[0] != 0 || digits[6] != 0 || digits[7] != 0 ||
		    digits[8] != 0)
			return false;
		PubSnprintf(text, size, "%d%d.%d%d%d", digits[1], digits[2], digits[3], digits[4],
			    digits[5]);
		break;
	case VERSION_TEXT_4:
		if (size < 8 || digits[0] != 0 || digits[7] != 0 || digits[8] != 0)
			return false;
		PubSnprintf(text, size, "%d%d.%d%d%d%d", digits[1], digits[2], digits[3],
			    digits[4], digits[5], digits[6]);
		break;
	case VERSION_TEXT_3_3:
		if (size < 11 || digits[0] != 0)
			return false;
		PubSnprintf(text, size, "%d%d.%d%d%d.%d%d%d", digits[1], digits[2], digits[3],
			    digits[4], digits[5], digits[6], digits[7], digits[8]);
		break;
	case VERSION_TEXT_DIGITS:
		if (size < 9 || digits[8] != 0)
			return false;
		PubSnprintf(text, size, "%d%d%d%d%d%d%d%d", digits[0], digits[1], digits[2],
			    digits[3], digits[4], digits[5], digits[6], digits[7]);
		break;
	case VERSION_TEXT_DIGITS_LOW:
		if (size < 9 || digits[0] != 0)
			return false;
		PubSnprintf(text, size, "%d%d%d%d%d%d%d%d", digits[1], digits[2], digits[3],
			    digits[4], digits[5], digits[6], digits[7], digits[8]);
		break;
	case VERSION_TEXT_SHORT:
		if (size < 5 || digits[0] != 0 || digits[1] != 0 || digits[5] != 0 ||
		    digits[6] != 0 || digits[7] != 0 || digits[8] != 0)
			return false;
		PubSnprintf(text, size, "%d.%d%d", digits[2], digits[3], digits[4]);
		break;
	default:
		return false;
	}
	return true;
}

char *PrintVersion(char *text, int size, uint32_t version, int origin, int form, bool *failed)
{
	uint8_t digits[VERSION_DIGIT_NUM];

	*failed = true;
	if (text == NULL)
		return text;
	for (int i = 0; i < VERSION_DIGIT_NUM; i++)
		digits[i] = 0xff;
	if (origin == VERSION_FROM_FIRST) {
		digits[0] = version >> 28;
		digits[1] = (version >> 24) & 0xf;
		digits[2] = (version >> 20) & 0xf;
		digits[3] = (version >> 16) & 0xf;
		digits[4] = (version >> 12) & 0xf;
		digits[5] = (version >> 8) & 0xf;
		digits[6] = (version >> 4) & 0xf;
		digits[7] = version & 0xf;
		digits[8] = 0;
	} else if (origin == VERSION_FROM_SECOND) {
		digits[0] = 0;
		digits[1] = version >> 28;
		digits[2] = (version >> 24) & 0xf;
		digits[3] = (version >> 20) & 0xf;
		digits[4] = (version >> 16) & 0xf;
		digits[5] = (version >> 12) & 0xf;
		digits[6] = (version >> 8) & 0xf;
		digits[7] = (version >> 4) & 0xf;
		digits[8] = version & 0xf;
	}
	if (IsRight(digits) && PrintDigits(text, size, digits, form))
		*failed = false;
	else
		text[0] = 0;
	return text;
}
