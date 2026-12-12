/*
 * DTCPIP-SW AKE wire framing and DTCP-IP AKE command/response packet hierarchy.
 */

#ifndef SW_AKE_PACKET_H
#define SW_AKE_PACKET_H

#include "../osal/sw_osal_cpp.h"
#include "../common/sw_cert_srm.h"

#include <string.h>
#include <new>

/* ---- AKE packet type bits (SwAkePacket::typeMask) ----
 * One bit per concrete packet class; commands and responses of the same
 * subfunction have separate bits. */
extern const uint64_t SW_AKE_NO_PACKET;		/* 0 */
extern const uint64_t SW_AKE_CHALLENGE_CMD;		/* 0x1 */
extern const uint64_t SW_AKE_RESPONSE_CMD;		/* 0x2 */
extern const uint64_t SW_AKE_EXCHANGE_KEY_CMD;		/* 0x4 */
extern const uint64_t SW_AKE_SRM_CMD;			/* 0x8 */
extern const uint64_t SW_AKE_AKE_CANCEL_CMD;		/* 0x10 */
extern const uint64_t SW_AKE_CONTENT_KEY_REQ_CMD;	/* 0x20 */
extern const uint64_t SW_AKE_STATUS_CMD;		/* 0x40 */
extern const uint64_t SW_AKE_RTT_READY_CMD;		/* 0x80 */
extern const uint64_t SW_AKE_RTT_SETUP_CMD;		/* 0x100 */
extern const uint64_t SW_AKE_RTT_TEST_CMD;		/* 0x200 */
extern const uint64_t SW_AKE_RTT_VERIFY_CMD;		/* 0x400 */
extern const uint64_t SW_AKE_BG_RTT_INITIATE_CMD;	/* 0x800 */
extern const uint64_t SW_AKE_CONT_KEY_CONF_CMD;		/* 0x1000 */
extern const uint64_t SW_AKE_RESPONSE2_CMD;		/* 0x2000 */
extern const uint64_t SW_AKE_CAPABILITY_REQ_CMD;	/* 0x4000 */
extern const uint64_t SW_AKE_RESPONSE2_RSP;		/* 0x8000 */
extern const uint64_t SW_AKE_CHALLENGE_RSP;		/* 0x10000 */
extern const uint64_t SW_AKE_RESPONSE_RSP;		/* 0x20000 */
extern const uint64_t SW_AKE_EXCHANGE_KEY_RSP;		/* 0x40000 */
extern const uint64_t SW_AKE_SRM_RSP;			/* 0x80000 */
extern const uint64_t SW_AKE_AKE_CANCEL_RSP;		/* 0x100000 */
extern const uint64_t SW_AKE_CONTENT_KEY_REQ_RSP;	/* 0x200000 */
extern const uint64_t SW_AKE_STATUS_RSP;		/* 0x400000 */
extern const uint64_t SW_AKE_REJECTED_RSP;		/* 0x1000000 */
extern const uint64_t SW_AKE_RTT_READY_RSP;		/* 0x2000000 */
extern const uint64_t SW_AKE_RTT_SETUP_RSP;		/* 0x4000000 */
extern const uint64_t SW_AKE_RTT_TEST_RSP;		/* 0x8000000 */
extern const uint64_t SW_AKE_RTT_VERIFY_RSP;		/* 0x10000000 */
extern const uint64_t SW_AKE_BG_RTT_INITIATE_RSP;	/* 0x20000000 */
extern const uint64_t SW_AKE_CONT_KEY_CONF_RSP;		/* 0x40000000 */
extern const uint64_t SW_AKE_CAPABILITY_REQ_RSP;	/* 0x80000000 */
extern const uint64_t SW_AKE_MV_INITIATE_RSP_CMD;	/* 0x100000000 */
extern const uint64_t SW_AKE_MV_EXCHANGE_KEY_CMD;	/* 0x200000000 */
extern const uint64_t SW_AKE_MV_CONT_KEY_CONF_CMD;	/* 0x400000000 */
extern const uint64_t SW_AKE_MV_CANCEL_CMD;		/* 0x800000000 */
extern const uint64_t SW_AKE_MV_FINALIZE_CMD;		/* 0x1000000000 */
extern const uint64_t SW_AKE_MV_COMPLETE_CMD;		/* 0x2000000000 */
extern const uint64_t SW_AKE_MV_INITIATE_RSP_RSP;	/* 0x4000000000 */
extern const uint64_t SW_AKE_MV_EXCHANGE_KEY_RSP;	/* 0x8000000000 */
extern const uint64_t SW_AKE_MV_CONT_KEY_CONF_RSP;	/* 0x10000000000 */
extern const uint64_t SW_AKE_MV_CANCEL_RSP;		/* 0x20000000000 */
extern const uint64_t SW_AKE_MV_FINALIZE_RSP;		/* 0x40000000000 */
extern const uint64_t SW_AKE_MV_COMPLETE_RSP;		/* 0x80000000000 */
extern const uint64_t SW_AKE_MV_INITIATE_CMD;		/* 0x100000000000 */

