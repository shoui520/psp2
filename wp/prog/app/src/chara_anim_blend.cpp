#include <stddef.h>
#include <stdint.h>

struct WpAnimChannelHeader {
	uint16_t m_headerWords[9];   /* +0x00..0x11 */
	uint16_t m_version;          /* +0x12 */
	uint16_t m_segmentCount;     /* +0x14 */
	uint16_t m_constRotCount;    /* +0x16 */
	uint16_t m_constTransCount;  /* +0x18 */
	uint16_t m_constScaleCount;  /* +0x1A */
	uint16_t m_constScalarCount; /* +0x1C */
	uint16_t m_animRotCount;     /* +0x1E */
	uint16_t m_animTransCount;   /* +0x20 */
	uint16_t m_animScaleCount;   /* +0x22 */
	uint16_t m_animScalarCount;  /* +0x24 */
	uint16_t m_flags;            /* +0x26 */
	uint16_t m_streamMeta[12];   /* +0x28..0x3F */
	uint32_t m_constRotOff;      /* +0x40 */
	uint32_t m_constTransOff;    /* +0x44 */
	uint32_t m_constScaleOff;    /* +0x48 */
	uint32_t m_constScalarOff;   /* +0x4C */
	uint32_t m_fmtOff;           /* +0x50 */
	uint32_t m_extraOffsets[3];  /* +0x54..0x5F */
};

/* Hand-written ARM/NEON kernels in chara_anim_blend_neon.S */
extern void wpAnimDecodePackedAnimQuat(uint32_t count, const uint16_t *indices,
				       const uint32_t *fmts, const uint8_t *firstKeys,
				       const uint8_t *midKeys, const uint8_t *lastKeys,
				       const uint8_t *maskBase, uint32_t segLen,
				       uint32_t segFrame, uint8_t *dst);
extern void wpAnimDecodePackedConstQuat(uint32_t count, const uint8_t *src,
					const uint16_t *indices, const uint32_t *fmt,
					uint8_t *dst);
extern void wpAnimDecodePackedAnimVec3(uint32_t count, const uint16_t *indices,
				       const uint32_t *fmts, const uint8_t *firstKeys,
				       const uint8_t *midKeys, const uint8_t *lastKeys,
				       const uint8_t *maskBase, uint32_t maskBaseBit,
				       uint32_t segLen, uint32_t segFrame, uint8_t *dst);
extern void wpAnimDecodePackedConstVec3(uint32_t count, const uint8_t *src,
					const uint16_t *indices, const uint32_t *fmt,
					uint8_t *dst);
extern void wpAnimDecodePackedAnimScalars(uint32_t count, const uint16_t *indices,
					  const uint32_t *fmts, const uint8_t *firstKeys,
					  const uint8_t *midKeys, const uint8_t *lastKeys,
					  const uint8_t *maskBase, uint32_t maskBaseBit,
					  uint32_t segLen, uint32_t segFrame, uint8_t *dst);
extern void wpAnimDecodePackedConstScalars(uint32_t count, const uint8_t *src,
					   const uint16_t *indices, const uint32_t *fmt,
					   uint8_t *dst);
extern void wpAnimDecodeAnimQuat(uint32_t count, const uint16_t *indices,
				 const uint8_t *firstKeys, const uint8_t *midKeys,
				 const uint8_t *lastKeys, const uint8_t *maskBase,
				 uint32_t segLen, uint32_t segFrame, uint8_t *dst);
extern void wpAnimDecodeConstQuat(uint32_t count, const uint8_t *src,
				  const uint16_t *indices, uint8_t *dst);
extern void wpAnimDecodeAnimVec3(uint32_t count, const uint16_t *indices,
				 const float *firstKeys, const float *midKeys,
				 const float *lastKeys, const uint8_t *maskBase,
				 uint32_t maskBaseBit, uint32_t segLen,
				 uint32_t segFrame, uint8_t *dst);
extern void wpAnimDecodeConstVec3(uint32_t count, const float *src,
				  const uint16_t *indices, uint8_t *dst);
extern void wpAnimDecodeAnimScalars(uint32_t count, const uint16_t *indices,
				    const uint32_t *firstKeys, const uint32_t *midKeys,
				    const uint32_t *lastKeys, const uint8_t *maskBase,
				    uint32_t maskBaseBit, uint32_t segLen,
				    uint32_t segFrame, uint8_t *dst);
extern void wpAnimDecodeConstScalars(uint32_t count, const uint32_t *src,
				     const uint16_t *indices, uint8_t *dst);

