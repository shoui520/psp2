/*
 * DTCPIP-SW SdiDevice & SdiDeviceCXD3705 (Wagner hardware/software driver C++ interface).
 */

#include "sw_sdi.h"
#include "../common/sw_cert_srm.h"
#include "../wgn/sw_wgn_ioctl.h"

#include <string.h>

static SwMutex g_sdiSessionListMutex;

/* ---- SdiDevice singleton ---- */

SdiDevice::SdiDevice() {}
SdiDevice::~SdiDevice() {}

struct SdiDeviceHolder {
	SdiDevice *ptr;
	SdiDeviceHolder() : ptr(new (std::nothrow) SdiDeviceCXD3705()) {}
	~SdiDeviceHolder()
	{
		delete ptr;
		ptr = NULL;
	}
	SdiDevice *get() const { return ptr; }
};

int SdiDevice::getInstance(SdiDevice **out)
{
	if (!out)
		return 5;
	static SdiDeviceHolder s_holder;
	*out = s_holder.get();
	swSetBufferFactory(&g_sdiBufferFactory);
	return 0;
}

/* ---- SdiDeviceCXD3705 ---- */

SdiDeviceCXD3705::SdiDeviceCXD3705()
	: m_sourceSessions(), m_sinkSessions(), m_drv(NULL)
{
	SwMwSessionInit(&m_drv);
	m_sourceSessions.clear();
	m_sinkSessions.clear();
}

SdiDeviceCXD3705::~SdiDeviceCXD3705()
{
	if (!m_sourceSessions.empty()) {
		for (SwListIterator it = m_sourceSessions.begin(); it != m_sourceSessions.end(); ++it)
			delete reinterpret_cast<uint32_t *>(*it);
		m_sourceSessions.clear();
	}
	if (!m_sinkSessions.empty()) {
		for (SwListIterator it = m_sinkSessions.begin(); it != m_sinkSessions.end(); ++it)
			delete reinterpret_cast<uint32_t *>(*it);
		m_sinkSessions.clear();
	}
}

int SdiDeviceCXD3705::drvFd() const
{
	return m_drv ? m_drv->fd() : -1;
}

bool SdiDeviceCXD3705::isDrvOpen() const
{
	return m_drv && m_drv->isOpen();
}

int SdiDeviceCXD3705::init()
{
	return 0;
}

int SdiDeviceCXD3705::openSourceSession(uint32_t *outSessionId, uint8_t *outLabel,
					unsigned int akeType, uint8_t flags, uint8_t moveFlag)
{
	SwString obs("OBSOLETED");
	if (akeType > 2)
		return 5;
	if (!isDrvOpen())
		return 13;

	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint8_t isFull;
		uint8_t flags;
		uint8_t isMove;
		uint8_t label;
	} req;
	memset(&req, 0, sizeof(req));
	req.isFull = (akeType <= 1) ? 1 : 0;
	req.flags = flags;
	req.isMove = (moveFlag == 1) ? 1 : 0;

	uint32_t *slot = new (std::nothrow) uint32_t;
	if (!slot)
		return 2;

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878BCu, &req, sizeof(req));
	if (ret != 0) {
		delete slot;
		return ret;
	}
	if (req.status == 26 || req.status == 3) {
		delete slot;
		return 1022;
	}
	if (req.status != 0) {
		delete slot;
		return 1;
	}

	int res = 1;
	if (g_sdiSessionListMutex.lock()) {
		*slot = req.sessionId;
		m_sourceSessions.pushBack(reinterpret_cast<uintptr_t>(slot));
		*outSessionId = req.sessionId;
		*outLabel = req.label;
		res = 0;
	} else {
		delete slot;
		SwDrv::drvIoctl(drvFd(), 0x80047833u, &req.sessionId, 1);
		if (moveFlag == 1)
			setMoveMode(req.label);
		res = 1;
	}
	g_sdiSessionListMutex.unlock();
	return res;
}

int SdiDeviceCXD3705::openSinkSession(uint32_t *outSessionId, const SwNetAddress &addr,
				      unsigned int akeType, uint8_t moveFlag)
{
	if (akeType > 2)
		return 5;
	if (!isDrvOpen())
		return 13;

	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t isFull;
		uint8_t peerAddr[20];
		uint8_t isSink;
		uint8_t isMove;
		uint8_t reserved[2];
	} req;
	memset(&req, 0, sizeof(req));

	SwString host;
	uint16_t port = 0;
	addr.get(host, port);
	size_t hostLen = host.length();
	if (hostLen == 0 || hostLen > 18)
		return 5;

	memcpy(req.peerAddr, host.c_str(), hostLen);
	memcpy(req.peerAddr + hostLen, &port, 2);
	req.isFull = (akeType <= 1) ? 1 : 0;
	req.isSink = 1;
	req.isMove = (moveFlag == 1) ? 1 : 0;

	uint32_t *slot = new (std::nothrow) uint32_t;
	if (!slot)
		return 2;

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D0u, &req, sizeof(req));
	if (ret != 0) {
		delete slot;
		return ret;
	}
	if (req.status != 0) {
		delete slot;
		return 1;
	}

	int res = 1;
	if (g_sdiSessionListMutex.lock()) {
		*slot = req.sessionId;
		m_sinkSessions.pushBack(reinterpret_cast<uintptr_t>(slot));
		*outSessionId = req.sessionId;
		res = 0;
	} else {
		delete slot;
		SwDrv::drvIoctl(drvFd(), 0x80047833u, &req.sessionId, 1);
		res = 1;
	}
	g_sdiSessionListMutex.unlock();
	return res;
}

int SdiDeviceCXD3705::closeSession(uint32_t sessionId)
{
	int res = 100;
	if (!g_sdiSessionListMutex.lock())
		return 1;

	if (!m_sourceSessions.empty()) {
		for (SwListIterator it = m_sourceSessions.begin(); it != m_sourceSessions.end(); ++it) {
			uint32_t *p = reinterpret_cast<uint32_t *>(*it);
			if (p && *p == sessionId) {
				delete p;
				m_sourceSessions.erase(it);
				res = SwDrv::drvIoctl(drvFd(), 0x80047833u, &sessionId, sizeof(sessionId));
				break;
			}
		}
	}
	if (!m_sinkSessions.empty()) {
		for (SwListIterator it = m_sinkSessions.begin(); it != m_sinkSessions.end(); ++it) {
			uint32_t *p = reinterpret_cast<uint32_t *>(*it);
			if (p && *p == sessionId) {
				delete p;
				m_sinkSessions.erase(it);
				res = SwDrv::drvIoctl(drvFd(), 0x80047833u, &sessionId, sizeof(sessionId));
				break;
			}
		}
	}
	g_sdiSessionListMutex.unlock();
	return res;
}

