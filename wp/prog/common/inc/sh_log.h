#pragma once

char *wpHeapAssert(const char *expr, const char *file, int line) __attribute__((noinline));
char *wpHeapLog(const char *tag, const char *file, int line, const char *fmt, ...) __attribute__((noinline));
