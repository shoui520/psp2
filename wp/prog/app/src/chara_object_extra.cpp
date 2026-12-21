#include "model_resources.h"
#include "sh_heap.h"

#include "render_light_system.h"
#include "render_system.h"

#include <vectormath/cpp/vectormath_aos.h>

struct SceGxmShaderPatcher;
extern unsigned char g_shaderPatcherObject[84];
SceGxmShaderPatcher *wpGetShaderPatcher(unsigned char *object);

WpModelInstance::~WpModelInstance()
{
}

WpPoseList::WpPoseList(RenderLightSystem *lightSystem, RenderSystem *renderSystem)
	: m_lightSystem(lightSystem), m_renderSystem(renderSystem)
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

void WpPoseList::resetMatrices()
{
	for (std::vector<WpModelPose *>::iterator it = m_main.begin(); it != m_main.end(); ++it) {
		sce::Vectormath::Simd::Aos::Matrix4 *world =
			reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>((*it)->m_transform);
		*world = sce::Vectormath::Simd::Aos::Matrix4::identity();
	}
}

WpPoseCollection::WpPoseCollection(RenderLightSystem *lightSystem, RenderSystem *renderSystem)
	: m_lightSystem(lightSystem), m_renderSystem(renderSystem)
{
}

void WpPoseCollection::clear()
{
	for (std::vector<WpModelPose *>::iterator it = m_main.begin(); it != m_main.end(); ++it) {
		m_lightSystem->remove_instance(*it);
		m_renderSystem->remove_gauge(*it);
		WpModelPose::release(*it);
	}
	m_main.clear();
	for (std::vector<WpModelPose *>::iterator it = m_back.begin(); it != m_back.end(); ++it) {
		m_lightSystem->remove_instance(*it);
		m_renderSystem->remove_bg_gauge(*it);
		WpModelPose::release(*it);
	}
	m_back.clear();
}

WpPoseCollection::~WpPoseCollection()
{
	clear();
}

void WpPoseCollection::resetMatrices()
{
	for (std::vector<WpModelPose *>::iterator it = m_main.begin(); it != m_main.end(); ++it) {
		sce::Vectormath::Simd::Aos::Matrix4 *world =
			reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>((*it)->m_transform);
		*world = sce::Vectormath::Simd::Aos::Matrix4::identity();
	}
	for (std::vector<WpModelPose *>::iterator it = m_back.begin(); it != m_back.end(); ++it) {
		sce::Vectormath::Simd::Aos::Matrix4 *world =
			reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>((*it)->m_transform);
		*world = sce::Vectormath::Simd::Aos::Matrix4::identity();
	}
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
