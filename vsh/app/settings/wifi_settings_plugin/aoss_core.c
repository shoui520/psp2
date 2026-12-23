/*
 * SceSettings wifi_settings_plugin — Buffalo AOSS core protocol
 * (0x81189798..0x8118bb9c CEX).
 */
#include "aoss_internal.h"
#include <stddef.h>

typedef struct AossRc4Ctx {
	SceUInt32 i;
	SceUInt32 j;
	SceUInt8 *sbox;
	SceUInt32 len;
} AossRc4Ctx;

typedef struct AossWepConfig {
	SceUInt32 reserved;         /* +0x000 */
	SceInt32 keyLen;            /* +0x004 */
	char ssid[40];              /* +0x008 */
	SceUInt8 keys[4][64];       /* +0x030 */
} AossWepConfig; /* 0x130 bytes */

typedef struct AossWpaConfig {
	SceUInt32 reserved;         /* +0x000 */
	SceInt32 keyLen;            /* +0x004 */
	char ssid[40];              /* +0x008 */
	char key[64];               /* +0x030 */
} AossWpaConfig; /* 0x070 bytes */

typedef struct AossParsedConfigs {
	SceUInt32 header[2];        /* +0x000 */
	AossWepConfig wep64;        /* +0x008 */
	AossWepConfig wep128;       /* +0x138 */
	AossWpaConfig wpaTkip;      /* +0x268 */
	AossWpaConfig wpaAes;       /* +0x2D8 */
	SceUInt8 extra[0x358];      /* +0x348..0x69F */
} AossParsedConfigs; /* 0x6A0 bytes */

typedef struct AossPeerDesc {
	char vendorName[0x80];      /* +0x000 */
	char modelName[0x80];       /* +0x080 */
	char firmwareVer[0x80];     /* +0x100 */
	char extInfo[0x80];         /* +0x180 */
} AossPeerDesc;

typedef struct AossProtoCtx {
	const char *deviceName;     /* +0x00 */
	SceInt32 deviceNameLen;     /* +0x04 */
	SceUInt32 reqSecMask;       /* +0x08 */
	SceUInt32 recvSecMask;      /* +0x0C */
	SceUInt32 peerIp;           /* +0x10 */
	SceUInt32 peerMask;         /* +0x14 */
	SceInt8 hasPeerIp;          /* +0x18 */
	SceInt8 deviceType;         /* +0x19 */
	SceUInt8 reserved[2];       /* +0x1A */
} AossProtoCtx; /* 0x1C bytes */

typedef struct AossTxId {
	SceUInt8 mac[6];
	SceUInt16 seq;
} AossTxId;

typedef struct AossPacketHeader {
	SceUInt16 version;          /* +0x00 */
	SceUInt16 subVersion;       /* +0x02 */
	SceUInt16 sequence;         /* +0x04 */
	SceUInt16 command;          /* +0x06 */
	SceUInt16 status;           /* +0x08 */
	SceUInt16 payloadLen;       /* +0x0A */
	SceUInt16 flags;            /* +0x0C */
	SceUInt8 crc8;              /* +0x0E */
	SceUInt8 protoVer;          /* +0x0F */
	AossTxId txId;              /* +0x10 */
} AossPacketHeader; /* 24 bytes */

typedef struct AossEncPayloadHeader {
	SceUInt16 plainLen;         /* +0x00 */
	SceUInt16 iv;               /* +0x02 */
	SceUInt8 data[1];           /* +0x04 */
} AossEncPayloadHeader;

typedef struct AossMsgHeader {
	SceUInt8 msgType;           /* +0x00 */
	SceUInt8 reserved;          /* +0x01 */
	SceUInt16 msgLen;           /* +0x02 */
} AossMsgHeader; /* 4 bytes */

typedef struct AossTlvItem {
	SceUInt8 type;              /* +0x00 */
	SceUInt8 subType;           /* +0x01 */
	SceUInt16 dataLen;          /* +0x02 */
	SceUInt16 nextOff;          /* +0x04 */
	SceUInt8 value[1];          /* +0x06 */
} AossTlvItem; /* 6-byte header */

typedef struct AossConfigSubBlock {
	SceUInt8 blockType;         /* +0x00 */
	SceUInt8 blockFlags;        /* +0x01 */
	SceUInt16 blockLen;         /* +0x02 */
	SceUInt8 subHeader[2];      /* +0x04 */
	SceUInt8 tag;               /* +0x06 */
	SceUInt8 tagFlags;          /* +0x07 */
	SceUInt16 valueLen;         /* +0x08 */
	SceUInt16 nextOff;          /* +0x0A */
	SceUInt8 value[1];          /* +0x0C */
} AossConfigSubBlock;

typedef struct AossStage1Req {
	SceUInt8 msgType;           /* +0x00 */
	SceUInt8 reserved;          /* +0x01 */
	SceUInt16 msgLen;           /* +0x02 */
	SceUInt32 secMask;          /* +0x04 */
} AossStage1Req;

typedef struct AossErrorPayload {
	AossMsgHeader hdr;          /* +0x00 */
	SceInt32 errCode;           /* +0x04 */
} AossErrorPayload;

typedef struct AossPacket {
	AossPacketHeader hdr;       /* +0x00 */
	SceUInt8 payload[1476];     /* +0x18 */
} AossPacket; /* 1500 bytes */

typedef struct AossRecvPacketBuf {
	SceInt32 sock;              /* +0x000 */
	SceInt32 recvLen;           /* +0x004 */
	SceUInt32 reserved;         /* +0x008 */
	AossPacket pkt;             /* +0x00C */
	SceUInt8 tail[16];          /* +0x5E8..0x5F7 */
} AossRecvPacketBuf; /* 0x5F8 bytes */

typedef struct AossAddrPair {
	SceUInt32 peerIp;
	SceUInt32 reserved[3];
	SceUInt32 localIp;
} AossAddrPair;

static AossScanList *s_scanList = NULL;
static AossAssocInfo *s_assocInfo = NULL;
static SceUInt8 s_sessionKey[8];
static SceInt32 s_encryptMode = 0;
static SceInt32 s_protoErr = 0;
static SceInt32 s_protoSock = -1;
static SceInt32 s_protoState = -1;
static SceUInt8 s_configBlockType = 9;

static AossParsedConfigs s_parsedConfigs;
static AossPeerDesc s_peerDesc;
static AossRecvPacketBuf *s_pktBuf;
static SceUInt8 s_rc4Key[10];
static SceUInt32 s_crc32Table[256];
static AossProtoCtx s_protoCtx;

static void aossFreeLists(void)
{
	if (s_assocInfo != NULL) {
		aossOsFree(s_assocInfo);
		s_assocInfo = NULL;
	}
	if (s_scanList != NULL) {
		aossOsFree(s_scanList);
		s_scanList = NULL;
	}
}

