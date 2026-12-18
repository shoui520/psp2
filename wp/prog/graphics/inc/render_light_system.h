#pragma once

#include <vector>

#include "model_resources.h"
#include "wp_math.h"

struct GxmCmdBuffer;

class WpLightSource {
public:
	virtual ~WpLightSource() {}

	unsigned int m_flags;
	WpMat4 m_matrix;
	WpVec4 m_vectors[7];
	float m_range[2];
	float m_attenuation[2];
	const unsigned int *m_customData;
	unsigned int m_reserved;
};

class WpLightDescBase {
public:
	virtual ~WpLightDescBase() {}
	virtual void emit(GxmCmdBuffer *buffer) = 0;
};

class WpLightDesc : public WpLightDescBase {
public:
	virtual ~WpLightDesc() {}
	void emit(GxmCmdBuffer *buffer);

	const void *m_data;
	const unsigned int *m_customData;
};

class RenderLightSystem {
public:
	~RenderLightSystem();

	void add_instance(WpModelPose *instance);
	void remove_instance(WpModelPose *instance);

private:
	WpLightSource m_source;
	WpLightDesc m_desc;
	std::vector<WpModelPose *> m_instances;
};
