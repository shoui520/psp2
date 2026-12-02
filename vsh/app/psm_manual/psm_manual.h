/*
 * ScePsmManual (vs0:app/NPXS10081/eboot.bin) internal declarations.
 */
#ifndef PSM_MANUAL_H
#define PSM_MANUAL_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>

struct PsmCopyrightEntry {
	paf::string id;
	paf::wstring title;
	paf::wstring body;
};

class PsmCopyrightList {
public:
	void LoadFromAppInfo(paf::Plugin *plugin, paf::string path);
	void Load(paf::Plugin *plugin, const paf::string &mountPoint);
	void Clear();
	paf::wstring GetText(uint32_t index);

	paf::vector<PsmCopyrightEntry *> m_entries;
};

void psmManualSetParam(paf::Plugin::InitParam2 *param);
void psmManualInit(paf::Plugin *plugin);
void psmManualStart(paf::Plugin *plugin);
void psmManualStop(paf::Plugin *plugin);
void psmManualExit(paf::Plugin *plugin);
void psmManualOnLoadFinish(paf::Plugin *plugin);
void psmManualOnUnload(void *userdata);

#endif
