#include "render_system.h"
#include "render_light_system.h"
#include "render_queue.h"
#include "display_buffers_psp2.h"
#include "wp_render_target.h"
#include "clear_obj.h"
#include "chara.h"
#include "sh_heap.h"

#include <algorithm>
#include <math.h>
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

__attribute__((noinline)) void RenderSystem::remove_gauge(WpModelPose *instance)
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

extern void *g_blitVertexProgram;
extern void *g_blitFragmentProgram;
extern void *g_blitIndexBuffer;

static inline bool wpAllocCmdData(GxmCmdBufferPart *part, unsigned int size,
				  unsigned int alignMask, void **outPtr)
{
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + alignMask) & ~alignMask;
	part->m_cur = reinterpret_cast<uint8_t *>(aligned);
	if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(part->m_base)) +
		    size >
	    part->m_size) {
		if (part->m_grow(part, static_cast<int>(size)) != 0)
			return false;
		aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + alignMask) & ~alignMask;
		part->m_cur = reinterpret_cast<uint8_t *>(aligned);
	}
	*outPtr = reinterpret_cast<void *>(aligned);
	part->m_cur = reinterpret_cast<uint8_t *>(aligned + size);
	return true;
}

struct WpBlitVertex {
	float m_x;
	float m_y;
	float m_z;
	uint32_t m_color;
};

void wpRenderFullscreenClearQuad(GxmCmdBuffer *buffer)
{
	wpEmitCmd(buffer, 26, 0x00008000u);
	wpEmitCmd(buffer, 64,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitVertexProgram)));
	wpEmitCmd(buffer, 66,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitFragmentProgram)));
	void *rawVerts = NULL;
	if (wpAllocCmdData(&buffer->m_second, 128, 3u, &rawVerts)) {
		WpBlitVertex *verts = reinterpret_cast<WpBlitVertex *>(rawVerts);
		const uint32_t col = 0xFF000000u;
		verts[0].m_x = 1.0f;  verts[0].m_y = 1.0f;  verts[0].m_z = 0.0f; verts[0].m_color = col;
		verts[1].m_x = 1.0f;  verts[1].m_y = -1.0f; verts[1].m_z = 0.0f; verts[1].m_color = col;
		verts[2].m_x = 1.0f;  verts[2].m_y = -1.0f; verts[2].m_z = 0.0f; verts[2].m_color = col;
		verts[3].m_x = -1.0f; verts[3].m_y = -1.0f; verts[3].m_z = 0.0f; verts[3].m_color = col;
		verts[4].m_x = -1.0f; verts[4].m_y = -1.0f; verts[4].m_z = 0.0f; verts[4].m_color = col;
		verts[5].m_x = -1.0f; verts[5].m_y = 1.0f;  verts[5].m_z = 0.0f; verts[5].m_color = col;
		verts[6].m_x = -1.0f; verts[6].m_y = 1.0f;  verts[6].m_z = 0.0f; verts[6].m_color = col;
		verts[7].m_x = 1.0f;  verts[7].m_y = 1.0f;  verts[7].m_z = 0.0f; verts[7].m_color = col;
	}
	void *rawVtxArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawVtxArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawVtxArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawVerts));
		args[1] = 0;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 20, 0x00100000u);
	wpEmitCmd(buffer, 16, 0x01C00000u);
	void *rawDrawArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawDrawArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawDrawArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitIndexBuffer));
		args[1] = 0x04000000u;
		args[2] = 0;
		args[3] = 8;
		wpEmitCmd(buffer, 82, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 16, 0x00400000u);
	wpEmitCmd(buffer, 26, 0u);
}

