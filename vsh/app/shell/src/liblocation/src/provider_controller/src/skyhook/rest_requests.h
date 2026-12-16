#ifndef SKYHOOK_REST_REQUESTS_H
#define SKYHOOK_REST_REQUESTS_H

#include "rest_client.h"
#include "xml_protocol.h"

namespace WPS {

class LocationDeterminationRemote {
public:
	typedef void (*RegistrationCallback)(void *arg, int errorCode);
	typedef int (*LocationCallback)(void *arg, int errorCode,
		const WPS_Location *location, const WPS_IPLocation *ipLocation);

	/* 0x81030a94 */
	LocationDeterminationRemote()
		: _logger("WPS.API.LocationDeterminationRemote")
		, _scanCache(0)
	{
	}

	void setScanCache(ScanCache *scanCache) { _scanCache = scanCache; }

	/* 0x81015ab6 */
	HttpRequest *sendLocationRQ(const Auth &auth, StreetAddressLookup lookup,
		const ScanData &scan, LocationCallback callback, void *arg);
	/* 0x81015b98 */
	HttpRequest *sendRawLocationRQ(const std::string &xmlBody,
		LocationCallback callback, void *arg);
	/* 0x81015c1a */
	int registerUser(const Auth &auth, const Auth &user, const std::string &macPrefix);
	/* 0x81015ce0 */
	HttpRequest *registerUserAsync(const Auth &auth, const Auth &user,
		const std::string &macPrefix, RegistrationCallback callback, void *arg);

private:
	Logger _logger;
	ScanCache *_scanCache;
};

} /* namespace WPS */

#endif /* SKYHOOK_REST_REQUESTS_H */
