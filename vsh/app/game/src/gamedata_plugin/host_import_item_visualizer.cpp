#include "host_import_item_visualizer.h"

#include <string.h>
#include <std/stdio.h>
#include <common/string_util.h>
#include <timer/timer.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_button.h>
#include <widget/w_image_button.h>
#include <livespace_db/appinfo_sclient_g.h>

extern void shellSizeText(paf::wstring *text, SceUInt64 size);

/* gamedata_util.cpp helpers */
extern bool gamedataIsParentalRestricted(int32_t level);
extern int32_t gamedataFormatRfc3339(const paf::string &rfc, paf::string *out);
extern void gamedataSetupIconLoadOption(int32_t iconType, paf::graph::Surface::LoadOption *opt);

/* BasicVisualizer methods are provided by savedata_dialog/basic_visualizer.cpp */

struct HostMtpObjectStat {
	uint32_t flags;
	uint32_t objectHandle;
	uint64_t fileSize;
	uint32_t parentHandle;
	paf::string name;
	paf::string path;
	paf::string title;
	paf::string subtitle;
	paf::string contentId;
	paf::string dateStr;
};

struct HostSfoParseResult {
	int32_t appType;
	int32_t formatVersion;
	int32_t isCorrupted;
	char contentId[0x30];
	char category[4];
	int32_t parentalLevel;
	uint32_t attribute;
	char title[0x104];
	uint8_t extraData[0x5D0 - 0x14C];
};

typedef char HostSfoParseResultSize[sizeof(HostSfoParseResult) == 0x5D0 ? 1 : -1];

/* Host MTP / SFO / Icon helpers (Waves 5+) */
struct MtpObjectInfo;
extern int32_t gamedataMtpGetThumb(uint32_t itemId, void *buf, uint32_t *inOutSize);
extern int32_t gamedataMtpGetObjectInfo(int32_t hostCategory, const char *path,
				      uint32_t pathSize, MtpObjectInfo *outStat);
extern int32_t gamedataMtpReadObject(uint32_t objectHandle, uint64_t offset,
				      uint32_t size, void *buf);
extern int32_t gamedataMtpGetObjectSize(int32_t hostCategory, uint32_t itemId,
					uint64_t *outSize);
extern int32_t gamedataVmcIsDefaultBgColor(const void *color);
struct LocalSfoInfo;
extern int32_t gamedataParseLocalSfoBuffer(const char *contentId, int32_t parseType,
					   const void *sfoBuf, uint32_t sfoSize,
					   LocalSfoInfo *outInfo);
extern int32_t gamedataSanitizeUtf8String(const paf::string &inTitle, paf::string *outTitle);
extern int32_t gamedataDecodePs1Icon(void *outHeader, void *outPixels, const void *rawIconData);

static const paf::math::v4 s_defaultVisualSize(80.0f, 80.0f, 80.0f, 80.0f);

static const char s_hostImportVisualizerTypeName[] = "host_import_item_visualizer";

namespace {

class UpdateItemCountJob : public paf::common::SlotJobItem {
public:
	UpdateItemCountJob(const paf::string &fullPath, int32_t category,
			   const HostImportItemEntry &entry, paf::Plugin *plugin)
		: paf::common::SlotJobItem("UpdateItemCountJob", NULL),
		  m_fullPath(fullPath),
		  m_category(category),
		  m_status(0),
		  m_calcSize(0),
		  m_entry(entry),
		  m_iconOffset(0),
		  m_iconSize(0),
		  m_isExtraFlag(false),
		  m_plugin(plugin)
	{
		sce_paf_memset(&m_detail, 0, sizeof(m_detail));
		m_iconPath[0] = '\0';
	}

	virtual ~UpdateItemCountJob() {}

	virtual int32_t Run()
	{
		int32_t ret = LoadParamSfo();
		if (ret != 0)
			m_detail.isCorrupted = true;
		if (m_category == 4 || m_category == 5 || m_category == 7 || m_category == 10) {
			gamedataMtpGetObjectSize(10, m_entry.itemId, &m_calcSize);
			m_detail.size = m_calcSize;
		}
		return 0;
	}

