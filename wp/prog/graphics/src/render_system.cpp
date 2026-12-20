#include "render_system.h"
#include "render_light_system.h"
#include "render_queue.h"
#include "clear_obj.h"
#include "chara.h"

#include <algorithm>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

template void std::vector<WpModelPose *>::reserve(std::vector<WpModelPose *>::size_type);
template void std::vector<WpModelPose *>::swap(std::vector<WpModelPose *> &);

void WpRenderView::setOrtho(int width, int height, float size,
			    const sce::Vectormath::Simd::Aos::Vector4 *param)
{
	m_width = width;
	m_height = height;
	m_isOrtho = 1;
	float half = size * 0.5f;
	float negHalf = size * -0.5f;
	m_proj = sce::Vectormath::Simd::Aos::Matrix4::orthographic(
		negHalf, half, negHalf, half, 1.0f, 10000.0f);
	m_param = *param;
	m_orthoSize = size;
}

sce::Vectormath::Simd::Aos::Matrix4 WpRenderView::getViewProjection() const
{
	const sce::Vectormath::Simd::Aos::Matrix4 zFlip(
		sce::Vectormath::Simd::Aos::Vector4(1.0f, 0.0f, 0.0f, 0.0f),
		sce::Vectormath::Simd::Aos::Vector4(0.0f, 1.0f, 0.0f, 0.0f),
		sce::Vectormath::Simd::Aos::Vector4(0.0f, 0.0f, -1.0f, 0.0f),
		sce::Vectormath::Simd::Aos::Vector4(0.0f, 0.0f, 0.0f, 1.0f));
	return (zFlip * m_proj) * m_view;
}

sce::Vectormath::Simd::Aos::Matrix4
WpRenderView::getLookAtViewProjection(sce::Vectormath::Simd::Aos::Point3 target,
				      sce::Vectormath::Simd::Aos::Vector3 up) const
{
	const sce::Vectormath::Simd::Aos::Matrix4 zFlip(
		sce::Vectormath::Simd::Aos::Vector4(1.0f, 0.0f, 0.0f, 0.0f),
		sce::Vectormath::Simd::Aos::Vector4(0.0f, 1.0f, 0.0f, 0.0f),
		sce::Vectormath::Simd::Aos::Vector4(0.0f, 0.0f, -1.0f, 0.0f),
		sce::Vectormath::Simd::Aos::Vector4(0.0f, 0.0f, 0.0f, 1.0f));
	sce::Vectormath::Simd::Aos::Matrix4 view =
		sce::Vectormath::Simd::Aos::Matrix4::lookAt(m_eye, target, up);
	return (zFlip * m_proj) * view;
}

void WpRenderView::setLookAt(sce::Vectormath::Simd::Aos::Point3 eye,
			     sce::Vectormath::Simd::Aos::Point3 target)
{
	m_eye = eye;
	m_view = sce::Vectormath::Simd::Aos::Matrix4::lookAt(
		eye, target, sce::Vectormath::Simd::Aos::Vector3::yAxis());
}

RenderSystem::~RenderSystem()
{
	int count = (int)std::count(m_objects.begin(), m_objects.end(), (WpModelPose *)NULL);
	if ((unsigned int)count < m_objects.size()) {
		printf("RenderSystem::~RenderSystem() [warning] : object.size() %d\n",
		       (int)(m_objects.size() - (unsigned int)count));
	}
	count = (int)std::count(m_gauges.begin(), m_gauges.end(), (WpModelPose *)NULL);
	if ((unsigned int)count < m_gauges.size()) {
		printf("RenderSystem::~RenderSystem() [warning] : gauge.size() %d\n",
		       (int)(m_gauges.size() - (unsigned int)count));
	}
	count = (int)std::count(m_bgGauges.begin(), m_bgGauges.end(), (WpModelPose *)NULL);
	if ((unsigned int)count < m_bgGauges.size()) {
		printf("RenderSystem::~RenderSystem() [warning] : bg_gauge.size() %d\n",
		       (int)(m_bgGauges.size() - (unsigned int)count));
	}
}

void RenderSystem::add_instance(WpModelPose *instance)
{
	if (instance->m_definition != NULL && (instance->m_definition->m_tag & 1) != 0)
		m_shadowcasts.push_back(instance);
	m_objects.push_back(instance);
}

