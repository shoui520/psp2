/*
 * ThemeStoreItem, MpoExifHelper, ThemeNsxAccessor, ThemeNullItem & ThemePhotoItem
 * (0x8111dc30..0x811204d2).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/ctype.h>
#include <appmgr.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <common/main_thread_call_list.h>
#include <buffer/buffer.h>
#include <file/httpfile.h>
#include <vsh/app/photocam/utility/photo_export/server/mpo_parser.h>
#include "theme_settings_plugin.h"

using namespace paf;

extern int consoleInfoFileAddInt(int index, SceUInt32 value, int mode);

/* --------------------------------------------------------------------------
 * ThemeStoreItem (0x8111dc30..0x8111dfaf)
 * -------------------------------------------------------------------------- */
ThemeStoreItem::ThemeStoreItem(Plugin *plugin)
	: ThemeItemInterface(plugin),
	  m_observer(NULL)
{
}

ThemeStoreItem::~ThemeStoreItem()
{
}

int ThemeStoreItem::OnSelect(ThemeModelObserver *observer)
{
	m_observer = observer;
	string category = ThemeNsxAccessor::Instance()->GetCategoryId();
	string uri;
	if (category.size() != 0) {
		uri = "psns:browse?category=";
		uri.append(category);
	} else {
		uri = "psns:browse?top=game";
	}

	int ret = sceAppMgrLaunchAppByUri(0x60000, uri.c_str());
	if (ret != 0)
		return ret;
	consoleInfoFileAddInt(275, 1, 0);
	return 0;
}

intrusive_ptr<graph::Surface> ThemeStoreItem::GetIconSurface()
{
	return m_plugin->GetTexture(IDParam("", 0xA5D88858u));
}

string ThemeStoreItem::GetId()
{
	return string("ps_store");
}

wstring ThemeStoreItem::GetTitle()
{
	const wchar_t *s = m_plugin->GetString(IDParam("", 0xC0C88A6Du));
	return wstring(s != NULL ? s : L"");
}

string ThemeStoreItem::GetPackageImagePath()
{
	return string("");
}

/* --------------------------------------------------------------------------
 * MpoExifHelper (0x8111dfb0..0x8111e1fb)
 * -------------------------------------------------------------------------- */
