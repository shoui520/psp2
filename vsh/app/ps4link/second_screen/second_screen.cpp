#include "second_screen.h"
#include <std/new>
#include <std/string.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/surface/surface_pool.h>

using paf::graph::SurfacePool;

SecondScreen *g_secondScreen;

void SecondScreen::SetAddress(const unsigned char *address, unsigned short port)
{
	if (address != NULL) {
		sce_paf_memcpy(m_peer.address, address, sizeof(m_peer.address));
		m_peer.port = port;
	} else {
		sce_paf_memset(m_peer.address, 0, sizeof(m_peer.address));
		m_peer.port = 0;
	}
}

extern "C" int sceSecondScreenGetStatus(void)
{
	if (g_secondScreen == NULL)
		return 0;
	switch (g_secondScreen->m_state) {
	case SecondScreen::Idle:
	case SecondScreen::Initializing:
	case SecondScreen::Loading:
	case SecondScreen::Active:
	case SecondScreen::Closing:
	case SecondScreen::Unloading:
		return 1;
	case SecondScreen::Finished:
		return 2;
	default:
		return 1;
	}
}

extern "C" int sceSecondScreenTerm(void)
{
	if (g_secondScreen == NULL)
		return -1;
	delete g_secondScreen;
	g_secondScreen = NULL;
	return 0;
}

SurfacePool *SecondScreen::GetSurfacePool() const
{
	return m_surfacePool.GetSurfacePool();
}

bool SecondScreen::IsAbortRequested() const
{
	return m_abortRequested;
}

SecondScreenSurfacePool::SecondScreenSurfacePool()
{
	m_pool = NULL;
	m_memory = NULL;
}

SecondScreenSurfacePool::~SecondScreenSurfacePool()
{
}

SurfacePool *SecondScreenSurfacePool::Initialize()
{
	const int poolSize = 3 * 1024 * 1024;

	m_memory = paf::GraphMem::AllocOSMemory(paf::GraphMem::DeviceType_SystemMemory,
					       poolSize, "SceSecondScreenSurfacePoolMemory", NULL);
	if (m_memory == NULL)
		return NULL;

	paf::memory::HeapAllocator::Option option;
	option.entry_max = 0;
	option.warning_size = 0;
	option.disable_dbgprint = false;
	option.disable_assert_on_alloc_failure = true;
	option.memblk_type = paf::memory::AllocationBlockType_User;
	option.alignment = 1024 * 1024;
	m_pool = new SurfacePool(m_memory, poolSize, "SceSecondScreenSurfacePool", &option);
	if (m_pool == NULL)
		return NULL;
	return m_pool;
}

void SecondScreenSurfacePool::Terminate()
{
	delete m_pool;
	m_pool = NULL;
	paf::GraphMem::FreeOSMemory(paf::GraphMem::DeviceType_SystemMemory, m_memory);
	m_memory = NULL;
}

__attribute__((noinline))
SurfacePool *SecondScreenSurfacePool::GetSurfacePool() const
{
	return m_pool;
}
