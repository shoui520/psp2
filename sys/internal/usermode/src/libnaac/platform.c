/* the work memory's header states and the core's error hooks */
#include "naac_front.h"

/* hands out one of the two header states in the work memory, cleared */
NaacHeaderState *naacGetHeaderState(NaacWork *work, SceInt32 index)
{
	NaacHeaderState *state;
	SceUInt8 *bytes;
	int i;

	if (index == 0)
		state = &work->headerState[0];
	else if (index == 1)
		state = &work->headerState[1];
	else
		return NULL;
	if (state != NULL) {
		bytes = (SceUInt8 *)state;
		for (i = 0; i < (int)sizeof(*state); i++)
			bytes[i] = 0;
	}
	return state;
}

void naacClearHeaderState(NaacHeaderState *state)
{
	state->lowpassDisabled = 0;
	state->flags = 0;
}

/* the core reports its errors through here; the release library drops the message and fails */
int __f98ReportError(const char *file, int line, const char *function, ...)
{
	return 1;
}

void __f98ReportMessage(const char *message, const char *file, int line, const char *function)
{
}
