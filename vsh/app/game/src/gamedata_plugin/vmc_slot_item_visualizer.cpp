#include "vmc_views.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <common/string_util.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/surface/surface.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_image_button.h>
#include <livespace_db/lsdb_keys.h>

extern "C" {
#include <ces/libces/src/JIS/ces_jis_profile.h>
#include <ces/libces/src/MBCS/ces_mbcs_context.h>

int sceCesMbcsStrToUtf8Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			   uint32_t *mbcsLen, uint8_t *utf8buf, uint32_t utf8max,
			   uint32_t *utf8Len);
}

int32_t gamedataDecodePs1Icon(void *outHeader, void *outPixels, const void *rawIconData);

extern void shellSizeText(paf::wstring *text, SceUInt64 size);
extern int32_t gamedataVmcReadIcon(void *vmcHandle, const char *saveName, void *buf, uint32_t size);

static const paf::math::v4 s_vmcSlotDefaultVisualSize(80.0f, 80.0f, 80.0f, 80.0f);
static const char s_vmcSlotVisTypeName[] = "appdata_dirname_item_visualizer";

static const uint32_t kHashPs1IconOverlay = 0x0505DD6Eu;
static const uint32_t kHashPs1IconFrameTex = 0x49468AC5u;
static const uint32_t kHashPs1DefaultIconTex = 0x414FAC00u;

namespace {

class VmcSlotUpdateItemCountJob : public paf::common::SlotJobItem {
public:
	VmcSlotUpdateItemCountJob(const paf::string &dirPath, const VmcSlotEntry &entry,
				  paf::Plugin *plugin)
		: paf::common::SlotJobItem("UpdateItemCountJob", NULL),
		  m_dirPath(dirPath),
		  m_entry(entry),
		  m_extraStr(),
		  m_icon(),
		  m_plugin(plugin)
	{
	}

	virtual ~VmcSlotUpdateItemCountJob() {}

	virtual int32_t Run()
	{
		uint8_t iconHeader[32];
		uint8_t iconPixels[12288];

		void *rawBuf = sce_paf_malloc(0x1E000);
		if (rawBuf != NULL) {
			if (gamedataVmcReadIcon(const_cast<char *>(m_dirPath.c_str()),
						m_entry.dirName, rawBuf, 0x1E000) == 0) {
				gamedataDecodePs1Icon(iconHeader, iconPixels, rawBuf);
				paf::intrusive_ptr<paf::graph::Surface> surf(new paf::graph::Surface(
					m_plugin->m_surface_pool, 16, 16,
					static_cast<ImageMode>(4), static_cast<ImageOrder>(1),
					1, 1, false));
				m_icon = surf;
				m_icon->Copy(0, iconPixels, static_cast<ImageOrder>(1), 0, -1);
			}
			sce_paf_free(rawBuf);
		}
		IsCanceled();
		return 0;
	}

	paf::string m_dirPath;
	VmcSlotEntry m_entry;
	paf::string m_extraStr;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::Plugin *m_plugin;
};

typedef char VmcSlotUpdateItemCountJobSize[sizeof(VmcSlotUpdateItemCountJob) == 0xA4 ? 1 : -1];

} /* anonymous namespace */

bool VmcSlotItemVisualizer::IsInherit(const char *type) const
{
	if (type == s_vmcSlotVisTypeName)
		return true;
	return filelist::BasicVisualizer::IsInherit(type);
}

const char *VmcSlotItemVisualizer::GetTypeName() const
{
	return s_vmcSlotVisTypeName;
}

const char *VmcSlotItemVisualizer::TypeName()
{
	return s_vmcSlotVisTypeName;
}

