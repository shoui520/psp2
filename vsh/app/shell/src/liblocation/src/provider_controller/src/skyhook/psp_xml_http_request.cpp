#include <xmemory0>

namespace std {
template <>
allocator<char>::allocator() _THROW0();
}

#include "wps_spi.h"

#include <algorithm>
#include <map>
#include <kernel/threadmgr.h>

extern "C" {
int scePosHttpCreateTemplate(const char *userAgent, int httpVer, int autoProxyConf);
int scePosHttpDeleteTemplate(int tmplId);
int scePosHttpCreateConnectionWithURL(int tmplId, const char *url, int enableKeepalive);
int scePosHttpDeleteConnection(int connId);
int scePosHttpCreateRequestWithURL(int connId, int method, const char *url, uint64_t contentLength);
int scePosHttpDeleteRequest(int reqId);
int scePosHttpSendRequest(int reqId, const void *postData, size_t size);
int scePosHttpAbortRequest(int reqId);
int scePosHttpGetStatusCode(int reqId, int *statusCode);
int scePosHttpGetAllResponseHeaders(int reqId, char **header, unsigned int *headerSize);
int scePosHttpReadData(int reqId, void *data, unsigned int size);
int scePosHttpAddRequestHeader(int id, const char *name, const char *value, unsigned int mode);
int scePosHttpRemoveRequestHeader(int id, const char *name);
int scePosHttpSetAutoRedirect(int id, int enable, int mode, const char *host, uint16_t port);
}

namespace WPS {
namespace SPI {

/* 0x810576f4 */
static bool isHttpOk(int ret)
{
	return ret >= 0;
}

/* 0x81057b24 */
static bool isHttpError(int ret)
{
	return !isHttpOk(ret);
}

/* 0x81058530 */
static int toSceHttpMethod(XmlHttpRequest::Method method)
{
	switch (method) {
	case XmlHttpRequest::METHOD_GET:
		return 0;
	case XmlHttpRequest::METHOD_HEAD:
		return 2;
	default:
		return 1;
	}
}

/* vtable 0x81083664, typeinfo 0x81083a84 */
class PspXmlHttpRequest : public XmlHttpRequest {
public:
	/* 0x8105770c */
	PspXmlHttpRequest()
		: _logger("WPS.SPI.PspXmlHttpRequest")
		, _mutex(Mutex::newInstance())
		, _listener(NULL)
		, _listenerArg(NULL)
		, _url()
		, _method(METHOD_POST)
		, _templateId(scePosHttpCreateTemplate("WPS API (4.7.7.30)", 2, 1))
		, _connectionId(-1)
		, _requestId(-1)
		, _threadId(-1)
		, _postData(NULL)
		, _postDataLen(0)
		, _responseHeaders()
		, _readSize(0)
		, _readBuf(NULL)
		, _statusCode(-1)
		, _errorCode(-1)
		, _readyState(STATE_UNSENT)
		, _aborted(false)
	{
		if (isHttpOk(_templateId))
			_logger.debug("scePosHttpCreateTemplate succeeded: %x", _templateId);
		else
			_logger.error("scePosHttpCreateTemplate failed: %x", _templateId);

		int ret = scePosHttpRemoveRequestHeader(_templateId, "User-Agent");
		(void)ret;
	}

	/* 0x81057b4c, 0x81057bf8 */
	virtual ~PspXmlHttpRequest()
	{
		abort();
		int ret = scePosHttpDeleteTemplate(_templateId);
		if (isHttpError(ret))
			_logger.error("scePosHttpDeleteTemplate failed: %x", ret);
	}

	/* 0x81057c14 */
	virtual void setListener(Listener cb, void *arg)
	{
		_listener = cb;
		_listenerArg = arg;
	}

	/* 0x81057ce0 */
	virtual void open(Method method, const std::string &url)
	{
		int ret = openConnection(method, url);
		if (ret == 0)
			setReadyState(STATE_OPENED);
		else
			finish(ret);
	}

	/* 0x81057d14 */
	virtual void open(Method method, const std::string &url,
		const std::string &proxyHost, uint32_t proxyPort,
		const std::string &proxyUser, const std::string &proxyPassword)
	{
		(void)proxyUser;
		(void)proxyPassword;
		int ret = openConnection(method, url);
		if (ret != 0) {
			finish(ret);
			return;
		}

		int proxyRet = scePosHttpSetAutoRedirect(
			_connectionId,
			!proxyHost.empty() ? 1 : 0,
			1,
			proxyHost.c_str(),
			proxyPort);
		if (isHttpError(proxyRet)) {
			_logger.error("error setting proxy values: %x", proxyRet);
			finish(-1);
			return;
		}

		setReadyState(STATE_OPENED);
	}

