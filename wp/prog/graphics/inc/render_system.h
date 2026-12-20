#pragma once

#include <vector>
#include <vectormath/cpp/vectormath_aos.h>

#include "model_resources.h"
#include "wp_font.h"

class ColorDisplayBuffersPsp2;
struct GxmCmdBuffer;
class RenderLightSystem;
class WpRenderQueue;
class WpRenderTarget;

struct WpRenderView {
	void setOrtho(int width, int height, float size,
		      const sce::Vectormath::Simd::Aos::Vector4 *param);
	sce::Vectormath::Simd::Aos::Matrix4 getViewProjection() const;
	sce::Vectormath::Simd::Aos::Matrix4
	getLookAtViewProjection(sce::Vectormath::Simd::Aos::Point3 target,
				sce::Vectormath::Simd::Aos::Vector3 up) const;
	void setLookAt(sce::Vectormath::Simd::Aos::Point3 eye,
		       sce::Vectormath::Simd::Aos::Point3 target);

	int m_width;
	int m_height;
	sce::Vectormath::Simd::Aos::Matrix4 m_view;
	sce::Vectormath::Simd::Aos::Matrix4 m_proj;
	sce::Vectormath::Simd::Aos::Point3 m_eye;
	int m_isOrtho;
	sce::Vectormath::Simd::Aos::Vector4 m_param;
	float m_orthoSize;
};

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

	void uploadPosePalettes(GxmCmdBuffer *buffer);
	void renderObjects(GxmCmdBuffer *buffer, WpRenderQueue *queue);
	void renderObjectsAlt(GxmCmdBuffer *buffer, WpRenderQueue *queue);
	void renderGauges(GxmCmdBuffer *buffer, WpRenderQueue *queue);
	void renderBgGauges(GxmCmdBuffer *buffer, WpRenderQueue *queue);
	void renderViews(ColorDisplayBuffersPsp2 *display, WpRenderQueue *queue,
			 WpRenderTarget *target);
	static void collectDrawList(WpRenderQueue *queue,
				    std::vector<WpModelPose *> &list,
				    const sce::Vectormath::Simd::Aos::Matrix4 &proj,
				    const sce::Vectormath::Simd::Aos::Matrix4 &view,
				    unsigned int variant);

private:
	std::vector<WpModelPose *> m_shadowcasts;
	std::vector<WpModelPose *> m_objects;
	std::vector<WpModelPose *> m_gauges;
	std::vector<WpModelPose *> m_bgGauges;
	std::vector<WpRenderView *> m_views;
	uint8_t m_cameraState[0xC0];
	sce::Vectormath::Simd::Aos::Matrix4 m_proj;
	uint8_t m_projPad[0x30];
	sce::Vectormath::Simd::Aos::Vector4 m_lightColor;
	sce::Vectormath::Simd::Aos::Matrix4 m_view;
	sce::Vectormath::Simd::Aos::Matrix4 m_ortho;
	sce::Vectormath::Simd::Aos::Vector4 m_param;
};

void wpRenderFullscreenClearQuad(GxmCmdBuffer *buffer);
void wpRenderFadeQuad(GxmCmdBuffer *buffer, float alpha, unsigned char isInset);

struct WpLutTexture {
	void *m_data;
	unsigned int m_size;
	SceGxmTexture m_texture;
};

WpLutTexture *wpCreateShadowLutTexture(float minVal);
void wpDrawTexturedQuad2D(SceGxmTexture *const *texPtr, GxmCmdBuffer *buffer, uint32_t color,
			  float x, float y, float w, float h);
void wpDrawTexturedQuadClipped2D(SceGxmTexture *const *texPtr, GxmCmdBuffer *buffer,
				 uint32_t color, float x, float y, float w, float h,
				 float clipLeft, float clipRight,
				 float clipTop, float clipBottom);
void wpDrawRect2D(void *unused, GxmCmdBuffer *buffer, uint32_t color,
		  float x, float y, float w, float h);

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