	int32_t LoadParamSfo()
	{
		int32_t ret = 0;

		sce_paf_strncpy(m_detail.title, m_entry.title.c_str(), sizeof(m_detail.title));
		sce_paf_strncpy(m_detail.subtitle, m_entry.subtitle.c_str(), sizeof(m_detail.subtitle));
		sce_paf_strncpy(m_detail.description, m_entry.description.c_str(), sizeof(m_detail.description));
		m_detail.size = m_entry.size;
		gamedataFormatRfc3339(m_entry.dateStr, &m_detail.dateStr);

		if (m_category != 4 && m_category != 5 && m_category != 7 && m_category != 10) {
			if (m_category == 6) {
				m_detail.isCorrupted = (m_entry.parentId.size() == 0 ||
							m_entry.contentId.size() == 0);
			}
			return ret;
		}

		paf::string sfoPath = m_entry.contentId + "/sce_sys/param.sfo";
		int32_t hostCat = 10;
		int32_t parseType = 3;
		switch (m_category) {
		case 5:
			hostCat = 13;
			parseType = 1;
			break;
		case 7:
			hostCat = 16;
			parseType = 1;
			break;
		case 10:
			hostCat = 18;
			break;
		default:
			break;
		}

		HostMtpObjectStat stat;
		ret = gamedataMtpGetObjectInfo(hostCat, sfoPath.c_str(), sfoPath.size() + 1,
					       reinterpret_cast<MtpObjectInfo *>(&stat));
		if (ret != 0)
			return ret;

		if (stat.fileSize > 0x4000)
			return (int32_t)0x80104809;

		uint32_t sfoSize = (uint32_t)stat.fileSize;
		void *sfoBuf = sce_paf_malloc(sfoSize);
		if (sfoBuf == NULL)
			return (int32_t)0x80104802;

		ret = gamedataMtpReadObject(stat.objectHandle, 0, sfoSize, sfoBuf);
		if (ret == 0) {
			HostSfoParseResult *sfoInfo =
				static_cast<HostSfoParseResult *>(sce_paf_malloc(sizeof(HostSfoParseResult)));
			if (sfoInfo != NULL) {
				sce_paf_memset(sfoInfo, 0, sizeof(HostSfoParseResult));
				ret = gamedataParseLocalSfoBuffer(
					m_entry.contentId.c_str(), parseType, sfoBuf, sfoSize,
					reinterpret_cast<LocalSfoInfo *>(sfoInfo));
				if (ret == 0) {
					sce_paf_strncpy(m_detail.title, sfoInfo->title,
							sizeof(m_detail.title));
				}
				m_detail.isCorrupted = (sfoInfo->isCorrupted == 1);
				if (m_category == 4 || m_category == 7 || m_category == 10 ||
				    sce_paf_strncmp(sfoInfo->category, "EG", 3) == 0 ||
				    sce_paf_strncmp(sfoInfo->category, "PG", 3) == 0 ||
				    sce_paf_strncmp(sfoInfo->category, "ME", 3) == 0) {
					m_detail.isParentalRestricted =
						gamedataIsParentalRestricted(sfoInfo->parentalLevel);
				}
				sce_paf_free(sfoInfo);
			} else {
				ret = (int32_t)0x80104802;
			}
		}

		sce_paf_free(sfoBuf);
		return ret;
	}

	paf::string m_fullPath;
	paf::string m_fallbackIconPath;
	int32_t m_category;
	uint32_t m_status;
	uint64_t m_calcSize;
	paf::string m_auxStr;
	HostImportItemEntry m_entry;
	HostImportDetailInfo m_detail;
	char m_iconPath[0x80];
	uint32_t m_iconOffset;
	uint32_t m_iconSize;
	bool m_isExtraFlag;
	paf::Plugin *m_plugin;
};

typedef char UpdateItemCountJobSize[sizeof(UpdateItemCountJob) == 0x700 ? 1 : -1];

class IconDecodeJob : public paf::common::SlotJobItem {
public:
	IconDecodeJob(const paf::string &fullPath, int32_t category,
		      const HostImportItemEntry &entry, const paf::string &iconPath,
		      uint32_t iconOffset, uint32_t iconSize, paf::Plugin *plugin)
		: paf::common::SlotJobItem("IconDecodeJob", NULL),
		  m_fullPath(fullPath),
		  m_category(category),
		  m_entry(entry),
		  m_iconPath(iconPath),
		  m_iconOffset(iconOffset),
		  m_iconSize(iconSize),
		  m_plugin(plugin)
	{
	}

