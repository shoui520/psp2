#include "ime_unit_pool.h"
#include "ime_framework.h"
#include "../unit/osk_common.h"
#include <framework.h>

namespace {

static const SceUInt64 s_supportedLanguageMasks[21] = {
	SCE_IME_LANGUAGE_DANISH,
	SCE_IME_LANGUAGE_GERMAN,
	SCE_IME_LANGUAGE_ENGLISH_GB,
	SCE_IME_LANGUAGE_ENGLISH_US,
	SCE_IME_LANGUAGE_SPANISH,
	SCE_IME_LANGUAGE_FRENCH,
	SCE_IME_LANGUAGE_ITALIAN,
	SCE_IME_LANGUAGE_DUTCH,
	SCE_IME_LANGUAGE_NORWEGIAN,
	SCE_IME_LANGUAGE_POLISH,
	SCE_IME_LANGUAGE_PORTUGUESE_BR,
	SCE_IME_LANGUAGE_PORTUGUESE_PT,
	SCE_IME_LANGUAGE_RUSSIAN,
	SCE_IME_LANGUAGE_FINNISH,
	SCE_IME_LANGUAGE_SWEDISH,
	SCE_IME_LANGUAGE_TURKISH,
	SCE_IME_LANGUAGE_JAPANESE,
	SCE_IME_LANGUAGE_KOREAN,
	SCE_IME_LANGUAGE_SIMPLIFIED_CHINESE,
	0x10000000000ULL,
	0x20000000000ULL,
};

} // namespace

ImeUnitPool::~ImeUnitPool()
{
	for (paf::vector<ImeUnit *>::iterator it = m_units.begin(); it != m_units.end(); ++it) {
		ImeUnit *unit = *it;
		unit->SetVisibleFlag(false);
		delete unit;
	}
}

ImeUnit *ImeUnitPool::CreateUnit(const ImeLanguageDescriptor &lang)
{
	ImeUnitUi *ui = NULL;

	if (lang.GetInputMethod() == 1) {
		ui = new (ImeGetHeap()) OskJapaneseMobileUi();
	} else {
		switch (lang.GetLanguageId()) {
		case 0:
			switch (lang.GetInputMethod()) {
			case 2:
			case 3:
			case 6:
			case 8:
				ui = new (ImeGetHeap()) OskSymbolUi();
				break;
			case 7:
				ui = new (ImeGetHeap()) OskHidUi();
				break;
			default:
				return NULL;
			}
			break;
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
		case 9:
		case 10:
		case 11:
		case 12:
		case 13:
		case 18:
		case 19:
		case 20:
			ui = new (ImeGetHeap()) OskLatinUi();
			break;
		case 14:
			ui = new (ImeGetHeap()) OskJapaneseQwertyUi();
			break;
		case 15:
			ui = new (ImeGetHeap()) OskKoreanUi();
			break;
		case 16:
		case 41:
		case 42:
			ui = new (ImeGetHeap()) OskChineseUi();
			break;
		default:
			return NULL;
		}
	}

	ImeUnit *unit = new (ImeGetHeap()) ImeUnit(ui);
	unit->m_ui->m_framework = m_framework;
	unit->m_ui->m_lang = lang;
	paf::ui::Widget *root = new (ImeGetHeap()) paf::ui::Widget(m_scene, NULL);
	unit->SetRoot(root);
	m_units.push_back(unit);
	return unit;
}

ImeUnit *ImeUnitPool::GetOrCreateUnit(const ImeLanguageDescriptor &lang)
{
	if (lang.value == 0)
		return NULL;

	paf::vector<ImeUnit *>::iterator end = m_units.end();
	for (paf::vector<ImeUnit *>::iterator it = m_units.begin(); it != end; ++it) {
		if ((*it)->m_ui->m_lang.value == lang.value)
			return *it;
	}
	return CreateUnit(lang);
}

