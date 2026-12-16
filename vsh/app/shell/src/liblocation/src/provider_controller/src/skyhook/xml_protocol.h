#ifndef SKYHOOK_XML_PROTOCOL_H
#define SKYHOOK_XML_PROTOCOL_H

#include "config.h"
#include "wps_spi.h"

#include <algorithm>
#include <list>
#include <memory>
#include <string>
#include <vector>

namespace WPS {

typedef struct WPS_SimpleAuthentication {
	const char *username;
	const char *realm;
} WPS_SimpleAuthentication;

struct Auth {
	std::string username;
	std::string realm;

	/* 0x81030aac */
	explicit Auth(const WPS_SimpleAuthentication *cAuth = 0)
		: username((cAuth != 0 && cAuth->username != 0) ? cAuth->username : "")
		, realm((cAuth != 0 && cAuth->realm != 0) ? cAuth->realm : "")
	{
	}

	/* 0x8104c890 */
	std::string toString() const
	{
		if (realm.empty())
			return std::string("<no authentication>");
		if (username.empty())
			return "<no username>/" + realm;
		return (username + '/') + realm;
	}

	/* 0x8104c91c */
	bool operator==(const Auth &other) const
	{
		return username == other.username && realm == other.realm;
	}

	/* 0x8104805c */
	bool operator!=(const Auth &other) const
	{
		return this != &other && (username != other.username || realm != other.realm);
	}
};

enum StreetAddressLookup {
	LOOKUP_NONE = 0,
	LOOKUP_LIMITED = 1,
	LOOKUP_FULL = 2
};

struct NamedCode {
	std::string name;
	std::string code;
};

struct StreetAddress {
	std::string streetNumber;
	std::vector<std::string> addressLines;
	std::string city;
	std::string postalCode;
	std::string county;
	std::string province;
	NamedCode state;
	std::string region;
	NamedCode country;

	/* 0x8104c570 */
	StreetAddress()
		: streetNumber()
		, addressLines()
		, city()
		, postalCode()
		, county()
		, province()
		, state()
		, region()
		, country()
	{
	}

	/* 0x81038cec */
	void assignFrom(const struct WPS_StreetAddress *cAddr);

	/* 0x81038db4 */
	explicit StreetAddress(const struct WPS_StreetAddress *cAddr);
};

typedef struct WPS_NamedCode {
	const char *name;
	char code[3];
} WPS_NamedCode;

typedef struct WPS_StreetAddress {
	const char *street_number;
	const char **address_line;
	const char *city;
	const char *postal_code;
	const char *county;
	const char *province;
	WPS_NamedCode state;
	const char *region;
	WPS_NamedCode country;
} WPS_StreetAddress;

typedef struct WPS_Location {
	double latitude;
	double longitude;
	double hpe;
	uint16_t nap;
	double speed;
	double bearing;
	WPS_StreetAddress *street_address;
	uint16_t ncell;
	uint16_t nlac;
	uint16_t nsat;
	double altitude;
	int has_altitude;
	unsigned long age;
} WPS_Location;

struct WPS_IPLocation;

/* 0x81038c9c */
__attribute__((noinline))
inline NamedCode assignNamedCode(NamedCode &dst, const WPS_NamedCode *src)
{
	dst.name = src->name;
	dst.code = src->code;
	return dst;
}

__attribute__((noinline))
inline void StreetAddress::assignFrom(const WPS_StreetAddress *cAddr)
{
	if (cAddr->street_number != 0)
		streetNumber = cAddr->street_number;
	if (cAddr->address_line != 0) {
		for (const char **p = cAddr->address_line; *p != 0 && **p != '\0'; ++p)
			addressLines.push_back(std::string(*p));
	}
	if (cAddr->city != 0)
		city = cAddr->city;
	if (cAddr->postal_code != 0)
		postalCode = cAddr->postal_code;
	if (cAddr->county != 0)
		county = cAddr->county;
	if (cAddr->province != 0)
		province = cAddr->province;
	if (cAddr->state.name != 0)
		assignNamedCode(state, &cAddr->state);
	if (cAddr->region != 0)
		region = cAddr->region;
	if (cAddr->country.name != 0)
		assignNamedCode(country, &cAddr->country);
}

inline StreetAddress::StreetAddress(const WPS_StreetAddress *cAddr)
	: streetNumber()
	, addressLines()
	, city()
	, postalCode()
	, county()
	, province()
	, state()
	, region()
	, country()
{
	assignFrom(cAddr);
}

struct Location {
	double latitude;
	double longitude;
	double altitude;
	int hasAltitude;
	double hpe;
	uint16_t nap;
	uint16_t nsat;
	uint16_t ncell;
	uint16_t nlac;
	double speed;
	double bearing;
	std::auto_ptr<StreetAddress> streetAddress;
	unsigned long timestamp;
	bool extrapolated;

	/* 0x810306cc */
	Location()
		: latitude(0.0)
		, longitude(0.0)
		, altitude(0.0)
		, hasAltitude(0)
		, hpe(0.0)
		, nap(0)
		, nsat(0)
		, ncell(0)
		, nlac(0)
		, speed(-1.0)
		, bearing(-1.0)
		, streetAddress(0)
		, timestamp(SPI::getTickCountMs())
		, extrapolated(false)
	{
	}

	Location(const Location &other)
		: streetAddress(0)
		, timestamp(SPI::getTickCountMs())
	{
		*this = other;
	}

	/* 0x81030d6c */
	~Location() {}

