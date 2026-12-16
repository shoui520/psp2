#include "xml_protocol.h"

#include <cstring>

namespace WPS {

namespace SPI {

/* 0x81032f14 */
static inline int compareTick(const unsigned long &a, const unsigned long &b)
{
	if (a == b)
		return 0;
	return ((int)(a - b) > 0) ? -1 : 1;
}

/* 0x81038e44 */
static inline int compareUint64(const uint64_t &a, const uint64_t &b)
{
	if (a == b)
		return 0;
	return (a < b) ? -1 : 1;
}

/* 0x81038e6c */
static inline int compareUint32(const uint32_t &a, const uint32_t &b)
{
	if (a < b)
		return -1;
	return (b < a) ? 1 : 0;
}

/* 0x81038e88 */
static inline int compareDouble(const double &a, const double &b)
{
	if (a < b)
		return -1;
	return (b < a) ? 1 : 0;
}

/* 0x81038eb8 */
static inline int compareFloat(const float &a, const float &b)
{
	if (a < b)
		return -1;
	return (b < a) ? 1 : 0;
}

/* 0x8100ee8c */
int GPSFix::compare(const GPSFix &other) const
{
	int cmp = compareTick(tickMs, other.tickMs);
	if (cmp != 0)
		return -cmp;
	cmp = compareUint64(timestampMs, other.timestampMs);
	if (cmp != 0)
		return -cmp;
	cmp = compareUint32(timestampSec, other.timestampSec);
	if (cmp != 0)
		return -cmp;
	cmp = compareDouble(latitude, other.latitude);
	if (cmp != 0)
		return cmp;
	cmp = compareDouble(longitude, other.longitude);
	if (cmp != 0)
		return cmp;
	cmp = (int)numSatellites - (int)other.numSatellites;
	if (cmp != 0)
		return cmp;
	cmp = (int)vdop - (int)other.vdop;
	if (cmp != 0)
		return cmp;
	cmp = compareFloat(hdop, other.hdop);
	if (cmp != 0)
		return cmp;

	if ((altitude != DBL_MAX) != (other.altitude != DBL_MAX))
		return (altitude != DBL_MAX) ? 1 : -1;
	cmp = compareDouble(altitude, other.altitude);
	if (cmp != 0)
		return cmp;

	if ((height != DBL_MAX) != (other.height != DBL_MAX))
		return (height != DBL_MAX) ? 1 : -1;
	cmp = compareDouble(height, other.height);
	if (cmp != 0)
		return cmp;

	if ((speed != DBL_MAX) != (other.speed != DBL_MAX))
		return (speed != DBL_MAX) ? 1 : -1;
	cmp = compareDouble(speed, other.speed);
	if (cmp != 0)
		return cmp;

	if ((bearing != DBL_MAX) != (other.bearing != DBL_MAX))
		return (bearing != DBL_MAX) ? 1 : -1;
	cmp = compareDouble(bearing, other.bearing);
	if (cmp != 0)
		return cmp;

	return (int)quality - (int)other.quality;
}

} /* namespace SPI */

namespace {

const char kWpsNamespace[] = "http://skyhookwireless.com/wps/2005";

/* 0x81049c48 */
void ensureCapacity(std::string &buf, size_t extra)
{
	if (buf.capacity() - buf.size() < extra) {
		if (buf.size() == 0) {
			std::string empty;
			empty.swap(buf);
		}
		buf.reserve(buf.size() + extra);
	}
}

/* 0x81049cc0 */
std::string &appendCString(std::string &buf, const char *str)
{
	return buf.append(str, (*str != '\0') ? std::strlen(str) : 0);
}

/* 0x81049df0 */
std::string &appendLong(std::string &buf, long value)
{
	char tmp[32];
	int len = SPI::snprintf(tmp, sizeof(tmp), "%ld", value);
	return buf.append(tmp, len);
}

/* 0x8104a4c4 */
std::string &appendInt(std::string &buf, int value)
{
	char tmp[32];
	int len = SPI::snprintf(tmp, sizeof(tmp), "%d", value);
	return buf.append(tmp, len);
}

/* 0x8104a798 */
std::string &appendDouble(std::string &buf, double value)
{
	char tmp[32];
	int len = SPI::snprintf(tmp, sizeof(tmp), "%.6f", value);
	return buf.append(tmp, len);
}

/* 0x8104a99c */
std::string &appendBool(std::string &buf, bool value)
{
	const char *str = value ? "true" : "false";
	return buf.append(str, (*str != '\0') ? std::strlen(str) : 0);
}

/* 0x8104a270 */
std::string xmlEscape(const std::string &src)
{
	std::string::const_iterator it;
	for (it = src.begin(); it != src.end(); ++it) {
		unsigned char ch = (unsigned char)*it;
		if (ch == '&' || ch == '"' || ch == '\'' || ch == '<' || ch == '>' ||
			ch < 0x20 || ch > 0x7f) {
			break;
		}
	}
	if (it == src.end())
		return src;

	std::string out;
	out.reserve(src.size());
	out.replace(out.end(), out.end(), src.begin(), it);
	for (; it != src.end(); ++it) {
		unsigned char ch = (unsigned char)*it;
		switch (*it) {
		case '&':
			appendCString(out, "&amp;");
			break;
		case '<':
			appendCString(out, "&lt;");
			break;
		case '>':
			appendCString(out, "&gt;");
			break;
		case '"':
			appendCString(out, "&quot;");
			break;
		case '\'':
			appendCString(out, "&apos;");
			break;
		default:
			if (ch >= 0x20 && ch <= 0x7f) {
				out.append(1, (char)ch);
			} else {
				out += "&#";
				out += SPI::ltoa((long)ch, 10);
				out.append(1, ';');
			}
			break;
		}
	}
	return out;
}

struct XmlnsVersionAttr {
	const char *version;
};

/* 0x81049ce4 */
std::string &appendXmlnsVersion(std::string &buf, const XmlnsVersionAttr &attr)
{
	appendCString(buf, "xmlns='");
	buf.append(kWpsNamespace, 35);
	appendCString(buf, "' version='");
	appendCString(buf, attr.version);
	return appendCString(buf, "'");
}

struct LookupAttr {
	StreetAddressLookup lookup;
};

/* 0x81049d80 */
std::string &appendLookupAttr(std::string &buf, const LookupAttr &attr)
{
	ensureCapacity(buf, 64);
	appendCString(buf, " street-address-lookup='");
	if (attr.lookup > LOOKUP_NONE) {
		if (attr.lookup <= LOOKUP_LIMITED)
			appendCString(buf, "limited");
		else if (attr.lookup <= LOOKUP_FULL)
			appendCString(buf, "full");
	} else if (attr.lookup >= LOOKUP_NONE) {
		appendCString(buf, "none");
	}
	return appendCString(buf, "'");
}

struct AuthElement {
	const Auth *auth;
};

/* 0x8104a41c */
std::string &appendAuthElement(std::string &buf, const AuthElement &elem)
{
	ensureCapacity(buf, elem.auth->username.size() + elem.auth->realm.size() + 128);
	appendCString(buf, "<authentication version='2.0'><simple><username>");
	buf.append(xmlEscape(elem.auth->username));
	appendCString(buf, "</username><realm>");
	buf.append(xmlEscape(elem.auth->realm));
	return appendCString(buf, "</realm></simple></authentication>");
}

struct APListWriter {
	const unsigned long *nowMs;
	const std::vector<AP> *aps;
};

/* 0x8104a508 */
std::string &appendAPList(std::string &buf, const APListWriter &writer)
{
	ensureCapacity(buf, estimateAPsXmlSize(*writer.aps));
	for (std::vector<AP>::const_iterator it = writer.aps->begin();
		it != writer.aps->end(); ++it) {
		appendCString(
			appendInt(
				appendCString(
					appendCString(buf, "<access-point><mac>").append(it->mac.toString()),
					"</mac><signal-strength>"),
				it->rssi),
			"</signal-strength>");
		long age = (long)(*writer.nowMs - it->timestamp);
		if (age > 0) {
			appendCString(appendLong(appendCString(buf, "<age>"), age), "</age>");
		}
		appendCString(buf, "</access-point>");
	}
	return buf;
}

struct CellListWriter {
	const unsigned long *nowMs;
	const std::vector<SPI::CellTower> *cells;
};

/* 0x8104a5e8 */
std::string &appendCellList(std::string &buf, const CellListWriter &writer)
{
	ensureCapacity(buf, estimateCellsXmlSize(*writer.cells));
	for (std::vector<SPI::CellTower>::const_iterator it = writer.cells->begin();
		it != writer.cells->end(); ++it) {
		SPI::CellId::Type type = it->id.type;
		if (type == SPI::CellId::TYPE_GSM || type == SPI::CellId::TYPE_UMTS) {
			appendCString(buf, (type == SPI::CellId::TYPE_GSM) ? "<gsm-tower>" : "<umts-tower>");
			appendCString(buf, "<mcc>");
			appendInt(buf, it->id.mcc);
			appendCString(buf, "</mcc><mnc>");
			appendInt(buf, it->id.mnc);
			appendCString(buf, "</mnc>");
			appendCString(buf, "<lac>");
			appendInt(buf, it->id.lac);
			appendCString(buf, "</lac><ci>");
			appendInt(buf, it->id.cellId);
			appendCString(buf, "</ci>");
		} else {
			appendCString(buf, "<lte-tower><mcc>");
			appendInt(buf, it->id.mcc);
			appendCString(buf, "</mcc><mnc>");
			appendInt(buf, it->id.mnc);
			appendCString(buf, "</mnc><eucid>");
			appendInt(buf, it->id.cellId);
			appendCString(buf, "</eucid>");
		}
		appendCString(buf, "<rssi>");
		appendInt(buf, it->rssi);
		appendCString(buf, "</rssi>");
		if (it->timing != 0) {
			appendCString(buf, "<timing-advance>");
			appendInt(buf, it->timing);
			appendCString(buf, "</timing-advance>");
		}
		long age = (long)(*writer.nowMs - it->timestamp);
		if (age > 0) {
			appendCString(buf, "<age>");
			appendLong(buf, age);
			appendCString(buf, "</age>");
		}
		if (type == SPI::CellId::TYPE_GSM)
			appendCString(buf, "</gsm-tower>");
		else if (type == SPI::CellId::TYPE_UMTS)
			appendCString(buf, "</umts-tower>");
		else
			appendCString(buf, "</lte-tower>");
	}
	return buf;
}

struct GpsListWriter {
	const unsigned long *nowMs;
	const std::vector<SPI::GPSFix> *fixes;
};

/* 0x8104a7dc */
std::string &appendGpsList(std::string &buf, const GpsListWriter &writer)
{
	ensureCapacity(buf, estimateGpsXmlSize(*writer.fixes));
	for (std::vector<SPI::GPSFix>::const_iterator it = writer.fixes->begin();
		it != writer.fixes->end(); ++it) {
		appendCString(buf, "<gps-location fix='");
		appendInt(buf, it->quality);
		appendCString(buf, "' nsat='");
		appendInt(buf, it->numSatellites);
		appendCString(buf, "'><latitude>");
		appendDouble(buf, it->latitude);
		appendCString(buf, "</latitude><longitude>");
		appendDouble(buf, it->longitude);
		appendCString(buf, "</longitude>");
		if (it->vdop != 0.0f) {
			appendCString(buf, "<hpe>");
			appendInt(buf, (int)it->vdop);
			appendCString(buf, "</hpe>");
		}
		if (it->altitude != DBL_MAX) {
			appendCString(buf, "<altitude>");
			appendDouble(buf, it->altitude);
			appendCString(buf, "</altitude>");
		}
		if (it->height != DBL_MAX) {
			appendCString(buf, "<height>");
			appendDouble(buf, it->height);
			appendCString(buf, "</height>");
		}
		if (it->speed != DBL_MAX) {
			appendCString(buf, "<speed>");
			appendDouble(buf, it->speed);
			appendCString(buf, "</speed>");
		}
		appendCString(buf, "<age>");
		appendLong(buf, (long)(*writer.nowMs - it->tickMs));
		appendCString(buf, "</age>");
		appendCString(buf, "</gps-location>");
	}
	return buf;
}

struct APEqual {
	bool operator()(const AP &a, const AP &b) const { return a.compare(b) == 0; }
};

struct CellEqual {
	bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return a.compare(b) == 0;
	}
};

struct GpsLess {
	bool operator()(const SPI::GPSFix &a, const SPI::GPSFix &b) const
	{
		return a.compare(b) < 0;
	}
};

} /* namespace */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((always_inline)) void
_Chunked_merge<WPS::SPI::GPSFix *, WPS::SPI::GPSFix *, int, WPS::GpsLess>(
	WPS::SPI::GPSFix *first, WPS::SPI::GPSFix *last, WPS::SPI::GPSFix *dest,
	int chunk, int count, WPS::GpsLess pred)
{
	for (int pairChunk = chunk * 2; pairChunk <= count; count -= pairChunk) {
		WPS::SPI::GPSFix *mid1 = first + chunk;
		WPS::SPI::GPSFix *mid2 = mid1 + chunk;
		dest = _Merge(first, mid1, mid1, mid2, dest, pred);
		first = mid2;
	}
	if (count <= chunk)
		_Move(first, last, dest);
	else {
		WPS::SPI::GPSFix *mid1 = first + chunk;
		_Merge(first, mid1, mid1, last, dest, pred);
	}
}
} /* namespace std */

