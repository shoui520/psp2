#include "AudioOutVita.h"
#include "CriticalSection.h"
#include "GaikaiEvent.h"
#include "Thread.h"

#include <audioout.h>
#include <iostream>
#include <kernel/threadmgr.h>
#include <string.h>

class AudioMutex {
public:
	AudioMutex() : m_cs() {}
	~AudioMutex() {}

	void lock() { m_cs.lock(); }
	void unlock() { m_cs.unlock(); }

private:
	CriticalSection m_cs;
};

class AudioAutoLock {
public:
	AudioAutoLock(AudioMutex *mutex) : m_mutex(mutex) { m_mutex->lock(); }
	~AudioAutoLock() { m_mutex->unlock(); }

private:
	AudioMutex *m_mutex;
};

class AudioRingBuffer {
public:
	AudioRingBuffer(size_t capacity)
		: m_buf(new char[capacity])
		, m_capacity(capacity)
		, m_readPos(0)
		, m_writePos(0)
		, m_used(0)
		, m_mutex()
	{
	}

	~AudioRingBuffer()
	{
		delete[] m_buf;
		m_buf = 0;
	}

	size_t freeSpace() const { return m_capacity - m_used; }
	size_t usedSpace() const { return m_used; }

	bool write(const char *data, size_t size, char **outPtr)
	{
		AudioAutoLock lock(&m_mutex);
		if (size > freeSpace())
			return false;
		if (outPtr)
			*outPtr = m_buf + m_writePos;
		if (m_writePos + size > m_capacity) {
			size_t first = m_capacity - m_writePos;
			memcpy(m_buf + m_writePos, data, first);
			m_writePos = 0;
			size -= first;
			data += first;
			m_used += first;
		}
		memcpy(m_buf + m_writePos, data, size);
		m_writePos = (m_writePos + size) % m_capacity;
		m_used += size;
		return true;
	}

	bool read(char *data, size_t size)
	{
		AudioAutoLock lock(&m_mutex);
		if (size > usedSpace())
			return false;
		if (m_readPos + size > m_capacity) {
			size_t first = m_capacity - m_readPos;
			if (data)
				memcpy(data, m_buf + m_readPos, first);
			m_readPos = 0;
			size -= first;
			data += first;
			m_used -= first;
		}
		if (data)
			memcpy(data, m_buf + m_readPos, size);
		m_readPos = (m_readPos + size) % m_capacity;
		m_used -= size;
		return true;
	}

private:
	char *m_buf;
	size_t m_capacity;
	size_t m_readPos;
	size_t m_writePos;
	size_t m_used;
	AudioMutex m_mutex;
};

class AudioOutVita {
public:
	AudioOutVita(int channels)
		: m_thread(std::string("AudioOut Thread"), 0, 0, 0)
		, m_event(false, 0)
		, m_chunkSize((size_t)(channels << 9))
		, m_ringCapacity((m_chunkSize + 5759) & ~(m_chunkSize - 1))
		, m_ring(m_ringCapacity)
		, m_running(false)
	{
		size_t prefillSize = (m_chunkSize + 3839) & ~(m_chunkSize - 1);
		char silence[prefillSize];
		memset(silence, 0, prefillSize);
		m_ring.write(silence, prefillSize, 0);
		m_running = true;
		m_thread.start(threadEntry, this);
	}

	~AudioOutVita()
	{
		m_running = false;
		m_thread.join();
		sceAudioOutReleasePort(m_port);
		m_port = -1;
	}

	int openPort(int freq)
	{
		m_port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, 256, freq, SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
		return m_port >= 0 ? 0 : -1;
	}

	int write(const char *data, size_t size)
	{
		if (m_port < 0)
			return 0;
		while (m_ring.freeSpace() < size) {
			sceKernelDelayThread(1000);
		}
		m_ring.write(data, size, 0);
		m_event.set();
		return 0;
	}

	void threadLoop()
	{
		size_t chunk = m_chunkSize;
		const int numBufs = 3;
		int bufIdx = 0;
		char bufs[numBufs * chunk];
		while (m_running) {
			if (m_event.timedWait(100)) {
				m_event.reset();
				while (m_ring.usedSpace() >= m_chunkSize) {
					m_ring.read(bufs + chunk * bufIdx, m_chunkSize);
					void *outBuf = bufs + chunk * bufIdx;
					bufIdx++;
					if (bufIdx == numBufs)
						bufIdx = 0;
					int ret = sceAudioOutOutput(m_port, outBuf);
					if (ret < 0)
						break;
				}
			}
		}
	}

	static void *threadEntry(void *arg)
	{
		((AudioOutVita *)arg)->threadLoop();
		return 0;
	}

private:
	GaikaiThread m_thread;
	GaikaiEvent m_event;
	size_t m_chunkSize;
	size_t m_ringCapacity;
	AudioRingBuffer m_ring;
	int m_port;
	bool m_running;
};

static AudioOutVita *s_audioOut = 0;

int audioOutInit(int freq, int channels)
{
	s_audioOut = new AudioOutVita(channels);
	return s_audioOut->openPort(freq);
}

int audioOutWrite(char *data, size_t size)
{
	return s_audioOut->write(data, size);
}

int audioOutTerm()
{
	if (s_audioOut) {
		delete s_audioOut;
	}
	return 0;
}
