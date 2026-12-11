/*
 * The stream library's string helpers.
 */
#include <libkernel/libkernel.h>
#include "ls_util.h"

#define LS_UTIL_DECIMAL_MAX 256

int lsUtilVprintf(void *context, const char *format, va_list arguments)
{
	(void)context;
	return sceClibVprintf(format, arguments);
}

int lsUtilPrintf(void *context, const char *format, ...)
{
	va_list arguments;
	int result;

	(void)context;
	va_start(arguments, format);
	result = sceClibVprintf(format, arguments);
	va_end(arguments);
	return result;
}

int lsUtilIsSpace(char character)
{
	if (character == ' ' || character == '\t' || character == '\n' || character == '\r' ||
		character == '\v' || character == '\f')
		return -1;
	return 0;
}

int lsUtilStrlen(const char *string)
{
	int length;

	if (string == 0)
		return 0;
	length = 0;
	while (string[length] != '\0')
		length++;
	return length;
}

/* Reads the number from its last character back: spaces may surround it, '-' may lead it. */
int lsUtilAtoi(const char *string)
{
	const char *cursor;
	int length;
	int value;
	int scale;
	bool digitSeen;
	bool spaceInside;

	if (string == 0)
		return 0;
	length = lsUtilStrlen(string);
	cursor = string + length;
	value = 0;
	digitSeen = false;
	spaceInside = false;
	scale = 1;
	while (length > 0) {
		char character = cursor[-1];
		int digit = -1;

		switch (character) {
		case '0': digit = 0; break;
		case '1': digit = 1; break;
		case '2': digit = 2; break;
		case '3': digit = 3; break;
		case '4': digit = 4; break;
		case '5': digit = 5; break;
		case '6': digit = 6; break;
		case '7': digit = 7; break;
		case '8': digit = 8; break;
		case '9': digit = 9; break;
		default: break;
		}
		if (digit != -1) {
			digitSeen = true;
		} else {
			digit = 0;
			if (digitSeen && character == '-') {
				if (spaceInside)
					return 0;
				value = -value;
				break;
			}
			if (character != ' ' && character != '\t' && character != '\n' && character != '\r' &&
				character != '\v' && character != '\f')
				return 0;
			if (!digitSeen) {
				cursor--;
				length--;
				continue;
			}
			spaceInside = true;
		}
		value += scale * digit;
		scale *= 10;
		cursor--;
		length--;
	}
	return value;
}

int lsUtilHexDigitValue(char character)
{
	int value = -1;

	switch (character) {
	case '0': value = 0; break;
	case '1': value = 1; break;
	case '2': value = 2; break;
	case '3': value = 3; break;
	case '4': value = 4; break;
	case '5': value = 5; break;
	case '6': value = 6; break;
	case '7': value = 7; break;
	case '8': value = 8; break;
	case '9': value = 9; break;
	case 'A': case 'a': value = 10; break;
	case 'B': case 'b': value = 11; break;
	case 'C': case 'c': value = 12; break;
	case 'D': case 'd': value = 13; break;
	case 'E': case 'e': value = 14; break;
	case 'F': case 'f': value = 15; break;
	default: break;
	}
	return value;
}

/* "0x" and up to two hex digits; one valid digit alone is its value. */
int lsUtilParseHexByte(const char *string)
{
	int high, low;

	if (string == 0 || string[0] != '0')
		return 0;
	if (string[1] != 'x' && string[1] != 'X')
		return 0;
	high = lsUtilHexDigitValue(string[2]);
	low = lsUtilHexDigitValue(string[3]);
	if (high != -1 && low != -1)
		return high * 16 + low;
	if (low == -1)
		return high;
	return 0;
}

/* Called like strtol; the end pointer and the base are ignored. */
int lsUtilParseHexOctet(const char *string, char **end, int base)
{
	int high, low;

	(void)end;
	(void)base;
	if (string == 0 || string[0] != '0')
		return 0;
	if (string[1] != 'x' && string[1] != 'X')
		return 0;
	high = lsUtilHexDigitValue(string[2]);
	low = lsUtilHexDigitValue(string[3]);
	if (high != -1 && low != -1)
		return high * 16 + low;
	if (low == -1)
		return high;
	return 0;
}

int lsUtilNullPrintf(void *context, const char *format, ...)
{
	(void)context;
	(void)format;
	return 0;
}

int lsUtilIsAlpha(char character)
{
	if (character == 'a' || character == 'b' || character == 'c' || character == 'd' ||
		character == 'e' || character == 'f' || character == 'g' || character == 'h' ||
		character == 'i' || character == 'j' || character == 'k' || character == 'l' ||
		character == 'm' || character == 'n' || character == 'o' || character == 'p' ||
		character == 'q' || character == 'r' || character == 's' || character == 't' ||
		character == 'u' || character == 'v' || character == 'w' || character == 'x' ||
		character == 'y' || character == 'z' || character == 'A' || character == 'B' ||
		character == 'C' || character == 'D' || character == 'E' || character == 'F' ||
		character == 'G' || character == 'H' || character == 'I' || character == 'J' ||
		character == 'K' || character == 'L' || character == 'M' || character == 'N' ||
		character == 'O' || character == 'P' || character == 'Q' || character == 'R' ||
		character == 'S' || character == 'T' || character == 'U' || character == 'V' ||
		character == 'W' || character == 'X' || character == 'Y' || character == 'Z')
		return -1;
	return 0;
}

