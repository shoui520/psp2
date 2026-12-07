/*
 * SceMtpClient error string table, TLV parameter serializer, and event observers
 * (0x8100B450..0x8100BFC1).
 */
#include "mtp_client_internal.h"

struct MtpErrorEntry {
	SceUInt32 code;
	const char *text;
};

static const MtpErrorEntry s_mtpErrorTable[] = {
	{ 0x80540001U, "MTP general error" },
	{ 0x80540002U, "MTP already initialized, invoked etc." },
	{ 0x80540003U, "MTP invalid argument(s)" },
	{ 0x80540004U, "MTP in progress" },
	{ 0x80540005U, "MTP no space (storage)" },
	{ 0x80540006U, "MTP no entries" },
	{ 0x80540007U, "MTP no memory" },
	{ 0x80540008U, "MTP not available" },
	{ 0x80540009U, "MTP there's no parent" },
	{ 0x8054000AU, "MTP no permission" },
	{ 0x8054000BU, "MTP not supported format" },
	{ 0x8054000CU, "MTP not supported property" },
	{ 0x8054000DU, "MTP there's no received command" },
	{ 0x8054000EU, "MTP handle error" },
	{ 0x8054000FU, "MTP Extended Encryption Data not found" },
	{ 0x80540010U, "MTP License not found" },
	{ 0x80540011U, "MTP not found" },
	{ 0x80540012U, "MTP i/f transfer failed" },
	{ 0x80540013U, "MTP no data" },
	{ 0x80540014U, "MTP terminated" },
	{ 0x80540015U, "MTP host general error" },
	{ 0x80540016U, "MTP host network is disconnected" },
	{ 0x80540017U, "MTP http server is not responding" },
	{ 0x80540018U, "MTP http response is timed out" },
	{ 0x80540019U, "MTP http server is maintained" },
	{ 0x8054001AU, "MTP execution is canceled" },
	{ 0x8054001BU, "MTP NO_HOST" },
	{ 0x8054001CU, "MTP NO_RESPONSE" },
	{ 0x8054001DU, "MTP VERSION_LOW" },
	{ 0x8054001EU, "MTP VERSION_HIGH" },
	{ 0x8054001FU, "MTP PC_DISCONNECTED" },
	{ 0x80540020U, "MTP PS3_DISCONNECTED" },
	{ 0x80540021U, "MTP HOST_BUSY" },
	{ 0x80540022U, "MTP HOST_RECONSTRUCTION" },
	{ 0x80540023U, "MTP INVALID_ACCOUNT" },
	{ 0x80540024U, "MTP OBJECT_EXIST" },
	{ 0x80540025U, "MTP NOT_EXIST" },
	{ 0x80540026U, "MTP NEED_PC_UPDATE" },
	{ 0x80540027U, "MTP NEED_PS3_UPDATE" },
	{ 0x80540028U, "MTP PC_NO_RESPONSE" },
	{ 0x80540029U, "MTP PS3_NO_RESPONSE" },
	{ 0x8054002AU, "MTP PC_TERMINATED" },
	{ 0x8054002BU, "MTP PS3_TERMINATED" },
	{ 0x8054002CU, "MTP OBJECT_READONLY" },
	{ 0x8054002DU, "MTP FOLDER_READONLY" },
	{ 0x8054002EU, "MTP STORAGE_UNAVAILABLE" },
	{ 0x8054002FU, "MTP HOST_NOSPC" },
	{ 0x80540030U, "MTP HOST_OBJECT_FULL" },
	{ 0x80540031U, "MTP HTTP_DONWLOAD_FAILED" },
	{ 0x80540032U, "MTP DB_CORRUPTED" },
	{ 0x80540033U, "MTP NP_FAILED" },
	{ 0x80540034U, "MTP USB_DISCONNECTED" },
	{ 0x80540035U, "MTP DB_CONSTRAINT" },
	{ 0x80540036U, "MTP HOST_INVALID" },
	{ 0x80540037U, "MTP NOT_READY" },
	{ 0x80540038U, "MTP HOST_NOMEM" },
	{ 0x80540039U, "MTP HOST_PERMISSION" },
	{ 0x8054003AU, "MTP BUSY_OBJECT" },
	{ 0x8054003BU, "MTP LOCKED_OBJECT" },
	{ 0x8054003CU, "MTP EXCEEDED_SIZE" },
	{ 0x8054003DU, "MTP DB_FAIL" },
	{ 0x8054003EU, "MTP HOST_OPERATION_FAIL" },
	{ 0x8054003FU, "MTP NO_THUMBNAIL" },
	{ 0x80540040U, "MTP INCOMPLETE_TRANSFER" },
	{ 0x80540041U, "MTP HOST_CANCELED" },
	{ 0x80540042U, "MTP NEED_NASNE_UPDATE" },
	{ 0x80540043U, "MTP NASNE_TERMINATED" },
	{ 0x80540044U, "MTP NASNE_DISCONNECTED" },
	{ 0x80540045U, "MTP CANT_PAUSE_OPERATION" },
	{ 0x80540046U, "MTP PAUSED" },
	{ 0x80540081U, "MTP UNKNOWN_OHFI_IN_ARRAY" },
	{ 0x805400D0U, "MTP NET_ERROR" },
	{ 0x805400D1U, "MTP NET_DISCONNECTED" },
	{ 0x805400D2U, "MTP NET_NO_HOST_ASSIGNED" },
	{ 0x805400D3U, "MTP NET_NO_HOST" },
	{ 0x805400D4U, "MTP NET_HOST_BUSY" },
	{ 0x805400D5U, "MTP NET_INVALID_RESPONSE" },
	{ 0x805400D6U, "MTP NET_REGISTER_ALREADY" },
	{ 0x805400D7U, "MTP NET_REGISTER_MAX_HOSTS" },
	{ 0x805400D8U, "MTP NET_REGISTER_MAX_DEVICES" },
	{ 0x805400D9U, "MTP NET_REGISTER_HOST_CANCELED" },
	{ 0x805400DAU, "MTP NET_REGISTER_INVALID_PIN" },
	{ 0x805400DBU, "MTP NET_REGISTER_HOST_TIMEOUT" },
	{ 0x805400DCU, "MTP NET_REGISTER_ERROR" },
	{ 0x805400E0U, "MTP NET_VERSION_LOW" },
	{ 0x805400E1U, "MTP NET_NEED_PC_UPDATE" },
	{ 0x805400E2U, "MTP NET_NEED_PS3_UPDATE" },
	{ 0x805400E3U, "MTP NET_NEED_NASNE_UPDATE" },
	{ 0x805400E4U, "MTP NET_INVALID_METHOD" },
	{ 0x805400FDU, "MTP target device is not PC (only MtpHttpFile returns)" },
	{ 0x805400FEU, "MTP target device is not PS3 (only MtpHttpFile returns)" },
	{ 0x805400FFU, "MTP not supported" },
	{ 0x80543601U, "MTP PHY ERROR" },
	{ 0x80543602U, "MTP PHY ALREADY" },
	{ 0x80543603U, "MTP PHY INVAL" },
	{ 0x80543604U, "MTP PHY INPROGRESS" },
	{ 0x80543605U, "MTP PHY TIMEOUT" },
	{ 0x80543606U, "MTP PHY CANCEL" },
	{ 0x80543607U, "MTP PHY DISCONNECT" },
	{ 0x80543608U, "MTP PHY NOMEM" },
	{ 0x80543609U, "MTP PHY NOTSUP" },
	{ 0x8054360AU, "MTP PHY BREAK" },
	{ 0x8054360BU, "MTP PHY PRIV_REQUIRED" },
	{ 0x8054360CU, "MTP PHY NOTAVAIL" },
	{ 0x8054360DU, "MTP PHY WAIT" },
	{ 0x805436FFU, "MTP PHY FATAL" },
	{ 0x80540101U, "MTP_SERVICE_ERROR_NOMEM" },
	{ 0x80540102U, "MTP_SERVICE_ERROR_INVAL" },
	{ 0x80540103U, "MTP_SERVICE_ERROR_BUSY" },
	{ 0x80540104U, "MTP_SERVICE_ERROR_MAX_CLIENT" },
	{ 0x80540105U, "MTP_SERVICE_ERROR_NOTFOUND" },
	{ 0x80540106U, "MTP_SERVICE_ERROR_ALREADY" },
	{ 0x80540107U, "MTP_SERVICE_ERROR_NOTINIT" },
	{ 0x80540108U, "MTP_SERVICE_ERROR_CANCEL" },
	{ 0x80540109U, "MTP_SERVICE_ERROR_TIMEOUT" },
	{ 0x805401FFU, "MTP_SERVICE_ERROR_FATAL" },
	{ 0U, NULL }
};

