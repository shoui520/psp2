#ifndef GAIKAI_UTILS_PREDEC_ERC_H
#define GAIKAI_UTILS_PREDEC_ERC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PredecErcSps {
	int chromaFormatIdc;
	int log2MaxFrameNum;
	int log2MaxPocLsb;
	int pocType;
	int heightInMbs;
	int widthInMbs;
} PredecErcSps;

typedef struct PredecErcPps {
	int entropyCodingModeFlag;
	int initQp;
	int weightedPredFlag;
	int deblockingFilterControlPresentFlag;
} PredecErcPps;

typedef struct PredecErc {
	PredecErcSps sps;
	PredecErcPps pps;
	uint8_t *cachedSkipFrame;
	int cachedSkipFrameSize;
} PredecErc;

PredecErc *predec_erc_init(uint8_t *spsData, uint8_t *ppsData);
void predec_erc_free(PredecErc *erc);
int predec_erc_conceal(PredecErc *erc, uint8_t **packets, int *packetSizes, int *mbCounts, int packetCount);
int predec_erc_get_log2_max_frame_num(const PredecErc *erc);
int predec_erc_get_frame_num(const PredecErc *erc, uint8_t *packet, int *outNalUnitType);
int predec_erc_conceal_frame(PredecErc *erc, int frameNum, uint8_t **outPacket, int *outSize, int *outMbCount, int isNonRef);

#ifdef __cplusplus
}
#endif

#endif
