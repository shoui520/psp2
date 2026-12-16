#include "TakionConnection.h"

#include "ByteOrder.h"
#include "Crypt.h"
#include "SctpSocket.h"
#include "TrpSocket.h"

#include <kernel/threadmgr.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sstream>
#include <usrsctp.h>

static const uint16_t kControlStreamMap[16] = {
	1, 1, 3, 1, 2, 2, 4, 5,
	1, 6, 9, 7, 8, 9, 9, 10
};

static const char *const kLogLevelNames[5] = {
	"Error",
	"Warn",
	"Info",
	"Debug",
	"Trace"
};

static uint32_t s_defaultQueueSize = 500;
static uint32_t s_sctpRefCount = 0;
static CriticalSection s_sctpLock;
static const char *s_packetTypeNames = "Control\0FeedbackHistory\0Video\0\0\0Audio\0\0\0Handshake\0\0\0Congestion\0\0";

static void configureUsrsctpSysctls()
{
	usrsctp_sysctl_set_sctp_use_cwnd_based_maxburst(600);
	usrsctp_sysctl_set_sctp_asconf_auth_nochk(50);
	usrsctp_sysctl_set_sctp_auth_disable(450);
	usrsctp_sysctl_set_sctp_nat_friendly(3000);
	usrsctp_sysctl_set_sctp_mbuf_threshold_count(5);
	usrsctp_sysctl_set_sctp_do_drain(20);
	usrsctp_sysctl_set_sctp_hb_maxburst(20);
	usrsctp_sysctl_set_sctp_enable_sack_immediately(30);
	usrsctp_sysctl_set_sctp_cmt_use_dac(1200);
	usrsctp_sysctl_set_sctp_assoc_rtx_max_default(50);
	usrsctp_sysctl_set_sctp_cmt_use_dac(5);
	usrsctp_sysctl_set_sctp_min_residual(18);
}

TakionConnection::TakionConnection(const std::string &remoteHost, uint16_t remotePort, uint8_t sctpPort, uint32_t muxId, TrpSocket *parentTrp)
	: m_localHost(),
	  m_remoteHost(remoteHost),
	  m_remotePort(remotePort),
	  m_muxId(muxId),
	  m_sctpPort(sctpPort),
	  m_destPort(0),
	  m_sendHeaderOverhead(0),
	  m_recvHeaderOverhead(0),
	  m_mtu(0),
	  m_udpSocket(0),
	  m_sctpSocket(0),
	  m_sender(0),
	  m_receiver(0),
	  m_recvThread("takc-Receiver", 0, 0, 0x8000),
	  m_recvQueue(s_defaultQueueSize),
	  m_running(false),
	  m_isServer(false),
	  m_gracefulShutdown(false),
	  m_clock1(),
	  m_clock2(),
	  m_congestionControl(),
	  m_ccRunning(false),
	  m_ccThread("takc-CongestionControl", 0, 0, 0x8000),
	  m_ccEvent(false, 0),
	  m_ccIntervalMs(200),
	  m_logCallback(&TakionConnection::defaultLogCallback),
	  m_codec(0),
	  m_protoVersion(0),
	  m_codecLock(),
	  m_recvLoopActive(false),
	  m_trpSocket(0),
	  m_useTrp(false),
	  m_trpConnected(false),
	  m_trpAuthenticated(false),
	  m_recvErrorCallback(0),
	  m_callbackUserData(0),
	  m_bytesSent(0),
	  m_bytesReceivedTotal(0),
	  m_bytesReceivedWindow(0),
	  m_sendErrorCallback(0),
	  m_stopwatch(GaikaiTimer::UNIT_SECONDS),
	  m_encryptEnabled(false),
	  m_sendGmacEnabled(false),
	  m_sendCrypt(0),
	  m_recvCrypt(0),
	  m_recvGmacEnabled(false),
	  m_gmacErrorCallback(0),
	  m_gmacMismatchCount(0),
	  m_audioGmacUserData(0),
	  m_audioGmacErrorCallback(0),
	  m_reservedPort1(0),
	  m_reservedPort2(0)
{
	m_udpSocket = GaikaiSocket::create();
	m_udpSocket->setDontFragment(true);
	m_sctpSocket = new SctpSocket();
	if (parentTrp != 0) {
		IpAddress emptyIp;
		m_trpSocket = new TrpSocket(parentTrp, 0, emptyIp, false);
	} else {
		m_trpSocket = new TrpSocket(576, 102400, 102400);
	}
}

