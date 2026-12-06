/*
 * atrac.h: the ATRAC library's error codes, constants, records and functions, under Sony's names
 * and with Sony's definitions (SDK Release 03.570.011, target/include/atrac.h).
 * libatrac (SceAtrac) defines the functions.
 */
#ifndef _SCE_ATRAC_ATRAC_H
#define _SCE_ATRAC_ATRAC_H

#include <scetypes.h>
#include <audiodec.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Error definition */
#define SCE_ATRAC_ERROR_INVALID_POINTER			(-2140995584)	/* 0x80630000 */
#define SCE_ATRAC_ERROR_INVALID_SIZE			(-2140995583)	/* 0x80630001 */
#define SCE_ATRAC_ERROR_INVALID_WORD_LENGTH		(-2140995582)	/* 0x80630002 */
#define SCE_ATRAC_ERROR_INVALID_TYPE			(-2140995581)	/* 0x80630003 */
#define SCE_ATRAC_ERROR_INVALID_TOTAL_CH		(-2140995580)	/* 0x80630004 */
#define SCE_ATRAC_ERROR_INVALID_ALIGNMENT		(-2140995579)	/* 0x80630005 */
#define SCE_ATRAC_ERROR_ALREADY_CREATED			(-2140995578)	/* 0x80630006 */
#define SCE_ATRAC_ERROR_NOT_CREATED			(-2140995577)	/* 0x80630007 */
#define SCE_ATRAC_ERROR_SHORTAGE_OF_CH			(-2140995576)	/* 0x80630008 */
#define SCE_ATRAC_ERROR_UNSUPPORTED_DATA		(-2140995575)	/* 0x80630009 */
#define SCE_ATRAC_ERROR_INVALID_DATA			(-2140995574)	/* 0x8063000A */
#define SCE_ATRAC_ERROR_READ_SIZE_IS_TOO_SMALL		(-2140995573)	/* 0x8063000B */
#define SCE_ATRAC_ERROR_INVALID_HANDLE			(-2140995572)	/* 0x8063000C */
#define SCE_ATRAC_ERROR_READ_SIZE_OVER_BUFFER		(-2140995571)	/* 0x8063000D */
#define SCE_ATRAC_ERROR_MAIN_BUFFER_SIZE_IS_TOO_SMALL	(-2140995570)	/* 0x8063000E */
#define SCE_ATRAC_ERROR_SUB_BUFFER_SIZE_IS_TOO_SMALL	(-2140995569)	/* 0x8063000F */
#define SCE_ATRAC_ERROR_DATA_SHORTAGE_IN_BUFFER		(-2140995568)	/* 0x80630010 */
#define SCE_ATRAC_ERROR_ALL_DATA_WAS_DECODED		(-2140995567)	/* 0x80630011 */
#define SCE_ATRAC_ERROR_INVALID_MAX_OUTPUT_SAMPLES	(-2140995566)	/* 0x80630012 */
#define SCE_ATRAC_ERROR_ADDED_DATA_IS_TOO_BIG		(-2140995565)	/* 0x80630013 */
#define SCE_ATRAC_ERROR_NEED_SUB_BUFFER			(-2140995564)	/* 0x80630014 */
#define SCE_ATRAC_ERROR_INVALID_SAMPLE			(-2140995563)	/* 0x80630015 */
#define SCE_ATRAC_ERROR_NO_NEED_SUB_BUFFER		(-2140995562)	/* 0x80630016 */
#define SCE_ATRAC_ERROR_INVALID_LOOP_STATUS		(-2140995561)	/* 0x80630017 */
#define SCE_ATRAC_ERROR_REMAIN_VALID_HANDLE		(-2140995560)	/* 0x80630018 */
#define SCE_ATRAC_ERROR_INVALID_LOOP_NUM		(-2140995536)	/* 0x80630030 */

#define SCE_ATRAC_ALIGNMENT_SIZE	(SCE_AUDIODEC_ALIGNMENT_SIZE)
#define SCE_ATRAC_ROUND_UP(size) \
	((size + SCE_ATRAC_ALIGNMENT_SIZE - 1) & ~(SCE_ATRAC_ALIGNMENT_SIZE - 1))

#define SCE_ATRAC_TYPE_AT9			(0x2003U)
#define SCE_ATRAC_AT9_MAX_TOTAL_CH		(SCE_AUDIODEC_AT9_MAX_CH_IN_LIBRARY)
#define SCE_ATRAC_WORD_LENGTH_16BITS		(SCE_AUDIODEC_WORD_LENGTH_16BITS)
#define SCE_ATRAC_AT9_MAX_CH_IN_DECODER		(SCE_AUDIODEC_AT9_MAX_CH_IN_DECODER)
#define SCE_ATRAC_AT9_MAX_FRAME_SAMPLES		(SCE_AUDIODEC_AT9_MAX_SAMPLES)
#define SCE_ATRAC_MAX_OUTPUT_SAMPLES		(2048)
#define SCE_ATRAC_AT9_MAX_OUTPUT_FRAMES		(8)
#define SCE_ATRAC_AT9_MIN_LOOP_SAMPLES		(3072)
#define SCE_ATRAC_INFINITE_LOOP_NUM		(-1)
#define SCE_ATRAC_INFINITE_SAMPLES		(-1)

