#ifndef GAIKAI_CLIENT_HTTP_STATE_BASE_H
#define GAIKAI_CLIENT_HTTP_STATE_BASE_H

#include "ClientFsmBase.h"
#include "GaikaiHttp.h"

#include <stddef.h>
#include <string>

class HttpStateBase : public ClientFsmState {
public:
	HttpStateBase(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual ~HttpStateBase();

	virtual void abort();

	std::string formatErrorJson(
		const std::string &eventHeader,
		const std::string &url,
		int returnCode,
		const std::string &httpError);
	std::string httpGet(const std::string &url, const GaikaiHttp::StringMap &params);
	std::string httpPost(
		const std::string &url,
		const void *body,
		size_t bodySize,
		const GaikaiHttp::StringMap &params,
		const char *certFile = 0,
		const char *keyFile = 0,
		const char *password = 0);

protected:
	GaikaiHttp m_http;
	int m_statusCode;
	bool m_requestSucceeded;
};

#endif