	/* 0x81033880 */
	Location &operator=(const Location &other)
	{
		if (this != &other) {
			latitude = other.latitude;
			longitude = other.longitude;
			altitude = other.altitude;
			hasAltitude = other.hasAltitude;
			hpe = other.hpe;
			nap = other.nap;
			nsat = other.nsat;
			ncell = other.ncell;
			nlac = other.nlac;
			speed = other.speed;
			bearing = other.bearing;
			streetAddress.reset(other.streetAddress.get() != 0
				? new StreetAddress(*other.streetAddress)
				: 0);
			timestamp = other.timestamp;
			extrapolated = other.extrapolated;
		}
		return *this;
	}

	/* 0x81038e18 */
	bool isNull() const
	{
		return latitude == 0.0 && longitude == 0.0;
	}

	/* 0x81032ed4 */
	bool isValid() const
	{
		return latitude != 0.0 || longitude != 0.0;
	}

	/* 0x81032f00 */
	bool isHighConfidence() const
	{
		return nap > 1 || nsat > 3;
	}

	/* 0x81037658 */
	bool isExtrapolated() const
	{
		return nap == 0 && ncell == 0 && nlac == 0 && nsat == 0;
	}

	/* 0x810373d0 */
	inline __attribute__((always_inline)) bool isCellOnly() const
	{
		return ncell > 0 && nap == 0 && nsat == 0;
	}

	/* 0x81032e20 */
	bool isCellOrLacOnly() const
	{
		return (ncell > 0 && nap == 0 && nsat == 0)
			|| (nlac > 0 && ncell == 0 && nap == 0 && nsat == 0);
	}

	/* 0x81037670 */
	bool isHighQualityForOneShot() const
	{
		return (static_cast<int>(nap) + static_cast<int>(nsat)) >= 2
			&& (static_cast<int>(nap) + static_cast<int>(nsat) + static_cast<int>(ncell)) >= 3;
	}

	/* 0x810549c8 */
	void reset()
	{
		*this = Location();
	}

	/* 0x8100ece2 */
	std::string toString(const unsigned long *startTime = 0) const;

	/* 0x8100eb6e */
	static Location fromC(const WPS_Location &cLoc);
};

/* 0x8103e5c4 */
inline double distance(double lat1, double lon1, double lat2, double lon2)
{
	if (lat1 == lat2 && lon1 == lon2)
		return 0.0;
	double rLat1 = lat1 * 0.017453292519943295;
	double rLat2 = lat2 * 0.017453292519943295;
	double dLon = lon2 * 0.017453292519943295 - lon1 * 0.017453292519943295;
	double val = SPI::cos(rLat1) * SPI::cos(rLat2) * SPI::cos(dLon)
		+ SPI::sin(rLat1) * SPI::sin(rLat2);
	val = std::max(-1.0, std::min(1.0, val));
	return SPI::atan(val) * 6372800.0;
}

} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline)) void
vector<WPS::AP>::_Tidy()
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}

template <>
inline __attribute__((noinline)) void
vector<WPS::SPI::CellTower>::_Tidy()
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}

template <>
inline __attribute__((noinline)) void
vector<WPS::SPI::GPSFix>::_Tidy()
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}

template <>
inline __attribute__((noinline)) void
vector<WPS::SPI::AccelerationSample>::_Tidy()
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}

template <>
inline __attribute__((noinline)) void
vector<WPS::AP>::clear() _NOEXCEPT
{
	this->_Mylast = this->_Myfirst;
}

#ifdef SKYHOOK_NOINLINE_VECTOR_AP_DTOR
template <>
inline __attribute__((noinline))
vector<WPS::AP>::~vector() _NOEXCEPT
{
	if (this->_Myfirst != 0) {
		this->_Getal().deallocate(this->_Myfirst, this->_Myend - this->_Myfirst);
		this->_Myfirst = 0;
		this->_Mylast = 0;
		this->_Myend = 0;
	}
}
#endif

template <>
inline __attribute__((noinline)) void
vector<WPS::SPI::CellTower>::clear() _NOEXCEPT
{
	this->_Mylast = this->_Myfirst;
}

template <>
inline __attribute__((noinline)) void
vector<WPS::SPI::GPSFix>::clear() _NOEXCEPT
{
	this->_Mylast = this->_Myfirst;
}

template <>
inline __attribute__((noinline)) void
_Destroy_range<allocator<WPS::AP> >(
	WPS::AP *, WPS::AP *, allocator<WPS::AP> &)
{
}

template <>
inline __attribute__((noinline)) void
_Destroy_range<allocator<WPS::SPI::AccelerationSample> >(
	WPS::SPI::AccelerationSample *, WPS::SPI::AccelerationSample *,
	allocator<WPS::SPI::AccelerationSample> &)
{
}

template <>
inline __attribute__((noinline)) void
_Destroy_range<allocator<WPS::SPI::CellTower> >(
	WPS::SPI::CellTower *, WPS::SPI::CellTower *,
	allocator<WPS::SPI::CellTower> &)
{
}

template <>
inline __attribute__((noinline)) void
_Destroy_range<allocator<WPS::SPI::GPSFix> >(
	WPS::SPI::GPSFix *, WPS::SPI::GPSFix *,
	allocator<WPS::SPI::GPSFix> &)
{
}
} /* namespace std */

namespace WPS {

class GPSFixFilter {
public:
	/* 0x8103168c */
	GPSFixFilter()
		: _fixes()
		, _logger("WPS.API.OrganicGPS")
	{
	}

	/* 0x81016980 */
	void addFix(const SPI::GPSFix &fix);
	/* 0x81016adc */
	void filter(const struct ScanData &scan);
	/* 0x81016c5c */
	bool equals(const GPSFixFilter &other) const;

	const std::vector<SPI::GPSFix> &fixes() const { return _fixes; }

private:
	/* 0x81016a46 */
	void markClosestAfter(std::vector<bool> &keep, const unsigned long &refTick) const;