void RenderSystem::remove_instance(WpModelPose *instance)
{
	WpModelDefineRecord *definition = instance->m_definition;
	if (definition != NULL && (definition->m_tag & 1) != 0) {
		std::vector<WpModelPose *>::iterator it =
			std::find(m_shadowcasts.begin(), m_shadowcasts.end(), instance);
		if (it != m_shadowcasts.end()) {
			*it = NULL;
		} else {
			WpModelInstance *model = definition->m_model;
			WpModelDataHeader *header = (WpModelDataHeader *)model->m_entry;
			const char *name =
				(const char *)((uintptr_t)&header->m_nameOffset + header->m_nameOffset);
			if (header->m_nameOffset == 0)
				name = NULL;
			printf("RenderSystem::remove_instance() [warning] : unfound %p(%s) in shadowcast.\n",
			       instance, name);
		}
	}

	std::vector<WpModelPose *>::iterator it =
		std::find(m_objects.begin(), m_objects.end(), instance);
	if (it != m_objects.end())
		*it = NULL;
	else
		printf("RenderSystem::remove_instance() [warning] : unfound %p in object.\n",
		       instance);
}

void RenderSystem::add_gauge(WpModelPose *instance)
{
	m_gauges.push_back(instance);
}

void RenderSystem::remove_gauge(WpModelPose *instance)
{
	std::vector<WpModelPose *>::iterator it =
		std::find(m_gauges.begin(), m_gauges.end(), instance);
	if (it != m_gauges.end())
		*it = NULL;
	else
		printf("RenderSystem::remove_instance() [warning] : unfound %p in gauge.\n",
		       instance);
}

void RenderSystem::add_bg_gauge(WpModelPose *instance)
{
	m_bgGauges.push_back(instance);
}

void RenderSystem::remove_bg_gauge(WpModelPose *instance)
{
	std::vector<WpModelPose *>::iterator it =
		std::find(m_bgGauges.begin(), m_bgGauges.end(), instance);
	if (it != m_gauges.end())
		*it = NULL;
	else
		printf("RenderSystem::remove_instance() [warning] : unfound %p in bg_gauge.\n",
		       instance);
}

void RenderSystem::add_view(WpRenderView *instance)
{
	m_views.push_back(instance);
}

void RenderSystem::remove_view(WpRenderView *instance)
{
	std::vector<WpRenderView *>::iterator it =
		std::find(m_views.begin(), m_views.end(), instance);
	m_views.erase(it);
}

void RenderSystem::uploadPosePalettes(GxmCmdBuffer *buffer)
{
	for (std::vector<WpModelPose *>::iterator it = m_objects.begin();
	     it != m_objects.end(); ++it) {
		if (*it != NULL)
			wpUploadPosePalette(buffer, *it);
	}
	for (std::vector<WpModelPose *>::iterator it = m_gauges.begin();
	     it != m_gauges.end(); ++it) {
		if (*it != NULL)
			wpUploadPosePalette(buffer, *it);
	}
	for (std::vector<WpModelPose *>::iterator it = m_bgGauges.begin();
	     it != m_bgGauges.end(); ++it) {
		if (*it != NULL)
			wpUploadPosePalette(buffer, *it);
	}
}

void RenderSystem::collectDrawList(WpRenderQueue *queue,
				   std::vector<WpModelPose *> &list,
				   const sce::Vectormath::Simd::Aos::Matrix4 &proj,
				   const sce::Vectormath::Simd::Aos::Matrix4 &view,
				   unsigned int variant)
{
	unsigned int nullCount = 0;
	for (std::vector<WpModelPose *>::iterator it = list.begin();
	     it != list.end(); ++it) {
		if (*it != NULL) {
			if (variant < (*it)->m_variantCount)
				wpModelPoseCollectDrawItems(proj, view, queue, *it, variant, 0xFFFFFFFFu);
		} else {
			++nullCount;
		}
	}
	if (nullCount * 4u > list.size()) {
		std::vector<WpModelPose *> compacted;
		compacted.reserve(list.size());
		for (std::vector<WpModelPose *>::iterator it = list.begin();
		     it != list.end(); ++it) {
			if (*it != NULL)
				compacted.push_back(*it);
		}
		compacted.swap(list);
	}
}

static inline void wpEmitCmd(GxmCmdBuffer *buffer, uint32_t opcode, uint32_t arg)
{
	GxmCmdBufferPart *cmdPart = &buffer->m_first;
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u >
	    cmdPart->m_size) {
		if (cmdPart->m_grow(cmdPart, 8) != 0)
			return;
	}
	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	cmd[0] = opcode;
	cmd[1] = arg;
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
}

