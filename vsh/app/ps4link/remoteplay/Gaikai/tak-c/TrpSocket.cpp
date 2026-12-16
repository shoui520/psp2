#include "TrpSocket.h"
#include "ByteOrder.h"
#include "NetBuffer.h"
#include "heap.h"

#include <sstream>
#include <stdlib.h>
#include <string.h>

static int g_trpMaxRetransmitBackoff = 25;
static int g_trpListenTimeout = 10000;

static uint8_t g_trpInitBuf[33];
static uint8_t g_trpInitAckBuf[65];
static uint8_t g_trpCookieEchoBuf[49];
static uint8_t g_trpCookieAckBuf[17];
static uint8_t g_trpSackBuf[1500];

void TrpSocket::sendRawTo(void *data, size_t len, const IpAddress &ip, uint16_t port)
{
	NetBuffer buf;
	buf.append(data, len);
	if (m_packetSender != 0)
		m_packetSender->sendSctpPacket(0, buf, ip, gk_hton16(port), 1);
}

void TrpSocket::sendRaw(void *data, size_t len)
{
	IpAddress ip(m_remoteIp);
	uint16_t port = m_remotePort;
	NetBuffer buf;
	buf.append(data, len);
	if (m_packetSender != 0)
		m_packetSender->sendSctpPacket(0, buf, ip, gk_hton16(port), 1);
}

TrpSocket::TrpSocket(TrpSocket *parent, const uint8_t *cookieData, const IpAddress &remoteIp, bool startThread)
	: m_remotePort(0),
	  m_remoteIp(),
	  m_acceptCb(0),
	  m_recvCb(0),
	  m_userData(0),
	  m_packetSender(0),
	  m_retransmitThread(std::string(""), 0, 0, 0x8000),
	  m_condLock(),
	  m_cond(&m_condLock),
	  m_condFlag(0),
	  m_listenTimeout(0),
	  m_stateLock(),
	  m_clients(),
	  m_parent(parent),
	  m_recvLock(),
	  m_recvQueue(),
	  m_sendLock(),
	  m_sendQueue(),
	  m_closed(false)
{
	std::stringstream ss;
	memcpy(m_name, parent->m_name, sizeof(m_name));
	memcpy(&m_cookieSecret, &parent->m_cookieSecret, 64);
	m_ackTimer = new GaikaiStopwatch(GaikaiTimer::UNIT_MILLISECONDS);

	if (cookieData != 0) {
		m_state = 3;
		m_remoteTag = gk_readBE32(cookieData + 4);
		m_localTag = gk_readBE32(cookieData + 8);
		m_peerRwnd = static_cast<int>(gk_readBE32(cookieData + 12));
		m_nextSendTsn = gk_readBE32(cookieData + 16);
		uint32_t initTsn = gk_readBE32(cookieData + 20);
		m_cumRecvTsn = initTsn;
		m_lastAckTsn = initTsn;
		m_remotePort = gk_readBE16(cookieData);
	} else {
		m_remotePort = 0;
	}

	m_remoteIp = remoteIp;
	m_recvCb = parent->m_recvCb;
	m_acceptCb = parent->m_acceptCb;
	m_userData = parent->m_userData;
	m_packetSender = parent->m_packetSender;
	m_recvBufSize = parent->m_recvBufSize;
	m_sendBufSize = parent->m_sendBufSize;
	m_condFlag = 0;
	m_listenTimeout = 0;
	memset(m_cookie, 0, sizeof(m_cookie));
	m_badLenCount = 0;
	m_unknownChunkCount = 0;
	m_badIpCount = 0;
	m_badStateCount = 0;
	m_badInitCount = 0;
	m_badCookieCount = 0;
	m_droppedCount = 0;
	m_badTagCount = 0;

	ss << "trpServer" << ":" << m_remotePort;
	m_retransmitThread.setName(ss.str());
	if (startThread)
		m_retransmitThread.start(retransmitThreadProc, this);
	else
		m_closed = true;
}

