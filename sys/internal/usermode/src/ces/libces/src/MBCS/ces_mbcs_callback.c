/*
 * libSceCes's ces_mbcs_callback.c (Sony's internal/usermode/src/ces/libces/src/MBCS/ces_mbcs_callback.c,
 * the SDK's static library, built with SNC): the error callbacks of the conversions between a
 * multi-byte character set and the Unicode forms, and the sets a context's error operations
 * select. SNC's linker keeps only the routines a module calls; the tree has the ones libpaf
 * calls. Names of the routines and their parameters are Sony's (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "../UCS/ces_ucs.h"
#include "ces_mbcs_callback.h"

/* above the highest code point of UTF-16, and so of the Unicode forms a replacement goes into */
#define CES_UCS_CODE_LIMIT	0x110000

/* the most bytes of a replacement character in a multi-byte character set */
#define CES_MBC_REPLACE_MAX	4

static int cesErrorCallbackMbcsToUtf8(const uint8_t *mbcs, uint32_t mbcsMax, uint32_t *mbcsLen,
				      uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size,
				      SceCesState *cbState);
static int cesErrorCallbackMbcsToUtf16(const uint8_t *mbcs, uint32_t mbcsMax, uint32_t *mbcsLen,
				       uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
				       SceCesState *cbState);
static int cesErrorCallbackUtf16ToMbcs(const uint16_t *utf16buf, uint32_t utf16max,
				       uint32_t *utf16size, uint8_t *mbcsBuf, uint32_t mbcsMax,
				       uint32_t *mbcsLen, SceCesState *cbState);

int sceCesCallbackMbcsToUcsErrorReplace(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
					uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Size,
					SceCesState *cbState)
{
	uint32_t ucode;

	ucode = cbState->replaceCode;
	if (ucode != 0 && ucode < CES_UCS_CODE_LIMIT) {
		if (ucs4Size != NULL)
			*ucs4Size = 1;
		if (ucs4buf != NULL && ucs4max != 0)
			*ucs4buf = ucode;
		cbState->setCharCount = 1;
	} else {
		cbState->codeLen = 0;
	}
	return SCE_CES_OK;
}

int sceCesCallbackMbcsToUtf16ErrorSkip(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				       uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
				       SceCesState *cbState)
{
	cbState->codeLen = 0;
	return SCE_CES_OK;
}

int sceCesCallbackUcsToMbcsErrorReplace(const uint32_t ucs4, uint8_t *mbcsBuf, uint32_t mbcsMax,
					uint32_t *mbcsLen, SceCesState *cbState)
{
	uint32_t cn;
	uint32_t n;

	n = 0;
	if (cbState->replaceMbc[0] != 0) {
		do
			n++;
		while (n < CES_MBC_REPLACE_MAX && cbState->replaceMbc[n] != 0);
	}
	if (mbcsLen != NULL)
		*mbcsLen = n;
	if (mbcsBuf != NULL && n <= mbcsMax) {
		for (cn = 0; cn < n; cn++)
			mbcsBuf[cn] = cbState->replaceMbc[cn];
	}
	return SCE_CES_OK;
}

int sceCesCallbackUtf16ToMbcsErrorSkip(const uint16_t *utf16str, uint32_t utf16max,
				       uint32_t *utf16Size, uint8_t *mbcsBuf, uint32_t mbcsMax,
				       uint32_t *mbcsLen, SceCesState *cbState)
{
	cbState->codeLen = 0;
	return SCE_CES_OK;
}

/* the nibbles of a context's error operations, one per kind of error */
#define CES_ERR_INVALID_ENCODE(operation)	((operation) & 0xf)
#define CES_ERR_ILLEGAL_CODE(operation)		(((operation) >> 4) & 0xf)
#define CES_ERR_OUT_OF_CODE_RANGE(operation)	(((operation) >> 8) & 0xf)
#define CES_ERR_UNASSIGNED_CODE(operation)	(((operation) >> 12) & 0xf)

