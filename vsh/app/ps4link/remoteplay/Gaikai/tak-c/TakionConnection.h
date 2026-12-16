#ifndef GAIKAI_TAKC_TAKION_CONNECTION_H
#define GAIKAI_TAKC_TAKION_CONNECTION_H

#include "CongestionControl.h"
#include "CriticalSection.h"
#include "GaikaiEvent.h"
#include "GaikaiQueue.h"
#include "GaikaiSocket.h"
#include "GaikaiTimer.h"
#include "IpAddress.h"
#include "PacketCodec.h"
#include "ReliableSocket.h"
#include "SctpTransport.h"
#include "SocketTransport.h"
#include "TakionClock.h"
#include "Thread.h"
#include "takion.pb.h"

#include <stddef.h>
#include <stdint.h>
#include <string>

class Crypt;
class SctpSocket;
class TrpSocket;

struct TakionTextMessage {
	TakionTextMessage() : text() {}
	~TakionTextMessage() {}

	std::string text;
};

struct TakionMessagePacket {
	enum PacketType {
		TYPE_CONTROL = 0,
		TYPE_AUDIO = 1,
		TYPE_VIDEO_FEC = 2,
		TYPE_VIDEO = 3,
		TYPE_TEXT = 4,
		TYPE_CONGESTION = 5,
		TYPE_AUDIO_FEC = 6,
		TYPE_RUMBLE = 7,
		TYPE_SENKUSHA = 8,
		TYPE_LED = 9,
		TYPE_NONE = 15
	};

	TakionMessagePacket()
		: type(TYPE_NONE),
		  controlMsg(),
		  videoHeader(0),
		  audioHeader(0),
		  textMessage(),
		  rumbleFeedback(0),
		  ledFeedback(0),
		  payload(0),
		  payloadSize(0)
	{
	}

	~TakionMessagePacket()
	{
	}

	void release()
	{
		if (videoHeader != 0)
			delete videoHeader;
		videoHeader = 0;
		if (audioHeader != 0)
			delete audioHeader;
		audioHeader = 0;
		if (rumbleFeedback != 0)
			delete rumbleFeedback;
		rumbleFeedback = 0;
		if (ledFeedback != 0)
			delete ledFeedback;
		ledFeedback = 0;
		delete[] static_cast<uint8_t *>(payload);
		payload = 0;
	}

	int type;
	GK::takion::proto::TakionMessage controlMsg;
	VideoPacketHeader *videoHeader;
	AudioPacketHeader *audioHeader;
	TakionTextMessage textMessage;
	CongestionPacket congestion;
	RumbleFeedbackBase *rumbleFeedback;
	LedFeedbackV6 *ledFeedback;
	void *payload;
	size_t payloadSize;
};

typedef void (*TakionLogCallback)(int level, const std::string &msg);
typedef void (*TakionErrorCallback)(void *userData, const std::string &err);
typedef void (*TakionGmacErrorCallback)(void *userData, uint32_t mismatchCount);

class TakionConnection : public SctpPacketSender {
public:
	TakionConnection(const std::string &remoteHost, uint16_t remotePort, uint8_t sctpPort, uint32_t muxId, TrpSocket *parentTrp);
	TakionConnection(ReliableSocket *sctpSocket, PacketSender *sender, TakionConnection *listener, ReliableSocket *trpSocket);
	virtual ~TakionConnection();

	virtual void sendSctpPacket(int *outResult, const NetBuffer &buf, const IpAddress &dstIp, uint16_t dstPort, int flags);
	virtual uint16_t getDestPort();

	virtual int connect(const std::string &sessionKey, const std::string &launchSpec, const std::string &encryptedKey,
		uint16_t localPort, void *ecdhData, GK::takion::proto::EventCode *outEventCode, bool useTrp,
		TakionErrorCallback recvErrorCb, void *userData, TakionErrorCallback sendErrorCb, TakionGmacErrorCallback gmacErrorCb);
	virtual bool listen();
	virtual void close();
	virtual int send(const TakionMessagePacket &pkt);
	virtual bool receive(TakionMessagePacket *outPkt, int timeoutMs)
	{
		TakionMessagePacket *pkt = 0;
		if (m_recvQueue.pop(&pkt, timeoutMs)) {
			*outPkt = *pkt;
			delete pkt;
			return true;
		}
		return false;
	}
	virtual void onConnected();
	virtual void onPacketReceived(const TakionMessagePacket &pkt, const IpAddress &srcIp, uint16_t srcPort, TakionConnection *conn);
	virtual bool decodePacket(uint8_t *data, int len, TakionMessagePacket *outPkt);
	virtual void onDecodeError(const IpAddress &srcIp, uint16_t srcPort, int flags);
	virtual void onAccept(ReliableSocket *sock, const IpAddress &ip, uint16_t port);
	virtual void recvThreadLoop();

