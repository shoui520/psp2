#include "addcont_sublist.h"
#include "gamedata_jobs.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/string.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_button.h>
#include <widget/w_image_button.h>
#include <livespace_db/lsdb_keys.h>

#include <rtc/rtc.h>

extern int32_t gamedataReadLocalSfo(const char *path, int32_t type, LocalSfoInfo *out);
extern int32_t gamedataGetAccountId(uint64_t *outAccountId);
extern int32_t gamedataCalcDirSize(const char *dirPath, uint64_t *outSize,
				   int32_t (*cancelCb)(void *), void *cancelArg,
				   int32_t flags, uint64_t alignSize);
extern paf::wstring shellFormatText(const wchar_t *fmt,
				    const wchar_t * = L"", const wchar_t * = L"",
				    const wchar_t * = L"", const wchar_t * = L"",
				    const wchar_t * = L"", const wchar_t * = L"",
				    const wchar_t * = L"", const wchar_t * = L"",
				    const wchar_t * = L"", const wchar_t * = L"",
				    const wchar_t * = L"");

static const char s_addcontVisTypeName[] = "psp2_addcont_item_visualizer";

static const uint32_t kHashAddcontNoLimit    = 0x97546463u;
static const uint32_t kHashAddcontExpired    = 0x7B505BD4u;
static const uint32_t kHashAddcontRemainDays = 0xF3C900E6u;
static const uint32_t kHashAddcontRemainHrs  = 0x95E84DEBu;
static const uint32_t kHashAddcontRemainMins = 0x04A9BD22u;
static const uint32_t kHashAddcontItemBtn    = 0x5205856Au;
static const uint32_t kHashAddcontBroken     = 0x8F2B09B2u;
static const uint32_t kHashAddcontNoLicense  = 0x05866819u;
static const uint32_t kHashAddcontExpireFmt  = 0xE2C01FF5u;
static const uint32_t kHashAddcontStartFmt   = 0xE44D3DA0u;

namespace {

static int32_t isJobCanceled(void *arg)
{
	paf::job::JobItem *job = static_cast<paf::job::JobItem *>(arg);
	if (job != NULL)
		return job->IsCanceled();
	return 0;
}

class UpdateItemCountJob : public paf::common::SlotJobItem {
public:
	UpdateItemCountJob(const paf::string &contentPath, paf::Plugin *plugin)
		: paf::common::SlotJobItem("UpdateItemCountJob", NULL),
		  m_contentPath(contentPath),
		  m_plugin(plugin),
		  m_flag(false)
	{
		sce_paf_memset(&m_data, 0, sizeof(m_data));
	}

	virtual ~UpdateItemCountJob() {}

	virtual int32_t Run()
	{
		LocalSfoInfo *sfo = static_cast<LocalSfoInfo *>(sce_paf_malloc(sizeof(LocalSfoInfo)));
		if (sfo != NULL) {
			sce_paf_memset(sfo, 0, sizeof(LocalSfoInfo));
			gamedataReadLocalSfo(m_contentPath.c_str(), 2, sfo);
			sce_paf_strncpy(m_data.title, sfo->param.title, sizeof(m_data.title));
			m_data.isBrokenOrUnlicensed = (sfo->isCorrupted == 1);
			sce_paf_free(sfo);
		}

		uint64_t accountId = 0;
		if (gamedataGetAccountId(&accountId) < 0)
			accountId = 0;

		GameDataLicenseInfo *lic = new GameDataLicenseInfo();
		if (lic != NULL) {
			if (lic->CheckNotRequired(paf::string(m_contentPath.c_str())) == 0) {
				m_data.isBrokenOrUnlicensed = true;
				delete lic;
			} else {
				int32_t ret = lic->Load(paf::string(m_contentPath.c_str()), &accountId);
				if (ret >= 0) {
					m_data.hasValidLicense = lic->m_isValid;
					m_data.startTick = lic->m_startTick;
					m_data.expTick = lic->m_endTick;
					m_data.totalSize = (uint64_t)(int64_t)lic->m_contentSize;
					sce_paf_memset(&m_data.purchaseDate, 0, sizeof(m_data.purchaseDate));
					sce_paf_memcpy(&m_data.purchaseDate, &lic->m_purchaseDate, sizeof(m_data.purchaseDate));
				}
				delete lic;
			}
		}

		uint64_t dirSize = 0;
		if (gamedataCalcDirSize(m_contentPath.c_str(), &dirSize, isJobCanceled, this, 0, 0x400) >= 0) {
			struct DevctlInfo {
				uint64_t maxSize;
				uint64_t freeSize;
				uint32_t clusterSize;
				uint32_t reserved;
			} devInfo;
			uint64_t cluster = 0x8000;
			if (sceIoDevctl("ux0:", 0x3001, NULL, 0, &devInfo, sizeof(devInfo)) >= 0)
				cluster = devInfo.clusterSize;
			m_data.totalSize = dirSize + ((m_data.totalSize + cluster - 1) / cluster) * cluster;
		}
		return 0;
	}

