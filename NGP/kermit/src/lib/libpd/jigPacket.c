/*
 * NGP/kermit/src/lib/libpd/jigPacket.c
 *
 * Factory jig wire-protocol packet layer:
 *   - Request  (PC -> Vita): magic "DS" (0x5344) + cmdId(u16) + dataLen(u32) + payload + CRC-32
 *   - Response (Vita -> PC): magic "VR" (0x5256) + cmdId(u16) + dataLen(u32) + payload + CRC-32
 */

#include "libpd.h"

#define JIG_PKT_MAGIC_RX       0x5344u /* 'D', 'S' */
#define JIG_PKT_MAGIC_TX       0x5256u /* 'V', 'R' */
#define JIG_PKT_HEADER_SIZE    8u
#define JIG_PKT_CRC_SIZE       4u
#define JIG_PKT_MAX_PAYLOAD    0x10000u

#define JIG_PKT_ERR_PARAM      ((int)0x80EE6C01)
#define JIG_PKT_ERR_READ       ((int)0x80EE6C04)
#define JIG_PKT_ERR_CRC        ((int)0x80EE6C07)
#define JIG_PKT_ERR_OVERLEN    ((int)0x80EE6C08)

PdSerialContext *pdLibSerialNew(int ifType, const PdJigNetConfig *netCfg);
void             pdLibSerialDelete(PdSerialContext *ctx);

static SceUInt8 s_pktBuf[JIG_PKT_HEADER_SIZE + JIG_PKT_MAX_PAYLOAD + JIG_PKT_CRC_SIZE];
static int      s_pktOpened = 0;

static int read_exact(const PdSerialOps *ops, void *buf, SceSize len)
{
	SceUInt8 *dst = (SceUInt8 *)buf;
	SceSize rem = len;

	if (ops == SCE_NULL || ops->read == SCE_NULL || dst == SCE_NULL || len == 0u) {
		PD_LOG_ERR("jigPacket.c", 265, "invalid param\n");
		return JIG_PKT_ERR_PARAM;
	}
	while (rem > 0u) {
		int n = ops->read(dst, rem, 90000u);
		if (n < 0)
			return n;
		dst += n;
		rem -= (SceSize)n;
	}
	return (int)len;
}

static int pkt_obj_open(PdJigPacketObj *self)
{
	if (self == SCE_NULL || self->serial == SCE_NULL || self->serial->ops == SCE_NULL)
		return JIG_PKT_ERR_PARAM;
	int ret = self->serial->ops->open(self->serial->ifType);
	if (ret >= 0) {
		self->serial->isOpen = 1;
		g_pdSerialActiveCtx = self->serial;
	}
	return ret;
}

static int pkt_obj_close(PdJigPacketObj *self)
{
	if (self == SCE_NULL || self->serial == SCE_NULL || self->serial->ops == SCE_NULL)
		return JIG_PKT_ERR_PARAM;
	int ret = self->serial->ops->close();
	self->serial->isOpen = 0;
	if (g_pdSerialActiveCtx == self->serial)
		g_pdSerialActiveCtx = SCE_NULL;
	return ret;
}

static int pkt_obj_send(PdJigPacketObj *self)
{
	SceUInt8 *raw;
	SceUInt32 dataLen, crc;
	int ret;

	if (self == SCE_NULL || self->hdr == SCE_NULL || self->serial == SCE_NULL ||
	    self->serial->ops == SCE_NULL)
		return JIG_PKT_ERR_PARAM;

	self->hdr->magic = JIG_PKT_MAGIC_TX;
	dataLen = self->hdr->dataLen;
	raw = (SceUInt8 *)self->hdr;

	PD_LOG_DBG("jigPacket.c", 218,
	           "[SEND] cmd=%04x, prmLen=%lu, retval=%02x%02x%02x%02x\n",
	           (unsigned)self->hdr->cmdId, (unsigned long)dataLen,
	           self->dataBuf[3], self->dataBuf[2], self->dataBuf[1], self->dataBuf[0]);

	crc = pdInternalCommonCalcCrc32(raw, JIG_PKT_HEADER_SIZE + dataLen);
	memcpy(raw + JIG_PKT_HEADER_SIZE + dataLen, &crc, JIG_PKT_CRC_SIZE);

	ret = self->serial->ops->write(raw, JIG_PKT_HEADER_SIZE + dataLen + JIG_PKT_CRC_SIZE);
	if (ret < 0)
		PD_LOG_ERR("jigPacket.c", 240, "failed serial->Send (%08x)\n", ret);
	return ret;
}