TakionConnection::TakionConnection(ReliableSocket *sctpSocket, PacketSender *sender, TakionConnection *listener, ReliableSocket *trpSocket)
	: m_localHost(),
	  m_remoteHost(),
	  m_remotePort(0),
	  m_muxId(0),
	  m_sctpPort(0),
	  m_destPort(gk_hton16(2)),
	  m_sendHeaderOverhead(listener != 0 ? listener->m_sendHeaderOverhead : 0),
	  m_recvHeaderOverhead(listener != 0 ? listener->m_recvHeaderOverhead : 0),
	  m_mtu(listener != 0 ? listener->m_mtu : 0),
	  m_udpSocket(0),
	  m_sctpSocket(sctpSocket),
	  m_sender(sender),
	  m_receiver(0),
	  m_recvThread("takc-Receiver", 0, 0, 0x8000),
	  m_recvQueue(s_defaultQueueSize),
	  m_running(false),
	  m_isServer(false),
	  m_gracefulShutdown(false),
	  m_clock1(),
	  m_clock2(),
	  m_congestionControl(),
	  m_ccRunning(false),
	  m_ccThread("takc-CongestionControl", 0, 0, 0x8000),
	  m_ccEvent(false, 0),
	  m_ccIntervalMs(200),
	  m_logCallback(&TakionConnection::defaultLogCallback),
	  m_codec(0),
	  m_protoVersion(0),
	  m_codecLock(),
	  m_recvLoopActive(false),
	  m_trpSocket(0),
	  m_useTrp(false),
	  m_trpConnected(false),
	  m_trpAuthenticated(false),
	  m_recvErrorCallback(0),
	  m_callbackUserData(0),
	  m_bytesSent(0),
	  m_bytesReceivedTotal(0),
	  m_bytesReceivedWindow(0),
	  m_sendErrorCallback(0),
	  m_stopwatch(GaikaiTimer::UNIT_SECONDS),
	  m_encryptEnabled(false),
	  m_sendGmacEnabled(false),
	  m_sendCrypt(0),
	  m_recvCrypt(0),
	  m_recvGmacEnabled(false),
	  m_gmacErrorCallback(0),
	  m_gmacMismatchCount(0),
	  m_audioGmacUserData(0),
	  m_audioGmacErrorCallback(0),
	  m_reservedPort1(0),
	  m_reservedPort2(0)
{
	if (m_sctpSocket != 0) {
		if (m_sender != 0) {
			uint16_t ipHdr = (m_sctpSocket->getRemoteIp().getFamily() != 0) ? 20 : 40;
			m_sendHeaderOverhead = static_cast<uint16_t>(ipHdr + m_sender->getHeaderSize() + 8);
		}
		if (listener != 0 && listener->m_receiver != 0) {
			uint16_t ipHdr = (m_sctpSocket->getRemoteIp().getFamily() != 0) ? 20 : 40;
			m_recvHeaderOverhead = static_cast<uint16_t>(ipHdr + listener->m_receiver->getHeaderSize() + 8);
		}
	}
	if (trpSocket != 0) {
		m_trpSocket = trpSocket;
		if (m_sender != 0) {
			uint16_t ipHdr = (m_trpSocket->getRemoteIp().getFamily() != 0) ? 20 : 40;
			m_sendHeaderOverhead = static_cast<uint16_t>(ipHdr + m_sender->getHeaderSize() + 8);
		}
		if (listener != 0 && listener->m_receiver != 0) {
			uint16_t ipHdr = (m_trpSocket->getRemoteIp().getFamily() != 0) ? 20 : 40;
			m_recvHeaderOverhead = static_cast<uint16_t>(ipHdr + listener->m_receiver->getHeaderSize() + 8);
		}
	}
}

bool TakionConnection::finishSctp()
{
	AutoLock lock(&s_sctpLock);
	if (--s_sctpRefCount != 0)
		return false;
	while (usrsctp_finish() != 0)
		sceKernelDelayThread(1000);
	return true;
}

void TakionConnection::close()
{
	bool ownsSctp = (m_sctpSocket != 0 && m_udpSocket != 0);
	if (m_running) {
		m_ccRunning = false;
		m_ccEvent.set();
		if (m_sctpSocket != 0) {
			if (!m_isServer && m_gracefulShutdown)
				m_sctpSocket->shutdown();
			m_sctpSocket->close();
			if (ownsSctp) {
				if (!finishSctp()) {
					sceKernelDelayThread(100000);
					sctpTransportRemoveSender(this);
				}
			}
		}
		if (m_trpSocket != 0)
			m_trpSocket->close();
		m_running = false;
		m_recvThread.join();
		m_recvQueue.close();
		m_ccThread.join();
		if (m_udpSocket != 0)
			m_udpSocket->close();
	}

	while (!m_recvQueue.empty()) {
		TakionMessagePacket *pkt = 0;
		if (m_recvQueue.pop(&pkt, 0) && pkt != 0) {
			pkt->release();
			delete pkt;
		}
	}
}

TakionConnection::~TakionConnection()
{
	close();
	if (m_receiver != 0)
		delete m_receiver;
	m_receiver = 0;
	if (m_sender != 0)
		delete m_sender;
	m_sender = 0;
	if (m_codec != 0)
		delete m_codec;
	m_codec = 0;
	if (m_sctpSocket != 0)
		delete m_sctpSocket;
	m_sctpSocket = 0;
	if (m_udpSocket != 0) {
		delete m_udpSocket;
		m_udpSocket = 0;
	}
	if (m_trpSocket != 0) {
		delete m_trpSocket;
		m_trpSocket = 0;
	}
}

bool TakionConnection::initSctp(uint16_t port)
{
	AutoLock lock(&s_sctpLock);
	if (s_sctpRefCount++ != 0)
		return false;
	usrsctp_init(port, 0);
	configureUsrsctpSysctls();
	return true;
}

