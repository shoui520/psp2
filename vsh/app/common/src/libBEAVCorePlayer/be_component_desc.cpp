/*
 * BECore's component descriptors: the registry of the host's descriptor creators.
 */
#include "be_kind.h"
#include "be_object_manager.h"
#include "be_component_desc.h"

BeComponentDescRegistry *g_beComponentDescRegistry;
SceUChar8 g_beComponentDescRegistryIsShared;

static uint32_t beComponentDescHash(const int &kind);

BeComponentDesc *BeComponentDescRegistry::Create(int kind)
{
	BeComponentDesc *desc = 0;
	BeComponentDescCreator creator = m_creators.Get(kind);

	if (creator != 0)
		desc = creator(kind);
	return desc;
}

BeComponentDescRegistry::BeComponentDescRegistry()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_interfaceKind = BE_COMPONENT_DESC_REGISTRY_KIND;
	m_creators.Init(BE_COMPONENT_DESC_REGISTRY_BUCKETS, beComponentDescHash, ReleaseCreator);
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(m_interfaceKind, this);
}

bool beComponentDescRegistryCreate(void)
{
	if (g_beObjectManager != 0) {
		g_beComponentDescRegistry = static_cast<BeComponentDescRegistry *>(
			g_beObjectManager->Find(BE_COMPONENT_DESC_REGISTRY_KIND));
		if (g_beComponentDescRegistry == 0)
			g_beComponentDescRegistry = new BeComponentDescRegistry;
		if (g_beComponentDescRegistry != 0)
			g_beComponentDescRegistryIsShared = g_beObjectManagerIsHost;
	} else if (g_beComponentDescRegistry == 0) {
		g_beComponentDescRegistry = new BeComponentDescRegistry;
		if (g_beComponentDescRegistry != 0)
			g_beComponentDescRegistryIsShared = 0;
	}
	return g_beComponentDescRegistry != 0;
}

bool beComponentDescRegistryDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_beComponentDescRegistry != 0 && !g_beComponentDescRegistryIsShared) {
			delete g_beComponentDescRegistry;
			g_beComponentDescRegistry = 0;
		} else {
			g_beComponentDescRegistry = 0;
		}
	} else {
		g_beComponentDescRegistry = 0;
	}
	g_beComponentDescRegistryIsShared = 0;
	return true;
}

BeComponentDescRegistry::~BeComponentDescRegistry()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_creators.Term(true);
}

bool BeComponentDescRegistry::Register(int kind, BeComponentDescCreator creator)
{
	bool result = false;

	if (creator != 0)
		result = m_creators.Put(kind, creator);
	return result;
}

bool BeComponentDescRegistry::Unregister(int kind)
{
	return m_creators.Remove(kind, true);
}

/* User-defined kinds hash by their number past BE_KIND_USERDEF. */
static uint32_t beComponentDescHash(const int &kind)
{
	uint32_t index = kind;

	if (index >= BE_KIND_USERDEF)
		index -= BE_KIND_USERDEF;
	return index % BE_COMPONENT_DESC_REGISTRY_BUCKETS;
}
