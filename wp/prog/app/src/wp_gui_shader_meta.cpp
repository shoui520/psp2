#include "wp_gui_material.h"
#include <gxm.h>
#include <stddef.h>
#include <stdint.h>

struct WpGuiFragProgCacheEntry : public WpGuiMaterialBase {
	WpGuiFragProgCacheEntry() : m_meta(NULL), m_program(NULL) {}
	virtual ~WpGuiFragProgCacheEntry() {}
	void *m_meta;
	SceGxmFragmentProgram *m_program;
};

struct WpGuiVertProgCacheEntry : public WpGuiMaterialBase {
	WpGuiVertProgCacheEntry() : m_meta(NULL), m_program(NULL) {}
	virtual ~WpGuiVertProgCacheEntry() {}
	void *m_meta;
	SceGxmVertexProgram *m_program;
};

WpGuiVertProgCacheEntry g_guiVertProgCache[1024];
WpGuiFragProgCacheEntry g_guiFragProgCacheA[4096];
WpGuiFragProgCacheEntry g_guiFragProgCacheB[4096];

extern int g_guiVertProgMap[1024];
extern int16_t g_guiFragProgMap[4096];
extern WpGuiFragProgCacheEntry *g_guiFragProgTable;

/* 0x811366c2 */
__attribute__((noinline)) void *wpGuiFindVertexProgram(int id)
{
	return &g_guiVertProgCache[g_guiVertProgMap[id]];
}

/* 0x811366e0 */
__attribute__((noinline)) void *wpGuiFindFragmentProgram(int id)
{
	return &g_guiFragProgTable[g_guiFragProgMap[id]];
}