	paf::string m_contentPath;
	uint32_t m_alignPad;
	AddcontItemData m_data;
	paf::Plugin *m_plugin;
	bool m_flag;
};
typedef char UpdateItemCountJobSize[sizeof(UpdateItemCountJob) == 0xE8 ? 1 : -1];

static void formatUtcTickLocal(uint64_t utcTick, paf::wstring *outStr)
{
	uint64_t localTick;
	paf::rtc::DateTime dt;
	if (paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick) >= 0 &&
	    paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL) >= 0) {
		wchar_t buf[64] = { 0 };
		paf::datetime::DateTime fmtDt(dt.year, dt.month, dt.day,
					      dt.hour, dt.minute, dt.second, dt.microsecond);
		fmtDt.Format(buf, sizeof(buf), L"%c", false);
		*outStr = buf;
	}
}

} /* anonymous namespace */

bool AddcontItemVisualizer::IsInherit(const char *type) const
{
	if (type == s_addcontVisTypeName)
		return true;
	return filelist::BasicVisualizer::IsInherit(type);
}

const char *AddcontItemVisualizer::GetTypeName() const
{
	return s_addcontVisTypeName;
}

const char *AddcontItemVisualizer::TypeName()
{
	return s_addcontVisTypeName;
}

AddcontItemVisualizer::AddcontItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
					     const paf::IDParam &templateId,
					     const paf::IDParam &itemId,
					     const paf::string &contentPath,
					     CreatedCallback onCreated, void *onCreatedArg)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
	  m_contentPath(),
	  m_onCreated(onCreated),
	  m_onCreatedArg(onCreatedArg),
	  m_itemJobSlots()
{
	m_contentPath = contentPath;
	paf::ui::ListItem *listItem = filelist::BasicVisualizer::GetListItem();
	if (listItem != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(paf::string("tex_list_flat")));
		listItem->SetTexture(tex, 0, 0);

		paf::ui::Widget *btn = listItem->FindChild(paf::IDParam(paf::string("filelist_psp2addcont_item_button")), 0);
		if (btn != NULL && btn->IsInherit(paf::ui::ImageButton::TypeName())) {
			static_cast<paf::ui::ButtonBase *>(btn)->EnableLongPressTextAutoScroll(500);
			listItem->SetTextAutoScrollTarget(paf::IDParam(paf::string("filelist_psp2addcont_item_button")));
		}
	}

	sce_paf_memset(&m_data, 0, sizeof(m_data));
	m_itemJobSlots.SetRemovedFunction(OnJobRemoved, this);
	paf::common::SharedPtr<paf::job::JobItem> job(new UpdateItemCountJob(m_contentPath, m_plugin));
	m_itemJobSlots.Enqueue(0, paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
}

#ifdef FW_TYPE_TOOL
void AddcontItemVisualizer::StartReloadJob()
{
	sce_paf_memset(&m_data, 0, sizeof(m_data));
	m_itemJobSlots.SetRemovedFunction(OnJobRemoved, this);
	paf::common::SharedPtr<paf::job::JobItem> job(new UpdateItemCountJob(m_contentPath, m_plugin));
	m_itemJobSlots.Enqueue(
		0, paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
		job);
}
#endif

