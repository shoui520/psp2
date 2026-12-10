/*
 * SceNpMatching2: the callbacks signaling hooks into the library (file name ours). Signaling
 * sets them when it starts and clears them when it stops; the library calls them for the
 * requests signaling makes and the room events and messages it sees.
 */

#include <libkernel/libkernel.h>
#include "signaling.h"

static struct NpMatching2SignalingHandlers s_signalingHandlers;

int npMatching2SetSignalingHandlers(const struct NpMatching2SignalingHandlers *handlers)
{
	sceClibMemcpy_safe(&s_signalingHandlers, handlers, sizeof(s_signalingHandlers));
	return 0;
}

int npMatching2ClearSignalingHandlers(void)
{
	sceClibMemset(&s_signalingHandlers, 0, sizeof(s_signalingHandlers));
	return 0;
}
