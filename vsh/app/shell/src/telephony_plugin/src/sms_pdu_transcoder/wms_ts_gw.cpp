/*
 * wms_ts_gw.cpp: Qualcomm AMSS WMS 3GPP TS 23.040 GW-PP encoder/decoder,
 * address/timestamp/DCS/UDH/GSM-7 helpers, and bitwise pack/unpack routines.
 * 3.650.011-CEX: 0x813EDED2..0x813F0DDE, 0x813F3AC4..0x813F3DBB.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include "tel_sms_pdu_transcoder.h"

extern "C" {
int sce_paf_look_ctype_table(int ch);
}

namespace telephony {

/* Internal CDMA entry points implemented in wms_ts_cdma.cpp */
int wmsTsEncodeCdma(const WmsCdmaBearerData *cdma, WmsRawTsData *outRawData);
int wmsTsDecodeCdma(const WmsRawTsData *rawData, WmsCdmaBearerData *outCdma);

SceUInt8 wmsTsEncodeRelativeValidity(const WmsTimestamp *ts);
void wmsTsDecodeRelativeValidity(SceUInt8 rel, WmsTimestamp *outTs);
int wmsTsCalcUdhHeaderSize(const WmsUdhHeader *hdr);
int wmsTsEncodeUdhHeaders(SceUInt8 count, const WmsUdhHeader *headers, SceUInt8 *outBytes);
int wmsTsDecodeUdhHeaders(SceUInt8 udhLen, const SceUInt8 *bytes,
			  SceUInt8 *outCount, WmsUdhHeader *outHeaders);

namespace {

static bool s_wmsTsInitialized = false;
static const WmsUdhHeader *s_currentUdh = NULL;
static SceUInt32 s_lastDecodedLength = 0;

static void ensureWmsTsInit()
{
	if (!s_wmsTsInitialized) {
		s_wmsTsInitialized = true;
	}
}

/* Encode single byte DCS (0x813EE286) */
static int encodeDcs(const WmsDcs *dcs, SceUInt8 *outByte)
{
	ensureWmsTsInit();

	if (dcs->msgWaitingKind == WMS_MW_NONE) {
		SceUInt8 val = 0;
		if (dcs->isCompressed) {
			val |= 0x20;
		}
		if (dcs->messageClass != 4) {
			val |= 0x10;
		}
		val |= (SceUInt8)(dcs->alphabet << 2);
		val |= (SceUInt8)(dcs->messageClass & 0x03);
		*outByte = val;
	} else if (dcs->msgWaitingKind == WMS_MW_DATA_CODING) {
		SceUInt8 val = 0xF0;
		if (dcs->alphabet == WMS_ALPHABET_8BIT) {
			val = 0xF4;
		}
		val |= (SceUInt8)(dcs->messageClass & 0x03);
		*outByte = val;
	} else {
		SceUInt8 val;
		if (dcs->msgWaitingKind == WMS_MW_DISCARD) {
			val = 0xC0;
		} else if (dcs->msgWaitingKind == WMS_MW_STORE &&
			   dcs->alphabet == WMS_ALPHABET_DEFAULT_7BIT) {
			val = 0xD0;
		} else {
			val = 0xE0;
		}
		if (dcs->msgWaitingActive) {
			val |= 0x08;
		}
		val |= (SceUInt8)(dcs->msgWaitingType & 0x03);
		*outByte = val;
	}

	return 1;
}

/* Decode single byte DCS (0x813EF620) */
static int decodeDcs(const SceUInt8 *inByte, WmsDcs *outDcs)
{
	if (inByte == NULL || outDcs == NULL) {
		return 0;
	}
	ensureWmsTsInit();

	outDcs->messageClass = 4;
	outDcs->alphabet = WMS_ALPHABET_DEFAULT_7BIT;
	outDcs->msgWaitingKind = WMS_MW_NONE;
	outDcs->isCompressed = false;
	outDcs->msgWaitingType = 0;

	SceUInt8 b = *inByte;
	int group = b >> 6;
	if (group == 0) {
		outDcs->isCompressed = (b & 0x20) != 0;
		if ((b & 0x10) != 0) {
			outDcs->messageClass = b & 0x03;
		} else {
			outDcs->messageClass = 4;
		}
		outDcs->alphabet = (b >> 2) & 0x03;
		if (outDcs->alphabet > 2) {
			outDcs->alphabet = WMS_ALPHABET_DEFAULT_7BIT;
		}
	} else if (group == 3) {
		if ((b & 0x30) == 0x30) {
			outDcs->isCompressed = false;
			outDcs->messageClass = b & 0x03;
			outDcs->alphabet = (b & 0x04) != 0 ? WMS_ALPHABET_8BIT : WMS_ALPHABET_DEFAULT_7BIT;
			outDcs->msgWaitingKind = WMS_MW_DATA_CODING;
		} else {
			outDcs->isCompressed = false;
			outDcs->messageClass = 4;
			if ((b & 0x30) == 0) {
				outDcs->alphabet = WMS_ALPHABET_DEFAULT_7BIT;
				outDcs->msgWaitingKind = WMS_MW_DISCARD;
			} else if ((b & 0x30) == 0x10) {
				outDcs->alphabet = WMS_ALPHABET_DEFAULT_7BIT;
				outDcs->msgWaitingKind = WMS_MW_STORE;
			} else {
				outDcs->alphabet = WMS_ALPHABET_UCS2;
				outDcs->msgWaitingKind = WMS_MW_STORE;
			}
			outDcs->msgWaitingActive = (b & 0x08) != 0;
			outDcs->msgWaitingType = b & 0x03;
		}
	} else {
		outDcs->alphabet = WMS_ALPHABET_DEFAULT_7BIT;
		outDcs->msgWaitingKind = WMS_MW_NONE;
		outDcs->isCompressed = false;
		outDcs->messageClass = 4;
	}

	outDcs->rawDcs = b;
	return 1;
}

/* Encode 7-byte semi-octet BCD timestamp (0x813EE31E) */
static int encodeTimestamp(const WmsTimestamp *ts, SceUInt8 *outBytes)
{
	if ((ts->year & 0x0F) > 9 || (ts->year >> 4) > 9) {
		return 0;
	}
	outBytes[0] = (SceUInt8)((ts->year >> 4) | ((ts->year & 0x0F) << 4));

	if ((ts->month & 0x0F) > 9 || (ts->month >> 4) > 9) {
		return 0;
	}
	int month = (ts->month & 0x0F) + 10 * (ts->month >> 4);
	if (month <= 0 || month > 12) {
		return 0;
	}
	outBytes[1] = (SceUInt8)((ts->month >> 4) | ((ts->month & 0x0F) << 4));

	if ((ts->day & 0x0F) > 9 || (ts->day >> 4) > 9) {
		return 0;
	}
	int day = (ts->day & 0x0F) + 10 * (ts->day >> 4);
	if (day <= 0 || day > 31) {
		return 0;
	}
	outBytes[2] = (SceUInt8)((ts->day >> 4) | ((ts->day & 0x0F) << 4));

	if ((ts->hour & 0x0F) > 9 || (ts->hour >> 4) > 9) {
		return 0;
	}
	if ((ts->hour & 0x0F) + 10 * (ts->hour >> 4) > 23) {
		return 0;
	}
	outBytes[3] = (SceUInt8)((ts->hour >> 4) | ((ts->hour & 0x0F) << 4));

	if ((ts->minute & 0x0F) > 9 || (ts->minute >> 4) > 9) {
		return 0;
	}
	if ((ts->minute & 0x0F) + 10 * (ts->minute >> 4) > 59) {
		return 0;
	}
	outBytes[4] = (SceUInt8)((ts->minute >> 4) | ((ts->minute & 0x0F) << 4));

	if ((ts->second & 0x0F) > 9 || (ts->second >> 4) > 9) {
		return 0;
	}
	if ((ts->second & 0x0F) + 10 * (ts->second >> 4) > 59) {
		return 0;
	}
	outBytes[5] = (SceUInt8)((ts->second >> 4) | ((ts->second & 0x0F) << 4));

	if (ts->timezone > 48 || ts->timezone < -48) {
		return 0;
	}
	if (ts->timezone < 0) {
		SceInt8 absTz = (SceInt8)(-ts->timezone);
		outBytes[6] = (SceUInt8)(((absTz / 10) | ((absTz % 10) << 4)) | 0x08);
	} else {
		outBytes[6] = (SceUInt8)((ts->timezone / 10) | ((ts->timezone % 10) << 4));
	}
	return 7;
}

/* Decode 7-byte semi-octet BCD timestamp (0x813EF70A) */
static int decodeTimestamp(const SceUInt8 *bytes, WmsTimestamp *outTs)
{
	if (bytes == NULL || outTs == NULL) {
		return 0;
	}

	SceUInt8 b = bytes[0];
	SceUInt8 swapped = (SceUInt8)((b >> 4) | ((b & 0x0F) << 4));
	outTs->year = ((b >> 4) <= 9 && (b & 0x0F) <= 9) ? swapped : 0;

	b = bytes[1];
	swapped = (SceUInt8)((b >> 4) | ((b & 0x0F) << 4));
	if ((b >> 4) <= 9 && (b & 0x0F) <= 9) {
		int month = (b >> 4) + 10 * (b & 0x0F);
		outTs->month = (month > 0 && month <= 12) ? swapped : 1;
	} else {
		outTs->month = 1;
	}

	b = bytes[2];
	swapped = (SceUInt8)((b >> 4) | ((b & 0x0F) << 4));
	if ((b >> 4) <= 9 && (b & 0x0F) <= 9) {
		int day = (b >> 4) + 10 * (b & 0x0F);
		outTs->day = (day > 0 && day <= 31) ? swapped : 1;
	} else {
		outTs->day = 1;
	}

	b = bytes[3];
	swapped = (SceUInt8)((b >> 4) | ((b & 0x0F) << 4));
	if ((b >> 4) <= 9 && (b & 0x0F) <= 9) {
		outTs->hour = ((b >> 4) + 10 * (b & 0x0F) <= 23) ? swapped : 0;
	} else {
		outTs->hour = 0;
	}

	b = bytes[4];
	swapped = (SceUInt8)((b >> 4) | ((b & 0x0F) << 4));
	if ((b >> 4) <= 9 && (b & 0x0F) <= 9) {
		outTs->minute = ((b >> 4) + 10 * (b & 0x0F) <= 59) ? swapped : 0;
	} else {
		outTs->minute = 0;
	}

	b = bytes[5];
	swapped = (SceUInt8)((b >> 4) | ((b & 0x0F) << 4));
	if ((b >> 4) <= 9 && (b & 0x0F) <= 9) {
		outTs->second = ((b >> 4) + 10 * (b & 0x0F) <= 59) ? swapped : 0;
	} else {
		outTs->second = 0;
	}

	b = bytes[6];
	int tz;
	if ((b & 0x08) != 0) {
		tz = -((b >> 4) + 10 * (b & 0x07));
	} else {
		tz = (b >> 4) + 10 * (b & 0x0F);
	}
	outTs->timezone = (SceInt8)((tz > 48 || tz < -48) ? 0 : tz);
	return 7;
}

/* Convert WmsTimestamp to relative validity byte (0x813EED04) */
} /* namespace */
SceUInt8 wmsTsEncodeRelativeValidity(const WmsTimestamp *ts)
{
	if (ts == NULL) {
		return 0;
	}
	ensureWmsTsInit();

	int days = 0;
	if ((ts->year & 0x0F) <= 9 && (ts->year >> 4) <= 9) {
		days += 365 * ((ts->year & 0x0F) + 10 * (ts->year >> 4));
	}
	if ((ts->month & 0x0F) <= 9 && (ts->month >> 4) <= 9) {
		days += 30 * ((ts->month & 0x0F) + 10 * (ts->month >> 4));
	}
	if ((ts->day & 0x0F) <= 9 && (ts->day >> 4) <= 9) {
		days += (ts->day & 0x0F) + 10 * (ts->day >> 4);
	}

	if (days > 30) {
		return (SceUInt8)(((days + 6) / 7) + 192);
	}
	if (days != 0) {
		return (SceUInt8)(days + 166);
	}

	int minutes = 0;
	if ((ts->day & 0x0F) <= 9 && (ts->day >> 4) <= 9) {
		minutes += 1440 * ((ts->day & 0x0F) + 10 * (ts->day >> 4));
	}
	if ((ts->hour & 0x0F) <= 9 && (ts->hour >> 4) <= 9) {
		minutes += 60 * ((ts->hour & 0x0F) + 10 * (ts->hour >> 4));
	}
	if ((ts->minute & 0x0F) <= 9 && (ts->minute >> 4) <= 9) {
		minutes += (ts->minute & 0x0F) + 10 * (ts->minute >> 4);
	}

	if (minutes <= 720) {
		return (SceUInt8)(((minutes + 4) / 5) - 1);
	}
	return (SceUInt8)(((minutes - 749) / 30) + 143);
}