int TrpSocket::sendData(const char *data, size_t len, uint16_t streamId)
{
	if (len == 0)
		return 0;

	uint32_t mtu = m_mtu;
	int maxPayload = static_cast<int>(mtu) - 25;
	if (maxPayload <= 0)
		return -1;

	m_sendLock.lock();
	if (m_state == 8) {
		m_sendLock.unlock();
		return -7;
	}

	size_t remaining = len;
	while (remaining > static_cast<size_t>(maxPayload)) {
		uint32_t tsn = m_nextSendTsn++;
		uint8_t *buf = static_cast<uint8_t *>(gk_malloc(mtu));
		TrpSendChunk *chunk = static_cast<TrpSendChunk *>(gk_calloc(sizeof(TrpSendChunk), 1));
		chunk->tsn = tsn;
		chunk->totalLen = mtu;
		chunk->payloadLen = static_cast<uint32_t>(maxPayload);
		chunk->acked = 0;
		chunk->sendCount = 0;
		chunk->totalWaitMs = 0;
		chunk->timer = new GaikaiStopwatch(GaikaiTimer::UNIT_MILLISECONDS);
		memcpy(buf + 25, data, static_cast<size_t>(maxPayload));
		chunk->data = buf;

		buf[0] = 0;
		uint32_t tag = gk_hton32(m_remoteTag);
		memcpy(buf + 1, &tag, 4);
		memset(buf + 5, 0, 8);
		buf[13] = 0;
		buf[14] = 0;
		uint16_t chunkLen = gk_hton16(static_cast<uint16_t>(mtu - 13));
		memcpy(buf + 15, &chunkLen, 2);
		uint32_t netTsn = gk_hton32(chunk->tsn);
		memcpy(buf + 17, &netTsn, 4);
		uint16_t netSid = gk_hton16(streamId);
		memcpy(buf + 21, &netSid, 2);
		buf[23] = 0;
		buf[24] = 0;
		memcpy(buf + 25, data, static_cast<size_t>(maxPayload));

		m_sendQueue.push_back(chunk);
		remaining -= static_cast<size_t>(maxPayload);
		data += maxPayload;
	}

	size_t totalLen = remaining + 25;
	uint32_t tsn = m_nextSendTsn++;
	uint8_t *buf = static_cast<uint8_t *>(gk_malloc(totalLen));
	TrpSendChunk *chunk = static_cast<TrpSendChunk *>(gk_calloc(sizeof(TrpSendChunk), 1));
	chunk->tsn = tsn;
	chunk->totalLen = static_cast<uint32_t>(totalLen);
	chunk->payloadLen = static_cast<uint32_t>(remaining);
	chunk->acked = 0;
	chunk->sendCount = 0;
	chunk->totalWaitMs = 0;
	chunk->timer = new GaikaiStopwatch(GaikaiTimer::UNIT_MILLISECONDS);
	memcpy(buf + 25, data, remaining);
	chunk->data = buf;

	buf[0] = 0;
	uint32_t tag = gk_hton32(m_remoteTag);
	memcpy(buf + 1, &tag, 4);
	memset(buf + 5, 0, 8);
	buf[13] = 0;
	buf[14] = 1;
	uint16_t chunkLen = gk_hton16(static_cast<uint16_t>(remaining + 12));
	memcpy(buf + 15, &chunkLen, 2);
	uint32_t netTsn = gk_hton32(chunk->tsn);
	memcpy(buf + 17, &netTsn, 4);
	uint16_t netSid = gk_hton16(streamId);
	memcpy(buf + 21, &netSid, 2);
	buf[23] = 0;
	buf[24] = 0;
	memcpy(buf + 25, data, remaining);

	m_sendQueue.push_back(chunk);
	m_sendLock.unlock();

	m_cond.lock();
	m_condFlag = 1;
	m_cond.signal();
	m_cond.unlock();
	return 1;
}

