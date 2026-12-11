/*
 * BECore's object manager.
 */
#include "be_object_manager.h"

BeObjectManager *g_beObjectManager;
SceUChar8 g_beObjectManagerIsHost;

static uint32_t beObjectManagerHash(const int &kind);

BeObjectManager *beObjectManagerInit(BeObjectManager *hostManager)
{
	if (hostManager != 0)
		return beObjectManagerAttach(hostManager);
	return beObjectManagerCreate();
}

BeObjectManager *beGetObjectManager(void)
{
	return g_beObjectManager;
}

void beObjectManagerTerm(void)
{
	beObjectManagerDestroy();
}

bool beGetObjectManagerInterface(BeInterface *iface)
{
	BeObjectManager *manager = g_beObjectManager;

	if (manager == 0 || iface == 0)
		return false;
	iface->object = manager;
	iface->kind = BE_OBJECT_MANAGER_INTERFACE_KIND;
	iface->getVersion = BeObjectManager::GetVersion;
	iface->isKindOf = BeObjectManager::IsKindOf;
	manager->m_allocFunc = beMalloc;
	manager->m_memalignFunc = beMemalign;
	manager->m_freeFunc = beFree;
	return true;
}

BeObjectManager::~BeObjectManager()
{
	m_objects.Term(true);
}

BeObject *BeObjectManager::Find(int kind)
{
	return m_objects.Get(kind);
}

bool BeObjectManager::SetEventHandler(BeEventHandler handler)
{
	if (handler == 0)
		return false;
	m_eventHandler = handler;
	return true;
}

bool BeObjectManager::Register(int kind, BeObject *object)
{
	return m_objects.Put(kind, object);
}

bool BeObjectManager::Unregister(int kind)
{
	return m_objects.Remove(kind, false);
}

int BeObjectManager::SendEvent(BeInterface *source, BeEvent *event, bool *handled)
{
	BeInterface iface;

	*handled = false;
	if (event == 0 || source == 0 || m_eventHandler == 0)
		return 0;
	iface.object = event;
	iface.kind = BE_EVENT_INTERFACE_KIND;
	iface.getVersion = BeEvent::GetVersion;
	iface.isKindOf = BeEvent::IsKindOf;
	return m_eventHandler(source, &iface);
}

BeObjectManager::BeObjectManager()
{
	m_allocFunc = 0;
	m_memalignFunc = 0;
	m_reserved = false;
	m_freeFunc = 0;
	m_eventHandler = 0;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_objects.Init(BE_OBJECT_MANAGER_BUCKETS, beObjectManagerHash, ReleaseObject);
}

__attribute__((noinline)) BeObjectManager *beObjectManagerCreate(void)
{
	if (g_beObjectManager != 0)
		return g_beObjectManager;
	g_beObjectManager = new BeObjectManager;
	g_beObjectManager->m_allocFunc = beMalloc;
	g_beObjectManager->m_memalignFunc = beMemalign;
	g_beObjectManagerIsHost = 0;
	g_beObjectManager->m_freeFunc = beFree;
	return g_beObjectManager;
}

__attribute__((noinline)) BeObjectManager *beObjectManagerAttach(BeObjectManager *hostManager)
{
	if (g_beObjectManager != 0)
		return g_beObjectManager;
	g_beObjectManager = hostManager;
	if (hostManager != 0)
		g_beObjectManagerIsHost = 1;
	beSetAllocator(hostManager->m_allocFunc, hostManager->m_memalignFunc, hostManager->m_freeFunc);
	return g_beObjectManager;
}

__attribute__((noinline)) void beObjectManagerDestroy(void)
{
	if (g_beObjectManager != 0 && !g_beObjectManagerIsHost) {
		delete g_beObjectManager;
		g_beObjectManager = 0;
	}
}

static uint32_t beObjectManagerHash(const int &kind)
{
	return kind & 0xF;
}