/* 0x81189798 */
SceInt32 aossFindAossAp(const AossScanList *list)
{
	SceInt32 count;
	SceInt32 found = 0;
	SceInt32 i;
	SceInt32 ret = 0;

	if (list->count == 0)
		return 5;

	count = (list->count > 64u) ? 64 : (SceInt32)list->count;

	for (i = 0; i < count; ++i) {
		if ((list->entries[i].flags & 1) != 0) {
			if (list->entries[i].ssidLen == aossOsStrnlen("ESSID-AOSS", 11)) {
				SceSize len = aossOsStrnlen("ESSID-AOSS", 11);
				if (aossOsMemcmp(list->entries[i].ssid, "ESSID-AOSS", len) == 0)
					++found;
			}
		}
	}

	if (found > 1)
		ret = 4;
	if (found == 0)
		return 5;
	return ret;
}

/* 0x8118982c */
SceInt32 aossScramble(SceUInt8 *buf, SceInt32 len, const char *key, SceInt32 keyLen)
{
	SceInt32 half = len / 2;
	SceUInt8 *mask;
	SceUInt8 *tmp;
	SceInt32 round;

	mask = (SceUInt8 *)aossOsMalloc((SceSize)half);
	if (mask == NULL)
		return -1;

	tmp = (SceUInt8 *)aossOsMalloc((SceSize)len);
	if (tmp == NULL) {
		aossOsFree(mask);
		return -1;
	}

	for (round = 0; round < 2; ++round) {
		SceInt32 kIdx = round % keyLen;
		SceInt32 i;
		for (i = 0; i < half; ++i) {
			mask[i] = (SceUInt8)i;
			mask[i] = (SceUInt8)(i ^ (SceInt8)key[kIdx++]);
			if (kIdx >= keyLen)
				kIdx = 0;
		}
		for (i = 0; i < half; ++i)
			buf[half + i] ^= (SceUInt8)(SceInt8)mask[i];
		aossOsMemcpy(tmp, buf + half, (SceSize)half);
		aossOsMemcpy(tmp + half, buf, (SceSize)half);
		aossOsMemcpy(buf, tmp, (SceSize)len);
	}

	aossOsFree(mask);
	aossOsFree(tmp);
	return 0;
}

/* 0x81189920 */
void aossRc4Init(AossRc4Ctx *ctx, const SceUInt8 *key, SceUInt32 keyLen, SceUInt32 sboxLen)
{
	SceUInt8 *sbox = ctx->sbox;
	SceUInt32 i;
	SceUInt32 j;
	SceUInt32 kIdx;

	ctx->j = 0;
	ctx->i = 0;
	ctx->len = sboxLen;

	for (i = 0; i < sboxLen; ++i)
		sbox[i] = (SceUInt8)i;

	if (sboxLen != 0) {
		SceUInt32 rem = sboxLen;
		SceUInt8 *p = sbox;
		kIdx = 0;
		j = 0;
		do {
			SceUInt8 si = *p;
			SceUInt8 sj;
			j = (j + key[kIdx] + si) % ctx->len;
			sj = sbox[j];
			sbox[j] = si;
			*p = sj;
			++kIdx;
			if (kIdx >= keyLen)
				kIdx = 0;
			++p;
		} while (--rem != 0);
	}
}

/* 0x81189994 */
void aossEncryptPayload(SceInt32 encrypt, SceUInt8 *dst, const SceUInt8 *src,
                        SceInt16 *pLen, SceUInt16 *pEncFlag, SceUInt8 *pCrc8)
{
	AossEncPayloadHeader *encHdr = (AossEncPayloadHeader *)dst;
	SceInt32 len;
	SceUInt32 crc;
	SceInt32 i;
	AossRc4Ctx rc4;

	if (encrypt != 1) {
		aossOsMemcpy(dst, src, (SceSize)*pLen);
		return;
	}

	*pEncFlag = 1;
	len = *pLen;
	crc = 0xFFFFFFFFu;
	for (i = 0; i < 256; ++i) {
		SceUInt32 c = (SceUInt32)i;
		SceInt32 b;
		for (b = 0; b < 8; ++b) {
			if ((c & 1u) != 0)
				c = (c >> 1) ^ 0xEDB88320u;
			else
				c >>= 1;
		}
		s_crc32Table[i] = c;
	}
	for (i = 0; i < len; ++i)
		crc = s_crc32Table[(SceUInt8)(crc ^ src[i])] ^ (crc >> 8);

	*pCrc8 = (SceUInt8)(crc ^ 0xFFFFFFFFu);

	rc4.sbox = (SceUInt8 *)aossOsMalloc((SceSize)len);
	if (rc4.sbox != NULL) {
		SceUInt16 iv = (SceUInt16)aossOsRand();
		aossOsMemcpy(&encHdr->iv, &iv, 2);
		aossOsMemcpy(s_rc4Key, &encHdr->iv, 2);
		aossOsMemcpy(s_rc4Key + 2, s_sessionKey, 8);
		aossRc4Init(&rc4, s_rc4Key, 10, (SceUInt32)len);

		for (i = 0; i < len; ++i) {
			SceUInt8 si, sj, t;
			rc4.i = (SceUInt8)((rc4.i + 1) % rc4.len);
			si = rc4.sbox[rc4.i];
			rc4.j = (SceUInt8)((si + rc4.j) % rc4.len);
			sj = rc4.sbox[rc4.j];
			rc4.sbox[rc4.j] = si;
			rc4.sbox[rc4.i] = sj;
			t = rc4.sbox[(SceUInt32)(si + sj) % rc4.len];
			encHdr->data[i] = (SceUInt8)(src[i] ^ t);
		}
		aossOsFree(rc4.sbox);
	}

	encHdr->plainLen = aossOsHtons((SceUInt16)*pLen);
	*pLen = (SceInt16)(*pLen + 4);
}