void RenderSystem::renderViews(ColorDisplayBuffersPsp2 *display, WpRenderQueue *queue,
			       WpRenderTarget *target)
{
	if (m_views.empty())
		return;
	GxmCmdBuffer *cmdBuffer = reinterpret_cast<GxmCmdBuffer *>(&display->m_allocator);
	wpCmdSetRenderTarget(cmdBuffer, target, 0u);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	for (std::vector<WpRenderView *>::iterator it = m_views.begin();
	     it != m_views.end(); ++it) {
		WpRenderView *view = *it;
		if (view == NULL)
			continue;
		wpCharaManagerFinalizeSubmit(reinterpret_cast<unsigned char *>(queue));
		wpModelPoseCollectDrawItems(
			view->m_proj, view->m_view, queue,
			reinterpret_cast<WpModelPose *>(static_cast<uintptr_t>(view->m_width)),
			static_cast<unsigned int>(view->m_isOrtho), 0xFFFFFFFFu);
		wpEmitCmd(cmdBuffer, 26, 0u);
		wpEmitCmd(cmdBuffer, 20, 0x00100000u);
		wpEmitCmd(cmdBuffer, 16, 0x01C00000u);
		wpEmitCmd(cmdBuffer, 39, 1u);
		void *rawParam = NULL;
		if (wpAllocCmdData(&cmdBuffer->m_third, 16, 15u, &rawParam)) {
			memcpy(rawParam, &view->m_param, 16);
			void *rawArgs = NULL;
			if (wpAllocCmdData(&cmdBuffer->m_third, 12, 3u, &rawArgs)) {
				uint32_t *args = reinterpret_cast<uint32_t *>(rawArgs);
				args[0] = 5;
				args[1] = static_cast<uint32_t>(
					reinterpret_cast<uintptr_t>(rawParam));
				args[2] = 16;
				wpEmitCmd(cmdBuffer, 78,
					  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
			}
		}
		WpDrawContext ctx;
		ctx.m_cmdBuffer = cmdBuffer;
		ctx.m_view = view->m_view;
		ctx.m_proj = view->m_proj * view->m_view;
		sce::Vectormath::Simd::Aos::Vector4 eyeColor(view->m_eye);
		ctx.m_params.setColor(&eyeColor);
		ctx.m_params.emit(cmdBuffer);
		queue->sortTransparentBucket();
		queue->executeBucket(&ctx, 0);
		queue->executeBucket(&ctx, 1);
		wpEmitCmd(ctx.m_cmdBuffer, 20, 0x00100000u);
		queue->executeBucket(&ctx, 2);
		wpEmitCmd(ctx.m_cmdBuffer, 20, 0u);
	}
	wpRenderFullscreenClearQuad(cmdBuffer);
	void *rawEnd = NULL;
	if (wpAllocCmdData(&cmdBuffer->m_second, 8, 3u, &rawEnd)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawEnd);
		args[0] = 0;
		args[1] = 0;
		wpEmitCmd(cmdBuffer, 3, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
}

extern void *g_fadeFragmentProgram;

void wpRenderFadeQuad(GxmCmdBuffer *buffer, float alpha, unsigned char isInset)
{
	uint32_t color = static_cast<uint32_t>(alpha * 255.0f) << 24;
	wpEmitCmd(buffer, 64,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitVertexProgram)));
	wpEmitCmd(buffer, 66,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_fadeFragmentProgram)));
	void *rawVerts = NULL;
	if (wpAllocCmdData(&buffer->m_second, 64, 3u, &rawVerts)) {
		WpBlitVertex *verts = reinterpret_cast<WpBlitVertex *>(rawVerts);
		float left = -1.0f;
		float right = 1.0f;
		float top = 1.0f;
		float bottom = -1.0f;
		if (isInset != 0) {
			left = -0.4f;
			right = 0.4f;
			top = -0.1f;
			bottom = -0.7f;
		}
		verts[0].m_x = left;  verts[0].m_y = top;    verts[0].m_z = 0.0f; verts[0].m_color = color;
		verts[1].m_x = right; verts[1].m_y = top;    verts[1].m_z = 0.0f; verts[1].m_color = color;
		verts[2].m_x = left;  verts[2].m_y = bottom; verts[2].m_z = 0.0f; verts[2].m_color = color;
		verts[3].m_x = right; verts[3].m_y = bottom; verts[3].m_z = 0.0f; verts[3].m_color = color;
	}
	void *rawVtxArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawVtxArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawVtxArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawVerts));
		args[1] = 0;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 20, 0x00100000u);
	wpEmitCmd(buffer, 16, 0x01C00000u);
	void *rawDrawArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawDrawArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawDrawArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitIndexBuffer));
		args[1] = 0x0C000000u;
		args[2] = 0;
		args[3] = 4;
		wpEmitCmd(buffer, 82, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 16, 0x00400000u);
	wpEmitCmd(buffer, 20, 0u);
}

extern "C" {
int sceGxmTextureInitLinearStrided(SceGxmTexture *texture, const void *data,
				   unsigned int texFormat, unsigned int width,
				   unsigned int height, unsigned int byteStride);
int sceGxmTextureSetMinFilter(SceGxmTexture *texture, int minFilter);
int sceGxmTextureSetMagFilter(SceGxmTexture *texture, int magFilter);
}

static inline void wpInitLutTexture(WpLutTexture *tex, void *data, unsigned int size)
{
	tex->m_data = data;
	tex->m_size = size;
	memset(&tex->m_texture, 0, sizeof(tex->m_texture));
	sceGxmTextureInitLinearStrided(&tex->m_texture, data, 0x3000u, size, size, size);
	sceGxmTextureSetMinFilter(&tex->m_texture, 1);
	sceGxmTextureSetMagFilter(&tex->m_texture, 1);
	sceGxmTextureSetUAddrModeSafe(&tex->m_texture, 2);
	sceGxmTextureSetVAddrModeSafe(&tex->m_texture, 2);
}

WpLutTexture *wpCreateShadowLutTexture(float minVal)
{
	unsigned char *buf =
		static_cast<unsigned char *>(g_wpHeaps[3].mHeap.allocateAligned(16, 0x1000));
	for (unsigned int y = 0; y < 64; ++y) {
		float fy = static_cast<float>(y) / 63.0f;
		for (unsigned int x = 0; x < 64; ++x) {
			float fx = static_cast<float>(x) / 63.0f;
			float d = (fx - fy) + 0.5f;
			float r = (fx + fy) - 0.5f;
			float coverage;
			if (d < 0.0f || r < 0.0f) {
				coverage = 0.0f;
			} else if (d >= r + 1.0f) {
				coverage = 0.0f;
			} else if (d + 1.0f <= r) {
				coverage = 1.0f;
			} else if (r + d <= 1.0f) {
				coverage = r * r;
			} else {
				float semiPerim = ((r + 1.0f) + d) * 0.5f;
				float triArea = sqrtf(semiPerim * (semiPerim - r) *
						      (semiPerim - 1.0f) * (semiPerim - d));
				float distSq = d * d;
				float radiusSq = r * r;
				float angleInner = acosf((distSq + radiusSq - 1.0f) /
							 ((r * 2.0f) * d));
				float angleOuter = acosf((distSq + 1.0f - radiusSq) /
							 (d * 2.0f));
				coverage = (((radiusSq * angleInner) * 0.5f +
					     angleOuter * 0.5f) -
					    triArea) *
					   2.0f / 3.1415927f;
			}
			float val = powf((1.0f - coverage) + (minVal * coverage), 0.45454544f);
			buf[y * 64 + x] = static_cast<unsigned char>(val * 255.0f);
		}
	}
	WpLutTexture *tex = new WpLutTexture();
	if (tex != NULL)
		wpInitLutTexture(tex, buf, 64);
	return tex;
}

extern void *g_spriteVertexProgram;
extern void *g_spriteFragmentProgram;