static inline SceCesMbcsToUtf16ErrorCallback *cesSetupMbcsToUtf16(uint32_t operation,
								 SceCesMbcsToUcsErrorCallback **sub)
{
	if (operation == SCE_CES_ERR_OPERATION_REPLACE) {
		*sub = sceCesCallbackMbcsToUcsErrorReplace;
		return cesErrorCallbackMbcsToUtf16;
	}
	*sub = NULL;
	if (operation == SCE_CES_ERR_OPERATION_SKIP)
		return sceCesCallbackMbcsToUtf16ErrorSkip;
	if (operation == SCE_CES_ERR_OPERATION_OK)
		return sceCesCallbackMbcsToUtf16ErrorSkip;
	return NULL;
}

static inline SceCesUtf16ToMbcsErrorCallback *cesSetupUtf16ToMbcs(uint32_t operation,
								 SceCesUcsToMbcsErrorCallback **sub)
{
	if (operation == SCE_CES_ERR_OPERATION_REPLACE) {
		*sub = sceCesCallbackUcsToMbcsErrorReplace;
		return cesErrorCallbackUtf16ToMbcs;
	}
	*sub = NULL;
	if (operation == SCE_CES_ERR_OPERATION_SKIP)
		return sceCesCallbackUtf16ToMbcsErrorSkip;
	if (operation == SCE_CES_ERR_OPERATION_OK)
		return sceCesCallbackUtf16ToMbcsErrorSkip;
	return NULL;
}

int sceCesCallbackMbcsToUtf8ErrorSkip(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				      uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size,
				      SceCesState *cbState)
{
	(void)mbcsBuf;
	(void)mbcsMax;
	(void)mbcsLen;
	(void)utf8buf;
	(void)utf8max;
	(void)utf8Size;
	cbState->codeLen = 0;
	return SCE_CES_OK;
}

static inline SceCesMbcsToUtf8ErrorCallback *cesSetupMbcsToUtf8(uint32_t operation,
								SceCesMbcsToUcsErrorCallback **sub)
{
	if (operation == SCE_CES_ERR_OPERATION_REPLACE) {
		*sub = sceCesCallbackMbcsToUcsErrorReplace;
		return cesErrorCallbackMbcsToUtf8;
	}
	*sub = NULL;
	if (operation == SCE_CES_ERR_OPERATION_SKIP)
		return sceCesCallbackMbcsToUtf8ErrorSkip;
	if (operation == SCE_CES_ERR_OPERATION_OK)
		return sceCesCallbackMbcsToUtf8ErrorSkip;
	return NULL;
}

void _sceCesSetupMbcsToUtf8ErrorCallbacks(uint32_t operation,
					  SceCesMbcsToUtf8ErrorCallbacks *callbacks,
					  SceCesMbcsToUcsErrorCallbacks *subCallbacks)
{
	callbacks->InvalidEncode = cesSetupMbcsToUtf8(CES_ERR_INVALID_ENCODE(operation),
						      &subCallbacks->InvalidEncode);
	callbacks->UnassignedCode = cesSetupMbcsToUtf8(CES_ERR_UNASSIGNED_CODE(operation),
						       &subCallbacks->UnassignedCode);
}

static int cesErrorCallbackMbcsToUtf8(const uint8_t *mbcs, uint32_t mbcsMax, uint32_t *mbcsLen,
				      uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size,
				      SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesMbcsToUcsErrorCallback *callback = cbState->callback;

	if (callback != NULL) {
		uint32_t ucs;
		uint32_t size = 0;

		ret = callback(mbcs, mbcsMax, mbcsLen, &ucs, 1, &size, cbState);
		if (ret == SCE_CES_OK && size != 0 && utf8buf != NULL) {
			ret = sceCesUcs4ToUtf8(ucs, utf8buf, utf8max, utf8Size);
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE)
				ret = SCE_CES_OK;
		}
	}
	return ret;
}

void _sceCesSetupMbcsToUtf16ErrorCallbacks(uint32_t operation,
					   SceCesMbcsToUtf16ErrorCallbacks *callbacks,
					   SceCesMbcsToUcsErrorCallbacks *subCallbacks)
{
	callbacks->InvalidEncode = cesSetupMbcsToUtf16(CES_ERR_INVALID_ENCODE(operation),
						       &subCallbacks->InvalidEncode);
	callbacks->UnassignedCode = cesSetupMbcsToUtf16(CES_ERR_UNASSIGNED_CODE(operation),
							&subCallbacks->UnassignedCode);
}

