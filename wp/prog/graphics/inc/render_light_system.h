#pragma once

#include <arm_neon.h>
#include <vector>

#include "model_resources.h"
#include "wp_math.h"

struct GxmCmdBuffer;

class WpLightSource {
public:
	WpLightSource();
	virtual ~WpLightSource() {}

	void setPrimary(const float32x4_t &vector, const float32x4_t &color)
		__attribute__((noinline));
	void setSecondary(const float32x4_t &vector, const float32x4_t &color1,
			  const float32x4_t &color2) __attribute__((noinline));
	void setPosition(const float32x4_t &vector, const float32x4_t &color, float factor0,
			 float factor1) __attribute__((noinline));

	unsigned int m_flags;
	float32x4_t m_matrix[4];
	float32x4_t m_vectors[7];
	float32x4_t m_factors;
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
	WpLightDesc() : m_data(0), m_customData(0) {}
	WpLightDesc(const WpLightSource &source, GxmCmdBuffer *buffer);
	virtual ~WpLightDesc() {}
	void emit(GxmCmdBuffer *buffer);

	const void *m_data;
	const unsigned int *m_customData;
};

struct WpShaderVector {
	uint16_t m_type;
	uint16_t m_value;
	const void *m_data;
};

struct WpShaderScalar {
	uint8_t m_type;
	uint8_t m_index;
	uint16_t m_value;
	uint32_t m_data;
};

void wpShaderVectorSet(std::vector<WpShaderVector> &list, unsigned int type,
		       unsigned int value, const void *data);
void wpShaderScalarSet(std::vector<WpShaderScalar> &list, unsigned int type,
		       unsigned int index, uint32_t data, unsigned int value);

class WpShaderParams : public WpLightDescBase {
public:
	WpShaderParams();
	virtual ~WpShaderParams();
	virtual void emit(GxmCmdBuffer *buffer);

	void setVertexVector(uint16_t value, const void *data);
	void setFragmentVector(uint16_t value, const void *data);
	void setVertexScalar(uint8_t index, uint32_t data, uint16_t value)
	{
		wpShaderScalarSet(m_scalars, 0u, index, data, value);
	}
	void setFragmentScalar(uint8_t index, uint32_t data, uint16_t value);

private:
	std::vector<WpShaderVector> m_vectors;
	std::vector<WpShaderScalar> m_scalars;
};

class RenderLightSystem {
public:
	RenderLightSystem();
	~RenderLightSystem();

	void add_instance(WpModelPose *instance);
	void remove_instance(WpModelPose *instance);
	void update(GxmCmdBuffer *buffer, const WpMat4 *matrix);
	WpLightSource &source() { return m_source; }

private:
	WpLightSource m_source;
	WpLightDesc m_desc;
	std::vector<WpModelPose *> m_instances;
};