	virtual ~IconDecodeJob() {}

	virtual int32_t Run()
	{
		uint32_t dataSize = 0x37000;
		int32_t ret = 0;

		void *buf = sce_paf_malloc(0x37000);
		if (buf == NULL)
			return (int32_t)0x80104802;

		sce_paf_memset(buf, 0, 0x37000);

		if (m_category == 13 || m_category == 14 || m_category == 15 ||
		    m_category == 6 || m_category == 9) {
			ret = gamedataMtpGetThumb(m_entry.itemId, buf, &dataSize);
			if (ret != 0) {
				sce_paf_free(buf);
				return ret;
			}
		} else if (m_category == 4 || m_category == 5 ||
			   m_category == 7 || m_category == 10) {
			paf::string iconFilePath = m_entry.contentId + "/sce_sys/icon0.png";
			int32_t hostCat = 10;
			switch (m_category) {
			case 5:
				hostCat = 13;
				break;
			case 7:
				hostCat = 16;
				break;
			case 10:
				hostCat = 18;
				break;
			default:
				break;
			}

			HostMtpObjectStat stat;
			ret = gamedataMtpGetObjectInfo(hostCat, iconFilePath.c_str(),
						     iconFilePath.size() + 1,
						     reinterpret_cast<MtpObjectInfo *>(&stat));
			if (ret != 0) {
				sce_paf_free(buf);
				return ret;
			}
			if (stat.fileSize > 0x37000) {
				sce_paf_free(buf);
				return (int32_t)0x80104809;
			}

			dataSize = (uint32_t)stat.fileSize;
			ret = gamedataMtpReadObject(stat.objectHandle, 0, dataSize, buf);
			if (ret != 0) {
				sce_paf_free(buf);
				return ret;
			}
		}

		if (m_category == 9) {
			uint8_t header[32];
			uint8_t rgbaBuf[0x3000];
			gamedataDecodePs1Icon(header, rgbaBuf, buf);
			paf::intrusive_ptr<paf::graph::Surface> surf(
				new paf::graph::Surface(m_plugin->m_surface_pool,
							16, 16, ImageMode_ABGR8888,
							ImageOrder_Linear, 1, 1, 0));
			m_surface = surf;
			m_surface->Copy(0, rgbaBuf, ImageOrder_Linear, 0, -1);
		} else {
			paf::graph::Surface::LoadOption opt;
			opt.decode_heap = m_plugin->m_private_heap;
			opt.data_load_heap = m_plugin->m_private_heap;
			if (m_category == 4 || m_category == 10)
				opt.extra_flag = true;

			int32_t iconType = 0;
			if (m_category == 15 || m_category == 14 || m_category == 13)
				iconType = 2;
			else if (m_category == 5 || m_category == 7 || m_category == 6)
				iconType = 1;

			gamedataSetupIconLoadOption(iconType, &opt);
			m_surface = paf::graph::Surface::Load(m_plugin->m_surface_pool,
							      buf, dataSize, &opt);
		}

		sce_paf_free(buf);
		return ret;
	}

	paf::string m_fullPath;
	int32_t m_category;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	HostImportItemEntry m_entry;
	paf::string m_iconPath;
	uint32_t m_iconOffset;
	uint32_t m_iconSize;
	paf::Plugin *m_plugin;
};

typedef char IconDecodeJobSize[sizeof(IconDecodeJob) == 0xC8 ? 1 : -1];

} /* namespace */

