#include "vmc_item_visualizer.h"

#include <string.h>
#include <std/stdio.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_button.h>
#include <widget/w_image_button.h>
#include <livespace_db/appinfo_sclient_g.h>

extern void shellSizeText(paf::wstring *text, SceUInt64 size);
extern paf::string gamedataFormatDateTime(const paf::datetime::DateTime &dt);

/* BasicVisualizer methods are provided by savedata_dialog/basic_visualizer.cpp */

struct VmcSfoInfo {
	int32_t appType;
	int32_t formatVersion;
	int32_t isCorrupted;
	paf::datetime::DateTime dateTime;
	uint8_t headerPad[0x48 - 0x0C - sizeof(paf::datetime::DateTime)];
	char title[0x104];
	uint8_t extraData[0x5D0 - 0x14C];
};

typedef char VmcSfoInfoSize[sizeof(VmcSfoInfo) == 0x5D0 ? 1 : -1];

struct LocalSfoInfo;
extern int32_t gamedataReadLocalSfo(const char *dirPath, int32_t parseType,
				    LocalSfoInfo *outInfo);
extern int32_t gamedataVmcGetEntryCount(void *vmcHandle, uint32_t *outMax, uint32_t *outCount);

static const paf::math::v4 s_vmcDefaultVisualSize(80.0f, 80.0f, 80.0f, 80.0f);

static const char s_vmcVisualizerTypeName[] = "appdata_dirname_item_visualizer";

namespace {

class VmcUpdateItemCountJob : public paf::common::SlotJobItem {
public:
	VmcUpdateItemCountJob(const paf::string &fullPath, const paf::string &relPath,
			      const paf::string &subDir, paf::Plugin *plugin)
		: paf::common::SlotJobItem("UpdateItemCountJob", NULL),
		  m_fullPath(fullPath),
		  m_relPath(relPath),
		  m_subDir(subDir),
		  m_size(0),
		  m_flag(false),
		  m_plugin(plugin)
	{
		sce_paf_memset(&m_detail, 0, sizeof(m_detail));
	}

	virtual ~VmcUpdateItemCountJob() {}

	virtual int32_t Run()
	{
		size_t slashPos = m_fullPath.rfind("/", paf::string::npos, sce_paf_strlen("/"));
		paf::string dirPath = m_fullPath.substr(0, slashPos);
		paf::string fileName = m_fullPath.substr(slashPos + 1, paf::string::npos);

		VmcSfoInfo *sfoInfo = static_cast<VmcSfoInfo *>(sce_paf_malloc(sizeof(VmcSfoInfo)));
		if (sfoInfo != NULL) {
			sce_paf_memset(sfoInfo, 0, sizeof(VmcSfoInfo));
			if (gamedataReadLocalSfo(dirPath.c_str(), 0,
						 reinterpret_cast<LocalSfoInfo *>(sfoInfo)) == 0) {
				sce_paf_strncpy(m_detail.title, sfoInfo->title, sizeof(m_detail.title));
				if (sce_paf_strlen(m_detail.title) < 0x102) {
					if (fileName == paf::string("SCEVMC0.VMP")) {
						sce_paf_strncat(m_detail.title, " 1", 2);
					} else {
						sce_paf_strncat(m_detail.title, " 2", 2);
					}
				}
				m_detail.dateStr = gamedataFormatDateTime(sfoInfo->dateTime);
				m_detail.isCorrupted = (sfoInfo->isCorrupted == 1);
			}
			sce_paf_free(sfoInfo);
		}

		uint32_t usedSize = 0;
		uint32_t usedFlag = 0;
		if (gamedataVmcGetEntryCount(const_cast<char *>(m_fullPath.c_str()), &usedSize, &usedFlag) != 0) {
			m_detail.isCorrupted = true;
		} else {
			m_detail.size = usedSize;
		}

		IsCanceled();
		return 0;
	}

	paf::string m_fullPath;
	paf::string m_relPath;
	paf::string m_subDir;
	paf::string m_extraStr1;
	uint64_t m_size;
	bool m_flag;
	paf::string m_extraStr2;
	HostImportDetailInfo m_detail;
	paf::vector<paf::string> m_subItems;
	paf::Plugin *m_plugin;
};

typedef char VmcUpdateItemCountJobSize[sizeof(VmcUpdateItemCountJob) == 0x620 ? 1 : -1];

} /* anonymous namespace */

bool VmcItemVisualizer::IsInherit(const char *type) const
{
	if (type == s_vmcVisualizerTypeName) {
		return true;
	}
	return filelist::BasicVisualizer::IsInherit(type);
}

const char *VmcItemVisualizer::GetTypeName() const
{
	return s_vmcVisualizerTypeName;
}

const char *VmcItemVisualizer::TypeName()
{
	return s_vmcVisualizerTypeName;
}

VmcItemVisualizer::VmcItemVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId, const paf::IDParam &itemId,
	const paf::string &dir, const paf::string &relPath,
	CreatedCallback onCreated, void *onCreatedArg)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
	  m_buttonSize(0.0f, 0.0f),
	  m_icon(),
	  m_fullPath(),
	  m_relPath(relPath),
	  m_fallbackIconPath(),
	  m_itemJobSlots(),
	  m_isSizeLoaded(false),
	  m_isExtraFlag(false)
{
	(void)onCreated;
	(void)onCreatedArg;

	m_fullPath = dir + '/' + m_relPath;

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
		}
	}

	sce_paf_memset(&m_detail, 0, sizeof(m_detail));
	m_itemJobSlots.SetRemovedFunction(JobRemovedCallback, this);

	paf::common::SharedPtr<paf::job::JobItem> job(
		new VmcUpdateItemCountJob(m_fullPath, m_relPath, paf::string(""), m_plugin));
	m_itemJobSlots.Enqueue(0, paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
}

