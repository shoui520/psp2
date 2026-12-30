/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): main panorama capture & preview page.
 */
#include "panorama_camera_page.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <common/main_thread_call_list.h>
#include <framework.h>
#include <graphics/color.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/pad.h>
#include <inputdevice/touchscreen.h>
#include <kernel/iofilemgr.h>
#include <std/math.h>
#include <std/stdio.h>
#include <std/string.h>
#include <math/using_vectormath/matrix.h>
#include <math/using_vectormath/quaternion.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v3.h>
#include <math/using_vectormath/v4.h>
#include <std/memory>
#include <std/string>
#include <timer/timer.h>
#include <widget/core/environment.h>
#include <widget/w_button_base.h>
#include <widget/w_image_button.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <vsh/app/common/src/locale_format/locale_format.h>
#include <vsh/app/kids_app/shell_util.h>
#include <vsh/app/shell/shell_text_util.h>
#include <vsh/cdlg/src/cameraimport_dialog/src/camera_core.h>
#include <vsh/cdlg/src/cameraimport_dialog/src/motion_listener.h>
#include <vsh/paf/src/graphics/arl/gxm/gxm_arl_frontend.h>
#include "panorama_camera_view.h"
#include "panorama_db_manager.h"
#include "panorama_photo_loader.h"
#include "panorama_guide_arrow_view.h"
#include "panorama_guide_view.h"
#include "panorama_indicator_view.h"
#include "panorama_job_queue.h"
#include "panorama_screen_orientation.h"
#include "panorama_shutter_sound.h"
#include "panorama_sphere_map.h"
#include "panorama_stitch_imports.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

extern "C" int ScePhotoExport_F4E0F7FF(void);

/* RCO widget / resource hashes from panorama-w4/w5/w67/w89 */
#define RCO_PLANE_CAMERA_BODY			0xFDE92FD8u
#define RCO_PLANE_CAMERA_SHUTTER		0xC75194E6u
#define RCO_TEXT_COUNTER			0x29747352u
#define RCO_PLANE_INDICATOR_FRAME		0xF4B1A4C8u
#define RCO_BTN_SHUTTER				0x37F3BDF6u
#define RCO_BTN_MODE				0x7DE67BD0u
#define RCO_BTN_DONE				0x498D2811u
#define RCO_BTN_CANCEL_STITCH			0x128D95CEu
#define RCO_BTN_CLOSE_PREVIEW			0x39A69E07u
#define RCO_BTN_CANCEL_DIALOG			0x1E19CD8Au
#define RCO_BTN_LOCATION			0x9118E657u
#define RCO_BTN_MENU_CLOSE			0x5C8A2426u
#define RCO_BTN_PHOTO				0x57ABEC0Bu
#define RCO_WIDGET_GROUP_1			0xDA7FCB97u
#define RCO_TEXT_ALIGN_PRESS_R			0x9A50C5EAu
#define RCO_TEXT_ALIGN_FRAME			0x1D1E788Du
#define RCO_TEXT_PRESS_R			0xFE4C396Au
#define RCO_TEXT_OVERLAP_PRESS_R		0xCA2994EEu
#define RCO_TEXT_BAD_ORIENTATION		0xF00AE54Eu
#define RCO_WIDGET_GROUP_7			0x9F6C1DA6u
#define RCO_PLANE_MODE_MENU			0x4C2285B1u
#define RCO_TITLE_BAR				0xD20D44D7u
#define RCO_MAIN_PAGE_TITLE_TEXT		0x857FDA14u
#define RCO_HEADER_BAR				0x9F213C4Cu
#define RCO_MAIN_PAGE_BUTTON_CLOSE		0x8211F03Fu
#define RCO_MENU_ITEM_HORIZONTAL		0xC5AD221Bu
#define RCO_MENU_ITEM_VERTICAL			0xCE3E18B6u
#define RCO_MENU_ITEM_TALL_WIDE			0xE5A24D5Fu
#define RCO_MENU_ITEM_OMNI			0x94206BB0u
#define RCO_MENU_ITEM_FREEFORM			0x68064BDDu
#define RCO_MENU_ITEM_LABEL			0x0E3367EDu
#define RCO_MENU_ITEM_ICON			0xA48C28A3u
#define RCO_MENU_ITEM_CHECK			0xA7369B58u
#define RCO_MENU_ITEM_HINT			0xF0D5FAB6u
#define RCO_PROGRESS_BAR			0xE29AB4BAu
#define RCO_PROGRESS_ROOT			0xDD385E3Cu

#define RCO_TEX_COMMON_CHECK_MARK		0x7897906Du
#define RCO_TEX_NONE				0x713102ECu
#define RCO_TEX_SHUTTER_FREEFORM		0x009056EFu
#define RCO_TEX_MODE_HORIZONTAL			0x5BF0042Cu
#define RCO_TEX_MODE_VERTICAL			0x27202AA3u
#define RCO_TEX_MODE_TALL_WIDE			0x633BAA93u
#define RCO_TEX_MODE_OMNI			0xC4A1F2D7u
#define RCO_TEX_MODE_FREEFORM			0xD059DF00u
#define RCO_TEX_ICON_HORIZONTAL			0xDF0C00FBu
#define RCO_TEX_ICON_VERTICAL			0x5B6C6A00u
#define RCO_TEX_ICON_TALL_WIDE			0x94B6CDFBu
#define RCO_TEX_ICON_OMNI			0xDCAA9737u
#define RCO_TEX_ICON_FREEFORM			0xF8ACEDDEu
#define RCO_TEX_HINT_HORIZONTAL			0x9064092Du
#define RCO_TEX_HINT_VERTICAL			0xD7343102u
#define RCO_TEX_HINT_TALL_WIDE			0x2E6CD453u
#define RCO_TEX_HINT_OMNI			0x40DF3800u
#define RCO_TEX_HINT_FREEFORM			0x81141C12u

#define RCO_PLANE_LOCATION_ICON			0x9118E657u
#define RCO_TEX_LOCATION_SEARCHING		0xB021CA27u
#define RCO_TEX_LOCATION_FIXED			0x58710B3Cu

#define RCO_STR_PANORAMIC_MODES			0x10B9D3F3u
#define RCO_STR_HORIZONTAL			0xEB8DF0B6u
#define RCO_STR_VERTICAL			0xB33DE38Cu
#define RCO_STR_TALL_WIDE			0x394E64BAu
#define RCO_STR_OMNIDIRECTIONAL			0x5E0B2912u
#define RCO_STR_FREEFORM			0x667764E6u
#define RCO_STR_HORIZONTAL_INFO			0xC0F71CB4u
#define RCO_STR_VERTICAL_INFO			0x7F406F43u
#define RCO_STR_TALL_WIDE_INFO			0xEBB43374u
#define RCO_STR_OMNI_INFO			0x36E40947u
#define RCO_STR_FREEFORM_INFO			0x8453D3DCu
#define RCO_STR_WAIT				0x632B6733u
#define RCO_STR_CANCEL_CREATE			0xDB8748F7u
#define RCO_STR_MSG_MC_FULL			0xE2A2DDCCu
#define RCO_TEMPLATE_MC_FULL			0xBC9841EFu
#define RCO_WIDGET_MC_FULL			0xDDF49D47u
#define RCO_TEXT_MC_FULL			0x63236C87u
#define RCO_STR_OBTAINING_LOCATION		0x49E1FB6Du
#define RCO_STR_LOCATION_PERMISSION		0x7EBE715Au
#define RCO_STR_LOCATION_FAILED_WIFI		0x1F2B913Eu
#define RCO_STR_LOCATION_FAILED			0xA249FC93u
#define RCO_STR_CREATE_FAILED_TITLE		0x05A18DB7u
#define RCO_STR_CREATE_FAILED_BODY		0x0EA63FB7u

#define PANORAMA_SURFACE_POOL_SIZE		0x800000u
#define PANORAMA_SURFACE_POOL_ALIGN		0x400000u
#define PANORAMA_LOW_FREE_SPACE_BYTES		0x100000LL
#define PANORAMA_MAX_CAPTURE_COUNT		10000
#define PANORAMA_ERR_MAX_COUNT			((int)0xC0108A00)
#define PANORAMA_CAMERA_PAGE_PRIORITY		210

#define PANORAMA_INPUT_BLOCK_MASK \
	(FLAG_MEDIA_UNAVAILABLE | FLAG_PAGE_ACTIVE | FLAG_LOC_CONFIRM_OPEN | FLAG_LOC_NO_DATA | FLAG_LOC_ERROR_OPEN)

static const float kInvalidCoordFloat = -9999.0f;
static const double kInvalidCoordDouble = -9999.0;
static const float kTwoPi = 6.2831855f;
static const float kHalfPi = 1.5707964f;
static const float kQuarterPiNeg = -0.7853982f;
static const float kWidgetActiveAlpha = 0.02f;
static const float kZoomMin = 0.3f;
static const float kZoomMax = 1.5f;

static const IDParam &s_cameraTemplateId = IDParam(0x6DA5F642u);
static const IDParam &s_locationButtonId = IDParam(RCO_BTN_LOCATION);
static const IDParam &s_locationFixedTexId = IDParam(RCO_TEX_LOCATION_FIXED);
static const IDParam &s_locationSearchingTexId = IDParam(RCO_TEX_LOCATION_SEARCHING);

static const math::v4 s_menuOpenPos(0.0f, 0.0f, 0.0f, 0.0f);
static const math::v4 s_menuClosePos(0.0f, -540.0f, 0.0f, 0.0f);
static const math::v4 s_hintPanelColor(0.80392158f, 0.8f, 0.82352942f, 1.0f);
static const math::v4 s_hintImageColor(0.42745098f, 0.41960785f, 0.45882353f, 1.0f);
static sce::Vectormath::Simd::floatInVec s_pinchPrevDist(0.0f);
static inputdevice::touchscreen::Data s_dragPrevTouch;

struct ModeWidgetMaskEntry {
	IDParam id;
	uint32_t viewModeMask;
};

static const CommonGuiDialogPage s_hintDialogPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0xE16A2022u }
};

static const ui::Dialog::PartsList s_hintDialogParts[5] = {
	{ 5, IDParam(0x2A35777Au) },
	{ 23, IDParam(0xE1232750u) },
	{ 1, IDParam(0xD0791765u) },
	{ 8, IDParam(0xC57612A0u) },
	{ 0, IDParam() }
};

static const CommonGuiDialogButton s_hintDialogButtons[2] = {
	{ 8, 0, 1, 0x25D6D211u },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogLayout s_hintDialogLayout = {
	&s_hintDialogPage, s_hintDialogParts, s_hintDialogButtons
};

static const CommonGuiDialogPage s_errorDialogPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0x412C647Cu }
};

static const ui::Dialog::PartsList s_errorDialogParts[3] = {
	{ 12, IDParam(0x5049F5E4u) },
	{ 1, IDParam(0xD0791765u) },
	{ 0, IDParam() }
};