/* 0x81012F60 */
bool HostImportItemVisualizer::IsInherit(const char *type) const
{
	if (s_hostImportVisualizerTypeName == type)
		return true;
	return filelist::BasicVisualizer::IsInherit(type);
}

/* 0x81012F78 */
const char *HostImportItemVisualizer::GetTypeName() const
{
	return s_hostImportVisualizerTypeName;
}

/* 0x81012F82 */
const char *HostImportItemVisualizer::TypeName()
{
	return s_hostImportVisualizerTypeName;
}

/* 0x81012F8C */
HostImportItemVisualizer::HostImportItemVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId, const paf::IDParam &itemId,
	const paf::string &dir, const HostImportItemEntry &entry,
	int32_t index, int32_t category,
	CreatedCallback onCreated, void *onCreatedArg)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
	  m_buttonSize(0.0f, 0.0f),
	  m_category(category),
	  m_entry(entry),
	  m_isSizeLoaded(false),
	  m_isExtraFlag(false)
{
	(void)index;
	(void)onCreated;
	(void)onCreatedArg;

	m_fullPath = (dir + '/') + m_fileName;

	paf::ui::ListItem *listItem = GetListItem();
	if (listItem != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> bgTex =
			m_plugin->GetTexture(paf::IDParam("tex_list_80px"));
		listItem->SetTexture(bgTex, 0, 0);

		paf::ui::Widget *iconWidget = listItem->FindChild(paf::IDParam(0xB88BCE53u), 0);
		paf::ui::AppIconSimple *appIcon = NULL;
		if (iconWidget != NULL &&
		    listItem->FindChild(paf::IDParam(0xB88BCE53u), 0)->IsInherit(
			    paf::ui::AppIconSimple::TypeName())) {
			appIcon = static_cast<paf::ui::AppIconSimple *>(
				listItem->FindChild(paf::IDParam(0xB88BCE53u), 0));
		}
		if (appIcon != NULL)
			appIcon->Hide(0.0f, 0.0f);

		paf::ui::Widget *btnWidget =
			listItem->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
		if (btnWidget != NULL) {
			paf::ui::Widget *btnCheck = listItem->FindChild(
				paf::IDParam("filelist_widget_appdata_item_button"), 0);
			if (btnCheck->IsInherit(paf::ui::ImageButton::TypeName())) {
				paf::ui::ImageButton *imgBtn = static_cast<paf::ui::ImageButton *>(
					listItem->FindChild(
						paf::IDParam("filelist_widget_appdata_item_button"), 0));
				if (imgBtn != NULL) {
					listItem->AddEventListener(
						0x00100004,
						new paf::ui::EventCBListener(OnItemUpdateLayout, NULL),
						false);
					paf::graph::DrawObj *drawObj = imgBtn->GetDrawObj(3);
					if (drawObj != NULL) {
						m_buttonSize.set_x(drawObj->m_size.extract_x());
						m_buttonSize.set_y(drawObj->m_size.extract_y());
					}
					imgBtn->EnableLongPressTextAutoScroll(500);
					listItem->SetTextAutoScrollTarget(
						paf::IDParam("filelist_widget_appdata_item_button"));
					imgBtn->SetClipChildren(true);
				}
			}
		}

		if (m_category == 9) {
			paf::ui::Widget *subIcon =
				listItem->FindChild(paf::IDParam(0x0505DD6Eu), 0);
			if (subIcon != NULL)
				subIcon->Hide(0.0f, 0.0f);
		}
	}

	int32_t itemType = m_entry.itemType;
	if (itemType != 4 && itemType != 5 && itemType != 7 && itemType != 9 && itemType != 3)
		m_isSizeLoaded = true;

	sce_paf_memset(&m_detail, 0, sizeof(m_detail));
	m_itemJobSlots.SetRemovedFunction(JobRemovedCallback, this);

	extern void gamedataDeleteJobItem(paf::job::JobItem *p);
	paf::common::SharedPtr<paf::job::JobItem> job(
		static_cast<paf::job::JobItem *>(
			new UpdateItemCountJob(m_fullPath, m_category, m_entry, m_plugin)),
		gamedataDeleteJobItem);
	m_itemJobSlots.Enqueue(0, g_jobQueue, job);
}

