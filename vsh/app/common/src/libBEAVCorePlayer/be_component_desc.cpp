/*
 * BECore's component descriptors, their chains and the registry handing them out.
 */
#include "be_kind.h"
#include "be_os.h"
#include "be_object_manager.h"
#include "be_component_desc.h"

BeComponentDescRegistry *g_beComponentDescRegistry;
SceUChar8 g_beComponentDescRegistryIsShared;

static uint32_t beComponentDescHash(const int &kind);

BeComponentDesc::BeComponentDesc()
{
	m_kind = 0;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_upstream = 0;
	beOsAtomicExchange32(&m_refCount, 1);
}

BeComponentLink *BeComponentLink::FindByKind(int kind)
{
	BeComponentLink *link;

	for (link = this; link != 0; link = link->m_next) {
		if (link->m_desc != 0 && link->m_desc->m_kind == kind)
			return link;
	}
	return 0;
}

void BeComponentLink::SetNext(BeComponentLink *next)
{
	m_next = next;
	if (next != 0 && next->m_desc != 0)
		next->m_desc->m_upstream = m_desc;
}

void BeComponentLink::Append(BeComponentLink *next)
{
	BeComponentLink *last = this;

	while (last->m_next != 0)
		last = last->m_next;
	last->SetNext(next);
}

BeComponentLink::BeComponentLink()
{
	m_desc = 0;
	m_next = 0;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

BeComponentDescRegistry::~BeComponentDescRegistry()
{
	BeComponentDesc *desc;

	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	Lock();
	while (m_descs.Count() > 0) {
		desc = m_descs.RemoveLast();
		delete desc;
	}
	m_descs.Term(false);
	Unlock();
	m_creators.Term(true);
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
}

BeComponentDescRegistry::BeComponentDescRegistry()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_descs.Init(BE_ARRAY_DEFAULT_GROWTH, 0);
	m_creators.Init(BE_COMPONENT_DESC_REGISTRY_BUCKETS, beComponentDescHash, ReleaseCreator);
	m_mutex = new BeMutex;
	if (m_mutex != 0)
		m_mutex->Create();
	m_interfaceKind = BE_COMPONENT_DESC_REGISTRY_KIND;
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(m_interfaceKind, this);
}

BeComponentDescRegistry *beComponentDescRegistryCreate(void)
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
	return g_beComponentDescRegistry;
}

void beComponentDescRegistryDestroy(void)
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
}

bool BeComponentDescRegistry::Register(int kind, BeObjectCreator creator)
{
	if (g_beComponentDescRegistry == 0)
		return false;
	return m_creators.Put(kind, creator);
}

bool BeComponentDescRegistry::Unregister(int kind)
{
	if (g_beComponentDescRegistry == 0)
		return false;
	return m_creators.Remove(kind, false);
}

BeComponentLink *BeComponentDescRegistry::Create(int kind)
{
	BeComponentLink *link = 0;
	BeObjectCreator creator = m_creators.Get(kind);
	BeComponentDesc *desc;

	if (creator == 0)
		return 0;
	desc = static_cast<BeComponentDesc *>(creator(kind));
	if (desc == 0)
		return 0;
	link = new BeComponentLink;
	if (link == 0) {
		delete desc;
		return 0;
	}
	link->m_desc = desc;
	Lock();
	m_descs.Add(desc);
	Unlock();
	return link;
}

BeComponentLink *BeComponentDescRegistry::Duplicate(BeComponentLink *source)
{
	BeComponentLink *first = 0;
	BeComponentLink *last = 0;
	BeComponentLink *link;
	BeComponentLink *copy;

	for (; source != 0 && source->m_desc != 0; source = source->m_next) {
		Lock();
		if (m_descs.IndexOf(source->m_desc) == -1) {
			if (m_creators.Get(source->m_desc->m_kind) == 0) {
				Unlock();
				continue;
			}
			m_descs.Add(source->m_desc);
		}
		copy = new BeComponentLink;
		if (copy != 0) {
			copy->m_desc = source->m_desc;
			beOsAtomicIncrement32(&source->m_desc->m_refCount);
			if (first == 0)
				first = copy;
			else if (last != 0)
				last->m_next = copy;
			last = copy;
		}
		Unlock();
	}
	return first;
}

void BeComponentDescRegistry::Release(BeComponentLink *link)
{
	BeComponentDesc *desc;
	BeComponentLink *next;

	while (link != 0) {
		desc = link->m_desc;
		next = link->m_next;
		if (desc != 0) {
			beOsAtomicDecrement32(&desc->m_refCount);
			if (beOsAtomicCompareAndSwap32(&link->m_desc->m_refCount, 0, 0) == 0) {
				Lock();
				m_descs.Remove(link->m_desc, false);
				Unlock();
				delete link->m_desc;
				link->m_desc = 0;
			}
		}
		delete link;
		link = next;
	}
}

/* User-defined kinds hash by their number past BE_KIND_USERDEF. */
static uint32_t beComponentDescHash(const int &kind)
{
	uint32_t index = kind;

	if (index >= BE_KIND_USERDEF)
		index -= BE_KIND_USERDEF;
	return index % BE_COMPONENT_DESC_REGISTRY_BUCKETS;
}
