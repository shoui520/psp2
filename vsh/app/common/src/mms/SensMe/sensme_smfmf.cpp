/*
 * SceSensMe SMFMF chunk parser, validator, and query exports.
 */
#include "sensme_internal.h"

using namespace sensme;


static inline uint32_t ReadBe32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
	       ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

static inline uint16_t ReadBe16(const uint8_t *p)
{
	return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

/* 1056-byte (0x420) parsed SMFMF chunk layout */
struct SmfmfChunk {
	uint32_t offset;         /* +0 */
	uint32_t totalSize;      /* +4 */
	char chunkId[4];         /* +8 */
	char vendorId[4];        /* +12 */
	char versionId[4];       /* +16 */
	uint16_t flags;          /* +20 */
	uint16_t reserved;       /* +22 */
	uint32_t payloadSize;    /* +24 */
	union {
		struct {
			float bpm;
		} gbpm;
		struct {
			float peak;
			float rms;
		} gvnm;
		struct {
			uint8_t data[36];
		} stbf;
		struct {
			uint32_t dataOffset;
		} raw;
		struct {
			uint32_t bestSabi;
			uint32_t points[58];
			uint32_t pointCount; /* +264 */
		} stsa;
		struct {
			struct {
				uint16_t id;
				uint8_t index;
				uint8_t value;
			} entries[256];
			uint32_t count;      /* +1052 */
		} stmo;
		struct {
			struct {
				uint16_t id;
				uint8_t value;
				uint8_t reserved;
			} entries[251];
			uint32_t count;      /* +1032 */
		} sthf;
		struct {
			float value;
			int16_t flag;
		} stnm;
		struct {
			uint32_t baseOffset; /* +28 */
			uint32_t secLenA;    /* +32 */
			uint32_t secOffA;    /* +36 */
			uint32_t secLenB;    /* +40 */
			uint32_t secOffB;    /* +44 */
			uint32_t secLenC;    /* +48 */
			uint32_t secOffC;    /* +52 */
		} elyr;
		uint8_t rawBytes[1028];
	} body;
};

static int32_t ClassifySmfmfChunkId(const char *tag)
{
	if (tag == NULL)
		return -1;
	if (sce_paf_strncmp(tag, "GBPM", 4) == 0) return 0;
	if (sce_paf_strncmp(tag, "GVNM", 4) == 0) return 1;
	if (sce_paf_strncmp(tag, "STBF", 4) == 0) return 2;
	if (sce_paf_strncmp(tag, "STMM", 4) == 0) return 3;
	if (sce_paf_strncmp(tag, "STSA", 4) == 0) return 4;
	if (sce_paf_strncmp(tag, "STMO", 4) == 0) return 5;
	if (sce_paf_strncmp(tag, "STHF", 4) == 0) return 6;
	if (sce_paf_strncmp(tag, "STNM", 4) == 0) return 7;
	if (sce_paf_strncmp(tag, "ELYR", 4) == 0) return 8;
	if (sce_paf_strncmp(tag, "VNDM", 4) == 0) return 9;
	return -1;
}

static inline void RecordValidation(SmfmfValidationItem *items, uint32_t maxItems, uint32_t *outCount,
			     int32_t code, uint32_t offset, uint32_t detailA, uint32_t detailB)
{
	uint32_t idx = *outCount;
	if (items != NULL && idx < maxItems) {
		items[idx].code = code;
		items[idx].offset = offset;
		items[idx].detailA = detailA;
		items[idx].detailB = detailB;
	}
	*outCount = idx + 1;
}

static inline int32_t ReadCallbackChunked(SmfmfReadCallback cb, void *ctx, uint8_t *buf, uint32_t len, uint32_t off)
{
	if (cb == NULL)
		return -1;
	uint32_t done = 0;
	while (done < len) {
		uint32_t step = len - done;
		if (step > 256)
			step = 256;
		int32_t got = cb(ctx, buf + done, (int32_t)step, off + done);
		if (got < (int32_t)step)
			return (got > 0) ? (int32_t)(done + (uint32_t)got) : -1;
		done += step;
	}
	return (int32_t)done;
}

static int32_t ParseSmfmfChunkFromMemory(const uint8_t *buf, uint32_t bufSize, uint32_t offset, SmfmfChunk *outChunk)
{
	if (buf == NULL || offset >= bufSize || bufSize - offset < 20 || outChunk == NULL)
		return -1;

	uint32_t avail = bufSize - offset;
	const uint8_t *p = buf + offset;

	sce_paf_memcpy(outChunk->chunkId, p, 4);
	sce_paf_memcpy(outChunk->vendorId, p + 4, 4);
	sce_paf_memcpy(outChunk->versionId, p + 8, 4);
	outChunk->flags = ReadBe16(p + 12);
	outChunk->reserved = ReadBe16(p + 14);

	uint32_t payloadSize = ReadBe32(p + 16);
	outChunk->offset = offset;
	outChunk->payloadSize = payloadSize;
	outChunk->totalSize = payloadSize + 20;

	if (avail < payloadSize + 20)
		return -1;

	int32_t kind = ClassifySmfmfChunkId(outChunk->chunkId);
	switch (kind) {
	case 0:
		if (payloadSize == 4) {
			uint32_t raw = ReadBe32(p + 20);
			sce_paf_memcpy(&outChunk->body.gbpm.bpm, &raw, 4);
		}
		break;
	case 1:
		if (payloadSize == 8) {
			uint32_t raw = ReadBe32(p + 20);
			sce_paf_memcpy(&outChunk->body.gvnm.peak, &raw, 4);
			raw = ReadBe32(p + 24);
			sce_paf_memcpy(&outChunk->body.gvnm.rms, &raw, 4);
		}
		break;
	case 2:
		if (payloadSize == 36)
			sce_paf_memcpy(outChunk->body.stbf.data, p + 20, 36);
		break;
	case 3:
	case 9:
		if (payloadSize != 0)
			outChunk->body.raw.dataOffset = 20;
		break;
	case 4:
		if (payloadSize >= 8 && (payloadSize & 3) == 0) {
			uint32_t cnt = (payloadSize >> 2) - 1;
			if (cnt <= 58) {
				outChunk->body.stsa.pointCount = cnt;
				outChunk->body.stsa.bestSabi = ReadBe32(p + 20);
				for (uint32_t i = 0; i < cnt; i++)
					outChunk->body.stsa.points[i] = ReadBe32(p + 24 + i * 4);
			}
		}
		break;
	case 5:
		if ((payloadSize & 0xF) == 0) {
			uint32_t cnt = payloadSize >> 2;
			if (cnt <= 256) {
				outChunk->body.stmo.count = cnt;
				for (uint32_t i = 0; i < cnt; i++) {
					outChunk->body.stmo.entries[i].id = ReadBe16(p + 20 + i * 4);
					outChunk->body.stmo.entries[i].index = p[22 + i * 4];
					outChunk->body.stmo.entries[i].value = p[23 + i * 4];
				}
			}
		}
		break;
	case 6:
		if ((payloadSize & 3) == 0) {
			uint32_t cnt = payloadSize >> 2;
			if (cnt <= 251) {
				outChunk->body.sthf.count = cnt;
				for (uint32_t i = 0; i < cnt; i++) {
					outChunk->body.sthf.entries[i].id = ReadBe16(p + 20 + i * 4);
					outChunk->body.sthf.entries[i].value = p[22 + i * 4];
					outChunk->body.sthf.entries[i].reserved = p[23 + i * 4];
				}
			}
		}
		break;
	case 7:
		if (payloadSize == 6) {
			uint32_t raw = ReadBe32(p + 20);
			sce_paf_memcpy(&outChunk->body.stnm.value, &raw, 4);
			outChunk->body.stnm.flag = (int16_t)ReadBe16(p + 24);
		}
		break;
	case 8:
		if (payloadSize >= 12) {
			outChunk->body.elyr.baseOffset = 20;
			uint32_t secLenA = ReadBe32(p + 20);
			outChunk->body.elyr.secLenA = secLenA;
			outChunk->body.elyr.secOffA = 24;
			uint32_t pos = secLenA + 4;
			if (pos >= secLenA && payloadSize >= secLenA + 12) {
				uint32_t secLenB = ReadBe32(p + 20 + pos);
				outChunk->body.elyr.secLenB = secLenB;
				outChunk->body.elyr.secOffB = secLenA + 28;
				uint32_t pos2 = pos + secLenB;
				if (pos2 + 4 > secLenB && payloadSize >= pos2 + 8) {
					outChunk->body.elyr.secLenC = ReadBe32(p + 24 + pos2);
					outChunk->body.elyr.secOffC = pos2 + 28;
				}
			}
		}
		break;
	default:
		break;
	}
	return 0;
}

static uint32_t StepSmfmfChunkMemory(const uint8_t *buf, uint32_t bufSize, uint32_t offset,
				     int32_t *outType, SmfmfChunk *outChunk)
{
	if (buf == NULL || bufSize == 0)
		return 0;
	if ((int32_t)(bufSize - offset) < 20)
		return 0;

	const uint8_t *p = buf + offset;
	if (ReadBe32(p) == 0)
		return 0;

	uint32_t payloadSize = ReadBe32(p + 16);
	const uint8_t *body = p + 20;
	const uint8_t *end = buf + bufSize;
	if (payloadSize > (uint32_t)(end - body) || body + payloadSize > end)
		return 0;

	if (outChunk != NULL) {
		sce_paf_memset(outChunk, 0, sizeof(SmfmfChunk));
		if (ParseSmfmfChunkFromMemory(buf, bufSize, offset, outChunk) < 0)
			return 0;
	}
	if (outType != NULL)
		*outType = ClassifySmfmfChunkId((const char *)p);
	return payloadSize + 20;
}

static int32_t ValidateSmfmfChunk(const SmfmfChunk *chunk, uint32_t chunkOffset,
				  SmfmfValidationItem *items, uint32_t maxItems,
				  uint32_t *outCount, uint32_t mode)
{
	if (chunk == NULL)
		return 2;

	if (chunk->chunkId[0] == 0 && chunk->chunkId[1] == 0 &&
	    chunk->chunkId[2] == 0 && chunk->chunkId[3] == 0) {
		if (outCount != NULL && mode == 1)
			RecordValidation(items, maxItems, outCount, -11002, chunkOffset, 0, 0);
	} else if (ClassifySmfmfChunkId(chunk->chunkId) == -1) {
		if (outCount != NULL && mode == 1)
			RecordValidation(items, maxItems, outCount, -11001, chunkOffset, 0, 0);
	}

	if (chunk->vendorId[0] == 0 && chunk->vendorId[1] == 0 &&
	    chunk->vendorId[2] == 0 && chunk->vendorId[3] == 0) {
		if (outCount != NULL && mode == 1)
			RecordValidation(items, maxItems, outCount, -11003, chunkOffset + 4, 0, 0);
	}
	if (chunk->versionId[0] == 0 && chunk->versionId[1] == 0 &&
	    chunk->versionId[2] == 0 && chunk->versionId[3] == 0) {
		if (outCount != NULL && mode == 1)
			RecordValidation(items, maxItems, outCount, -11005, chunkOffset + 8, 0, 0);
	}
	if (chunk->flags == 0 && outCount != NULL && mode == 1)
		RecordValidation(items, maxItems, outCount, -11006, chunkOffset + 12, 0, 0);
	if (chunk->reserved == 0 && outCount != NULL && mode == 1)
		RecordValidation(items, maxItems, outCount, -11007, chunkOffset + 14, 0, 0);

	int32_t kind = ClassifySmfmfChunkId(chunk->chunkId);
	uint32_t payloadSize = chunk->payloadSize;
	int32_t status = 0;

	switch (kind) {
	case 0:
		if (payloadSize != 4) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2001, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else if (chunk->body.gbpm.bpm < 0.0f) {
			if (outCount != NULL && mode == 1)
				RecordValidation(items, maxItems, outCount, -12001, chunkOffset + 20,
						 (uint32_t)(int32_t)chunk->body.gbpm.bpm, 0);
		}
		break;
	case 1:
		if (payloadSize != 8) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2101, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else {
			if (chunk->body.gvnm.peak < 0.0f) {
				if (outCount != NULL && mode == 1)
					RecordValidation(items, maxItems, outCount, -12101, chunkOffset + 20,
							 (uint32_t)(int32_t)chunk->body.gvnm.peak, 0);
			}
			if (chunk->body.gvnm.rms < 0.0f || chunk->body.gvnm.rms > 32768.0f) {
				if (outCount != NULL && mode == 1)
					RecordValidation(items, maxItems, outCount, -12102, chunkOffset + 24,
							 (uint32_t)(int32_t)chunk->body.gvnm.rms, 0);
			}
		}
		break;
	case 2:
		if (payloadSize != 36) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2201, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else if (sce_paf_strncmp(chunk->vendorId, "STAE", 4) != 0) {
			if (outCount != NULL && mode == 1)
				RecordValidation(items, maxItems, outCount, -11004, chunkOffset + 4, 0, 0);
		}
		break;
	case 3:
		if (payloadSize == 0) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2301, chunkOffset + 16, 0, 0);
			status = 3;
		}
		break;
	case 4:
		if (payloadSize < 8 || (payloadSize & 3) != 0) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2401, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else if ((payloadSize >> 2) - 1 > 58) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2402, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else if (sce_paf_strncmp(chunk->vendorId, "STAE", 4) != 0) {
			if (outCount != NULL && mode == 1)
				RecordValidation(items, maxItems, outCount, -11004, chunkOffset + 4, 0, 0);
		}
		break;
	case 5:
		if ((payloadSize & 0xF) != 0) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2501, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else {
			uint32_t cnt = payloadSize >> 2;
			if (cnt > 256) {
				if (outCount != NULL && mode <= 1)
					RecordValidation(items, maxItems, outCount, -2502, chunkOffset + 16, cnt, 0);
				status = 3;
			} else {
				for (uint32_t i = 0; i < (chunk->payloadSize >> 2); i++) {
					uint16_t id = chunk->body.stmo.entries[i].id;
					if ((id < 0x100 || id > 0x109) && outCount != NULL && mode == 1)
						RecordValidation(items, maxItems, outCount, -12502, chunkOffset + 20 + i * 4, id, 0);
					for (uint32_t j = i + 1; j < (chunk->payloadSize >> 2); j++) {
						if (chunk->body.stmo.entries[i].id == chunk->body.stmo.entries[j].id &&
						    chunk->body.stmo.entries[i].index == chunk->body.stmo.entries[j].index) {
							if (outCount != NULL && mode == 1)
								RecordValidation(items, maxItems, outCount, -12501,
										 chunkOffset + 20 + i * 4,
										 chunk->body.stmo.entries[i].id,
										 chunk->body.stmo.entries[i].index);
						}
					}
				}
				if (sce_paf_strncmp(chunk->vendorId, "STAE", 4) != 0 && outCount != NULL && mode == 1)
					RecordValidation(items, maxItems, outCount, -11004, chunkOffset + 4, 0, 0);
			}
		}
		break;
	case 6:
		if ((payloadSize & 3) != 0) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2601, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else {
			uint32_t cnt = payloadSize >> 2;
			if (cnt > 251) {
				if (outCount != NULL && mode <= 1)
					RecordValidation(items, maxItems, outCount, -2602, chunkOffset + 16, cnt, 0);
				status = 3;
			} else {
				for (uint32_t i = 0; i < (chunk->payloadSize >> 2); i++) {
					uint16_t id = chunk->body.sthf.entries[i].id;
					if ((id < 0x800 || id > 0x827) && outCount != NULL && mode == 1)
						RecordValidation(items, maxItems, outCount, -12602, chunkOffset + 20 + i * 4, id, 0);
					uint8_t rsv = chunk->body.sthf.entries[i].reserved;
					if (rsv != 0 && outCount != NULL && mode == 1)
						RecordValidation(items, maxItems, outCount, -12603, chunkOffset + 23 + i * 4, rsv, 0);
					for (uint32_t j = i + 1; j < (chunk->payloadSize >> 2); j++) {
						if (chunk->body.sthf.entries[i].id == chunk->body.sthf.entries[j].id) {
							if (outCount != NULL && mode == 1)
								RecordValidation(items, maxItems, outCount, -12601,
										 chunkOffset + 20 + i * 4,
										 chunk->body.sthf.entries[j].id, 0);
						}
					}
				}
				if (sce_paf_strncmp(chunk->vendorId, "STAE", 4) != 0 && outCount != NULL && mode == 1)
					RecordValidation(items, maxItems, outCount, -11004, chunkOffset + 4, 0, 0);
			}
		}
		break;
	case 7:
		if (payloadSize != 6) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2701, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else {
			if (chunk->body.stnm.value < 0.0f || chunk->body.stnm.value > 32768.0f) {
				if (outCount != NULL && mode == 1)
					RecordValidation(items, maxItems, outCount, -12701, chunkOffset + 20,
							 (uint32_t)(int32_t)chunk->body.stnm.value, 0);
			}
			if (chunk->body.stnm.flag < 0 && outCount != NULL && mode == 1)
				RecordValidation(items, maxItems, outCount, -12702, chunkOffset + 24,
						 (uint32_t)(int32_t)chunk->body.stnm.flag, 0);
			if (sce_paf_strncmp(chunk->vendorId, "STAE", 4) != 0 && outCount != NULL && mode == 1)
				RecordValidation(items, maxItems, outCount, -11004, chunkOffset + 4, 0, 0);
		}
		break;
	case 8:
		if (payloadSize < 12) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2801, chunkOffset + 16, payloadSize, 0);
			status = 3;
		} else {
			uint32_t secLenA = chunk->body.elyr.secLenA;
			if (secLenA + 4 < secLenA || payloadSize < secLenA + 12) {
				if (outCount != NULL && mode <= 1)
					RecordValidation(items, maxItems, outCount, -2802, chunkOffset + 20, secLenA, 0);
				status = 3;
			} else {
				uint32_t secLenB = chunk->body.elyr.secLenB;
				uint32_t pos = secLenA + secLenB + 4;
				if (pos + 4 < secLenB || payloadSize < pos + 8) {
					if (outCount != NULL && mode <= 1)
						RecordValidation(items, maxItems, outCount, -2803, chunkOffset + secLenA + 24, secLenB, 0);
					status = 3;
				}
			}
		}
		break;
	case 9:
		if (payloadSize == 0) {
			if (outCount != NULL && mode <= 1)
				RecordValidation(items, maxItems, outCount, -2902, chunkOffset + 16, 0, 0);
			status = 3;
		}
		break;
	default:
		status = 0;
		break;
	}
	return status;
}