/* Convert relative validity byte to WmsTimestamp (0x813F030C) */
void wmsTsDecodeRelativeValidity(SceUInt8 rel, WmsTimestamp *outTs)
{
	if (outTs == NULL) {
		return;
	}
	ensureWmsTsInit();
	sce_paf_memset(outTs, 0, sizeof(WmsTimestamp));

	if (rel < 144) {
		unsigned int mins = 5u * rel + 5u;
		SceUInt8 h = (SceUInt8)(mins / 60u);
		SceUInt8 m = (SceUInt8)(mins % 60u);
		outTs->hour = (SceUInt8)((h % 10) | ((h / 10) << 4));
		outTs->minute = (SceUInt8)((m % 10) | ((m / 10) << 4));
	} else if (rel < 167) {
		unsigned int mins = 30u * rel - 4290u;
		SceUInt8 h = (SceUInt8)(mins / 60u + 12u);
		SceUInt8 m = (SceUInt8)(mins % 60u);
		outTs->hour = (SceUInt8)((h % 10) | ((h / 10) << 4));
		outTs->minute = (SceUInt8)((m % 10) | ((m / 10) << 4));
	} else if (rel < 197) {
		unsigned int d = (unsigned int)(rel - 166);
		SceUInt8 mo = (SceUInt8)(d / 30u);
		SceUInt8 dy = (SceUInt8)(d % 30u);
		outTs->month = (SceUInt8)((mo % 10) | ((mo / 10) << 4));
		outTs->day = (SceUInt8)((dy % 10) | ((dy / 10) << 4));
	} else {
		unsigned int d = 7u * rel - 1344u;
		SceUInt8 yr = (SceUInt8)(d / 365u);
		unsigned int rem = d % 365u;
		SceUInt8 mo = (SceUInt8)(rem / 30u);
		SceUInt8 dy = (SceUInt8)(rem % 30u);
		outTs->year = (SceUInt8)((yr % 10) | ((yr / 10) << 4));
		outTs->month = (SceUInt8)((mo % 10) | ((mo / 10) << 4));
		outTs->day = (SceUInt8)((dy % 10) | ((dy / 10) << 4));
	}
}

namespace {
static __attribute__((noinline)) int encodeValidity(const WmsValidity *validity, SceUInt8 *outBytes)
{
	switch (validity->format) {
	case WMS_VALIDITY_RELATIVE:
		outBytes[0] = wmsTsEncodeRelativeValidity(&validity->time);
		return 1;
	case WMS_VALIDITY_ABSOLUTE:
		return encodeTimestamp(&validity->time, outBytes);
	default:
		return 0;
	}
}

static __attribute__((noinline)) int decodeValidity(const SceUInt8 *bytes, WmsValidity *outValidity)
{
	if (bytes == NULL || outValidity == NULL) {
		return 0;
	}
	switch (outValidity->format) {
	case WMS_VALIDITY_NONE:
		sce_paf_memset(outValidity, 0, sizeof(WmsValidity));
		return 0;
	case WMS_VALIDITY_RELATIVE:
		wmsTsDecodeRelativeValidity(bytes[0], &outValidity->time);
		return 1;
	case WMS_VALIDITY_ABSOLUTE:
		return decodeTimestamp(bytes, &outValidity->time);
	default:
		return 0;
	}
}

/* Encode single UDH text formatting IE (0x813EE47E) */
static __attribute__((noinline)) int encodeUdhTextFormat(SceUInt8 *outBytes)
{
	const WmsUdhTextFormatting &tf = s_currentUdh->u.textFormat;
	outBytes[0] = WMS_UDH_TEXT_FORMATTING;
	outBytes[1] = tf.hasColor ? 4 : 3;
	outBytes[2] = tf.startPosition;
	outBytes[3] = tf.length;
	SceUInt8 flags = (SceUInt8)(tf.alignment & 0x03);
	flags |= (SceUInt8)((tf.fontSize & 0x03) << 2);
	if (tf.bold) {
		flags |= 0x10;
	}
	if (tf.italic) {
		flags |= 0x20;
	}
	if (tf.underlined) {
		flags |= 0x40;
	}
	if (tf.strikethrough) {
		flags |= 0x80;
	}
	outBytes[4] = flags;
	int len = 5;
	if (tf.hasColor) {
		outBytes[5] = (SceUInt8)((tf.foregroundColor & 0x0F) |
					 ((tf.backgroundColor & 0x0F) << 4));
		len = 6;
	}
	return len;
}

/* Encode single UDH variable picture IE (0x813EE4EA) */
static __attribute__((noinline)) int encodeUdhVarPic(SceUInt8 *outBytes)
{
	const WmsUdhVarPicture &vp = s_currentUdh->u.varPic;
	int byteCount = (vp.height * vp.width) >> 3;
	outBytes[0] = WMS_UDH_VAR_PICTURE;
	outBytes[1] = (SceUInt8)(byteCount + 3);
	outBytes[2] = vp.position;
	outBytes[3] = (SceUInt8)(vp.width >> 3);
	outBytes[4] = vp.height;
	for (int i = 0; i < byteCount; ++i) {
		outBytes[5 + i] = vp.bitmap[i];
	}
	return 5 + byteCount;
}

/* Encode single UDH extended object IE (0x813EE57E) */
static __attribute__((noinline)) int encodeUdhExtObject(SceUInt8 *outBytes)
{
	const WmsUdhExtObject &eo = s_currentUdh->u.extObject;
	SceUInt8 totalLen = eo.dataLength;
	if (eo.hasHeader) {
		totalLen = (SceUInt8)(totalLen + 7);
	}
	if (totalLen > 131) {
		return 0;
	}
	outBytes[0] = WMS_UDH_EXT_OBJECT;
	outBytes[1] = totalLen;
	int pos = 2;
	if (eo.hasHeader) {
		outBytes[2] = eo.referenceNumber;
		outBytes[3] = (SceUInt8)(eo.totalLength >> 8);
		outBytes[4] = (SceUInt8)(eo.totalLength & 0xFF);
		outBytes[5] = eo.controlByte;
		outBytes[6] = (SceUInt8)eo.objectType;
		outBytes[7] = (SceUInt8)(eo.position >> 8);
		outBytes[8] = (SceUInt8)(eo.position & 0xFF);
		pos = 9;
	}
	sce_paf_memcpy(outBytes + pos, eo.payload, eo.dataLength);
	return pos + eo.dataLength;
}

} /* namespace */
/* Calculate encoded size of a single UDH IE (0x813EEA4E) */
int wmsTsCalcUdhHeaderSize(const WmsUdhHeader *hdr)
{
	switch (hdr->headerId) {
	case WMS_UDH_CONCAT_8:
		return 5;
	case WMS_UDH_SPECIAL_SM:
	case WMS_UDH_PORT_8:
	case WMS_UDH_PRE_DEF_SOUND:
	case WMS_UDH_PRE_DEF_ANIM:
		return 4;
	case WMS_UDH_PORT_16:
	case WMS_UDH_CONCAT_16:
		return 6;
	case WMS_UDH_TEXT_FORMATTING:
		return hdr->u.textFormat.hasColor ? 6 : 5;
	case WMS_UDH_USER_DEF_SOUND:
		return hdr->u.userDefSound.length + 3;
	case WMS_UDH_LARGE_ANIM:
	case WMS_UDH_LARGE_PICTURE:
		return 131;
	case WMS_UDH_SMALL_ANIM:
	case WMS_UDH_SMALL_PICTURE:
		return 35;
	case WMS_UDH_VAR_PICTURE:
		return ((hdr->u.varPic.width * hdr->u.varPic.height) >> 3) + 5;
	case WMS_UDH_USER_PROMPT:
	case WMS_UDH_RFC822:
	case WMS_UDH_NAT_LANG_SINGLE_SHIFT:
	case WMS_UDH_NAT_LANG_LOCKING_SHIFT:
		return 3;
	case WMS_UDH_EXT_OBJECT:
		return hdr->u.extObject.dataLength + (hdr->u.extObject.hasHeader ? 9 : 2);
	default:
		return hdr->u.other.length + 2;
	}
}