namespace WPS {
namespace {

struct GpsEqual {
	bool operator()(const SPI::GPSFix &a, const SPI::GPSFix &b) const
	{
		return a.compare(b) == 0;
	}
};

/* 0x8104ad68, 0x8104b148, 0x8104c3d0 */
template <typename T, typename Less, typename Equal>
void sortAndUnique(std::vector<T> &vec, Equal eq, Less less)
{
	std::stable_sort(vec.begin(), vec.end(), less);
	vec.erase(std::unique(vec.begin(), vec.end(), eq), vec.end());
}

struct HistoryWriter {
	const unsigned long *nowMs;
	const ScanHistory *history;
};

/* 0x8104ade8 */
std::string &appendHistoryAPs(std::string &buf, const HistoryWriter &writer)
{
	if (writer.history->countAPs() != 0) {
		std::vector<AP> aps;
		writer.history->getAPs(aps);
		sortAndUnique(aps, APEqual(), APLess());
		ensureCapacity(buf, estimateAPsXmlSize(aps));
		appendCString(buf, "<access-points>");
		APListWriter listWriter = { writer.nowMs, &aps };
		appendAPList(buf, listWriter);
		appendCString(buf, "</access-points>");
	}
	return buf;
}

/* 0x8104b1c0 */
std::string &appendHistoryCells(std::string &buf, const HistoryWriter &writer)
{
	if (writer.history->countCells() != 0) {
		std::vector<SPI::CellTower> cells;
		writer.history->getCells(cells);
		sortAndUnique(cells, CellEqual(), CellLess());
		ensureCapacity(buf, estimateCellsXmlSize(cells));
		appendCString(buf, "<cell-towers>");
		CellListWriter listWriter = { writer.nowMs, &cells };
		appendCellList(buf, listWriter);
		appendCString(buf, "</cell-towers>");
	}
	return buf;
}

/* 0x8104c444 */
std::string &appendHistoryGps(std::string &buf, const HistoryWriter &writer)
{
	if (writer.history->countGpsFixes() != 0) {
		std::vector<SPI::GPSFix> fixes;
		writer.history->getGpsFixes(fixes);
		sortAndUnique(fixes, GpsEqual(), GpsLess());
		ensureCapacity(buf, estimateGpsXmlSize(fixes));
		appendCString(buf, "<gps-locations>");
		GpsListWriter listWriter = { writer.nowMs, &fixes };
		appendGpsList(buf, listWriter);
		appendCString(buf, "</gps-locations>");
	}
	return buf;
}

} /* anonymous namespace */

/* 0x81016c90 */
size_t estimateScanXmlSize(const ScanData &scan)
{
	return (scan.aps.size() << 7) + (scan.cells.size() << 7) + (scan.organicGps.fixes().size() << 8);
}

/* 0x81016cd8 */
size_t estimateAPsXmlSize(const std::vector<AP> &aps)
{
	return aps.size() << 7;
}

/* 0x81016cf4 */
size_t estimateCellsXmlSize(const std::vector<SPI::CellTower> &cells)
{
	return cells.size() << 7;
}

/* 0x81016d06 */
size_t estimateGpsXmlSize(const std::vector<SPI::GPSFix> &fixes)
{
	return fixes.size() << 8;
}

/* 0x81016d20 */
void buildLocationRQ(const Auth &auth, StreetAddressLookup lookup,
	const ScanData &scan, std::string &outXml, long rqTime)
{
	unsigned long nowMs = SPI::getTickCountMs();
	outXml.clear();
	ensureCapacity(outXml, estimateScanXmlSize(scan) + 480);
	XmlnsVersionAttr ver = { "2.19" };
	LookupAttr lookupAttr = { lookup };
	appendLookupAttr(appendXmlnsVersion(appendCString(outXml, "<LocationRQ "), ver), lookupAttr);
	if (rqTime >= 0) {
		appendCString(appendLong(appendCString(outXml, " rqtime='"), rqTime), "'");
	}
	AuthElement authElem = { &auth };
	APListWriter apWriter = { &nowMs, &scan.aps };
	CellListWriter cellWriter = { &nowMs, &scan.cells };
	GpsListWriter gpsWriter = { &nowMs, &scan.organicGps.fixes() };
	appendCString(
		appendGpsList(
			appendCellList(
				appendAPList(
					appendAuthElement(appendCString(outXml, ">"), authElem),
					apWriter),
				cellWriter),
			gpsWriter),
		"</LocationRQ>");
}

/* 0x81016e12 */
void buildRegistrationRQ(const Auth &auth, const Auth &user,
	const std::string &macPrefix, std::string &outXml)
{
	outXml.clear();
	ensureCapacity(outXml, 480);
	appendCString(outXml, "<RegistrationRQ ");
	XmlnsVersionAttr ver = { "2.19" };
	appendXmlnsVersion(outXml, ver);
	if (!macPrefix.empty()) {
		appendCString(outXml, " mac-prefix='");
		outXml.append(macPrefix);
		appendCString(outXml, "'");
	}
	appendCString(outXml, ">");
	AuthElement authElem = { &auth };
	appendAuthElement(outXml, authElem);
	appendCString(outXml, "<simple><username>");
	outXml.append(user.username);
	appendCString(outXml, "</username><realm>");
	outXml.append(xmlEscape(user.realm));
	appendCString(outXml, "</realm></simple>");
	appendCString(outXml, "</RegistrationRQ>");
}

/* 0x81016f18 */
size_t estimateHistoryXmlSize(const ScanHistory &history)
{
	history.mutex->lock();
	size_t gpsCount = history.totalGpsFixes;
	history.mutex->unlock();
	history.mutex->lock();
	size_t apCount = history.totalAPs;
	history.mutex->unlock();
	history.mutex->lock();
	size_t cellCount = history.totalCells;
	history.mutex->unlock();
	return (apCount << 7) + (cellCount << 7) + (gpsCount << 8);
}

/* 0x81016f68 */
void buildTilingRQ(const Auth &auth, const ScanHistory &history,
	int maxSize, int maxCellSize, bool includeAp, bool includeGsm,
	std::string &outXml)
{
	unsigned long nowMs = SPI::getTickCountMs();
	outXml.clear();
	ensureCapacity(outXml, estimateHistoryXmlSize(history) + 672);
	XmlnsVersionAttr ver = { "2.19" };
	AuthElement authElem = { &auth };
	HistoryWriter apWriter = { &nowMs, &history };
	HistoryWriter cellWriter = { &nowMs, &history };
	HistoryWriter gpsWriter = { &nowMs, &history };
	appendCString(
		appendHistoryGps(
			appendHistoryCells(
				appendHistoryAPs(
					appendAuthElement(
						appendCString(
							appendBool(
								appendCString(
									appendBool(
										appendCString(
											appendInt(
												appendCString(
													appendInt(
														appendXmlnsVersion(outXml.append("<TilingRQ ", 10), ver).append(" maxSize='", 10),
														maxSize),
													"' maxCellSize='"),
												maxCellSize),
											"' include-ap='"),
										includeAp),
									"' include-gsm='"),
								includeGsm),
							"'>"),
						authElem),
					apWriter),
				cellWriter),
			gpsWriter),
		"</TilingRQ>");
}

/* 0x81017072 */
__attribute__((noinline)) SPI::DOMNode *findChildElement(const SPI::DOMNode *node, const std::string &name)
{
	std::auto_ptr<SPI::DOMNodeList> children(node->getChildren());
	for (unsigned int i = 0; i < children->size(); ++i) {
		SPI::DOMNode *child = children->item(i);
		if (child->getNamespace() == kWpsNamespace && child->getLocalName() == name)
			return child;
		delete child;
	}
	return NULL;
}

/* 0x81017142 */
bool parseErrorMessage(SPI::DOMDocument *doc, std::string &outError)
{
	std::auto_ptr<SPI::DOMNode> root(doc->getRoot());
	if (root.get() == NULL)
		return false;
	std::auto_ptr<SPI::DOMNode> errNode(findChildElement(root.get(), "error"));
	if (errNode.get() == NULL)
		return false;
	outError = errNode->getValue();
	return true;
}

/* 0x810171ea */
double parseDoubleChild(const SPI::DOMNode *node, const std::string &name)
{
	SPI::DOMNode *child = findChildElement(node, name);
	if (child == NULL)
		return 0.0;
	double val = SPI::strtod(child->getValue());
	delete child;
	return val;
}

/* 0x81017252 */
void parseLatLon(const SPI::DOMNode *node, double &lat, double &lon)
{
	lat = parseDoubleChild(node, "latitude");
	lon = parseDoubleChild(node, "longitude");
}

/* 0x810172cc */
std::string parseStringChild(const SPI::DOMNode *node, const std::string &name)
{
	std::auto_ptr<SPI::DOMNode> child(findChildElement(node, name));
	if (child.get() == NULL)
		return "";
	return child->getValue();
}

/* 0x81017300 */
void parseNamedCodeChild(const SPI::DOMNode *node, const std::string &name, NamedCode &out)
{
	std::auto_ptr<SPI::DOMNode> child(findChildElement(node, name));
	if (child.get() != NULL) {
		out.name = child->getValue();
		out.code = child->getAttribute("", "code");
		if (out.code.size() != 2)
			out.code.clear();
	}
}

/* 0x810173e4 */
void parseStreetAddress(const SPI::DOMNode *node, std::auto_ptr<StreetAddress> &out)
{
	std::auto_ptr<SPI::DOMNode> addrNode(findChildElement(node, "street-address"));
	if (addrNode.get() == NULL)
		return;

	out.reset(new StreetAddress());
	out->streetNumber = parseStringChild(addrNode.get(), "street-number");
	out->city = parseStringChild(addrNode.get(), "city");
	out->postalCode = parseStringChild(addrNode.get(), "postal-code");
	out->county = parseStringChild(addrNode.get(), "county");
	out->province = parseStringChild(addrNode.get(), "province");
	out->region = parseStringChild(addrNode.get(), "region");
	parseNamedCodeChild(addrNode.get(), "state", out->state);
	parseNamedCodeChild(addrNode.get(), "country", out->country);

	std::auto_ptr<SPI::DOMNodeList> children(addrNode->getChildren());
	for (unsigned int i = 0; i < children->size(); ++i) {
		std::auto_ptr<SPI::DOMNode> child(children->item(i));
		if (child->getNamespace() == kWpsNamespace && child->getLocalName() == "address-line")
			out->addressLines.push_back(child->getValue());
	}
}

/* 0x81017726 */
bool parseLocationRS(SPI::DOMDocument *doc, Location &outLoc, unsigned long defaultAge)
{
	if (doc == NULL)
		return false;
	std::auto_ptr<SPI::DOMNode> root(doc->getRoot());
	if (root.get() == NULL)
		return false;
	std::auto_ptr<SPI::DOMNode> locNode(findChildElement(root.get(), "location"));
	if (locNode.get() == NULL)
		return false;

	outLoc.hpe = parseDoubleChild(locNode.get(), "hpe");
	outLoc.nap = (uint16_t)SPI::strtoul(locNode->getAttribute("", "nap"));
	outLoc.ncell = (uint16_t)SPI::strtoul(locNode->getAttribute("", "ncell"));
	outLoc.nlac = (uint16_t)SPI::strtoul(locNode->getAttribute("", "nlac"));
	unsigned long age = SPI::strtoul(locNode->getAttribute("", "age"));
	long rqTime = (long)SPI::strtoul(locNode->getAttribute("", "rqtime"));

	unsigned long ageOffset = defaultAge;
	if (rqTime > 0) {
		uint64_t utcMs = 0;
		SPI::getCurrentUtcTimeMs(&utcMs);
		long diffSec = (long)(utcMs / 1000) - rqTime;
		long zero = 0;
		ageOffset = (unsigned long)(1000 * std::max(diffSec, zero));
	}

	outLoc.timestamp = SPI::getTickCountMs() - (ageOffset + age);
	parseLatLon(locNode.get(), outLoc.latitude, outLoc.longitude);
	parseStreetAddress(locNode.get(), outLoc.streetAddress);
	return true;
}

/* 0x810179f0 */
bool hasErrorElement(const SPI::DOMNode *node)
{
	SPI::DOMNode *errNode = findChildElement(node, "error");
	if (errNode != NULL) {
		delete errNode;
		return true;
	}
	return false;
}

/* 0x81017a4c */
bool hasNoErrorDocument(SPI::DOMDocument *doc)
{
	if (doc == NULL)
		return false;
	SPI::DOMNode *root = doc->getRoot();
	if (root == NULL)
		return false;
	bool ok = !hasErrorElement(root);
	delete root;
	return ok;
}

/* 0x81017a7a */
bool parseRegistrationRS(SPI::DOMDocument *doc)
{
	return hasNoErrorDocument(doc);
}

/* 0x81017a82 */
bool parseTileElement(const SPI::DOMNode *node, const std::string &baseUrl,
	std::list<TileDescriptor> &outTiles)
{
	std::string name = node->getLocalName();
	bool isTile = (name == "tile");
	bool isGsm = (name == "gsm-tile");
	bool isUser = (name == "user-tile");
	if (!isTile && !isGsm && !isUser)
		return true;

	std::auto_ptr<SPI::DOMNode> urlNode(findChildElement(node, "url"));
	if (urlNode.get() == NULL)
		return false;

	std::string id = node->getAttribute("", "id");
	std::string versionStr = node->getAttribute("", "version");
	std::string sizeStr = node->getAttribute("", "size");
	std::string urlPath = urlNode->getValue();

	if (id.empty() || versionStr.empty() || urlPath.empty())
		return false;

	std::string fullPath = std::string("/tiling") + urlPath;
	unsigned long size = sizeStr.empty() ? 0 : SPI::strtoul(sizeStr);
	unsigned long version = SPI::strtoul(versionStr);
	TileDescriptor desc(id, version, size, isGsm, isUser, fullPath, baseUrl);
	outTiles.push_back(desc);
	return true;
}

/* 0x81017d14 */
bool parseTileList(const SPI::DOMNode *node, const std::string &baseUrl,
	std::list<TileDescriptor> &outTiles)
{
	std::auto_ptr<SPI::DOMNodeList> children(node->getChildren());
	for (unsigned int i = 0; i < children->size(); ++i) {
		std::auto_ptr<SPI::DOMNode> child(children->item(i));
		if (!parseTileElement(child.get(), baseUrl, outTiles))
			return false;
	}
	return true;
}

/* 0x81017d9a */
bool parseTilingRS(SPI::DOMDocument *doc, std::list<TileDescriptor> &outTiles)
{
	if (doc == NULL)
		return false;
	std::auto_ptr<SPI::DOMNode> root(doc->getRoot());
	if (root.get() == NULL)
		return false;
	std::string baseUrl = root->getAttribute("", "base-url");
	return parseTileList(root.get(), baseUrl, outTiles);
}

} /* namespace WPS */
