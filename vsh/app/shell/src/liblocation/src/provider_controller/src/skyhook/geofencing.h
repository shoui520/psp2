#ifndef SKYHOOK_GEOFENCING_H
#define SKYHOOK_GEOFENCING_H

#include "config.h"
#include "wps_spi.h"
#include "xml_protocol.h"

#include <list>
#include <stdint.h>
#include <string>

namespace WPS {

enum GeofenceType {
	GEOFENCE_ENTER = 0,
	GEOFENCE_LEAVE = 1
};

/* size 0x28 */
struct WPS_Geofence {
	uint32_t id;
	double latitude;
	double longitude;
	uint32_t radius;
	GeofenceType type;
	unsigned long period;
};

typedef int (*GeofenceCallback)(void *arg, const WPS_Geofence *fence,
	const WPS_Location *location, int reserved);

/* size 0x40 */
struct GeofenceEntry {
	uint32_t handle;
	WPS_Geofence fence;
	GeofenceCallback callback;
	void *callbackArg;
	bool triggered;
	long travelTimeMs;

	/* 0x8100fcc8 */
	GeofenceEntry();

	/* 0x8100fcd8 */
	unsigned int effectiveRadius() const;

	/* 0x8100fcee */
	static bool hasEnoughOverlap(double overlap, int fenceRadius, int hpe);

	/* 0x8100fd58 */
	void update(const Location &loc);

	/* 0x8100fe7e */
	int invokeCallback(const Location &loc) const;

	/* 0x8100fea4 */
	unsigned long effectivePeriod() const;

	/* 0x8100fec0 */
	std::string toString() const;
};

/* size 0x70 */
class GeoFencing {
public:
	typedef std::list<GeofenceEntry> GeofenceList;

	/* 0x8100ff5a */
	GeoFencing();

	/* 0x81010170 */
	void setUserPeriod(unsigned long period);

	/* 0x8101018e */
	void onLocationUpdated(const Location &loc);

	/* 0x8101038e */
	unsigned long getNextPeriod(const unsigned long &now) const;

	/* 0x810104ae */
	long timeUntilTriggerable(const unsigned long &now) const;

	/* 0x8101022a */
	unsigned long effectivePeriod(const GeofenceEntry &entry) const;

	/* 0x8100fcb6 */
	bool isTriggerable(const GeofenceEntry &entry, const unsigned long &now) const;

private:
	/* 0x8100ff90 */
	void cancelGeofence(GeofenceList::iterator it);

	/* 0x81010002 */
	void checkGeofence(GeofenceList::iterator it, const Location &loc);

	/* 0x8101024c */
	GeofenceEntry findClosestNonTriggered() const;

	Logger _logger;
	GeofenceList _geofences;
	Location _lastLocation;
	unsigned long _userPeriod;
};

} /* namespace WPS */

SKYHOOK_INLINE_ALLOC(WPS::GeofenceEntry)

#endif /* SKYHOOK_GEOFENCING_H */
