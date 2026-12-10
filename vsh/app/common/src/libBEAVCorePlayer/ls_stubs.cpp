/*
 * Placeholders for the stream library's plugin tables, until the library core is written.
 */
#include <skeleton.h>
#include "ls_plugin.h"

STUB_FUNC(int, lsCryptoRegisterPlugin, (const char *method, const LsCryptoPlugin *plugin))
STUB_FUNC(int, lsIoRegisterPlugin, (const char *scheme, const LsHttpPlugin *plugin))