uint64_t AddcontItemVisualizer::GetTotalSize() const
{
	return m_data.totalSize;
}

paf::wstring AddcontItemVisualizer::FormatStartDate() const
{
	paf::wstring result;
	if (!m_data.hasValidLicense) {
		result = L"";
		return result;
	}
	uint64_t utcTick = m_data.startTick;
	uint64_t localTick;
	paf::rtc::DateTime dt;
	int32_t ret = paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	if (ret >= 0) {
		ret = paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);
		if (ret >= 0) {
			wchar_t buf[64] = { 0 };
			paf::datetime::DateTime fmtDt(dt.year, dt.month, dt.day,
						      dt.hour, dt.minute, dt.second, dt.microsecond);
			fmtDt.Format(buf, sizeof(buf), L"%c", false);
			result = buf;
		}
	}
	if (ret > 0 || m_data.startTick == 0x7FFFFFFFFFFFFFFFULL)
		result = L"";
	return result;
}

paf::wstring AddcontItemVisualizer::FormatExpireDate() const
{
	paf::wstring result;
	if (!m_data.hasValidLicense) {
		result = L"";
		return result;
	}
	uint64_t utcTick = m_data.expTick;
	uint64_t localTick;
	paf::rtc::DateTime dt;
	int32_t ret = paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	if (ret >= 0) {
		ret = paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);
		if (ret >= 0) {
			wchar_t buf[64] = { 0 };
			paf::datetime::DateTime fmtDt(dt.year, dt.month, dt.day,
						      dt.hour, dt.minute, dt.second, dt.microsecond);
			fmtDt.Format(buf, sizeof(buf), L"%c", false);
			result = buf;
		}
	}
	if (ret > 0 || m_data.expTick == 0x7FFFFFFFFFFFFFFFULL)
		result = L"";
	return result;
}

int32_t AddcontItemVisualizer::FormatRtcDateTime(paf::rtc::DateTime dt, paf::wstring *outText) const
{
	uint64_t tick;
	int32_t ret = paf::rtc::ConvertDateTimeToTick(&dt, &tick);
	if (ret < 0)
		return ret;

	uint64_t utcTick = tick;
	uint64_t localTick;
	ret = paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	if (ret >= 0) {
		paf::rtc::DateTime localDt;
		ret = paf::rtc::ConvertTickToDateTime(&localTick, &localDt, NULL);
		if (ret >= 0) {
			wchar_t buf[64] = { 0 };
			paf::datetime::DateTime fmtDt(localDt.year, localDt.month, localDt.day,
						      localDt.hour, localDt.minute, localDt.second, localDt.microsecond);
			fmtDt.Format(buf, sizeof(buf), L"%c", false);
			*outText = buf;
			ret = 0;
		}
	}
	return (ret >= 0) ? 0 : ret;
}

paf::wstring AddcontItemVisualizer::FormatPurchaseDate() const
{
	paf::wstring result;
	if (!m_data.hasValidLicense || FormatRtcDateTime(m_data.purchaseDate, &result) > 0)
		result = L"";
	return result;
}

