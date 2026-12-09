/*
 * NGP/kermit/src/lib/libpd/jigPacket.c
 *
 * Factory jig wire-protocol packet layer ("VR" 0x5256 header + 16-bit cmdId
 * + 32-bit paramLen + payload + trailing CRC-32) over libpdserial transports.
 */

#include "libpd.h"

#define JIG_PKT_MAGIC          0x5256u /* 'V', 'R' */
#define JIG_PKT_HEADER_SIZE    8u
#define JIG_PKT_CRC_SIZE       4u
#define JIG_PKT_MAX_PAYLOAD    0x10000u
#define JIG_PKT_ERR_PARAM      ((int)0x80EE6C01)
#define JIG_PKT_ERR_CRC        ((int)0x80EE6C02)

typedef struct JigPacketHeader {
	SceUInt16 magic;
	SceUInt16 cmdId;
	SceUInt32 paramLen;
} JigPacketHeader;

static SceUInt8 s_pktBuf[JIG_PKT_HEADER_SIZE + JIG_PKT_MAX_PAYLOAD + JIG_PKT_CRC_SIZE];
static int      s_pktOpened = 0;

int pdLibJigPacketOpen(int ifType)
{
	int ret = pdLibSerialOpen(ifType);
	if (ret >= 0)
		s_pktOpened = 1;
	return ret;
}

int pdLibJigPacketClose(void)
{
	s_pktOpened = 0;
	return pdLibSerialClose();
}

int pdLibJigPacketSend(SceUInt16 cmdId, SceUInt16 status, const SceUInt8 *buf, SceUInt32 len)
{
	JigPacketHeader *hdr = (JigPacketHeader *)s_pktBuf;
	SceUInt32 totalPayload = len + 4u;
	SceUInt32 retvalWord = (SceUInt32)status;
	SceUInt32 crc;
	int ret;

	if (!s_pktOpened || totalPayload > JIG_PKT_MAX_PAYLOAD)
		return JIG_PKT_ERR_PARAM;

	hdr->magic    = JIG_PKT_MAGIC;
	hdr->cmdId    = cmdId;
	hdr->paramLen = totalPayload;

	memcpy(s_pktBuf + JIG_PKT_HEADER_SIZE, &retvalWord, 4);
	if (buf != SCE_NULL && len > 0)
		memcpy(s_pktBuf + JIG_PKT_HEADER_SIZE + 4, buf, len);

	PD_LOG_DBG("jigPacket.c", 218,
	           "[SEND] cmd=%04x, prmLen=%lu, retval=%02x%02x%02x%02x\n",
	           cmdId, (unsigned long)totalPayload,
	           s_pktBuf[11], s_pktBuf[10], s_pktBuf[9], s_pktBuf[8]);

	crc = pdInternalCommonCalcCrc32(s_pktBuf, JIG_PKT_HEADER_SIZE + totalPayload);
	memcpy(s_pktBuf + JIG_PKT_HEADER_SIZE + totalPayload, &crc, JIG_PKT_CRC_SIZE);

	ret = pdLibSerialWrite(s_pktBuf, JIG_PKT_HEADER_SIZE + totalPayload + JIG_PKT_CRC_SIZE);
	if (ret < 0)
		PD_LOG_ERR("jigPacket.c", 240, "failed serial->Send (%08x)\n", ret);
	return ret;
}

int pdLibJigPacketRecv(SceUInt16 *cmdId, SceUInt8 *buf, SceUInt32 *len, SceUInt32 timeoutMs)
{
	JigPacketHeader hdr;
	SceUInt32 rxCrc = 0, calcCrc;
	int ret;

	if (!s_pktOpened || cmdId == SCE_NULL || len == SCE_NULL) {
		PD_LOG_ERR("jigPacket.c", 265, "invalid param\n");
		return JIG_PKT_ERR_PARAM;
	}

	ret = pdLibSerialRead(&hdr, sizeof(hdr), timeoutMs);
	if (ret < 0)
		return ret;
	if (hdr.magic != JIG_PKT_MAGIC || hdr.paramLen > JIG_PKT_MAX_PAYLOAD)
		return JIG_PKT_ERR_PARAM;

	memcpy(s_pktBuf, &hdr, sizeof(hdr));
	if (hdr.paramLen > 0) {
		ret = pdLibSerialRead(s_pktBuf + JIG_PKT_HEADER_SIZE, hdr.paramLen, timeoutMs);
		if (ret < 0)
			return ret;
	}
	ret = pdLibSerialRead(&rxCrc, JIG_PKT_CRC_SIZE, timeoutMs);
	if (ret < 0)
		return ret;

	calcCrc = pdInternalCommonCalcCrc32(s_pktBuf, JIG_PKT_HEADER_SIZE + hdr.paramLen);
	if (calcCrc != rxCrc)
		return JIG_PKT_ERR_CRC;

	*cmdId = hdr.cmdId;
	*len   = hdr.paramLen;
	if (buf != SCE_NULL && hdr.paramLen > 0)
		memcpy(buf, s_pktBuf + JIG_PKT_HEADER_SIZE, hdr.paramLen);
	return SCE_OK;
}
