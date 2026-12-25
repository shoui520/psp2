/*
 * SceSettings psn_settings_plugin — Profile settings page
 * (0x8107ab0c..0x8107cd90 CEX).
 */
#include "psn_settings_internal.h"
#include <element_types.h>
#include <timer/timer.h>
#include <vsh/app/shell/shell_text_util.h>

/* 0x81281d50: PsnProfilePage */
class PsnProfilePage : public PsnFormPageBase {
public:
	PsnProfilePage();
	virtual ~PsnProfilePage();
	virtual void onPageInit(void);
	virtual SceInt32 onPreCreate(void);
	virtual void onBack(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, Element *elem);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual SceInt32 onSend(void);

	void updateDirtyFlags(void);
	void setupLanguageElement(Element *elem, SceUInt32 slotIndex);
	void setupImageButton(paf::ui::Widget *parent, SceUInt32 templateHash,
		const char *url, void (PsnProfilePage::*onClick)(void), SceUInt32 bgColor);
	void setupPanelImage(paf::ui::Widget *panelBg);
	void openAvatarSelect(void);
	void openPanelSelect(void);
	void startNextSaveStep(void);
	void onSaveStepComplete(SceInt32 result);
	SceInt32 onStepSaved(SceInt32 result) { return result; }
	void saveAvatar(PsnAsyncCallback *cb);
	void saveProfile(PsnAsyncCallback *cb);

	static void onAvatarSelected(SceInt32 avatarId, const char *url);
	static void onPanelSelected(SceInt32 panelId, const char *url, SceUInt32 color);

	paf::ui::Widget *m_avatarContainer;    /* +0x4c */
	paf::ui::Widget *m_panelContainer;     /* +0x50 */
	paf::ui::Widget *m_panelImageWidget;   /* +0x54 */
	SceInt32 m_avatarId;                   /* +0x58 */
	paf::string m_avatarUrl;               /* +0x5c */
	bool m_avatarDirty;                    /* +0x68 */
	SceInt32 m_panelId;                    /* +0x6c */
	SceUInt32 m_panelColor;                /* +0x70 */
	paf::string m_panelUrl;                /* +0x74 */
	paf::wstring m_aboutMe;                /* +0x80 */
	paf::wstring m_myLang1;                /* +0x8c */
	paf::wstring m_myLang2;                /* +0x98 */
	paf::wstring m_myLang3;                /* +0xa4 */
	bool m_profileDirty;                   /* +0xb0 */
};

namespace {

static PsnProfilePage *s_activeProfilePage = NULL;
static SceInt32 s_profileSaveStep = 0;

static const PsnInitStepFn kProfileInitSteps[2] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate,
};

struct ProfileFieldDesc {
	const char *elementId;
	const wchar_t *(*getter)(void);
	paf::wstring PsnProfilePage::*member;
};

static const ProfileFieldDesc kProfileFields[5] = {
	{ "online_id",    psnAccountManagerGetOnlineId,    NULL },
	{ "about_me",     psnAccountManagerGetAboutMe,     &PsnProfilePage::m_aboutMe },
	{ "my_language1", psnAccountManagerGetMyLanguage1, &PsnProfilePage::m_myLang1 },
	{ "my_language2", psnAccountManagerGetMyLanguage2, &PsnProfilePage::m_myLang2 },
	{ "my_language3", psnAccountManagerGetMyLanguage3, &PsnProfilePage::m_myLang3 },
};

static inline const ProfileFieldDesc *findProfileField(const char *elementId)
{
	for (SceUInt32 i = 0; i < 5; ++i) {
		if (sce_paf_strcmp(elementId, kProfileFields[i].elementId) == 0)
			return &kProfileFields[i];
	}
	return NULL;
}

struct ProfileSaveStepDesc {
	void (PsnProfilePage::*saveFn)(PsnAsyncCallback *cb);
	bool PsnProfilePage::*dirtyFlag;
	SceInt32 (PsnProfilePage::*doneFn)(SceInt32 result);
};

