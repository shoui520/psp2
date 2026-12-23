/*
 * SceSettings ButtonAssignHandler (0x8100bbd8..0x81014b20 CEX):
 * Accessibility custom button assignment settings and Vita/DS3/DS4 diagram view.
 */
#include <std/map>
#include <std/utility>
#include <std/string>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <system/system.h>
#include <inputdevice/pad.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <element_types.h>
#include "accessibility_plugin.h"
#include <common/encoded_string.h>

using namespace paf;

extern "C" int32_t ScePafMisc_57080F75(int32_t port);

#define RCO_ID_MSG_CONTROLLER1_ONLY	0x4876DD81u
#define RCO_ID_MSG_CONFIRM		0x1D41314Fu
#define RCO_ID_MSG_RESET		0x4BB61938u
#define RCO_ID_MSG_CANCEL		0xADCD9ADFu
#define RCO_ID_TEX_VITA			0x4F5C3486u
#define RCO_ID_TEX_DS3			0x91E27735u
#define RCO_ID_TEX_DS4			0x15E40A72u

namespace {

static const string s_remapRegOrder[14] = {
	string("L1"), string("R1"), string("L2"), string("R2"),
	string("L3"), string("R3"), string("up"), string("right"),
	string("down"), string("left"), string("triangle"), string("circle"),
	string("cross"), string("square"),
};

static const string s_remapUiOrder[14] = {
	string("up"), string("down"), string("left"), string("right"),
	string("triangle"), string("circle"), string("cross"), string("square"),
	string("L1"), string("R1"), string("L2"), string("R2"),
	string("L3"), string("R3"),
};

static const unsigned char s_defaultKeyRemap[16] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 0
};

void onButtonAssignOverlayChanged(bool overlaid)
{
	if (!overlaid) {
		const char *pageId = SceSystemSettingsCore_0277BC7A();
		if (sce_paf_strcmp(pageId, "button_assign") != 0) {
			if (sce_paf_strcmp(pageId, "button_change") != 0)
				return;
			if (system::Model::GetType() == 1)
				ScePafMisc_57080F75(0);
		}
		UIManager::backToPage("accessibility", false);
	}
}

static inline void clearRemapMap(map<string, ButtonAssignHandler::RemapEntry *> &m)
{
	for (map<string, ButtonAssignHandler::RemapEntry *>::iterator it = m.begin();
	     it != m.end(); ++it) {
		delete it->second;
	}
	m.clear();
}

template <typename T>
static inline T *findChildAs(ui::Widget *parent, const char *idName)
{
	return (parent->FindChild(IDParam(idName), 0) != NULL &&
		parent->FindChild(IDParam(idName), 0)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam(idName), 0)
		: NULL;
}

template <typename T>
static inline pair<string, T> make_pair(const string &k, T v)
{
	return pair<string, T>(k, v);
}

} /* namespace */

