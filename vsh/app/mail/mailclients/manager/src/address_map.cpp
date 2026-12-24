/*
 * Address and AddressMap implementation (0x810351F8..0x81035F58).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include "manager/include/account.h"
#include "np/np_utility/np_utility_internal.h"
#include <std/string.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <versatileparam/idparam.h>
#include <cache/cache_manager.h>
#include <cache/cache_image.h>
#include "common/include/util.h"
#include "activity_drawobj.h"
#include "fl_common.h"
#include "manager/include/address_map.h"
#include "manager/include/avatar_cache_helper.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;
using namespace paf::thread;
using namespace paf::ui;

namespace mail {

void onAvatarLoadedBalloon(int32_t eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;
	handler->DeleteEventCallback(0x00100005, onAvatarLoadedBalloon, NULL);
	handler->DeleteEventCallback(0x00100006, onAvatarFailed, NULL);
	Widget *widget = static_cast<Widget *>(handler);
	graph::DrawObj *drawObj = widget->GetDrawObj(0);
	if (drawObj != NULL) {
		static_cast<ActivityDrawObj *>(drawObj)->SetMode(1);
		Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
		intrusive_ptr<graph::Surface> surf = plugin->GetTexture(IDParam(0xA6CA16FCu));
		widget->SetTexture(surf, 0, 1);
	}
}

void onAvatarLoadedNormal(int32_t eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;
	handler->DeleteEventCallback(0x00100005, onAvatarLoadedNormal, NULL);
	handler->DeleteEventCallback(0x00100006, onAvatarFailed, NULL);
	Widget *widget = static_cast<Widget *>(handler);
	widget->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	IDParam id(0x947ACE5Fu);
	intrusive_ptr<graph::Surface> surf = plugin->GetTexture(id);
	widget->SetTexture(surf, 0, 1);
}

void onAvatarFailed(int32_t eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;
	handler->DeleteEventCallback(0x00100005, onAvatarLoadedBalloon, NULL);
	handler->DeleteEventCallback(0x00100005, onAvatarLoadedNormal, NULL);
	handler->DeleteEventCallback(0x00100006, onAvatarFailed, NULL);
}

bool CaseInsensitiveLess::operator()(const string &lhs, const string &rhs) const
{
	return sce_paf_strcasecmp(lhs.c_str(), rhs.c_str()) < 0;
}

Address::Address()
	: m_reserved(0)
	, m_onlineId()
	, m_avatarState(0)
	, m_color(0x989898FFu)
	, m_isPlus(false)
	, m_avatarIconUrlId(-1)
	, m_avatarPanelUrlId(-1)
	, m_platforms(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

Address::~Address()
{
}

void Address::SetNpId(const SceNpId *npId)
{
	m_npId = *npId;
	m_onlineId = string(npId->handle.data);
}

bool Address::IsOnlineIdEqualNpId() const
{
	return sce_paf_strncmp(m_npId.handle.data, m_onlineId.c_str(), 16) == 0;
}

void Address::SetColor(uint32_t color)
{
	m_color = color;
}

void Address::RefreshAvatar(bool connected)
{
	if (!connected)
		return;
	if (m_avatarState == 5) {
		m_avatarState = 0;
		PsnMailPlugin::GetInstance()->m_networkMgr.RequestFetchAvatar(intrusive_ptr<Address>(this), false);
	} else if (m_avatarState == 2) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(53, 0, 0, intrusive_ptr<RefObj>(this));
	}
}

void Address::SetAvatarWidget(Widget *widget, intrusive_ptr<GroupInfo> group)
{
	if (widget == NULL)
		return;

	SetGroupIconTexture(widget, group);
	if (group.get() != NULL &&
	    (group->IsLocalSpecialGroup() || group->IsSystemGroup())) {
		return;
	}

	if (m_avatarIconUrlId != -1) {
		SetAvatarImage(widget, m_avatarIconUrlId, intrusive_ptr<MessageInfo>(NULL));
		return;
	}

	if (m_avatarState == 0 || m_avatarState == 5) {
		m_avatarState = 0;
		PsnMailPlugin::GetInstance()->m_networkMgr.RequestFetchAvatar(intrusive_ptr<Address>(this), false);
	}
}

void Address::LoadAvatarImage(Widget *widget)
{
	if (m_avatarPanelUrlId == -1 || widget == NULL)
		return;

	bool isBalloon = widget->m_name.GetIDHash() == rco::speech_balloon_panel;
	intrusive_ptr<cache::CacheImageInterface> image;
	cache::CacheImage::Option option;

	option.auto_delete = true;
	option.retry = true;
	option.retry_count = 1;
	option.reserved = true;
	option.read_size = 0;
	option.read_offset = 0;
	option.max_size_kb = 0;
	option.open_func = AvatarCacheHelper::OpenAvatarUrlCallback;
	option.open_userdata = NULL;
	option.sub_rect = image::ImageRect(image::ImagePoint(0, 0), image::ImageExtent(0, 0));
	option.scale = image::ImageExtent(400, 80);
	option.resize_type = image::ImageResizeType_NearestNeighbor;
	option.direct_load = false;
	option.image_order = ImageOrder_NONE;
	option.image_order_param = 0;
	option.check_image = NULL;
	option.check_image_userdata = NULL;
	option.surface_flag = false;

	string url(PsnMailPlugin::GetInstance()->GetAccount()->GetPanelUrl(m_avatarPanelUrlId));
	if (url.size() == 0)
		return;
	if (fl_dlg::FriendsImageCacheManager::GetInstance()->CreateCache(url.c_str(), image,
									 &option) != 0)
		return;

	if (isBalloon == true) {
		widget->SetEventCallback(0x00100005, onAvatarLoadedBalloon);
		widget->SetDrawObjMaskBit(&image, 0, 2);
	} else {
		widget->SetEventCallback(0x00100005, onAvatarLoadedNormal);
		widget->SetDrawObjMaskBit(&image, 0, 0);
	}
	widget->SetEventCallback(0x00100006, onAvatarFailed);
}

void Address::UpdateProfile(const char *iconUrl, const NpLookupPanel *info,
			    bool isPlus)
{
	if (iconUrl == NULL || info == NULL)
		return;

	uint32_t rawColor = info->color.panel.bgColor;
	uint32_t color = __builtin_rev(rawColor);

	string panelUrl(info->panelUrl);
	string icon(iconUrl);
	bool changed = false;

	if (color != 0 && color != m_color) {
		m_color = color;
		changed = true;
	}

	int32_t urlId;
	if (PsnMailPlugin::GetInstance()->GetAccount()->InternPanelUrl(panelUrl, &urlId) == 0 &&
	    urlId != m_avatarPanelUrlId) {
		m_avatarPanelUrlId = urlId;
		changed = true;
	}

	int32_t iconId;
	if (PsnMailPlugin::GetInstance()->GetAccount()->InternAvatarUrl(icon, &iconId) == 0 &&
	    iconId != m_avatarIconUrlId) {
		m_avatarIconUrlId = iconId;
		changed = true;
	}

	if (isPlus != m_isPlus) {
		m_isPlus = isPlus;
		changed = true;
	}

	m_avatarState = 2;
	if (changed)
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(53, 0, 0, intrusive_ptr<RefObj>(this));
}

void Address::SetPlatforms(uint32_t platforms)
{
	m_platforms |= platforms;
	if (platforms == 0)
		m_platforms = 0;
}

AddressMap::AddressMap()
	: m_reserved(0)
	, m_map()
	, m_mutex("SceGrpMsgAddressMap", 0)
{
}

AddressMap::~AddressMap()
{
}

void AddressMap::RefreshAll(bool connected)
{
	thread::MutexLock lock(&m_mutex);
	for (map<string, intrusive_ptr<Address>, CaseInsensitiveLess>::iterator it = m_map.begin();
	     it != m_map.end(); ++it) {
		intrusive_ptr<Address> addr = it->second;
		addr->RefreshAvatar(connected);
	}
}

int32_t AddressMap::OnEvent(intrusive_ptr<MailEvent> event)
{
	if (event->m_eventId > 44 && event->m_eventId <= 46)
		RefreshAll(PsnMailPlugin::GetInstance()->m_networkMgr.IsSignedIn());
	return 0;
}

intrusive_ptr<Address> AddressMap::GetOrAdd(intrusive_ptr<Address> addr)
{
	if (addr.get() == NULL)
		return intrusive_ptr<Address>(NULL);

	string key(addr->m_onlineId);
	if (key.size() == 0)
		return addr;

	thread::MutexLock lock(&m_mutex);
	map<string, intrusive_ptr<Address>, CaseInsensitiveLess>::iterator it = m_map.find(key);
	if (it != m_map.end()) {
		return it->second;
	}
	m_map[key] = addr;
	return addr;
}

intrusive_ptr<Address> AddressMap::Find(const string &onlineId)
{
	thread::MutexLock lock(&m_mutex);
	map<string, intrusive_ptr<Address>, CaseInsensitiveLess>::iterator it = m_map.find(onlineId);
	if (it == m_map.end()) {
		return intrusive_ptr<Address>(NULL);
	}
	return it->second;
}

void AddressMap::Remove(intrusive_ptr<Address> addr)
{
	if (addr.get() == NULL)
		return;
	thread::MutexLock lock(&m_mutex);
	map<string, intrusive_ptr<Address>, CaseInsensitiveLess>::iterator it =
		m_map.find(addr->m_onlineId);
	if (it != m_map.end())
		m_map.erase(it);
}

void AddressMap::RemoveList(const vector<string> &onlineIds)
{
	thread::MutexLock lock(&m_mutex);
	for (size_t i = 0; i < onlineIds.size(); ++i) {
		m_map.erase(onlineIds[i]);
	}
}

} /* namespace mail */