void _sceCesSetupUtf16ToMbcsErrorCallbacks(uint32_t operation,
					   SceCesUtf16ToMbcsErrorCallbacks *callbacks,
					   SceCesUcsToMbcsErrorCallbacks *subCallbacks)
{
	callbacks->InvalidEncode = cesSetupUtf16ToMbcs(CES_ERR_INVALID_ENCODE(operation),
						       &subCallbacks->InvalidEncode);
	callbacks->IllegalCode = cesSetupUtf16ToMbcs(CES_ERR_ILLEGAL_CODE(operation),
						     &subCallbacks->IllegalCode);
	callbacks->OutOfCodeRange = cesSetupUtf16ToMbcs(CES_ERR_OUT_OF_CODE_RANGE(operation),
							&subCallbacks->OutOfCodeRange);
	callbacks->UnassignedCode = cesSetupUtf16ToMbcs(CES_ERR_UNASSIGNED_CODE(operation),
							&subCallbacks->UnassignedCode);
}

static int cesErrorCallbackMbcsToUtf16(const uint8_t *mbcs, uint32_t mbcsMax, uint32_t *mbcsLen,
				       uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
				       SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesMbcsToUcsErrorCallback *callback = cbState->callback;

	if (callback != NULL) {
		uint32_t ucs;
		uint32_t size = 0;

		ret = callback(mbcs, mbcsMax, mbcsLen, &ucs, 1, &size, cbState);
		if (ret == SCE_CES_OK && size != 0 && utf16buf != NULL) {
			ret = sceCesUcs4ToUtf16(ucs, utf16buf, utf16max, utf16Size);
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE)
				ret = SCE_CES_OK;
		}
	}
	return ret;
}

static int cesErrorCallbackUtf16ToMbcs(const uint16_t *utf16buf, uint32_t utf16max,
				       uint32_t *utf16size, uint8_t *mbcsBuf, uint32_t mbcsMax,
				       uint32_t *mbcsLen, SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesUcsToMbcsErrorCallback *callback = cbState->callback;

	if (callback != NULL) {
		uint32_t ucs4 = 0;

		if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
			ucs4 = 0xffffffff;
		} else {
			if (utf16max == 0)
				utf16max = 2;
			if (cbState->ctx.src.endian == 0)
				sceCesUtf16beToUcs4(utf16buf, utf16max, utf16size, &ucs4);
			else
				sceCesUtf16leToUcs4(utf16buf, utf16max, utf16size, &ucs4);
		}
		ret = callback(ucs4, mbcsBuf, mbcsMax, mbcsLen, cbState);
	}
	return ret;
}

int sceCesCallbackMbcsToUcs4ErrorSkip(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				    uint32_t *buf, uint32_t bufMax, uint32_t *bufLen,
				    SceCesState *cbState)
{
	cbState->codeLen = 0;
	return SCE_CES_OK;
}

static int cesErrorCallbackMbcsToUcs4(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				     uint32_t *buf, uint32_t bufMax, uint32_t *bufLen,
				     SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesMbcsToUcsErrorCallback *callback = cbState->callback;

	if (callback != NULL) {
		uint32_t ucs;

		ret = callback(mbcsBuf, mbcsMax, mbcsLen, &ucs, 1, bufLen, cbState);
		if (ret == SCE_CES_OK && *bufLen != 0 && buf != NULL) {
			if (bufMax != 0)
				*buf = (uint32_t)ucs;
			else
				ret = SCE_CES_ERROR_DST_BUFFER_END;
		}
	}
	return ret;
}