int TakionConnection::connect(const std::string &sessionKey, const std::string &launchSpec, const std::string &encryptedKey,
	uint16_t localPort, void *ecdhData, GK::takion::proto::EventCode *outEventCode, bool useTrp,
	TakionErrorCallback recvErrorCb, void *userData, TakionErrorCallback sendErrorCb, TakionGmacErrorCallback gmacErrorCb)
{
	m_useTrp = useTrp;
	if (useTrp) {
		if (m_sctpSocket != 0)
			delete m_sctpSocket;
		m_sctpSocket = 0;
	}

	if (m_muxId != 0)
		m_sender = new MuxSocketSender(m_udpSocket, m_muxId);
	else
		m_sender = new ConnectedSocketSender(m_udpSocket);

	m_receiver = new SocketReceiver(m_udpSocket);
	m_udpSocket->m_localPort = localPort;

	if (m_udpSocket->connect(m_remoteHost, m_remotePort, 1, 0) != 0)
		return 1;

	m_udpSocket->setReceiveBufferSize(102400);

	if (!m_useTrp) {
		uint16_t boundPort = m_udpSocket->getLocalPort();
		initSctp(boundPort);
	}

	IpAddress remoteIp;
	IpAddress localIp;
	m_udpSocket->getRemoteIp(remoteIp);
	m_udpSocket->getLocalIp(localIp);

	uint16_t ipHdr = (remoteIp.getFamily() != 0) ? 20 : 40;
	m_sendHeaderOverhead = static_cast<uint16_t>(ipHdr + m_sender->getHeaderSize() + 8);

	ipHdr = (remoteIp.getFamily() != 0) ? 20 : 40;
	m_recvHeaderOverhead = static_cast<uint16_t>(ipHdr + m_receiver->getHeaderSize() + 8);

	if (!m_useTrp) {
		sctpTransportInit(localIp);
		if (!sctpTransportAddPeerSender(this, remoteIp, m_remotePort)) {
			close();
			return 3;
		}
	}

	m_recvErrorCallback = recvErrorCb;
	m_callbackUserData = userData;
	m_sendErrorCallback = sendErrorCb;
	m_gmacErrorCallback = gmacErrorCb;

	m_running = true;
	m_recvThread.start(&TakionConnection::recvThreadEntry, this);

	if (m_useTrp) {
		m_trpSocket->getName(const_cast<char *>("trp-client"));
		m_trpSocket->setCallbacks(this, 0);
		uint16_t trpMtu = (m_mtu > m_sendHeaderOverhead) ? static_cast<uint16_t>(m_mtu - m_sendHeaderOverhead) : 0;
		m_trpSocket->setMtu(trpMtu);
		if (m_trpSocket->connect(remoteIp, m_remotePort, 2, m_sctpPort, &TakionConnection::reliableRecvCallback, this) != 0) {
			close();
			return 1;
		}
	} else {
		if (m_sctpSocket->connect(remoteIp, m_sctpPort, 2, m_remotePort, &TakionConnection::reliableRecvCallback, this) != 0) {
			close();
			return 1;
		}
		uint16_t sctpMtu = (m_mtu > m_sendHeaderOverhead) ? static_cast<uint16_t>(m_mtu - m_sendHeaderOverhead) : 0;
		m_sctpSocket->setMtu(sctpMtu);
	}

	TakionMessagePacket bigPkt;
	bigPkt.type = TakionMessagePacket::TYPE_CONTROL;
	bigPkt.controlMsg.set_type(GK::takion::proto::TakionMessage::BIG);
	GK::takion::proto::BigPayload *big = bigPkt.controlMsg.mutable_bigpayload();
	big->set_clientversion(m_codec->getVersion());
	big->set_sessionkey(sessionKey);
	big->set_launchspec(launchSpec);
	big->set_encryptedkey(encryptedKey);
	if (ecdhData != 0) {
		const char *ecdhBytes = static_cast<const char *>(ecdhData);
		big->set_ecdhpubkey(ecdhBytes, 65);
		big->set_ecdhsig(ecdhBytes + 65, 32);
	}

	if (send(bigPkt) < 0) {
		close();
		return 2;
	}

	GaikaiStopwatch timer(GaikaiTimer::UNIT_MILLISECONDS);
	while (true) {
		if (timer.elapsed() > 5000.0)
			return 2;

		TakionMessagePacket respPkt;
		if (!receive(&respPkt, 5000) || respPkt.type != TakionMessagePacket::TYPE_CONTROL) {
			close();
			return 2;
		}

		if (respPkt.controlMsg.type() == GK::takion::proto::TakionMessage::BANG) {
			std::string errMsg;
			if (!respPkt.controlMsg.has_bangpayload()) {
				errMsg.assign("bang invalid!", 13);
			} else {
				const GK::takion::proto::BangPayload &bang = respPkt.controlMsg.bangpayload();
				if (!bang.versionaccepted()) {
					errMsg.assign("takion version not accepted", 27);
				} else if (!bang.encryptedkeyaccepted()) {
					errMsg.assign("encrypted key not accepted", 26);
				} else if (bang.sessionkey() != sessionKey) {
					errMsg.assign("session key does not match", 26);
				} else if (ecdhData != 0) {
					if (!bang.has_ecdhpubkey() || !bang.has_ecdhsig()) {
						errMsg.assign("bang ecdh key missing", 21);
					} else if (bang.ecdhpubkey().size() != 65 || bang.ecdhsig().size() != 32) {
						errMsg.assign("bang ecdh key invalid", 21);
					}
				}
			}

			if (!errMsg.empty()) {
				close();
				if (outEventCode != 0 && respPkt.controlMsg.has_bangpayload()) {
					const GK::takion::proto::BangPayload &bang = respPkt.controlMsg.bangpayload();
					if (bang.has_extendedinfo())
						outEventCode->CopyFrom(bang.extendedinfo());
				}
				return 2;
			}

			if (ecdhData != 0) {
				const GK::takion::proto::BangPayload &bang = respPkt.controlMsg.bangpayload();
				char *ecdhBytes = static_cast<char *>(ecdhData);
				memcpy(ecdhBytes, bang.ecdhpubkey().data(), 65);
				memcpy(ecdhBytes + 65, bang.ecdhsig().data(), 32);
			}
			break;
		}
	}

	m_ccRunning = true;
	m_ccThread.start(&TakionConnection::congestionThreadEntry, this);
	return 0;
}

