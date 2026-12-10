/*
 * BECore's component kind names.
 */
#include "be_kind.h"
#include "be_os.h"

typedef struct BeKindName {
	uint32_t kind;
	char name[BE_KIND_NAME_MAX];
} BeKindName;

#define BE_KIND_NAME_COUNT 28

/* writable: the user-defined entry's name is printed for each lookup */
static BeKindName s_kindNames[BE_KIND_NAME_COUNT] = {
	{ BE_KIND_INVALID, "INVALID" },
	{ BE_KIND_FILESRC, "filesrc" },
	{ BE_KIND_HTTPSRC, "httpsrc" },
	{ BE_KIND_UDPSRC, "udpsrc" },
	{ BE_KIND_ISTREAMSRC, "istreamsrc" },
	{ BE_KIND_AVCDEC, "avcdec" },
	{ BE_KIND_M2VDEC, "m2vdec" },
	{ BE_KIND_AACDEC, "aacdec" },
	{ BE_KIND_MP3DEC, "mp3dec" },
	{ BE_KIND_AC3DEC, "ac3dec" },
	{ BE_KIND_DDPDEC, "ddpdec" },
	{ BE_KIND_M2BCDEC, "m2bcdec" },
	{ BE_KIND_RINGBUF, "ringbuf" },
	{ BE_KIND_TSDEC, "tsdec" },
	{ BE_KIND_MP4DEC, "mp4dec" },
	{ BE_KIND_ISOBMFDEC, "isobmfdec" },
	{ BE_KIND_AUMAN, "auman" },
	{ BE_KIND_AVIDEC, "avidec" },
	{ BE_KIND_MKVDEC, "mkvdec" },
	{ BE_KIND_AUBUF, "aubuf" },
	{ BE_KIND_VFRAMEBUF, "vframebuf" },
	{ BE_KIND_AFRAMEBUF, "aframebuf" },
	{ BE_KIND_CLOSED_CAPTION, "closed_caption" },
	{ BE_KIND_AVSYNC, "avsync" },
	{ BE_KIND_SYS_DEC, "sys_dec" },
	{ BE_KIND_SYS_ENC, "sys_enc" },
	{ BE_KIND_PROBE, "probe" },
	{ BE_KIND_USERDEF, "USERDEF_" }
};

const char *beGetKindName(uint32_t kind)
{
	uint32_t key = kind;
	uint32_t index;

	if (key >= BE_KIND_USERDEF)
		key = BE_KIND_USERDEF;
	for (index = 0; index < BE_KIND_NAME_COUNT; index++) {
		if (s_kindNames[index].kind == key) {
			char *name = s_kindNames[index].name;

			if (key == BE_KIND_USERDEF)
				g_beOsClib.snprintf(name, BE_KIND_NAME_MAX, "USERDEF_%u", kind);
			return name;
		}
	}
	return "Unknown";
}