void wpDrawTexturedQuad2D(SceGxmTexture *const *texPtr, GxmCmdBuffer *buffer, uint32_t color,
			  float x, float y, float w, float h)
{
	if (*texPtr == NULL)
		return;
	float ndcX = wpPixelXToNdc(x);
	float ndcY = wpPixelYToNdc(y);
	float ndcW = wpSizeXToNdc(w);
	float ndcH = wpSizeYToNdc(h);
	wpEmitCmd(buffer, 64,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_spriteVertexProgram)));
	wpEmitCmd(buffer, 66,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_spriteFragmentProgram)));
	void *rawTex = NULL;
	if (wpAllocCmdData(&buffer->m_third, 20, 3u, &rawTex)) {
		uint32_t *texWords = reinterpret_cast<uint32_t *>(rawTex);
		const uint32_t *src = reinterpret_cast<const uint32_t *>(*texPtr);
		texWords[0] = src[0];
		texWords[1] = src[1];
		texWords[2] = src[2];
		texWords[3] = src[3];
		texWords[4] = 0;
		wpEmitCmd(buffer, 67, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawTex)));
	}
	void *rawVerts = NULL;
	if (wpAllocCmdData(&buffer->m_second, 64, 3u, &rawVerts)) {
		WpBlitVertex *verts = reinterpret_cast<WpBlitVertex *>(rawVerts);
		verts[0].m_x = ndcX;        verts[0].m_y = ndcY;        verts[0].m_z = 0.0f; verts[0].m_color = color;
		verts[1].m_x = ndcW + ndcX; verts[1].m_y = ndcY;        verts[1].m_z = 0.0f; verts[1].m_color = color;
		verts[2].m_x = ndcX;        verts[2].m_y = ndcY - ndcH; verts[2].m_z = 0.0f; verts[2].m_color = color;
		verts[3].m_x = ndcW + ndcX; verts[3].m_y = ndcY - ndcH; verts[3].m_z = 0.0f; verts[3].m_color = color;
	}
	void *rawVtxArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawVtxArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawVtxArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawVerts));
		args[1] = 0;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	void *rawUv = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawUv)) {
		uint16_t *uv = reinterpret_cast<uint16_t *>(rawUv);
		uv[0] = 0;      uv[1] = 0;
		uv[2] = 0xFFFF; uv[3] = 0;
		uv[4] = 0;      uv[5] = 0xFFFF;
		uv[6] = 0xFFFF; uv[7] = 0xFFFF;
	}
	void *rawUvArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawUvArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawUvArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawUv));
		args[1] = 1;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 20, 0u);
	wpEmitCmd(buffer, 16, 0x01C00000u);
	void *rawDrawArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawDrawArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawDrawArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitIndexBuffer));
		args[1] = 0x0C000000u;
		args[2] = 0;
		args[3] = 4;
		wpEmitCmd(buffer, 82, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 16, 0x00400000u);
	wpEmitCmd(buffer, 20, 0u);
}

void wpDrawTexturedQuadClipped2D(SceGxmTexture *const *texPtr, GxmCmdBuffer *buffer,
				 uint32_t color, float x, float y, float w, float h,
				 float clipLeft, float clipRight,
				 float clipTop, float clipBottom)
{
	if (*texPtr == NULL)
		return;
	float ndcX = wpPixelXToNdc(x);
	float ndcY = wpPixelYToNdc(y);
	float ndcW = wpSizeXToNdc(w);
	float ndcH = wpSizeYToNdc(h);
	float ndcClipL = wpSizeXToNdc(clipLeft);
	float ndcClipR = wpSizeXToNdc(clipRight);
	float ndcClipT = wpSizeYToNdc(clipTop);
	float ndcClipB = wpSizeYToNdc(clipBottom);
	uint16_t texLeft = static_cast<uint16_t>((ndcClipL * 65535.0f) / ndcW);
	uint16_t texRight = static_cast<uint16_t>((ndcClipR * 65535.0f) / ndcW);
	uint16_t texTop = static_cast<uint16_t>((ndcClipT * 65535.0f) / ndcH);
	uint16_t texBottom = static_cast<uint16_t>((ndcClipB * 65535.0f) / ndcH);
	wpEmitCmd(buffer, 64,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_spriteVertexProgram)));
	wpEmitCmd(buffer, 66,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_spriteFragmentProgram)));
	void *rawTex = NULL;
	if (wpAllocCmdData(&buffer->m_third, 20, 3u, &rawTex)) {
		uint32_t *texWords = reinterpret_cast<uint32_t *>(rawTex);
		const uint32_t *src = reinterpret_cast<const uint32_t *>(*texPtr);
		texWords[0] = src[0];
		texWords[1] = src[1];
		texWords[2] = src[2];
		texWords[3] = src[3];
		texWords[4] = 0;
		wpEmitCmd(buffer, 67, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawTex)));
	}
	void *rawVerts = NULL;
	if (wpAllocCmdData(&buffer->m_second, 64, 3u, &rawVerts)) {
		WpBlitVertex *verts = reinterpret_cast<WpBlitVertex *>(rawVerts);
		verts[0].m_x = ndcClipL + ndcX; verts[0].m_y = ndcY - ndcClipT; verts[0].m_z = 0.0f; verts[0].m_color = color;
		verts[1].m_x = ndcClipR + ndcX; verts[1].m_y = ndcY - ndcClipT; verts[1].m_z = 0.0f; verts[1].m_color = color;
		verts[2].m_x = ndcClipL + ndcX; verts[2].m_y = ndcY - ndcClipB; verts[2].m_z = 0.0f; verts[2].m_color = color;
		verts[3].m_x = ndcClipR + ndcX; verts[3].m_y = ndcY - ndcClipB; verts[3].m_z = 0.0f; verts[3].m_color = color;
	}
	void *rawVtxArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawVtxArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawVtxArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawVerts));
		args[1] = 0;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	void *rawUv = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawUv)) {
		uint16_t *uv = reinterpret_cast<uint16_t *>(rawUv);
		uv[0] = texLeft;  uv[1] = texTop;
		uv[2] = texRight; uv[3] = texTop;
		uv[4] = texLeft;  uv[5] = texBottom;
		uv[6] = texRight; uv[7] = texBottom;
	}
	void *rawUvArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawUvArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawUvArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawUv));
		args[1] = 1;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 20, 0u);
	wpEmitCmd(buffer, 16, 0x01C00000u);
	void *rawDrawArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawDrawArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawDrawArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitIndexBuffer));
		args[1] = 0x0C000000u;
		args[2] = 0;
		args[3] = 4;
		wpEmitCmd(buffer, 82, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 16, 0x00400000u);
	wpEmitCmd(buffer, 20, 0u);
}

