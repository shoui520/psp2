#ifndef SKYHOOK_REST_CLIENT_H
#define SKYHOOK_REST_CLIENT_H

#include "wps_spi.h"

#include <memory>
#include <string>

namespace WPS {

struct ServerConfig {
	std::string url;
	std::string userAgent;
	std::string proxyHost;
	std::string proxyUser;
	std::string proxyPassword;
	uint32_t proxyPort;

	/* 0x8104c978 */
	ServerConfig()
		: url()
		, userAgent()
		, proxyHost()
		, proxyUser()
		, proxyPassword()
		, proxyPort(0)
	{
	}

	/* 0x8104c9bc */
	~ServerConfig() {}

	/* 0x8104ca00 */
	ServerConfig(const ServerConfig &other)
		: url(other.url)
		, userAgent(other.userAgent)
		, proxyHost(other.proxyHost)
		, proxyUser(other.proxyUser)
		, proxyPassword(other.proxyPassword)
		, proxyPort(other.proxyPort)
	{
	}
};

/* vtable 0x81081f90 */
class HttpRequest : public SPI::CallbackTarget {
public:
	/* 0x81019750, 0x8101978a */
	explicit HttpRequest(const char *loggerName);
	/* 0x81048780 */
	virtual ~HttpRequest()
	{
		delete _doneEvent;
		delete _xhr;
	}

	virtual void onComplete() = 0;
	virtual void onError(int errorCode) = 0;
	virtual void onData(const char *data, size_t len) = 0;

	/* 0x81019734 */
	void wait();
	/* 0x81019744 */
	void abort();

protected:
	Logger _logger;
	SPI::XmlHttpRequest *_xhr;
	SPI::Event *_doneEvent;
	std::auto_ptr<SPI::Event> _reservedEvent;
	size_t _bytesReceived;
	unsigned long _startTime;

private:
	/* 0x8101941a */
	void onDataAvailable();
	/* 0x810194ee */
	void onRequestComplete();
	/* 0x810196ca */
	void onStateChange(SPI::XmlHttpRequest::ReadyState state);
	/* 0x8101971e */
	static void xhrCallback(SPI::XmlHttpRequest::ReadyState state, void *arg);

	friend class RESTClient;
};

/* vtable 0x810824dc */
class XmlRequest : public HttpRequest {
public:
	/* 0x81019792, 0x810197bc */
	explicit XmlRequest(const char *loggerName);
	/* 0x810487b8 */
	virtual ~XmlRequest() {}

	/* 0x810197f2 */
	virtual void onComplete();
	/* 0x810197c4 */
	virtual void onData(const char *data, size_t len);
	virtual void onXmlDocument(SPI::DOMDocument *doc) = 0;

protected:
	std::string _responseBody;
};

class RESTClient {
public:
	/* 0x81018ef8 */
	static void init();
	/* 0x81018f5e */
	static void term();
	/* 0x81018fae */
	static ServerConfig getServerConfig();
	/* 0x8101921c */
	static void post(const std::string &path, const std::string &body, HttpRequest *request);
	/* 0x810192a2 */
	static void getUrl(const std::string &baseUrl, const std::string &path, HttpRequest *request);
	/* 0x81019302 */
	static void get(const std::string &path, HttpRequest *request);
	/* 0x8101939e */
	static bool isHttps();
	/* 0x810193e8 */
	static bool isServerConfigured();
	/* 0x8101965e */
	static int mapXhrError(int xhrError);

private:
	/* 0x81018fde */
	static void registerXhrCallback(HttpRequest *request);
	/* 0x81018ffe */
	static void sendRequest(const std::string &url, SPI::XmlHttpRequest::Method method,
		const std::string &body, HttpRequest *request);
};

} /* namespace WPS */

#endif /* SKYHOOK_REST_CLIENT_H */
