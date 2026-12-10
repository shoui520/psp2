/*
 * Placeholders for stream library functions the written code calls, until they are written.
 */
#include <skeleton.h>
#include "ls_globals.h"
#include "ls_m3u8.h"

STUB_FUNC(int, lsIoRegisterPlugin, (const char *scheme, const LsHttpPlugin *plugin))
STUB_FUNC(void, lsGlobalsTerm, (void))
STUB_FUNC(int, lsSessionInit, (void))
STUB_FUNC(void, lsSessionTerm, (void))
STUB_FUNC(int, lsSessionPoll, (void))
STUB_FUNC(int, lsSessionCloseAll, (void))