void wpDrawRect2D(void *unused, GxmCmdBuffer *buffer, uint32_t color,
		  float x, float y, float w, float h)
{
	(void)unused;
	float ndcX = wpPixelXToNdc(x);
	float ndcY = wpPixelYToNdc(y);
	float ndcW = wpSizeXToNdc(w);
	float ndcH = wpSizeYToNdc(h);
	wpEmitCmd(buffer, 64,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitVertexProgram)));
	wpEmitCmd(buffer, 66,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitFragmentProgram)));
	void *rawVerts = NULL;
	if (wpAllocCmdData(&buffer->m_second, 64, 3u, &rawVerts)) {
		WpBlitVertex *verts = reinterpret_cast<WpBlitVertex *>(rawVerts);
		verts[0].m_x = ndcX;        verts[0].m_y = ndcY;        verts[0].m_z = 0.99f; verts[0].m_color = color;
		verts[1].m_x = ndcW + ndcX; verts[1].m_y = ndcY;        verts[1].m_z = 0.99f; verts[1].m_color = color;
		verts[2].m_x = ndcX;        verts[2].m_y = ndcY - ndcH; verts[2].m_z = 0.99f; verts[2].m_color = color;
		verts[3].m_x = ndcW + ndcX; verts[3].m_y = ndcY - ndcH; verts[3].m_z = 0.99f; verts[3].m_color = color;
	}
	void *rawVtxArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawVtxArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawVtxArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawVerts));
		args[1] = 0;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 20, 0u);
	wpEmitCmd(buffer, 16, 0x01C00000u);
	void *rawDrawArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawDrawArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawDrawArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitIndexBuffer));
		args[1] = 0x0C000000u;
		args[2] = 0;
		args[3] = 4;
		wpEmitCmd(buffer, 82, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 16, 0x00400000u);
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

extern "C" {
unsigned int sceGxmTextureGetWidth(const SceGxmTexture *texture);
unsigned int sceGxmTextureGetHeight(const SceGxmTexture *texture);
}

WpSprite2D::WpSprite2D(const SceGxmTexture *texture)
	: m_texture(texture),
	  m_scale(1.0f),
	  m_color(0xFFFFFFFFu),
	  m_alignX(1),
	  m_alignY(1),
	  m_vertexProgram(g_spriteVertexProgram),
	  m_fragmentProgram(g_spriteFragmentProgram)
{
}

void WpSprite2D::draw(GxmCmdBuffer *buffer, float x, float y) const
{
	if (m_texture == NULL)
		return;

	float ndcW = wpSizeXToNdc(m_scale * static_cast<float>(sceGxmTextureGetWidth(m_texture)));
	float ndcH = wpSizeYToNdc(m_scale * static_cast<float>(sceGxmTextureGetHeight(m_texture)));

	if (m_alignX == 2)
		x -= ndcW;
	else if (m_alignX == 1)
		x -= ndcW * 0.5f;

	if (m_alignY == 2)
		y += ndcH;
	else if (m_alignY == 1)
		y += ndcH * 0.5f;

	wpEmitCmd(buffer, 64,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_vertexProgram)));
	wpEmitCmd(buffer, 66,
		  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_fragmentProgram)));

	void *rawTex = NULL;
	if (wpAllocCmdData(&buffer->m_third, 20, 3u, &rawTex)) {
		uint32_t *texWords = reinterpret_cast<uint32_t *>(rawTex);
		const uint32_t *src = reinterpret_cast<const uint32_t *>(m_texture);
		texWords[0] = src[0];
		texWords[1] = src[1];
		texWords[2] = src[2];
		texWords[3] = src[3];
		texWords[4] = 0;
		wpEmitCmd(buffer, 67, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawTex)));
	}

	if (!m_vertexUniforms.empty()) {
		unsigned int count = static_cast<unsigned int>(m_vertexUniforms.size());
		unsigned int bytes = count * 4u;
		void *rawData = NULL;
		if (wpAllocCmdData(&buffer->m_third, bytes, 15u, &rawData)) {
			uint32_t *dst = reinterpret_cast<uint32_t *>(rawData);
			for (unsigned int i = 0; i < count; ++i)
				dst[i] = m_vertexUniforms[i];
			void *rawArgs = NULL;
			if (wpAllocCmdData(&buffer->m_second, 12, 3u, &rawArgs)) {
				uint32_t *args = reinterpret_cast<uint32_t *>(rawArgs);
				args[0] = 0;
				args[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawData));
				args[2] = bytes;
				wpEmitCmd(buffer, 76,
					  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
			}
		}
	}

	if (!m_fragmentUniforms.empty()) {
		unsigned int count = static_cast<unsigned int>(m_fragmentUniforms.size());
		unsigned int bytes = count * 4u;
		void *rawData = NULL;
		if (wpAllocCmdData(&buffer->m_third, bytes, 15u, &rawData)) {
			uint32_t *dst = reinterpret_cast<uint32_t *>(rawData);
			for (unsigned int i = 0; i < count; ++i)
				dst[i] = m_fragmentUniforms[i];
			void *rawArgs = NULL;
			if (wpAllocCmdData(&buffer->m_third, 12, 3u, &rawArgs)) {
				uint32_t *args = reinterpret_cast<uint32_t *>(rawArgs);
				args[0] = 0;
				args[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawData));
				args[2] = bytes;
				wpEmitCmd(buffer, 78,
					  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
			}
		}
	}

	void *rawVerts = NULL;
	if (wpAllocCmdData(&buffer->m_second, 64, 3u, &rawVerts)) {
		WpBlitVertex *verts = reinterpret_cast<WpBlitVertex *>(rawVerts);
		verts[0].m_x = x;        verts[0].m_y = y;        verts[0].m_z = 0.0f; verts[0].m_color = m_color;
		verts[1].m_x = ndcW + x; verts[1].m_y = y;        verts[1].m_z = 0.0f; verts[1].m_color = m_color;
		verts[2].m_x = x;        verts[2].m_y = y - ndcH; verts[2].m_z = 0.0f; verts[2].m_color = m_color;
		verts[3].m_x = ndcW + x; verts[3].m_y = y - ndcH; verts[3].m_z = 0.0f; verts[3].m_color = m_color;
	}
	void *rawVtxArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawVtxArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawVtxArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawVerts));
		args[1] = 0;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	void *rawUv = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawUv)) {
		uint16_t *uv = reinterpret_cast<uint16_t *>(rawUv);
		uv[0] = 0;      uv[1] = 0;
		uv[2] = 0xFFFF; uv[3] = 0;
		uv[4] = 0;      uv[5] = 0xFFFF;
		uv[6] = 0xFFFF; uv[7] = 0xFFFF;
	}
	void *rawUvArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 8, 3u, &rawUvArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawUvArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rawUv));
		args[1] = 1;
		wpEmitCmd(buffer, 81, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 20, 0u);
	wpEmitCmd(buffer, 16, 0x01C00000u);
	void *rawDrawArgs = NULL;
	if (wpAllocCmdData(&buffer->m_second, 16, 3u, &rawDrawArgs)) {
		uint32_t *args = reinterpret_cast<uint32_t *>(rawDrawArgs);
		args[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_blitIndexBuffer));
		args[1] = 0x0C000000u;
		args[2] = 0;
		args[3] = 4;
		wpEmitCmd(buffer, 82, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)));
	}
	wpEmitCmd(buffer, 16, 0x00400000u);
}