static const ProfileSaveStepDesc kProfileSaveSteps[2] = {
	{ &PsnProfilePage::saveAvatar,  &PsnProfilePage::m_avatarDirty,
	  &PsnProfilePage::onStepSaved },
	{ &PsnProfilePage::saveProfile, &PsnProfilePage::m_profileDirty,
	  &PsnProfilePage::onStepSaved },
};

class ProfileSaveCallback : public PsnAsyncCallback {
public:
	explicit ProfileSaveCallback(PsnProfilePage *page) : m_page(page) {}
	virtual ~ProfileSaveCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		m_page->onSaveStepComplete(result);
	}
	PsnProfilePage *m_page;
};

class ProfileButtonClickListener : public paf::ui::EventListener {
public:
	ProfileButtonClickListener(PsnProfilePage *page, void (PsnProfilePage::*fn)(void))
		: m_page(page), m_fn(fn) {}
	virtual ~ProfileButtonClickListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *, paf::ui::Event *)
	{
		if (m_fn != NULL)
			(m_page->*m_fn)();
		return 0;
	}
	PsnProfilePage *m_page;
	void (PsnProfilePage::*m_fn)(void);
};

class ProfileImageReadyListener : public paf::ui::EventListener {
public:
	explicit ProfileImageReadyListener(PsnProfilePage *page) : m_page(page) {}
	virtual ~ProfileImageReadyListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *handler, paf::ui::Event *)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
		w->Show(0xff, NULL, NULL, 0.0f);
		paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		w->SetColor(white, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Widget *shadow = w->m_parent->FindChild(paf::IDParam(0x72F31833u), 0);
		if (shadow != NULL)
			shadow->Show(0xff, NULL, NULL, 0.0f);
		return 0;
	}
	PsnProfilePage *m_page;
};

class ProfilePanelImageReadyListener : public paf::ui::EventListener {
public:
	virtual ~ProfilePanelImageReadyListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *handler, paf::ui::Event *)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
		paf::Timer *timer = new paf::Timer(100.0f, 0, 0, -1, NULL);
		w->Show(0xff, timer, NULL, 0.0f);
		return 0;
	}
};

} /* anonymous namespace */

PsnProfilePage::PsnProfilePage()
	: m_avatarDirty(false),
	  m_profileDirty(false)
{
	s_activeProfilePage = this;
}

PsnProfilePage::~PsnProfilePage()
{
	s_activeProfilePage = NULL;
}

void PsnProfilePage::onPageInit(void)
{
	initSteps(kProfileInitSteps, 2);
}

SceInt32 PsnProfilePage::onPreCreate(void)
{
	for (SceUInt32 i = 0; i < 5; ++i) {
		if (kProfileFields[i].member != NULL) {
			this->*kProfileFields[i].member = kProfileFields[i].getter();
		}
	}
	m_avatarId = psnAccountManagerGetAvatarId();
	m_avatarUrl = psnAccountManagerGetAvatarUrl();
	m_panelId = psnAccountManagerGetPanelId();
	m_panelColor = psnAccountManagerGetPanelColor();
	m_panelUrl = psnAccountManagerGetPanelUrl();
	psnReloadPage();
	return 0;
}

void PsnProfilePage::updateDirtyFlags(void)
{
	m_avatarDirty = (m_avatarId != psnAccountManagerGetAvatarId());
	bool dirty = false;
	if (!(m_myLang1 == psnAccountManagerGetMyLanguage1()) ||
	    !(m_myLang2 == psnAccountManagerGetMyLanguage2()) ||
	    !(m_myLang3 == psnAccountManagerGetMyLanguage3()) ||
	    !(m_aboutMe == psnAccountManagerGetAboutMe()) ||
	    m_panelId != psnAccountManagerGetPanelId()) {
		dirty = true;
	}
	m_profileDirty = dirty;
}

void PsnProfilePage::onBack(void)
{
	updateDirtyFlags();
	UIManager::reloadElement("preview", true);
	UIManager::reloadElement("avatar", true);
	UIManager::reloadElement("panel", true);
	if (m_profileDirty || m_avatarDirty)
		enableSendButton();
	else
		disableSendButton();
}

