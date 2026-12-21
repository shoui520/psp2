#define WP_NO_STATIC_SINGLETONS
#include "cdialog.h"

#include <common_dialog.h>
#include <gxm.h>
#include <string.h>

#include "display_buffers_psp2.h"
#include "wp_display_singleton.h"
#include "sh_log.h"

#define CDIALOG_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/app/cdialog/src/cdialog.cpp"

extern unsigned char g_charaDisplayStorage[];

static SceMsgDialogParam g_msgDialogParam;
static SceMsgDialogSystemMessageParam g_msgDialogSysMsgParam;

int wpMsgDialogShowSystemMsg(SceMsgDialogSystemMessageType sysMsgType, SceInt32 value)
{
	sceMsgDialogParamInit(&g_msgDialogParam);
	g_msgDialogParam.mode = SCE_MSG_DIALOG_MODE_SYSTEM_MSG;
	g_msgDialogParam.sysMsgParam = &g_msgDialogSysMsgParam;
	memset(&g_msgDialogSysMsgParam, 0, sizeof(g_msgDialogSysMsgParam));
	g_msgDialogSysMsgParam.sysMsgType = sysMsgType;
	g_msgDialogSysMsgParam.value = value;
	return sceMsgDialogInit(&g_msgDialogParam);
}

int wpCommonDialogUpdateCallback(void)
{
	SceCommonDialogUpdateParam updateParam;
	memset(&updateParam, 0, sizeof(updateParam));

	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	ColorSurfacePsp2 *surface =
		&display->m_colorSurfaces[display->m_curIndex];
	updateParam.renderTarget.colorFormat =
		static_cast<SceGxmColorFormat>(surface->m_flags);
	updateParam.renderTarget.surfaceType = SCE_GXM_COLOR_SURFACE_LINEAR;
	updateParam.renderTarget.width = surface->m_width;
	updateParam.renderTarget.height = surface->m_height;
	updateParam.renderTarget.strideInPixels = surface->m_strideInPixels;
	updateParam.renderTarget.colorSurfaceData = surface->m_data;
	updateParam.renderTarget.depthSurfaceData =
		display->m_depthSurfaces[0].m_data;
	updateParam.displaySyncObject = surface->m_syncObject;

	if (sceCommonDialogUpdate(&updateParam) != 0)
		wpHeapAssert("ret == SCE_OK", CDIALOG_SOURCE_FILE, 91);
	return 0;
}

int wpCommonDialogQueueUpdate(void)
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	DisplayAllocator *alloc = &display->m_allocator;
	GxmCmdBufferPart *argsPart = &alloc->m_parts[1];
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(argsPart->m_cur) + 3u) & ~3u;
	argsPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(argsPart->m_base)) + 8u >
	    argsPart->m_size) {
		int err = argsPart->m_grow(argsPart, 8);
		if (err != 0)
			return err;
		aligned = (reinterpret_cast<uintptr_t>(argsPart->m_cur) + 3u) & ~3u;
		argsPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	}
	uint32_t *args = reinterpret_cast<uint32_t *>(aligned);
	args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&wpCommonDialogUpdateCallback));
	args[1] = 0;
	argsPart->m_cur = reinterpret_cast<uint8_t *>(args + 2);

	GxmCmdBufferPart *cmdPart = &alloc->m_parts[0];
	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u > cmdPart->m_size) {
		int err = cmdPart->m_grow(cmdPart, 8);
		if (err != 0)
			return err;
		cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	}
	cmd[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args));
	cmd[0] = 0x204;
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
	return 0x204;
}
