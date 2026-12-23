/*
 * SceSettings psn_settings_plugin — PsnSubaccountPage (0x81082354..0x81082530 CEX).
 */
#include "psn_settings_internal.h"
#include <generic_page/element_types.h>
#include <common/encoded_string.h>

namespace {

class PsnSubaccountPage : public PsnPageHandlerBase {
public:
	PsnSubaccountPage();
	virtual ~PsnSubaccountPage() {}

	void addSubaccountElement(SceInt32 index);
	virtual void onPageResume(void);
	virtual SceInt32 onPress(const char *elementId, const char *, paf::ui::Widget *);
};

PsnSubaccountPage::PsnSubaccountPage() : PsnPageHandlerBase() {}

void PsnSubaccountPage::addSubaccountElement(SceInt32 index)
{
	LinkButtonElement *elem = new LinkButtonElement(true);
	char idBuf[256];
	sce_paf_snprintf(idBuf, 0xFFu, "%s_%d\n", "change_subaccount", index);
	SceAppSettings_5FD4997E(elem, "id", idBuf);

	const wchar_t *signinId = psnAccountManagerGetSubaccountSigninId(index);
	paf::common::EncodedString enc;
	ScePafMisc_DCBA2BD4(&enc, signinId, 2);
	SceAppSettings_5FD4997E(elem, "title", ScePafMisc_A7C6AF5C(&enc));
	SceAppSettings_5FD4997E(elem, "file", "psn_settings_change_subaccount.xml");
	UIManager::addElement(NULL, elem);
	ScePafMisc_B45A7521(&enc);
}

void PsnSubaccountPage::onPageResume(void)
{
	for (SceInt32 i = 0; i < psnAccountManagerGetSubaccountCount(); ++i)
		addSubaccountElement(i);
}

SceInt32 PsnSubaccountPage::onPress(const char *elementId, const char *, paf::ui::Widget *)
{
	if (sce_paf_strncmp(elementId, "change_subaccount", 17) == 0) {
		paf::string s(elementId);
		SceSize pos = s.find_last_of("_");
		if (pos != paf::string::npos) {
			paf::string num = s.substr(pos + 1, paf::string::npos);
			psnSetChangeSubaccountTarget(sce_paf_atoi(num.c_str()));
		}
	}
	return 0;
}

} /* anonymous namespace */

PsnPageHandlerBase *psnCreateSubaccountPage(void)
{
	return new PsnSubaccountPage();
}