/* 0x810139BE */
int32_t HostImportItemVisualizer::GetIconTexture(
	paf::intrusive_ptr<paf::graph::Surface> &outSurface)
{
	int32_t ret = 0;
	paf::ui::ListItem *listItem = GetListItem();
	if (listItem != NULL) {
		paf::ui::Widget *btn =
			listItem->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
		if (btn != NULL && btn->IsInherit(paf::ui::ImageButton::TypeName()))
			ret = btn->GetTexture(outSurface, 3, 0);
	}
	return ret;
}

/* 0x81013A9A */
void HostImportItemVisualizer::OnJobRemoved(
	uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0) {
		UpdateItemCountJob *countJob = static_cast<UpdateItemCountJob *>(job.get());
		m_isSizeLoaded = true;
		m_detail = countJob->m_detail;
		UpdateText(&m_detail);
		m_isExtraFlag = countJob->m_isExtraFlag;

		if (m_detail.isCorrupted || m_detail.isParentalRestricted || m_category == 8) {
			m_fallbackIconPath = countJob->m_fallbackIconPath;
			UpdateIcon();
		} else {
			paf::string iconPath(countJob->m_iconPath);
			uint32_t iconOffset = countJob->m_iconOffset;
			uint32_t iconSize = countJob->m_iconSize;

			m_itemJobSlots.SetRemovedFunction(JobRemovedCallback, this);
			extern void gamedataDeleteJobItem(paf::job::JobItem *p);
			paf::common::SharedPtr<paf::job::JobItem> iconJob(
				static_cast<paf::job::JobItem *>(
					new IconDecodeJob(m_fullPath, m_category, m_entry,
							  iconPath, iconOffset, iconSize, m_plugin)),
				gamedataDeleteJobItem);
			m_itemJobSlots.Enqueue(1, g_jobQueue, iconJob);
		}
	} else if (slotIndex == 1) {
		IconDecodeJob *iconJob = static_cast<IconDecodeJob *>(job.get());
		m_icon = iconJob->m_surface;
		UpdateIcon();
	} else if (slotIndex == 2) {
		IconDecodeJob *sizeJob = static_cast<IconDecodeJob *>(job.get());
		m_isSizeLoaded = true;
		m_detail.size = sizeJob->m_entry.size;
		UpdateText(&m_detail);
	}
}

/* 0x81013E8C */
void HostImportItemVisualizer::JobRemovedCallback(
	uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job, void *userData)
{
	if (!job->IsCanceled()) {
		HostImportItemVisualizer *self = static_cast<HostImportItemVisualizer *>(userData);
		self->OnJobRemoved(slotIndex, job);
	}
}

/* 0x81013F3C */
void HostImportItemVisualizer::OnItemUpdateLayout(
	int32_t eventType, paf::ui::Handler *handler, paf::ui::Event *event, void *userData)
{
	(void)eventType;
	(void)event;
	(void)userData;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
	if (widget == NULL)
		return;

	paf::ui::Button *infoBtn = NULL;
	if (widget->FindChild(paf::IDParam(0x274A95B7u), 0) != NULL &&
	    widget->FindChild(paf::IDParam(0x274A95B7u), 0)->IsInherit(
		    paf::ui::Button::TypeName())) {
		infoBtn = static_cast<paf::ui::Button *>(
			widget->FindChild(paf::IDParam(0x274A95B7u), 0));
	}

	paf::ui::ImageButton *itemBtn = NULL;
	if (widget->FindChild(paf::IDParam(0x334875E4u), 0) != NULL &&
	    widget->FindChild(paf::IDParam(0x334875E4u), 0)->IsInherit(
		    paf::ui::ImageButton::TypeName())) {
		itemBtn = static_cast<paf::ui::ImageButton *>(
			widget->FindChild(paf::IDParam(0x334875E4u), 0));
	}

	if (infoBtn != NULL && itemBtn != NULL) {
		float itemW = itemBtn->GetSize(0)->extract_x();
		float itemX = itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x();
		float infoW = infoBtn->GetSize(0)->extract_x();
		float infoX = infoBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_x();
		float leftMargin = infoBtn->GetAdjustParam().m_left_margin;

		float overlap = (itemX + itemW * 0.5f) - ((infoX - infoW * 0.5f) - leftMargin);
		if (overlap > 0.0f) {
			itemBtn->Hide(0.0f, 0.0f);

			paf::math::v4 newSize(
				itemW - overlap,
				itemBtn->GetSize(0)->extract_y(),
				itemBtn->GetSize(0)->extract_z(),
				itemBtn->GetSize(0)->extract_w());
			itemBtn->SetSize(newSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

			paf::math::v4 newPos(
				itemX - overlap * 0.5f,
				itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_y(),
				itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_z(),
				itemBtn->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)).extract_w());
			itemBtn->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

			itemBtn->UpdateSize();
			itemBtn->Show(0xFF, NULL, NULL, 0.0f);
		}
	}

	widget->DeleteEventCallback(0x00100004, OnItemUpdateLayout, NULL);
}

