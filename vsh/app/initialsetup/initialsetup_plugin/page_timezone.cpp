/*
 * page_timezone: time zone selection wizard page
 * (Page 1, 0x8101f2c8..0x8101fb88).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <kernel/regmgr.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

namespace {

struct TimeZoneEntry {
	uint32_t nameId;
	int32_t tzId;
};

const TimeZoneEntry kTimeZoneTable[122] = {
	{ 0x8A0C4496u, 0 },
	{ 0xB5ED0E3Cu, 1 },
	{ 0xAE92CA0Bu, 2 },
	{ 0x7D39E47Eu, 3 },
	{ 0xF95381CBu, 4 },
	{ 0x223DB618u, 5 },
	{ 0x491FCE8Bu, 6 },
	{ 0x5262F246u, 110 },
	{ 0x28381E41u, 7 },
	{ 0xD5F64489u, 8 },
	{ 0xB4EF0512u, 111 },
	{ 0xABB49387u, 9 },
	{ 0x2D119002u, 112 },
	{ 0x83C3DF62u, 10 },
	{ 0x250D28C6u, 113 },
	{ 0x17F4ABCAu, 11 },
	{ 0xD09EBE5Au, 12 },
	{ 0x0E259D2Cu, 13 },
	{ 0x267B7C00u, 14 },
	{ 0x9DBEA8D7u, 15 },
	{ 0xE8CC5BB4u, 16 },
	{ 0x0441C0A6u, 17 },
	{ 0xB8EAC24Du, 114 },
	{ 0xC6851B02u, 18 },
	{ 0x083CBE40u, 115 },
	{ 0x17F594BCu, 19 },
	{ 0x915D2CECu, 20 },
	{ 0x1963ED55u, 21 },
	{ 0x81702AD9u, 22 },
	{ 0xE7A51D15u, 116 },
	{ 0x8F172508u, 23 },
	{ 0x32D42864u, 117 },
	{ 0x64FB3335u, 118 },
	{ 0x63DCFC43u, 24 },
	{ 0x229FECF4u, 25 },
	{ 0x21426AC0u, 26 },
	{ 0xD4CFC1C3u, 27 },
	{ 0x94A97469u, 28 },
	{ 0x2AD691A8u, 29 },
	{ 0x2C50445Eu, 30 },
	{ 0xA52004E6u, 31 },
	{ 0x9DD1FC30u, 32 },
	{ 0x1F9FBE05u, 33 },
	{ 0xA0212B9Cu, 34 },
	{ 0x3F762BE6u, 35 },
	{ 0xCCC89776u, 36 },
	{ 0x5A96F667u, 37 },
	{ 0xEFD916C3u, 38 },
	{ 0xE6331712u, 39 },
	{ 0xB6C5B0A8u, 40 },
	{ 0xD0A07BD2u, 41 },
	{ 0xC94C945Cu, 42 },
	{ 0x0A61BECEu, 43 },
	{ 0x6626AE1Du, 44 },
	{ 0xC7AEA939u, 45 },
	{ 0x3159BF6Fu, 46 },
	{ 0x07133CBDu, 47 },
	{ 0xBB2C8923u, 48 },
	{ 0x423AF717u, 49 },
	{ 0xB2387222u, 50 },
	{ 0x50E8D96Du, 51 },
	{ 0x77DED7B7u, 52 },
	{ 0x9548B267u, 53 },
	{ 0xDEB97448u, 54 },
	{ 0x53028CFAu, 55 },
	{ 0x5464E699u, 56 },
	{ 0x65610BF4u, 57 },
	{ 0xDFCF9CCEu, 58 },
	{ 0x7712C5DBu, 59 },
	{ 0xA3E6D378u, 60 },
	{ 0x9F8A272Au, 61 },
	{ 0x14315FB8u, 62 },
	{ 0x679D6FDEu, 63 },
	{ 0xBDDAE505u, 64 },
	{ 0xFAB7D4B2u, 65 },
	{ 0x0F0BEC66u, 66 },
	{ 0x49387767u, 67 },
	{ 0xCA2588A0u, 68 },
	{ 0x100324ABu, 69 },
	{ 0x24FF6B4Au, 70 },
	{ 0xE2012F1Du, 71 },
	{ 0x8E82AC7Fu, 72 },
	{ 0x11333B74u, 73 },
	{ 0x048B90EEu, 75 },
	{ 0x4C32DCBBu, 76 },
	{ 0x708AFD36u, 77 },
	{ 0x6C9A1D8Bu, 78 },
	{ 0xFD21FF1Au, 79 },
	{ 0x85B9B711u, 74 },
	{ 0x81347093u, 81 },
	{ 0x95F38437u, 80 },
	{ 0x0FCEB300u, 82 },
	{ 0x66B80100u, 83 },
	{ 0x59C89458u, 84 },
	{ 0xC712E26Cu, 85 },
	{ 0xFB195C39u, 86 },
	{ 0x46CF337Eu, 87 },
	{ 0x13082C92u, 88 },
	{ 0xDB68A3F6u, 89 },
	{ 0x9D4AA308u, 90 },
	{ 0x920AA45Du, 92 },
	{ 0xD33D176Eu, 93 },
	{ 0x7A390F64u, 91 },
	{ 0xE99D0988u, 94 },
	{ 0x300C3353u, 95 },
	{ 0x37E48A92u, 96 },
	{ 0xBB977F48u, 97 },
	{ 0x58A1DA92u, 98 },
	{ 0xAFDA7A61u, 99 },
	{ 0x28A2F067u, 100 },
	{ 0xFD8A26FFu, 101 },
	{ 0x41D4EEA0u, 102 },
	{ 0x0669887Du, 103 },
	{ 0x8A87B755u, 104 },
	{ 0x1BDA6663u, 105 },
	{ 0x1EDC70EFu, 119 },
	{ 0xBBB4810Au, 106 },
	{ 0xADCEA134u, 120 },
	{ 0x99AD712Eu, 121 },
	{ 0xA69AB865u, 107 },
	{ 0x5A54C9D5u, 108 },
	{ 0x13B637DCu, 109 },
};

wchar_t s_timeZonePrefixBuf[16];

} /* namespace */

