/*
 * DTCPIP-SW AKE wire framing and DTCP-IP AKE command/response packet hierarchy.
 */

#ifndef SW_AKE_PACKET_H
#define SW_AKE_PACKET_H

#include "../osal/sw_osal_cpp.h"
#include "../common/sw_cert_srm.h"

#include <string.h>
#include <new>

/* ---- DTCP-IP AKE packet type bitmask flags (64-bit) ---- */
enum SwAkePacketTypeBits {
	SW_AKE_PKT_UNKNOWN              = 0,
	SW_AKE_PKT_CHALLENGE_CMD        = 1,
	SW_AKE_PKT_RESPONSE_CMD         = 2,
	SW_AKE_PKT_EXCHANGE_KEY_CMD     = 4,
	SW_AKE_PKT_SRM_CMD              = 8,
	SW_AKE_PKT_CONTENT_KEY_REQ_CMD  = 16,
	SW_AKE_PKT_RTT_READY_CMD        = 0x80,
	SW_AKE_PKT_AKE_STATUS_CMD       = 0x40,
	SW_AKE_PKT_RTT_SETUP_CMD        = 0x100,
	SW_AKE_PKT_RTT_TEST_CMD         = 0x200,
	SW_AKE_PKT_RTT_VERIFY_CMD       = 0x400,
	SW_AKE_PKT_RTT_VERIFY_READY_CMD = 0x800,
	SW_AKE_PKT_CAPABILITY_EXCH_CMD  = 0x8000,
	SW_AKE_PKT_BG_SRM_CMD           = 0x200000000ULL,
	SW_AKE_PKT_MV_INIT_CMD          = 0x2000,
	SW_AKE_PKT_MV_FINALIZE_CMD      = 0x4000,
	SW_AKE_PKT_CHALLENGE_RSP        = 0x10000,
	SW_AKE_PKT_RESPONSE_RSP         = 0x20000,
	SW_AKE_PKT_EXCHANGE_KEY_RSP     = 0x40000,
	SW_AKE_PKT_SRM_RSP              = 0x80000,
	SW_AKE_PKT_CONTENT_KEY_REQ_RSP  = 0x100000,
	SW_AKE_PKT_RTT_READY_RSP        = 0x200000,
	SW_AKE_PKT_RTT_SETUP_RSP        = 0x400000,
	SW_AKE_PKT_AKE_STATUS_RSP       = 0x1000000,
	SW_AKE_PKT_RTT_TEST_RSP         = 0x2000000,
	SW_AKE_PKT_RTT_VERIFY_RSP       = 0x4000000,
	SW_AKE_PKT_RTT_VERIFY_READY_RSP = 0x8000000,
	SW_AKE_PKT_CAPABILITY_EXCH_RSP  = 0x10000000,
	SW_AKE_PKT_BG_SRM_RSP           = 0x20000000,
	SW_AKE_PKT_REJECT_RSP           = 0x40000000
};

/* ---- DTCP-IP AKE subfunction codes ---- */
enum SwAkeSubfunction {
	SW_AKE_SUBFN_CHALLENGE         = 0x01,
	SW_AKE_SUBFN_RESPONSE          = 0x02,
	SW_AKE_SUBFN_EXCHANGE_KEY      = 0x03,
	SW_AKE_SUBFN_SRM               = 0x04,
	SW_AKE_SUBFN_CONTENT_KEY_REQ   = 0x05,
	SW_AKE_SUBFN_CAPABILITY_EXCH   = 0x06,
	SW_AKE_SUBFN_RTT_READY         = 0x40,
	SW_AKE_SUBFN_RTT_SETUP         = 0x41,
	SW_AKE_SUBFN_RTT_TEST          = 0x42,
	SW_AKE_SUBFN_RTT_VERIFY        = 0x43,
	SW_AKE_SUBFN_RTT_VERIFY_READY  = 0x44,
	SW_AKE_SUBFN_MV_INIT           = 0x48,
	SW_AKE_SUBFN_MV_FINALIZE       = 0x49,
	SW_AKE_SUBFN_MV_COMPLETE       = 0x4A,
	SW_AKE_SUBFN_MV_CANCEL         = 0x4B,
	SW_AKE_SUBFN_AKE_CANCEL        = 0x80,
	SW_AKE_SUBFN_STATUS            = 0x81
};