void PsnProfilePage::onPageClose(void)
{
	psnAccountManagerCancelRequest();
}

SceInt32 PsnProfilePage::onCheckVisible(const char *, bool *visible)
{
	*visible = isInitialized();
	return 0;
}

void PsnProfilePage::setupLanguageElement(Element *elem, SceUInt32 slotIndex)
{
	wchar_t number[2];
	sce_paf_swprintf(number, 2, L"%d", slotIndex);
	EncodedText title(shellFormatText(g_psnPlugin->GetString(paf::IDParam(0x4CD46A36u)), number));
	SceAppSettings_5FD4997E(elem, "title", title.utf8());

	static_cast<ListElement *>(elem)->m_items.clear();
	SceAppSettings_736A13B1(elem, EncodedText(psnAccountManagerGetDefaultLanguage()).utf8());

	paf::wstring currentVal;
	paf::wstring other1;
	paf::wstring other2;
	switch (slotIndex) {
	case 1:
		currentVal = m_myLang1;
		other1 = m_myLang2;
		other2 = m_myLang3;
		break;
	case 2:
		currentVal = m_myLang2;
		other1 = m_myLang1;
		other2 = m_myLang3;
		break;
	case 3:
		currentVal = m_myLang3;
		other1 = m_myLang1;
		other2 = m_myLang2;
		break;
	default:
		break;
	}

	if (slotIndex >= 3 && m_myLang2 == psnAccountManagerGetDefaultLanguage())
		return;

	const SceInt32 languageIds[24] = {
		-1, 14, 4, 1, 18, 3, 20, 2, 22, 5, 6, 15,
		16, 7, 17, 8, 12, 13, 19, 21, 0, 9, 11, 10
	};
	/* the first is no language, which only the last one set may be put back to */
	SceUInt32 i = 0;
	if (slotIndex == 1 ||
	    (slotIndex == 2 && !(m_myLang3 == psnAccountManagerGetDefaultLanguage())))
		i = 1;
	for (; i < 24; ++i) {
		const wchar_t *langName = psnAccountManagerGetLanguageName(languageIds[i]);
		if (i != 0 && (other1 == langName || other2 == langName))
			continue;
		ListItemElement *item = new ListItemElement(true);
		EncodedText name(langName);
		SceAppSettings_5FD4997E(item, "title", name.utf8());
		SceAppSettings_5FD4997E(item, "value", name.utf8());
		static_cast<ListElement *>(elem)->addChild(item);
		if (currentVal == langName)
			SceAppSettings_736A13B1(elem, name.utf8());
	}
}

SceInt32 PsnProfilePage::onGetValue(const char *elementId, Element *elem)
{
	if (sce_paf_strcmp(elementId, "my_language1") == 0) {
		setupLanguageElement(elem, 1);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "my_language2") == 0) {
		setupLanguageElement(elem, 2);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "my_language3") == 0) {
		setupLanguageElement(elem, 3);
		return 0;
	}
	const ProfileFieldDesc *field = findProfileField(elementId);
	if (field != NULL && sce_paf_strcmp(elementId, field->elementId) == 0) {
		EncodedText text;
		if (field->member != NULL)
			text.set(this->*field->member);
		else if (field->getter != NULL)
			text.set(field->getter());
		SceAppSettings_736A13B1(elem, text.utf8());
	}
	return 0;
}

