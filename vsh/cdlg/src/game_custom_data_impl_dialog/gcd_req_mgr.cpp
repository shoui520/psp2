/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdReqWaiter, GcdReqManager, GcdSendParamWrapper, concrete GcdTask jobs,
 * date/ID/parental/surface helpers, and DialogEvent.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <graphics/surface/surface.h>
#include "gcd_common.h"

namespace paf {

/* Out-of-line specialization required by popup_list.cpp (declared in widget.h) */
template<>
int vector<ui::FocusShape, allocator<ui::FocusShape> >::push_back(const ui::FocusShape &val)
{
	int result;

	if (count + 1 <= limit || (result = reserve(limit + 10)) != 0) {
		PAF_PLACEMENT_NEW_COPY(&ptr[count], ui::FocusShape, val);
		result = ++count;
	}
	return result;
}

} /* namespace paf */

namespace gcd_dlg {

/* --- DialogEvent --- */

DialogEvent::DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			 const IntrusivePtr<RefObj> &obj)
	: m_id(id),
	  m_pad(0),
	  m_valueA(valueA),
	  m_valueB(valueB),
	  m_obj(obj),
	  m_flags(0)
{
}

DialogEvent::~DialogEvent()
{
}

void DialogEvent::Cancel()
{
	m_flags |= 1u;
}

/* --- GcdReqWaiter --- */

GcdReqWaiter::GcdReqWaiter()
	: m_lock("SceGameCustomDataDlgReqLock", 0),
	  m_sema("SceGameCustomDataDlgReqLock", 0, 1, 0),
	  m_result(SCE_OK),
	  m_done(false)
{
}

GcdReqWaiter::~GcdReqWaiter()
{
}

SceInt32 GcdReqWaiter::Wait()
{
	m_sema.Acquire();
	m_lock.Lock();
	SceInt32 res = m_result;
	m_lock.Unlock();
	return res;
}

void GcdReqWaiter::Complete(SceInt32 result)
{
	m_lock.Lock();
	bool notify = !m_done;
	m_result = result;
	m_done = true;
	m_lock.Unlock();
	if (notify)
		m_sema.Release();
}

/* --- GcdReqManager --- */

GcdReqManager::GcdReqManager()
	: m_lock("SceGameCustomDataDlgSIManReqLock", 0)
{
}

GcdReqManager::~GcdReqManager()
{
	CancelAll();
}

IntrusivePtr<GcdReqWaiter> GcdReqManager::Register(SceInt32 reqId)
{
	IntrusivePtr<GcdReqWaiter> waiter(new GcdReqWaiter());
	m_waiters[reqId] = waiter;
	return waiter;
}

SceInt32 GcdReqManager::WaitAndRemove(const IntrusivePtr<GcdReqWaiter> &waiter)
{
	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 res = waiter->Wait();

	m_lock.Lock();
	for (paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second == waiter) {
			m_waiters.erase(it);
			break;
		}
	}
	m_lock.Unlock();
	return res;
}

void GcdReqManager::NotifyResult(SceInt32 reqId, SceInt32 result)
{
	paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.find(reqId);
	if (it != m_waiters.end()) {
		if (it->second.Get() != NULL)
			it->second->Complete(result);
		m_waiters.erase(it);
	}
}

void GcdReqManager::CancelAll()
{
	m_lock.Lock();
	for (paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second.Get() != NULL)
			it->second->Complete(gcd_core::kErrRequestBusy);
	}
	m_waiters.clear();
	m_lock.Unlock();
}

/* --- GcdSendParamWrapper (21-slot vtable implementing IGcdSendParam) --- */

class GcdSendParamWrapper : public gcd_core::IGcdSendParam {
public:
	GcdSendParamWrapper()
		: m_withItemId(false),
		  m_isUrlMode(false),
		  m_expireMinutes(0),
		  m_thumbnail(NULL),
		  m_thumbnailSize(0),
		  m_data(NULL),
		  m_dataSize(0),
		  m_isForward(false)
	{
		InitFromApp();
	}

	virtual ~GcdSendParamWrapper() {}