void _sceCesSetupMbcsToUcs4ErrorCallbacks(uint32_t operation,
					 SceCesMbcsToUcs4ErrorCallbacks *callbacks,
					 SceCesMbcsToUcsErrorCallbacks *subCallbacks)
{
	uint32_t mode;
	SceCesMbcsToUcs4ErrorCallback *callback;

	mode = CES_ERR_INVALID_ENCODE(operation);
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) {
		subCallbacks->InvalidEncode = sceCesCallbackMbcsToUcsErrorReplace;
		callback = cesErrorCallbackMbcsToUcs4;
	} else {
		callback = NULL;
		subCallbacks->InvalidEncode = NULL;
		if (mode == SCE_CES_ERR_OPERATION_SKIP)
			callback = sceCesCallbackMbcsToUcs4ErrorSkip;
		else if (mode == SCE_CES_ERR_OPERATION_OK)
			callback = sceCesCallbackMbcsToUcs4ErrorSkip;
	}
	callbacks->InvalidEncode = callback;

	mode = CES_ERR_UNASSIGNED_CODE(operation);
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) {
		subCallbacks->UnassignedCode = sceCesCallbackMbcsToUcsErrorReplace;
		callback = cesErrorCallbackMbcsToUcs4;
	} else {
		callback = NULL;
		subCallbacks->UnassignedCode = NULL;
		if (mode == SCE_CES_ERR_OPERATION_SKIP)
			callback = sceCesCallbackMbcsToUcs4ErrorSkip;
		else if (mode == SCE_CES_ERR_OPERATION_OK)
			callback = sceCesCallbackMbcsToUcs4ErrorSkip;
	}
	callbacks->UnassignedCode = callback;
}

int sceCesCallbackMbcsToUcs2ErrorSkip(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				    uint16_t *buf, uint32_t bufMax, uint32_t *bufLen,
				    SceCesState *cbState)
{
	cbState->codeLen = 0;
	return SCE_CES_OK;
}

static int cesErrorCallbackMbcsToUcs2(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				     uint16_t *buf, uint32_t bufMax, uint32_t *bufLen,
				     SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesMbcsToUcsErrorCallback *callback = cbState->callback;

	if (callback != NULL) {
		uint32_t ucs;

		ret = callback(mbcsBuf, mbcsMax, mbcsLen, &ucs, 1, bufLen, cbState);
		if (ret == SCE_CES_OK && *bufLen != 0 && buf != NULL) {
			if (ucs > UINT16_MAX) {
				*bufLen = 0;
				return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
			}
			if (bufMax != 0)
				*buf = (uint16_t)ucs;
			else
				ret = SCE_CES_ERROR_DST_BUFFER_END;
		}
	}
	return ret;
}

void _sceCesSetupMbcsToUcs2ErrorCallbacks(uint32_t operation,
					 SceCesMbcsToUcs2ErrorCallbacks *callbacks,
					 SceCesMbcsToUcsErrorCallbacks *subCallbacks)
{
	uint32_t mode;
	SceCesMbcsToUcs2ErrorCallback *callback;

	mode = CES_ERR_INVALID_ENCODE(operation);
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) {
		subCallbacks->InvalidEncode = sceCesCallbackMbcsToUcsErrorReplace;
		callback = cesErrorCallbackMbcsToUcs2;
	} else {
		callback = NULL;
		subCallbacks->InvalidEncode = NULL;
		if (mode == SCE_CES_ERR_OPERATION_SKIP)
			callback = sceCesCallbackMbcsToUcs2ErrorSkip;
		else if (mode == SCE_CES_ERR_OPERATION_OK)
			callback = sceCesCallbackMbcsToUcs2ErrorSkip;
	}
	callbacks->InvalidEncode = callback;

	mode = CES_ERR_OUT_OF_CODE_RANGE(operation);
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) {
		subCallbacks->OutOfCodeRange = sceCesCallbackMbcsToUcsErrorReplace;
		callback = cesErrorCallbackMbcsToUcs2;
	} else {
		callback = NULL;
		subCallbacks->OutOfCodeRange = NULL;
		if (mode == SCE_CES_ERR_OPERATION_SKIP)
			callback = sceCesCallbackMbcsToUcs2ErrorSkip;
		else if (mode == SCE_CES_ERR_OPERATION_OK)
			callback = sceCesCallbackMbcsToUcs2ErrorSkip;
	}
	callbacks->OutOfCodeRange = callback;

	mode = CES_ERR_UNASSIGNED_CODE(operation);
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) {
		subCallbacks->UnassignedCode = sceCesCallbackMbcsToUcsErrorReplace;
		callback = cesErrorCallbackMbcsToUcs2;
	} else {
		callback = NULL;
		subCallbacks->UnassignedCode = NULL;
		if (mode == SCE_CES_ERR_OPERATION_SKIP)
			callback = sceCesCallbackMbcsToUcs2ErrorSkip;
		else if (mode == SCE_CES_ERR_OPERATION_OK)
			callback = sceCesCallbackMbcsToUcs2ErrorSkip;
	}
	callbacks->UnassignedCode = callback;
}

