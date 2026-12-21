/*
 * tel_sms_pdu_transcoder.cpp: TelSmsPduGeneratorFactory, TelSmsPduParserFactory,
 * telConvertSubmitPduToLoopbackDeliver, TelSmsPduGenerator, and TelSmsPduParser.
 * 3.650.011-CEX: 0x813ED8B8..0x813EDF75, 0x813F2AA0..0x813F3AC3.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <datetime/datetime.h>
#include <common/string_util.h>
#include "tel_sms_pdu_transcoder.h"

extern "C" {
void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);
void *ScePafMisc_C11CB5E4(void *out, const void *src, int encoding);
size_t ScePafMisc_40753A45(const void *encoded);
const char *ScePafMisc_A7C6AF5C(const void *encoded);
void ScePafMisc_B45A7521(void *encoded);
void *ScePafMisc_7709D1B2(void *out, const paf::wstring *src, int encoding);
size_t ScePafMisc_183DD5C3(const void *encoded);
const wchar_t *ScePafMisc_53948F03(const void *encoded);
paf::wstring *ScePafMisc_1BE491D4(paf::wstring *out, const void *encoded);
void *ScePafMisc_E13019F7(void *out, const void *src, int encoding);
void *ScePafMisc_DCBA2BD4(void *out, const void *src, int encoding);
int sce_paf_rand(void);
}

namespace telephony {

namespace {

static const int kTelErrPduFailed = (int)0x8010280Au;

static SceUInt8 toBcd(int value)
{
	return (SceUInt8)(((value / 10) * 16) + (value % 10));
}

static int fromBcd(SceUInt8 bcd)
{
	return (int)(((bcd >> 4) * 10) + (bcd & 0x0F));
}

/* Fill current UTC timestamp into WmsTimestamp in semi-octet BCD (0x813EDD60). */
static __attribute__((noinline)) void fillUtcBcdTimestamp(WmsTimestamp *outTimestamp)
{
	paf::datetime::DateTime now;
	now.UTC();
	outTimestamp->year = toBcd((int)(now.m_year % 100));
	outTimestamp->month = toBcd((int)now.m_month);
	outTimestamp->day = toBcd((int)now.m_day);
	outTimestamp->hour = toBcd((int)now.m_hour);
	outTimestamp->minute = toBcd((int)now.m_minute);
	outTimestamp->second = toBcd((int)now.m_second);
	outTimestamp->timezone = 36;
}

static int mapShiftLang(int wmsLang)
{
	switch (wmsLang) {
	case 2:
		return 1;
	case 3:
		return 2;
	default:
		return 0;
	}
}

} /* namespace */

/* TelSmsPduGeneratorFactory::Create (0x813ED8B8) */
TelephonyResult TelSmsPduGeneratorFactory::Create(int factoryType,
						  TelSmsPduGenerator **outGenerator)
{
	TelephonyResult res;

	switch (factoryType) {
	case TEL_SMS_FACTORY_NONE:
		break;
	case TEL_SMS_FACTORY_GSM: {
		TelSmsPduGenerator *gen = new (telGetAllocator()) TelSmsPduGenerator();
		*outGenerator = gen;
		gen->Initialize(TEL_SMS_TRANSCODER_GSM);
		break;
	}
	case TEL_SMS_FACTORY_CDMA: {
		TelSmsPduGenerator *gen = new (telGetAllocator()) TelSmsPduGenerator();
		*outGenerator = gen;
		gen->Initialize(TEL_SMS_TRANSCODER_CDMA);
		break;
	}
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}

	return res;
}

/* TelSmsPduParserFactory::Create (0x813ED964) */
TelephonyResult TelSmsPduParserFactory::Create(int factoryType,
					       TelSmsPduParser **outParser)
{
	TelephonyResult res;

	switch (factoryType) {
	case TEL_SMS_FACTORY_NONE:
		break;
	case TEL_SMS_FACTORY_GSM: {
		TelSmsPduParser *parser = new (telGetAllocator()) TelSmsPduParser();
		*outParser = parser;
		parser->Initialize(TEL_SMS_TRANSCODER_GSM);
		break;
	}
	case TEL_SMS_FACTORY_CDMA: {
		TelSmsPduParser *parser = new (telGetAllocator()) TelSmsPduParser();
		*outParser = parser;
		parser->Initialize(TEL_SMS_TRANSCODER_CDMA);
		break;
	}
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}

	return res;
}