	virtual const paf::vector<paf::string> &GetRecipients() const { return m_recipients; }
	virtual const paf::string &GetMessage() const { return m_message; }
	virtual const paf::string &GetDataName() const { return m_dataName; }
	virtual const paf::vector<gcd_core::LocalizedString> &GetLocalizedDataNames() const { return m_localizedNames; }
	virtual const paf::string &GetDataDescription() const { return m_dataDescription; }
	virtual const paf::vector<gcd_core::LocalizedString> &GetLocalizedDataDescriptions() const { return m_localizedDescs; }
	virtual const paf::string &GetDataUrl() const { return m_dataUrl; }
	virtual bool GetWithItemId() const { return m_withItemId; }
	virtual bool IsUrlMode() const { return m_isUrlMode; }
	virtual SceInt32 GetExpireMinutes() const { return m_expireMinutes; }
	virtual const paf::vector<paf::string> &GetAvailablePlatforms() const { return m_platforms; }
	virtual const void *GetThumbnail() const { return m_thumbnail; }
	virtual SceSize GetThumbnailSize() const { return m_thumbnailSize; }
	virtual const void *GetData() const { return m_data; }
	virtual SceSize GetDataSize() const { return m_dataSize; }
	virtual bool IsForward() const { return m_isForward; }
	virtual const paf::string &GetNpTitleId() const { return m_npTitleId; }
	virtual const paf::string &GetNpCommunicationId() const { return m_npCommId; }
	virtual const paf::string &GetContentId() const { return m_contentId; }

private:
	void InitFromApp()
	{
		GcdDialogApp *app = GetApp();
		if (app == NULL)
			return;

		m_npTitleId = app->GetTitleId();
		m_npCommId = app->GetCommIdStr();

		const SendState &ss = app->GetSendState();
		for (SceSize i = 0; i < ss.m_selectedUsers.size(); ++i) {
			if (ss.m_selectedUsers[i].Get() != NULL)
				m_recipients.push_back(ss.m_selectedUsers[i]->GetOnlineId());
		}

		if (!ss.m_messageText.empty()) {
			gcd_core::ConvertUtf16ToUtf8(ss.m_messageText.c_str(),
						     ss.m_messageText.size(), m_message);
		}

		const SceGameCustomDataDialogParam &param = app->GetDialogParam();
		if (param.dataParam == NULL)
			return;

		if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL) {
			const typeof(param.dataParam->SendUrlInfo) &si = param.dataParam->SendUrlInfo;
			m_isUrlMode = true;
			if (si.dataName != NULL)
				m_dataName = reinterpret_cast<const char *>(si.dataName);
			for (SceUInt32 i = 0; i < si.dataNameMultiLangNum && si.dataNameMultiLang != NULL; ++i) {
				if (si.dataNameMultiLang[i].language != NULL && si.dataNameMultiLang[i].str != NULL) {
					gcd_core::LocalizedString ls;
					ls.language = reinterpret_cast<const char *>(si.dataNameMultiLang[i].language);
					ls.value = reinterpret_cast<const char *>(si.dataNameMultiLang[i].str);
					m_localizedNames.push_back(ls);
				}
			}
			if (si.dataDetail != NULL)
				m_dataDescription = reinterpret_cast<const char *>(si.dataDetail);
			for (SceUInt32 i = 0; i < si.dataDetailMultiLangNum && si.dataDetailMultiLang != NULL; ++i) {
				if (si.dataDetailMultiLang[i].language != NULL && si.dataDetailMultiLang[i].str != NULL) {
					gcd_core::LocalizedString ls;
					ls.language = reinterpret_cast<const char *>(si.dataDetailMultiLang[i].language);
					ls.value = reinterpret_cast<const char *>(si.dataDetailMultiLang[i].str);
					m_localizedDescs.push_back(ls);
				}
			}
			if (si.dataUrl != NULL)
				m_dataUrl = reinterpret_cast<const char *>(si.dataUrl);
			m_withItemId = (si.withItemId != SCE_FALSE);
			m_expireMinutes = si.expireMinutes;
			m_thumbnail = si.thumbnail;
			m_thumbnailSize = si.thumbnailSize;
			for (SceUInt32 i = 0; i < si.availablePlatform.count && si.availablePlatform.platformName != NULL; ++i) {
				if (si.availablePlatform.platformName[i] != NULL)
					m_platforms.push_back(reinterpret_cast<const char *>(si.availablePlatform.platformName[i]));
			}
		} else {
			const typeof(param.dataParam->SendInfo) &si = param.dataParam->SendInfo;
			m_isUrlMode = false;
			if (si.dataName != NULL)
				m_dataName = reinterpret_cast<const char *>(si.dataName);
			for (SceUInt32 i = 0; i < si.dataNameMultiLangNum && si.dataNameMultiLang != NULL; ++i) {
				if (si.dataNameMultiLang[i].language != NULL && si.dataNameMultiLang[i].str != NULL) {
					gcd_core::LocalizedString ls;
					ls.language = reinterpret_cast<const char *>(si.dataNameMultiLang[i].language);
					ls.value = reinterpret_cast<const char *>(si.dataNameMultiLang[i].str);
					m_localizedNames.push_back(ls);
				}
			}
			if (si.dataDetail != NULL)
				m_dataDescription = reinterpret_cast<const char *>(si.dataDetail);
			for (SceUInt32 i = 0; i < si.dataDetailMultiLangNum && si.dataDetailMultiLang != NULL; ++i) {
				if (si.dataDetailMultiLang[i].language != NULL && si.dataDetailMultiLang[i].str != NULL) {
					gcd_core::LocalizedString ls;
					ls.language = reinterpret_cast<const char *>(si.dataDetailMultiLang[i].language);
					ls.value = reinterpret_cast<const char *>(si.dataDetailMultiLang[i].str);
					m_localizedDescs.push_back(ls);
				}
			}
			m_expireMinutes = si.expireMinutes;
			m_thumbnail = si.thumbnail;
			m_thumbnailSize = si.thumbnailSize;
			m_data = si.data;
			m_dataSize = si.dataSize;
			for (SceUInt32 i = 0; i < si.availablePlatform.count && si.availablePlatform.platformName != NULL; ++i) {
				if (si.availablePlatform.platformName[i] != NULL)
					m_platforms.push_back(reinterpret_cast<const char *>(si.availablePlatform.platformName[i]));
			}
		}
	}

	paf::vector<paf::string> m_recipients;
	paf::string m_message;
	paf::string m_dataName;
	paf::vector<gcd_core::LocalizedString> m_localizedNames;
	paf::string m_dataDescription;
	paf::vector<gcd_core::LocalizedString> m_localizedDescs;
	paf::string m_dataUrl;
	bool m_withItemId;
	bool m_isUrlMode;
	SceInt32 m_expireMinutes;
	paf::vector<paf::string> m_platforms;
	const void *m_thumbnail;
	SceSize m_thumbnailSize;
	const void *m_data;
	SceSize m_dataSize;
	bool m_isForward;
	paf::string m_npTitleId;
	paf::string m_npCommId;
	paf::string m_contentId;
};