/* 0x81189b44 */
SceInt32 aossSendPacket(SceInt32 stage, const AossAddrPair *addrs,
                        const AossTxId *txIds, SceInt32 sock)
{
	AossPacket *pkt = (AossPacket *)s_pktBuf;
	SceNetSockaddrIn sa;
	SceUInt8 scrambledId[8];

	(void)addrs;

	if (stage == 0) {
		SceUInt8 *payload;
		AossMsgHeader *msgHdr;
		AossTlvItem *nameTlv;
		AossTlvItem *capTlv;
		SceInt16 payloadLen = 0;
		SceUInt16 encFlag = 0;
		SceUInt8 crc8 = 0;
		SceInt16 nameLen;
		SceInt16 nextOff;
		SceUInt32 capVal;
		SceInt16 bodyLen;

		if (s_protoState != 2) {
			s_protoState = 2;
			aossOsNotifyState(2);
		}
		aossOsMemset(pkt, 0, sizeof(*pkt));
		payload = (SceUInt8 *)aossOsMalloc(528);
		if (payload == NULL) {
			s_protoErr = 2;
			return -1;
		}
		aossOsMemset(payload, 0, 528);
		aossOsMemcpy(s_sessionKey, &txIds[0], 8);
		aossOsMemcpy(scrambledId, s_sessionKey, 8);

		msgHdr = (AossMsgHeader *)payload;
		nameTlv = (AossTlvItem *)(payload + sizeof(AossMsgHeader));
		nameTlv->type = (SceUInt8)s_protoCtx.deviceType;
		nameTlv->subType = 1;
		nameLen = (SceInt16)s_protoCtx.deviceNameLen;
		aossOsMemcpy(nameTlv->value, s_protoCtx.deviceName, (SceSize)nameLen);
		nameTlv->dataLen = aossOsHtons((SceUInt16)nameLen);
		nextOff = (SceInt16)((nameLen + 6 + 1) & ~1);
		nameTlv->nextOff = aossOsHtons((SceUInt16)nextOff);

		capTlv = (AossTlvItem *)(payload + sizeof(AossMsgHeader) + nextOff);
		capTlv->type = 0x60;
		capTlv->subType = 0;
		capTlv->nextOff = aossOsHtons(0);
		capVal = aossOsHtonl(14);
		aossOsMemcpy(capTlv->value, &capVal, 4);
		capTlv->dataLen = aossOsHtons(4);

		bodyLen = (SceInt16)(nextOff + 10);
		payloadLen = bodyLen;
		if (bodyLen < 0) {
			s_protoErr = 3;
			aossOsFree(payload);
			return -1;
		}

		msgHdr->msgType = 0;
		msgHdr->msgLen = aossOsHtons((SceUInt16)bodyLen);
		payloadLen = (SceInt16)(payloadLen + 4);

		aossEncryptPayload(0, pkt->payload, payload, &payloadLen, &encFlag, &crc8);
		encFlag |= 0x10u;

		if (aossScramble(scrambledId, 8, "MELCO", 6) != 0) {
			s_protoErr = 2;
			aossOsFree(payload);
			return -1;
		}

		pkt->hdr.version = aossOsHtons(1);
		pkt->hdr.subVersion = 0;
		pkt->hdr.sequence = 0;
		pkt->hdr.command = aossOsHtons(0x1000);
		pkt->hdr.status = 0;
		pkt->hdr.payloadLen = aossOsHtons((SceUInt16)payloadLen);
		pkt->hdr.flags = aossOsHtons(encFlag);
		pkt->hdr.crc8 = crc8;
		pkt->hdr.protoVer = 0x11;
		aossOsMemcpy(&pkt->hdr.txId, scrambledId, 8);
		payloadLen = (SceInt16)(payloadLen + 24);

		aossOsMemset(&sa, 0, sizeof(sa));
		sa.sin_family = SCE_NET_AF_INET;
		sa.sin_port = aossOsHtons(22416);
		(void)aossOsHtonl(s_protoCtx.peerIp);
		sa.sin_addr.s_addr = 0xFFFFFFFFu;
		aossOsSendto(sock, pkt, (SceUInt32)payloadLen, 0,
		             (const SceNetSockaddr *)&sa, sizeof(sa));
		aossOsFree(payload);
		return 0;
	}

	if (stage == 1) {
		AossStage1Req reqBuf;
		SceInt16 payloadLen = 0;
		SceUInt16 encFlag = 0;
		SceUInt8 crc8 = 0;

		if (s_protoState != 3) {
			s_protoState = 3;
			aossOsNotifyState(3);
		}
		aossOsMemset(&reqBuf, 0, sizeof(reqBuf));
		aossOsMemset(pkt, 0, sizeof(*pkt));
		reqBuf.msgType = 2;
		reqBuf.reserved = 0;
		reqBuf.msgLen = aossOsHtons(4);
		reqBuf.secMask = aossOsHtonl(s_protoCtx.reqSecMask);
		payloadLen = 8;

		aossEncryptPayload(s_encryptMode, pkt->payload, (const SceUInt8 *)&reqBuf,
		                   &payloadLen, &encFlag, &crc8);
		aossOsMemcpy(scrambledId, &txIds[1], 8);
		if (aossScramble(scrambledId, 8, "MELCO", 6) != 0) {
			s_protoErr = 2;
			return -1;
		}

		pkt->hdr.version = aossOsHtons(1);
		pkt->hdr.subVersion = 0;
		pkt->hdr.sequence = 0;
		pkt->hdr.command = aossOsHtons(0x2000);
		pkt->hdr.status = 0;
		pkt->hdr.payloadLen = aossOsHtons((SceUInt16)payloadLen);
		pkt->hdr.flags = aossOsHtons(encFlag);
		pkt->hdr.crc8 = crc8;
		pkt->hdr.protoVer = 0x11;
		aossOsMemcpy(&pkt->hdr.txId, scrambledId, 8);
		payloadLen = (SceInt16)(payloadLen + 24);

		aossOsMemset(&sa, 0, sizeof(sa));
		sa.sin_family = SCE_NET_AF_INET;
		sa.sin_port = aossOsHtons(22416);
		sa.sin_addr.s_addr = aossOsHtonl(s_protoCtx.peerIp);
		if (s_protoCtx.hasPeerIp == 0)
			sa.sin_addr.s_addr = 0xFFFFFFFFu;
		aossOsSendto(sock, pkt, (SceUInt32)payloadLen, 0,
		             (const SceNetSockaddr *)&sa, sizeof(sa));
		return 0;
	}

	if (stage == 2) {
		SceSize keyLen;

		if (s_protoState != 5) {
			s_protoState = 5;
			aossOsNotifyState(5);
		}
		aossOsMemset(pkt, 0, sizeof(*pkt));
		aossOsMemcpy(scrambledId, &txIds[2], 8);
		keyLen = aossOsStrnlen("MELCO", 6);
		aossScramble(scrambledId, 8, "MELCO", (SceInt32)keyLen);

		pkt->hdr.version = aossOsHtons(1);
		pkt->hdr.subVersion = 0;
		pkt->hdr.sequence = 0;
		pkt->hdr.command = aossOsHtons(0x3000);
		pkt->hdr.status = 0;
		pkt->hdr.payloadLen = aossOsHtons(0);
		pkt->hdr.flags = aossOsHtons(0);
		pkt->hdr.crc8 = 0;
		pkt->hdr.protoVer = 0x11;
		aossOsMemcpy(&pkt->hdr.txId, scrambledId, 8);

		aossOsMemset(&sa, 0, sizeof(sa));
		sa.sin_family = SCE_NET_AF_INET;
		sa.sin_port = aossOsHtons(22416);
		sa.sin_addr.s_addr = aossOsHtonl(s_protoCtx.peerIp);
		if (s_protoCtx.hasPeerIp == 0)
			sa.sin_addr.s_addr = 0xFFFFFFFFu;
		aossOsSendto(sock, pkt, 24, 0, (const SceNetSockaddr *)&sa, sizeof(sa));
		return 0;
	}

	return -1;
}