ButtonAssignHandler::ButtonAssignHandler(Plugin *plugin)
	: AccessibilityPageHandler(plugin),
	  m_watcher(NULL)
{
	if (m_watcher == NULL)
		m_watcher = new AccessibilityOverlayWatcher();

	m_ds4Buttons.insert(make_pair(string("R2"), new ArrowInfo(170.0f, 50.0f, 167.0f, 124.0f, IDParam("", 0xD5AC810Cu), false)));
	m_ds4Buttons.insert(make_pair(string("R1"), new ArrowInfo(200.0f, 40.0f, 182.0f, 112.0f, IDParam("", 0x9EF301D8u), false)));
	m_ds4Buttons.insert(make_pair(string("triangle"), new ArrowInfo(160.0f, 40.0f, 172.0f, 72.0f, IDParam("", 0x3951AAF8u), false)));
	m_ds4Buttons.insert(make_pair(string("circle"), new ArrowInfo(160.0f, 40.0f, 202.0f, 45.0f, IDParam("", 0x10C63BB6u), false)));
	m_ds4Buttons.insert(make_pair(string("cross"), new ArrowInfo(160.0f, 40.0f, 172.0f, 18.0f, IDParam("", 0x582B191Eu), false)));
	m_ds4Buttons.insert(make_pair(string("square"), new ArrowInfo(210.0f, 90.0f, 177.0f, 23.0f, IDParam("", 0x81921B8Cu), false)));
	m_ds4Buttons.insert(make_pair(string("R3"), new ArrowInfo(230.0f, 100.0f, 147.0f, -22.0f, IDParam("", 0x3F847C9Bu), false)));
	m_ds4Buttons.insert(make_pair(string("L2"), new ArrowInfo(170.0f, 50.0f, -167.0f, 124.0f, IDParam("", 0xD5AC810Cu), true)));
	m_ds4Buttons.insert(make_pair(string("L1"), new ArrowInfo(200.0f, 40.0f, -182.0f, 112.0f, IDParam("", 0x9EF301D8u), true)));
	m_ds4Buttons.insert(make_pair(string("up"), new ArrowInfo(160.0f, 40.0f, -173.0f, 62.0f, IDParam("", 0xF5B540ABu), false)));
	m_ds4Buttons.insert(make_pair(string("left"), new ArrowInfo(170.0f, 40.0f, -198.0f, 45.0f, IDParam("", 0x5DBA5DE5u), false)));
	m_ds4Buttons.insert(make_pair(string("down"), new ArrowInfo(160.0f, 40.0f, -173.0f, 28.0f, IDParam("", 0xB2282A18u), false)));
	m_ds4Buttons.insert(make_pair(string("right"), new ArrowInfo(210.0f, 80.0f, -178.0f, 18.0f, IDParam("", 0x5CB88590u), false)));
	m_ds4Buttons.insert(make_pair(string("L3"), new ArrowInfo(230.0f, 100.0f, -147.0f, -22.0f, IDParam("", 0x3F847C9Bu), true)));

	m_ds4Targets.insert(make_pair(string("R2"), new TargetLabelInfo(252.0f, 131.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("R1"), new TargetLabelInfo(282.0f, 101.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("triangle"), new TargetLabelInfo(252.0f, 66.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("circle"), new TargetLabelInfo(282.0f, 37.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("cross"), new TargetLabelInfo(252.0f, 12.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("square"), new TargetLabelInfo(282.0f, -19.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("R3"), new TargetLabelInfo(252.0f, -100.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("R"), new TargetLabelInfo(252.0f, -69.0f, 1, 0)));
	m_ds4Targets.insert(make_pair(string("L2"), new TargetLabelInfo(-252.0f, 134.0f, 2, 2)));
	m_ds4Targets.insert(make_pair(string("L1"), new TargetLabelInfo(-282.0f, 103.0f, 2, 2)));
	m_ds4Targets.insert(make_pair(string("up"), new TargetLabelInfo(-253.0f, 64.0f, 2, 2)));
	m_ds4Targets.insert(make_pair(string("left"), new TargetLabelInfo(-283.0f, 39.0f, 2, 2)));
	m_ds4Targets.insert(make_pair(string("down"), new TargetLabelInfo(-253.0f, 10.0f, 2, 2)));
	m_ds4Targets.insert(make_pair(string("right"), new TargetLabelInfo(-283.0f, -17.0f, 2, 2)));
	m_ds4Targets.insert(make_pair(string("L3"), new TargetLabelInfo(-252.0f, -100.0f, 2, 2)));
	m_ds4Targets.insert(make_pair(string("L"), new TargetLabelInfo(-252.0f, -69.0f, 2, 2)));

	m_ds3Buttons.insert(make_pair(string("R2"), new ArrowInfo(190.0f, 50.0f, 175.0f, 114.0f, IDParam("", 0x0DDAA1DFu), false)));
	m_ds3Buttons.insert(make_pair(string("R1"), new ArrowInfo(230.0f, 30.0f, 195.0f, 104.0f, IDParam("", 0x3FA2B5A2u), false)));
	m_ds3Buttons.insert(make_pair(string("triangle"), new ArrowInfo(160.0f, 35.0f, 170.0f, 46.5f, IDParam("", 0xD9069C92u), false)));
	m_ds3Buttons.insert(make_pair(string("circle"), new ArrowInfo(160.0f, 35.0f, 200.0f, 16.5f, IDParam("", 0x5B4D8689u), false)));
	m_ds3Buttons.insert(make_pair(string("cross"), new ArrowInfo(160.0f, 35.0f, 170.0f, -13.5f, IDParam("", 0xFCE9D312u), false)));
	m_ds3Buttons.insert(make_pair(string("square"), new ArrowInfo(220.0f, 90.0f, 170.0f, -7.0f, IDParam("", 0xB94FC11Cu), false)));
	m_ds3Buttons.insert(make_pair(string("R3"), new ArrowInfo(230.0f, 100.0f, 135.0f, -55.0f, IDParam("", 0xDF47E8D9u), false)));
	m_ds3Buttons.insert(make_pair(string("L2"), new ArrowInfo(190.0f, 50.0f, -175.0f, 114.0f, IDParam("", 0x0DDAA1DFu), true)));
	m_ds3Buttons.insert(make_pair(string("L1"), new ArrowInfo(230.0f, 30.0f, -195.0f, 104.0f, IDParam("", 0x3FA2B5A2u), true)));
	m_ds3Buttons.insert(make_pair(string("up"), new ArrowInfo(150.0f, 30.0f, -175.0f, 35.0f, IDParam("", 0x99C5BF90u), false)));
	m_ds3Buttons.insert(make_pair(string("left"), new ArrowInfo(170.0f, 40.0f, -195.0f, 15.0f, IDParam("", 0x4D838421u), false)));
	m_ds3Buttons.insert(make_pair(string("down"), new ArrowInfo(150.0f, 30.0f, -175.0f, 0.0f, IDParam("", 0x500529B0u), false)));
	m_ds3Buttons.insert(make_pair(string("right"), new ArrowInfo(200.0f, 90.0f, -180.0f, -10.0f, IDParam("", 0xC6E9141Fu), false)));
	m_ds3Buttons.insert(make_pair(string("L3"), new ArrowInfo(230.0f, 100.0f, -135.0f, -55.0f, IDParam("", 0xDF47E8D9u), true)));

	m_ds3Targets.insert(make_pair(string("R2"), new TargetLabelInfo(270.0f, 120.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("R1"), new TargetLabelInfo(310.0f, 90.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("triangle"), new TargetLabelInfo(250.0f, 36.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("circle"), new TargetLabelInfo(280.0f, 7.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("cross"), new TargetLabelInfo(250.0f, -23.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("square"), new TargetLabelInfo(280.0f, -53.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("R"), new TargetLabelInfo(250.0f, -108.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("R3"), new TargetLabelInfo(250.0f, -138.0f, 1, 0)));
	m_ds3Targets.insert(make_pair(string("L2"), new TargetLabelInfo(-270.0f, 120.0f, 2, 2)));
	m_ds3Targets.insert(make_pair(string("L1"), new TargetLabelInfo(-310.0f, 90.0f, 2, 2)));
	m_ds3Targets.insert(make_pair(string("up"), new TargetLabelInfo(-247.0f, 32.0f, 2, 2)));
	m_ds3Targets.insert(make_pair(string("left"), new TargetLabelInfo(-280.0f, 7.0f, 2, 2)));
	m_ds3Targets.insert(make_pair(string("down"), new TargetLabelInfo(-247.0f, -18.0f, 2, 2)));
	m_ds3Targets.insert(make_pair(string("right"), new TargetLabelInfo(-280.0f, -53.0f, 2, 2)));
	m_ds3Targets.insert(make_pair(string("L"), new TargetLabelInfo(-250.0f, -108.0f, 2, 2)));
	m_ds3Targets.insert(make_pair(string("L3"), new TargetLabelInfo(-250.0f, -138.0f, 2, 2)));

	m_vitaButtons.insert(make_pair(string("R1"), new ArrowInfo(145.0f, 50.0f, 210.5f, 95.0f, IDParam("", 0x2A724673u), false)));
	m_vitaButtons.insert(make_pair(string("square"), new ArrowInfo(160.0f, 80.0f, 243.0f, 55.0f, IDParam("", 0xC43C363Fu), false)));
	m_vitaButtons.insert(make_pair(string("triangle"), new ArrowInfo(100.0f, 30.0f, 238.0f, 55.0f, IDParam("", 0xBD9F8C0Fu), false)));
	m_vitaButtons.insert(make_pair(string("circle"), new ArrowInfo(120.0f, 30.0f, 263.0f, 35.0f, IDParam("", 0x499AF9E8u), false)));
	m_vitaButtons.insert(make_pair(string("cross"), new ArrowInfo(100.0f, 30.0f, 233.0f, 15.0f, IDParam("", 0x53B6126Cu), false)));
	m_vitaButtons.insert(make_pair(string("L1"), new ArrowInfo(145.0f, 50.0f, -210.5f, 95.0f, IDParam("", 0x2A724673u), true)));
	m_vitaButtons.insert(make_pair(string("right"), new ArrowInfo(150.0f, 70.0f, -242.0f, 55.0f, IDParam("", 0xD3B6D232u), false)));
	m_vitaButtons.insert(make_pair(string("up"), new ArrowInfo(90.0f, 35.0f, -232.0f, 47.5f, IDParam("", 0x041F38DCu), false)));
	m_vitaButtons.insert(make_pair(string("left"), new ArrowInfo(120.0f, 30.0f, -257.0f, 35.0f, IDParam("", 0xF2863B16u), false)));
	m_vitaButtons.insert(make_pair(string("down"), new ArrowInfo(105.0f, 40.0f, -224.5f, 15.0f, IDParam("", 0x6EDFFD4Cu), false)));
	m_vitaButtons.insert(make_pair(string("L"), new ArrowInfo(170.0f, 90.0f, 248.0f, -45.0f, IDParam("", 0x5A2658FAu), false)));
	m_vitaButtons.insert(make_pair(string("R"), new ArrowInfo(170.0f, 90.0f, -248.0f, -45.0f, IDParam("", 0x5A2658FAu), true)));

	m_vitaTargets.insert(make_pair(string("R1"), new TargetLabelInfo(285.0f, 105.0f, 1, 0)));
	m_vitaTargets.insert(make_pair(string("square"), new TargetLabelInfo(320.0f, 74.0f, 1, 0)));
	m_vitaTargets.insert(make_pair(string("triangle"), new TargetLabelInfo(283.0f, 47.0f, 1, 0)));
	m_vitaTargets.insert(make_pair(string("circle"), new TargetLabelInfo(320.0f, 22.0f, 1, 0)));
	m_vitaTargets.insert(make_pair(string("cross"), new TargetLabelInfo(283.0f, 1.5f, 1, 0)));
	m_vitaTargets.insert(make_pair(string("R"), new TargetLabelInfo(322.0f, -90.0f, 1, 0)));
	m_vitaTargets.insert(make_pair(string("L1"), new TargetLabelInfo(-285.0f, 105.0f, 2, 2)));
	m_vitaTargets.insert(make_pair(string("right"), new TargetLabelInfo(-317.0f, 75.0f, 2, 2)));
	m_vitaTargets.insert(make_pair(string("up"), new TargetLabelInfo(-277.0f, 47.0f, 2, 2)));
	m_vitaTargets.insert(make_pair(string("left"), new TargetLabelInfo(-317.0f, 23.0f, 2, 2)));
	m_vitaTargets.insert(make_pair(string("down"), new TargetLabelInfo(-277.0f, 1.5f, 2, 2)));
	m_vitaTargets.insert(make_pair(string("L"), new TargetLabelInfo(-322.0f, -90.0f, 2, 2)));
}

ButtonAssignHandler::~ButtonAssignHandler()
{
	if (m_watcher != NULL) {
		delete m_watcher;
		m_watcher = NULL;
	}
	m_ds4Buttons.clear();
	m_ds3Buttons.clear();
	m_vitaButtons.clear();
	m_ds4Targets.clear();
	m_ds3Targets.clear();
	m_vitaTargets.clear();
}

void ButtonAssignHandler::buildKeyRemapArray(unsigned char out[16], int mode)
{
	unsigned char buf[16];
	sce_paf_memcpy(buf, s_defaultKeyRemap, sizeof(buf));

	if (mode == 0) {
		for (int i = 0; i < 14; i++) {
			RemapEntry *entry = m_remapValues[s_remapRegOrder[i]];
			if (entry != NULL)
				buf[i] = (unsigned char)entry->defaultCode;
		}
		buf[15] = 0;
	} else if (mode == 1) {
		for (int i = 0; i < 14; i++) {
			RemapEntry *entry = m_remapValues[s_remapRegOrder[i]];
			if (entry != NULL)
				buf[i] = (unsigned char)entry->savedCode;
		}
		buf[15] = (unsigned char)m_savedStickSwap;
	} else if (mode == 2) {
		for (int i = 0; i < 14; i++) {
			RemapEntry *entry = m_remapValues[s_remapRegOrder[i]];
			if (entry != NULL)
				buf[i] = (unsigned char)entry->currentCode;
		}
		buf[15] = (unsigned char)m_currentStickSwap;
	}

	sce_paf_memcpy(out, buf, sizeof(buf));
}

int ButtonAssignHandler::lookupKeyRemapByte(const string &name, const unsigned char data[16])
{
	if (name == string("up")) return data[6];
	else if (name == string("down")) return data[8];
	else if (name == string("left")) return data[9];
	else if (name == string("right")) return data[7];
	else if (name == string("triangle")) return data[10];
	else if (name == string("circle")) return data[11];
	else if (name == string("cross")) return data[12];
	else if (name == string("square")) return data[13];
	else if (name == string("L1")) return data[0];
	else if (name == string("R1")) return data[1];
	else if (name == string("L2")) return data[2];
	else if (name == string("R2")) return data[3];
	else if (name == string("L3")) return data[4];
	else if (name == string("R3")) return data[5];
	return -1;
}

void ButtonAssignHandler::onStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)type;
	(void)page;
	if (sce_paf_strcmp(pageId, "button_assign") == 0) {
		m_remapValues[string("up")] = new RemapEntry(string("up"), 0xF884, 6);
		m_remapValues[string("down")] = new RemapEntry(string("down"), 0xF885, 8);
		m_remapValues[string("left")] = new RemapEntry(string("left"), 0xF886, 9);
		m_remapValues[string("right")] = new RemapEntry(string("right"), 0xF887, 7);
		m_remapValues[string("triangle")] = new RemapEntry(string("triangle"), 0xF883, 10);
		m_remapValues[string("circle")] = new RemapEntry(string("circle"), 0xF880, 11);
		m_remapValues[string("cross")] = new RemapEntry(string("cross"), 0xF881, 12);
		m_remapValues[string("square")] = new RemapEntry(string("square"), 0xF882, 13);
		if (system::Model::GetType() != 0) {
			m_remapValues[string("L1")] = new RemapEntry(string("L1"), 0xF888, 0);
			m_remapValues[string("R1")] = new RemapEntry(string("R1"), 0xF88B, 1);
		} else {
			m_remapValues[string("L1")] = new RemapEntry(string("L1"), 0xF8C8, 0);
			m_remapValues[string("R1")] = new RemapEntry(string("R1"), 0xF8C9, 1);
		}
		m_remapValues[string("L2")] = new RemapEntry(string("L2"), 0xF889, 2);
		m_remapValues[string("R2")] = new RemapEntry(string("R2"), 0xF88C, 3);
		m_remapValues[string("L3")] = new RemapEntry(string("L3"), 0xF88A, 4);
		m_remapValues[string("R3")] = new RemapEntry(string("R3"), 0xF88D, 5);

		m_currentStickSwap = 0;
		m_savedStickSwap = 0;

		unsigned char regData[16];
		sce_paf_memset(regData, 0, sizeof(regData));
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		if (accessor->getBinary("/CONFIG/ACCESSIBILITY/keyremap_data", regData, sizeof(regData)) < 0)
			return;

		bool allZero = true;
		for (int i = 0; i < 14; i++) {
			if (regData[i] != 0) {
				allZero = false;
				break;
			}
		}
		if (allZero) {
			unsigned char defData[16];
			buildKeyRemapArray(defData, 0);
			sce_paf_memcpy(regData, defData, sizeof(regData));
		}

		for (map<string, RemapEntry *>::iterator it = m_remapValues.begin();
		     it != m_remapValues.end(); ++it) {
			string k = it->first;
			RemapEntry *e = it->second;
			int v = lookupKeyRemapByte(it->first, regData);
			e->savedCode = v;
			e->currentCode = v;
			m_remapValues[k] = e;
		}
		m_currentStickSwap = regData[15];
		m_savedStickSwap = regData[15];
	}

	if (sce_paf_strcmp(pageId, "button_change") == 0) {
		int port = inputdevice::pad::GetCurrPort();
		ScePafMisc_57080F75(port);
	}
}

void ButtonAssignHandler::updateNaviButtons()
{
	unsigned char saved[16], current[16], defVal[16];
	buildKeyRemapArray(saved, 1);
	buildKeyRemapArray(current, 2);
	buildKeyRemapArray(defVal, 0);

	Plugin *plugin = Plugin::Find("accessibility_plugin");
	ui::Scene *root = plugin->PageRoot(IDParam("button_change"));
	if (root == NULL)
		return;

	ui::Widget *resetBtn = root->FindChild(IDParam("navi_reset"), 0);
	if (resetBtn != NULL && resetBtn->IsInherit(ui::Button::TypeName())) {
		ui::Button *btn = (ui::Button *)resetBtn;
		if (sce_paf_memcmp(current, defVal, sizeof(current)) != 0)
			btn->Enable(false);
		else
			btn->Disable(false);
	}

	ui::Widget *confirmBtn = root->FindChild(IDParam("navi_confirm_kakutei"), 0);
	if (confirmBtn != NULL && confirmBtn->IsInherit(ui::Button::TypeName())) {
		ui::Button *btn = (ui::Button *)confirmBtn;
		if (sce_paf_memcmp(current, saved, sizeof(current)) != 0)
			btn->Enable(false);
		else
			btn->Disable(false);
	}
}

void ButtonAssignHandler::onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	m_watcher->registerCallback(string(pageId), onButtonAssignOverlayChanged);
	m_watcher->start(page);

	if (sce_paf_strcmp(pageId, "button_assign") == 0 && type == 1) {
		UIManager::reloadElement("button_assign_enable", true);
		UIManager::reloadElement("button_change", true);
		UIManager::reloadElement("keyremapping_view", false);
	}
	if (sce_paf_strcmp(pageId, "button_change") == 0)
		updateNaviButtons();
}

void ButtonAssignHandler::onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)page;
	m_watcher->stop();
	if (sce_paf_strcmp(pageId, "button_assign") == 0 && type == 1)
		clearRemapMap(m_remapValues);
	if (sce_paf_strcmp(pageId, "button_change") == 0)
		ScePafMisc_57080F75(0);
}

SceInt32 ButtonAssignHandler::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;

	if (sce_paf_strcmp(elementId, "button_change") == 0) {
		int enabled = 0;
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->getInt("/CONFIG/ACCESSIBILITY/keyremap_enable", &enabled);
		if (enabled == 0 || inputdevice::pad::GetCurrPort() > 1)
			*visible = false;
	}

	if (sce_paf_strcmp(elementId, "keyremapping_view") == 0) {
		int enabled = 0;
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->getInt("/CONFIG/ACCESSIBILITY/keyremap_enable", &enabled);
		unsigned char defVal[16], saved[16];
		buildKeyRemapArray(defVal, 0);
		buildKeyRemapArray(saved, 1);
		if (enabled != 0 && sce_paf_memcmp(defVal, saved, 16) != 0) {
			*visible = true;
		} else {
			bool isNonPort1Tv = false;
			if (system::Model::GetType() == 1)
				isNonPort1Tv = (inputdevice::pad::GetCurrPort() > 1);
			*visible = isNonPort1Tv;
		}
	}

	if (sce_paf_strcmp(elementId, "L2") == 0 ||
	    sce_paf_strcmp(elementId, "R2") == 0 ||
	    sce_paf_strcmp(elementId, "L3") == 0 ||
	    sce_paf_strcmp(elementId, "R3") == 0) {
		int port = inputdevice::pad::GetCurrPort();
		int portType = inputdevice::pad::GetPortType(port);
		*visible = (portType == 2 || portType == 1);
	}

	return 0;
}

void ButtonAssignHandler::populateButtonOptions(Element *element)
{
	int port = inputdevice::pad::GetCurrPort();
	int portType = inputdevice::pad::GetPortType(port);

	for (int i = 0; i < 14; i++) {
		const string &name = s_remapUiOrder[i];
		if ((name == "L2" || name == "R2" || name == "L3" || name == "R3") &&
		    portType != 2 && portType != 1)
			continue;

		ListItemElement *item = new ListItemElement(true);
		string id = string("option_menu_") + name;
		SceAppSettings_5FD4997E(item, "id", id.c_str());

		RemapEntry *entry = m_remapValues[name];
		char valBuf[16];
		sce_paf_snprintf(valBuf, sizeof(valBuf), "%d", entry != NULL ? entry->defaultCode : i);
		SceAppSettings_5FD4997E(item, "value", valBuf);
		SceAppSettings_5FD4997E(item, "title", name.c_str());
		element->addChild(item);
	}
}

void ButtonAssignHandler::populateStickOptions(Element *element)
{
	for (int i = 0; i < 2; ++i) {
		ListItemElement *item = new ListItemElement(true);
		string id((i == 0) ? "_L" : "_R");
		SceAppSettings_5FD4997E(item, "id", id.c_str());

		wchar_t stickGlyph[2] = { 0xF89A, 0 };
		wstring title((i == 0) ? L"L " : L"R ");
		title.append(stickGlyph, sce_paf_wcslen(stickGlyph));
		common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, title, 2);
		SceAppSettings_5FD4997E(item, "title", ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);

		int val = i;
		const string *elemId = SceAppSettings_EECA5057(element, "id");
		if (sce_paf_strcmp(elemId->c_str(), string("R").c_str()) == 0)
			val = (i == 0) ? 1 : 0;

		char valBuf[64];
		sce_paf_snprintf(valBuf, sizeof(valBuf), "%lld", (SceInt64)val);
		string valStr(valBuf);
		SceAppSettings_5FD4997E(item, "value", valStr.c_str());
		element->addChild(item);
	}
}

SceInt32 ButtonAssignHandler::onPreCreate(const char *elementId, Element *element)
{
	string key(elementId);
	if (m_remapValues.find(key) != m_remapValues.end()) {
		SceAppSettings_5FD4997E(element, "height", "70");
		if (SceAppSettings_DDFAF536(element)->empty())
			populateButtonOptions(element);

		RemapEntry *entry = m_remapValues[key];
		char valBuf[16];
		sce_paf_snprintf(valBuf, sizeof(valBuf), "%d", entry->currentCode);
		SceAppSettings_736A13B1(element, valBuf);
	} else if (sce_paf_strcmp(elementId, "L") == 0 || sce_paf_strcmp(elementId, "R") == 0) {
		SceAppSettings_5FD4997E(element, "height", "70");
		if (SceAppSettings_DDFAF536(element)->empty())
			populateStickOptions(element);
		char valBuf[16];
		sce_paf_snprintf(valBuf, sizeof(valBuf), "%d", m_currentStickSwap);
		SceAppSettings_736A13B1(element, valBuf);
	}
	return 0;
}

void ButtonAssignHandler::setupRemapRowWidget(ui::Widget *widget, const string &key,
					      wchar_t leftGlyph, wchar_t rightGlyph,
					      SceInt32 unusedArg, bool changed)
{
	(void)unusedArg;
	if (widget->FindChild(IDParam(string("leftText")), 0) == NULL) {
		ui::Text *title = NULL;
		if (widget->FindChild(IDParam("", 0x2FBCDEAEu), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam("", 0x2FBCDEAEu), 0);
			if (w->IsInherit(ui::Text::TypeName()))
				title = (ui::Text *)widget->FindChild(IDParam("", 0x2FBCDEAEu), 0);
		}
		title->Hide(0xff, NULL, NULL, 0.0f);
		ScePafWidget_4588699E(title, NULL, 2, 0.0f, NULL);

		ui::Text *leftText = new ui::Text(widget, NULL);
		leftText->SetName(IDParam(string("leftText")));
		wchar_t lbuf[2] = { leftGlyph, 0 };
		wstring lstr(lbuf);
		leftText->SetString(lstr);
		leftText->SetAdjust(2, 2, 0);
		scePafWidgetSetFontSize(leftText, 28.0f, graph::TextStyleAttribute_Point, 0, 0);
		leftText->SetAlign(0, 0, 0, NULL);
		leftText->SetPos(math::v4(-140.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);

		if (key == string("L") || key == string("R")) {
			if (widget->FindChild(IDParam(string("leftCaption")), 0) == NULL) {
				ui::Text *cap = new ui::Text(widget, NULL);
				cap->SetName(IDParam(string("leftCaption")));
				wstring cstr((key == string("L")) ? L"L " : L"R ");
				cap->SetString(cstr);
				cap->SetAdjust(2, 2, 0);
				scePafWidgetSetFontSize(cap, 28.0f, graph::TextStyleAttribute_Point, 0, 0);
				cap->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
				cap->SetAlign(1, 0, 0, NULL);
				cap->SetPos(math::v4(-172.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
				math::v4 curPos = leftText->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				curPos.set_x(curPos.extract(0) + 14.0f);
				leftText->SetPos(curPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
		}
	}

	if (widget->FindChild(IDParam(string("arrow")), 0) == NULL) {
		ui::Plane *arrow = new ui::Plane(widget, NULL);
		arrow->SetName(IDParam(string("arrow")));
		arrow->SetSize(math::v4(38.0f, 22.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		arrow->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("", 0x9D6B29CAu));
		arrow->SetTexture(tex);
	}

	ui::Widget *grow = widget->FindChild(IDParam(string("grow")), 0);
	if (grow == NULL) {
		ui::Plane *gp = new ui::Plane(widget, NULL);
		grow = gp;
		gp->SetName(IDParam(string("grow")));
		gp->SetSize(math::v4(70.0f, 70.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		gp->SetPos(math::v4(140.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("", 0x943D4B80u));
		gp->SetTexture(tex);
	}
	if (changed) {
		grow->Show(0xff, NULL, NULL, 0.0f);
		ScePafWidget_FF5BC957(grow, NULL, 2, 0.0f, NULL);
	} else {
		grow->Hide(0xff, NULL, NULL, 0.0f);
		ScePafWidget_4588699E(grow, NULL, 2, 0.0f, NULL);
	}

	ui::Text *rightText = (ui::Text *)widget->FindChild(IDParam(string("rightText")), 0);
	if (rightText == NULL) {
		ui::Text *valW = NULL;
		if (widget->FindChild(IDParam("", 0x4C5DFE96u), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam("", 0x4C5DFE96u), 0);
			if (w->IsInherit(ui::Text::TypeName()))
				valW = (ui::Text *)widget->FindChild(IDParam("", 0x4C5DFE96u), 0);
		}
		valW->Hide(0xff, NULL, NULL, 0.0f);
		ScePafWidget_4588699E(valW, NULL, 2, 0.0f, NULL);

		rightText = new ui::Text(widget, NULL);
		rightText->SetName(IDParam(string("rightText")));
		rightText->SetAdjust(2, 2, 0);
		scePafWidgetSetFontSize(rightText, 28.0f, graph::TextStyleAttribute_Point, 0, 0);
		rightText->SetAlign(0, 0, 0, NULL);
		rightText->SetPos(math::v4(140.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	wchar_t rbuf[2] = { rightGlyph, 0 };
	wstring rstr(rbuf);
	rightText->SetString(rstr);

	if (key == string("L") || key == string("R")) {
		ui::Text *rcap = (ui::Text *)widget->FindChild(IDParam(string("rightCaption")), 0);
		if (rcap == NULL) {
			rcap = new ui::Text(widget, NULL);
			rcap->SetName(IDParam(string("rightCaption")));
			rcap->SetAdjust(2, 2, 0);
			scePafWidgetSetFontSize(rcap, 28.0f, graph::TextStyleAttribute_Point, 0, 0);
			rcap->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
			rcap->SetAlign(1, 0, 0, NULL);
			rcap->SetPos(math::v4(108.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			math::v4 curPos = rightText->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			curPos.set_x(curPos.extract(0) + 14.0f);
			rightText->SetPos(curPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
		wstring capStr(L"");
		if (key == string("L"))
			capStr.assign((m_currentStickSwap == 0) ? L"L" : L"R");
		if (key == string("R"))
			capStr.assign((m_currentStickSwap == 0) ? L"R" : L"L");
		rcap->SetString(capStr);
	}
}

void ButtonAssignHandler::addLabelWidget(const TargetLabelInfo *info, const wchar_t *text,
					 ui::Widget *parent)
{
	ui::Text *label = new ui::Text(parent, NULL);
	label->SetAdjust(2, 2, 0);
	label->SetAlign(info->alignX, label->m_align_y, label->m_align_z, NULL);
	label->SetAlign(label->m_align_x, 5, label->m_align_z, NULL);
	label->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, math::v2(26.0f, 26.0f));
	label->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
	label->SetLayoutAttribute(graph::TextLayoutAttribute_TextAlign, info->layoutAlign);
	label->SetPos(math::v4(info->posX, info->posY, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	wstring wstr(text);
	label->SetString(wstr);
}

void ButtonAssignHandler::addArrowWidget(const ArrowInfo *info, ui::Widget *parent)
{
	ui::Plane *arrow = new ui::Plane(parent, NULL);
	arrow->SetSize(math::v4(info->width, info->height, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	arrow->SetPos(math::v4(info->posX, info->posY, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	if (info->flip)
		arrow->SetRot(math::v4(0.0f, 3.1415927f, 0.0f, 0.0f), 0, NULL, 0x10006, 0, 0.0f, NULL, NULL);
	intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(info->texId);
	arrow->SetTexture(tex);
}

void ButtonAssignHandler::buildControllerDiagram(ui::Widget *parent)
{
	ui::Box *box = (parent != NULL && parent->IsInherit(ui::Box::TypeName()))
		? (ui::Box *)parent : NULL;
	box->SetLayoutType(ui::Box::LAYOUT_MANUAL);
	ui::Box::LayoutVars vars = box->m_layout_vars;
	vars.boundary_mode_x = false;
	vars.boundary_mode_y = false;
	box->SetLayoutVars(vars);

	ui::Plane *plane = new ui::Plane(box, NULL);
	if (system::Model::GetType() != 0) {
		int port = inputdevice::pad::GetCurrPort();
		int portType = inputdevice::pad::GetPortType(port);
		if (portType == 2) {
			plane->SetSize(math::v4(400.0f, 240.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			plane->SetPos(math::v4(0.0f, -43.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("", RCO_ID_TEX_DS4));
			plane->SetTexture(tex);
			for (map<string, RemapEntry *>::iterator it = m_remapValues.begin();
			     it != m_remapValues.end(); ++it) {
				string key = it->first;
				if (it->second->defaultCode != it->second->savedCode) {
					addArrowWidget(m_ds4Buttons[key], plane);
					wchar_t glyphStr[2];
					glyphStr[0] = (wchar_t)it->second->glyph;
					glyphStr[1] = 0;
					for (int i = 0; i < 14; i++) {
						RemapEntry *cand = m_remapValues[s_remapRegOrder[i]];
						if (cand->defaultCode == it->second->currentCode) {
							glyphStr[0] = (wchar_t)cand->glyph;
							break;
						}
					}
					addLabelWidget(m_ds4Targets[key], glyphStr, plane);
				}
			}
			unsigned char saved[16];
			buildKeyRemapArray(saved, 1);
			if (saved[15] == 1) {
				addArrowWidget(m_ds4Buttons[string("L")], plane);
				addArrowWidget(m_ds4Buttons[string("R")], plane);
				wchar_t stickGlyph[2] = { 0xF89A, 0 };
				wstring rStr = wstring(L"L ") + stickGlyph;
				wstring lStr = wstring(stickGlyph) + L" R";
				addLabelWidget(m_ds4Targets[string("L")], lStr.c_str(), plane);
				addLabelWidget(m_ds4Targets[string("R")], rStr.c_str(), plane);
			}
		} else {
			plane->SetSize(math::v4(400.0f, 240.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			plane->SetPos(math::v4(0.0f, -15.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("", RCO_ID_TEX_DS3));
			plane->SetTexture(tex);
			for (map<string, RemapEntry *>::iterator it = m_remapValues.begin();
			     it != m_remapValues.end(); ++it) {
				string key = it->first;
				if (it->second->defaultCode != it->second->savedCode) {
					addArrowWidget(m_ds3Buttons[key], plane);
					wchar_t glyphStr[2];
					glyphStr[0] = (wchar_t)it->second->glyph;
					glyphStr[1] = 0;
					for (int i = 0; i < 14; i++) {
						RemapEntry *cand = m_remapValues[s_remapRegOrder[i]];
						if (cand->defaultCode == it->second->currentCode) {
							glyphStr[0] = (wchar_t)cand->glyph;
							break;
						}
					}
					addLabelWidget(m_ds3Targets[key], glyphStr, plane);
				}
			}
			unsigned char saved[16];
			buildKeyRemapArray(saved, 1);
			if (saved[15] == 1) {
				addArrowWidget(m_ds3Buttons[string("L")], plane);
				addArrowWidget(m_ds3Buttons[string("R")], plane);
				wchar_t stickGlyph[2] = { 0xF89A, 0 };
				wstring rStr = wstring(L"L ") + stickGlyph;
				wstring lStr = wstring(stickGlyph) + L" R";
				addLabelWidget(m_ds3Targets[string("L")], lStr.c_str(), plane);
				addLabelWidget(m_ds3Targets[string("R")], rStr.c_str(), plane);
			}
		}
	} else {
		plane->SetSize(math::v4(480.0f, 220.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		plane->SetPos(math::v4(0.0f, -45.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("", RCO_ID_TEX_VITA));
		plane->SetTexture(tex);
		for (map<string, RemapEntry *>::iterator it = m_remapValues.begin();
		     it != m_remapValues.end(); ++it) {
			string key = it->first;
			if (m_vitaButtons.find(key) == m_vitaButtons.end())
				continue;
			if (it->second->defaultCode != it->second->savedCode) {
				addArrowWidget(m_vitaButtons[key], plane);
				wchar_t glyphStr[2];
				glyphStr[0] = (wchar_t)it->second->glyph;
				glyphStr[1] = 0;
				for (int i = 0; i < 14; i++) {
					RemapEntry *cand = m_remapValues[s_remapRegOrder[i]];
					if (cand->defaultCode == it->second->currentCode) {
						glyphStr[0] = (wchar_t)cand->glyph;
						break;
					}
				}
				addLabelWidget(m_vitaTargets[key], glyphStr, plane);
			}
		}
		unsigned char saved[16];
		buildKeyRemapArray(saved, 1);
		if (saved[15] == 1) {
			addArrowWidget(m_vitaButtons[string("L")], plane);
			addArrowWidget(m_vitaButtons[string("R")], plane);
			wchar_t stickGlyph[2] = { 0xF89A, 0 };
			wstring rStr = wstring(L"L ") + stickGlyph;
			wstring lStr = wstring(stickGlyph) + L" R";
			addLabelWidget(m_vitaTargets[string("L")], lStr.c_str(), plane);
			addLabelWidget(m_vitaTargets[string("R")], rStr.c_str(), plane);
		}
	}
}

SceInt32 ButtonAssignHandler::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "button_assign_enable") == 0) {
		if (inputdevice::pad::GetCurrPort() > 1)
			UIManager::disableElement("button_assign_enable");
		else
			UIManager::enableElement("button_assign_enable");
	}

	if (sce_paf_strcmp(elementId, "keyremapping_view") == 0) {
		if (inputdevice::pad::GetCurrPort() <= 1) {
			buildControllerDiagram(widget);
		} else {
			ui::Box *box = (widget != NULL && widget->IsInherit(ui::Box::TypeName()))
				? (ui::Box *)widget : NULL;
			box->SetLayoutType(ui::Box::LAYOUT_MANUAL);
			ui::Box::LayoutVars vars = box->m_layout_vars;
			vars.boundary_mode_x = false;
			vars.boundary_mode_y = false;
			box->SetLayoutVars(vars);

			ui::Text *notice = new ui::Text(box, NULL);
			notice->SetAdjust(2, 2, 0);
			notice->SetLayoutAttribute(graph::TextLayoutAttribute_TextAlign, 1);
			notice->SetLayoutAttribute(graph::TextLayoutAttribute_TextAlign, 1);
			notice->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, math::v2(26.0f, 26.0f));
			notice->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
			wstring str(m_plugin->GetString(IDParam("", RCO_ID_MSG_CONTROLLER1_ONLY)));
			notice->SetString(str);
			notice->SetPos(math::v4(0.0f, -96.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}

	if (sce_paf_strcmp(elementId, "navi_cancel") == 0) {
		ui::Button *btn = (widget != NULL && widget->IsInherit(ui::Button::TypeName()))
			? (ui::Button *)widget : NULL;
		wstring str(m_plugin->GetString(IDParam("", RCO_ID_MSG_CANCEL)));
		btn->SetString(str);
	}

	if (sce_paf_strcmp(elementId, "navi_confirm_kakutei") == 0) {
		ui::Button *btn = (widget != NULL && widget->IsInherit(ui::Button::TypeName()))
			? (ui::Button *)widget : NULL;
		wstring str(m_plugin->GetString(IDParam("", RCO_ID_MSG_CONFIRM)));
		btn->SetString(str);
	}

	if (sce_paf_strcmp(elementId, "navi_reset") == 0) {
		ui::Button *btn = (widget != NULL && widget->IsInherit(ui::Button::TypeName()))
			? (ui::Button *)widget : NULL;
		ui::Button *cancelBtn = findChildAs<ui::Button>(btn->m_parent, "navi_cancel");
		ui::Widget *holder = new ui::Widget(cancelBtn, NULL);
		holder->SetSize(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		holder->SetAnchor(2, holder->m_anchor_y, holder->m_anchor_z, NULL);
		btn->SetParent(holder, NULL, 0);
		wstring str(m_plugin->GetString(IDParam("", RCO_ID_MSG_RESET)));
		btn->SetString(str);
		btn->SetAlign(1, btn->m_align_y, btn->m_align_z, NULL);
		btn->SetAnchor(2, btn->m_anchor_y, btn->m_anchor_z, NULL);
		btn->SetPos(math::v4(10.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}

	string key(elementId);
	if (m_remapValues.find(key) != m_remapValues.end()) {
		RemapEntry *entry = m_remapValues[key];
		wchar_t rightGlyph = (wchar_t)entry->glyph;
		for (int i = 0; i < 14; ++i) {
			RemapEntry *cand = m_remapValues[s_remapRegOrder[i]];
			if (cand->defaultCode == entry->currentCode) {
				rightGlyph = (wchar_t)cand->glyph;
				break;
			}
		}
		setupRemapRowWidget(widget, key, (wchar_t)entry->glyph, rightGlyph, 0,
				    entry->defaultCode != entry->currentCode);
	} else if (key == string("L") || key == string("R")) {
		setupRemapRowWidget(widget, key, 0xF89A, 0xF89A, 0, m_currentStickSwap != 0);
	}
	return 0;
}

void ButtonAssignHandler::resetAllRemaps()
{
	for (int i = 0; i < 14; i++) {
		m_remapValues[s_remapRegOrder[i]]->currentCode = m_remapValues[s_remapRegOrder[i]]->defaultCode;
	}
	m_currentStickSwap = 0;
	UIManager::reloadPage(false, NULL);
	updateNaviButtons();
}

SceInt32 ButtonAssignHandler::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)widget;
	string key(elementId);
	if (m_remapValues.find(key) != m_remapValues.end()) {
		int targetCode = sce_paf_atoi(newValue);
		RemapEntry *curEntry = m_remapValues[key];
		int oldCode = curEntry->currentCode;

		string otherKey;
		for (int i = 0; i < 14; i++) {
			RemapEntry *e = m_remapValues[s_remapRegOrder[i]];
			if (e != NULL && e->currentCode == targetCode) {
				otherKey = s_remapRegOrder[i];
				break;
			}
		}
		if (!otherKey.empty())
			m_remapValues[otherKey]->currentCode = oldCode;
		curEntry->currentCode = targetCode;

		if (!otherKey.empty())
			UIManager::reloadElement(otherKey.c_str(), true);
		UIManager::reloadElement(elementId, true);
		updateNaviButtons();
	}

	if (sce_paf_strcmp(elementId, "L") == 0 || sce_paf_strcmp(elementId, "R") == 0) {
		m_currentStickSwap = sce_paf_atoi(newValue);
		UIManager::reloadElement("L", true);
		UIManager::reloadElement("R", true);
		updateNaviButtons();
	}

	if (sce_paf_strcmp(elementId, "navi_reset") == 0) {
		resetAllRemaps();
		return 1;
	}

	if (sce_paf_strcmp(elementId, "navi_confirm_kakutei") == 0) {
		unsigned char data[16];
		buildKeyRemapArray(data, 2);
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->setBinary("/CONFIG/ACCESSIBILITY/keyremap_data", data, sizeof(data));
	}
	return 0;
}

SceInt32 ButtonAssignHandler::onPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (sce_paf_strcmp(elementId, "button_assign_enable") == 0) {
		UIManager::reloadElement("button_change", false);
		UIManager::reloadElement("keyremapping_view", false);
	}
	return 0;
}

void ButtonAssignHandler::onCustomEvent(SceInt32 event)
{
	SceUInt32 *ev = (SceUInt32 *)event;
	if (*ev == 0x10000003u) {
		const char *pageId = SceSystemSettingsCore_0277BC7A();
		if (sce_paf_strcmp(pageId, "button_assign") != 0) {
			if (sce_paf_strcmp(pageId, "button_change") != 0)
				return;
			if (system::Model::GetType() == 1)
				ScePafMisc_57080F75(0);
		}
		UIManager::backToPage("accessibility", false);
	}
}
