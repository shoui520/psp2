/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): main panorama capture & preview page.
 */
#ifndef PANORAMA_CAMERA_PAGE_H
#define PANORAMA_CAMERA_PAGE_H

#include <stdint.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <math/using_vectormath/v2.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <vsh/cdlg/src/cameraimport_dialog/src/motion_listener.h>
#include <vsh/cdlg/src/photoreview_dialog/src/dialog_page.h>
#include <vsh/cdlg/src/photoreview_dialog/src/event_dispatcher.h>
#include <vsh/cdlg/src/photoreview_dialog/src/gesture_handler.h>
#include <vsh/cdlg/src/photoreview_dialog/src/gui_dialog.h>
#include <vsh/cdlg/src/photoreview_dialog/src/input_listener.h>
#include "panorama_location_dialog.h"
#include "panorama_mem_block.h"
#include "panorama_photo_button.h"
#include "panorama_settings.h"
#include "panorama_space_sensor.h"

class CameraViewWidget;
class GuideArrowView;
class GuideView;
class IndicatorView;
class SphereMapWidget;

struct PanoramaSettingsBinding {
	PanoramaSettings *settings;
	int mode;

	int Load(PanoramaSettings *s);
	int Save();
};

class PanoramaCameraPage : public EventDispatcher,
			   public EventListener,
			   public DialogPage,
			   public GestureHandler,
			   public InputHandler,
			   public MotionHandler {
public:
	enum ViewMode {
		VIEW_MODE_CAPTURE = 0,
		VIEW_MODE_STITCHING = 1,
		VIEW_MODE_WAIT_RESULT = 2,
		VIEW_MODE_PREVIEW = 3
	};

	enum CaptureMode {
		CAPTURE_MODE_HORIZONTAL = 0,
		CAPTURE_MODE_VERTICAL = 1,
		CAPTURE_MODE_TALL_WIDE = 2,
		CAPTURE_MODE_OMNIDIRECTIONAL = 3,
		CAPTURE_MODE_FREEFORM = 4,
		CAPTURE_MODE_FREEFORM_ALIAS = 5
	};

	enum JobSlot {
		JOB_SLOT_SHUTTER_SOUND = 0,
		JOB_SLOT_FREE_SPACE = 1,
		JOB_SLOT_MAX_COUNT = 2,
		JOB_SLOT_MEDIA_CONFIRM = 3,
		JOB_SLOT_LOAD_LAST_SHOT = 4,
		JOB_SLOT_COUNT = 6
	};

	enum PageFlags {
		FLAG_SHUTTER_ANIM_DONE = (1u << 0),
		FLAG_NEED_MEDIA_RECHECK = (1u << 1),
		FLAG_MEDIA_UNAVAILABLE = (1u << 2),
		FLAG_SHUTTER_LOCKED = (1u << 3),
		FLAG_FREE_SPACE_LOW = (1u << 5),
		FLAG_FADING_SHUTTER = (1u << 7),
		FLAG_SHOW_CONTROLS = (1u << 8),
		FLAG_PAGE_ACTIVE = (1u << 9),
		FLAG_OPENING = (1u << 10),
		FLAG_CLOSING = (1u << 11),
		FLAG_MODE_MENU_OPEN = (1u << 12),
		FLAG_LOC_CONFIRM_OPEN = (1u << 20),
		FLAG_LOC_NO_DATA = (1u << 23),
		FLAG_LOC_ERROR_OPEN = (1u << 24),
		FLAG_CLOSING_TIMER_1 = (1u << 25),
		FLAG_CLOSING_TIMER_2 = (1u << 26)
	};

	PanoramaCameraPage(paf::Plugin *plugin, const paf::IDParam &id,
			   const paf::Plugin::PageOpenParam &openParam);
	virtual ~PanoramaCameraPage();

	/* DialogPage overrides */
	virtual int OnCreate();
	virtual int OnDestroy();
	virtual int Open();
	virtual int Close();
	virtual int HideCurrentView();
	virtual int Activate();
	virtual bool IsOpen();

	virtual void ShowPage();
	virtual void HidePage();
	virtual void HandleOpenAnimDone();
	virtual void HandleCloseAnimDone();

	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	/* EventListener override */
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnCameraBodyTap(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture05(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnCameraViewReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnStitcherEvent(int event, int param);

	/* InputHandler override */
	virtual void OnPadInput(const paf::inputdevice::pad::Data *data,
				const paf::inputdevice::pad::Data *pre);

	/* MotionHandler overrides */
	virtual void OnOrientationChanged(int orientation);
	virtual void OnMotionSensorError(int error);

	virtual void OnTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	/* GestureReceiver overrides */
	virtual void OnGesture04(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture13(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture14(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture15(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture0D(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture0E(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture0F(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture10(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture11(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnGesture12(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	/* Controller-facing API */
	int SetSettings(PanoramaSettings *settings);
	int LockInput();
	int UnlockInput();

	static void TickCB(void *userdata);
	static void JobRemovedCB(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item,
				 void *userdata);
	static void LocationCB(void *userdata, int result);
	static void ShutterFadeDoneCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				      void *argA, void *userdata, void *argC);
	static void ShutterFlashDoneCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				       void *argA, void *userdata, void *argC);
	static void OpenAnimDoneCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata);
	static void OnCameraViewReadyCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userdata);
	static void CloseAnimDoneCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userdata);

private:
	void StartSensors();
	void UpdateControlsVisibility();
	void CleanupBeforeClose();
	void UpdateLocationIcon();
	void UpdateCounterText();
	void UpdateModeButtons();
	void UpdateViewVisibility();
	void UpdateIndicatorLayout();
	void UpdateShutterButtonState();
	void UpdateModeButton();
	void UpdateShutterAndDoneButtons();
	void UpdateWidgetModeMasks();
	void ShowMcFullOverlay();
	void UpdateModeMenuCheckmarks();
	void OpenModeMenu();
	void CloseModeMenu();
	void ShowModeMenu();
	void AnimateMenuOut(paf::ui::Widget *widget, const paf::math::v4 &pos, float timeMs,
			    paf::ui::AnimCB onFinished);
	void AnimateMenuIn(paf::ui::Widget *widget, const paf::math::v4 &pos, float timeMs);
	void FlashShutterPlane();
	void HideShutterPlane();
	void SetProgress(float value);
	void ShowProgressBar();
	void HideProgressBar();
	void Tick();
	void StartContentConfirmationJob();
	void StartMediaConfirmationJob(bool force);
	void EnqueueShutterSound();
	void FillLocationForCapture(int timeoutMode, void *outInfo);
	int TriggerCapture();
	void ShowResultPreview();
	void ShowCancelConfirmDialog();
	void HandleCancelConfirmResult(int event);
	void HandleDialogResult(EventDispatcher *sender, int event);
	void HandlePhotoButtonEvent(int event, const int64_t *recordId);
	void HandleLocationCallback(int result);
	void HandleJobRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item);
	void HandlePadForSphereMap(const paf::inputdevice::pad::Data *data,
				   const paf::inputdevice::pad::Data *pre);
	void HandlePinchZoom(const paf::inputdevice::pad::Data *data,
			     const paf::inputdevice::pad::Data *pre);
	void ApplySphereInitialOrientation(const paf::math::v2 *startPos);
	int QuerySaveInfo(void *outSaveInfo);
	int SavePanoramaImage(paf::intrusive_ptr<paf::graph::Surface> *surface, void *saveInfo);

	CameraViewWidget *FindCameraView();
	GuideView *FindGuideView();
	GuideArrowView *FindGuideArrowView();
	IndicatorView *FindIndicatorView();
	SphereMapWidget *FindSphereMapWidget();

	SpaceSensorLocationInfo m_captureLocation;
	float m_captureHeading;
	int m_captureOrientation;
	uint32_t m_flags;
	int m_sensorTickCounter;
	int m_sensorTickInterval;
	int m_mediaCheckCounter;
	int m_mediaCheckInterval;
	int m_uiTickCounter;
	int m_uiTickInterval;
	SpaceSensorManager m_spaceSensor;
	int m_pendingError;
	int m_contentCount;
	GuiSimpleWaitDialog m_locationWaitDialog;
	int64_t m_freeSpace;
	GuiCancelDialog m_locationEnableDialog;
	GuiOkDialog m_locationWarnDialog;
	GuiRetryDialog m_locationRetryDialog;
	paf::common::JobSlots m_jobSlots;
	bool m_motionEnabled;
	int m_captureMode;
	int m_viewMode;
	bool m_isPortraitStitch;
	bool m_stitchFinished;
	bool m_cancelDialogOpen;
	PanoramaMemBlock m_surfacePoolMem;
	paf::graph::SurfacePool *m_surfacePool;
	int m_selectedCaptureMode;
	GuiYesNoDialog m_cancelConfirmDialog;
	GuiSimpleWaitDialog m_waitDialog;
	PanoramaPhotoButton m_photoButton;
	GuiModeHintDialog m_progressDialog;
	GuiTitleInfoDialog m_errorDialog;
	PanoramaSettingsBinding m_settings;
	float m_previewZoomThreshold;
};

#endif /* PANORAMA_CAMERA_PAGE_H */