/* 0x8118a038 */
SceInt32 aossHandleHelloReply(SceInt32 stage, AossRecvPacketBuf *buf,
                              SceInt32 *retryCount, const AossTxId *txIds)
{
	AossPacket *pkt = &buf->pkt;
	AossMsgHeader *msgHdr = (AossMsgHeader *)pkt->payload;
	SceSize keyLen;
	SceUInt8 *tlvBase;
	AossTlvItem *tlv;

	if (stage != 0) {
		++(*retryCount);
		return stage;
	}

	keyLen = aossOsStrnlen("MELCO", 6);
	aossScramble((SceUInt8 *)&pkt->hdr.txId, 8, "MELCO", (SceInt32)keyLen);

	if (aossOsMemcmp(txIds[0].mac, pkt->hdr.txId.mac, 6) != 0 ||
	    (SceInt32)(aossOsNtohs(txIds[0].seq) + 1) != (SceInt32)aossOsNtohs(pkt->hdr.txId.seq)) {
		++(*retryCount);
		return 0;
	}

	if ((SceInt16)aossOsNtohs(msgHdr->msgLen) <= 0) {
		++(*retryCount);
		return 0;
	}

	if (msgHdr->msgType == 7) {
		AossErrorPayload *errPkt = (AossErrorPayload *)pkt->payload;
		SceInt32 code = (SceInt32)aossOsNtohl((SceUInt32)errPkt->errCode);
		if (code == -2)
			s_protoErr = 20;
		else if ((SceInt32)aossOsNtohl((SceUInt32)errPkt->errCode) == -3)
			s_protoErr = 21;
		else
			s_protoErr = 24;
		return -1;
	}

	if (msgHdr->msgType != 1) {
		++(*retryCount);
		return 0;
	}

	aossOsMemset(&s_peerDesc, 0, 260);
	tlvBase = pkt->payload + sizeof(AossMsgHeader);
	tlv = (AossTlvItem *)tlvBase;
	for (;;) {
		SceInt32 tlvLen = (SceInt32)aossOsNtohs(tlv->dataLen);
		SceUInt16 nextOff;

		if (tlvLen <= 0)
			break;
		switch (tlv->type) {
		case 0:
			aossOsMemcpy(s_peerDesc.vendorName, tlv->value, (SceSize)tlvLen);
			break;
		case 1:
			aossOsMemcpy(s_peerDesc.modelName, tlv->value, (SceSize)tlvLen);
			break;
		case 2:
			aossOsMemcpy(s_peerDesc.firmwareVer, tlv->value, (SceSize)tlvLen);
			break;
		case 3:
		case 4:
			if ((SceInt32)aossOsNtohs(tlv->value[0]) <= 0) {
				s_protoErr = 22;
				return -1;
			}
			break;
		case 5: {
			SceUInt32 ip = 0;
			SceInt32 i;
			for (i = 0; i < tlvLen; ++i)
				ip = (ip << 8) | tlv->value[i];
			s_protoCtx.peerIp = ip;
			break;
		}
		case 6: {
			SceUInt32 mask = 0;
			SceInt32 i;
			for (i = 0; i < tlvLen; ++i)
				mask = (mask << 8) | tlv->value[i];
			s_protoCtx.peerMask = mask;
			break;
		}
		default:
			++(*retryCount);
			return 0;
		}

		nextOff = tlv->nextOff;
		if (nextOff == 0) {
			s_encryptMode = ((aossOsNtohs(pkt->hdr.flags) & 0x10u) != 0) ? 1 : 0;
			*retryCount = 0;
			return 1;
		}
		tlv = (AossTlvItem *)(tlvBase + aossOsNtohs(nextOff));
	}

	++(*retryCount);
	return 0;
}

/* 0x8118a260 */
SceInt32 aossParseWpaBlock(const SceUInt8 *block, AossWpaConfig *outCfg)
{
	const AossConfigSubBlock *cur = (const AossConfigSubBlock *)block;

	for (;;) {
		SceUInt32 len = aossOsNtohs(cur->valueLen);
		SceUInt8 tag = cur->tag;
		SceUInt16 nextOff;

		switch (tag) {
		case 0x30:
		case 0x40:
			if (len > 0x40)
				return -1;
			break;
		case 0x35:
		case 0x45:
			if (len > 0x21)
				return -1;
			break;
		default:
			break;
		}

		switch (tag) {
		case 0x30:
		case 0x40:
			aossOsMemcpy(outCfg->key, cur->value, len);
			outCfg->keyLen = len;
			break;
		case 0x35:
		case 0x45:
			if (len != 0 && cur->value[len - 1] != 0)
				return -1;
			aossOsMemcpy(outCfg->ssid, cur->value, len);
			break;
		default:
			return -1;
		}

		nextOff = cur->nextOff;
		if (nextOff == 0)
			return 0;
		cur = (const AossConfigSubBlock *)(block + aossOsNtohs(nextOff));
	}
}

/* 0x8118a368 */
SceInt32 aossParseWepBlock(const SceUInt8 *block, AossWepConfig *outCfg)
{
	const AossConfigSubBlock *cur = (const AossConfigSubBlock *)block;

	for (;;) {
		SceUInt32 len = aossOsNtohs(cur->valueLen);
		SceUInt8 tag = cur->tag;
		SceUInt16 nextOff;

		switch (tag) {
		case 0x10:
		case 0x11:
		case 0x12:
		case 0x13:
			if (len > 5)
				return -1;
			break;
		case 0x20:
		case 0x21:
		case 0x22:
		case 0x23:
			if (len > 13)
				return -1;
			break;
		case 0x15:
		case 0x25:
			if (len > 0x21)
				return -1;
			break;
		default:
			break;
		}

		switch (tag) {
		case 0x10:
		case 0x20:
			aossOsMemcpy(outCfg->keys[0], cur->value, len);
			outCfg->keyLen = len;
			break;
		case 0x11:
		case 0x21:
			aossOsMemcpy(outCfg->keys[1], cur->value, len);
			outCfg->keyLen = len;
			break;
		case 0x12:
		case 0x22:
			aossOsMemcpy(outCfg->keys[2], cur->value, len);
			outCfg->keyLen = len;
			break;
		case 0x13:
		case 0x23:
			aossOsMemcpy(outCfg->keys[3], cur->value, len);
			outCfg->keyLen = len;
			break;
		case 0x15:
		case 0x25:
			if (len != 0 && cur->value[len - 1] != 0)
				return -1;
			aossOsMemcpy(outCfg->ssid, cur->value, len);
			break;
		default:
			return -1;
		}

		nextOff = cur->nextOff;
		if (nextOff == 0)
			return 0;
		cur = (const AossConfigSubBlock *)(block + aossOsNtohs(nextOff));
	}
}

