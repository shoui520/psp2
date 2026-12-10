/*
 * Placeholders for stream library functions the written code calls, until they are written.
 */
#include <skeleton.h>
#include "ls_globals.h"
#include "ls_m3u8.h"

STUB_FUNC(void, lsGlobalsTerm, (void))
STUB_FUNC(int, lsSessionInit, (void))
STUB_FUNC(void, lsSessionTerm, (void))
STUB_FUNC(int, lsSessionPoll, (void))
STUB_FUNC(int, lsSessionCloseAll, (void))
STUB_FUNC(int, lsM3u8SegmentCreate, (LsPlaylist *playlist, const char *baseUrl, const char *uri, SceSize length,
	LsM3u8Segment **segment))
STUB_FUNC(int, lsPlaylistLoad, (const char *url, LsPlaylist *playlist, LsM3u8Variant *variant))
STUB_FUNC(void, lsM3u8VariantNotify, (LsM3u8Variant *variant, int index, char recording))
