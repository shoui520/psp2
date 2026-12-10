/*
 * BECore's component kinds: the identifiers the player's object graph uses for its sources,
 * demultiplexers, decoders and buffers, and their printable names.
 */
#ifndef BE_KIND_H
#define BE_KIND_H

#include <stdint.h>

enum BeKind {
	BE_KIND_INVALID = 0,
	BE_KIND_FILESRC = 1,
	BE_KIND_HTTPSRC = 2,
	BE_KIND_UDPSRC = 3,
	BE_KIND_ISTREAMSRC = 4,
	BE_KIND_AVCDEC = 1000,
	BE_KIND_M2VDEC = 1001,
	BE_KIND_AACDEC = 5000,
	BE_KIND_MP3DEC = 5001,
	BE_KIND_AC3DEC = 5002,
	BE_KIND_DDPDEC = 5003,
	BE_KIND_M2BCDEC = 5004,
	BE_KIND_RINGBUF = 9000,
	BE_KIND_TSDEC = 10000,
	BE_KIND_MP4DEC = 10001,
	BE_KIND_ISOBMFDEC = 10002,
	BE_KIND_AVIDEC = 10012,
	BE_KIND_MKVDEC = 10013,
	BE_KIND_AUMAN = 10100,
	BE_KIND_AUBUF = 15000,
	BE_KIND_VFRAMEBUF = 16000,
	BE_KIND_AFRAMEBUF = 17000,
	BE_KIND_AVSYNC = 20000,
	BE_KIND_SYS_DEC = 65536,
	BE_KIND_SYS_ENC = 65537,
	BE_KIND_CLOSED_CAPTION = 81000,
	BE_KIND_PROBE = 0x7fffffff,
	BE_KIND_USERDEF = 0x80000000
};

#define BE_KIND_NAME_MAX 20

/* Returns the kind's name; every user-defined kind prints as "USERDEF_<kind>". */
const char *beGetKindName(uint32_t kind);

#endif
