#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>

#define SCE_ARLZ_ERROR_INVALID_DATA	((SceSSize)0x80560200)
#define SCE_ARLZ_ERROR_BUFFER_OVERFLOW	((SceSSize)0x80560201)

#define ARLZ_LITERAL_CTX_COUNT		8
#define ARLZ_LITERAL_TREE_SIZE		255
#define ARLZ_DIST_TREE_SIZE		31
#define ARLZ_SHORT_DIST_TREE_SIZE	7
#define ARLZ_DIST_SLOTS			18
#define ARLZ_STATE_COUNT		8
#define ARLZ_LEN_SLOTS			8
#define ARLZ_EOF_LEN			255

typedef struct SceArlzProbs {
	uint8_t lit[ARLZ_LITERAL_CTX_COUNT][ARLZ_LITERAL_TREE_SIZE];	/* 0x000..0x7f7 */
	uint8_t distTree[ARLZ_DIST_TREE_SIZE][8];			/* 0x7f8..0x8ef */
	uint8_t shortDistTree[ARLZ_SHORT_DIST_TREE_SIZE][8];		/* 0x8f0..0x927 */
	uint8_t distBits[ARLZ_DIST_SLOTS][4][8];			/* 0x928..0xb67 */
	uint8_t isMatch[ARLZ_LEN_SLOTS][ARLZ_STATE_COUNT];		/* 0xb68..0xba7 */
	uint8_t lenBits[ARLZ_LEN_SLOTS][4][8];				/* 0xba8..0xca7 */
} SceArlzProbs;

#define ARLZ_NORMALIZE(range, code, srcPtr) do {	\
	if (((range) >> 24) == 0) {			\
		(range) <<= 8;				\
		(code) = ((code) << 8) | *(srcPtr)++;	\
	}						\
} while (0)

static inline uint32_t ArlzDecodeVarBits(uint8_t table[][4][8], int slot,
					 uint32_t posCtx, int lowCtx,
					 uint32_t *pRange, uint32_t *pCode,
					 const uint8_t **pSrc)
{
	uint32_t range = *pRange;
	uint32_t code = *pCode;
	const uint8_t *srcPtr = *pSrc;
	uint8_t *probPtr;
	uint32_t prob, nextProb, bound, val, high;
	int extra = slot - 3;

	ARLZ_NORMALIZE(range, code, srcPtr);
	probPtr = &table[slot][(posCtx << slot) & 3][lowCtx & 7];
	prob = probPtr[0];
	nextProb = prob - (prob >> 4);
	bound = prob * (range >> 8);
	if (code >= bound) {
		code -= bound;
		range -= bound;
		high = 4;
		val = 2;
	} else {
		nextProb += 15;
		range = bound;
		high = 6;
		val = 3;
	}
	probPtr[0] = (uint8_t)nextProb;

	if (extra >= 0) {
		if (extra != 0) {
			ARLZ_NORMALIZE(range, code, srcPtr);
			prob = (uint8_t)nextProb;
			nextProb = prob - (prob >> 4);
			bound = prob * (range >> 8);
			if (code >= bound) {
				range -= bound;
				code -= bound;
			} else {
				nextProb += 15;
				high++;
				range = bound;
			}
			probPtr[0] = (uint8_t)nextProb;

			if (extra != 1) {
				ARLZ_NORMALIZE(range, code, srcPtr);
				do {
					range >>= 1;
					extra--;
					high = (high << 1) + (code < range);
					if (code >= range)
						code -= range;
				} while (extra != 1);
			}
			high <<= 1;
		}

		ARLZ_NORMALIZE(range, code, srcPtr);
		prob = probPtr[24];
		nextProb = prob - (prob >> 4);
		bound = prob * (range >> 8);
		if (code >= bound) {
			code -= bound;
			range -= bound;
		} else {
			high++;
			range = bound;
			nextProb += 15;
		}
		val = high;
		probPtr[24] = (uint8_t)nextProb;
	}

	if (slot > 0) {
		ARLZ_NORMALIZE(range, code, srcPtr);
		prob = probPtr[8];
		val <<= 1;
		nextProb = prob - (prob >> 4);
		bound = prob * (range >> 8);
		if (code >= bound) {
			range -= bound;
			code -= bound;
		} else {
			nextProb += 15;
			val++;
			range = bound;
		}
		probPtr[8] = (uint8_t)nextProb;

		if (slot != 1) {
			ARLZ_NORMALIZE(range, code, srcPtr);
			prob = probPtr[16];
			val <<= 1;
			nextProb = prob - (prob >> 4);
			bound = prob * (range >> 8);
			if (code >= bound) {
				code -= bound;
				range -= bound;
			} else {
				val++;
				range = bound;
				nextProb += 15;
			}
			probPtr[16] = (uint8_t)nextProb;
		}
	}

	*pRange = range;
	*pCode = code;
	*pSrc = srcPtr;
	return val;
}

