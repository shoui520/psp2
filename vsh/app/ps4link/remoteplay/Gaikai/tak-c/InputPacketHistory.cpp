#include "InputPacketHistory.h"
#include "TakionConnection.h"
#include <limits>
#include <string.h>

static int g_maxInputSeq = std::numeric_limits<uint16_t>::max();

InputPacketHistory::InputPacketHistory(uint32_t maxHistory, TakionConnection *conn)
	: m_maxHistory(maxHistory),
	  m_inputSeq(-1),
	  m_motionSeq(-1),
	  m_history(),
	  m_connection(conn)
{
}

InputPacketHistory::~InputPacketHistory()
{
}

int InputPacketHistory::serialize(InputHeader *hdr, uint8_t *outBuf, size_t maxSize)
{
	if (m_inputSeq < 0) {
		hdr->setStartSeq(0);
		hdr->setCount(0);
		return 0;
	}

	hdr->setStartSeq(static_cast<uint16_t>(m_inputSeq));
	hdr->setCount(static_cast<uint16_t>(m_history.size()));

	size_t written = 0;
	for (std::deque<InputPacketEntry>::iterator it = m_history.begin(); it != m_history.end(); ++it) {
		if (written + it->size > maxSize)
			return -1;
		memcpy(outBuf + written, it->data, it->size);
		written += it->size;
	}
	return static_cast<int>(written);
}

uint16_t InputPacketHistory::nextSeq(int *seq)
{
	if (*seq < g_maxInputSeq) {
		*seq = *seq + 1;
		return static_cast<uint16_t>(*seq);
	}
	*seq = 0;
	return 0;
}

int InputPacketHistory::encodeInput(const InputEvent *ev, InputHeader *hdr, uint8_t *outBuf, size_t maxSize)
{
	if (ev->type == 5) {
		int len = m_connection->getCodec()->encodeInputEvent(ev, outBuf, static_cast<unsigned int>(maxSize));
		if (len < 0)
			return len;
		uint16_t seq = nextSeq(&m_motionSeq);
		hdr->setStartSeq(seq);
		hdr->setCount(1);
		return len;
	}

	InputPacketEntry entry;
	int len = m_connection->getCodec()->encodeInputEvent(ev, entry.data, 33);
	if (len < 0)
		return len;

	entry.size = static_cast<uint32_t>(len);
	nextSeq(&m_inputSeq);
	m_history.push_front(entry);
	if (m_history.size() > m_maxHistory)
		m_history.pop_back();
	return serialize(hdr, outBuf, maxSize);
}