/* 0x8100B450 */
extern "C" const char *SceMtpClient_B31B725B(void *self, SceUInt32 errCode)
{
	(void)self;
	if (errCode == 0)
		return "Success";

	for (const MtpErrorEntry *e = s_mtpErrorTable; e->code != 0; ++e) {
		if (e->code == errCode)
			return e->text;
	}

	if (((errCode >> 16) & 0x0FFFU) == 0x54U) {
		switch ((errCode >> 8) & 0xFFU) {
		case 0x60U:
			return "MTP Marlin Mlndl error code";
		case 0x61U:
			return "MTP Marlin Core error code";
		case 0x62U:
			return "MTP Marlin Http error code";
		case 0x63U:
			return "MTP Marlin MTP error code";
		case 0x64U:
			return "MTP Marlin PS3 error code";
		default:
			break;
		}
	}
	return "unknown error code";
}

/* MtpRpcParamSerializer (0x8100B4D0..0x8100BA43) */

static inline SceSize mtpArrayByteSize(int elemType, SceSize count)
{
	switch (elemType) {
	case 2:
		return count;
	case 4:
	case 5:
		return count * 2;
	case 3:
	case 6:
	case 7:
		return count * 4;
	case 8:
	case 9:
		return count * 8;
	default:
		return 0;
	}
}