	std::vector<SPI::GPSFix> _fixes;
	Logger _logger;
};

/* size 0x68 */
struct ScanData {
	std::vector<AP> aps;
	std::vector<SPI::CellTower> cells;
	SPI::GPSData gpsData;
	GPSFixFilter organicGps;
	std::vector<SPI::AccelerationSample> accelSamples;
	unsigned long timestamp;
	bool hasWifi;
	bool hasCell;
	bool wifiScanCompleted;
	bool cellScanCompleted;
	bool gpsScanCompleted;

	/* 0x81031704 */
	ScanData()
		: aps()
		, cells()
		, gpsData()
		, organicGps()
		, accelSamples()
		, timestamp(static_cast<unsigned long>(-1))
		, hasWifi(false)
		, hasCell(false)
		, wifiScanCompleted(false)
		, cellScanCompleted(false)
		, gpsScanCompleted(false)
	{
		clear();
	}

	/* 0x810316cc */
	void clear()
	{
		aps.clear();
		cells.clear();
		gpsData.clear();
		accelSamples.clear();
		hasWifi = false;
		hasCell = false;
		wifiScanCompleted = false;
		cellScanCompleted = false;
		gpsScanCompleted = false;
		timestamp = static_cast<unsigned long>(-1);
	}

	/* 0x810480cc */
	bool hasApOrCell() const
	{
		return !aps.empty() || !cells.empty();
	}

	/* 0x81035f5c */
	bool empty() const
	{
		return aps.empty()
			&& cells.empty()
			&& gpsData.fix.get() == 0
			&& gpsData.satellites.empty()
			&& accelSamples.empty();
	}
};

/* size 0xd8 */
struct LocationResult {
	int returnCode;
	ScanData scanData;
	Location location;
	int iteration;
	std::vector<MAC> blackListedMACs;

	LocationResult(int code, const ScanData &scan, const Location &loc,
		int iter, const std::vector<MAC> &blackListed)
		: returnCode(code)
		, scanData(scan)
		, location()
		, iteration(iter)
		, blackListedMACs(blackListed)
	{
		location = loc;
	}
};

/* 0x81037aec */
inline std::auto_ptr<LocationResult> createLocationResult(int code,
	const ScanData &scan, const Location &loc, int iter,
	const std::vector<MAC> &blackListed)
{
	return std::auto_ptr<LocationResult>(
		new LocationResult(code, scan, loc, iter, blackListed));
}

/* 0x81037b84 */
inline std::auto_ptr<LocationResult> createErrorLocationResult(int code,
	const ScanData &scan, int iter)
{
	Location emptyLoc;
	std::vector<MAC> emptyMacs;
	return createLocationResult(code, scan, emptyLoc, iter, emptyMacs);
}

struct LocationQuality {
	bool hasAP;
	unsigned long timestamp;
};

/* 0x8104cdec */
inline bool isBetterLocation(const LocationQuality &candidate, const LocationQuality &current)
{
	if (candidate.hasAP < current.hasAP)
		return false;
	if (current.hasAP < candidate.hasAP)
		return true;
	return static_cast<long>(candidate.timestamp - current.timestamp) >= 0;
}

struct APTimestampLess {
	bool operator()(const AP &a, const AP &b) const
	{
		return static_cast<long>(b.timestamp - a.timestamp) > 0;
	}
};

} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline)) vector<WPS::AP>::const_iterator
max_element<vector<WPS::AP>::const_iterator, WPS::APTimestampLess>(
	vector<WPS::AP>::const_iterator first, vector<WPS::AP>::const_iterator last,
	WPS::APTimestampLess pred)
{
	vector<WPS::AP>::const_iterator found = first;
	if (first != last) {
		for (; ++first != last; ) {
			if (pred(*found, *first))
				found = first;
		}
	}
	return found;
}
} /* namespace std */

namespace WPS {

/* 0x81035c14 */
inline AP getNewestAP(const std::vector<AP> &aps)
{
	return *std::max_element(aps.begin(), aps.end(), APTimestampLess());
}

struct APHasMac : std::binary_function<AP, MAC, bool> {
	bool operator()(const AP &ap, const MAC &target) const
	{
		return ap.mac == target;
	}
};

struct CellTimestampLess {
	bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return static_cast<long>(b.timestamp - a.timestamp) > 0;
	}
};

/* 0x8104d72c */
inline void updateLocationTimestamp(Location &loc, const ScanData &scan)
{
	if (!scan.aps.empty() && loc.nap > 0) {
		loc.timestamp = getNewestAP(scan.aps).timestamp;
	} else if (!scan.cells.empty()) {
		loc.timestamp = std::max_element(
			scan.cells.begin(), scan.cells.end(), CellTimestampLess())->timestamp;
	}
}

/* 0x81048dbc */
inline bool apSetEquals(const std::vector<AP> &a, const std::vector<AP> &b,
	APLess comp = APLess())
{
	(void)comp;
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i) {
		if (a[i].mac.compare(b[i].mac) != 0)
			return false;
	}
	return true;
}

/* 0x81048e38 */
inline bool cellSetEquals(const std::vector<SPI::CellTower> &a,
	const std::vector<SPI::CellTower> &b, CellLess comp = CellLess())
{
	(void)comp;
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i) {
		if (a[i].id.compare(b[i].id) != 0)
			return false;
	}
	return true;
}

} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline)) bool
includes<vector<WPS::AP>::const_iterator, vector<WPS::AP>::const_iterator, WPS::APMacLess>(
	vector<WPS::AP>::const_iterator first1, vector<WPS::AP>::const_iterator last1,
	vector<WPS::AP>::const_iterator first2, vector<WPS::AP>::const_iterator last2,
	WPS::APMacLess pred)
{
	for (; first1 != last1 && first2 != last2; ) {
		if (pred(*first2, *first1))
			return false;
		else if (pred(*first1, *first2))
			++first1;
		else {
			++first1;
			++first2;
		}
	}
	return first2 == last2;
}