/* ---- SwAkeFrameBase (3-byte DTCP-IP transport header: type + 16-bit big-endian length) ---- */
class SwAkeFrameBase {
public:
	SwAkeFrameBase(uint32_t frameKind, uint16_t payloadLen, uint8_t frameType,
		       uint8_t akeProcedure, uint8_t statusCode);
	virtual ~SwAkeFrameBase();

	virtual int serialize(uint8_t **outBuf, uint32_t *outLen);
	virtual int build();

	virtual int parse(const uint8_t *buf, uint32_t len);
	virtual int getFrameHeader(void *out4, uint32_t *offset) const;
	virtual uint16_t payloadLength() const { return m_payloadLen; }
	virtual uint8_t frameType() const { return m_frameType; }
	virtual uint8_t akeProcedure() const { return m_akeProcedure; }
	virtual int serializeHeaders(uint8_t *out, uint32_t *offset) const = 0;
	virtual bool isAkeFrame() const { return m_frameKind == 0; }
	virtual bool isControlFrame() const { return m_frameKind == 1; }
	virtual uint8_t statusCode() const { return m_statusCode; }

	const uint8_t *wireData() const { return m_wireBuf; }
	bool hasHdr4() const;

	int parseFrameHeader(const uint8_t *buf, uint32_t len);
	int buildFrameHeader();

protected:
	__attribute__((always_inline)) void resetWire()
	{
		delete[] m_wireBuf;
		m_wireBuf = NULL;
	}

	uint32_t m_frameKind;		/* +0x04 */
	uint8_t m_frameType;		/* +0x08 */
	uint8_t : 8;	/* +0x09 */
	uint16_t m_payloadLen;		/* +0x0A */
	uint8_t m_akeProcedure;		/* +0x0C */
	uint8_t m_statusCode;		/* +0x0D */
	uint8_t : 8;	/* +0x0E */
	uint8_t : 8;	/* +0x0F */
	uint8_t *m_hdr4;		/* +0x10 */
	uint8_t *m_wireBuf;		/* +0x14 */
};

/* ---- SwAkeControlFrame (raw frame, vtable 0x8109C604) ----
 * The frame base's wire slot (+0x14) holds the source packet interface; the
 * derived words are the payload pointer/size the caller passed, the array the
 * build allocates and the serialized length. */
class SwAkeControlFrame : public SwAkeFrameBase {
public:
	__attribute__((always_inline)) void *source() const
	{
		return m_wireBuf;
	}
	__attribute__((always_inline)) void setSource(void *source)
	{
		m_wireBuf = static_cast<uint8_t *>(source);
	}

	void *m_payload;		/* +0x18 */
	void *m_payloadSize;		/* +0x1C */
	uint8_t *m_payloadArray;	/* +0x20 */
	uint32_t m_payloadLength;	/* +0x24 */
};

/* ---- SwAkePacket (7-byte AKE command/response header + optional payload) ---- */
/* the payload word pair every concrete packet keeps at +0x30/+0x34; the parsed
 * per-type packets reuse the same two words for their body pointers/extents, so
 * the base accessors read them through SwAkePacketData (defined below) */
class SwAkePacketData;

class SwAkePacket : public SwAkeFrameBase {
public:
	SwAkePacket(uint64_t typeMask, uint16_t payloadLen, uint8_t frameType,
		    uint8_t ctypeOrResponse, uint8_t subfunction, uint8_t akeLabel,
		    uint8_t exchKey, uint8_t akeInfoLen, uint8_t exchKeyType,
		    uint8_t subfnParam, uint8_t akeProcedure, uint8_t statusCode,
		    uint8_t versionHi, uint8_t versionLo);
	virtual ~SwAkePacket();

