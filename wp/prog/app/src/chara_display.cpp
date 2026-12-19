#include "chara.h"

#include <stdint.h>

#include "display_buffers_psp2.h"
#include "surface_psp2.h"

extern unsigned char g_charaDisplayStorage[];

typedef ColorDisplayBuffersPsp2 CharaDisplayBuffers;

unsigned int wpCharaSetDisplayFlag(unsigned int value)
{
	CharaDisplayBuffers *display =
		reinterpret_cast<CharaDisplayBuffers *>(g_charaDisplayStorage);
	display->m_notifyEnabled = (uint8_t)value;
	return value;
}

int wpCharaGetDisplayWord()
{
	CharaDisplayBuffers *display =
		reinterpret_cast<CharaDisplayBuffers *>(g_charaDisplayStorage);
	return (int)(uintptr_t)display->m_context;
}

int wpCharaGetDisplayEntry(unsigned int **outA, unsigned int *outB,
			   unsigned int *outC, unsigned int **outD)
{
	CharaDisplayBuffers *display =
		reinterpret_cast<CharaDisplayBuffers *>(g_charaDisplayStorage);
	ColorSurfacePsp2 *entry = &display->m_colorSurfaces[display->m_curIndex];
	*outA = reinterpret_cast<unsigned int *>(&entry->m_surface);
	*outB = (unsigned int)(uintptr_t)entry->m_syncObject;
	*outC = (unsigned int)(uintptr_t)entry->m_renderTarget;
	*outD = reinterpret_cast<unsigned int *>(
		&display->m_depthSurfaces[0].m_surface);
	return 1;
}