static const CommonGuiDialogButton s_errorDialogButtons[2] = {
	{ 12, 0x805BECA6u, 2, 0x20413274u },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogLayout s_errorDialogLayout = {
	&s_errorDialogPage, s_errorDialogParts, s_errorDialogButtons
};

struct PanoramaSaveInfo {
	virtual ~PanoramaSaveInfo()
	{
	}

	PanoramaSaveInfo() : mode(-1), ratioX(0.0f), ratioY(0.0f), startPosRatio(0.0f)
	{
	}

	int mode;
	float ratioX;
	float ratioY;
	float startPosRatio;
};

static __attribute__((always_inline)) sce::Vectormath::Simd::floatInVec
CalcTouchDistance(const inputdevice::touchscreen::Data *a,
		  const inputdevice::touchscreen::Data *b)
{
	sce::Vectormath::Simd::Aos::Vector2 first((float)a->center_orig_x,
						  (float)a->center_orig_y);
	sce::Vectormath::Simd::Aos::Vector2 second((float)b->center_orig_x,
						   (float)b->center_orig_y);
	return sce::Vectormath::Simd::Aos::length(second - first);
}

static __attribute__((always_inline)) void SetWidgetVisibleImmediate(Widget *widget, bool visible)
{
	if (widget == NULL)
		return;
	if (visible) {
		widget->Show(0xff, NULL, NULL, 0.0f);
		widget->m_focus_in_group = true;
	} else {
		widget->Hide(0xff, NULL, NULL, 0.0f);
		widget->m_focus_in_group = false;
	}
}

static __attribute__((always_inline)) void SetWidgetVisibleAnimated(Widget *widget, bool visible,
								    float durationMs)
{
	if (widget == NULL)
		return;
	paf::Timer *timer = new paf::Timer();
	if (timer != NULL)
		timer->InitTimer(durationMs, 0, 0, -1, NULL);
	if (visible)
		widget->Show(0xff, timer, NULL, 0.0f);
	else
		widget->Hide(0xff, timer, NULL, 0.0f);
}

static void ResetCaptureLocation(SpaceSensorLocationInfo *loc)
{
	loc->latitude = kInvalidCoordDouble;
	loc->longitude = kInvalidCoordDouble;
	loc->altitude = kInvalidCoordDouble;
	loc->accuracy = kInvalidCoordFloat;
	loc->speed = kInvalidCoordFloat;
	loc->bearing = kInvalidCoordFloat;
	loc->timestamp = 0;
}

static int TranslateOrientationToExif(int orientation)
{
	switch (orientation) {
	case 1:
		return 1;
	case 2:
		return 3;
	case 3:
		return 6;
	case 4:
		return 8;
	default:
		return 1;
	}
}

template <typename T>
static __attribute__((always_inline)) T *FindTypedChildByHash(DialogPage *page, uint32_t idHash)
{
	if (page->FindChild(IDParam(s_empty_name, idHash), 0) != NULL &&
	    page->FindChild(IDParam(s_empty_name, idHash), 0)->IsInherit(T::TypeName()))
		return (T *)page->FindChild(IDParam(s_empty_name, idHash), 0);
	return NULL;
}

template <typename T>
static __attribute__((always_inline)) T *FindChildAs(DialogPage *page, uint32_t idHash)
{
	/* All three IDParam temporaries live through the lookup. */
	return (page->FindChild(IDParam(s_empty_name, idHash), 0) != NULL &&
		page->FindChild(IDParam(s_empty_name, idHash), 0)->IsInherit(T::TypeName()))
		? (T *)page->FindChild(IDParam(s_empty_name, idHash), 0)
		: NULL;
}

template <typename T>
static __attribute__((always_inline)) T *GetTypedDrawObj(Widget *widget, int32_t index)
{
	return widget->GetDrawObj(index) != NULL &&
		       widget->GetDrawObj(index)->IsInherit(T::DrawObjType())
		       ? (T *)widget->GetDrawObj(index)
		       : NULL;
}

int PanoramaSettingsBinding::Load(PanoramaSettings *s)
{
	settings = s;
	if (s != NULL) {
		switch (s->GetInt("panorama_mode", 0)) {
		case 1:
			mode = 1;
			break;
		case 2:
			mode = 2;
			break;
		case 3:
			mode = 3;
			break;
		case 4:
			mode = 4;
			break;
		default:
			mode = 0;
			break;
		}
	}
	return 0;
}

int PanoramaSettingsBinding::Save()
{
	if (settings != NULL) {
		int val;
		switch (mode) {
		case 0:
			val = 0;
			break;
		case 1:
			val = 1;
			break;
		case 2:
			val = 2;
			break;
		case 3:
			val = 3;
			break;
		case 4:
			val = 4;
			break;
		default:
			val = 0;
			break;
		}
		settings->SetInt("panorama_mode", val);
		settings->SaveAsync(NULL);
	}
	return 0;
}

PanoramaCameraPage::PanoramaCameraPage(Plugin *plugin, const IDParam &id,
				       const Plugin::PageOpenParam &openParam)
	: DialogPage(plugin, id, openParam),
	  m_captureHeading(kInvalidCoordFloat),
	  m_captureOrientation(0),
	  m_flags(0),
	  m_sensorTickCounter(0),
	  m_sensorTickInterval(29),
	  m_mediaCheckCounter(0),
	  m_mediaCheckInterval(299),
	  m_uiTickCounter(0),
	  m_uiTickInterval(5),
	  m_pendingError(0),
	  m_freeSpace(-1),
	  m_motionEnabled(true),
	  m_captureMode(CAPTURE_MODE_HORIZONTAL),
	  m_viewMode(VIEW_MODE_CAPTURE),
	  m_isPortraitStitch(false),
	  m_stitchFinished(false),
	  m_cancelDialogOpen(false),
	  m_photoButton(plugin, id),
	  m_previewZoomThreshold(0.5f)
{
	ResetCaptureLocation(&m_captureLocation);
	m_settings.settings = NULL;
	m_settings.mode = 0;
	m_jobSlots.Grow(JOB_SLOT_COUNT);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
	m_flags |= FLAG_PAGE_ACTIVE;
	m_openParam.overwrite_draw_priority = PANORAMA_CAMERA_PAGE_PRIORITY;
}

PanoramaCameraPage::~PanoramaCameraPage()
{
}

int PanoramaCameraPage::SetSettings(PanoramaSettings *settings)
{
	m_settings.Load(settings);
	m_captureMode = m_settings.mode;
	m_selectedCaptureMode = m_settings.mode;
	return m_settings.Save();
}

int PanoramaCameraPage::OnCreate()
{
	AddMotionHandler(this, 0);
	AddInputHandler(this);
	m_photoButton.AddListener(this);
	m_locationEnableDialog.AddListener(this);
	m_locationWarnDialog.AddListener(this);
	m_locationRetryDialog.AddListener(this);
	m_surfacePoolMem.Alloc("ScePanoramaSurfacePool", PANORAMA_SURFACE_POOL_SIZE,
			       false, PANORAMA_SURFACE_POOL_ALIGN);
	memory::RangeAllocator::Option rangeOpt = { false, true, memory::AllocationBlockType_User };
	SurfacePool::Option poolOpt;
	memset(&poolOpt, 0, sizeof(poolOpt));
	poolOpt.pool_addr = m_surfacePoolMem.m_addr;
	poolOpt.pool_size = m_surfacePoolMem.m_size;
	poolOpt.pool_name = "ScePanoramaSurfacePool";
	poolOpt.fast_allocator_option = &rangeOpt;
	m_surfacePool = new SurfacePool(&poolOpt);
	return DialogPage::OnCreate();
}

int PanoramaCameraPage::OnDestroy()
{
	RemoveMotionHandler(this);
	RemoveInputHandler(this);
	m_photoButton.RemoveListener(this);
	m_locationEnableDialog.RemoveListener(this);
	m_locationWarnDialog.RemoveListener(this);
	m_locationRetryDialog.RemoveListener(this);
	m_jobSlots.CancelAll();
	for (int q = 1; q <= 3; q++) {
		job::JobQueue *queue = PanoramaJobQueueGet(q);
		if (queue != NULL)
			queue->WaitEmpty();
	}
	SpaceSensorLocationWaitIdle();
	return DialogPage::OnDestroy();
}

int PanoramaCameraPage::Open()
{
	if (!DialogPage::IsOpen())
		return DialogPage::Open();
	if ((m_flags & FLAG_CLOSING) != 0)
		ShowPage();
	return 0;
}

void PanoramaCameraPage::CleanupBeforeClose()
{
	m_spaceSensor.StopConfirmDialog();
	m_spaceSensor.CancelLocation(1);
	m_locationEnableDialog.Close();
	m_locationWarnDialog.Close();
	m_locationRetryDialog.Close();
	m_flags &= ~(FLAG_LOC_NO_DATA | FLAG_LOC_ERROR_OPEN);
	m_spaceSensor.StopHeading();
	m_spaceSensor.Close();
	common::MainThreadCallList::Unregister(TickCB, this);
	DisableInputHandler(this);
	DisableMotionHandler(this);
}

int PanoramaCameraPage::HideCurrentView()
{
	HidePage();
	return 0;
}

bool PanoramaCameraPage::IsOpen()
{
	return DialogPage::IsOpen() && (m_flags & FLAG_CLOSING) == 0;
}

int PanoramaCameraPage::Close()
{
	if (DialogPage::IsOpen()) {
		m_flags = (m_flags & ~(FLAG_OPENING | FLAG_CLOSING)) | FLAG_PAGE_ACTIVE;
		CleanupBeforeClose();
		for (uint32_t i = 0; i < JOB_SLOT_COUNT; i++) {
			if (i != JOB_SLOT_MEDIA_CONFIRM)
				m_jobSlots.Cancel(i);
		}
		if ((m_flags & FLAG_MEDIA_UNAVAILABLE) != 0) {
			m_flags = (m_flags & ~(FLAG_SHUTTER_ANIM_DONE | FLAG_SHUTTER_LOCKED)) |
				  FLAG_SHUTTER_ANIM_DONE;
			Scene *root = GetRoot();
			if (root != NULL)
				KillTimer(root, 0x1000000);
		}
		m_photoButton.OnDestroy();
	}
	return DialogPage::Close();
}

void PanoramaCameraPage::ShowPage()
{
	bool shown = false;
	Scene *root = GetRoot();
	if (root != NULL) {
		SetWidgetVisibleAnimated(root, true, 100.0002f);
		shown = (root->SetTimerListener(0x1000000, 100.0002f,
			new EventCBListener(OpenAnimDoneCB, this)) == 0);
	}
	if (shown)
		m_flags = (m_flags & ~(FLAG_OPENING | FLAG_CLOSING)) | FLAG_OPENING;
	else
		m_flags &= ~(FLAG_PAGE_ACTIVE | FLAG_CLOSING);
	UpdateControlsVisibility();
}

void PanoramaCameraPage::HidePage()
{
	Scene *root = GetRoot();
	if (root != NULL) {
		SetWidgetVisibleAnimated(root, false, 200.0004f);
		if (root->SetTimerListener(0x1000000, 200.0004f,
			new EventCBListener(CloseAnimDoneCB, this)) == 0) {
			m_flags = (m_flags & ~(FLAG_OPENING | FLAG_CLOSING)) | FLAG_CLOSING | FLAG_PAGE_ACTIVE;
			UpdateControlsVisibility();
			return;
		}
	}
	Close();
	m_flags = (m_flags & ~FLAG_OPENING) | FLAG_PAGE_ACTIVE;
	UpdateControlsVisibility();
}

int PanoramaCameraPage::Activate()
{
	if (DialogPage::IsOpen() && DialogPage::IsOpen()) {
		m_spaceSensor.CancelLocation(3);
		m_spaceSensor.RequestPermission();
		m_photoButton.Refresh();
		StartMediaConfirmationJob(true);
		StartContentConfirmationJob();
		m_mediaCheckCounter = m_mediaCheckInterval;
		m_sensorTickCounter = m_sensorTickInterval;
		Tick();
	}
	return 0;
}

static void CameraViewEventCB(void *userdata, int event, int param)
{
	if (userdata != NULL)
		((PanoramaCameraPage *)userdata)->OnStitcherEvent(event, param);
}

void PanoramaCameraPage::OnInit(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
	m_flags |= FLAG_PAGE_ACTIVE;
	int ret = 0;
	stitch_core_prx_42718086(&ret, 0, m_captureMode);

	Plane *bodyWidget = FindTypedChildByHash<Plane>(this, RCO_PLANE_CAMERA_BODY);
	CameraViewWidget *camView = NULL;
	if (bodyWidget != NULL) {
		if (!bodyWidget->m_drag_begun)
			bodyWidget->SetFocusDirectionOff(false);
		bodyWidget->EnableFocusEvent(true);
		camView = new CameraViewWidget(bodyWidget, NULL);
		if (camView != NULL) {
			IDParam id("CameraViewWidget");
			camView->m_name = id;
			camView->SetSize(*bodyWidget->GetSize(0), NULL, 0x10004, 0, 0.0f,
					 NULL, NULL);
			camView->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0,
					  0.0f, NULL, NULL);
			camView->SetCallback(CameraViewEventCB, this);
			camView->Show(0xff, NULL, NULL, 0.0f);
		}
	}
	SphereMapWidget *sphereMap = new SphereMapWidget(bodyWidget, NULL);
	{
		IDParam id("PanoaramaViewWidget");
		sphereMap->m_name = id;
		sphereMap->SetSize(*bodyWidget->GetSize(0), NULL, 0x10004, 0, 0.0f,
				   NULL, NULL);
		sphereMap->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0,
				    0.0f, NULL, NULL);
		sphereMap->Hide(0xff, NULL, NULL, 0.0f);
	}
	IndicatorView *indicatorView = NULL;
	{
		intrusive_ptr<Surface> guideTex0 = GetTexture(IDParam("", 0x9C700A94u));
		intrusive_ptr<Surface> guideTex1 = GetTexture(IDParam("", 0x7ED7B001u));
		GuideView *guideView = new GuideView(bodyWidget, NULL);
		{
			IDParam id("GuideViewWidget");
			guideView->m_name = id;
			guideView->SetTextures(guideTex0, guideTex1);
			guideView->SetSize(*bodyWidget->GetSize(0), NULL, 0x10004, 0, 0.0f,
					   NULL, NULL);
			guideView->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0,
					    0.0f, NULL, NULL);
			guideView->Show(0xff, NULL, NULL, 0.0f);
		}
		GuideArrowView *arrowView = new GuideArrowView(bodyWidget, NULL);
		{
			IDParam id("GuideArrowViewWidget");
			arrowView->m_name = id;
			intrusive_ptr<Surface> arrowTex = GetTexture(IDParam("", 0xC64FAD4Du));
			arrowView->SetArrowTexture(arrowTex);
			arrowView->SetArrowSize((float)arrowTex->GetWidth(),
				       (float)arrowTex->GetHeight(), 0.0f);
			arrowView->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0,
					    0.0f, NULL, NULL);
			arrowView->Hide(0xff, NULL, NULL, 0.0f);
		}
		Plane *indicatorParentTmp = FindTypedChildByHash<Plane>(this, 0x683D571Cu);
		indicatorView = new IndicatorView(indicatorParentTmp, NULL);
		{
			IDParam id("IndicatorViewWidget");
			indicatorView->m_name = id;
			indicatorView->SetSize(*indicatorParentTmp->GetSize(0), NULL, 0x10004, 0,
					       0.0f, NULL, NULL);
			indicatorView->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0,
						0.0f, NULL, NULL);
			indicatorView->Show(0xff, NULL, NULL, 0.0f);
		}
	}
	ScePhotoExport_F4E0F7FF();
	Plane *shutterPlane = FindTypedChildByHash<Plane>(this, RCO_PLANE_CAMERA_SHUTTER);
	if (shutterPlane != NULL)
		shutterPlane->SetParent(shutterPlane->m_parent, NULL, 6);
	Plane *indicatorParent = FindTypedChildByHash<Plane>(this, 0x683D571Cu);
	if (indicatorParent != NULL)
		indicatorParent->SetParent(indicatorParent->m_parent, NULL, 6);
	Plane *modeMenu = FindTypedChildByHash<Plane>(this, RCO_PLANE_MODE_MENU);
	if (modeMenu != NULL)
		modeMenu->SetParent(modeMenu->m_parent, NULL, 6);
	CloseModeMenu();
	if (indicatorParent != NULL) {
		TemplateOpen(indicatorParent, s_cameraTemplateId);
		ListenDecide(s_locationButtonId);
		m_photoButton.OnCreate(indicatorParent);
		Widget *progressRoot = FindChild(IDParam("", RCO_PROGRESS_ROOT), 0);
		if (progressRoot != NULL)
			progressRoot->Hide(0xff, NULL, NULL, 0.0f);
	}
	ListenDecide(IDParam("", RCO_BTN_SHUTTER));
	ListenDecide(IDParam("", RCO_BTN_MODE));
	ListenDecide(IDParam("", RCO_BTN_CANCEL_STITCH));
	ListenDecide(IDParam("", RCO_BTN_DONE));
	ListenDecide(IDParam("", RCO_BTN_CLOSE_PREVIEW));
	ListenDecide(IDParam("", RCO_BTN_CANCEL_DIALOG));
	ListenDecide(IDParam("", RCO_BTN_MENU_CLOSE));
	ListenDecide(IDParam("", RCO_MENU_ITEM_HORIZONTAL));
	ListenDecide(IDParam("", RCO_MENU_ITEM_VERTICAL));
	ListenDecide(IDParam("", RCO_MENU_ITEM_TALL_WIDE));
	ListenDecide(IDParam("", RCO_MENU_ITEM_OMNI));
	ListenDecide(IDParam("", RCO_MENU_ITEM_FREEFORM));
	ImageButton *imageButton =
		FindTypedChildByHash<ImageButton>(this, RCO_BTN_SHUTTER);
	if (imageButton != NULL) {
		const int32_t events[9] = {
			0x10000001, 0x10000002, 0x10000003, 0x10000004, 0x10000005,
			0x10000006, 0x10000007, 0x10000009, 0x10000008
		};
		for (int i = 0; i < 9; i++)
			imageButton->AddEventCallback(events[i], OnCameraViewReadyCB, this);
		imageButton->SetFocus(NULL);
	}
	ListenButton(bodyWidget);
	if (indicatorView != NULL) {
		indicatorView->m_hit_detect_b_mode = 2;
		indicatorView->m_hit_detect_mode = 2;
	}
	if (shutterPlane != NULL) {
		shutterPlane->m_hit_detect_b_mode = 2;
		shutterPlane->m_hit_detect_mode = 2;
	}
	if (indicatorParent != NULL) {
		indicatorParent->m_hit_detect_b_mode = 2;
		indicatorParent->m_hit_detect_mode = 2;
	}
	m_flags &= ~FLAG_SHOW_CONTROLS;
	if (imageButton != NULL) {
		PlaneObj *imageObj = GetTypedDrawObj<PlaneObj>(imageButton, ImageButton::OBJ_IMAGE);
		PlaneObj *backObj =
			GetTypedDrawObj<PlaneObj>(imageButton, ImageButton::OBJ_IMAGE_BACK);
		if (imageObj != NULL && backObj != NULL) {
			imageObj->SetScaleMode(PlaneObj::SCALE_SURFACE, PlaneObj::SCALE_SURFACE);
			backObj->SetScaleMode(PlaneObj::SCALE_SURFACE, PlaneObj::SCALE_SURFACE);
			imageButton->SetTextureCrossFadeAnim(200.0004f, 0);
		}
	}
	m_freeSpace = -1;
	StartSensors();
	Scene *root = GetRoot();
	if (root != NULL)
		root->Hide(0xff, NULL, NULL, 0.0f);
	Attach(bodyWidget, 0x33u);
	UpdateModeButtons();
	UpdateWidgetModeMasks();
	UpdateViewVisibility();
	ShowPage();
}

