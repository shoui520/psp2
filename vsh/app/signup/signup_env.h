#pragma once

#include <stdint.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <plugin.h>
#include <std/string>
#include <widget/core/widget.h>

void SignupEnvInit();
void SignupEnvTerm();
void SignupDialogsTerm();
void SignupDialogsClose();
void SignupSetLocale(int32_t locale);
int32_t SignupGetOrigLocale();
const wchar_t *SignupGetString(const paf::IDParam &id);
paf::intrusive_ptr<paf::graph::Surface> SignupGetTexture(const paf::IDParam &id);
paf::ui::Widget *SignupPageOpen(const paf::IDParam &id, paf::Plugin::PageOpenParam *param);
paf::ui::Widget *SignupPageOpen(const paf::IDParam &id);
void SignupPageClose(const paf::IDParam &id);
void SignupPageCloseAll();
int32_t SignupTemplateOpen(paf::ui::Widget *parent, const paf::IDParam &id,
			   const paf::Plugin::TemplateOpenParam &param);
paf::ui::Widget *SignupCreateWidget(paf::ui::Widget *parent, const char *type,
				    const paf::IDParam &id, const paf::IDParam &style);

int32_t SignupFocusSearchCallback(paf::ui::Focuser *focuser, paf::ui::Widget *widget,
				 void *data, void *move);

class SignupTitleView {
public:
	SignupTitleView();
	virtual ~SignupTitleView();

	void OpenBase(paf::ui::Widget *parent);
	void UpdateTitle();
	void Init(paf::ui::Widget *parent, const paf::IDParam &titleId, bool showLogo);
	void InitWithStyle(paf::ui::Widget *parent, int32_t styleIndex);
	void InitWithTitleAndStyle(paf::ui::Widget *parent, const paf::IDParam &titleId,
				   int32_t styleIndex);

	paf::ui::Widget *m_titleWidget;
	paf::ui::Widget *m_progressWidget;
	paf::IDParam m_title;
	int32_t m_styleIndex;
};