template <>
inline __attribute__((noinline)) bool
includes<vector<WPS::SPI::CellTower>::const_iterator, vector<WPS::SPI::CellTower>::const_iterator, WPS::CellIdLess>(
	vector<WPS::SPI::CellTower>::const_iterator first1, vector<WPS::SPI::CellTower>::const_iterator last1,
	vector<WPS::SPI::CellTower>::const_iterator first2, vector<WPS::SPI::CellTower>::const_iterator last2,
	WPS::CellIdLess pred)
{
	for (; first1 != last1 && first2 != last2; ) {
		if (pred(*first2, *first1))
			return false;
		else if (pred(*first1, *first2))
			++first1;
		else {
			++first1;
			++first2;
		}
	}
	return first2 == last2;
}
} /* namespace std */

namespace WPS {

/* 0x8104d0b8 */
inline bool apSetSubset(const std::vector<AP> &sub, const std::vector<AP> &sup,
	APMacLess comp = APMacLess())
{
	return std::includes(sup.begin(), sup.end(), sub.begin(), sub.end(), comp);
}

/* 0x8104ce80 */
inline bool cellSetSubset(const std::vector<SPI::CellTower> &sub,
	const std::vector<SPI::CellTower> &sup, CellIdLess comp = CellIdLess())
{
	return std::includes(sup.begin(), sup.end(), sub.begin(), sub.end(), comp);
}

/* 0x8104cfb0 */
inline size_t apSetIntersectionSize(const std::vector<AP> &a, const std::vector<AP> &b)
{
	size_t i = 0;
	size_t j = 0;
	size_t count = 0;
	while (i < a.size() && j < b.size()) {
		if (a[i].mac.compare(b[j].mac) < 0) {
			++i;
		} else if (b[j].mac.compare(a[i].mac) < 0) {
			++j;
		} else {
			++i;
			++j;
			++count;
		}
	}
	return count;
}

/* 0x8104cf08 */
inline size_t apSetUnionSize(const std::vector<AP> &a, const std::vector<AP> &b)
{
	size_t i = 0;
	size_t j = 0;
	size_t count = 0;
	while (i < a.size() && j < b.size()) {
		if (a[i].mac.compare(b[j].mac) < 0) {
			++i;
		} else if (b[j].mac.compare(a[i].mac) < 0) {
			++j;
		} else {
			++i;
			++j;
		}
		++count;
	}
	count += (a.size() - i) + (b.size() - j);
	return count;
}

/* 0x8104d138 */
inline float apSetJaccardSimilarity(const std::vector<AP> &a, const std::vector<AP> &b)
{
	if (a.empty() || b.empty())
		return 0.0f;
	size_t inter = apSetIntersectionSize(a, b);
	size_t uni = apSetUnionSize(a, b);
	return static_cast<float>(inter) / static_cast<float>(uni);
}

/* 0x8104febc */
inline bool apSetsIntersect(const std::vector<AP> &a, const std::vector<AP> &b)
{
	std::vector<AP>::const_iterator itA = a.begin();
	std::vector<AP>::const_iterator itB = b.begin();
	while (itA != a.end() && itB != b.end()) {
		if (itA->mac.compare(itB->mac) < 0)
			++itA;
		else if (itB->mac.compare(itA->mac) < 0)
			++itB;
		else
			return true;
	}
	return false;
}

/* 0x8104f78c */
inline double clampDouble(double val, double minVal, double maxVal)
{
	double lo = (val < maxVal) ? val : maxVal;
	return (minVal < lo) ? lo : minVal;
}

/* 0x81048d78 */
inline size_t countScanItems(const ScanData &scan)
{
	return scan.aps.size() + scan.cells.size() + scan.organicGps.fixes().size();
}

/* 0x81048ea0 */
inline bool scanDataMatches(const ScanData &a, const ScanData &b)
{
	return cellSetEquals(a.cells, b.cells)
		&& apSetEquals(a.aps, b.aps)
		&& a.organicGps.equals(b.organicGps);
}

/* size 0x30 */
struct ScanHistory;
size_t estimateHistoryXmlSize(const ScanHistory &history);

/* 0x810500e0 */
__attribute__((noinline)) inline bool isSubsetScan(const ScanData &a, const ScanData &b)
{
	return apSetSubset(a.aps, b.aps)
		&& cellSetSubset(a.cells, b.cells)
		&& (a.organicGps.fixes().empty() || a.organicGps.equals(b.organicGps));
}

/* 0x81050158 */
__attribute__((noinline)) inline bool containsSuperset(const ScanData &scan,
	std::list<ScanData>::const_iterator first,
	std::list<ScanData>::const_iterator last)
{
	for (std::list<ScanData>::const_iterator it = first; it != last; ++it) {
		if (isSubsetScan(scan, *it))
			return true;
	}
	return false;
}

} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline))
list<WPS::ScanData>::list(const allocator<WPS::ScanData> &al)
	: _Mybase(al)
{
}
} /* namespace std */

namespace WPS {

struct ScanHistory {
	uint32_t maxSize;
	SPI::Mutex *mutex;
	std::list<ScanData> entries;
	std::list<ScanData> sentEntries;
	size_t totalAPs;
	size_t totalCells;
	size_t totalGpsFixes;
	size_t totalSentCount;

	/* 0x81030bd0 */
	explicit ScanHistory(uint32_t maxSz)
		: maxSize(maxSz)
		, mutex(SPI::Mutex::newInstance())
		, entries(std::allocator<ScanData>())
		, sentEntries(std::allocator<ScanData>())
	{
		clear();
	}

	/* 0x81030dd4 */
	~ScanHistory()
	{
		delete mutex;
	}

	/* 0x81050a18 */
	void clear()
	{
		SPI::MutexLock lock(mutex);
		entries.clear();
		sentEntries.clear();
		totalAPs = 0;
		totalCells = 0;
		totalGpsFixes = 0;
		totalSentCount = 0;
	}

