/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): capture target guide frame widget (guide_view).
 */
#ifndef PANORAMA_GUIDE_VIEW_H
#define PANORAMA_GUIDE_VIEW_H

#include <stdint.h>
#include <graphics/surface/surface.h>
#include <std/memory>
#include <std/vector>
#include <widget/w_plane.h>

class BasicObj;

class GuideView : public paf::ui::Plane {
public:
	GuideView(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param);
	virtual ~GuideView();

	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;
	virtual void DestroyWidget();
	virtual void Update();
	virtual int32_t OnDraw(paf::graph::DrawInfo &info);

	void SetTextures(const paf::intrusive_ptr<paf::graph::Surface> &normalTex,
			 const paf::intrusive_ptr<paf::graph::Surface> &activeTex);

	static const char *WidgetType();
	static const char m_widget_type[];

private:
	paf::vector<BasicObj *> m_objs;
	paf::intrusive_ptr<paf::graph::Surface> m_normalTex;
	paf::intrusive_ptr<paf::graph::Surface> m_activeTex;
};

#endif /* PANORAMA_GUIDE_VIEW_H */