void ImeUnitPool::DeactivateAllExcept(ImeUnit *keep)
{
	for (paf::vector<ImeUnit *>::iterator it = m_units.begin(); it != m_units.end(); ++it) {
		if (*it != keep)
			(*it)->SetVisibleFlag(false);
	}
}

void ImeUnitPool::EnsureMemoryAndShow(ImeUnit *unit)
{
	int totalMem = 0;
	for (paf::vector<ImeUnit *>::iterator it = m_units.begin(); it != m_units.end(); ++it) {
		if ((*it)->m_visible)
			totalMem += (*it)->m_ui->GetRequiredMemory();
	}

	if (static_cast<unsigned int>(totalMem + unit->m_ui->GetRequiredMemory()) > 0x9000u)
		DeactivateAllExcept(unit);

	unit->SetVisibleFlag(true);
}

void ImeUnitPool::ActivateUnit(ImeUnit *unit)
{
	if (!unit->m_visible)
		EnsureMemoryAndShow(unit);
	else if (unit->m_ui->GetUnitClass() != 0)
		unit->RefreshFocus();
}

void ImeUnitPool::AttachScene(paf::ui::Widget *scene)
{
	m_scene = scene;
	for (paf::vector<ImeUnit *>::iterator it = m_units.begin(); it != m_units.end(); ++it) {
		ImeUnit *unit = *it;
		unit->SetRoot(new (ImeGetHeap()) paf::ui::Widget(m_scene, NULL));
	}
}

void ImeUnitPool::DeactivateAll()
{
	for (paf::vector<ImeUnit *>::iterator it = m_units.begin(); it != m_units.end(); ++it)
		(*it)->BindCandidateEvents(false);
}

void ImeUnitPool::BuildSupportedUnits(SceUInt64 languages, SceUInt32 languagesForced,
				      SceUInt32 type, ImeConfigInterface *config)
{
	m_availLangs.clear();

	switch (type) {
	case 2:
	case 3:
	case 256:
	case 259:
	case 260:
	case 261: {
		ImeLanguageDescriptor desc = ImeLanguageDescriptor::Build(languages, type, 0);
		m_availLangs.push_back(desc);
		return;
	}
	default:
		break;
	}

	if (languages == 0) {
		for (int i = 0; i < 21; ++i)
			languages |= s_supportedLanguageMasks[i];
	}

	if (languages & 0x10000ULL) {
		SceUInt64 extraMask = (languagesForced != 0) ? 0x10000000000ULL : 0x30000000000ULL;
		languages = (languages & ~0x10000ULL) | extraMask;
	}

	for (int i = 0; i < 21; ++i) {
		SceUInt64 mask = s_supportedLanguageMasks[i];
		if ((mask & languages) == 0)
			continue;
		int enabledMask = 0;
		config->GetValue(mask, 1, &enabledMask);
		if (enabledMask != 0) {
			SceUInt32 subMode = 1;
			for (int bit = 0; bit < 8; ++bit, subMode *= 2) {
				if ((enabledMask & subMode) != 0) {
					ImeLanguageDescriptor desc =
						ImeLanguageDescriptor::Build(mask, type, subMode);
					m_availLangs.push_back(desc);
				}
			}
		} else if (languagesForced != 0) {
			SceUInt32 sub = (mask == 0x10000000000ULL) ? 2 : 1;
			ImeLanguageDescriptor desc = ImeLanguageDescriptor::Build(mask, type, sub);
			m_availLangs.push_back(desc);
		}
	}

	if (m_availLangs.size() == 0) {
		for (int i = 0; i < 21; ++i) {
			SceUInt64 mask = s_supportedLanguageMasks[i];
			if ((languages & mask) != 0) {
				SceUInt32 sub = (mask == 0x10000000000ULL) ? 2 : 1;
				ImeLanguageDescriptor desc =
					ImeLanguageDescriptor::Build(mask, type, sub);
				m_availLangs.push_back(desc);
			}
		}
	}

	if (type == 1) {
		bool removedZh = false;
		for (paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
		     it != m_availLangs.end();) {
			if (it->GetLanguageId() == 41 || it->GetLanguageId() == 42) {
				it = m_availLangs.erase(it);
				removedZh = true;
			} else {
				++it;
			}
		}
		if (removedZh) {
			ImeLanguageDescriptor desc =
				ImeLanguageDescriptor::Build(0x10000ULL, type, 1);
			m_availLangs.push_back(desc);
		}
	}

	if (m_availLangs.size() == 0) {
		ImeLanguageDescriptor fallback =
			ImeLanguageDescriptor::Build(SCE_IME_LANGUAGE_ENGLISH_US, type, 1);
		m_availLangs.push_back(fallback);
	}
}

