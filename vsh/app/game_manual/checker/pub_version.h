/* Versions as text: "01.00", "01.000.000" and so on. */
#ifndef CHECKER_PUB_VERSION_H
#define CHECKER_PUB_VERSION_H

#include <stdint.h>

/* how a version's text is */
enum {
	/* "03.50" */
	VERSION_TEXT_2 = 1,
	/* "03.500" */
	VERSION_TEXT_3 = 2,
	/* "03.5000" */
	VERSION_TEXT_4 = 4,
	/* "03.500.000" */
	VERSION_TEXT_3_3 = 8,
	/* "03500000" from the highest digit, and from the one after it */
	VERSION_TEXT_DIGITS = 16,
	VERSION_TEXT_DIGITS_LOW = 32,
	/* "3.50" */
	VERSION_TEXT_SHORT = 64
};

/* what a version's highest digit is: that of the nine digits, or the next one */
enum {
	VERSION_FROM_FIRST = 0x1000,
	VERSION_FROM_SECOND = 0x2000
};

/* a version of eight BCD digits */
uint32_t ParseVersion(const char *text, int form, int origin, bool *failed);
char *PrintVersion(char *text, int size, uint32_t version, int origin, int form, bool *failed);

#endif