/* telConvertSubmitPduToLoopbackDeliver (0x813EDA10) */
TelephonyResult telConvertSubmitPduToLoopbackDeliver(const TelPhoneNumber &senderNumber,
						     TelSmsProtocolDataUnit *inOutPdu,
						     TelPhoneNumber *outDestinationNumber)
{
	TelephonyResult res;
	SceUInt8 pduBuf[255];
	memset(pduBuf, 0, sizeof(pduBuf));
	inOutPdu->GetBytes(pduBuf, inOutPdu->GetLength());

	WmsRawTsData submitRaw;
	submitRaw.format = WMS_FORMAT_GW_PP;
	submitRaw.tpduType = WMS_TPDU_SUBMIT;
	submitRaw.length = inOutPdu->GetLength() - 1;
	sce_paf_memcpy(submitRaw.bytes, pduBuf + 1, submitRaw.length);

	WmsClientTsData submitTs;
	if (wmsTsDecode(&submitRaw, &submitTs) != WMS_OK) {
		return TelephonyResult(kTelErrPduFailed);
	}

	char destAscii[33];
	memset(destAscii, 0, sizeof(destAscii));
	WmsGwSubmit &sub = submitTs.u.gwPp.u.submit;
	sub.address.digits[sub.address.digitCount] = 0;
	wmsTsBcdToAscii(sub.address.digits, sub.address.digitCount, destAscii);
	outDestinationNumber->SetDigits(destAscii);

	WmsClientTsData deliverTs;
	deliverTs.format = WMS_FORMAT_GW_PP;
	deliverTs.u.gwPp.tpduType = WMS_TPDU_DELIVER;
	WmsGwDeliver &del = deliverTs.u.gwPp.u.deliver;
	del.moreMessages = false;
	del.replyPath = false;
	del.userDataHeaderPresent = sub.userDataHeaderPresent;
	del.statusReportIndication = false;

	SceUInt8 encodedSender[16];
	ScePafMisc_C11CB5E4(encodedSender, senderNumber.GetDigits(), 1);
	del.address.digitMode = WMS_DIGIT_MODE_4_BIT;
	del.address.numberType = WMS_NUMBER_UNKNOWN;
	del.address.numberPlan = 1;
	del.address.digitCount = (SceUInt8)ScePafMisc_40753A45(encodedSender);
	sce_paf_memset(del.address.digits, 0, sizeof(del.address.digits));
	sce_paf_memcpy(del.address.digits, ScePafMisc_A7C6AF5C(encodedSender),
		       del.address.digitCount);

	del.protocolId = sub.protocolId;
	del.dcs = sub.dcs;
	del.userDataHeaderPresent = sub.userDataHeaderPresent;
	fillUtcBcdTimestamp(&del.timestamp);

	del.userData.dataLength = sub.userData.dataLength;
	sce_paf_memset(del.userData.bytes, 0, sizeof(del.userData.bytes));
	sce_paf_memcpy(del.userData.bytes, sub.userData.bytes, del.userData.dataLength);

	SceUInt8 hdrCount = sub.userData.headerCount;
	del.userData.headerCount = hdrCount;
	for (int i = 0; i < hdrCount; ++i) {
		const WmsUdhHeader &srcHdr = sub.userData.headers[i];
		WmsUdhHeader &dstHdr = del.userData.headers[i];
		dstHdr.headerId = srcHdr.headerId;
		switch (srcHdr.headerId) {
		case WMS_UDH_CONCAT_8:
			dstHdr.u.concat8 = srcHdr.u.concat8;
			break;
		case WMS_UDH_CONCAT_16:
			dstHdr.u.concat16 = srcHdr.u.concat16;
			break;
		case WMS_UDH_NAT_LANG_SINGLE_SHIFT:
		case WMS_UDH_NAT_LANG_LOCKING_SHIFT:
			dstHdr.u.natLangShiftTable = srcHdr.u.natLangShiftTable;
			break;
		default:
			break;
		}
	}

	WmsRawTsData deliverRaw;
	if (wmsTsEncode(&deliverTs, &deliverRaw) != WMS_OK) {
		res = TelephonyResult(kTelErrPduFailed);
	} else {
		SceUInt8 outBuf[255];
		memset(outBuf, 0, sizeof(outBuf));

		WmsAddress scAddr;
		scAddr.digitMode = WMS_DIGIT_MODE_4_BIT;
		scAddr.numberType = WMS_NUMBER_UNKNOWN;
		scAddr.numberPlan = 1;
		scAddr.digitCount = 6;
		sce_paf_memset(scAddr.digits, 0, sizeof(scAddr.digits));
		sce_paf_memcpy(scAddr.digits, "999999", scAddr.digitCount);

		int scLen = wmsTsEncodeScAddress(&scAddr, outBuf);
		sce_paf_memcpy(outBuf + scLen, deliverRaw.bytes, deliverRaw.length);
		inOutPdu->SetBytes(outBuf, (SceSize)(scLen + deliverRaw.length));
	}

	ScePafMisc_B45A7521(encodedSender);
	return res;
}

