#include "GaikaiHttpBase.h"

#include <string.h>

GaikaiHttpBase::GaikaiHttpBase()
	: m_aborted(false),
	  m_errorCode(0),
	  m_headers(),
	  m_body(NULL),
	  m_bodySize(0),
	  m_chunks()
{
}

void GaikaiHttpBase::clearBody()
{
	for (std::vector<BodyChunk>::iterator it = m_chunks.begin(); it != m_chunks.end(); ++it) {
		delete[] it->first;
		it->first = NULL;
	}
	m_chunks.clear();
	delete[] m_body;
	m_body = NULL;
	m_bodySize = 0;
}

GaikaiHttpBase::~GaikaiHttpBase()
{
	clearBody();
}

bool GaikaiHttpBase::reset()
{
	m_aborted = false;
	return true;
}

void GaikaiHttpBase::setHeader(const std::string &name, const std::string &value)
{
	m_headers[name] = value;
}

template std::string &std::map<std::string, std::string>::operator[](const std::string &);

bool GaikaiHttpBase::removeHeader(const std::string &name)
{
	if (m_headers.find(name) != m_headers.end()) {
		m_headers.erase(name);
		return true;
	}
	return false;
}

void GaikaiHttpBase::setConnectTimeout(unsigned int timeoutUs)
{
	(void)timeoutUs;
}

void GaikaiHttpBase::setSendTimeout(unsigned int timeoutUs)
{
	(void)timeoutUs;
}

void GaikaiHttpBase::setRecvTimeout(unsigned int timeoutUs)
{
	(void)timeoutUs;
}

void GaikaiHttpBase::abort()
{
	m_aborted = true;
	abortImpl();
}

void GaikaiHttpBase::abortImpl()
{
}

void GaikaiHttpBase::appendBodyChunk(const char *data, size_t size)
{
	char *copy = new char[size];
	memcpy(copy, data, size);
	m_bodySize += size;
	m_chunks.push_back(std::make_pair(copy, size));
}

void GaikaiHttpBase::finalizeBody()
{
	delete[] m_body;
	m_body = NULL;
	if (m_bodySize != 0) {
		m_body = new char[m_bodySize + 1];
		m_body[m_bodySize] = '\0';
		size_t offset = 0;
		for (std::vector<BodyChunk>::iterator it = m_chunks.begin(); it != m_chunks.end(); ++it) {
			memcpy(m_body + offset, it->first, it->second);
			offset += it->second;
		}
	}
}