/* 0x8118a4a0 */
SceInt32 aossHandleConfigReply(SceInt32 stage, AossRecvPacketBuf *buf,
                               SceInt32 *retryCount, const AossTxId *txIds)
{
	AossPacket *pkt = &buf->pkt;
	AossMsgHeader *msgHdr = (AossMsgHeader *)pkt->payload;
	SceSize keyLen;
	SceInt32 remain;
	SceUInt8 *blk;
	SceUInt32 mask = 0;

	if (stage != 1) {
		++(*retryCount);
		return stage;
	}

	keyLen = aossOsStrnlen("MELCO", 6);
	aossScramble((SceUInt8 *)&pkt->hdr.txId, 8, "MELCO", (SceInt32)keyLen);

	if (aossOsMemcmp(txIds[1].mac, pkt->hdr.txId.mac, 6) != 0 ||
	    (SceInt32)(aossOsNtohs(txIds[1].seq) + 1) != (SceInt32)aossOsNtohs(pkt->hdr.txId.seq)) {
		++(*retryCount);
		return 1;
	}

	if ((SceInt16)aossOsNtohs(msgHdr->msgLen) <= 0) {
		++(*retryCount);
		return 1;
	}

	if (msgHdr->msgType == 7) {
		AossErrorPayload *errPkt = (AossErrorPayload *)pkt->payload;
		SceInt32 code = (SceInt32)aossOsNtohl((SceUInt32)errPkt->errCode);
		if (code == -2)
			s_protoErr = 20;
		else if ((SceInt32)aossOsNtohl((SceUInt32)errPkt->errCode) == -3)
			s_protoErr = 21;
		else
			s_protoErr = 24;
		return -1;
	}

	aossOsMemset(&s_parsedConfigs, 0, sizeof(s_parsedConfigs));
	remain = (SceInt32)aossOsNtohs(pkt->hdr.payloadLen);
	if (remain <= 0) {
		++(*retryCount);
		return 1;
	}

	blk = pkt->payload;
	while (((const AossMsgHeader *)blk)->msgType != s_configBlockType) {
		SceInt32 step = (SceInt32)aossOsNtohs(((const AossMsgHeader *)blk)->msgLen) + 4;
		remain -= step;
		blk += step;
		if (remain <= 0) {
			++(*retryCount);
			return 1;
		}
	}

	{
		SceInt32 subRemain = (SceInt32)aossOsNtohs(((const AossMsgHeader *)blk)->msgLen);
		SceUInt8 *sub = blk + sizeof(AossMsgHeader);
		SceInt32 rc = 0;

		while (subRemain > 0) {
			const AossConfigSubBlock *subHdr = (const AossConfigSubBlock *)sub;
			switch (subHdr->blockType) {
			case 3:
				rc = aossParseWepBlock(sub, &s_parsedConfigs.wep64);
				mask |= 1u;
				break;
			case 4:
				rc = aossParseWepBlock(sub, &s_parsedConfigs.wep128);
				mask |= 2u;
				break;
			case 5:
				rc = aossParseWpaBlock(sub, &s_parsedConfigs.wpaTkip);
				mask |= 4u;
				break;
			case 6:
				rc = aossParseWpaBlock(sub, &s_parsedConfigs.wpaAes);
				mask |= 8u;
				break;
			case 10: {
				SceInt32 extLen = (SceInt32)aossOsNtohs(subHdr->valueLen);
				if (extLen > 0 && subHdr->tag == 0x70) {
					aossOsMemcpy(s_peerDesc.extInfo, subHdr->value, (SceSize)extLen);
					rc = 0;
				} else {
					rc = -1;
				}
				break;
			}
			default:
				rc = -3;
				break;
			}
			if (rc != 0)
				break;
			{
				SceInt32 step = (SceInt32)aossOsNtohs(subHdr->blockLen) + 4;
				subRemain -= step;
				sub += step;
			}
		}

		if (rc < 0) {
			++(*retryCount);
			return 1;
		}
		if (rc == 0)
			s_protoCtx.recvSecMask |= mask;
	}

	if ((s_protoCtx.reqSecMask & s_protoCtx.recvSecMask) != 0) {
		*retryCount = 0;
		return 2;
	}
	return 1;
}

/* 0x8118a6dc */
SceInt32 aossHandleRecvPacket(SceInt32 stage, AossRecvPacketBuf *buf,
                              SceInt32 *retryCount, const AossTxId *txIds)
{
	AossPacket *pkt = &buf->pkt;
	SceUInt8 rxId[8];
	SceSize keyLen;
	SceUInt16 cmd;

	if ((SceInt16)aossOsNtohs(pkt->hdr.version) <= 0) {
		++(*retryCount);
		return stage;
	}

	if (pkt->hdr.protoVer != 0x11) {
		++(*retryCount);
		return stage;
	}

	aossOsMemcpy(rxId, &pkt->hdr.txId, 8);
	keyLen = aossOsStrnlen("MELCO", 6);
	if (aossScramble(rxId, 8, "MELCO", (SceInt32)keyLen) == -1) {
		s_protoErr = 2;
	} else {
		SceInt32 allZero = 1;
		SceInt32 i;
		cmd = aossOsNtohs(pkt->hdr.command);
		for (i = 0; i < 6; ++i) {
			if (s_sessionKey[i] != 0) {
				allZero = 0;
				break;
			}
		}
		if (allZero) {
			if (cmd != 0x1000) {
				++(*retryCount);
				return stage;
			}
		} else {
			if (aossOsMemcmp(s_sessionKey, rxId, 6) != 0) {
				++(*retryCount);
				return stage;
			}
		}

		if (aossOsNtohs(pkt->hdr.command) == 0x1000)
			aossOsMemcpy(s_sessionKey, rxId, 8);

		if ((aossOsNtohs(pkt->hdr.flags) & 0x0Fu) != 0) {
			AossEncPayloadHeader *encHdr = (AossEncPayloadHeader *)pkt->payload;
			SceUInt16 encLen = aossOsNtohs(encHdr->plainLen);
			SceUInt8 *plain = (SceUInt8 *)aossOsMalloc(encLen);
			if (plain == NULL) {
				s_protoErr = 2;
				++(*retryCount);
				return stage;
			}
			{
				SceUInt8 expectedCrc = pkt->hdr.crc8;
				AossRc4Ctx rc4;
				rc4.sbox = (SceUInt8 *)aossOsMalloc(encLen);
				if (rc4.sbox == NULL) {
					s_protoErr = 2;
					aossOsFree(plain);
					++(*retryCount);
					return stage;
				}
				aossOsMemcpy(s_rc4Key, &encHdr->iv, 2);
				aossOsMemcpy(s_rc4Key + 2, s_sessionKey, 8);
				aossRc4Init(&rc4, s_rc4Key, 10, encLen);
				for (i = 0; i < (SceInt32)encLen; ++i) {
					SceUInt8 si, sj, t;
					rc4.i = (SceUInt8)((rc4.i + 1) % rc4.len);
					si = rc4.sbox[rc4.i];
					rc4.j = (SceUInt8)((si + rc4.j) % rc4.len);
					sj = rc4.sbox[rc4.j];
					rc4.sbox[rc4.j] = si;
					rc4.sbox[rc4.i] = sj;
					t = rc4.sbox[(SceUInt32)(si + sj) % rc4.len];
					plain[i] = (SceUInt8)(t ^ encHdr->data[i]);
				}
				{
					SceUInt32 crc = 0xFFFFFFFFu;
					for (i = 0; i < 256; ++i) {
						SceUInt32 c = (SceUInt32)i;
						SceInt32 b;
						for (b = 0; b < 8; ++b) {
							if ((c & 1u) != 0)
								c = (c >> 1) ^ 0xEDB88320u;
							else
								c >>= 1;
						}
						s_crc32Table[i] = c;
					}
					for (i = 0; i < (SceInt32)encLen; ++i)
						crc = s_crc32Table[(SceUInt8)(crc ^ plain[i])] ^ (crc >> 8);
					if (((SceUInt8)(crc ^ 0xFFFFFFFFu) ^ expectedCrc) != 0) {
						s_protoErr = 18;
						aossOsFree(rc4.sbox);
						aossOsFree(plain);
						++(*retryCount);
						return stage;
					}
				}
				aossOsFree(rc4.sbox);
				aossOsMemcpy(pkt->payload, plain, encLen);
				pkt->hdr.payloadLen = aossOsHtons(encLen);
				aossOsFree(plain);
			}
		}
	}

	cmd = aossOsNtohs(pkt->hdr.command);
	switch (cmd) {
	case 0x1010:
		return aossHandleHelloReply(stage, buf, retryCount, txIds);
	case 0x2010:
		return aossHandleConfigReply(stage, buf, retryCount, txIds);
	case 0x3010: {
		AossErrorPayload *errPkt = (AossErrorPayload *)pkt->payload;
		if (stage != 2) {
			++(*retryCount);
			return stage;
		}
		keyLen = aossOsStrnlen("MELCO", 6);
		aossScramble((SceUInt8 *)&pkt->hdr.txId, 8, "MELCO", (SceInt32)keyLen);
		if (aossOsMemcmp(txIds[2].mac, pkt->hdr.txId.mac, 6) != 0 ||
		    (SceInt32)(aossOsNtohs(txIds[2].seq) + 1) != (SceInt32)aossOsNtohs(pkt->hdr.txId.seq)) {
			++(*retryCount);
			return 2;
		}
		if (errPkt->hdr.msgType != 7 || (SceInt16)aossOsNtohs(errPkt->hdr.msgLen) <= 0) {
			++(*retryCount);
			return 2;
		}
		if (aossOsNtohl((SceUInt32)errPkt->errCode) == 0)
			return 100;
		if ((SceInt32)aossOsNtohl((SceUInt32)errPkt->errCode) == -2)
			s_protoErr = 20;
		else if ((SceInt32)aossOsNtohl((SceUInt32)errPkt->errCode) == -3)
			s_protoErr = 21;
		else
			s_protoErr = 24;
		return -1;
	}
	default:
		return stage;
	}
}