paf::wstring AddcontItemVisualizer::FormatRemainingTime() const
{
	paf::wstring result;
	if (!m_data.hasValidLicense) {
		result = L"";
		return result;
	}

	if (m_data.expTick == 0x7FFFFFFFFFFFFFFFULL) {
		paf::IDParam id(kHashAddcontNoLimit);
		result = m_plugin->GetString(id);
		return result;
	}

	SceRtcTick nowTick = { 0 };
	if (sceRtcGetCurrentNetworkTick(&nowTick) != 0) {
		result = L"";
		return result;
	}

	if (nowTick.tick >= m_data.expTick) {
		paf::IDParam id(kHashAddcontExpired);
		result = m_plugin->GetString(id);
		return result;
	}

	uint64_t totalMins = (m_data.expTick - nowTick.tick) / 60000000ULL;
	uint32_t hours = (uint32_t)(totalMins / 60ULL);
	uint32_t mins = (uint32_t)(totalMins % 60ULL);

	if (hours >= 48) {
		wchar_t numBuf[16] = { 0 };
		sce_paf_swprintf(numBuf, 32, L"%d", hours / 24);
		paf::IDParam id(kHashAddcontRemainDays);
		result = shellFormatText(m_plugin->GetString(id), numBuf,
					 L"", L"", L"", L"", L"", L"", L"", L"", L"");
	} else {
		wchar_t hrBuf[16] = { 0 };
		paf::wstring hrStr;
		if (hours != 0) {
			sce_paf_swprintf(hrBuf, 32, L"%d", hours);
			paf::IDParam id(kHashAddcontRemainHrs);
			hrStr = shellFormatText(m_plugin->GetString(id), hrBuf,
						L"", L"", L"", L"", L"", L"", L"", L"", L"");
		}
		wchar_t minBuf[16] = { 0 };
		sce_paf_swprintf(minBuf, 32, L"%d", mins);
		paf::IDParam id(kHashAddcontRemainMins);
		paf::wstring minStr = shellFormatText(m_plugin->GetString(id), minBuf,
						      L"", L"", L"", L"", L"", L"", L"", L"", L"");
		result = hrStr + minStr;
	}
	return result;
}

void AddcontItemVisualizer::OnJobRemoved(uint32_t slotIndex,
					 paf::common::SharedPtr<paf::job::JobItem> job,
					 void *userData)
{
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	if (slotIndex == 0) {
		AddcontItemVisualizer *self = static_cast<AddcontItemVisualizer *>(userData);
		UpdateItemCountJob *countJob = static_cast<UpdateItemCountJob *>(jobRef.get());
		self->m_data = countJob->m_data;
		self->UpdateText(&self->m_data);
	}
}

