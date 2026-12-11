/*
 * BECore's component information objects: the registry of the host's creators for them.
 */
#include "be_kind.h"
#include "be_object_manager.h"
#include "be_component_info.h"

BeComponentInfoRegistry *g_beComponentInfoRegistry;
SceUChar8 g_beComponentInfoRegistryIsShared;

static uint32_t beComponentInfoHash(const int &kind);

BeComponentInfo *BeComponentInfoRegistry::Create(int kind)
{
	BeComponentInfo *info = 0;
	BeObjectCreator creator = m_creators.Get(kind);

	if (creator != 0)
		info = static_cast<BeComponentInfo *>(creator(kind));
	return info;
}

BeComponentInfo *beCreateComponentInfo(int kind)
{
	BeComponentInfo *info = 0;

	if (g_beComponentInfoRegistry == 0 ||
	    (info = g_beComponentInfoRegistry->Create(kind)) == 0) {
		switch (kind) {
		case BE_KIND_RINGBUF:
			return new BeRingbufInfo;
		case BE_KIND_TSDEC:
			return new BeTsdecInfo;
		case BE_KIND_MP4DEC:
			return new BeMp4decInfo;
		case BE_KIND_ISOBMFDEC:
			return new BeIsobmfdecInfo;
		case BE_KIND_AUBUF:
			return new BeAubufInfo;
		case BE_KIND_AVCDEC:
			return new BeAvcdecInfo;
		case BE_KIND_VFRAMEBUF:
			return new BeVframebufInfo;
		case BE_KIND_AFRAMEBUF:
			return new BeAframebufInfo;
		default:
			break;
		}
	}
	return info;
}

BeComponentInfoRegistry::BeComponentInfoRegistry()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_interfaceKind = BE_COMPONENT_INFO_REGISTRY_KIND;
	m_creators.Init(BE_COMPONENT_INFO_REGISTRY_BUCKETS, beComponentInfoHash, ReleaseCreator);
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(m_interfaceKind, this);
}

bool beComponentInfoRegistryCreate(void)
{
	if (g_beObjectManager != 0) {
		g_beComponentInfoRegistry = static_cast<BeComponentInfoRegistry *>(
			g_beObjectManager->Find(BE_COMPONENT_INFO_REGISTRY_KIND));
		if (g_beComponentInfoRegistry == 0)
			g_beComponentInfoRegistry = new BeComponentInfoRegistry;
		if (g_beComponentInfoRegistry != 0)
			g_beComponentInfoRegistryIsShared = g_beObjectManagerIsHost;
	} else if (g_beComponentInfoRegistry == 0) {
		g_beComponentInfoRegistry = new BeComponentInfoRegistry;
		if (g_beComponentInfoRegistry != 0)
			g_beComponentInfoRegistryIsShared = 0;
	}
	return g_beComponentInfoRegistry != 0;
}

bool beComponentInfoRegistryDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_beComponentInfoRegistry != 0 && !g_beComponentInfoRegistryIsShared) {
			delete g_beComponentInfoRegistry;
			g_beComponentInfoRegistry = 0;
		} else {
			g_beComponentInfoRegistry = 0;
		}
	} else {
		g_beComponentInfoRegistry = 0;
	}
	g_beComponentInfoRegistryIsShared = 0;
	return true;
}

BeComponentInfoRegistry::~BeComponentInfoRegistry()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_creators.Term(true);
}

bool BeComponentInfoRegistry::Register(int kind, BeObjectCreator creator)
{
	bool result = false;

	if (creator != 0)
		result = m_creators.Put(kind, creator);
	return result;
}

bool BeComponentInfoRegistry::Unregister(int kind)
{
	return m_creators.Remove(kind, true);
}

/* User-defined kinds hash by their number past BE_KIND_USERDEF. */
static uint32_t beComponentInfoHash(const int &kind)
{
	uint32_t index = kind;

	if (index >= BE_KIND_USERDEF)
		index -= BE_KIND_USERDEF;
	return index % BE_COMPONENT_INFO_REGISTRY_BUCKETS;
}
