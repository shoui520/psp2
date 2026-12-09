/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdReqWaiter, GcdReqManager, GcdSendParamWrapper, GcdTask + 7 concrete task
 * subclasses, date/lowercase/surface decode helpers, and DialogEvent.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <wchar.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <graphics/surface/surface.h>
#include "gcd_common.h"

namespace gcd_dlg {

/* --- GcdReqWaiter --- */

GcdReqWaiter::GcdReqWaiter()
	: m_sema("SceGameCustomDataDlgReqLock", 0, 256, 0),
	  m_waiting(true),
	  m_result(0)
{
}

GcdReqWaiter::~GcdReqWaiter()
{
}

/* --- GcdReqManager --- */

GcdReqManager::GcdReqManager()
	: m_lock("SceGameCustomDataDlgSIManReqLock", 0),
	  m_activeReqId(-1)
{
	m_waiters.clear();
}

GcdReqManager::~GcdReqManager()
{
	for (paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		IntrusivePtr<GcdReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
	}
	m_waiters.clear();
}

IntrusivePtr<GcdReqWaiter> GcdReqManager::Register(SceInt32 reqId)
{
	if (m_waiters[reqId].Get() != NULL)
		return IntrusivePtr<GcdReqWaiter>();

	IntrusivePtr<GcdReqWaiter> waiter(new GcdReqWaiter());
	if (waiter.Get() == NULL)
		return IntrusivePtr<GcdReqWaiter>();

	m_waiters[reqId] = waiter;
	return waiter;
}

SceInt32 GcdReqManager::FindReqId(const IntrusivePtr<GcdReqWaiter> &waiter)
{
	for (paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second == waiter)
			return it->first;
	}
	return -1;
}

SceInt32 GcdReqManager::Wait(IntrusivePtr<GcdReqWaiter> waiter)
{
	m_activeReqId = FindReqId(waiter);
	if (waiter->m_waiting) {
		waiter->m_waiting = true;
		waiter->m_sema.Acquire();
	}
	return waiter->m_result;
}

void GcdReqManager::NotifyResult(SceInt32 reqId, SceInt32 result)
{
	paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.find(reqId);
	if (it != m_waiters.end()) {
		IntrusivePtr<GcdReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_result = result;
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
		m_activeReqId = -1;
		m_waiters.erase(it);
	}
}

/* --- GcdSendParamWrapper (0x8101f1c0, 0x81039cb8..0x81039db0) --- */

struct LangCodeEntry {
	SceInt32 code;
	const char *iso;
};

static const LangCodeEntry kLangCodeTable[20] = {
	{ 0,  "ja" },
	{ 1,  "en" },
	{ 2,  "fr" },
	{ 3,  "es" },
	{ 4,  "de" },
	{ 5,  "it" },
	{ 6,  "nl" },
	{ 7,  "pt" },
	{ 8,  "ru" },
	{ 9,  "ko" },
	{ 10, "zh-TW" },
	{ 11, "zh-CN" },
	{ 12, "fi" },
	{ 13, "sv" },
	{ 14, "da" },
	{ 15, "no" },
	{ 16, "pl" },
	{ 17, "pt-BR" },
	{ 18, "en-GB" },
	{ 19, "tr" }
};

static SceInt32 LookupLanguageCode(const char *langStr)
{
	if (langStr == NULL)
		return 1;
	for (SceSize i = 0; i < 20; ++i) {
		if (sce_paf_strcmp(kLangCodeTable[i].iso, langStr) == 0)
			return kLangCodeTable[i].code;
	}
	return 1;
}