void **wpFreeOwnedPtrA(void **ptr)
{
	if (*ptr != NULL) {
		void *val = *ptr;
		ShHeap::getMyHeap(val)->free(val);
	}
	*ptr = NULL;
	return ptr;
}

void **wpFreeOwnedPtrB(void **ptr)
{
	if (*ptr != NULL) {
		void *val = *ptr;
		ShHeap::getMyHeap(val)->free(val);
	}
	*ptr = NULL;
	return ptr;
}

struct WpQuadSkeleton {
	uint8_t m_header[0x10];
	uint16_t m_matrixCount;
	uint8_t m_mid[0x3C - 0x12];
	int m_boneCount;
	unsigned short m_boneParents[1];
};

struct WpQuadAnimChannel {
	uint32_t m_header;
	float m_duration;
};

struct CharaMotDataHeader;
extern unsigned int wpCharaMotInitData(void *object, void *buffer, unsigned int bufferSize,
				       const CharaMotDataHeader *header, unsigned int flags);
extern WpModelPose *wpCreateNamedModelPose(WpModelDefineList *list, const char *name);
extern unsigned int *wpCharaFindSkeleton(WpModelDefineList *list, const char *name);
extern void *wpCharaFindAnimation(WpModelDefineList *list, const char *name);
extern unsigned char g_hintAppState[];

struct WpQuadItem {
	WpModelPose *m_pose;
	WpQuadSkeleton *m_skeleton;
	uint8_t m_subState[0x38];
	void *m_bufA;
	void *m_bufB;
	float m_matrix[12];
	WpQuadAnimChannel *m_animChannel;
	sce::Vectormath::Simd::Aos::Vector4 m_translation;

	WpQuadItem(WpModelPose *pose, WpQuadSkeleton *skeleton);
	~WpQuadItem()
	{
		WpModelPose::release(m_pose);
		m_pose = NULL;
		wpFreeOwnedPtrA(&m_bufA);
		wpFreeOwnedPtrB(&m_bufB);
	}
};

WpQuadItem::WpQuadItem(WpModelPose *pose, WpQuadSkeleton *skeleton)
	: m_pose(pose)
	, m_skeleton(skeleton)
	, m_bufA(NULL)
	, m_bufB(NULL)
	, m_animChannel(NULL)
	, m_translation(0.0f, 0.0f, 0.0f, 0.0f)
{
	memset(m_subState, 0, sizeof(m_subState));
	memset(m_matrix, 0, sizeof(m_matrix));
	ShHeap *heap = reinterpret_cast<ShHeap *>(
		reinterpret_cast<unsigned char *>(&g_charaHeapManager) + 0x14C);
	m_bufA = heap->allocateAligned(0x10u, 0x10000u);
	wpCharaMotInitData(m_subState, m_bufA, 0x10000u,
			   reinterpret_cast<const CharaMotDataHeader *>(m_skeleton), 0u);
	unsigned int bufBSize = ((static_cast<unsigned int>(m_skeleton->m_matrixCount) + 3u) >> 2) << 8;
	m_bufB = heap->allocateAligned(0x10u, bufBSize);
	m_matrix[0] = 0.0f;
	m_matrix[1] = 0.0f;
	m_matrix[2] = 0.0f;
	m_matrix[3] = 1.0f;
	m_matrix[4] = 0.0f;
	m_matrix[5] = 0.0f;
	m_matrix[6] = 0.0f;
	m_matrix[7] = 1.0f;
	m_matrix[8] = 1.0f;
	m_matrix[9] = 1.0f;
	m_matrix[10] = 0.0f;
}

struct WpQuadDrawState {
	RenderSystem *m_renderSystem;
	void *m_target;
	WpCharaUvOffsetParam *m_uvOffset;
	WpShaderParams m_shaderParams;
	sce::Vectormath::Simd::Aos::Vector4 m_viewSize;
	std::vector<WpQuadItem *> m_items;
	float m_time;
	float m_duration;
	uint8_t m_finished;

	WpQuadDrawState(RenderSystem *renderSystem, void *target);
	~WpQuadDrawState();
	void addModel(const char *modelName, const char *animName);
	void update(float dt);
	void render(GxmCmdBuffer *buffer);
};