void VmcSlotItemVisualizer::UpdateText(const VmcSlotEntry *entry)
{
	paf::ui::ListItem *listItem = GetListItem();
	paf::IDParam btnId("filelist_widget_appdata_item_button");
	paf::ui::Widget *btn = listItem->FindChild(btnId, 0);
	if (btn == NULL)
		return;

	paf::string sizeStr;
	paf::wstring titleW;

	SceCesSJisUcsProfile profileBuf[2];
	SceCesMbcsUcsContext cesCtx;
	uint8_t utf8Title[128];
	uint32_t srcLen = 0;
	uint32_t dstLen = 0;

	SceCesSJisUcsProfile *prof = sceCesUcsProfileInitSJis1997Cp932(&profileBuf[0]);
	sceCesMbcsUcsContextInit(&cesCtx, reinterpret_cast<const SceCesMbcsUcsProfile *>(prof));
	sceCesMbcsStrToUtf8Str(&cesCtx, reinterpret_cast<const uint8_t *>(entry->title),
			       sizeof(entry->title), &srcLen, utf8Title, sizeof(utf8Title),
			       &dstLen);
	paf::common::Utf8ToUtf16(reinterpret_cast<const char *>(utf8Title), &titleW, 0);

	paf::wstring sizeW;
	shellSizeText(&sizeW, static_cast<SceUInt64>(static_cast<int32_t>(entry->slotType) << 13));
	paf::string tmpSize;
	paf::common::Utf16ToUtf8(sizeW, &tmpSize);
	sizeStr = tmpSize;

	paf::wstring combined;
	paf::wstring sizeLineW;
	paf::common::Utf8ToUtf16(sizeStr.c_str(), &sizeLineW, 0);
	combined = titleW + L"\n" + sizeLineW;
	btn->SetString(combined);

	if (btn->IsInherit(paf::ui::Button::TypeName()) && btn->GetDrawObj(1) != NULL) {
		paf::graph::DrawObj *drawObj = btn->GetDrawObj(1);
		if (drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
			paf::graph::TextObj *textObj =
				static_cast<paf::graph::TextObj *>(btn->GetDrawObj(1));
			if (textObj != NULL) {
				textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point,
							   titleW.size() + 1, sizeLineW.size(),
							   18.0f);
			}
		}
	}
}

VmcSlotItemVisualizer::VmcSlotItemVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId, const paf::IDParam &itemId,
	const paf::string &dir, const VmcSlotEntry &entry,
	CreatedCallback onCreated, void *onCreatedArg)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
	  m_buttonSize(0.0f, 0.0f),
	  m_icon(),
	  m_dirPath(),
	  m_relPath(),
	  m_entry(entry),
	  m_itemJobSlots()
{
	(void)onCreated;
	(void)onCreatedArg;

	m_dirPath = dir;

	paf::ui::ListItem *listItem = GetListItem();
	if (listItem != NULL) {
		paf::IDParam bgTexId("tex_list_80px");
		paf::intrusive_ptr<paf::graph::Surface> bgTex = m_plugin->GetTexture(bgTexId);
		listItem->SetTexture(bgTex, 0, 0);

		paf::IDParam btnId("filelist_widget_appdata_item_button");
		paf::ui::Widget *btn = listItem->FindChild(btnId, 0);
		if (btn != NULL && btn->IsInherit(paf::ui::ImageButton::TypeName())) {
			paf::graph::DrawObj *drawObj = btn->GetDrawObj(3);
			if (drawObj != NULL) {
				paf::math::v3 sz = drawObj->m_size;
				m_buttonSize = paf::math::v2(sz.extract_x(), sz.extract_y());
			}
			btn->m_cursor_hidden = true;
		}

		paf::ui::Widget *iconOverlay =
			listItem->FindChild(paf::IDParam(kHashPs1IconOverlay), 0);
		if (iconOverlay != NULL)
			iconOverlay->Hide(0xff, NULL, NULL, 0.0f);
	}

	UpdateText(&m_entry);
	m_itemJobSlots.SetRemovedFunction(JobRemovedCallback, this);

	paf::common::SharedPtr<paf::job::JobItem> job(
		new VmcSlotUpdateItemCountJob(m_dirPath, m_entry, m_plugin));
	m_itemJobSlots.Enqueue(0,
			       paf::ui::filelist::Manager::GetJobQueue(
				       paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
			       job);
}

void VmcSlotItemVisualizer::JobRemovedCallback(uint32_t slotIndex,
					       paf::common::SharedPtr<paf::job::JobItem> job,
					       void *userData)
{
	if (job->IsCanceled())
		return;

	VmcSlotItemVisualizer *self = static_cast<VmcSlotItemVisualizer *>(userData);
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	if (slotIndex == 0) {
		VmcSlotUpdateItemCountJob *iconJob =
			static_cast<VmcSlotUpdateItemCountJob *>(jobRef.get());
		self->m_icon = iconJob->m_icon;
		self->UpdateIcon();
	}
}

void VmcSlotItemVisualizer::UpdateIcon()
{
	paf::ui::ListItem *listItem = GetListItem();
	if (listItem != NULL) {
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		if (listItem->FindChild(btnId, 0) != NULL) {
			paf::IDParam btnId2("filelist_widget_appdata_item_button");
			paf::ui::Widget *w = listItem->FindChild(btnId2, 0);
			if (w->IsInherit(paf::ui::ImageButton::TypeName())) {
				paf::IDParam btnId3("filelist_widget_appdata_item_button");
				paf::ui::ImageButton *imgBtn = static_cast<paf::ui::ImageButton *>(
					listItem->FindChild(btnId3, 0));
				if (imgBtn != NULL)
					imgBtn->SetTextureCrossFadeAnim(400.0f, 0);
			}
		}
	}

	if (m_icon.get() != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> frameSurf =
			m_plugin->GetTexture(paf::IDParam(kHashPs1IconFrameTex));
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		SetImageSurface(btnId, frameSurf, 3);

		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Widget *iconOverlay =
				item->FindChild(paf::IDParam(kHashPs1IconOverlay), 0);
			if (iconOverlay != NULL) {
				iconOverlay->SetTexture(m_icon);
				iconOverlay->Show(0xff, new paf::Timer(400.0f), NULL, 0.0f);
			}
		}
	} else {
		paf::intrusive_ptr<paf::graph::Surface> defSurf =
			m_plugin->GetTexture(paf::IDParam(kHashPs1DefaultIconTex));
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		SetImageSurface(btnId, defSurf, 3);
	}
}