	virtual int build() = 0;
	virtual int parse(const uint8_t *buf, uint32_t len) = 0;
	virtual int serializeHeaders(uint8_t *out, uint32_t *offset) const;
	virtual int getAkeHeader(void *out7) const;
	int getAkeHeader(void *out7, uint32_t *offset) const;

	/* per-TU out-of-line copies of build() */
	static int buildCopy01(SwAkePacket *packet);
	static int buildCopy02(SwAkePacket *packet);
	static int buildCopy03(SwAkePacket *packet);
	static int buildCopy04(SwAkePacket *packet);
	static int buildCopy05(SwAkePacket *packet);
	static int buildCopy06(SwAkePacket *packet);
	static int buildCopy07(SwAkePacket *packet);
	static int buildCopy08(SwAkePacket *packet);
	static int buildCopy09(SwAkePacket *packet);
	static int buildCopy10(SwAkePacket *packet);
	static int buildCopy11(SwAkePacket *packet);
	static int buildCopy12(SwAkePacket *packet);
	static int buildCopy13(SwAkePacket *packet);
	static int buildCopy14(SwAkePacket *packet);
	static int buildCopy15(SwAkePacket *packet);
	static int buildCopy16(SwAkePacket *packet);
	static int buildCopy17(SwAkePacket *packet);
	static int buildCopy18(SwAkePacket *packet);
	static int buildCopy19(SwAkePacket *packet);

	uint64_t typeMask() const { return m_typeMask; }
	__attribute__((always_inline)) uint64_t rawTypeMask() const
	{
		return m_typeMask;
	}
	uint8_t versionHi() const { return m_versionHi; }
	uint8_t versionLo() const { return m_versionLo; }
	uint8_t ctype() const { return m_ctype; }
	uint8_t subfunction() const { return m_subfunction; }
	uint8_t akeLabel() const { return m_akeLabel; }
	uint8_t exchangeKeyByte() const { return m_exchKey; }
	uint8_t akeInfoFlag() const { return m_akeInfoFlag; }
	uint8_t exchKeyType() const { return m_exchKeyType; }
	uint8_t subfnParam() const { return m_subfnParam; }
	__attribute__((always_inline)) const uint8_t *akeHeader() const
	{
		return m_akeHdr7;
	}
	__attribute__((always_inline)) uint8_t rawSubfunction() const
	{
		return m_subfunction;
	}
	__attribute__((always_inline)) uint8_t rawAkeLabel() const
	{
		return m_akeLabel;
	}
	__attribute__((always_inline)) uint8_t rawExchangeKey() const
	{
		return m_exchKey;
	}
	__attribute__((always_inline)) uint8_t rawAkeInfoFlag() const
	{
		return m_akeInfoFlag;
	}
	__attribute__((always_inline)) uint8_t rawCtype() const
	{
		return m_ctype;
	}
	__attribute__((always_inline)) uint8_t rawExchKeyType() const
	{
		return m_exchKeyType;
	}
	__attribute__((always_inline)) uint8_t rawSubfnParam() const
	{
		return m_subfnParam;
	}
	__attribute__((always_inline)) uint8_t rawVersionHi() const
	{
		return m_versionHi;
	}
	__attribute__((always_inline)) uint8_t rawVersionLo() const
	{
		return m_versionLo;
	}

	int isVersionSupported() const;
	bool isCommand() const;
	bool isResponse() const;
	bool isStatusCommand() const;
	bool isStatusResponse() const { return m_typeMask == SW_AKE_PKT_AKE_STATUS_RSP; }
	bool isRejectResponse() const { return m_typeMask == SW_AKE_PKT_REJECT_RSP; }

	__attribute__((always_inline)) const uint8_t *payload() const;
	__attribute__((always_inline)) uint32_t payloadSize() const;
	__attribute__((always_inline)) const uint8_t *body() const
	{
		const uint8_t *frame = payload();

		return frame != NULL ? frame + 11 : NULL;
	}
	__attribute__((always_inline)) uint32_t bodySize() const
	{
		uint32_t size = payloadSize();

		return size > 11 ? size - 11 : 0;
	}

