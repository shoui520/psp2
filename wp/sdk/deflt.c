#include <stddef.h>
#include <libdeflt.h>

static __attribute__((noinline)) unsigned readBigEndianWord(const unsigned char *bytes)
{
	unsigned value = bytes[0];
	value = (value << 8) + bytes[1];
	value = (value << 8) + bytes[2];
	value = (value << 8) + bytes[3];
	return value;
}

int sceZlibIsValid(const void *source)
{
	const unsigned char *bytes = source;
	return (bytes[1] + (bytes[0] << 8)) % 31u == 0;
}

__attribute__((noinline)) int sceZlibGetInfo(const void *source, unsigned char *cmf,
	unsigned char *flags, unsigned *dictionaryId, const void **data)
{
	const unsigned char *bytes = source;
	unsigned method = bytes[0], headerFlags = bytes[1];
	if ((headerFlags + (method << 8)) % 31u)
		return SCE_DEFLATE_ERROR_INVALID_FORMAT;
	if (cmf)
		*cmf = method;
	if (flags)
		*flags = headerFlags;
	const unsigned char *payload = &bytes[2];
	if (headerFlags & 0x20) {
		if (dictionaryId)
			*dictionaryId = readBigEndianWord(payload);
		payload += 4;
	}
	if (data)
		*data = payload;
	return 0;
}

int sceZlibDecompress(void *dest, unsigned size, const void *source, unsigned *adler32)
{
	unsigned char flags, cmf;
	const void *payload, *end;
	int result = sceZlibGetInfo(source, &cmf, &flags, NULL, &payload);
	if (result < 0)
		return result;
	if ((cmf & 15) != 8 || (flags & 0x20))
		return SCE_DEFLATE_ERROR_NOT_SUPPORTED;
	result = sceDeflateDecompress(dest, size, payload, &end);
	if (result >= 0 && adler32)
		*adler32 = readBigEndianWord(end);
	return result;
}

const void *sceZlibGetCompressedData(const void *source)
{
	const void *data;
	return sceZlibGetInfo(source, NULL, NULL, NULL, &data) < 0 ? NULL : data;
}