void PanoramaCameraPage::StartSensors()
{
	m_spaceSensor.Open();
	m_spaceSensor.StartHeading();
	common::MainThreadCallList::Register(TickCB, this);
	if (m_motionEnabled) {
		EnableMotionHandler(this);
		if (GetMotionSensorError() == 1)
			Notify(4, NULL);
		GetMotionOrientation();
	}
	EnableInputHandler(this);
	m_photoButton.Refresh();
	UpdateLocationIcon();
	StartMediaConfirmationJob(true);
	StartContentConfirmationJob();
	XuiHideInfobar();
	m_mediaCheckCounter = m_mediaCheckInterval;
	m_sensorTickCounter = m_sensorTickInterval;
	UpdateControlsVisibility();
}

void PanoramaCameraPage::OnDecide(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)e;
	if ((m_flags & PANORAMA_INPUT_BLOCK_MASK) != 0 || self == NULL)
		return;
	Widget *w = (Widget *)self;

	uint32_t id = w->m_name.m_idhash;
	switch (id) {
	case RCO_MENU_ITEM_HINT: {
		Widget *item = w->m_parent->m_parent;
		IDParam itemId = item->m_name;
		GuiHintDialogParam hintParam;
		hintParam.plugin = m_plugin;
		hintParam.panelColor = s_hintPanelColor;
		hintParam.imageColor = s_hintImageColor;
		hintParam.layout = s_hintDialogLayout;
		wchar_t countBuf[10];
		switch (itemId.m_idhash) {
		case RCO_MENU_ITEM_TALL_WIDE:
			hintParam.headingId.m_idhash = RCO_STR_TALL_WIDE;
			hintParam.iconTextureId.m_idhash = RCO_TEX_ICON_TALL_WIDE;
			sce_paf_swprintf(countBuf, 10, L"%d", 9);
			hintParam.text = vshFormatMessage(
				m_plugin->GetString(IDParam(s_empty_name, RCO_STR_TALL_WIDE_INFO)),
				countBuf);
			hintParam.surface = GetTexture(IDParam(s_empty_name, RCO_TEX_HINT_TALL_WIDE));
			m_progressDialog.OpenHint(hintParam);
			break;
		case RCO_MENU_ITEM_VERTICAL:
			hintParam.headingId.m_idhash = RCO_STR_VERTICAL;
			hintParam.iconTextureId.m_idhash = RCO_TEX_ICON_VERTICAL;
			sce_paf_swprintf(countBuf, 10, L"%d", 5);
			hintParam.text = vshFormatMessage(
				m_plugin->GetString(IDParam(s_empty_name, RCO_STR_VERTICAL_INFO)),
				countBuf);
			hintParam.surface = GetTexture(IDParam(s_empty_name, RCO_TEX_HINT_VERTICAL));
			m_progressDialog.OpenHint(hintParam);
			break;
		case RCO_MENU_ITEM_HORIZONTAL:
			hintParam.headingId.m_idhash = RCO_STR_HORIZONTAL;
			hintParam.iconTextureId.m_idhash = RCO_TEX_ICON_HORIZONTAL;
			sce_paf_swprintf(countBuf, 10, L"%d", 9);
			hintParam.text = vshFormatMessage(
				m_plugin->GetString(IDParam(s_empty_name, RCO_STR_HORIZONTAL_INFO)),
				countBuf);
			hintParam.surface = GetTexture(IDParam(s_empty_name, RCO_TEX_HINT_HORIZONTAL));
			m_progressDialog.OpenHint(hintParam);
			break;
		case RCO_MENU_ITEM_OMNI:
			hintParam.headingId.m_idhash = RCO_STR_OMNIDIRECTIONAL;
			hintParam.iconTextureId.m_idhash = RCO_TEX_ICON_OMNI;
			sce_paf_swprintf(countBuf, 10, L"%d", 39);
			hintParam.text = vshFormatMessage(
				m_plugin->GetString(IDParam(s_empty_name, RCO_STR_OMNI_INFO)), countBuf);
			hintParam.surface = GetTexture(IDParam(s_empty_name, RCO_TEX_HINT_OMNI));
			m_progressDialog.OpenHint(hintParam);
			break;
		case RCO_MENU_ITEM_FREEFORM:
			hintParam.headingId.m_idhash = RCO_STR_FREEFORM;
			hintParam.iconTextureId.m_idhash = RCO_TEX_ICON_FREEFORM;
			sce_paf_swprintf(countBuf, 10, L"%d", 39);
			hintParam.text = vshFormatMessage(
				m_plugin->GetString(IDParam(s_empty_name, RCO_STR_FREEFORM_INFO)),
				countBuf);
			hintParam.surface = GetTexture(IDParam(s_empty_name, RCO_TEX_HINT_FREEFORM));
			m_progressDialog.OpenHint(hintParam);
			break;
		default:
			break;
		}
		break;
	}
	case RCO_MENU_ITEM_HORIZONTAL:
		m_selectedCaptureMode = CAPTURE_MODE_HORIZONTAL;
		m_captureMode = CAPTURE_MODE_HORIZONTAL;
		m_settings.mode = CAPTURE_MODE_HORIZONTAL;
		m_settings.Save();
		UpdateWidgetModeMasks();
		UpdateViewVisibility();
		CloseModeMenu();
		break;
	case RCO_MENU_ITEM_VERTICAL:
		m_selectedCaptureMode = CAPTURE_MODE_VERTICAL;
		m_captureMode = CAPTURE_MODE_VERTICAL;
		m_settings.mode = CAPTURE_MODE_VERTICAL;
		m_settings.Save();
		UpdateWidgetModeMasks();
		UpdateViewVisibility();
		CloseModeMenu();
		break;
	case RCO_MENU_ITEM_TALL_WIDE:
		m_selectedCaptureMode = CAPTURE_MODE_TALL_WIDE;
		m_captureMode = CAPTURE_MODE_TALL_WIDE;
		m_settings.mode = CAPTURE_MODE_TALL_WIDE;
		m_settings.Save();
		UpdateWidgetModeMasks();
		UpdateViewVisibility();
		CloseModeMenu();
		break;
	case RCO_MENU_ITEM_OMNI:
		m_selectedCaptureMode = CAPTURE_MODE_OMNIDIRECTIONAL;
		m_captureMode = CAPTURE_MODE_OMNIDIRECTIONAL;
		m_settings.mode = CAPTURE_MODE_OMNIDIRECTIONAL;
		m_settings.Save();
		UpdateWidgetModeMasks();
		UpdateViewVisibility();
		CloseModeMenu();
		break;
	case RCO_MENU_ITEM_FREEFORM:
		m_selectedCaptureMode = CAPTURE_MODE_FREEFORM;
		m_captureMode = CAPTURE_MODE_FREEFORM;
		m_settings.mode = CAPTURE_MODE_FREEFORM;
		m_settings.Save();
		UpdateWidgetModeMasks();
		UpdateViewVisibility();
		CloseModeMenu();
		break;
	case RCO_BTN_MENU_CLOSE:
		CloseModeMenu();
		break;
	case RCO_BTN_MODE:
		ShowModeMenu();
		break;
	case RCO_BTN_LOCATION:
		if (m_spaceSensor.RequestLocation(LocationCB, this, 0) == 0) {
			m_flags |= FLAG_LOC_NO_DATA;
			HideShutterPlane();
			UpdateControlsVisibility();
		}
		break;
	case RCO_BTN_SHUTTER: {
		int err = TriggerCapture();
		if (err < 0) {
			int payload[3] = { -1, -1, err };
			Notify(1, payload);
		} else if (m_viewMode == VIEW_MODE_CAPTURE) {
			CameraViewWidget *cv = FindCameraView();
			if (cv != NULL)
				cv->SetMode(CameraViewWidget::MODE_CAPTURING);
		}
		break;
	}
	case RCO_BTN_DONE: {
		int ret = 0;
		StitchStatusOut status;
		memset(&status, 0, sizeof(status));
		SceStitchAdapter_8552C241(&ret, &status);
		if (ret == 0 && !status.m_isFinished && m_viewMode == VIEW_MODE_STITCHING) {
			int count = 0;
			SceStitcherCoreAdapter_19FC4CE6(&ret, &count);
			if (count != 0) {
				m_isPortraitStitch = (m_selectedCaptureMode == CAPTURE_MODE_VERTICAL);
				if (m_selectedCaptureMode != CAPTURE_MODE_VERTICAL)
					SceStitcherCoreAdapter_3A34578A(
						&ret, reinterpret_cast<uint8_t *>(&m_isPortraitStitch));
				int curCount = 0;
				SceStitcherCoreAdapter_19FC4CE6(&ret, &curCount);
				if (curCount == 1)
					m_isPortraitStitch = false;
				SceStitchAdapter_E74CFAC8(&ret, m_isPortraitStitch, m_captureMode);
				m_viewMode = VIEW_MODE_WAIT_RESULT;
				UpdateWidgetModeMasks();
				UpdateViewVisibility();
			}
		}
		break;
	}
	case RCO_BTN_CANCEL_STITCH: {
		{
			IDParam waitId(s_empty_name, RCO_STR_WAIT);
			GuiDialogParam param(waitId);
			param.plugin = m_plugin;
			m_waitDialog.Open(param);
		}
		if (m_viewMode == VIEW_MODE_STITCHING) {
			int ret = 0;
			int count = 0;
			SceStitcherCoreAdapter_19FC4CE6(&ret, &count);
			if (ret == 0 && count != 0)
				SceStitchAdapter_EBE7744F(&ret);
			if (count == 1) {
				CameraViewWidget *cv = FindCameraView();
				if (cv != NULL)
					cv->SetMode(CameraViewWidget::MODE_IDLE);
				m_viewMode = VIEW_MODE_CAPTURE;
				UpdateWidgetModeMasks();
				UpdateViewVisibility();
			}
		}
		break;
	}
	case RCO_BTN_CANCEL_DIALOG:
		ShowCancelConfirmDialog();
		break;
	case RCO_BTN_CLOSE_PREVIEW:
		if (m_viewMode == VIEW_MODE_PREVIEW) {
			int ret = 0;
			SceStitchAdapter_767869AD(&ret);
			SceStitcherCoreAdapter_D2398A5A(&ret);
			m_stitchFinished = false;
			m_cancelDialogOpen = false;
			m_isPortraitStitch = false;
			SetProgress(0.0f);
			m_viewMode = VIEW_MODE_CAPTURE;
			UpdateWidgetModeMasks();
			UpdateViewVisibility();
		}
		break;
	default:
		break;
	}
}

void PanoramaCameraPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_cancelConfirmDialog) {
		HandleCancelConfirmResult(event);
	} else if (sender == &m_progressDialog) {
		return;
	} else if (sender == &m_photoButton) {
		HandlePhotoButtonEvent(event, static_cast<const int64_t *>(arg));
	} else if (sender == &m_locationEnableDialog ||
		   sender == &m_locationWarnDialog ||
		   sender == &m_locationRetryDialog) {
		HandleDialogResult(sender, event);
	}
}

void PanoramaCameraPage::OnGesture04(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)e;
	Widget *w = (Widget *)self;
	if (w == NULL || w->m_name.m_idhash != RCO_PLANE_CAMERA_BODY)
		return;
	if ((m_flags & 0x00101204u) != 0)
		return;
	if ((m_flags & FLAG_SHOW_CONTROLS) != 0)
		m_flags &= ~FLAG_SHOW_CONTROLS;
	else
		m_flags |= FLAG_SHOW_CONTROLS;
	UpdateControlsVisibility();
}

void PanoramaCameraPage::OnGesture05(int32_t type, Handler *self, Event *e)
{
	(void)type;
	if ((e->GetDetail() & 0xFFu) == 0x1Bu || self == NULL)
		return;
	Widget *widget = (Widget *)self;
	if (!widget->IsInherit(Plane::TypeName()))
		return;
	SphereMapWidget *sphere = FindSphereMapWidget();
	if (sphere == NULL)
		return;
	float curZoom = sphere->GetZoom();
	math::v2 pos(0.0f, 0.0f);
	if (widget->m_env != NULL) {
		const HitInfo &hit = widget->m_env->m_touch_hit[0][0];
		if (hit.m_widget != NULL && hit.m_widget->IsInherit(Plane::TypeName()) &&
		    widget == hit.m_widget) {
			pos = hit.m_touch_pos;
		}
	}
	widget->GetSize(0);
	if (curZoom == m_previewZoomThreshold) {
		float rx = (curZoom * 1.0471976f) * (pos.extract_y() / 272.0f) * 0.56666666f;
		float ry = -((curZoom * 1.0471976f) * (pos.extract_x() / 480.0f) * 0.85f);
		sphere->StartResetAnim(math::v3(rx, ry, 0.0f), 250.0f, kZoomMin - curZoom);
	} else {
		sphere->StartResetAnim(math::v3(0.0f, 0.0f, 0.0f), 250.0f, m_previewZoomThreshold - curZoom);
	}
	ScePafMisc_CAABF0B0(127u, 250.0f);
}

void PanoramaCameraPage::OnButton(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	if ((e->GetDetail() & 0xFFu) != 29u)
		return;
	if ((m_flags & FLAG_SHOW_CONTROLS) != 0)
		m_flags &= ~FLAG_SHOW_CONTROLS;
	else
		m_flags |= FLAG_SHOW_CONTROLS;
	UpdateControlsVisibility();
}

void PanoramaCameraPage::OnTimer(int32_t type, Handler *self, Event *e)
{
	(void)self;
	(void)e;
	if (type > 0x1000000) {
		if (type <= 0x1000001) {
			KillTimer(GetRoot(), 0x01000001);
			m_flags &= ~FLAG_CLOSING_TIMER_1;
		} else if (type <= 0x1000002) {
			KillTimer(GetRoot(), 0x01000002);
			m_flags &= ~FLAG_CLOSING_TIMER_2;
		}
	} else if (type > 0xFFFFFF) {
		if ((m_flags & FLAG_MEDIA_UNAVAILABLE) != 0)
			m_flags &= ~FLAG_SHUTTER_LOCKED;
	}
}

void PanoramaCameraPage::OnCameraBodyTap(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)e;
	Widget *w = (Widget *)self;
	if (w == NULL || w->m_name.m_idhash != RCO_PLANE_CAMERA_BODY)
		return;
	if ((m_flags & 0x00101204u) != 0)
		return;
	if ((m_flags & FLAG_SHOW_CONTROLS) != 0)
		m_flags &= ~FLAG_SHOW_CONTROLS;
	else
		m_flags |= FLAG_SHOW_CONTROLS;
	UpdateControlsVisibility();
}

void PanoramaCameraPage::OnGesture13(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	SphereMapWidget *sm = FindSphereMapWidget();
	if (sm != NULL && sm->m_show_a_sum >= kWidgetActiveAlpha) {
		s_pinchPrevDist = sce::Vectormath::Simd::floatInVec(0.0f);
		const inputdevice::touchscreen::Data *touchFirst = NULL;
		const inputdevice::touchscreen::Data *touchSecond = NULL;
		inputdevice::touchscreen::GetData(0, (uint32_t)e->m_data[0], &touchFirst);
		inputdevice::touchscreen::GetData(0, (uint32_t)e->m_data[1], &touchSecond);
		if (touchFirst != NULL && touchSecond != NULL)
			s_pinchPrevDist = CalcTouchDistance(touchFirst, touchSecond);
	}
}