/* TelSmsPduGenerator (0x813F2AA0..0x813F3057) */
__attribute__((noinline)) TelSmsPduGenerator::TelSmsPduGenerator()
{
}

__attribute__((noinline)) TelephonyResult TelSmsPduGenerator::Initialize(int mode)
{
	TelephonyResult res;

	switch (mode) {
	case TEL_SMS_TRANSCODER_GSM:
		m_wmsFormat = WMS_FORMAT_GW_PP;
		break;
	case TEL_SMS_TRANSCODER_CDMA:
		m_wmsFormat = WMS_FORMAT_CDMA;
		m_cdmaMessageId = (SceUInt16)(sce_paf_rand() % 0xFFFF);
		break;
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}

	return res;
}

TelephonyResult TelSmsPduGenerator::BuildCdmaSubmit(const TelSmsMessage &message,
						    WmsClientTsData *outTsData)
{
	TelephonyResult res;
	WmsCdmaBearerData &cdma = outTsData->u.cdma;

	outTsData->format = m_wmsFormat;
	cdma.mask = 0x2001u;
	cdma.messageId.type = 2;
	cdma.messageId.udhPresent = false;
	cdma.displayMode = 4;

	SceUInt16 msgId = m_cdmaMessageId;
	cdma.messageId.idNumber = msgId;
	if (msgId == 0xFFFF) {
		m_cdmaMessageId = 0;
	} else {
		m_cdmaMessageId = (SceUInt16)(msgId + 1);
	}

	SceUInt8 encodedBody[16];
	ScePafMisc_7709D1B2(encodedBody, &message.GetBody(), 2);
	SceUInt8 byteLen = (SceUInt8)(2 * ScePafMisc_183DD5C3(encodedBody));
	cdma.userData.dataLength = byteLen;

	if (byteLen > WMS_MAX_CDMA_USER_DATA) {
		res = TelephonyResult(kTelErrPduFailed);
	} else {
		sce_paf_memset(cdma.userData.bytes, 0, sizeof(cdma.userData.bytes));
		sce_paf_memcpy(cdma.userData.bytes, ScePafMisc_53948F03(encodedBody),
			       cdma.userData.dataLength);
		cdma.userData.encoding = WMS_CDMA_ENC_UNICODE;

		paf::wstring wideBody;
		ScePafMisc_1BE491D4(&wideBody, encodedBody);
		cdma.userData.numCharacters = (SceUInt8)wideBody.length();
		cdma.userData.paddingBits = 0;
		cdma.mask |= 0x02u;
	}

	ScePafMisc_B45A7521(encodedBody);
	return res;
}

TelephonyResult TelSmsPduGenerator::BuildGsmAddress(const TelSmsMessage &message,
						    WmsClientTsData *outTsData)
{
	TelephonyResult res;
	const TelPhoneNumber &phone = message.GetFirstPeer().GetAddress().GetNumber();
	TelPhoneNumber copy(phone);

	SceUInt8 encodedAddr[16];
	ScePafMisc_C11CB5E4(encodedAddr, copy.GetDigits(), 1);
	const char *digits = ScePafMisc_A7C6AF5C(encodedAddr);
	int len = (int)ScePafMisc_40753A45(encodedAddr);

	if (wmsTsIsValidAsciiDigits(digits, len) == 0) {
		res = TelephonyResult(kTelErrPduFailed);
	} else {
		WmsAddress &addr = outTsData->u.gwPp.u.submit.address;
		addr.digitMode = WMS_DIGIT_MODE_4_BIT;
		addr.numberType = WMS_NUMBER_UNKNOWN;
		addr.numberPlan = 1;
		addr.digitCount = (SceUInt8)len;
		if (addr.digitCount > WMS_MAX_ADDRESS_DIGITS) {
			res = TelephonyResult(kTelErrPduFailed);
		} else {
			sce_paf_memset(addr.digits, 0, sizeof(addr.digits));
			sce_paf_memcpy(addr.digits, ScePafMisc_A7C6AF5C(encodedAddr),
				       addr.digitCount);
		}
	}

	ScePafMisc_B45A7521(encodedAddr);
	return res;
}

