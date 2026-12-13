/*
 * Per-TU out-of-line copies of small inline helpers: byte-flag
 * setters, linked-list cursor operations, and small field updates.
 */

#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include "../ake/sw_ake_packet.h"
#include "../dep/sw_dep_internal.h"
#include "../engine/sw_engine.h"

extern "C" {




unsigned char g_swAkeStatusGateRelaxed;

extern int _ZNK11SwAkePacket18isVersionSupportedEv(void *self);

char *swStrStrCopy(const char *haystack, const char *needle)
{
	return strstr(haystack, needle);
}


/* session/thread state helpers used by the sink AKE thread's per-TU copies */
int swTrackerMaskPredCopy02(void *self);
int swTrackerMaskPredCopy03(void *self);
int swReturnLocalZeroCopy3(void *arg);



} /* extern "C" */