void *MpoExifHelper::AllocCb(SceSize size, void *userData)
{
	memory::HeapAllocator *heap = static_cast<memory::HeapAllocator *>(userData);
	if (heap != NULL)
		return heap->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

int MpoExifHelper::FreeCb(void *ptr, void *userData)
{
	memory::HeapAllocator *heap = static_cast<memory::HeapAllocator *>(userData);
	if (heap != NULL)
		heap->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
	return 0;
}

bool MpoExifHelper::IsSonyMaker(void *parserPtr)
{
	MpoParser *parser = static_cast<MpoParser *>(parserPtr);
	MpoTagInfo info;
	if (mpoSelectImage(parser, 0) != 0 ||
	    mpoFindSegment(parser, 0xFFE1) < 0 ||
	    mpoSelectIfd(parser, 0) != 0 ||
	    mpoGetTagValue(parser, 271, &info, NULL, 0) < 0) {
		return false;
	}
	SceSize len = info.count;
	char *buf = (char *)sce_paf_malloc(len);
	if (buf == NULL)
		return false;

	bool isSony = false;
	if (mpoGetTagValue(parser, 271, &info, buf, (int)len) >= 0) {
		buf[len - 1] = '\0';
		isSony = (sce_paf_strncmp("SONY", buf, sce_paf_strlen("SONY")) == 0);
	}
	sce_paf_free(buf);
	return isSony;
}

int MpoExifHelper::Parse(const string &path, MpoInfoResult *outResult)
{
	MpoCallbacks cb;
	cb.alloc = AllocCb;
	cb.allocUserData = m_heap;
	cb.free = FreeCb;
	cb.freeUserData = m_heap;
	cb.read = NULL;
	cb.readUserData = NULL;

	MpoParser *parser = NULL;
	int ret = mpoOpen(&parser, &cb, path.c_str());
	if (ret != 0)
		return ret;

	int primary = mpoFindPrimaryImage(parser);
	if (primary < 0)
		primary = 0;

	int offset = mpoGetImageOffset(parser, primary);
	if (offset < 0) {
		mpoClose(parser);
		return offset;
	}
	int size = mpoGetImageSize(parser, primary);
	if (size < 0) {
		mpoClose(parser);
		return size;
	}

	int typeVal = 0;
	int count = mpoGetImageCount(parser);
	if (count >= 0) {
		int dispCount = 0;
		for (int i = 0; i < count; i++) {
			if (mpoGetImageType(parser, i) == 0x00200002)
				dispCount++;
		}
		int imgType = mpoGetImageType(parser, primary);
		if (imgType == 0x00200001) {
			typeVal = 4;
		} else if (imgType == 0x00200003) {
			typeVal = 5;
		} else if (imgType == 0x00200002) {
			if (IsSonyMaker(parser)) {
				if (dispCount == 2)
					typeVal = 1;
				else if (dispCount > 2)
					typeVal = 2;
			} else {
				if (dispCount == 2)
					typeVal = 3;
				else if (dispCount > 2)
					typeVal = 6;
			}
		}
	}

	outResult->type = typeVal;
	outResult->offset = offset;
	outResult->size = size;
	mpoClose(parser);
	return 0;
}

/* --------------------------------------------------------------------------
 * ThemeNsxAccessor (0x8111e1fc..0x8111f93f)
 * -------------------------------------------------------------------------- */
namespace {

class ThemeNsxAccessorJob : public job::JobItem {
public:
	ThemeNsxAccessorJob(ThemeNsxAccessor *accessor)
		: job::JobItem("SceThemeSettingsNsxAccessorJob", NULL),
		  m_accessor(accessor),
		  m_statusCode(0)
	{
	}

	virtual ~ThemeNsxAccessorJob() {}

	virtual int Run()
	{
		HttpFile httpFile;
		HttpFile::OpenArg openArg;
		string url = ThemeNsxAccessor::BuildXmlUrl();
		int ret = openArg.ParseUrl(url.c_str());
		if (ret != 0)
			return ret;

		ret = httpFile.Open(&openArg);
		if (ret != 0) {
			if (ret == (int)0x80AF50B4)
				m_statusCode = 404;
			else
				httpFile.GetResponseCode(m_statusCode);
			return ret;
		}

		httpFile.GetResponseCode(m_statusCode);
		if (m_statusCode != 200)
			return -1;

		NsxXmlNode rootNode;
		NsxXmlSaxParser saxParser;
		shellXmlSaxCreate(&saxParser, &rootNode, true, true);

		common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate(0x2000);
		if (buf.get() == NULL) {
			shellXmlSaxDestroy(&saxParser);
			return -1;
		}

		bool isFinal = false;
		bool parsedOk = true;
		while (!isFinal) {
			int bytesRead = httpFile.Read(buf->GetAddr(), buf->GetSize());
			if (bytesRead < 0) {
				parsedOk = false;
				break;
			}
			isFinal = (bytesRead < (int)buf->GetSize());
			if (shellXmlSaxParse(&saxParser, (const char *)buf->GetAddr(),
					     (SceSize)bytesRead, isFinal) != 0) {
				parsedOk = false;
				break;
			}
		}

		if (parsedOk) {
			const NsxXmlNode &spc = shellXmlNodeFindChild(&rootNode, "spc");
			const NsxXmlNode &mtrl = shellXmlNodeFindChild(&spc, "mtrl");
			NsxXmlNode target = shellXmlNodeFindChild(&mtrl, "target");
			m_accessor->m_categoryId = target.text;
		}

		shellXmlSaxDestroy(&saxParser);
		return parsedOk ? 0 : -1;
	}

	virtual void Finish(int result)
	{
		m_accessor->OnFetchFinished(result, m_statusCode);
	}

	ThemeNsxAccessor *m_accessor;
	uint16_t m_statusCode;
};

} /* namespace */

ThemeNsxAccessor *ThemeNsxAccessor::Instance()
{
	static ThemeNsxAccessor s_instance;
	return &s_instance;
}

int ThemeNsxAccessor::StartFetch()
{
	common::SharedPtr<job::JobItem> item(new ThemeNsxAccessorJob(this));
	ThemeJobQueueManager::Instance()->GetQueue(2)->Enqueue(item);
	return 1;
}

int ThemeNsxAccessor::RequestFetch()
{
	if (!m_fetching) {
		StartFetch();
		m_fetching = true;
		return 1;
	}
	return 0;
}

void ThemeNsxAccessor::SetCallback(StoreLinkCallback cb, void *userData)
{
	m_callback = cb;
	m_userData = userData;
}

int ThemeNsxAccessor::SetNetMode(bool disable)
{
	SceUID pid = sceKernelGetProcessId();
	return SceNetInternal_0DFC23D6(pid, disable ? 0 : 2, 0);
}

string ThemeNsxAccessor::GetCategoryId()
{
	return m_categoryId;
}

string ThemeNsxAccessor::BuildXmlUrl()
{
	char urlBuf[256];
	char envBuf[32];
	char countryBuf[3];
	sce_paf_memset(urlBuf, 0, sizeof(urlBuf));
	sce_paf_memset(envBuf, 0, sizeof(envBuf));
	sce_paf_memset(countryBuf, 0, sizeof(countryBuf));

	SceSystemSettingsCore_51A8F9FA()->getString("/CONFIG/NP/env", envBuf, sizeof(envBuf), 0);
	string env(envBuf);

	SceSystemSettingsCore_51A8F9FA()->getString("/CONFIG/NP/country", countryBuf,
						    sizeof(countryBuf), 0);
	string country;
	country.append(1, (char)sce_paf_toupper(countryBuf[0]));
	country.append(1, (char)sce_paf_toupper(countryBuf[1]));

	sce_paf_snprintf(urlBuf, sizeof(urlBuf),
			 "https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.VT.%s-CATEGORYFORTHEME.xml",
			 env.c_str(), country.c_str());
	return string(urlBuf);
}

int ThemeNsxAccessor::GetEnableStoreLink(int *outVal)
{
	return SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/THEME/enable_store_link", outVal);
}

void ThemeNsxAccessor::OnFetchFinished(int result, uint16_t statusCode)
{
	if (result == 0) {
		if (statusCode == 200) {
			bool changed = false;
			int cur = 0;
			SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/THEME/enable_store_link",
								 &cur);
			if (cur == 0) {
				changed = true;
				SceSystemSettingsCore_51A8F9FA()->setInt(
					"/CONFIG/THEME/enable_store_link", 1);
			}
			if (m_callback != NULL) {
				m_callback(changed, true, m_userData);
				m_callback = NULL;
				m_userData = NULL;
			}
		}
	} else if (statusCode == 404) {
		bool changed = false;
		int cur = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/THEME/enable_store_link", &cur);
		if (cur == 1) {
			changed = true;
			SceSystemSettingsCore_51A8F9FA()->setInt(
				"/CONFIG/THEME/enable_store_link", 0);
		}
		if (m_callback != NULL) {
			m_callback(changed, false, m_userData);
			m_callback = NULL;
			m_userData = NULL;
		}
	} else {
		m_fetching = false;
	}
}

