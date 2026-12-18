#include "render_system.h"
#include "render_light_system.h"

#include <algorithm>
#include <stddef.h>
#include <stdio.h>

RenderSystem::~RenderSystem()
{
	int count = (int)std::count(m_objects.begin(), m_objects.end(), (WpModelPose *)NULL);
	if ((unsigned int)count < m_objects.size()) {
		printf("RenderSystem::~RenderSystem() [warning] : object.size() %d\n",
		       (int)(m_objects.size() - (unsigned int)count));
	}
	count = (int)std::count(m_gauges.begin(), m_gauges.end(), (WpModelPose *)NULL);
	if ((unsigned int)count < m_gauges.size()) {
		printf("RenderSystem::~RenderSystem() [warning] : gauge.size() %d\n",
		       (int)(m_gauges.size() - (unsigned int)count));
	}
	count = (int)std::count(m_bgGauges.begin(), m_bgGauges.end(), (WpModelPose *)NULL);
	if ((unsigned int)count < m_bgGauges.size()) {
		printf("RenderSystem::~RenderSystem() [warning] : bg_gauge.size() %d\n",
		       (int)(m_bgGauges.size() - (unsigned int)count));
	}
}

void RenderSystem::add_instance(WpModelPose *instance)
{
	if (instance->m_definition != NULL && (instance->m_definition->m_tag & 1) != 0)
		m_shadowcasts.push_back(instance);
	m_objects.push_back(instance);
}

void RenderSystem::remove_instance(WpModelPose *instance)
{
	WpModelDefineRecord *definition = instance->m_definition;
	if (definition != NULL && (definition->m_tag & 1) != 0) {
		std::vector<WpModelPose *>::iterator it =
			std::find(m_shadowcasts.begin(), m_shadowcasts.end(), instance);
		if (it != m_shadowcasts.end()) {
			*it = NULL;
		} else {
			WpModelInstance *model = definition->m_model;
			WpModelDataHeader *header = (WpModelDataHeader *)model->m_entry;
			const char *name =
				(const char *)((uintptr_t)&header->m_nameOffset + header->m_nameOffset);
			if (header->m_nameOffset == 0)
				name = NULL;
			printf("RenderSystem::remove_instance() [warning] : unfound %p(%s) in shadowcast.\n",
			       instance, name);
		}
	}

	std::vector<WpModelPose *>::iterator it =
		std::find(m_objects.begin(), m_objects.end(), instance);
	if (it != m_objects.end())
		*it = NULL;
	else
		printf("RenderSystem::remove_instance() [warning] : unfound %p in object.\n",
		       instance);
}

void RenderSystem::add_gauge(WpModelPose *instance)
{
	m_gauges.push_back(instance);
}

void RenderSystem::remove_gauge(WpModelPose *instance)
{
	std::vector<WpModelPose *>::iterator it =
		std::find(m_gauges.begin(), m_gauges.end(), instance);
	if (it != m_gauges.end())
		*it = NULL;
	else
		printf("RenderSystem::remove_instance() [warning] : unfound %p in gauge.\n",
		       instance);
}

void RenderSystem::add_bg_gauge(WpModelPose *instance)
{
	m_bgGauges.push_back(instance);
}

void RenderSystem::remove_bg_gauge(WpModelPose *instance)
{
	std::vector<WpModelPose *>::iterator it =
		std::find(m_bgGauges.begin(), m_bgGauges.end(), instance);
	if (it != m_gauges.end())
		*it = NULL;
	else
		printf("RenderSystem::remove_instance() [warning] : unfound %p in bg_gauge.\n",
		       instance);
}

void RenderSystem::add_view(WpRenderView *instance)
{
	m_views.push_back(instance);
}

RenderLightSystem::~RenderLightSystem()
{
	if (m_instances.size() != 0) {
		printf("[warning] RenderLightSystem.m_instances.size() = %d\n",
		       (int)m_instances.size());
	}
}

void RenderLightSystem::add_instance(WpModelPose *instance)
{
	m_instances.push_back(instance);
}

void RenderLightSystem::remove_instance(WpModelPose *instance)
{
	std::vector<WpModelPose *>::iterator it =
		std::find(m_instances.begin(), m_instances.end(), instance);
	if (it == m_instances.end())
		printf("[wanring] instance(%p) unfound\n", instance);
	else
		m_instances.erase(it);
}
