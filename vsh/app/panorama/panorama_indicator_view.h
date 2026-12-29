/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): panorama preview indicator widget (indicator_view).
 */
#ifndef PANORAMA_INDICATOR_VIEW_H
#define PANORAMA_INDICATOR_VIEW_H

#include <stdint.h>
#include <widget/w_plane.h>

class IndicatorView : public paf::ui::Plane {
public:
	enum LayoutMode {
		LAYOUT_HORIZONTAL = 0,
		LAYOUT_VERTICAL = 1,
		LAYOUT_SQUARE = 2,
		LAYOUT_FULL_360 = 3,
		LAYOUT_WIDE_360 = 4
	};

	IndicatorView(paf::ui::Widget *parent, paf::ui::Widget::CreateParam *param);
	virtual ~IndicatorView();

	virtual bool IsInherit(const char *type) const;
	virtual char *GetTypeName() const;
	virtual void DestroyWidget();
	virtual void Update();
	virtual int32_t OnDraw(paf::graph::DrawInfo &info);

	void SetLayoutMode(int mode);

	static const char *WidgetType();
	static const char m_widget_type[];

private:
	int m_unused0;
	int m_unused1;
	int m_unused2;
	int m_layoutMode;
};

#endif /* PANORAMA_INDICATOR_VIEW_H */