void TrpSocket::handleDataChunk(uint8_t *chunk)
{
	if (m_state != 3) {
		++m_badStateCount;
		return;
	}

	uint16_t chunkLen;
	memcpy(&chunkLen, chunk + 2, 2);
	if (chunkLen < 12) {
		++m_badLenCount;
		return;
	}

	std::vector<TrpGapAckBlock> gapBlocks;
	std::vector<uint8_t *> deliverChunks;
	std::vector<TrpRecvChunk *> orderedChunks;

	uint32_t tsn = gk_readBE32(chunk + 4);
	uint16_t streamId = gk_readBE16(chunk + 8);
	memcpy(chunk + 4, &tsn, 4);
	memcpy(chunk + 8, &streamId, 2);

	m_recvLock.lock();
	if (m_state == 8) {
		m_recvLock.unlock();
		return;
	}

	if (static_cast<int32_t>(tsn - m_cumRecvTsn) > 0) {
		bool inserted = false;
		bool duplicate = false;
		for (size_t i = 0; i < m_recvQueue.size(); ++i) {
			TrpRecvChunk *existing = m_recvQueue[i];
			if (existing->tsn == tsn) {
				duplicate = true;
				break;
			}
			if (static_cast<int32_t>(existing->tsn - tsn) > 0) {
				uint8_t *copy = static_cast<uint8_t *>(gk_malloc(chunkLen));
				TrpRecvChunk *rc = static_cast<TrpRecvChunk *>(gk_calloc(sizeof(TrpRecvChunk), 1));
				rc->tsn = tsn;
				rc->chunkLen = chunkLen;
				rc->payloadLen = chunkLen - 12;
				memcpy(copy, chunk, chunkLen);
				rc->data = copy;
				m_recvQueue.insert(m_recvQueue.begin() + i, rc);
				inserted = true;
				break;
			}
		}

		if (!duplicate && !inserted) {
			uint8_t *copy = static_cast<uint8_t *>(gk_malloc(chunkLen));
			TrpRecvChunk *rc = static_cast<TrpRecvChunk *>(gk_calloc(sizeof(TrpRecvChunk), 1));
			rc->tsn = tsn;
			rc->chunkLen = chunkLen;
			rc->payloadLen = chunkLen - 12;
			memcpy(copy, chunk, chunkLen);
			rc->data = copy;
			m_recvQueue.push_back(rc);
		}

		if (!duplicate) {
			uint32_t firstTsn = m_recvQueue[0]->tsn;
			bool canAdvance = (static_cast<int32_t>(m_cumRecvTsn - firstTsn + 1) >= 0);
			if (!canAdvance && m_lastAckTsn == m_cumRecvTsn && m_ackTimer != 0 && m_ackTimer->elapsed() >= 5000.0)
				canAdvance = true;

			if (canAdvance) {
				uint32_t expectedTsn = firstTsn;
				for (size_t i = 0; i < m_recvQueue.size(); ++i) {
					TrpRecvChunk *rc = m_recvQueue[i];
					if (rc->tsn != expectedTsn)
						break;
					if (rc->data != 0) {
						uint16_t rcSid;
						memcpy(&rcSid, rc->data + 8, 2);
						if (rcSid == streamId)
							orderedChunks.push_back(rc);
					}
					++expectedTsn;
				}

				m_cumRecvTsn = expectedTsn - 1;

				while (!orderedChunks.empty()) {
					TrpRecvChunk *last = orderedChunks.back();
					if ((last->data[1] & 1) != 0 &&
						(last->tsn - orderedChunks.front()->tsn + 1) == orderedChunks.size()) {
						break;
					}
					orderedChunks.pop_back();
				}

				for (size_t i = 0; i < orderedChunks.size(); ++i) {
					deliverChunks.push_back(orderedChunks[i]->data);
					orderedChunks[i]->data = 0;
				}

				while (!m_recvQueue.empty()) {
					TrpRecvChunk *front = m_recvQueue.front();
					if (front->data != 0 || static_cast<int32_t>(front->tsn - m_cumRecvTsn) > 0)
						break;
					m_recvQueue.erase(m_recvQueue.begin());
					if (front->data != 0)
						gk_free(front->data);
					gk_free(front);
				}

				m_lastAckTsn = m_cumRecvTsn;
				if (m_ackTimer != 0)
					m_ackTimer->reset();
			}
		}
	}

	uint32_t queuedBytes = 0;
	uint32_t cumTsn = m_cumRecvTsn;
	uint32_t gapStart = cumTsn;
	uint32_t gapEnd = cumTsn;
	for (size_t i = 0; i < m_recvQueue.size(); ++i) {
		TrpRecvChunk *rc = m_recvQueue[i];
		if (rc->data != 0) {
			uint16_t rlen;
			memcpy(&rlen, rc->data + 2, 2);
			queuedBytes += rlen - 4;
		}
		if (static_cast<int32_t>(rc->tsn - cumTsn) > 0 && rc->tsn != ++gapEnd) {
			if (gapStart != cumTsn) {
				TrpGapAckBlock blk;
				blk.start = static_cast<uint16_t>(gapStart - cumTsn);
				blk.end = static_cast<uint16_t>(gapEnd - cumTsn - 1);
				gapBlocks.push_back(blk);
			}
			gapStart = rc->tsn;
			gapEnd = rc->tsn;
		}
	}
	if (gapStart != cumTsn) {
		TrpGapAckBlock blk;
		blk.start = static_cast<uint16_t>(gapStart - cumTsn);
		blk.end = static_cast<uint16_t>(gapEnd - cumTsn);
		gapBlocks.push_back(blk);
	}
	m_recvLock.unlock();

	int rwnd = static_cast<int>(m_recvBufSize) - static_cast<int>(queuedBytes);
	if (rwnd < 0)
		rwnd = 0;

	int maxSackMtu = static_cast<int>(m_mtu) < 1500 ? static_cast<int>(m_mtu) : 1500;
	int avail = maxSackMtu - 29;
	if (avail < 0)
		avail = 0;
	int numGaps = avail / 4;
	if (static_cast<size_t>(numGaps) > gapBlocks.size())
		numGaps = static_cast<int>(gapBlocks.size());

	g_trpSackBuf[0] = 0;
	uint32_t netTag = gk_hton32(m_remoteTag);
	memcpy(g_trpSackBuf + 1, &netTag, 4);
	memset(g_trpSackBuf + 5, 0, 8);
	g_trpSackBuf[13] = 3;
	g_trpSackBuf[14] = 0;
	uint16_t sackChunkLen = gk_hton16(static_cast<uint16_t>(4 * numGaps + 16));
	memcpy(g_trpSackBuf + 15, &sackChunkLen, 2);
	uint32_t netCumTsn = gk_hton32(m_cumRecvTsn);
	memcpy(g_trpSackBuf + 17, &netCumTsn, 4);
	uint32_t netRwnd = gk_hton32(static_cast<uint32_t>(rwnd));
	memcpy(g_trpSackBuf + 21, &netRwnd, 4);
	uint16_t netNumGaps = gk_hton16(static_cast<uint16_t>(numGaps));
	memcpy(g_trpSackBuf + 25, &netNumGaps, 2);
	g_trpSackBuf[27] = 0;
	g_trpSackBuf[28] = 0;
	for (int k = 0; k < numGaps; ++k) {
		uint16_t s = gk_hton16(gapBlocks[k].start);
		uint16_t e = gk_hton16(gapBlocks[k].end);
		memcpy(g_trpSackBuf + 29 + 4 * k, &s, 2);
		memcpy(g_trpSackBuf + 31 + 4 * k, &e, 2);
	}
	sendRaw(g_trpSackBuf, static_cast<size_t>(4 * numGaps + 29));

	std::vector<uint8_t *> msgParts;
	size_t msgLen = 0;
	while (!deliverChunks.empty()) {
		uint8_t *c = deliverChunks.front();
		deliverChunks.erase(deliverChunks.begin());
		uint16_t sid;
		uint16_t clen;
		memcpy(&sid, c + 8, 2);
		memcpy(&clen, c + 2, 2);
		msgLen += clen - 12;
		msgParts.push_back(c);

		if ((c[1] & 1) != 0) {
			uint8_t *assembled = static_cast<uint8_t *>(gk_malloc(msgLen));
			uint8_t *dst = assembled;
			while (!msgParts.empty()) {
				uint8_t *part = msgParts.front();
				msgParts.erase(msgParts.begin());
				uint16_t plen;
				memcpy(&plen, part + 2, 2);
				memcpy(dst, part + 12, plen - 12);
				dst += plen - 12;
				gk_free(part);
			}
			if (m_recvCb != 0) {
				ReliableRecvInfo dummyInfo;
				memset(&dummyInfo, 0, sizeof(dummyInfo));
				m_recvCb(this, m_remoteIp, gk_hton16(m_remotePort), assembled, msgLen, dummyInfo, sid, m_userData);
			}
			msgLen = 0;
			gk_free(assembled);
		}
	}
}

