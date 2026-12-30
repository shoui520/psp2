/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): camera preview widget (camera_view).
 */
#include "panorama_camera_view.h"

#include <std/math.h>
#include <string.h>
#include <graphics/color.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/matrix.h>
#include <std/memory>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include "panorama_basic_obj.h"
#include "panorama_stitch_imports.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

const char CameraViewWidget::m_widget_type[] = "camera_view";

static const uint32_t kCameraPhotoObjCount = 42;
static const float kFovYRad = 1.2985251f;
static const float kAspectRatio = 1.7647059f;
static const float kZNear = 0.1f;
static const float kZFar = 100.0f;
static const float kQuadAngle = 1.0925761f;
static const float kQuadAspect = 4.0f / 3.0f;
static const float kHalfPiLimit = 1.5707964f;
static const float kHalfPiClamp = 1.5697963f;

const char *CameraViewWidget::WidgetType()
{
	return m_widget_type;
}

CameraViewWidget::CameraViewWidget(Widget *parent, CreateParam *param)
	: Plane(parent, param),
	  m_callback(NULL),
	  m_userdata(NULL),
	  m_cameraReady(0),
	  m_liveObj(new BasicObj(DrawStyle(0x31))),
	  m_drawLivePreview(true),
	  m_mode(MODE_IDLE),
	  m_eulerOffset(0.0f, 0.0f, 0.0f)
{
	for (uint32_t i = 0; i < kCameraPhotoObjCount; i++)
		m_photoObjs.push_back(new BasicObj(DrawStyle(0x31)));
}

CameraViewWidget::~CameraViewWidget()
{
}

bool CameraViewWidget::IsInherit(const char *type) const
{
	if (m_widget_type == type)
		return true;
	return Plane::IsInherit(type);
}

char *CameraViewWidget::GetTypeName() const
{
	return (char *)m_widget_type;
}

void CameraViewWidget::DestroyWidget()
{
	m_callback = NULL;
	m_userdata = NULL;
	if (m_liveObj != NULL) {
		delete m_liveObj;
		m_liveObj = NULL;
	}
	for (uint32_t i = 0; i < kCameraPhotoObjCount; i++) {
		if (m_photoObjs[i] != NULL)
			delete m_photoObjs[i];
	}
	m_photoObjs.clear();
	Widget::DestroyWidget();
}

void CameraViewWidget::SetCallback(CameraViewCallback cb, void *userdata)
{
	m_callback = cb;
	m_userdata = userdata;
}

void CameraViewWidget::SetDrawLivePreview(bool draw)
{
	m_drawLivePreview = draw;
}

void CameraViewWidget::SetMode(int mode)
{
	m_mode = mode;
}

void CameraViewWidget::SetEulerOffset(const math::v3 &offset)
{
	m_eulerOffset = offset;
}

math::v3 CameraViewWidget::GetEulerOffset() const
{
	return m_eulerOffset;
}

void CameraViewWidget::ResetEulerOffset()
{
	int ret = -1;
	m_eulerOffset = math::v3(0.0f, 0.0f, 0.0f);
	StitchEulerOffset offset(0.0f, 0.0f, 0.0f);
	SceStitcherCoreAdapter_8A15829F(&ret, &offset);
}

void CameraViewWidget::Update()
{
	int ret = 0;
	ScePafGraphics_E7B32741(arl::Gl());
	SceStitcherCoreAdapter_9C24AB83(&ret);
	SceStitchAdapter_17FE8653(&ret);

	if (m_mode == MODE_DELETING) {
		StitchStatusOut status;
		memset(&status, 0, sizeof(status));
		SceStitchAdapter_8552C241(&ret, &status);
		if (ret == 0 && status.m_isFinished) {
			if (m_callback != NULL)
				m_callback(m_userdata, EVENT_DELETE_FINISHED, 0);
			m_mode = MODE_CAPTURING;
		}
	}

	if (m_mode == MODE_CAPTURING) {
		int readyRet = 0;
		bool isReady = false;
		SceStitcherCoreAdapter_88C5F67B(&readyRet, &isReady);
		if (isReady && m_callback != NULL)
			m_callback(m_userdata, EVENT_READY_TO_CAPTURE, 0);
	}

	void *buf = NULL;
	int w = 0;
	int h = 0;
	SceStitcherCoreAdapter_7FAEBC6B(&ret, &buf, &w, &h);
	if (ret == 0 && m_cameraReady != 1) {
		m_cameraReady = 1;
		if (m_callback != NULL)
			m_callback(m_userdata, EVENT_CAMERA_READY, 0);
	}

	if (m_mode == MODE_STITCHING) {
		StitchStatusOut status;
		memset(&status, 0, sizeof(status));
		SceStitchAdapter_8552C241(&ret, &status);
		if (ret == 0) {
			if (status.m_isFinished) {
				m_mode = MODE_IDLE;
				if (status.m_progress == 100) {
					if (m_callback != NULL)
						m_callback(m_userdata, EVENT_STITCH_FINISHED, 0);
				} else if (status.m_progress < 0 && m_callback != NULL) {
					m_callback(m_userdata, EVENT_STITCH_FINISHED, -1);
				}
			} else if (m_callback != NULL) {
				m_callback(m_userdata, EVENT_STITCH_PROGRESS, status.m_progress);
			}
		}
	}

	Plane::Update();
}