	/* 0x81057dc0 */
	virtual void setRequestHeader(const std::string &name, const std::string &value)
	{
		int ret = scePosHttpAddRequestHeader(_connectionId, name.c_str(), value.c_str(), 0);
		if (isHttpError(ret)) {
			_logger.error("error adding header: %x", ret);
			finish(-1);
		}
	}

	/* 0x81058560 */
	virtual void send(const std::string &data)
	{
		if (_logger.isDebugEnabled())
			_logger.debug("sending request url=%s method=%d", _url.c_str(), _method);

		_postData = data.data();
		_postDataLen = data.size();

		_requestId = scePosHttpCreateRequestWithURL(
			_connectionId,
			toSceHttpMethod(_method),
			_url.c_str(),
			static_cast<uint64_t>(_postDataLen));

		std::string().swap(_url);

		if (isHttpError(_requestId)) {
			_logger.error("error creating request: %x", _requestId);
			finish(-1);
			return;
		}

		_logger.debug("request was created successfully");

		std::string threadName = makeKernelObjectName(this, "Xhr");
		_threadId = sceKernelCreateThread(
			threadName.c_str(),
			&PspXmlHttpRequest::threadEntry,
			g_skyhookTaskPriority,
			0x3000,
			0,
			0,
			NULL);
		if (isHttpError(_threadId)) {
			_logger.error("error returned when creating thread: %x", _threadId);
			finish(-1);
			return;
		}

		PspXmlHttpRequest *self = this;
		int startRet = sceKernelStartThread(_threadId, sizeof(self), &self);
		if (isHttpError(startRet)) {
			_logger.error("error returned when starting thread: %x", startRet);
			finish(-1);
		}
	}

	/* 0x81057a20 */
	virtual void abort()
	{
		_logger.debug("abort called");
		setAborted();

		if (isHttpOk(_threadId)) {
			{
				MutexLock lock(_mutex.get());
				if (isHttpOk(_requestId)) {
					_logger.debug("trying to abort request...");
					int ret = scePosHttpAbortRequest(_requestId);
					(void)ret;
				}
			}
			_logger.debug("waiting for thread to finish...");
			SceUInt timeout = 60000000;
			sceKernelWaitThreadEndCB(_threadId, NULL, &timeout);
			_logger.debug("done waiting");
			sceKernelDeleteThread(_threadId);
			_threadId = -1;
		}

		finish(-1);
	}

	/* 0x8105874c */
	virtual std::string getResponseHeader(const std::string &name) const
	{
		std::map<std::string, std::string>::const_iterator it = _responseHeaders.find(name);
		if (it == _responseHeaders.end())
			return "";
		return it->second;
	}

	/* 0x810587f0 */
	virtual void getResponseData(const char **outData, size_t *outLen) const
	{
		*outLen = static_cast<size_t>(_readSize);
		*outData = (_readSize != 0) ? _readBuf : NULL;
	}

	/* 0x810587d0 */
	virtual int getStatusCode() const
	{
		return _statusCode;
	}

	/* 0x810587dc */
	virtual std::string getStatusText() const
	{
		return std::string();
	}

	/* 0x8105881c */
	virtual int getErrorCode() const
	{
		return _errorCode;
	}

private:
	/* 0x81057874 */
	void setAborted()
	{
		MutexLock lock(_mutex.get());
		_aborted = true;
	}

	/* 0x81057e18 */
	bool isAborted()
	{
		MutexLock lock(_mutex.get());
		return _aborted;
	}

	/* 0x810578c4 */
	void setReadyState(ReadyState state)
	{
		_readyState = state;
		if (_listener != NULL) {
			_logger.debug("invoking listener: %d", _readyState);
			_listener(_readyState, _listenerArg);
			_logger.debug("done invoking listener");
		}
	}

	/* 0x81057914 */
	void finish(int errorCode)
	{
		if (_readyState == STATE_DONE) {
			_logger.debug("already done");
			return;
		}

		_errorCode = errorCode;
		_postData = NULL;
		_postDataLen = 0;
		_readBuf = NULL;
		_readSize = 0;

		if (isHttpOk(_requestId)) {
			_logger.debug("deleting request");
			MutexLock lock(_mutex.get());
			int ret = scePosHttpDeleteRequest(_requestId);
			(void)ret;
			_requestId = -1;
		}

		if (isHttpOk(_connectionId)) {
			_logger.debug("deleting connection");
			scePosHttpDeleteConnection(_connectionId);
			_connectionId = -1;
		}

		setReadyState(STATE_DONE);
	}

