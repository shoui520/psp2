/*
 * SceVideoImportDialogPlugin: video_icon_list_visualizer.cpp
 * VideoIconListVisualizer, VideoIconListVisualizerFactory, and FormatFileSize.
 */
#include "video_icon_list_visualizer.h"
#include <std/stdio.h>
#include <std/string.h>
#include <common/string_util.h>
#include <graphics/drawobj/plane_obj.h>
#include <widget/w_image_button.h>

namespace videoimport {

namespace {

static const char kVideoIconListVisualizerTypeName[] = "video_icon_list_visualizer";
static const paf::math::v4 kVideoIconListCellSize(80.0f, 80.0f, 80.0f, 80.0f);

static paf::string FormatInt64Str(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return paf::string(buf);
}

static paf::graph::PlaneObj *GetPlaneObj(paf::ui::Widget *widget, SceInt32 index)
{
	paf::graph::DrawObj *obj = widget->GetDrawObj(index);
	if (obj != NULL && obj->IsInherit(paf::graph::PlaneObj::DrawObjType()))
		return static_cast<paf::graph::PlaneObj *>(obj);
	return NULL;
}

} /* anonymous namespace */

bool VideoIconListVisualizer::IsInherit(const char *type) const
{
	if (type == kVideoIconListVisualizerTypeName)
		return true;
	return VideoListVisualizer::IsInherit(type);
}

const char *VideoIconListVisualizer::GetTypeName() const
{
	return kVideoIconListVisualizerTypeName;
}

const char *VideoIconListVisualizer::TypeName()
{
	return kVideoIconListVisualizerTypeName;
}

VideoIconListVisualizer::VideoIconListVisualizer(
	paf::ui::Widget *parent,
	paf::Plugin *plugin,
	const paf::IDParam &templateId,
	const paf::IDParam &itemId,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 queryType,
	SceInt32 limit,
	const paf::IDParam &titleId,
	const paf::IDParam &iconId)
	: VideoListVisualizer(parent, plugin, templateId, itemId, accessor, queryType, limit),
	  m_titleId(titleId),
	  m_iconId(iconId)
{
	paf::ui::ListItem *item = BasicVisualizer::GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *btnWidget =
		item->FindChild(paf::IDParam("filelist_widget_video_list_button"), 0);
	if (btnWidget == NULL || !btnWidget->IsInherit(paf::ui::ImageButton::TypeName()))
		return;

	paf::graph::PlaneObj *iconPlane = GetPlaneObj(btnWidget, 3);
	if (iconPlane != NULL) {
		paf::math::v4 region(0.0f, 0.0f, 1.0f, 1.0f);
		iconPlane->SetTexRegion(region);
		paf::intrusive_ptr<paf::graph::Surface> iconTex =
			m_plugin->GetTexture(m_iconId);
		iconPlane->SetTexture(iconTex, 0);
		if (iconPlane->m_divide == NULL) {
			iconPlane->m_divide = new paf::graph::PlaneDivide();
			if (iconPlane->m_divide != NULL)
				sce_paf_memset(iconPlane->m_divide, 0,
					       sizeof(paf::graph::PlaneDivide));
		}
		iconPlane->m_divide->m_div_mode = 0;
		iconPlane->m_plane_flags.m_texcoord_dirty = true;
		iconPlane->m_plane_flags.m_mesh_dirty = true;
		iconPlane->SetScaleMode(paf::graph::PlaneObj::SCALE_SURFACE,
					paf::graph::PlaneObj::SCALE_SURFACE);
		iconPlane->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	}

	paf::graph::PlaneObj *bgPlane = GetPlaneObj(btnWidget, 2);
	if (bgPlane != NULL)
		bgPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

void VideoIconListVisualizer::UpdateThumbnail()
{
}

void VideoIconListVisualizer::UpdateText()
{
	paf::ui::ListItem *item = GetListItem();
	paf::ui::Widget *btnWidget =
		item->FindChild(paf::IDParam("filelist_widget_video_list_button"), 0);
	if (btnWidget == NULL)
		return;

	paf::string titleUtf8;
	paf::string countUtf8;

	if (m_titleId.GetIDHash() != 0) {
		const wchar_t *wide = m_plugin->GetString(m_titleId);
		paf::wstring wideStr(wide != NULL ? wide : L"");
		paf::common::Utf16ToUtf8(wideStr, &titleUtf8);
	} else {
		titleUtf8 = m_recordAccessor->GetString("substring_title", "-");
		switch (GetCountQueryKind()) {
		case 1:
		case 2:
		case 5:
			if (m_itemCount >= 2)
				countUtf8 = FormatInt64Str(m_itemCount) + " titles";
			else if (m_itemCount == 1)
				countUtf8 = FormatInt64Str(m_itemCount) + " title";
			break;
		case 3:
		case 4:
			if (m_albumCount >= 2)
				countUtf8 = FormatInt64Str(m_albumCount) + " albums";
			else if (m_albumCount == 1)
				countUtf8 = FormatInt64Str(m_albumCount) + " album";
			break;
		default:
			titleUtf8 = FormatInt64Str(m_itemCount) + " album";
			break;
		}
	}

	paf::ui::Button *button = NULL;
	if (btnWidget->IsInherit(paf::ui::Button::TypeName()))
		button = static_cast<paf::ui::Button *>(btnWidget);
	SetVideoListItemText(m_plugin, button, titleUtf8, countUtf8);
}

VideoIconListVisualizerFactory::VideoIconListVisualizerFactory(
	const VideoListVisualizerFactoryParam &param,
	const paf::IDParam &titleId,
	const paf::IDParam &iconId)
	: VideoListVisualizerFactory(param),
	  m_titleId(titleId),
	  m_iconId(iconId)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer>
VideoIconListVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<VideoIconListVisualizer> vis(
		new VideoIconListVisualizer(parent, m_param.plugin, m_param.templateId,
					    m_param.itemId, accessor, m_param.queryType,
					    m_param.limit, m_titleId, m_iconId));
	if (vis.get() != NULL) {
		vis->SetUpdatedCallback(m_param.updatedCb, m_param.updatedCbArg);
		vis->SetCountUpdatedCallback(m_param.countCb, m_param.countCbArg);
		vis->RequestUpdate(m_param.extraColumns);
	}

	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

void FormatFileSize(paf::wstring &out, SceUInt64 bytes)
{
	wchar_t buf[16];
	if (bytes <= 0x9C3C00ULL) {
		sce_paf_swprintf(buf, 16, L"%llu KB", (bytes + 0x3FFULL) >> 10);
	} else if (bytes <= 0x270F00000ULL) {
		sce_paf_swprintf(buf, 16, L"%llu MB", (bytes + 0xFFFFFULL) >> 20);
	} else {
		sce_paf_swprintf(buf, 16, L"%llu GB", (bytes + 0x3FFFFFFFULL) >> 30);
	}
	out = buf;
}

} /* namespace videoimport */
