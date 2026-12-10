/*
 * BECore's log: messages go to the C library's vprintf when their level bits are within the
 * mask the host sets through the library.
 */
#ifndef BE_LOG_H
#define BE_LOG_H

extern int g_beLogMask;

/* BECore's log: printed when level is within the host's log level. */
void beLog(int level, const char *format, ...);

#endif