	/* 0x81057c2c */
	int openConnection(Method method, const std::string &url)
	{
		_logger.debug("open: method %d, host %s", method, url.c_str());
		if (url.empty())
			return -1;

		_logger.debug("creating connection with templateID=%x", _templateId);
		_method = method;
		_url = url;
		_connectionId = scePosHttpCreateConnectionWithURL(_templateId, _url.c_str(), 0);
		if (isHttpError(_connectionId)) {
			_logger.error("error creating connection: %x", _connectionId);
			return -1;
		}
		return 0;
	}

	/* 0x81057e6c */
	std::string getAllResponseHeaders()
	{
		char *header = NULL;
		unsigned int headerSize = 0;
		scePosHttpGetAllResponseHeaders(_requestId, &header, &headerSize);
		return std::string(header, (header != NULL) ? headerSize : 0);
	}

	/* 0x81058154 */
	static void parseResponseHeaders(
		const std::string &rawHeaders,
		std::map<std::string, std::string> &outHeaders)
	{
		outHeaders.clear();
		const std::string colonSpace(": ");
		const std::string crlf("\r\n");

		std::string::const_iterator sep;
		std::string::const_iterator pos = rawHeaders.begin();
		for (;;) {
			sep = std::search(pos, rawHeaders.end(), colonSpace.begin(), colonSpace.end());
			if (sep == rawHeaders.end())
				break;

			std::string key(pos, sep);
			sep += colonSpace.size();

			pos = std::search(sep, rawHeaders.end(), crlf.begin(), crlf.end());
			if (pos == rawHeaders.end())
				break;

			std::string value(sep, pos);
			pos += crlf.size();
			outHeaders[key] = value;
		}
	}

	/* 0x810582fc */
	void runRequest()
	{
		_logger.debug("thread started");
		if (isAborted()) {
			_logger.debug("aborted before sending request");
			finish(-1);
			return;
		}

		int sendRet = scePosHttpSendRequest(_requestId, _postData, _postDataLen);
		if (isHttpError(sendRet)) {
			_logger.error("error when sending request: %x", sendRet);
			finish(-1);
			return;
		}

		scePosHttpGetStatusCode(_requestId, &_statusCode);
		std::string rawHeaders = getAllResponseHeaders();
		if (_logger.isDebugEnabled()) {
			_logger.debug("headers received successfully: statusCode=%d headers=%s",
				_statusCode, rawHeaders.c_str());
		}

		parseResponseHeaders(rawHeaders, _responseHeaders);
		setReadyState(STATE_HEADERS_RECEIVED);

		char buf[4096];
		_readBuf = buf;

		for (;;) {
			if (isAborted()) {
				_logger.debug("aborted while sending data");
				finish(-1);
				return;
			}

			_readSize = scePosHttpReadData(_requestId, buf, sizeof(buf));
			if (isHttpError(_readSize)) {
				_logger.error("error returned when reading data: %x", _readSize);
				finish(-1);
				return;
			}

			if (_readSize == 0) {
				_logger.debug("data received successfully");
				break;
			}

			_logger.debug("successfully received part of the data: %lu",
				static_cast<unsigned long>(_readSize));
			setReadyState(STATE_LOADING);
		}

		finish(0);
	}

	/* 0x81058518 */
	static int threadEntry(SceSize args, void *argp)
	{
		(void)args;
		PspXmlHttpRequest *self = *static_cast<PspXmlHttpRequest **>(argp);
		self->runRequest();
		return 0;
	}

	Logger _logger;
	std::auto_ptr<Mutex> _mutex;
	Listener _listener;
	void *_listenerArg;
	std::string _url;
	Method _method;
	int _templateId;
	int _connectionId;
	int _requestId;
	SceUID _threadId;
	const char *_postData;
	size_t _postDataLen;
	std::map<std::string, std::string> _responseHeaders;
	int _readSize;
	const char *_readBuf;
	int _statusCode;
	int _errorCode;
	ReadyState _readyState;
	bool _aborted;
};

/* 0x81024118 */
XmlHttpRequest *XmlHttpRequest::newInstance()
{
	return new PspXmlHttpRequest();
}

} /* namespace SPI */
} /* namespace WPS */
