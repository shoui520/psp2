/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): guide arrow widget (guide_arrow_view).
 */
#ifndef PANORAMA_GUIDE_ARROW_VIEW_H
#define PANORAMA_GUIDE_ARROW_VIEW_H

#include <stdint.h>
#include <math/using_vectormath/v4.h>
#include <widget/w_plane.h>

class GuideArrowView : public paf::ui::Plane {
public:
	GuideArrowView(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param);
	virtual ~GuideArrowView();

	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;
	virtual void DestroyWidget();
	virtual void Update();
	virtual int32_t OnDraw(paf::graph::DrawInfo &info);

	void SetArrowTexture(const paf::intrusive_ptr<paf::graph::Surface> &tex);
	void SetArrowSize(const paf::math::v4 &size);

	static const char *WidgetType();
	static const char m_widget_type[];

private:
	paf::ui::Plane *m_arrowPlane;
};

#endif /* PANORAMA_GUIDE_ARROW_VIEW_H */
