#include "xml_protocol.h"

#include <cstring>

namespace WPS {

namespace {

/* 0x8100e93c */
char *copyStdString(char *dst, const std::string &src)
{
	std::memmove(dst, src.data(), src.size());
	dst[src.size()] = '\0';
	return dst;
}

/* 0x81038a10 */
__attribute__((noinline)) unsigned char *fillBytes(unsigned char *dst, char val, size_t n)
{
	for (unsigned char *p = dst; n != 0; ++p) {
		--n;
		*p = static_cast<unsigned char>(val);
	}
	return dst;
}

/* 0x8100e974 */
WPS_StreetAddress *createC_StreetAddress(const StreetAddress &addr)
{
	size_t linesSize = sizeof(WPS_StreetAddress) + (addr.addressLines.size() + 1) * sizeof(const char *);
	for (size_t i = 0; i < addr.addressLines.size(); ++i)
		linesSize += addr.addressLines[i].size() + 1;

	size_t totalSize = linesSize
		+ addr.streetNumber.size() + 1
		+ addr.city.size() + 1
		+ addr.postalCode.size() + 1
		+ addr.county.size() + 1
		+ addr.province.size() + 1
		+ addr.state.name.size() + 1
		+ addr.region.size() + 1
		+ addr.country.name.size() + 1;

	char *buf = new char[totalSize];
	WPS_StreetAddress *cAddr = reinterpret_cast<WPS_StreetAddress *>(buf);
	char *cursor = buf + sizeof(WPS_StreetAddress);

	copyStdString(cursor, addr.streetNumber);
	cAddr->street_number = cursor;
	cursor += addr.streetNumber.size() + 1;

	const char **lineArray = reinterpret_cast<const char **>(cursor);
	cAddr->address_line = lineArray;
	cursor += (addr.addressLines.size() + 1) * sizeof(const char *);

	for (size_t i = 0; i < addr.addressLines.size(); ++i) {
		copyStdString(cursor, addr.addressLines[i]);
		std::memcpy(&lineArray[i], &cursor, sizeof(const char *));
		cursor += addr.addressLines[i].size() + 1;
	}
	fillBytes(reinterpret_cast<unsigned char *>(&lineArray[addr.addressLines.size()]),
		0, sizeof(const char *));

	copyStdString(cursor, addr.city);
	cAddr->city = cursor;
	cursor += addr.city.size() + 1;

	copyStdString(cursor, addr.postalCode);
	cAddr->postal_code = cursor;
	cursor += addr.postalCode.size() + 1;

	copyStdString(cursor, addr.county);
	cAddr->county = cursor;
	cursor += addr.county.size() + 1;

	copyStdString(cursor, addr.province);
	cAddr->province = cursor;
	cursor += addr.province.size() + 1;

	copyStdString(cursor, addr.state.name);
	cAddr->state.name = cursor;
	cursor += addr.state.name.size() + 1;

	copyStdString(cAddr->state.code, addr.state.code);

	copyStdString(cursor, addr.region);
	cAddr->region = cursor;
	cursor += addr.region.size() + 1;

	copyStdString(cursor, addr.country.name);
	cAddr->country.name = cursor;
	cursor += addr.country.name.size() + 1;

	copyStdString(cAddr->country.code, addr.country.code);

	return cAddr;
}

/* 0x81038a20 */
double convertSpeed(double speed, double factor)
{
	if (speed == -1.0)
		return -1.0;
	return speed * factor;
}

} /* namespace */

/* 0x8100eb6e */
Location Location::fromC(const WPS_Location &cLoc)
{
	Location loc;
	loc.latitude = cLoc.latitude;
	loc.longitude = cLoc.longitude;
	loc.altitude = cLoc.altitude;
	loc.hasAltitude = cLoc.has_altitude;
	loc.hpe = cLoc.hpe;
	loc.nap = cLoc.nap;
	loc.nsat = cLoc.nsat;
	loc.ncell = cLoc.ncell;
	loc.nlac = cLoc.nlac;
	loc.speed = convertSpeed(cLoc.speed, 1.0 / 3.6);
	loc.bearing = cLoc.bearing;
	loc.timestamp = SPI::getTickCountMs();
	loc.extrapolated = false;
	if (cLoc.street_address != 0)
		loc.streetAddress.reset(new StreetAddress(cLoc.street_address));
	if (cLoc.age != 0)
		loc.timestamp = SPI::getTickCountMs() - cLoc.age;
	return loc;
}

/* 0x8100ec18 */
WPS_Location *createC_Location(const Location &loc)
{
	WPS_Location *cLoc = new WPS_Location;
	cLoc->latitude = loc.latitude;
	cLoc->longitude = loc.longitude;
	cLoc->altitude = loc.altitude;
	cLoc->has_altitude = loc.hasAltitude;
	cLoc->hpe = loc.hpe;
	cLoc->nap = loc.nap;
	cLoc->nsat = loc.nsat;
	cLoc->ncell = loc.ncell;
	cLoc->nlac = loc.nlac;
	cLoc->speed = convertSpeed(loc.speed, 3.6);
	cLoc->bearing = loc.bearing;
	cLoc->street_address = (loc.streetAddress.get() != 0)
		? createC_StreetAddress(*loc.streetAddress)
		: 0;
	cLoc->age = SPI::getTickCountMs() - loc.timestamp;
	return cLoc;
}

/* 0x8100ec9e */
void freeC_Location(WPS_Location *loc)
{
	if (loc != 0) {
		if (loc->street_address != 0)
			delete[] reinterpret_cast<char *>(loc->street_address);
		delete loc;
	}
}

/* 0x8100ece2 */
std::string Location::toString(const unsigned long *startTime) const
{
	if (isNull())
		return "null location";

	char buf[128];
	int pos = SPI::snprintf(buf, sizeof(buf), "%f, %f", latitude, longitude);
	if (hasAltitude == 1)
		pos += SPI::snprintf(buf + pos, sizeof(buf) - pos, ", %f (3D)", altitude);
	else
		pos += SPI::snprintf(buf + pos, sizeof(buf) - pos, " (2D)");

	pos += SPI::snprintf(buf + pos, sizeof(buf) - pos,
		" +/-%.1fm (%d+%d+%d+%d)",
		hpe, nap, nsat, ncell, nlac);

	if (speed != -1.0)
		pos += SPI::snprintf(buf + pos, sizeof(buf) - pos, " %.2fm/s", speed);
	if (bearing != -1.0)
		pos += SPI::snprintf(buf + pos, sizeof(buf) - pos, " %.2f", bearing);

	pos += SPI::snprintf(buf + pos, sizeof(buf) - pos,
		" %lums", SPI::getTickCountMs() - timestamp);

	if (startTime != 0) {
		SPI::snprintf(buf + pos, sizeof(buf) - pos,
			" (elapsed %lums)", SPI::getTickCountMs() - *startTime);
	}
	return std::string(buf);
}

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

/* 0x8100ecb4 */
bool isLowSpeedLocation(const Location &loc)
{
	return loc.speed <= (20.0 / 9.0);
}

} /* namespace WPS */
