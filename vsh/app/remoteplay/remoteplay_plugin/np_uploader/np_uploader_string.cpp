/* The NP uploader client's string concatenation. */
#include "np_uploader_internal.h"

SceSize npStrlcat(char *dst, const char *src, SceSize size)
{
	SceSize srcLen = NP_STRLEN(src);
	SceSize dstLen = NP_STRLEN(dst);

	if (size == 0)
		return 0;
	if (size > dstLen + 1) {
		SceSize copyLen = size - dstLen - 1;
		if (copyLen > srcLen)
			copyLen = srcLen;
		sceClibMemcpy_safe(dst + dstLen, src, copyLen);
		dst[dstLen + copyLen] = '\0';
		return dstLen + copyLen;
	}
	dst[size] = '\0';
	return size - 1;
}
