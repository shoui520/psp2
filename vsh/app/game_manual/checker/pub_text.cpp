#include <std/string.h>
#include "pub_text.h"
#include "ucdn.h"

#define TEXT_BUFFER_SIZE	256
#define BIDI_CLASS_NONE		0xff

/* the lines' limits so far */
static inline void UpdateLine(int size, int length, int *sizeMax, int *lengthMax)
{
	if (size > *sizeMax)
		*sizeMax = size;
	if (length > *lengthMax)
		*lengthMax = length;
}

int CheckText(CStream *stream, bool terminated, uint64_t size, int64_t *length, int *lineNum,
	      int *lineSizeMax, bool *hasBom, int *lineLengthMax, int allowed, uint16_t *controls)
{
	uint8_t buffer[TEXT_BUFFER_SIZE];
	int lineSize = 0;
	int lineLength = 0;
	int used = 0;

	if (!stream->isOpen())
		return -1;

	*length = 0;
	*lineNum = 1;
	*lineSizeMax = 0;
	*hasBom = false;
	*lineLengthMax = 0;
	*controls = 0;

	while ((uint64_t)*length < size) {
		int part = size - *length;
		if (size - *length > (uint64_t)(int64_t)(TEXT_BUFFER_SIZE - used))
			part = TEXT_BUFFER_SIZE - used;
		if (stream->read(&buffer[used], part) != part)
			return -2;
		used += part;

		int position = 0;
		const uint8_t *text = buffer;
		while (position < used) {
			int first = *text;
			int characterSize = GetCharacterSize(first);
			if (characterSize == 0)
				return -3;

			int next = position + characterSize;
			if (next > used)
				break;
			for (int i = 1; i < characterSize; i++) {
				if ((buffer[position + i] & 0xc0) != 0x80)
					return -4;
			}

			if (first == 0) {
				if (!terminated)
					return -5;
				UpdateLine(lineSize, lineLength, lineSizeMax, lineLengthMax);
				*length += position + 1;
				return 0;
			}
			if (first == '\n' && (allowed & TEXT_CONTROL_LF)) {
				(*lineNum)++;
				UpdateLine(lineSize, lineLength, lineSizeMax, lineLengthMax);
				*controls |= TEXT_CONTROL_LF;
				lineLength = 0;
				lineSize = 0;
			} else if (first == '\r' && (allowed & TEXT_CONTROL_CRLF)) {
				if (position + 2 > used)
					break;
				if (text[1] != '\n')
					return -8;
				(*lineNum)++;
				UpdateLine(lineSize, lineLength, lineSizeMax, lineLengthMax);
				*controls |= TEXT_CONTROL_CRLF;
				lineLength = 0;
				lineSize = 0;
			} else if (first == '\t' && (allowed & TEXT_CONTROL_TAB)) {
				*controls |= TEXT_CONTROL_TAB;
			} else if (first < ' ') {
				if (!(allowed & TEXT_CONTROL_OTHER))
					return -9;
				*controls |= TEXT_CONTROL_OTHER;
			}

			if (characterSize == 3 && first == 0xef && text[1] == 0xbb &&
			    text[2] == 0xbf)
				*hasBom = true;

			if (first == '\n' && (allowed & TEXT_CONTROL_LF)) {
			} else if (first == '\r' && (allowed & TEXT_CONTROL_CRLF)) {
				next = position + 1 + characterSize;
			} else {
				lineSize += characterSize;
				lineLength++;
			}
			position = next;
			text = &buffer[position];
		}
		used -= position;
		sce_paf_memmove(buffer, text, used);
		*length += part;
	}
	if (used != 0)
		return -7;
	UpdateLine(lineSize, lineLength, lineSizeMax, lineLengthMax);
	if (terminated)
		return -6;
	return 0;
}

CTextInfo::CTextInfo(CStream *stream)
	: m_valid(false), m_lineNum(-1), m_lineSizeMax(-1), m_hasBom(false), m_controls(0)
{
	int64_t length;

	if (stream->open() != 0)
		return;

	int ret = CheckText(stream, false, stream->m_state.m_size, &length, &m_lineNum,
			    &m_lineSizeMax, &m_hasBom, &m_lineLengthMax, TEXT_CONTROL_ALL,
			    &m_controls);
	stream->close();
	if (ret != 0 || length != stream->m_state.m_size)
		return;
	m_valid = true;
}

