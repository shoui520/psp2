#include "render_queue.h"
#include "model_resources.h"
#include "clear_obj.h"

#include <algorithm>
#include <string.h>

static inline unsigned int wpAtomicLoadU32(volatile uint32_t *ptr)
{
	unsigned int val;
	unsigned int *addr = const_cast<unsigned int *>(reinterpret_cast<volatile unsigned int *>(ptr));
	do {
		val = __ldrex(addr);
	} while (__strex(val, addr) != 0);
	return val;
}

WpUniformParams::WpUniformParams()
{
}

void WpUniformParams::setColor(const sce::Vectormath::Simd::Aos::Vector4 *color)
{
	m_color = sce::Vectormath::Simd::Aos::Vector4(color->getX(), color->getY(), color->getZ(), 1.0f);
}

__attribute__((noinline))
WpUniformParamsData::WpUniformParamsData(const WpUniformParams *params, GxmCmdBuffer *buffer)
{
	GxmCmdBufferPart *part = &buffer->m_third;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 15u) & ~15u;
	if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(part->m_base)) + 48u >
	    part->m_size) {
		m_data = NULL;
		part->m_cur = reinterpret_cast<uint8_t *>(aligned);
		if (part->m_grow(part, 48) != 0)
			return;
		aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 15u) & ~15u;
	}
	m_data = reinterpret_cast<void *>(aligned);
	part->m_cur = reinterpret_cast<uint8_t *>(aligned + 48);
	memcpy(m_data, params->m_data, 48);
}

void WpUniformParamsData::emit(GxmCmdBuffer *buffer)
{
	GxmCmdBufferPart *dataPart = &buffer->m_third;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
	dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	if (static_cast<unsigned int>(dataPart->m_cur - dataPart->m_base) + 8u >
	    dataPart->m_size) {
		if (dataPart->m_grow(dataPart, 8) != 0)
			return;
		aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
		dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
	}
	uint32_t *args = reinterpret_cast<uint32_t *>(aligned);
	args[0] = 2;
	args[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_data));
	dataPart->m_cur = reinterpret_cast<uint8_t *>(args + 2);

	GxmCmdBufferPart *cmdPart = &buffer->m_first;
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u >
	    cmdPart->m_size) {
		if (cmdPart->m_grow(cmdPart, 8) != 0)
			return;
	}
	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	cmd[0] = 77;
	cmd[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args));
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
}

void WpUniformParams::emit(GxmCmdBuffer *buffer)
{
	WpUniformParamsData data(this, buffer);
	data.emit(buffer);
}

static bool wpEntryLess(const WpRenderQueueEntry &a, const WpRenderQueueEntry &b)
{
	return a.m_sortKey < b.m_sortKey;
}

void WpRenderQueue::sortTransparentBucket()
{
	WpRenderQueueEntry *begin = m_entries[2];
	uint32_t count = wpAtomicLoadU32(&m_counts[2]);
	std::sort(begin, begin + count, wpEntryLess);
}

void WpRenderQueue::executeBucket(void *ctx, int bucket)
{
	int i = 0;
	while (i < static_cast<int>(wpAtomicLoadU32(&m_counts[bucket]))) {
		WpDrawItem *item = m_entries[bucket][i].m_item;
		if (item->m_draw != NULL)
			item->m_draw(item, ctx);
		i++;
	}
}