/* --------------------------------------------------------------------------
 * ThemeNullItem (0x8111f940..0x8111f993)
 * -------------------------------------------------------------------------- */
ThemeNullItem::ThemeNullItem(Plugin *plugin)
	: ThemeItemInterface(plugin)
{
}

ThemeNullItem::~ThemeNullItem()
{
}

/* --------------------------------------------------------------------------
 * ThemePhotoItem (0x8111f994..0x811204d2)
 * -------------------------------------------------------------------------- */
ThemePhotoItem::ThemePhotoItem(Plugin *plugin)
	: ThemeItemInterface(plugin),
	  m_observer(NULL),
	  m_groupWidget(NULL)
{
	sce_paf_memset(m_photoPath, 0, 0x570);
}

ThemePhotoItem::~ThemePhotoItem()
{
}

int ThemePhotoItem::OpenPhotoDialog()
{
	if (m_plugin->PageRoot(IDParam("", 0xA7598340u)) != NULL)
		return 0;

	ScePhotoImportDialogParam param;
	InitPhotoImportDialogParam(&param);
	sce_paf_memset(m_photoPath, 0, 0x570);
	param.itemData = (ScePhotoImportDialogItemData *)m_photoPath;
	param.visibleCategory = SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT;
	param.itemCount = 1;

	int ret = scePhotoImportDialogInit(&param);
	if (ret == 0) {
		Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = 149;
		m_plugin->PageOpen(IDParam("", 0xA7598340u), openParam);
		common::MainThreadCallList::Register(OnPollPhotoDialogCb, this);
	}
	return ret;
}

int ThemePhotoItem::OnSelect(ThemeModelObserver *observer)
{
	m_observer = observer;
	return OpenPhotoDialog();
}

