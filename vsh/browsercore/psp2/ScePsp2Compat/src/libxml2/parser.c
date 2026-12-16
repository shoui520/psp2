/* Sony PSP2 libxml2 parser wrapper: omit 2.8.0 hash-seed xmlInitializeDict call */
#define IN_LIBXML
#include "libxml.h"
#include <libxml/parser.h>
#include <libxml/dict.h>
#define xmlInitializeDict() ((void)0)
#include "../../../../../contrib/libxml2-2.8.0/parser.c"