TelephonyResult TelSmsPduGenerator::BuildGsmUserData(const TelSmsMessage &message,
						     WmsClientTsData *outTsData)
{
	TelephonyResult res;
	WmsGwSubmit &sub = outTsData->u.gwPp.u.submit;

	sub.userDataHeaderPresent = false;
	sub.dcs.messageClass = 4;
	sub.dcs.isCompressed = false;
	sub.dcs.alphabet = WMS_ALPHABET_UCS2;
	sub.dcs.msgWaitingKind = WMS_MW_NONE;
	sub.dcs.msgWaitingActive = false;
	sub.dcs.msgWaitingType = 0;
	sub.dcs.rawDcs = 0;
	sub.userData.headerCount = 0;
	sce_paf_memset(sub.userData.bytes, 0, sizeof(sub.userData.bytes));

	SceUInt8 encodedBody[16];
	ScePafMisc_7709D1B2(encodedBody, &message.GetBody(), 2);

	if (message.NeedsUcs2Encoding()) {
		size_t charLen = ScePafMisc_183DD5C3(encodedBody);
		if ((unsigned int)(2 * charLen) > WMS_MAX_GW_USER_DATA) {
			res = TelephonyResult(kTelErrPduFailed);
		} else {
			sub.userData.dataLength = (SceUInt16)(2 * charLen);
			for (size_t i = 0; i < charLen; ++i) {
				const wchar_t *src = ScePafMisc_53948F03(encodedBody);
				SceUInt16 ch = (SceUInt16)src[i];
				sub.userData.bytes[i * 2] = (SceUInt8)(ch >> 8);
				sub.userData.bytes[i * 2 + 1] = (SceUInt8)(ch & 0xFF);
			}
		}
	} else {
		sub.dcs.alphabet = WMS_ALPHABET_DEFAULT_7BIT;
		paf::wstring wideBody;
		ScePafMisc_1BE491D4(&wideBody, encodedBody);
		SceUInt16 encLen = TelSmsMessageHelper::GetGsm7EncodedLength(
			wideBody, TEL_GSM7_LANG_DEFAULT);
		sub.userData.dataLength = encLen;
		if (encLen > WMS_MAX_GW_USER_DATA) {
			res = TelephonyResult(kTelErrPduFailed);
		} else {
			TelSmsMessageHelper::EncodeUtf16ToGsm7(
				wideBody, TEL_GSM7_LANG_DEFAULT, sub.userData.bytes);
		}
	}

	ScePafMisc_B45A7521(encodedBody);
	return res;
}

TelephonyResult TelSmsPduGenerator::Generate(const TelSmsMessage &message,
					     TelSmsProtocolDataUnit *outPdu)
{
	TelephonyResult res;
	WmsClientTsData tsData;

	switch (m_wmsFormat) {
	case WMS_FORMAT_GW_PP: {
		tsData.format = m_wmsFormat;
		tsData.u.gwPp.tpduType = WMS_TPDU_SUBMIT;
		res = BuildGsmAddress(message, &tsData);
		tsData.u.gwPp.u.submit.messageReference = 0;
		tsData.u.gwPp.u.submit.rejectDuplicates = false;
		tsData.u.gwPp.u.submit.replyPath = false;
		tsData.u.gwPp.u.submit.statusReportRequest = false;
		tsData.u.gwPp.u.submit.protocolId = 0;
		tsData.u.gwPp.u.submit.validity.format = WMS_VALIDITY_NONE;
		res = BuildGsmUserData(message, &tsData);
		break;
	}
	case WMS_FORMAT_CDMA:
		res = BuildCdmaSubmit(message, &tsData);
		break;
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}

	WmsRawTsData rawData;
	if (wmsTsEncode(&tsData, &rawData) != WMS_OK) {
		return TelephonyResult(kTelErrPduFailed);
	}

	SceUInt8 pduBuf[255];
	memset(pduBuf, 0, sizeof(pduBuf));
	if (rawData.length + 1 > sizeof(pduBuf)) {
		return TelephonyResult(kTelErrPduFailed);
	}
	sce_paf_memcpy(pduBuf + 1, rawData.bytes, rawData.length);
	outPdu->SetBytes(pduBuf, rawData.length + 1);
	return res;
}

