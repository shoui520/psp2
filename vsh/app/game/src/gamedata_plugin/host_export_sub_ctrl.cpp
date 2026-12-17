#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string>
#include <std/vector>
#include <std/string.h>
#include <plugin.h>
#include <common/string_util.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "gamedata_plugin.h"
#include "host_export_view.h"

class HostExportSubDialogHandler : public CommonGuiDialogHandler {
public:
	HostExportSubDialogHandler(HostExportSubCtrl *ctrl)
		: m_ctrl(ctrl)
	{
	}

	virtual ~HostExportSubDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)dialogId;
		(void)button;
		if (m_ctrl != NULL && m_ctrl->m_callback != NULL)
			m_ctrl->m_callback(1, m_ctrl->m_userData);
	}

private:
	HostExportSubCtrl *m_ctrl;
};

HostExportSubCtrl::HostExportSubCtrl(paf::Plugin *plugin, CancelCallback cb, void *userData)
	: m_plugin(plugin),
	  m_callback(cb),
	  m_userData(userData),
	  m_icon(),
	  m_contentIds(),
	  m_dialogId(-1)
{
	sceClibMemset(m_title, 0, sizeof(m_title));
	m_contentIds.clear();
}

HostExportSubCtrl::~HostExportSubCtrl()
{
}

void HostExportSubCtrl::SetTitle(const char *title)
{
	for (int32_t i = 0; i < 0x104; ++i)
		m_title[i] = title[i];
}

void HostExportSubCtrl::SetIcon(const paf::intrusive_ptr<paf::graph::Surface> &icon)
{
	m_icon = icon;
}

void HostExportSubCtrl::AddContentId(const paf::string &id)
{
	paf::string sanitized(id);
	size_t pos = sanitized.find('\n');
	while (pos != paf::string::npos) {
		sanitized.replace(pos, 1, ' ');
		pos = sanitized.find('\n');
	}
	m_contentIds.push_back(sanitized);
}

static int32_t OpenSubCtrlLayoutDialog(HostExportSubCtrl *self, const paf::wstring &text,
				       uint32_t soundId,
				       const CommonGuiDialogLayout &layout,
				       CommonGuiDialogHandler *handler)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = self->m_plugin;
	param.text = text;
	param.layout = layout;
	param.priority = 45;
	param.handler = handler;
	param.soundId = soundId;
	return SceCommonGuiDialog_CCFCD9A6(&param);
}

int32_t HostExportSubCtrl::Open()
{
	if (m_dialogId >= 0)
		return -1;

	static const CommonGuiDialogPage s_subCtrlPage = { { 0x3A918C2Cu, 0x438C7285u,
							     0x1327F45Au } };
	CommonGuiDialogLayout layout;
	layout.page = &s_subCtrlPage;
	layout.parts = SceCommonGuiDialog_AF75CA6D.parts;
	layout.buttons = SceCommonGuiDialog_AF75CA6D.buttons;
	CommonGuiDialogHandler *handler = new HostExportSubDialogHandler(this);
	const wchar_t *msg = m_plugin->GetString(paf::IDParam(0xAB1B87A7u));
	paf::wstring wmsg(msg);

	int32_t id = OpenSubCtrlLayoutDialog(this, wmsg, 0xE0D9F918u, layout, handler);
	if (id < 0)
		return id;

	m_dialogId = id;
	paf::ui::Widget *boxWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 10);
	if (boxWidget != NULL && boxWidget->IsInherit(paf::ui::Box::TypeName())) {
		paf::ui::Widget *box = SceCommonGuiDialog_8947FC23(m_dialogId, 10);
		if (box != NULL) {
			paf::ui::Widget *header = box->FindChild(paf::IDParam(0x70C7ABB5u), 0);
			if (header != NULL) {
				paf::ui::Widget *iconWidget =
					header->FindChild(paf::IDParam(0x522F9988u), 0);
				if (iconWidget != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> surf = m_icon;
					if (surf.get() == NULL && m_plugin != NULL)
						surf = m_plugin->GetTexture(
							paf::IDParam(0x414FAC00u));
					iconWidget->SetTexture(surf);
				}

				paf::ui::Widget *titleWidget = NULL;
				if (header->FindChild(paf::IDParam(0x63798F15u), 0) != NULL &&
				    header->FindChild(paf::IDParam(0x63798F15u), 0)
					    ->IsInherit(paf::ui::Text::TypeName())) {
					titleWidget =
						header->FindChild(paf::IDParam(0x63798F15u), 0);
				}
				if (titleWidget != NULL) {
					for (int32_t i = 0; i < 0x104; ++i) {
						if (m_title[i] == '\n')
							m_title[i] = ' ';
						else if (m_title[i] == '\0')
							break;
					}
					paf::string titleStr(m_title);
					paf::wstring wtitle;
					paf::common::Utf8ToUtf16(titleStr, &wtitle, 0);
					titleWidget->SetString(wtitle);
				}
			}

			paf::ui::Widget *bodyWidget = NULL;
			if (box->FindChild(paf::IDParam(0x66EA7A2Fu), 0) != NULL &&
			    box->FindChild(paf::IDParam(0x66EA7A2Fu), 0)
				    ->IsInherit(paf::ui::Text::TypeName())) {
				bodyWidget = box->FindChild(paf::IDParam(0x66EA7A2Fu), 0);
			}
			if (bodyWidget != NULL) {
				paf::string combined;
				for (size_t i = 0; i < m_contentIds.size(); ++i) {
					if (i > 0)
						combined += "\n";
					combined.append(m_contentIds[i].c_str(),
							m_contentIds[i].size());
				}
				paf::wstring wbody;
				paf::common::Utf8ToUtf16(combined, &wbody, 0);
				bodyWidget->SetString(wbody);
			}
		}
	}
	return 0;
}

void HostExportSubCtrl::Close()
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
}