int DecodeCharacter(const char *text, int size, uint32_t *character)
{
	const uint8_t *data = (const uint8_t *)text;

	*character = 0;
	if (text == NULL || size <= 0 || size >= 6)
		return -1;
	for (int i = 1; i < size; i++) {
		if ((data[i] & 0xc0) != 0x80)
			return -1;
	}

	uint32_t first = data[0];
	if (!(first & 0x80)) {
		if (size != 1)
			return -1;
		*character = first & 0x7f;
		if (*character > 0x7f)
			return -1;
	} else if ((first & 0xe0) == 0xc0) {
		if (size != 2)
			return -1;
		*character = ((first & 0x1f) << 6) | (data[1] & 0x3f);
		if (*character < 0x80 || *character > 0x7ff)
			return -1;
	} else if ((first & 0xf0) == 0xe0) {
		if (size != 3)
			return -1;
		*character = ((first & 0xf) << 12) | ((data[1] & 0x3f) << 6) | (data[2] & 0x3f);
		if (*character < 0x800 || *character > 0xffff)
			return -1;
	} else if ((first & 0xf8) == 0xf0) {
		if (size != 4)
			return -1;
		*character = ((first & 7) << 18) | ((data[1] & 0x3f) << 12) |
			     ((data[2] & 0x3f) << 6) | (data[3] & 0x3f);
		if (*character < 0x10000 || *character > 0x1fffff)
			return -1;
	} else if ((first & 0xfc) == 0xf8) {
		if (size != 5)
			return -1;
		*character = ((first & 3) << 24) | ((data[1] & 0x3f) << 18) |
			     ((data[2] & 0x3f) << 12) | ((data[3] & 0x3f) << 6) | (data[4] & 0x3f);
		if (*character < 0x200000 || *character > 0x3ffffff)
			return -1;
	} else {
		return -1;
	}
	return 0;
}

bool IsBom(const char *text, int size)
{
	uint32_t character;

	if (DecodeCharacter(text, size, &character) != 0)
		return false;
	return character == 0xfeff;
}

bool IsArabic(const char *text, int size)
{
	uint32_t character;

	if (DecodeCharacter(text, size, &character) != 0)
		return false;
	return (character >= 0x600 && character <= 0x6ff) ||
	       (character >= 0x750 && character <= 0x77f) ||
	       (character >= 0x8a0 && character <= 0x8ff) ||
	       (character >= 0xfb50 && character <= 0xfdff) ||
	       (character >= 0xfe70 && character <= 0xfefe);
}

bool IsPrivatePicture(const char *text, int size)
{
	uint32_t character;

	if (DecodeCharacter(text, size, &character) != 0)
		return false;
	return character >= 0xf860 && character <= 0xf8ff;
}

int CheckDirection(const char *text, bool *hasMark, bool *isMixed)
{
	*hasMark = false;
	*isMixed = false;
	if (text == NULL)
		return -1;

	int first = BIDI_CLASS_NONE;
	const uint8_t *data = (const uint8_t *)text;
	while (*data != 0) {
		int size = GetCharacterSize(*data);
		if (size == 0)
			return -1;

		uint32_t character;
		int bidiClass = BIDI_CLASS_NONE;
		if (DecodeCharacter((const char *)data, size, &character) == 0)
			bidiClass = (uint8_t)ucdn_get_bidi_class(character);
		switch (bidiClass) {
		case UCDN_BIDI_CLASS_L:
			if (first == BIDI_CLASS_NONE)
				first = bidiClass;
			break;
		case UCDN_BIDI_CLASS_R:
		case UCDN_BIDI_CLASS_AL:
			if (first == BIDI_CLASS_NONE)
				first = bidiClass;
			if (first == UCDN_BIDI_CLASS_L)
				*isMixed = true;
			break;
		case UCDN_BIDI_CLASS_LRE:
		case UCDN_BIDI_CLASS_LRO:
		case UCDN_BIDI_CLASS_RLE:
		case UCDN_BIDI_CLASS_RLO:
		case UCDN_BIDI_CLASS_PDF:
		case UCDN_BIDI_CLASS_LRI:
		case UCDN_BIDI_CLASS_RLI:
		case UCDN_BIDI_CLASS_FSI:
		case UCDN_BIDI_CLASS_PDI:
			*hasMark = true;
			break;
		case BIDI_CLASS_NONE:
			return -1;
		}
		data += size;
	}
	return 0;
}