WpQuadDrawState::WpQuadDrawState(RenderSystem *renderSystem, void *target)
	: m_renderSystem(renderSystem)
	, m_target(target)
	, m_uvOffset(NULL)
	, m_shaderParams()
{
	m_viewSize = sce::Vectormath::Simd::Aos::Vector4(960.0f, 544.0f, 720.0f, 240.0f);
	m_time = 0.0f;
	m_duration = 0.0f;
	m_finished = 0;
}

WpQuadDrawState::~WpQuadDrawState()
{
	delete m_uvOffset;
	m_uvOffset = NULL;
	for (std::vector<WpQuadItem *>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
		m_renderSystem->remove_gauge((*it)->m_pose);
		delete *it;
	}
	m_items.clear();
}

/* 0x810598b8 */
__attribute__((noinline))
void WpQuadDrawState::addModel(const char *modelName, const char *animName)
{
	WpModelDefineList *defs = static_cast<WpModelDefineList *>(m_target);
	WpQuadSkeleton *skeleton = reinterpret_cast<WpQuadSkeleton *>(
		wpCharaFindSkeleton(defs, modelName));
	if (skeleton == NULL)
		return;
	WpModelPose *pose = wpCreateNamedModelPose(defs, modelName);
	if (pose == NULL)
		return;
	pose->m_renderData = reinterpret_cast<WpLightDesc *>(&m_shaderParams);
	WpQuadItem *item = new WpQuadItem(pose, skeleton);
	if (item == NULL)
		return;
	m_items.push_back(item);
	m_renderSystem->add_gauge(item->m_pose);
	WpQuadAnimChannel *anim = static_cast<WpQuadAnimChannel *>(
		wpCharaFindAnimation(defs, animName));
	item->m_animChannel = anim;
	if (anim != NULL)
		m_duration = (anim->m_duration > m_duration) ? anim->m_duration : m_duration;
}

/* 0x8105a550 */
__attribute__((noinline))
WpQuadDrawState *wpCharaCreateQuadDrawState(RenderSystem *renderSystem, void *target, int kind)
{
	int themeVal = *reinterpret_cast<const int *>(g_hintAppState + 0xC0);
	WpQuadDrawState *state = new WpQuadDrawState(renderSystem, target);
	switch (kind) {
	case 0:  state->addModel("md001_start_tap", "mm001_start_tap"); break;
	case 1:  state->addModel("md011_clear_tap", "mm011_clear_tap"); break;
	case 2:  state->addModel("md001_start_backtouch", "mm001_start_backtouch"); break;
	case 3:  state->addModel("md011_clear_backtouch", "mm011_clear_backtouch"); break;
	case 4:  state->addModel("md001_start_flick", "mm001_start_flick"); break;
	case 5:  state->addModel("md011_clear_flick", "mm011_clear_flick"); break;
	case 6:  state->addModel("md001_start_puzzle", "mm001_start_puzzle"); break;
	case 7:  state->addModel("md011_clear_puzzle", "mm011_clear_puzzle"); break;
	case 8:  state->addModel("md001_start_survivor", "mm001_start_survivor"); break;
	case 9:  state->addModel("md011_clear_survivor", "mm011_clear_survivor"); break;
	case 10: state->addModel("md020_survival_help", "mm020_survival_help_a"); break;
	case 11: state->addModel("md020_survival_help", "mm020_survival_help_b"); break;
	default: break;
	}
	WpCharaUvOffsetParam *uv = state->m_uvOffset;
	if (uv == NULL) {
		uv = new WpCharaUvOffsetParam();
		state->m_uvOffset = uv;
	}
	uv->m_u = static_cast<float>(themeVal) * 0.2f;
	uv->m_v = 0.0f;
	uv->m_speedU = 0.0f;
	uv->m_speedV = 0.0f;
	uv->m_filterUvScroll = 1;
	if (kind == 10 || kind == 11) {
		state->m_viewSize = sce::Vectormath::Simd::Aos::Vector4(960.0f, 544.0f, 960.0f, 544.0f);
	}
	return state;
}

extern void wpCharaEvalSkinMatrices(void *blendBuf, unsigned int poseFirst, float *outMatrices,
				    unsigned short *boneParents, int boneCount);
extern void wpCharaAnimEval(void *channelPtr, void *posePtr, void *poseOut, float time);

void WpQuadDrawState::update(float dt)
{
	WpCharaUvOffsetParam *uv = m_uvOffset;
	if (uv != NULL) {
		uv->m_u = fmodf(uv->m_u + uv->m_speedU * dt, 1.0f);
		uv->m_v = fmodf(uv->m_v + uv->m_speedV * dt, 1.0f);
	}
	float curTime = m_time;
	for (std::vector<WpQuadItem *>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		WpQuadItem *item = *it;
		if (item->m_animChannel != NULL) {
			wpCharaSubBegin(item->m_subState, 1);
			CharaSubTrackBounds bounds;
			wpCharaSubGetState(item->m_subState, &bounds, 0);
			float t = fminf(curTime, item->m_animChannel->m_duration);
			wpCharaAnimEval(item->m_animChannel, item->m_skeleton, &bounds, t);
			wpCharaEvalSkinMatrices(item->m_bufB, bounds.m_baseOffset, item->m_matrix,
						item->m_skeleton->m_boneParents,
						item->m_skeleton->m_boneCount);
			wpCharaSubEnd(item->m_subState, 1);
			curTime = m_time;
		}
	}
	m_finished = (curTime == m_duration) ? 1 : 0;
	m_time = fminf(m_duration, curTime + dt);
}