namespace {
static __attribute__((noinline)) int calcGwUserDataSize(const WmsDcs *dcs, const WmsGwUserData *ud)
{
	if (dcs == NULL || ud == NULL) {
		return 0;
	}
	int udhLen = 0;
	if (ud->headerCount > 0) {
		udhLen = 1;
		for (int i = 0; i < ud->headerCount && i < WMS_MAX_UDH_HEADERS; ++i) {
			udhLen += wmsTsCalcUdhHeaderSize(&ud->headers[i]);
		}
	}
	int dataLen = ud->dataLength;
	if (dcs->alphabet == WMS_ALPHABET_DEFAULT_7BIT) {
		dataLen = (7 * dataLen + 7) >> 3;
	}
	return udhLen + dataLen;
}

} /* namespace */
/* Encode UDH array (0x813EE5FE) */
int wmsTsEncodeUdhHeaders(SceUInt8 count, const WmsUdhHeader *headers, SceUInt8 *outBytes)
{
	if (count == 0) {
		return 0;
	}
	int pos = 1;
	for (int i = 0; i < WMS_MAX_UDH_HEADERS && i < count; ++i) {
		const WmsUdhHeader *hdr = &headers[i];
		SceUInt8 *dst = outBytes + pos;
		s_currentUdh = hdr;

		switch (hdr->headerId) {
		case WMS_UDH_CONCAT_8:
			if (hdr->u.concat8.totalSegments != 0 &&
			    hdr->u.concat8.sequenceNumber != 0 &&
			    hdr->u.concat8.sequenceNumber <= hdr->u.concat8.totalSegments) {
				dst[0] = WMS_UDH_CONCAT_8;
				dst[1] = 3;
				dst[2] = hdr->u.concat8.referenceNumber;
				dst[3] = hdr->u.concat8.totalSegments;
				dst[4] = hdr->u.concat8.sequenceNumber;
				pos += 5;
			}
			break;
		case WMS_UDH_CONCAT_16:
			if (hdr->u.concat16.totalSegments != 0 &&
			    hdr->u.concat16.sequenceNumber != 0 &&
			    hdr->u.concat16.sequenceNumber <= hdr->u.concat16.totalSegments) {
				dst[0] = WMS_UDH_CONCAT_16;
				dst[1] = 4;
				dst[2] = (SceUInt8)(hdr->u.concat16.referenceNumber >> 8);
				dst[3] = (SceUInt8)(hdr->u.concat16.referenceNumber & 0xFF);
				dst[4] = hdr->u.concat16.totalSegments;
				dst[5] = hdr->u.concat16.sequenceNumber;
				pos += 6;
			}
			break;
		case WMS_UDH_SPECIAL_SM:
			dst[0] = WMS_UDH_SPECIAL_SM;
			dst[1] = 2;
			dst[2] = (SceUInt8)((hdr->u.specialSm.msgWaitingStore == 2 ? 0x80 : 0) |
					    (hdr->u.specialSm.msgWaitingType & 0x7F));
			dst[3] = hdr->u.specialSm.messageCount;
			pos += 4;
			break;
		case WMS_UDH_PORT_8:
			dst[0] = WMS_UDH_PORT_8;
			dst[1] = 2;
			dst[2] = hdr->u.port8.destPort;
			dst[3] = hdr->u.port8.origPort;
			pos += 4;
			break;
		case WMS_UDH_PORT_16:
			dst[0] = WMS_UDH_PORT_16;
			dst[1] = 4;
			dst[2] = (SceUInt8)(hdr->u.port16.destPort >> 8);
			dst[3] = (SceUInt8)(hdr->u.port16.destPort & 0xFF);
			dst[4] = (SceUInt8)(hdr->u.port16.origPort >> 8);
			dst[5] = (SceUInt8)(hdr->u.port16.origPort & 0xFF);
			pos += 6;
			break;
		case WMS_UDH_TEXT_FORMATTING:
			pos += encodeUdhTextFormat(dst);
			break;
		case WMS_UDH_PRE_DEF_SOUND:
		case WMS_UDH_PRE_DEF_ANIM:
			dst[0] = (SceUInt8)hdr->headerId;
			dst[1] = 2;
			dst[2] = hdr->u.preDefSound.position;
			dst[3] = hdr->u.preDefSound.mediaIndex;
			pos += 4;
			break;
		case WMS_UDH_USER_DEF_SOUND:
			dst[0] = WMS_UDH_USER_DEF_SOUND;
			dst[1] = (SceUInt8)(hdr->u.userDefSound.length + 1);
			dst[2] = hdr->u.userDefSound.position;
			for (int j = 0; j < hdr->u.userDefSound.length; ++j) {
				dst[3 + j] = hdr->u.userDefSound.melody[j];
			}
			pos += hdr->u.userDefSound.length + 3;
			break;
		case WMS_UDH_LARGE_ANIM:
			dst[0] = WMS_UDH_LARGE_ANIM;
			dst[1] = 129;
			dst[2] = hdr->u.largeAnim.position;
			sce_paf_memcpy(dst + 3, hdr->u.largeAnim.frames, 128);
			pos += 131;
			break;
		case WMS_UDH_SMALL_ANIM:
			dst[0] = WMS_UDH_SMALL_ANIM;
			dst[1] = 33;
			dst[2] = hdr->u.smallAnim.position;
			sce_paf_memcpy(dst + 3, hdr->u.smallAnim.frames, 32);
			pos += 35;
			break;
		case WMS_UDH_LARGE_PICTURE:
			dst[0] = WMS_UDH_LARGE_PICTURE;
			dst[1] = 129;
			dst[2] = hdr->u.largePic.position;
			sce_paf_memcpy(dst + 3, hdr->u.largePic.bitmap, 128);
			pos += 131;
			break;
		case WMS_UDH_SMALL_PICTURE:
			dst[0] = WMS_UDH_SMALL_PICTURE;
			dst[1] = 33;
			dst[2] = hdr->u.smallPic.position;
			sce_paf_memcpy(dst + 3, hdr->u.smallPic.bitmap, 32);
			pos += 35;
			break;
		case WMS_UDH_VAR_PICTURE:
			pos += encodeUdhVarPic(dst);
			break;
		case WMS_UDH_USER_PROMPT:
		case WMS_UDH_RFC822:
			dst[0] = (SceUInt8)hdr->headerId;
			dst[1] = 1;
			dst[2] = hdr->u.userPromptCount;
			pos += 3;
			break;
		case WMS_UDH_EXT_OBJECT:
			pos += encodeUdhExtObject(dst);
			break;
		case WMS_UDH_NAT_LANG_SINGLE_SHIFT:
		case WMS_UDH_NAT_LANG_LOCKING_SHIFT:
			dst[0] = (SceUInt8)hdr->headerId;
			dst[1] = 1;
			dst[2] = (SceUInt8)hdr->u.natLangShiftTable;
			pos += 3;
			break;
		default:
			dst[0] = (SceUInt8)hdr->u.other.iei;
			dst[1] = hdr->u.other.length;
			for (int j = 0; j < hdr->u.other.length; ++j) {
				dst[2 + j] = hdr->u.other.payload[j];
			}
			pos += hdr->u.other.length + 2;
			break;
		}
	}

	outBytes[0] = (SceUInt8)(pos - 1);
	return (SceUInt8)(pos - 1);
}