/* the byte size of count elements; false for an unknown element type or an empty array */
static inline bool mtpArrayHasByteSize(int elemType, SceSize count, SceSize *byteSize)
{
	switch (elemType) {
	case 2:
		*byteSize = count;
		break;
	case 4:
	case 5:
		*byteSize = count * 2;
		break;
	case 3:
	case 6:
	case 7:
		*byteSize = count * 4;
		break;
	case 8:
	case 9:
		*byteSize = count * 8;
		break;
	default:
		return false;
	}
	return *byteSize != 0;
}

/* 0x8100B4D0 */
MtpRpcParamSerializer::MtpRpcParamSerializer()
	: m_readPtr(NULL), m_readLeft(0), m_writeBuf(NULL), m_writeSize(0)
{
}

/* 0x8100B4E8 / 0x8100B50E */
MtpRpcParamSerializer::~MtpRpcParamSerializer()
{
	if (m_writeBuf != NULL)
		sce_paf_free(m_writeBuf);
	m_readPtr = NULL;
	m_readLeft = 0;
	m_writeBuf = NULL;
	m_writeSize = 0;
}

/* 0x8100B53A */
void MtpRpcParamSerializer::setReadBuffer(const void *buf, SceSize size)
{
	m_readPtr = static_cast<const SceUInt8 *>(buf);
	m_readLeft = size;
}

/* 0x8100B540 */
SceSize MtpRpcParamSerializer::getWriteSize(void) const
{
	return m_writeSize;
}

/* 0x8100B544 */
int MtpRpcParamSerializer::copyWriteBuffer(void *dst) const
{
	if (dst == NULL || m_writeBuf == NULL || m_writeSize == 0)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	sce_paf_memcpy(dst, m_writeBuf, m_writeSize);
	return 0;
}

/* 0x8100B566 */
int MtpRpcParamSerializer::readU32(SceUInt32 *out)
{
	if (m_readLeft < 4U)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	SceUInt32 val;
	sce_paf_memcpy(&val, m_readPtr, 4U);
	m_readLeft -= 4U;
	m_readPtr += 4;
	*out = val;
	return 0;
}

/* 0x8100B5B8 */
int MtpRpcParamSerializer::readTaggedInt(int *out)
{
	SceUInt32 tmp[3];
	sce_paf_memset(tmp, 0, sizeof(tmp));
	if (m_readLeft < 8U)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	sce_paf_memcpy(tmp, m_readPtr, 8U);
	m_readPtr += 8;
	m_readLeft -= 8U;
	if (tmp[0] != 6U)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	if (out != NULL)
		*out = static_cast<int>(tmp[1]);
	return 0;
}

/* 0x8100B626 */
int MtpRpcParamSerializer::readTaggedUInt(SceUInt32 *out)
{
	SceUInt32 tmp[3];
	sce_paf_memset(tmp, 0, sizeof(tmp));
	if (m_readLeft < 8U)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	sce_paf_memcpy(tmp, m_readPtr, 8U);
	m_readPtr += 8;
	m_readLeft -= 8U;
	if (tmp[0] != 7U)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	if (out != NULL)
		*out = tmp[1];
	return 0;
}