	/* 0x810501b0 */
	__attribute__((noinline)) void popFront()
	{
		decrementCounts(entries.front());
		entries.erase(entries.begin());
	}

	/* 0x810501ec */
	__attribute__((noinline)) void dropRedundantFront()
	{
		if (!empty()) {
			const ScanData &f = entries.front();
			if (containsSuperset(f, sentEntries.begin(), sentEntries.end())
				|| containsSuperset(f, second(), entries.end())) {
				popFront();
			}
		}
	}

	/* 0x81050250 */
	__attribute__((noinline)) std::list<ScanData>::iterator eraseEntry(
		std::list<ScanData>::iterator it)
	{
		decrementCounts(*it);
		return entries.erase(it);
	}

	/* 0x8105028c */
	__attribute__((noinline)) void removeSubsets(const ScanData &scan)
	{
		for (std::list<ScanData>::iterator it = entries.begin(); it != entries.end(); ) {
			if (isSubsetScan(*it, scan))
				it = eraseEntry(it);
			else
				++it;
		}
		for (std::list<ScanData>::iterator it = sentEntries.begin(); it != sentEntries.end(); ) {
			if (isSubsetScan(*it, scan) && !scanDataMatches(*it, scan)) {
				totalSentCount -= countScanItems(scan);
				it = sentEntries.erase(it);
			} else {
				++it;
			}
		}
	}

	/* 0x81050348 */
	__attribute__((noinline)) void incrementCounts(const ScanData &scan)
	{
		totalAPs += scan.aps.size();
		totalCells += scan.cells.size();
		totalGpsFixes += scan.organicGps.fixes().size();
	}

	/* 0x8105039c */
	__attribute__((noinline)) void popBack()
	{
		std::list<ScanData>::iterator last = entries.end();
		--last;
		decrementCounts(*last);
		entries.erase(last);
	}

	/* 0x810503d8 */
	__attribute__((noinline)) size_t totalPendingItems() const
	{
		SPI::MutexLock lock(mutex);
		size_t g;
		{
			SPI::MutexLock lockGps(mutex);
			g = totalGpsFixes;
		}
		size_t a = countAPs();
		size_t c;
		{
			SPI::MutexLock lockCells(mutex);
			c = totalCells;
		}
		return a + c + g;
	}

	/* 0x81050434 */
	__attribute__((noinline)) void trimToLimit(size_t maxXmlSize)
	{
		while (estimateHistoryXmlSize(*this) > maxXmlSize)
			popBack();
		while (totalPendingItems() + totalSentCount > maxSize && !sentEntries.empty()) {
			totalSentCount -= countScanItems(sentEntries.back());
			std::list<ScanData>::iterator last = sentEntries.end();
			--last;
			sentEntries.erase(last);
		}
	}

	/* 0x810504a4 */
	void add(const ScanData &scan, size_t maxXmlSize)
	{
		SPI::MutexLock lock(mutex);
		dropRedundantFront();
		removeSubsets(scan);
		incrementCounts(scan);
		entries.push_front(scan);
		trimToLimit(maxXmlSize);
	}

	/* 0x81050a4c */
	std::auto_ptr<ScanHistory> cloneSent()
	{
		SPI::MutexLock lock(mutex);
		std::auto_ptr<ScanHistory> copy(new ScanHistory(maxSize));
		copy->sentEntries.swap(sentEntries);
		copy->totalSentCount = totalSentCount;
		totalSentCount = 0;
		return copy;
	}

	/* 0x8105119c */
	std::auto_ptr<ScanHistory> cloneEntries()
	{
		SPI::MutexLock lock(mutex);
		std::auto_ptr<ScanHistory> copy(new ScanHistory(maxSize));
		copy->entries.swap(entries);
		copy->totalAPs = totalAPs;
		copy->totalCells = totalCells;
		copy->totalGpsFixes = totalGpsFixes;
		totalAPs = 0;
		totalCells = 0;
		totalGpsFixes = 0;
		return copy;
	}

	/* 0x81050ad4 */
	void mergeInto(ScanHistory *dest, size_t maxEntries)
	{
		SPI::MutexLock lock(mutex);
		for (std::list<ScanData>::reverse_iterator it = entries.rbegin();
			it != entries.rend(); ++it) {
			dest->add(*it, maxEntries);
		}
	}

	/* 0x81048f1c */
	bool empty() const
	{
		SPI::MutexLock lock(mutex);
		return entries.empty();
	}

	/* 0x81048f40 */
	const ScanData &front() const
	{
		SPI::MutexLock lock(mutex);
		return entries.front();
	}

	/* 0x81048f64 */
	void decrementCounts(const ScanData &scan)
	{
		totalAPs -= scan.aps.size();
		totalCells -= scan.cells.size();
		totalGpsFixes -= scan.organicGps.fixes().size();
	}

	/* 0x81048fb8 */
	std::list<ScanData>::iterator second()
	{
		std::list<ScanData>::iterator it = entries.begin();
		++it;
		return it;
	}

	/* 0x81048fc0 */
	void markSent(const ScanData &scan)
	{
		SPI::MutexLock lock(mutex);
		if (empty())
			return;
		if (entries.size() >= 2) {
			for (std::list<ScanData>::iterator it = second(); it != entries.end(); ++it) {
				if (scanDataMatches(*it, scan)) {
					decrementCounts(scan);
					totalSentCount += countScanItems(scan);
					sentEntries.splice(sentEntries.end(), entries, it);
					return;
				}
			}
		}
		if (scanDataMatches(front(), scan)) {
			totalSentCount += countScanItems(scan);
			sentEntries.push_back(scan);
		}
	}