int32_t CameraViewWidget::OnDraw(DrawInfo &info)
{
	int ret = 0;
	int photoCount = 0;
	SceStitcherCoreAdapter_19FC4CE6(&ret, &photoCount);

	for (int i = 0; i < photoCount; i++) {
		if (m_mode == MODE_STITCHING) {
			if (m_eulerOffset.extract_x() > 0.0f) {
				if (m_eulerOffset.extract_x() > kHalfPiLimit)
					m_eulerOffset.set_x(kHalfPiClamp);
			} else if (m_eulerOffset.extract_x() < -kHalfPiLimit) {
				m_eulerOffset.set_x(-kHalfPiClamp);
			}
			StitchEulerOffset offset(
				m_eulerOffset.extract_x(), m_eulerOffset.extract_y(), m_eulerOffset.extract_z());
			SceStitcherCoreAdapter_8A15829F(&ret, &offset);
		}

		StitchPhotoRenderInfo renderInfo;
		memset(&renderInfo, 0, sizeof(renderInfo));
		SceStitcherCoreAdapter_450EB218(&ret, i, &renderInfo);

		intrusive_ptr<Surface> surf(new Surface(
			renderInfo.m_width, renderInfo.m_height,
			ImageMode_RGBA8888, ImageOrder_Linear, 1,
			renderInfo.m_imageBase, 0, 1, false));
		surf->SetWrapS(CLAMP);
		surf->SetWrapT(CLAMP);

		m_color_alpha = 1.0f;
		m_color = 0xffffffffu;

		math::matrix mvp;
		memcpy(&mvp, renderInfo.m_mvp, sizeof(mvp));

		BasicObj *obj = m_photoObjs[i];
		obj->SetSize(math::v3((float)renderInfo.m_width, (float)renderInfo.m_height, 0.0f));
		obj->SetSurface(surf, 0);
		obj->OnDraw(mvp, m_color, m_color_alpha, info);
	}

	if (m_drawLivePreview) {
		float halfH = sce_paf_tanf(kFovYRad * 0.5f) * kZNear;
		float halfW = halfH * kAspectRatio;
		math::matrix proj = math::matrix::Frustum(
			-halfW, halfW, -halfH, halfH, kZNear, kZFar);
		float scaleX = sce_paf_sinf(kQuadAngle) * kQuadAspect;
		float scaleY = sce_paf_sinf(kQuadAngle);
		static math::matrix s_liveMvp;
		math::matrix model(
			sce::Vectormath::Simd::Aos::Matrix4::translation(
				sce::Vectormath::Simd::Aos::Vector3(0.0f, 0.0f, -1.0f)) *
			sce::Vectormath::Simd::Aos::Matrix4::scale(
				sce::Vectormath::Simd::Aos::Vector3(scaleX, scaleY, 1.0f)));
		s_liveMvp = proj * model;

		void *buf = NULL;
		int w = 0;
		int h = 0;
		SceStitcherCoreAdapter_7FAEBC6B(&ret, &buf, &w, &h);

		intrusive_ptr<Surface> surf(new Surface(
			w, h, ImageMode_RGBA8888, ImageOrder_Linear, 1, buf, 0, 1, false));

		m_color_alpha = 0.75f;
		m_color = 0xffffffffu;

		m_liveObj->SetSize(math::v3((float)w, (float)h, 0.0f));
		m_liveObj->SetSurface(surf, 0);
		m_liveObj->OnDraw(s_liveMvp, m_color, m_color_alpha, info);
	}
	return 0;
}
