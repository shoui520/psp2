/*
 * Common utility functions for ScePsnMail (0x81056C16..0x81058BAC).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include "manager/include/account.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <photo_export.h>
#include <kernel/pfsmgr.h>
#include <kernel/appmgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/ctype.h>
#include <std/math.h>
#include <framework.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <image/image.h>
#include <cache/cache_manager.h>
#include <widget/core/event.h>
#include <versatileparam/idparam.h>
#include "fl_common.h"
#include "common/include/util.h"
#include "manager/include/account.h"
#include "manager/include/image_surface_pool.h"
#include "manager/include/group_info.h"

#include "vsh/app/shell/shell_text_util.h"
#include "view/include/rco_id.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

namespace mail {

static inline bool EndsWithIgnoreCase(const char *str, const char *suffix)
{
	if (str == NULL)
		return false;
	size_t strLen = sce_paf_strlen(str);
	size_t sufLen = sce_paf_strlen(suffix);
	if (strLen * sufLen == 0 || (int32_t)strLen < (int32_t)sufLen)
		return false;
	const char *s = str + strLen - 1;
	const char *p = suffix + sufLen - 1;
	int32_t diff = 1;
	while (s >= str && p >= suffix) {
		int32_t sufCh = sce_paf_tolower(*p);
		int32_t strCh = sce_paf_tolower(*s);
		diff = sce_paf_abs(sufCh - strCh);
		if (diff != 0)
			return false;
		--s;
		--p;
	}
	return diff == 0;
}

void OnButtonGlowTimer(int32_t, Handler *handler, Event *, void *)
{
	if (handler != NULL)
		static_cast<ButtonBase *>(handler)->SetGlowAnim(0, true);
}

wstring FormatDateTime(uint64_t utcTick)
{
	uint64_t localTick;
	rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	rtc::DateTime dt;
	rtc::ConvertTickToDateTime(&localTick, &dt, NULL);
	datetime::DateTime pafDt(dt.year, dt.month, dt.day,
				 dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64] = { 0 };
	pafDt.Format(buf, 64, L"%x %X", false);
	return wstring(buf);
}

wstring FormatCurrentDateTime()
{
	uint64_t utcTick;
	rtc::GetCurrentTick(&utcTick);
	uint64_t localTick;
	rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	rtc::DateTime dt;
	rtc::ConvertTickToDateTime(&localTick, &dt, NULL);
	datetime::DateTime pafDt(dt.year, dt.month, dt.day,
				 dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64] = { 0 };
	pafDt.Format(buf, 64, L"%x %X", false);
	return wstring(buf);
}

string FormatCurrentRFC3339()
{
	uint64_t tick;
	rtc::GetCurrentTick(&tick);
	char buf[64];
	rtc::FormatRFC3339(buf, &tick, 0);
	return string(buf);
}

wstring FormatRelativeDateTime(uint64_t utcTick, bool fullFormat)
{
	wchar_t buf[64] = L"";
	uint64_t localTick;
	rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	datetime::DateTime pafDt = datetime::DateTime::ConvertRtcTickToDateTime(&localTick);

	if (fullFormat) {
		pafDt.Format(buf, 64, L"%c", false);
		return wstring(buf);
	}

	uint64_t nowTick;
	rtc::GetCurrentTick(&nowTick);
	uint64_t diffMin = 0;
	if (utcTick <= nowTick) {
		diffMin = (nowTick - utcTick) / 60000000ULL;
	} else if (utcTick - nowTick > 60000000ULL) {
		pafDt.Format(buf, 64, L"%c", false);
		return wstring(buf);
	}

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	if (diffMin < 2) {
		return wstring(plugin->GetString(IDParam(0x93D80BE7u)));
	}
	if (diffMin < 60) {
		sce_paf_swprintf(buf, 64, L"%lld", diffMin);
		return shellFormatText(plugin->GetString(IDParam(0xA6D44F10u)), buf);
	}
	uint64_t diffHours = diffMin / 60ULL;
	if (diffHours < 2) {
		return wstring(plugin->GetString(IDParam(0x0989E4ABu)));
	}
	if (diffHours < 24) {
		sce_paf_swprintf(buf, 64, L"%lld", diffHours);
		return shellFormatText(plugin->GetString(IDParam(0x3A2A7190u)), buf);
	}

	pafDt.Format(buf, 64, L"%x", false);
	return wstring(buf);
}

bool IsValidOnlineId(const char *str)
{
	if (str == NULL)
		return false;
	int32_t len = (int32_t)sce_paf_strlen(str);
	if (len < 3 || len > 16)
		return false;
	char firstCh = str[0];
	if ((firstCh < 'A' || firstCh > 'Z') && (firstCh < 'a' || firstCh > 'z'))
		return false;
	for (int32_t i = 1; i < len; ++i) {
		char c = str[i];
		if ((c < 'A' || c > 'Z') && (c < 'a' || c > 'z') &&
		    (c < '0' || c > '9') && c != '_' && c != '-') {
			return false;
		}
	}
	return true;
}

wstring RemoveCR(const wstring &src)
{
	wchar_t cr = L'\r';
	if (src.find(&cr, 0, 1) == (size_t)-1)
		return src;

	wchar_t *buf = new wchar_t[src.size() + 1];
	if (buf == NULL)
		return wstring(L"");

	const wchar_t *p = src.c_str();
	const wchar_t *end = p + src.size();
	size_t outLen = 0;
	while (p < end) {
		if (*p != L'\r')
			buf[outLen++] = *p;
		++p;
	}
	buf[outLen] = L'\0';
	wstring result(buf);
	delete[] buf;
	return result;
}

int32_t GetAttachmentCategory(const string &path)
{
	if (path.size() == 0)
		return ATTACH_CATEGORY_EMPTY;

	if (EndsWithIgnoreCase(path.c_str(), ".png") ||
	    EndsWithIgnoreCase(path.c_str(), ".jpg") ||
	    EndsWithIgnoreCase(path.c_str(), ".jpeg") ||
	    EndsWithIgnoreCase(path.c_str(), ".mpo") ||
	    EndsWithIgnoreCase(path.c_str(), ".tif") ||
	    EndsWithIgnoreCase(path.c_str(), ".tiff") ||
	    EndsWithIgnoreCase(path.c_str(), ".gif") ||
	    EndsWithIgnoreCase(path.c_str(), ".bmp")) {
		return ATTACH_CATEGORY_IMAGE;
	}
	if (EndsWithIgnoreCase(path.c_str(), ".ics"))
		return ATTACH_CATEGORY_CALENDAR;
	if (EndsWithIgnoreCase(path.c_str(), ".3gpp"))
		return ATTACH_CATEGORY_VOICE;
	return ATTACH_CATEGORY_UNKNOWN;
}

int32_t GetAttachmentFileType(const string &path)
{
	if (path.size() == 0)
		return ATTACH_FILE_UNKNOWN;

	if (EndsWithIgnoreCase(path.c_str(), ".png"))
		return ATTACH_FILE_PNG;
	if (EndsWithIgnoreCase(path.c_str(), ".jpg") || EndsWithIgnoreCase(path.c_str(), ".jpeg"))
		return ATTACH_FILE_JPG;
	if (EndsWithIgnoreCase(path.c_str(), ".mpo"))
		return ATTACH_FILE_MPO;
	if (EndsWithIgnoreCase(path.c_str(), ".tif") || EndsWithIgnoreCase(path.c_str(), ".tiff"))
		return ATTACH_FILE_TIFF;
	if (EndsWithIgnoreCase(path.c_str(), ".gif"))
		return ATTACH_FILE_GIF;
	if (EndsWithIgnoreCase(path.c_str(), ".bmp"))
		return ATTACH_FILE_BMP;
	if (EndsWithIgnoreCase(path.c_str(), ".ics"))
		return ATTACH_FILE_ICS;
	if (EndsWithIgnoreCase(path.c_str(), ".3gpp"))
		return ATTACH_FILE_3GPP;
	return ATTACH_FILE_UNKNOWN;
}

string GetAttachmentExtension(int32_t fileType)
{
	switch (fileType) {
	case ATTACH_FILE_PNG:  return string("png");
	case ATTACH_FILE_JPG:  return string("jpg");
	case ATTACH_FILE_MPO:  return string("mpo");
	case ATTACH_FILE_TIFF: return string("tiff");
	case ATTACH_FILE_GIF:  return string("gif");
	case ATTACH_FILE_BMP:  return string("bmp");
	case ATTACH_FILE_ICS:  return string("ics");
	case ATTACH_FILE_3GPP: return string("3gpp");
	default:               return string("dat");
	}
}

int32_t CheckAttachFileSize(const string &path)
{
	int32_t size = LocalFile::GetFileSize(path.c_str());
	if (size < 0)
		return MAIL_ERROR_FILE_DELETED;
	if (size <= 0x100000)
		return 0;
	return MAIL_ERROR_FILE_SIZE_OVER;
}

int32_t CheckPhotoExportFile(const string &path, bool checkFormat)
{
	SceBool available = SCE_FALSE;
	if (scePhotoExportIsAvailableFromFile(reinterpret_cast<const SceChar8 *>(path.c_str()), &available) != 0 ||
	    available == SCE_FALSE)
		return MAIL_ERROR_UNSUPPORTED_FILE;

	if (checkFormat) {
		switch (image::Image::DetectFormat(path.c_str(), 0, 0)) {
		case 1:
			if (!EndsWithIgnoreCase(path.c_str(), ".png"))
				return MAIL_ERROR_UNSUPPORTED_FILE;
			break;
		case 2:
			if (!EndsWithIgnoreCase(path.c_str(), ".jpg") &&
			    !EndsWithIgnoreCase(path.c_str(), ".jpeg") &&
			    !EndsWithIgnoreCase(path.c_str(), ".mpo"))
				return MAIL_ERROR_UNSUPPORTED_FILE;
			break;
		case 3:
			if (!EndsWithIgnoreCase(path.c_str(), ".tif") &&
			    !EndsWithIgnoreCase(path.c_str(), ".tiff"))
				return MAIL_ERROR_UNSUPPORTED_FILE;
			break;
		case 4:
			if (!EndsWithIgnoreCase(path.c_str(), ".gif"))
				return MAIL_ERROR_UNSUPPORTED_FILE;
			break;
		case 5:
			if (!EndsWithIgnoreCase(path.c_str(), ".bmp"))
				return MAIL_ERROR_UNSUPPORTED_FILE;
			break;
		default:
			return MAIL_ERROR_UNSUPPORTED_FILE;
		}
	}

	int32_t size = LocalFile::GetFileSize(path.c_str());
	if (size < 0)
		return MAIL_ERROR_FILE_DELETED;
	if (size > 0x100000)
		return MAIL_ERROR_FILE_SIZE_OVER;
	return 0;
}

int32_t ValidateAttachFile(const string &path)
{
	switch (GetAttachmentCategory(string(path))) {
	case ATTACH_CATEGORY_IMAGE:
		return CheckPhotoExportFile(path, false);
	case ATTACH_CATEGORY_CALENDAR: {
		if (!LocalFile::Exists("ux0:"))
			return MAIL_ERROR_NO_MEMORY_CARD;

		ScePfsRndDriveId mountPoint;
		int32_t ret = sceAppMgrAppDataMount(108, &mountPoint);
		if (ret != 0 && ret != APPMGR_ERROR_ALREADY_MOUNTED)
			return ret;
		return CheckAttachFileSize(path);
	}
	default:
		return MAIL_ERROR_UNSUPPORTED_FILE;
	}
}

int32_t LoadImageToWidget(Widget *widget, const string &path, HandlerCB cb, void *userData)
{
	if (widget == NULL)
		return MAIL_ERROR_GENERIC;
	if (cb != NULL) {
		EventCBListener *listener = new EventCBListener(cb, userData);
		widget->AddEventListener(0x00100005, listener, true);
	}
	PsnMailPlugin::GetInstance()->m_imagePool->RequestImage(widget, 0, path, NULL);
	return 0;
}

int32_t PlayCommonSE()
{
	return Framework::Instance()->PlayCommonSE(1, 1.0f, false);
}

string JoinPath(const char *dir, const string &name)
{
	string result(dir);
	result.append("/");
	result.append(name);
	return result;
}

void SetGroupIconTexture(Widget *widget, intrusive_ptr<GroupInfo> group)
{
	if (group.get() == NULL)
		widget->SetTexture(PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(0xAA3E58D1u)));
	else if (group->IsSystemGroup())
		widget->SetTexture(PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(rco::Icon_PSN)));
	else if (group->IsLocalSpecialGroup())
		widget->SetTexture(PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(rco::Icon_PSN)));
	else
		widget->SetTexture(PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(0xAA3E58D1u)));
}

void ClearGroupAvatarCaches(intrusive_ptr<GroupInfo> group)
{
	if (group.get() == NULL)
		return;
	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
	if (self.get() == NULL)
		return;

	vector<intrusive_ptr<Address> > members = group->GetMembers();
	for (size_t i = 0; i < members.size(); ++i) {
		intrusive_ptr<Address> member = members[i];
		if (member->m_onlineId == self->m_onlineId || member->m_avatarPanelUrlId == -1)
			continue;
		string url = PsnMailPlugin::GetInstance()->GetAccount()->GetPanelUrl(
			member->m_avatarPanelUrlId);
		if (url.size() != 0)
			fl_dlg::FriendsImageCacheManager::GetCacheManager()->ClearCache(url);
	}
}

intrusive_ptr<Address> CreateAddressFromString(const string &onlineId)
{
	intrusive_ptr<Address> addr(new Address());
	if (addr.get() != NULL) {
		addr->m_onlineId = onlineId;
		return addr;
	}
	return intrusive_ptr<Address>(NULL);
}

intrusive_ptr<Address> CreateAddressFromNpId(const SceNpId *npId)
{
	intrusive_ptr<Address> addr(new Address());
	if (addr.get() != NULL) {
		addr->m_onlineId = string(npId->handle.data);
		addr->SetNpId(npId);
		return addr;
	}
	return intrusive_ptr<Address>(NULL);
}

void TruncateGroupMembers(intrusive_ptr<GroupInfo> group, size_t maxCount)
{
	if (group.get() != NULL)
		group->TruncateMembers(maxCount);
}

string GetAttachDirPath()
{
	string path;
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	if (sceAppMgrGetUserDirPath(1, userDir, sizeof(userDir)) < 0)
		return string("");
	path = userDir;
	path += "/grpmsg/attach";
	return path;
}

int32_t ResetAttachDir()
{
	string dir = GetAttachDirPath();
	if (dir.size() == 0)
		return MAIL_ERROR_GENERIC;
	if (LocalFile::Exists(dir.c_str())) {
		if (Dir::RemoveRecursive(dir.c_str()) < 0)
			return MAIL_ERROR_GENERIC;
	}
	if (Dir::CreateRecursive(dir.c_str()) < 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

int32_t CalcVoiceDurationSeconds(int32_t msec)
{
	if (msec <= 0)
		return 0;
	if (msec > 15000)
		msec = 15000;
	return (int32_t)sce_paf_ceilf((float)msec * 0.001f);
}

} /* namespace mail */