void VmcItemVisualizer::OnJobRemoved(uint32_t slotIndex,
				     paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0) {
		VmcUpdateItemCountJob *countJob = static_cast<VmcUpdateItemCountJob *>(job.get());
		m_detail = countJob->m_detail;
		UpdateText(&m_detail);
		UpdateIcon();
	}
}

void VmcItemVisualizer::JobRemovedCallback(uint32_t slotIndex,
					   paf::common::SharedPtr<paf::job::JobItem> job,
					   void *userData)
{
	if (!job->IsCanceled()) {
		VmcItemVisualizer *self = static_cast<VmcItemVisualizer *>(userData);
		self->OnJobRemoved(slotIndex, job);
	}
}

void VmcItemVisualizer::UpdateText(const HostImportDetailInfo *detail)
{
	paf::ui::ListItem *listItem = GetListItem();
	paf::IDParam btnId("filelist_widget_appdata_item_button");
	paf::ui::Widget *btn = listItem->FindChild(btnId, 0);
	if (btn == NULL) {
		return;
	}

	if (detail->isCorrupted) {
		paf::IDParam itemBtnId("filelist_widget_appdata_item_button");
		paf::IDParam msgId("msg_corrupted_file");
		const wchar_t *msgStr = m_plugin->GetString(msgId);
		paf::wstring corruptedText(msgStr);
		SetText(itemBtnId, corruptedText, -1);
		return;
	}

	paf::string titleStr(detail->title);
	paf::string subLineStr;

	paf::wstring sizeWStr;
	paf::string sizeStr;
	shellSizeText(&sizeWStr, detail->size);
	paf::common::Utf16ToUtf8(sizeWStr, &sizeStr);
	subLineStr = sizeStr + paf::string(" / 120 KB");

	if (!subLineStr.empty()) {
		paf::wstring combined;
		paf::wstring titleW;
		paf::wstring subLineW;
		paf::common::Utf8ToUtf16(titleStr.c_str(), &titleW, 2);
		paf::common::Utf8ToUtf16(subLineStr.c_str(), &subLineW, 0);

		combined = titleW + L"\n" + subLineW;
		btn->SetString(combined);

		if (btn->IsInherit(paf::ui::Button::TypeName()) && btn->GetDrawObj(1) != NULL) {
			paf::graph::DrawObj *drawObj = btn->GetDrawObj(1);
			if (drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
				paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(btn->GetDrawObj(1));
				if (textObj != NULL) {
					textObj->SetStyleAttribute(
						paf::graph::TextStyleAttribute_Point,
						titleW.size() + 1, subLineW.size(), 18.0f);
				}
			}
		}
	} else {
		paf::IDParam itemBtnId("filelist_widget_appdata_item_button");
		SetText(itemBtnId, titleStr, -1);
	}
}

void VmcItemVisualizer::UpdateIcon()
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
				if (imgBtn != NULL) {
					imgBtn->SetTextureCrossFadeAnim(400.0f, 0);
				}
			}
		}
	}

	if (m_detail.isCorrupted) {
		paf::IDParam iconId(0xE14EE8B7U);
		paf::intrusive_ptr<paf::graph::Surface> surf = m_plugin->GetTexture(iconId);
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		SetImageSurface(btnId, surf, 3);
	} else {
		paf::IDParam iconId(0x9E990284U);
		paf::intrusive_ptr<paf::graph::Surface> surf = m_plugin->GetTexture(iconId);
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		SetImageSurface(btnId, surf, 3);
	}
}

void VmcItemVisualizer::Stop()
{
	m_itemJobSlots.CancelAll();
	filelist::BasicVisualizer::Stop();
}

VmcItemVisualizerFactory::VmcItemVisualizerFactory(const VmcItemVisualizerFactoryParam &param)
	: m_param(param)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> VmcItemVisualizerFactory::Create(
	paf::ui::Widget *parent, const paf::string &dir, const paf::string &relPath)
{
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(new VmcItemVisualizer(
		parent, m_param.plugin, m_param.templateId, m_param.itemId,
		dir, relPath, m_param.onCreated, m_param.onCreatedArg));
	if (vis.get() != NULL && m_param.onCreated != NULL) {
		m_param.onCreated(static_cast<VmcItemVisualizer *>(vis.get()), m_param.onCreatedArg);
	}
	return vis;
}

paf::math::v4 VmcItemVisualizerFactory::GetVisualSize()
{
	return m_param.size;
}

VmcItemVisualizerFactoryParam::VmcItemVisualizerFactoryParam(
	paf::Plugin *p, VmcItemVisualizer::CreatedCallback cb, void *cbArg)
	: plugin(p),
	  templateId(),
	  itemId("filelist_widget_appdata_item"),
	  size(s_vmcDefaultVisualSize),
	  checkBoxMode(0),
	  onCreated(cb),
	  onCreatedArg(cbArg)
{
	templateId = paf::IDParam("filelist_template_vmc_item");
}
