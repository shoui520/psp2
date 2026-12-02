/* Descriptive names: the original contains no source-file debug records. */
#include "mgvideo_result.h"


int translateParserError(int result)
{
	switch (result) {
	case -2:
		result = SCE_MGVIDEO_ERROR_POLICY_DENIED;
		break;
	case -1:
		return SCE_MGVIDEO_ERROR_INVALID_DATA;
	case -15:
		return SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED;
	case -8:
		return SCE_MGVIDEO_ERROR_DEVICE_MISMATCH;
	case -7:
		return SCE_MGVIDEO_ERROR_PLAYBACK_RESTRICTED;
	case -6:
		return SCE_MGVIDEO_ERROR_COUNT_EXCEEDED;
	case -5:
		return SCE_MGVIDEO_ERROR_EXPIRED;
	case -4:
		return SCE_MGVIDEO_ERROR_BEFORE_PLAY_PERIOD;
	case -3:
		return SCE_MGVIDEO_ERROR_CLOCK_REQUIRED;
	default:
		break;
	}
	return result;
}