/* --- Concrete GcdTask subclasses (7 jobs matching 0x8101f9aa..0x810202b0) --- */

class InitGcdTask : public GcdTask {
public:
	virtual SceInt32 GetType() const { return 1; }
	virtual void Execute()
	{
		SceInt32 ret = SCE_OK;
		if (gcd_core::CheckMessagesDbCorrupt()) {
			ret = kErrLackSslPool;
		} else {
			ret = GetApp()->GetServiceClient().Initialize();
		}
		if (!IsCanceled())
			GetApp()->GetEventMgr().PostMainEvent(EV_TASK_INIT_DONE, ret);
	}
};

class ListGcdTask : public GcdTask {
public:
	ListGcdTask(SceInt32 offset, SceInt32 limit) : m_offset(offset), m_limit(limit) {}
	virtual SceInt32 GetType() const { return 2; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().FetchItemList(m_offset, m_limit);
		if (!IsCanceled())
			GetApp()->GetEventMgr().PostMainEvent(EV_TASK_LIST_DONE, ret, m_offset);
	}
private:
	SceInt32 m_offset;
	SceInt32 m_limit;
};

class DetailGcdTask : public GcdTask {
public:
	DetailGcdTask(const paf::string &itemId, bool fetchIcons)
		: m_itemId(itemId), m_fetchIcons(fetchIcons) {}
	virtual SceInt32 GetType() const { return 3; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().FetchItemDetail(m_itemId.c_str(), 0x3F0u);
		if (ret == SCE_OK && m_fetchIcons && !IsCanceled()) {
			IntrusivePtr<GcdItemEntry> detail = GetApp()->GetDataMgr()->GetDetailItem();
			if (detail.Get() != NULL && detail->GetItem() != NULL) {
				if (detail->GetItem()->GetGameDataDetail().HasThumbnail())
					GetApp()->GetServiceClient().FetchThumbnail(m_itemId.c_str());
				GetApp()->GetServiceClient().FetchIndexIcon(m_itemId.c_str());
			}
		}
		if (!IsCanceled()) {
			IntrusivePtr<StringPayload> p(new StringPayload(m_itemId));
			GetApp()->GetEventMgr().PostMainEvent(EV_TASK_DETAIL_DONE, ret, 0,
							      IntrusivePtr<RefObj>(p.Get()));
		}
	}
private:
	paf::string m_itemId;
	bool m_fetchIcons;
};

