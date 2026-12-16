#ifndef SKYHOOK_CELL_POSITIONING_H
#define SKYHOOK_CELL_POSITIONING_H

#include "config.h"
#include "positioning_file_collection.h"
#include "tile_format.h"
#include "xml_protocol.h"

#include <utility>
#include <vector>

namespace WPS {

typedef std::pair<SPI::CellTower, CellLocation> KnownCell;

/* vtable 0x81081f48 */
class LocationAlgorithm {
public:
	/* 0x81048758 / 0x81048768 */
	virtual ~LocationAlgorithm() {}

	virtual int determineLocation(const std::vector<AP> &aps,
		const APResults &apResults,
		const std::vector<SPI::CellTower> &cells,
		const std::vector<CellLocation> &cellLocations,
		const SPI::GPSData &gpsData,
		const std::vector<SPI::AccelerationSample> &accelSamples,
		bool trackingMode,
		const unsigned long &now,
		Location &out) = 0;

	virtual void injectLocation(const Location &location) = 0;
	virtual void reset() = 0;
};

/* vtable 0x81082760 */
class CellPositioning : public LocationAlgorithm {
public:
	/* 0x81048034 */
	CellPositioning() : _logger("WPS.API.CellAlgorithm") {}

	virtual ~CellPositioning() {}

	/* 0x8101dea4 */
	virtual int determineLocation(const std::vector<AP> &scannedAPs,
		const APResults &locatedAPs,
		const std::vector<SPI::CellTower> &scannedCells,
		const std::vector<CellLocation> &locatedCells,
		const SPI::GPSData &gpsData,
		const std::vector<SPI::AccelerationSample> &accelSamples,
		bool trackingMode,
		const unsigned long &nowMs,
		Location &outLocation);

	/* 0x8105301c */
	virtual void injectLocation(const Location &) {}
	/* 0x81053020 */
	virtual void reset() {}

private:
	/* 0x8101d7d8 */
	unsigned int calculateHpe(const KnownCell &strongest,
		const std::vector<KnownCell> &allKnown,
		const std::vector<KnownCell> &cluster);
	/* 0x8101db64 */
	static void getLatestTimestamp(unsigned long &outTimestamp,
		const std::vector<KnownCell> &cells);
	/* 0x8101dbb0 */
	Location calculateCentroid(const std::vector<KnownCell> &cluster);
	/* 0x8101dc24 */
	void filterCluster(const KnownCell &strongest,
		const std::vector<KnownCell> &allKnown,
		std::vector<KnownCell> &outCluster);
	/* 0x8101dd94 */
	KnownCell findStrongest(const std::vector<KnownCell> &cells);
	/* 0x8101ddf2 */
	static void matchScannedCells(const std::vector<SPI::CellTower> &scanned,
		const std::vector<CellLocation> &known,
		std::vector<KnownCell> &outMatched);

	Logger _logger;
};

} /* namespace WPS */

#endif /* SKYHOOK_CELL_POSITIONING_H */
