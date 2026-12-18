#pragma once

#include <vector>

#include "model_resources.h"

struct WpRenderView;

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

private:
	std::vector<WpModelPose *> m_shadowcasts;
	std::vector<WpModelPose *> m_objects;
	std::vector<WpModelPose *> m_gauges;
	std::vector<WpModelPose *> m_bgGauges;
	std::vector<WpRenderView *> m_views;
};