int SdiDeviceCXD3705::isAkeTypeSupported(uint8_t akeType)
{
	uint8_t req[4] = { akeType, 0, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878ACu, req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req[2] == 0)
		return 0;
	if (req[2] == 1)
		return 10;
	if (req[2] == 2)
		return 100;
	return 1;
}

uint32_t SdiDeviceCXD3705::getHwCapabilities() const
{
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t caps;
	} req;
	memset(&req, 0, sizeof(req));
	if (SwDrv::drvIoctl(drvFd(), 0xC00878B5u, &req, sizeof(req)) != 0)
		return 0;
	return req.caps;
}

int SdiDeviceCXD3705::getRandom(void *outBuf, size_t len)
{
	int ret;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t len;
		uint8_t data[20];
	} req;

	if (outBuf == NULL || len > 20 || len == 0)
		return 5;
	if (!isDrvOpen())
		return 13;

	req.sessionId = 0;
	req.param = 0;
	req.status = 0;
	req.reserved = 0;
	req.len = swDrvHostToDev32(len);
	memset(req.data, 0, sizeof(req.data));

	ret = SwDrv::drvIoctl(drvFd(), 0x400878AFu, &req, sizeof(req));
	if (ret != 0)
		return ret;
	switch (req.status) {
	case 0:
		memcpy(outBuf, req.data + (20 - len), len);
		return 0;
	case 8:
		return 10006;
	default:
		return 1;
	}
}

int SdiDeviceCXD3705::verifySignature(const void *msg, size_t msgLen,
				      const void *sig40, const void *pubKeyObj)
{
	int ret;
	int err;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t msgLen;
		uint8_t msg[3088];
		uint8_t hasPubKey;
		uint8_t pubKeyReserved[3];
		uint8_t sig[40];
		uint8_t pubKey[40];
	} req;

	if (msg == NULL || msgLen > 0xC10 || sig40 == NULL)
		return 5;
	if (!isDrvOpen())
		return 13;

	req.sessionId = 0;
	req.param = 0;
	req.status = 0;
	req.reserved = 0;
	req.msgLen = swDrvHostToDev32(msgLen);
	memcpy(req.msg, msg, msgLen);
	memset(req.pubKeyReserved, 0, sizeof(req.pubKeyReserved));
	memcpy(req.sig, sig40, sizeof(req.sig));
	if (pubKeyObj == NULL) {
		req.hasPubKey = 0;
		memset(req.pubKey, 0, sizeof(req.pubKey));
	} else {
		req.hasPubKey = 1;
		err = static_cast<const SwPubKey *>(pubKeyObj)->get(req.pubKey);
		if (err != 0)
			return err;
	}

	ret = SwDrv::drvIoctl(drvFd(), 0xC00878A8u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	switch (req.status) {
	case 0:
		return 0;
	case 1:
		return 10001;
	case 2:
		return 5;
	default:
		return 1;
	}
}

int SdiDeviceCXD3705::genKeyPair(void *outPub40, void *outPriv20)
{
	if (!outPub40 || !outPriv20)
		return 5;
	if (!isDrvOpen())
		return 13;

	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint8_t priv[20];
		uint8_t pub[40];
	} req;
	memset(&req, 0, sizeof(req));

	int ret = SwDrv::drvIoctl(drvFd(), 0x400878AAu, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 0) {
		memcpy(outPub40, req.pub, 40);
		memcpy(outPriv20, req.priv, 20);
		return 0;
	}
	if (req.status == 1)
		return 10002;
	if (req.status == 8)
		return 10006;
	return 1;
}

int SdiDeviceCXD3705::signData(void *outSig40, const void *msg, size_t msgLen)
{
	int ret;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t msgLen;
		uint8_t msg[3088];
		uint8_t sig[40];
	} req;

	if (outSig40 == NULL || msg == NULL || msgLen > 0xC10)
		return 5;
	if (!isDrvOpen())
		return 13;

	req.sessionId = 0;
	req.param = 0;
	req.status = 0;
	req.reserved = 0;
	req.msgLen = swDrvHostToDev32(msgLen);
	memcpy(req.msg, msg, msgLen);
	memset(req.sig, 0, sizeof(req.sig));

	ret = SwDrv::drvIoctl(drvFd(), 0xC00878ABu, &req, sizeof(req));
	if (ret != 0)
		return ret;
	switch (req.status) {
	case 0:
		memcpy(outSig40, req.sig, sizeof(req.sig));
		return 0;
	case 1:
	case 9:
		return 10000;
	case 8:
		return 10006;
	default:
		return 1;
	}
}

int SdiDeviceCXD3705::computeRttMac(void *outMac20, int sessionId, int role,
				    uint16_t nVal, uint8_t mode)
{
	struct {
		uint8_t sessionId;
		uint8_t role;
		uint8_t status;
		uint8_t reserved;
		uint16_t nVal;
		bool modeFlag;
		uint8_t modeReserved;
		uint8_t mac[20];
	} req;

	if (outMac20 == NULL || nVal > 0x3FF)
		return 5;

	req.sessionId = sessionId;
	req.role = role;
	req.status = 0;
	req.reserved = 0;
	req.nVal = swDrvHostToDev16(nVal);
	if (mode == 1)
		req.modeFlag = 1;
	else
		req.modeFlag = 0;
	req.modeReserved = 0;
	memset(req.mac, 0, sizeof(req.mac));

	int ret = 0;

	if ((ret = SwDrv::drvIoctl(drvFd(), 0xC00878B2u, &req, sizeof(req))) != 0)
		return ret;
	switch (req.status) {
	case 0:
		memcpy(outMac20, req.mac, sizeof(req.mac));
		return 0;
	case 1:
		return 10007;
	case 2:
		return 5;
	default:
		return 1;
	}
}