	/* Convenience builders for standard DTCP-IP AKE packets */
	static SwAkePacket *createMovePacket(uint8_t subfn, bool isResponse,
					     uint8_t akeLabel, uint8_t kxmLabel,
					     uint8_t akeProcedure, uint8_t status,
					     const void *body, uint32_t bodyLen);

	/* Factory: parse a complete framed DTCP-IP AKE packet from wire bytes */
	static int parseFrame(SwAkePacket **outPkt, const uint8_t *buf, unsigned int len);

	int buildAkeHeader();
	int parseAkeHeader(const uint8_t *buf, uint32_t len);

protected:

	uint64_t m_typeMask;
	uint8_t m_versionHi;
	uint8_t m_versionLo;
	uint8_t m_ctype;
	uint8_t m_subfunction;
	uint8_t m_akeLabel;
	uint8_t m_exchKey;
	uint8_t m_akeInfoFlag;
	uint8_t m_exchKeyType;
	uint8_t m_subfnParam;
	uint8_t *m_akeHdr7;
};

/* concrete packet carrying the payload in the per-type words at +0x30/+0x34 */
class SwAkePacketData : public SwAkePacket {
public:
	__attribute__((always_inline))
	SwAkePacketData(uint64_t typeMask, uint16_t payloadLen, uint8_t frameType,
			uint8_t ctypeOrResponse, uint8_t subfunction, uint8_t akeLabel,
			uint8_t exchKey, uint8_t akeInfoFlag, uint8_t exchKeyType,
			uint8_t subfnParam, uint8_t akeProcedure, uint8_t statusCode,
			uint8_t versionHi, uint8_t versionLo)
		: SwAkePacket(typeMask, payloadLen, frameType, ctypeOrResponse,
			      subfunction, akeLabel, exchKey, akeInfoFlag,
			      exchKeyType, subfnParam, akeProcedure, statusCode,
			      versionHi, versionLo),
		  m_payload(NULL), m_payloadSize(0) {}
	virtual ~SwAkePacketData();

	virtual int build();
	virtual int parse(const uint8_t *buf, uint32_t len);

	__attribute__((always_inline)) void clearPayload()
	{
		m_payload = NULL;
		m_payloadSize = 0;
	}

	__attribute__((always_inline)) void setPayloadView(uint8_t *data,
							  uint32_t len)
	{
		m_payload = data;
		m_payloadSize = len;
	}

	__attribute__((always_inline)) int setPayload(const void *data, uint32_t len)
	{
		uint32_t bodyLen = (data != NULL) ? len : 0;

		resetWire();
		m_wireBuf = new (std::nothrow) uint8_t[11u + bodyLen];
		if (!m_wireBuf)
			return 2;
		memset(m_wireBuf, 0, 11);
		if (bodyLen != 0)
			memcpy(m_wireBuf + 11, data, bodyLen);
		m_payload = m_wireBuf;
		m_payloadSize = 11u + bodyLen;
		m_payloadLen = (uint16_t)(8u + bodyLen);
		return 0;
	}

public:
	uint8_t *m_payload;	/* +0x30 */
	uint32_t m_payloadSize;	/* +0x34 */
};

__attribute__((always_inline)) inline const uint8_t *SwAkePacket::payload() const
{
	return static_cast<const SwAkePacketData *>(this)->m_payload;
}

__attribute__((always_inline)) inline uint32_t SwAkePacket::payloadSize() const
{
	return static_cast<const SwAkePacketData *>(this)->m_payloadSize;
}

/* fieldless derived packet variant (vtable 0x8109AF9C) */
class SwAkePacketVariant : public SwAkePacket {
public:
	virtual ~SwAkePacketVariant();
};

/* ---- SwAkeResponsePacket: AKE Response (type mask 0x2, 83-byte body) ----
 * body layout: 40-byte public key, 16-bit SRM version, one SRM generation
 * byte (high nibble reserved, low nibble generation), 40-byte signature. */