static int32_t ParseSmfmfChunkFromCallback(SmfmfReadCallback cb, void *ctx, const uint8_t *hdr,
					   uint32_t bodyOffset, SmfmfChunk *outChunk)
{
	if (cb == NULL || hdr == NULL || outChunk == NULL || bodyOffset < 20)
		return -1;

	sce_paf_memcpy(outChunk->chunkId, hdr, 4);
	sce_paf_memcpy(outChunk->vendorId, hdr + 4, 4);
	sce_paf_memcpy(outChunk->versionId, hdr + 8, 4);
	outChunk->flags = ReadBe16(hdr + 12);
	outChunk->reserved = ReadBe16(hdr + 14);

	uint32_t payloadSize = ReadBe32(hdr + 16);
	outChunk->payloadSize = payloadSize;
	outChunk->offset = bodyOffset - 20;
	outChunk->totalSize = payloadSize + 20;

	int32_t kind = ClassifySmfmfChunkId(outChunk->chunkId);
	switch (kind) {
	case 0:
		if (payloadSize == 4) {
			uint8_t b[4];
			if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset) < 4)
				return -1;
			uint32_t raw = ReadBe32(b);
			sce_paf_memcpy(&outChunk->body.gbpm.bpm, &raw, 4);
		}
		break;
	case 1:
		if (payloadSize == 8) {
			uint8_t b[8];
			if (ReadCallbackChunked(cb, ctx, b, 8, bodyOffset) < 8)
				return -1;
			uint32_t raw = ReadBe32(b);
			sce_paf_memcpy(&outChunk->body.gvnm.peak, &raw, 4);
			raw = ReadBe32(b + 4);
			sce_paf_memcpy(&outChunk->body.gvnm.rms, &raw, 4);
		}
		break;
	case 2:
		if (payloadSize == 36) {
			uint8_t b[36];
			if (ReadCallbackChunked(cb, ctx, b, 36, bodyOffset) < 36)
				return -1;
			sce_paf_memcpy(outChunk->body.stbf.data, b, 36);
		}
		break;
	case 3:
	case 9:
		if (payloadSize != 0)
			outChunk->body.raw.dataOffset = 20;
		break;
	case 4:
		if (payloadSize >= 8 && (payloadSize & 3) == 0 && (payloadSize >> 2) - 1 <= 58) {
			uint8_t b[4];
			if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset) < 4)
				return -1;
			outChunk->body.stsa.bestSabi = ReadBe32(b);
			uint32_t cnt = (outChunk->payloadSize >> 2) - 1;
			outChunk->body.stsa.pointCount = cnt;
			for (uint32_t i = 0; i < cnt; i++) {
				if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset + 4 + i * 4) < 4)
					return -1;
				outChunk->body.stsa.points[i] = ReadBe32(b);
			}
		}
		break;
	case 5:
		if ((payloadSize & 0xF) == 0 && (payloadSize >> 2) <= 256) {
			uint32_t cnt = payloadSize >> 2;
			outChunk->body.stmo.count = cnt;
			for (uint32_t i = 0; i < cnt; i++) {
				uint8_t b[4];
				if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset + i * 4) < 4)
					return -1;
				outChunk->body.stmo.entries[i].id = ReadBe16(b);
				outChunk->body.stmo.entries[i].index = b[2];
				outChunk->body.stmo.entries[i].value = b[3];
			}
		}
		break;
	case 6:
		if ((payloadSize & 3) == 0 && (payloadSize >> 2) <= 251) {
			uint32_t cnt = payloadSize >> 2;
			outChunk->body.sthf.count = cnt;
			for (uint32_t i = 0; i < cnt; i++) {
				uint8_t b[4];
				if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset + i * 4) < 4)
					return -1;
				outChunk->body.sthf.entries[i].id = ReadBe16(b);
				outChunk->body.sthf.entries[i].value = b[2];
				outChunk->body.sthf.entries[i].reserved = b[3];
			}
		}
		break;
	case 7:
		if (payloadSize == 6) {
			uint8_t b[6];
			if (ReadCallbackChunked(cb, ctx, b, 6, bodyOffset) < 6)
				return -1;
			uint32_t raw = ReadBe32(b);
			sce_paf_memcpy(&outChunk->body.stnm.value, &raw, 4);
			outChunk->body.stnm.flag = (int16_t)ReadBe16(b + 4);
		}
		break;
	case 8:
		if (payloadSize >= 12) {
			uint8_t b[4];
			if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset) < 4)
				return -1;
			outChunk->body.elyr.baseOffset = 20;
			uint32_t secLenA = ReadBe32(b);
			outChunk->body.elyr.secLenA = secLenA;
			outChunk->body.elyr.secOffA = 24;
			if (secLenA + 4 >= secLenA && outChunk->payloadSize >= secLenA + 12) {
				uint32_t pos = secLenA + 4;
				if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset + pos) < 4)
					return -1;
				uint32_t secLenB = ReadBe32(b);
				outChunk->body.elyr.secLenB = secLenB;
				outChunk->body.elyr.secOffB = secLenA + 28;
				uint32_t pos2 = pos + secLenB;
				if (pos2 + 4 > secLenB && outChunk->payloadSize >= pos2 + 8) {
					if (ReadCallbackChunked(cb, ctx, b, 4, bodyOffset + pos2 + 4) < 4)
						return -1;
					outChunk->body.elyr.secLenC = ReadBe32(b);
					outChunk->body.elyr.secOffC = pos2 + 28;
				}
			}
		}
		break;
	default:
		break;
	}
	return 0;
}