int SdiDeviceCXD3705::genMoveKey(void *outMac10, void *outNonce8, uint32_t sessionId,
				 const void *inNonce8)
{
	if (!outMac10 || !outNonce8 || !inNonce8)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t status;
		uint8_t reserved[2];
		uint8_t inNonce[8];
		uint8_t outNonce[8];
		uint8_t outMac[10];
		uint8_t tailReserved[2];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	memcpy(req.inNonce, inNonce8, 8);

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D8u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 0) {
		memcpy(outNonce8, req.outNonce, 8);
		memcpy(outMac10, req.outMac, 10);
		return 0;
	}
	if (req.status == 1)
		return 10007;
	if (req.status == 2)
		return 5;
	return 1;
}

int SdiDeviceCXD3705::verifyMoveMac(uint8_t *outOk, uint32_t sessionId,
				    const void *nonceA8, const void *nonceB8,
				    const void *mac10)
{
	if (!nonceA8 || !nonceB8 || !mac10)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t status;
		uint8_t reserved[2];
		uint8_t nonceB[8];
		uint8_t nonceA[8];
		uint8_t mac[10];
		uint8_t tailReserved[2];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	memcpy(req.nonceB, nonceB8, 8);
	memcpy(req.nonceA, nonceA8, 8);
	memcpy(req.mac, mac10, 10);

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D9u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 0) {
		*outOk = 1;
		return 0;
	}
	if (req.status == 1) {
		*outOk = 0;
		return 0;
	}
	if (req.status == 2)
		return 5;
	return 1;
}

int SdiDeviceCXD3705::computeMoveCompleteMac(void *outMac10, uint8_t sessionId,
					     const void *nonceA8, const void *nonceB8,
					     const void *inMac10)
{
	if (!outMac10 || !nonceA8 || !nonceB8 || !inMac10)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t status;
		uint8_t reserved[2];
		uint8_t nonceB[8];
		uint8_t nonceA[8];
		uint8_t inMac[10];
		uint8_t outMac[10];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	memcpy(req.nonceB, nonceB8, 8);
	memcpy(req.nonceA, nonceA8, 8);
	memcpy(req.inMac, inMac10, 10);

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878C3u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 0) {
		memcpy(outMac10, req.outMac, 10);
		return 0;
	}
	if (req.status == 1)
		return 10007;
	if (req.status == 2)
		return 5;
	return 1;
}

int SdiDeviceCXD3705::getExchangeKeyLabel(uint32_t *outLabel, uint8_t sessionId)
{
	uint8_t req[4] = { sessionId, 0, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D1u, req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req[2] == 0) {
		*outLabel = req[1];
		return 0;
	}
	if (req[2] == 14)
		return 1507;
	if (req[2] == 2)
		return 5;
	return 1;
}

int SdiDeviceCXD3705::setRemoteKey(uint8_t sessionId, uint8_t keyType,
				   const void *pub20, const void *sig40)
{
	if (!pub20 || !sig40)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t keyType;
		uint8_t status;
		uint8_t reserved;
		uint8_t pub[20];
		uint8_t sig[40];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	req.keyType = keyType;
	memcpy(req.pub, pub20, 20);
	memcpy(req.sig, sig40, 40);

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D4u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 15)
		return 1013;
	if (req.status == 2)
		return 5;
	if (req.status == 1)
		return 10003;
	return (req.status != 0) ? 1 : 0;
}

int SdiDeviceCXD3705::setExchangeKey(uint8_t sessionId, uint8_t keyType, const void *deviceIdObj,
				     const void *kx12, uint8_t label, uint8_t flags)
{
	(void)deviceIdObj;
	if (!kx12)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t keyType;
		uint8_t status;
		uint8_t reserved;
		uint8_t kx[12];
		uint8_t label;
		uint8_t flags;
		uint8_t tailReserved[2];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	req.keyType = keyType;
	memcpy(req.kx, kx12, 12);
	req.label = label;
	req.flags = flags;

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D5u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 15)
		return 1013;
	if (req.status == 2)
		return 5;
	return (req.status != 0) ? 1 : 0;
}

int SdiDeviceCXD3705::clearSinkKey(uint8_t sessionId, uint8_t keyType)
{
	uint8_t req[4] = { sessionId, keyType, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D2u, req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req[2] == 15)
		return 1013;
	if (req[2] == 2)
		return 5;
	return (req[2] != 0) ? 1 : 0;
}

void SdiDeviceCXD3705::deleteSinkKey(uint8_t sessionId, uint8_t keyType)
{
	uint8_t req[4] = { sessionId, keyType, 0, 0 };
	SwDrv::drvIoctl(drvFd(), 0xC00878D3u, req, sizeof(req));
}

int SdiDeviceCXD3705::verifyRemoteCert(uint32_t *outResult, uint8_t sessionId,
				       const void *certObj, uint8_t flags)
{
	struct {
		uint8_t sessionId;
		uint8_t outVal;
		uint8_t status;
		uint8_t reserved;
		uint8_t deviceId[5];
		uint8_t flags;
		uint8_t tailReserved[2];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	req.flags = flags;
	int err = static_cast<const SwDeviceId *>(certObj)->get(req.deviceId);
	if (err != 0)
		return err;

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878BDu, &req, sizeof(req));
	if (ret != 0)
		return ret;
	switch (req.status) {
	case 0:    *outResult = req.outVal; return 0;
	case 2:    return 5;
	case 0x0A: return 1613;
	case 0x0B: return 1650;
	case 0x0D: return 1014;
	case 0x13: return 1016;
	default:   return 1;
	}
}

int SdiDeviceCXD3705::computeSharedSecret(uint8_t sessionId, uint8_t keyType,
					  const void *pub20, const void *sig40)
{
	if (!pub20 || !sig40)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t keyType;
		uint8_t status;
		uint8_t reserved;
		uint8_t pub[20];
		uint8_t sig[40];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	req.keyType = keyType;
	memcpy(req.pub, pub20, 20);
	memcpy(req.sig, sig40, 40);

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878C0u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 0)
		return 0;
	if (req.status == 1)
		return 10003;
	if (req.status == 2)
		return 5;
	return 1;
}

