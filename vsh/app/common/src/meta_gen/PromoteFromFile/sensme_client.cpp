/*
 * SensMeClient: reads embedded SensMe tags and analysis vectors via SceSensMe.
 */
#include "music_promoter_common.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/ctype.h>
#include <common/encoded_string.h>

extern "C" {
void *SceSensMe_10D0C2A7(const char *path);
int32_t SceSensMe_16E0EFB7(const void *buf, uint32_t size);
int32_t SceSensMe_25873B66(const void *buf, uint32_t size, uint32_t groupIdx, uint32_t itemIdx,
			   void *outBuf);
int32_t SceSensMe_370D4089(const void *buf, uint32_t size, uint32_t chunkIdx, int32_t *outType);
int32_t SceSensMe_445BDF6F(const void *buf, uint32_t size, uint32_t *outCount);
int32_t SceSensMe_502FEAD2(void *handle, int32_t picType, uint32_t index, uint32_t *outOffset,
			   uint32_t *outSize, int32_t *outMime, int32_t *outFormat);
void *SceSensMe_5746D1DB(void *mem, void *reader, int32_t mode);
int32_t SceSensMe_919228D4(void *handle, uint32_t offset, uint32_t size, int32_t flags,
			   void *outBuf, uint32_t bufSize);
int32_t SceSensMe_9362AB22(const void *buf, uint32_t size);
int32_t SceSensMe_936ECE67(const void *buf, uint32_t size, double *outKeys, int32_t count);
int32_t SceSensMe_95CCEDA0(const void *buf, uint32_t size, uint32_t chunkIdx, void *outBuf);
int32_t SceSensMe_9A5DFC17(const void *buf, uint32_t size, void *outItems, int32_t maxItems,
			   int32_t *outCount, int32_t mode);
int32_t SceSensMe_A08C3E30(const void *buf, uint32_t size, int32_t mode, int32_t *outChannels,
			   int32_t maxChannels, int32_t *outExtra);
int32_t SceSensMe_AFE9C3E8(const void *buf, uint32_t size, uint32_t groupIdx, uint32_t *outCount);
int32_t SceSensMe_C00E142D(void *handle, int32_t tagId, void *outBuf, uint32_t *inOutSize,
			   uint32_t *outEncoding);
int32_t SceSensMe_CBC97D53(void *handle, uint32_t index, uint32_t *outOffset, uint32_t *outSize);
int32_t SceSensMe_CE5504BE(const void *buf, uint32_t size, int32_t *outBestSabi);
void *SceSensMe_D35B015B(void *handle);
}