void TrpSocket::retransmitChunk(TrpSendChunk *chunk, int index)
{
	chunk->sentAtTsn = m_lastSentTsn;
	chunk->sendCount++;
	if (chunk->sendCount > 1 && static_cast<int>(chunk->sendCount) <= g_trpMaxRetransmitBackoff) {
		int newRto = static_cast<int>(static_cast<double>(m_rto) * 1.2);
		m_rto = newRto < 2000 ? newRto : 2000;
		chunk->totalWaitMs += static_cast<uint32_t>(static_cast<int>(chunk->timer->elapsed()));
	}

	if (static_cast<double>(static_cast<int>(chunk->totalWaitMs)) <= 15000.0) {
		chunk->timer->reset();
		sendRaw(chunk->data, chunk->totalLen);
		if (static_cast<int32_t>(m_lastSentTsn - chunk->tsn) < 0)
			m_lastSentTsn = chunk->tsn;
		m_peerRwnd -= static_cast<int>(chunk->payloadLen);
		if (m_peerRwnd < 0)
			m_peerRwnd = 0;
	} else {
		if (m_lastSentTsn < chunk->tsn)
			m_lastSentTsn = chunk->tsn;
		delete chunk->timer;
		gk_free(chunk->data);
		gk_free(chunk);
		m_sendQueue.erase(m_sendQueue.begin() + index);
	}
}

void TrpSocket::handleSackChunk(uint8_t *chunk)
{
	if (m_state != 3) {
		++m_badStateCount;
		return;
	}

	uint16_t chunkLen;
	memcpy(&chunkLen, chunk + 2, 2);
	if (chunkLen < 16) {
		++m_badLenCount;
		return;
	}

	uint16_t numGaps = gk_readBE16(chunk + 12);
	if (chunkLen != 4 * numGaps + 16) {
		++m_badLenCount;
		return;
	}

	uint32_t cumTsn = gk_readBE32(chunk + 4);
	uint32_t rawRwnd;
	memcpy(&rawRwnd, chunk + 8, 4);
	m_peerRwnd = static_cast<int>(gk_hton32(rawRwnd));

	m_sendLock.lock();
	if (m_sendQueue.empty() ||
		(static_cast<int32_t>(m_sendQueue[0]->tsn - cumTsn - 1) <= 0 &&
		 static_cast<int32_t>(m_lastSentTsn - cumTsn) >= 0)) {
		int minRtt = 2000;
		while (!m_sendQueue.empty()) {
			TrpSendChunk *front = m_sendQueue.front();
			if (static_cast<int32_t>(front->tsn - cumTsn) > 0)
				break;
			if (front->sendCount == 1) {
				int rtt = static_cast<int>(front->timer->elapsed());
				if (rtt < minRtt)
					minRtt = rtt;
			}
			delete front->timer;
			gk_free(front->data);
			gk_free(front);
			m_sendQueue.erase(m_sendQueue.begin());
		}

		if (numGaps != 0) {
			uint32_t highestAcked = cumTsn + gk_readBE16(chunk + 4 + 4 * numGaps + 10);
			int gapIdx = 0;
			const uint8_t *gapPtr = chunk + 4;
			for (int i = 0; i < static_cast<int>(m_sendQueue.size()) && gapIdx < numGaps; ++i) {
				uint32_t gapStart = cumTsn + gk_readBE16(gapPtr + 12);
				uint32_t gapEnd = cumTsn + gk_readBE16(gapPtr + 14);
				TrpSendChunk *sc = m_sendQueue[i];
				if (static_cast<int32_t>(sc->tsn - gapStart) < 0) {
					if (m_peerRwnd > 0 && static_cast<int32_t>(sc->sentAtTsn - highestAcked) <= 0)
						retransmitChunk(sc, i);
				} else {
					sc->acked = 1;
					if (sc->sendCount == 1) {
						int rtt = static_cast<int>(sc->timer->elapsed());
						if (rtt < minRtt)
							minRtt = rtt;
					}
					if (sc->tsn == gapEnd) {
						gapPtr += 4;
						++gapIdx;
					}
				}
			}
		}

		if (minRtt < 2000) {
			if (m_srtt != 0) {
				int diff = m_srtt - minRtt;
				if (diff < 0)
					diff = -diff;
				m_rttvar = (3 * m_rttvar + diff) / 4;
				m_srtt = (7 * m_srtt + minRtt) / 8;
			} else {
				m_rttvar = minRtt / 2;
				m_srtt = minRtt;
			}
			int rto = m_srtt + 4 * m_rttvar;
			if (rto > 2000)
				rto = 2000;
			if (rto < 200)
				rto = 200;
			m_rto = rto;
		}
	}
	m_sendLock.unlock();
}