/* frame header, AKE header, header-only packet length and the shortest
 * control-frame payload, in bytes */
extern "C" const uint32_t g_swAkeFrameHeaderSize;
extern "C" const uint32_t g_swAkeAkeHeaderSize;
extern const uint16_t g_swAkeControlLength;
extern const uint32_t g_swAkeControlMinLength;

/* ---- AKE subfunction and ctype/response codes ---- */
enum SwAkeSubfunction {
	SW_AKE_SUBFN_CHALLENGE		= 0x01,
	SW_AKE_SUBFN_RESPONSE		= 0x02,
	SW_AKE_SUBFN_EXCHANGE_KEY	= 0x03,
	SW_AKE_SUBFN_SRM		= 0x04,
	SW_AKE_SUBFN_RESPONSE2		= 0x05,
	SW_AKE_SUBFN_RTT_SETUP		= 0x11,
	SW_AKE_SUBFN_RTT_TEST		= 0x12,
	SW_AKE_SUBFN_CONT_KEY_CONF	= 0x13,
	SW_AKE_SUBFN_MV_INITIATE	= 0x20,
	SW_AKE_SUBFN_MV_EXCHANGE_KEY	= 0x21,
	SW_AKE_SUBFN_MV_FINALIZE	= 0x22,
	SW_AKE_SUBFN_MV_COMPLETE	= 0x23,
	SW_AKE_SUBFN_MV_CONT_KEY_CONF	= 0x24,
	SW_AKE_SUBFN_MV_CANCEL		= 0x28,
	SW_AKE_SUBFN_CONTENT_KEY_REQ	= 0x80,
	SW_AKE_SUBFN_CAPABILITY_REQ	= 0x82,
	SW_AKE_SUBFN_BG_RTT_INITIATE	= 0x90,
	SW_AKE_SUBFN_RTT_READY		= 0x91,
	SW_AKE_SUBFN_RTT_VERIFY		= 0x92,
	SW_AKE_SUBFN_MV_INITIATE_RSP	= 0xA0,
	SW_AKE_SUBFN_AKE_CANCEL		= 0xC0
};

enum SwAkeCtype {
	SW_AKE_CTYPE_CONTROL		= 0x0,
	SW_AKE_CTYPE_STATUS		= 0x1,
	SW_AKE_RESPONSE_NOT_IMPLEMENTED	= 0x8,
	SW_AKE_RESPONSE_ACCEPTED	= 0x9,
	SW_AKE_RESPONSE_REJECTED	= 0xA,
	SW_AKE_RESPONSE_STABLE		= 0xC
};

class SwAkeConfig;
class SwAkeProcedureInfo;

/* ---- SwAkeFrameBase: the 4-byte DTCP-IP frame header (type, big-endian
 * length, reserved nibble and ctype/response nibble); vtable 0x8109ADC8 ---- */
class SwAkeFrameBase {
public:
	SwAkeFrameBase(uint32_t kind, uint16_t length, uint8_t ctype,
		       uint8_t type, uint8_t reserved);

	virtual int parse() = 0;
	virtual ~SwAkeFrameBase();
	virtual int build() = 0;
	virtual int getFrameHeader(void *out) const;
	virtual uint8_t type() const;
	virtual uint16_t length() const;
	virtual uint8_t reserved() const;
	virtual uint8_t ctype() const;
	virtual int serialize(uint8_t *out, uint32_t *size) const = 0;
	virtual bool isAkeFrame() const;
	virtual bool isControlFrame() const;
	virtual bool isCommandType() const;
	virtual bool isResponseType() const;
	virtual SwString toString(uint8_t indent) const;

	int buildFrameHeader();
	int parseFrameHeader(const uint8_t *data, uint32_t size);
	int getFrameHeader(void *out, uint32_t *offset) const;
	bool hasFrameHeader() const;

	static int create(SwAkeFrameBase **out, const uint8_t *data,
			  uint32_t size);
	static bool isValidCtype(uint8_t value);

	static const uint8_t TYPE;
	static const uint8_t RESERVED;

protected:
	uint32_t m_kind;		/* +0x04: 0 AKE frame, 1 control frame */
	uint8_t m_type;			/* +0x08 */
	uint16_t m_length;		/* +0x0A */
	uint8_t m_reserved;		/* +0x0C */
	uint8_t m_ctype;		/* +0x0D */
	uint8_t *m_frameHeader;		/* +0x10: built/parsed 4-byte header */
};

/* ---- SwAkePacket: the 7-byte AKE header (category/AKE_ID, subfunction,
 * AKE_procedure, exchange_key, subfunction-dependent, AKE_label,
 * number/status) over the frame header; vtable 0x8109ABB4 ---- */
