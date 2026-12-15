#ifndef GAIKAI_TAKP_QUANTIZER_H
#define GAIKAI_TAKP_QUANTIZER_H

#include <math.h>
#include <stdint.h>

class Quantizer {
public:
	Quantizer(float minimum, float maximum, unsigned char bits)
		: m_minimum(minimum), m_maximum(maximum),
		  m_scale(((1 << bits) - 1) / (maximum - minimum)) {}

	unsigned int quantize(float value) const
	{
		float clamped = value < m_minimum ? m_minimum : value;
		if (clamped > m_maximum)
			clamped = m_maximum;
		return (unsigned int)((clamped - m_minimum) * m_scale);
	}

	float dequantize(unsigned int value) const
	{
		float v = ((float)value / m_scale) + m_minimum;
		if (v < m_minimum)
			v = m_minimum;
		if (v > m_maximum)
			v = m_maximum;
		return v;
	}

private:
	float m_minimum;
	float m_maximum;
	float m_scale;
};

static Quantizer quantizer(-1.0f / sqrtf(2.0f), 1.0f / sqrtf(2.0f), 9);

#endif