GcdSendParamWrapper::GcdSendParamWrapper()
	: m_attachType(gcd_core::ATTACH_TYPE_GAME_DATA),
	  m_withItemId(false),
	  m_dataParam(NULL)
{
	m_dataSource.type = gcd_core::DATA_SOURCE_MEMORY;
	m_dataSource.ptr = NULL;
	m_dataSource.size = 0;
	m_thumbSource.type = gcd_core::DATA_SOURCE_MEMORY;
	m_thumbSource.ptr = NULL;
	m_thumbSource.size = 0;

	GcdDialogApp *app = GetApp();
	if (app == NULL)
		return;

	const SceGameCustomDataDialogParam &param = app->GetParam();
	m_dataParam = param.dataParam;

	const SendState &ss = app->GetSendState();
	m_message = gcd_core::Utf16ToUtf8(ss.m_body);

	for (SceSize i = 0; i < ss.m_recipients.size(); ++i) {
		if (ss.m_recipients[i].Get() != NULL)
			m_recipients.push_back(ss.m_recipients[i]->GetOnlineId());
	}

	if (m_dataParam == NULL)
		return;

	if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL) {
		m_attachType = gcd_core::ATTACH_TYPE_URL;
		const char *url = reinterpret_cast<const char *>(m_dataParam->SendUrlInfo.dataUrl);
		m_dataSource.ptr = url;
		m_dataSource.size = (url != NULL) ? sce_paf_strlen(url) : 0;
		m_withItemId = (m_dataParam->SendUrlInfo.withItemId != SCE_FALSE);
	} else if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND) {
		m_dataSource.ptr = m_dataParam->SendInfo.data;
		m_dataSource.size = m_dataParam->SendInfo.dataSize;
	}

	m_thumbSource.type = gcd_core::DATA_SOURCE_MEMORY;
	m_thumbSource.ptr = m_dataParam->SendInfo.thumbnail;
	m_thumbSource.size = m_dataParam->SendInfo.thumbnailSize;

	const SceUInt32 platCount = m_dataParam->SendInfo.availablePlatform.count;
	for (SceUInt32 i = 0; i < platCount && m_dataParam->SendInfo.availablePlatform.platformName != NULL; ++i) {
		const char *plat = reinterpret_cast<const char *>(
			m_dataParam->SendInfo.availablePlatform.platformName[i]);
		if (plat == NULL)
			continue;
		if (sce_paf_strcmp(plat, "PSVITA") == 0)
			m_platforms.push_back(gcd_core::PLATFORM_PSVITA);
		else if (sce_paf_strcmp(plat, "PS4") == 0)
			m_platforms.push_back(gcd_core::PLATFORM_PS4);
	}
}

GcdSendParamWrapper::~GcdSendParamWrapper()
{
}

const char *GcdSendParamWrapper::GetDataName() const
{
	return reinterpret_cast<const char *>(m_dataParam->SendInfo.dataName);
}

const char *GcdSendParamWrapper::GetDataDescription() const
{
	return reinterpret_cast<const char *>(m_dataParam->SendInfo.dataDetail);
}

SceSize GcdSendParamWrapper::GetLocalizedDataNameCount() const
{
	return m_dataParam->SendInfo.dataNameMultiLangNum;
}

SceInt32 GcdSendParamWrapper::GetLocalizedDataNameLang(SceSize idx) const
{
	return LookupLanguageCode(reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataNameMultiLang[idx].language));
}

const char *GcdSendParamWrapper::GetLocalizedDataName(SceSize idx) const
{
	return reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataNameMultiLang[idx].str);
}

SceSize GcdSendParamWrapper::GetLocalizedDataDescCount() const
{
	return m_dataParam->SendInfo.dataDetailMultiLangNum;
}

SceInt32 GcdSendParamWrapper::GetLocalizedDataDescLang(SceSize idx) const
{
	return LookupLanguageCode(reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataDetailMultiLang[idx].language));
}

const char *GcdSendParamWrapper::GetLocalizedDataDesc(SceSize idx) const
{
	return reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataDetailMultiLang[idx].str);
}

SceInt32 GcdSendParamWrapper::GetExpireMinutes() const
{
	return m_dataParam->SendInfo.expireMinutes;
}

/* --- GcdTask base --- */

__attribute__((noinline)) GcdTask::GcdTask()
	: m_taskId(-1),
	  m_canceled(false)
{
}

__attribute__((noinline)) GcdTask::~GcdTask()
{
}