static int pkt_obj_recv(PdJigPacketObj *self)
{
	SceUInt8 hdrBuf[9];
	SceUInt32 rxCrc = 0, calcCrc;
	const PdSerialOps *ops;
	int ret;

	if (self == SCE_NULL || self->hdr == SCE_NULL || self->serial == SCE_NULL)
		return JIG_PKT_ERR_PARAM;
	ops = self->serial->ops;

	for (;;) {
		int shift = -1;
		memset(hdrBuf, 0, sizeof(hdrBuf));
		ret = read_exact(ops, hdrBuf, 8u);
		if (ret < 0)
			return ret;

		for (int i = 0; i < 7; ++i) {
			if (hdrBuf[i] == 'D' && hdrBuf[i + 1] == 'S') {
				shift = i;
				break;
			}
		}
		if (shift == 0) {
			memcpy(self->hdr, hdrBuf, 8u);
			break;
		}
		if (shift > 0) {
			SceSize keep = (SceSize)(8 - shift);
			memcpy(self->hdr, hdrBuf + shift, keep);
			PD_LOG_DBG("jigPacket.c", 324, "search cnt = %d\n", shift);
			ret = read_exact(ops, (SceUInt8 *)self->hdr + keep, (SceSize)shift);
			if (ret < 0)
				return ret;
			break;
		}
		PD_LOG_DBG("jigPacket.c", 335, "NO SYNC, search cnt = %d\n", 8);
	}

	PD_LOG_DBG("jigPacket.c", 331, "[RECV] cmd=%04x, prmLen=%lu\n",
	           (unsigned)self->hdr->cmdId, (unsigned long)self->hdr->dataLen);

	if (self->hdr->dataLen > JIG_PKT_MAX_PAYLOAD) {
		PD_LOG_ERR("jigPacket.c", 148, "\nover max length\n");
		return JIG_PKT_ERR_OVERLEN;
	}

	if (self->hdr->dataLen > 0u) {
		memset(self->dataBuf, 0, self->hdr->dataLen);
		ret = read_exact(ops, self->dataBuf, self->hdr->dataLen);
		if (ret < 0) {
			PD_LOG_ERR("jigPacket.c", 161, "\n_Readn failed, ret=0x%08x\n", ret);
			return ret;
		}
		if ((SceUInt32)ret < self->hdr->dataLen) {
			PD_LOG_ERR("jigPacket.c", 171, "read param failed, ret=%d, dataLen=%ld\n",
			           ret, (long)self->hdr->dataLen);
			return JIG_PKT_ERR_READ;
		}
	}

	ret = ops->read(&rxCrc, 4u, 90000u);
	if (ret <= 3) {
		PD_LOG_ERR("jigPacket.c", 379, "read crc failed\n");
		return JIG_PKT_ERR_READ;
	}

	calcCrc = pdInternalCommonCalcCrc32((const SceUInt8 *)self->hdr, JIG_PKT_HEADER_SIZE + self->hdr->dataLen);
	if (calcCrc != rxCrc) {
		PD_LOG_ERR("jigPacket.c", 388, "different crc ! recv=%08lx, calc=%08lx\n",
		           (unsigned long)rxCrc, (unsigned long)calcCrc);
		return JIG_PKT_ERR_CRC;
	}
	return ret;
}

