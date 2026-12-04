#include "../../../../../naac_internal.h"

/* Write ISO/IEC 13818-7 TNS bitstream syntax (tns_data) for long or short window */
void naacWriteTnsBitstream(NaacBitBuffer *bb, const NaacTnsData *tns, int32_t blockType, int32_t maxSfb)
{
	if (bb == NULL || tns == NULL || tns->tnsActive == 0 || tns->filterOrder <= 0)
		return;

	int32_t isShort = (blockType == NAAC_SHORT_WINDOW) ? 1 : 0;
	int32_t numWindows = (isShort != 0) ? 8 : 1;
	int32_t filtBits = (isShort != 0) ? 1 : 2;
	int32_t lenBits = (isShort != 0) ? 4 : 6;
	int32_t orderBits = (isShort != 0) ? 3 : 5;
	int32_t order = tns->filterOrder;
	if (isShort != 0 && order > 7)
		order = 7;
	if (order > NAAC_MAX_TNS_ORDER)
		order = NAAC_MAX_TNS_ORDER;

	for (int32_t w = 0; w < numWindows; w++) {
		int32_t nFilt = (w == 0) ? tns->numFilters : 0;
		if (isShort != 0 && nFilt > 1)
			nFilt = 1;
		if (nFilt > 3)
			nFilt = 3;
		naacBitBufWrite(bb, (uint32_t)nFilt, filtBits);
		if (nFilt == 0)
			continue;

		/* coef_res = 1 (4-bit coefficients) */
		int32_t coefRes = 1;
		naacBitBufWrite(bb, (uint32_t)coefRes, 1);

		for (int32_t f = 0; f < nFilt; f++) {
			int32_t bandLen = (maxSfb > 0) ? (maxSfb >> 1) : 4;
			if (bandLen < 1)
				bandLen = 1;
			naacBitBufWrite(bb, (uint32_t)bandLen, lenBits);
			naacBitBufWrite(bb, (uint32_t)order, orderBits);
			if (order == 0)
				continue;

			naacBitBufWrite(bb, (uint32_t)(tns->direction & 1), 1);

			/* Check if all quantized coefficients fit in 3 bits for coef_compress = 1 */
			int32_t canCompress = 1;
			for (int32_t i = 0; i < order; i++) {
				int32_t qVal = tns->quantCoeffs[i];
				if (qVal < -4 || qVal > 3) {
					canCompress = 0;
					break;
				}
			}
			naacBitBufWrite(bb, (uint32_t)canCompress, 1);

			int32_t coeffWidth = (coefRes + 3) - canCompress;
			uint32_t coeffMask = (1U << coeffWidth) - 1U;
			for (int32_t i = 0; i < order; i++) {
				uint32_t encVal = (uint32_t)tns->quantCoeffs[i] & coeffMask;
				naacBitBufWrite(bb, encVal, coeffWidth);
			}
		}
	}
}

/* Write ISO/IEC 13818-7 Data Stream Element (DSE) for comment or ancillary metadata */
void naacWriteDataStreamElement(NaacBitBuffer *bb, int32_t tag, const uint8_t *payload, int32_t length)
{
	if (bb == NULL || payload == NULL || length <= 0)
		return;
	if (length > 510)
		length = 510;

	naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_DSE, 3);
	naacBitBufWrite(bb, (uint32_t)(tag & 0xF), 4);
	naacBitBufWrite(bb, 1U, 1); /* data_byte_align_flag */
	if (length < 255) {
		naacBitBufWrite(bb, (uint32_t)length, 8);
	} else {
		naacBitBufWrite(bb, 255U, 8);
		naacBitBufWrite(bb, (uint32_t)(length - 255), 8);
	}
	byteAlignment(bb);
	for (int32_t i = 0; i < length; i++)
		naacBitBufWrite(bb, (uint32_t)payload[i], 8);
}