void PanoramaCameraPage::OnGesture14(int32_t type, Handler *self, Event *e)
{
	(void)type;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
	Widget *w = (Widget *)self;
	if (w == NULL || !w->IsInherit(Plane::TypeName()))
		return;
	SphereMapWidget *sm = FindSphereMapWidget();
	if (sm == NULL || sm->m_show_a_sum < kWidgetActiveAlpha)
		return;
	const inputdevice::touchscreen::Data *touchFirst = NULL;
	const inputdevice::touchscreen::Data *touchSecond = NULL;
	inputdevice::touchscreen::GetData(0, (uint32_t)e->m_data[0], &touchFirst);
	inputdevice::touchscreen::GetData(0, (uint32_t)e->m_data[1], &touchSecond);
	if (touchFirst == NULL || touchSecond == NULL)
		return;
	sce::Vectormath::Simd::floatInVec dist = CalcTouchDistance(touchFirst, touchSecond);
	float delta = (float)(dist - s_pinchPrevDist);
	if (((delta < 0.0f) ? -delta : delta) > 1.0f) {
		float zoom = sm->GetZoom() - delta * 0.005f;
		if (zoom < kZoomMin)
			zoom = kZoomMin;
		else if (zoom > kZoomMax)
			zoom = kZoomMax;
		sm->SetZoom(zoom);
	}
	s_pinchPrevDist = dist;
}

void PanoramaCameraPage::OnGesture15(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
}

void PanoramaCameraPage::OnGesture0D(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
	const inputdevice::touchscreen::Data *touch = NULL;
	inputdevice::touchscreen::GetData(0, (uint32_t)e->m_data[0], &touch);
	if (touch != NULL)
		s_dragPrevTouch = *touch;
}

void PanoramaCameraPage::OnGesture0E(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
	const inputdevice::touchscreen::Data *touch = NULL;
	inputdevice::touchscreen::GetData(0, (uint32_t)e->m_data[0], &touch);
	if (touch == NULL)
		return;
	float dx = (float)(s_dragPrevTouch.center_orig_y - touch->center_orig_y) * 0.002f;
	float dy = (float)(touch->center_orig_x - s_dragPrevTouch.center_orig_x) * 0.002f;
	math::v3 delta(dx, dy, 0.0f);
	SphereMapWidget *sm = FindSphereMapWidget();
	if (sm != NULL && sm->m_show_a_sum >= kWidgetActiveAlpha) {
		math::v3 rot = sm->GetEulerDelta();
		rot = rot + delta;
		sm->SetEulerDelta(rot);
	}
	CameraViewWidget *cv = FindCameraView();
	if (cv != NULL && cv->m_show_a_sum >= kWidgetActiveAlpha &&
	    m_viewMode == VIEW_MODE_WAIT_RESULT) {
		math::v3 rot = cv->GetEulerOffset();
		rot = rot + delta;
		cv->SetEulerOffset(rot);
	}
	s_dragPrevTouch = *touch;
}

void PanoramaCameraPage::OnGesture0F(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
}

void PanoramaCameraPage::OnGesture10(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
}

void PanoramaCameraPage::OnGesture11(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
}

void PanoramaCameraPage::OnGesture12(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	e->m_type = (e->m_type & 0xF0FFFFFFu) | Event::STATE_IGNORE;
}

void PanoramaCameraPage::OnOrientationChanged(int orientation)
{
	(void)orientation;
}

void PanoramaCameraPage::OnMotionSensorError(int error)
{
	if (m_motionEnabled && error == 1)
		Notify(4, NULL);
}

void PanoramaCameraPage::OnCameraViewReady(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void PanoramaCameraPage::OnCameraViewReadyCB(int32_t type, Handler *self, Event *e,
					     void *userdata)
{
	if (userdata != NULL)
		((PanoramaCameraPage *)userdata)->OnCameraViewReady(type, self, e);
}

void PanoramaCameraPage::OnPadInput(const inputdevice::pad::Data *data,
				    const inputdevice::pad::Data *pre)
{
	if (!IsOpen() || (m_flags & PANORAMA_INPUT_BLOCK_MASK) != 0)
		return;

	uint32_t curBtns = (data != NULL) ? (data->buttons & ~0x2000u) : 0;
	uint32_t preBtns = (pre != NULL) ? (pre->buttons & ~0x2000u) : 0;
	if (preBtns == 0 && curBtns == 0x800u &&
	    (m_viewMode == VIEW_MODE_CAPTURE || m_viewMode == VIEW_MODE_STITCHING)) {
		ButtonBase *btn = FindChildAs<ButtonBase>(this, RCO_BTN_SHUTTER);
		if (btn != NULL && btn->IsButtonEnabled()) {
			int err = TriggerCapture();
			if (err < 0) {
				int payload[3] = { -1, -1, err };
				Notify(1, payload);
			} else if (m_viewMode == VIEW_MODE_CAPTURE) {
				CameraViewWidget *cv = FindCameraView();
				if (cv != NULL)
					cv->SetMode(CameraViewWidget::MODE_CAPTURING);
			}
		}
	}

	SphereMapWidget *sm = FindSphereMapWidget();
	CameraViewWidget *cv = FindCameraView();
	if (sm->m_show_a_sum >= kWidgetActiveAlpha ||
	    (cv->m_show_a_sum >= kWidgetActiveAlpha &&
	     m_viewMode == VIEW_MODE_WAIT_RESULT)) {
		if (Framework::Instance()->GetEnvironmentInstance()->m_focus_enabled) {
			HandlePinchZoom(data, pre);
			HandlePadForSphereMap(data, pre);
		}
	}
}

int PanoramaCameraPage::LockInput()
{
	m_flags |= FLAG_MODE_MENU_OPEN;
	UpdateControlsVisibility();
	return 0;
}

int PanoramaCameraPage::UnlockInput()
{
	m_flags &= ~FLAG_MODE_MENU_OPEN;
	UpdateControlsVisibility();
	return 0;
}

void PanoramaCameraPage::OnStitcherEvent(int event, int param)
{
	switch (event) {
	case 0: {
		CameraViewWidget *cv = FindCameraView();
		if (cv != NULL) {
			paf::Timer *t = new paf::Timer();
			if (t != NULL)
				t->InitTimer(300.0006f, 0, 0, -1, NULL);
			cv->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), t, 0x10001, 2, 0.0f,
				     ShutterFadeDoneCB, this);
		}
		break;
	}
	case 1: {
		CameraViewWidget *cv = FindCameraView();
		if (cv != NULL)
			cv->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 2, 0.0f,
				     NULL, NULL);
		m_flags |= FLAG_FADING_SHUTTER;
		UpdateControlsVisibility();
		break;
	}
	case 2:
		if (m_selectedCaptureMode != CAPTURE_MODE_FREEFORM)
			TriggerCapture();
		break;
	case 3:
		SetProgress((float)param);
		break;
	case 4:
		if (param != 0) {
			GuiHintDialogParam dparam;
			dparam.plugin = m_plugin;
			dparam.layout = s_errorDialogLayout;
			dparam.headingId = IDParam("", RCO_STR_CREATE_FAILED_TITLE);
			dparam.textId = IDParam("", RCO_STR_CREATE_FAILED_BODY);
			m_errorDialog.OpenInfo(dparam);
			int ret = 0;
			SceStitchAdapter_767869AD(&ret);
			SceStitcherCoreAdapter_D2398A5A(&ret);
			m_isPortraitStitch = false;
			m_cancelDialogOpen = false;
			m_stitchFinished = false;
			SetProgress(0.0f);
			m_viewMode = VIEW_MODE_CAPTURE;
			UpdateWidgetModeMasks();
			UpdateViewVisibility();
		} else {
			m_stitchFinished = true;
			if (m_viewMode == VIEW_MODE_WAIT_RESULT &&
			    !m_cancelConfirmDialog.IsOpen() && !m_cancelDialogOpen) {
				ShowResultPreview();
			}
		}
		break;
	case 5: {
		m_waitDialog.Close();
		m_cancelConfirmDialog.RemoveListener(this);
		m_cancelConfirmDialog.Close();
		m_progressDialog.Close();
		int ret = 0;
		SceStitchAdapter_767869AD(&ret);
		SceStitcherCoreAdapter_D2398A5A(&ret);
		m_stitchFinished = false;
		m_cancelDialogOpen = false;
		m_isPortraitStitch = false;
		SetProgress(0.0f);
		m_viewMode = VIEW_MODE_CAPTURE;
		UpdateWidgetModeMasks();
		UpdateViewVisibility();
		break;
	}
	default:
		break;
	}
}

void PanoramaCameraPage::TickCB(void *userdata)
{
	PanoramaCameraPage *self = (PanoramaCameraPage *)userdata;
	if (self != NULL)
		self->Tick();
}

void PanoramaCameraPage::JobRemovedCB(uint32_t slot, common::SharedPtr<job::JobItem> item,
				      void *userdata)
{
	PanoramaCameraPage *self = (PanoramaCameraPage *)userdata;
	if (self != NULL)
		self->HandleJobRemoved(slot, item);
}

void PanoramaCameraPage::LocationCB(void *userdata, int result)
{
	PanoramaCameraPage *self = (PanoramaCameraPage *)userdata;
	if (self != NULL)
		self->HandleLocationCallback(result);
}

void PanoramaCameraPage::ShutterFadeDoneCB(paf::Timer *timer, AnimListener *listener,
					   void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)listener;
	(void)argA;
	(void)argC;
	PanoramaCameraPage *self = (PanoramaCameraPage *)userdata;
	if (self != NULL) {
		self->m_flags = (self->m_flags & ~0x105u) | FLAG_SHUTTER_ANIM_DONE;
		self->UpdateControlsVisibility();
	}
}

void PanoramaCameraPage::ShutterFlashDoneCB(paf::Timer *timer, AnimListener *listener,
					    void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)listener;
	(void)argA;
	(void)argC;
	PanoramaCameraPage *self = (PanoramaCameraPage *)userdata;
	if (self != NULL) {
		self->m_flags = (self->m_flags & ~(FLAG_MEDIA_UNAVAILABLE | FLAG_SHOW_CONTROLS)) |
				FLAG_SHUTTER_ANIM_DONE;
		self->UpdateControlsVisibility();
	}
}

void PanoramaCameraPage::OpenAnimDoneCB(int32_t type, Handler *self, Event *e,
					void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	PanoramaCameraPage *page = (PanoramaCameraPage *)userdata;
	if (page != NULL)
		page->HandleOpenAnimDone();
}

void PanoramaCameraPage::CloseAnimDoneCB(int32_t type, Handler *self, Event *e,
					 void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	PanoramaCameraPage *page = (PanoramaCameraPage *)userdata;
	if (page != NULL)
		page->HandleCloseAnimDone();
}

void PanoramaCameraPage::HandleOpenAnimDone()
{
	if ((m_flags & FLAG_OPENING) != 0) {
		m_flags &= ~(FLAG_PAGE_ACTIVE | FLAG_OPENING);
		UpdateControlsVisibility();
	}
}

void PanoramaCameraPage::HandleCloseAnimDone()
{
	if ((m_flags & FLAG_CLOSING) != 0)
		Close();
}

template <typename T>
static __attribute__((always_inline)) T *FindTypedChildByName(DialogPage *page, const char *name)
{
	if (page->FindChild(IDParam(name), 0) != NULL &&
	    page->FindChild(IDParam(name), 0)->IsInherit(T::WidgetType()))
		return (T *)page->FindChild(IDParam(name), 0);
	return NULL;
}

CameraViewWidget *PanoramaCameraPage::FindCameraView()
{
	CameraViewWidget *result = NULL;
	if (DialogPage::IsOpen())
		result = FindTypedChildByName<CameraViewWidget>(this, "CameraViewWidget");
	return result;
}

GuideView *PanoramaCameraPage::FindGuideView()
{
	GuideView *result = NULL;
	if (DialogPage::IsOpen())
		result = FindTypedChildByName<GuideView>(this, "GuideViewWidget");
	return result;
}

GuideArrowView *PanoramaCameraPage::FindGuideArrowView()
{
	GuideArrowView *result = NULL;
	if (DialogPage::IsOpen())
		result = FindTypedChildByName<GuideArrowView>(this, "GuideArrowViewWidget");
	return result;
}

IndicatorView *PanoramaCameraPage::FindIndicatorView()
{
	IndicatorView *result = NULL;
	if (DialogPage::IsOpen())
		result = FindTypedChildByName<IndicatorView>(this, "IndicatorViewWidget");
	return result;
}

SphereMapWidget *PanoramaCameraPage::FindSphereMapWidget()
{
	SphereMapWidget *result = NULL;
	if (DialogPage::IsOpen())
		result = FindTypedChildByName<SphereMapWidget>(this, "PanoaramaViewWidget");
	return result;
}

void PanoramaCameraPage::UpdateControlsVisibility()
{
	Widget *indParent = FindChild(IDParam("", 0x683D571Cu), 0);
	if (indParent != NULL) {
		bool hide = (m_flags & 0x01900104u) != 0;
		Widget *body = FindChild(IDParam("", RCO_PLANE_CAMERA_BODY), 0);
		if (body != NULL && !body->IsInherit(Plane::TypeName()))
			body = NULL;
		if (hide) {
			SetWidgetVisibleAnimated(indParent, false, 200.0004f);
			if (body != NULL) {
				ScePafWidget_00AA6519(body);
				body->m_input_target = false;
				body->EnableFocusEvent(true);
			}
		} else {
			if (body != NULL) {
				ScePafWidget_929C3278(body);
				body->EnableFocusEvent(false);
			}
			SetWidgetVisibleAnimated(indParent, true, 200.0004f);
		}
	}

	struct ControlMaskEntry {
		uint32_t idHash;
		uint32_t disableMask;
		uint32_t hideMask;
		uint32_t reserved;
	};
	static const ControlMaskEntry entries[2] = {
		{ RCO_BTN_PHOTO,   0x00000000u, 0x00000200u, 0 },
		{ RCO_BTN_SHUTTER, 0x00000000u, 0x002002B0u, 0 }
	};
	for (int i = 0; i < 2; i++) {
		Widget *w = FindChild(IDParam("", entries[i].idHash), 0);
		if (w == NULL || !w->IsInherit(ButtonBase::TypeName()))
			continue;
		ButtonBase *btn = (ButtonBase *)w;
		if (entries[i].disableMask != 0) {
			if ((m_flags & entries[i].disableMask) != 0)
				btn->Disable(false);
			else
				btn->Enable(false);
		}
		if (entries[i].hideMask != 0) {
			bool hide = (m_flags & entries[i].hideMask) != 0;
			SetWidgetVisibleAnimated(btn, !hide, 200.0004f);
		}
	}

	Widget *locW = FindChild(IDParam("", RCO_BTN_LOCATION), 0);
	if (locW != NULL && locW->IsInherit(ButtonBase::TypeName())) {
		ButtonBase *locBtn = (ButtonBase *)locW;
		if (m_viewMode != 0 || (m_flags & 0x00200280u) != 0)
			locBtn->Disable(false);
		else
			locBtn->Enable(false);
		if ((m_flags & 0x00400000u) != 0)
			SetWidgetVisibleAnimated(locBtn, false, 200.0004f);
		else if (m_viewMode == 0)
			SetWidgetVisibleAnimated(locBtn, true, 200.0004f);
	}
}