void AddcontItemVisualizer::UpdateText(const AddcontItemData *data)
{
	paf::ui::Widget *listItem = GetListItem();
	paf::IDParam btnId(kHashAddcontItemBtn);
	paf::ui::Widget *btn = listItem->FindChild(btnId, 0);
	if (btn == NULL)
		return;

	if (data->isBrokenOrUnlicensed) {
		paf::IDParam msgId(kHashAddcontBroken);
		paf::wstring msg(m_plugin->GetString(msgId));
		btn->SetString(msg);
		return;
	}

	paf::string titleStr(data->title);
	if (!titleStr.empty()) {
		char *p = const_cast<char *>(titleStr.c_str());
		for (size_t i = 0; p[i] != '\0'; ++i) {
			if (p[i] == '\n')
				p[i] = ' ';
		}
	}

	paf::wstring finalStr;
	paf::wstring titleW;
	paf::wstring subStr;
	paf::wstring dateStr;
	paf::common::Utf8ToUtf16(titleStr.c_str(), &titleW, 0);

	if (data->hasValidLicense) {
		SceRtcTick nowTick = { 0 };
		int32_t rtcRet = sceRtcGetCurrentNetworkTick(&nowTick);
		if (rtcRet != 0) {
			if (data->startTick == 0x7FFFFFFFFFFFFFFFULL) {
				if (data->expTick != 0x7FFFFFFFFFFFFFFFULL) {
					formatUtcTickLocal(data->expTick, &dateStr);
					paf::IDParam fmtId(kHashAddcontExpireFmt);
					subStr = shellFormatText(m_plugin->GetString(fmtId), dateStr.c_str(),
								 L"", L"", L"", L"", L"", L"", L"", L"", L"");
				}
			} else {
				formatUtcTickLocal(data->startTick, &dateStr);
				paf::IDParam fmtId(kHashAddcontStartFmt);
				subStr = shellFormatText(m_plugin->GetString(fmtId), dateStr.c_str(),
							 L"", L"", L"", L"", L"", L"", L"", L"", L"");
			}
		} else if (data->startTick == 0x7FFFFFFFFFFFFFFFULL) {
			if (data->expTick != 0x7FFFFFFFFFFFFFFFULL) {
				if (data->expTick >= nowTick.tick) {
					formatUtcTickLocal(data->expTick, &dateStr);
					paf::IDParam fmtId(kHashAddcontExpireFmt);
					subStr = shellFormatText(m_plugin->GetString(fmtId), dateStr.c_str(),
								 L"", L"", L"", L"", L"", L"", L"", L"", L"");
				} else {
					paf::IDParam msgId(kHashAddcontExpired);
					subStr = m_plugin->GetString(msgId);
				}
			}
		} else if (data->expTick == 0x7FFFFFFFFFFFFFFFULL) {
			if (data->startTick > nowTick.tick) {
				formatUtcTickLocal(data->startTick, &dateStr);
				paf::IDParam fmtId(kHashAddcontStartFmt);
				subStr = shellFormatText(m_plugin->GetString(fmtId), dateStr.c_str(),
							 L"", L"", L"", L"", L"", L"", L"", L"", L"");
			}
		} else if (data->startTick <= nowTick.tick) {
			if (data->expTick >= nowTick.tick) {
				formatUtcTickLocal(data->expTick, &dateStr);
				paf::IDParam fmtId(kHashAddcontExpireFmt);
				subStr = shellFormatText(m_plugin->GetString(fmtId), dateStr.c_str(),
							 L"", L"", L"", L"", L"", L"", L"", L"", L"");
			} else {
				paf::IDParam msgId(kHashAddcontExpired);
				subStr = m_plugin->GetString(msgId);
			}
		} else {
			formatUtcTickLocal(data->startTick, &dateStr);
			paf::IDParam fmtId(kHashAddcontStartFmt);
			subStr = shellFormatText(m_plugin->GetString(fmtId), dateStr.c_str(),
						 L"", L"", L"", L"", L"", L"", L"", L"", L"");
		}
	} else {
		paf::IDParam msgId(kHashAddcontNoLicense);
		subStr = m_plugin->GetString(msgId);
	}

	if (!subStr.empty()) {
		finalStr = titleW + L"\n" + subStr;
		btn->SetString(finalStr);
		if (btn->IsInherit(paf::ui::Button::TypeName())) {
			paf::graph::DrawObj *drawObj = btn->GetDrawObj(1);
			if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
				paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(btn->GetDrawObj(1));
				if (textObj != NULL)
					textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, titleW.size() + 1, subStr.size(), 20.0f);
			}
		}
	} else {
		btn->SetString(titleW);
	}
}

void AddcontItemVisualizer::Stop()
{
	m_itemJobSlots.CancelAll();
	filelist::BasicVisualizer::Stop();
}

AddcontItemVisualizerFactory::AddcontItemVisualizerFactory(const AddcontItemVisualizerFactoryParam &param)
	: m_param(param)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> AddcontItemVisualizerFactory::Create(
	paf::ui::Widget *parent, const paf::string &contentPath)
{
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
		new AddcontItemVisualizer(parent, m_param.plugin, m_param.templateId,
					  m_param.itemId, contentPath,
					  m_param.onCreated, m_param.userData));
	if (vis.get() != NULL && m_param.onCreated != NULL)
		m_param.onCreated(static_cast<AddcontItemVisualizer *>(vis.get()), m_param.userData);
	return vis;
}

paf::math::v4 AddcontItemVisualizerFactory::GetVisualSize() const
{
	return m_param.visualSize;
}

AddcontItemVisualizerFactoryParam::AddcontItemVisualizerFactoryParam(
	paf::Plugin *p, AddcontItemVisualizer::CreatedCallback cb, void *ud)
	: plugin(p),
	  templateId(paf::string("filelist_template_psp2addcont_item")),
	  itemId(paf::string("filelist_psp2addcont_item")),
	  visualSize(80.0f, 80.0f, 80.0f, 80.0f),
	  onCreated(cb),
	  userData(ud)
{
}
