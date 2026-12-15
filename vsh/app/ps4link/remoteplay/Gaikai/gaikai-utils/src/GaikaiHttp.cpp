#include "GaikaiHttp.h"

#include "GaikaiHttpVita.h"

static std::string s_emptyProxy = "";
static std::string s_emptyUserAgent = "";

GaikaiHttp::GaikaiHttp()
	: m_impl(NULL)
{
	m_impl = new GaikaiHttpVita();
}

GaikaiHttp::~GaikaiHttp()
{
	if (m_impl != NULL) {
		delete m_impl;
	}
	m_impl = NULL;
}

bool GaikaiHttp::init()
{
	if (m_impl != NULL) {
		return m_impl->init();
	}
	return false;
}

bool GaikaiHttp::reset()
{
	if (m_impl != NULL) {
		return m_impl->reset();
	}
	return false;
}

int GaikaiHttp::get(const std::string &url, const StringMap &params)
{
	if (m_impl != NULL && !url.empty()) {
		return m_impl->get(url, params);
	}
	return -1;
}

int GaikaiHttp::post(const std::string &url, const void *body, size_t bodySize, const StringMap &params)
{
	if (m_impl != NULL && !url.empty()) {
		return m_impl->post(url, body, bodySize, params);
	}
	return -1;
}

bool GaikaiHttp::setHeader(const std::string &name, const std::string &value)
{
	if (m_impl == NULL) {
		return false;
	}
	m_impl->setHeader(name, value);
	return true;
}

bool GaikaiHttp::removeHeader(const std::string &name)
{
	if (m_impl == NULL) {
		return false;
	}
	m_impl->removeHeader(name);
	return true;
}

void GaikaiHttp::setConnectTimeout(unsigned int timeoutUs)
{
	if (m_impl != NULL) {
		m_impl->setConnectTimeout(timeoutUs);
	}
}

void GaikaiHttp::setSendTimeout(unsigned int timeoutUs)
{
	if (m_impl != NULL) {
		m_impl->setSendTimeout(timeoutUs);
	}
}

void GaikaiHttp::setRecvTimeout(unsigned int timeoutUs)
{
	if (m_impl != NULL) {
		m_impl->setRecvTimeout(timeoutUs);
	}
}

bool GaikaiHttp::isReady()
{
	if (m_impl != NULL) {
		return m_impl->isReady();
	}
	return false;
}

const char *GaikaiHttp::getBody()
{
	if (m_impl != NULL) {
		return m_impl->getBody();
	}
	return NULL;
}

size_t GaikaiHttp::getBodySize()
{
	if (m_impl != NULL) {
		return m_impl->getBodySize();
	}
	return 0;
}

int GaikaiHttp::getErrorCode()
{
	if (m_impl != NULL) {
		return m_impl->getErrorCode();
	}
	return 0;
}

std::string GaikaiHttp::getResponseHeader(const std::string &name)
{
	if (m_impl != NULL) {
		return m_impl->getResponseHeader(name);
	}
	return "";
}

void GaikaiHttp::abort()
{
	if (m_impl != NULL) {
		m_impl->abort();
	}
}

std::string GaikaiHttp::getLastErrorString()
{
	if (m_impl != NULL) {
		m_impl->getLastErrorString();
	}
	return "";
}

bool GaikaiHttp::isSupported()
{
	return true;
}