class SwAkePacket : public SwAkeFrameBase {
public:
	SwAkePacket(uint64_t typeMask, uint16_t length, uint8_t ctype,
		    uint8_t subfunction, uint8_t akeProcedure,
		    uint8_t exchangeKey, uint8_t dependent, uint8_t akeLabel,
		    uint8_t number, uint8_t status, uint8_t type,
		    uint8_t reserved, uint8_t category, uint8_t akeId);
	virtual ~SwAkePacket();

	virtual int getBody(const uint8_t **body, uint32_t *size) const = 0;
	virtual int getAkeHeader(void *out) const;
	virtual uint64_t typeMask() const;
	virtual uint8_t category() const;
	virtual uint8_t akeId() const;
	virtual uint8_t subfunction() const;
	virtual uint8_t akeProcedure() const;
	virtual uint8_t exchangeKey() const;
	virtual uint8_t dependent() const;
	virtual uint8_t akeLabel() const;
	virtual uint8_t number() const;
	virtual uint8_t status() const;
	virtual bool isCommand() const;
	virtual bool isStatusCommand() const;
	virtual bool isResponse() const;
	virtual bool isRejectedResponse() const;
	virtual bool isContKeyConfResponse() const;
	virtual bool isMvContKeyConfResponse() const;
	virtual SwString toString(uint8_t indent) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const = 0;

	int buildAkeHeader();
	int parseAkeHeader(const uint8_t *data, uint32_t size);
	int getAkeHeader(void *out, uint32_t *offset) const;
	bool isVersionSupported() const;

	static bool isSingleBit(uint8_t value);

	static const uint8_t CATEGORY;
	static const uint8_t AKE_ID;

protected:
	uint64_t m_typeMask;		/* +0x18 */
	uint8_t m_category;		/* +0x20 */
	uint8_t m_akeId;		/* +0x21 */
	uint8_t m_subfunction;		/* +0x22 */
	uint8_t m_akeProcedure;		/* +0x23 */
	uint8_t m_exchangeKey;		/* +0x24 */
	uint8_t m_dependent;		/* +0x25 */
	uint8_t m_akeLabel;		/* +0x26 */
	uint8_t m_number;		/* +0x27 */
	uint8_t m_status;		/* +0x28 */
	uint8_t *m_akeHeader;		/* +0x2C: built/parsed 7-byte header */
};

/* ---- SwAkeCommand: base of the 21 command packets; vtable 0x8109AF9C ---- */
class SwAkeCommand : public SwAkePacket {
public:
	SwAkeCommand(uint64_t typeMask, uint16_t length, uint8_t subfunction,
		     uint8_t akeProcedure, uint8_t exchangeKey,
		     uint8_t dependent, uint8_t akeLabel, uint8_t type,
		     uint8_t reserved, uint8_t ctype, uint8_t category,
		     uint8_t akeId, uint8_t number, uint8_t status);
	virtual ~SwAkeCommand();

	/* the challenge reports the subfunction-dependent bit 0, the
	 * MV_INITIATE response command reports true, the rest false */
	virtual bool dependentFlag() const = 0;
	virtual bool isMoveInitiateResponse() const = 0;
	/* whether a peer in the given role (non-zero: sink) may send it */
	virtual bool isAllowedFrom(uint8_t sinkRole) const = 0;

	bool hasNoStatus() const;

	static const uint8_t CTYPE;
	static const uint8_t NUMBER;
	static const uint8_t STATUS;
};

/* ---- SwAkeResponse: base of the 21 accepted responses; vtable 0x8109BD94 ---- */
class SwAkeResponse : public SwAkePacket {
public:
	SwAkeResponse(uint64_t typeMask, uint16_t length, uint8_t subfunction,
		      uint8_t akeProcedure, uint8_t exchangeKey,
		      uint8_t dependent, uint8_t akeLabel, uint8_t type,
		      uint8_t reserved, uint8_t ctype, uint8_t category,
		      uint8_t akeId, uint8_t number, uint8_t status);
	virtual ~SwAkeResponse();

	bool hasNoError() const;

	static const uint8_t CTYPE;
	static const uint8_t NUMBER;
	static const uint8_t STATUS;
};

/* acceptance checks are relaxed while this is clear (0x8109ED42) */
extern uint8_t g_swAkeStrictCheck;

