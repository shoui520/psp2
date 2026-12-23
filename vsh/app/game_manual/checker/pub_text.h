/* Checks of UTF-8 texts. */
#ifndef CHECKER_PUB_TEXT_H
#define CHECKER_PUB_TEXT_H

#include <stdint.h>
#include "pub_stream.h"

/* control characters: those a text may have and those one has */
#define TEXT_CONTROL_LF		0x0001
#define TEXT_CONTROL_CRLF	0x0002
#define TEXT_CONTROL_TAB	0x0004
#define TEXT_CONTROL_OTHER	0x8000
#define TEXT_CONTROL_ALL	0xffff

/*
 * Reads a text: 0 when it is right. One that must be terminated ends with a zero within the size,
 * others take all of it.
 */
int CheckText(CStream *stream, bool terminated, uint64_t size, int64_t *length, int *lineNum,
	      int *lineSizeMax, bool *hasBom, int *lineLengthMax, int allowed, uint16_t *controls);

/* a whole file as a text */
class CTextInfo {
public:
	CTextInfo(CStream *stream);

	bool m_valid;
	int m_lineNum;
	int m_lineSizeMax;
	bool m_hasBom;
	int m_lineLengthMax;
	uint16_t m_controls;
};

/* the bytes of a character by its first one; 0 when it cannot be the first */
static inline int GetCharacterSize(uint8_t first)
{
	if (!(first & 0x80))
		return 1;
	if ((first & 0xe0) == 0xc0)
		return 2;
	if ((first & 0xf0) == 0xe0)
		return 3;
	if ((first & 0xf8) == 0xf0)
		return 4;
	if ((first & 0xfc) == 0xf8)
		return 5;
	return 0;
}

int DecodeCharacter(const char *text, int size, uint32_t *character);
bool IsBom(const char *text, int size);
bool IsArabic(const char *text, int size);
/* of the private use area, one the console has pictures for */
bool IsPrivatePicture(const char *text, int size);
/* the marks that change the direction, and right-to-left letters after left-to-right ones */
int CheckDirection(const char *text, bool *hasMark, bool *isMixed);


#endif