PdJigPacketObj *pdLibJigPacketNew(int ifType, const PdJigNetConfig *netCfg)
{
	PdJigPacketObj *pkt;
	PdSerialContext *ser;

	pkt = (PdJigPacketObj *)malloc(sizeof(PdJigPacketObj));
	if (pkt == SCE_NULL) {
		PD_LOG_ERR("jigPacket.c", 78, "malloc failed\n");
		return SCE_NULL;
	}
	memset(pkt, 0, sizeof(*pkt));

	ser = pdLibSerialNew(ifType, netCfg);
	if (ser == SCE_NULL) {
		PD_LOG_ERR("jigPacket.c", 85, "malloc failed\n");
		free(pkt);
		return SCE_NULL;
	}

	pkt->hdr     = (PdJigPacketHdr *)s_pktBuf;
	pkt->dataBuf = s_pktBuf + JIG_PKT_HEADER_SIZE;
	pkt->serial  = ser;
	pkt->open    = pkt_obj_open;
	pkt->close   = pkt_obj_close;
	pkt->recv    = pkt_obj_recv;
	pkt->send    = pkt_obj_send;
	return pkt;
}

void pdLibJigPacketDelete(PdJigPacketObj *pkt)
{
	if (pkt != SCE_NULL) {
		if (pkt->serial != SCE_NULL)
			pdLibSerialDelete(pkt->serial);
		free(pkt);
	}
}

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
	PdJigPacketHdr *hdr = (PdJigPacketHdr *)s_pktBuf;
	SceUInt32 totalPayload = len + 4u;
	SceUInt32 retvalWord = (SceUInt32)status;
	SceUInt32 crc;
	int ret;

	if (!s_pktOpened || totalPayload > JIG_PKT_MAX_PAYLOAD)
		return JIG_PKT_ERR_PARAM;

	hdr->magic   = JIG_PKT_MAGIC_TX;
	hdr->cmdId   = cmdId;
	hdr->dataLen = totalPayload;

	memcpy(s_pktBuf + JIG_PKT_HEADER_SIZE, &retvalWord, 4u);
	if (buf != SCE_NULL && len > 0u)
		memcpy(s_pktBuf + JIG_PKT_HEADER_SIZE + 4u, buf, len);

	crc = pdInternalCommonCalcCrc32(s_pktBuf, JIG_PKT_HEADER_SIZE + totalPayload);
	memcpy(s_pktBuf + JIG_PKT_HEADER_SIZE + totalPayload, &crc, JIG_PKT_CRC_SIZE);

	ret = pdLibSerialWrite(s_pktBuf, JIG_PKT_HEADER_SIZE + totalPayload + JIG_PKT_CRC_SIZE);
	if (ret < 0)
		PD_LOG_ERR("jigPacket.c", 240, "failed serial->Send (%08x)\n", ret);
	return ret;
}

int pdLibJigPacketRecv(SceUInt16 *cmdId, SceUInt8 *buf, SceUInt32 *len, SceUInt32 timeoutMs)
{
	PdJigPacketHdr hdr;
	SceUInt32 rxCrc = 0, calcCrc;
	int ret;

	if (!s_pktOpened || cmdId == SCE_NULL || len == SCE_NULL) {
		PD_LOG_ERR("jigPacket.c", 265, "invalid param\n");
		return JIG_PKT_ERR_PARAM;
	}

	ret = pdLibSerialRead(&hdr, sizeof(hdr), timeoutMs);
	if (ret < 0)
		return ret;
	if (hdr.magic != JIG_PKT_MAGIC_RX || hdr.dataLen > JIG_PKT_MAX_PAYLOAD)
		return JIG_PKT_ERR_PARAM;

	memcpy(s_pktBuf, &hdr, sizeof(hdr));
	if (hdr.dataLen > 0u) {
		ret = pdLibSerialRead(s_pktBuf + JIG_PKT_HEADER_SIZE, hdr.dataLen, timeoutMs);
		if (ret < 0)
			return ret;
	}
	ret = pdLibSerialRead(&rxCrc, JIG_PKT_CRC_SIZE, timeoutMs);
	if (ret < 0)
		return ret;

	calcCrc = pdInternalCommonCalcCrc32(s_pktBuf, JIG_PKT_HEADER_SIZE + hdr.dataLen);
	if (calcCrc != rxCrc)
		return JIG_PKT_ERR_CRC;

	*cmdId = hdr.cmdId;
	*len   = hdr.dataLen;
	if (buf != SCE_NULL && hdr.dataLen > 0u)
		memcpy(buf, s_pktBuf + JIG_PKT_HEADER_SIZE, hdr.dataLen);
	return SCE_OK;
}