__attribute__((noinline)) uint32_t getTimeZoneNameId(int32_t index);
__attribute__((noinline)) int32_t getTimeZoneId(int32_t index);
__attribute__((noinline)) int32_t getTimeZoneCount();

PageTimeZone::PageTimeZone()
	: InitialSetupPageBase(), FirstBootPageBase("timezone"), m_selected(0)
{
	m_view = new SystemLanguageView(this);
}

PageTimeZone::~PageTimeZone()
{
	delete m_view;
}

void PageTimeZone::OnBack()
{
	m_view->ScrollToSelected();
}

void PageTimeZone::OnProceed()
{
	int32_t tz = getTimeZoneId(m_selected);
	int32_t err = sceRegMgrSetKeyInt("/CONFIG/DATE", "time_zone", tz);
	if (err != 0) {
		logRegMgrError(err);
		return;
	}
	DateTimeSettingModel::Instance()->SetTimeZone(tz);
	InitialSetupApp::Create()->NextPage(2);
}

void PageTimeZone::OnCancel()
{
	InitialSetupApp::Create()->PrevPage();
}

const wchar_t *PageTimeZone::GetLanguageString(int32_t index)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	sce_paf_memset(s_timeZonePrefixBuf, 0, sizeof(s_timeZonePrefixBuf));
	wstring full(plugin->GetString(IDParam(getTimeZoneNameId(index))));
	if (full.size() >= 9) {
		sce_paf_wcsncpy(s_timeZonePrefixBuf,
				plugin->GetString(IDParam(getTimeZoneNameId(index))), 9);
	} else {
		sce_paf_wcsncpy(s_timeZonePrefixBuf,
				plugin->GetString(IDParam(getTimeZoneNameId(index))), full.size());
	}
	return s_timeZonePrefixBuf;
}

const wchar_t *PageTimeZone::GetSubString(int32_t index)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	wstring full(plugin->GetString(IDParam(getTimeZoneNameId(index))));
	if (full.size() >= 11)
		return plugin->GetString(IDParam(getTimeZoneNameId(index))) + 10;
	return plugin->GetString(IDParam(getTimeZoneNameId(index)));
}

void PageTimeZone::SelectLanguage(int32_t index)
{
	m_selected = index;
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PageTimeZone::OnOpen()
{
	OpenSubPage("main_panel", IDParam(0x2F32C034u));
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0xB4222594u));
	m_view->Build(plane, getTimeZoneCount(), 1, 660.0f);
	SwitchSubPage("main_panel");

	for (int32_t i = 0; i < getTimeZoneCount(); ++i) {
		if (DateTimeSettingModel::Instance()->GetTimeZone() == getTimeZoneId(i)) {
			m_selected = i;
			break;
		}
	}
	m_view->Select(m_selected);
}

uint32_t getTimeZoneNameId(int32_t index)
{
	if (index < 0 || index >= 122)
		return 0;
	return kTimeZoneTable[index].nameId;
}

int32_t getTimeZoneId(int32_t index)
{
	if (index < 0 || index >= 122)
		return 0;
	return kTimeZoneTable[index].tzId;
}

int32_t getTimeZoneCount()
{
	return 122;
}