int SdiDeviceCXD3705::getExchangeKey(void *outKx12, uint8_t *outLabel, uint8_t *outFlags,
				     uint8_t sessionId, uint8_t keyType)
{
	if (!outKx12)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t keyType;
		uint8_t status;
		uint8_t reserved;
		uint8_t kx[12];
		uint8_t label;
		uint8_t flags;
		uint8_t tailReserved[2];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	req.keyType = keyType;

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878C1u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 0) {
		memcpy(outKx12, req.kx, 12);
		*outLabel = req.label;
		*outFlags = req.flags;
		return 0;
	}
	return (req.status == 2) ? 5 : 1;
}

int SdiDeviceCXD3705::commitSourceKey(uint8_t sessionId, uint8_t keyType)
{
	uint8_t req[4] = { sessionId, keyType, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878BEu, req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req[2] == 0)
		return 0;
	return (req[2] == 2) ? 5 : 1;
}

void SdiDeviceCXD3705::deleteSourceKey(uint8_t sessionId, uint8_t keyType)
{
	uint8_t req[4] = { sessionId, keyType, 0, 0 };
	SwDrv::drvIoctl(drvFd(), 0xC00878BFu, req, sizeof(req));
}

int SdiDeviceCXD3705::checkCertRevoked(uint8_t *outRevoked, const void *certObj)
{
	if (!isDrvOpen())
		return 13;

	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint8_t deviceId[5];
		uint8_t tailReserved[3];
	} req;
	memset(&req, 0, sizeof(req));
	int err = static_cast<const SwDeviceId *>(certObj)->get(req.deviceId);
	if (err != 0)
		return err;

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878B0u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 13)
		return 0;
	if (req.status == 11) {
		*outRevoked = 1;
		return 0;
	}
	if (req.status == 0) {
		*outRevoked = 0;
		return 0;
	}
	return 1;
}

int SdiDeviceCXD3705::getSrm(void *srmObj)
{
	int ret;
	int err;
	uint8_t *data;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t len;
		uint8_t data[2048];
	} req;

	if (!isDrvOpen())
		return 13;

	req.sessionId = 0;
	req.param = 0;
	req.status = 0;
	req.reserved = 0;
	req.len = 0;
	memset(req.data, 0, sizeof(req.data));

	err = SwDrv::drvIoctl(drvFd(), 0x400878ADu, &req, sizeof(req));
	if (err != 0)
		return err;

	SwCert cert;

	err = SdiDeviceCXD3705::getDeviceCert(&cert);
	if (err != 0)
		return err;
	if (req.status != 0)
		return 1;
	if (req.len != 0)
		data = req.data;
	else
		data = NULL;
	ret = static_cast<SwSrm *>(srmObj)->setRaw(data, swDrvDevToHost32(req.len), &cert);
	return ret;
}

int SdiDeviceCXD3705::setSrm(const void *srmObj)
{
	int err;
	size_t rawLen;
	void *rawPtr;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t len;
		uint8_t data[2048];
	} req;

	if (!isDrvOpen())
		return 13;

	req.sessionId = 0;
	req.param = 0;
	req.status = 0;
	req.reserved = 0;
	rawLen = 0;
	rawPtr = NULL;
	err = static_cast<const SwSrm *>(srmObj)->getRaw(&rawPtr, &rawLen);
	if (err != 0)
		return err;
	if (rawLen > sizeof(req.data))
		return 1014;
	if (rawLen != 0)
		memcpy(req.data, rawPtr, rawLen);
	else
		memset(req.data, 0, sizeof(req.data));
	req.len = swDrvHostToDev32(rawLen);

	err = SwDrv::drvIoctl(drvFd(), 0xC00878AEu, &req, sizeof(req));
	if (err != 0)
		return err;
	switch (req.status) {
	case 0:
		return 0;
	case 2:
		return 5;
	case 0x0C:
		return 1046;
	case 0x0D:
		return 10008;
	case 0x11:
		return 1015;
	default:
		return 1;
	}
}

/* ---- Stream start / stop / ioctl helpers ---- */


#define swIsTxDirectOnly(t) ( \
	(t) == 0x10040002u || (t) == 0x10080002u || (t) == 0x10100002u || (t) == 0x10200002u || \
	(t) == 0x10400002u || (t) == 0x10800002u || (t) == 0x11000002u || (t) == 0x12000002u)

#define swIsTxOutOnly(t) ( \
	(t) == 0x50040001u || (t) == 0x50080001u || (t) == 0x50100001u || (t) == 0x50200001u || \
	(t) == 0x50400001u || (t) == 0x50800001u || (t) == 0x51000001u || (t) == 0x52000001u)

#define swIsTxDualBuf(t) ( \
	(t) == 0x10010002u || (t) == 0x20020228u || (t) == 0x20020231u)

#define swIsRxInOnly(t) ( \
	(t) == 0x90010004u || (t) == 0x90010008u || (t) == 0x90010010u || (t) == 0x90010020u || \
	(t) == 0x90010040u || (t) == 0x90010080u || (t) == 0x90010100u || (t) == 0x90010200u)

#define swIsRxOutOnly(t) ( \
	(t) == 0x50010004u || (t) == 0x50010008u || (t) == 0x50010010u || (t) == 0x50010020u || \
	(t) == 0x50010040u || (t) == 0x50010080u || (t) == 0x50010100u || (t) == 0x50010200u)

#define swIsRxDualBuf(t) ( \
	(t) == 0x90010001u || (t) == 0xA0020228u || (t) == 0xA0020231u)