void ThemePhotoItem::SetupThumbnail(ui::Widget *group, common::JobSlots *slots, int slotIdx)
{
	ui::Widget *icon = group->FindChild(IDParam("", 0x606CE998u), 0);
	if (icon != NULL) {
		intrusive_ptr<graph::Surface> tex =
			m_plugin->GetTexture(IDParam("", 0x684716CFu));
		math::v4 sz((float)tex->GetWidth(), (float)tex->GetHeight(), 0.0f, 0.0f);
		icon->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		icon->SetTexture(tex);
		icon->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}

	if (ThemeWallpaperState::Instance()->GetWallpaperType() == 1) {
		m_groupWidget = group;
		common::SharedPtr<job::JobItem> jobItem(
			new ThemeImageViewJob(m_plugin, string("ur0:shell/wallpaper/lock.png"),
					      string(""), 2, OnThumbnailLoadedCb, this));
		slots->Enqueue((uint32_t)slotIdx, ThemeJobQueueManager::Instance()->GetQueue(0),
			       jobItem);
	} else {
		ui::Widget *thumb = group->FindChild(IDParam("", 0xD4D9295Cu), 0);
		if (thumb != NULL) {
			intrusive_ptr<graph::Surface> empty;
			thumb->SetTexture(empty, 0, 1);
			thumb->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		}
		ui::Widget *btn = group->FindChild(IDParam("", 0xE5F00D8Cu), 0);
		if (btn != NULL) {
			intrusive_ptr<graph::Surface> tex =
				m_plugin->GetTexture(IDParam("", 0x8E336A76u));
			btn->SetTexture(tex);
		}
	}
}

string ThemePhotoItem::GetId()
{
	return string("photo_image");
}

wstring ThemePhotoItem::GetTitle()
{
	const wchar_t *s = m_plugin->GetString(IDParam("", 0xBD1E674Bu));
	return wstring(s != NULL ? s : L"");
}

string ThemePhotoItem::GetPackageImagePath()
{
	return string("");
}

int ThemePhotoItem::OnWallpaperApplied(int result)
{
	m_observer->OnApplyFinish(result);
	m_observer = NULL;
	return 0;
}

void ThemePhotoItem::PollPhotoDialog()
{
	if (scePhotoImportDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED)
		return;

	ScePhotoImportDialogResult res;
	sce_paf_memset(&res, 0, sizeof(res));
	scePhotoImportDialogGetResult(&res);

	common::MainThreadCallList::Unregister(OnPollPhotoDialogCb, this);

	Plugin::PageCloseParam closeParam;
	m_plugin->PageClose(IDParam("", 0xA7598340u), closeParam);

	int termRet = scePhotoImportDialogTerm();
	if (termRet != 0) {
		OnWallpaperApplied(termRet);
		return;
	}

	if (res.result == SCE_COMMON_DIALOG_RESULT_OK) {
		m_observer->OnApplyStart();
		string photoPath(m_photoPath);
		int ret = ThemeWallpaperState::Instance()->ApplyPhotoWallpaper(
			photoPath, m_photoFormat, m_photoOrientation, this);
		if (ret != 0)
			OnWallpaperApplied(ret);
	}
}

void ThemePhotoItem::OnPollPhotoDialogCb(void *userData)
{
	if (userData != NULL)
		static_cast<ThemePhotoItem *>(userData)->PollPhotoDialog();
}

void ThemePhotoItem::OnThumbnailLoaded(intrusive_ptr<graph::Surface> &surf)
{
	ui::Widget *thumb = m_groupWidget->FindChild(IDParam("", 0xD4D9295Cu), 0);
	if (thumb != NULL) {
		thumb->SetTexture(surf, 0, 1);
		thumb->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}
	ui::Widget *btn = m_groupWidget->FindChild(IDParam("", 0xE5F00D8Cu), 0);
	if (btn != NULL) {
		intrusive_ptr<graph::Surface> tex =
			m_plugin->GetTexture(IDParam("", 0xA6B4269Eu));
		btn->SetTexture(tex);
	}
}

void ThemePhotoItem::OnThumbnailLoadedCb(intrusive_ptr<graph::Surface> &surf, void *userData)
{
	if (userData != NULL)
		static_cast<ThemePhotoItem *>(userData)->OnThumbnailLoaded(surf);
}