void PsnProfilePage::setupImageButton(paf::ui::Widget *parent, SceUInt32 templateHash,
	const char *url, void (PsnProfilePage::*onClick)(void), SceUInt32 bgColor)
{
	paf::ui::Widget *image = parent->FindChild(paf::IDParam(0x0E762927u), 0); /* image */
	if (image == NULL) {
		if (g_psnPlugin->TemplateOpen(parent, paf::IDParam(templateHash),
					      paf::Plugin::TemplateOpenParam()) != 0)
			return;
		image = parent->FindChild(paf::IDParam(0x0E762927u), 0);
		if (image == NULL)
			return;
	}
	if (url != NULL && url[0] != '\0') {
		paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
		PsnImageOption opt;
		if (psnImageCacheGetHandle(g_psnImageCache)->CreateCache(url, img, &opt, NULL, NULL) == 0)
			image->SetDrawObjMaskBit(&img, 0, 0);
		image->Hide(0xff, NULL, NULL, 0.0f);
		image->AddEventListener(0x00100005, new ProfileImageReadyListener(this), true);
		paf::ui::Widget *shadow = parent->FindChild(paf::IDParam(0x72F31833u), 0); /* image_shadow */
		if (shadow != NULL)
			shadow->Hide(0xff, NULL, NULL, 0.0f);
	} else {
		image->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}

	paf::ui::Widget *bg = parent->FindChild(paf::IDParam(0x80F87C88u), 0); /* bg */
	if (bg != NULL)
		bg->SetColor(psnUnpackColor(bgColor));

	paf::ui::Widget *btn = parent->FindChild(paf::IDParam(0x7B7FCC78u), 0); /* button */
	if (btn != NULL) {
		btn->AddEventListener(0x10000008, new ProfileButtonClickListener(this, onClick), true);
		psnSetButtonSound(btn, 0x20413274u); /* _common_sound_button_enter */
	}
}

void PsnProfilePage::setupPanelImage(paf::ui::Widget *panelBg)
{
	const char *url = m_panelUrl.c_str();
	if (url == NULL || url[0] == '\0')
		return;
	m_panelImageWidget = panelBg->FindChild(paf::IDParam(0xC50166A4u), 0); /* panel_image */
	if (m_panelImageWidget == NULL) {
		if (g_psnPlugin->TemplateOpen(panelBg, paf::IDParam(0x24AA56D2u), /* template_top_panel */
					      paf::Plugin::TemplateOpenParam()) != 0)
			return;
		m_panelImageWidget = panelBg->FindChild(paf::IDParam(0xC50166A4u), 0);
		if (m_panelImageWidget == NULL)
			return;
	}

	paf::intrusive_ptr<paf::graph::Surface> tex;
	tex = g_psnPlugin->GetTexture(paf::IDParam(0xBDB13951u));
	m_panelImageWidget->SetTexture(tex, 0, 1);

	paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
	PsnImageOption opt;
	if (psnImageCacheGetHandle(g_psnImageCache)->CreateCache(url, img, &opt, NULL, NULL) != 0)
		return;
	m_panelImageWidget->SetDrawObjMaskBit(&img, 0, 0);
	m_panelImageWidget->Hide(0xff, NULL, NULL, 0.0f);
	m_panelImageWidget->AddEventListener(0x00100005, new ProfilePanelImageReadyListener(), true);
}