__attribute__((noinline)) void WpQuadDrawState::render(GxmCmdBuffer *buffer)
{
	if (m_uvOffset != NULL) {
		for (std::vector<WpQuadItem *>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			wpCharaMaterialSetUvOffset(m_uvOffset, buffer, (*it)->m_pose);
		}
	}
	void *rawHalfSize = NULL;
	if (wpAllocCmdData(&buffer->m_third, 16u, 15u, &rawHalfSize)) {
		sce::Vectormath::Simd::Aos::Vector4 *halfSize =
			static_cast<sce::Vectormath::Simd::Aos::Vector4 *>(rawHalfSize);
		*halfSize = m_viewSize * 0.5f;
	}
	m_shaderParams.setFragmentScalar(5u,
					 static_cast<unsigned int>(reinterpret_cast<uintptr_t>(rawHalfSize)),
					 16u);
	for (std::vector<WpQuadItem *>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		WpQuadItem *item = *it;
		sce::Vectormath::Simd::Aos::Matrix4 world =
			sce::Vectormath::Simd::Aos::Matrix4::identity();
		world.setCol3(sce::Vectormath::Simd::Aos::Vector4(
			item->m_translation.getX(),
			item->m_translation.getY(),
			item->m_translation.getZ(),
			1.0f));
		*reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>(item->m_pose) = world;
		wpModelPoseApplyWorldMatrices(item->m_pose, NULL);
	}
}

/* ------------------------------------------------------------------------- */
/* Ortho screen camera & soft-shadow caustic LUT helpers                     */
/* ------------------------------------------------------------------------- */

/* 0x81052518 */
void wpCharaInitOrthoCamera(uint8_t *cam)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 *rows = reinterpret_cast<Vector4 *>(cam);
	rows[0].setY(0.0f);
	rows[0].setZ(0.0f);
	rows[0].setW(0.0f);
	rows[1].setY(0.0f);
	rows[1].setZ(0.0f);
	rows[1].setW(0.0f);
	rows[2].setY(0.0f);
	rows[2].setZ(0.0f);
	rows[2].setW(0.0f);
	rows[3].setY(0.0f);
	rows[3].setZ(0.0f);
	rows[3].setW(0.0f);
	rows[4].setY(0.0f);
	rows[4].setZ(0.0f);
	rows[4].setW(0.0f);
	*reinterpret_cast<Matrix4 *>(cam + 0x1D0) =
		Matrix4::orthographic(-480.0f, 480.0f, -272.0f, 272.0f, -1000.0f, 10000.0f);
}

struct WpCausticRay {
	float m_slope;
	float m_intercept;
	float m_transmittance;
	float m_weight;
};

static float s_causticLutAccum[64][64];

/* 0x8104b4c0 */
void wpCharaCalcCausticRays(unsigned int count, std::vector<WpCausticRay> *outRays,
			    float ior, float radius, float thickness)
{
	outRays->resize(count);
	if (count == 0u)
		return;
	float invCount = 1.0f / static_cast<float>(count - 1u);
	float f0Outer = ((1.0f - ior) / (ior + 1.0f)) * ((1.0f - ior) / (ior + 1.0f));
	float f0Inner = ((ior - 1.0f) / (ior + 1.0f)) * ((ior - 1.0f) / (ior + 1.0f));

	for (unsigned int i = 0u; i < count; ++i) {
		float u = static_cast<float>(i) * invCount;
		float theta = asinf(u);
		float phi = asinf(u / ior);
		float devAngle = 2.0f * (phi - theta);
		float slope = tanf(devAngle);
		float exitY = sinf(2.0f * phi - theta);
		float exitX = cosf(2.0f * phi - theta);
		float rOuter = f0Outer + (1.0f - f0Outer) * powf(1.0f - cosf(theta), 5.0f);
		float rInner = f0Inner + (1.0f - f0Inner) * powf(1.0f - cosf(phi), 5.0f);

		WpCausticRay &ray = (*outRays)[i];
		ray.m_slope = slope;
		ray.m_intercept = exitY - slope * exitX;
		ray.m_transmittance = (1.0f - rOuter) * (1.0f - rInner);
		ray.m_weight = powf(radius, 2.0f * thickness * cosf(phi));
	}
}

/* 0x8104bb5c */
void wpCharaBuildCausticLut(uint8_t *dstTex, float heightScale, float span,
			    float energyScale)
{
	std::vector<WpCausticRay> rays;
	wpCharaCalcCausticRays(64u, &rays, 1.52f, 0.58f, 1.0f);
	memset(s_causticLutAccum, 0, sizeof(s_causticLutAccum));

	const float invMax = 1.0f / 63.0f;
	const float scale = 64.0f / energyScale;
	const float norm = 255.0f / energyScale;

	for (unsigned int h = 0u; h < 64u; ++h) {
		float planeZ = (heightScale * static_cast<float>(h)) * invMax + 1.0f;
		for (unsigned int r = 0u; r < 63u; ++r) {
			const WpCausticRay &rayA = rays[r];
			const WpCausticRay &rayB = rays[r + 1u];
			float xA = rayA.m_intercept + rayA.m_slope * planeZ;
			float xB = rayB.m_intercept + rayB.m_slope * planeZ;
			float radius0 = static_cast<float>(r) * invMax;
			float radius1 = static_cast<float>(r + 1u) * invMax;
			float weight = ((rayA.m_weight + rayB.m_weight) * 0.5f) *
				       ((rayA.m_transmittance + rayB.m_transmittance) * 0.5f);
			float ringArea = weight * ((radius1 * radius1 - radius0 * radius0) * 3.1415927f);
			(void)span;

			if (xA * xB < 0.0f) {
				float denom = (xB * xB + xA * xA) * 3.1415927f;
				if (denom > 0.0f) {
					float contrib = ringArea / denom;
					int hiA = static_cast<int>(fabsf(xA) * scale);
					int hiB = static_cast<int>(fabsf(xB) * scale);
					if (hiA > 63)
						hiA = 63;
					if (hiB > 63)
						hiB = 63;
					for (int x = 0; x <= hiA; ++x)
						s_causticLutAccum[h][x] += contrib;
					for (int x = 0; x <= hiB; ++x)
						s_causticLutAccum[h][x] += contrib;
				}
			} else {
				float lo = fminf(fabsf(xA), fabsf(xB));
				float hi = fmaxf(fabsf(xA), fabsf(xB));
				float denom = (hi * hi - lo * lo) * 3.1415927f;
				if (denom > 0.0f) {
					float contrib = ringArea / denom;
					int iLo = static_cast<int>(lo * scale);
					int iHi = static_cast<int>(hi * scale);
					if (iLo < 63) {
						if (iHi > 63)
							iHi = 63;
						for (int x = iLo; x <= iHi; ++x)
							s_causticLutAccum[h][x] += contrib;
					}
				}
			}
		}
	}

	for (unsigned int y = 0u; y < 64u; ++y) {
		for (unsigned int x = 0u; x < 64u; ++x) {
			float v = s_causticLutAccum[x][y] * norm - 7.0f;
			v = fminf(v, 255.0f);
			v = fmaxf(v, 0.0f);
			dstTex[y * 64u + x] = static_cast<uint8_t>(static_cast<int>(v));
		}
	}
}

