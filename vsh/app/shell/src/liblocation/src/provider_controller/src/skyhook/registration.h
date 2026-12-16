#ifndef SKYHOOK_REGISTRATION_H
#define SKYHOOK_REGISTRATION_H

#include "rest_requests.h"

namespace WPS {

class Registration {
public:
	typedef void (*Callback)(void *arg, int errorCode);

	/* 0x81030ae8 */
	Registration()
		: _logger("WPS.API.Registration")
		, _remote(new LocationDeterminationRemote())
		, _callback(0)
		, _callbackArg(0)
		, _activeRequest(0)
		, _providedAuth(0)
		, _generatedAuth(0)
		, _mutex(SPI::Mutex::newInstance())
		, _cachedImei()
		, _cachedMac()
	{
	}

	/* 0x810314b0 */
	~Registration()
	{
		abort();
		delete _remote;
	}

	/* 0x81018ab0 */
	void abort();
	/* 0x81018ad2 */
	int registerUser(const Auth &auth, const Auth &user, Callback callback, void *arg);
	/* 0x81018d62 */
	Auth resolveAuth(const Auth &auth);

private:
	/* 0x81018220 */
	int notifyCallback(int errorCode);
	/* 0x81018234 */
	static void saveAuth(const Auth &auth, const Auth &generated);
	/* 0x81018298 */
	void getAuthPair(Auth &outProvided, Auth &outGenerated);
	/* 0x810182ce */
	int onRegistrationResult(int errorCode);
	/* 0x8104c970 */
	static void onRegistrationCallback(void *arg, int errorCode)
	{
		static_cast<Registration *>(arg)->onRegistrationResult(errorCode);
	}
	/* 0x81018468 */
	std::string getCachedMac();
	/* 0x810184da */
	std::string getMacPrefix8();
	/* 0x8101854c */
	void setAuthPair(const Auth &provided, const Auth &generated);
	/* 0x81018762 */
	std::string getCachedImei();
	/* 0x810187d4 */
	std::string generateDeviceHash();
	/* 0x810188ea */
	std::string generateUsername();
	/* 0x81018986 */
	static Auth loadSavedAuth(const Auth &auth);
	/* 0x81018a6e */
	void clearAuthPair();

	Logger _logger;
	LocationDeterminationRemote *_remote;
	Callback _callback;
	void *_callbackArg;
	HttpRequest *_activeRequest;
	Auth _providedAuth;
	Auth _generatedAuth;
	SPI::Mutex *_mutex;
	std::string _cachedImei;
	std::string _cachedMac;
};

} /* namespace WPS */

#endif /* SKYHOOK_REGISTRATION_H */