	/* 0x8104a9d0 */
	size_t countAPs() const
	{
		mutex->lock();
		size_t count = totalAPs;
		mutex->unlock();
		return count;
	}

	/* 0x8104aecc */
	size_t countCells() const
	{
		mutex->lock();
		size_t count = totalCells;
		mutex->unlock();
		return count;
	}

	/* 0x8104b2a4 */
	size_t countGpsFixes() const
	{
		mutex->lock();
		size_t count = totalGpsFixes;
		mutex->unlock();
		return count;
	}

	/* 0x8104ac48, 0x8104b044, 0x8104b65c */
	template <typename T>
	__attribute__((noinline)) static void appendVector(
		const std::vector<T> &src, std::vector<T> &dst)
	{
		dst.insert(dst.end(), src.begin(), src.end());
	}

	/* 0x8104ac80 */
	void getAPs(std::vector<AP> &out) const
	{
		mutex->lock();
		out.clear();
		out.reserve(countAPs());
		for (std::list<ScanData>::const_iterator it = entries.begin(); it != entries.end(); ++it)
			appendVector(it->aps, out);
		mutex->unlock();
	}

	/* 0x8104b07c */
	void getCells(std::vector<SPI::CellTower> &out) const
	{
		mutex->lock();
		out.clear();
		out.reserve(countCells());
		for (std::list<ScanData>::const_iterator it = entries.begin(); it != entries.end(); ++it)
			appendVector(it->cells, out);
		mutex->unlock();
	}

	/* 0x8104b694 */
	void getGpsFixes(std::vector<SPI::GPSFix> &out) const
	{
		mutex->lock();
		out.clear();
		out.reserve(countGpsFixes());
		for (std::list<ScanData>::const_iterator it = entries.begin(); it != entries.end(); ++it)
			appendVector(it->organicGps.fixes(), out);
		mutex->unlock();
	}
};

/* size 0x18 */
class ScanCache {
public:
	/* 0x81030c48 */
	explicit ScanCache(size_t maxSize)
		: _logger("WPS.API.ScanCache")
		, _mutex(SPI::Mutex::newInstance())
		, _maxSize(maxSize)
		, _history(new ScanHistory(Config::instance->scanHistoryMaxSize))
		, _snapshot(0)
	{
	}

	/* 0x81030e04 */
	~ScanCache()
	{
		delete _mutex;
	}

	/* 0x810490a0 */
	void markSent(const ScanData &scan)
	{
		SPI::MutexLock lock(_mutex);
		_history->markSent(scan);
	}

	/* 0x81050514 */
	void add(const ScanData &scan)
	{
		SPI::MutexLock lock(_mutex);
		_history->add(scan, _maxSize);
	}

	/* 0x81050558 */
	const ScanHistory *history() const
	{
		SPI::MutexLock lock(_mutex);
		return _history.get();
	}

	/* 0x81051358 */
	const ScanHistory *snapshot() const
	{
		SPI::MutexLock lock(_mutex);
		return _snapshot.get();
	}

	/* 0x81051234 */
	const ScanHistory *takeSnapshot()
	{
		SPI::MutexLock lock(_mutex);
		_logger.debug("taking snapshot");
		_snapshot = _history->cloneEntries();
		return snapshot();
	}

	/* 0x81050b90 */
	void rollbackSnapshot()
	{
		SPI::MutexLock lock(_mutex);
		_logger.debug("rolling back snapshot");
		std::auto_ptr<ScanHistory> merged(_history->cloneSent());
		_snapshot->mergeInto(merged.get(), _maxSize);
		_history->mergeInto(merged.get(), _maxSize);
		_history = merged;
		_snapshot.reset(0);
	}

	/* 0x81051a7c */
	void clearSnapshot()
	{
		SPI::MutexLock lock(_mutex);
		_logger.debug("clearing snapshot");
		_snapshot.reset(0);
	}

	/* 0x810512b4 */
	void clear()
	{
		SPI::MutexLock lock(_mutex);
		_history->clear();
		_snapshot.reset(0);
	}

private:
	Logger _logger;
	SPI::Mutex *_mutex;
	size_t _maxSize;
	std::auto_ptr<ScanHistory> _history;
	std::auto_ptr<ScanHistory> _snapshot;
};

/* 0x8100ec18 */
WPS_Location *createC_Location(const Location &loc);
/* 0x8100ec9e */
void freeC_Location(WPS_Location *loc);

struct TileId {
	std::string id;
	unsigned long version;
	bool isGsm;
	bool isUser;

	/* 0x8104e754 */
	TileId()
		: id()
		, version(0)
		, isGsm(false)
		, isUser(false)
	{
	}

	/* 0x8104c6ac */
	TileId(const std::string &tileId, unsigned long ver, bool gsm, bool user)
		: id(tileId)
		, version(ver)
		, isGsm(gsm)
		, isUser(user)
	{
	}

	/* 0x81051c90, 0x8104e708 */
	std::string toString() const
	{
		char buf[64];
		SPI::snprintf(buf, sizeof(buf), "%s_%i", id.c_str(), version);
		return std::string(buf);
	}

	/* 0x8105c8e4 */
	bool operator==(const TileId &other) const
	{
		return id == other.id
			&& version == other.version
			&& isGsm == other.isGsm
			&& isUser == other.isUser;
	}

	bool operator<(const TileId &other) const
	{
		if (id != other.id)
			return id.compare(other.id) < 0;
		if (version != other.version)
			return version < other.version;
		if (isGsm != other.isGsm)
			return isGsm < other.isGsm;
		return isUser < other.isUser;
	}

	/* 0x8104f7dc */
	bool overlaps(const TileId &other) const
	{
		if (id.size() == other.id.size())
			return id == other.id;
		if (id.size() < other.id.size())
			return other.id.substr(0, id.size()) == id;
		return id.substr(0, other.id.size()) == other.id;
	}

