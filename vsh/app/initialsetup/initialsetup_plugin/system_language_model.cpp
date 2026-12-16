/*
 * SystemLanguageModel & FirstBootPageBase: firmware language table, IME language binding,
 * and base page class shared by firstboot_plugin and initialsetup_plugin.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <ime/ime.h>
#include <plugin.h>
#include "initialsetup_plugin.h"

using namespace paf;

extern "C" {
int32_t SceShellUtil_040997D6(int32_t locale);
}

namespace {

struct SystemLanguageEntry {
	int32_t language;
	uint32_t stringHash;
	int32_t locale;
};

struct ImeLanguageEntry {
	uint64_t imeLanguage;
	int32_t value;
	int32_t reserved;
};

const SystemLanguageEntry kSystemLanguageTable[20] = {
	{ 0x0E, 0xF5E0CC3Du, 0x0E },
	{ 0x04, 0x7DFCFB59u, 0x04 },
	{ 0x12, 0xC36CCB2Eu, 0x12 },
	{ 0x01, 0x9685804Eu, 0x01 },
	{ 0x03, 0x18355FAAu, 0x03 },
	{ 0x02, 0x48285C8Eu, 0x02 },
	{ 0x05, 0x3C2F44E7u, 0x05 },
	{ 0x06, 0xC53644A6u, 0x06 },
	{ 0x0F, 0x476FA812u, 0x0F },
	{ 0x10, 0x21DBD393u, 0x10 },
	{ 0x11, 0xE3743171u, 0x11 },
	{ 0x07, 0x67C4BD32u, 0x07 },
	{ 0x08, 0x309246E6u, 0x08 },
	{ 0x0C, 0x6E79A394u, 0x0C },
	{ 0x0D, 0xD5C378DDu, 0x0D },
	{ 0x13, 0xD3C831CBu, 0x13 },
	{ 0x00, 0xE7495CCEu, 0x00 },
	{ 0x09, 0x0FFFE029u, 0x09 },
	{ 0x0B, 0x6234FCC8u, 0x0B },
	{ 0x0A, 0x745BD7F4u, 0x0A },
};

const ImeLanguageEntry kImeLanguageTable[21] = {
	{ 0x0000000000000001ULL, 1, 0 },
	{ 0x0000000000000002ULL, 1, 0 },
	{ 0x0000000000000004ULL, 1, 0 },
	{ 0x0000000000040000ULL, 1, 0 },
	{ 0x0000000000000008ULL, 1, 0 },
	{ 0x0000000000000010ULL, 1, 0 },
	{ 0x0000000000000020ULL, 1, 0 },
	{ 0x0000000000000040ULL, 1, 0 },
	{ 0x0000000000000080ULL, 1, 0 },
	{ 0x0000000000000100ULL, 1, 0 },
	{ 0x0000000000000200ULL, 1, 0 },
	{ 0x0000000000000400ULL, 1, 0 },
	{ 0x0000000000000800ULL, 1, 0 },
	{ 0x0000000000001000ULL, 1, 0 },
	{ 0x0000000000002000ULL, 3, 0 },
	{ 0x0000000000004000ULL, 1, 0 },
	{ 0x0000000000008000ULL, 1, 0 },
	{ 0x0000010000000000ULL, 2, 0 },
	{ 0x0000020000000000ULL, 1, 0 },
	{ 0x0000000000020000ULL, 1, 0 },
	{ 0x0000000000080000ULL, 1, 0 },
};

const int32_t kImeKeyboardOrder[20] = {
	0x00, 0x01, 0x04, 0x03, 0x05, 0x07, 0x0B, 0x0C, 0x0D, 0x0E,
	0x0F, 0x10, 0x11, 0x06, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
};

} /* namespace */

SystemLanguageModel::SystemLanguageModel()
	: m_language(-1)
{
}

SystemLanguageModel::~SystemLanguageModel()
{
}

int16_t SystemLanguageModel::GetImeIndex(int32_t language)
{
	int16_t index = 0;
	switch (language) {
	case 0:
		index = 14;
		break;
	case 1:
		index = 2;
		break;
	case 2:
		index = 5;
		break;
	case 3:
		index = 4;
		break;
	case 4:
		index = 1;
		break;
	case 5:
		index = 6;
		break;
	case 6:
		index = 7;
		break;
	case 7:
		index = 10;
		break;
	case 8:
		index = 11;
		break;
	case 9:
		index = 15;
		break;
	case 10:
		index = (getRegionCode() == 7) ? 18 : 17;
		break;
	case 11:
		index = 16;
		break;
	case 12:
		index = 12;
		break;
	case 13:
		index = 13;
		break;
	case 15:
		index = 8;
		break;
	case 16:
		index = 9;
		break;
	case 17:
		index = 19;
		break;
	case 18:
		index = 3;
		break;
	case 19:
		index = 20;
		break;
	default:
		break;
	}
	return index;
}

int32_t SystemLanguageModel::GetSystemLanguageIndex()
{
	int32_t found = 0;
	int32_t lang = getDefaultSystemLanguage();
	for (int32_t i = 0; i < 20; i++) {
		if (kSystemLanguageTable[i].language == lang) {
			found = i;
			break;
		}
	}
	int16_t imeIdx = GetImeIndex(lang);
	int32_t enabled = 0;
	sceImeConfigGet(kImeLanguageTable[imeIdx].imeLanguage, 1, &enabled);
	m_language = (enabled != 0) ? lang : -1;
	return found;
}

void SystemLanguageModel::SetLanguage(int32_t index)
{
	int32_t prev = m_language;
	int32_t lang = kSystemLanguageTable[index].language;
	if (lang == prev)
		return;

	setSystemLanguage(lang);
	SceShellUtil_040997D6(kSystemLanguageTable[index].locale);
	if (prev != -1) {
		int16_t prevIdx = GetImeIndex(prev);
		sceImeConfigSet(kImeLanguageTable[prevIdx].imeLanguage, 1, 0);
	}
	int16_t nextIdx = GetImeIndex(lang);
	sceImeConfigSet(kImeLanguageTable[nextIdx].imeLanguage, 1,
			kImeLanguageTable[nextIdx].value);
	m_language = lang;
}

int32_t SystemLanguageModel::GetCount()
{
	return 20;
}

Locale SystemLanguageModel::GetLocale(int32_t index)
{
	return static_cast<Locale>(kSystemLanguageTable[index].locale);
}

const wchar_t *SystemLanguageModel::GetLanguageString(int32_t index)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	return plugin->GetString(IDParam(kSystemLanguageTable[index].stringHash));
}

float SystemLanguageModel::GetHeight()
{
	return 410.0f;
}

void SystemLanguageModel::ApplyImeLanguage(int32_t index)
{
	sceImeConfigSet(0, 5, kImeKeyboardOrder[index]);
}

FirstBootPageBase::FirstBootPageBase(const char *name)
	: m_name(name)
{
}