/* TelSmsPduParser (0x813F3058..0x813F3AC3) */
__attribute__((noinline)) TelSmsPduParser::TelSmsPduParser()
{
}

__attribute__((noinline)) TelephonyResult TelSmsPduParser::Initialize(int mode)
{
	TelephonyResult res;

	switch (mode) {
	case TEL_SMS_TRANSCODER_GSM:
		m_wmsFormat = WMS_FORMAT_GW_PP;
		break;
	case TEL_SMS_TRANSCODER_CDMA:
		m_wmsFormat = WMS_FORMAT_CDMA;
		break;
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}

	return res;
}

TelephonyResult TelSmsPduParser::ParseCdmaDeliver(const WmsClientTsData &tsData,
						  TelSmsMessage *outMessage) const
{
	TelephonyResult res;
	const WmsCdmaBearerData &cdma = tsData.u.cdma;

	if (tsData.format != WMS_FORMAT_CDMA) {
		res = TelephonyResult(kTelErrPduFailed);
	}
	if (res.GetCode() != TEL_OK) {
		return res;
	}

	if (cdma.messageId.type != 1) {
		res = TelephonyResult(kTelErrPduFailed);
	}
	if (res.GetCode() != TEL_OK) {
		return res;
	}

	if (cdma.messageId.udhPresent) {
		res = TelephonyResult(kTelErrPduFailed);
	}
	if (res.GetCode() != TEL_OK) {
		return res;
	}

	SceUInt8 decodedBody[16];
	ScePafMisc_E13019F7(decodedBody, cdma.userData.bytes, 2);
	if (cdma.userData.encoding != WMS_CDMA_ENC_UNICODE || cdma.userData.dataLength > 0x8C) {
		res = TelephonyResult(kTelErrPduFailed);
	} else {
		paf::wstring wideBody;
		ScePafMisc_1BE491D4(&wideBody, decodedBody);
		outMessage->SetBody(wideBody);
	}
	ScePafMisc_B45A7521(decodedBody);
	return res;
}

