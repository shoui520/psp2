/*
 * BECore's components: the registry of the component kinds, their creators and the properties
 * they accept, and the reporting of a component's events.
 */
#include "be_kind.h"
#include "be_object_manager.h"
#include "be_property.h"
#include "be_component.h"

BeComponentRegistry *g_beComponentRegistry;
SceUChar8 g_beComponentRegistryIsShared;

static uint32_t beComponentHash(const int &kind);
static void beComponentDeleteClass(BeComponentClass *componentClass);

BeComponentRegistry::BeComponentRegistry()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_classes.Init(BE_COMPONENT_REGISTRY_BUCKETS, beComponentHash, beComponentDeleteClass);
	m_interfaceKind = BE_COMPONENT_REGISTRY_KIND;
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(BE_COMPONENT_REGISTRY_KIND, this);
}

bool beComponentRegistryCreate(void)
{
	if (g_beObjectManager != 0) {
		g_beComponentRegistry = static_cast<BeComponentRegistry *>(
			g_beObjectManager->Find(BE_COMPONENT_REGISTRY_KIND));
		if (g_beComponentRegistry == 0)
			g_beComponentRegistry = new BeComponentRegistry;
		if (g_beComponentRegistry != 0)
			g_beComponentRegistryIsShared = g_beObjectManagerIsHost;
	} else if (g_beComponentRegistry == 0) {
		g_beComponentRegistry = new BeComponentRegistry;
		if (g_beComponentRegistry != 0)
			g_beComponentRegistryIsShared = 0;
	}
	return g_beComponentRegistry != 0;
}

bool beComponentRegistryDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_beComponentRegistry != 0 && !g_beComponentRegistryIsShared) {
			delete g_beComponentRegistry;
			g_beComponentRegistry = 0;
		} else {
			g_beComponentRegistry = 0;
		}
	} else {
		g_beComponentRegistry = 0;
	}
	g_beComponentRegistryIsShared = 0;
	return true;
}

bool BeComponentRegistry::Register(int kind, BeComponentCreator creator, BePropertySet *capabilities)
{
	bool result = false;

	if (creator != 0 && capabilities != 0 && m_classes.Get(kind) == 0) {
		BeComponentClass *componentClass = new BeComponentClass;

		if (componentClass != 0) {
			componentClass->m_creator = creator;
			componentClass->m_capabilities = capabilities;
			result = m_classes.Put(kind, componentClass);
			if (!result && componentClass != 0)
				delete componentClass;
		}
	}
	return result;
}

bool beComponentRegister(int kind, BeComponentCreator creator, BePropertySet *capabilities)
{
	bool result = false;

	if (g_beComponentRegistry != 0)
		result = g_beComponentRegistry->Register(kind, creator, capabilities);
	return result;
}

BePropertySet *BeComponentRegistry::Unregister(int kind)
{
	BePropertySet *capabilities = 0;
	BeComponentClass *componentClass = m_classes.Get(kind);

	if (componentClass != 0) {
		capabilities = componentClass->m_capabilities;
		if (!m_classes.Remove(kind, true))
			capabilities = 0;
	}
	return capabilities;
}

BePropertySet *beComponentUnregister(int kind)
{
	BePropertySet *capabilities = 0;

	if (g_beComponentRegistry != 0)
		capabilities = g_beComponentRegistry->Unregister(kind);
	return capabilities;
}

BeAvComponent *BeComponentRegistry::Create(int kind, BePropertySet *properties)
{
	BeAvComponent *component = 0;
	BeComponentClass *componentClass = m_classes.Get(kind);

	if (componentClass != 0 && componentClass->m_capabilities->AcceptsAll(properties))
		component = componentClass->m_creator(kind, properties);
	return component;
}

BeAvComponent *beCreateComponent(int kind, BePropertySet *properties)
{
	BeAvComponent *component = 0;

	if (g_beComponentRegistry != 0)
		component = g_beComponentRegistry->Create(kind, properties);
	return component;
}

bool beComponentSendEvent(BeAvComponent *component, BeEvent *event)
{
	BeInterface source;
	bool handled;

	if (event == 0)
		return false;
	handled = false;
	component->BeAvComponent::GetInterface(&source);
	if (g_beObjectManager != 0) {
		g_beObjectManager->SendEvent(&source, event, &handled);
		if (handled)
			return false;
	}
	if (component->m_owner == 0)
		return false;
	return component->m_owner->OnEvent(component, event);
}

bool beComponentSendEventAs(BeAvComponent *component, BeInterface *source, BeEvent *event)
{
	bool handled;

	if (event != 0 && source != 0) {
		handled = false;
		if (g_beObjectManager == 0 ||
		    (g_beObjectManager->SendEvent(source, event, &handled), !handled)) {
			if (component->m_owner != 0)
				return component->m_owner->OnEvent(component, event);
		}
	}
	return false;
}

BeComponentRegistry::~BeComponentRegistry()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_classes.Term(true);
}

/* User-defined kinds hash by their number past BE_KIND_USERDEF. */
static uint32_t beComponentHash(const int &kind)
{
	uint32_t index = kind;

	if (index >= BE_KIND_USERDEF)
		index -= BE_KIND_USERDEF;
	return index % BE_COMPONENT_REGISTRY_BUCKETS;
}

static void beComponentDeleteClass(BeComponentClass *componentClass)
{
	if (componentClass != 0)
		delete componentClass;
}
