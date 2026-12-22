/*
 * A pool of tiles in one block of memory, each taken by setting its flag. Sony's file name is not
 * known; the names are ours.
 */
#include <stdlib.h>
#include <sce_atomic.h>
#include "web_tilebackend.h"

using tilebackend::Texture;
using tilebackend::TileSize;

#define BITMAP_POOL_MAX_TILES	256

class TilebackendBitmapPool : public tilebackend::PoolInterface {
public:
	virtual TileSize getTileSize() const
	{
		return m_tileSize;
	}

	virtual Texture allocateTileTexture()
	{
		Texture texture;

		texture.width = m_tileSize.width;
		texture.height = m_tileSize.height;
		texture.format = m_format;
		texture.stride = m_stride;
		texture.buffer = GetTile(TakeTile());
		return texture;
	}

	virtual void freeTileTexture(Texture &texture)
	{
		char *tile = (char *)texture.buffer;

		if (m_base <= tile && tile < m_base + m_tileCount * m_tileBytes)
			ReleaseTile((tile - m_base) / m_tileBytes);
	}

	virtual ~TilebackendBitmapPool()
	{
	}

	/* a free tile's index, -1: none */
	int TakeTile()
	{
		for (int i = 0; i < m_tileCount; i++) {
			if (m_used[i] == 0 && sceAtomicCompareAndSwap32(&m_used[i], 0, 1) == 0) {
				sceAtomicIncrement32(&m_usedCount);
				return i;
			}
		}
		return -1;
	}

	void *GetTile(int index)
	{
		if (index >= 0 && index < m_tileCount && m_base != NULL)
			return m_base + m_tileBytes * index;
		return NULL;
	}

	void ReleaseTile(int index)
	{
		if (index < 0)
			return;
		if (index < m_tileCount && m_used[index] == 1) {
			if (sceAtomicExchange32(&m_used[index], 0) != 1)
				abort();
			sceAtomicDecrement32(&m_usedCount);
		} else {
			abort();
		}
	}

	TileSize m_tileSize;
	tilebackend::PixelFormat m_format;
	int m_stride;
	int m_tileBytes;
	char *m_base;
	int m_tileCount;
	int32_t m_usedCount;
	int32_t m_used[BITMAP_POOL_MAX_TILES];
};

tilebackend::PoolInterface *CreateTilebackendBitmapPool(void *base, int size, TileSize tileSize)
{
	if (base == NULL || size < 0)
		return NULL;

	TilebackendBitmapPool *pool = new TilebackendBitmapPool;

	pool->m_tileSize = tileSize;
	pool->m_format = tilebackend::kRGB24;
	/* each row is a multiple of 8 pixels */
	pool->m_stride = ((tileSize.width + 7) & ~7)
		* tilebackend::BytesPerPixel<tilebackend::kRGB24>::value;
	pool->m_tileBytes = pool->m_stride * tileSize.height;
	pool->m_base = (char *)base;
	int count = size / pool->m_tileBytes;

	pool->m_tileCount = count > BITMAP_POOL_MAX_TILES ? BITMAP_POOL_MAX_TILES : count;
	pool->m_usedCount = 0;
	for (int i = 0; i < BITMAP_POOL_MAX_TILES; i++)
		pool->m_used[i] = 0;
	return pool;
}