	/* 0x81050938 */
	__attribute__((noinline)) bool isPrefixOf(const TileId &other) const
	{
		if (id.size() <= other.id.size())
			return other.id.substr(0, id.size()) == id;
		return false;
	}

	/* 0x810509a8 */
	__attribute__((noinline)) bool isParentOf(const TileId &other) const
	{
		if (id.size() < other.id.size())
			return other.id.substr(0, id.size()) == id;
		return false;
	}
};

struct TileDescriptor {
	TileId tileId;
	unsigned long size;
	std::string url;
	bool downloaded;

	inline __attribute__((always_inline)) operator const TileId &() const { return tileId; }
	inline __attribute__((always_inline)) bool overlaps(const TileId &other) const { return tileId.overlaps(other); }
	inline __attribute__((always_inline)) bool isPrefixOf(const TileId &other) const { return tileId.isPrefixOf(other); }
	inline __attribute__((always_inline)) bool isParentOf(const TileId &other) const { return tileId.isParentOf(other); }

	/* 0x81051c90 */
	std::string toString() const
	{
		char buf[64];
		SPI::snprintf(buf, sizeof(buf), "%s_%i", tileId.id.c_str(), tileId.version);
		return std::string(buf);
	}

	/* 0x8104c624 */
	static std::string makeUrl(const std::string &path, const std::string &baseUrl)
	{
		if (baseUrl.size() != 0)
			return (baseUrl + ' ') + path;
		return path;
	}

	/* 0x8104c6e8 */
	TileDescriptor(const std::string &idStr, unsigned long ver, unsigned long sz,
		bool gsm, bool user, const std::string &path, const std::string &baseUrl)
		: tileId(idStr, ver, gsm, user)
		, size(sz)
		, url()
		, downloaded(false)
	{
		url = makeUrl(path, baseUrl);
	}

	/* 0x8104e358 */
	TileDescriptor(const std::string &idStr, unsigned long ver, unsigned long sz,
		bool gsm, bool user, const std::string &localPath)
		: tileId(idStr, ver, gsm, user)
		, size(sz)
		, url(localPath)
		, downloaded(true)
	{
	}

	/* 0x81049c28 */
	~TileDescriptor() {}

	/* 0x8105c938 */
	bool operator==(const TileDescriptor &other) const
	{
		return tileId == other.tileId
			&& downloaded == other.downloaded
			&& url == other.url;
	}

	/* 0x81051d80 */
	bool hasBaseUrl() const
	{
		return url[0] != ' ';
	}

	/* 0x81051da0 */
	std::string getBaseUrl() const
	{
		size_t pos = url.find(' ');
		return std::string(url, 0, pos);
	}

	/* 0x81051cdc */
	std::string getPath() const
	{
		size_t pos = url.find(' ');
		return std::string(url, pos + 1);
	}
};

/* 0x81016c90 */
size_t estimateScanXmlSize(const ScanData &scan);
/* 0x81016cd8 */
size_t estimateAPsXmlSize(const std::vector<AP> &aps);
/* 0x81016cf4 */
size_t estimateCellsXmlSize(const std::vector<SPI::CellTower> &cells);
/* 0x81016d06 */
size_t estimateGpsXmlSize(const std::vector<SPI::GPSFix> &fixes);

/* 0x81016d20 */
void buildLocationRQ(const Auth &auth, StreetAddressLookup lookup,
	const ScanData &scan, std::string &outXml, long rqTime);
/* 0x81016e12 */
void buildRegistrationRQ(const Auth &auth, const Auth &user,
	const std::string &macPrefix, std::string &outXml);
/* 0x81016f18 */
size_t estimateHistoryXmlSize(const ScanHistory &history);
/* 0x81016f68 */
void buildTilingRQ(const Auth &auth, const ScanHistory &history,
	int maxSize, int maxCellSize, bool includeAp, bool includeGsm,
	std::string &outXml);

/* 0x81017072 */
SPI::DOMNode *findChildElement(const SPI::DOMNode *node, const std::string &name);
/* 0x81017142 */
bool parseErrorMessage(SPI::DOMDocument *doc, std::string &outError);
/* 0x810171ea */
double parseDoubleChild(const SPI::DOMNode *node, const std::string &name);
/* 0x81017252 */
void parseLatLon(const SPI::DOMNode *node, double &lat, double &lon);
/* 0x810172cc */
std::string parseStringChild(const SPI::DOMNode *node, const std::string &name);
/* 0x81017300 */
void parseNamedCodeChild(const SPI::DOMNode *node, const std::string &name, NamedCode &out);
/* 0x810173e4 */
void parseStreetAddress(const SPI::DOMNode *node, std::auto_ptr<StreetAddress> &out);
/* 0x81017726 */
bool parseLocationRS(SPI::DOMDocument *doc, Location &outLoc, unsigned long defaultAge);
/* 0x810179f0 */
bool hasErrorElement(const SPI::DOMNode *node);
/* 0x81017a4c */
bool hasNoErrorDocument(SPI::DOMDocument *doc);
/* 0x81017a7a */
bool parseRegistrationRS(SPI::DOMDocument *doc);
/* 0x81017a82 */
bool parseTileElement(const SPI::DOMNode *node, const std::string &baseUrl,
	std::list<TileDescriptor> &outTiles);
/* 0x81017d14 */
bool parseTileList(const SPI::DOMNode *node, const std::string &baseUrl,
	std::list<TileDescriptor> &outTiles);
/* 0x81017d9a */
bool parseTilingRS(SPI::DOMDocument *doc, std::list<TileDescriptor> &outTiles);

} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::TileId)
SKYHOOK_ALWAYS_INLINE_ALLOC(WPS::TileDescriptor)
SKYHOOK_INLINE_ALLOC(WPS::ScanData)
SKYHOOK_INLINE_ALLOC(WPS::Location)