void PanoramaCameraPage::UpdateLocationIcon()
{
	uint32_t oldFlags = m_flags;
	m_spaceSensor.Update();
	if (m_spaceSensor.IsConfirmDialogRunning())
		m_flags |= FLAG_LOC_CONFIRM_OPEN;
	else
		m_flags &= ~FLAG_LOC_CONFIRM_OPEN;
	if (m_spaceSensor.IsPermissionPending())
		m_flags |= 0x200000u;
	else
		m_flags &= ~0x200000u;
	int permState = m_spaceSensor.GetPermissionState();
	if (m_pendingError != permState) {
		intrusive_ptr<Surface> tex;
		if (permState == 2)
			tex = GetTexture(s_locationSearchingTexId);
		else if (permState == 3)
			tex = GetTexture(s_locationFixedTexId);
		Widget *icon = FindChild(s_locationButtonId, 0);
		if (icon != NULL && tex.get() != NULL) {
			icon->SetTexture(tex, 0, 0);
			m_flags &= ~0x400000u;
		} else {
			m_flags |= 0x400000u;
		}
		m_pendingError = permState;
	}
	if (oldFlags != m_flags)
		UpdateControlsVisibility();
}

void PanoramaCameraPage::UpdateCounterText()
{
	Text *text = NULL;
	Widget *w = FindChild(IDParam("", RCO_TEXT_COUNTER), 0);
	if (w != NULL && w->IsInherit(Text::TypeName()))
		text = (Text *)FindChild(IDParam("", RCO_TEXT_COUNTER), 0);
	if (text == NULL)
		return;
	int ret = 0;
	int cur = 0;
	int total = 0;
	SceStitcherCoreAdapter_19FC4CE6(&ret, &cur);
	SceStitcherCoreAdapter_8DBE8E7B(&ret, &total);
	math::v4 pos;
	switch (m_selectedCaptureMode) {
	case CAPTURE_MODE_HORIZONTAL:
		pos = math::v4(257.0f, 99.0f, 0.0f, 0.0f);
		break;
	case CAPTURE_MODE_VERTICAL:
		pos = math::v4(90.0f, 99.0f, 0.0f, 0.0f);
		break;
	case CAPTURE_MODE_TALL_WIDE:
		pos = math::v4(161.0f, 99.0f, 0.0f, 0.0f);
		break;
	case CAPTURE_MODE_OMNIDIRECTIONAL:
	case CAPTURE_MODE_FREEFORM:
		pos = math::v4(258.0f, 99.0f, 0.0f, 0.0f);
		break;
	default:
		pos = math::v4(100.0f, 127.0f, 0.0f, 0.0f);
		total = 0;
		break;
	}
	text->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	wchar_t buf[10];
	sce_paf_swprintf(buf, 10, L"%d/%d", cur, total);
	wstring label(buf);
	text->SetString(label, 0);
}

static __attribute__((always_inline)) void SetupModeMenuItem(
	DialogPage *page, Plugin *plugin, uint32_t itemId, uint32_t labelId, uint32_t iconId)
{
	Widget *item = page->FindChild(IDParam("", itemId), 0);
	if (item == NULL)
		return;
	Widget *labelWidget = item->FindChild(IDParam("", RCO_MENU_ITEM_LABEL), 0);
	if (labelWidget != NULL && plugin != NULL) {
		const wchar_t *str = page->GetString(IDParam("", labelId));
		wstring label((str != NULL) ? str : L"");
		labelWidget->SetString(label, 0);
	}
	Widget *iconWidget = item->FindChild(IDParam("", RCO_MENU_ITEM_ICON), 0);
	if (iconWidget != NULL) {
		intrusive_ptr<Surface> tex = page->GetTexture(IDParam("", iconId));
		if (tex.get() != NULL)
			iconWidget->SetTexture(tex, 0, 0);
	}
	Widget *hint = item->FindChild(IDParam("", RCO_MENU_ITEM_HINT), 0);
	if (hint != NULL) {
		page->MakeButton(hint);
		hint->m_not_hit_target = true;
		item->SetFocusDirectionWidget(3, hint);
		hint->SetFocusDirectionWidget(2, item);
	}
}

void PanoramaCameraPage::UpdateModeButtons()
{
	Widget *w = FindChild(IDParam("", RCO_PLANE_MODE_MENU), 0);
	if (w != NULL && w->IsInherit(Plane::TypeName()))
		SetWidgetVisibleImmediate(w, false);

	Widget *titleBar = FindChild(IDParam("", RCO_TITLE_BAR), 0);
	if (titleBar != NULL) {
		Widget *title = titleBar->FindChild(IDParam("", RCO_MAIN_PAGE_TITLE_TEXT), 0);
		if (title != NULL && title->IsInherit(Text::TypeName()) && m_plugin != NULL) {
			const wchar_t *str = GetString(IDParam("", RCO_STR_PANORAMIC_MODES));
			wstring label((str != NULL) ? str : L"");
			((Text *)title)->SetString(label, 0);
		}
	}
	Widget *hdr = FindChild(IDParam("", RCO_HEADER_BAR), 0);
	if (hdr != NULL) {
		Widget *closeBtn = hdr->FindChild(IDParam("", RCO_MAIN_PAGE_BUTTON_CLOSE), 0);
		SetWidgetVisibleImmediate(closeBtn, false);
	}

	SetupModeMenuItem(this, m_plugin, RCO_MENU_ITEM_HORIZONTAL,
			  RCO_STR_HORIZONTAL, RCO_TEX_ICON_HORIZONTAL);
	SetupModeMenuItem(this, m_plugin, RCO_MENU_ITEM_VERTICAL,
			  RCO_STR_VERTICAL, RCO_TEX_ICON_VERTICAL);
	SetupModeMenuItem(this, m_plugin, RCO_MENU_ITEM_TALL_WIDE,
			  RCO_STR_TALL_WIDE, RCO_TEX_ICON_TALL_WIDE);
	SetupModeMenuItem(this, m_plugin, RCO_MENU_ITEM_OMNI,
			  RCO_STR_OMNIDIRECTIONAL, RCO_TEX_ICON_OMNI);
	SetupModeMenuItem(this, m_plugin, RCO_MENU_ITEM_FREEFORM,
			  RCO_STR_FREEFORM, RCO_TEX_ICON_FREEFORM);
	UpdateModeMenuCheckmarks();
}

static __attribute__((always_inline)) void UpdateSingleModeCheckmark(
	DialogPage *page, uint32_t itemId, int mode, int selectedMode,
	const intrusive_ptr<Surface> &checkTex, const intrusive_ptr<Surface> &noneTex)
{
	Widget *item = page->FindChild(IDParam("", itemId), 0);
	if (item == NULL)
		return;
	ScePafWidget_00AA6519(item);
	Widget *check = item->FindChild(IDParam("", RCO_MENU_ITEM_CHECK), 0);
	if (selectedMode == mode) {
		if (check != NULL && checkTex.get() != NULL)
			check->SetTexture(checkTex, 0, 0);
		item->SetFocus(NULL);
	} else {
		if (check != NULL && noneTex.get() != NULL)
			check->SetTexture(noneTex, 0, 0);
		item->ReleaseFocus();
	}
}

void PanoramaCameraPage::UpdateModeMenuCheckmarks()
{
	intrusive_ptr<Surface> checkTex = GetTexture(IDParam("", RCO_TEX_COMMON_CHECK_MARK));
	intrusive_ptr<Surface> noneTex = GetTexture(IDParam("", RCO_TEX_NONE));
	UpdateSingleModeCheckmark(this, RCO_MENU_ITEM_HORIZONTAL,
				  CAPTURE_MODE_HORIZONTAL, m_selectedCaptureMode, checkTex, noneTex);
	UpdateSingleModeCheckmark(this, RCO_MENU_ITEM_VERTICAL,
				  CAPTURE_MODE_VERTICAL, m_selectedCaptureMode, checkTex, noneTex);
	UpdateSingleModeCheckmark(this, RCO_MENU_ITEM_TALL_WIDE,
				  CAPTURE_MODE_TALL_WIDE, m_selectedCaptureMode, checkTex, noneTex);
	UpdateSingleModeCheckmark(this, RCO_MENU_ITEM_OMNI,
				  CAPTURE_MODE_OMNIDIRECTIONAL, m_selectedCaptureMode, checkTex, noneTex);
	UpdateSingleModeCheckmark(this, RCO_MENU_ITEM_FREEFORM,
				  CAPTURE_MODE_FREEFORM, m_selectedCaptureMode, checkTex, noneTex);
}

void PanoramaCameraPage::UpdateViewVisibility()
{
	int ret = 0;
	switch (m_viewMode) {
	case VIEW_MODE_CAPTURE: {
		SceStitcherCoreAdapter_7838B1AD(&ret, true);
		SphereMapWidget *sm = FindSphereMapWidget();
		if (sm != NULL) {
			intrusive_ptr<Surface> empty;
			sm->SetTexture(empty);
			SetWidgetVisibleImmediate(sm, false);
		}
		CameraViewWidget *cv = FindCameraView();
		if (cv != NULL) {
			cv->ResetEulerOffset();
			cv->SetDrawLivePreview(true);
			cv->SetMode(CameraViewWidget::MODE_IDLE);
			ScePafWidget_44B22ACA(cv, (common::transition::Type)1, 200.0f, NULL, NULL);
		}
		GuideView *gv = FindGuideView();
		if (gv != NULL) {
			if (m_selectedCaptureMode == CAPTURE_MODE_FREEFORM)
				SetWidgetVisibleImmediate(gv, false);
			else
				ScePafWidget_44B22ACA(gv, (common::transition::Type)1, 200.0f, NULL, NULL);
		}
		GuideArrowView *av = FindGuideArrowView();
		SetWidgetVisibleImmediate(av, false);
		IndicatorView *iv = FindIndicatorView();
		if (iv != NULL)
			ScePafWidget_44B22ACA(iv, (common::transition::Type)1, 200.0f, NULL, NULL);
		break;
	}
	case VIEW_MODE_STITCHING: {
		SceStitcherCoreAdapter_7838B1AD(&ret, false);
		GuideArrowView *av = FindGuideArrowView();
		SetWidgetVisibleImmediate(av, (m_selectedCaptureMode != CAPTURE_MODE_FREEFORM));
		CameraViewWidget *cv = FindCameraView();
		if (cv != NULL) {
			cv->SetDrawLivePreview(true);
			cv->SetMode(CameraViewWidget::MODE_CAPTURING);
		}
		break;
	}
	case VIEW_MODE_WAIT_RESULT: {
		SceStitcherCoreAdapter_7838B1AD(&ret, false);
		CameraViewWidget *cv = FindCameraView();
		if (cv != NULL) {
			cv->SetDrawLivePreview(false);
			cv->SetMode(CameraViewWidget::MODE_STITCHING);
		}
		SetWidgetVisibleImmediate(FindGuideView(), false);
		SetWidgetVisibleImmediate(FindGuideArrowView(), false);
		SetWidgetVisibleImmediate(FindIndicatorView(), false);
		break;
	}
	case VIEW_MODE_PREVIEW: {
		SceStitcherCoreAdapter_7838B1AD(&ret, false);
		CameraViewWidget *cv = FindCameraView();
		if (cv != NULL) {
			cv->SetDrawLivePreview(false);
			cv->SetMode(CameraViewWidget::MODE_IDLE);
			SetWidgetVisibleImmediate(cv, false);
		}
		SetWidgetVisibleImmediate(FindGuideView(), false);
		SetWidgetVisibleImmediate(FindGuideArrowView(), false);
		SetWidgetVisibleImmediate(FindIndicatorView(), false);
		SphereMapWidget *sm = FindSphereMapWidget();
		if (sm != NULL)
			ScePafWidget_44B22ACA(sm, (common::transition::Type)1, 200.0f, NULL, NULL);
		break;
	}
	default:
		break;
	}
	UpdateIndicatorLayout();
}

