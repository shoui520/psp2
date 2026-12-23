/* The C library as the publishing tools' library calls it, one function each. */
#ifndef CHECKER_PUB_CRT_H
#define CHECKER_PUB_CRT_H

#include <stddef.h>
#include <stdint.h>

/* a time of a file or of the clock */
struct PubTime {
	PubTime()
		: timezone(0), year(0), month(0), day(0), hour(0), minute(0), second(0), centisecond(0)
	{
	}

	int16_t timezone;
	uint16_t year;
	uint8_t month;
	uint8_t day;
	uint8_t hour;
	uint8_t minute;
	uint8_t second;
	uint8_t centisecond;
};

char *PubStrncat(char *to, const char *from, uint32_t size);
char *PubStrncpy(char *to, const char *from, uint32_t size);
int PubStrcmp(const char *left, const char *right);
int PubStrncmp(const char *left, const char *right, uint32_t size);
void *PubMemset(void *to, int value, uint32_t size);
void *PubMemcpy(void *to, const void *from, uint32_t size);
void *PubMemmove(void *to, const void *from, uint32_t size);
int PubMemcmp(const void *left, const void *right, uint32_t size);
uint32_t PubStrlen(const char *string);
char *PubStrchr(const char *string, int character);
char *PubStrrchr(const char *string, int character);
uint32_t PubStrtoul(const char *string, char **end, int base);
int PubPrintf(const char *format, ...);
int PubSnprintf(char *buffer, uint32_t size, const char *format, ...);
void PubGetLocalTime(PubTime *time);

/* whether the names are equal, letters of either case being one */
bool PubIsSameName(const char *left, const char *right);

/* sets a copy of a string, made with new */
static inline void PubDuplicate(char **copy, const char *string)
{
	*copy = new char[PubStrlen(string) + 1];
	PubStrncpy(*copy, string, PubStrlen(string) + 1);
}

#endif
