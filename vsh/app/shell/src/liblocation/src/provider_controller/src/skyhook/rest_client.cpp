#include "rest_client.h"

namespace WPS {

namespace {

ServerConfig *g_serverConfig = 0;
SPI::Mutex *g_configMutex = 0;

template <size_t N>
bool startsWith(const std::string &str, const char (&prefix)[N])
{
	return str.compare(0, N - 1, prefix) == 0;
}

} /* namespace */

/* 0x81018ef8 */
void RESTClient::init()
{
	if (g_serverConfig == 0) {
		g_serverConfig = new ServerConfig();
		g_serverConfig->url = "https://api.skyhookwireless.com/wps2";
		g_serverConfig->userAgent = "WPS API (4.7.7.30)";
		g_serverConfig->proxyPort = 0;
		g_configMutex = SPI::Mutex::newInstance();
	}
}

/* 0x81018f5e */
void RESTClient::term()
{
	if (g_serverConfig != 0) {
		delete g_configMutex;
		g_configMutex = 0;
		delete g_serverConfig;
		g_serverConfig = 0;
	}
}

/* 0x81018fae */
ServerConfig RESTClient::getServerConfig()
{
	SPI::Mutex *mutex = g_configMutex;
	mutex->lock();
	ServerConfig copy(*g_serverConfig);
	mutex->unlock();
	return copy;
}

/* 0x81018fde */
void RESTClient::registerXhrCallback(HttpRequest *request)
{
	request->_xhr->setListener(&HttpRequest::xhrCallback,
		reinterpret_cast<void *>(request->registerCallback()));
}

/* 0x81018ffe */
void RESTClient::sendRequest(const std::string &url, SPI::XmlHttpRequest::Method method,
	const std::string &body, HttpRequest *request)
{
	Logger logger("WPS.API.RESTClient");

	registerXhrCallback(request);
	ServerConfig config = getServerConfig();

	if (!config.proxyHost.empty()) {
		if (logger.isDebugEnabled()) {
			logger.debug("opening request object for %s via %s:%u (%s/*)...",
				url.c_str(), config.proxyHost.c_str(),
				config.proxyPort, config.proxyUser.c_str());
		}
		request->_xhr->open(method, url, config.proxyHost,
			config.proxyPort, config.proxyUser, config.proxyPassword);
	} else {
		if (logger.isDebugEnabled())
			logger.debug("opening request object for %s...", url.c_str());
		request->_xhr->open(method, url);
	}

	if (!request->_doneEvent->wait(0)) {
		logger.error("problem opening");
		return;
	}

	if (!body.empty()) {
		if (logger.isInfoEnabled()) {
			logger.info("about to send HTTP POST request: %.*s",
				body.size(), body.data());
		}
		if (logger.isDebugEnabled())
			logger.debug("content length = %zu", body.size());
	} else {
		logger.debug("about to send HTTP GET request");
	}

	if (method == SPI::XmlHttpRequest::METHOD_POST) {
		request->_xhr->setRequestHeader("Content-Type", "text/xml");
		logger.debug("Content-Type: text/xml");
	}

	if (!config.userAgent.empty()) {
		request->_xhr->setRequestHeader("User-Agent", config.userAgent);
		if (logger.isDebugEnabled())
			logger.debug("User-Agent: %s", config.userAgent.c_str());
	}

	request->_startTime = SPI::getTickCountMs();
	request->_xhr->send(body);
}

/* 0x8101921c */
void RESTClient::post(const std::string &path, const std::string &body, HttpRequest *request)
{
	SPI::Mutex *mutex = g_configMutex;
	mutex->lock();
	ServerConfig config(*g_serverConfig);
	mutex->unlock();

	sendRequest(config.url + path, SPI::XmlHttpRequest::METHOD_POST, body, request);
}

/* 0x810192a2 */
void RESTClient::getUrl(const std::string &baseUrl, const std::string &path, HttpRequest *request)
{
	sendRequest(baseUrl + path, SPI::XmlHttpRequest::METHOD_GET, "", request);
}

/* 0x81019302 */
void RESTClient::get(const std::string &path, HttpRequest *request)
{
	SPI::Mutex *mutex = g_configMutex;
	mutex->lock();
	ServerConfig config(*g_serverConfig);
	mutex->unlock();

	sendRequest(config.url + path, SPI::XmlHttpRequest::METHOD_GET, "", request);
}

/* 0x8101939e */
bool RESTClient::isHttps()
{
	SPI::Mutex *mutex = g_configMutex;
	mutex->lock();
	bool result = (g_serverConfig->url.compare(0, 8, "https://", 8) == 0);
	mutex->unlock();
	return result;
}

/* 0x810193e8 */
bool RESTClient::isServerConfigured()
{
	SPI::Mutex *mutex = g_configMutex;
	mutex->lock();
	bool result = !g_serverConfig->url.empty();
	mutex->unlock();
	return result;
}

/* 0x8101941a */
void HttpRequest::onDataAvailable()
{
	const char *data = 0;
	size_t len = 0;

	_xhr->getResponseData(&data, &len);
	if (_logger.isInfoEnabled()) {
		std::string contentType = _xhr->getResponseHeader("Content-Type");
		_logger.debug("Content-Type: %s", contentType.c_str());
		if (startsWith(contentType, "text/"))
			_logger.info("received response data: %.*s", len, data);
	}
	_bytesReceived += len;
	onData(data, len);
}

/* 0x810194ee */
void HttpRequest::onRequestComplete()
{
	int status = _xhr->getStatusCode();
	if (_logger.isDebugEnabled()) {
		std::string statusText = _xhr->getStatusText();
		_logger.debug("server returned %d %s", status, statusText.c_str());
	}

	switch (status) {
	case 200: {
		size_t contentLength = SPI::strtoul(_xhr->getResponseHeader("Content-Length"));
		if (_bytesReceived == contentLength || static_cast<int>(contentLength) <= 0) {
			onComplete();
		} else {
			_logger.error("response size [%zu] doesn't match Content-Length [%zu]",
				_bytesReceived, contentLength);
			onError(99);
		}
		break;
	}
	case 401:
	case 403:
		_logger.error("request unauthorized");
		onError(4);
		break;
	case 407:
		_logger.error("proxy request unauthorized");
		onError(7);
		break;
	case 500:
		_logger.error("internal server error");
		onError(5);
		break;
	default:
		onError(5);
		break;
	}
}

/* 0x8101965e */
int RESTClient::mapXhrError(int xhrError)
{
	Logger logger("WPS.API.RESTClient");
	switch (xhrError) {
	case 0:
		return 0;
	case 6:
		logger.error("request timed out");
		return 10;
	default:
		logger.error("request failed (%d)", xhrError);
		return 5;
	}
}

/* 0x810196ca */
void HttpRequest::onStateChange(SPI::XmlHttpRequest::ReadyState state)
{
	switch (state) {
	case SPI::XmlHttpRequest::STATE_LOADING:
		onDataAvailable();
		break;
	case SPI::XmlHttpRequest::STATE_DONE: {
		int err = _xhr->getErrorCode();
		if (err != 0)
			onError(RESTClient::mapXhrError(err));
		else
			onRequestComplete();
		_doneEvent->signal();
		release();
		return;
	}
	default:
		break;
	}
	unregisterCallback(true);
}

/* 0x8101971e */
void HttpRequest::xhrCallback(SPI::XmlHttpRequest::ReadyState state, void *arg)
{
	HttpRequest *self = static_cast<HttpRequest *>(
		SPI::CallbackTarget::lookup(reinterpret_cast<uint32_t>(arg)));
	if (self != 0)
		self->onStateChange(state);
}

/* 0x81019734 */
void HttpRequest::wait()
{
	_doneEvent->wait(-1);
}

/* 0x81019744 */
void HttpRequest::abort()
{
	_xhr->abort();
}

/* 0x81019750, 0x8101978a */
HttpRequest::HttpRequest(const char *loggerName)
	: SPI::CallbackTarget(loggerName)
	, _logger(loggerName)
	, _xhr(SPI::XmlHttpRequest::newInstance())
	, _doneEvent(SPI::Event::newInstance())
	, _reservedEvent(0)
	, _bytesReceived(0)
	, _startTime(SPI::getTickCountMs())
{
}

/* 0x81019792, 0x810197bc */
XmlRequest::XmlRequest(const char *loggerName)
	: HttpRequest(loggerName)
	, _responseBody()
{
}

/* 0x810197c4 */
void XmlRequest::onData(const char *data, size_t len)
{
	_responseBody.append(data, data + len);
}

/* 0x810197f2 */
void XmlRequest::onComplete()
{
	if (_responseBody.empty()) {
		_logger.error("empty response");
		onError(5);
		return;
	}

	std::string contentType = _xhr->getResponseHeader("Content-Type");
	if (!startsWith(contentType, "text/xml")) {
		_logger.error("invalid response type (%s)", contentType.c_str());
		onError(5);
		return;
	}

	std::auto_ptr<SPI::DOMParser> parser(SPI::DOMParser::newInstance());
	std::auto_ptr<SPI::DOMDocument> doc(parser->parse(_responseBody.data(), _responseBody.size()));
	if (doc.get() == 0) {
		_logger.error("failed to parse response: %s", _responseBody.c_str());
		std::string().swap(_responseBody);
		onError(5);
		return;
	}

	std::string().swap(_responseBody);
	onXmlDocument(doc.get());
}

} /* namespace WPS */
