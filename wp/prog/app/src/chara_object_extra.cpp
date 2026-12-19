#include "model_resources.h"

#include "render_light_system.h"
#include "render_system.h"

struct SceGxmShaderPatcher;
extern unsigned char g_shaderPatcherObject[84];
SceGxmShaderPatcher *wpGetShaderPatcher(unsigned char *object);

WpModelInstance::~WpModelInstance()
{
}

void WpPoseList::clear()
{
	for (std::vector<WpModelPose *>::iterator it = m_main.begin(); it != m_main.end(); ++it) {
		m_lightSystem->remove_instance(*it);
		m_renderSystem->remove_instance(*it);
		WpModelPose::release(*it);
	}
	m_main.clear();
}

WpPoseList::~WpPoseList()
{
	clear();
}

void WpPoseCollection::addMain(WpModelPose *pose)
{
	m_lightSystem->add_instance(pose);
	m_renderSystem->add_instance(pose);
	m_main.push_back(pose);
}

void WpPoseCollection::addFront(WpModelPose *pose)
{
	m_lightSystem->add_instance(pose);
	m_renderSystem->add_gauge(pose);
	m_main.push_back(pose);
}

void WpPoseCollection::addBack(WpModelPose *pose)
{
	m_lightSystem->add_instance(pose);
	m_renderSystem->add_bg_gauge(pose);
	m_back.push_back(pose);
}

SceGxmShaderPatcher *wpCharaGetShaderPatcherSingleton()
{
	return wpGetShaderPatcher(g_shaderPatcherObject);
}