int sceCesCallbackMbcsToUtf32ErrorSkip(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				    uint32_t *buf, uint32_t bufMax, uint32_t *bufLen,
				    SceCesState *cbState)
{
	cbState->codeLen = 0;
	return SCE_CES_OK;
}

static int cesErrorCallbackMbcsToUtf32(const uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen,
				     uint32_t *buf, uint32_t bufMax, uint32_t *bufLen,
				     SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesMbcsToUcsErrorCallback *callback = cbState->callback;

	if (callback != NULL) {
		uint32_t ucs;

		ret = callback(mbcsBuf, mbcsMax, mbcsLen, &ucs, 1, bufLen, cbState);
		if (ret == SCE_CES_OK && *bufLen != 0 && buf != NULL) {
			if (ucs > CES_UCS_CODE_LIMIT - 1) {
				*bufLen = 0;
				return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
			}
			if (bufMax != 0)
				*buf = (uint32_t)ucs;
			else
				ret = SCE_CES_ERROR_DST_BUFFER_END;
		}
	}
	return ret;
}

void _sceCesSetupMbcsToUtf32ErrorCallbacks(uint32_t operation,
					 SceCesMbcsToUtf32ErrorCallbacks *callbacks,
					 SceCesMbcsToUcsErrorCallbacks *subCallbacks)
{
	uint32_t mode;
	SceCesMbcsToUtf32ErrorCallback *callback;

	mode = CES_ERR_INVALID_ENCODE(operation);
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) {
		subCallbacks->InvalidEncode = sceCesCallbackMbcsToUcsErrorReplace;
		callback = cesErrorCallbackMbcsToUtf32;
	} else {
		callback = NULL;
		subCallbacks->InvalidEncode = NULL;
		if (mode == SCE_CES_ERR_OPERATION_SKIP)
			callback = sceCesCallbackMbcsToUtf32ErrorSkip;
		else if (mode == SCE_CES_ERR_OPERATION_OK)
			callback = sceCesCallbackMbcsToUtf32ErrorSkip;
	}
	callbacks->InvalidEncode = callback;

	mode = CES_ERR_UNASSIGNED_CODE(operation);
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) {
		subCallbacks->UnassignedCode = sceCesCallbackMbcsToUcsErrorReplace;
		callback = cesErrorCallbackMbcsToUtf32;
	} else {
		callback = NULL;
		subCallbacks->UnassignedCode = NULL;
		if (mode == SCE_CES_ERR_OPERATION_SKIP)
			callback = sceCesCallbackMbcsToUtf32ErrorSkip;
		else if (mode == SCE_CES_ERR_OPERATION_OK)
			callback = sceCesCallbackMbcsToUtf32ErrorSkip;
	}
	callbacks->UnassignedCode = callback;
}

static int sceCesCallbackUcs4ToMbcsErrorSkip(const uint32_t *ucs4buf, uint32_t ucs4max,
					     uint32_t *ucs4size, uint8_t *mbcsBuf,
					     uint32_t mbcsMax, uint32_t *mbcsLen,
					     SceCesState *cbState)
{
	(void)ucs4buf;
	(void)ucs4max;
	(void)ucs4size;
	(void)mbcsBuf;
	(void)mbcsMax;
	(void)mbcsLen;
	cbState->setCharCount = 0;
	return SCE_CES_OK;
}

static int sceCesCallbackUcs2ToMbcsErrorSkip(const uint16_t *ucs2buf, uint32_t ucs2max,
					     uint32_t *ucs2size, uint8_t *mbcsBuf,
					     uint32_t mbcsMax, uint32_t *mbcsLen,
					     SceCesState *cbState)
{
	(void)ucs2buf;
	(void)ucs2max;
	(void)ucs2size;
	(void)mbcsBuf;
	(void)mbcsMax;
	(void)mbcsLen;
	cbState->setCharCount = 0;
	return SCE_CES_OK;
}

