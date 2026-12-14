/*
 * SceTwitterDialogPlugin: HTTP/local image loader and PAF Surface decoder.
 */
#ifndef TWITTER_DIALOG_TW_IMAGE_LOADER_H
#define TWITTER_DIALOG_TW_IMAGE_LOADER_H

#include <stdint.h>
#include <scetypes.h>
#include <graphics/surface/surface.h>
#include <allocator/heap_allocator.h>
#include "../tw_login_dialog/tw_dialog_common.h"

bool TwIsSupportedImagePath(const char *path);
SceInt32 TwLoadImageSurfaceImpl(paf::intrusive_ptr<paf::graph::Surface> &outSurface,
				const char *pathOrUrl,
				const paf::graph::Surface::LoadOption &option,
				TwJobItem *job,
				paf::memory::HeapAllocator *allocator);
SceInt32 TwLoadImageSurface(paf::intrusive_ptr<paf::graph::Surface> &outSurface,
			    const char *pathOrUrl,
			    const paf::graph::Surface::LoadOption &option,
			    TwJobItem *job);

#endif /* TWITTER_DIALOG_TW_IMAGE_LOADER_H */
