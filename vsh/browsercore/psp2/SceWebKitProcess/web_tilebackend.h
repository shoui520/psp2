/*
 * The page's side of the tile backend (vsh/app/common/src/webview/tilebackend.h): the pool WebKit
 * takes its tiles' memory from and the painter it draws them with, both in memory the web UI
 * process shares by the parameter it sends with a new page. The names are ours.
 */
#ifndef SCEWEBKITPROCESS_WEB_TILEBACKEND_H
#define SCEWEBKITPROCESS_WEB_TILEBACKEND_H

#include <tilebackend/tilebackend.h>
#include "../../../app/common/src/webview/tilebackend.h"

/* a painter that queues its commands for the parameter's view (web_tilebackend_painter.cpp) */
tilebackend::PainterInterface *CreateTilebackendPainter(const TilebackendParam *param);
/* the parameter's pool, opened once and shared by the pages (web_tilebackend_pool.cpp) */
tilebackend::PoolInterface *CreateTilebackendPool(TilebackendParam *param);
/* a pool of tiles in the memory, NULL: none there (web_tilebackend_bitmap_pool.cpp) */
tilebackend::PoolInterface *CreateTilebackendBitmapPool(void *base, int size,
	tilebackend::TileSize tileSize);

#endif