void TrpSocket::handleCookieEcho(uint8_t *chunk, const IpAddress &ip, uint16_t port)
{
	if (m_state != 0 && m_state != 3) {
		++m_badStateCount;
		return;
	}

	uint16_t chunkLen;
	memcpy(&chunkLen, chunk + 2, 2);
	if (chunkLen < 36) {
		++m_badInitCount;
		return;
	}

	uint32_t cookieTag;
	memcpy(&cookieTag, chunk + 32, 4);
	uint16_t cookiePort;
	memcpy(&cookiePort, chunk + 4, 2);
	uint16_t netPort = gk_hton16(port);
	if (cookieTag != gk_readBE32(reinterpret_cast<const uint8_t *>(&m_cookieSecret)) || cookiePort != netPort) {
		++m_badCookieCount;
		return;
	}

	m_stateLock.lock();
	TrpSocket *client = 0;
	bool existed = false;
	for (size_t i = 0; i < m_clients.size(); ++i) {
		if (m_clients[i]->m_remoteIp == ip && m_clients[i]->m_remotePort == port) {
			client = m_clients[i];
			existed = true;
			break;
		}
	}

	if (!client) {
		client = new TrpSocket(this, chunk + 4, ip, true);
		if (client != 0)
			m_clients.push_back(client);
	}
	m_stateLock.unlock();

	if (client != 0) {
		g_trpCookieAckBuf[0] = 0;
		uint32_t netTag = gk_hton32(client->m_remoteTag);
		memcpy(g_trpCookieAckBuf + 1, &netTag, 4);
		memset(g_trpCookieAckBuf + 5, 0, 8);
		g_trpCookieAckBuf[13] = 11;
		g_trpCookieAckBuf[14] = 0;
		uint16_t len4 = gk_hton16(4);
		memcpy(g_trpCookieAckBuf + 15, &len4, 2);
		client->sendRaw(g_trpCookieAckBuf, sizeof(g_trpCookieAckBuf));

		if (!existed && m_acceptCb != 0)
			m_acceptCb(client, ip, gk_hton16(port), m_userData, 1);
	}
}

void TrpSocket::handleServerPacket(uint8_t *pkt, size_t len, const IpAddress &ip, uint16_t port)
{
	if (len < 13) {
		++m_badLenCount;
		return;
	}

	size_t rem = len - 13;
	m_stateLock.lock();
	TrpSocket *client = 0;
	for (size_t i = 0; i < m_clients.size(); ++i) {
		if (m_clients[i]->m_remoteIp == ip && m_clients[i]->m_remotePort == port) {
			client = m_clients[i];
			client->m_stateLock.lock();
			client->m_stateLock.unlock();
			break;
		}
	}
	m_stateLock.unlock();

	while (rem >= 4) {
		uint16_t chunkLen = gk_readBE16(pkt + 15);
		memcpy(pkt + 15, &chunkLen, 2);
		if (rem < chunkLen) {
			++m_badLenCount;
			return;
		}

		int8_t chunkType = static_cast<int8_t>(pkt[13]);
		if (chunkType >= 0) {
			switch (chunkType) {
			case 0:
				m_stateLock.lock();
				if (client != 0 && m_state != 8)
					client->handleDataChunk(pkt + 13);
				m_stateLock.unlock();
				break;
			case 1: {
				uint32_t pktTag;
				memcpy(&pktTag, pkt + 1, 4);
				if (pktTag != 0) {
					++m_badInitCount;
				} else if (m_state != 0) {
					++m_badStateCount;
				} else if (chunkLen < 20) {
					++m_badInitCount;
				} else {
					uint16_t netPort = gk_hton16(port);
					uint32_t netLocalTag = gk_hton32(m_localTag);
					uint32_t netNextTsn = gk_hton32(m_nextSendTsn);
					uint32_t initTsn = gk_readBE32(pkt + 29);
					uint32_t netInitTsn = gk_hton32(initTsn - 1);
					uint32_t netSecret = gk_hton32(m_cookieSecret);

					memset(g_trpInitAckBuf, 0, sizeof(g_trpInitAckBuf));
					g_trpInitAckBuf[0] = 0;
					memcpy(g_trpInitAckBuf + 1, pkt + 17, 4);
					g_trpInitAckBuf[13] = 2;
					g_trpInitAckBuf[14] = 0;
					uint16_t ackLen = gk_hton16(52);
					memcpy(g_trpInitAckBuf + 15, &ackLen, 2);
					memcpy(g_trpInitAckBuf + 17, &netLocalTag, 4);
					uint32_t netRwnd = gk_hton32(m_recvBufSize);
					memcpy(g_trpInitAckBuf + 21, &netRwnd, 4);
					uint16_t netOut = gk_hton16(static_cast<uint16_t>(m_maxOutStreams));
					uint16_t netIn = gk_hton16(static_cast<uint16_t>(m_maxInStreams));
					memcpy(g_trpInitAckBuf + 25, &netOut, 2);
					memcpy(g_trpInitAckBuf + 27, &netIn, 2);
					memcpy(g_trpInitAckBuf + 29, &netNextTsn, 4);
					memcpy(g_trpInitAckBuf + 33, &netPort, 2);
					memcpy(g_trpInitAckBuf + 37, pkt + 17, 4);
					memcpy(g_trpInitAckBuf + 41, &netLocalTag, 4);
					memcpy(g_trpInitAckBuf + 45, pkt + 21, 4);
					memcpy(g_trpInitAckBuf + 49, &netNextTsn, 4);
					memcpy(g_trpInitAckBuf + 53, &netInitTsn, 4);
					memcpy(g_trpInitAckBuf + 61, &netSecret, 4);

					std::ostringstream oss;
					oss << ip;
					sendRawTo(g_trpInitAckBuf, sizeof(g_trpInitAckBuf), ip, port);
				}
				break;
			}
			case 3:
				m_stateLock.lock();
				if (client != 0 && m_state != 8)
					client->handleSackChunk(pkt + 13);
				m_stateLock.unlock();
				break;
			case 10:
				if (gk_readBE32(pkt + 1) == m_localTag)
					handleCookieEcho(pkt + 13, ip, port);
				else
					++m_badInitCount;
				break;
			default:
				break;
			}
		}

		rem -= chunkLen;
		if (rem == 0)
			return;
	}
	++m_badLenCount;
}