/* Decode UDH array (0x813EF860) */
int wmsTsDecodeUdhHeaders(SceUInt8 udhLen, const SceUInt8 *bytes,
			  SceUInt8 *outCount, WmsUdhHeader *outHeaders)
{
	if (bytes == NULL || udhLen == 0 || bytes[0] == 0 || outCount == NULL || outHeaders == NULL) {
		return 0;
	}

	SceUInt8 totalLen = bytes[0];
	int pos = 1;
	SceUInt8 count = 0;

	while (pos < totalLen && count < WMS_MAX_UDH_HEADERS) {
		SceUInt8 iei = bytes[pos];
		int lenIdx = (SceUInt8)(pos + 1);
		SceUInt8 ieLen = bytes[lenIdx];
		WmsUdhHeader *hdr = &outHeaders[count];
		int consumed = 0;

		switch (iei) {
		case WMS_UDH_CONCAT_8:
			if (ieLen >= 3 && bytes[lenIdx + 2] != 0 && bytes[lenIdx + 3] != 0 &&
			    bytes[lenIdx + 3] <= bytes[lenIdx + 2]) {
				hdr->headerId = WMS_UDH_CONCAT_8;
				hdr->u.concat8.referenceNumber = bytes[lenIdx + 1];
				hdr->u.concat8.totalSegments = bytes[lenIdx + 2];
				hdr->u.concat8.sequenceNumber = bytes[lenIdx + 3];
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_CONCAT_16:
			if (ieLen >= 4 && bytes[lenIdx + 3] != 0 && bytes[lenIdx + 4] != 0 &&
			    bytes[lenIdx + 4] <= bytes[lenIdx + 3]) {
				hdr->headerId = WMS_UDH_CONCAT_16;
				hdr->u.concat16.referenceNumber =
					(SceUInt16)((bytes[lenIdx + 1] << 8) | bytes[lenIdx + 2]);
				hdr->u.concat16.totalSegments = bytes[lenIdx + 3];
				hdr->u.concat16.sequenceNumber = bytes[lenIdx + 4];
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_SPECIAL_SM:
			if (ieLen >= 2) {
				hdr->headerId = WMS_UDH_SPECIAL_SM;
				hdr->u.specialSm.msgWaitingStore = (bytes[lenIdx + 1] >> 7) ? 2 : 1;
				hdr->u.specialSm.msgWaitingType = bytes[lenIdx + 1] & 0x7F;
				hdr->u.specialSm.messageCount = bytes[lenIdx + 2];
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_PORT_8:
			if (ieLen >= 2) {
				hdr->headerId = WMS_UDH_PORT_8;
				hdr->u.port8.destPort = bytes[lenIdx + 1];
				hdr->u.port8.origPort = bytes[lenIdx + 2];
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_PORT_16:
			if (ieLen >= 4) {
				hdr->headerId = WMS_UDH_PORT_16;
				hdr->u.port16.destPort =
					(SceUInt16)((bytes[lenIdx + 1] << 8) | bytes[lenIdx + 2]);
				hdr->u.port16.origPort =
					(SceUInt16)((bytes[lenIdx + 3] << 8) | bytes[lenIdx + 4]);
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_TEXT_FORMATTING:
			if (ieLen >= 3) {
				hdr->headerId = WMS_UDH_TEXT_FORMATTING;
				hdr->u.textFormat.hasColor = (ieLen >= 4);
				hdr->u.textFormat.startPosition = bytes[lenIdx + 1];
				hdr->u.textFormat.length = bytes[lenIdx + 2];
				hdr->u.textFormat.alignment = bytes[lenIdx + 3] & 0x03;
				hdr->u.textFormat.fontSize = (bytes[lenIdx + 3] >> 2) & 0x03;
				hdr->u.textFormat.bold = (bytes[lenIdx + 3] & 0x10) != 0;
				hdr->u.textFormat.italic = (bytes[lenIdx + 3] & 0x20) != 0;
				hdr->u.textFormat.underlined = (bytes[lenIdx + 3] & 0x40) != 0;
				hdr->u.textFormat.strikethrough = (bytes[lenIdx + 3] & 0x80) != 0;
				if (ieLen >= 4) {
					hdr->u.textFormat.foregroundColor = bytes[lenIdx + 4] & 0x0F;
					hdr->u.textFormat.backgroundColor = bytes[lenIdx + 4] >> 4;
				}
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_PRE_DEF_SOUND:
		case WMS_UDH_PRE_DEF_ANIM:
			if (ieLen >= 2) {
				hdr->headerId = iei;
				hdr->u.preDefSound.position = bytes[lenIdx + 1];
				hdr->u.preDefSound.mediaIndex = bytes[lenIdx + 2];
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_USER_DEF_SOUND:
			if (ieLen > 0 && (ieLen - 1) <= 128) {
				hdr->headerId = WMS_UDH_USER_DEF_SOUND;
				hdr->u.userDefSound.length = (SceUInt8)(ieLen - 1);
				hdr->u.userDefSound.position = bytes[lenIdx + 1];
				sce_paf_memset(hdr->u.userDefSound.melody, 0xFF, 128);
				for (int j = 0; j < hdr->u.userDefSound.length; ++j) {
					hdr->u.userDefSound.melody[j] = bytes[lenIdx + 2 + j];
				}
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_LARGE_ANIM:
			if (ieLen == 129) {
				hdr->headerId = WMS_UDH_LARGE_ANIM;
				hdr->u.largeAnim.position = bytes[lenIdx + 1];
				sce_paf_memcpy(hdr->u.largeAnim.frames, bytes + lenIdx + 2, 128);
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_SMALL_ANIM:
			if (ieLen == 33) {
				hdr->headerId = WMS_UDH_SMALL_ANIM;
				hdr->u.smallAnim.position = bytes[lenIdx + 1];
				sce_paf_memcpy(hdr->u.smallAnim.frames, bytes + lenIdx + 2, 32);
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_LARGE_PICTURE:
			if (ieLen == 129) {
				hdr->headerId = WMS_UDH_LARGE_PICTURE;
				hdr->u.largePic.position = bytes[lenIdx + 1];
				sce_paf_memcpy(hdr->u.largePic.bitmap, bytes + lenIdx + 2, 128);
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_SMALL_PICTURE:
			if (ieLen == 33) {
				hdr->headerId = WMS_UDH_SMALL_PICTURE;
				hdr->u.smallPic.position = bytes[lenIdx + 1];
				sce_paf_memcpy(hdr->u.smallPic.bitmap, bytes + lenIdx + 2, 32);
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_VAR_PICTURE:
			if (ieLen <= 137 && (ieLen - 3) == (bytes[lenIdx + 2] * bytes[lenIdx + 3])) {
				hdr->headerId = WMS_UDH_VAR_PICTURE;
				hdr->u.varPic.position = bytes[lenIdx + 1];
				hdr->u.varPic.width = (SceUInt8)(bytes[lenIdx + 2] * 8);
				hdr->u.varPic.height = bytes[lenIdx + 3];
				int copyLen = ieLen - 3;
				if (copyLen > 134) {
					copyLen = 134;
				}
				sce_paf_memcpy(hdr->u.varPic.bitmap, bytes + lenIdx + 4, copyLen);
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_USER_PROMPT:
		case WMS_UDH_RFC822:
			if (ieLen > 0) {
				hdr->headerId = iei;
				hdr->u.userPromptCount = bytes[lenIdx + 1];
				consumed = ieLen + 1;
			}
			break;
		case WMS_UDH_EXT_OBJECT: {
			bool isFirst = true;
			int scan = 1;
			for (int k = 0; k < 7 && scan < totalLen; ++k) {
				if (bytes[scan] == WMS_UDH_CONCAT_16) {
					if (bytes[scan + 5] != 1) {
						isFirst = false;
					}
					break;
				}
				scan = (SceUInt8)(scan + bytes[scan + 1] + 2);
			}
			if (ieLen > 0) {
				hdr->headerId = WMS_UDH_EXT_OBJECT;
				hdr->u.extObject.hasHeader = isFirst;
				int hdrOff = 1;
				if (isFirst) {
					if (ieLen < 7) {
						*outCount = 0;
						return 0;
					}
					hdr->u.extObject.referenceNumber = bytes[lenIdx + 1];
					hdr->u.extObject.totalLength =
						(SceUInt16)((bytes[lenIdx + 2] << 8) | bytes[lenIdx + 3]);
					hdr->u.extObject.controlByte = bytes[lenIdx + 4];
					hdr->u.extObject.objectType = bytes[lenIdx + 5];
					hdr->u.extObject.position =
						(SceUInt16)((bytes[lenIdx + 6] << 8) | bytes[lenIdx + 7]);
					hdrOff = 8;
				}
				SceUInt8 dataLen = (SceUInt8)(ieLen - hdrOff + 1);
				hdr->u.extObject.dataLength = dataLen;
				sce_paf_memcpy(hdr->u.extObject.payload, bytes + lenIdx + hdrOff, dataLen);
				consumed = hdrOff + dataLen;
			}
			break;
		}
		case WMS_UDH_NAT_LANG_SINGLE_SHIFT:
		case WMS_UDH_NAT_LANG_LOCKING_SHIFT:
			if (ieLen == 1 && bytes[lenIdx + 1] >= 1 && bytes[lenIdx + 1] <= 3) {
				hdr->headerId = iei;
				hdr->u.natLangShiftTable = bytes[lenIdx + 1];
				consumed = ieLen + 1;
			}
			break;
		default:
			if (ieLen <= 226) {
				hdr->headerId = iei;
				hdr->u.other.iei = iei;
				hdr->u.other.length = ieLen;
				for (int j = 0; j < ieLen; ++j) {
					hdr->u.other.payload[j] = bytes[lenIdx + 1 + j];
				}
				consumed = ieLen + 2;
				pos = lenIdx - 1;
			}
			break;
		}

		if (consumed == 0) {
			*outCount = 0;
			return 0;
		}
		pos += 1 + consumed;
		if (pos > 255) {
			return 0;
		}
		++count;
	}

	if (count >= WMS_MAX_UDH_HEADERS) {
		pos = totalLen + 1;
	}
	if (pos != totalLen + 1) {
		return 0;
	}
	if (count != 0) {
		*outCount = count;
	}
	return totalLen;
}

namespace {
/* Encode GW user data (0x813EEB78) */
static int encodeGwUserData(const WmsDcs *dcs, const WmsGwUserData *ud, SceUInt8 *outBytes)
{
	SceUInt16 pos = 1;
	SceUInt16 shiftBits = 0;

	outBytes[0] = (SceUInt8)ud->dataLength;
	if (dcs->alphabet == WMS_ALPHABET_DEFAULT_7BIT) {
		if (ud->headerCount > 0) {
			int udhSize = 1;
			for (int i = 0; i < ud->headerCount && i < WMS_MAX_UDH_HEADERS; ++i) {
				udhSize += wmsTsCalcUdhHeaderSize(&ud->headers[i]);
			}
			if (udhSize <= 140) {
				int udhLen = wmsTsEncodeUdhHeaders(ud->headerCount, ud->headers,
								   outBytes + 1);
				int udhBits = (udhLen * 8) + 8;
				shiftBits = (SceUInt16)(udhBits % 7);
				if (shiftBits != 0) {
					shiftBits = (SceUInt16)(7 - shiftBits);
				}
				pos = (SceUInt16)(udhLen + 2);
				outBytes[0] = (SceUInt8)((udhBits + shiftBits + 7 * ud->dataLength) / 7);
				outBytes[1] = (SceUInt8)udhLen;
			}
		}
		wmsTsPackGsm7(ud->bytes, ud->dataLength, shiftBits,
			      (SceUInt16)(255 - pos), outBytes + pos);
		return (SceUInt8)(pos + ((7 * ud->dataLength + 7) >> 3));
	}

	if (ud->headerCount > 0) {
		int udhSize = 1;
		for (int i = 0; i < ud->headerCount && i < WMS_MAX_UDH_HEADERS; ++i) {
			udhSize += wmsTsCalcUdhHeaderSize(&ud->headers[i]);
		}
		if (udhSize <= 140) {
			int udhLen = wmsTsEncodeUdhHeaders(ud->headerCount, ud->headers, outBytes + 1);
			outBytes[0] = (SceUInt8)(ud->dataLength + udhLen + 1);
			pos = (SceUInt16)(udhLen + 2);
		}
	}
	sce_paf_memcpy(outBytes + pos, ud->bytes, ud->dataLength);
	return (SceUInt8)(pos + ud->dataLength);
}

/* Decode GW user data (0x813F01F6) */
static int decodeGwUserData(const WmsDcs *dcs, SceUInt8 udl, const SceUInt8 *bytes,
			    bool udhi, WmsGwUserData *outUd)
{
	if (dcs == NULL || bytes == NULL || outUd == NULL) {
		return 0;
	}
	sce_paf_memset(outUd, 0, sizeof(WmsGwUserData));
	if (udl == 0) {
		return 0;
	}

	SceUInt8 pos = 0;
	if (dcs->alphabet == WMS_ALPHABET_DEFAULT_7BIT) {
		if (udl > 160) {
			return 0;
		}
		int udhLen = 0;
		SceUInt8 septets = udl;
		SceInt16 shiftBits = 0;
		if (udhi) {
			udhLen = wmsTsDecodeUdhHeaders(bytes[0], bytes, &outUd->headerCount,
						       outUd->headers);
		}
		if (udhLen > udl) {
			return 0;
		}
		if (udhLen > 0) {
			int remBits = 7 * udl - 8 * udhLen - 8;
			shiftBits = (SceInt16)(remBits % 7);
			septets = (SceUInt8)(remBits / 7);
			pos = (SceUInt8)(udhLen + 1);
			if (shiftBits != 0) {
				shiftBits = (SceInt16)(8 - shiftBits);
			}
		}
		int octets = wmsTsUnpackGsm7(bytes + pos, septets, 255, shiftBits, outUd->bytes);
		outUd->dataLength = septets;
		return (SceUInt8)(octets + pos);
	}

	if (udl > 140) {
		return 0;
	}
	SceUInt8 dataLen = udl;
	const SceUInt8 *src = bytes;
	if (udhi) {
		int udhLen = wmsTsDecodeUdhHeaders(bytes[0], bytes, &outUd->headerCount,
						   outUd->headers);
		if (udhLen > udl) {
			return 0;
		}
		pos = (SceUInt8)(udhLen + 1);
		dataLen = (SceUInt8)(udl - udhLen - 1);
		src = bytes + pos;
	}
	sce_paf_memcpy(outUd->bytes, src, dataLen);
	outUd->dataLength = dataLen;
	return (SceUInt8)(dataLen + pos);
}

/* Individual GW TPDU encoders */
static __attribute__((noinline)) int encodeGwDeliver(const WmsGwDeliver *del, WmsRawTsData *outRaw)
{
	int err = WMS_OK;
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	SceUInt8 firstOctet = del->moreMessages ? 0 : 0x04;
	if (del->statusReportIndication) {
		firstOctet |= 0x20;
	}
	if (del->userDataHeaderPresent) {
		firstOctet |= 0x40;
	}
	if (del->replyPath) {
		firstOctet |= 0x80;
	}
	outRaw->bytes[0] = firstOctet;

	int addrLen = wmsTsEncodeAddress(&del->address, outRaw->bytes + 1);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = addrLen + 1;
	outRaw->bytes[pos++] = (SceUInt8)del->protocolId;
	pos += encodeDcs(&del->dcs, outRaw->bytes + pos);
	int tsLen = encodeTimestamp(&del->timestamp, outRaw->bytes + pos);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	pos += tsLen;
	if (calcGwUserDataSize(&del->dcs, &del->userData) <= 140) {
		pos += encodeGwUserData(&del->dcs, &del->userData, outRaw->bytes + pos);
	} else {
		err = WMS_ERR_INVALID_USER_DATA_SIZE;
	}
	outRaw->tpduType = WMS_TPDU_DELIVER;
	outRaw->length = (SceSize)pos;
	return err;
}

static __attribute__((noinline)) int encodeGwDeliverReportAck(const WmsGwDeliverReportAck *ack, WmsRawTsData *outRaw)
{
	int err = WMS_OK;
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	outRaw->bytes[0] = ack->userDataHeaderPresent ? 0x40 : 0;
	outRaw->bytes[1] = (SceUInt8)ack->mask;
	int pos = 2;
	if ((ack->mask & 1) != 0) {
		outRaw->bytes[pos++] = (SceUInt8)ack->protocolId;
	}
	if ((ack->mask & 2) != 0) {
		pos += encodeDcs(&ack->dcs, outRaw->bytes + pos);
	}
	if ((ack->mask & 4) != 0) {
		if (calcGwUserDataSize(&ack->dcs, &ack->userData) <= 140) {
			pos += encodeGwUserData(&ack->dcs, &ack->userData, outRaw->bytes + pos);
		} else {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
	}
	outRaw->tpduType = WMS_TPDU_DELIVER_REPORT_ACK;
	outRaw->length = (SceSize)pos;
	return err;
}

static __attribute__((noinline)) int encodeGwDeliverReportError(const WmsGwDeliverReportError *rep, WmsRawTsData *outRaw)
{
	int err = WMS_OK;
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	outRaw->bytes[0] = rep->userDataHeaderPresent ? 0x40 : 0;
	outRaw->bytes[1] = (SceUInt8)rep->tpFailureCause;
	outRaw->bytes[2] = (SceUInt8)rep->mask;
	int pos = 3;
	if ((rep->mask & 1) != 0) {
		outRaw->bytes[pos++] = (SceUInt8)rep->protocolId;
	}
	if ((rep->mask & 2) != 0) {
		pos += encodeDcs(&rep->dcs, outRaw->bytes + pos);
	}
	if ((rep->mask & 4) != 0) {
		if (calcGwUserDataSize(&rep->dcs, &rep->userData) <= 140) {
			pos += encodeGwUserData(&rep->dcs, &rep->userData, outRaw->bytes + pos);
		} else {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
	}
	outRaw->tpduType = WMS_TPDU_DELIVER_REPORT_ERROR;
	outRaw->length = (SceSize)pos;
	return err;
}

static __attribute__((noinline)) int encodeGwSubmit(const WmsGwSubmit *sub, WmsRawTsData *outRaw)
{
	int err = WMS_OK;
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	SceUInt8 firstOctet = (SceUInt8)((sub->rejectDuplicates ? 0x04 : 0) | 0x01);
	if ((unsigned int)sub->validity.format > 3u) {
		return WMS_ERR_INVALID_VALIDITY_FORMAT;
	}
	firstOctet |= (SceUInt8)(sub->validity.format << 3);
	if (sub->statusReportRequest) {
		firstOctet |= 0x20;
	}
	if (sub->userDataHeaderPresent) {
		firstOctet |= 0x40;
	}
	if (sub->replyPath) {
		firstOctet |= 0x80;
	}
	outRaw->bytes[0] = firstOctet;
	outRaw->bytes[1] = (SceUInt8)sub->messageReference;
	int addrLen = wmsTsEncodeAddress(&sub->address, outRaw->bytes + 2);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = addrLen + 2;
	outRaw->bytes[pos++] = (SceUInt8)sub->protocolId;
	pos += encodeDcs(&sub->dcs, outRaw->bytes + pos);
	pos += encodeValidity(&sub->validity, outRaw->bytes + pos);
	if (calcGwUserDataSize(&sub->dcs, &sub->userData) <= 140) {
		pos += encodeGwUserData(&sub->dcs, &sub->userData, outRaw->bytes + pos);
	} else {
		err = WMS_ERR_INVALID_USER_DATA_SIZE;
	}
	outRaw->tpduType = WMS_TPDU_SUBMIT;
	outRaw->length = (SceSize)pos;
	return err;
}

static __attribute__((noinline)) int encodeGwSubmitReportAck(const WmsGwSubmitReportAck *ack, WmsRawTsData *outRaw)
{
	int err = WMS_OK;
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	outRaw->bytes[0] = (SceUInt8)((ack->userDataHeaderPresent ? 0x40 : 0) | 0x01);
	outRaw->bytes[1] = (SceUInt8)ack->mask;
	int tsLen = encodeTimestamp(&ack->timestamp, outRaw->bytes + 2);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	int pos = tsLen + 2;
	if ((ack->mask & 1) != 0) {
		outRaw->bytes[pos++] = (SceUInt8)ack->protocolId;
	}
	if ((ack->mask & 2) != 0) {
		pos += encodeDcs(&ack->dcs, outRaw->bytes + pos);
	}
	if ((ack->mask & 4) != 0) {
		if (calcGwUserDataSize(&ack->dcs, &ack->userData) <= 140) {
			pos += encodeGwUserData(&ack->dcs, &ack->userData, outRaw->bytes + pos);
		} else {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
	}
	outRaw->tpduType = WMS_TPDU_SUBMIT_REPORT_ACK;
	outRaw->length = (SceSize)pos;
	return err;
}

static __attribute__((noinline)) int encodeGwSubmitReportError(const WmsGwSubmitReportError *rep, WmsRawTsData *outRaw)
{
	int err = WMS_OK;
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	outRaw->bytes[0] = (SceUInt8)((rep->userDataHeaderPresent ? 0x40 : 0) | 0x01);
	outRaw->bytes[1] = (SceUInt8)rep->tpFailureCause;
	outRaw->bytes[2] = (SceUInt8)rep->mask;
	int tsLen = encodeTimestamp(&rep->timestamp, outRaw->bytes + 3);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	int pos = tsLen + 3;
	if ((rep->mask & 1) != 0) {
		outRaw->bytes[pos++] = (SceUInt8)rep->protocolId;
	}
	if ((rep->mask & 2) != 0) {
		pos += encodeDcs(&rep->dcs, outRaw->bytes + pos);
	}
	if ((rep->mask & 4) != 0) {
		if (calcGwUserDataSize(&rep->dcs, &rep->userData) <= 140) {
			pos += encodeGwUserData(&rep->dcs, &rep->userData, outRaw->bytes + pos);
		} else {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
	}
	outRaw->tpduType = WMS_TPDU_SUBMIT_REPORT_ERROR;
	outRaw->length = (SceSize)pos;
	return err;
}

static __attribute__((noinline)) int encodeGwStatusReport(const WmsGwStatusReport *sr, WmsRawTsData *outRaw)
{
	int err = WMS_OK;
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	SceUInt8 firstOctet = (SceUInt8)((sr->moreMessages ? 0 : 0x04) | 0x02);
	if (sr->statusReportQualifier) {
		firstOctet |= 0x20;
	}
	if (sr->userDataHeaderPresent) {
		firstOctet |= 0x40;
	}
	outRaw->bytes[0] = firstOctet;
	outRaw->bytes[1] = (SceUInt8)sr->messageReference;
	int addrLen = wmsTsEncodeAddress(&sr->address, outRaw->bytes + 2);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = addrLen + 2;
	int tsLen = encodeTimestamp(&sr->timestamp, outRaw->bytes + pos);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	pos += tsLen;
	tsLen = encodeTimestamp(&sr->dischargeTime, outRaw->bytes + pos);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	pos += tsLen;
	outRaw->bytes[pos++] = (SceUInt8)sr->tpStatus;
	outRaw->bytes[pos++] = (SceUInt8)sr->mask;
	if ((sr->mask & 1) != 0) {
		outRaw->bytes[pos++] = (SceUInt8)sr->protocolId;
	}
	if ((sr->mask & 2) != 0) {
		pos += encodeDcs(&sr->dcs, outRaw->bytes + pos);
	}
	if ((sr->mask & 4) != 0) {
		if (calcGwUserDataSize(&sr->dcs, &sr->userData) <= 140) {
			pos += encodeGwUserData(&sr->dcs, &sr->userData, outRaw->bytes + pos);
		} else {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
	}
	outRaw->tpduType = WMS_TPDU_STATUS_REPORT;
	outRaw->length = (SceSize)pos;
	return err;
}

static __attribute__((noinline)) int encodeGwCommand(const WmsGwCommand *cmd, WmsRawTsData *outRaw)
{
	sce_paf_memset(outRaw->bytes, 0, WMS_MAX_PDU_BYTES);
	SceUInt8 firstOctet = (SceUInt8)((cmd->statusReportRequest ? 0x20 : 0) | 0x02);
	if (cmd->userDataHeaderPresent) {
		firstOctet |= 0x40;
	}
	outRaw->bytes[0] = firstOctet;
	outRaw->bytes[1] = (SceUInt8)cmd->messageReference;
	outRaw->bytes[2] = (SceUInt8)cmd->protocolId;
	outRaw->bytes[3] = (SceUInt8)cmd->commandType;
	outRaw->bytes[4] = (SceUInt8)cmd->messageNumber;
	int addrLen = wmsTsEncodeAddress(&cmd->address, outRaw->bytes + 5);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = addrLen + 5;
	SceUInt8 copyLen = cmd->commandDataLen <= 157 ? cmd->commandDataLen : 157;
	outRaw->bytes[pos++] = copyLen;
	int maxCopy = 255 - pos;
	if (copyLen < maxCopy) {
		maxCopy = copyLen;
	}
	sce_paf_memcpy(outRaw->bytes + pos, cmd->commandData, maxCopy);
	outRaw->tpduType = WMS_TPDU_COMMAND;
	outRaw->length = (SceSize)(pos + cmd->commandDataLen);
	return WMS_OK;
}

/* Individual GW TPDU decoders */
static __attribute__((noinline)) int decodeGwDeliver(const WmsRawTsData *raw, WmsGwDeliver *outDel)
{
	if (raw == NULL || outDel == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	SceUInt8 first = raw->bytes[0];
	if ((first & 0x03) != 0) {
		return WMS_ERR_INVALID_TPDU_TYPE;
	}
	outDel->moreMessages = (first & 0x04) == 0;
	outDel->statusReportIndication = (first & 0x20) != 0;
	outDel->userDataHeaderPresent = (first & 0x40) != 0;
	outDel->replyPath = (first & 0x80) != 0;
	int addrLen = wmsTsDecodeAddress(raw->bytes + 1, &outDel->address);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = addrLen + 1;
	outDel->protocolId = raw->bytes[pos++];
	pos += decodeDcs(raw->bytes + pos, &outDel->dcs);
	if (outDel->dcs.alphabet != WMS_ALPHABET_DEFAULT_7BIT && outDel->protocolId == 95) {
		outDel->dcs.alphabet = WMS_ALPHABET_DEFAULT_7BIT;
		outDel->dcs.msgWaitingKind = WMS_MW_STORE;
		outDel->dcs.msgWaitingActive = true;
	}
	int tsLen = decodeTimestamp(raw->bytes + pos, &outDel->timestamp);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	pos += tsLen;
	SceUInt8 udl = raw->bytes[pos++];
	int udLen = decodeGwUserData(&outDel->dcs, udl, raw->bytes + pos,
				     outDel->userDataHeaderPresent, &outDel->userData);
	if (udLen > 140) {
		err = WMS_ERR_INVALID_USER_DATA_SIZE;
	}
	s_lastDecodedLength = (SceUInt32)(pos + udLen);
	return err;
}

static __attribute__((noinline)) int decodeGwDeliverReportAck(const WmsRawTsData *raw, WmsGwDeliverReportAck *outAck)
{
	if (raw == NULL || outAck == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	outAck->userDataHeaderPresent = (raw->bytes[0] & 0x40) != 0;
	outAck->mask = raw->bytes[1];
	int pos = 2;
	if ((outAck->mask & 1) != 0) {
		outAck->protocolId = raw->bytes[pos++];
	}
	if ((outAck->mask & 2) != 0) {
		pos += decodeDcs(raw->bytes + pos, &outAck->dcs);
	}
	if ((outAck->mask & 4) != 0) {
		SceUInt8 udl = raw->bytes[pos++];
		SceUInt32 udLen = (SceUInt32)decodeGwUserData(&outAck->dcs, udl, raw->bytes + pos,
							      outAck->userDataHeaderPresent, &outAck->userData);
		if (udLen > 140u) {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
		pos += (int)udLen;
	}
	s_lastDecodedLength = (SceUInt32)pos;
	return err;
}

static __attribute__((noinline)) int decodeGwDeliverReportError(const WmsRawTsData *raw, WmsGwDeliverReportError *outRep)
{
	if (raw == NULL || outRep == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	outRep->userDataHeaderPresent = (raw->bytes[0] & 0x40) != 0;
	outRep->tpFailureCause = raw->bytes[1];
	outRep->mask = raw->bytes[2];
	int pos = 3;
	if ((outRep->mask & 1) != 0) {
		outRep->protocolId = raw->bytes[pos++];
	}
	if ((outRep->mask & 2) != 0) {
		pos += decodeDcs(raw->bytes + pos, &outRep->dcs);
	}
	if ((outRep->mask & 4) != 0) {
		SceUInt8 udl = raw->bytes[pos++];
		SceUInt32 udLen = (SceUInt32)decodeGwUserData(&outRep->dcs, udl, raw->bytes + pos,
							      outRep->userDataHeaderPresent, &outRep->userData);
		if (udLen > 140u) {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
		pos += (int)udLen;
	}
	s_lastDecodedLength = (SceUInt32)pos;
	return err;
}

static __attribute__((noinline)) int decodeGwSubmit(const WmsRawTsData *raw, WmsGwSubmit *outSub)
{
	if (raw == NULL || outSub == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	SceUInt8 first = raw->bytes[0];
	outSub->rejectDuplicates = (first & 0x04) != 0;
	outSub->validity.format = (first >> 3) & 0x03;
	outSub->statusReportRequest = (first & 0x20) != 0;
	outSub->userDataHeaderPresent = (first & 0x40) != 0;
	outSub->replyPath = (first & 0x80) != 0;
	outSub->messageReference = raw->bytes[1];
	int addrLen = wmsTsDecodeAddress(raw->bytes + 2, &outSub->address);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = addrLen + 2;
	outSub->protocolId = raw->bytes[pos++];
	pos += decodeDcs(raw->bytes + pos, &outSub->dcs);
	int vpLen = decodeValidity(raw->bytes + pos, &outSub->validity);
	if (outSub->validity.format != WMS_VALIDITY_NONE && vpLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	pos += vpLen;
	SceUInt8 udl = raw->bytes[pos++];
	int udLen = decodeGwUserData(&outSub->dcs, udl, raw->bytes + pos,
				     outSub->userDataHeaderPresent, &outSub->userData);
	if (udLen > 140) {
		err = WMS_ERR_INVALID_USER_DATA_SIZE;
	}
	s_lastDecodedLength = (SceUInt32)(pos + udLen);
	return err;
}

static __attribute__((noinline)) int decodeGwSubmitReportAck(const WmsRawTsData *raw, WmsGwSubmitReportAck *outAck)
{
	if (raw == NULL || outAck == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	outAck->userDataHeaderPresent = (raw->bytes[0] & 0x40) != 0;
	outAck->mask = raw->bytes[1];
	int tsLen = decodeTimestamp(raw->bytes + 2, &outAck->timestamp);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = tsLen + 2;
	if ((outAck->mask & 1) != 0) {
		outAck->protocolId = raw->bytes[pos++];
	}
	if ((outAck->mask & 2) != 0) {
		pos += decodeDcs(raw->bytes + pos, &outAck->dcs);
	}
	if ((outAck->mask & 4) != 0) {
		SceUInt8 udl = raw->bytes[pos++];
		SceUInt32 udLen = (SceUInt32)decodeGwUserData(&outAck->dcs, udl, raw->bytes + pos,
							      outAck->userDataHeaderPresent, &outAck->userData);
		if (udLen > 140u) {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
		pos += (int)udLen;
	}
	s_lastDecodedLength = (SceUInt32)pos;
	return err;
}

static __attribute__((noinline)) int decodeGwSubmitReportError(const WmsRawTsData *raw, WmsGwSubmitReportError *outRep)
{
	if (raw == NULL || outRep == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	outRep->userDataHeaderPresent = (raw->bytes[0] & 0x40) != 0;
	outRep->tpFailureCause = raw->bytes[1];
	outRep->mask = raw->bytes[2];
	int tsLen = decodeTimestamp(raw->bytes + 3, &outRep->timestamp);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	int pos = tsLen + 3;
	if ((outRep->mask & 1) != 0) {
		outRep->protocolId = raw->bytes[pos++];
	}
	if ((outRep->mask & 2) != 0) {
		pos += decodeDcs(raw->bytes + pos, &outRep->dcs);
	}
	if ((outRep->mask & 4) != 0) {
		SceUInt8 udl = raw->bytes[pos++];
		SceUInt32 udLen = (SceUInt32)decodeGwUserData(&outRep->dcs, udl, raw->bytes + pos,
							      outRep->userDataHeaderPresent, &outRep->userData);
		if (udLen > 140u) {
			err = WMS_ERR_INVALID_USER_DATA_SIZE;
		}
		pos += (int)udLen;
	}
	s_lastDecodedLength = (SceUInt32)pos;
	return err;
}

static __attribute__((noinline)) int decodeGwStatusReport(const WmsRawTsData *raw, WmsGwStatusReport *outSr)
{
	if (raw == NULL || outSr == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	int err = WMS_OK;
	SceUInt8 first = raw->bytes[0];
	outSr->moreMessages = (first & 0x04) == 0;
	outSr->statusReportQualifier = (first & 0x20) != 0;
	outSr->userDataHeaderPresent = (first & 0x40) != 0;
	outSr->messageReference = raw->bytes[1];
	int addrLen = wmsTsDecodeAddress(raw->bytes + 2, &outSr->address);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	int pos = addrLen + 2;
	int tsLen = decodeTimestamp(raw->bytes + pos, &outSr->timestamp);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	pos += tsLen;
	tsLen = decodeTimestamp(raw->bytes + pos, &outSr->dischargeTime);
	if (tsLen == 0) {
		return WMS_ERR_INVALID_PARM_VALUE;
	}
	pos += tsLen;
	outSr->tpStatus = raw->bytes[pos++];
	outSr->mask = raw->bytes[pos++];
	outSr->protocolId = 0;
	outSr->userData.dataLength = 0;
	if (outSr->mask == 0xFF || outSr->mask == 0) {
		outSr->mask = 0;
	} else {
		if ((outSr->mask & 1) != 0) {
			outSr->protocolId = raw->bytes[pos++];
		}
		if ((outSr->mask & 2) != 0) {
			pos += decodeDcs(raw->bytes + pos, &outSr->dcs);
		}
		if ((outSr->mask & 4) != 0) {
			SceUInt8 udl = raw->bytes[pos++];
			int udLen = decodeGwUserData(&outSr->dcs, udl, raw->bytes + pos,
						     outSr->userDataHeaderPresent, &outSr->userData);
			if (udLen > 140) {
				err = WMS_ERR_INVALID_USER_DATA_SIZE;
			}
			pos += udLen;
		}
	}
	s_lastDecodedLength = (SceUInt32)pos;
	return err;
}

static __attribute__((noinline)) int decodeGwCommand(const WmsRawTsData *raw, WmsGwCommand *outCmd)
{
	if (raw == NULL || outCmd == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	SceUInt8 first = raw->bytes[0];
	outCmd->statusReportRequest = (first & 0x20) != 0;
	outCmd->userDataHeaderPresent = (first & 0x40) != 0;
	outCmd->messageReference = raw->bytes[1];
	outCmd->protocolId = raw->bytes[2];
	outCmd->commandType = raw->bytes[3];
	outCmd->messageNumber = raw->bytes[4];
	int addrLen = wmsTsDecodeAddress(raw->bytes + 5, &outCmd->address);
	if (addrLen == 0) {
		return WMS_ERR_INVALID_PARM_SIZE;
	}
	SceUInt8 len = raw->bytes[addrLen + 5];
	if (len > 157) {
		len = 157;
	}
	outCmd->commandDataLen = len;
	sce_paf_memcpy(outCmd->commandData, raw->bytes + addrLen + 6, len);
	s_lastDecodedLength = (SceUInt32)(addrLen + 6);
	return WMS_OK;
}

} /* namespace */

/* Public LibWMS helpers */
int wmsTsBcdToAscii(const SceUInt8 *bcdDigits, int count, char *outAscii)
{
	int ok = 1;
	for (int i = 0; i < count; ++i) {
		switch (bcdDigits[i]) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
		case 9:
			outAscii[i] = (char)('0' + bcdDigits[i]);
			break;
		case 10:
			outAscii[i] = '*';
			break;
		case 11:
			outAscii[i] = '#';
			break;
		case 12:
			outAscii[i] = 'a';
			break;
		case 13:
			outAscii[i] = 'b';
			break;
		case 14:
			outAscii[i] = 'c';
			break;
		default:
			ok = 0;
			break;
		}
		if (!ok) {
			break;
		}
	}
	return ok;
}

int wmsTsIsValidAsciiDigits(const char *digits, int count)
{
	for (int i = 0; i < count; ++i) {
		char ch = digits[i];
		if ((sce_paf_look_ctype_table(ch) & 4) == 0 &&
		    ch != '#' && ch != '*' && ch != 'a' && ch != 'b' && ch != 'c') {
			return 0;
		}
	}
	return 1;
}

int wmsTsPackGsm7(const SceUInt8 *septets, SceUInt16 septetCount, SceUInt16 shiftBits,
		  SceUInt16 maxOctets, SceUInt8 *outOctets)
{
	if (septets == NULL || outOctets == NULL) {
		return 0;
	}
	SceUInt16 srcIdx = 0;
	SceUInt16 dstIdx = 0;
	SceUInt16 shift = (SceUInt16)(shiftBits % 7);

	if (shift != 0) {
		outOctets[0] |= (SceUInt8)(septets[0] << shift);
		shift = (SceUInt16)(8 - shift);
		dstIdx = 1;
		if (shift == 7) {
			shift = 0;
			srcIdx = 1;
		}
	}

	while (dstIdx < maxOctets && srcIdx < septetCount) {
		SceUInt8 cur = (SceUInt8)(septets[srcIdx] >> shift);
		outOctets[dstIdx] = cur;
		SceUInt16 nextSrc = (SceUInt16)(srcIdx + 1);
		if (srcIdx + 1 < septetCount) {
			outOctets[dstIdx] = (SceUInt8)(cur | (septets[srcIdx + 1] << (7 - shift)));
			shift = (SceUInt16)(shift + 1);
			if (shift == 7) {
				shift = 0;
				nextSrc = (SceUInt16)(nextSrc + 1);
			}
		}
		++dstIdx;
		srcIdx = nextSrc;
	}
	return dstIdx;
}

int wmsTsUnpackGsm7(const SceUInt8 *octets, SceUInt8 septetCount, SceUInt8 maxSeptets,
		    SceInt16 shiftBits, SceUInt8 *outSeptets)
{
	if (octets == NULL || outSeptets == NULL) {
		return 0;
	}
	SceUInt16 srcIdx = (shiftBits != 0) ? 1 : 0;
	SceUInt16 shift = (SceUInt16)shiftBits;
	SceUInt8 dstIdx = 0;

	if (shift == 7) {
		shift = 0;
		outSeptets[0] = (SceUInt8)(octets[0] >> 1);
		dstIdx = 1;
	}

	while (dstIdx < maxSeptets && dstIdx < septetCount) {
		SceUInt8 val = (SceUInt8)((octets[srcIdx] << shift) & 0x7F);
		if (srcIdx != 0) {
			val |= (SceUInt8)(octets[srcIdx - 1] >> (8 - shift));
		}
		outSeptets[dstIdx] = val;
		++dstIdx;
		++shift;
		if (shift == 7) {
			shift = 0;
			if (dstIdx >= maxSeptets) {
				return (SceUInt8)srcIdx;
			}
			outSeptets[dstIdx] = (SceUInt8)(octets[srcIdx] >> 1);
			++dstIdx;
		}
		++srcIdx;
	}
	return (SceUInt8)srcIdx;
}

int wmsTsEncodeAddress(const WmsAddress *address, SceUInt8 *outBytes)
{
	if (address->digitCount > 20) {
		return 0;
	}
	if (address->numberType == WMS_NUMBER_ALPHANUMERIC) {
		outBytes[0] = (SceUInt8)((7 * address->digitCount + 3) / 4);
	} else {
		outBytes[0] = address->digitCount;
	}
	outBytes[1] = 0x80;
	outBytes[1] |= (SceUInt8)(address->numberType << 4);
	outBytes[1] |= (SceUInt8)address->numberPlan;
	if (address->numberType == WMS_NUMBER_ALPHANUMERIC) {
		return (SceUInt8)(wmsTsPackGsm7(address->digits, address->digitCount, 0, 20,
						outBytes + 2) + 2);
	}

	SceUInt8 dstIdx = 2;
	SceUInt8 srcIdx = 0;
	while (srcIdx < address->digitCount) {
		SceUInt8 lo = (SceUInt8)(address->digits[srcIdx] & 0x0F);
		outBytes[dstIdx] = lo;
		SceUInt8 next = (SceUInt8)(srcIdx + 1);
		if (next == address->digitCount) {
			outBytes[dstIdx] = (SceUInt8)(lo | 0xF0);
		} else {
			outBytes[dstIdx] = (SceUInt8)(lo | (address->digits[next] << 4));
		}
		srcIdx = (SceUInt8)(next + 1);
		dstIdx = (SceUInt8)(dstIdx + 1);
	}
	return dstIdx;
}

int wmsTsEncodeScAddress(const WmsAddress *address, SceUInt8 *outBytes)
{
	int len = wmsTsEncodeAddress(address, outBytes);
	outBytes[0] = (SceUInt8)(len - 1);
	if (outBytes[0] < 2 || outBytes[0] > 11) {
		return 0;
	}
	return len;
}

int wmsTsDecodeAddress(const SceUInt8 *bytes, WmsAddress *outAddress)
{
	SceUInt8 count = bytes[0];
	if (count > 20) {
		return 0;
	}
	outAddress->digitCount = count;
	outAddress->digitMode = WMS_DIGIT_MODE_4_BIT;
	outAddress->numberType = (bytes[1] >> 4) & 0x07;
	outAddress->numberPlan = bytes[1] & 0x0F;

	if (outAddress->numberType == WMS_NUMBER_ALPHANUMERIC) {
		outAddress->digitMode = WMS_DIGIT_MODE_8_BIT;
		SceUInt8 septets = (SceUInt8)((4 * count) / 7);
		outAddress->digitCount = septets;
		wmsTsUnpackGsm7(bytes + 2, septets, 20, 0, outAddress->digits);
		return (SceUInt8)((((int)count + 1) / 2) + 2);
	}

	SceUInt8 srcIdx = 2;
	SceUInt8 dstIdx = 0;
	while (dstIdx < count) {
		outAddress->digits[dstIdx++] = (SceUInt8)(bytes[srcIdx] & 0x0F);
		outAddress->digits[dstIdx++] = (SceUInt8)(bytes[srcIdx] >> 4);
		++srcIdx;
	}
	return srcIdx;
}

int wmsTsDecodeScAddress(const SceUInt8 *bytes, WmsAddress *outAddress)
{
	if (bytes == NULL || outAddress == NULL) {
		return 0;
	}
	SceUInt8 octets = bytes[0];
	if (octets < 2 || octets > 11) {
		return 0;
	}
	SceUInt8 temp[12];
	sce_paf_memcpy(temp, bytes, octets + 1);
	SceUInt8 twice = (SceUInt8)(2 * temp[0]);
	temp[0] = (SceUInt8)(twice - 2);
	if ((bytes[bytes[0]] & 0xF0) == 0xF0) {
		temp[0] = (SceUInt8)(twice - 3);
	}
	return wmsTsDecodeAddress(temp, outAddress);
}

int wmsTsEncode(const WmsClientTsData *clientData, WmsRawTsData *outRawData)
{
	if (clientData == NULL || outRawData == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	ensureWmsTsInit();

	int err;
	switch (clientData->format) {
	case WMS_FORMAT_CDMA:
	case WMS_FORMAT_ANALOG_CLI:
	case WMS_FORMAT_ANALOG_VOICE_MAIL:
	case WMS_FORMAT_ANALOG_SMS:
	case WMS_FORMAT_ANALOG_AWISMS:
	case WMS_FORMAT_MWI:
		err = wmsTsEncodeCdma(&clientData->u.cdma, outRawData);
		break;
	case WMS_FORMAT_GW_PP:
		outRawData->tpduType = clientData->u.gwPp.tpduType;
		switch (clientData->u.gwPp.tpduType) {
		case WMS_TPDU_DELIVER:
			err = encodeGwDeliver(&clientData->u.gwPp.u.deliver, outRawData);
			break;
		case WMS_TPDU_DELIVER_REPORT_ACK:
			err = encodeGwDeliverReportAck(&clientData->u.gwPp.u.deliverReportAck,
						       outRawData);
			break;
		case WMS_TPDU_DELIVER_REPORT_ERROR:
			err = encodeGwDeliverReportError(&clientData->u.gwPp.u.deliverReportError,
							 outRawData);
			break;
		case WMS_TPDU_SUBMIT:
			err = encodeGwSubmit(&clientData->u.gwPp.u.submit, outRawData);
			break;
		case WMS_TPDU_SUBMIT_REPORT_ACK:
			err = encodeGwSubmitReportAck(&clientData->u.gwPp.u.submitReportAck,
						      outRawData);
			break;
		case WMS_TPDU_SUBMIT_REPORT_ERROR:
			err = encodeGwSubmitReportError(&clientData->u.gwPp.u.submitReportError,
							outRawData);
			break;
		case WMS_TPDU_STATUS_REPORT:
			err = encodeGwStatusReport(&clientData->u.gwPp.u.statusReport, outRawData);
			break;
		case WMS_TPDU_COMMAND:
			err = encodeGwCommand(&clientData->u.gwPp.u.command, outRawData);
			break;
		default:
			err = WMS_ERR_INVALID_TPDU_TYPE;
			break;
		}
		break;
	default:
		err = WMS_ERR_UNSUPPORTED;
		break;
	}
	outRawData->format = clientData->format;
	return err;
}

int wmsTsDecode(const WmsRawTsData *rawData, WmsClientTsData *outClientData)
{
	if (rawData == NULL || outClientData == NULL) {
		return WMS_ERR_NULL_PTR;
	}
	ensureWmsTsInit();

	int err;
	switch (rawData->format) {
	case WMS_FORMAT_CDMA:
	case WMS_FORMAT_ANALOG_CLI:
	case WMS_FORMAT_ANALOG_VOICE_MAIL:
	case WMS_FORMAT_ANALOG_SMS:
	case WMS_FORMAT_ANALOG_AWISMS:
	case WMS_FORMAT_MWI:
		err = wmsTsDecodeCdma(rawData, &outClientData->u.cdma);
		break;
	case WMS_FORMAT_GW_PP:
		outClientData->u.gwPp.tpduType = rawData->tpduType;
		switch (rawData->tpduType) {
		case WMS_TPDU_DELIVER:
			err = decodeGwDeliver(rawData, &outClientData->u.gwPp.u.deliver);
			break;
		case WMS_TPDU_DELIVER_REPORT_ACK:
			err = decodeGwDeliverReportAck(rawData,
						       &outClientData->u.gwPp.u.deliverReportAck);
			break;
		case WMS_TPDU_DELIVER_REPORT_ERROR:
			err = decodeGwDeliverReportError(rawData,
							 &outClientData->u.gwPp.u.deliverReportError);
			break;
		case WMS_TPDU_SUBMIT:
			err = decodeGwSubmit(rawData, &outClientData->u.gwPp.u.submit);
			break;
		case WMS_TPDU_SUBMIT_REPORT_ACK:
			err = decodeGwSubmitReportAck(rawData,
						      &outClientData->u.gwPp.u.submitReportAck);
			break;
		case WMS_TPDU_SUBMIT_REPORT_ERROR:
			err = decodeGwSubmitReportError(rawData,
							&outClientData->u.gwPp.u.submitReportError);
			break;
		case WMS_TPDU_STATUS_REPORT:
			err = decodeGwStatusReport(rawData,
						   &outClientData->u.gwPp.u.statusReport);
			break;
		case WMS_TPDU_COMMAND:
			err = decodeGwCommand(rawData, &outClientData->u.gwPp.u.command);
			break;
		default:
			err = WMS_ERR_INVALID_TPDU_TYPE;
			break;
		}
		break;
	default:
		err = WMS_ERR_UNSUPPORTED;
		break;
	}
	outClientData->format = rawData->format;
	return err;
}

/* Bitwise pack/unpack helpers (0x813F3AC4..0x813F3DBB) */
void wmsBitPackByte(SceUInt8 value, SceUInt8 *buffer, SceUInt16 bitOffset, SceUInt16 bitLength)
{
	int shift = bitOffset % 8;
	int idx = (bitOffset + bitLength - 1) / 8;
	SceUInt8 mask = (SceUInt8)(0xFF >> shift);

	if ((SceUInt16)(8 - shift) < bitLength) {
		int rem = bitLength - (8 - shift);
		buffer[idx - 1] = (SceUInt8)(((value >> rem) & mask) | (buffer[idx - 1] & ~mask));
		SceUInt8 loMask = (SceUInt8)(0xFF << (8 - rem));
		buffer[idx] = (SceUInt8)(((value << (8 - rem)) & loMask) | (buffer[idx] & ~loMask));
	} else {
		SceUInt8 fieldMask = (SceUInt8)((0xFF << (8 - (shift + bitLength))) & mask);
		buffer[idx] = (SceUInt8)(((value << (8 - shift - bitLength)) & fieldMask) |
					 (buffer[idx] & ~fieldMask));
	}
}

void wmsBitPackWord(SceUInt16 value, SceUInt8 *buffer, SceUInt16 bitOffset, SceUInt16 bitLength)
{
	SceUInt16 endBit = (SceUInt16)(bitOffset + bitLength - 1);
	int idx = endBit / 8;
	SceUInt16 endShift = (SceUInt16)(endBit % 8);
	SceUInt16 startShift = (bitLength <= endShift) ? (SceUInt16)(endShift - bitLength + 1) : 0;
	SceUInt8 mask = (SceUInt8)((0xFF >> startShift) & (0xFF << (7 - endShift)));

	buffer[idx] = (SceUInt8)(((value << (7 - endShift)) & mask) | (buffer[idx] & ~mask));
	SceUInt16 bitsWritten = (SceUInt16)(endShift - startShift + 1);
	SceUInt16 val = (SceUInt16)(value >> bitsWritten);

	if (bitLength > bitsWritten) {
		SceUInt16 rem = (SceUInt16)(bitLength - bitsWritten);
		SceUInt8 *p = buffer + idx - 1;
		while (rem >= 8) {
			*p-- = (SceUInt8)(val & 0xFF);
			rem = (SceUInt16)(rem - 8);
			val = (SceUInt16)(val >> 8);
		}
		if (rem > 0) {
			SceUInt8 m = (SceUInt8)(0xFF << rem);
			*p = (SceUInt8)((val & ~m) | (*p & m));
		}
	}
}

SceUInt8 wmsBitUnpackByte(const SceUInt8 *buffer, SceUInt16 bitOffset, SceUInt16 bitLength)
{
	int byteIdx = bitOffset >> 3;
	SceUInt8 first = buffer[byteIdx];
	SceUInt16 shift = (SceUInt16)(bitOffset % 8);
	int endBit = shift + bitLength;
	int rshift = 8 - endBit;

	if (endBit >= 8) {
		SceUInt8 val = first;
		if (shift != 0) {
			val = (SceUInt8)(((SceUInt8)(0xFF << (8 - ((8 - shift) & 7))) >> shift) & first);
		}
		SceUInt16 rem = (SceUInt16)(endBit - 8);
		if (rem != 0) {
			return (SceUInt8)((val << rem) | (buffer[byteIdx + 1] >> (8 - rem)));
		}
		return val;
	}
	SceUInt8 val = first;
	if (bitLength != 8) {
		val = (SceUInt8)(((SceUInt8)(0xFF << (8 - (bitLength & 7))) >> shift) & first);
	}
	if (rshift >= 0) {
		return (SceUInt8)(val >> rshift);
	}
	return (SceUInt8)(val << (-rshift));
}

SceUInt16 wmsBitUnpackWord(const SceUInt8 *buffer, SceUInt16 bitOffset, SceUInt16 bitLength)
{
	int byteIdx = bitOffset >> 3;
	SceUInt8 first = buffer[byteIdx];
	SceUInt16 shift = (SceUInt16)(bitOffset % 8);
	int endBit = shift + bitLength;
	int rshift = 8 - endBit;

	if (endBit >= 8) {
		SceUInt8 val = first;
		if (shift != 0) {
			val = (SceUInt8)(((SceUInt8)(0xFF << (8 - ((8 - shift) & 7))) >> shift) & first);
		}
		SceUInt16 rem = (SceUInt16)(endBit - 8);
		SceUInt16 result = val;
		const SceUInt8 *p = buffer + byteIdx + 1;
		while (rem >= 8) {
			result = (SceUInt16)((result << 8) | *p++);
			rem = (SceUInt16)(rem - 8);
		}
		if (rem > 0) {
			result = (SceUInt16)((result << rem) | (*p >> (8 - rem)));
		}
		return result;
	}
	SceUInt8 val = first;
	if (bitLength != 8) {
		val = (SceUInt8)(((SceUInt8)(0xFF << (8 - (bitLength & 7))) >> shift) & first);
	}
	if (rshift >= 0) {
		return (SceUInt16)(val >> rshift);
	}
	return (SceUInt16)(val << (-rshift));
}

} /* namespace telephony */