TelephonyResult TelSmsPduParser::ParseGsmDeliver(const WmsClientTsData &tsData,
						 TelSmsMessage *outMessage) const
{
	TelephonyResult res;
	const WmsGwDeliver &del = tsData.u.gwPp.u.deliver;

	if (del.dcs.isCompressed) {
		return TelephonyResult(kTelErrPduFailed);
	}

	if (del.dcs.alphabet == WMS_ALPHABET_UCS2) {
		wchar_t utf16Buf[71];
		memset(utf16Buf, 0, sizeof(utf16Buf));
		SceUInt16 dataLen = del.userData.dataLength;
		if (dataLen > 0x8C) {
			return TelephonyResult(kTelErrPduFailed);
		}
		for (int i = 0; i * 2 < dataLen; ++i) {
			SceUInt16 hi = del.userData.bytes[i * 2];
			SceUInt16 lo = del.userData.bytes[i * 2 + 1];
			utf16Buf[i] = (wchar_t)((hi << 8) | lo);
		}
		SceUInt8 decoded[16];
		ScePafMisc_DCBA2BD4(decoded, utf16Buf, 2);
		paf::wstring wideBody;
		ScePafMisc_1BE491D4(&wideBody, decoded);
		outMessage->SetBody(wideBody);
		ScePafMisc_B45A7521(decoded);
	} else if (del.dcs.alphabet == WMS_ALPHABET_DEFAULT_7BIT) {
		wchar_t utf16Buf[161];
		memset(utf16Buf, 0, sizeof(utf16Buf));
		int lockingLang = 0;
		int singleLang = 0;
		SceUInt16 dataLen = del.userData.dataLength;

		if (del.userDataHeaderPresent) {
			for (int i = 0; i < del.userData.headerCount; ++i) {
				const WmsUdhHeader &hdr = del.userData.headers[i];
				if (hdr.headerId == WMS_UDH_NAT_LANG_SINGLE_SHIFT) {
					singleLang = mapShiftLang(hdr.u.natLangShiftTable);
				} else if (hdr.headerId == WMS_UDH_NAT_LANG_LOCKING_SHIFT) {
					lockingLang = mapShiftLang(hdr.u.natLangShiftTable);
				}
			}
		}

		if (dataLen > 160) {
			return TelephonyResult(kTelErrPduFailed);
		}

		TelSmsMessageHelper::DecodeGsm7ToUtf16(
			del.userData.bytes, dataLen, lockingLang, singleLang, utf16Buf);
		SceUInt8 decoded[16];
		ScePafMisc_DCBA2BD4(decoded, utf16Buf, 2);
		paf::wstring wideBody;
		ScePafMisc_1BE491D4(&wideBody, decoded);
		outMessage->SetBody(wideBody);
		ScePafMisc_B45A7521(decoded);
	} else {
		res = TelephonyResult(kTelErrPduFailed);
	}

	TelSmsMessageBuilder builder(outMessage);
	builder.SetConcatenated(false);
	if (del.userDataHeaderPresent) {
		for (int i = 0; i < del.userData.headerCount; ++i) {
			const WmsUdhHeader &hdr = del.userData.headers[i];
			if (hdr.headerId == WMS_UDH_CONCAT_8) {
				builder.SetConcatenated(true);
				builder.SetProtocolId(hdr.u.concat8.referenceNumber);
				builder.SetCodingScheme(hdr.u.concat8.sequenceNumber);
				builder.SetReferenceNumber(hdr.u.concat8.totalSegments);
			} else if (hdr.headerId == WMS_UDH_CONCAT_16) {
				builder.SetConcatenated(true);
				builder.SetProtocolId(hdr.u.concat16.referenceNumber);
				builder.SetCodingScheme(hdr.u.concat16.sequenceNumber);
				builder.SetReferenceNumber(hdr.u.concat16.totalSegments);
			}
		}
	}

	TelDateTime deliverTime(
		(SceUInt16)(fromBcd(del.timestamp.year) + 2000),
		(SceUInt16)fromBcd(del.timestamp.month),
		(SceUInt16)fromBcd(del.timestamp.day),
		(SceUInt16)fromBcd(del.timestamp.hour),
		(SceUInt16)fromBcd(del.timestamp.minute),
		(SceUInt16)fromBcd(del.timestamp.second),
		0);
	deliverTime.ApplyQuarterHourTimezone(del.timestamp.timezone);
	outMessage->SetDeliverTime(deliverTime);

	TelSmsPeerInfo peer(outMessage->GetFirstPeer());
	int deliveryResult = 4;
	switch (del.dcs.messageClass) {
	case 0:
		deliveryResult = 0;
		break;
	case 1:
		deliveryResult = 1;
		break;
	case 2:
		deliveryResult = 2;
		break;
	case 3:
		deliveryResult = 3;
		break;
	default:
		deliveryResult = 4;
		break;
	}
	peer.SetDeliveryResult(deliveryResult);
	outMessage->SetSinglePeer(peer);
	return res;
}

