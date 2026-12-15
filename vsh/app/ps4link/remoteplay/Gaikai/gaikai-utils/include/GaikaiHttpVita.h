#ifndef GAIKAI_UTILS_GAIKAI_HTTP_VITA_H
#define GAIKAI_UTILS_GAIKAI_HTTP_VITA_H

#include "GaikaiHttpBase.h"

#include <stdint.h>

class GaikaiLog;

class GaikaiHttpVita : public GaikaiHttpBase {
public:
	GaikaiHttpVita();
	virtual ~GaikaiHttpVita();

	virtual bool init();
	virtual int get(const std::string &url, const StringMap &params);
	virtual int post(const std::string &url, const void *body, size_t bodySize, const StringMap &params);
	virtual std::string getResponseHeader(std::string name);
	virtual void setConnectTimeout(unsigned int timeoutUs);
	virtual void setSendTimeout(unsigned int timeoutUs);
	virtual void setRecvTimeout(unsigned int timeoutUs);
	virtual void abortImpl();
	virtual std::string getLastErrorString();
	virtual bool setHeaders();
	virtual int getStatusCode();

private:
	std::string buildUrl(const std::string &url, const StringMap &params);
	int sendRequest(int method, const std::string &url, const void *body, size_t bodySize, const StringMap &params);
	static int sslCallback(unsigned int verifyErr, void *const sslCert[], int certNum, void *userArg);

	GaikaiLog *m_log;
	bool m_initialized;
	int m_tmplId;
	int m_connId;
	int m_reqId;
	int m_statusCode;
	int m_lastError;
	uint32_t m_sendTimeoutUs;
	uint32_t m_recvTimeoutUs;
	uint32_t m_connectTimeoutUs;
};

#endif
