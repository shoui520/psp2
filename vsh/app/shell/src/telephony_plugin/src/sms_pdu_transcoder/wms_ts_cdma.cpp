/*
 * wms_ts_cdma.cpp: Qualcomm AMSS WMS 3GPP2 C.S0015 CDMA bearer-data encoder/decoder.
 * 3.650.011-CEX: 0x813F0C98..0x813F0DDE, 0x813F0DE0..0x813F2A9F.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include "tel_sms_pdu_transcoder.h"

namespace telephony {

SceUInt8 wmsTsEncodeRelativeValidity(const WmsTimestamp *ts);
void wmsTsDecodeRelativeValidity(SceUInt8 rel, WmsTimestamp *outTs);
int wmsTsCalcUdhHeaderSize(const WmsUdhHeader *hdr);
int wmsTsEncodeUdhHeaders(SceUInt8 count, const WmsUdhHeader *headers, SceUInt8 *outBytes);
int wmsTsDecodeUdhHeaders(SceUInt8 udhLen, const SceUInt8 *bytes,
			  SceUInt8 *outCount, WmsUdhHeader *outHeaders);

namespace {

static SceUInt8 s_is91EpBuf[WMS_MAX_CDMA_USER_DATA];
static SceUInt8 s_is91EpLen = 0;
static SceUInt8 s_is91EpNumChars = 0;
static SceUInt8 s_cdmaUdhBuf[268];

static __attribute__((noinline)) int calcCdmaUdhTotalSize(SceUInt8 count, const WmsUdhHeader *headers)
{
	if (count == 0 || headers == NULL) {
		return 0;
	}
	int total = 1;
	for (int i = 0; i < count && i < WMS_MAX_UDH_HEADERS; ++i) {
		total += wmsTsCalcUdhHeaderSize(&headers[i]);
	}
	return total;
}

/* Encode IS-91EP user data into s_is91EpBuf (0x813F0C98) */
static __attribute__((noinline)) int encodeIs91Ep(const WmsCdmaBearerData *cdma)
{
	if (cdma == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int pos = 2;
	switch (cdma->userData.is91epType) {
	case WMS_IS91EP_VOICE_MAIL: {
		SceUInt8 tens = (SceUInt8)(cdma->numMessages / 10);
		s_is91EpBuf[0] = tens;
		s_is91EpBuf[1] = (SceUInt8)(cdma->numMessages % 10);
		if (tens > 9) {
			return WMS_ERR_INVALID_FORMAT;
		}
		if ((cdma->mask & 0x100u) != 0) {
			s_is91EpBuf[2] = (cdma->priority != 0) ? 1 : 0;
			pos = 3;
		}
		for (int i = 0; i < cdma->userData.numCharacters; ++i) {
			s_is91EpBuf[pos + i] = (SceUInt8)(cdma->userData.bytes[i] - 32);
		}
		s_is91EpLen = (SceUInt8)(cdma->userData.numCharacters + pos);
		s_is91EpNumChars = s_is91EpLen;
		return WMS_OK;
	}
	case WMS_IS91EP_SHORT_MESSAGE_FULL:
	case WMS_IS91EP_SHORT_MESSAGE:
		s_is91EpNumChars = cdma->userData.numCharacters;
		for (int i = 0; i < cdma->userData.numCharacters; ++i) {
			s_is91EpBuf[i] = (SceUInt8)(cdma->userData.bytes[i] - 32);
		}
		s_is91EpLen = cdma->userData.numCharacters;
		return WMS_OK;
	case WMS_IS91EP_CLI_ORDER:
		for (int i = 0; i < cdma->callback.digitCount; ++i) {
			s_is91EpBuf[i] = cdma->callback.digits[i];
		}
		s_is91EpNumChars = cdma->callback.digitCount;
		s_is91EpLen = cdma->callback.digitCount;
		return WMS_OK;
	default:
		return WMS_ERR_INVALID_FORMAT;
	}
}

static void writeTimestamp6(const WmsTimestamp *ts, SceUInt8 *dst)
{
	dst[0] = ts->year;
	dst[1] = ts->month;
	dst[2] = ts->day;
	dst[3] = ts->hour;
	dst[4] = ts->minute;
	dst[5] = ts->second;
}

static void readTimestamp6(const SceUInt8 *src, WmsTimestamp *ts)
{
	ts->year = src[0];
	ts->month = src[1];
	ts->day = src[2];
	ts->hour = src[3];
	ts->minute = src[4];
	ts->second = src[5];
}

/* Encode CDMA bearer data (0x813F0DE0) */
static int encodeCdmaBearerData(const WmsCdmaBearerData *cdma, WmsRawTsData *outRaw)
{
	if (cdma == NULL || outRaw == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	int extraPadBits = 0;
	outRaw->format = WMS_FORMAT_CDMA;
	SceUInt8 *buf = outRaw->bytes;
	int pos = 0;

	if ((cdma->mask & 0x01u) != 0) {
		buf[pos] = 0;
		buf[pos + 1] = 3;
		wmsBitPackByte((SceUInt8)cdma->messageId.type, buf, 16, 4);
		wmsBitPackWord((SceUInt16)cdma->messageId.idNumber, buf, 20, 16);
		wmsBitPackByte(cdma->messageId.udhPresent ? 1 : 0, buf, 36, 1);
		wmsBitPackByte(0, buf, 37, 3);
		pos = 5;
	}

	if ((cdma->mask & 0x02u) != 0 ||
	    (cdma->userData.encoding == WMS_CDMA_ENC_IS91EP &&
	     cdma->userData.is91epType == WMS_IS91EP_CLI_ORDER)) {
		int idPos = pos;
		int lenPos = pos + 1;
		int bodyStart = pos + 2;
		buf[idPos] = 1;
		SceUInt16 bitPos = (SceUInt16)(bodyStart * 8);
		wmsBitPackByte((SceUInt8)cdma->userData.encoding, buf, bitPos, 5);
		bitPos = (SceUInt16)(bitPos + 5);
		SceUInt16 charBits = 8;

		if (cdma->userData.encoding == WMS_CDMA_ENC_IS91EP) {
			if (cdma->userData.numCharacters != cdma->userData.dataLength) {
				return WMS_ERR_INVALID_USER_DATA_SIZE;
			}
			wmsBitPackByte((SceUInt8)cdma->userData.is91epType, buf, bitPos, 8);
			bitPos = (SceUInt16)(bitPos + 8);
			charBits = (cdma->userData.is91epType == WMS_IS91EP_CLI_ORDER) ? 4 : 6;
			err = encodeIs91Ep(cdma);
			if (err != WMS_OK) {
				return err;
			}
		}

		int byteCount = 0;
		if (cdma->messageId.udhPresent) {
			sce_paf_memset(s_cdmaUdhBuf, 0, 255);
			int udhLen = 0;
			if (calcCdmaUdhTotalSize(cdma->userData.headerCount,
						 cdma->userData.headers) > WMS_MAX_CDMA_USER_DATA) {
				err = WMS_ERR_INVALID_USER_DATA_SIZE;
			} else {
				udhLen = wmsTsEncodeUdhHeaders(cdma->userData.headerCount,
							       cdma->userData.headers,
							       s_cdmaUdhBuf);
			}
			int udhBytes = udhLen + 1;
			SceUInt16 shiftBits = 0;
			SceUInt8 numFields;
			int enc = cdma->userData.encoding;
			if (enc == WMS_CDMA_ENC_GSM7 || enc == WMS_CDMA_ENC_ASCII ||
			    enc == WMS_CDMA_ENC_IA5) {
				int bits = udhLen * 8 + 8;
				shiftBits = (SceUInt16)(bits % 7);
				if (shiftBits != 0) {
					shiftBits = (SceUInt16)(7 - shiftBits);
				}
				numFields = (SceUInt8)((7 * cdma->userData.numCharacters + bits + shiftBits) / 7);
			} else if (enc == WMS_CDMA_ENC_UNICODE) {
				if ((udhBytes % 2) != 0) {
					shiftBits = 8;
				}
				numFields = (SceUInt8)((8 * udhLen + 16 * cdma->userData.numCharacters +
							shiftBits + 8) >> 4);
			} else {
				numFields = (SceUInt8)(udhLen + cdma->userData.numCharacters + 1);
			}
			wmsBitPackByte(numFields, buf, bitPos, 8);
			if (enc == WMS_CDMA_ENC_GSM7) {
				byteCount = (SceUInt8)(udhBytes +
						       wmsTsPackGsm7(cdma->userData.bytes,
								     cdma->userData.numCharacters,
								     shiftBits,
								     (SceUInt16)(255 - (udhBytes + (bitPos >> 3))),
								     s_cdmaUdhBuf + udhBytes));
				extraPadBits = 3;
			} else if (enc == WMS_CDMA_ENC_ASCII || enc == WMS_CDMA_ENC_IA5) {
				SceUInt16 udBitPos = (SceUInt16)(shiftBits + 8 * udhBytes);
				for (int i = 0; i < cdma->userData.dataLength; ++i) {
					wmsBitPackByte(cdma->userData.bytes[i], s_cdmaUdhBuf,
						       (SceUInt16)(udBitPos + i * charBits), charBits);
				}
				byteCount = (SceUInt8)(udhBytes + cdma->userData.dataLength);
			} else if (enc == WMS_CDMA_ENC_UNICODE) {
				int padBytes = shiftBits >> 3;
				sce_paf_memcpy(s_cdmaUdhBuf + udhLen + 1 + padBytes,
					       cdma->userData.bytes, cdma->userData.dataLength);
				byteCount = (SceUInt8)(cdma->userData.dataLength + udhLen + padBytes + 1);
			} else {
				sce_paf_memcpy(s_cdmaUdhBuf + udhLen + 1,
					       cdma->userData.bytes, cdma->userData.dataLength);
				byteCount = (SceUInt8)(cdma->userData.dataLength + udhLen + 1);
			}
		} else {
			SceUInt8 numFields = (cdma->userData.encoding == WMS_CDMA_ENC_IS91EP)
						     ? s_is91EpNumChars
						     : cdma->userData.numCharacters;
			wmsBitPackByte(numFields, buf, bitPos, 8);
		}
		bitPos = (SceUInt16)(bitPos + 8);

		if (cdma->userData.encoding == WMS_CDMA_ENC_IS91EP) {
			byteCount = s_is91EpLen;
		} else if (!cdma->messageId.udhPresent) {
			if (cdma->userData.encoding == WMS_CDMA_ENC_GSM7) {
				byteCount = (SceUInt8)wmsTsPackGsm7(
					cdma->userData.bytes, cdma->userData.numCharacters,
					0, (SceUInt16)(255 - (bitPos >> 3)), s_cdmaUdhBuf);
			} else {
				byteCount = cdma->userData.dataLength;
			}
		}

		for (int i = 0; i < byteCount; ++i) {
			if (i >= WMS_MAX_CDMA_USER_DATA) {
				return WMS_ERR_INVALID_USER_DATA_SIZE;
			}
			SceUInt8 val;
			if (!cdma->messageId.udhPresent) {
				if (cdma->userData.encoding == WMS_CDMA_ENC_IS91EP) {
					val = s_is91EpBuf[i];
				} else if (cdma->userData.encoding == WMS_CDMA_ENC_GSM7) {
					val = s_cdmaUdhBuf[i];
				} else {
					val = cdma->userData.bytes[i];
				}
			} else {
				val = s_cdmaUdhBuf[i];
			}
			wmsBitPackByte(val, buf, bitPos, charBits);
			bitPos = (SceUInt16)(bitPos + charBits);
		}
		if (err != WMS_OK) {
			return err;
		}

		int finalBits = cdma->messageId.udhPresent
					? (extraPadBits + bitPos)
					: (bitPos - cdma->userData.paddingBits);
		int rem = finalBits % 8;
		if (rem != 0) {
			int pad = 8 - rem;
			wmsBitPackByte(0, buf, (SceUInt16)finalBits, (SceUInt16)pad);
			finalBits += pad;
		}
		int subLen = (finalBits >> 3) - bodyStart;
		buf[lenPos] = (SceUInt8)subLen;
		pos = bodyStart + subLen;
	}

	if ((cdma->mask & 0x04u) != 0) {
		buf[pos++] = 2;
		buf[pos++] = 1;
		buf[pos++] = cdma->userResponseCode;
	}
	if ((cdma->mask & 0x08u) != 0) {
		buf[pos++] = 3;
		buf[pos++] = 6;
		writeTimestamp6(&cdma->mcTime, buf + pos);
		pos += 6;
	}
	if ((cdma->mask & 0x10u) != 0) {
		buf[pos++] = 4;
		buf[pos++] = 6;
		writeTimestamp6(&cdma->validityAbsolute, buf + pos);
		pos += 6;
	}
	if ((cdma->mask & 0x20u) != 0) {
		buf[pos++] = 5;
		buf[pos++] = 1;
		buf[pos++] = wmsTsEncodeRelativeValidity(&cdma->validityRelative);
	}
	if ((cdma->mask & 0x40u) != 0) {
		buf[pos++] = 6;
		buf[pos++] = 6;
		writeTimestamp6(&cdma->deferredAbsolute, buf + pos);
		pos += 6;
	}
	if ((cdma->mask & 0x80u) != 0) {
		buf[pos++] = 7;
		buf[pos++] = 1;
		buf[pos++] = wmsTsEncodeRelativeValidity(&cdma->deferredRelative);
	}
	if ((cdma->mask & 0x100u) != 0 &&
	    !(cdma->userData.encoding == WMS_CDMA_ENC_IS91EP &&
	      cdma->userData.is91epType == WMS_IS91EP_VOICE_MAIL)) {
		buf[pos] = 8;
		buf[pos + 1] = 1;
		wmsBitPackByte((SceUInt8)cdma->priority, buf, (SceUInt16)((pos + 2) * 8), 2);
		wmsBitPackByte(0, buf, (SceUInt16)(pos * 8 + 18), 6);
		pos += 3;
	}
	if ((cdma->mask & 0x200u) != 0) {
		buf[pos] = 9;
		buf[pos + 1] = 1;
		wmsBitPackByte((SceUInt8)cdma->privacy, buf, (SceUInt16)((pos + 2) * 8), 2);
		wmsBitPackByte(0, buf, (SceUInt16)(pos * 8 + 18), 6);
		pos += 3;
	}
	if ((cdma->mask & 0x400u) != 0) {
		buf[pos] = 10;
		buf[pos + 1] = 1;
		buf[pos + 2] = 0;
		SceUInt16 bitPos = (SceUInt16)((pos + 2) * 8);
		wmsBitPackByte(cdma->replyOption.userAckRequested ? 1 : 0, buf, bitPos, 1);
		wmsBitPackByte(cdma->replyOption.deliveryAckRequested ? 1 : 0, buf,
			       (SceUInt16)(bitPos + 1), 1);
		wmsBitPackByte(cdma->replyOption.readAckRequested ? 1 : 0, buf,
			       (SceUInt16)(bitPos + 2), 1);
		pos += 3;
	}
	if ((cdma->mask & 0x800u) != 0 &&
	    !(cdma->userData.encoding == WMS_CDMA_ENC_IS91EP &&
	      cdma->userData.is91epType == WMS_IS91EP_VOICE_MAIL)) {
		buf[pos] = 11;
		buf[pos + 1] = 1;
		SceUInt8 tens = (SceUInt8)(cdma->numMessages / 10);
		wmsBitPackByte(tens, buf + pos + 2, 0, 4);
		wmsBitPackByte((SceUInt8)(cdma->numMessages % 10), buf + pos + 2, 4, 4);
		if (tens > 9) {
			err = WMS_ERR_INVALID_PARM_VALUE;
		}
		pos += 3;
	}
	if (err != WMS_OK) {
		return err;
	}
	if ((cdma->mask & 0x1000u) != 0) {
		buf[pos] = 12;
		if (cdma->alertMode != 0) {
			buf[pos + 1] = 1;
			buf[pos + 2] = 0;
			wmsBitPackByte((SceUInt8)cdma->alertMode, buf, (SceUInt16)((pos + 2) * 8), 2);
			pos += 3;
		} else {
			buf[pos + 1] = 0;
			pos += 2;
		}
	}
	if ((cdma->mask & 0x2000u) != 0) {
		buf[pos++] = 13;
		buf[pos++] = 1;
		buf[pos++] = (SceUInt8)cdma->language;
	}
	if ((cdma->mask & 0x4000u) != 0 &&
	    !(cdma->userData.encoding == WMS_CDMA_ENC_IS91EP &&
	      cdma->userData.is91epType == WMS_IS91EP_CLI_ORDER)) {
		int idPos = pos;
		int startPos = pos + 2;
		buf[idPos] = 14;
		SceUInt16 bitPos = (SceUInt16)(startPos * 8);
		wmsBitPackByte((SceUInt8)cdma->callback.digitMode, buf, bitPos, 1);
		SceUInt16 charBits = 4;
		SceUInt16 numPos = (SceUInt16)(bitPos + 1);
		SceUInt16 digitPos = (SceUInt16)(bitPos + 9);
		if (cdma->callback.digitMode == WMS_DIGIT_MODE_8_BIT) {
			charBits = 8;
			wmsBitPackByte((SceUInt8)cdma->callback.numberType, buf,
				       (SceUInt16)(bitPos + 1), 3);
			wmsBitPackByte((SceUInt8)cdma->callback.numberPlan, buf,
				       (SceUInt16)(bitPos + 4), 4);
			numPos = (SceUInt16)(bitPos + 8);
			digitPos = (SceUInt16)(bitPos + 16);
		}
		wmsBitPackByte(cdma->callback.digitCount, buf, numPos, 8);
		for (int i = 0; i < cdma->callback.digitCount; ++i) {
			wmsBitPackByte(cdma->callback.digits[i], buf, digitPos, charBits);
			digitPos = (SceUInt16)(digitPos + charBits);
		}
		if ((digitPos % 8) != 0) {
			SceUInt16 pad = (SceUInt16)(8 - (digitPos % 8));
			wmsBitPackByte(0, buf, digitPos, pad);
			digitPos = (SceUInt16)(digitPos + pad);
		}
		int subLen = (digitPos >> 3) - startPos;
		buf[idPos + 1] = (SceUInt8)subLen;
		pos = startPos + subLen;
	}
	if ((cdma->mask & 0x8000u) != 0) {
		buf[pos] = 15;
		buf[pos + 1] = 1;
		buf[pos + 2] = 0;
		wmsBitPackByte((SceUInt8)cdma->displayMode, buf, (SceUInt16)((pos + 2) * 8), 2);
		if (cdma->displayMode == 3) {
			wmsBitPackByte((SceUInt8)cdma->deliveryStatus.errorClass, buf,
				       (SceUInt16)((pos + 2) * 8 + 2), 6);
		}
		pos += 3;
	}
	outRaw->length = (SceSize)pos;
	return err;
}

/* Decode IS-91EP analog message (0x813F1B2E) */
static __attribute__((noinline)) int decodeIs91Ep(unsigned int type, SceUInt8 len, const SceUInt8 *bytes,
			WmsCdmaBearerData *outCdma)
{
	if (outCdma == NULL || bytes == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	if (len > WMS_MAX_ADDRESS_DIGITS) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	outCdma->alertMode = 0;
	outCdma->mask = 0x1000u;

	if (type == WMS_IS91EP_CLI_ORDER) {
		outCdma->callback.digitMode = WMS_DIGIT_MODE_4_BIT;
		outCdma->mask = 0x5000u;
		outCdma->callback.digitCount = len;
		for (int i = 0; i < len && i < WMS_MAX_ADDRESS_DIGITS; ++i) {
			outCdma->callback.digits[i] = bytes[i];
		}
		return WMS_OK;
	}
	if (type == WMS_IS91EP_VOICE_MAIL) {
		int start = 2;
		outCdma->mask = 0x1800u;
		outCdma->numMessages = (SceUInt8)((bytes[1] & 0x0F) + 10 * (bytes[0] & 0x0F));
		if (len > 2 && (bytes[2] == 0 || bytes[2] == 1)) {
			outCdma->priority = (bytes[2] == 1) ? 2 : 0;
			outCdma->mask |= 0x100u;
			start = 3;
		}
		if (len > start) {
			outCdma->mask |= 0x02u;
			outCdma->userData.encoding = WMS_CDMA_ENC_IS91EP;
			outCdma->userData.is91epType = WMS_IS91EP_VOICE_MAIL;
			outCdma->userData.numCharacters = (SceUInt8)(len - start);
			outCdma->userData.dataLength = (SceUInt8)(len - start);
			for (int i = start; i < len; ++i) {
				if (i >= WMS_MAX_CDMA_USER_DATA) {
					return WMS_ERR_INVALID_USER_DATA_SIZE;
				}
				outCdma->userData.bytes[i - start] = (SceUInt8)(bytes[i] + 32);
			}
		}
		return WMS_OK;
	}
	if (type == WMS_IS91EP_SHORT_MESSAGE_FULL || type == WMS_IS91EP_SHORT_MESSAGE) {
		outCdma->mask = 0x1002u;
		outCdma->userData.encoding = WMS_CDMA_ENC_IS91EP;
		outCdma->userData.is91epType = WMS_IS91EP_SHORT_MESSAGE;
		outCdma->userData.numCharacters = len;
		outCdma->userData.dataLength = len;
		for (int i = 0; i < len; ++i) {
			if (i >= WMS_MAX_CDMA_USER_DATA) {
				return WMS_ERR_INVALID_USER_DATA_SIZE;
			}
			outCdma->userData.bytes[i] = (SceUInt8)(bytes[i] + 32);
		}
		return WMS_OK;
	}
	return WMS_ERR_INVALID_FORMAT;
}

/* Decode CDMA bearer data (0x813F1C80) */
static int decodeCdmaBearerData(const WmsRawTsData *raw, WmsCdmaBearerData *outCdma)
{
	if (raw == NULL || outCdma == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	SceUInt32 totalLen = (raw->length < 255) ? (SceUInt32)raw->length : 255u;
	outCdma->mask = 0;
	if (raw->length == 0) {
		return WMS_OK;
	}
	if (totalLen < 2) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}

	const SceUInt8 *buf = raw->bytes;
	SceUInt16 pos = 0;
	int err = WMS_OK;

	while (pos < totalLen) {
		if (pos + 2 > totalLen) {
			err = WMS_ERR_INVALID_PARM_SIZE;
			break;
		}
		SceUInt8 subId = buf[pos];
		SceUInt8 subLen = buf[pos + 1];
		pos = (SceUInt16)(pos + 2);
		SceUInt16 subEnd = (SceUInt16)(pos + subLen);
		if (subEnd > totalLen) {
			err = WMS_ERR_INVALID_PARM_SIZE;
			break;
		}
		SceUInt16 bitPos = (SceUInt16)(pos * 8);

		switch (subId) {
		case 0:
			if ((outCdma->mask & 0x01u) == 0) {
				if (subLen < 3) {
					return WMS_ERR_INVALID_PARM_SIZE;
				}
				outCdma->mask |= 0x01u;
				outCdma->messageId.type = wmsBitUnpackByte(buf, bitPos, 4);
				outCdma->messageId.idNumber = wmsBitUnpackWord(buf, (SceUInt16)(bitPos + 4), 16);
				outCdma->messageId.udhPresent = wmsBitUnpackByte(buf, (SceUInt16)(bitPos + 20), 1) != 0;
			}
			break;
		case 1:
			if ((outCdma->mask & 0x02u) == 0) {
				outCdma->mask |= 0x02u;
				int enc = wmsBitUnpackByte(buf, bitPos, 5);
				outCdma->userData.encoding = enc;
				SceUInt16 numBit = (SceUInt16)(bitPos + 5);
				SceUInt16 dataBit = (SceUInt16)(bitPos + 13);
				SceUInt16 charBits = 8;
				if (enc == WMS_CDMA_ENC_IS91EP) {
					int epType = wmsBitUnpackByte(buf, numBit, 8);
					outCdma->userData.is91epType = epType;
					numBit = dataBit;
					dataBit = (SceUInt16)(dataBit + 8);
					charBits = (epType == WMS_IS91EP_CLI_ORDER) ? 4 : 6;
				}
				SceUInt8 numChars = wmsBitUnpackByte(buf, numBit, 8);
				outCdma->userData.numCharacters = numChars;
				SceUInt16 endBit = (SceUInt16)(subEnd * 8);
				SceUInt8 count = 0;
				while (dataBit < endBit && count < WMS_MAX_CDMA_USER_DATA) {
					outCdma->userData.bytes[count++] =
						wmsBitUnpackByte(buf, dataBit, charBits);
					dataBit = (SceUInt16)(dataBit + charBits);
				}
				if (dataBit < endBit) {
					err = WMS_ERR_INVALID_USER_DATA_SIZE;
				} else if (enc == WMS_CDMA_ENC_IS91EP) {
					outCdma->userData.dataLength = numChars;
					if (count < numChars) {
						err = WMS_ERR_INVALID_USER_DATA_SIZE;
					}
				} else if (enc == WMS_CDMA_ENC_ASCII || enc == WMS_CDMA_ENC_IA5) {
					int bits = numChars * 7;
					outCdma->userData.dataLength = (SceUInt8)((bits + 7) >> 3);
					outCdma->userData.paddingBits = (SceUInt8)(((bits + 7) & 0xF8) - bits);
				} else if (enc == WMS_CDMA_ENC_UNICODE) {
					outCdma->userData.paddingBits = 0;
					outCdma->userData.dataLength = (SceUInt8)(numChars * 2);
				} else {
					outCdma->userData.dataLength = (SceUInt8)(count > 0 ? count - 1 : 0);
					outCdma->userData.paddingBits = 0;
				}
			}
			break;
		case 2:
			if ((outCdma->mask & 0x04u) == 0 && subLen > 0) {
				outCdma->mask |= 0x04u;
				outCdma->userResponseCode = wmsBitUnpackByte(buf, bitPos, (SceUInt16)(subLen * 8));
			}
			break;
		case 3:
			if ((outCdma->mask & 0x08u) == 0) {
				outCdma->mask |= 0x08u;
				readTimestamp6(buf + pos, &outCdma->mcTime);
			}
			break;
		case 4:
			if ((outCdma->mask & 0x10u) == 0) {
				outCdma->mask |= 0x10u;
				readTimestamp6(buf + pos, &outCdma->validityAbsolute);
			}
			break;
		case 5:
			if ((outCdma->mask & 0x20u) == 0) {
				outCdma->mask |= 0x20u;
				wmsTsDecodeRelativeValidity(buf[pos], &outCdma->validityRelative);
			}
			break;
		case 6:
			if ((outCdma->mask & 0x40u) == 0) {
				outCdma->mask |= 0x40u;
				readTimestamp6(buf + pos, &outCdma->deferredAbsolute);
			}
			break;
		case 7:
			if ((outCdma->mask & 0x80u) == 0) {
				outCdma->mask |= 0x80u;
				wmsTsDecodeRelativeValidity(buf[pos], &outCdma->deferredRelative);
			}
			break;
		case 8:
			if ((outCdma->mask & 0x100u) == 0) {
				if (subLen == 0) {
					return WMS_ERR_INVALID_PARM_SIZE;
				}
				outCdma->mask |= 0x100u;
				outCdma->priority = wmsBitUnpackByte(buf, bitPos, 2);
			}
			break;
		case 9:
			if ((outCdma->mask & 0x200u) == 0) {
				outCdma->mask |= 0x200u;
				outCdma->privacy = wmsBitUnpackByte(buf, bitPos, 2);
			}
			break;
		case 10:
			if ((outCdma->mask & 0x400u) == 0) {
				outCdma->mask |= 0x400u;
				outCdma->replyOption.userAckRequested = wmsBitUnpackByte(buf, bitPos, 1) != 0;
				outCdma->replyOption.deliveryAckRequested = wmsBitUnpackByte(buf, (SceUInt16)(bitPos + 1), 1) != 0;
				outCdma->replyOption.readAckRequested = wmsBitUnpackByte(buf, (SceUInt16)(bitPos + 2), 1) != 0;
			}
			break;
		case 11:
			if ((outCdma->mask & 0x800u) == 0 && subLen > 0) {
				outCdma->mask |= 0x800u;
				SceUInt8 hi = wmsBitUnpackByte(buf, bitPos, 4);
				SceUInt8 lo = wmsBitUnpackByte(buf, (SceUInt16)(bitPos + 4), 4);
				if (hi >= 10 || lo >= 10) {
					err = WMS_ERR_INVALID_PARM_VALUE;
				} else {
					outCdma->numMessages = (SceUInt8)(hi * 10 + lo);
				}
			}
			break;
		case 12:
			if ((outCdma->mask & 0x1000u) == 0) {
				outCdma->mask |= 0x1000u;
				outCdma->alertMode = (subLen != 0) ? wmsBitUnpackByte(buf, bitPos, 2) : 0;
			}
			break;
		case 13:
			if ((outCdma->mask & 0x2000u) == 0 && subLen > 0) {
				outCdma->mask |= 0x2000u;
				outCdma->language = wmsBitUnpackByte(buf, bitPos, (SceUInt16)(subLen * 8));
			}
			break;
		case 14:
			if ((outCdma->mask & 0x4000u) == 0) {
				outCdma->mask |= 0x4000u;
				int dm = wmsBitUnpackByte(buf, bitPos, 1);
				outCdma->callback.digitMode = dm;
				SceUInt16 charBits = 4;
				SceUInt16 numBit = (SceUInt16)(bitPos + 1);
				SceUInt16 dBit = (SceUInt16)(bitPos + 9);
				if (dm == WMS_DIGIT_MODE_8_BIT) {
					outCdma->callback.numberType = wmsBitUnpackByte(buf, (SceUInt16)(bitPos + 1), 3);
					outCdma->callback.numberPlan = wmsBitUnpackByte(buf, (SceUInt16)(bitPos + 4), 4);
					numBit = (SceUInt16)(bitPos + 8);
					dBit = (SceUInt16)(bitPos + 16);
					charBits = 8;
				} else {
					outCdma->callback.numberType = 0;
					outCdma->callback.numberPlan = 0;
				}
				SceUInt8 count = wmsBitUnpackByte(buf, numBit, 8);
				if (count > WMS_MAX_ADDRESS_DIGITS) {
					count = WMS_MAX_ADDRESS_DIGITS;
				}
				outCdma->callback.digitCount = count;
				for (int i = 0; i < count; ++i) {
					outCdma->callback.digits[i] = wmsBitUnpackByte(buf, dBit, charBits);
					dBit = (SceUInt16)(dBit + charBits);
				}
			}
			break;
		case 15:
			if ((outCdma->mask & 0x8000u) == 0 && subLen > 0) {
				outCdma->mask |= 0x8000u;
				int dm = wmsBitUnpackByte(buf, bitPos, 2);
				outCdma->displayMode = dm;
				outCdma->deliveryStatus.errorClass =
					(dm == 3) ? wmsBitUnpackByte(buf, (SceUInt16)(bitPos + 2), 6) : 0;
			}
			break;
		case 17:
			if ((outCdma->mask & 0x40000u) == 0) {
				outCdma->mask |= 0x40000u;
				outCdma->depositIndex = wmsBitUnpackWord(buf, bitPos, 16);
			}
			break;
		default:
			break;
		}

		pos = subEnd;
	}

	return err;
}

} /* namespace */

int wmsTsEncodeCdma(const WmsCdmaBearerData *cdma, WmsRawTsData *outRawData)
{
	if (cdma == NULL || outRawData == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	if (cdma->mask == 0) {
		outRawData->length = 0;
		return WMS_OK;
	}
	return encodeCdmaBearerData(cdma, outRawData);
}

int wmsTsDecodeCdma(const WmsRawTsData *rawData, WmsCdmaBearerData *outCdma)
{
	if (rawData == NULL || outCdma == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	outCdma->mask = 0;
	if (rawData->length == 0) {
		return WMS_OK;
	}
	switch (rawData->format) {
	case WMS_FORMAT_CDMA:
	case WMS_FORMAT_ANALOG_AWISMS:
		return decodeCdmaBearerData(rawData, outCdma);
	case WMS_FORMAT_ANALOG_CLI:
	case WMS_FORMAT_ANALOG_VOICE_MAIL:
	case WMS_FORMAT_ANALOG_SMS: {
		unsigned int epType = WMS_IS91EP_CLI_ORDER;
		if (rawData->format == WMS_FORMAT_ANALOG_VOICE_MAIL) {
			epType = WMS_IS91EP_VOICE_MAIL;
		} else if (rawData->format == WMS_FORMAT_ANALOG_SMS) {
			epType = WMS_IS91EP_SHORT_MESSAGE;
		}
		SceUInt8 len = (rawData->length < 255) ? (SceUInt8)rawData->length : 255;
		return decodeIs91Ep(epType, len, rawData->bytes, outCdma);
	}
	case WMS_FORMAT_MWI:
		outCdma->mask = 0x800u;
		outCdma->numMessages = rawData->bytes[0];
		return WMS_OK;
	default:
		return WMS_ERR_UNSUPPORTED;
	}
}

} /* namespace telephony */
