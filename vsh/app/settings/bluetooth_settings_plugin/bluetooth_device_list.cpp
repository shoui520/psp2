/*
 * Bluetooth device list helper (bluetooth_settings_plugin)
 */
#include "bluetooth_settings_plugin.h"
#include <std/stdio.h>
#include <std/string.h>
#include <common/encoded_string.h>

#define BT_MAX_DEVICES 32

#define RCO_MSG_HSP   0x9B55DA7Eu
#define RCO_MSG_A2DP  0x3FD1A2F2u
#define RCO_MSG_AVRCP 0xAF247F9Bu
#define RCO_MSG_HID   0x29425383u

BtDeviceList::BtDeviceList()
	: m_list(), m_selected_id(NULL)
{
}

void BtDeviceList::clear()
{
	if (m_list.size() != 0) {
		paf::list<BtDeviceInfo *>::iterator it = m_list.begin();
		while (it != m_list.end()) {
			BtDeviceInfo *info = *it;
			if (info != NULL) {
				delete info;
				it = m_list.erase(it);
			} else {
				++it;
			}
		}
	}
}

BtDeviceList::~BtDeviceList()
{
	clear();
	m_selected_id = NULL;
}

BtDeviceInfo *BtDeviceList::findById(const char *id)
{
	paf::list<BtDeviceInfo *>::iterator it = m_list.begin();
	paf::list<BtDeviceInfo *>::iterator end = m_list.end();
	paf::string key(id);

	for (; it != end; ++it) {
		if (sce_paf_strcmp(key.c_str(), (*it)->id.c_str()) == 0)
			break;
	}
	if (it != end)
		return *it;
	return NULL;
}

BtDeviceInfo *BtDeviceList::findByMac(uint64_t mac)
{
	paf::list<BtDeviceInfo *>::iterator it = m_list.begin();
	for (; it != m_list.end(); ++it) {
		if ((*it)->mac == mac)
			break;
	}
	if (it != m_list.end())
		return *it;
	return NULL;
}

BtDeviceInfo *BtDeviceList::createDeviceInfo(uint32_t cod, uint64_t mac, const char *name)
{
	BtDeviceInfo *info = new BtDeviceInfo();
	if (info != NULL) {
		info->cod = cod;
		info->mac = mac;
		info->icon = NULL;
		info->item = NULL;

		char buf[48];
		buf[0] = '\0';
		sce_paf_memset(&buf[1], 0, 47);
		sce_paf_snprintf(buf, sizeof(buf), "%012llx", info->mac);

		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, buf, paf::common::EncodedString::Encoding_Utf8);
		info->id = ScePafMisc_A7C6AF5C(&enc);
		ScePafMisc_B45A7521(&enc);

		info->name = name;
	}
	return info;
}

bool BtDeviceList::add(uint32_t cod, uint64_t mac, const char *name)
{
	if (findByMac(mac) != NULL)
		return false;
	if (m_list.size() == BT_MAX_DEVICES)
		return false;

	BtDeviceInfo *info = createDeviceInfo(cod, mac, name);
	if (info != NULL) {
		m_list.push_back(info);
		return true;
	}
	return false;
}

bool BtDeviceList::add(const SceBtRegisteredInfo *reg_info)
{
	uint64_t mac;
	sce_paf_memcpy(&mac, reg_info->mac, sizeof(mac));
	uint32_t cod = reg_info->bt_class;

	paf::common::EncodedString enc;
	ScePafMisc_E13019F7(&enc, reg_info->name, paf::common::EncodedString::Encoding_Utf8);
	const char *name = ScePafMisc_A7C6AF5C(&enc);

	bool ok = false;
	if (findByMac(mac) == NULL && m_list.size() != BT_MAX_DEVICES) {
		BtDeviceInfo *info = createDeviceInfo(cod, mac, name);
		if (info != NULL) {
			m_list.push_back(info);
			ok = true;
		}
	}

	ScePafMisc_B45A7521(&enc);
	return ok;
}

bool BtDeviceList::add(const BtDeviceInfo *src)
{
	uint64_t mac = src->mac;
	uint32_t cod = src->cod;
	const char *name = src->name.c_str();

	if (findByMac(mac) != NULL)
		return false;
	if (m_list.size() == BT_MAX_DEVICES)
		return false;

	BtDeviceInfo *info = createDeviceInfo(cod, mac, name);
	if (info != NULL) {
		m_list.push_back(info);
		return true;
	}
	return false;
}