int SdiDeviceCXD3705::startTxStream(uint32_t *outStreamId, uint8_t sessionId,
				    SdiBufferCXD3705 *buf, void *streamCb,
				    unsigned int mediaFmt, const void *iv8,
				    int chunkSize, SdiStreamParams *params)
{
	if ((unsigned int)chunkSize < 4u || mediaFmt >= 2u || !params)
		return 5;
	if (params->isPcpMode > 1u || params->hasTimestamp > 1u)
		return 5;

	uint32_t st = params->streamType;
	if (swIsTxDirectOnly(st) || swIsTxOutOnly(st) ||
	    st == 0x20020228u || st == 0x20020231u) {
		int err = SwDrv::drvIoctl(drvFd(), 0x80087888u, params->modeParam, 20);
		if (err != 0)
			return err;
	} else if (st != 0x10010002u) {
		return 5;
	}

	params->mainBuffer = buf;
	SdiStreamStartReq req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	req.streamType = st;
	req.isPcpMode = params->isPcpMode;
	req.hasTimestamp = params->hasTimestamp;

	if (mediaFmt != 0) {
		req.packetSize = 2048;
		req.syncPattern = 0x1BA;
		req.syncMask = 0xFFFFFFFFu;
		req.mediaFormat = 1;
	} else {
		req.packetSize = 188;
		req.syncPattern = 0x47000000u;
		req.syncMask = 0xFF000000u;
		req.mediaFormat = 0;
	}

	req.cciInfo[0] = params->cciMode;
	req.cciInfo[3] = params->cciInfo[3];

	SdiBufferCXD3705 *auxBuf = NULL;
	uint32_t memSize = 0;

	if (swIsTxDirectOnly(st)) {
		req.port[0].addr = (uint32_t)(uintptr_t)buf->bindMemory(&memSize);
		req.port[0].bufLen = memSize;
		if (chunkSize < (int)(req.packetSize + 4u * req.hasTimestamp))
			return 5;
		req.port[0].syncLen = (uint32_t)(chunkSize - (chunkSize % 4));
	} else if (params->extKeyMode != 0) {
		req.extFlag = params->extFlag;
		memcpy(req.extKeyA, params->extKeyA, 16);
		memcpy(req.extKeyB, params->extKeyB, 16);
		req.extKeyMode = params->extKeyMode;
	} else {
		req.cciInfo[1] = 68;
	}

	if (swIsTxOutOnly(st)) {
		req.port[0].addr = 0;
		req.port[0].bufLen = 0;
		params->auxBuffer = NULL;
		req.port[1].addr = (uint32_t)(uintptr_t)buf->bindMemory(&memSize);
		req.port[1].bufLen = memSize;
		if (chunkSize < (int)(req.packetSize + 4u * req.hasTimestamp))
			return 5;
		req.port[1].syncLen = (uint32_t)(chunkSize - (chunkSize % 4));
	}

	if (swIsTxDualBuf(st)) {
		req.port[0].addr = (uint32_t)(uintptr_t)buf->bindMemory(&memSize);
		req.port[0].bufLen = memSize;
		if (chunkSize < (int)(req.packetSize + 4u * req.hasTimestamp))
			return 5;
		req.port[0].syncLen = (uint32_t)(chunkSize - (chunkSize % 4));

		void *memPtr = params->customMem;
		uint32_t memCap = params->customMemSize;
		if (!memPtr || memCap == 0) {
			memPtr = NULL;
			memCap = (uint32_t)buf->size();
		}

		SwString emptyName("");
		if (params->chunkMaxSize != 0) {
			uint32_t cm = params->chunkMaxSize;
			uint32_t ca = params->chunkAlign;
			uint32_t co = params->chunkOffset;
			if (cm < 4 || (cm % 4) != 0)
				return 5;
			if (ca < 4 || ca > cm || (ca % 4) != 0)
				return 5;
			if (co + 4u > ca)
				return 5;
			req.port[1].unitLen = cm;
			req.port[1].unitHdrLen = ca;
			req.port[1].syncLen = cm - (cm % 4);
			auxBuf = static_cast<SdiBufferCXD3705 *>(
				g_sdiBufferFactory.createWithChunks(&cm, &ca, &co, memPtr, memCap, emptyName));
		} else {
			req.port[1].syncLen = g_sdiTransferUnit;
			auxBuf = static_cast<SdiBufferCXD3705 *>(
				g_sdiBufferFactory.create(memPtr, memCap, emptyName));
		}
		if (!auxBuf)
			return 2;
		params->auxBuffer = auxBuf;
		req.port[1].addr = (uint32_t)(uintptr_t)auxBuf->bindMemory(&memSize);
		req.port[1].bufLen = memSize;

		if (params->sacSession) {
			uint8_t chId = 0;
			SacSessionCXD3705 *sac = static_cast<SacSessionCXD3705 *>(params->sacSession);
			if (sac->getChannelId(&chId, 1) != 0 || chId == 0) {
				delete auxBuf;
				params->auxBuffer = NULL;
				return 4;
			}
			req.sacChannelId = chId;
			memcpy(req.cciInfo, params->cciInfo, 48);
		}
	}

	if (iv8) {
		req.hasIv = 1;
		memcpy(req.iv, iv8, 8);
	}
	memcpy(req.optionData, params->optionData, 1024);

	int fd = drvFd();
	int err = SwDrv::drvIoctl(fd, 0xC4B07814u, &req, sizeof(req));
	if (err != 0) {
		if (auxBuf) {
			delete auxBuf;
			params->auxBuffer = NULL;
		}
		return (err == 19) ? 1016 : err;
	}

	*outStreamId = req.streamId;
	bool ok = true;
	if (swIsTxDirectOnly(st)) {
		ok = buf->attachStream(fd, sessionId, req.streamId, 1, 0, streamCb, NULL, params) != 0;
	} else if (swIsTxOutOnly(st)) {
		ok = buf->attachStream(fd, sessionId, req.streamId, 1, 1, streamCb, NULL, params) != 0;
	} else if (swIsTxDualBuf(st)) {
		ok = (buf->attachStream(fd, sessionId, req.streamId, 1, 0, streamCb, NULL, params) != 0) &&
		     (auxBuf->attachStream(fd, sessionId, req.streamId, 0, 1, streamCb, NULL, params) != 0);
	}
	if (!ok) {
		stopTxStream(sessionId, req.streamId, params);
		return 4;
	}
	return 0;
}