/* 0x81014458 */
void HostImportItemVisualizer::SetAppIconSurface(
	paf::ui::Widget *listItem, const paf::intrusive_ptr<paf::graph::Surface> &surface)
{
	if (listItem == NULL)
		return;

	paf::ui::AppIconSimple *appIcon = NULL;
	if (listItem->FindChild(paf::IDParam(0xB88BCE53u), 0) != NULL &&
	    listItem->FindChild(paf::IDParam(0xB88BCE53u), 0)->IsInherit(
		    paf::ui::AppIconSimple::TypeName())) {
		appIcon = static_cast<paf::ui::AppIconSimple *>(
			listItem->FindChild(paf::IDParam(0xB88BCE53u), 0));
	}

	if (appIcon != NULL) {
		appIcon->Hide(0.0f, 0.0f);
		appIcon->SetTexture(surface, 0, 0);
		appIcon->Show(0xFF, new paf::Timer(400.0f), NULL, 0.0f);
	}
}

/* 0x810146C4 */
void HostImportItemVisualizer::UpdateText(const HostImportDetailInfo *detail)
{
	paf::ui::ListItem *listItem = GetListItem();
	paf::ui::Widget *btn =
		listItem->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
	if (btn == NULL)
		return;

	if (detail->isCorrupted) {
		paf::IDParam btnId("filelist_widget_appdata_item_button");
		paf::wstring corruptedStr(m_plugin->GetString(paf::IDParam("msg_corrupted_file")));
		SetText(btnId, corruptedStr, -1);
		return;
	}

	paf::string titleStr(detail->title);
	paf::string subLineStr;

	if (m_category == 6) {
		subLineStr = detail->dateStr;
		paf::wstring sizeWstr;
		paf::string sizeStr;
		shellSizeText(&sizeWstr, detail->size);
		paf::string utf8Size;
		paf::common::Utf16ToUtf8(sizeWstr, &utf8Size);
		sizeStr = utf8Size;
		subLineStr += "   ";
		subLineStr.append(sizeStr);
	} else if (m_isSizeLoaded) {
		paf::wstring sizeWstr;
		paf::string sizeStr;
		shellSizeText(&sizeWstr, detail->size);
		paf::string utf8Size;
		paf::common::Utf16ToUtf8(sizeWstr, &utf8Size);
		sizeStr = utf8Size;
		if (m_category == 8)
			subLineStr = sizeStr + paf::string(" / 120 KB");
		else
			subLineStr = sizeStr;
	} else {
		subLineStr = "-";
	}

	if (titleStr.size() != 0) {
		for (size_t i = 0; titleStr[i] != '\0'; ++i) {
			if (titleStr[i] == '\n')
				titleStr[i] = ' ';
		}
	}

	if (subLineStr.size() != 0) {
		paf::string formattedTitle;
		if (m_category == 14)
			gamedataSanitizeUtf8String(titleStr, &formattedTitle);
		else
			formattedTitle = titleStr;

		SetText(paf::IDParam("filelist_widget_appdata_item_button"),
			(formattedTitle + "\n") + subLineStr, -1);

		if (btn->IsInherit(paf::ui::Button::TypeName()) &&
		    btn->GetDrawObj(1) != NULL &&
		    btn->GetDrawObj(1)->IsInherit(paf::graph::TextObj::DrawObjType())) {
			paf::graph::TextObj *textObj =
				static_cast<paf::graph::TextObj *>(btn->GetDrawObj(1));
			if (textObj != NULL) {
				paf::wstring wTitle;
				paf::common::Utf8ToUtf16(formattedTitle, &wTitle, 0);
				uint32_t offset = wTitle.size() + 1;
				paf::wstring wSub;
				paf::common::Utf8ToUtf16(subLineStr, &wSub, 0);
				textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point,
							   offset, wSub.size(), 20.0f);
			}
		}
	} else {
		SetText(paf::IDParam("filelist_widget_appdata_item_button"),
			titleStr, -1);
	}
}