/* 0x8100B694 */
int MtpRpcParamSerializer::readArray(void **outBuf, SceSize *outSize)
{
	SceUInt32 hdr[3];
	sce_paf_memset(hdr, 0, sizeof(hdr));
	if (m_readLeft < 12U)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	sce_paf_memcpy(hdr, m_readPtr, 12U);
	m_readPtr += 12;
	m_readLeft -= 12U;

	int elemType = static_cast<int>(hdr[1]);
	SceSize count = hdr[2];
	if (count == 0) {
		*outBuf = NULL;
		*outSize = 0;
		return 0;
	}

	SceSize byteSize = mtpArrayByteSize(elemType, count);
	void *buf = sce_paf_malloc(byteSize);
	if (buf == NULL)
		return MTP_CLIENT_ERROR_OUT_OF_MEMORY;

	if (m_readLeft < byteSize) {
		sce_paf_free(buf);
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	}
	sce_paf_memcpy(buf, m_readPtr, byteSize);
	m_readPtr += byteSize;
	m_readLeft -= byteSize;

	*outBuf = buf;
	if (outSize != NULL)
		*outSize = byteSize;
	return 0;
}

/* 0x8100B7E0 */
int MtpRpcParamSerializer::writeU32(SceUInt32 val)
{
	SceUInt32 tmp;
	sce_paf_memset(&tmp, 0, sizeof(tmp));
	tmp = val;
	SceUInt8 *nb = static_cast<SceUInt8 *>(sce_paf_malloc(m_writeSize + 4U));
	if (nb == NULL)
		return MTP_CLIENT_ERROR_OUT_OF_MEMORY;
	if (m_writeBuf != NULL) {
		sce_paf_memcpy(nb, m_writeBuf, m_writeSize);
		sce_paf_free(m_writeBuf);
	}
	m_writeBuf = nb;
	sce_paf_memcpy(nb + m_writeSize, &tmp, 4U);
	m_writeSize += 4U;
	return 0;
}

/* 0x8100B850 */
int MtpRpcParamSerializer::writeTaggedInt(int val)
{
	SceUInt32 tmp[3];
	sce_paf_memset(tmp, 0, sizeof(tmp));
	tmp[0] = 6U;
	tmp[1] = static_cast<SceUInt32>(val);
	SceUInt8 *nb = static_cast<SceUInt8 *>(sce_paf_malloc(m_writeSize + 8U));
	if (nb == NULL)
		return MTP_CLIENT_ERROR_OUT_OF_MEMORY;
	if (m_writeBuf != NULL) {
		sce_paf_memcpy(nb, m_writeBuf, m_writeSize);
		sce_paf_free(m_writeBuf);
	}
	m_writeBuf = nb;
	sce_paf_memcpy(nb + m_writeSize, tmp, 8U);
	m_writeSize += 8U;
	return 0;
}

/* 0x8100B8C4 */
int MtpRpcParamSerializer::writeTaggedUInt(SceUInt32 val)
{
	SceUInt32 tmp[3];
	sce_paf_memset(tmp, 0, sizeof(tmp));
	tmp[0] = 7U;
	tmp[1] = val;
	SceUInt8 *nb = static_cast<SceUInt8 *>(sce_paf_malloc(m_writeSize + 8U));
	if (nb == NULL)
		return MTP_CLIENT_ERROR_OUT_OF_MEMORY;
	if (m_writeBuf != NULL) {
		sce_paf_memcpy(nb, m_writeBuf, m_writeSize);
		sce_paf_free(m_writeBuf);
	}
	m_writeBuf = nb;
	sce_paf_memcpy(nb + m_writeSize, tmp, 8U);
	m_writeSize += 8U;
	return 0;
}

/* size bytes added to the end of the write buffer */
inline int MtpRpcParamSerializer::append(const void *data, SceSize size)
{
	SceUInt8 *nb = static_cast<SceUInt8 *>(sce_paf_malloc(m_writeSize + size));
	if (nb == NULL)
		return MTP_CLIENT_ERROR_OUT_OF_MEMORY;
	if (m_writeBuf != NULL) {
		sce_paf_memcpy(nb, m_writeBuf, m_writeSize);
		sce_paf_free(m_writeBuf);
	}
	m_writeBuf = nb;
	sce_paf_memcpy(nb + m_writeSize, data, size);
	m_writeSize += size;
	return 0;
}