bool TakionConnection::listen()
{
	m_udpSocket->setTimeout(100);
	if (m_udpSocket->listen(m_remoteHost, m_remotePort, 1, -1, 0) != 0)
		return false;

	if (m_muxId != 0)
		m_receiver = new MuxSocketReceiver(m_udpSocket);
	else
		m_receiver = new SocketReceiver(m_udpSocket);

	m_sender = new SocketSender(m_udpSocket);
	initSctp(m_remotePort);

	IpAddress localIp;
	m_udpSocket->getLocalIp(localIp);

	uint16_t ipHdr = (localIp.getFamily() != 0) ? 20 : 40;
	m_sendHeaderOverhead = static_cast<uint16_t>(ipHdr + m_sender->getHeaderSize() + 8);

	ipHdr = (localIp.getFamily() != 0) ? 20 : 40;
	m_recvHeaderOverhead = static_cast<uint16_t>(ipHdr + m_receiver->getHeaderSize() + 8);

	sctpTransportInit(localIp);
	if (!sctpTransportAddPortSender(this, m_sctpPort)) {
		close();
		return false;
	}

	m_destPort = gk_hton16(2);
	if (m_sctpSocket->listen(localIp, m_sctpPort, -1, &TakionConnection::reliableAcceptCallback, &TakionConnection::reliableRecvCallback, this) != 0) {
		close();
		return false;
	}

	m_trpSocket->getName(const_cast<char *>("trp-server"));
	m_trpSocket->setCallbacks(this, 0);
	if (m_trpSocket->listen(localIp, m_sctpPort, -1, &TakionConnection::reliableAcceptCallback, &TakionConnection::reliableRecvCallback, this) != 0) {
		close();
		return false;
	}

	m_isServer = true;
	m_running = true;
	m_recvThread.start(&TakionConnection::recvThreadEntry, this);
	return true;
}

void TakionConnection::acceptSockets()
{
	if (m_isServer && m_sctpSocket != 0) {
		m_sctpSocket->close();
		m_trpSocket->close();
	}
}

bool TakionConnection::calculateGmacHelper(Crypt *crypt, const void *data, size_t len, uint64_t keyPos, uint8_t *outGmac, const uint8_t *expectedGmac, int *outCmpResult)
{
	if (crypt == 0)
		return false;
	return crypt->calculateGmac(data, len, keyPos, outGmac, expectedGmac, outCmpResult);
}

int TakionConnection::send(const TakionMessagePacket &pkt)
{
	NetBuffer netBuf;
	uint8_t gmacTag[4] = { 0, 0, 0, 0 };
	uint8_t stackBuf[2048];
	uint8_t *buf = stackBuf;
	uint8_t *heapBuf = 0;
	uint64_t keyPos = 0;
	uint16_t streamId = 0;
	bool unordered = false;
	bool reliable = false;
	int encodedLen = 0;

	switch (pkt.type) {
	case TakionMessagePacket::TYPE_CONTROL: {
		size_t wireSize = PacketCodec::getControlMessageWireSize(&pkt.controlMsg);
		if (wireSize > sizeof(stackBuf)) {
			heapBuf = new uint8_t[wireSize];
			memmove(heapBuf, 0, 0);
			memset(heapBuf, 0, wireSize);
			buf = heapBuf;
		}
		encodedLen = PacketCodec::encodeControlMessage(&pkt.controlMsg, buf, wireSize, wireSize);
		netBuf.append(buf, encodedLen);
		int msgType = static_cast<int>(pkt.controlMsg.type());
		streamId = kControlStreamMap[msgType];
		unordered = (msgType == 3);
		reliable = true;
		break;
	}
	case TakionMessagePacket::TYPE_AUDIO:
	case TakionMessagePacket::TYPE_AUDIO_FEC: {
		encodedLen = m_codec->encodeAudioHeader(pkt.audioHeader, stackBuf, sizeof(stackBuf), pkt.type == TakionMessagePacket::TYPE_AUDIO);
		if (encodedLen > 0) {
			memcpy(stackBuf + encodedLen, pkt.payload, pkt.payloadSize);
			encodedLen += static_cast<int>(pkt.payloadSize);
			netBuf.append(stackBuf, encodedLen);
			if (m_sendGmacEnabled && m_sendCrypt != 0 && m_protoVersion > 6) {
				keyPos = m_sendCrypt->getGmacKeyPos(pkt.audioHeader->getKeyPos());
				if (!calculateGmacHelper(m_sendCrypt, stackBuf, encodedLen, keyPos, gmacTag, 0, 0))
					return 0;
				uint8_t *outPtr = static_cast<uint8_t *>(netBuf.getBuffer(0));
				memcpy(outPtr + 8, gmacTag, 4);
			}
		}
		break;
	}
	case TakionMessagePacket::TYPE_VIDEO_FEC:
	case TakionMessagePacket::TYPE_VIDEO: {
		pkt.videoHeader->setExtendedTimestamp(0);
		encodedLen = m_codec->encodeVideoHeader(pkt.videoHeader, stackBuf, sizeof(stackBuf));
		if (encodedLen > 0) {
			memcpy(stackBuf + encodedLen, pkt.payload, pkt.payloadSize);
			encodedLen += static_cast<int>(pkt.payloadSize);
			netBuf.append(stackBuf, encodedLen);
			if (m_sendGmacEnabled && m_sendCrypt != 0 && m_protoVersion > 6) {
				keyPos = m_sendCrypt->getGmacKeyPos(pkt.videoHeader->getKeyPos());
				if (!calculateGmacHelper(m_sendCrypt, stackBuf, encodedLen, keyPos, gmacTag, 0, 0))
					return 0;
				uint8_t *outPtr = static_cast<uint8_t *>(netBuf.getBuffer(0));
				memcpy(outPtr + 10, gmacTag, 4);
			}
		}
		break;
	}
	case TakionMessagePacket::TYPE_TEXT: {
		encodedLen = m_codec->encodeTextMessage(pkt.textMessage.text, stackBuf, sizeof(stackBuf));
		netBuf.append(stackBuf, encodedLen);
		break;
	}
	case TakionMessagePacket::TYPE_CONGESTION: {
		encodedLen = m_codec->encodeCongestion(&pkt.congestion, stackBuf, sizeof(stackBuf));
		if (m_sendGmacEnabled && m_sendCrypt != 0 && m_protoVersion > 6) {
			m_sendCrypt->getKeyPos(&keyPos);
			m_sendCrypt->getGmacKeyPos(static_cast<uint32_t>(keyPos));
			if (!calculateGmacHelper(m_sendCrypt, stackBuf, encodedLen, keyPos, gmacTag, 0, 0))
				return 0;
			m_sendCrypt->advanceAndAlignKeyPos(16);
			memcpy(stackBuf + 7, gmacTag, 4);
			gk_writeBE32(stackBuf + 11, static_cast<uint32_t>(keyPos));
		}
		netBuf.append(stackBuf, encodedLen);
		break;
	}
	case TakionMessagePacket::TYPE_RUMBLE: {
		encodedLen = m_codec->encodeRumbleFeedback(pkt.rumbleFeedback, stackBuf, sizeof(stackBuf));
		const_cast<TakionMessagePacket &>(pkt).release();
		reliable = true;
		break;
	}
	case TakionMessagePacket::TYPE_SENKUSHA: {
		size_t wireSize = PacketCodec::getSenkushaMessageWireSize(&pkt.controlMsg);
		encodedLen = PacketCodec::encodeSenkushaMessage(&pkt.controlMsg, stackBuf, wireSize, wireSize);
		if (m_sendGmacEnabled && m_sendCrypt != 0 && m_protoVersion > 6) {
			m_sendCrypt->getKeyPos(&keyPos);
			m_sendCrypt->getGmacKeyPos(static_cast<uint32_t>(keyPos));
			if (!calculateGmacHelper(m_sendCrypt, stackBuf, encodedLen, keyPos, gmacTag, 0, 0))
				return 0;
			uint32_t tagWord = 0;
			memcpy(&tagWord, gmacTag, 4);
			GK::takion::proto::ClientInfoPayload *ci = const_cast<TakionMessagePacket &>(pkt).controlMsg.mutable_clientinfopayload();
			ci->set_gcmtag(tagWord);
			ci->set_keypos(static_cast<uint32_t>(keyPos));
			m_sendCrypt->advanceAndAlignKeyPos(16);
			wireSize = PacketCodec::getSenkushaMessageWireSize(&pkt.controlMsg);
			memset(stackBuf, 0, sizeof(stackBuf));
			encodedLen = PacketCodec::encodeSenkushaMessage(&pkt.controlMsg, stackBuf, wireSize, wireSize);
		}
		netBuf.append(stackBuf, encodedLen);
		streamId = kControlStreamMap[static_cast<int>(pkt.controlMsg.type())];
		break;
	}
	case TakionMessagePacket::TYPE_LED: {
		encodedLen = m_codec->encodeLedFeedback(pkt.ledFeedback, stackBuf, sizeof(stackBuf));
		const_cast<TakionMessagePacket &>(pkt).release();
		reliable = true;
		break;
	}
	case 10:
	case 11:
	case 12:
	case 13:
	case 14:
		break;
	case TakionMessagePacket::TYPE_NONE:
		return 0;
	default:
		delete[] heapBuf;
		return 0;
	}

	if (encodedLen <= 0) {
		delete[] heapBuf;
		return encodedLen;
	}

	if ((m_sctpSocket != 0 || m_trpSocket != 0) && reliable) {
		int sent = m_useTrp
			? m_trpSocket->send(buf, encodedLen, streamId, unordered)
			: m_sctpSocket->send(buf, encodedLen, streamId, unordered);
		if (sent > 0)
			m_bytesSent += static_cast<uint64_t>(sent + m_sendHeaderOverhead);
		delete[] heapBuf;
		return sent;
	}

	int sent = m_sender->sendBuffers(netBuf);
	if (sent > 0)
		m_bytesSent += static_cast<uint64_t>(sent + m_sendHeaderOverhead);

	if (sent == -10 && m_sendErrorCallback != 0 && m_callbackUserData != 0) {
		int err = (m_sender->getSocket() != 0) ? m_sender->getSocket()->getLastError() : 0;
		std::ostringstream oss;
		oss << err;
		m_sendErrorCallback(m_callbackUserData, std::string(oss.str().c_str()));
	}

	int result = (sent == 0) ? encodedLen : sent;
	delete[] heapBuf;
	return result;
}

