#pragma once

#include <vector>

#include "model_resources.h"

struct WpRenderView;
class RenderLightSystem;

class RenderSystem {
public:
	~RenderSystem();

	void add_instance(WpModelPose *instance);
	void remove_instance(WpModelPose *instance);

	void add_gauge(WpModelPose *instance);
	void remove_gauge(WpModelPose *instance);

	void add_bg_gauge(WpModelPose *instance);
	void remove_bg_gauge(WpModelPose *instance);

	void add_view(WpRenderView *instance);
	void remove_view(WpRenderView *instance);

private:
	std::vector<WpModelPose *> m_shadowcasts;
	std::vector<WpModelPose *> m_objects;
	std::vector<WpModelPose *> m_gauges;
	std::vector<WpModelPose *> m_bgGauges;
	std::vector<WpRenderView *> m_views;
};

class WpPoseList {
public:
	~WpPoseList();
	void clear();

protected:
	RenderLightSystem *m_lightSystem;
	RenderSystem *m_renderSystem;
	std::vector<WpModelPose *> m_main;
};

class WpPoseCollection : public WpPoseList {
public:
	void addMain(WpModelPose *pose);
	void addFront(WpModelPose *pose);
	void addBack(WpModelPose *pose);

private:
	std::vector<WpModelPose *> m_back;
};