class SwAkeResponsePacket : public SwAkePacketVariant {
public:
	const uint8_t *m_publicKey;	/* +0x30: 40-byte public key */
	uint16_t m_srmVersion;		/* +0x34: SRM version */
	uint8_t m_reservedNibble;	/* +0x36: reserved high nibble */
	uint8_t m_srmGeneration;	/* +0x37: SRM generation (low nibble) */
	const uint8_t *m_signature;	/* +0x38: 40-byte signature */
	const uint8_t *m_raw;		/* +0x3C: received frame bytes */
	uint32_t m_rawLength;		/* +0x40: received frame length */
	uint8_t *m_body;		/* +0x44: 83-byte serialized body */
};

/* ---- SwAkeMoveInitPacket: AKE Move Init (type mask 0x2000, 92-byte body) ----
 * body layout: 40-byte public key, 16-bit SRM version, generation byte,
 * 32-bit move flags, 5-byte device ID, 40-byte signature. */
class SwAkeMoveInitPacket : public SwAkePacketVariant {
public:
	int getSrmVersion(uint16_t *out) const;

	const uint8_t *m_publicKey;	/* +0x30: 40-byte public key */
	uint16_t m_srmVersion;		/* +0x34: SRM version */
	uint8_t m_reservedNibble;	/* +0x36: reserved high nibble */
	uint8_t m_srmGeneration;	/* +0x37: SRM generation (low nibble) */
	uint32_t m_moveFlags;		/* +0x38: move flags */
	const uint8_t *m_deviceId;	/* +0x3C: 5-byte device ID */
	const uint8_t *m_signature;	/* +0x40: 40-byte signature */
	const uint8_t *m_raw;		/* +0x44: received frame bytes */
	uint32_t m_rawLength;		/* +0x48: received frame length */
	uint8_t *m_body;		/* +0x4C: 92-byte serialized body */
	uint32_t m_bodyCapacity;	/* +0x50 */
};

/* ---- SwAkeRttSetupPacket: AKE RTT Setup (type mask 0x100, 2-byte body) ---- */
class SwAkeRttSetupPacket : public SwAkePacketVariant {
public:
	uint16_t m_rttValue;		/* +0x30: 16-bit RTT value */
	const uint8_t *m_raw;		/* +0x34: received frame bytes */
	uint32_t m_rawLength;		/* +0x38: received frame length */
	uint8_t *m_body;		/* +0x3C: 2-byte serialized body */
};

/* ---- SwAkeRttTestPacket: AKE RTT Test (type mask 0x200, 10-byte body) ---- */
class SwAkeRttTestPacket : public SwAkePacketVariant {
public:
	const uint8_t *m_rttData;	/* +0x30: 10-byte RTT data */
	const uint8_t *m_raw;		/* +0x34: received frame bytes */
	uint32_t m_rawLength;		/* +0x38: received frame length */
	uint8_t *m_body;		/* +0x3C: 10-byte serialized body */
};

/* ---- SwAkeSrmPacket: AKE SRM (type mask 0x8, variable-length body) ---- */
class SwAkeSrmPacket : public SwAkePacketVariant {
public:
	const uint8_t *m_source;	/* +0x30: body source */
	uint32_t m_length;		/* +0x34: body length */
	const uint8_t *m_raw;		/* +0x38: received frame bytes */
	uint32_t m_rawLength;		/* +0x3C: received frame length */
	uint8_t *m_body;		/* +0x40: serialized body */
	uint32_t m_bodyLength;		/* +0x44: stored body length */
};

/* ---- SwAkeMoveExtensionRspPacket: move-extension response (mask 0x80000000) ---- */
class SwAkeMoveExtensionRspPacket : public SwAkePacketVariant {
public:
	uint32_t m_moveFlags;		/* +0x30: 32-bit move flags */
	const uint8_t *m_raw;		/* +0x34: received frame bytes */
	uint32_t m_rawLength;		/* +0x38: received frame length */
	uint8_t *m_body;		/* +0x3C: 4-byte serialized body */
};