void TakionConnection::setMaxPacketSize(uint16_t mtu)
{
	m_mtu = mtu;
	uint16_t payloadMtu = (mtu > m_sendHeaderOverhead) ? static_cast<uint16_t>(mtu - m_sendHeaderOverhead) : 0;
	if (m_sctpSocket != 0)
		m_sctpSocket->setMtu(payloadMtu);
	if (m_trpSocket != 0)
		m_trpSocket->setMtu(payloadMtu);
}

void TakionConnection::sendSctpPacket(int *outResult, const NetBuffer &buf, const IpAddress &dstIp, uint16_t dstPort, int flags)
{
	if (flags != 0 && m_sendGmacEnabled && m_protoVersion > 6) {
		uint8_t gmacTag[4] = { 0, 0, 0, 0 };
		uint64_t keyPos = 0;
		if (m_sendCrypt != 0) {
			uint8_t *hdr = static_cast<uint8_t *>(buf.getBuffer(0));
			memset(hdr + 5, 0, 8);
			m_sendCrypt->getKeyPos(&keyPos);
			m_sendCrypt->getGmacKeyPos(static_cast<uint32_t>(keyPos));
			if (!calculateGmacHelper(m_sendCrypt, buf.getBuffer(0), buf.m_totalSize, keyPos, gmacTag, 0, 0))
				return;
			uint8_t *outHdr = static_cast<uint8_t *>(buf.getBuffer(0));
			memcpy(outHdr + 5, gmacTag, 4);
			gk_writeBE32(outHdr + 9, static_cast<uint32_t>(keyPos));
			m_sendCrypt->advanceAndAlignKeyPos(16);
		}
	}

	if (m_sender == 0)
		return;

	int sent = m_sender->sendBuffersTo(buf, dstIp, dstPort);
	if (sent > 0)
		m_bytesSent += static_cast<uint64_t>(sent + m_sendHeaderOverhead);

	if (sent < 0) {
		if (outResult != 0) {
			int err = (m_sender->getSocket() != 0) ? m_sender->getSocket()->getLastError() : 0;
			*outResult = err;
		}
		if (sent == -10 && m_sendErrorCallback != 0 && m_callbackUserData != 0) {
			int err = (m_sender->getSocket() != 0) ? m_sender->getSocket()->getLastError() : 0;
			std::ostringstream oss;
			oss << err;
			m_sendErrorCallback(m_callbackUserData, std::string(oss.str().c_str()));
		}
	}
}