void PanoramaCameraPage::UpdateIndicatorLayout()
{
	if (m_captureMode == CAPTURE_MODE_FREEFORM_ALIAS)
		m_captureMode = CAPTURE_MODE_OMNIDIRECTIONAL;

	int ret = 0;
	int count = 0;
	SceStitcherCoreAdapter_19FC4CE6(&ret, &count);
	if (count == 0) {
		stitch_core_prx_42718086(&ret, 0, m_captureMode);
		if (ret < 0) {
			int payload[3] = { -1, -1, ret };
			Notify(1, payload);
		}
		IndicatorView *iv = FindIndicatorView();
		if (iv != NULL)
			iv->SetLayoutMode(m_captureMode);
	}

	Widget *frame = FindChild(IDParam("", RCO_PLANE_INDICATOR_FRAME), 0);
	if (frame != NULL && frame->IsInherit(Plane::TypeName())) {
		math::v4 size;
		math::v4 pos;
		switch (m_selectedCaptureMode) {
		case CAPTURE_MODE_VERTICAL:
			size = math::v4(52.0f, 130.0f, 0.0f, 0.0f);
			pos = math::v4(38.0f, -15.0f, 0.0f, 0.0f);
			break;
		case CAPTURE_MODE_TALL_WIDE:
			size = math::v4(130.0f, 98.0f, 0.0f, 0.0f);
			pos = math::v4(31.0f, -47.0f, 0.0f, 0.0f);
			break;
		case CAPTURE_MODE_OMNIDIRECTIONAL:
		case CAPTURE_MODE_FREEFORM:
			size = math::v4(258.0f, 130.0f, 0.0f, 0.0f);
			pos = math::v4(-15.0f, -15.0f, 0.0f, 0.0f);
			break;
		default:
			size = math::v4(226.0f, 34.0f, 0.0f, 0.0f);
			pos = math::v4(31.0f, -111.0f, 0.0f, 0.0f);
			break;
		}
		frame->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		frame->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

static __attribute__((always_inline)) Text *FindTextByHash(DialogPage *page, uint32_t idHash)
{
	if (page->FindChild(IDParam("", idHash), 0) != NULL &&
	    page->FindChild(IDParam("", idHash), 0)->IsInherit(Text::TypeName()))
		return (Text *)page->FindChild(IDParam("", idHash), 0);
	return NULL;
}

void PanoramaCameraPage::UpdateShutterButtonState()
{
	ImageButton *shutter = NULL;
	if (FindChild(IDParam("", RCO_BTN_SHUTTER), 0) != NULL &&
	    FindChild(IDParam("", RCO_BTN_SHUTTER), 0)->IsInherit(ImageButton::TypeName()))
		shutter = (ImageButton *)FindChild(IDParam("", RCO_BTN_SHUTTER), 0);

	if ((m_flags & FLAG_FREE_SPACE_LOW) != 0 || m_errorDialog.IsOpen() ||
	    (m_flags & FLAG_CLOSING_TIMER_1) != 0) {
		shutter->Disable(false);
		return;
	}

	int ret = 0;
	StitchStatusOut status;
	memset(&status, 0, sizeof(status));
	SceStitchAdapter_8552C241(&ret, &status);
	if (ret == 0 && status.m_isCancelled) {
		shutter->Disable(false);
		return;
	}

	if (m_waitDialog.IsOpen()) {
		m_waitDialog.Close();
		UpdateCounterText();
	}

	if (m_selectedCaptureMode == CAPTURE_MODE_FREEFORM) {
		float angleX = 0.0f;
		float angleY = 0.0f;
		float angleZ = 0.0f;
		SceStitcherCoreAdapter_50849597(&ret, &angleX, &angleY, &angleZ);

		Text *alignPressRText = FindTextByHash(this, RCO_TEXT_ALIGN_PRESS_R);
		Text *alignFrameText = FindTextByHash(this, RCO_TEXT_ALIGN_FRAME);
		SetWidgetVisibleImmediate(alignPressRText, false);
		SetWidgetVisibleImmediate(alignFrameText, false);

		Text *pressRText = FindTextByHash(this, RCO_TEXT_PRESS_R);
		Text *overlapPressRText = FindTextByHash(this, RCO_TEXT_OVERLAP_PRESS_R);
		Text *badOrientationText = FindTextByHash(this, RCO_TEXT_BAD_ORIENTATION);

		float absAngle = (angleZ < 0.0f) ? -angleZ : angleZ;
		if (absAngle > 0.5235988f) {
			SetWidgetVisibleImmediate(pressRText, false);
			SetWidgetVisibleImmediate(overlapPressRText, false);
			SetWidgetVisibleImmediate(badOrientationText, true);
			shutter->Disable(false);
		} else {
			if (m_viewMode != VIEW_MODE_CAPTURE) {
				SetWidgetVisibleImmediate(pressRText, false);
				SetWidgetVisibleImmediate(overlapPressRText, true);
				SetWidgetVisibleImmediate(badOrientationText, false);
			} else {
				SetWidgetVisibleImmediate(pressRText, true);
				SetWidgetVisibleImmediate(overlapPressRText, false);
				SetWidgetVisibleImmediate(badOrientationText, false);
			}
			shutter->Enable(false);
		}
		return;
	}

	if (m_viewMode != VIEW_MODE_CAPTURE) {
		shutter->Enable(false);
		return;
	}

	shutter->Disable(false);
	int guideCount = 0;
	SceStitcherCoreAdapter_8DBE8E7B(&ret, &guideCount);
	for (int i = 0; i < guideCount; i++) {
		StitchGuideTransformOut guide;
		memset(&guide, 0, sizeof(guide));
		SceStitcherCoreAdapter_C910E308(&ret, (unsigned int)i, &guide);
		if ((guide.m_flags & 1u) == 0 && (guide.m_flags & 2u) != 0 &&
		    (guide.m_flags & 8u) != 0) {
			shutter->Enable(false);
			return;
		}
	}
}

void PanoramaCameraPage::UpdateModeButton()
{
	ImageButton *modeBtn = NULL;
	Widget *w = FindChild(IDParam("", RCO_BTN_MODE), 0);
	if (w != NULL && w->IsInherit(ImageButton::TypeName()))
		modeBtn = (ImageButton *)w;
	if (modeBtn != NULL) {
		if (m_viewMode != VIEW_MODE_CAPTURE)
			modeBtn->Disable(false);
		else
			modeBtn->Enable(false);
	}
	intrusive_ptr<Surface> tex;
	switch (m_selectedCaptureMode) {
	case CAPTURE_MODE_HORIZONTAL:
		tex = GetTexture(IDParam("", RCO_TEX_MODE_HORIZONTAL));
		break;
	case CAPTURE_MODE_VERTICAL:
		tex = GetTexture(IDParam("", RCO_TEX_MODE_VERTICAL));
		break;
	case CAPTURE_MODE_TALL_WIDE:
		tex = GetTexture(IDParam("", RCO_TEX_MODE_TALL_WIDE));
		break;
	case CAPTURE_MODE_OMNIDIRECTIONAL:
		tex = GetTexture(IDParam("", RCO_TEX_MODE_OMNI));
		break;
	case CAPTURE_MODE_FREEFORM:
		tex = GetTexture(IDParam("", RCO_TEX_MODE_FREEFORM));
		break;
	default:
		break;
	}
	Widget *btnWidget = FindChild(IDParam("", RCO_BTN_MODE), 0);
	if (btnWidget != NULL && tex.get() != NULL)
		btnWidget->SetTexture(tex, 0, 0);
}

void PanoramaCameraPage::UpdateShutterAndDoneButtons()
{
	Widget *group = FindChild(IDParam("", RCO_WIDGET_GROUP_1), 0);
	Widget *shutter = NULL;
	Widget *sw = FindChild(IDParam("", RCO_BTN_SHUTTER), 0);
	if (sw != NULL && sw->IsInherit(ImageButton::TypeName()))
		shutter = sw;
	Widget *done = NULL;
	Widget *dw = FindChild(IDParam("", RCO_BTN_DONE), 0);
	if (dw != NULL && dw->IsInherit(ImageButton::TypeName()))
		done = dw;

	intrusive_ptr<Surface> tex;
	if (m_selectedCaptureMode == CAPTURE_MODE_FREEFORM) {
		tex = GetTexture(IDParam("", RCO_TEX_SHUTTER_FREEFORM));
		if (group != NULL && tex.get() != NULL)
			group->SetTexture(tex, 0, 0);
		if (shutter != NULL)
			SetWidgetVisibleImmediate(shutter, true);
		if (done != NULL) {
			done->SetPos(math::v4(0.0f, 83.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f,
				     NULL, NULL);
			SetWidgetVisibleImmediate(done, true);
			if (m_viewMode != VIEW_MODE_CAPTURE)
				((ButtonBase *)done)->Enable(false);
			else
				((ButtonBase *)done)->Disable(false);
		}
	} else {
		tex = GetTexture(IDParam("", RCO_TEX_NONE));
		if (group != NULL && tex.get() != NULL)
			group->SetTexture(tex, 0, 0);
		if (done != NULL) {
			done->SetPos(math::v4(0.0f, -83.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f,
				     NULL, NULL);
		}
		if (m_viewMode != VIEW_MODE_CAPTURE) {
			if (shutter != NULL) {
				SetWidgetVisibleImmediate(shutter, false);
				((ButtonBase *)shutter)->Disable(false);
			}
			if (done != NULL) {
				SetWidgetVisibleImmediate(done, true);
				((ButtonBase *)done)->Enable(false);
			}
		} else {
			if (shutter != NULL) {
				SetWidgetVisibleImmediate(shutter, true);
				((ButtonBase *)shutter)->Enable(false);
			}
			if (done != NULL) {
				SetWidgetVisibleImmediate(done, false);
				((ButtonBase *)done)->Disable(false);
			}
		}
	}
}

void PanoramaCameraPage::ShowMcFullOverlay()
{
	wstring msg;
	if ((m_flags & FLAG_MEDIA_UNAVAILABLE) != 0) {
		const wchar_t *str = GetString(IDParam("", RCO_STR_MSG_MC_FULL));
		if (str != NULL)
			msg = str;
		Widget *parent = FindChild(IDParam("", RCO_PLANE_CAMERA_SHUTTER), 0);
		if (parent == NULL)
			return;
		Widget *overlay = parent->FindChild(IDParam("", RCO_WIDGET_MC_FULL), 2);
		if (overlay == NULL &&
		    TemplateOpen(parent, IDParam("", RCO_TEMPLATE_MC_FULL)) == 0) {
			overlay = parent->FindChild(IDParam("", RCO_WIDGET_MC_FULL), 2);
			if (overlay == NULL)
				return;
			overlay->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			paf::Timer *timer = new paf::Timer();
			if (timer != NULL)
				timer->InitTimer(200.0004f, 0, 0, -1, NULL);
			overlay->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
		}
		if (overlay != NULL) {
			Widget *tw = overlay->FindChild(IDParam("", RCO_TEXT_MC_FULL), 2);
			if (tw != NULL && tw->IsInherit(Text::TypeName()))
				((Text *)tw)->SetString(msg, 0);
		}
	} else {
		Widget *overlay = FindChild(IDParam("", RCO_WIDGET_MC_FULL), 0);
		if (overlay != NULL)
			overlay->DestroyWidget();
	}
}

void PanoramaCameraPage::UpdateWidgetModeMasks()
{
	const ModeWidgetMaskEntry modeWidgetMasks[14] = {
		{ IDParam(s_empty_name, RCO_WIDGET_GROUP_1), 3u },
		{ IDParam(s_empty_name, RCO_BTN_MODE), 3u },
		{ IDParam(s_empty_name, RCO_TEXT_ALIGN_PRESS_R), 1u },
		{ IDParam(s_empty_name, RCO_TEXT_ALIGN_FRAME), 2u },
		{ IDParam(s_empty_name, RCO_TEXT_PRESS_R), 1u },
		{ IDParam(s_empty_name, RCO_TEXT_OVERLAP_PRESS_R), 2u },
		{ IDParam(s_empty_name, RCO_TEXT_BAD_ORIENTATION), 0u },
		{ IDParam(s_empty_name, RCO_TEXT_COUNTER), 3u },
		{ IDParam(s_empty_name, RCO_PLANE_INDICATOR_FRAME), 3u },
		{ IDParam(s_empty_name, RCO_BTN_PHOTO), 1u },
		{ IDParam(s_empty_name, RCO_BTN_CANCEL_STITCH), 2u },
		{ IDParam(s_empty_name, RCO_BTN_LOCATION), 3u },
		{ IDParam(s_empty_name, RCO_WIDGET_GROUP_7), 4u },
		{ IDParam(s_empty_name, RCO_BTN_CLOSE_PREVIEW), 8u }
	};
	for (int i = 0; i < 14; i++) {
		Widget *w = FindChild(modeWidgetMasks[i].id, 0);
		if (w != NULL) {
			bool visible = (((1u << m_viewMode) & modeWidgetMasks[i].viewModeMask) != 0);
			SetWidgetVisibleImmediate(w, visible);
		}
	}
	if (m_selectedCaptureMode == CAPTURE_MODE_FREEFORM) {
		Widget *alignPressRText = FindChild(IDParam(s_empty_name, RCO_TEXT_ALIGN_PRESS_R), 0);
		if (alignPressRText != NULL)
			SetWidgetVisibleImmediate(alignPressRText, false);
		Widget *alignFrameText = FindChild(IDParam(s_empty_name, RCO_TEXT_ALIGN_FRAME), 0);
		if (alignFrameText != NULL)
			SetWidgetVisibleImmediate(alignFrameText, false);
	} else {
		Widget *pressRText = FindChild(IDParam(s_empty_name, RCO_TEXT_PRESS_R), 0);
		if (pressRText != NULL)
			SetWidgetVisibleImmediate(pressRText, false);
		Widget *overlapPressRText = FindChild(IDParam(s_empty_name, RCO_TEXT_OVERLAP_PRESS_R), 0);
		if (overlapPressRText != NULL)
			SetWidgetVisibleImmediate(overlapPressRText, false);
	}
	UpdateShutterAndDoneButtons();
	UpdateModeButton();
	UpdateIndicatorLayout();
	if (m_viewMode != VIEW_MODE_CAPTURE) {
		Plane *menu = FindTypedChildByHash<Plane>(this, RCO_PLANE_MODE_MENU);
		menu->Hide(0xff, NULL, NULL, 0.0f);
	}
	UpdateCounterText();
	UpdateControlsVisibility();
}

void PanoramaCameraPage::OpenModeMenu()
{
	CloseModeMenu();
}

void PanoramaCameraPage::ShowModeMenu()
{
	Plane *menu = FindChildAs<Plane>(this, RCO_PLANE_MODE_MENU);
	menu->Show(0xff, NULL, NULL, 0.0f);
	UpdateModeMenuCheckmarks();
	Widget *widget = FindChild(IDParam(s_empty_name, RCO_PLANE_MODE_MENU), 0);
	AnimateMenuIn(widget, s_menuOpenPos, 200.0f);
	IDParam hideIds[4] = {
		IDParam(s_empty_name, RCO_WIDGET_GROUP_1),
		IDParam(s_empty_name, RCO_BTN_MODE),
		IDParam(s_empty_name, RCO_BTN_PHOTO),
		IDParam(s_empty_name, RCO_PLANE_INDICATOR_FRAME)
	};
	for (int i = 0; i < 4; i++) {
		Widget *child = FindChild(hideIds[i], 0);
		if (child != NULL)
			child->Hide(0xff, NULL, NULL, 0.0f);
	}
	m_flags |= FLAG_MODE_MENU_OPEN;
}

void PanoramaCameraPage::CloseModeMenu()
{
	Widget *menu = FindChild(IDParam(s_empty_name, RCO_PLANE_MODE_MENU), 0);
	AnimateMenuOut(menu, s_menuClosePos, 200.0f, NULL);
	m_flags &= ~FLAG_MODE_MENU_OPEN;
	IDParam showIds[4] = {
		IDParam(s_empty_name, RCO_WIDGET_GROUP_1),
		IDParam(s_empty_name, RCO_BTN_MODE),
		IDParam(s_empty_name, RCO_BTN_PHOTO),
		IDParam(s_empty_name, RCO_PLANE_INDICATOR_FRAME)
	};
	for (int i = 0; i < 4; i++) {
		Widget *child = FindChild(showIds[i], 0);
		if (child != NULL)
			child->Show(0xff, NULL, NULL, 0.0f);
	}
	Widget *modeBtn = FindChild(IDParam(s_empty_name, RCO_BTN_MODE), 0);
	modeBtn->SetFocus(NULL);
}

void PanoramaCameraPage::AnimateMenuOut(Widget *widget, const math::v4 &pos, float timeMs,
					AnimCB onFinished)
{
	if (widget == NULL)
		return;
	paf::Timer *alphaTimer = new paf::Timer();
	if (alphaTimer != NULL)
		alphaTimer->InitTimer(timeMs, 0, 0, -1, NULL);
	widget->SetMetaAlpha(0.0f, alphaTimer, 0x10003, 0, 0.0f, NULL, NULL);
	paf::Timer *posTimer = new paf::Timer();
	if (posTimer != NULL)
		posTimer->InitTimer(timeMs, 0, 0, -1, NULL);
	widget->SetPos(pos, posTimer, 0x10000, 0, 0.0f, onFinished, this);
}

void PanoramaCameraPage::AnimateMenuIn(Widget *widget, const math::v4 &pos, float timeMs)
{
	if (widget == NULL)
		return;
	paf::Timer *alphaTimer = new paf::Timer();
	if (alphaTimer != NULL)
		alphaTimer->InitTimer(timeMs, 0, 0, -1, NULL);
	widget->SetMetaAlpha(1.0f, alphaTimer, 0x10003, 0, 0.0f, NULL, NULL);
	paf::Timer *posTimer = new paf::Timer();
	if (posTimer != NULL)
		posTimer->InitTimer(timeMs, 0, 0, -1, NULL);
	widget->SetPos(pos, posTimer, 0x10000, 0, 0.0f, NULL, NULL);
}

void PanoramaCameraPage::FlashShutterPlane()
{
	Widget *plane = FindChild(IDParam("", RCO_PLANE_CAMERA_SHUTTER), 0);
	SetWidgetVisibleAnimated(plane, true, 200.0004f);
}

void PanoramaCameraPage::HideShutterPlane()
{
	Widget *plane = FindChild(IDParam("", RCO_PLANE_CAMERA_SHUTTER), 0);
	SetWidgetVisibleAnimated(plane, false, 200.0004f);
}

void PanoramaCameraPage::SetProgress(float value)
{
	ProgressBar *bar = NULL;
	if (FindChild(IDParam("", RCO_PROGRESS_BAR), 0) != NULL &&
	    FindChild(IDParam("", RCO_PROGRESS_BAR), 0)->IsInherit(ProgressBar::TypeName()))
		bar = (ProgressBar *)FindChild(IDParam("", RCO_PROGRESS_BAR), 0);
	if (bar != NULL)
		bar->SetValue(value, true, ProgressBar::BAR_FORE);
}

void PanoramaCameraPage::ShowProgressBar()
{
	Widget *w = FindChild(IDParam("", RCO_PROGRESS_ROOT), 0);
	SetWidgetVisibleAnimated(w, true, 100.0002f);
}

void PanoramaCameraPage::HideProgressBar()
{
	Widget *w = FindChild(IDParam("", RCO_PROGRESS_ROOT), 0);
	if (w == NULL)
		return;
	paf::Timer *timer = new paf::Timer();
	if (timer != NULL)
		timer->InitTimer(200.0004f, 0, 0, -1, NULL);
	w->m_transition_complete = false;
	w->m_transition = 0xff;
	w->DoTransitionReverse_core(timer != NULL ? timer->GetTotalTime() : 0.0f, true);
	ScePafWidget_4588699E(w, timer, 2, 0.0f, NULL);
}

void PanoramaCameraPage::Tick()
{
	if (!DialogPage::IsOpen())
		return;
	if (static_cast<uint32_t>(m_viewMode) <= 1u)
		UpdateShutterButtonState();
	if ((m_flags & FLAG_CLOSING_TIMER_2) == 0)
		HideProgressBar();
	m_sensorTickCounter++;
	if (m_sensorTickCounter >= m_sensorTickInterval) {
		m_sensorTickCounter = 0;
		if (m_viewMode == VIEW_MODE_CAPTURE)
			UpdateLocationIcon();
	}
	m_mediaCheckCounter++;
	if (m_mediaCheckCounter >= m_mediaCheckInterval) {
		m_mediaCheckCounter = 0;
		if ((m_flags & 0x01901200u) != 0 || m_viewMode == VIEW_MODE_PREVIEW) {
			if ((m_flags & FLAG_LOC_NO_DATA) != 0)
				XuiPowerTick(5);
		} else {
			XuiPowerTick(0);
		}
	}
}

struct PanoramaDevctlSpaceInfo {
	uint64_t totalBytes;
	uint64_t freeBytes;
	uint64_t reserved;
};

static __attribute__((noinline)) int GetDevFreeSpace(const char *dev, uint64_t *outTotal,
						     uint64_t *outFree)
{
	PanoramaDevctlSpaceInfo info;
	sceClibMemset(&info, 0, sizeof(info));
	int ret = sceIoDevctl(dev, 0x3001u, NULL, 0, &info, sizeof(info));
	if (ret == 0) {
		*outTotal = info.totalBytes;
		*outFree = info.freeBytes;
	}
	return ret;
}

extern "C" int sceKernelGetSystemSwVersion(void *param);

class PanoramaPsButtonLockJobItem : public job::JobItem {
public:
	PanoramaPsButtonLockJobItem(int unlock)
		: job::JobItem("ScePanoramaPsButtonLockJobItem", NULL),
		  m_unlock(unlock)
	{
	}

	virtual ~PanoramaPsButtonLockJobItem()
	{
	}

	virtual int Run()
	{
		XuiShellUtilScope scope("CameraTakePicture");
		if (m_unlock != 0)
			XuiShellUtilUnlockPsButton();
		else
			XuiShellUtilLockPsButton();
		return 0;
	}

	virtual void Finish(int result)
	{
		(void)result;
	}

	int m_unlock;
};

class PanoramaMediaConfirmationJobItem : public common::SlotJobItem {
public:
	PanoramaMediaConfirmationJobItem()
		: common::SlotJobItem("ScePanoramaMediaConfirmationJobItem", NULL),
		  m_freeBytes(0),
		  m_result(0)
	{
	}

	virtual ~PanoramaMediaConfirmationJobItem()
	{
	}

	virtual int Run()
	{
		uint64_t totalBytes = 0;
		uint64_t freeBytes = 0;
		int ret = GetDevFreeSpace("ux0:", &totalBytes, &freeBytes);
		if (ret != 0)
			return -1;
		m_freeBytes = (int64_t)freeBytes;
		return 0;
	}

	virtual void Finish(int result)
	{
		m_result = result;
		common::SlotJobItem::Finish(result);
	}

	int64_t m_freeBytes;
	int m_result;
};

static char s_panoramaFwVersion[28];
static bool s_panoramaFwVersionLoaded = false;

static __attribute__((noinline)) const char *GetPanoramaFwVersionString()
{
	if (!s_panoramaFwVersionLoaded) {
		struct SwVersionParam {
			SceSize size;
			char versionString[28];
			uint32_t versionInt;
			uint32_t flags;
		} fwInfo;
		sce_paf_memset(&fwInfo, 0, sizeof(fwInfo));
		fwInfo.size = sizeof(fwInfo);
		if (sceKernelGetSystemSwVersion(&fwInfo) != 0) {
			s_panoramaFwVersion[0] = '\0';
		} else if (sce_paf_strlen(fwInfo.versionString) != 0) {
			sce_paf_strncpy(s_panoramaFwVersion, fwInfo.versionString,
					sizeof(s_panoramaFwVersion));
			s_panoramaFwVersion[sizeof(s_panoramaFwVersion) - 1] = '\0';
		}
		s_panoramaFwVersionLoaded = true;
	}
	return s_panoramaFwVersion;
}

void PanoramaCameraPage::StartContentConfirmationJob()
{
	m_jobSlots.Cancel(JOB_SLOT_MAX_COUNT);
	common::SharedPtr<job::JobItem> item(new PanoramaContentConfirmationJobItem());
	job::JobQueue *queue = PanoramaJobQueueGet(3);
	if (item.get() != NULL && queue != NULL)
		m_jobSlots.Enqueue(JOB_SLOT_MAX_COUNT, queue, item);
}

void PanoramaCameraPage::StartMediaConfirmationJob(bool force)
{
	if (m_jobSlots.Contains(JOB_SLOT_FREE_SPACE) && !force)
		return;
	m_jobSlots.Cancel(JOB_SLOT_FREE_SPACE);
	bool enqueued = false;
	common::SharedPtr<job::JobItem> item(new PanoramaMediaConfirmationJobItem());
	job::JobQueue *queue = PanoramaJobQueueGet(3);
	if (item.get() != NULL && queue != NULL &&
	    m_jobSlots.Enqueue(JOB_SLOT_FREE_SPACE, queue, item) == 0) {
		enqueued = true;
	}
	uint32_t oldFlags = m_flags;
	if (enqueued) {
		if (!force)
			return;
		m_flags = (oldFlags & ~0x30u) | 0x10u;
	} else {
		m_freeSpace = -1;
		m_flags = oldFlags & ~0x30u;
	}
	if (m_flags != oldFlags) {
		ShowMcFullOverlay();
		UpdateShutterButtonState();
		UpdateControlsVisibility();
	}
}

void PanoramaCameraPage::EnqueueShutterSound()
{
	if (m_plugin == NULL)
		return;
	m_jobSlots.Cancel(JOB_SLOT_SHUTTER_SOUND);
	common::SharedPtr<job::JobItem> item(new PanoramaShutterSoundJob(m_plugin));
	job::JobQueue *queue = PanoramaJobQueueGet(2);
	if (item.get() != NULL && queue != NULL)
		m_jobSlots.Enqueue(JOB_SLOT_SHUTTER_SOUND, queue, item);
}

void PanoramaCameraPage::FillLocationForCapture(int timeoutMode, void *outInfo)
{
	SpaceSensorLocationInfo *loc = (SpaceSensorLocationInfo *)outInfo;
	*loc = m_spaceSensor.GetLocation();
	if (SpaceSensorManager::IsValidCoordinates(loc->latitude, loc->longitude)) {
		m_captureHeading = m_spaceSensor.GetHeading(timeoutMode);
	} else {
		ResetCaptureLocation(loc);
		m_captureHeading = kInvalidCoordFloat;
	}
	if (m_motionEnabled)
		m_captureOrientation = TranslateOrientationToExif(GetMotionOrientation());
	else
		m_captureOrientation = 1;
}

int PanoramaCameraPage::TriggerCapture()
{
	uint32_t flags = m_flags;

	if ((flags & FLAG_MEDIA_UNAVAILABLE) != 0)
		return 1;
	if ((flags & FLAG_FREE_SPACE_LOW) != 0)
		return 1;
	if ((flags & FLAG_MODE_MENU_OPEN) != 0)
		return 1;

	if (m_viewMode == VIEW_MODE_CAPTURE) {
		if (FindCameraView() != NULL)
			FillLocationForCapture(2, &m_captureLocation);
		m_viewMode = VIEW_MODE_STITCHING;
		UpdateViewVisibility();
	}
	if (m_contentCount >= PANORAMA_MAX_CAPTURE_COUNT)
		return PANORAMA_ERR_MAX_COUNT;

	EnqueueShutterSound();
	if (FindCameraView() != NULL) {
		int ret = 0;
		SceStitcherCoreAdapter_F4A7A167(&ret);
		SceStitchAdapter_1ED1764A(&ret);
		int targetCount = 0;
		int curCount = 0;
		SceStitcherCoreAdapter_8DBE8E7B(&ret, &targetCount);
		SceStitcherCoreAdapter_19FC4CE6(&ret, &curCount);
		if (curCount == targetCount) {
			m_isPortraitStitch = (m_selectedCaptureMode == CAPTURE_MODE_VERTICAL);
			if (m_selectedCaptureMode != CAPTURE_MODE_VERTICAL)
				SceStitcherCoreAdapter_3A34578A(
					&ret, reinterpret_cast<uint8_t *>(&m_isPortraitStitch));
			int checkCount = 0;
			SceStitcherCoreAdapter_19FC4CE6(&ret, &checkCount);
			if (checkCount == 1)
				m_isPortraitStitch = false;
			SceStitchAdapter_E74CFAC8(&ret, m_isPortraitStitch, m_captureMode);
			m_viewMode = VIEW_MODE_WAIT_RESULT;
			UpdateWidgetModeMasks();
			UpdateViewVisibility();
		}
		m_flags &= ~(FLAG_SHUTTER_ANIM_DONE | FLAG_NEED_MEDIA_RECHECK | FLAG_SHUTTER_LOCKED);

		Plane *shutter = FindTypedChildByHash<Plane>(this, RCO_PLANE_CAMERA_SHUTTER);
		if (shutter != NULL) {
			shutter->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.75f), NULL, 0x10001, 2, 0.0f,
					  NULL, NULL);
			paf::Timer *t = new paf::Timer();
			if (t != NULL)
				t->InitTimer(800.0016f, 0, 0, -1, NULL);
			shutter->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), t, 0x10001, 0, 0.0f,
					  ShutterFlashDoneCB, this);
		}
		UpdateControlsVisibility();
		UpdateWidgetModeMasks();
		return 0;
	}
	return 1;
}

