#include "Crypt.h"

#include <string.h>
#include <string>

CryptWorker::CryptWorker(unsigned char *buf, unsigned int bufSize, unsigned int blockSize,
	CryptEncryptFunc encryptFunc, const unsigned char *key, const unsigned char *iv)
	: m_buf(buf)
	, m_bufSize(bufSize)
	, m_blockSize(blockSize)
	, m_encryptFunc(encryptFunc)
	, m_generatedPos(0)
	, m_targetPos(0)
	, m_requestCs()
	, m_requestCond(&m_requestCs)
	, m_doneCs()
	, m_doneCond(&m_doneCs)
	, m_stop(false)
{
	m_thread = new GaikaiThread(std::string("crypt thread"), 8, 0, 0x8000);
	m_thread->start(this);
	memcpy(m_key, key, 16);
	memcpy(m_counter, iv, 16);
}

void CryptWorker::requestUpTo(uint64_t pos)
{
	m_requestCond.lock();
	m_targetPos = pos;
	m_requestCond.broadcast();
	m_requestCond.unlock();
}

uint64_t CryptWorker::waitFor(uint64_t pos)
{
	m_doneCond.lock();
	uint64_t cur = m_generatedPos;
	if (cur < pos) {
		m_doneCond.wait();
	}
	m_doneCond.unlock();
	return cur;
}

void CryptWorker::incrementCounter()
{
	for (unsigned int i = 0; i < 16; ++i) {
		if (++m_counter[i] != 0) {
			break;
		}
	}
}

void CryptWorker::run()
{
	bool stopping = false;
	do {
		m_requestCond.lock();
		if (stopping || m_stop) {
			stopping = true;
		} else if (m_generatedPos == m_targetPos) {
			m_requestCond.wait();
		}
		if (m_stop) {
			stopping = true;
		}
		m_requestCond.unlock();
		if (m_stop) {
			break;
		}
		unsigned char *blockPtr = m_buf + (m_generatedPos % m_bufSize);
		for (unsigned char *p = blockPtr; p < blockPtr + m_blockSize; p += 16) {
			memcpy(p, m_counter, 16);
			incrementCounter();
		}
		m_encryptFunc(blockPtr, m_blockSize, m_key);
		m_doneCond.lock();
		m_generatedPos += m_blockSize;
		m_doneCond.broadcast();
		m_doneCond.unlock();
	} while (!stopping);
}

CryptWorker::~CryptWorker()
{
	m_stop = true;
	m_requestCond.lock();
	m_requestCond.broadcast();
	m_requestCond.unlock();
	m_doneCond.lock();
	m_doneCond.broadcast();
	m_doneCond.unlock();
	m_thread->join();
	if (m_thread != NULL) {
		delete m_thread;
	}
}
