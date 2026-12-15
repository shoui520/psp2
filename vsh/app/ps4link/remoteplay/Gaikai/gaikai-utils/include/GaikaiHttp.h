#ifndef GAIKAI_UTILS_GAIKAI_HTTP_H
#define GAIKAI_UTILS_GAIKAI_HTTP_H

#include "GaikaiHttpBase.h"

class GaikaiHttp {
public:
	typedef GaikaiHttpBase::StringMap StringMap;

	GaikaiHttp();
	~GaikaiHttp();

	bool init();
	bool reset();
	int get(const std::string &url, const StringMap &params);
	int post(const std::string &url, const void *body, size_t bodySize, const StringMap &params);
	bool setHeader(const std::string &name, const std::string &value);
	bool removeHeader(const std::string &name);
	void setConnectTimeout(unsigned int timeoutUs);
	void setSendTimeout(unsigned int timeoutUs);
	void setRecvTimeout(unsigned int timeoutUs);
	bool isReady();
	const char *getBody();
	size_t getBodySize();
	int getErrorCode();
	std::string getResponseHeader(const std::string &name);
	void abort();
	std::string getLastErrorString();
	static bool isSupported();

private:
	GaikaiHttpBase *m_impl;
};

#endif