/* 0x8100B938 */
int MtpRpcParamSerializer::writeArray(int elemType, const void *data, SceSize count)
{
	SceUInt32 hdr[3];
	sce_paf_memset(hdr, 0, sizeof(hdr));
	hdr[0] = 10U;
	hdr[1] = static_cast<SceUInt32>(elemType);
	hdr[2] = (data != NULL) ? count : 0U;

	int ret = append(hdr, sizeof(hdr));
	if (ret == 0 && data != NULL) {
		SceSize byteSize;

		if (!mtpArrayHasByteSize(elemType, count, &byteSize))
			ret = MTP_CLIENT_ERROR_INVALID_ARGUMENT;
		else
			ret = append(data, byteSize);
	}
	return ret;
}

/* MtpStatusObserver (0x8100BA44..0x8100BEE7) */

static paf::vector<MtpStatusCallbackEntry> *s_statusCallbacks = NULL;

/* 0x8100BA44 */
MtpStatusObserver::MtpStatusObserver()
	: m_client(NULL), m_connected(0), m_prevState(-1), m_nextId(0)
{
	s_statusCallbacks = NULL;
}

/* 0x8100BA6C */
extern "C" int SceMtpClient_33DE3302(MtpStatusObserver *self, int id)
{
	if (self->m_client == NULL || s_statusCallbacks == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int ret = 0;
	if (id == -1) {
		s_statusCallbacks->clear();
		ret = SceMtpClient_D0C57E1A(self->m_client);
		self->m_nextId = 0;
	} else {
		paf::vector<MtpStatusCallbackEntry>::iterator it = s_statusCallbacks->begin();
		paf::vector<MtpStatusCallbackEntry>::iterator end = s_statusCallbacks->end();
		for (; it != end; ++it) {
			if (it->id == id) {
				s_statusCallbacks->erase(it);
				break;
			}
		}
		if (s_statusCallbacks->empty()) {
			ret = SceMtpClient_D0C57E1A(self->m_client);
			self->m_nextId = 0;
		}
	}
	return ret;
}

/* 0x8100BB34 */
extern "C" void SceMtpClient_DD5400FF(MtpStatusObserver *self)
{
	SceMtpClient_33DE3302(self, -1);
	if (s_statusCallbacks != NULL)
		delete s_statusCallbacks;
	s_statusCallbacks = NULL;
	self->m_client = NULL;
}

/* 0x8100BB78 / 0x8100BBDA */
MtpStatusObserver::~MtpStatusObserver()
{
	SceMtpClient_33DE3302(this, -1);
	if (s_statusCallbacks != NULL)
		delete s_statusCallbacks;
	s_statusCallbacks = NULL;
	m_client = NULL;
}

/* 0x8100BC42 */
extern "C" int SceMtpClient_CF20935D(MtpStatusObserver *self, MtpClient *client)
{
	if (client == NULL)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	self->m_client = client;
	if (s_statusCallbacks != NULL)
		return MTP_CLIENT_ERROR_ALREADY_INITIALIZED;
	s_statusCallbacks = new paf::vector<MtpStatusCallbackEntry>();
	if (s_statusCallbacks == NULL) {
		self->m_client = NULL;
		return MTP_CLIENT_ERROR_OUT_OF_MEMORY;
	}
	return 0;
}

/* 0x8100BC9C */
extern "C" int SceMtpClient_55E889EB(MtpStatusObserver *self,
				     void (*onConnect)(int, const void *),
				     void (*onStatus)(const void *))
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	SceUInt32 statusBuf[26];
	sce_paf_memset(statusBuf, 0, sizeof(statusBuf));
	int ret = SceMtpClient_BF23FD43(self->m_client, statusBuf);
	if (ret != 0)
		return ret;

	if (s_statusCallbacks->empty()) {
		self->m_connected = 0;
		ret = SceMtpClient_C15D8AAB(self->m_client, self);
		if (ret != 0)
			return ret;
	}

	int id = self->m_nextId;
	MtpStatusCallbackEntry entry;
	entry.onStatus = onStatus;
	entry.onConnect = onConnect;
	entry.id = id;
	s_statusCallbacks->push_back(entry);
	++self->m_nextId;

	if (statusBuf[0] == 4U || statusBuf[0] == 3U) {
		struct {
			SceUInt32 flags;
			SceUInt32 status[26];
		} synthMsg;
		synthMsg.flags = 1U;
		sce_paf_memcpy(synthMsg.status, statusBuf, sizeof(statusBuf));
		self->onEvent(&synthMsg);
	} else {
		self->m_prevState = static_cast<int>(statusBuf[0]);
	}
	return id;
}

