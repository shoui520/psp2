/*
 * Lines for the log ring: each starts with a code, the number of the source file that
 * writes it and the line there (Sony's numbers, for the lines to read as Sony's).
 */

#ifndef LOG_H
#define LOG_H

#include <stdio.h>
#include <stdlib.h>

#include "logbuf.h"

#define LOG_LINE_SIZE		128

#define LOG_FILE_PROTOCOL	0x0406
#define LOG_FILE_ROUTE		0x041f
#define LOG_FILE_HW_INFO	0x1004
#define LOG_FILE_SENSOR		0x1006

#define LOG_CODE(file, line)	(((file) << 16) | (line))

#define log_line(file, line, format, ...)					\
	do {									\
		char *log_text = (char *)malloc(LOG_LINE_SIZE + 1);		\
										\
		snprintf(log_text, LOG_LINE_SIZE, format, LOG_CODE(file, line),	\
		    ##__VA_ARGS__);						\
		logbuf_put_string(0, log_text);					\
		free(log_text);							\
	} while (0)

/* a line that is its code alone, made in the caller's own room */
#define log_code(text, file, line)						\
	do {									\
		snprintf(text, LOG_LINE_SIZE, "%08x", LOG_CODE(file, line));	\
		logbuf_put_string(0, text);					\
	} while (0)

#endif /* LOG_H */