#define SCE_ATRAC_DECODER_STATUS_ALL_DATA_WAS_DECODED		(0x00000001)
#define SCE_ATRAC_DECODER_STATUS_ALL_DATA_IS_ON_MEMORY		(0x00000002)
#define SCE_ATRAC_DECODER_STATUS_NONLOOP_PART_IS_ON_MEMORY	(0x00000004)
#define SCE_ATRAC_DECODER_STATUS_LOOP_PART_IS_ON_MEMORY		(0x00000008)

#define SCE_ATRAC_LOOP_STATUS_RESETABLE_PART		(0x00000001)
#define SCE_ATRAC_LOOP_STATUS_NON_RESETABLE_PART	(0x00000000)

typedef struct {
	SceUInt32 size;
	SceUInt32 wordLength;
	SceUInt32 totalCh;
} SceAtracDecoderGroup;

typedef struct {
	SceUInt32 size;
	SceUInt32 atracType;
	SceUInt32 channel;
	SceUInt32 samplingRate;
	SceInt32 endSample;
	SceInt32 loopStartSample;
	SceInt32 loopEndSample;
	SceUInt32 bitRate;
	SceUInt32 fixedEncBlockSize;
	SceUInt32 fixedEncBlockSample;
	SceUInt32 frameSample;
	SceUInt32 loopBlockOffset;
	SceUInt32 loopBlockSize;
} SceAtracContentInfo;

typedef struct {
	SceUInt32 size;
	SceUChar8 *pWritePosition;
	SceUInt32 readPosition;
	SceUInt32 writableSize;
} SceAtracStreamInfo;

SceInt32 sceAtracQueryDecoderGroupMemSize(SceUInt32 atracType,
	const SceAtracDecoderGroup *pDecoderGroup);
SceInt32 sceAtracCreateDecoderGroup(SceUInt32 atracType, const SceAtracDecoderGroup *pDecoderGroup,
	void *pvWorkMem, SceInt32 initAudiodecFlag);
SceInt32 sceAtracDeleteDecoderGroup(SceUInt32 atracType, SceInt32 termAudiodecFlag);
SceInt32 sceAtracGetDecoderGroupInfo(SceUInt32 atracType, SceAtracDecoderGroup *pCreatedDecoder,
	SceAtracDecoderGroup *pAvailableDecoder);
SceInt32 sceAtracSetDataAndAcquireHandle(SceUChar8 *pucBuffer, SceUInt32 uiReadSize,
	SceUInt32 uiBufferSize);
SceInt32 sceAtracReleaseHandle(SceInt32 atracHandle);
SceInt32 sceAtracDecode(SceInt32 atracHandle, void *pOutputBuffer, SceUInt32 *pOutputSamples,
	SceUInt32 *pDecoderStatus);
SceInt32 sceAtracGetStreamInfo(SceInt32 atracHandle, SceAtracStreamInfo *pStreamInfo);
SceInt32 sceAtracAddStreamData(SceInt32 atracHandle, SceUInt32 addSize);
SceInt32 sceAtracIsSubBufferNeeded(SceInt32 atracHandle);
SceInt32 sceAtracGetSubBufferInfo(SceInt32 atracHandle, SceUInt32 *pReadPosition,
	SceUInt32 *pMinSubBufferSize, SceUInt32 *pDataSize);
SceInt32 sceAtracSetSubBuffer(SceInt32 atracHandle, SceUChar8 *pSubBuffer, SceUInt32 subBufferSize);
SceInt32 sceAtracSetLoopNum(SceInt32 atracHandle, SceInt32 loopNum);
SceInt32 sceAtracSetOutputSamples(SceInt32 atracHandle, SceUInt32 outputSamples);
SceInt32 sceAtracResetNextOutputPosition(SceInt32 atracHandle, SceUInt32 resetSample);
SceInt32 sceAtracGetContentInfo(SceInt32 atracHandle, SceAtracContentInfo *pContentInfo);
SceInt32 sceAtracGetLoopInfo(SceInt32 atracHandle, SceInt32 *pLoopNum, SceUInt32 *pLoopStatus);
SceInt32 sceAtracGetOutputSamples(SceInt32 atracHandle, SceUInt32 *pOutputSamples);
SceInt32 sceAtracGetNextOutputPosition(SceInt32 atracHandle, SceUInt32 *pNextOutputSample);
SceInt32 sceAtracGetRemainSamples(SceInt32 atracHandle, SceLong64 *pRemainSamples);
SceInt32 sceAtracGetOutputableSamples(SceInt32 atracHandle, SceLong64 *pOutputableSamples);
SceInt32 sceAtracGetDecoderStatus(SceInt32 atracHandle, SceUInt32 *pDecoderStatus);
SceInt32 sceAtracGetVacantSize(SceInt32 atracHandle, SceUInt32 *pVacantSize);
SceInt32 sceAtracGetInternalError(SceInt32 atracHandle, SceInt32 *pInternalError);

#ifdef __cplusplus
}
#endif

#endif /* _SCE_ATRAC_ATRAC_H */
