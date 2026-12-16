#include "tiling_client.h"

#include <algorithm>

namespace WPS {

/* vtable 0x8108266c */
class TilingClient::TilingRSCallback : public XmlRequest {
public:
	/* 0x81051c1c */
	explicit TilingRSCallback(TilingClient *client)
		: XmlRequest("WPS.API.RESTClient.Callback")
		, _client(client)
	{
	}

	/* 0x81051e40, 0x81051f54 */
	virtual __attribute__((noinline)) ~TilingRSCallback() {}

	/* 0x81051ea4 */
	virtual void onError(int errorCode)
	{
		Logger logger("WPS.API.TilingClient.TilingRSCallback");
		logger.error("TilingRQ failed: %d", errorCode);
		_client->_listener->onTilingError(errorCode, "TilingRQ failed");

		SPI::Mutex *mutex = _client->_mutex;
		mutex->lock();
		_client->_tilingRequest = 0;
		release();
		mutex->unlock();
	}

	/* 0x81051f24 */
	virtual void onXmlDocument(SPI::DOMDocument *doc)
	{
		_client->handleTilingResponse(doc);

		SPI::Mutex *mutex = _client->_mutex;
		mutex->lock();
		_client->_tilingRequest = 0;
		release();
		mutex->unlock();
	}

private:
	TilingClient *_client;
};

/* vtable 0x810826d8 */
class TilingClient::TileRSCallback : public HttpRequest {
public:
	/* 0x81051d38 */
	TileRSCallback(TilingClient *client, const TileDescriptor &tile, uint32_t tileIndex)
		: HttpRequest("WPS.API.RESTClient.Callback")
		, _client(client)
		, _tile(new TileDescriptor(tile))
		, _tileIndex(tileIndex)
	{
	}

	/* 0x81051e68, 0x81052000 */
	virtual __attribute__((noinline)) ~TileRSCallback()
	{
		delete _tile;
	}

	/* 0x81051fe4 */
	virtual void onComplete()
	{
		_client->_listener->onTileComplete(_tile, _tileIndex);
		_client->removeTileRequest(this);
	}

	/* 0x81051f80 */
	virtual void onError(int errorCode)
	{
		Logger logger("WPS.API.TilingClient.TileRSCallback");
		logger.error("Tile GET failed: %d", errorCode);
		_client->_listener->onTileError(_tile, errorCode, "TileRQ failed");
		_client->removeTileRequest(this);
	}

	/* 0x81051f68 */
	virtual void onData(const char *data, size_t len)
	{
		_client->_listener->onTileData(_tile, data, len);
	}

private:
	TilingClient *_client;
	TileDescriptor *_tile;
	uint32_t _tileIndex;
};

/* 0x8101d318 */
TilingClient::TilingClient(const Auth &auth, int maxApSize, int maxCellSize, Listener *listener)
	: _logger("WPS.API.TilingClient")
	, _auth(auth)
	, _maxApSize(maxApSize)
	, _maxCellSize(maxCellSize)
	, _requestBody()
	, _listener(listener)
	, _tilingRequest(0)
	, _tileRequests()
	, _mutex(SPI::Mutex::newInstance())
	, _aborting(false)
{
	_requestBody.reserve(0xFF80);
}

/* 0x8101d3a4 */
void TilingClient::setTilingRequest(HttpRequest *req)
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	_tilingRequest = req;
	mutex->unlock();
}

/* 0x8101d3c0 */
bool TilingClient::isAborting()
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	bool result = _aborting;
	mutex->unlock();
	return result;
}

/* 0x8101d3de */
bool TilingClient::postTilingRQ(const ScanHistory &history, bool includeAp, bool includeGsm)
{
	if (isAborting()) {
		_logger.debug("won't start TilingRQ because TilingClient is aborting");
		return false;
	}

	int maxAp = includeAp ? _maxApSize : 0;
	int maxCell = includeGsm ? _maxCellSize : 0;
	buildTilingRQ(_auth, history, maxAp, maxCell, includeAp, includeGsm, _requestBody);

	TilingRSCallback *req = new TilingRSCallback(this);
	setTilingRequest(req);
	RESTClient::post("/tiling", _requestBody, req);
	return true;
}

/* 0x8101d490 */
void TilingClient::addTileRequest(HttpRequest *req)
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	_tileRequests.push_back(req);
	mutex->unlock();
}

/* 0x8101d4d6 */
bool TilingClient::downloadTile(const TileDescriptor &tile, uint32_t tileIndex)
{
	if (_logger.isDebugEnabled()) {
		_logger.debug("downloading tile %u (%s)...",
			tileIndex + 1, tile.toString().c_str());
	}
	if (isAborting()) {
		_logger.debug("won't start TileRQ because TilingClient is aborting");
		return false;
	}

	_logger.info("downloading %s...", tile.getPath().c_str());
	TileRSCallback *req = new TileRSCallback(this, tile, tileIndex);
	addTileRequest(req);

	if (tile.hasBaseUrl())
		RESTClient::getUrl(tile.getBaseUrl(), tile.getPath(), req);
	else
		RESTClient::get(tile.getPath(), req);
	return true;
}

/* 0x8101d606 */
bool TilingClient::isBusy()
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	bool busy = (_tilingRequest != 0 || !_tileRequests.empty());
	mutex->unlock();
	return busy;
}

/* 0x8101d62e */
void TilingClient::setAborting(bool aborting)
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	_aborting = aborting;
	mutex->unlock();
}

/* 0x8101d64c */
void TilingClient::abort()
{
	SPI::MutexLock lock(_mutex);
	setAborting(true);
	HttpRequest *tilingReq = _tilingRequest;
	if (tilingReq != 0) {
		tilingReq->addRef();
		_mutex->unlock();
		tilingReq->abort();
		_mutex->lock();
		tilingReq->release();
	}
	while (!_tileRequests.empty()) {
		HttpRequest *tileReq = _tileRequests.front();
		tileReq->addRef();
		_mutex->unlock();
		tileReq->abort();
		_mutex->lock();
		tileReq->release();
	}
	setAborting(false);
}

/* 0x8101d6ec */
void TilingClient::handleTilingResponse(SPI::DOMDocument *doc)
{
	std::list<TileDescriptor> tiles;
	if (parseTilingRS(doc, tiles)) {
		_listener->onTilingResponse(tiles);
	} else {
		_logger.error("failed to parse TilingRS");
		_listener->onTilingError(99, "failed to parse TilingRS");
	}
}

/* 0x8101d768 */
void TilingClient::removeTileRequest(HttpRequest *req)
{
	SPI::Mutex *mutex = _mutex;
	mutex->lock();
	std::list<HttpRequest *>::iterator it =
		std::find(_tileRequests.begin(), _tileRequests.end(), req);
	if (it != _tileRequests.end())
		_tileRequests.erase(it);
	req->release();
	mutex->unlock();
}

} /* namespace WPS */
