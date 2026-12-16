#ifndef GAIKAI_TAKC_TRP_SOCKET_H
#define GAIKAI_TAKC_TRP_SOCKET_H

#include "CriticalSection.h"
#include "GaikaiCondition.h"
#include "GaikaiTimer.h"
#include "IpAddress.h"
#include "ReliableSocket.h"
#include "SctpTransport.h"
#include "Thread.h"

#include <stddef.h>
#include <stdint.h>
#include <vector>

struct TrpRecvChunk {
	uint32_t tsn;
	uint32_t chunkLen;
	uint32_t payloadLen;
	uint8_t *data;
};

struct TrpSendChunk {
	uint32_t tsn;
	uint32_t totalLen;
	uint32_t payloadLen;
	uint32_t acked;
	uint32_t sentAtTsn;
	uint32_t sendCount;
	uint32_t totalWaitMs;
	GaikaiStopwatch *timer;
	uint8_t *data;
};

struct TrpGapAckBlock {
	uint16_t start;
	uint16_t end;
};

class TrpSocket : public ReliableSocket {
public:
	TrpSocket(uint32_t mtu, uint32_t recvBufSize, uint32_t sendBufSize);
	TrpSocket(TrpSocket *parent, const uint8_t *cookieData, const IpAddress &remoteIp, bool startThread);
	virtual ~TrpSocket();

	virtual int connect(const IpAddress &ip, uint16_t port, uint16_t localPort, uint16_t udpEncapPort, ReliableRecvCallback recvCb, void *userData);
	virtual int listen(const IpAddress &ip, uint16_t port, int backlog, ReliableAcceptCallback acceptCb, ReliableRecvCallback recvCb, void *userData);
	virtual int send(const void *data, size_t len, uint16_t streamId, bool unordered);
	virtual int close();
	virtual int shutdown();
	virtual bool setMtu(uint32_t mtu);
	virtual const IpAddress &getRemoteIp() const { return m_remoteIp; }
	virtual void receivePacket(const void *data, size_t len, const IpAddress &ip, uint16_t port);
	virtual void setCallbacks(void *sender, void *unused);
	virtual void getName(char *outBuf);

private:
	void sendRawTo(void *data, size_t len, const IpAddress &ip, uint16_t port);
	void sendRaw(void *data, size_t len);
	int sendData(const char *data, size_t len, uint16_t streamId);
	void handleDataChunk(uint8_t *chunk);
	void retransmitChunk(TrpSendChunk *chunk, int index);
	void handleSackChunk(uint8_t *chunk);
	void handleCookieEcho(uint8_t *chunk, const IpAddress &ip, uint16_t port);
	void handleServerPacket(uint8_t *pkt, size_t len, const IpAddress &ip, uint16_t port);
	void processPacket(uint8_t *pkt, size_t len, const IpAddress &ip, uint16_t port);
	void closeInternal();
	static void *retransmitThreadProc(void *arg);

	uint16_t m_remotePort;
	IpAddress m_remoteIp;
	ReliableAcceptCallback m_acceptCb;
	ReliableRecvCallback m_recvCb;
	void *m_userData;
	SctpPacketSender *m_packetSender;
	GaikaiThread m_retransmitThread;
	CriticalSection m_condLock;
	GaikaiCondition m_cond;
	int m_condFlag;
	int m_listenTimeout;
	CriticalSection m_stateLock;
	std::vector<TrpSocket *> m_clients;
	TrpSocket *m_parent;
	uint8_t m_cookie[32];
	uint32_t m_cookieSecret;
	uint32_t m_remoteTag;
	uint32_t m_localTag;
	int m_state;
	int m_srtt;
	int m_rttvar;
	int m_rto;
	int m_peerRwnd;
	uint32_t m_nextSendTsn;
	uint32_t m_lastSentTsn;
	uint32_t m_cumRecvTsn;
	uint32_t m_lastAckTsn;
	GaikaiStopwatch *m_ackTimer;
	uint32_t m_maxInStreams;
	uint32_t m_maxOutStreams;
	uint32_t m_mtu;
	uint32_t m_badLenCount;
	uint32_t m_unknownChunkCount;
	uint32_t m_badIpCount;
	uint32_t m_badStateCount;
	uint32_t m_badInitCount;
	uint32_t m_badCookieCount;
	uint32_t m_droppedCount;
	uint32_t m_badTagCount;
	uint32_t m_recvBufSize;
	CriticalSection m_recvLock;
	std::vector<TrpRecvChunk *> m_recvQueue;
	uint32_t m_sendBufSize;
	CriticalSection m_sendLock;
	std::vector<TrpSendChunk *> m_sendQueue;
	char m_name[20];
	bool m_closed;
};

#endif