ButtonElement *BtDeviceList::createButtonElement(const char *id, const char *title)
{
	ButtonElement *btn = new ButtonElement(true);
	if (btn != NULL) {
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, id, paf::common::EncodedString::Encoding_Utf8);
		SceAppSettings_5FD4997E(btn, "id", ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);

		SceAppSettings_5FD4997E(btn, "title", title);
		SceAppSettings_5FD4997E(btn, "height", "70");
		btn->validate();
	}
	return btn;
}

void BtDeviceList::removeByMac(uint64_t mac)
{
	paf::list<BtDeviceInfo *>::iterator it = m_list.begin();
	for (; it != m_list.end(); ++it) {
		if ((*it)->mac == mac)
			break;
	}
	if (it != m_list.end()) {
		if (*it != NULL)
			delete *it;
		m_list.erase(it);
	}
}

int BtDeviceList::getDeviceType(uint32_t cod)
{
	uint32_t major = cod & 0x1F00;
	int result = BT_DEV_TYPE_UNKNOWN;
	switch (major) {
	case 0x0100:
		return BT_DEV_TYPE_PC;
	case 0x0200:
		return BT_DEV_TYPE_PHONE;
	case 0x0400: {
		uint32_t minor = cod & 0xFC;
		if (minor == 0x14)
			return BT_DEV_TYPE_SPEAKER;
		if (minor == 0x08 || minor == 0x04)
			return BT_DEV_TYPE_HEADSET;
		break;
	}
	case 0x0500:
		if ((cod & 0x80) != 0)
			result = BT_DEV_TYPE_MOUSE;
		if ((cod & 0x40) != 0)
			return BT_DEV_TYPE_KEYBOARD;
		break;
	case 0x0600:
		if ((cod & 0x80) != 0)
			return BT_DEV_TYPE_PRINTER;
		break;
	default:
		break;
	}
	return result;
}

paf::wstring BtDeviceList::getProfileString(uint32_t profiles, paf::Plugin *plugin)
{
	paf::wstring result;
	if ((profiles & 0x30000) != 0) {
		result = plugin->GetString(paf::IDParam(RCO_MSG_HSP));
	}
	if ((profiles & 0x0C) != 0) {
		if (!result.empty())
			result.append(1, L',');
		result.append(plugin->GetString(paf::IDParam(RCO_MSG_A2DP)));
	}
	if ((profiles & 0x30) != 0) {
		if (!result.empty())
			result.append(1, L',');
		result.append(plugin->GetString(paf::IDParam(RCO_MSG_AVRCP)));
	}
	if ((profiles & 0xC0) != 0) {
		if (!result.empty())
			result.append(1, L',');
		result.append(plugin->GetString(paf::IDParam(RCO_MSG_HID)));
	}
	return result;
}

int BtDeviceList::getDeviceCategory(uint32_t cod)
{
	switch (getDeviceType(cod)) {
	case BT_DEV_TYPE_PHONE:
	case BT_DEV_TYPE_HEADSET:
	case BT_DEV_TYPE_SPEAKER:
		return BT_DEV_CAT_AUDIO;
	case BT_DEV_TYPE_MOUSE:
	case BT_DEV_TYPE_KEYBOARD:
		return BT_DEV_CAT_HID;
	default:
		return BT_DEV_CAT_OTHER;
	}
}

int BtDeviceList::getControllerType(const char *id)
{
	paf::list<BtDeviceInfo *>::iterator it = m_list.begin();
	paf::list<BtDeviceInfo *>::iterator end = m_list.end();
	paf::string key(id);

	for (; it != end; ++it) {
		if (sce_paf_strcmp(key.c_str(), (*it)->id.c_str()) == 0)
			break;
	}
	if (it != end) {
		SceBtRegisteredInfo info;
		if (sceBtGetRegisteredInfo((*it)->mac, &info, 1) > 0 && info.vid == 0x054C) {
			if (info.pid == 0x0268)
				return BT_CTRL_DS3;
			if (info.pid == 0x05C4)
				return BT_CTRL_DS4;
		}
	}
	return BT_CTRL_OTHER;
}

const char *BtDeviceList::getNameById(const char *id)
{
	paf::list<BtDeviceInfo *>::iterator it = m_list.begin();
	paf::list<BtDeviceInfo *>::iterator end = m_list.end();
	paf::string key(id);

	for (; it != end; ++it) {
		if (sce_paf_strcmp(key.c_str(), (*it)->id.c_str()) == 0)
			break;
	}
	if (it != end)
		return (*it)->name.c_str();
	return NULL;
}