/* 0x81014FA0 */
void HostImportItemVisualizer::UpdateIcon()
{
	if (m_category == 8)
		m_icon = m_plugin->GetTexture(paf::IDParam(0x9E990284u));

	paf::ui::ListItem *listItem = GetListItem();
	if (listItem != NULL) {
		if (listItem->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0) != NULL &&
		    listItem->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0)
			    ->IsInherit(paf::ui::ImageButton::TypeName())) {
			paf::ui::ImageButton *imgBtn = static_cast<paf::ui::ImageButton *>(
				listItem->FindChild(
					paf::IDParam("filelist_widget_appdata_item_button"), 0));
			if (imgBtn != NULL)
				imgBtn->SetTextureCrossFadeAnim(400.0f, 0);
		}
	}

	if (m_detail.isCorrupted) {
		paf::IDParam texId(0xE14EE8B7u);
		if (m_category == 5 || m_category == 6 || m_category == 1 ||
		    m_category == 7 || m_category == 2) {
			texId.SetIDHash(0x36281653u);
		}
		paf::intrusive_ptr<paf::graph::Surface> surf = m_plugin->GetTexture(texId);
		SetImageSurface(paf::IDParam("filelist_widget_appdata_item_button"),
				surf, 3);
	} else if (m_detail.isParentalRestricted) {
		if (m_category == 5 || m_category == 6 || m_category == 1 ||
		    m_category == 7 || m_category == 2) {
			m_icon = m_plugin->GetTexture(paf::IDParam(0xBF95896Bu));
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				m_icon, 3);
		} else {
			m_icon = m_plugin->GetTexture(paf::IDParam(0x6F57E251u));
			SetAppIconSurface(GetListItem(), m_icon);
		}
	} else if (m_icon.get() != NULL) {
		if (m_category == 4 || m_category == 10) {
			SetAppIconSurface(GetListItem(), m_icon);
		} else if (m_category == 9) {
			paf::intrusive_ptr<paf::graph::Surface> bgSurf =
				m_plugin->GetTexture(paf::IDParam(0x49468AC5u));
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				bgSurf, 3);
			paf::ui::ListItem *item = GetListItem();
			if (item != NULL) {
				paf::ui::Widget *subIcon =
					item->FindChild(paf::IDParam(0x0505DD6Eu), 0);
				if (subIcon != NULL) {
					subIcon->SetTexture(m_icon);
					subIcon->Show(0xFF, new paf::Timer(400.0f), NULL, 0.0f);
				}
			}
		} else {
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				m_icon, 3);
			if (m_category == 8 && gamedataVmcIsDefaultBgColor(m_entry.color)) {
				paf::ui::ListItem *item = GetListItem();
				paf::ui::Widget *btn = item->FindChild(
					paf::IDParam("filelist_widget_appdata_item_button"), 0);
				if (btn != NULL && btn->IsInherit(paf::ui::ImageButton::TypeName())) {
					paf::graph::DrawObj *drawObj = btn->GetDrawObj(3);
					if (drawObj != NULL) {
						paf::math::v4 col(
							(float)m_entry.color[0] / 255.0f,
							(float)m_entry.color[1] / 255.0f,
							(float)m_entry.color[2] / 255.0f,
							(float)m_entry.color[3] / 255.0f);
						drawObj->SetColor(col);
					}
				}
			}
		}
	} else {
		if (m_buttonSize.extract_x() != 0.0f || m_buttonSize.extract_y() != 0.0f) {
			paf::intrusive_ptr<paf::graph::Surface> defSurf =
				m_plugin->GetTexture(
					paf::IDParam("filelist_texture_appdata_item_default"));
			paf::string pathCopy(m_fullPath);
			SetImageSurface(
				paf::IDParam("filelist_widget_appdata_item_button"),
				defSurf, 3);
		}
	}
}

