#ifndef GAIKAI_CLIENT_MEDIA_PACKET_QUEUE_H
#define GAIKAI_CLIENT_MEDIA_PACKET_QUEUE_H

#include "CriticalSection.h"
#include "GaikaiCondition.h"
#include "GaikaiLog.h"
#include "GaikaiTimer.h"

#include <list>
#include <stdint.h>
#include <string>

class MediaHeader {
public:
	virtual ~MediaHeader() {}
};

class MediaPacket {
public:
	MediaPacket();
	MediaPacket(MediaHeader *header, uint8_t *data, uint32_t size);
	~MediaPacket();

	MediaPacket &operator=(MediaPacket &other);

	uint32_t m_size;
	uint8_t *m_data;
	MediaHeader *m_header;
};

class MediaPacketQueue {
public:
	explicit MediaPacketQueue(int logIntervalMs);
	virtual ~MediaPacketQueue();

	int init(const char *name, uint32_t maxSize);
	void deletePacket(MediaPacket *pkt, bool deleteHeader);
	int eraseRange(std::list<MediaPacket *> &list,
		std::list<MediaPacket *>::iterator first,
		std::list<MediaPacket *>::iterator last);
	void flush();
	void clear();
	int flushLocked(std::list<MediaPacket *> &list);
	void pushLocked(MediaPacket *pkt);
	MediaPacket *createPacket(MediaHeader *header, uint8_t *data, uint32_t size);
	void add(MediaHeader *header, uint8_t *data, uint32_t size, int *flushedCount);
	int pop(MediaPacket &out, int timeoutMs);

private:
	GaikaiLog *m_log;
	std::string m_name;
	CriticalSection m_lock;
	GaikaiCondition m_cond;
	uint32_t m_size;
	uint32_t m_maxSize;
	std::list<MediaPacket *> m_list;
	bool m_logStats;
	GaikaiStopwatch *m_timer;
	uint32_t m_maxPacketSize;
	uint32_t m_maxQueueSize;
};

#endif