static int32_t StepSmfmfChunkCallback(SmfmfReadCallback cb, void *ctx, uint32_t offset,
				      int32_t *outType, SmfmfChunk *outChunk)
{
	if (cb == NULL)
		return 0;

	uint8_t hdr[20];
	if (ReadCallbackChunked(cb, ctx, hdr, 20, offset) < 20)
		return 0;
	if (ReadBe32(hdr) == 0)
		return 0;

	int32_t payloadSize = (int32_t)ReadBe32(hdr + 16);
	uint32_t totalSize = (uint32_t)payloadSize + 20;
	if (totalSize < (uint32_t)payloadSize || offset + (uint32_t)payloadSize < offset ||
	    offset + totalSize < offset || payloadSize < 0)
		return 0;

	if (outChunk != NULL) {
		sce_paf_memset(outChunk, 0, sizeof(SmfmfChunk));
		if (ParseSmfmfChunkFromCallback(cb, ctx, hdr, offset + 20, outChunk) < 0)
			return 0;
	}
	if (outType != NULL)
		*outType = ClassifySmfmfChunkId((const char *)hdr);
	return (int32_t)totalSize;
}


extern "C" {

int32_t SceSensMe_445BDF6F(const void *buf, uint32_t size, int32_t *outCount)
{
	if (buf == NULL || size == 0 || outCount == NULL)
		return 2;

	uint32_t off = 0;
	int32_t count = 0;
	for (;;) {
		*outCount = count;
		int32_t step = (int32_t)StepSmfmfChunkMemory((const uint8_t *)buf, size, off, NULL, NULL);
		if (step <= 0)
			break;
		off += (uint32_t)step;
		count = *outCount + 1;
	}
	return 0;
}

int32_t SceSensMe_370D4089(const void *buf, uint32_t size, int32_t chunkIdx, int32_t *outType)
{
	if (buf == NULL || size == 0 || outType == NULL)
		return 2;

	uint32_t off = 0;
	for (int32_t idx = 0; ; idx++) {
		int32_t type;
		int32_t step = (int32_t)StepSmfmfChunkMemory((const uint8_t *)buf, size, off, &type, NULL);
		if (step <= 0)
			return 2;
		if (idx == chunkIdx) {
			*outType = type;
			return 0;
		}
		off += (uint32_t)step;
	}
}

int32_t SceSensMe_95CCEDA0(const void *buf, uint32_t size, int32_t chunkIdx, void *outBuf)
{
	if (buf == NULL || size == 0 || outBuf == NULL)
		return 2;

	SmfmfChunk parsed;
	uint32_t off = 0;
	int32_t idx = 0;
	int32_t ret = 2;
	for (;;) {
		int32_t step = (int32_t)StepSmfmfChunkMemory((const uint8_t *)buf, size, off, NULL, &parsed);
		if (step <= 0)
			break;
		if (idx == chunkIdx) {
			/* Matches original binary: validates caller's outBuf before copying */
			ret = ValidateSmfmfChunk((const SmfmfChunk *)outBuf, off, NULL, 0, NULL, 0);
			if (ret == 0)
				sce_paf_memcpy(outBuf, &parsed, sizeof(SmfmfChunk));
			break;
		}
		idx++;
		off += (uint32_t)step;
	}
	return ret;
}

int32_t SceSensMe_AFE9C3E8(const void *buf, uint32_t size, int32_t chunkType, uint32_t *outCount)
{
	if (buf == NULL || size == 0 || outCount == NULL)
		return 2;

	uint32_t off = 0;
	*outCount = 0;
	for (;;) {
		int32_t type;
		int32_t step = (int32_t)StepSmfmfChunkMemory((const uint8_t *)buf, size, off, &type, NULL);
		if (step <= 0)
			break;
		if (type == chunkType)
			(*outCount)++;
		off += (uint32_t)step;
	}
	return 0;
}

int32_t SceSensMe_25873B66(const void *buf, uint32_t size, int32_t chunkType, int32_t itemIdx, void *outBuf)
{
	if (buf == NULL || size == 0 || outBuf == NULL)
		return 2;

	SmfmfChunk parsed;
	uint32_t off = 0;
	int32_t matched = 0;
	int32_t ret = 2;
	for (;;) {
		int32_t type;
		int32_t step = (int32_t)StepSmfmfChunkMemory((const uint8_t *)buf, size, off, &type, &parsed);
		if (step <= 0)
			break;
		if (type == chunkType) {
			if (matched == itemIdx) {
				/* Matches original binary: validates caller's outBuf before copying */
				ret = ValidateSmfmfChunk((const SmfmfChunk *)outBuf, off, NULL, 0, NULL, 0);
				if (ret == 0)
					sce_paf_memcpy(outBuf, &parsed, sizeof(SmfmfChunk));
				break;
			}
			matched++;
		}
		off += (uint32_t)step;
	}
	return ret;
}

int32_t SceSensMe_B84E78B0(SmfmfReadCallback cb, void *ctx, int32_t chunkType, int32_t itemIdx, void *outBuf)
{
	if (cb == NULL || outBuf == NULL)
		return 2;

	SmfmfChunk parsed;
	uint32_t off = 0;
	int32_t matched = 0;
	int32_t ret = 2;
	int32_t step = 0;
	for (;;) {
		int32_t type;
		step = StepSmfmfChunkCallback(cb, ctx, off, &type, &parsed);
		if (step <= 0)
			break;
		if (type == chunkType) {
			if (matched == itemIdx) {
				ret = ValidateSmfmfChunk(&parsed, off, NULL, 0, NULL, 0);
				if (ret == 0)
					sce_paf_memcpy(outBuf, &parsed, sizeof(SmfmfChunk));
				break;
			}
			matched++;
		}
		off += (uint32_t)step;
	}
	if (step < 0)
		ret = 1;
	return ret;
}

int32_t SceSensMe_9A5DFC17(const void *buf, uint32_t size, void *outItems, uint32_t maxItems,
			   uint32_t *outCount, uint32_t mode)
{
	if (buf == NULL || size == 0 || outCount == NULL)
		return 2;

	SmfmfValidationItem *items = (SmfmfValidationItem *)outItems;
	*outCount = 0;
	if (items != NULL && maxItems != 0)
		sce_paf_memset(items, 0, maxItems * sizeof(SmfmfValidationItem));

	SmfmfChunk parsed;
	uint32_t off = 0;
	for (;;) {
		int32_t step = (int32_t)StepSmfmfChunkMemory((const uint8_t *)buf, size, off, NULL, &parsed);
		if (step <= 0)
			break;
		int32_t vret = ValidateSmfmfChunk(&parsed, off, items, maxItems, outCount, mode);
		if (vret != 0 && vret != 3)
			return vret;
		off += (uint32_t)step;
	}

	if (off == 0) {
		if (outCount != NULL && mode <= 1)
			RecordValidation(items, maxItems, outCount, -2, 0, 0, 0);
		return 0;
	}

	if (size > off) {
		const uint8_t *p = (const uint8_t *)buf + off;
		uint32_t pos = off;
		while (pos < size && *p == 0) {
			pos++;
			p++;
		}
		if (pos != size && outCount != NULL && mode == 1)
			RecordValidation(items, maxItems, outCount, -10001, off, 0, 0);
	}
	return 0;
}

} /* extern "C" */
