#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

/*
 * atoi() of a decimal, an octal ("0...") or a hexadecimal ("0x..." or "0X...") number.
 */
int
atoi(cp)
	const char *cp;
{
	int n = 0;
	char c;

	if (*cp == '0') {
		if (cp[1] == 'x' || cp[1] == 'X') {
			cp += 2;
			for (;;) {
				c = *cp++;
				if (isdigit(c))
					n = n * 16 + c - '0';
				else if (c >= 'a' && c <= 'f')
					n = n * 16 + c - 'a' + 10;
				else if (c >= 'A' && c <= 'F')
					n = n * 16 + c - 'A' + 10;
				else
					break;
			}
		} else {
			while (*++cp >= '0' && *cp <= '8')
				n = n * 8 + *cp - '0';
		}
	} else {
		while (isdigit(*cp))
			n = n * 10 + *cp++ - '0';
	}
	return (n);
}
