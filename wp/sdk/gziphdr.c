#include <stddef.h>
#include <stdint.h>
#include <libdeflt.h>

extern int sceDeflateDecompress(void *dst, unsigned int dstSize,
				const void *src, const void **next);

#define GZIP_FLG_FHCRC		0x02
#define GZIP_FLG_FEXTRA		0x04
#define GZIP_FLG_FNAME		0x08
#define GZIP_FLG_FCOMMENT	0x10
#define GZIP_CM_DEFLATE		8

__attribute__((noinline)) unsigned int read32LE(const unsigned char *p)
{
	unsigned int v = p[3];
	v = (v << 8) + p[2];
	v = (v << 8) + p[1];
	return (v << 8) + p[0];
}

int sceGzipIsValid(const void *pSrc)
{
	const unsigned char *p = pSrc;
	return p[0] == 0x1f && p[1] == 0x8b;
}

int sceGzipGetInfo(const void *pSrcGzip, const void **ppvExtra,
		   const char **ppszName, const char **ppszComment,
		   unsigned short *pusCrc, const void **ppvData)
{
	const unsigned char *data = pSrcGzip;
	unsigned char *outA = (unsigned char *)ppvExtra;
	unsigned char *outB = (unsigned char *)ppszName;
	unsigned char *outC = (unsigned char *)ppszComment;
	unsigned short *outD = pusCrc;
	unsigned char *outE = (unsigned char *)ppvData;
	unsigned char *cursor;
	unsigned char flags;

	if ((void **)outA != NULL)
		*(void **)outA = NULL;
	if ((void **)outB != NULL)
		*(void **)outB = NULL;
	if ((void **)outC != NULL)
		*(void **)outC = NULL;
	if (outD != NULL)
		*outD = 0;
	if ((void **)outE != NULL)
		*(void **)outE = NULL;
	if (data == NULL)
		return SCE_DEFLATE_ERROR_INVALID_POINTER;
	if (data[0] != 0x1f || data[1] != 0x8b)
		return SCE_DEFLATE_ERROR_INVALID_FORMAT;
	flags = data[3];
	cursor = (unsigned char *)&data[10];
	if ((flags & GZIP_FLG_FEXTRA) != 0) {
		unsigned int length = data[10] | (data[11] << 8);
		if ((void **)outA != NULL)
			*(void **)outA = cursor;
		cursor += length;
	}
	if ((flags & GZIP_FLG_FNAME) != 0) {
		if ((void **)outB != NULL)
			*(void **)outB = cursor;
		unsigned char *start = cursor;
		unsigned char ch;
		do {
			start = cursor;
			ch = *cursor++;
		} while (ch != 0);
		cursor = start + 1;
	}
	if ((flags & GZIP_FLG_FCOMMENT) != 0) {
		if ((void **)outC != NULL)
			*(void **)outC = cursor;
		unsigned char *start = cursor;
		unsigned char ch;
		do {
			start = cursor;
			ch = *cursor++;
		} while (ch != 0);
		cursor = start + 1;
	}
	if ((flags & GZIP_FLG_FHCRC) != 0) {
		if (outD != NULL)
			*outD = (unsigned short)(cursor[0] | (cursor[1] << 8));
		cursor += 2;
	}
	if ((void **)outE != NULL)
		*(void **)outE = cursor;
	return 0;
}

int sceGzipDecompress(void *pDst, unsigned int uiBufSize,
		      const void *pSrcGzip, unsigned int *puiCrc32)
{
	const unsigned char *pNext;
	const void *pDeflate;
	const unsigned char *pHeader = pSrcGzip;
	int res;

	res = sceGzipGetInfo(pSrcGzip, NULL, NULL, NULL, NULL, &pDeflate);
	if (res >= 0) {
		if (pHeader[2] != GZIP_CM_DEFLATE) {
			res = SCE_DEFLATE_ERROR_NOT_SUPPORTED;
		} else {
			res = sceDeflateDecompress(pDst, uiBufSize, pDeflate,
						   (const void **)&pNext);
			if (res >= 0) {
				if ((unsigned int)res != read32LE(pNext + 4)) {
					res = SCE_DEFLATE_ERROR_INVALID_FORMAT;
				} else if (puiCrc32 != NULL) {
					*puiCrc32 = read32LE(pNext);
				}
			}
		}
	}
	return res;
}

const char *sceGzipGetName(const void *pSrcGzip)
{
	const char *pszName;
	if (sceGzipGetInfo(pSrcGzip, NULL, &pszName, NULL, NULL, NULL) < 0)
		return NULL;
	return pszName;
}

const char *sceGzipGetComment(const void *pSrcGzip)
{
	const char *pszComment;
	if (sceGzipGetInfo(pSrcGzip, NULL, NULL, &pszComment, NULL, NULL) < 0)
		return NULL;
	return pszComment;
}

const void *sceGzipGetCompressedData(const void *pSrcGzip)
{
	const void *pvCompData;
	if (sceGzipGetInfo(pSrcGzip, NULL, NULL, NULL, NULL, &pvCompData) < 0)
		return NULL;
	return pvCompData;
}
