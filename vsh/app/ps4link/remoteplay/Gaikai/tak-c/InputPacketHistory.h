#ifndef GAIKAI_TAKC_INPUT_PACKET_HISTORY_H
#define GAIKAI_TAKC_INPUT_PACKET_HISTORY_H

#include "InputCodec.h"
#include <deque>
#include <stddef.h>
#include <stdint.h>

class TakionConnection;

class InputHeader {
public:
	virtual ~InputHeader() {}
	virtual uint16_t getStartSeq() const { return 0; }
	virtual uint16_t getCount() const { return 0; }
	virtual void setStartSeq(uint16_t seq) {}
	virtual uint16_t getFlags() const { return 0; }
	virtual void setCount(uint16_t count) {}
};

struct InputPacketEntry {
	uint8_t data[36];
	uint32_t size;
};

class InputPacketHistory {
public:
	InputPacketHistory(uint32_t maxHistory, TakionConnection *conn);
	~InputPacketHistory();

	int serialize(InputHeader *hdr, uint8_t *outBuf, size_t maxSize);
	static uint16_t nextSeq(int *seq);
	int encodeInput(const InputEvent *ev, InputHeader *hdr, uint8_t *outBuf, size_t maxSize);

private:
	uint32_t m_maxHistory;
	int m_inputSeq;
	int m_motionSeq;
	std::deque<InputPacketEntry> m_history;
	TakionConnection *m_connection;
};

#endif
