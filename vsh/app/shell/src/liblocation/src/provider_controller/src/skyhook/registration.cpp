#include "registration.h"
#include "md4.h"

namespace WPS {

namespace {

/* 0x810183b0 */
std::string getAdapterHardwareMAC()
{
	Logger logger("WPS.API.getAdapterHardwareMAC");
	logger.debug("looking for hardware MAC");
	std::auto_ptr<SPI::WifiAdapter> wifi(SPI::WifiAdapter::newInstance());
	if (wifi.get() == 0) {
		logger.warn("couldn't find any Wi-Fi adapter");
		return "";
	}

	MAC mac;
	if (wifi->getMacAddress(mac) != 0) {
		logger.error("couldn't get hardware MAC");
		return "";
	}
	return mac.toString();
}

/* 0x81018582 */
unsigned int crc16(const char *str)
{
	uint16_t crc = 0xFFFF;
	for (; *str != '\0'; ++str) {
		crc ^= static_cast<uint16_t>(*str);
		for (int i = 7; i >= 0; --i)
			crc = static_cast<uint16_t>((crc >> 1) ^ (-(crc & 1) & 0x8408));
	}
	return static_cast<uint16_t>(~crc);
}

/* 0x810185c4 */
std::string md4Hex(const std::string &input)
{
	MD4_CTX ctx;
	unsigned char digest[16];
	char buf[64];

	MD4Init(&ctx);
	MD4Update(&ctx, reinterpret_cast<const unsigned char *>(input.c_str()), input.size());
	MD4Final(digest, &ctx);
	SPI::snprintf(buf, sizeof(buf),
		"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		digest[0], digest[1], digest[2], digest[3],
		digest[4], digest[5], digest[6], digest[7],
		digest[8], digest[9], digest[10], digest[11],
		digest[12], digest[13], digest[14], digest[15]);
	return std::string(buf);
}

/* 0x81018694 */
std::string getAdapterIMEI()
{
	Logger logger("WPS.API.getAdapterIMEI");
	logger.debug("looking for hardware IMEI");
	std::auto_ptr<SPI::GSMAdapter> gsm(SPI::GSMAdapter::newInstance());
	if (gsm.get() == 0) {
		logger.warn("couldn't get any GSM adapter");
		return "";
	}

	std::string imei;
	if (gsm->getDeviceUniqueId(imei) != 0) {
		logger.error("couldn't get hardware IMEI");
		return "";
	}
	return imei;
}

} /* namespace */

/* 0x81018220 */
int Registration::notifyCallback(int errorCode)
{
	if (_callback != 0)
		_callback(_callbackArg, errorCode);
	return errorCode;
}

/* 0x81018234 */
void Registration::saveAuth(const Auth &auth, const Auth &generated)
{
	std::auto_ptr<SPI::Preferences> prefs(SPI::Preferences::newInstance());
	if (prefs.get() == 0 || prefs->open(auth.realm) != 0)
		return;
	prefs->set(auth.username, generated.username);
}

/* 0x81018298 */
void Registration::getAuthPair(Auth &outProvided, Auth &outGenerated)
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	outProvided = _providedAuth;
	outGenerated = _generatedAuth;
	mutex->unlock();
}

/* 0x810182ce */
int Registration::onRegistrationResult(int errorCode)
{
	switch (errorCode) {
	case 0: {
		_logger.debug("registered successfully");
		Auth provided;
		Auth generated;
		getAuthPair(provided, generated);
		if (!provided.realm.empty()) {
			saveAuth(provided, generated);
			if (_logger.isDebugEnabled())
				_logger.debug("saved %s", generated.toString().c_str());
		}
		break;
	}
	case 4:
		_logger.error("got unauthorized");
		break;
	default:
		_logger.error("got %d", errorCode);
		break;
	}
	return notifyCallback(errorCode);
}

/* 0x81018468 */
std::string Registration::getCachedMac()
{
	if (_cachedMac.empty())
		_cachedMac = getAdapterHardwareMAC();
	return _cachedMac;
}

/* 0x810184da */
std::string Registration::getMacPrefix8()
{
	std::string mac = getCachedMac();
	if (mac.size() < 8)
		return "";
	return std::string(mac, 0, 8);
}

/* 0x8101854c */
void Registration::setAuthPair(const Auth &provided, const Auth &generated)
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	_providedAuth = provided;
	_generatedAuth = generated;
	mutex->unlock();
}

/* 0x81018762 */
std::string Registration::getCachedImei()
{
	if (_cachedImei.empty())
		_cachedImei = getAdapterIMEI();
	return _cachedImei;
}