void TrpSocket::processPacket(uint8_t *pkt, size_t len, const IpAddress &ip, uint16_t port)
{
	if (m_remotePort == 0) {
		handleServerPacket(pkt, len, ip, port);
		return;
	}

	std::ostringstream oss1;
	std::ostringstream oss2;
	oss1 << ip;
	oss2 << m_remoteIp;
	if (!(ip == m_remoteIp)) {
		++m_badIpCount;
		return;
	}

	if (pkt[13] == 10) {
		handleServerPacket(pkt, len, ip, port);
		return;
	}

	if (len < 13) {
		++m_badLenCount;
		return;
	}

	size_t rem = len - 13;
	if (gk_readBE32(pkt + 1) != m_localTag) {
		++m_badTagCount;
		return;
	}

	while (rem >= 4) {
		uint16_t chunkLen = gk_readBE16(pkt + 15);
		memcpy(pkt + 15, &chunkLen, 2);
		if (rem < chunkLen) {
			++m_badLenCount;
			return;
		}

		switch (pkt[13]) {
		case 0:
			handleDataChunk(pkt + 13);
			break;
		case 2:
			if (m_state != 1) {
				++m_badStateCount;
			} else if (chunkLen < 52) {
				++m_badLenCount;
			} else {
				uint32_t tag;
				uint16_t outS, inS;
				memcpy(&tag, pkt + 17, 4);
				memcpy(&outS, pkt + 25, 2);
				memcpy(&inS, pkt + 27, 2);
				if (tag != 0 &&
					outS != 0 && gk_readBE16(pkt + 25) <= m_maxInStreams &&
					inS != 0 && gk_readBE16(pkt + 27) >= m_maxOutStreams) {
					m_remoteTag = gk_readBE32(pkt + 17);
					m_peerRwnd = static_cast<int>(gk_readBE32(pkt + 21));
					uint32_t initTsn = gk_readBE32(pkt + 29) - 1;
					m_cumRecvTsn = initTsn;
					m_lastAckTsn = initTsn;
					memcpy(m_cookie, pkt + 33, 32);
					m_state = 2;
					m_cond.lock();
					m_condFlag = 1;
					m_cond.signal();
					m_cond.unlock();
				} else {
					++m_badInitCount;
				}
			}
			break;
		case 3:
			handleSackChunk(pkt + 13);
			break;
		case 11:
			if (m_state == 2) {
				m_state = 3;
				m_cond.lock();
				m_condFlag = 1;
				m_cond.signal();
				m_cond.unlock();
			} else {
				++m_badStateCount;
			}
			break;
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
		case 9:
		case 14:
			break;
		default:
			++m_unknownChunkCount;
			break;
		}

		rem -= chunkLen;
		if (rem == 0)
			return;
	}
	++m_badLenCount;
}