	static bool initSctp(uint16_t port);
	static bool finishSctp();
	static void defaultLogCallback(int level, const std::string &msg);
	static void logFormatted(TakionLogCallback cb, int level, const char *fmt, ...);

	void setLogCallback(TakionLogCallback cb) { m_logCallback = cb; }
	void setStarted(bool started) { m_gracefulShutdown = started; }
	bool setProtoVersion(uint32_t version);
	void setMaxPacketSize(uint16_t mtu);
	void acceptSockets();
	void attachAcceptedSockets(ReliableSocket *sctpSocket, PacketSender *sender, TakionConnection *listener, ReliableSocket *trpSocket);
	std::string getHostName();
	bool setSendCrypt(Crypt *crypt);
	bool setRecvCrypt(Crypt *crypt);
	Crypt *getSendCrypt() const;
	Crypt *getRecvCrypt() const;
	bool compareTags(uint8_t *data, int len, Crypt *crypt);
	uint32_t getGmacMismatchCount() const;
	void addGmacMismatchCount(uint32_t delta);
	void setAudioGmacCallback(void *userData, TakionGmacErrorCallback cb);
	void addRecvBytes(uint64_t bytes);
	uint32_t resetAndGetRecvBytes();
	bool isMuxed() const;

	PacketCodec *getCodec()
	{
		AutoLock lock(&m_codecLock);
		return m_codec;
	}
	uint16_t getHeaderOverhead() const { return m_sendHeaderOverhead; }

protected:
	void congestionThreadLoop();
	static void *recvThreadEntry(void *arg);
	static void *congestionThreadEntry(void *arg);
	static void reliableRecvCallback(ReliableSocket *sock, const IpAddress &ip, uint16_t port, void *data, size_t len, const ReliableRecvInfo &info, int flags, void *userData);
	static void reliableAcceptCallback(ReliableSocket *sock, const IpAddress &ip, uint16_t port, void *userData, int flags);
	static bool calculateGmacHelper(Crypt *crypt, const void *data, size_t len, uint64_t keyPos, uint8_t *outGmac, const uint8_t *expectedGmac, int *outCmpResult);
	void onReliablePacket(const uint8_t *data, int len, const IpAddress &ip, uint16_t port);

	std::string m_localHost;
	std::string m_remoteHost;
	uint16_t m_remotePort;
	uint32_t m_muxId;
	uint16_t m_sctpPort;
	uint16_t m_destPort;
	uint16_t m_sendHeaderOverhead;
	uint16_t m_recvHeaderOverhead;
	uint16_t m_mtu;
	GaikaiSocket *m_udpSocket;
	ReliableSocket *m_sctpSocket;
	PacketSender *m_sender;
	PacketReceiver *m_receiver;
	GaikaiThread m_recvThread;
	GaikaiQueue<TakionMessagePacket *> m_recvQueue;
	bool m_running;
	bool m_isServer;
	bool m_gracefulShutdown;
	TakionClock m_clock1;
	TakionClock m_clock2;
	CongestionControl m_congestionControl;
	bool m_ccRunning;
	GaikaiThread m_ccThread;
	GaikaiEvent m_ccEvent;
	uint32_t m_ccIntervalMs;
	TakionLogCallback m_logCallback;
	PacketCodec *m_codec;
	uint32_t m_protoVersion;
	CriticalSection m_codecLock;
	bool m_recvLoopActive;
	ReliableSocket *m_trpSocket;
	bool m_useTrp;
	bool m_trpConnected;
	bool m_trpAuthenticated;
	TakionErrorCallback m_recvErrorCallback;
	void *m_callbackUserData;
	uint64_t m_bytesSent;
	uint64_t m_bytesReceivedTotal;
	uint64_t m_bytesReceivedWindow;
	TakionErrorCallback m_sendErrorCallback;
	GaikaiStopwatch m_stopwatch;
	bool m_encryptEnabled;
	bool m_sendGmacEnabled;
	Crypt *m_sendCrypt;
	Crypt *m_recvCrypt;
	bool m_recvGmacEnabled;
	TakionGmacErrorCallback m_gmacErrorCallback;
	uint32_t m_gmacMismatchCount;
	void *m_audioGmacUserData;
	TakionGmacErrorCallback m_audioGmacErrorCallback;
	uint16_t m_reservedPort1;
	uint16_t m_reservedPort2;
};

#endif