/* 0x810187d4 */
std::string Registration::generateDeviceHash()
{
	std::string imei = getCachedImei();
	if (!imei.empty()) {
		if (imei.size() >= 12) {
			_logger.debug("got IMEI: %s", imei.c_str());
			return md4Hex(imei);
		}
		_logger.warn("bad IMEI: %s", imei.c_str());
	}

	std::string mac = getCachedMac();
	if (!mac.empty()) {
		if (mac.size() >= 12) {
			_logger.debug("got MAC: %s", mac.c_str());
			return md4Hex(mac);
		}
		_logger.warn("bad MAC: %s", mac.c_str());
	}

	_logger.error("no IMEI or MAC is available");
	return "";
}

/* 0x810188ea */
std::string Registration::generateUsername()
{
	std::string hash = generateDeviceHash();
	if (hash.empty())
		return "";
	return (hash + "-") + SPI::ltoa(crc16(hash.c_str()), 16);
}

/* 0x81018986 */
Auth Registration::loadSavedAuth(const Auth &auth)
{
	Auth empty;
	std::auto_ptr<SPI::Preferences> prefs(SPI::Preferences::newInstance());
	if (prefs.get() == 0 || prefs->open(auth.realm) != 0)
		return empty;

	Auth saved;
	if (prefs->get(auth.username, saved.username) != 0)
		return empty;
	saved.realm = auth.realm;
	return saved;
}

/* 0x81018a6e */
void Registration::clearAuthPair()
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	_providedAuth.username.clear();
	_providedAuth.realm.clear();
	_generatedAuth.username.clear();
	_generatedAuth.realm.clear();
	mutex->unlock();
}

/* 0x81018ab0 */
void Registration::abort()
{
	if (_activeRequest != 0) {
		_activeRequest->abort();
		_activeRequest->release();
		_callbackArg = 0;
		_activeRequest = 0;
		_callback = 0;
		clearAuthPair();
	}
}

/* 0x81018ad2 */
int Registration::registerUser(const Auth &auth, const Auth &user,
	Callback callback, void *arg)
{
	abort();
	bool debugEnabled = _logger.isDebugEnabled();
	_callback = callback;
	_callbackArg = arg;
	if (auth.username.empty() || auth.realm.empty())
		return notifyCallback(4);

	if (debugEnabled) {
		if (user.username.empty())
			_logger.debug("called with %s", auth.toString().c_str());
		else
			_logger.debug("called with %s %s", auth.toString().c_str(),
				user.toString().c_str());
	}

	Auth targetUser;
	if (user.username.empty()) {
		Auth saved = loadSavedAuth(auth);
		targetUser.username = generateUsername();
		targetUser.realm = auth.realm;
		setAuthPair(auth, targetUser);
		if (targetUser.username.empty()) {
			_logger.warn("couldn't generate username");
			return notifyCallback(99);
		}
		_logger.debug("generated username: %s", targetUser.username.c_str());
		if (saved == targetUser) {
			_logger.debug("using saved authentication");
			return notifyCallback(0);
		}
	} else {
		targetUser = user;
	}

	if (debugEnabled)
		_logger.debug("triggering registration for %s", targetUser.toString().c_str());

	std::string macPrefix = getMacPrefix8();
	if (callback != 0) {
		_activeRequest = _remote->registerUserAsync(auth, targetUser, macPrefix,
			&Registration::onRegistrationCallback, this);
		if (_activeRequest == 0) {
			_callback = 0;
			_callbackArg = 0;
			return 99;
		}
		return 0;
	}

	return onRegistrationResult(_remote->registerUser(auth, targetUser, macPrefix));
}

/* 0x81018d62 */
Auth Registration::resolveAuth(const Auth &auth)
{
	bool debugEnabled = _logger.isDebugEnabled();
	if (auth.username.empty() || auth.realm.empty()) {
		_logger.debug("empty authentication passed");
		return auth;
	}

	Auth provided;
	Auth generated;
	getAuthPair(provided, generated);
	if (auth == provided) {
		if (debugEnabled) {
			_logger.debug("using %s generated for %s",
				generated.toString().c_str(), auth.toString().c_str());
		}
		return generated;
	}

	Auth saved = loadSavedAuth(auth);
	if (saved.username.empty() || saved.realm.empty()) {
		if (debugEnabled) {
			_logger.debug("no saved authentication, using provided %s",
				auth.toString().c_str());
		}
		return auth;
	}

	if (debugEnabled)
		_logger.debug("found saved authentication: %s", saved.toString().c_str());
	return saved;
}

} /* namespace WPS */