uint16_t TakionConnection::getDestPort()
{
	return m_destPort;
}

std::string TakionConnection::getHostName()
{
	return m_udpSocket->getHostName();
}

bool TakionConnection::setProtoVersion(uint32_t version)
{
	if (!PacketCodec::isVersionSupported(version))
		return false;

	m_protoVersion = version;
	AutoLock lock(&m_codecLock);
	if (m_codec != 0)
		delete m_codec;
	m_codec = 0;

	if (version <= 5) {
		if (version <= 3)
			return false;
		m_codec = (version > 4) ? PacketCodec::create(5) : PacketCodec::create(4);
	} else if (version <= 6) {
		m_codec = PacketCodec::create(6);
	} else {
		if (version > 7)
			return false;
		m_codec = PacketCodec::create(7);
	}

	return m_codec != 0;
}

void TakionConnection::onConnected()
{
}

void TakionConnection::attachAcceptedSockets(ReliableSocket *sctpSocket, PacketSender *sender, TakionConnection *listener, ReliableSocket *trpSocket)
{
	m_sendHeaderOverhead = (listener != 0) ? listener->m_sendHeaderOverhead : 0;
	m_recvHeaderOverhead = (listener != 0) ? listener->m_recvHeaderOverhead : 0;
	m_mtu = (listener != 0) ? listener->m_mtu : 576;

	if (m_sctpSocket != 0)
		delete m_sctpSocket;
	m_sctpSocket = sctpSocket;
	m_sender = sender;

	uint16_t baseHdr = 0;
	if (sctpSocket != 0) {
		uint16_t ipHdr = (sctpSocket->getRemoteIp().getFamily() != 0) ? 20 : 40;
		baseHdr = static_cast<uint16_t>(ipHdr + 8);
	}
	if (trpSocket != 0) {
		if (m_trpSocket != 0)
			delete m_trpSocket;
		m_trpSocket = trpSocket;
		m_trpSocket->setCallbacks(this, 0);
		uint16_t ipHdr = (m_trpSocket->getRemoteIp().getFamily() != 0) ? 20 : 40;
		baseHdr = static_cast<uint16_t>(ipHdr + 8);
	}
	if (m_sender != 0)
		m_sendHeaderOverhead = static_cast<uint16_t>(baseHdr + m_sender->getHeaderSize());
	if (listener != 0 && listener->m_receiver != 0)
		m_recvHeaderOverhead = static_cast<uint16_t>(baseHdr + listener->m_receiver->getHeaderSize());
}

bool TakionConnection::setSendCrypt(Crypt *crypt)
{
	m_sendCrypt = crypt;
	return crypt->setupGmacContext(m_protoVersion);
}

bool TakionConnection::setRecvCrypt(Crypt *crypt)
{
	m_recvCrypt = crypt;
	return crypt->setupGmacContext(m_protoVersion);
}

Crypt *TakionConnection::getSendCrypt() const
{
	return m_sendCrypt;
}

Crypt *TakionConnection::getRecvCrypt() const
{
	return m_recvCrypt;
}

void TakionConnection::logFormatted(TakionLogCallback cb, int level, const char *fmt, ...)
{
	if (cb == 0)
		return;
	char buf[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);
	cb(level, std::string(buf));
}

bool TakionConnection::compareTags(uint8_t *data, int len, Crypt *crypt)
{
	uint8_t expectedTag[4];
	expectedTag[0] = data[5];
	expectedTag[1] = data[6];
	expectedTag[2] = data[7];
	expectedTag[3] = data[8];

	uint32_t keyPos32 = gk_readBE32(data + 9);
	uint64_t keyPos = 0;
	if (crypt != 0 && !crypt->getKeyPos(keyPos32, &keyPos)) {
		logFormatted(m_logCallback, 0, "compareTags - failed to get true key position");
		return false;
	}

	memset(data + 5, 0, 8);
	uint8_t computedTag[4] = { 0, 0, 0, 0 };
	int cmpResult = 0;
	if (!calculateGmacHelper(crypt, data, len, keyPos, computedTag, expectedTag, &cmpResult)) {
		if (cmpResult != 0)
			logFormatted(m_logCallback, 0, "Reliable ALERT!ALERT! tag mismatch");
		else
			logFormatted(m_logCallback, 0, "TakionConnection::compareTags() - failed to calculate gmac");
		return false;
	}

	crypt->advanceAndAlignKeyPos(16);
	return true;
}

uint32_t TakionConnection::getGmacMismatchCount() const
{
	return m_gmacMismatchCount;
}

void TakionConnection::addGmacMismatchCount(uint32_t delta)
{
	m_gmacMismatchCount += delta;
}

void TakionConnection::setAudioGmacCallback(void *userData, TakionGmacErrorCallback cb)
{
	m_audioGmacUserData = userData;
	m_audioGmacErrorCallback = cb;
}

void TakionConnection::addRecvBytes(uint64_t bytes)
{
	m_bytesReceivedTotal += bytes;
	m_bytesReceivedWindow += bytes;
}

uint32_t TakionConnection::resetAndGetRecvBytes()
{
	uint32_t val = static_cast<uint32_t>(m_bytesReceivedWindow);
	m_bytesReceivedWindow = 0;
	return val;
}