/* ---- SwAkeRejectRspPacket: reject response (mask 0x40000000, 26-byte body) ---- */
class SwAkeRejectRspPacket : public SwAkePacketVariant {
public:
	const uint8_t *m_first;		/* +0x30: 8-byte body part */
	const uint8_t *m_second;	/* +0x34: 8-byte body part */
	const uint8_t *m_third;		/* +0x38: 10-byte body part */
	const uint8_t *m_raw;		/* +0x3C: received frame bytes */
	uint32_t m_rawLength;		/* +0x40: received frame length */
	uint8_t *m_body;		/* +0x44: 26-byte serialized body */
};

/* ---- SwAkeRttReadyRspPacket: RTT-ready response (mask 0x200000, 12-byte body) ---- */
class SwAkeRttReadyRspPacket : public SwAkePacketVariant {
public:
	uint8_t m_bodyFirst;		/* +0x30: body[0] */
	uint8_t m_nibbleHigh;		/* +0x31: body[1] high nibble */
	uint8_t m_nibbleLow;		/* +0x32: body[1] low nibble */
	uint8_t m_bodySecond;		/* +0x33: body[2] */
	uint8_t m_bitsHigh;		/* +0x34: body[3] high 7 bits */
	uint8_t m_bitLow;		/* +0x35: body[3] low bit */
	const uint8_t *m_source;	/* +0x38: 8-byte body tail */
	const uint8_t *m_raw;		/* +0x3C: received frame bytes */
	uint32_t m_rawLength;		/* +0x40: received frame length */
	uint8_t *m_body;		/* +0x44: 12-byte serialized body */
};

/* ---- SwAkeByteValuePacket: one-byte-body packet (mask 0x20000000000) ---- */
class SwAkeByteValuePacket : public SwAkePacketVariant {
public:
	uint8_t m_value;		/* +0x30: 1-byte body */
	const uint8_t *m_raw;		/* +0x34: received frame bytes */
	uint32_t m_rawLength;		/* +0x38: received frame length */
	uint8_t *m_body;		/* +0x3C: 1-byte serialized body */
};

/* ---- SwAkeMoveTriplePacket: three-part move body (mask 0x10000000000, 27B) ---- */
class SwAkeMoveTriplePacket : public SwAkePacketVariant {
public:
	const uint8_t *m_first;		/* +0x30: 8-byte body part */
	const uint8_t *m_second;	/* +0x34: 8-byte body part */
	const uint8_t *m_third;		/* +0x38: 10-byte body part */
	uint8_t m_flags;		/* +0x3C: body[26] */
	const uint8_t *m_raw;		/* +0x40: received frame bytes */
	uint32_t m_rawLength;		/* +0x44: received frame length */
	uint8_t *m_body;		/* +0x48: 27-byte serialized body */
};

/* ---- SwAkeByteCommandPacket: one-byte-body command (mask 0x80000000000) ---- */
class SwAkeByteCommandPacket : public SwAkePacketVariant {
public:
	uint8_t m_value;		/* +0x30: 1-byte body */
	const uint8_t *m_raw __attribute__((aligned(8)));	/* +0x38 */
	uint32_t m_rawLength;		/* +0x3C: received frame length */
	uint8_t *m_body;		/* +0x40: 1-byte serialized body */
};

/* ---- SwAkeBytePairPacket: byte + 8 + 10 body (mask 0x40000000000) ---- */
class SwAkeBytePairPacket : public SwAkePacketVariant {
public:
	uint8_t m_value;		/* +0x30: body[0] */
	const uint8_t *m_first;		/* +0x34: 8-byte body part */
	const uint8_t *m_second;	/* +0x38: 10-byte body part */
	const uint8_t *m_raw;		/* +0x3C: received frame bytes */
	uint32_t m_rawLength;		/* +0x40: received frame length */
	uint8_t *m_body;		/* +0x44: 19-byte serialized body */
};

