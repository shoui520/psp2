#include "MediaPacketQueue.h"

MediaPacket::MediaPacket()
	: m_size(0)
	, m_data(0)
	, m_header(0)
{
}

MediaPacket::MediaPacket(MediaHeader *header, uint8_t *data, uint32_t size)
	: m_size(size)
	, m_data(data)
	, m_header(header)
{
}

MediaPacket::~MediaPacket()
{
	if (m_data != 0) {
		delete[] m_data;
		m_data = 0;
	}
}

MediaPacket &MediaPacket::operator=(MediaPacket &other)
{
	m_data = other.m_data;
	m_size = other.m_size;
	m_header = other.m_header;
	other.m_data = 0;
	return *this;
}

MediaPacketQueue::MediaPacketQueue(int logIntervalMs)
	: m_log(GaikaiLog::getLogger(4))
	, m_name("Uninitialized")
	, m_lock()
	, m_cond(&m_lock)
	, m_size(0)
	, m_maxSize(0)
	, m_list()
	, m_logStats(false)
	, m_timer(new GaikaiStopwatch(GaikaiTimer::UNIT_MILLISECONDS, (double)logIntervalMs))
	, m_maxPacketSize(0)
	, m_maxQueueSize(0)
{
}

MediaPacketQueue::~MediaPacketQueue()
{
	delete m_timer;
}

int MediaPacketQueue::init(const char *name, uint32_t maxSize)
{
	m_name = name;
	m_maxSize = maxSize;
	m_size = 0;
	return 0;
}

void MediaPacketQueue::deletePacket(MediaPacket *pkt, bool deleteHeader)
{
	if (pkt == 0)
		return;
	if (deleteHeader && pkt->m_header != 0) {
		delete pkt->m_header;
		pkt->m_header = 0;
	}
	delete pkt;
}

int MediaPacketQueue::eraseRange(std::list<MediaPacket *> &list,
	std::list<MediaPacket *>::iterator first,
	std::list<MediaPacket *>::iterator last)
{
	int count = 0;
	for (std::list<MediaPacket *>::iterator it = first; it != last; ++it) {
		deletePacket(*it, true);
		++count;
	}
	list.erase(first, last);
	return count;
}

void MediaPacketQueue::flush()
{
	AutoLock lock(&m_lock);
	eraseRange(m_list, m_list.begin(), m_list.end());
	m_size = 0;
}

void MediaPacketQueue::clear()
{
	AutoLock lock(&m_lock);
	eraseRange(m_list, m_list.begin(), m_list.end());
	m_size = 0;
}

int MediaPacketQueue::flushLocked(std::list<MediaPacket *> &list)
{
	if (!list.empty())
		return eraseRange(m_list, m_list.begin(), m_list.end());
	return 0;
}

void MediaPacketQueue::pushLocked(MediaPacket *pkt)
{
	m_list.push_back(pkt);
	++m_size;
	if (m_size > m_maxQueueSize)
		m_maxQueueSize = m_size;
	m_cond.signal();
}

MediaPacket *MediaPacketQueue::createPacket(MediaHeader *header, uint8_t *data, uint32_t size)
{
	MediaPacket *pkt = new MediaPacket(header, data, size);
	if (pkt != 0)
		pkt->m_size = size;
	return pkt;
}

void MediaPacketQueue::add(MediaHeader *header, uint8_t *data, uint32_t size, int *flushedCount)
{
	if (size > m_maxPacketSize)
		m_maxPacketSize = size;

	MediaPacket *pkt = createPacket(header, data, size);
	AutoLock lock(&m_lock);
	if (m_logStats && m_timer->m_timer.isExpired()) {
		m_log->trace("%s : %s queue size is %u", "add", m_name.c_str(), m_size);
		m_log->trace("Max packet size = %d", m_maxPacketSize);
		m_log->trace("Max queue  size = %d", m_maxQueueSize);
		m_timer->reset();
	}
	if (pkt != 0)
		pushLocked(pkt);
	if (m_size > m_maxSize) {
		m_log->warn("=============================================");
		m_log->warn("%s : %s queue size is %u, flushing", "add", m_name.c_str(), m_size);
		int flushed = flushLocked(m_list);
		*flushedCount = flushed;
		m_size -= flushed;
		m_log->warn("%s : %s queue size is now %u", "add", m_name.c_str(), m_size);
		m_log->warn("=============================================");
	}
}

int MediaPacketQueue::pop(MediaPacket &out, int timeoutMs)
{
	MediaPacket *pkt = 0;
	{
		AutoLock lock(&m_lock);
		while (m_list.empty()) {
			if (!m_cond.timedWait(timeoutMs))
				return 0;
		}
		pkt = m_list.front();
		m_list.pop_front();
		--m_size;
	}
	out = *pkt;
	deletePacket(pkt, false);
	return (int)m_size + 1;
}