int lsUtilIsDigit(char character)
{
	if (character == '0' || character == '1' || character == '2' || character == '3' ||
		character == '4' || character == '5' || character == '6' || character == '7' ||
		character == '8' || character == '9')
		return -1;
	return 0;
}

int lsUtilIsHexDigit(char character)
{
	if (character == '0' || character == '1' || character == '2' || character == '3' ||
		character == '4' || character == '5' || character == '6' || character == '7' ||
		character == '8' || character == '9' || character == 'a' || character == 'A' ||
		character == 'b' || character == 'B' || character == 'c' || character == 'C' ||
		character == 'd' || character == 'D' || character == 'e' || character == 'E' ||
		character == 'f' || character == 'F')
		return -1;
	return 0;
}

int lsUtilIsAlnum(char character)
{
	if (character == '0' || character == '1' || character == '2' || character == '3' ||
		character == '4' || character == '5' || character == '6' || character == '7' ||
		character == '8' || character == '9' ||
		lsUtilIsAlpha(character))
		return -1;
	return 0;
}

/* Copies up to LS_UTIL_DECIMAL_MAX decimal digits and converts them. */
int lsUtilParseDecimal(const char *string, int length, int *value)
{
	char digits[LS_UTIL_DECIMAL_MAX + 1];
	int index;

	if (string == 0 || value == 0)
		return -1;
	*value = 0;
	if (length > LS_UTIL_DECIMAL_MAX)
		return -1;
	for (index = 0; index < length; index++) {
		char character = string[index];

		if (character == '0' || character == '1' || character == '2' || character == '3' ||
			character == '4' || character == '5' || character == '6' || character == '7' ||
			character == '8' || character == '9')
			digits[index] = character;
		else
			return -1;
	}
	digits[index] = '\0';
	*value = lsUtilAtoi(digits);
	return 0;
}

/* base to the power of a positive exponent; 0 for no exponent. */
double lsUtilPow(double base, int exponent)
{
	double result = 0.0;
	int i;

	for (i = 0; i < exponent; i++)
		result = result == 0.0 ? base : base * result;
	return result;
}

/*
 * Converts a decimal (or "0x" hex) number with an optional fraction and exponent; each digit run
 * holds at most LS_UTIL_DECIMAL_MAX characters. The length is not used.
 */
int lsUtilAtof(const char *string, int length, float *value)
{
	char digits[LS_UTIL_DECIMAL_MAX + 1];
	float fraction = 0.0f;
	float scale = 1.0f;
	float integer = 0.0f;
	float result;
	int negative = 0;
	int exponentIndex = 0;
	const char *cursor;
	char character;
	int hex;
	int count;

	(void)length;
	if (string == 0 || value == 0)
		return -1;
	cursor = string;
	while (lsUtilIsSpace(*cursor))
		cursor++;
	if (*cursor == '\0')
		return 0;
	if (*cursor == '+') {
		cursor++;
	} else if (*cursor == '-') {
		cursor++;
		negative = 1;
	}
	hex = 0;
	if (*cursor == '0') {
		do {
			character = *++cursor;
			if (character == 'x' || character == 'X')
				hex = 1;
		} while (character == '0');
	}
	count = 0;
	if (hex) {
		while (lsUtilIsHexDigit(*cursor)) {
			digits[count++] = *cursor++;
			if (count > LS_UTIL_DECIMAL_MAX)
				return 0;
		}
	} else {
		while (lsUtilIsDigit(*cursor)) {
			digits[count++] = *cursor++;
			if (count > LS_UTIL_DECIMAL_MAX)
				return 0;
		}
	}
	if (count > 0) {
		digits[count] = '\0';
		integer = (float)lsUtilAtoi(digits);
	}
	character = *cursor;
	if (character == '.') {
		int places = 0;

		if (*++cursor == '0') {
			do {
				places++;
			} while (*++cursor == '0');
		}
		count = 0;
		while (lsUtilIsDigit(character = *cursor)) {
			digits[count++] = *cursor++;
			places++;
			if (count > LS_UTIL_DECIMAL_MAX)
				return 0;
		}
		if (count > 0) {
			double divisor;
			int numerator;
			int index;

			digits[count] = '\0';
			numerator = lsUtilAtoi(digits);
			character = *cursor;
			divisor = 0.0;
			for (index = 0; index < places; index++)
				divisor = divisor == 0.0 ? 10.0 : divisor * 10.0;
			fraction = (float)numerator / (float)divisor;
		}
	}
	if (character == 'e' || character == 'E') {
		int exponentNegative = 0;

		cursor++;
		if (*cursor == '+') {
			cursor++;
		} else if (*cursor == '-') {
			exponentNegative = 1;
			cursor++;
		}
		count = 0;
		while (lsUtilIsDigit(*cursor)) {
			digits[count++] = *cursor++;
			if (count > LS_UTIL_DECIMAL_MAX)
				return 0;
		}
		if (count > 0) {
			double power = 0.0;
			int exponent;

			digits[count] = '\0';
			exponent = lsUtilAtoi(digits);
			if (exponentNegative) {
				for (; exponentIndex < exponent; exponentIndex++)
					power = power == 0.0 ? 10.0 : power * 10.0;
				power = 1.0 / power;
			} else {
				for (; exponentIndex < exponent; exponentIndex++)
					power = power == 0.0 ? 10.0 : power * 10.0;
			}
			scale = (float)power;
		}
	}
	result = (fraction + integer) * scale;
	if (negative)
		result = -result;
	*value = result;
	return 0;
}