int SdiDeviceCXD3705::startRxStream(uint32_t *outStreamId, uint8_t sessionId,
				    SdiBufferCXD3705 *buf, void *streamCb,
				    uint32_t *outLifetimeSec, unsigned int mediaFmt,
				    const void *iv8, void *eventCb, int unusedArg,
				    SdiStreamParams *params)
{
	(void)unusedArg;
	if (mediaFmt >= 2u || !params)
		return 5;
	if (params->isPcpMode > 1u || params->hasTimestamp > 1u)
		return 5;

	uint32_t st = params->streamType;
	if (swIsRxInOnly(st) || swIsRxOutOnly(st) ||
	    st == 0xA0020228u || st == 0xA0020231u) {
		int err = SwDrv::drvIoctl(drvFd(), 0x80087888u, params->modeParam, 20);
		if (err != 0)
			return err;
	} else if (st != 0x90010001u) {
		return 5;
	}

	params->mainBuffer = buf;
	SdiStreamStartReq req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;

	if (params->hasTimestamp != 1)
		return 5;
	if (params->transferUnit == 0)
		params->transferUnit = 0x8000u;
	if (params->transferUnit < 0xC00u)
		return 5;
	params->transferUnit -= params->transferUnit % 0xC0u;
	g_sdiTransferUnit = params->transferUnit;

	req.streamType = st;
	req.isPcpMode = params->isPcpMode;
	req.hasTimestamp = params->hasTimestamp;

	if (mediaFmt != 0) {
		req.packetSize = 2048;
		req.syncPattern = 0x1BA;
		req.syncMask = 0xFFFFFFFFu;
		req.mediaFormat = 1;
		if (params->cciInfo[2] > 3u)
			return 5;
		if (params->cciInfo[2] == 0)
			params->cciInfo[2] = 3;
	} else {
		req.packetSize = 188;
		req.syncPattern = 0x47000000u;
		req.syncMask = 0xFF000000u;
		req.mediaFormat = 0;
	}
	req.cciInfo[2] = params->cciInfo[2];
	req.cciInfo[3] = params->cciInfo[3];
	if (req.packetSize < 4u || (req.packetSize & 3u) != 0)
		return 5;

	SdiBufferCXD3705 *auxBuf = NULL;
	uint32_t memSize = 0;

	if (swIsRxInOnly(st)) {
		req.port[0].addr = (uint32_t)(uintptr_t)buf->bindMemory(&memSize);
		req.port[0].bufLen = memSize;
		req.port[0].syncLen = (memSize < g_sdiTransferUnit) ? memSize : g_sdiTransferUnit;
	} else if (params->extKeyMode != 0) {
		req.extKeyMode = params->extKeyMode;
		req.extFlag = params->extFlag;
		memcpy(req.extKeyA, params->extKeyA, 16);
		memcpy(req.extKeyB, params->extKeyB, 16);
	} else {
		req.cciInfo[1] = 87;
	}

	if (swIsRxOutOnly(st)) {
		req.port[0].addr = 0;
		req.port[0].bufLen = 0;
		params->auxBuffer = NULL;
		req.port[1].addr = (uint32_t)(uintptr_t)buf->bindMemory(&memSize);
		req.port[1].bufLen = memSize;
		req.port[1].syncLen = g_sdiTransferUnit;
	}

	if (swIsRxDualBuf(st)) {
		req.port[0].addr = (uint32_t)(uintptr_t)buf->bindMemory(&memSize);
		req.port[0].bufLen = memSize;
		req.port[0].syncLen = (memSize < g_sdiTransferUnit) ? memSize : g_sdiTransferUnit;
		req.port[1].syncLen = g_sdiTransferUnit;

		void *memPtr = params->customMem;
		uint32_t memCap = params->customMemSize;
		if (!memPtr || memCap == 0) {
			memPtr = NULL;
			memCap = (uint32_t)buf->size();
		}
		SwString emptyName("");
		auxBuf = static_cast<SdiBufferCXD3705 *>(
			g_sdiBufferFactory.create(memPtr, memCap, emptyName));
		if (!auxBuf)
			return 2;
		params->auxBuffer = auxBuf;
		req.port[1].addr = (uint32_t)(uintptr_t)auxBuf->bindMemory(&memSize);
		req.port[1].bufLen = memSize;

		if (params->sacSession) {
			uint8_t chId = 0;
			SacSessionCXD3705 *sac = static_cast<SacSessionCXD3705 *>(params->sacSession);
			if (sac->getChannelId(&chId, 1) != 0 || chId == 0) {
				delete auxBuf;
				params->auxBuffer = NULL;
				return 4;
			}
			req.sacChannelId = chId;
			req.cciInfo[32] = params->cciInfo[32];
		}
	}

	if (iv8) {
		req.hasIv = 1;
		memcpy(req.iv, iv8, 8);
	}
	memcpy(req.optionData, params->optionData, 1024);

	int fd = drvFd();
	int err = SwDrv::drvIoctl(fd, 0xC4B07814u, &req, sizeof(req));
	if (err != 0) {
		if (auxBuf) {
			delete auxBuf;
			params->auxBuffer = NULL;
		}
		return (err == 19) ? 1016 : err;
	}

	*outStreamId = req.streamId;
	*outLifetimeSec = 60u * req.lifetimeMin;

	bool ok = true;
	if (swIsRxInOnly(st)) {
		ok = buf->attachStream(fd, sessionId, req.streamId, 0, 0, streamCb, eventCb, params) != 0;
	} else if (swIsRxOutOnly(st)) {
		ok = buf->attachStream(fd, sessionId, req.streamId, 0, 1, streamCb, eventCb, params) != 0;
	} else if (swIsRxDualBuf(st)) {
		ok = (buf->attachStream(fd, sessionId, req.streamId, 0, 0, streamCb, eventCb, params) != 0) &&
		     (auxBuf->attachStream(fd, sessionId, req.streamId, 1, 1, streamCb, eventCb, params) != 0);
	}
	if (!ok) {
		stopRxStream(sessionId, req.streamId, params);
		return 4;
	}
	return 0;
}

static void swClearRetryFlags(SdiStreamParams *params)
{
	if (params->mainBuffer)
		static_cast<SdiBufferCXD3705 *>(params->mainBuffer)->clearRetryLast();
	if (params->auxBuffer)
		static_cast<SdiBufferCXD3705 *>(params->auxBuffer)->clearRetryLast();
}

static bool swAnyLastPacketSent(SdiStreamParams *params)
{
	bool a = params->mainBuffer && static_cast<SdiBufferCXD3705 *>(params->mainBuffer)->isLastPacketSent();
	bool b = params->auxBuffer && static_cast<SdiBufferCXD3705 *>(params->auxBuffer)->isLastPacketSent();
	return a || b;
}

static bool swDrainOneChunk(SdiBufferCXD3705 *buf)
{
	SdiBufferChunk *list = NULL;
	int count = buf->getReadChunkList(&list);
	if (count == -1)
		return false;
	unsigned int sum = 0;
	for (int i = 0; i < count; ++i)
		sum += list[i].size;
	buf->consume(sum);
	return true;
}