static inline __attribute__((always_inline)) void
wpRenderObjectsVariant(std::vector<WpModelPose *> &objects,
					  const sce::Vectormath::Simd::Aos::Matrix4 &proj,
					  const sce::Vectormath::Simd::Aos::Matrix4 &view,
					  const sce::Vectormath::Simd::Aos::Vector4 &lightColor,
					  const sce::Vectormath::Simd::Aos::Vector4 &param,
					  GxmCmdBuffer *buffer,
					  WpRenderQueue *queue,
					  unsigned int variant)
{
	if (objects.empty())
		return;
	GxmCmdBufferPart *dataPart = &buffer->m_second;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 15u) & ~15u;
	float32x4_t *dst = NULL;
	if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(dataPart->m_base)) +
		    80u >
	    dataPart->m_size) {
		dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned);
		if (dataPart->m_grow(dataPart, 80) == 0) {
			aligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 15u) & ~15u;
			dst = reinterpret_cast<float32x4_t *>(aligned);
			dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 80);
		}
	} else {
		dst = reinterpret_cast<float32x4_t *>(aligned);
		dataPart->m_cur = reinterpret_cast<uint8_t *>(aligned + 80);
	}
	sce::Vectormath::Simd::Aos::Matrix4 vp = proj * view;
	if (dst != NULL) {
		dst[0] = vp.getCol0().get128();
		dst[1] = vp.getCol1().get128();
		dst[2] = vp.getCol2().get128();
		dst[3] = vp.getCol3().get128();
		dst[4] = param.get128();
	}
	uintptr_t argsAligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
	dataPart->m_cur = reinterpret_cast<uint8_t *>(argsAligned);
	if (static_cast<unsigned int>(argsAligned - reinterpret_cast<uintptr_t>(dataPart->m_base)) +
		    12u <=
	    dataPart->m_size ||
	    dataPart->m_grow(dataPart, 12) == 0) {
		argsAligned = (reinterpret_cast<uintptr_t>(dataPart->m_cur) + 3u) & ~3u;
		dataPart->m_cur = reinterpret_cast<uint8_t *>(argsAligned);
		uint32_t *args = reinterpret_cast<uint32_t *>(argsAligned);
		args[0] = 5;
		args[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dst));
		args[2] = 80;
		dataPart->m_cur = reinterpret_cast<uint8_t *>(args + 3);
		wpEmitCmd(buffer, 76, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 26, 0u);
	wpEmitCmd(buffer, 20, 0u);
	wpEmitCmd(buffer, 16, 0x00400000u);
	wpEmitCmd(buffer, 39, 1u);
	wpCharaManagerFinalizeSubmit(reinterpret_cast<unsigned char *>(queue));
	RenderSystem::collectDrawList(queue, objects, proj, view, variant);
	WpDrawContext ctx;
	ctx.m_cmdBuffer = buffer;
	ctx.m_view = sce::Vectormath::Simd::Aos::Matrix4::identity();
	ctx.m_proj = vp;
	ctx.m_params.setColor(&lightColor);
	ctx.m_params.emit(buffer);
	queue->sortTransparentBucket();
	queue->executeBucket(&ctx, 0);
	queue->executeBucket(&ctx, 1);
	wpEmitCmd(ctx.m_cmdBuffer, 20, 0x00100000u);
	queue->executeBucket(&ctx, 2);
	wpEmitCmd(ctx.m_cmdBuffer, 20, 0u);
}

void RenderSystem::renderObjects(GxmCmdBuffer *buffer, WpRenderQueue *queue)
{
	wpRenderObjectsVariant(m_objects, m_proj, m_view, m_lightColor, m_param, buffer, queue, 0);
}

void RenderSystem::renderObjectsAlt(GxmCmdBuffer *buffer, WpRenderQueue *queue)
{
	wpRenderObjectsVariant(m_objects, m_proj, m_view, m_lightColor, m_param, buffer, queue, 1);
}