void TrpSocket::closeInternal()
{
	if (m_ackTimer != 0) {
		delete m_ackTimer;
		m_ackTimer = 0;
	}

	if (!m_closed && m_state != 8) {
		m_stateLock.lock();
		m_state = 8;
		m_stateLock.unlock();

		m_cond.lock();
		m_condFlag = 1;
		m_cond.signal();
		m_cond.unlock();

		m_retransmitThread.join();

		m_recvLock.lock();
		while (!m_recvQueue.empty()) {
			TrpRecvChunk *rc = m_recvQueue.back();
			if (rc->data != 0)
				gk_free(rc->data);
			gk_free(rc);
			m_recvQueue.pop_back();
		}
		m_recvLock.unlock();

		m_sendLock.lock();
		while (!m_sendQueue.empty()) {
			TrpSendChunk *sc = m_sendQueue.back();
			if (sc->timer != 0)
				delete sc->timer;
			gk_free(sc->data);
			gk_free(sc);
			m_sendQueue.pop_back();
		}
		m_packetSender = 0;
		m_sendLock.unlock();

		m_stateLock.lock();
		m_closed = true;
		m_stateLock.unlock();
	}
}

TrpSocket::TrpSocket(uint32_t mtu, uint32_t recvBufSize, uint32_t sendBufSize)
	: m_remotePort(0),
	  m_remoteIp(),
	  m_acceptCb(0),
	  m_recvCb(0),
	  m_userData(0),
	  m_packetSender(0),
	  m_retransmitThread(std::string(""), 0, 0, 0x8000),
	  m_condLock(),
	  m_cond(&m_condLock),
	  m_condFlag(0),
	  m_listenTimeout(0),
	  m_stateLock(),
	  m_clients(),
	  m_parent(0),
	  m_cookieSecret(0),
	  m_remoteTag(0),
	  m_localTag(0),
	  m_state(0),
	  m_srtt(0),
	  m_rttvar(0),
	  m_rto(0),
	  m_peerRwnd(0),
	  m_nextSendTsn(0),
	  m_lastSentTsn(0),
	  m_cumRecvTsn(0),
	  m_lastAckTsn(0),
	  m_ackTimer(0),
	  m_maxInStreams(0),
	  m_maxOutStreams(0),
	  m_mtu(0),
	  m_badLenCount(0),
	  m_unknownChunkCount(0),
	  m_badIpCount(0),
	  m_badStateCount(0),
	  m_badInitCount(0),
	  m_badCookieCount(0),
	  m_droppedCount(0),
	  m_badTagCount(0),
	  m_recvBufSize(recvBufSize),
	  m_recvLock(),
	  m_recvQueue(),
	  m_sendBufSize(sendBufSize),
	  m_sendLock(),
	  m_sendQueue(),
	  m_closed(false)
{
	m_cookieSecret = static_cast<uint32_t>(rand());
	m_state = 0;
	m_rto = 300;
	uint32_t initTsn = static_cast<uint32_t>(rand());
	m_localTag = initTsn;
	m_nextSendTsn = initTsn;
	m_lastSentTsn = initTsn - 1;
	m_mtu = mtu;
	m_maxInStreams = 100;
	m_maxOutStreams = 100;
	m_lastAckTsn = 0;
	m_ackTimer = new GaikaiStopwatch(GaikaiTimer::UNIT_MILLISECONDS);
	memset(m_cookie, 0, sizeof(m_cookie));
	memset(m_name, 0, sizeof(m_name));
}

int TrpSocket::close()
{
	closeInternal();
	return 0;
}

TrpSocket::~TrpSocket()
{
	closeInternal();
}

int TrpSocket::connect(const IpAddress &ip, uint16_t port, uint16_t localPort, uint16_t udpEncapPort, ReliableRecvCallback recvCb, void *userData)
{
	(void)localPort;
	(void)udpEncapPort;
	std::stringstream ss;

	m_remoteIp = ip;
	m_remotePort = port;
	m_userData = userData;
	m_recvCb = recvCb;
	m_state = 1;

	for (int attempt = 0; attempt < 8; ++attempt) {
		memset(g_trpInitBuf, 0, sizeof(g_trpInitBuf));
		g_trpInitBuf[13] = 1;
		g_trpInitBuf[14] = 0;
		uint16_t len20 = gk_hton16(20);
		uint32_t netTag = gk_hton32(m_localTag);
		uint32_t netRwnd = gk_hton32(m_recvBufSize);
		uint16_t netOut = gk_hton16(static_cast<uint16_t>(m_maxOutStreams));
		uint16_t netIn = gk_hton16(static_cast<uint16_t>(m_maxInStreams));
		uint32_t netTsn = gk_hton32(m_nextSendTsn);
		memcpy(g_trpInitBuf + 15, &len20, 2);
		memcpy(g_trpInitBuf + 17, &netTag, 4);
		memcpy(g_trpInitBuf + 21, &netRwnd, 4);
		memcpy(g_trpInitBuf + 25, &netOut, 2);
		memcpy(g_trpInitBuf + 27, &netIn, 2);
		memcpy(g_trpInitBuf + 29, &netTsn, 4);

		sendRaw(g_trpInitBuf, sizeof(g_trpInitBuf));

		double timeoutMs = static_cast<double>(m_rto);
		GaikaiTimer timer(GaikaiTimer::UNIT_MILLISECONDS, timeoutMs);
		m_cond.lock();
		int signaled = 0;
		while (!timer.isExpired() && !(signaled = m_condFlag)) {
			int remMs = static_cast<int>(timeoutMs - timer.elapsed());
			m_cond.timedWait(remMs + 1);
		}
		m_condFlag = 0;
		m_cond.unlock();
		if (signaled != 0)
			break;
	}

	if (m_state != 2)
		return -5;

	for (int attempt = 0; attempt < 8; ++attempt) {
		memset(g_trpCookieEchoBuf, 0, sizeof(g_trpCookieEchoBuf));
		uint32_t netTag = gk_hton32(m_remoteTag);
		memcpy(g_trpCookieEchoBuf + 1, &netTag, 4);
		g_trpCookieEchoBuf[13] = 10;
		g_trpCookieEchoBuf[14] = 0;
		uint16_t len36 = gk_hton16(36);
		memcpy(g_trpCookieEchoBuf + 15, &len36, 2);
		memcpy(g_trpCookieEchoBuf + 17, m_cookie, 32);

		sendRaw(g_trpCookieEchoBuf, sizeof(g_trpCookieEchoBuf));

		double timeoutMs = static_cast<double>(m_rto);
		GaikaiTimer timer(GaikaiTimer::UNIT_MILLISECONDS, timeoutMs);
		m_cond.lock();
		int signaled = 0;
		while (!timer.isExpired() && !(signaled = m_condFlag)) {
			int remMs = static_cast<int>(timeoutMs - timer.elapsed());
			m_cond.timedWait(remMs + 1);
		}
		m_condFlag = 0;
		m_cond.unlock();
		if (signaled != 0)
			break;
	}

	if (m_state == 3) {
		ss << "trpClient" << ":" << port;
		m_retransmitThread.setName(ss.str());
		m_retransmitThread.start(retransmitThreadProc, this);
		return 0;
	}
	return -5;
}