namespace metagen {

SensMeClient::SensMeClient()
{
}

SensMeClient::~SensMeClient()
{
}

int SensMeClient::ApplyChunkData(int32_t chunkType, const float *data, SensMeInfo *outInfo)
{
	char tag[8];
	sce_paf_memset(tag, 0, 5);
	if (data == NULL)
		return -1;

	sce_paf_memcpy(tag, data + 2, 4);
	sce_paf_memcpy(tag, data + 3, 4);
	sce_paf_memcpy(tag, data + 4, 4);

	switch (chunkType) {
	case 0:
		outInfo->bpm = (int32_t)data[7];
		break;
	case 1: {
		int32_t peak = (int32_t)data[7];
		int32_t rms = (int32_t)data[8];
		outInfo->peak = peak;
		outInfo->rms = rms;
		break;
	}
	case 2:
		for (uint32_t i = 0; i < 36; i++)
			;
		break;
	case 3:
		break;
	case 4: {
		union {
			float f;
			int32_t i;
		} raw;
		raw.f = data[7];
		outInfo->bestSabi = raw.i;
		break;
	}
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
		break;
	default:
		break;
	}
	return 0;
}

int SensMeClient::ReadChannels(const void *buf, uint32_t size, SensMeInfo *outInfo)
{
	int32_t extra;
	int32_t channels[13];

	outInfo->bpm = SceSensMe_16E0EFB7(buf, size);
	outInfo->bestSabi = SceSensMe_9362AB22(buf, size);

	int32_t count = SceSensMe_A08C3E30(buf, size, 0, channels, 13, &extra);
	if (count >= 0) {
		for (int32_t i = 0; i < count; i++) {
			int32_t ch = channels[i];
			if (ch == 0)
				outInfo->channels[0] = 1;
			else if (ch == 1)
				outInfo->channels[3] = 1;
			else if (ch == 2)
				outInfo->channels[2] = 1;
			else if (ch == 3)
				outInfo->channels[3] = 1;
			else if (ch == 4)
				outInfo->channels[4] = 1;
			else if (ch == 5)
				outInfo->channels[5] = 1;
			else if (ch == 6)
				outInfo->channels[6] = 1;
			else if (ch == 7)
				outInfo->channels[6] = 1;
			else if (ch == 8)
				outInfo->channels[8] = 1;
			else if (ch == 9)
				outInfo->channels[9] = 1;
			else if (ch == 10)
				outInfo->channels[10] = 1;
			else if (ch == 11)
				outInfo->channels[11] = 1;
			else if (ch == 12)
				outInfo->channels[12] = 1;
		}
	}
	return 0;
}

int __attribute__((noinline)) SensMeClient::ReadAnalysis(const void *buf, uint32_t size,
							 SensMeInfo *outInfo)
{
	int ret = ReadChannels(buf, size, outInfo);
	if (ret == 0) {
		int32_t bestSabi = 0;
		SceSensMe_CE5504BE(buf, size, &bestSabi);
		outInfo->bestSabi = bestSabi;

		struct SensMeKeys {
			double v[5];
		};
		SensMeKeys keys;
		ret = SceSensMe_936ECE67(buf, size, keys.v, 5);
		if (ret == 0)
			*(SensMeKeys *)outInfo->keys = keys;
	}
	return ret;
}

int SensMeClient::ReadChunks(const void *buf, uint32_t size, SensMeInfo *outInfo)
{
	int32_t ret = 0;
	if (buf == NULL || size == 0)
		return 0;

	uint32_t chunkCount = 0;
	int32_t itemCount;
	int32_t extraCount;
	ret = SceSensMe_9A5DFC17(buf, size, NULL, 0, &itemCount, 1);
	if (ret == 0 && itemCount != 0) {
		void *items = sce_paf_malloc((size_t)(16 * itemCount));
		if (items != NULL) {
			ret = SceSensMe_9A5DFC17(buf, size, items, itemCount, &itemCount, 1);
			if (ret == 0)
				ret = SceSensMe_9A5DFC17(buf, size, NULL, 0, &extraCount, 0);
		}
		sce_paf_free(items);
	}

	if (ret == 0) {
		ret = SceSensMe_445BDF6F(buf, size, &chunkCount);
		if (ret == 0) {
			float chunkBuf[264];
			for (uint32_t i = 0; i < chunkCount; i++) {
				int32_t chunkType;
				ret = SceSensMe_370D4089(buf, size, i, &chunkType);
				if (ret != 0)
					break;
				ret = SceSensMe_95CCEDA0(buf, size, i, chunkBuf);
				if (ret != 0)
					break;
			}
			if (ret == 0) {
				float groupBuf[264];
				for (uint32_t g = 0; g < 10 && ret == 0; g++) {
					uint32_t groupCount;
					ret = SceSensMe_AFE9C3E8(buf, size, g, &groupCount);
					if (ret != 0)
						break;
					for (uint32_t i = 0; i < groupCount; i++) {
						ret = SceSensMe_25873B66(buf, size, g, i, groupBuf);
						if (ret != 0)
							break;
					}
				}
				if (ret == 0) {
					float dataBuf[264];
					for (uint32_t i = 0; i < chunkCount; i++) {
						int32_t chunkType;
						ret = SceSensMe_370D4089(buf, size, i, &chunkType);
						if (ret != 0)
							break;
						ret = SceSensMe_95CCEDA0(buf, size, i, dataBuf);
						if (ret != 0)
							break;
						ApplyChunkData(chunkType, dataBuf, outInfo);
					}
				}
			}
		}
	}

	return ret;
}

int SensMeClient::DecodeUtf16ToUtf8(uint8_t *buf, uint32_t byteLen, uint32_t encoding,
				    paf::string *outStr)
{
	if (buf == NULL || byteLen == 0)
		return 0;

	uint32_t offset = 0;
	if (encoding == 5 || encoding == 3) {
		if (byteLen == 1)
			return 1;
		offset = 2;
	}

	if (encoding == 3 || encoding == 2) {
		for (uint32_t i = 0; i < byteLen; i++) {
			if ((i & 1) == 0) {
				uint8_t tmp = buf[i];
				buf[i] = buf[i + 1];
				buf[i + 1] = tmp;
			}
		}
	}

	paf::common::EncodedString enc;
	ScePafMisc_DCBA2BD4(&enc, (const wchar_t *)(buf + offset),
			    paf::common::EncodedString::Encoding_Utf16);
	const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
	*outStr = utf8;
	ScePafMisc_B45A7521(&enc);
	return 0;
}

int SensMeClient::ReadTagString(void *handle, int32_t tagId, paf::string *outStr)
{
	int ret = 0;
	if (handle == NULL) {
		ret = 1;
	} else {
		uint32_t size = 0;
		uint32_t encoding;
		if (SceSensMe_C00E142D(handle, tagId, NULL, &size, &encoding) == 0 && size != 0) {
			char *buf = new char[size + 2];
			if (buf != NULL) {
				sce_paf_memset(buf, 0, size + 2);
				if (SceSensMe_C00E142D(handle, tagId, buf, &size, &encoding) == 0) {
					uint32_t len = size;
					uint32_t enc = encoding;
					if (len != 0) {
						if (enc == 1) {
							*outStr = buf;
						} else if (enc == 2 || enc == 3 || enc == 4 ||
							   enc == 5) {
							ret = DecodeUtf16ToUtf8((uint8_t *)buf, len,
										enc, outStr);
						}
					}
				}
				delete[] buf;
			}
		}
	}
	return ret;
}

int SensMeClient::ReadTagMetadata(void *handle, SensMeInfo *outInfo)
{
	if (handle == NULL)
		return 1;

	ReadTagString(handle, 1, &outInfo->title);
	ReadTagString(handle, 0, &outInfo->artist);
	ReadTagString(handle, 3, &outInfo->albumName);
	ReadTagString(handle, 4, &outInfo->comment);
	if (ReadTagString(handle, 2, &outInfo->genre) == 0 && !outInfo->genre.empty() &&
	    (sce_paf_look_ctype_table((int)(signed char)outInfo->genre.c_str()[0]) & 4) != 0) {
		int32_t id = sce_paf_atoi(outInfo->genre.c_str());
		outInfo->genre = GetId3GenreName(id);
	}
	ReadTagString(handle, 6, &outInfo->releasedDate);

	paf::string trackStr;
	if (ReadTagString(handle, 7, &trackStr) == 0)
		outInfo->trackNum = sce_paf_atoi(trackStr.c_str());

	paf::string totalStr;
	int ret = ReadTagString(handle, 5, &totalStr);
	if (ret != 0) {
		outInfo->totalTracks = sce_paf_atoi(totalStr.c_str());
		ret = 0;
	}
	return ret;
}

int SensMeClient::LoadPayload(const char *path, void **outBuf, uint32_t *outSize,
			      SensMeInfo *outInfo)
{
	*outBuf = NULL;
	*outSize = 0;
	if (path == NULL)
		return 1;

	uint32_t payloadOffset = 0;
	uint32_t payloadSize = 0;
	void *reader = SceSensMe_10D0C2A7(path);
	if (reader == NULL)
		return 1;

	void *mem = ::operator new(8);
	void *handle = NULL;
	if (mem != NULL)
		handle = SceSensMe_5746D1DB(mem, reader, 1);

	int ret = 0;
	uint8_t *buf = NULL;
	if (handle == NULL) {
		ret = 1;
	} else {
		ReadTagMetadata(handle, outInfo);

		int32_t mime = 0;
		int32_t fmt = 255;
		int32_t picOffset = 0;
		uint32_t picSize = 0;
		if (SceSensMe_502FEAD2(handle, 255, 0, (uint32_t *)&picOffset, &picSize, &mime,
				       &fmt) == 0) {
			outInfo->iconOffset = (int64_t)picOffset;
			outInfo->iconSize = (int64_t)picSize;
			if (outInfo->iconSize > 0) {
				if (fmt == 0)
					outInfo->iconCodecType = 17;
				else if (fmt == 1)
					outInfo->iconCodecType = 18;
			}
		}

		if (SceSensMe_CBC97D53(handle, 0, &payloadOffset, &payloadSize) != 0) {
			ret = 1;
		} else if (payloadSize != 0) {
			buf = new uint8_t[payloadSize];
			if (buf == NULL) {
				ret = 1;
			} else if (SceSensMe_919228D4(handle, payloadOffset, payloadSize, 0, buf,
						      payloadSize) != 0) {
				ret = 1;
			} else {
				*outBuf = buf;
				*outSize = payloadSize;
			}
		}
	}

	if (handle != NULL) {
		void *destroyed = SceSensMe_D35B015B(handle);
		::operator delete(destroyed);
	}
	if (ret != 0 && buf != NULL)
		delete[] buf;

	return ret;
}

int SensMeClient::Read(const paf::string *path, SensMeInfo *outInfo)
{
	if (path->empty())
		return 1;

	void *buf = NULL;
	uint32_t size = 0;
	int ret;
	if (LoadPayload(path->c_str(), &buf, &size, outInfo) == 0 && buf != NULL && size != 0) {
		outInfo->analyzed = true;
		ReadChunks(buf, size, outInfo);
		ReadAnalysis(buf, size, outInfo);
		ret = 0;
	} else {
		ret = 2;
	}

	if (buf != NULL)
		delete[] (uint8_t *)buf;
	return ret;
}

} /* namespace metagen */
