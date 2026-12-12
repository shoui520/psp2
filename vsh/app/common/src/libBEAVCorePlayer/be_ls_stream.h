/*
 * BECore's bridge to the stream library: its initialisation with the player's system plugins,
 * HTTP transport and AES decrypter, the input timeouts the host sets, and the stream over a
 * library session ("examLsStream://<playlist URL>"). The names are ours: Sony's binary carries
 * only the scheme and the log messages.
 */
#ifndef BE_LS_STREAM_H
#define BE_LS_STREAM_H

#include <scetypes.h>

#define BE_LS_STREAM_SCHEME		"examLsStream://"
#define BE_LS_STREAM_SCHEME_LENGTH	15

/* The library's open and read timeouts, set by the host before the library starts. */
void beLsSetInputTimeout(SceUInt32 openTimeoutMs, SceUInt32 readTimeoutMs);

/* Starts the stream library with the player's plugins; false when it does not start. */
bool beLsInitialize(void);
int beLsTerminate(void);

class BeStream;
BeStream *beLsStreamCreate(const char *url);

#endif