/* ---- SwAkeRttVerifyReadyRspPacket: RTT verify-ready response (mask 0x8000000) ---- */
class SwAkeRttVerifyReadyRspPacket : public SwAkePacketVariant {
public:
	uint32_t m_state;		/* +0x30: not initialised by the ctor */
	const uint8_t *m_source;	/* +0x34: 10-byte body source */
	const uint8_t *m_raw;		/* +0x38: received frame bytes */
	uint32_t m_rawLength;		/* +0x3C: received frame length */
	uint8_t *m_body;		/* +0x40: 10-byte serialized body */
	uint32_t m_bodyCapacity;	/* +0x44 */
};

/* ---- SwAkeStatusRspPacket: AKE status response (mask 0x1000000, 8B payload) ---- */
class SwAkeStatusRspPacket : public SwAkePacket {
public:
	const uint8_t *m_raw;		/* +0x30: received frame bytes */
	uint32_t m_rawLength;		/* +0x34: received frame length */
	uint8_t *m_body;		/* +0x38: owned body buffer */
};

/* ---- flag/triple/byte payload classes used by the (payload,size) wrappers ---- */
class SwAkeFlags44Packet : public SwAkePacketVariant {
public:
	uint8_t m_highBitFlag;		/* +0x30 */
	uint32_t m_keyWord;		/* +0x34 */
	const uint8_t *m_source;	/* +0x38: 40-byte key source */
	const uint8_t *m_raw;		/* +0x3C: received frame bytes */
	uint32_t m_rawLength;		/* +0x40 */
	uint8_t *m_body;		/* +0x44: 44-byte serialized body */
};

class SwAkeTriple26Packet : public SwAkePacketVariant {
public:
	const uint8_t *m_first;		/* +0x30 */
	const uint8_t *m_second;	/* +0x34 */
	const uint8_t *m_third;		/* +0x38 */
	const uint8_t *m_raw;		/* +0x3C: received frame bytes */
	uint32_t m_rawLength;		/* +0x40 */
	uint8_t *m_body;		/* +0x44: 26-byte serialized body */
};

class SwAkeByte12Packet : public SwAkePacketVariant {
public:
	uint8_t m_firstByte;		/* +0x30 */
	uint8_t m_nibbleHigh;		/* +0x31 */
	uint8_t m_nibbleLow;		/* +0x32 */
	const uint8_t *m_source;	/* +0x34: 12-byte source */
	const uint8_t *m_raw;		/* +0x38: received frame bytes */
	uint32_t m_rawLength;		/* +0x3C */
	uint8_t *m_body;		/* +0x40: 14-byte serialized body */
	uint32_t m_bodyCapacity;	/* +0x44 */
};

class SwAkeGroup05Packet : public SwAkePacketVariant {
public:
	const uint8_t *m_head;		/* +0x30: 16-byte header block */
	const uint8_t *m_bodySource;	/* +0x34: 88-byte body source */
	uint32_t m_bodySourceLength;	/* +0x38 */
	const uint8_t *m_raw;		/* +0x3C: received frame bytes */
	uint32_t m_rawLength;		/* +0x40 */
	uint8_t *m_body;		/* +0x44: 104-byte built body */
	uint32_t m_bodyLength;		/* +0x48 */
};

/* second fieldless derived packet variant (vtable 0x8109BD94) */
class SwAkePacketVariant2 : public SwAkePacket {
public:
	virtual ~SwAkePacketVariant2();
};

/* ---- per-type creator tails patched after the generic header constructor ---- */

/* move-extension response tail: the patched status byte, the masked version
 * word, the payload word and the raw/body words */
class SwAkeMoveExtensionPacket : public SwAkePacketVariant {
public:
	uint8_t m_statusByte;		/* +0x30 */
	uint32_t m_version;		/* +0x34 */
	uint32_t m_payload;		/* +0x38 */
	uint32_t m_raw;			/* +0x3C */
	uint32_t m_rawLength;		/* +0x40 */
	uint32_t m_body;		/* +0x44 */
};

/* move-finalize tail: the two words the creator clears */
class SwAkeMoveFinalizePacket : public SwAkePacketVariant {
public:
	uint32_t m_flags;		/* +0x30 */
	uint32_t m_payload;		/* +0x34 */
};

#endif /* SW_AKE_PACKET_H */