void GcdTask::Cancel()
{
	m_canceled = true;
	IntrusivePtr<RefObj> self(this);
	GetApp()->GetEventMgr().PostSub(EV_TASK_CANCEL, 0, 0, self);
}

bool GcdTask::PruneQueueAndCurrent(paf::list<IntrusivePtr<GcdTask> > &queue,
				   const IntrusivePtr<GcdTask> &current)
{
	for (paf::list<IntrusivePtr<GcdTask> >::iterator it = queue.begin();
	     it != queue.end(); ) {
		IntrusivePtr<GcdTask> queued = *it;
		if (MatchesTask(queued))
			it = queue.erase(it);
		else
			++it;
	}

	if (MatchesTask(current))
		current->Cancel();

	return false;
}

bool GcdTask::MatchesTask(const IntrusivePtr<GcdTask> &other)
{
	SceInt32 otherType = 0;
	if (other.Get() != NULL)
		otherType = other->GetTypeBit();
	return otherType == GetTypeBit();
}

/* --- 7 concrete GcdTask subclasses (exact binary order 0x8101f86c..0x8102025c) --- */

namespace {

class FetchDetailTask : public GcdTask {
public:
	__attribute__((noinline)) explicit FetchDetailTask(IntrusivePtr<GcdItemEntry> entry)
	{
		m_entry = entry;
	}
	virtual ~FetchDetailTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_DETAIL; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_DETAIL_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL || m_entry->GetItem() == NULL)
			return -1;
		return GetApp()->GetServiceClient().FetchItemDetail(
			m_entry->GetItem()->GetItemId());
	}
};

class FetchListTask : public GcdTask {
public:
	FetchListTask() {}
	virtual ~FetchListTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_LIST; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_LIST_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient().FetchItemList();
	}
};

class FetchIndexIconTask : public GcdTask {
public:
	__attribute__((noinline)) explicit FetchIndexIconTask(IntrusivePtr<GcdItemEntry> entry)
	{
		m_entry = entry;
	}
	virtual ~FetchIndexIconTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_INDEX_ICON; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_INDEX_ICON_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL || m_entry->GetItem() == NULL)
			return -1;
		return GetApp()->GetServiceClient().FetchIndexIcon(
			m_entry->GetItem()->GetItemId());
	}
};

class FetchThumbnailTask : public GcdTask {
public:
	__attribute__((noinline)) explicit FetchThumbnailTask(IntrusivePtr<GcdItemEntry> entry)
	{
		m_entry = entry;
	}
	virtual ~FetchThumbnailTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_THUMBNAIL; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_THUMBNAIL_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL || m_entry->GetItem() == NULL)
			return -1;
		return GetApp()->GetServiceClient().FetchThumbnail(
			m_entry->GetItem()->GetItemId());
	}
};

class InitServiceTask : public GcdTask {
public:
	InitServiceTask() {}
	virtual ~InitServiceTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_INIT; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_INIT_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		SceInt32 ret = GetApp()->GetServiceClient().Initialize();
		if (gcd_core::CheckMessagesDbCorrupt())
			GetApp()->GetDataMgr()->SetDbCorrupt(true);
		return ret;
	}
};

class SendItemTask : public GcdTask {
public:
	SendItemTask() {}
	virtual ~SendItemTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SEND; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SEND_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient().SendItem();
	}
};

class UpdateFlagTask : public GcdTask {
public:
	__attribute__((noinline)) UpdateFlagTask(IntrusivePtr<GcdItemEntry> entry, SceInt32 flagKind)
		: m_flagKind(flagKind)
	{
		m_entry = entry;
	}
	virtual ~UpdateFlagTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_UPDATE_FLAG; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_UPDATE_FLAG_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL || m_entry->GetItem() == NULL)
			return -1;
		if (m_entry->GetItem()->IsSeen())
			return 0;
		if ((m_flagKind & 1) != 0 && m_entry->GetItem()->IsDataUsed())
			return 0;
		return GetApp()->GetServiceClient().UpdateItemFlag(
			m_entry->GetItem()->GetItemId(), m_flagKind);
	}

