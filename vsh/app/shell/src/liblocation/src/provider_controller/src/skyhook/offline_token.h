#ifndef SKYHOOK_OFFLINE_TOKEN_H
#define SKYHOOK_OFFLINE_TOKEN_H

#include "wps_spi.h"
#include "xml_protocol.h"

#include <stdint.h>
#include <string>
#include <vector>

namespace WPS {

/* size 0x78 */
class OfflineToken {
public:
	/* 0x81011506 */
	static OfflineToken *create(const ScanData &scan, const uint64_t &utcTimeMs);

	/* 0x8101196c */
	bool save(const Auth &auth, const unsigned char *key, size_t keyLen,
		unsigned char **outToken, unsigned long *outTokenSize) const;

	/* 0x81011c40 */
	static bool restore(const Auth &auth, const unsigned char *key, size_t keyLen,
		const unsigned char *token, unsigned long tokenSize, std::string &outXml);

	/* 0x81011e36 */
	static void freeToken(unsigned char *token);

private:
	OfflineToken(const ScanData &scan, const uint64_t &utcTimeMs)
		: _logger("WPS.API.OfflineToken")
		, _scanData(scan)
		, _utcTimeMs(utcTimeMs)
	{
	}

	/* 0x810117bc */
	void buildXml(const Auth &auth, std::string &outXml) const;

	/* 0x810117ec */
	bool compressXml(const Auth &auth, std::vector<unsigned char> &outCompressed) const;

	Logger _logger;
	ScanData _scanData;
	uint64_t _utcTimeMs;
};

} /* namespace WPS */

#endif /* SKYHOOK_OFFLINE_TOKEN_H */