static int sceCesCallbackUtf8ToMbcsErrorSkip(const uint8_t *utf8buf, uint32_t utf8max,
					     uint32_t *utf8size, uint8_t *mbcsBuf,
					     uint32_t mbcsMax, uint32_t *mbcsLen,
					     SceCesState *cbState)
{
	(void)utf8buf;
	(void)utf8max;
	(void)utf8size;
	(void)mbcsBuf;
	(void)mbcsMax;
	(void)mbcsLen;
	cbState->setCharCount = 0;
	return SCE_CES_OK;
}

static int sceCesCallbackUtf32ToMbcsErrorSkip(const uint32_t *utf32buf, uint32_t utf32max,
					      uint32_t *utf32size, uint8_t *mbcsBuf,
					      uint32_t mbcsMax, uint32_t *mbcsLen,
					      SceCesState *cbState)
{
	(void)utf32buf;
	(void)utf32max;
	(void)utf32size;
	(void)mbcsBuf;
	(void)mbcsMax;
	(void)mbcsLen;
	cbState->setCharCount = 0;
	return SCE_CES_OK;
}

static int cesErrorCallbackUcs4ToMbcs(const uint32_t *ucs4buf, uint32_t ucs4max,
				      uint32_t *ucs4size, uint8_t *mbcsBuf, uint32_t mbcsMax,
				      uint32_t *mbcsLen, SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesUcsToMbcsErrorCallback *callback = cbState->callback;

	(void)ucs4max;
	(void)ucs4size;
	if (callback != NULL)
		ret = callback(*ucs4buf, mbcsBuf, mbcsMax, mbcsLen, cbState);
	return ret;
}

static int cesErrorCallbackUcs2ToMbcs(const uint16_t *ucs2buf, uint32_t ucs2max,
				      uint32_t *ucs2size, uint8_t *mbcsBuf, uint32_t mbcsMax,
				      uint32_t *mbcsLen, SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesUcsToMbcsErrorCallback *callback = cbState->callback;

	(void)ucs2max;
	(void)ucs2size;
	if (callback != NULL)
		ret = callback(*ucs2buf, mbcsBuf, mbcsMax, mbcsLen, cbState);
	return ret;
}

static int cesErrorCallbackUtf8ToMbcs(const uint8_t *utf8buf, uint32_t utf8max,
				      uint32_t *utf8size, uint8_t *mbcsBuf, uint32_t mbcsMax,
				      uint32_t *mbcsLen, SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesUcsToMbcsErrorCallback *callback = cbState->callback;

	if (callback != NULL) {
		uint32_t ucs4 = 0;

		if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
			ucs4 = 0xffffffff;
		} else {
			if (utf8max == 0)
				utf8max = 6;
			sceCesUtf8ToUcs4(utf8buf, utf8max, utf8size, &ucs4);
		}
		ret = callback(ucs4, mbcsBuf, mbcsMax, mbcsLen, cbState);
	}
	return ret;
}

static int cesErrorCallbackUtf32ToMbcs(const uint32_t *utf32buf, uint32_t utf32max,
				       uint32_t *utf32size, uint8_t *mbcsBuf, uint32_t mbcsMax,
				       uint32_t *mbcsLen, SceCesState *cbState)
{
	int ret = cbState->returnValue;
	SceCesUcsToMbcsErrorCallback *callback = cbState->callback;

	(void)utf32max;
	(void)utf32size;
	if (callback != NULL) {
		const uint8_t *p = (const uint8_t *)utf32buf;
		uint32_t ucs4;

		if (cbState->ctx.src.endian != 0)
			ucs4 = ((uint32_t)p[0]) | ((uint32_t)p[1] << 8) |
			       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
		else
			ucs4 = ((uint32_t)p[3]) | ((uint32_t)p[2] << 8) |
			       ((uint32_t)p[1] << 16) | ((uint32_t)p[0] << 24);
		ret = callback(ucs4, mbcsBuf, mbcsMax, mbcsLen, cbState);
	}
	return ret;
}