/* 0x81056a58 */
WpLutTexture *wpCharaCreateStageEffect()
{
	void *mem = g_wpHeaps[1].mHeap.allocateAligned(16u, 4096u);
	wpCharaBuildCausticLut(static_cast<uint8_t *>(mem), 4.0f, 1.5f, 1.5f);
	WpLutTexture *tex = new WpLutTexture();
	if (tex != NULL)
		wpInitLutTexture(tex, mem, 64u);
	return tex;
}

extern void wpShaderScalarSet(std::vector<WpShaderScalar> &vec,
			      unsigned int stage, unsigned int reg,
			      unsigned int addr, unsigned int size);

/* 0x81056afe */
int wpCharaSetupCausticShadow(GxmCmdBuffer *cmd,
			      sce::Vectormath::Simd::Aos::Matrix4 *outWorld,
			      WpShaderParams *params,
			      const sce::Vectormath::Simd::Aos::Vector4 *targetPos,
			      const sce::Vectormath::Simd::Aos::Vector4 *lightPos,
			      const sce::Vectormath::Simd::Aos::Vector4 *lightColor,
			      float height, float radius, float scale, float planeY,
			      unsigned int tintRgb)
{
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 delta = *targetPos - *lightPos;
	delta.setW(0.0f);
	float lenSq = delta.getX() * delta.getX() + delta.getY() * delta.getY() +
		      delta.getZ() * delta.getZ();
	float dist = (lenSq > 0.0f) ? sqrtf(lenSq) : 0.0f;
	float tPlane = height / (radius + height);
	float invDist = 1.0f / ((dist > 0.0f) ? dist : 1.0f);
	Vector4 dir = delta * invDist;
	dir.setW(0.0f);

	Vector4 *vsUniform = static_cast<Vector4 *>(cmd->m_second.allocAligned(48u, 16u));
	vsUniform[0] = *lightColor;
	Vector4 mid = *lightPos + delta * tPlane;
	mid.setW(planeY);
	vsUniform[1] = mid;
	vsUniform[2] = dir;
	params->setVertexScalar(6u,
				static_cast<unsigned int>(reinterpret_cast<uintptr_t>(vsUniform)), 48u);

	Vector4 *fsUniform = static_cast<Vector4 *>(cmd->m_third.allocAligned(64u, 16u));
	fsUniform[0] = dir;
	fsUniform[1] = Vector4(dist, dist / height, 255.0f, 0.0f);
	fsUniform[2] = Vector4(1.0f / (radius * 4.0f), 1.0f / (radius * 1.5f),
			       radius / height, -0.25f);
	fsUniform[3] = Vector4(static_cast<float>(tintRgb & 0xFFu),
			       static_cast<float>((tintRgb >> 8) & 0xFFu),
			       static_cast<float>((tintRgb >> 16) & 0xFFu),
			       255.0f) * (1.0f / 255.0f);
	params->setFragmentScalar(5u,
				  static_cast<unsigned int>(reinterpret_cast<uintptr_t>(fsUniform)), 64u);

	*outWorld = Matrix4::identity();
	outWorld->setCol0(Vector4(scale, 0.0f, 0.0f, 0.0f));
	outWorld->setCol1(Vector4(0.0f, scale, 0.0f, 0.0f));
	outWorld->setCol2(Vector4(0.0f, 0.0f, scale, 0.0f));
	outWorld->setCol3(Vector4(targetPos->getX(), targetPos->getY(), targetPos->getZ(), 1.0f));
	return 0;
}

/* 0x81056e10 */
void wpCharaSetupStarCaustic(GxmCmdBuffer *cmd, WpShaderParams *params,
			     const sce::Vectormath::Simd::Aos::Vector4 *planeColor,
			     const sce::Vectormath::Simd::Aos::Vector4 *targetPos,
			     const sce::Vectormath::Simd::Aos::Vector4 *lightPos,
			     float height, float radius, float falloff,
			     const sce::Vectormath::Simd::Aos::Matrix4 *projMat,
			     const sce::Vectormath::Simd::Aos::Vector4 *tintVec)
{
	using namespace sce::Vectormath::Simd::Aos;
	float tPlane = radius / (radius + height);
	Vector4 mid = *lightPos + (*targetPos - *lightPos) * tPlane;
	mid.setW(0.5f);

	Vector4 *vsUniform = static_cast<Vector4 *>(cmd->m_third.allocAligned(80u, 16u));
	vsUniform[0] = *planeColor;
	vsUniform[1] = mid;
	vsUniform[2] = Vector4((radius * 0.0234375f) / falloff, 0.0f, 0.0f, 0.0f);
	params->setVertexScalar(6u,
				static_cast<unsigned int>(reinterpret_cast<uintptr_t>(vsUniform)), 48u);

	uint8_t *fsUniform = static_cast<uint8_t *>(cmd->m_third.allocAligned(80u, 16u));
	*reinterpret_cast<Matrix4 *>(fsUniform) = *projMat;
	*reinterpret_cast<Vector4 *>(fsUniform + 64) = *tintVec;
	params->setFragmentScalar(5u,
				  static_cast<unsigned int>(reinterpret_cast<uintptr_t>(fsUniform)), 80u);
}