/* 0x8100BDA0 */
void MtpStatusObserver::onEvent(const void *rawMsg)
{
	const SceUInt32 *msg = static_cast<const SceUInt32 *>(rawMsg);
	int prevConnected = m_connected;
	int ifMode = 0;
	SceMtpClient_77A32E52(m_client, &ifMode);

	int state = static_cast<int>(msg[1]);
	SceUInt32 flags = msg[0];
	SceUInt32 hostKind = msg[22];

	if (ifMode == 1) {
		SceUInt8 conn = 0;
		if ((flags & 0x21U) != 0) {
			if (hostKind != 2U || state != 5)
				conn = 1;
		}
		m_connected = conn;
	} else if (ifMode == 2) {
		if (!m_connected) {
			SceUInt8 conn = 0;
			if ((flags & 0x21U) != 0) {
				if (hostKind != 2U || state != 5)
					conn = 1;
			}
			m_connected = conn;
			if (state == 7 || (m_prevState == 7 && state == 0))
				prevConnected = 1;
		} else {
			if ((flags & 0x200U) != 0) {
				m_connected = 0;
			} else {
				SceUInt32 f64 = msg[25];
				if (f64 == 3U || f64 == 8U || f64 == 0U || f64 == 9U) {
					m_connected = 0;
				} else if (state == 4) {
					SceUInt32 f68 = msg[26];
					if (f68 == 4U || f68 == 3U || f68 == 2U)
						m_connected = 0;
				} else if ((flags & 0x21U) != 0) {
					if (hostKind != 2U || state != 5)
						prevConnected = 0;
				}
			}
		}
	}

	m_prevState = state;

	const void *statusPtr = &msg[1];
	paf::vector<MtpStatusCallbackEntry>::iterator it = s_statusCallbacks->begin();
	paf::vector<MtpStatusCallbackEntry>::iterator end = s_statusCallbacks->end();
	for (; it != end; ++it) {
		if (it->onStatus != NULL)
			it->onStatus(statusPtr);
		if (it->onConnect != NULL && prevConnected != m_connected)
			it->onConnect(m_connected, statusPtr);
	}
}

/* MtpCallbackObserver (0x8100BEE8..0x8100BFC1) */

/* 0x8100BEE8 */
MtpCallbackObserver::MtpCallbackObserver()
	: m_callback(NULL), m_client(NULL), m_userdata(NULL)
{
}

/* 0x8100BEFE */
extern "C" int SceMtpClient_55751AC1(MtpCallbackObserver *self)
{
	if (self->m_client != NULL) {
		mtpClientClearCallbackListener(self->m_client);
		self->m_callback = NULL;
		self->m_userdata = NULL;
	}
	self->m_client = NULL;
	return 0;
}

/* 0x8100BF16 / 0x8100BF48 */
MtpCallbackObserver::~MtpCallbackObserver()
{
	if (m_client != NULL) {
		mtpClientClearCallbackListener(m_client);
		m_callback = NULL;
		m_userdata = NULL;
	}
	m_client = NULL;
}

/* 0x8100BF80 */
extern "C" int SceMtpClient_8A307D8B(MtpCallbackObserver *self, MtpClient *client)
{
	if (client == NULL)
		return MTP_CLIENT_ERROR_INVALID_ARGUMENT;
	self->m_client = client;
	return 0;
}

/* 0x8100BF94 */
extern "C" int SceMtpClient_A513AD28(MtpCallbackObserver *self,
				     void (*cb)(SceUInt32 eventCode, void *userdata),
				     void *userdata)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;
	self->m_callback = cb;
	self->m_userdata = userdata;
	return mtpClientSetCallbackListener(self->m_client, self);
}

/* 0x8100BFB2 */
void MtpCallbackObserver::onEvent(const void *msg)
{
	if (m_callback != NULL)
		m_callback(*static_cast<const SceUInt32 *>(msg), m_userdata);
}