int TrpSocket::listen(const IpAddress &ip, uint16_t port, int backlog, ReliableAcceptCallback acceptCb, ReliableRecvCallback recvCb, void *userData)
{
	(void)ip;
	(void)port;
	(void)backlog;
	m_remotePort = 0;
	m_listenTimeout = g_trpListenTimeout;
	m_acceptCb = acceptCb;
	m_userData = userData;
	m_recvCb = recvCb;
	return 0;
}

int TrpSocket::send(const void *data, size_t len, uint16_t streamId, bool unordered)
{
	(void)unordered;
	return sendData(static_cast<const char *>(data), len, streamId);
}

int TrpSocket::shutdown()
{
	return 0;
}

void TrpSocket::receivePacket(const void *data, size_t len, const IpAddress &ip, uint16_t port)
{
	uint8_t portBytes[2];
	memcpy(portBytes, &port, 2);
	uint16_t hostPort = gk_readBE16(portBytes);
	processPacket(const_cast<uint8_t *>(static_cast<const uint8_t *>(data)), len, ip, hostPort);
}

void TrpSocket::setCallbacks(void *sender, void *unused)
{
	(void)unused;
	m_packetSender = static_cast<SctpPacketSender *>(sender);
}

void TrpSocket::getName(char *outBuf)
{
	size_t n = strlen(outBuf);
	if (n > 20)
		n = 20;
	strncpy(m_name, outBuf, n);
}

bool TrpSocket::setMtu(uint32_t mtu)
{
	m_mtu = mtu;
	return true;
}

void *TrpSocket::retransmitThreadProc(void *arg)
{
	TrpSocket *self = static_cast<TrpSocket *>(arg);
	if (self != 0) {
		while (true) {
			int sleepMs = 300;
			self->m_sendLock.lock();
			if (self->m_peerRwnd != 0) {
				for (size_t i = 0; i < self->m_sendQueue.size(); ++i) {
					TrpSendChunk *sc = self->m_sendQueue[i];
					if (self->m_peerRwnd == 0)
						break;
					if (sc->acked == 0) {
						int rem = self->m_rto - static_cast<int>(sc->timer->elapsed());
						if (rem <= 0 || sc->sendCount == 0) {
							self->retransmitChunk(sc, static_cast<int>(i));
							rem = self->m_rto;
						}
						if (rem < sleepMs)
							sleepMs = rem;
					}
				}
			} else if (!self->m_sendQueue.empty()) {
				int active = 0;
				for (size_t i = 0; i < self->m_sendQueue.size(); ++i) {
					TrpSendChunk *sc = self->m_sendQueue[i];
					if (sc->acked == 0) {
						int rem = self->m_rto - static_cast<int>(sc->timer->elapsed());
						if (rem > 0) {
							++active;
							if (rem < sleepMs)
								sleepMs = rem;
						}
					}
				}
				if (!self->m_sendQueue.empty() && active == 0) {
					self->retransmitChunk(self->m_sendQueue[0], 0);
					sleepMs = self->m_rto;
				}
			}
			self->m_sendLock.unlock();

			double waitMs = static_cast<double>(sleepMs);
			GaikaiTimer timer(GaikaiTimer::UNIT_MILLISECONDS, waitMs);
			self->m_cond.lock();
			while (!timer.isExpired() && self->m_condFlag == 0) {
				int remMs = static_cast<int>(waitMs - timer.elapsed());
				self->m_cond.timedWait(remMs + 1);
			}
			self->m_condFlag = 0;
			self->m_cond.unlock();

			self->m_stateLock.lock();
			if (self->m_state == 8) {
				self->m_stateLock.unlock();
				break;
			}
			self->m_stateLock.unlock();
		}
	}
	return 0;
}