static void swDrainUntilStopped(SdiBufferCXD3705 *pollBuf, SdiBufferCXD3705 *drainBuf)
{
	uint32_t info[2] = { 0, 0 };
	int st = pollBuf->pollStream(info);
	while (st != 1 && st != 3) {
		swDrainOneChunk(drainBuf);
		st = pollBuf->pollStream(info);
		sceKernelDelayThread(200);
	}
	pollBuf->stopStream();
	while (swDrainOneChunk(drainBuf))
		;
}

int SdiDeviceCXD3705::stopTxStream(int sessionId, int streamId, SdiStreamParams *params)
{
	(void)sessionId;
	(void)streamId;
	if (!params)
		return 5;

	SdiBufferCXD3705 *aux = static_cast<SdiBufferCXD3705 *>(params->auxBuffer);
	SdiBufferCXD3705 *mainBuf = static_cast<SdiBufferCXD3705 *>(params->mainBuffer);
	swClearRetryFlags(params);

	if (aux) {
		if (swAnyLastPacketSent(params)) {
			swDrainUntilStopped(aux, mainBuf);
		} else {
			aux->stopStream();
			uint32_t info[2] = { 0, 0 };
			for (int st = aux->pollStream(info); st != 1 && st != 3; st = aux->pollStream(info))
				swDrainOneChunk(mainBuf);
			while (swDrainOneChunk(mainBuf))
				;
		}
	} else if (swAnyLastPacketSent(params)) {
		while (swDrainOneChunk(mainBuf))
			;
		mainBuf->stopStream();
	} else {
		mainBuf->stopStream();
		while (swDrainOneChunk(mainBuf))
			;
	}

	if (aux) {
		delete aux;
		params->auxBuffer = NULL;
	}
	return 0;
}

int SdiDeviceCXD3705::stopRxStream(int sessionId, int streamId, SdiStreamParams *params)
{
	(void)sessionId;
	(void)streamId;
	if (!params)
		return 5;

	SdiBufferCXD3705 *mainBuf = static_cast<SdiBufferCXD3705 *>(params->mainBuffer);
	SdiBufferCXD3705 *aux = static_cast<SdiBufferCXD3705 *>(params->auxBuffer);
	swClearRetryFlags(params);

	if (aux) {
		if (swAnyLastPacketSent(params)) {
			swDrainUntilStopped(mainBuf, aux);
		} else {
			mainBuf->stopStream();
			uint32_t info[2] = { 0, 0 };
			for (int st = mainBuf->pollStream(info); st != 1 && st != 3; st = mainBuf->pollStream(info))
				swDrainOneChunk(aux);
			while (swDrainOneChunk(aux))
				;
		}
	} else if (swAnyLastPacketSent(params)) {
		uint32_t info[2] = { 0, 0 };
		for (int st = 0; st != 1 && st != 3; st = mainBuf->pollStream(info))
			;
		mainBuf->stopStream();
	} else {
		mainBuf->stopStream();
		uint32_t info[2] = { 0, 0 };
		for (int st = 0; st != 1 && st != 3; st = mainBuf->pollStream(info))
			;
	}

	if (aux) {
		delete aux;
		params->auxBuffer = NULL;
	}
	return 0;
}

int SdiDeviceCXD3705::updateStreamPos(int drvFd, int sessionId, uint8_t streamId,
				      uint32_t *posPtr, uint8_t dirFlag)
{
	(void)sessionId;
	if (drvFd < 0)
		return 5;
	SdiStreamMovEndpReq req;
	memset(&req, 0, sizeof(req));
	req.streamId = streamId;
	req.dirFlag = dirFlag;
	req.pos = *posPtr;
	return SwDrv::drvIoctl(drvFd, 0x800C7818u, &req, sizeof(req)) != 0 ? 1 : 0;
}

int SdiDeviceCXD3705::getStreamStatus(int drvFd, int sessionId, uint8_t streamId,
				      uint32_t addrLen[2], uint8_t outCci48[48],
				      int *outState, int *outFlags, uint8_t dirFlag,
				      void **outIvPtr, int timeoutMs)
{
	(void)sessionId;
	if (drvFd < 0)
		return 5;

	SdiStreamSyncReq req;
	memset(&req, 0, sizeof(req));
	req.streamId = streamId;
	req.timeoutMs = timeoutMs;
	req.addr = addrLen[0];
	req.len = addrLen[1];
	req.dirFlag = dirFlag;

	int err = SwDrv::drvIoctl(drvFd, 0xC0507817u, &req, sizeof(req));
	if (err == 0) {
		addrLen[0] = req.addr;
		addrLen[1] = req.len;
		*outFlags = req.flags;
		memcpy(outCci48, req.cciInfo, 48);
		*outState = req.state;
		if (req.state == 1 && outIvPtr) {
			if (!*outIvPtr)
				*outIvPtr = new (std::nothrow) uint8_t[8];
			if (*outIvPtr)
				memcpy(*outIvPtr, req.iv, 8);
		}
	}
	return err;
}

int SdiDeviceCXD3705::stopStreamIoctl(int drvFd, int sessionId, uint8_t streamId,
				      SdiStreamParams *params)
{
	(void)sessionId;
	if (!params || drvFd < 0)
		return 5;
	uint8_t sid = streamId;
	int err = SwDrv::drvIoctl(drvFd, 0xC0017816u, &sid, 1);
	if (err == 0)
		return 0;
	return (err == 11016) ? 9 : 1;
}

int SdiDeviceCXD3705::setLastPacketIoctl(int drvFd, int sessionId, uint8_t streamId)
{
	(void)sessionId;
	if (drvFd < 0)
		return 5;
	uint32_t sid = streamId;
	int err = SwDrv::drvIoctl(drvFd, 0x80047819u, &sid, sizeof(sid));
	if (err == 0 || err == 11015)
		return 0;
	return (err == 11008) ? 9 : 1;
}

int SdiDeviceCXD3705::setCci(uint8_t sessionId, int cci)
{
	switch ((int8_t)cci) {
	case 0: case 2: case 4: case 6: case 8: case 10: case 12:
		break;
	default:
		return 1048;
	}
	if (!isDrvOpen())
		return 13;
	uint8_t req[4] = { sessionId, (uint8_t)cci, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878C4u, req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req[2] == 0)
		return 0;
	if (req[2] == 1)
		return 8;
	if (req[2] == 2)
		return 5;
	return 1;
}

