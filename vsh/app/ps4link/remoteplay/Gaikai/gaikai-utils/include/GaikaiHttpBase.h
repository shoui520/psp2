#ifndef GAIKAI_UTILS_GAIKAI_HTTP_BASE_H
#define GAIKAI_UTILS_GAIKAI_HTTP_BASE_H

#include <stddef.h>
#include <map>
#include <string>
#include <utility>
#include <vector>

class GaikaiHttpBase {
public:
	typedef std::map<std::string, std::string> StringMap;
	typedef std::pair<char *, size_t> BodyChunk;

	GaikaiHttpBase();
	virtual ~GaikaiHttpBase();

	virtual bool init() = 0;
	virtual bool reset();
	virtual int get(const std::string &url, const StringMap &params) = 0;
	virtual int post(const std::string &url, const void *body, size_t bodySize, const StringMap &params) = 0;
	virtual std::string getResponseHeader(std::string name) = 0;
	virtual bool isReady() { return true; }
	virtual void setHeader(const std::string &name, const std::string &value);
	virtual bool removeHeader(const std::string &name);
	virtual void setConnectTimeout(unsigned int timeoutUs);
	virtual void setSendTimeout(unsigned int timeoutUs);
	virtual void setRecvTimeout(unsigned int timeoutUs);
	virtual void abortImpl();
	virtual std::string getLastErrorString() = 0;
	virtual void clearBody();
	virtual bool setHeaders() = 0;

	void abort();
	void appendBodyChunk(const char *data, size_t size);
	void finalizeBody();

	const char *getBody() const { return m_body; }
	size_t getBodySize() const { return m_bodySize; }
	int getErrorCode() const { return m_errorCode; }

protected:
	bool m_aborted;
	int m_errorCode;
	StringMap m_headers;
	char *m_body;
	size_t m_bodySize;
	std::vector<BodyChunk> m_chunks;
};

#endif