static SceInt32 aossIsPrintableAscii(const char *str, SceInt32 len)
{
	const SceUInt8 *p = (const SceUInt8 *)str;
	SceInt32 i;
	for (i = 0; i < len; ++i) {
		SceUInt8 c = *p++;
		if (c < 0x20u || c > 0x7Fu)
			return 0;
	}
	return 1;
}

/* 0x8118aad8 */
SceInt32 aossCopyResult(AossParam *param)
{
	AossResultData *res = &param->result;
	SceUInt16 mask;
	SceInt32 len;

	if (res == NULL)
		return -1;

	param->secMask = (SceUInt16)(s_protoCtx.reqSecMask & s_protoCtx.recvSecMask);
	aossOsMemset(res, 0, sizeof(*res));
	mask = param->secMask;

	do {
		if ((mask & 1) != 0) {
			aossOsMemcpy(res->wep64Key[0], s_parsedConfigs.wep64.keys[0], s_parsedConfigs.wep64.keyLen);
			aossOsMemcpy(res->wep64Key[1], s_parsedConfigs.wep64.keys[1], s_parsedConfigs.wep64.keyLen);
			aossOsMemcpy(res->wep64Key[2], s_parsedConfigs.wep64.keys[2], s_parsedConfigs.wep64.keyLen);
			aossOsMemcpy(res->wep64Key[3], s_parsedConfigs.wep64.keys[3], s_parsedConfigs.wep64.keyLen);
			len = (SceInt32)aossOsStrnlen(s_parsedConfigs.wep64.ssid, 40);
			if (!aossIsPrintableAscii(s_parsedConfigs.wep64.ssid, len))
				break;
			aossOsMemcpy(res->wep64Ssid, s_parsedConfigs.wep64.ssid,
			             aossOsStrnlen(s_parsedConfigs.wep64.ssid, 40));
			mask = param->secMask;
		}

		if ((mask & 2) != 0) {
			aossOsMemcpy(res->wep128Key[0], s_parsedConfigs.wep128.keys[0], s_parsedConfigs.wep128.keyLen);
			aossOsMemcpy(res->wep128Key[1], s_parsedConfigs.wep128.keys[1], s_parsedConfigs.wep128.keyLen);
			aossOsMemcpy(res->wep128Key[2], s_parsedConfigs.wep128.keys[2], s_parsedConfigs.wep128.keyLen);
			aossOsMemcpy(res->wep128Key[3], s_parsedConfigs.wep128.keys[3], s_parsedConfigs.wep128.keyLen);
			len = (SceInt32)aossOsStrnlen(s_parsedConfigs.wep128.ssid, 40);
			if (!aossIsPrintableAscii(s_parsedConfigs.wep128.ssid, len))
				break;
			aossOsMemcpy(res->wep128Ssid, s_parsedConfigs.wep128.ssid,
			             aossOsStrnlen(s_parsedConfigs.wep128.ssid, 40));
			mask = param->secMask;
		}

		if ((mask & 4) != 0) {
			if (s_parsedConfigs.wpaTkip.keyLen > 1) {
				const SceUInt8 *p = (const SceUInt8 *)s_parsedConfigs.wpaTkip.key;
				SceInt32 i = 0;
				do {
					SceUInt8 c = *p++;
					if (c < 0x20u || c > 0x7Fu)
						goto cleanup_fail;
				} while (++i < s_parsedConfigs.wpaTkip.keyLen - 1);
			}
			aossOsMemcpy(res->wpaTkipKey, s_parsedConfigs.wpaTkip.key, s_parsedConfigs.wpaTkip.keyLen);
			len = (SceInt32)aossOsStrnlen(s_parsedConfigs.wpaTkip.ssid, 40);
			if (!aossIsPrintableAscii(s_parsedConfigs.wpaTkip.ssid, len))
				break;
			aossOsMemcpy(res->wpaTkipSsid, s_parsedConfigs.wpaTkip.ssid,
			             aossOsStrnlen(s_parsedConfigs.wpaTkip.ssid, 40));
			mask = param->secMask;
		}

		if ((mask & 8) != 0) {
			if (s_parsedConfigs.wpaAes.keyLen > 1) {
				const SceUInt8 *p = (const SceUInt8 *)s_parsedConfigs.wpaAes.key;
				SceInt32 i = 0;
				do {
					SceUInt8 c = *p++;
					if (c < 0x20u || c > 0x7Fu)
						goto cleanup_fail;
				} while (++i < s_parsedConfigs.wpaAes.keyLen - 1);
			}
			aossOsMemcpy(res->wpaAesKey, s_parsedConfigs.wpaAes.key, s_parsedConfigs.wpaAes.keyLen);
			len = (SceInt32)aossOsStrnlen(s_parsedConfigs.wpaAes.ssid, 40);
			if (!aossIsPrintableAscii(s_parsedConfigs.wpaAes.ssid, len))
				break;
			aossOsMemcpy(res->wpaAesSsid, s_parsedConfigs.wpaAes.ssid,
			             aossOsStrnlen(s_parsedConfigs.wpaAes.ssid, 40));
		}

		param->errCode = 0;
		return 0;
	} while (0);

cleanup_fail:
	aossOsMemset(res, 0, sizeof(*res));
	return -1;
}

