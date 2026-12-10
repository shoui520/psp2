/* Common error codes and translation inlined into the original MagicGate video routines. */
#pragma once

#include <magicgate/magicgate.h>
#include <mgvideo/mgvideo.h>

#define TRANSLATE_MAGICGATE_RESULT(result) do { \
	if ((result) == SCE_MAGICGATE_ERROR_NO_MEDIA) { \
		(result) = SCE_MGVIDEO_ERROR_NO_MEDIA; \
	} else if ((result) <= SCE_MAGICGATE_ERROR_NO_MEDIA) { \
		if ((result) == SCE_MAGICGATE_ERROR_REVOKED) \
			(result) = SCE_MGVIDEO_ERROR_REVOKED; \
		else if ((result) > SCE_MAGICGATE_ERROR_REVOKED) { \
			if ((result) == SCE_MAGICGATE_ERROR_INVALID_RECORD) \
				(result) = SCE_MGVIDEO_ERROR_NOT_INITIALIZED; \
			else if ((unsigned int)(result) - (unsigned int)SCE_MAGICGATE_ERROR_STORAGE_BASE <= 2) \
				(result) = SCE_MGVIDEO_ERROR_INTERNAL; \
		} else if ((unsigned int)(result) - (unsigned int)SCE_MAGICGATE_ERROR_BUSY_BASE <= 2) { \
			(result) = SCE_MGVIDEO_ERROR_INTERNAL; \
		} \
	} else if ((result) == SCE_MAGICGATE_ERROR_NOT_INITIALIZED) { \
		(result) = SCE_MGVIDEO_ERROR_NOT_INITIALIZED; \
	} else if ((result) > SCE_MAGICGATE_ERROR_NOT_INITIALIZED) { \
		if ((result) == SCE_MAGICGATE_ERROR_MEDIA_FULL) \
			(result) = SCE_MGVIDEO_ERROR_MEDIA_FULL; \
		else if ((result) < SCE_MAGICGATE_ERROR_MEDIA_FULL) \
			(result) = SCE_MGVIDEO_ERROR_MEDIA_CORRUPT; \
		else if ((result) == SCE_MAGICGATE_ERROR_MEDIA_NOT_SUPPORTED) \
			(result) = SCE_MGVIDEO_ERROR_MEDIA_NOT_SUPPORTED; \
	} else if ((result) == SCE_MAGICGATE_ERROR_MEDIA_READ_ERROR) { \
		(result) = SCE_MGVIDEO_ERROR_MEDIA_READ_ERROR; \
	} else if ((result) <= SCE_MAGICGATE_ERROR_MEDIA_READ_ERROR) { \
		(result) = SCE_MGVIDEO_ERROR_MEDIA_CHANGED; \
	} else { \
		(result) = SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR; \
	} \
} while (0)
