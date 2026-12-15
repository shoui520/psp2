/*
 * online_storage_confirm_dialog.cpp: OnlineStorageConfirmDialog (0x810110F0..0x81011BAC).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "plus_jobs.h"

static const CommonGuiDialogPage s_confirmDialogPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0x1327F45Au }
};

class ConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	explicit ConfirmDialogHandler(OnlineStorageConfirmDialog *owner)
		: m_owner(owner)
	{
	}

	virtual ~ConfirmDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
		if (m_owner != NULL) {
			if (m_owner->m_callback != NULL)
				m_owner->m_callback(button, m_owner->m_userData);
		}
	}

private:
	OnlineStorageConfirmDialog *m_owner;
};

/* 0x810110F0 */
OnlineStorageConfirmDialog::OnlineStorageConfirmDialog(paf::Plugin *plugin, ResultCallback cb,
						       void *userData)
	: m_plugin(plugin),
	  m_callback(cb),
	  m_userData(userData),
	  m_title(),
	  m_iconSurface(),
	  m_detailLines(),
	  m_dialogId(-1)
{
	m_title.clear();
	m_detailLines.clear();
}

/* 0x8101117A */
OnlineStorageConfirmDialog::~OnlineStorageConfirmDialog()
{
}

/* 0x810111FA */
void OnlineStorageConfirmDialog::SetIconSurface(const paf::intrusive_ptr<paf::graph::Surface> &surf)
{
	m_iconSurface = surf;
}

/* 0x8101121A */
void OnlineStorageConfirmDialog::AddDetailLine(const paf::string &line)
{
	paf::string cleaned = line;
	size_t pos = cleaned.find('\n');
	while (pos != paf::string::npos) {
		cleaned.replace(pos, 1, " ");
		pos = cleaned.find('\n');
	}
	m_detailLines.push_back(cleaned);
}

/* 0x8101136A */
int OnlineStorageConfirmDialog::OpenLayoutDialog(const paf::wstring &text, SceUInt32 soundId,
						 const CommonGuiDialogLayout *layout,
						 CommonGuiDialogHandler *handler)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	param.text = text;
	param.layout = *layout;
	param.priority = 33;
	param.handler = handler;
	param.soundId = soundId;
	return SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81011466 */
int OnlineStorageConfirmDialog::Open(void)
{
	if (m_dialogId >= 0)
		return 0;

	CommonGuiDialogLayout layout;
	layout.page = &s_confirmDialogPage;
	layout.parts = SceCommonGuiDialog_AF75CA6D.parts;
	layout.buttons = SceCommonGuiDialog_AF75CA6D.buttons;

	ConfirmDialogHandler *handler = new ConfirmDialogHandler(this);
	paf::IDParam msgId(0xAB1B87A7u);
	const wchar_t *msgStr = m_plugin->GetString(msgId);
	paf::wstring text((msgStr != NULL) ? msgStr : L"");

	int id = OpenLayoutDialog(text, 0xE0D9F918u, &layout, handler);
	if (id < 0)
		return id;
	m_dialogId = id;

	paf::ui::Widget *boxWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 10);
	if (boxWidget != NULL && boxWidget->IsInherit(paf::ui::Box::TypeName())) {
		paf::IDParam headerId(0x70C7ABB5u);
		paf::ui::Widget *header = boxWidget->FindChild(headerId, 0);
		if (header != NULL) {
			paf::IDParam iconId(0x522F9988u);
			paf::ui::Widget *iconWidget = header->FindChild(iconId, 0);
			if (iconWidget != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> surf = m_iconSurface;
				if (surf.get() == NULL && m_plugin != NULL) {
					paf::IDParam defTexId(0x264C5084u);
					surf = m_plugin->GetTexture(defTexId);
				}
				iconWidget->SetTexture(surf);
			}

			paf::IDParam titleId(0x63798F15u);
			paf::ui::Widget *titleChild = header->FindChild(titleId, 0);
			if (titleChild != NULL && titleChild->IsInherit(paf::ui::Text::TypeName())) {
				paf::ui::Text *titleText = (paf::ui::Text *)titleChild;
				onlineStorageReplaceNewlines(m_title);
				paf::wstring wtitle;
				paf::common::Utf8ToUtf16(m_title, &wtitle, 8);
				titleText->SetString(wtitle);
			}
		}

		paf::IDParam bodyId(0x66EA7A2Fu);
		paf::ui::Widget *bodyChild = boxWidget->FindChild(bodyId, 0);
		if (bodyChild != NULL && bodyChild->IsInherit(paf::ui::Text::TypeName())) {
			paf::ui::Text *bodyText = (paf::ui::Text *)bodyChild;
			paf::string joined;
			for (size_t i = 0; i < m_detailLines.size(); ++i) {
				if (i > 0)
					joined.append("\n");
				joined.append(m_detailLines[i]);
			}
			paf::wstring wbody;
			paf::common::Utf8ToUtf16(joined, &wbody, 8);
			bodyText->SetString(wbody);
		}
	}
	return 0;
}

/* 0x81011B74 */
void OnlineStorageConfirmDialog::Close(void)
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
}
