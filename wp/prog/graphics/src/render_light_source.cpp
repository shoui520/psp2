#include "render_light_system.h"
#include "sh_heap.h"

#include <arm_neon.h>
#include <math.h>
#include <vectormath.h>
#include <stddef.h>
#include <string.h>

#include "clear_obj.h"

static inline float32x4_t wpLinearizeColor(const float32x4_t &color)
{
	sce::Vectormath::Simd::Aos::Vector4 c(color);
	return sce::Vectormath::Simd::Aos::Vector4(
		powf(c.getX(), 2.2f), powf(c.getY(), 2.2f),
		powf(c.getZ(), 2.2f), c.getW()).get128();
}

WpLightSource::WpLightSource()
{
	m_customData = NULL;
	m_reserved = 0;
	setPrimary((float32x4_t){0.0f, -1.0f, 0.0f, 0.0f},
		   (float32x4_t){1.0f, 0.0f, 0.0f, 1.0f});
	setSecondary((float32x4_t){0.0f, 1.0f, 0.0f, 0.0f},
		     (float32x4_t){1.0f, 0.0f, 0.0f, 1.0f},
		     (float32x4_t){1.0f, 0.0f, 0.0f, 1.0f});
	float32x4_t position = {0.0f, 0.0f, 0.0f, 0.0f};
	setPosition(position, (float32x4_t){0.0f, 0.0f, 0.0f, 1.0f}, 0.0f, 1.0f);
}

void WpLightSource::setPrimary(const float32x4_t &vector, const float32x4_t &color)
{
	m_vectors[0] = vsetq_lane_f32(0.0f, vector, 3);
	if (wpCharaIsSrgbEnabled())
		m_vectors[1] = wpLinearizeColor(color);
	else
		m_vectors[1] = color;
}

void WpLightSource::setSecondary(const float32x4_t &vector, const float32x4_t &color1,
				 const float32x4_t &color2)
{
	m_vectors[2] = vsetq_lane_f32(0.0f, vector, 3);
	if (wpCharaIsSrgbEnabled())
		m_vectors[3] = wpLinearizeColor(color1);
	else
		m_vectors[3] = color1;
	if (wpCharaIsSrgbEnabled())
		m_vectors[4] = wpLinearizeColor(color2);
	else
		m_vectors[4] = color2;
}

void WpLightSource::setPosition(const float32x4_t &vector, const float32x4_t &color,
				float factor0, float factor1)
{
	m_vectors[5] = vsetq_lane_f32(1.0f, vector, 3);
	if (wpCharaIsSrgbEnabled())
		m_vectors[6] = wpLinearizeColor(color);
	else
		m_vectors[6] = color;
	float32x4_t factors = {factor0, factor1, 0.0f, 0.0f};
	m_factors = factors;
}

static inline float32x4_t wpNormalizeVector(const float32x4_t &v)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 input(v);
	Vector3 n = normalize(Vector3(input.getX(), input.getY(), input.getZ()));
	return Vector4(n).get128();
}

__attribute__((noinline)) static void wpBuildLightDesc(const WpLightSource &source,
							GxmCmdBuffer *buffer,
							WpLightDesc &desc)
{
	GxmCmdBufferPart *third = &buffer->m_third;
	uint8_t *ptr = (uint8_t *)(((uintptr_t)third->m_cur + 15) & ~(uintptr_t)15);
	unsigned int used = (unsigned int)(ptr - third->m_base);
	third->m_cur = ptr;
	bool ok = used + 0x80 <= third->m_size;
	if (!ok) {
		int result = third->m_grow(third, 0x80);
		ptr = (uint8_t *)desc.m_data;
		if (result == 0) {
			ptr = (uint8_t *)(((uintptr_t)third->m_cur + 15) & ~(uintptr_t)15);
			ok = true;
		}
	}
	if (ok) {
		desc.m_data = ptr;
		third->m_cur = ptr + 0x80;
	}
	memcpy(ptr, &source.m_vectors[0], 0x80);
	float32x4_t primaryVec = wpNormalizeVector(source.m_vectors[0]);
	float32x4_t secondaryVec = wpNormalizeVector(source.m_vectors[2]);
	float32x4_t positionVec = source.m_vectors[5];
	float32x4_t *block = (float32x4_t *)ptr;
	block[0] = primaryVec;
	block[2] = secondaryVec;
	block[5] = positionVec;
	desc.m_customData = source.m_customData;
}

WpLightDesc::WpLightDesc(const WpLightSource &source, GxmCmdBuffer *buffer)
{
	m_data = NULL;
	m_customData = NULL;
	wpBuildLightDesc(source, buffer, *this);
}

void WpLightDesc::emit(GxmCmdBuffer *buffer)
{
	const void *lightData = m_data;
	GxmCmdBufferPart *third = &buffer->m_third;
	uint8_t *dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
	unsigned int used = (unsigned int)(dst - third->m_base);
	third->m_cur = dst;
	bool ok = true;
	if (used + 8 > third->m_size) {
		if (third->m_grow(third, 8) != 0) {
			ok = false;
		} else {
			dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
			third->m_cur = dst;
		}
	}
	if (ok) {
		uint32_t *block = (uint32_t *)dst;
		block[0] = 1;
		block[1] = (uint32_t)(uintptr_t)lightData;
		third->m_cur += 8;
		GxmCmdBufferPart *first = &buffer->m_first;
		uint8_t *pair = first->m_cur;
		if ((unsigned int)(pair - first->m_base) + 8 > first->m_size) {
			if (first->m_grow(first, 8) != 0)
				ok = false;
			else
				pair = first->m_cur;
		}
		if (ok) {
			uint32_t *words = (uint32_t *)pair;
			words[0] = 77;
			words[1] = (uint32_t)(uintptr_t)block;
			first->m_cur += 8;
		}
	}
	const unsigned int *customData = m_customData;
	if (customData == NULL)
		return;
	dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
	used = (unsigned int)(dst - third->m_base);
	third->m_cur = dst;
	if (used + 0x14 > third->m_size) {
		if (third->m_grow(third, 0x14) != 0)
			return;
		dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
		third->m_cur = dst;
	}
	uint32_t *data = (uint32_t *)dst;
	uint32_t word0 = customData[0];
	uint32_t word1 = customData[1];
	uint32_t word2 = customData[2];
	uint32_t word3 = customData[3];
	data[0] = word0;
	data[1] = word1;
	data[2] = word2;
	data[3] = word3;
	data[4] = 6;
	third->m_cur += 0x14;
	GxmCmdBufferPart *first = &buffer->m_first;
	uint8_t *pair = first->m_cur;
	if ((unsigned int)(pair - first->m_base) + 8 > first->m_size) {
		if (first->m_grow(first, 8) != 0)
			return;
		pair = first->m_cur;
	}
	uint32_t *words = (uint32_t *)pair;
	words[0] = 67;
	words[1] = (uint32_t)(uintptr_t)data;
	first->m_cur += 8;
}
