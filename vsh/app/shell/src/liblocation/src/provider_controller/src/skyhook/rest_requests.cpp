#include "rest_requests.h"

namespace WPS {

namespace {

/* vtable 0x81081fac */
class LocationRSCallback : public XmlRequest {
public:
	/* 0x810487e0 */
	LocationRSCallback(LocationDeterminationRemote::LocationCallback cb, void *arg)
		: XmlRequest("WPS.API.LocationDeterminationRemote.LocationRSCallback")
		, _requestBody()
		, _returnCode(99)
		, _location()
		, _callback(cb)
		, _callbackArg(arg)
		, _scanCache(0)
		, _scanData()
	{
	}

	/* 0x81048ad4, 0x81049224 */
	virtual ~LocationRSCallback() {}

	/* 0x8104919c */
	virtual void onError(int errorCode)
	{
		std::string().swap(_requestBody);
		_returnCode = errorCode;
		if (_callback != 0) {
			if (errorCode != 0) {
				_callback(_callbackArg, errorCode, 0, 0);
			} else {
				WPS_Location *cLoc = createC_Location(_location);
				_callback(_callbackArg, _returnCode, cLoc, 0);
				freeC_Location(cLoc);
			}
		}
	}

	/* 0x810490c4 */
	virtual void onXmlDocument(SPI::DOMDocument *doc)
	{
		std::string().swap(_requestBody);
		if (parseLocationRS(doc, _location, SPI::getTickCountMs() - _startTime)) {
			if (_scanCache != 0)
				_scanCache->markSent(_scanData);
			onError(0);
		} else {
			if (_logger.isErrorEnabled()) {
				std::string errMsg;
				if (parseErrorMessage(doc, errMsg))
					_logger.error("parsed error from response: %s", errMsg.c_str());
				else
					_logger.error("failed to parse error from response");
			}
			onError(6);
		}
	}

	std::string _requestBody;
	int _returnCode;
	Location _location;
	LocationDeterminationRemote::LocationCallback _callback;
	void *_callbackArg;
	ScanCache *_scanCache;
	ScanData _scanData;
};

/* vtable 0x81082050 */
class RegistrationRSCallback : public XmlRequest {
public:
	/* 0x81048a90 */
	RegistrationRSCallback(LocationDeterminationRemote::RegistrationCallback cb, void *arg)
		: XmlRequest("WPS.API.LocationDeterminationRemote.RegistrationRSCallback")
		, _requestBody()
		, _returnCode(99)
		, _callback(cb)
		, _callbackArg(arg)
	{
	}

	/* 0x81048b2c, 0x81049328 */
	virtual __attribute__((noinline)) ~RegistrationRSCallback() {}

	/* 0x810492b8 */
	virtual void onError(int errorCode)
	{
		std::string().swap(_requestBody);
		_returnCode = errorCode;
		if (_callback != 0)
			_callback(_callbackArg, errorCode);
	}

	/* 0x8104923c */
	virtual void onXmlDocument(SPI::DOMDocument *doc)
	{
		std::string().swap(_requestBody);
		if (parseRegistrationRS(doc)) {
			onError(0);
		} else {
			_logger.error("failed to parse response");
			onError(6);
		}
	}

	std::string _requestBody;
	int _returnCode;
	LocationDeterminationRemote::RegistrationCallback _callback;
	void *_callbackArg;
};

} /* namespace */

/* 0x81015ab6 */
HttpRequest *LocationDeterminationRemote::sendLocationRQ(const Auth &auth,
	StreetAddressLookup lookup, const ScanData &scan,
	LocationCallback callback, void *arg)
{
	if (auth.username.empty() || auth.realm.empty()) {
		if (callback != 0)
			callback(arg, 4, 0, 0);
		return 0;
	}
	if (scan.aps.empty() && scan.cells.empty()) {
		if (callback != 0)
			callback(arg, 3, 0, 0);
		return 0;
	}

	LocationRSCallback *req = new LocationRSCallback(callback, arg);
	req->_scanCache = _scanCache;
	req->_scanData = scan;
	buildLocationRQ(auth, lookup, scan, req->_requestBody, -1);
	RESTClient::post("/location", req->_requestBody, req);
	return req;
}

/* 0x81015b98 */
HttpRequest *LocationDeterminationRemote::sendRawLocationRQ(
	const std::string &xmlBody, LocationCallback callback, void *arg)
{
	LocationRSCallback *req = new LocationRSCallback(callback, arg);
	req->_requestBody = xmlBody;
	RESTClient::post("/location", req->_requestBody, req);
	return req;
}

/* 0x81015c1a */
int LocationDeterminationRemote::registerUser(const Auth &auth, const Auth &user,
	const std::string &macPrefix)
{
	if (auth.username.empty() || auth.realm.empty())
		return 4;
	if (user.username.empty())
		return 99;
	if (!RESTClient::isHttps()) {
		_logger.warn("not allowed to register when using insecure connection");
		return 4;
	}

	_logger.debug("about to register a user on server");
	RegistrationRSCallback *req = new RegistrationRSCallback(0, 0);
	buildRegistrationRQ(auth, user, macPrefix, req->_requestBody);
	RESTClient::post("/registration", req->_requestBody, req);
	req->wait();
	int ret = req->_returnCode;
	req->release();
	return ret;
}

/* 0x81015ce0 */
HttpRequest *LocationDeterminationRemote::registerUserAsync(const Auth &auth,
	const Auth &user, const std::string &macPrefix,
	RegistrationCallback callback, void *arg)
{
	if (auth.username.empty() || auth.realm.empty()) {
		if (callback != 0)
			callback(arg, 4);
		return 0;
	}
	if (user.username.empty()) {
		if (callback != 0)
			callback(arg, 99);
		return 0;
	}
	if (!RESTClient::isHttps()) {
		_logger.warn("not allowed to register when using insecure connection");
		if (callback != 0)
			callback(arg, 4);
		return 0;
	}

	_logger.debug("about to register a user on server (async)");
	RegistrationRSCallback *req = new RegistrationRSCallback(callback, arg);
	buildRegistrationRQ(auth, user, macPrefix, req->_requestBody);
	RESTClient::post("/registration", req->_requestBody, req);
	return req;
}

} /* namespace WPS */
