/*
 * SceSensMe module entry points and media-reader C API.
 */
#include "sensme_internal.h"
#include <scetypes.h>

using namespace sensme;


struct SmfmfFindCtx {
	int32_t targetIndex;
	int32_t currentIndex;
	uint32_t offset;
	uint32_t size;
	uint8_t found;
};

struct PictureFindCtx {
	int32_t targetPicType;
	int32_t targetIndex;
	int32_t currentIndex;
	uint32_t offset;
	uint32_t size;
	int32_t picType;
	int32_t mime;
	uint8_t found;
};

struct TagFindCtx {
	int32_t targetTagId;
	void *outBuf;
	uint32_t *inOutSize;
	uint32_t *outEncoding;
	uint8_t found;
};

static int32_t OnSmfmfFound(void *ctx, uint32_t offset, uint32_t size)
{
	SmfmfFindCtx *c = (SmfmfFindCtx *)ctx;
	c->currentIndex++;
	if (c->currentIndex != c->targetIndex)
		return 0;
	c->offset = offset;
	c->size = size;
	c->found = 1;
	return 2;
}

static int32_t OnPictureFound(void *ctx, uint32_t offset, uint32_t size, int32_t picType, int32_t mime)
{
	PictureFindCtx *c = (PictureFindCtx *)ctx;
	if (c->targetPicType != 255 && c->targetPicType != picType)
		return 0;
	c->currentIndex++;
	if (c->currentIndex != c->targetIndex)
		return 0;
	c->offset = offset;
	c->size = size;
	c->picType = picType;
	c->mime = mime;
	c->found = 1;
	return 2;
}

static int32_t OnTagFound(void *ctx, const void *data, uint32_t size, int32_t tagId, int32_t encoding)
{
	TagFindCtx *c = (TagFindCtx *)ctx;
	if (c->targetTagId != tagId)
		return 0;
	if (c->outBuf != NULL) {
		uint32_t copySize = size;
		if (*c->inOutSize < copySize)
			copySize = *c->inOutSize;
		if (data != NULL && copySize <= *c->inOutSize)
			sce_paf_memcpy(c->outBuf, data, copySize);
		*c->inOutSize = size;
		*c->outEncoding = (uint32_t)encoding;
	} else {
		*c->inOutSize = size;
		*c->outEncoding = (uint32_t)encoding;
	}
	c->found = 1;
	return 2;
}

struct ReaderHandle {
	MediaFileReader *reader;
	uint8_t owned;
};


namespace sensme {

InputStream::~InputStream()
{
}

int32_t SensMeSnprintf(char *buf, uint32_t size, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int32_t ret;
	if (buf != NULL && fmt != NULL)
		ret = sce_paf_vsnprintf(buf, size, fmt, ap);
	else
		ret = -1;
	va_end(ap);
	return ret;
}

} /* namespace sensme */

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

void *SceSensMe_5746D1DB(void *mem, void *reader, uint8_t owned)
{
	ReaderHandle *h = (ReaderHandle *)mem;
	h->owned = owned;
	h->reader = (MediaFileReader *)reader;
	return mem;
}

void *SceSensMe_D35B015B(void *handle)
{
	ReaderHandle *h = (ReaderHandle *)handle;
	MediaFileReader *r = h->reader;
	h->reader = NULL;
	h->owned = 1;
	if (r != NULL) {
		r->Close();
		if (h->owned != 0)
			delete r;
	}
	return handle;
}

int32_t SceSensMe_CBC97D53(void *handle, int32_t index, uint32_t *outOffset, uint32_t *outSize)
{
	ReaderHandle *h = (ReaderHandle *)handle;
	if (index < 0 || outOffset == NULL || outSize == NULL)
		return -2;
	if (h->reader == NULL)
		return -1;

	SmfmfFindCtx ctx;
	ctx.targetIndex = index;
	ctx.currentIndex = -1;
	ctx.offset = 0;
	ctx.size = 0;
	ctx.found = 0;

	int32_t ret = h->reader->SetSmfmfCallback(OnSmfmfFound, &ctx);
	if (ret != 0)
		return ret;

	int32_t parseRet = h->reader->Parse();
	if (parseRet < 0) {
		h->reader->SetSmfmfCallback(NULL, NULL);
		return parseRet;
	}

	ret = h->reader->SetSmfmfCallback(NULL, NULL);
	if (ret != 0)
		return ret;

	if (!ctx.found)
		return -5;

	*outOffset = ctx.offset;
	*outSize = ctx.size;
	return 0;
}