int SdiDeviceCXD3705::getDeviceCert(void *certObj)
{
	int ret;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t len;
		uint8_t data[132];
	} req;

	if (!isDrvOpen())
		return 13;

	req.param = 0;
	req.status = 0;
	req.reserved = 0;
	req.len = 0;
	memset(req.data, 0, sizeof(req.data));

	ret = SwDrv::drvIoctl(drvFd(), 0x400878A9u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	switch (req.status) {
	case 0:
		return static_cast<SwCert *>(certObj)->setRaw(req.data,
							      swDrvDevToHost32(req.len));
	case 27:
		return 1005;
	default:
		return 1;
	}
}

int SdiDeviceCXD3705::getCkcInfo(void *outNonce8, bool *outFlag, uint8_t *outA,
				 uint8_t *outB, uint8_t sessionId)
{
	if (!outNonce8)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint8_t nonce[8];
		uint8_t valA;
		uint8_t valB;
		uint8_t flag;
		uint8_t tailReserved;
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;

	if (SwDrv::drvIoctl(drvFd(), 0xC00878C2u, &req, sizeof(req)) != 0)
		return 1;
	if (req.status == 0) {
		memcpy(outNonce8, req.nonce, 8);
		*outFlag = (req.flag != 0);
		*outA = req.valA;
		*outB = req.valB;
		return 0;
	}
	return (req.status == 2) ? 5 : 1;
}

int SdiDeviceCXD3705::checkCkc(uint8_t *outOk, uint8_t sessionId, int mode)
{
	uint8_t req[8] = { sessionId, 0, 0, 0, (uint8_t)mode, 0, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D6u, req, sizeof(req));
	if (ret != 0)
		return ret;
	*outOk = 0;
	if (req[2] == 0) {
		*outOk = 1;
		return 0;
	}
	return (req[2] == 2) ? 5 : 1;
}

int SdiDeviceCXD3705::checkSessionRevoked(uint8_t *outOk, uint8_t sessionId)
{
	uint8_t req[4] = { sessionId, 0, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878D7u, req, sizeof(req));
	if (ret != 0)
		return ret;
	*outOk = 0;
	if (req[2] == 0) {
		*outOk = 1;
		return 0;
	}
	if (req[2] == 1)
		return 1506;
	if (req[2] == 2)
		return 5;
	return 1;
}

int SdiDeviceCXD3705::getKeyLifetime(uint8_t sessionId, uint32_t *outSec)
{
	uint8_t req[4] = { sessionId, 0, 0, 0 };
	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878DAu, req, sizeof(req));
	if (ret == 0) {
		if (req[1] == 0)
			*outSec = 60u * req[2];
		else if (req[1] == 2)
			ret = 12;
		else
			ret = 1;
	}
	return ret;
}

int SdiDeviceCXD3705::isMediaFormatSupported(unsigned int mediaFmt)
{
	return (mediaFmt < 2u) ? 0 : 7;
}

int SdiDeviceCXD3705::getStreamIv(void *outIv8, int unusedArg, SdiBufferCXD3705 *buf)
{
	(void)unusedArg;
	if (!outIv8 || !buf)
		return 5;
	return buf->getLastIv(outIv8);
}

int SdiDeviceCXD3705::setOptionData(size_t len, const void *data)
{
	int ret;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint32_t len;
		uint8_t data[256];
	} req;

	if (len == 0 || data == NULL || len > 256)
		return 5;

	memset(&req, 0, sizeof(req));
	req.len = swDrvHostToDev32(len);
	memcpy(req.data, data, len);

	ret = SwDrv::drvIoctl(drvFd(), 0xC00878C5u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	switch (req.status) {
	case 0:
		return 0;
	case 2:
		return 5;
	default:
		return 1;
	}
}

int SdiDeviceCXD3705::setMoveMode(int mode)
{
	uint8_t req[8] = { 0, 0, 0, 0, (uint8_t)mode, 0, 0, 0 };
	if (SwDrv::drvIoctl(drvFd(), 0xC00878C6u, req, sizeof(req)) != 0)
		return 11021;
	if (req[2] == 0)
		return 0;
	return (req[2] == 25) ? 1020 : 1;
}

int SdiDeviceCXD3705::computeMoveAuth(void *outMac20, uint32_t sessionId, const void *nonce8)
{
	if (!outMac20 || !nonce8)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint8_t nonce[8];
		uint8_t mac[20];
	} req;
	memset(&req, 0, sizeof(req));
	req.sessionId = sessionId;
	memcpy(req.nonce, nonce8, 8);

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878B4u, &req, sizeof(req));
	if (ret != 0)
		return ret;
	if (req.status == 0) {
		memcpy(outMac20, req.mac, 20);
		return 0;
	}
	return (req.status == 2) ? 5 : 1;
}

int SdiDeviceCXD3705::getDeviceId(uint8_t *outValid, uint8_t *outFlag, void *outId5)
{
	if (!outId5)
		return 5;

	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint8_t flags;
		uint8_t flagsReserved[3];
		uint8_t devId[12];
	} req;
	memset(&req, 0, sizeof(req));

	int ret = SwDrv::drvIoctl(drvFd(), 0xC00878DBu, &req, sizeof(req));
	if (ret == 0) {
		if (req.status == 27)
			return 1508;
		if (req.status != 0)
			return 1;
		if (req.flags & 1) {
			*outValid = 1;
			memcpy(outId5, req.devId, 5);
		} else {
			*outValid = 0;
		}
		*outFlag = (req.flags & 2) ? 1 : 0;
	}
	return ret;
}

int SdiDeviceCXD3705::getCertExpire(uint32_t *outExpire)
{
	int ret;
	struct {
		uint8_t sessionId;
		uint8_t param;
		uint8_t status;
		uint8_t reserved;
		uint8_t flags;
		uint8_t flagsReserved[11];
		uint32_t expire;
	} req;

	memset(&req, 0, sizeof(req));
	ret = SwDrv::drvIoctl(drvFd(), 0xC00878DBu, &req, sizeof(req));
	if (ret == 0) {
		*outExpire = swDrvDevToHost32(req.expire);
		switch (req.status) {
		case 0:
			if ((req.flags & 1) == 0)
				ret = 100;
			break;
		case 27:
			ret = 1005;
			break;
		default:
			ret = 1;
			break;
		}
	}
	return ret;
}