/* Write ISO/IEC 13818-7 ADIF file header with embedded Program Config Element */
int32_t naacWriteAdifHeader(NaacBitBuffer *bb, const NaacFrameInfo *frameInfo,
                            const NaacChannelMap *map, const char *comment)
{
	if (bb == NULL || frameInfo == NULL || map == NULL)
		return NAAC_ERR_INVALID_PARAM;

	/* "ADIF" 32-bit magic */
	naacBitBufWrite(bb, 0x41444946U, 32);
	naacBitBufWrite(bb, 0U, 1); /* copyright_id_present */
	naacBitBufWrite(bb, 0U, 1); /* original_copy */
	naacBitBufWrite(bb, 0U, 1); /* home */
	naacBitBufWrite(bb, 0U, 1); /* bitstream_type (CBR) */
	naacBitBufWrite(bb, (uint32_t)(frameInfo->bitRate & 0x7FFFFF), 23);
	naacBitBufWrite(bb, 0U, 4); /* num_program_config_elements - 1 */
	naacBitBufWrite(bb, 0xFFFFFU, 20); /* adif_buffer_fullness */

	/* Write embedded PCE syntax directly */
	naacBitBufWrite(bb, 0U, 4); /* element_instance_tag */
	naacBitBufWrite(bb, (uint32_t)((frameInfo->audioObjectType - 1) & 3), 2);
	naacBitBufWrite(bb, (uint32_t)(frameInfo->sampleRateIndex & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numFrontElements & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numSideElements & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numBackElements & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numLfeElements & 3), 2);
	naacBitBufWrite(bb, 0U, 3); /* num_assoc_data_elements */
	naacBitBufWrite(bb, 0U, 4); /* num_valid_cc_elements */
	naacBitBufWrite(bb, 0U, 1); /* mono_mixdown_present */
	naacBitBufWrite(bb, 0U, 1); /* stereo_mixdown_present */
	naacBitBufWrite(bb, 0U, 1); /* matrix_mixdown_idx_present */

	for (int32_t e = 0; e < map->numElements; e++) {
		const NaacChannelElement *elem = &map->elements[e];
		if (elem->elementType == NAAC_ELEM_LFE) {
			naacBitBufWrite(bb, (uint32_t)(elem->instanceTag & 0xF), 4);
		} else if (elem->elementType == NAAC_ELEM_SCE || elem->elementType == NAAC_ELEM_CPE) {
			naacBitBufWrite(bb, (elem->elementType == NAAC_ELEM_CPE) ? 1U : 0U, 1);
			naacBitBufWrite(bb, (uint32_t)(elem->instanceTag & 0xF), 4);
		}
	}
	byteAlignment(bb);

	const char *text = (comment != NULL) ? comment : NAAC_DEFAULT_COMMENT;
	int32_t len = 0;
	while (text[len] != '\0' && len < 255)
		len++;
	naacBitBufWrite(bb, (uint32_t)len, 8);
	for (int32_t i = 0; i < len; i++)
		naacBitBufWrite(bb, (uint32_t)(uint8_t)text[i], 8);
	return NAAC_OK;
}

/* Write ISO/IEC 14496-3 LOAS/LATM AudioSyncStream framing around raw AAC payload */
int32_t naacWriteLoasLatmFrame(NaacBitBuffer *bb, const NaacCoreInfo *info,
                               const uint8_t *rawPayload, int32_t rawBytes, int32_t sendMuxConfig)
{
	if (bb == NULL || info == NULL || rawPayload == NULL || rawBytes < 0)
		return NAAC_ERR_INVALID_PARAM;

	uint8_t muxTmp[8192];
	NaacBitBuffer muxBb;
	naacBitBufInit(&muxBb, muxTmp, (int32_t)sizeof(muxTmp));

	/* AudioMuxElement */
	naacBitBufWrite(&muxBb, (sendMuxConfig != 0) ? 0U : 1U, 1); /* useSameStreamMux */
	if (sendMuxConfig != 0)
		naacWriteStreamMuxConfig(&muxBb, info, NULL);

	/* PayloadLengthInfo (escape 255 bytes per segment) */
	int32_t rem = rawBytes;
	while (rem >= 255) {
		naacBitBufWrite(&muxBb, 255U, 8);
		rem -= 255;
	}
	naacBitBufWrite(&muxBb, (uint32_t)rem, 8);

	/* PayloadMux */
	for (int32_t i = 0; i < rawBytes; i++)
		naacBitBufWrite(&muxBb, (uint32_t)rawPayload[i], 8);
	byteAlignment(&muxBb);

	int32_t muxBytes = (naacBitBufGetBitCount(&muxBb) + 7) >> 3;
	if (muxBytes > 8191)
		return NAAC_ERR_INTERNAL;

	/* LOAS AudioSyncStream: 11-bit syncword 0x2B7 + 13-bit audioMuxLengthBytes */
	naacBitBufWrite(bb, 0x2B7U, 11);
	naacBitBufWrite(bb, (uint32_t)muxBytes, 13);
	for (int32_t i = 0; i < muxBytes; i++)
		naacBitBufWrite(bb, (uint32_t)muxTmp[i], 8);
	return NAAC_OK;
}

/* Write ISO/IEC 13818-7 Coupling Channel Element gain lists and Huffman-coded gains */
void naacWriteCceGainLists(NaacBitBuffer *bb, const NaacCodChannel *chan, int32_t numTargets)
{
	if (bb == NULL || chan == NULL || numTargets <= 0)
		return;
	if (numTargets > 7)
		numTargets = 7;

	naacBitBufWrite(bb, 0U, 1); /* ind_sw_cce_flag */
	naacBitBufWrite(bb, (uint32_t)(numTargets - 1), 3);
	for (int32_t c = 0; c < numTargets; c++) {
		naacBitBufWrite(bb, 0U, 1); /* cc_target_is_cpe */
		naacBitBufWrite(bb, (uint32_t)(c & 0xF), 4); /* cc_target_tag_select */
	}
	naacBitBufWrite(bb, 0U, 2); /* cc_domain (before TNS) */
	naacBitBufWrite(bb, 0U, 1); /* gain_element_sign */
	naacBitBufWrite(bb, 0U, 2); /* gain_element_scale */

	/* Encode differential coupling gain entries via scalefactor Huffman codebook */
	for (int32_t c = 1; c < numTargets; c++) {
		naacBitBufWrite(bb, 1U, 1); /* common_gain_element_present */
		int32_t sfDiff = 60; /* zero delta */
		naacBitBufWrite(bb, g_naacHcbSfCode[sfDiff], (int32_t)g_naacHcbSfLen[sfDiff]);
	}
}