void PanoramaCameraPage::ShowResultPreview()
{
	int ret = 0;
	SphereMapWidget *sm = FindSphereMapWidget();
	if (sm == NULL)
		return;
	StitchResultDataOut resultData;
	memset(&resultData, 0, sizeof(resultData));
	SceStitchAdapter_98FB5940(&ret, &resultData);
	if (ret != 0) {
		GuiDialogParam dparam;
		dparam.plugin = m_plugin;
		dparam.textId = IDParam("", RCO_STR_CREATE_FAILED_BODY);
		m_errorDialog.Open(dparam);
		SceStitchAdapter_767869AD(&ret);
		SceStitcherCoreAdapter_D2398A5A(&ret);
		m_isPortraitStitch = false;
		m_cancelDialogOpen = false;
		m_stitchFinished = false;
		SetProgress(0.0f);
		m_viewMode = VIEW_MODE_CAPTURE;
		UpdateWidgetModeMasks();
		UpdateViewVisibility();
		return;
	}

	intrusive_ptr<Surface> surf(new Surface(
		(int)resultData.m_width, (int)resultData.m_height,
		ImageMode_RGBA8888, ImageOrder_Linear, 1,
		resultData.m_buffer, 0, 1, false));
	sm->SetTexture(surf);
	math::v2 startPos(resultData.m_ratioX, resultData.m_ratioY);
	math::v2 baseUV(0.0f, resultData.m_startPosRatio);
	sm->SetBaseParam(startPos, baseUV);
	sm->Reset();
	m_previewZoomThreshold = (resultData.m_width >= 1200 && resultData.m_height >= 900)
					 ? 1.0f
					 : 0.5f;
	sm->SetZoom(m_previewZoomThreshold);
	ApplySphereInitialOrientation(&startPos);
	m_viewMode = VIEW_MODE_PREVIEW;
	UpdateWidgetModeMasks();
	UpdateViewVisibility();

	StitchPreviewImageOut previewImg;
	memset(&previewImg, 0, sizeof(previewImg));
	SceStitchAdapter_E5387BD3(&ret, &previewImg);
	if (ret == 0) {
		intrusive_ptr<Surface> saveSurf(new Surface(
			(int)previewImg.m_width, (int)previewImg.m_height,
			ImageMode_RGBA8888, ImageOrder_Linear, 1,
			previewImg.m_buffer, 0, 1, false));
		PanoramaSaveInfo saveInfo;
		if (QuerySaveInfo(&saveInfo) >= 0)
			SavePanoramaImage(&saveSurf, &saveInfo);
	}
	StitchStatusOut status;
	memset(&status, 0, sizeof(status));
	SceStitchAdapter_8552C241(&ret, &status);
	if (ret == 0 && status.m_progress > 0) {
		SetTimer(GetRoot(), 3000.006f, 2);
		m_flags |= FLAG_CLOSING_TIMER_2;
		ShowProgressBar();
	}
}

void PanoramaCameraPage::ShowCancelConfirmDialog()
{
	if (m_cancelConfirmDialog.IsOpen())
		return;
	m_cancelConfirmDialog.AddListener(this);
	GuiDialogParam param;
	param.plugin = m_plugin;
	param.textId = IDParam("", RCO_STR_CANCEL_CREATE);
	m_cancelConfirmDialog.Open(param);
	int ret = 0;
	SceStitchAdapter_814E7792(&ret, true);
}

void PanoramaCameraPage::HandleCancelConfirmResult(int event)
{
	m_cancelConfirmDialog.RemoveListener(this);
	if (event == 3) {
		m_cancelDialogOpen = true;
		GuiDialogParam param;
		param.plugin = m_plugin;
		param.textId = IDParam("", RCO_STR_WAIT);
		m_waitDialog.Open(param);
		if (m_viewMode == VIEW_MODE_WAIT_RESULT) {
			CameraViewWidget *cv = FindCameraView();
			if (cv != NULL)
				cv->SetMode(CameraViewWidget::MODE_DELETING);
			int ret = 0;
			SceStitchAdapter_00DED868(&ret);
		}
	} else if (event == 4) {
		m_cancelDialogOpen = false;
		int ret = 0;
		SceStitchAdapter_814E7792(&ret, false);
		if (m_viewMode == VIEW_MODE_WAIT_RESULT && m_stitchFinished)
			ShowResultPreview();
	}
}

void PanoramaCameraPage::HandleDialogResult(EventDispatcher *sender, int event)
{
	if (sender == &m_locationEnableDialog) {
		m_spaceSensor.CancelLocation(0);
	} else if (sender == &m_locationWarnDialog) {
		m_flags &= ~FLAG_LOC_ERROR_OPEN;
		FlashShutterPlane();
		UpdateControlsVisibility();
	} else if (sender == &m_locationRetryDialog) {
		if (event == 6 && m_spaceSensor.RequestLocation(LocationCB, this, 1) == 0)
			m_flags |= FLAG_LOC_NO_DATA;
		if ((m_flags & FLAG_LOC_NO_DATA) == 0)
			FlashShutterPlane();
		m_flags &= ~FLAG_LOC_ERROR_OPEN;
		UpdateControlsVisibility();
	}
}

