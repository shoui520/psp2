#include "wp_bpm_path.h"

#include <ctype.h>

unsigned int bpmHashPath(const char *path)
{
	unsigned int hash = 0;
	while (*path != '\0') {
		int ch = tolower(*path++);
		hash = hash * 31u + static_cast<unsigned int>(ch);
	}
	return hash;
}

int bpmCopyPath(char *dst, const char *src, int maxLen)
{
	char *out = dst;
	if (maxLen != 0) {
		do {
			if (--maxLen == 0)
				break;
		} while ((*out++ = *src++) != '\0');
		if (maxLen == 0)
			*out = '\0';
	}
	return static_cast<int>(out - dst);
}

int bpmLowerCopyPath(char *dst, const char *src, int maxLen)
{
	char *out = dst;
	if (maxLen != 0) {
		int ch;
		do {
			if (--maxLen == 0)
				break;
			ch = *src++;
			if (static_cast<unsigned char>(ch) < 0x80u)
				ch = tolower(ch);
			*out++ = static_cast<char>(ch);
		} while (static_cast<char>(ch) != '\0');
		if (maxLen == 0)
			*out = '\0';
	}
	return static_cast<int>(out - dst);
}

int bpmAppendPath(char *dst, const char *src, int maxLen)
{
	char *out = dst;
	if (maxLen != 0) {
		while (*out != '\0') {
			++out;
			if (--maxLen == 0)
				return static_cast<int>(out - dst);
		}
		do {
			if (--maxLen == 0)
				break;
		} while ((*out++ = *src++) != '\0');
		if (maxLen == 0)
			*out = '\0';
	}
	return static_cast<int>(out - dst);
}
