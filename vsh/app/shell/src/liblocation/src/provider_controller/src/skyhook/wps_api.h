#ifndef SKYHOOK_WPS_API_H
#define SKYHOOK_WPS_API_H

#include "xml_protocol.h"

#include <stddef.h>
#include <stdint.h>

namespace WPS {

enum WPS_ReturnCode {
	WPS_OK = 0,
	WPS_ERROR_SCANNER_NOT_FOUND = 1,
	WPS_ERROR_NO_RADIO_AVAILABLE = 2,
	WPS_ERROR_NO_WIFI_IN_RANGE = 3,
	WPS_ERROR_UNAUTHORIZED = 4,
	WPS_ERROR_SERVER_UNAVAILABLE = 5,
	WPS_ERROR_LOCATION_CANNOT_BE_DETERMINED = 6,
	WPS_ERROR_PROXY_UNAUTHORIZED = 7,
	WPS_ERROR_FILE_IO = 8,
	WPS_ERROR_INVALID_FILE_FORMAT = 9,
	WPS_ERROR_TIMEOUT = 10,
	WPS_ERROR_NOT_ENOUGH_MEMORY = 11,
	WPS_ERROR_TILING_NOT_SUPPORTED = 12,
	WPS_ERROR_PERMISSION_DENIED = 13,
	WPS_ERROR = 99
};

enum WPS_Continuation {
	WPS_STOP = 0,
	WPS_CONTINUE = 1
};

typedef int (*WPS_LocationCallback)(void *arg, int code,
	const WPS_Location *location, const WPS_IPLocation *ipLocation);
typedef int (*WPS_TilingCallback)(void *arg, unsigned int tilesDone,
	unsigned int tilesTotal);
typedef void (*WPS_RegisterUserCallback)(void *arg, int code);

extern "C" {

/* 0x8100d410 */
int WPS_load();

/* 0x8100d55c */
void WPS_unload();

/* 0x8100e0d4 */
int WPS_periodic_location(const WPS_SimpleAuthentication *auth,
	StreetAddressLookup streetAddressLookup,
	unsigned long period,
	unsigned long iterations,
	WPS_LocationCallback callback,
	void *arg);

/* 0x8100e1fc */
int WPS_reset_periodic_location(const WPS_SimpleAuthentication *auth,
	StreetAddressLookup streetAddressLookup,
	unsigned long period,
	unsigned long iterations,
	WPS_LocationCallback callback,
	void *arg);

/* 0x8100e2ee */
int WPS_get_offline_token(const WPS_SimpleAuthentication *auth,
	const unsigned char *key,
	size_t keyLen,
	unsigned char **outToken,
	size_t *outTokenLen);

/* 0x8100e3c6 */
int WPS_abort_offline_location();

/* 0x8100e484 */
void WPS_get_offline_location(const WPS_SimpleAuthentication *auth,
	const unsigned char *key,
	size_t keyLen,
	const unsigned char *token,
	size_t tokenLen,
	WPS_LocationCallback callback,
	void *arg);

/* 0x8100e5f4 */
void WPS_free_offline_token(unsigned char *token);

/* 0x8100e5fc */
int WPS_tiling(const WPS_SimpleAuthentication *auth,
	const char *dirPath,
	unsigned int maxDataSizePerSession,
	unsigned int maxDataSizeTotal,
	WPS_TilingCallback callback,
	void *arg);

/* 0x8100e78e */
int WPS_abort_register_user();

/* 0x8100e80c */
void WPS_register_user(const WPS_SimpleAuthentication *auth,
	const WPS_SimpleAuthentication *user,
	WPS_RegisterUserCallback callback,
	void *arg);

/* 0x8100e914 */
int WPS_start_background_scanning();

/* 0x8100e918 */
void WPS_stop_background_scanning();

} /* extern "C" */

} /* namespace WPS */

#endif /* SKYHOOK_WPS_API_H */