class SendGcdTask : public GcdTask {
public:
	explicit SendGcdTask(bool withToken) : m_withToken(withToken) {}
	virtual SceInt32 GetType() const { return 4; }
	virtual void Execute()
	{
		GcdSendParamWrapper param;
		SceInt32 ret = GetApp()->GetServiceClient().SendItem(&param, m_withToken);
		if (!IsCanceled())
			GetApp()->GetEventMgr().PostMainEvent(EV_TASK_SEND_DONE, ret);
	}
	virtual void OnCancel()
	{
		if (GetApp() != NULL)
			GetApp()->GetServiceClient().AbortAll();
	}
private:
	bool m_withToken;
};

class UpdateFlagGcdTask : public GcdTask {
public:
	UpdateFlagGcdTask(const paf::string &itemId, SceUInt32 flagsMask)
		: m_itemId(itemId), m_flagsMask(flagsMask) {}
	virtual SceInt32 GetType() const { return 5; }
	virtual void Execute()
	{
		GetApp()->GetServiceClient().UpdateItemFlag(m_itemId.c_str(), m_flagsMask);
	}
private:
	paf::string m_itemId;
	SceUInt32 m_flagsMask;
};

class DeleteGcdTask : public GcdTask {
public:
	explicit DeleteGcdTask(const paf::string &itemId) : m_itemId(itemId) {}
	virtual SceInt32 GetType() const { return 6; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().DeleteItem(m_itemId.c_str());
		if (ret == SCE_OK && GetApp()->GetDataMgr() != NULL)
			GetApp()->GetDataMgr()->RemoveListItemById(m_itemId);
		if (!IsCanceled()) {
			IntrusivePtr<StringPayload> p(new StringPayload(m_itemId));
			GetApp()->GetEventMgr().PostMainEvent(EV_TASK_DELETE_DONE, ret, 0,
							      IntrusivePtr<RefObj>(p.Get()));
		}
	}
private:
	paf::string m_itemId;
};

class GetGcdTask : public GcdTask {
public:
	explicit GetGcdTask(const paf::string &itemId) : m_itemId(itemId) {}
	virtual SceInt32 GetType() const { return 7; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().FetchItemDetail(m_itemId.c_str(), 0x3F0u);
		if (ret == SCE_OK && !IsCanceled())
			GetApp()->GetServiceClient().UpdateItemFlag(m_itemId.c_str(), 1u);
		if (!IsCanceled()) {
			IntrusivePtr<StringPayload> p(new StringPayload(m_itemId));
			GetApp()->GetEventMgr().PostMainEvent(EV_TASK_GET_DONE, ret, 0,
							      IntrusivePtr<RefObj>(p.Get()));
		}
	}
private:
	paf::string m_itemId;
};

IntrusivePtr<GcdTask> CreateInitTask()
{
	return IntrusivePtr<GcdTask>(new InitGcdTask());
}