private:
	SceInt32 m_flagKind;
};

} /* anonymous namespace */

IntrusivePtr<GcdTask> EnqueueFetchDetailTask(IntrusivePtr<GcdItemEntry> entry)
{
	FetchDetailTask *task = new FetchDetailTask(entry);
	if (task == NULL)
		return IntrusivePtr<GcdTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
}

SceInt32 EnqueueFetchListTask()
{
	FetchListTask *task = new FetchListTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

IntrusivePtr<GcdTask> EnqueueFetchIndexIconTask(IntrusivePtr<GcdItemEntry> entry)
{
	FetchIndexIconTask *task = new FetchIndexIconTask(entry);
	if (task == NULL)
		return IntrusivePtr<GcdTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
}

IntrusivePtr<GcdTask> EnqueueFetchThumbnailTask(IntrusivePtr<GcdItemEntry> entry)
{
	FetchThumbnailTask *task = new FetchThumbnailTask(entry);
	if (task == NULL)
		return IntrusivePtr<GcdTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
}

SceInt32 EnqueueInitServiceTask()
{
	InitServiceTask *task = new InitServiceTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

SceInt32 EnqueueSendItemTask()
{
	SendItemTask *task = new SendItemTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

SceInt32 EnqueueUpdateFlagTask(IntrusivePtr<GcdItemEntry> entry, SceInt32 flagKind)
{
	UpdateFlagTask *task = new UpdateFlagTask(entry, flagKind);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<GcdTask>(task));
	return 0;
}

/* --- 5 shared formatting / lowercase / surface helpers (0x81020284..0x8102073e) --- */

paf::wstring FormatUtcDateTime(SceUInt64 utcTick, const wchar_t *fmt)
{
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64];
	buf[0] = L'\0';
	memset(&buf[1], 0, sizeof(buf) - sizeof(wchar_t));
	pdt.Format(buf, 64, fmt, false);
	return paf::wstring(buf);
}

paf::wstring FormatCurrentLocalDateTime()
{
	SceUInt64 nowUtc = 0;
	paf::rtc::GetCurrentTick(&nowUtc);
	SceUInt64 utcCopy = nowUtc;
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utcCopy, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64];
	buf[0] = L'\0';
	memset(&buf[1], 0, sizeof(buf) - sizeof(wchar_t));
	pdt.Format(buf, 64, L"%x %X", false);
	return paf::wstring(buf);
}

paf::string ToLowerAscii(const paf::string &src)
{
	SceSize allocSize = src.size() + 1;
	char *buf = static_cast<char *>(sce_paf_malloc(allocSize));
	if (buf != NULL)
		sce_paf_memset(buf, 0, allocSize);

	if (buf == NULL)
		return paf::string("");

	sce_paf_strncpy(buf, src.c_str(), src.size());
	SceSize len = src.size();
	for (SceSize i = 0; i < len; ++i) {
		if (buf[i] >= 'A' && buf[i] <= 'Z')
			buf[i] = static_cast<char>(buf[i] + 32);
	}
	paf::string out(buf);
	sce_paf_free(buf);
	return out;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> &file, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind)
{
	*outError = 0;
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (!file) {
		*outError = -1;
		return surf;
	}

	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = cancelCtx;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (kind == 2) {
		opt.scale.w = 96;
		opt.scale.h = 96;
	} else if (kind == 3) {
		opt.scale.w = 220;
		opt.scale.h = 124;
	}

	surf = paf::graph::Surface::Load(plugin->m_surface_pool, file, &opt);
	file->Close();
	file.reset();
	return surf;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromBuffer(
	const void *buf, SceInt64 size, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind)
{
	*outError = 0;
	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = cancelCtx;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (kind == 2) {
		opt.scale.w = 96;
		opt.scale.h = 96;
	} else if (kind == 3) {
		opt.scale.w = 220;
		opt.scale.h = 124;
	}

	return paf::graph::Surface::Load(
		plugin->m_surface_pool, const_cast<void *>(buf), size, &opt);
}

} /* namespace gcd_dlg */