SceSSize sceArlzDecode(void *dst, SceSize dstSize, const void *src, const void **nextSrc)
{
	const uint8_t *in = (const uint8_t *)src;
	const uint8_t *srcPtr = in + 5;
	uint8_t *out = (uint8_t *)dst;
	uint8_t *outEnd = out + dstSize;
	uint8_t prop = in[0];
	uint32_t code = ((uint32_t)in[1] << 24) | ((uint32_t)in[2] << 16) |
			((uint32_t)in[3] << 8) | (uint32_t)in[4];
	SceArlzProbs probs;
	uint32_t range;
	uint32_t litShift;
	int sym;
	int state;

	if (prop & 0x80) {
		if (dstSize < code)
			return SCE_ARLZ_ERROR_BUFFER_OVERFLOW;
		memcpy(dst, srcPtr, code);
		if (nextSrc != NULL)
			*nextSrc = srcPtr + code;
		return (SceSSize)code;
	}

	memset(&probs, ((8 - ((prop >> 3) & 3)) << 4) & 0xf0, sizeof(probs));
	if (out == outEnd)
		return SCE_ARLZ_ERROR_BUFFER_OVERFLOW;

	litShift = prop & 7;
	sym = 0;
	state = 0;
	range = 0xffffffffU;

	for (;;) {
		uint32_t ctx = ((uint32_t)sym & ~0x700U) | (((uintptr_t)out & 7) << 8);
		uint8_t *litProb = probs.lit[(ctx >> litShift) & 7];

		sym = 1;
		do {
			uint32_t prob, nextProb, bound;

			ARLZ_NORMALIZE(range, code, srcPtr);
			prob = litProb[sym - 1];
			sym <<= 1;
			bound = prob * (range >> 8);
			nextProb = prob - (prob >> 3);
			range -= bound;
			if (code < bound) {
				sym++;
				nextProb += 31;
				range = bound;
			} else {
				code -= bound;
			}
			litProb[(sym >> 1) - 1] = (uint8_t)nextProb;
		} while (sym <= 0xff);

		for (;;) {
			uint8_t *nextOut = out + 1;
			uint8_t *matchProb = &probs.isMatch[0][state];
			uint32_t prob, nextProb, bound;
			uint32_t len, dist, treeLimit, treeIdx, rem;
			uint8_t *treeBase, *matchEnd, *copyDst, *copyRef;
			intptr_t negDist;
			int lenSlot;

			*out = (uint8_t)sym;

			/* isMatch[0][state]: 0 = literal, 1 = match */
			ARLZ_NORMALIZE(range, code, srcPtr);
			prob = matchProb[0];
			nextProb = prob - (prob >> 4);
			bound = prob * (range >> 8);
			if (code >= bound) {
				out = nextOut;
				state = (state != 0) ? state - 1 : 0;
				range -= bound;
				code -= bound;
				matchProb[0] = (uint8_t)nextProb;
				if (out != outEnd)
					break;
				return SCE_ARLZ_ERROR_BUFFER_OVERFLOW;
			}
			matchProb[0] = (uint8_t)(nextProb + 15);
			range = bound;

			/* isMatch[1][state]: 0 = 2-byte match (len = 1), 1 = longer match */
			ARLZ_NORMALIZE(range, code, srcPtr);
			prob = matchProb[8];
			nextProb = prob - (prob >> 4);
			bound = prob * (range >> 8);
			if (code >= bound) {
				range -= bound;
				code -= bound;
				matchProb[8] = (uint8_t)nextProb;
				lenSlot = -1;
				len = 1;
				treeBase = &probs.shortDistTree[0][0];
				treeLimit = 64;
			} else {
				matchProb[8] = (uint8_t)(nextProb + 15);
				range = bound;
				for (lenSlot = 0; lenSlot < 6; lenSlot++) {
					ARLZ_NORMALIZE(range, code, srcPtr);
					prob = matchProb[(lenSlot + 2) * 8];
					nextProb = prob - (prob >> 4);
					bound = prob * (range >> 8);
					if (code >= bound) {
						matchProb[(lenSlot + 2) * 8] = (uint8_t)nextProb;
						code -= bound;
						range -= bound;
						break;
					}
					matchProb[(lenSlot + 2) * 8] = (uint8_t)(nextProb + 15);
					range = bound;
				}
				len = ArlzDecodeVarBits(probs.lenBits, lenSlot, (uintptr_t)nextOut,
							state, &range, &code, &srcPtr);
				if (len == ARLZ_EOF_LEN) {
					if (nextSrc != NULL)
						*nextSrc = srcPtr;
					return (SceSSize)(nextOut - (uint8_t *)dst);
				}
				treeBase = &probs.distTree[0][lenSlot + 1];
				if (len > 2) {
					treeLimit = 256;
				} else {
					treeBase += sizeof(probs.distTree);
					treeLimit = 64;
				}
			}

			treeIdx = 8;
			do {
				uint8_t *nodeProb = treeBase + treeIdx - 8;

				ARLZ_NORMALIZE(range, code, srcPtr);
				prob = *nodeProb;
				treeIdx <<= 1;
				bound = prob * (range >> 8);
				nextProb = prob - (prob >> 3);
				range -= bound;
				if (code < bound) {
					treeIdx += 8;
					range = bound;
					nextProb += 31;
				} else {
					code -= bound;
				}
				*nodeProb = (uint8_t)nextProb;
			} while (treeIdx < treeLimit);

			rem = treeIdx - treeLimit;
			if (rem != 0) {
				int distSlot = (int)(rem >> 3) - 1;

				dist = ArlzDecodeVarBits(probs.distBits, distSlot,
							 (len > 2) ? 1U : 0U, lenSlot,
							 &range, &code, &srcPtr) - 1;
			} else {
				dist = 0;
			}

			if ((size_t)(nextOut - (uint8_t *)dst) <= dist)
				return SCE_ARLZ_ERROR_INVALID_DATA;

			matchEnd = nextOut + len;
			negDist = ~(intptr_t)dist;
			sym = *(const int8_t *)(nextOut + negDist);
			if (outEnd <= matchEnd)
				return SCE_ARLZ_ERROR_BUFFER_OVERFLOW;

			copyDst = nextOut;
			if ((uintptr_t)matchEnd > 30 &&
			    (uintptr_t)(matchEnd - 31) > (uintptr_t)(out + 2)) {
				uint8_t *dstChunk = out - 1;
				uint8_t *srcChunk = out + negDist;
				intptr_t pldOff = negDist + 35;

				do {
					uint8_t firstByte;

					__builtin_prefetch(copyDst + 34);
					dstChunk += 32;
					dstChunk[-30] = (uint8_t)sym;
					srcChunk += 32;
					firstByte = srcChunk[-30];
					__builtin_prefetch(copyDst + pldOff);
					copyDst += 32;
					dstChunk[-29] = firstByte;
					dstChunk[-28] = srcChunk[-29];
					dstChunk[-27] = srcChunk[-28];
					dstChunk[-26] = srcChunk[-27];
					dstChunk[-25] = srcChunk[-26];
					dstChunk[-24] = srcChunk[-25];
					dstChunk[-23] = srcChunk[-24];
					dstChunk[-22] = srcChunk[-23];
					dstChunk[-21] = srcChunk[-22];
					dstChunk[-20] = srcChunk[-21];
					dstChunk[-19] = srcChunk[-20];
					dstChunk[-18] = srcChunk[-19];
					dstChunk[-17] = srcChunk[-18];
					dstChunk[-16] = srcChunk[-17];
					dstChunk[-15] = srcChunk[-16];
					dstChunk[-14] = srcChunk[-15];
					dstChunk[-13] = srcChunk[-14];
					dstChunk[-12] = srcChunk[-13];
					dstChunk[-11] = srcChunk[-12];
					dstChunk[-10] = srcChunk[-11];
					dstChunk[-9] = srcChunk[-10];
					dstChunk[-8] = srcChunk[-9];
					dstChunk[-7] = srcChunk[-8];
					dstChunk[-6] = srcChunk[-7];
					dstChunk[-5] = srcChunk[-6];
					dstChunk[-4] = srcChunk[-5];
					dstChunk[-3] = srcChunk[-4];
					dstChunk[-2] = srcChunk[-3];
					dstChunk[-1] = srcChunk[-2];
					dstChunk[0] = srcChunk[-1];
					dstChunk[1] = srcChunk[0];
					sym = *(const int8_t *)&srcChunk[1];
				} while ((uintptr_t)(copyDst + 1) < (uintptr_t)(matchEnd - 31));
			}

			copyRef = copyDst + negDist;
			copyDst--;
			do {
				*++copyDst = (uint8_t)sym;
				sym = *(const int8_t *)++copyRef;
			} while (copyRef != matchEnd + negDist);

			state = 7;
			out = matchEnd;
		}
	}
}