namespace std {
template <>
inline __attribute__((always_inline)) vector<string>::~vector()
{
	this->_Tidy();
}

template <>
inline __attribute__((always_inline)) list<WPS::Location>::const_iterator
list<WPS::Location>::begin() const
{
	return const_iterator(this->_Nextnode(this->_Myhead), this);
}

template <>
inline __attribute__((noinline)) WPS::AP *
_Move<WPS::AP *, WPS::AP *>(WPS::AP *first, WPS::AP *last, WPS::AP *dest)
{
	for (; first != last; ++dest, ++first)
		*dest = *first;
	return dest;
}

template <>
inline __attribute__((always_inline)) WPS::AP *
_Copy_impl<WPS::AP *, WPS::AP *>(WPS::AP *first, WPS::AP *last, WPS::AP *dest)
{
	return _Move(first, last, dest);
}

template <>
inline __attribute__((noinline)) WPS::SPI::CellTower *
_Move<WPS::SPI::CellTower *, WPS::SPI::CellTower *>(
	WPS::SPI::CellTower *first, WPS::SPI::CellTower *last, WPS::SPI::CellTower *dest)
{
	for (; first != last; ++dest, ++first)
		*dest = *first;
	return dest;
}

template <>
inline __attribute__((noinline)) WPS::SPI::CellTower *
_Move_backward<WPS::SPI::CellTower *, WPS::SPI::CellTower *>(
	WPS::SPI::CellTower *first, WPS::SPI::CellTower *last, WPS::SPI::CellTower *dest)
{
	while (first != last)
		*--dest = *--last;
	return dest;
}

template <>
inline __attribute__((noinline)) WPS::SPI::GPSFix *
_Move<WPS::SPI::GPSFix *, WPS::SPI::GPSFix *>(
	WPS::SPI::GPSFix *first, WPS::SPI::GPSFix *last, WPS::SPI::GPSFix *dest)
{
	for (; first != last; ++dest, ++first)
		*dest = *first;
	return dest;
}

template <>
inline __attribute__((noinline)) WPS::SPI::GPSFix *
_Move_backward<WPS::SPI::GPSFix *, WPS::SPI::GPSFix *>(
	WPS::SPI::GPSFix *first, WPS::SPI::GPSFix *last, WPS::SPI::GPSFix *dest)
{
	while (first != last)
		*--dest = *--last;
	return dest;
}

template <>
inline __attribute__((always_inline)) void
_Chunked_merge<WPS::SPI::CellTower *, WPS::SPI::CellTower *, int, WPS::CellLess>(
	WPS::SPI::CellTower *first, WPS::SPI::CellTower *last, WPS::SPI::CellTower *dest,
	int chunk, int count, WPS::CellLess pred)
{
	for (int pairChunk = chunk * 2; pairChunk <= count; count -= pairChunk) {
		WPS::SPI::CellTower *mid1 = first + chunk;
		WPS::SPI::CellTower *mid2 = mid1 + chunk;
		dest = _Merge(first, mid1, mid1, mid2, dest, pred);
		first = mid2;
	}
	if (count <= chunk)
		_Move(first, last, dest);
	else {
		WPS::SPI::CellTower *mid1 = first + chunk;
		_Merge(first, mid1, mid1, last, dest, pred);
	}
}

template <>
inline __attribute__((noinline)) void
list<WPS::TileId>::push_back(const WPS::TileId &val)
{
	this->_Insert(this->_Unchecked_end(), val);
}

template <>
inline __attribute__((noinline))
pair<WPS::ScanData, WPS::Location>::pair(const WPS::ScanData &scan, const WPS::Location &loc)
	: first(scan)
	, second(loc)
{
}

template <>
inline __attribute__((always_inline))
_List_buy<WPS::TileDescriptor, allocator<WPS::TileDescriptor> >::_Nodeptr
_List_buy<WPS::TileDescriptor, allocator<WPS::TileDescriptor> >::_Buynode(
	_Nodeptr next, _Nodeptr prev, const WPS::TileDescriptor &val)
{
	_Nodeptr pnode = this->_Buyheadnode();
	if (next != 0) {
		this->_Nextnode(pnode) = next;
		this->_Prevnode(pnode) = prev;
	}
	if (pnode != 0)
		new (&this->_Myval(pnode)) skyhook_detail::PlacementSlot<WPS::TileDescriptor>(val);
	return pnode;
}
template <>
inline __attribute__((always_inline))
_List_alloc<false, _List_base_types<WPS::TileDescriptor, allocator<WPS::TileDescriptor> > >::_List_alloc(
	const allocator<WPS::TileDescriptor> &al)
{
	(void)al;
	this->_Myhead = this->_Buyheadnode();
}

template <>
inline __attribute__((noinline))
_Vector_const_iterator<_Vector_val<_Simple_types<WPS::AP>, allocator<WPS::AP> > >::difference_type
_Vector_const_iterator<_Vector_val<_Simple_types<WPS::AP>, allocator<WPS::AP> > >::operator-(
	const _Myiter &right) const
{
	return this->_Ptr - right._Ptr;
}

template <>
inline __attribute__((noinline))
list<WPS::TileDescriptor>::~list() _NOEXCEPT
{
	this->_Tidy();
}

template <>
inline __attribute__((noinline))
_Vector_iterator<_Vector_val<_Simple_types<WPS::SPI::GPSFix>, allocator<WPS::SPI::GPSFix> > > &
_Vector_iterator<_Vector_val<_Simple_types<WPS::SPI::GPSFix>, allocator<WPS::SPI::GPSFix> > >::operator++()
{
	++this->_Ptr;
	return *this;
}
} /* namespace std */

#endif /* SKYHOOK_XML_PROTOCOL_H */
