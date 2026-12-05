/*
 * SceCompanionDialogPlugin: RemotePlay device registration protocol,
 * SceRemotePlaySaSocket, and AES-128-CFB / HMAC-SHA256 cipher.
 */
#ifndef COMPANION_REMOTEPLAY_REGIST_H
#define COMPANION_REMOTEPLAY_REGIST_H

#include <scetypes.h>
#include "remoteplay_db.h"

struct RemotePlaySocket {
	SceInt32 handle;
};

struct RemotePlaySession {
	RemotePlaySocket sock;
	uint8_t clientMode;
	uint8_t aborted;
	uint8_t pad[2];
};

struct NetSockAddrIn {
	uint8_t sin_len;
	uint8_t sin_family;
	SceUInt16 sin_port;
	SceUInt32 sin_addr;
	uint8_t sin_zero[8];
};

struct ClientProfile {
	uint8_t localDeviceId[16];
	uint8_t localMac[6];
	uint8_t pad[2];
	const char *clientType;
	uint8_t clientMode;
	uint8_t version;
	uint8_t flags;
	uint8_t padEnd;
};

class RemotePlayCipherBackend {
public:
	RemotePlayCipherBackend();
	virtual ~RemotePlayCipherBackend();

	void CryptCfb(const uint8_t *inBuf, uint8_t *outBuf, SceInt32 length,
		const uint8_t *key, uint8_t *iv, SceInt32 *ivOffset, SceInt32 encrypt);
	void EncryptInPlace(SceInt32 mode, uint8_t *buf, SceInt32 length,
		const uint8_t *key, const uint8_t *iv);
	void DecryptInPlace(SceInt32 mode, uint8_t *buf, SceInt32 length,
		const uint8_t *key, const uint8_t *iv);
	void SeedRng();
	SceInt32 NextRandom();
};

class RemotePlayCipher {
public:
	RemotePlayCipher();
	virtual ~RemotePlayCipher();

	SceInt32 DeriveIv(uint8_t *outIv, const uint8_t *key, SceInt32 keyLen,
		const uint8_t *seed, SceSize seedLen, SceUInt64 counter);
	void Encrypt(SceInt32 mode, uint8_t *buf, SceInt32 length,
		const uint8_t *key, const uint8_t *seed, SceUInt64 *counter);
	void Decrypt(SceInt32 mode, uint8_t *buf, SceInt32 length,
		const uint8_t *key, const uint8_t *seed, SceUInt64 *counter);
	void SeedRng();
	SceInt32 NextRandom();

private:
	RemotePlayCipherBackend *m_backend;
};

SceInt32 RemotePlayNetInit();
void RemotePlayNetTerm();
SceInt32 RemotePlayNetCheckCallback();
void RemotePlayNetSetKeepAlive(SceInt32 disableFlag);
void RemotePlayNetAbortGlobal();
SceInt32 RemotePlayGetClientName(char *buf, SceSize bufSize);

SceInt32 FillClientProfile(ClientProfile *profile, SceInt32 clientMode);
void CryptoSessionInit(SceUInt32 pin);
void CryptoFillRandomAscii(uint8_t *buf, SceSize len);
void CryptoEncryptPayload(uint8_t *buf, SceInt32 len, uint8_t *outIv, SceInt32 ivLen);
void CryptoDecryptPayload(uint8_t *buf, SceInt32 len);
void CryptoSessionTerm();

SceInt32 SocketOpen(RemotePlaySocket *sock, SceInt32 protoMode);
SceInt32 SocketClose(RemotePlaySocket *sock);
SceInt32 SocketAbort(RemotePlaySocket *sock);
SceInt32 SocketConnect(RemotePlaySocket *sock, const NetSockAddrIn *addr, SceUInt32 addrLen);
SceInt32 SocketSend(RemotePlaySocket *sock, const void *buf, SceUInt32 len, SceInt32 *outSent);
SceInt32 SocketSendTo(RemotePlaySocket *sock, const void *buf, SceUInt32 len,
	SceInt32 *outSent, const NetSockAddrIn *to, SceUInt32 toLen);
SceInt32 SocketRecv(RemotePlaySocket *sock, void *buf, SceUInt32 len, SceInt32 *outRecv);
SceInt32 SocketRecvFrom(RemotePlaySocket *sock, void *buf, SceUInt32 len,
	SceInt32 *outRecv, NetSockAddrIn *from, SceUInt32 *fromLen);
SceInt32 SocketSetSendTimeout(RemotePlaySocket *sock, SceInt32 seconds);
SceInt32 SocketSetRecvTimeout(RemotePlaySocket *sock, SceInt32 seconds);
SceInt32 GetLocalInterfaceAddresses(SceInt32 *inOutCount, SceUInt32 *outIp, SceUInt32 *outMask);
void GetLocalMacAddress(uint8_t *outMac);
void GetLocalDeviceId(uint8_t *outId);

SceInt32 RemotePlaySessionInit(RemotePlaySession *session, uint8_t clientMode);
SceInt32 RemotePlaySessionRegister(RemotePlaySession *session, SceUInt32 pin,
	RemotePlayRecord *outRecord, uint8_t *outMac);
SceInt32 RemotePlaySessionAbort(RemotePlaySession *session);
void RemotePlaySessionTerm(RemotePlaySession *session);

#endif /* COMPANION_REMOTEPLAY_REGIST_H */