#define DEFINE_SETUP_UCS_TO_MBCS(NAME, CB_TYPE, CB_FN, SKIP_FN, WRAP_FN) \
void NAME(uint32_t operation, CB_TYPE *callbacks, SceCesUcsToMbcsErrorCallbacks *subCallbacks) \
{ \
	uint32_t mode; \
	CB_FN *callback; \
	mode = CES_ERR_INVALID_ENCODE(operation); \
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) { \
		subCallbacks->InvalidEncode = sceCesCallbackUcsToMbcsErrorReplace; \
		callback = WRAP_FN; \
	} else { \
		callback = NULL; \
		subCallbacks->InvalidEncode = NULL; \
		if (mode == SCE_CES_ERR_OPERATION_SKIP) \
			callback = SKIP_FN; \
		else if (mode == SCE_CES_ERR_OPERATION_OK) \
			callback = SKIP_FN; \
	} \
	callbacks->InvalidEncode = callback; \
	mode = CES_ERR_ILLEGAL_CODE(operation); \
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) { \
		subCallbacks->IllegalCode = sceCesCallbackUcsToMbcsErrorReplace; \
		callback = WRAP_FN; \
	} else { \
		callback = NULL; \
		subCallbacks->IllegalCode = NULL; \
		if (mode == SCE_CES_ERR_OPERATION_SKIP) \
			callback = SKIP_FN; \
		else if (mode == SCE_CES_ERR_OPERATION_OK) \
			callback = SKIP_FN; \
	} \
	callbacks->IllegalCode = callback; \
	mode = CES_ERR_OUT_OF_CODE_RANGE(operation); \
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) { \
		subCallbacks->OutOfCodeRange = sceCesCallbackUcsToMbcsErrorReplace; \
		callback = WRAP_FN; \
	} else { \
		callback = NULL; \
		subCallbacks->OutOfCodeRange = NULL; \
		if (mode == SCE_CES_ERR_OPERATION_SKIP) \
			callback = SKIP_FN; \
		else if (mode == SCE_CES_ERR_OPERATION_OK) \
			callback = SKIP_FN; \
	} \
	callbacks->OutOfCodeRange = callback; \
	mode = CES_ERR_UNASSIGNED_CODE(operation); \
	if (mode == SCE_CES_ERR_OPERATION_REPLACE) { \
		subCallbacks->UnassignedCode = sceCesCallbackUcsToMbcsErrorReplace; \
		callback = WRAP_FN; \
	} else { \
		callback = NULL; \
		subCallbacks->UnassignedCode = NULL; \
		if (mode == SCE_CES_ERR_OPERATION_SKIP) \
			callback = SKIP_FN; \
		else if (mode == SCE_CES_ERR_OPERATION_OK) \
			callback = SKIP_FN; \
	} \
	callbacks->UnassignedCode = callback; \
}

DEFINE_SETUP_UCS_TO_MBCS(_sceCesSetupUcs4ToMbcsErrorCallbacks, SceCesUcs4ToMbcsErrorCallbacks,
			 SceCesUcs4ToMbcsErrorCallback, sceCesCallbackUcs4ToMbcsErrorSkip,
			 cesErrorCallbackUcs4ToMbcs)
DEFINE_SETUP_UCS_TO_MBCS(_sceCesSetupUcs2ToMbcsErrorCallbacks, SceCesUcs2ToMbcsErrorCallbacks,
			 SceCesUcs2ToMbcsErrorCallback, sceCesCallbackUcs2ToMbcsErrorSkip,
			 cesErrorCallbackUcs2ToMbcs)
DEFINE_SETUP_UCS_TO_MBCS(_sceCesSetupUtf8ToMbcsErrorCallbacks, SceCesUtf8ToMbcsErrorCallbacks,
			 SceCesUtf8ToMbcsErrorCallback, sceCesCallbackUtf8ToMbcsErrorSkip,
			 cesErrorCallbackUtf8ToMbcs)
DEFINE_SETUP_UCS_TO_MBCS(_sceCesSetupUtf32ToMbcsErrorCallbacks, SceCesUtf32ToMbcsErrorCallbacks,
			 SceCesUtf32ToMbcsErrorCallback, sceCesCallbackUtf32ToMbcsErrorSkip,
			 cesErrorCallbackUtf32ToMbcs)
