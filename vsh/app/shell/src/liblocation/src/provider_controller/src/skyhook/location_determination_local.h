#ifndef SKYHOOK_LOCATION_DETERMINATION_LOCAL_H
#define SKYHOOK_LOCATION_DETERMINATION_LOCAL_H

#include "cell_positioning.h"
#include "config.h"
#include "positioning_file_collection.h"
#include "rest_client.h"
#include "tiling.h"
#include "wps_spi.h"
#include "xml_protocol.h"
#include "xps_switching_algorithm.h"

#include <memory>
#include <string>
#include <vector>

namespace WPS {

/* size 0xac */
class LocationDeterminationLocal {
public:
	/* 0x810152ec */
	explicit LocationDeterminationLocal(PowerPolicy *powerPolicy);

	/* 0x81015342 */
	int setTilingConfig(const TilingConfig &config);

	/* 0x81015390 */
	int setScanCache(ScanCache *scanCache);

	/* 0x810153c4 */
	int init(const Auth &auth);

	/* 0x8101557e */
	int stop();

	/* 0x81015668 */
	int determineLocation(const ScanData &scan, bool cellOnly, bool trackingMode,
		Location &outLocation, std::vector<MAC> *outKnownMacs);

	/* 0x8101595e */
	void injectLocation(const Location &loc);

	/* 0x81015990 */
	void scheduleTilingResume();

	/* 0x810159b2 */
	bool isTilingBusy();

	/* 0x810159e0 */
	void abortTiling();

	/* 0x81015a02 */
	void postTilingRQ();

	/* 0x81015a26 */
	void setPowerStatus(SPI::PowerStatus::State state);

	/* 0x81015a4c */
	void setWifiConnected(bool connected);

	/* 0x81015a74 */
	void resetDisabledTiling();

private:
	/* 0x81015582 */
	void lookupData(const ScanData &scan, APResults &apResults,
		std::vector<CellLocation> &cellLocations, bool cellOnly,
		bool allowNetworkRequests);

	/* 0x81015656 */
	bool isConfigured() const;

	Logger _logger;
	std::auto_ptr<SPI::Mutex> _mutex;
	Auth _auth;
	std::vector<std::string> _localFilePaths;
	std::vector<std::string> _extraFilePaths;
	std::auto_ptr<PositioningFileCollection> _localFiles;
	PositioningFileCollection *_extraFiles;
	std::auto_ptr<LocationAlgorithm> _xpsAlgorithm;
	std::auto_ptr<LocationAlgorithm> _cellAlgorithm;
	TilingConfig _tilingConfig;
	std::auto_ptr<Tiling> _tiling;
	ScanCache *_scanCache;
	PowerPolicy *_powerPolicy;
};

} /* namespace WPS */

#endif /* SKYHOOK_LOCATION_DETERMINATION_LOCAL_H */