IntrusivePtr<GcdTask> CreateListTask(SceInt32 offset, SceInt32 limit)
{
	return IntrusivePtr<GcdTask>(new ListGcdTask(offset, limit));
}

IntrusivePtr<GcdTask> CreateDetailTask(const paf::string &itemId, bool fetchIcons)
{
	return IntrusivePtr<GcdTask>(new DetailGcdTask(itemId, fetchIcons));
}

IntrusivePtr<GcdTask> CreateSendTask(bool withToken)
{
	return IntrusivePtr<GcdTask>(new SendGcdTask(withToken));
}

IntrusivePtr<GcdTask> CreateUpdateFlagTask(const paf::string &itemId, SceUInt32 flagsMask)
{
	return IntrusivePtr<GcdTask>(new UpdateFlagGcdTask(itemId, flagsMask));
}

IntrusivePtr<GcdTask> CreateDeleteTask(const paf::string &itemId)
{
	return IntrusivePtr<GcdTask>(new DeleteGcdTask(itemId));
}

IntrusivePtr<GcdTask> CreateGetTask(const paf::string &itemId)
{
	return IntrusivePtr<GcdTask>(new GetGcdTask(itemId));
}

/* --- Shared UI / formatting / parental helpers --- */

paf::wstring FormatDateTick(SceInt64 utcTickUs)
{
	paf::wstring out;
	if (utcTickUs <= 0)
		return out;

	SceUInt64 utc = static_cast<SceUInt64>(utcTickUs);
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utc, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[128];
	sce_paf_memset(buf, 0, sizeof(buf));
	pdt.Format(buf, 128, L"%x %X", false);
	out = buf;
	return out;
}

paf::wstring FormatCurrentDateTime()
{
	return FormatDateTick(gcd_core::GetCurrentTickUs());
}

bool NormalizeOnlineId(const paf::wstring &input, paf::string &outOnlineId)
{
	outOnlineId.clear();
	if (input.empty())
		return false;

	paf::string utf8;
	if (gcd_core::ConvertUtf16ToUtf8(input.c_str(), input.size(), utf8) < 0)
		return false;

	/* Trim leading/trailing ASCII spaces and validate PSN Online ID chars [A-Za-z0-9_-] */
	SceSize start = 0;
	SceSize end = utf8.size();
	while (start < end && (utf8[start] == ' ' || utf8[start] == '\t' ||
			       utf8[start] == '\r' || utf8[start] == '\n'))
		++start;
	while (end > start && (utf8[end - 1] == ' ' || utf8[end - 1] == '\t' ||
			       utf8[end - 1] == '\r' || utf8[end - 1] == '\n'))
		--end;

	SceSize len = end - start;
	if (len < 3 || len > 16)
		return false;

	for (SceSize i = start; i < end; ++i) {
		char c = utf8[i];
		bool ok = (c >= 'A' && c <= 'Z') ||
			  (c >= 'a' && c <= 'z') ||
			  (c >= '0' && c <= '9') ||
			  c == '_' || c == '-';
		if (!ok)
			return false;
	}

	outOnlineId.assign(utf8.c_str() + start, len);
	return true;
}

bool CheckParentalControlRestricted()
{
	return false;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> file, paf::Plugin *plugin,
	SceInt32 *outError, SceInt32 mode, SceInt32 kind)
{
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (outError != NULL)
		*outError = -1;
	if (!file || plugin == NULL)
		return surf;

	paf::graph::Surface::LoadOption opt;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (kind == 2) {
		opt.scale.w = 240;
		opt.scale.h = 136;
	} else if (kind == 3) {
		opt.scale.w = 128;
		opt.scale.h = 128;
	} else if (mode == 0) {
		opt.scale.w = 64;
		opt.scale.h = 64;
	} else if (mode == 1) {
		opt.scale.w = 400;
		opt.scale.h = 80;
	} else {
		opt.scale.w = 96;
		opt.scale.h = 96;
	}

	surf = paf::graph::Surface::Load(plugin->m_surface_pool, file, &opt);
	file->Close();
	if (outError != NULL)
		*outError = opt.error;
	return surf;
}

} /* namespace gcd_dlg */