static SceInt32 aossOpenBoundSocket(SceUInt32 localIp, SceInt32 *bcastOpt)
{
	SceNetSockaddrIn sa;

	s_protoSock = aossOsSocket("AOSS", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
	if (s_protoSock < 0)
		return -1;
	if (aossOsSetsockopt(s_protoSock, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST,
	                     bcastOpt, sizeof(*bcastOpt)) < 0) {
		s_protoErr = 11;
		return -1;
	}

	aossOsMemset(&sa, 0, sizeof(sa));
	sa.sin_family = SCE_NET_AF_INET;
	sa.sin_addr.s_addr = aossOsHtonl(localIp);
	sa.sin_port = aossOsHtons(22416);
	if (aossOsBind(s_protoSock, (const SceNetSockaddr *)&sa, sizeof(sa)) < 0)
		return -1;
	return 0;
}

/* 0x8118ad8c */
SceInt32 aossRunProtocol(AossParam *param)
{
	SceInt32 bcast = 1;
	SceInt32 retryCount = 0;
	AossTxId txIds[3];
	AossConnectReq connReq;
	AossAddrPair addrs;
	SceNetSockaddr fromAddr;
	SceUInt32 fromLen;
	SceNetEpollEvent epEv;
	SceNetEpollEvent epOut;
	SceInt16 scanRetries;
	SceInt16 protoRetries;
	SceInt16 scanInterval;
	SceInt16 protoInterval;
	SceInt16 recvTimeout;
	SceInt16 i;
	SceUInt32 localIp;
	SceInt32 recvTimeoutUs;
	SceInt32 halfRetries;
	SceInt32 stage;
	SceInt32 canFallbackIp;
	SceInt32 protoRes = -1;
	SceInt32 needRebind = 1;
	SceInt32 done = 0;

	aossOsMemset(txIds, 0, sizeof(txIds));

	scanRetries = (param->scanRetries == -1) ? 10 : param->scanRetries;
	protoRetries = (param->protoRetries == -1) ? 10 : param->protoRetries;
	scanInterval = (param->scanIntervalMs == -1) ? 100 : param->scanIntervalMs;
	protoInterval = (param->protoIntervalMs == -1) ? 100 : param->protoIntervalMs;
	recvTimeout = (param->recvTimeoutMs == -1) ? 2000 : param->recvTimeoutMs;

	aossOsMemset(s_sessionKey, 0, sizeof(s_sessionKey));
	s_protoErr = 1;
	aossOsMemset(&s_protoCtx, 0, sizeof(s_protoCtx));

	s_protoCtx.deviceName = param->deviceName;
	s_protoCtx.deviceNameLen = (SceInt32)param->deviceNameLen;
	s_protoCtx.reqSecMask = param->secMask & 0x0Fu;
	s_protoCtx.recvSecMask = 0;
	s_protoCtx.deviceType = (SceInt8)param->deviceType;
	s_protoCtx.peerIp = 0xC0A80B01u;
	s_protoCtx.hasPeerIp = 0;

	if ((param->secMask & 1) == 0) {
		s_protoErr = 19;
		param->errCode = 15;
		aossFreeLists();
		return -1;
	}

	if (s_protoState != 0) {
		s_protoState = 0;
		aossOsNotifyState(0);
	}

	for (i = 0;; ++i) {
		SceInt32 found;
		if (s_scanList != NULL) {
			aossOsFree(s_scanList);
			s_scanList = NULL;
		}
		if (aossOsScan(&s_scanList) == -1) {
			param->errCode = 15;
			aossFreeLists();
			return -1;
		}
		found = aossFindAossAp(s_scanList);
		if (found == 4) {
			param->errCode = 2;
			aossFreeLists();
			return -1;
		}
		if (found == 0)
			break;
		if (i >= scanRetries) {
			param->errCode = 1;
			aossFreeLists();
			return -1;
		}
		aossOsDelayMs(scanInterval);
	}

	if (s_protoState != 1) {
		s_protoState = 1;
		aossOsNotifyState(1);
	}

	aossOsMemset(&connReq, 0, sizeof(connReq));
	connReq.ssidLen = (SceUInt32)aossOsStrnlen("ESSID-AOSS", 11);
	aossOsMemcpy(connReq.ssid, "ESSID-AOSS", connReq.ssidLen);
	connReq.secType = 1;
	connReq.keyLen = (SceUInt32)aossOsStrnlen("MELCO", 6);
	if (connReq.keyLen > 13) {
		param->errCode = 15;
		aossFreeLists();
		return -1;
	}
	aossOsMemcpy(connReq.key, "MELCO", connReq.keyLen);

	s_assocInfo = (AossAssocInfo *)aossOsMalloc(sizeof(AossAssocInfo));
	if (s_assocInfo == NULL) {
		param->errCode = 15;
		aossFreeLists();
		return -1;
	}
	aossOsMemset(s_assocInfo, 0, sizeof(AossAssocInfo));

	for (i = 0; i <= scanRetries; ++i) {
		SceInt32 rc = aossOsConnectAp(&connReq, s_assocInfo);
		if (rc == -1) {
			param->errCode = 15;
			aossFreeLists();
			return -1;
		}
		if (rc == 0 && s_assocInfo->connected == 1)
			break;
		aossOsDelayMs(scanInterval);
	}
	if (i > scanRetries) {
		param->errCode = 15;
		aossFreeLists();
		return -1;
	}

	localIp = 0xC0A80B65u;
	recvTimeoutUs = 1000 * recvTimeout;
	halfRetries = protoRetries / 2;
	stage = 0;
	canFallbackIp = 1;

	while (!done) {
		if (needRebind) {
			needRebind = 0;
			if (aossOsSetIpConfig(localIp, 0xFFFFFF00u, 0xC0A80B65u) != 0) {
				s_protoErr = 12;
				param->errCode = 15;
				aossFreeLists();
				return -1;
			}
			aossFreeLists();

			for (i = 0; i < 3; ++i) {
				SceInt16 randSeq;
				aossOsMemcpy(txIds[i].mac, param->macAddr, 6);
				randSeq = (SceInt16)aossOsRand();
				if (randSeq == -1)
					randSeq = -2;
				txIds[i].seq = aossOsHtons((SceUInt16)randSeq);
			}

			if (aossOpenBoundSocket(localIp, &bcast) < 0) {
				param->errCode = 15;
				aossFreeLists();
				return -1;
			}
		}

		aossOsMemset(&addrs, 0, sizeof(addrs));
		addrs.peerIp = 0xC0A80B01u;
		addrs.localIp = localIp;

		while (!done && !needRebind) {
			SceInt32 eid;
			SceInt32 waitRet = 0;
			SceInt32 timedOut = 1;

			if (stage == 1 && s_protoCtx.hasPeerIp != 1) {
				SceUInt32 nextIp;
				if (s_protoSock != -1)
					aossOsSocketClose(s_protoSock);
				s_protoSock = -1;

				nextIp = (s_protoCtx.peerIp & s_protoCtx.peerMask) |
				         ((s_protoCtx.peerIp & ~s_protoCtx.peerMask) + 1);
				if (((~s_protoCtx.peerMask) | (s_protoCtx.peerIp & s_protoCtx.peerMask)) <= nextIp)
					nextIp = (s_protoCtx.peerIp & s_protoCtx.peerMask) | 1u;
				localIp = nextIp;

				if (aossOsSetIpConfig(localIp, s_protoCtx.peerMask, localIp) != 0) {
					param->errCode = 15;
					s_protoErr = 12;
					aossFreeLists();
					return -1;
				}
				s_protoCtx.hasPeerIp = 1;

				if (aossOpenBoundSocket(localIp, &bcast) < 0) {
					param->errCode = 15;
					aossFreeLists();
					return -1;
				}
			}

			if (aossSendPacket(stage, &addrs, txIds, s_protoSock) == -1) {
				s_protoErr = stage + 0x1000;
				param->errCode = 15;
				aossFreeLists();
				return -1;
			}

			aossOsMemset(s_pktBuf, 0, sizeof(*s_pktBuf));
			eid = aossOsEpollCreate("AOSS", 0);
			if (eid >= 0) {
				aossOsMemset(&epEv, 0, sizeof(epEv));
				epEv.events = SCE_NET_EPOLLIN;
				epEv.data.fd = s_protoSock;
				if (aossOsEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, s_protoSock, &epEv) >= 0) {
					waitRet = aossOsEpollWait(eid, &epOut, 1, recvTimeoutUs);
					if (waitRet > 0)
						timedOut = 0;
				}
				aossOsEpollDestroy(eid);
			}

			if (timedOut) {
				++retryCount;
				if (stage == 0 && canFallbackIp != 0 && retryCount > halfRetries) {
					if (s_protoSock != -1)
						aossOsSocketClose(s_protoSock);
					s_protoSock = -1;
					localIp = 0xC0A80B66u;
					canFallbackIp = 0;
					needRebind = 1;
					break;
				}
				if (retryCount > protoRetries) {
					if (stage == 0)
						s_protoErr = 15;
					else if (stage == 1)
						s_protoErr = 16;
					else
						s_protoErr = 17;
					protoRes = -1;
					done = 1;
					break;
				}
				aossOsDelayMs(protoInterval);
				continue;
			}

			{
				SceInt32 rxLen;
				SceInt32 nextStage;

				fromLen = sizeof(fromAddr);
				rxLen = aossOsRecvfrom(s_protoSock, &s_pktBuf->pkt, 1500, 0, &fromAddr, &fromLen);
				s_pktBuf->sock = s_protoSock;
				s_pktBuf->recvLen = (SceInt32)aossOsNtohs((SceUInt16)rxLen);

				nextStage = aossHandleRecvPacket(stage, s_pktBuf, &retryCount, txIds);
				if (nextStage == 100) {
					protoRes = 0;
					done = 1;
					break;
				}
				if (nextStage == -1) {
					protoRes = -1;
					done = 1;
					break;
				}
				if (nextStage == stage) {
					if (retryCount > protoRetries) {
						if (stage == 0)
							s_protoErr = 15;
						else if (stage == 1)
							s_protoErr = 16;
						else
							s_protoErr = 17;
						protoRes = -1;
						done = 1;
						break;
					}
					aossOsDelayMs(protoInterval);
					continue;
				}
				if (nextStage == 2) {
					SceInt32 rescanIdx = (scanRetries >= 2) ? (SceInt16)(scanRetries - 2) : 0;
					if (s_protoState != 4) {
						s_protoState = 4;
						aossOsNotifyState(4);
					}
					for (;; ++rescanIdx) {
						SceInt32 found;
						if (s_scanList != NULL) {
							aossOsFree(s_scanList);
							s_scanList = NULL;
						}
						if (aossOsScan(&s_scanList) == -1) {
							param->errCode = 15;
							aossFreeLists();
							return -1;
						}
						found = aossFindAossAp(s_scanList);
						if (found == 4) {
							param->errCode = 2;
							aossFreeLists();
							return -1;
						}
						if (found == 0) {
							aossFreeLists();
							break;
						}
						if (rescanIdx >= scanRetries) {
							param->errCode = 1;
							aossFreeLists();
							return -1;
						}
						aossOsDelayMs(scanInterval);
					}
				}
				stage = nextStage;
				break;
			}
		}
	}

	if (s_protoSock != -1)
		aossOsSocketClose(s_protoSock);
	s_protoSock = -1;

	if (protoRes != 0) {
		switch (s_protoErr) {
		case 15: param->errCode = 3; break;
		case 16: param->errCode = 4; break;
		case 17: param->errCode = 5; break;
		case 20: param->errCode = 7; break;
		case 21: param->errCode = 8; break;
		default: param->errCode = 15; break;
		}
		aossFreeLists();
		return -1;
	}

	if (aossCopyResult(param) != 0) {
		param->errCode = 6;
		aossFreeLists();
		return -1;
	}
	return 0;
}

/* 0x8118ba20 */
SceInt32 aossCoreExecute(AossParam *param)
{
	SceInt32 ret;

	if (param->scanRetries == 0 || param->scanRetries < -1 ||
	    param->scanIntervalMs < -1 ||
	    param->protoRetries == 0 || param->protoRetries < -1 ||
	    param->protoIntervalMs < -1 ||
	    param->recvTimeoutMs < -1 ||
	    param->deviceNameLen == 0 || param->deviceNameLen > 0x100 ||
	    param->deviceName[param->deviceNameLen - 1] != '\0') {
		param->errCode = 15;
		aossFreeLists();
		return -1;
	}

	s_pktBuf = (AossRecvPacketBuf *)aossOsMalloc(sizeof(AossRecvPacketBuf));
	if (s_pktBuf == NULL) {
		param->errCode = 15;
		aossFreeLists();
		return -1;
	}

	ret = aossRunProtocol(param);
	aossOsFree(s_pktBuf);
	aossFreeLists();
	if (s_protoSock != -1)
		aossOsSocketClose(s_protoSock);
	return ret;
}

/* 0x8118bb90 */
SceUInt32 aossCoreGetVersion(void)
{
	return 0x02000768u;
}
