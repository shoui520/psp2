#pragma once

#include <stdint.h>

#include "chara.h"
#include "wp_camera.h"

class GxmCmdBuffer;
struct SceGxmColorSurface;
struct SceGxmRenderTarget;

void wpFlickSetBgObj(CharaObject *obj);
void wpFlickSetStickerObj(int slot, CharaObject *obj);
void wpFlickSetStageObj(CharaObject *obj);
void wpFlickStageInit(uint8_t lowRes);
void wpFlickStageRelease();
void wpFlickBlurPass(GxmCmdBuffer *cmd,
		     void *vertexProgram,
		     void *fragmentProgram,
		     SceGxmColorSurface *dstSurface,
		     SceGxmColorSurface *srcSurface,
		     unsigned int width,
		     unsigned int height,
		     SceGxmRenderTarget *renderTarget);
void wpFlickRenderStage(GxmCmdBuffer *cmd, WpCamera *camera);