int32_t SceSensMe_502FEAD2(void *handle, int32_t picType, int32_t index, uint32_t *outOffset,
			   uint32_t *outSize, int32_t *outPicType, int32_t *outMime)
{
	ReaderHandle *h = (ReaderHandle *)handle;
	if (index < 0 || outOffset == NULL || outSize == NULL || outPicType == NULL || outMime == NULL)
		return -2;
	if (h->reader == NULL)
		return -1;

	PictureFindCtx ctx;
	ctx.targetPicType = picType;
	ctx.targetIndex = index;
	ctx.currentIndex = -1;
	ctx.offset = 0;
	ctx.size = 0;
	ctx.picType = 0;
	ctx.mime = 255;
	ctx.found = 0;

	int32_t ret = h->reader->SetPictureCallback(OnPictureFound, &ctx);
	if (ret != 0)
		return ret;

	int32_t parseRet = h->reader->Parse();
	if (parseRet < 0) {
		h->reader->SetPictureCallback(NULL, NULL);
		return parseRet;
	}

	ret = h->reader->SetPictureCallback(NULL, NULL);
	if (ret != 0)
		return ret;

	if (!ctx.found)
		return -5;

	*outSize = ctx.size;
	*outOffset = ctx.offset;
	*outPicType = ctx.picType;
	*outMime = ctx.mime;
	return 0;
}

int32_t SceSensMe_C00E142D(void *handle, int32_t tagId, void *outBuf, uint32_t *inOutSize,
			   uint32_t *outEncoding)
{
	ReaderHandle *h = (ReaderHandle *)handle;
	if (inOutSize == NULL || outEncoding == NULL)
		return -2;
	if (h->reader == NULL)
		return -1;

	TagFindCtx ctx;
	ctx.targetTagId = tagId;
	ctx.outBuf = outBuf;
	ctx.inOutSize = inOutSize;
	ctx.outEncoding = outEncoding;
	ctx.found = 0;

	int32_t ret = h->reader->SetTagCallback(OnTagFound, &ctx);
	if (ret != 0)
		return ret;

	int32_t parseRet = h->reader->Parse();
	if (parseRet < 0) {
		h->reader->SetTagCallback(NULL, NULL);
		return parseRet;
	}

	ret = h->reader->SetTagCallback(NULL, NULL);
	if (ret != 0)
		return ret;

	return ctx.found ? 0 : -5;
}

int32_t SceSensMe_919228D4(void *handle, uint32_t baseOffset, uint32_t totalSize, uint32_t relOffset,
			   void *outBuf, uint32_t readSize)
{
	ReaderHandle *h = (ReaderHandle *)handle;
	if (outBuf == NULL)
		return -2;
	if (h->reader == NULL)
		return -1;
	if (baseOffset + totalSize < baseOffset + relOffset + readSize)
		return -2;

	int32_t ret = h->reader->ReadBytes(baseOffset + relOffset, outBuf, readSize);
	return (ret == 0) ? 0 : ret;
}

void *SceSensMe_10D0C2A7(const char *path)
{
	if (sce_paf_strlen(path) < 4)
		return NULL;

	size_t len = sce_paf_strlen(path);
	char ext[8];
	sce_paf_memcpy(ext, &path[len - 4], 4);
	ext[4] = '\0';

	FileInputStream *fs = new FileInputStream();
	if (fs == NULL) {
		sce_paf_printf_dummy();
		return NULL;
	}

	int32_t ret = fs->Open(path);
	if (ret != 0) {
		sce_paf_printf_dummy();
		delete fs;
		return NULL;
	}

	MediaFileReader *reader = NULL;
	if (sce_paf_strncasecmp(ext, ".mp3", 4) == 0 ||
	    sce_paf_strncasecmp(ext, ".oma", 4) == 0 ||
	    sce_paf_strncasecmp(ext, ".aa3", 4) == 0) {
		if (ID3MediaFileReader::Create(fs, &reader, true) != 0)
			sce_paf_printf_dummy();
		return reader;
	}
	if (sce_paf_strncasecmp(ext, ".wma", 4) == 0) {
		if (WMAMediaFileReader::Create(fs, &reader, true) != 0)
			sce_paf_printf_dummy();
		return reader;
	}
	if (sce_paf_strncasecmp(ext, ".mp4", 4) == 0) {
		if (MP4MediaFileReader::Create(fs, &reader, 0, true) != 0)
			sce_paf_printf_dummy();
		return reader;
	}
	if (sce_paf_strncasecmp(ext, ".m4a", 4) == 0 ||
	    sce_paf_strncasecmp(ext, ".ma4", 4) == 0 ||
	    sce_paf_strncasecmp(ext, ".m4b", 4) == 0) {
		if (MP4MediaFileReader::Create(fs, &reader, 1, true) != 0)
			sce_paf_printf_dummy();
		return reader;
	}
	if (sce_paf_strncasecmp(ext, ".3gp", 4) == 0 ||
	    sce_paf_strncasecmp(ext, ".3g2", 4) == 0 ||
	    sce_paf_strncasecmp(ext, ".3gp2", 5) == 0) {
		if (MP4MediaFileReader::Create(fs, &reader, 2, true) != 0)
			sce_paf_printf_dummy();
		return reader;
	}

	delete fs;
	sce_paf_printf_dummy();
	return NULL;
}

} /* extern "C" */