int ImeUnitPool::GetUnitCount() const
{
	return static_cast<int>(m_availLangs.size());
}

const ImeLanguageDescriptor &ImeUnitPool::ResolveLanguage(
	const ImeLanguageDescriptor &requested)
{
	for (paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
	     it != m_availLangs.end(); ++it) {
		if (it->value == requested.value)
			return *it;
	}

	uint32_t targetId = requested.GetLanguageId();
	if (targetId == 0) {
		switch (paf::Framework::Instance()->GetLocale()) {
		case 0: targetId = 14; break;
		case 1: targetId = 3; break;
		case 2: targetId = 5; break;
		case 3: targetId = 4; break;
		case 4: targetId = 2; break;
		case 5: targetId = 6; break;
		case 6: targetId = 7; break;
		case 7: targetId = 10; break;
		case 8: targetId = 11; break;
		case 9: targetId = 15; break;
		case 10: targetId = 41; break;
		case 11: targetId = 16; break;
		case 12: targetId = 12; break;
		case 13: targetId = 13; break;
		case 14: targetId = 1; break;
		case 15: targetId = 8; break;
		case 16: targetId = 9; break;
		case 17: targetId = 18; break;
		case 18: targetId = 19; break;
		case 19: targetId = 20; break;
		default: break;
		}
	}

	uint32_t subMode = requested.GetSubMode();
	for (paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
	     it != m_availLangs.end(); ++it) {
		if (it->GetLanguageId() == targetId && it->GetSubMode() == subMode)
			return *it;
	}

	for (paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
	     it != m_availLangs.end(); ++it) {
		if (it->GetLanguageId() == targetId)
			return *it;
	}

	for (paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
	     it != m_availLangs.end(); ++it) {
		if ((it->GetLanguageId() == 17 && (targetId == 41 || targetId == 42)) ||
		    (targetId == 17 &&
		     (it->GetLanguageId() == 41 || it->GetLanguageId() == 42)))
			return *it;
	}

	for (paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
	     it != m_availLangs.end(); ++it) {
		uint32_t candId = it->GetLanguageId();
		if (candId == 3 || candId == 19)
			return *it;
	}

	return m_availLangs.front();
}

bool ImeUnitPool::HasJapaneseUnit() const
{
	for (paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
	     it != m_availLangs.end(); ++it) {
		if (it->GetLanguageId() == 14)
			return true;
	}
	return false;
}

void ImeUnitPool::SwitchToLanguage(ImeUnitPair *pair, const ImeLanguageDescriptor &target)
{
	ImeLanguageDescriptor prevDesc(0);
	ImeLanguageDescriptor nextDesc(0);
	int index = 0;

	paf::list<ImeLanguageDescriptor>::iterator it = m_availLangs.begin();
	for (; it != m_availLangs.end(); ++it) {
		if (target.value == it->value)
			break;
		++index;
	}
	if (it != m_availLangs.end()) {
		if (it != m_availLangs.begin()) {
			--it;
			prevDesc = *it;
			++it;
		}
		++it;
		if (it != m_availLangs.end())
			nextDesc = *it;
	}

	pair->primary = GetOrCreateUnit(prevDesc);
	pair->secondary = GetOrCreateUnit(nextDesc);
	pair->activeIndex = index;
}
