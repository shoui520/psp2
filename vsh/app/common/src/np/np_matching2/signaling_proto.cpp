/*
 * SceNpMatching2: signaling's connection protocol (file name ours): what the main thread does
 * with the connection messages on the event queue.
 */

#include <skeleton.h>
#include "signaling.h"

STUB_FUNC(void, npMatching2SigHandleConnMsg, (struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg))
