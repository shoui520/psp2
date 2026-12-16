#ifndef SKYHOOK_XPS_API_H
#define SKYHOOK_XPS_API_H

#include <stddef.h>
#include <stdint.h>

namespace WPS {

struct WPS_IPLocation;

enum XPS_ReturnCode {
	XPS_OK = 0,
	XPS_ERROR_NO_RADIO_AVAILABLE = 2,
	XPS_ERROR_NO_WIFI_IN_RANGE = 3,
	XPS_ERROR_SERVER_UNAVAILABLE = 5,
	XPS_ERROR_LOCATION_CANNOT_BE_DETERMINED = 6,
	XPS_ERROR_PERMISSION_DENIED = 13,
	XPS_ERROR = 99
};

/* size 0x38 */
struct XPS_Location {
	double latitude;
	double longitude;
	double hpe;
	double altitude;
	double speed;
	double bearing;
	unsigned long age;
};

typedef void (*XPS_LocationCallback)(void *arg, int code,
	const XPS_Location *location, const WPS_IPLocation *ipLocation);
typedef void (*XPS_OfflineTokenCallback)(void *arg,
	const unsigned char *token, size_t tokenLen);
typedef void (*XPS_CancelCallback)(void *arg);

extern "C" {

/* 0x8100c740 */
int XPS_load();

/* 0x8100cabc */
int XPS_unload();

/* 0x8100bbb4 */
void *XPS_location(unsigned long periodMs,
	XPS_LocationCallback callback,
	void *arg);

/* 0x8100bde8 */
void *XPS_cancel(void *handle,
	XPS_CancelCallback callback,
	void *arg);

/* 0x8100bfb4 */
void XPS_get_offline_token(const unsigned char *key,
	size_t keyLen,
	XPS_OfflineTokenCallback callback,
	void *arg);

/* 0x8100c0a2 */
void XPS_get_offline_location(const unsigned char *key,
	size_t keyLen,
	const unsigned char *token,
	size_t tokenLen,
	XPS_LocationCallback callback,
	void *arg);

/* 0x8100c1d0 */
int XPS_cancel_offline_location();

} /* extern "C" */

} /* namespace WPS */

#endif /* SKYHOOK_XPS_API_H */