TelephonyResult TelSmsPduParser::ParseGsmAddress(const WmsClientTsData &tsData,
						 TelSmsMessage *outMessage) const
{
	TelephonyResult res;
	const WmsAddress &addr = tsData.u.gwPp.u.deliver.address;

	if (addr.digitMode < 0 || addr.digitMode > 1) {
		res = TelephonyResult(kTelErrPduFailed);
	}
	if (res.GetCode() != TEL_OK) {
		return res;
	}

	switch (addr.numberType) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
		break;
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}
	if (res.GetCode() != TEL_OK) {
		return res;
	}

	if (addr.numberType == WMS_NUMBER_ALPHANUMERIC) {
		if (addr.digitCount > 0x20) {
			return TelephonyResult(kTelErrPduFailed);
		}
		wchar_t utf16Buf[33];
		memset(utf16Buf, 0, sizeof(utf16Buf));
		TelSmsMessageHelper::DecodeGsm7ToUtf16(
			addr.digits, addr.digitCount, 0, 0, utf16Buf);
		SceUInt8 decoded[16];
		ScePafMisc_DCBA2BD4(decoded, utf16Buf, 2);
		TelPhoneNumber phone(ScePafMisc_A7C6AF5C(decoded));
		TelSmsAddress smsAddr(phone, NULL);
		TelSmsPeerInfo peer(smsAddr, 0, false, 0, 4);
		outMessage->SetSinglePeer(peer);
		ScePafMisc_B45A7521(decoded);
	} else {
		if (addr.digitCount == 0 || addr.digitCount > 0x20) {
			return TelephonyResult(kTelErrPduFailed);
		}
		char asciiBuf[33];
		memset(asciiBuf, 0, sizeof(asciiBuf));
		if (wmsTsBcdToAscii(addr.digits, addr.digitCount, asciiBuf) == 0) {
			return TelephonyResult(kTelErrPduFailed);
		}
		TelPhoneNumber phone(asciiBuf);
		TelSmsAddress smsAddr(phone, NULL);
		TelSmsPeerInfo peer(smsAddr, 0, false, 0, 4);
		outMessage->SetSinglePeer(peer);
	}

	return res;
}

__attribute__((noinline)) TelephonyResult TelSmsPduParser::ValidateGsmDeliver(const WmsClientTsData &tsData) const
{
	TelephonyResult res;

	if (tsData.format != WMS_FORMAT_GW_PP) {
		res = TelephonyResult(kTelErrPduFailed);
	}
	if (res.GetCode() == TEL_OK && tsData.u.gwPp.tpduType != WMS_TPDU_DELIVER) {
		res = TelephonyResult(kTelErrPduFailed);
	}
	return res;
}

TelephonyResult TelSmsPduParser::ExtractGsmTpdu(const TelSmsProtocolDataUnit &pdu,
						WmsRawTsData *outRawData) const
{
	TelephonyResult res;
	SceUInt8 pduBuf[255];
	memset(pduBuf, 0, sizeof(pduBuf));
	pdu.GetBytes(pduBuf, pdu.GetLength());

	WmsAddress scAddr;
	int offset = wmsTsDecodeScAddress(pduBuf, &scAddr);
	if (offset == 0) {
		return TelephonyResult(kTelErrPduFailed);
	}

	SceSize tpduLen = pdu.GetLength() - (SceSize)offset;
	sce_paf_memcpy(outRawData->bytes, pduBuf + offset, tpduLen);
	outRawData->format = m_wmsFormat;
	outRawData->length = tpduLen;
	if ((outRawData->bytes[0] & 0x03) != 0) {
		res = TelephonyResult(kTelErrPduFailed);
	} else {
		outRawData->tpduType = WMS_TPDU_DELIVER;
	}
	return res;
}

TelephonyResult TelSmsPduParser::Parse(const TelSmsProtocolDataUnit &pdu,
				       TelSmsMessage *outMessage)
{
	TelephonyResult res;
	WmsRawTsData rawData;

	switch (m_wmsFormat) {
	case WMS_FORMAT_GW_PP:
		res = ExtractGsmTpdu(pdu, &rawData);
		break;
	case WMS_FORMAT_CDMA: {
		SceUInt8 pduBuf[255];
		pdu.GetBytes(pduBuf, pdu.GetLength());
		rawData.format = m_wmsFormat;
		rawData.length = pdu.GetLength();
		sce_paf_memcpy(rawData.bytes, pduBuf, rawData.length);
		break;
	}
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}

	if (res.GetCode() != TEL_OK) {
		return res;
	}

	WmsClientTsData tsData;
	if (wmsTsDecode(&rawData, &tsData) != WMS_OK) {
		return TelephonyResult(kTelErrPduFailed);
	}

	switch (m_wmsFormat) {
	case WMS_FORMAT_GW_PP:
		res = ValidateGsmDeliver(tsData);
		if (res.GetCode() == TEL_OK) {
			res = ParseGsmAddress(tsData, outMessage);
		}
		if (res.GetCode() == TEL_OK) {
			res = ParseGsmDeliver(tsData, outMessage);
		}
		break;
	case WMS_FORMAT_CDMA:
		res = ParseCdmaDeliver(tsData, outMessage);
		break;
	default:
		res.SetCode(kTelErrPduFailed);
		break;
	}

	return res;
}

} /* namespace telephony */