SceInt32 PsnProfilePage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	setupFormWidget(elementId, w);
	if (sce_paf_strcmp(elementId, "preview") == 0) {
		paf::ui::Box *box = static_cast<paf::ui::Box *>(w);
		paf::ui::Box::LayoutVars vars = box->m_layout_vars;
		vars.top_margin = -26.0f;
		vars.bottom_margin = 26.0f;
		box->SetLayoutVars(vars);

		paf::ui::Box *top = static_cast<paf::ui::Box *>(
			w->FindChild(paf::IDParam(0xAF2C7B4Cu), 0)); /* top */
		bool created = false;
		if (top == NULL) {
			if (g_psnPlugin->TemplateOpen(w, paf::IDParam(0x6C8583D5u), /* template_top */
						      paf::Plugin::TemplateOpenParam()) == 0)
				top = static_cast<paf::ui::Box *>(w->FindChild(paf::IDParam(0xAF2C7B4Cu), 0));
			created = true;
		}
		if (top == NULL)
			return 0;

		paf::ui::Box::LayoutVars topVars = top->m_layout_vars;
		topVars.top_margin = 14.0f;
		topVars.bottom_margin = 14.0f;
		top->SetLayoutVars(topVars);

		paf::cache::CacheManager *cacheMgr = psnImageCacheGetHandle(g_psnImageCache);
		paf::ui::Widget *avatar = top->FindChild(paf::IDParam(0x82B06710u), 0); /* avatar_image */
		if (created)
			avatar->SetTexture(g_psnPlugin->GetTexture(paf::IDParam(0xAA3E58D1u)));
		top->AddToExclusiveList(avatar);
		const char *url = m_avatarUrl.c_str();
		if (url != NULL) {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
			PsnImageOption opt;
			if (cacheMgr->CreateCache(url, img, &opt, NULL, NULL) == 0)
				avatar->SetDrawObjMaskBit(&img, 0, 0);
		}

		paf::ui::Widget *plusIcon = top->FindChild(paf::IDParam(0x80B51B46u), 0); /* plus_icon */
		if (plusIcon != NULL) {
			if (psnAccountManagerIsAutoUpdateAvailable())
				plusIcon->Show(0xff, NULL, NULL, 0.0f);
			else
				plusIcon->Hide(0xff, NULL, NULL, 0.0f);
		}

		paf::ui::Widget *title = top->FindChild(paf::IDParam(0x3C6DE1B7u), 0); /* title */
		title->SetString(psnAccountManagerGetOnlineId());

		paf::ui::Widget *info = top->FindChild(paf::IDParam(0x59BD0A3Fu), 0); /* info */
		paf::wstring infoText;
		infoText += psnAccountManagerGetMasterSigninId();
		infoText += L"\n";
		infoText += g_psnPlugin->GetString(paf::IDParam(0xE38C991Eu)); /* msg_signed_in */
		info->SetString(infoText);

		paf::ui::Widget *panelBg = top->FindChild(paf::IDParam(0xD6626B48u), 0); /* panel_bg */
		top->AddToExclusiveList(panelBg);
		panelBg->SetColor(psnUnpackColor(m_panelColor));
		setupPanelImage(panelBg);
	} else if (sce_paf_strcmp(elementId, "avatar") == 0) {
		w->FindChild(paf::IDParam(0x4C5DFE96u), 0)->Hide(0xff, NULL, NULL, 0.0f); /* menuitem_value */
		paf::ui::Widget *title = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0); /* menuitem_title */
		paf::math::v4 pos = title->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(-10.0f);
		title->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		setupImageButton(w, 0x5D8A730Du, /* template_avatar_button */
			m_avatarUrl.c_str(), &PsnProfilePage::openAvatarSelect, 0);
	} else if (sce_paf_strcmp(elementId, "panel") == 0) {
		w->FindChild(paf::IDParam(0x4C5DFE96u), 0)->Hide(0xff, NULL, NULL, 0.0f); /* menuitem_value */
		paf::ui::Widget *title = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0); /* menuitem_title */
		paf::math::v4 pos = title->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(-8.0f);
		title->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		setupImageButton(w, 0x2F779B0Bu, /* template_panel_button */
			m_panelUrl.c_str(), &PsnProfilePage::openPanelSelect, m_panelColor);
	}
	return 0;
}

SceInt32 PsnProfilePage::onPress(const char *elementId, const char *value, paf::ui::Widget *w)
{
	const ProfileFieldDesc *field = findProfileField(elementId);
	if (field != NULL && field->member != NULL)
		this->*field->member = EncodedText(value).utf16();

	if (sce_paf_strncmp(elementId, "my_language", 11) == 0) {
		if (m_myLang1 == m_myLang2) {
			m_myLang2 = m_myLang3;
			m_myLang3 = psnAccountManagerGetDefaultLanguage();
		}
		if (m_myLang1 == m_myLang3)
			m_myLang3 = psnAccountManagerGetDefaultLanguage();
		if (m_myLang2 == m_myLang3)
			m_myLang3 = psnAccountManagerGetDefaultLanguage();

		UIManager::reloadElement("my_language1", false);
		UIManager::reloadElement("my_language2", false);
		UIManager::reloadElement("my_language3", false);
		updateDirtyFlags();
	} else if (sce_paf_strcmp(elementId, "avatar") == 0 ||
	           sce_paf_strcmp(elementId, "about_me") == 0) {
		updateDirtyFlags();
	}

	if (m_profileDirty || m_avatarDirty)
		enableSendButton();
	else
		disableSendButton();

	return pressFormButton(elementId);
}