/* 0x810159FA */
void HostImportItemVisualizer::Stop()
{
	m_itemJobSlots.CancelAll();
	filelist::BasicVisualizer::Stop();
}

/* 0x81015A0E */
HostImportItemVisualizerFactory::HostImportItemVisualizerFactory(
	const HostImportItemVisualizerFactoryParam &param)
	: m_param(param)
{
}

/* 0x81015A6E */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> HostImportItemVisualizerFactory::Create(
	paf::ui::Widget *parent, const HostImportItemEntry &entry,
	int32_t index, const paf::string &dir)
{
	paf::IDParam templateId;
	uint32_t tmplHash = 0x67A2DDCEu;
	switch (entry.itemType) {
	case 0:
	case 1:
	case 2:
		tmplHash = 0x56809C71u;
		break;
	case 4:
	case 9:
		tmplHash = 0x22F0A910u;
		break;
	case 6:
		tmplHash = m_param.isSubMode ? 0x0388CB7Cu : 0x4E73526Bu;
		break;
	case 8:
		tmplHash = 0x45F8560Cu;
		break;
	case 10:
		tmplHash = 0xB2A7CFD4u;
		break;
	default:
		break;
	}
	templateId.SetIDHash(tmplHash);

	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
		new HostImportItemVisualizer(parent, m_param.plugin, templateId, m_param.itemId,
					     dir, entry, index, m_param.category,
					     m_param.onCreated, m_param.onCreatedArg));
	if (vis.get() != NULL) {
		HostImportItemVisualizer *importVis =
			static_cast<HostImportItemVisualizer *>(vis.get());
		if (m_param.checkBoxMode == 1) {
			filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
			importVis->SetCheckBoxState(0, cbParam);
		} else {
			filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
			importVis->SetCheckBoxState(-1, cbParam);
		}

		paf::ui::ListItem *listItem = importVis->GetListItem();
		if (listItem != NULL) {
			paf::ui::Widget *itemBtn =
				listItem->FindChild(paf::IDParam(0x334875E4u), 0);
			paf::ui::Widget *infoBtn =
				listItem->FindChild(paf::IDParam(0x274A95B7u), 0);
			if (itemBtn != NULL && infoBtn != NULL) {
				itemBtn->SetFocusDirectionWidget(3, infoBtn);
				infoBtn->SetFocusDirectionWidget(2, itemBtn);
			}
		}

		if (m_param.onCreated != NULL)
			m_param.onCreated(importVis, m_param.onCreatedArg);
	}

	return vis;
}

/* 0x81015DCA */
paf::math::v4 HostImportItemVisualizerFactory::GetVisualSize()
{
	return m_param.size;
}

/* 0x81015DD8 */
HostImportItemVisualizerFactoryParam::HostImportItemVisualizerFactoryParam(
	paf::Plugin *plugin_, int32_t category_, bool isSubMode_,
	HostImportItemVisualizer::CreatedCallback onCreated_, void *onCreatedArg_)
	: plugin(plugin_),
	  itemId("filelist_widget_appdata_item"),
	  size(s_defaultVisualSize),
	  checkBoxMode(1),
	  category(category_),
	  onCreated(onCreated_),
	  onCreatedArg(onCreatedArg_),
	  isSubMode(category_ == 6 ? isSubMode_ : false)
{
}
