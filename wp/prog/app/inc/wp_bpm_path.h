#pragma once

#include <stddef.h>

unsigned int bpmHashPath(const char *path);
int bpmCopyPath(char *dst, const char *src, int maxLen);
int bpmLowerCopyPath(char *dst, const char *src, int maxLen);
int bpmAppendPath(char *dst, const char *src, int maxLen);