void RenderSystem::renderGauges(GxmCmdBuffer *buffer, WpRenderQueue *queue)
{
	if (m_gauges.empty())
		return;
	wpEmitCmd(buffer, 16, 0x01C00000u);
	wpCharaManagerFinalizeSubmit(reinterpret_cast<unsigned char *>(queue));
	sce::Vectormath::Simd::Aos::Matrix4 view =
		sce::Vectormath::Simd::Aos::Matrix4::lookAt(
			sce::Vectormath::Simd::Aos::Point3(0.0f, 0.0f, 1000.0f),
			sce::Vectormath::Simd::Aos::Point3(0.0f, 0.0f, 0.0f),
			sce::Vectormath::Simd::Aos::Vector3::yAxis());
	collectDrawList(queue, m_gauges, m_ortho, view, 0);
	WpDrawContext ctx;
	ctx.m_cmdBuffer = buffer;
	ctx.m_view = sce::Vectormath::Simd::Aos::Matrix4::identity();
	ctx.m_proj = m_ortho;
	queue->sortTransparentBucket();
	queue->executeBucket(&ctx, 0);
	queue->executeBucket(&ctx, 1);
	wpEmitCmd(ctx.m_cmdBuffer, 20, 0x00100000u);
	queue->executeBucket(&ctx, 2);
	wpEmitCmd(ctx.m_cmdBuffer, 20, 0u);
	wpEmitCmd(buffer, 16, 0x00400000u);
}

void RenderSystem::renderBgGauges(GxmCmdBuffer *buffer, WpRenderQueue *queue)
{
	if (m_bgGauges.empty())
		return;
	wpEmitCmd(buffer, 16, 0x01C00000u);
	wpEmitCmd(buffer, 20, 0x00100000u);
	wpCharaManagerFinalizeSubmit(reinterpret_cast<unsigned char *>(queue));
	sce::Vectormath::Simd::Aos::Matrix4 view =
		sce::Vectormath::Simd::Aos::Matrix4::lookAt(
			sce::Vectormath::Simd::Aos::Point3(0.0f, 0.0f, 1000.0f),
			sce::Vectormath::Simd::Aos::Point3(0.0f, 0.0f, 0.0f),
			sce::Vectormath::Simd::Aos::Vector3::yAxis());
	collectDrawList(queue, m_bgGauges, m_ortho, view, 0);
	WpDrawContext ctx;
	ctx.m_cmdBuffer = buffer;
	ctx.m_view = sce::Vectormath::Simd::Aos::Matrix4::identity();
	ctx.m_proj = m_ortho;
	queue->sortTransparentBucket();
	queue->executeBucket(&ctx, 0);
	queue->executeBucket(&ctx, 1);
	wpEmitCmd(ctx.m_cmdBuffer, 20, 0x00100000u);
	queue->executeBucket(&ctx, 2);
	wpEmitCmd(ctx.m_cmdBuffer, 20, 0u);
	wpEmitCmd(buffer, 16, 0x00400000u);
	wpEmitCmd(buffer, 20, 0u);
}

RenderLightSystem::RenderLightSystem()
{
}

RenderLightSystem::~RenderLightSystem()
{
	if (m_instances.size() != 0) {
		printf("[warning] RenderLightSystem.m_instances.size() = %d\n",
		       (int)m_instances.size());
	}
}

void RenderLightSystem::add_instance(WpModelPose *instance)
{
	m_instances.push_back(instance);
}

void RenderLightSystem::remove_instance(WpModelPose *instance)
{
	std::vector<WpModelPose *>::iterator it =
		std::find(m_instances.begin(), m_instances.end(), instance);
	if (it == m_instances.end())
		printf("[wanring] instance(%p) unfound\n", instance);
	else
		m_instances.erase(it);
}


void RenderLightSystem::update(GxmCmdBuffer *buffer, const WpMat4 *matrix)
{
	float32x4_t row0 = vld1q_f32(&matrix->m[0]);
	float32x4_t row1 = vld1q_f32(&matrix->m[4]);
	float32x4_t row2 = vld1q_f32(&matrix->m[8]);
	float32x4_t row3 = vld1q_f32(&matrix->m[12]);
	m_source.m_matrix[0] = row0;
	m_source.m_matrix[1] = row1;
	m_source.m_matrix[2] = row2;
	m_source.m_matrix[3] = row3;
	{
		WpLightDesc desc(m_source, buffer);
		m_desc = desc;
	}
	int hasNull = 0;
	std::vector<WpModelPose *>::iterator it = m_instances.begin();
	while (it != m_instances.end()) {
		if (*it != NULL)
			(*it)->m_renderData = &m_desc;
		else
			hasNull = 1;
		++it;
	}
	if (hasNull) {
		std::vector<WpModelPose *> live;
		live.reserve(m_instances.size());
		for (std::vector<WpModelPose *>::iterator it = m_instances.begin();
		     it != m_instances.end(); ++it) {
			if (*it != NULL)
				live.push_back(*it);
		}
		live.swap(m_instances);
	}
}