bool TakionConnection::isMuxed() const
{
	return m_muxId != 0;
}

void TakionConnection::onPacketReceived(const TakionMessagePacket &pkt, const IpAddress &srcIp, uint16_t srcPort, TakionConnection *conn)
{
	(void)srcIp;
	(void)srcPort;
	(void)conn;
	if (pkt.type == TakionMessagePacket::TYPE_NONE)
		return;

	if (pkt.type == TakionMessagePacket::TYPE_VIDEO || pkt.type == TakionMessagePacket::TYPE_VIDEO_FEC) {
		uint32_t now = m_clock2.now();
		m_congestionControl.recordPacket(pkt.videoHeader, pkt.videoHeader->getTimestamp(), now);
	}

	TakionMessagePacket *copy = new TakionMessagePacket(pkt);
	if (!m_recvQueue.push(copy)) {
		copy->release();
		delete copy;

		char names[64];
		memcpy(names, s_packetTypeNames, sizeof(names));
		while (!m_recvQueue.empty()) {
			TakionMessagePacket *old = 0;
			if (m_recvQueue.pop(&old, 0) && old != 0) {
				old->release();
				delete old;
			}
		}
	}
}

bool TakionConnection::decodePacket(uint8_t *data, int len, TakionMessagePacket *outPkt)
{
	uint8_t expectedTag[4] = { 0, 0, 0, 0 };
	uint8_t computedTag[4] = { 0, 0, 0, 0 };
	uint32_t keyPos32 = 0;
	uint64_t keyPos = 0;
	int cmpResult = 0;
	int hdrLen = 0;

	switch (outPkt->type) {
	case TakionMessagePacket::TYPE_CONTROL:
		return PacketCodec::decodeControlMessage(data, len, &outPkt->controlMsg);

	case TakionMessagePacket::TYPE_AUDIO:
	case TakionMessagePacket::TYPE_AUDIO_FEC:
		if (m_codec == 0)
			return false;
		if (m_recvGmacEnabled && m_protoVersion > 6) {
			memcpy(expectedTag, data + 8, 4);
			keyPos32 = gk_readBE32(data + 4);
			memset(data + 8, 0, 4);
			if (!m_recvCrypt->getKeyPos(keyPos32, &keyPos))
				return false;
			if (!calculateGmacHelper(m_recvCrypt, data, len, keyPos, computedTag, expectedTag, &cmpResult)) {
				if (cmpResult != 0) {
					++m_gmacMismatchCount;
					if (m_audioGmacErrorCallback != 0 && m_audioGmacUserData != 0)
						m_audioGmacErrorCallback(m_audioGmacUserData, m_gmacMismatchCount);
				}
				return false;
			}
		}
		outPkt->audioHeader = m_codec->createAudioHeader();
		hdrLen = m_codec->decodeAudioHeader(data, len, outPkt->audioHeader);
		if (hdrLen < 0)
			return false;
		outPkt->payloadSize = static_cast<size_t>(len - hdrLen);
		outPkt->payload = new uint8_t[outPkt->payloadSize];
		memcpy(outPkt->payload, data + hdrLen, outPkt->payloadSize);
		return true;

	case TakionMessagePacket::TYPE_VIDEO_FEC:
	case TakionMessagePacket::TYPE_VIDEO:
		if (m_codec == 0)
			return false;
		if (m_recvGmacEnabled && m_protoVersion > 6) {
			memcpy(expectedTag, data + 10, 4);
			keyPos32 = gk_readBE32(data + 14);
			memset(data + 10, 0, 4);
			if (!m_recvCrypt->getKeyPos(keyPos32, &keyPos))
				return false;
			if (!calculateGmacHelper(m_recvCrypt, data, len, keyPos, computedTag, expectedTag, &cmpResult)) {
				if (cmpResult != 0) {
					++m_gmacMismatchCount;
					if (m_gmacErrorCallback != 0 && m_callbackUserData != 0)
						m_gmacErrorCallback(m_callbackUserData, m_gmacMismatchCount);
				}
				return false;
			}
		}
		outPkt->videoHeader = m_codec->createVideoHeader();
		hdrLen = m_codec->decodeVideoHeader(data, len, outPkt->videoHeader);
		if (hdrLen < 0)
			return false;
		outPkt->payloadSize = static_cast<size_t>(len - hdrLen);
		outPkt->payload = new uint8_t[outPkt->payloadSize];
		memcpy(outPkt->payload, data + hdrLen, outPkt->payloadSize);
		return true;

	case TakionMessagePacket::TYPE_TEXT:
		if (m_codec == 0)
			return false;
		return m_codec->decodeTextMessage(data, len, outPkt->textMessage.text) > 0;

	case TakionMessagePacket::TYPE_CONGESTION:
		if (m_codec == 0)
			return false;
		if (m_recvGmacEnabled && m_recvCrypt != 0 && m_protoVersion > 6) {
			memcpy(expectedTag, data + 7, 4);
			keyPos32 = gk_readBE32(data + 11);
			memset(data + 7, 0, 8);
			if (!m_recvCrypt->getKeyPos(keyPos32, &keyPos))
				return false;
			if (!calculateGmacHelper(m_recvCrypt, data, len, keyPos, computedTag, expectedTag, &cmpResult)) {
				if (cmpResult != 0) {
					++m_gmacMismatchCount;
					if (m_audioGmacErrorCallback != 0 && m_audioGmacUserData != 0)
						m_audioGmacErrorCallback(m_audioGmacUserData, m_gmacMismatchCount);
				}
				return false;
			}
			m_recvCrypt->advanceAndAlignKeyPos(16);
		}
		return m_codec->decodeCongestion(data, len, &outPkt->congestion) > 0;

	case TakionMessagePacket::TYPE_RUMBLE:
		if (m_codec == 0)
			return false;
		outPkt->rumbleFeedback = m_codec->createRumbleFeedback();
		return m_codec->decodeRumbleFeedback(data, len, outPkt->rumbleFeedback) > 0;

	case TakionMessagePacket::TYPE_SENKUSHA:
		return PacketCodec::decodeSenkushaMessage(data, len, &outPkt->controlMsg);

	case TakionMessagePacket::TYPE_LED:
		outPkt->ledFeedback = m_codec->createLedFeedback();
		return m_codec->decodeLedFeedback(data, len, outPkt->ledFeedback) > 0;

	default:
		return false;
	}
}