/* 0x810be680 */
void wpCharaEvalKeyframes(unsigned int posePtr, unsigned int flagsPtr,
			  const void *channel, const void *segment,
			  unsigned int segLen, unsigned int segFrame)
{
	const WpAnimChannelHeader *hdr = reinterpret_cast<const WpAnimChannelHeader *>(channel);
	const uint8_t *chBase = reinterpret_cast<const uint8_t *>(channel);
	const uint16_t *seg = reinterpret_cast<const uint16_t *>(segment);
	uint8_t *poseBase = reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(posePtr));
	uint8_t *flagsBase = reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(flagsPtr));

	const uint8_t *constRotData = (hdr->m_constRotOff != 0) ? (chBase + 0x40 + hdr->m_constRotOff) : NULL;
	const uint8_t *constTransData = (hdr->m_constTransOff != 0) ? (chBase + 0x44 + hdr->m_constTransOff) : NULL;
	const uint8_t *constScaleData = (hdr->m_constScaleOff != 0) ? (chBase + 0x48 + hdr->m_constScaleOff) : NULL;
	const uint8_t *constScalarData = (hdr->m_constScalarOff != 0) ? (chBase + 0x4C + hdr->m_constScalarOff) : NULL;
	const uint32_t *fmtCursor = (hdr->m_fmtOff != 0)
		? reinterpret_cast<const uint32_t *>(chBase + 0x50 + hdr->m_fmtOff) : NULL;

	const uint8_t *firstRot = NULL, *firstTrans = NULL, *firstScale = NULL, *firstScalar = NULL;
	const uint8_t *midRot = NULL, *midTrans = NULL, *midScale = NULL, *midScalar = NULL;
	const uint8_t *lastRot = NULL, *lastTrans = NULL, *lastScale = NULL, *lastScalar = NULL;
	const uint8_t *maskBase = NULL;

	if (hdr->m_version >= 2u && seg != NULL) {
		const uint8_t *segBytes = reinterpret_cast<const uint8_t *>(seg);
		firstRot = segBytes + 16;
		firstTrans = firstRot + seg[0];
		firstScale = firstTrans + seg[1];
		firstScalar = firstScale + seg[2];
		maskBase = firstScalar + seg[3];
		uint32_t maskBytes = ((segLen * (hdr->m_animRotCount + hdr->m_animTransCount +
						 hdr->m_animScaleCount + hdr->m_animScalarCount)) + 7u) >> 3;
		midRot = maskBase + maskBytes;
		midTrans = midRot + seg[4];
		midScale = midTrans + seg[5];
		uintptr_t midScalarAddr = (reinterpret_cast<uintptr_t>(midScale + seg[6]) + 3u) & ~3u;
		midScalar = reinterpret_cast<const uint8_t *>(midScalarAddr);
		uintptr_t lastHdrAddr = (reinterpret_cast<uintptr_t>(midScalar + seg[7]) + 15u) & ~15u;
		const uint16_t *lastHdr = reinterpret_cast<const uint16_t *>(lastHdrAddr);
		lastRot = reinterpret_cast<const uint8_t *>(lastHdr + 8);
		lastTrans = lastRot + lastHdr[0];
		lastScale = lastTrans + lastHdr[1];
		lastScalar = lastScale + lastHdr[2];
	}

	const uint8_t *idxBase = chBase + 0x60;
	const uint16_t *constRotIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 16u * ((hdr->m_constRotCount + 7u) >> 3);
	const uint16_t *constTransIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_constTransCount + 3u) >> 2);
	const uint16_t *constScaleIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_constScaleCount + 3u) >> 2);
	const uint16_t *constScalarIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_constScalarCount + 3u) >> 2);
	const uint16_t *animRotIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_animRotCount + 3u) >> 2);
	const uint16_t *animTransIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_animTransCount + 3u) >> 2);
	const uint16_t *animScaleIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_animScaleCount + 3u) >> 2);
	const uint16_t *animScalarIdx = reinterpret_cast<const uint16_t *>(idxBase);

	uint32_t transMaskBit = hdr->m_animRotCount * segLen;
	uint32_t scaleMaskBit = transMaskBit + hdr->m_animTransCount * segLen;
	uint32_t scalarMaskBit = scaleMaskBit + hdr->m_animScaleCount * segLen;

	if ((hdr->m_flags & 1u) != 0) {
		if (poseBase != NULL) {
			if (hdr->m_constRotCount != 0)
				wpAnimDecodePackedConstQuat(hdr->m_constRotCount, constRotData,
							    constRotIdx, fmtCursor, poseBase);
			if (hdr->m_animRotCount != 0)
				wpAnimDecodePackedAnimQuat(hdr->m_animRotCount, animRotIdx,
							   fmtCursor + 1, firstRot, midRot, lastRot,
							   maskBase, segLen, segFrame, poseBase);
		}
		fmtCursor += hdr->m_animRotCount + 1u;
	} else if (poseBase != NULL) {
		if (hdr->m_constRotCount != 0)
			wpAnimDecodeConstQuat(hdr->m_constRotCount, constRotData, constRotIdx, poseBase);
		if (hdr->m_animRotCount != 0)
			wpAnimDecodeAnimQuat(hdr->m_animRotCount, animRotIdx, firstRot, midRot,
					     lastRot, maskBase, segLen, segFrame, poseBase);
	}

	if ((hdr->m_flags & 2u) != 0) {
		if (poseBase != NULL) {
			if (hdr->m_constTransCount != 0)
				wpAnimDecodePackedConstVec3(hdr->m_constTransCount, constTransData,
							    constTransIdx, fmtCursor, poseBase + 16);
			if (hdr->m_animTransCount != 0)
				wpAnimDecodePackedAnimVec3(hdr->m_animTransCount, animTransIdx,
							   fmtCursor + 1, firstTrans, midTrans, lastTrans,
							   maskBase, transMaskBit, segLen, segFrame, poseBase + 16);
		}
		fmtCursor += hdr->m_animTransCount + 1u;
	} else if (poseBase != NULL) {
		if (hdr->m_constTransCount != 0)
			wpAnimDecodeConstVec3(hdr->m_constTransCount,
					      reinterpret_cast<const float *>(constTransData),
					      constTransIdx, poseBase + 16);
		if (hdr->m_animTransCount != 0)
			wpAnimDecodeAnimVec3(hdr->m_animTransCount, animTransIdx,
					     reinterpret_cast<const float *>(firstTrans),
					     reinterpret_cast<const float *>(midTrans),
					     reinterpret_cast<const float *>(lastTrans),
					     maskBase, transMaskBit, segLen, segFrame, poseBase + 16);
	}

	if ((hdr->m_flags & 4u) != 0) {
		if (poseBase != NULL) {
			if (hdr->m_constScaleCount != 0)
				wpAnimDecodePackedConstVec3(hdr->m_constScaleCount, constScaleData,
							    constScaleIdx, fmtCursor, poseBase + 32);
			if (hdr->m_animScaleCount != 0)
				wpAnimDecodePackedAnimVec3(hdr->m_animScaleCount, animScaleIdx,
							   fmtCursor + 1, firstScale, midScale, lastScale,
							   maskBase, scaleMaskBit, segLen, segFrame, poseBase + 32);
		}
		fmtCursor += hdr->m_animScaleCount + 1u;
	} else if (poseBase != NULL) {
		if (hdr->m_constScaleCount != 0)
			wpAnimDecodeConstVec3(hdr->m_constScaleCount,
					      reinterpret_cast<const float *>(constScaleData),
					      constScaleIdx, poseBase + 32);
		if (hdr->m_animScaleCount != 0)
			wpAnimDecodeAnimVec3(hdr->m_animScaleCount, animScaleIdx,
					     reinterpret_cast<const float *>(firstScale),
					     reinterpret_cast<const float *>(midScale),
					     reinterpret_cast<const float *>(lastScale),
					     maskBase, scaleMaskBit, segLen, segFrame, poseBase + 32);
	}

	if ((hdr->m_flags & 8u) != 0) {
		if (flagsBase != NULL) {
			if (hdr->m_constScalarCount != 0)
				wpAnimDecodePackedConstScalars(hdr->m_constScalarCount, constScalarData,
							       constScalarIdx, fmtCursor, flagsBase);
			if (hdr->m_animScalarCount != 0)
				wpAnimDecodePackedAnimScalars(hdr->m_animScalarCount, animScalarIdx,
							      fmtCursor + 1, firstScalar, midScalar,
							      lastScalar, maskBase, scalarMaskBit,
							      segLen, segFrame, flagsBase);
		}
	} else if (flagsBase != NULL) {
		if (hdr->m_constScalarCount != 0)
			wpAnimDecodeConstScalars(hdr->m_constScalarCount,
						 reinterpret_cast<const uint32_t *>(constScalarData),
						 constScalarIdx, flagsBase);
		if (hdr->m_animScalarCount != 0)
			wpAnimDecodeAnimScalars(hdr->m_animScalarCount, animScalarIdx,
						reinterpret_cast<const uint32_t *>(firstScalar),
						reinterpret_cast<const uint32_t *>(midScalar),
						reinterpret_cast<const uint32_t *>(lastScalar),
						maskBase, scalarMaskBit, segLen, segFrame, flagsBase);
	}
}
