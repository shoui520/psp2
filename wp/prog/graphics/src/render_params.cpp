#include "render_light_system.h"
#include "clear_obj.h"
#include "sh_heap.h"

WpShaderParams::WpShaderParams()
{
}

WpShaderParams::~WpShaderParams()
{
}

void WpShaderParams::emit(GxmCmdBuffer *buffer)
{
	GxmCmdBufferPart *first = &buffer->m_first;
	GxmCmdBufferPart *second = &buffer->m_second;
	GxmCmdBufferPart *third = &buffer->m_third;
	for (std::vector<WpShaderVector>::iterator it = m_vectors.begin(); it != m_vectors.end();
	     ++it) {
		WpShaderVector &entry = *it;
		const uint32_t *data = (const uint32_t *)entry.m_data;
		if (entry.m_type == 0) {
			uint8_t *dst = (uint8_t *)(((uintptr_t)second->m_cur + 3) & ~(uintptr_t)3);
			second->m_cur = dst;
			if ((unsigned int)(dst - second->m_base) + 20 > second->m_size) {
				if (second->m_grow(second, 20) != 0)
					continue;
				dst = (uint8_t *)(((uintptr_t)second->m_cur + 3) & ~(uintptr_t)3);
				second->m_cur = dst;
			}
			uint32_t *payload = (uint32_t *)dst;
			uint32_t word0 = data[0];
			uint32_t word1 = data[1];
			uint32_t word2 = data[2];
			uint32_t word3 = data[3];
			payload[0] = word0;
			payload[1] = word1;
			payload[2] = word2;
			payload[3] = word3;
			payload[4] = entry.m_value;
			second->m_cur += 20;
			uint8_t *pair = first->m_cur;
			if ((unsigned int)(pair - first->m_base) + 8 > first->m_size) {
				if (first->m_grow(first, 8) != 0)
					continue;
				pair = first->m_cur;
			}
			uint32_t *words = (uint32_t *)pair;
			words[0] = 65;
			words[1] = (uint32_t)(uintptr_t)payload;
			first->m_cur += 8;
		} else {
			uint8_t *dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
			third->m_cur = dst;
			if ((unsigned int)(dst - third->m_base) + 20 > third->m_size) {
				if (third->m_grow(third, 20) != 0)
					continue;
				dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
				third->m_cur = dst;
			}
			uint32_t *payload = (uint32_t *)dst;
			uint32_t word0 = data[0];
			uint32_t word1 = data[1];
			uint32_t word2 = data[2];
			uint32_t word3 = data[3];
			payload[0] = word0;
			payload[1] = word1;
			payload[2] = word2;
			payload[3] = word3;
			payload[4] = entry.m_value;
			third->m_cur += 20;
			uint8_t *pair = first->m_cur;
			if ((unsigned int)(pair - first->m_base) + 8 > first->m_size) {
				if (first->m_grow(first, 8) != 0)
					continue;
				pair = first->m_cur;
			}
			uint32_t *words = (uint32_t *)pair;
			words[0] = 67;
			words[1] = (uint32_t)(uintptr_t)payload;
			first->m_cur += 8;
		}
	}
	for (std::vector<WpShaderScalar>::iterator it = m_scalars.begin(); it != m_scalars.end();
	     ++it) {
		WpShaderScalar &entry = *it;
		uint32_t word0 = entry.m_index;
		uint32_t word1 = entry.m_data;
		uint32_t word2 = entry.m_value;
		if (entry.m_type != 0) {
			uint8_t *dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
			third->m_cur = dst;
			if ((unsigned int)(dst - third->m_base) + 12 > third->m_size) {
				if (third->m_grow(third, 12) != 0)
					continue;
				dst = (uint8_t *)(((uintptr_t)third->m_cur + 3) & ~(uintptr_t)3);
				third->m_cur = dst;
			}
			uint32_t *payload = (uint32_t *)dst;
			payload[0] = word0;
			payload[1] = word1;
			payload[2] = word2;
			third->m_cur += 12;
			uint8_t *pair = first->m_cur;
			if ((unsigned int)(pair - first->m_base) + 8 > first->m_size) {
				if (first->m_grow(first, 8) != 0)
					continue;
				pair = first->m_cur;
			}
			uint32_t *words = (uint32_t *)pair;
			words[0] = 78;
			words[1] = (uint32_t)(uintptr_t)payload;
			first->m_cur += 8;
		} else {
			uint8_t *dst = (uint8_t *)(((uintptr_t)second->m_cur + 3) & ~(uintptr_t)3);
			second->m_cur = dst;
			if ((unsigned int)(dst - second->m_base) + 12 > second->m_size) {
				if (second->m_grow(second, 12) != 0)
					continue;
				dst = (uint8_t *)(((uintptr_t)second->m_cur + 3) & ~(uintptr_t)3);
				second->m_cur = dst;
			}
			uint32_t *payload = (uint32_t *)dst;
			payload[0] = word0;
			payload[1] = word1;
			payload[2] = word2;
			second->m_cur += 12;
			uint8_t *pair = first->m_cur;
			if ((unsigned int)(pair - first->m_base) + 8 > first->m_size) {
				if (first->m_grow(first, 8) != 0)
					continue;
				pair = first->m_cur;
			}
			uint32_t *words = (uint32_t *)pair;
			words[0] = 76;
			words[1] = (uint32_t)(uintptr_t)payload;
			first->m_cur += 8;
		}
	}
}

__attribute__((noinline)) void wpShaderVectorSet(std::vector<WpShaderVector> &list,
						 unsigned int typeArg, unsigned int valueArg,
						 const void *data)
{
	unsigned int type = (uint16_t)typeArg;
	unsigned int value = (uint16_t)valueArg;
	for (std::vector<WpShaderVector>::iterator it = list.begin(); it != list.end(); ++it) {
		if (it->m_type == type && it->m_value == value) {
			it->m_data = data;
			return;
		}
	}
	list.push_back(WpShaderVector());
	WpShaderVector *entry = &list.back();
	entry->m_type = type;
	entry->m_value = value;
	entry->m_data = data;
}

void WpShaderParams::setVertexVector(uint16_t value, const void *data)
{
	wpShaderVectorSet(m_vectors, 0, value, data);
}

void WpShaderParams::setFragmentVector(uint16_t value, const void *data)
{
	wpShaderVectorSet(m_vectors, 1, value, data);
}

__attribute__((noinline)) void wpShaderScalarSet(std::vector<WpShaderScalar> &list,
						 unsigned int typeArg, unsigned int indexArg,
						 uint32_t data, unsigned int valueArg)
{
	unsigned int type = (uint8_t)typeArg;
	unsigned int index = (uint8_t)indexArg;
	unsigned int value = (uint16_t)valueArg;
	for (std::vector<WpShaderScalar>::iterator it = list.begin(); it != list.end(); ++it) {
		if (it->m_type == type && it->m_index == index) {
			it->m_value = value;
			it->m_data = data;
			return;
		}
	}
	list.push_back(WpShaderScalar());
	WpShaderScalar *entry = &list.back();
	entry->m_type = type;
	entry->m_index = index;
	entry->m_value = value;
	entry->m_data = data;
}

void WpShaderParams::setFragmentScalar(uint8_t index, uint32_t data, uint16_t value)
{
	wpShaderScalarSet(m_scalars, 1, index, data, value);
}
