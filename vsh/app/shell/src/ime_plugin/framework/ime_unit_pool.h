#ifndef IME_PLUGIN_FRAMEWORK_IME_UNIT_POOL_H
#define IME_PLUGIN_FRAMEWORK_IME_UNIT_POOL_H

#include <stdint.h>
#include <std/list>
#include <std/vector>
#include <widget/core/widget.h>
#include "ime_unit.h"

class ImeFramework;
class ImeConfigInterface;

struct ImeUnitPair {
	ImeUnit *primary;
	ImeUnit *secondary;
	int activeIndex;
};

class ImeUnitPool {
public:
	ImeUnitPool(paf::ui::Widget *scene, ImeFramework *framework)
		: m_scene(scene), m_framework(framework)
	{
	}
	virtual ~ImeUnitPool();

	ImeUnit *CreateUnit(const ImeLanguageDescriptor &lang);
	ImeUnit *GetOrCreateUnit(const ImeLanguageDescriptor &lang);
	void DeactivateAllExcept(ImeUnit *keep);
	void EnsureMemoryAndShow(ImeUnit *unit);
	void ActivateUnit(ImeUnit *unit);
	void AttachScene(paf::ui::Widget *scene);
	void DeactivateAll();
	void BuildSupportedUnits(SceUInt64 languages, SceUInt32 languagesForced, SceUInt32 type,
				 ImeConfigInterface *config);
	int GetUnitCount() const;
	const ImeLanguageDescriptor &ResolveLanguage(const ImeLanguageDescriptor &requested);
	bool HasJapaneseUnit() const;
	void SwitchToLanguage(ImeUnitPair *pair, const ImeLanguageDescriptor &target);

	paf::ui::Widget *m_scene;
	ImeFramework *m_framework;
	paf::vector<ImeUnit *> m_units;
	paf::list<ImeLanguageDescriptor> m_availLangs;
};

#endif
