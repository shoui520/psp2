/* A page of the manual: its image, or the health warning's text, in a view that zooms. */
#ifndef GAME_MANUAL_MANUAL_PAGE_VISUALIZER_H
#define GAME_MANUAL_MANUAL_PAGE_VISUALIZER_H

#include <stdint.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <graphics/surface/surface.h>
#include <math/math.h>
#include <std/string>
#include <timer/timer.h>
#include <widget/core/animlistener.h>
#include <widget/core/environment.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include "../shell/src/filelist/filelist_internal.h"

class ManualApp;

class ManualPageVisualizer : public filelist::BasicVisualizer {
public:
	typedef paf::common::SharedPtr<paf::File> (*OpenFunc)(const char *path, void *userdata,
							      int32_t *error);

	static const char *TypeName();

	ManualPageVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			     const paf::IDParam &templateId, const paf::IDParam &itemId,
			     int32_t index, ManualApp *app);
	virtual ~ManualPageVisualizer();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void SetIconTexture(paf::ui::Widget *widget,
				    const paf::intrusive_ptr<paf::graph::Surface> &surf,
				    int status);

	virtual void OnTap(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnDoubleTap(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnSizeFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
				    void *widget, void *userdata, void *opt);

	void StartTimer();
	void EnableZoom();
	void DisableZoom();
	void SetZoomLimits(const paf::math::v4 &size);
	void LoadImage(const paf::IDParam &id, const paf::string &path, paf::graph::SurfacePool *pool,
		       const paf::graph::Surface::LoadOption *option, int32_t status);
	void LoadImage(const paf::IDParam &id, OpenFunc openFunc, void *userdata,
		       const paf::string &path, paf::graph::SurfacePool *pool,
		       const paf::graph::Surface::LoadOption *option, int32_t status);
	paf::wstring GetWarningText();
	void Setup();
	void FitImage();
	void SetCellSize(const paf::math::v4 &size);
	void OnLoadError();
	void ClampFocus(paf::math::v2 &focus, const paf::math::rect &view,
			const paf::math::rect &page);

	/* a step of the zoom, and of the page behind the view */
	void ZoomIn();
	void ZoomOut();
	void ScrollUp();
	void ScrollDown();
	void ScrollRight();
	void ScrollLeft();

	void SetScrollFocus();
	void EnableScrollFocus(bool enable);
	void CancelJobs();
	void AnimateSize(const paf::math::v4 &size, const paf::math::v2 &focus,
			 const paf::math::v2 &viewSize, float time);

	void OnTimer(int32_t type);
	void OnTextReady();
	void OnPinchBegin(int32_t type, paf::ui::Handler *self);
	float GetDistance(const paf::math::v4 &a, const paf::math::v4 &b);
	void OnPinch(int32_t type, paf::ui::Handler *self);
	void OnPinchEnd();

	static void OnTapCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void OnDoubleTapCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnSizeFinishedCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				     void *widget, void *userdata, void *opt);
	static void OnTimerCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata);
	static void OnTextReadyCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnPinchBeginCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata);
	static void OnPinchCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata);
	static void OnPinchEndCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata);

	inline bool IsWarningPage() const;

	int32_t m_index;
	ManualApp *m_app;
	bool m_zoomEnabled;
	/* where the view is put back to when the page leaves the screen */
	paf::math::v2 m_defaultFocus;
	bool m_textReady;
	/* the pinch: the touches' distance and where they were */
	float m_pinchDistance;
	paf::math::v4 m_touch0;
	paf::math::v4 m_touch1;
};

#endif
