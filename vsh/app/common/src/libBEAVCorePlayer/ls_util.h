/*
 * The stream library's string helpers: character classes answer -1 for a member and 0 otherwise.
 */
#ifndef LS_UTIL_H
#define LS_UTIL_H

#include <stdarg.h>

int lsUtilVprintf(void *context, const char *format, va_list arguments);
int lsUtilPrintf(void *context, const char *format, ...);
int lsUtilIsSpace(char character);
int lsUtilStrlen(const char *string);
int lsUtilAtoi(const char *string);
int lsUtilHexDigitValue(char character);
int lsUtilParseHexByte(const char *string);
int lsUtilParseHexOctet(const char *string, char **end, int base);
int lsUtilNullPrintf(void *context, const char *format, ...);
int lsUtilIsAlpha(char character);
int lsUtilIsDigit(char character);
int lsUtilIsHexDigit(char character);
int lsUtilIsAlnum(char character);
int lsUtilParseDecimal(const char *string, int length, int *value);
double lsUtilPow(double base, int exponent);
int lsUtilAtof(const char *string, int length, float *value);

#endif