/* ---- SwAkeStatusCmd: status (all fields 0xFF) command; vtable 0x8109B038 ---- */
class SwAkeStatusCmd : public SwAkePacket {
public:
	SwAkeStatusCmd(uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependent,
		uint8_t akeLabel,
		uint8_t number,
		uint8_t status);
	SwAkeStatusCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeStatusCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t CTYPE;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeBgRttInitiateCmd: BG-RTT_INITIATE command; vtable 0x8109B0C8 ---- */
class SwAkeBgRttInitiateCmd : public SwAkeCommand {
public:
	SwAkeBgRttInitiateCmd(uint8_t dependentLow,
		uint8_t akeLabel,
		uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependentHigh,
		uint8_t number,
		uint8_t status);
	SwAkeBgRttInitiateCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeBgRttInitiateCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeCancelCmd: AKE_CANCEL command; vtable 0x8109B164 ---- */
class SwAkeCancelCmd : public SwAkeCommand {
public:
	SwAkeCancelCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependentLow,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeCancelCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeCancelCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT_HIGH;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeMvInitiateCmd: MV_INITIATE command; vtable 0x8109B200 ---- */
class SwAkeMvInitiateCmd : public SwAkeCommand {
public:
	SwAkeMvInitiateCmd(uint8_t akeLabel,
		const uint8_t *moveData,
		uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependent,
		uint8_t number,
		uint8_t status,
		uint8_t moveFlag,
		uint32_t moveValue);
	SwAkeMvInitiateCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvInitiateCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	uint8_t moveFlag() const;
	int getMoveInfo(void *value, void *data) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;

private:
	uint8_t m_moveFlag;
	uint32_t m_moveValue;
	const uint8_t *m_moveData;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeCapabilityReqCmd: CAPABILITY_REQ command; vtable 0x8109B29C ---- */
class SwAkeCapabilityReqCmd : public SwAkeCommand {
public:
	SwAkeCapabilityReqCmd(uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependentHigh,
		uint8_t dependentLow,
		uint8_t akeLabel,
		uint8_t number,
		uint8_t status);
	SwAkeCapabilityReqCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeCapabilityReqCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeChallengeCmd: CHALLENGE command; vtable 0x8109B338 ---- */
class SwAkeChallengeCmd : public SwAkeCommand {
public:
	SwAkeChallengeCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependentLow,
		uint8_t akeLabel,
		const uint8_t *nonce,
		const uint8_t *certificate,
		uint32_t certificateLength,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeChallengeCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeChallengeCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t DEPENDENT_HIGH;

private:
	const uint8_t *m_nonce;
	const uint8_t *m_certificate;
	uint32_t m_certificateLength;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
	uint32_t m_bodyLength;
};

/* ---- SwAkeContKeyConfCmd: CONT_KEY_CONF command; vtable 0x8109B3D4 ---- */
class SwAkeContKeyConfCmd : public SwAkeCommand {
public:
	SwAkeContKeyConfCmd(const uint8_t *counter,
		const uint8_t *contentNonce,
		const uint8_t *mac,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeContKeyConfCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeContKeyConfCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getConfirmation(void *counter, void *contentNonce, void *mac) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;

private:
	const uint8_t *m_counter;
	const uint8_t *m_contentNonce;
	const uint8_t *m_mac;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeContentKeyReqCmd: CONTENT_KEY_REQ command; vtable 0x8109B470 ---- */
class SwAkeContentKeyReqCmd : public SwAkeCommand {
public:
	SwAkeContentKeyReqCmd(uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependent,
		uint8_t akeLabel,
		uint8_t number,
		uint8_t status);
	SwAkeContentKeyReqCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeContentKeyReqCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeExchangeKeyCmd: EXCHANGE_KEY command; vtable 0x8109B50C ---- */
class SwAkeExchangeKeyCmd : public SwAkeCommand {
public:
	SwAkeExchangeKeyCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint8_t exchangeKeyLabel,
		uint8_t reservedBits,
		const uint8_t *scrambledKey,
		uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t dependent,
		uint8_t number,
		uint8_t status,
		uint8_t cipherAlgorithm);
	SwAkeExchangeKeyCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeExchangeKeyCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t LABEL_SIZE;
	static const uint32_t CIPHER_ALGORITHM_SIZE;
	static const uint32_t KEY_SIZE;
	static const uint32_t BODY_LENGTH;

private:
	uint8_t m_exchangeKeyLabel;
	uint8_t m_reservedBits;
	uint8_t m_cipherAlgorithm;
	const uint8_t *m_scrambledKey;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvCancelCmd: MV_CANCEL command; vtable 0x8109B5A8 ---- */
class SwAkeMvCancelCmd : public SwAkeCommand {
public:
	SwAkeMvCancelCmd(uint8_t dependentLow,
		uint8_t cancelCode,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeMvCancelCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvCancelCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getCancelCode(uint8_t *cancelCode) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT_HIGH;
	static const uint8_t AKE_LABEL;

private:
	uint8_t m_cancelCode;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvContKeyConfCmd: MV_CONT_KEY_CONF command; vtable 0x8109B644 ---- */
class SwAkeMvContKeyConfCmd : public SwAkeCommand {
public:
	SwAkeMvContKeyConfCmd(const uint8_t *counter,
		const uint8_t *contentNonce,
		const uint8_t *mac,
		uint8_t moveFlag,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeMvContKeyConfCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvContKeyConfCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getConfirmation(void *counter, void *contentNonce, void *mac, uint8_t *moveFlag) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;

private:
	const uint8_t *m_counter;
	const uint8_t *m_contentNonce;
	const uint8_t *m_mac;
	uint8_t m_moveFlag;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvCompleteCmd: MV_COMPLETE command; vtable 0x8109B6E0 ---- */
class SwAkeMvCompleteCmd : public SwAkeCommand {
public:
	SwAkeMvCompleteCmd(uint8_t completeStatus,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeMvCompleteCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvCompleteCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getCompleteStatus(uint8_t *completeStatus) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;

private:
	uint8_t m_completeStatus;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvExchangeKeyCmd: MV_EXCHANGE_KEY command; vtable 0x8109B77C ---- */
class SwAkeMvExchangeKeyCmd : public SwAkeCommand {
public:
	SwAkeMvExchangeKeyCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint8_t exchangeKeyLabel,
		uint8_t reservedBits,
		const uint8_t *scrambledKey,
		uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t dependent,
		uint8_t number,
		uint8_t status,
		uint8_t cipherAlgorithm);
	SwAkeMvExchangeKeyCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvExchangeKeyCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t LABEL_SIZE;
	static const uint32_t CIPHER_ALGORITHM_SIZE;
	static const uint32_t KEY_SIZE;
	static const uint32_t BODY_LENGTH;

private:
	uint8_t m_exchangeKeyLabel;
	uint8_t m_reservedBits;
	uint8_t m_cipherAlgorithm;
	const uint8_t *m_scrambledKey;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvFinalizeCmd: MV_FINALIZE command; vtable 0x8109B818 ---- */
class SwAkeMvFinalizeCmd : public SwAkeCommand {
public:
	SwAkeMvFinalizeCmd(uint8_t finalizeStatus,
		const uint8_t *contentNonce,
		const uint8_t *mac,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeMvFinalizeCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvFinalizeCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getFinalize(uint8_t *finalizeStatus, void *contentNonce, void *mac) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;

private:
	uint8_t m_finalizeStatus;
	const uint8_t *m_contentNonce;
	const uint8_t *m_mac;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvInitiateRspCmd: MV_INITIATE_RSP command; vtable 0x8109B8B4 ---- */
class SwAkeMvInitiateRspCmd : public SwAkeCommand {
public:
	SwAkeMvInitiateRspCmd(uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeMvInitiateRspCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvInitiateRspCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeResponseCmd: RESPONSE command; vtable 0x8109B950 ---- */
class SwAkeResponseCmd : public SwAkeCommand {
public:
	SwAkeResponseCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependentLow,
		uint8_t akeLabel,
		const uint8_t *publicKey,
		uint16_t srmVersion,
		uint8_t srmGeneration,
		const uint8_t *signature,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS,
		uint8_t reservedBits = RESERVED_BITS);
	SwAkeResponseCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeResponseCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getSrmInfo(uint16_t *version, uint8_t *generation) const;
	int getSrmVersion(uint16_t *version) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t DEPENDENT_HIGH;
	static const uint8_t RESERVED_BITS;

private:
	const uint8_t *m_publicKey;
	uint16_t m_srmVersion;
	uint8_t m_reservedBits;
	uint8_t m_srmGeneration;
	const uint8_t *m_signature;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeResponse2Cmd: RESPONSE2 command; vtable 0x8109B9EC ---- */
class SwAkeResponse2Cmd : public SwAkeCommand {
public:
	SwAkeResponse2Cmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		const uint8_t *publicKey,
		uint16_t srmVersion,
		uint8_t srmGeneration,
		uint8_t capabilityLow,
		const uint8_t *deviceId,
		const uint8_t *signature,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t dependentLow = 1,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS,
		uint8_t reservedBits = RESERVED_BITS,
		uint32_t capabilityHigh = CAPABILITY_HIGH);
	SwAkeResponse2Cmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeResponse2Cmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getSrmInfo(uint16_t *version, uint8_t *generation) const;
	int getSrmVersion(uint16_t *version) const;
	int getCapabilityFlag(uint8_t *flag) const;
	int getDeviceId(void *deviceId) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;
	static const uint8_t DEPENDENT_HIGH;
	static const uint8_t RESERVED_BITS;
	static const uint32_t CAPABILITY_HIGH;

private:
	const uint8_t *m_publicKey;
	uint16_t m_srmVersion;
	uint8_t m_reservedBits;
	uint8_t m_srmGeneration;
	uint32_t m_capability;
	const uint8_t *m_deviceId;
	const uint8_t *m_signature;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeRttReadyCmd: RTT_READY command; vtable 0x8109BA88 ---- */
class SwAkeRttReadyCmd : public SwAkeCommand {
public:
	SwAkeRttReadyCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependentLow,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeRttReadyCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttReadyCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT_HIGH;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeRttSetupCmd: RTT_SETUP command; vtable 0x8109BB24 ---- */
class SwAkeRttSetupCmd : public SwAkeCommand {
public:
	SwAkeRttSetupCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint16_t trialCount,
		uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t dependent,
		uint8_t number,
		uint8_t status);
	SwAkeRttSetupCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttSetupCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	int getTrialCount(uint16_t *trialCount) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;

private:
	uint16_t m_trialCount;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeRttTestCmd: RTT_TEST command; vtable 0x8109BBC0 ---- */
class SwAkeRttTestCmd : public SwAkeCommand {
public:
	SwAkeRttTestCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		const uint8_t *mac,
		uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t dependent,
		uint8_t number,
		uint8_t status);
	SwAkeRttTestCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttTestCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_mac;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeRttVerifyCmd: RTT_VERIFY command; vtable 0x8109BC5C ---- */
class SwAkeRttVerifyCmd : public SwAkeCommand {
public:
	SwAkeRttVerifyCmd(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint8_t type,
		uint16_t length,
		uint8_t reserved,
		uint8_t ctype,
		uint8_t category,
		uint8_t akeId,
		uint8_t subfunction,
		uint8_t dependent,
		uint8_t number,
		uint8_t status);
	SwAkeRttVerifyCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttVerifyCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint32_t BODY_LENGTH;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeSrmCmd: SRM command; vtable 0x8109BCF8 ---- */
class SwAkeSrmCmd : public SwAkeCommand {
public:
	SwAkeSrmCmd(uint8_t akeProcedure,
		uint8_t dependentLow,
		uint8_t akeLabel,
		const uint8_t *srm,
		uint32_t srmLength,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeCommand::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t number = SwAkeCommand::NUMBER,
		uint8_t status = SwAkeCommand::STATUS);
	SwAkeSrmCmd(const uint8_t *data, uint32_t size);
	virtual ~SwAkeSrmCmd();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;
	virtual bool dependentFlag() const;
	virtual bool isMoveInitiateResponse() const;
	virtual bool isAllowedFrom(uint8_t sinkRole) const;

	static const uint8_t SUBFUNCTION;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT_HIGH;

private:
	const uint8_t *m_srm;
	uint32_t m_srmLength;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
	uint32_t m_bodyLength;
};

/* ---- SwAkeStatusRsp: status (stable) response; vtable 0x8109BE24 ---- */
class SwAkeStatusRsp : public SwAkePacket {
public:
	SwAkeStatusRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t status,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = NUMBER);
	SwAkeStatusRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeStatusRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t CTYPE;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;
	static const uint8_t NUMBER;
	static const uint8_t STATUS;
	static const uint8_t STATUS_NONE;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeBgRttInitiateRsp: BG-RTT_INITIATE response; vtable 0x8109BEB4 ---- */
class SwAkeBgRttInitiateRsp : public SwAkeResponse {
public:
	SwAkeBgRttInitiateRsp(uint8_t dependent,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeBgRttInitiateRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeBgRttInitiateRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t DEPENDENT_NONE;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeCancelRsp: AKE_CANCEL response; vtable 0x8109BF44 ---- */
class SwAkeCancelRsp : public SwAkeResponse {
public:
	SwAkeCancelRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependent,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeCancelRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeCancelRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t DEPENDENT_NONE;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeCapabilityReqRsp: CAPABILITY_REQ response; vtable 0x8109BFD4 ---- */
class SwAkeCapabilityReqRsp : public SwAkeResponse {
public:
	SwAkeCapabilityReqRsp(uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependentHigh = DEPENDENT_HIGH,
		uint8_t dependentLow = 1,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS,
		uint32_t capabilityHigh = CAPABILITY_HIGH,
		uint8_t capabilityLow = 1);
	SwAkeCapabilityReqRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeCapabilityReqRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT_HIGH;
	static const uint8_t AKE_LABEL;
	static const uint32_t CAPABILITY_HIGH;

private:
	uint32_t m_capability;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeChallengeRsp: CHALLENGE response; vtable 0x8109C064 ---- */
class SwAkeChallengeRsp : public SwAkeResponse {
public:
	SwAkeChallengeRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependent,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeChallengeRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeChallengeRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t DEPENDENT_NONE;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeContKeyConfRsp: CONT_KEY_CONF response; vtable 0x8109C0F4 ---- */
class SwAkeContKeyConfRsp : public SwAkeResponse {
public:
	SwAkeContKeyConfRsp(const uint8_t *counter,
		const uint8_t *contentNonce,
		const uint8_t *mac,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeContKeyConfRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeContKeyConfRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;

private:
	const uint8_t *m_counter;
	const uint8_t *m_contentNonce;
	const uint8_t *m_mac;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeContentKeyReqRsp: CONTENT_KEY_REQ response; vtable 0x8109C184 ---- */
class SwAkeContentKeyReqRsp : public SwAkeResponse {
public:
	SwAkeContentKeyReqRsp(uint8_t exchangeKeyLabel,
		uint8_t reservedBits,
		uint8_t oddEven,
		const uint8_t *nonce,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS,
		uint8_t cipherAlgorithm = CIPHER_ALGORITHM,
		uint8_t reservedByte = RESERVED_BYTE,
		uint8_t reservedFlags = RESERVED_FLAGS);
	SwAkeContentKeyReqRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeContentKeyReqRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;
	static const uint8_t CIPHER_ALGORITHM;
	static const uint8_t RESERVED_BYTE;
	static const uint8_t RESERVED_FLAGS;

private:
	uint8_t m_exchangeKeyLabel;
	uint8_t m_reservedBits;
	uint8_t m_cipherAlgorithm;
	uint8_t m_reservedByte;
	uint8_t m_reservedFlags;
	uint8_t m_oddEven;
	const uint8_t *m_nonce;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeExchangeKeyRsp: EXCHANGE_KEY response; vtable 0x8109C214 ---- */
class SwAkeExchangeKeyRsp : public SwAkeResponse {
public:
	SwAkeExchangeKeyRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeExchangeKeyRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeExchangeKeyRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeMvCancelRsp: MV_CANCEL response; vtable 0x8109C2A4 ---- */
class SwAkeMvCancelRsp : public SwAkeResponse {
public:
	SwAkeMvCancelRsp(uint8_t dependent,
		uint8_t cancelCode,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeMvCancelRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvCancelRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t DEPENDENT_NONE;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t AKE_LABEL;

private:
	uint8_t m_cancelCode;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvContKeyConfRsp: MV_CONT_KEY_CONF response; vtable 0x8109C334 ---- */
class SwAkeMvContKeyConfRsp : public SwAkeResponse {
public:
	SwAkeMvContKeyConfRsp(const uint8_t *counter,
		const uint8_t *contentNonce,
		const uint8_t *mac,
		uint8_t moveFlag,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeMvContKeyConfRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvContKeyConfRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;
	static const uint32_t BODY_LENGTH;
	static const uint32_t COUNTER_SIZE;
	static const uint32_t CONTENT_NONCE_SIZE;
	static const uint32_t MAC_SIZE;
	static const uint32_t MOVE_FLAG_SIZE;

private:
	const uint8_t *m_counter;
	const uint8_t *m_contentNonce;
	const uint8_t *m_mac;
	uint8_t m_moveFlag;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvCompleteRsp: MV_COMPLETE response; vtable 0x8109C3C4 ---- */
class SwAkeMvCompleteRsp : public SwAkeResponse {
public:
	SwAkeMvCompleteRsp(uint8_t completeStatus,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeMvCompleteRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvCompleteRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	int getCompleteStatus(uint8_t *completeStatus) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;

private:
	uint8_t m_completeStatus;
	const uint8_t *m_data __attribute__((aligned(8)));
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvExchangeKeyRsp: MV_EXCHANGE_KEY response; vtable 0x8109C454 ---- */
class SwAkeMvExchangeKeyRsp : public SwAkeResponse {
public:
	SwAkeMvExchangeKeyRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeMvExchangeKeyRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvExchangeKeyRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeMvFinalizeRsp: MV_FINALIZE response; vtable 0x8109C4E4 ---- */
class SwAkeMvFinalizeRsp : public SwAkeResponse {
public:
	SwAkeMvFinalizeRsp(uint8_t finalizeStatus,
		const uint8_t *contentNonce,
		const uint8_t *mac,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t akeLabel = AKE_LABEL,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeMvFinalizeRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvFinalizeRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	int getFinalize(uint8_t *finalizeStatus, void *contentNonce, void *mac) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t AKE_LABEL;

private:
	uint8_t m_finalizeStatus;
	const uint8_t *m_contentNonce;
	const uint8_t *m_mac;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeMvInitiateRspRsp: MV_INITIATE_RSP response; vtable 0x8109C574 ---- */
class SwAkeMvInitiateRspRsp : public SwAkeResponse {
public:
	SwAkeMvInitiateRspRsp(uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeMvInitiateRspRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeMvInitiateRspRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeRejectedRsp: rejected response; vtable 0x8109C64C ---- */
class SwAkeRejectedRsp : public SwAkePacket {
public:
	SwAkeRejectedRsp(const SwAkePacket *command, uint8_t status);
	SwAkeRejectedRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRejectedRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t CTYPE;
	/* REJECTED status codes */
	static const uint8_t ANY_OTHER_ERROR;
	static const uint8_t NO_MORE_AUTHENTICATION;
	static const uint8_t AUTHENTICATION_FAILED;
	static const uint8_t NO_INFORMATION;

private:
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeResponseRsp: RESPONSE response; vtable 0x8109C6DC ---- */
class SwAkeResponseRsp : public SwAkeResponse {
public:
	SwAkeResponseRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependent,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeResponseRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeResponseRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t DEPENDENT_NONE;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeResponse2Rsp: RESPONSE2 response; vtable 0x8109C76C ---- */
class SwAkeResponse2Rsp : public SwAkeResponse {
public:
	SwAkeResponse2Rsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeResponse2Rsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeResponse2Rsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeRttReadyRsp: RTT_READY response; vtable 0x8109C7FC ---- */
class SwAkeRttReadyRsp : public SwAkeResponse {
public:
	SwAkeRttReadyRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t dependent,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeRttReadyRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttReadyRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t EXCHANGE_KEY_NONE;
	static const uint8_t DEPENDENT_NONE;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeRttSetupRsp: RTT_SETUP response; vtable 0x8109C88C ---- */
class SwAkeRttSetupRsp : public SwAkeResponse {
public:
	SwAkeRttSetupRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		uint16_t trialCount,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeRttSetupRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttSetupRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	int getTrialCount(uint16_t *trialCount) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t EXCHANGE_KEY_NONE;

private:
	uint16_t m_trialCount;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeRttTestRsp: RTT_TEST response; vtable 0x8109C91C ---- */
class SwAkeRttTestRsp : public SwAkeResponse {
public:
	SwAkeRttTestRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		const uint8_t *mac,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeRttTestRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttTestRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	const uint8_t *mac() const;
	uint32_t testResult() const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t EXCHANGE_KEY_NONE;

private:
	uint32_t m_testResult;
	const uint8_t *m_mac;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeRttVerifyRsp: RTT_VERIFY response; vtable 0x8109C9AC ---- */
class SwAkeRttVerifyRsp : public SwAkeResponse {
public:
	SwAkeRttVerifyRsp(uint8_t akeProcedure,
		uint8_t exchangeKey,
		uint8_t akeLabel,
		const uint8_t *mac,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t dependent = DEPENDENT,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeRttVerifyRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeRttVerifyRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	const uint8_t *mac() const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t DEPENDENT;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t EXCHANGE_KEY_NONE;

private:
	const uint8_t *m_mac;
	const uint8_t *m_data;
	uint32_t m_size;
	uint8_t *m_body;
};

/* ---- SwAkeSrmRsp: SRM response; vtable 0x8109CA3C ---- */
class SwAkeSrmRsp : public SwAkeResponse {
public:
	SwAkeSrmRsp(uint8_t dependent,
		uint8_t akeLabel,
		uint8_t type = SwAkeFrameBase::TYPE,
		uint16_t length = LENGTH,
		uint8_t reserved = SwAkeFrameBase::RESERVED,
		uint8_t ctype = SwAkeResponse::CTYPE,
		uint8_t category = SwAkePacket::CATEGORY,
		uint8_t akeId = SwAkePacket::AKE_ID,
		uint8_t subfunction = SUBFUNCTION,
		uint8_t akeProcedure = AKE_PROCEDURE,
		uint8_t exchangeKey = EXCHANGE_KEY,
		uint8_t number = SwAkeResponse::NUMBER,
		uint8_t status = SwAkeResponse::STATUS);
	SwAkeSrmRsp(const uint8_t *data, uint32_t size);
	virtual ~SwAkeSrmRsp();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	virtual int getBody(const uint8_t **body, uint32_t *size) const;
	virtual int check(const SwAkeConfig *config,
			  const SwAkeProcedureInfo *procedure,
			  uint8_t *accepted, uint32_t *error) const;

	static const uint16_t LENGTH;
	static const uint8_t SUBFUNCTION;
	static const uint8_t AKE_PROCEDURE;
	static const uint8_t EXCHANGE_KEY;
	static const uint8_t DEPENDENT;
	static const uint8_t DEPENDENT_NONE;

private:
	const uint8_t *m_data;
	uint32_t m_size;
};

/* ---- SwAkeControlFrame: a frame answered with NOT IMPLEMENTED, built from a
 * packet or parsed from raw bytes; vtable 0x8109C604 ---- */
class SwAkeControlFrame : public SwAkeFrameBase {
public:
	SwAkeControlFrame(const SwAkePacket *packet);
	SwAkeControlFrame(const uint8_t *data, uint32_t size);
	virtual ~SwAkeControlFrame();

	virtual int parse();
	virtual int build();
	virtual int serialize(uint8_t *out, uint32_t *size) const;
	virtual SwString toString(uint8_t indent) const;
	/* whether the payload length fits the subfunction it carries */
	virtual bool hasValidLength(uint8_t *subfunction) const;

	static const uint8_t CTYPE;

private:
	const SwAkePacket *m_packet;	/* +0x14 */
	const uint8_t *m_data;		/* +0x18 */
	uint32_t m_size;		/* +0x1C */
	uint8_t *m_payload;		/* +0x20 */
	uint32_t m_payloadLength;	/* +0x24 */
};

#endif /* SW_AKE_PACKET_H */
