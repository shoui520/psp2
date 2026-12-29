/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): camera preview widget (camera_view).
 */
#ifndef PANORAMA_CAMERA_VIEW_H
#define PANORAMA_CAMERA_VIEW_H

#include <stdint.h>
#include <math/using_vectormath/v3.h>
#include <std/vector>
#include <widget/w_plane.h>

class BasicObj;

class CameraViewWidget : public paf::ui::Plane {
public:
	enum EventType {
		EVENT_CAMERA_READY = 0,
		EVENT_READY_TO_CAPTURE = 2,
		EVENT_STITCH_PROGRESS = 3,
		EVENT_STITCH_FINISHED = 4,
		EVENT_DELETE_FINISHED = 5
	};

	enum Mode {
		MODE_IDLE = 0,
		MODE_CAPTURING = 1,
		MODE_STITCHING = 2,
		MODE_DELETING = 4
	};

	typedef void (*CameraViewCallback)(void *userdata, int event, int param);

	CameraViewWidget(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param);
	virtual ~CameraViewWidget();

	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;
	virtual void DestroyWidget();
	virtual void Update();
	virtual int32_t OnDraw(paf::graph::DrawInfo &info);

	void SetCallback(CameraViewCallback cb, void *userdata);
	void SetDrawLivePreview(bool draw);
	void SetMode(int mode);
	void SetEulerOffset(const paf::math::v3 &offset);
	paf::math::v3 GetEulerOffset() const;
	void ResetEulerOffset();

	static const char *WidgetType();
	static const char m_widget_type[];

private:
	CameraViewCallback m_callback;
	void *m_userdata;
	int m_cameraReady;
	BasicObj *m_liveObj;
	paf::vector<BasicObj *> m_photoObjs;
	bool m_drawLivePreview;
	int m_mode;
	paf::math::v3 m_eulerOffset;
};

#endif /* PANORAMA_CAMERA_VIEW_H */