void PanoramaCameraPage::HandlePhotoButtonEvent(int event, const int64_t *recordId)
{
	if (event != 0 || (m_flags & PANORAMA_INPUT_BLOCK_MASK) != 0)
		return;
	int64_t mrid = recordId != NULL ? *recordId : -1;
	uint32_t payload[3] = { (uint32_t)mrid, (uint32_t)(mrid >> 32), 0 };
	Notify(7, payload);

	common::SharedPtr<job::JobItem> item(
		new PanoramaPhotoSurfaceLoadJob(mrid, m_surfacePool, 0, "LoadLastShotJob"));
	job::JobQueue *queue = PanoramaJobQueueGet(2);
	if (item.get() != NULL && queue != NULL)
		m_jobSlots.Enqueue(JOB_SLOT_LOAD_LAST_SHOT, queue, item);
}

void PanoramaCameraPage::HandleLocationCallback(int result)
{
	switch (result) {
	case 0: {
		Framework *fw = Framework::Instance();
		if (fw != NULL)
			fw->PlayCommonSE(1, 1.0f, false);
		GuiDialogParam param;
		param.plugin = m_plugin;
		param.textId = IDParam("", RCO_STR_OBTAINING_LOCATION);
		if (m_locationWaitDialog.Open(param) != 0)
			m_spaceSensor.StopConfirmDialog();
		UpdateControlsVisibility();
		break;
	}
	case 1:
	case 6:
		m_flags &= ~(FLAG_LOC_NO_DATA | FLAG_LOC_ERROR_OPEN);
		m_locationWaitDialog.Close();
		HideShutterPlane();
		UpdateControlsVisibility();
		break;
	case 4: {
		m_flags &= ~FLAG_LOC_NO_DATA;
		Framework *fw = Framework::Instance();
		if (fw != NULL)
			fw->PlayCommonSE(13, 1.0f, false);
		GuiDialogParam param;
		param.plugin = m_plugin;
		param.textId = IDParam("", RCO_STR_LOCATION_PERMISSION);
		if (m_locationEnableDialog.Open(param) != 0) {
			m_flags &= ~FLAG_LOC_ERROR_OPEN;
			HideShutterPlane();
		} else {
			m_flags |= FLAG_LOC_ERROR_OPEN;
		}
		UpdateControlsVisibility();
		break;
	}
	default: {
		m_flags &= ~FLAG_LOC_NO_DATA;
		m_locationWaitDialog.Close();
		if (result != 5) {
			Framework *fw = Framework::Instance();
			if (fw != NULL)
				fw->PlayCommonSE(13, 1.0f, false);
		}
		GuiDialogParam param;
		param.plugin = m_plugin;
		uint32_t msgId = (SpaceSensorLocationGetDeviceStatus() == 1)
					 ? RCO_STR_LOCATION_FAILED_WIFI
					 : RCO_STR_LOCATION_FAILED;
		param.textId = IDParam("", msgId);
		if (m_locationWarnDialog.Open(param) != 0) {
			m_flags &= ~FLAG_LOC_ERROR_OPEN;
			HideShutterPlane();
		} else {
			m_flags |= FLAG_LOC_ERROR_OPEN;
		}
		UpdateControlsVisibility();
		break;
	}
	}
}

void PanoramaCameraPage::HandleJobRemoved(uint32_t slot, common::SharedPtr<job::JobItem> item)
{
	switch (slot) {
	case JOB_SLOT_FREE_SPACE: {
		PanoramaMediaConfirmationJobItem *job =
			(PanoramaMediaConfirmationJobItem *)item.get();
		uint32_t oldFlags = m_flags;
		m_flags &= ~0x10u;
		if (job != NULL && job->m_result == 0) {
			int64_t freeBytes = job->m_freeBytes;
			if ((uint64_t)freeBytes > 0x7FFFFFFFFFFFFFFFULL)
				freeBytes = 0x7FFFFFFFFFFFFFFFULL;
			m_freeSpace = freeBytes;
			if (freeBytes >= 0 && freeBytes < 0x100000)
				m_flags |= FLAG_FREE_SPACE_LOW;
			else
				m_flags &= ~FLAG_FREE_SPACE_LOW;
			if (m_flags != oldFlags) {
				ShowMcFullOverlay();
				UpdateControlsVisibility();
			}
		} else {
			m_freeSpace = -1;
			m_flags &= ~FLAG_FREE_SPACE_LOW;
			if (m_flags != oldFlags) {
				ShowMcFullOverlay();
				UpdateControlsVisibility();
			}
		}
		break;
	}
	case JOB_SLOT_MAX_COUNT: {
		PanoramaContentConfirmationJobItem *job =
			(PanoramaContentConfirmationJobItem *)item.get();
		if (job != NULL && job->m_result == 0)
			m_contentCount = job->m_count;
		else
			m_contentCount = 0;
		break;
	}
	case JOB_SLOT_MEDIA_CONFIRM:
		if ((m_flags & FLAG_MEDIA_UNAVAILABLE) != 0)
			m_flags |= FLAG_NEED_MEDIA_RECHECK;
		StartMediaConfirmationJob(true);
		StartContentConfirmationJob();
		m_photoButton.Refresh();
		break;
	case JOB_SLOT_LOAD_LAST_SHOT: {
		PanoramaPhotoSurfaceLoadJob *job =
			(PanoramaPhotoSurfaceLoadJob *)item.get();
		SphereMapWidget *sm = FindSphereMapWidget();
		if (sm != NULL) {
			sm->SetTexture(job->GetSurface());
			int status = job->m_makerNote.status;
			math::v2 startPos(job->m_makerNote.ratio);
			float startPosRatio = job->m_makerNote.startPosRatio;
			int mode = job->m_makerNote.mode;
			if (status == 0) {
				if (mode == 1 || mode == 4)
					m_isPortraitStitch = true;
				sm->Reset();
				math::v2 baseUV(0.0f, startPosRatio);
				sm->SetBaseParam(startPos, baseUV);
				bool large = job->GetSurface()->GetWidth() >= 1200 &&
					     job->GetSurface()->GetHeight() >= 900;
				m_previewZoomThreshold = large ? 1.0f : 0.5f;
				sm->SetZoom(m_previewZoomThreshold);
				baseUV = startPos;
				ApplySphereInitialOrientation(&baseUV);
			} else {
				sm->UpdateAspect();
			}
			m_viewMode = VIEW_MODE_PREVIEW;
			UpdateWidgetModeMasks();
			UpdateViewVisibility();
		}
		break;
	}
	default:
		break;
	}
}

void PanoramaCameraPage::HandlePadForSphereMap(const inputdevice::pad::Data *data,
					       const inputdevice::pad::Data *pre)
{
	(void)pre;
	float speed = 0.1f;
	float step = 0.05f;
	CameraViewWidget *cv = FindCameraView();
	if (cv->m_show_a_sum >= kWidgetActiveAlpha &&
	    m_viewMode == VIEW_MODE_WAIT_RESULT) {
		speed = 0.05f;
		step = 0.025f;
	}
	float dx = 0.0f;
	float dy = 0.0f;
	if (data->lx > 0xD0)
		dy = -speed * ((float)(data->lx - 0xD0) / 47.0f);
	else if (data->lx < 0x30)
		dy = speed * ((float)(0x30 - data->lx) / 48.0f);

	if (data->ly < 0x30)
		dx = speed * ((float)(0x30 - data->ly) / 48.0f);
	else if (data->ly > 0xD0)
		dx = -speed * ((float)(data->ly - 0xD0) / 47.0f);

	if (data->buttons == 8)
		dy -= step;
	if (data->buttons == 4)
		dy += step;
	if (data->buttons == 1)
		dx += step;
	if (data->buttons == 2)
		dx -= step;

	math::v3 delta(dx, dy, 0.0f);
	SphereMapWidget *sm = FindSphereMapWidget();
	if (sm->m_show_a_sum >= kWidgetActiveAlpha)
		sm->SetEulerDelta(sm->GetEulerDelta() + delta);
	if (cv->m_show_a_sum >= kWidgetActiveAlpha &&
	    m_viewMode == VIEW_MODE_WAIT_RESULT) {
		cv->SetEulerOffset(cv->GetEulerOffset() + delta);
	}
}

void PanoramaCameraPage::HandlePinchZoom(const inputdevice::pad::Data *data,
					 const inputdevice::pad::Data *pre)
{
	(void)pre;
	SphereMapWidget *sm = FindSphereMapWidget();
	if (sm == NULL)
		return;
	float zoom = sm->GetZoom();
	if (data->ry < 0x30) {
		zoom -= ((float)(0x30 - data->ry) / 48.0f) * 0.1f;
		zoom = (zoom > kZoomMin) ? zoom : kZoomMin;
	} else if (data->ry > 0xD0) {
		zoom += ((float)(data->ry - 0xD0) / 47.0f) * 0.1f;
		zoom = (zoom < kZoomMax) ? zoom : kZoomMax;
	}
	sm->SetZoom(zoom);
}

void PanoramaCameraPage::ApplySphereInitialOrientation(const math::v2 *startPos)
{
	SphereMapWidget *sm = FindSphereMapWidget();
	if (sm == NULL)
		return;
	int ret = 0;
	float devX = 0.0f, devY = 0.0f, devZ = 0.0f;
	SceStitcherCoreAdapter_50849597(&ret, &devX, &devY, &devZ);
	if (ret != 0)
		return;

	float hx = devX * 0.5f;
	float hy = devY * 0.5f;
	float hz = devZ * 0.5f;
	math::quaternion qx(sce_paf_sinf(hx), 0.0f, 0.0f, sce_paf_cosf(hx));
	math::quaternion qy(0.0f, sce_paf_sinf(hy), 0.0f, sce_paf_cosf(hy));
	math::quaternion qz(0.0f, 0.0f, sce_paf_sinf(hz), sce_paf_cosf(hz));

	float yaw = kHalfPi - (startPos->extract_x() * 0.5f) * kTwoPi;
	math::quaternion tiltQ(0.0f, 0.0f, 0.0f, 1.0f);
	if (m_isPortraitStitch)
		tiltQ = math::quaternion(0.0f, 0.0f, sce_paf_sinf(kQuarterPiNeg), sce_paf_cosf(kQuarterPiNeg));

	math::quaternion startQ = math::quaternion::FromEulerAnglesYXZ(
		math::v3(0.0f, yaw, 0.0f));
	int orient = GetScreenOrientation();
	math::quaternion devQ;
	if (orient >= 5 && orient <= 6)
		devQ = ((qy * qx) * qz) * tiltQ;
	else
		devQ = (qy * qx) * tiltQ;
	math::matrix devMat = devQ.toMatrix(0.0001f);
	math::matrix startMat = startQ.toMatrix(0.0001f);
	sm->SetMatrices(devMat, startMat);
}

int PanoramaCameraPage::QuerySaveInfo(void *outSaveInfo)
{
	PanoramaSaveInfo *info = (PanoramaSaveInfo *)outSaveInfo;
	int ret = 0;
	float rx = 0.0f, ry = 0.0f, startRatio = 0.0f;
	SceStitchAdapter_B5BC5021(&ret, &rx, &ry, &startRatio);
	if (ret != 0)
		return -1;
	int curCount = 0;
	SceStitcherCoreAdapter_19FC4CE6(&ret, &curCount);
	if (curCount == 1) {
		info->mode = 3;
	} else {
		switch (m_captureMode) {
		case CAPTURE_MODE_HORIZONTAL:
			info->mode = 0;
			break;
		case CAPTURE_MODE_VERTICAL:
			info->mode = 1;
			break;
		case CAPTURE_MODE_TALL_WIDE:
			info->mode = m_isPortraitStitch ? 4 : 2;
			break;
		case CAPTURE_MODE_OMNIDIRECTIONAL:
		case CAPTURE_MODE_FREEFORM:
			info->mode = m_isPortraitStitch ? 4 : 3;
			break;
		default:
			info->mode = 0;
			break;
		}
	}
	info->ratioX = rx;
	info->ratioY = ry;
	info->startPosRatio = startRatio;
	return 0;
}

int PanoramaCameraPage::SavePanoramaImage(intrusive_ptr<Surface> *surface, void *saveInfo)
{
	if (FindCameraView() == NULL)
		return 0;
	if (surface == NULL || surface->get() == NULL)
		return 1;

	PanoramaSaveInfo *info = (PanoramaSaveInfo *)saveInfo;
	CameraLocationInfo locInfo;
	sce_paf_memcpy(&locInfo, &m_captureLocation, sizeof(locInfo));
	locInfo.heading = m_captureHeading;
	locInfo.exifOrientation = 1;

	CameraFrameInfo frameInfo;
	frameInfo.cropWidth = (int)(*surface)->GetWidth();
	frameInfo.cropHeight = (int)(*surface)->GetHeight();

	CameraPhotoMeta meta;
	meta.make = "Sony Interactive Entertainment Inc.";
	meta.model = "PlayStation(R)Vita";
	const char *fwVer = GetPanoramaFwVersionString();
	if (fwVer != NULL)
		meta.software = fwVer;

	PictureMakerNote makerNote;
	char modeBuf[16];
	sce_paf_snprintf(modeBuf, sizeof(modeBuf), "%d", info->mode);
	makerNote.photoType.Set(string(modeBuf));
	PictureMakerNoteGeoPair pair;
	pair.first = (int32_t)(info->ratioX * 10000.0f);
	pair.second = 10000;
	makerNote.panHorizontalRate.Set(pair);
	pair.first = (int32_t)(info->ratioY * 10000.0f);
	pair.second = 10000;
	makerNote.panVerticalRate.Set(pair);
	pair.first = (int32_t)(info->startPosRatio * 10000.0f);
	pair.second = 10000;
	makerNote.panYawPitchRoll.Set(pair);

	CameraEncodeInput input;
	input.surface = *surface;
	input.frameInfo = &frameInfo;
	input.locationInfo = &locInfo;
	input.photoMeta = &meta;
	input.makerNote = &makerNote;

	CameraEncodeOverlay overlay;
	CameraEncodeOption opt;
	opt.filePath = "photo0:/temp/panorama/camera/panorama.jpg";
	opt.registerToPhotoDb = true;
	opt.jpegCompressionRatio = 25;

	common::SharedPtr<job::JobItem> encodeJob(new ImageEncodeJobItem(input, overlay, opt));
	job::JobQueue *queue = PanoramaJobQueueGetDefault();
	if (encodeJob.get() != NULL && queue != NULL) {
		common::SharedPtr<job::JobItem> lockJob(new PanoramaPsButtonLockJobItem(0));
		common::SharedPtr<job::JobItem> unlockJob(new PanoramaPsButtonLockJobItem(1));
		bool locked = false;
		if (lockJob.get() != NULL && unlockJob.get() != NULL)
			locked = (queue->Enqueue(lockJob) == 0);
		m_jobSlots.Enqueue(JOB_SLOT_MEDIA_CONFIRM, queue, encodeJob);
		if (locked)
			queue->Enqueue(unlockJob);
	}

	ResetCaptureLocation(&m_captureLocation);
	m_captureHeading = kInvalidCoordFloat;
	m_captureOrientation = 0;
	return 0;
}
