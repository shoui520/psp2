#include "wps_spi.h"

#include <cfloat>
#include <string>

namespace WPS {

/* 0x8100f14c */
std::string SPI::GPSFix::toString() const
{
	std::string result;
	char buf[128];

	SPI::snprintf(buf, sizeof(buf), "%f, %f", latitude, longitude);
	result += buf;

	if (altitude != DBL_MAX) {
		SPI::snprintf(buf, sizeof(buf), ", %f", altitude);
		result += buf;
		result += " (3D)";
	} else {
		result += " (2D)";
	}

	SPI::snprintf(buf, sizeof(buf), " %.2f", static_cast<double>(hdop));
	result += buf;

	if (vdop != 0.0f) {
		SPI::snprintf(buf, sizeof(buf), " +/-%.1fm", static_cast<double>(vdop));
		result += buf;
	}

	SPI::snprintf(buf, sizeof(buf), " (%d)", static_cast<int>(numSatellites));
	result += buf;

	if (speed != DBL_MAX) {
		SPI::snprintf(buf, sizeof(buf), " %.2fm/s", speed);
		result += buf;
	}

	if (bearing != DBL_MAX) {
		SPI::snprintf(buf, sizeof(buf), " %.2f", bearing);
		result += buf;
	}

	return result;
}

} /* namespace WPS */

namespace std {
template <>
allocator<char>::allocator() _THROW0()
{
}
}
