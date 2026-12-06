/*
 * ScePhotoImportDialogPlugin: photo_icon_list_visualizer.cpp
 * PhotoIconListVisualizer and PhotoIconListVisualizerFactory.
 */
#include "photo_icon_list_visualizer.h"
#include <graphics/drawobj/plane_obj.h>
#include <widget/w_image_button.h>

namespace photoimport {

namespace {

static const char kPhotoIconListVisualizerTypeName[] = "photo_icon_list_visualizer";
static const paf::math::v4 kPhotoIconListThumbSize(80.0f, 80.0f, 80.0f, 80.0f);

static paf::graph::PlaneObj *GetIconPlaneObj(paf::ui::Widget *widget, SceInt32 index)
{
	paf::graph::DrawObj *obj = widget->GetDrawObj(index);
	if (obj != NULL && obj->IsInherit(paf::graph::PlaneObj::DrawObjType()))
		return static_cast<paf::graph::PlaneObj *>(obj);
	return NULL;
}

} /* anonymous namespace */

bool PhotoIconListVisualizer::IsInherit(const char *type) const
{
	if (type == kPhotoIconListVisualizerTypeName)
		return true;
	return PhotoListVisualizer::IsInherit(type);
}

const char *PhotoIconListVisualizer::GetTypeName() const
{
	return kPhotoIconListVisualizerTypeName;
}

const char *PhotoIconListVisualizer::TypeName()
{
	return kPhotoIconListVisualizerTypeName;
}

PhotoIconListVisualizer::PhotoIconListVisualizer(
	paf::ui::Widget *parent,
	paf::Plugin *plugin,
	const paf::IDParam &templateId,
	const paf::IDParam &itemId,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 queryType,
	PhotoThumbCache *thumbCache,
	const paf::IDParam &fallbackMsgId,
	const paf::IDParam &iconTextureId)
	: PhotoListVisualizer(parent, plugin, templateId, itemId, accessor,
			      queryType, thumbCache, fallbackMsgId),
	  m_iconTextureId(iconTextureId)
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *button = item->FindChild(
		paf::IDParam("filelist_widget_photo_list_button"), 0);
	if (button == NULL || !button->IsInherit(paf::ui::ImageButton::TypeName()))
		return;

	paf::graph::PlaneObj *plane = GetIconPlaneObj(button, 3);
	if (plane != NULL) {
		paf::math::v4 region(0.0f, 0.0f, 1.0f, 1.0f);
		plane->SetTexRegion(region);
		paf::intrusive_ptr<paf::graph::Surface> tex = m_plugin->GetTexture(m_iconTextureId);
		plane->SetTexture(tex, 0);

		if (plane->m_divide == NULL) {
			paf::graph::PlaneDivide *div = new paf::graph::PlaneDivide();
			if (div != NULL) {
				div->m_div_mode = 0;
				div->m_div_border_ratio_h = paf::math::v2(0.0f, 0.0f);
				div->m_div_border_ratio_v = paf::math::v2(0.0f, 0.0f);
				div->m_div_ratio_stretch = paf::math::v2(0.0f, 0.0f);
			}
			plane->m_divide = div;
		}
		plane->m_divide->m_div_mode = 0;
		plane->m_plane_flags.m_texcoord_dirty = true;
		plane->m_plane_flags.m_mesh_dirty = true;

		plane->SetScaleMode(paf::graph::PlaneObj::SCALE_SURFACE,
				    paf::graph::PlaneObj::SCALE_SURFACE);
		plane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	}

	paf::graph::PlaneObj *bgPlane = GetIconPlaneObj(button, 2);
	if (bgPlane != NULL)
		bgPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

void PhotoIconListVisualizer::StartThumbJob()
{
}

PhotoIconListVisualizerFactory::PhotoIconListVisualizerFactory(
	const PhotoListVisualizerParam &param,
	const paf::IDParam &iconTextureId)
	: PhotoListVisualizerFactory(param),
	  m_iconTextureId(iconTextureId)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> PhotoIconListVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<PhotoIconListVisualizer> vis(
		new PhotoIconListVisualizer(parent, m_param.plugin, m_param.templateId,
					    m_param.itemId, accessor, m_param.queryType,
					    m_param.thumbCache, m_param.fallbackMsgId,
					    m_iconTextureId));
	if (vis.get() != NULL) {
		vis->SetUpdatedCallback(m_param.recordCallback, m_param.recordCallbackArg);
		vis->SetUpdateCallback(m_param.updateCallback, m_param.updateCallbackArg);
		vis->SetCheckChangedCallback(m_param.checkCallback, m_param.checkCallbackArg);
		vis->RequestUpdateEx(m_param.extraColumns,
				     paf::common::SharedPtr<filelist::DBSubQueryProvider>());
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

} /* namespace photoimport */