void TakionConnection::onDecodeError(const IpAddress &srcIp, uint16_t srcPort, int flags)
{
	(void)srcIp;
	(void)srcPort;
	(void)flags;
}

void TakionConnection::onReliablePacket(const uint8_t *data, int len, const IpAddress &ip, uint16_t port)
{
	if (data == 0)
		return;

	TakionMessagePacket pkt;
	pkt.type = PacketCodec::getPacketType(data);
	if (decodePacket(const_cast<uint8_t *>(data), len, &pkt))
		onPacketReceived(pkt, ip, port, 0);
	else
		onDecodeError(ip, port, 0);
}

void TakionConnection::onAccept(ReliableSocket *sock, const IpAddress &ip, uint16_t port)
{
	(void)sock;
	(void)ip;
	(void)port;
}

void *TakionConnection::recvThreadEntry(void *arg)
{
	static_cast<TakionConnection *>(arg)->recvThreadLoop();
	return 0;
}

void TakionConnection::recvThreadLoop()
{
	std::string errStr("");
	m_recvLoopActive = true;

	while (m_running) {
		uint8_t recvBuf[2048];
		void *payload = 0;
		IpAddress srcIp;
		uint16_t srcPort = 0;
		int len = m_receiver->receive(recvBuf, sizeof(recvBuf), &payload, &srcIp, &srcPort);
		TakionMessagePacket pkt;

		if (len <= 0) {
			if (len >= 0 || len == -6) {
				pkt.type = TakionMessagePacket::TYPE_NONE;
				onPacketReceived(pkt, srcIp, srcPort, 0);
				continue;
			}
			GaikaiSocket *sock = m_receiver->getSocket();
			if (sock != 0)
				errStr = sock->getInterfaceName();
			else
				errStr.assign("", static_cast<size_t>(0));

			if (m_recvErrorCallback != 0 && m_callbackUserData != 0)
				m_recvErrorCallback(m_callbackUserData, errStr);
			break;
		}

		uint8_t *bytes = static_cast<uint8_t *>(payload);
		if (bytes[0] != 0) {
			pkt.type = PacketCodec::getPacketType(bytes);
			if (decodePacket(bytes, len, &pkt))
				onPacketReceived(pkt, srcIp, srcPort, this);
		} else if (m_useTrp) {
			if (m_recvGmacEnabled && m_protoVersion > 6) {
				if (!compareTags(bytes, len, m_recvCrypt)) {
					if (m_gmacErrorCallback != 0 && m_callbackUserData != 0)
						m_gmacErrorCallback(m_callbackUserData, m_gmacMismatchCount);
					continue;
				}
			}
			m_trpSocket->receivePacket(bytes, len, srcIp, srcPort);
		} else {
			sctpTransportReceive(bytes, len, srcIp, srcPort, m_isServer);
		}
	}

	m_recvLoopActive = false;
}

void TakionConnection::congestionThreadLoop()
{
	while (m_ccRunning) {
		m_ccEvent.timedWait(static_cast<int>(m_ccIntervalMs));
		if (!m_ccRunning)
			break;

		uint32_t prevKeyFrame = m_congestionControl.getLastKeyFrameIndex();
		while (prevKeyFrame == m_congestionControl.getLastKeyFrameIndex()) {
			if (!m_ccRunning)
				return;
			sceKernelDelayThread(1000);
		}

		CongestionStats stats = m_congestionControl.computeStats();
		TakionMessagePacket pkt;
		pkt.type = TakionMessagePacket::TYPE_CONGESTION;
		pkt.congestion.received = 0;
		pkt.congestion.lost = static_cast<uint16_t>(stats.receivedCount);
		pkt.congestion.delay = static_cast<uint16_t>(stats.lostCount);
		if (send(pkt) == 0)
			break;
	}
}

void *TakionConnection::congestionThreadEntry(void *arg)
{
	static_cast<TakionConnection *>(arg)->congestionThreadLoop();
	return 0;
}

void TakionConnection::reliableRecvCallback(ReliableSocket *sock, const IpAddress &ip, uint16_t port, void *data, size_t len, const ReliableRecvInfo &info, int flags, void *userData)
{
	(void)sock;
	(void)info;
	(void)flags;
	if (data == 0)
		return;

	TakionConnection *conn = static_cast<TakionConnection *>(userData);
	TakionMessagePacket pkt;
	pkt.type = PacketCodec::getPacketType(static_cast<const uint8_t *>(data));
	if (conn->decodePacket(static_cast<uint8_t *>(data), static_cast<int>(len), &pkt))
		conn->onPacketReceived(pkt, ip, port, 0);
	else
		conn->onDecodeError(ip, port, 0);
}

void TakionConnection::reliableAcceptCallback(ReliableSocket *sock, const IpAddress &ip, uint16_t port, void *userData, int flags)
{
	(void)flags;
	static_cast<TakionConnection *>(userData)->onAccept(sock, ip, port);
}

void TakionConnection::defaultLogCallback(int level, const std::string &msg)
{
	FILE *const streams[5] = { stderr, stderr, stdout, stdout, stdout };
	fprintf(streams[level], "takc - [%s] - %s\n", kLogLevelNames[level], msg.c_str());
}