void PsnProfilePage::startNextSaveStep(void)
{
	while (s_profileSaveStep < 2) {
		if (this->*kProfileSaveSteps[s_profileSaveStep].dirtyFlag) {
			(this->*kProfileSaveSteps[s_profileSaveStep].saveFn)(new ProfileSaveCallback(this));
			return;
		}
		++s_profileSaveStep;
	}
	onSendComplete(0, false);
}

inline void PsnProfilePage::onSaveStepComplete(SceInt32 result)
{
	const ProfileSaveStepDesc &step = kProfileSaveSteps[s_profileSaveStep];
	if (step.doneFn != NULL)
		result = (this->*step.doneFn)(result);
	if (result != 0) {
		onSendComplete(result, false);
		return;
	}
	this->*step.dirtyFlag = false;
	++s_profileSaveStep;
	startNextSaveStep();
}

SceInt32 PsnProfilePage::onSend(void)
{
	psnOpenBusyDialog();
	s_profileSaveStep = 0;
	startNextSaveStep();
	return 0;
}

void PsnProfilePage::openAvatarSelect(void)
{
	psnSetAvatarSelectCallback(&PsnProfilePage::onAvatarSelected);
	openSubPage("psn_settings_avatar.xml", NULL);
}

void PsnProfilePage::openPanelSelect(void)
{
	psnSetPanelSelectCallback(&PsnProfilePage::onPanelSelected);
	openSubPage("psn_settings.xml", "select_panel");
}

void PsnProfilePage::saveAvatar(PsnAsyncCallback *cb)
{
	psnAccountManagerSetAvatar(m_avatarId, m_avatarUrl.c_str(), cb);
}

void PsnProfilePage::saveProfile(PsnAsyncCallback *cb)
{
	paf::wstring langs[3] = { paf::wstring(), paf::wstring(), paf::wstring() };
	const paf::wstring *langPtr = NULL;
	const paf::wstring *aboutPtr = NULL;
	const SceInt32 *avatarPtr = NULL;
	const SceInt32 *panelPtr = NULL;

	if (!(m_myLang1 == psnAccountManagerGetMyLanguage1()) ||
	    !(m_myLang2 == psnAccountManagerGetMyLanguage2()) ||
	    !(m_myLang3 == psnAccountManagerGetMyLanguage3())) {
		langs[0] = m_myLang1;
		langs[1] = m_myLang2;
		langs[2] = m_myLang3;
		langPtr = langs;
	}
	if (!(m_aboutMe == psnAccountManagerGetAboutMe()))
		aboutPtr = &m_aboutMe;
	if (m_avatarId != psnAccountManagerGetAvatarId())
		avatarPtr = &m_avatarId;
	if (m_panelId != psnAccountManagerGetPanelId())
		panelPtr = &m_panelId;

	psnAccountManagerSetProfilePanel(langPtr, aboutPtr, avatarPtr, panelPtr, cb);
}

void PsnProfilePage::onAvatarSelected(SceInt32 avatarId, const char *url)
{
	if (s_activeProfilePage != NULL) {
		s_activeProfilePage->m_avatarId = avatarId;
		s_activeProfilePage->m_avatarUrl = url;
	}
}

void PsnProfilePage::onPanelSelected(SceInt32 panelId, const char *url, SceUInt32 color)
{
	if (s_activeProfilePage != NULL) {
		s_activeProfilePage->m_panelId = panelId;
		s_activeProfilePage->m_panelUrl = url;
		s_activeProfilePage->m_panelColor = color;
	}
}

PsnPageHandlerBase *psnCreateProfilePage(void)
{
	return new PsnProfilePage();
}