void VmcSlotItemVisualizer::Stop()
{
	m_itemJobSlots.CancelAll();
	filelist::BasicVisualizer::Stop();
}

VmcSlotVisualizerFactory::VmcSlotVisualizerFactory(const VmcSlotVisualizerFactoryParam &param)
	: m_param(param)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> VmcSlotVisualizerFactory::Create(
	paf::ui::Widget *parent, const paf::string &dir, const VmcSlotEntry &entry)
{
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(new VmcSlotItemVisualizer(
		parent, m_param.plugin, m_param.templateId, m_param.itemId,
		dir, entry, m_param.onCreated, m_param.onCreatedArg));
	if (vis.get() != NULL) {
		if (m_param.checkBoxMode == 1) {
			filelist::CheckBoxStateParam param(paf::IDParam(), false, false, NULL);
			static_cast<filelist::BasicVisualizer *>(vis.get())->SetCheckBoxState(0, param);
		} else {
			filelist::CheckBoxStateParam param(paf::IDParam(), false, false, NULL);
			static_cast<filelist::BasicVisualizer *>(vis.get())->SetCheckBoxState(-1, param);
		}
		if (m_param.onCreated != NULL)
			m_param.onCreated(static_cast<VmcSlotItemVisualizer *>(vis.get()),
					  m_param.onCreatedArg);
	}
	return vis;
}

paf::math::v4 VmcSlotVisualizerFactory::GetVisualSize()
{
	return m_param.size;
}

void VmcSlotVisualizerFactory::SetCheckBoxEnabled(int32_t enabled)
{
	m_param.checkBoxMode = enabled;
}

VmcSlotVisualizerFactoryParam::VmcSlotVisualizerFactoryParam(
	paf::Plugin *p, VmcSlotItemVisualizer::CreatedCallback cb, void *cbArg)
	: plugin(p),
	  templateId("filelist_template_ps1savedata_item"),
	  itemId("filelist_widget_appdata_item"),
	  size(s_vmcSlotDefaultVisualSize),
	  checkBoxMode(0),
	  onCreated(cb),
	  onCreatedArg(cbArg)
{
}
