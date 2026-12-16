#ifndef SKYHOOK_TILING_CLIENT_H
#define SKYHOOK_TILING_CLIENT_H

#include "rest_client.h"
#include "xml_protocol.h"

#include <list>

namespace WPS {

class TilingClient {
public:
	class Listener {
	public:
		virtual ~Listener() {}
		virtual void onTilingResponse(const std::list<TileDescriptor> &tiles) = 0;
		virtual void onTileData(const TileDescriptor *tile, const char *data, size_t len) = 0;
		virtual void onTileComplete(const TileDescriptor *tile, uint32_t tileIndex) = 0;
		virtual void onTilingError(int errorCode, const char *msg) = 0;
		virtual void onTileError(const TileDescriptor *tile, int errorCode, const char *msg) = 0;
	};

	/* 0x8101d318 */
	TilingClient(const Auth &auth, int maxApSize, int maxCellSize, Listener *listener);
	~TilingClient()
	{
		abort();
		delete _mutex;
	}

	/* 0x8101d3de */
	bool postTilingRQ(const ScanHistory &history, bool includeAp, bool includeGsm);
	/* 0x8101d4d6 */
	bool downloadTile(const TileDescriptor &tile, uint32_t tileIndex);
	/* 0x8101d606 */
	bool isBusy();
	/* 0x8101d64c */
	void abort();

private:
	class TilingRSCallback;
	class TileRSCallback;
	friend class TilingRSCallback;
	friend class TileRSCallback;

	/* 0x8101d3a4 */
	void setTilingRequest(HttpRequest *req);
	/* 0x8101d3c0 */
	bool isAborting();
	/* 0x8101d490 */
	void addTileRequest(HttpRequest *req);
	/* 0x8101d62e */
	void setAborting(bool aborting);
	/* 0x8101d6ec */
	void handleTilingResponse(SPI::DOMDocument *doc);
	/* 0x8101d768 */
	void removeTileRequest(HttpRequest *req);

	Logger _logger;
	Auth _auth;
	int _maxApSize;
	int _maxCellSize;
	std::string _requestBody;
	Listener *_listener;
	HttpRequest *_tilingRequest;
	std::list<HttpRequest *> _tileRequests;
	SPI::Mutex *_mutex;
	bool _aborting;
};

} /* namespace WPS */

#endif /* SKYHOOK_TILING_CLIENT_H */
