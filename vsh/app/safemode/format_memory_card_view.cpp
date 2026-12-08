/*
 * format_memory_card_view.cpp: SafeMode Format Memory Card view, storage format
 * helper, XML parser wrapper (update list + PUP EULA/features), and MTP reader.
 */
#include "safemode_app.h"
#include <libkernel/libkernel.h>
#include <vshbridge/vshbridge.h>
#include <format_partition.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/stdlib.h>

namespace safemode {

namespace {

paf::Plugin *s_formatPlugin = NULL;
paf::ui::BusyIndicator *s_formatBusyIndicator = NULL;
paf::ui::Scene *s_formatPage = NULL;
uint32_t s_formatButtonIds[2] = { 0, 0 };

paf::wstring *s_xmlEulaOut = NULL;
paf::wstring *s_xmlNewFeatureOut = NULL;

void onFormatDialogButtonDummy(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

void onFormatButtonFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			   void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_formatPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}
}

void onFormatButtonFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_formatPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorUnfocusDark());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorWhite());
	}
}

void onFormatButtonFocusLeft(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int index = (int)(intptr_t)userdata;
	if (index - 1 >= 0) {
		paf::ui::Widget *w =
			s_formatPage->FindChild(paf::IDParam(s_formatButtonIds[index - 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onFormatButtonFocusRight(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int index = (int)(intptr_t)userdata;
	if (index + 1 < 2) {
		paf::ui::Widget *w =
			s_formatPage->FindChild(paf::IDParam(s_formatButtonIds[index + 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

class FormatErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~FormatErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (s_formatBusyIndicator != NULL)
			s_formatBusyIndicator->Stop();
		paf::Plugin::PageCloseParam closeParam;
		s_formatPlugin->PageClose(paf::IDParam(0xD58277C4u), closeParam);
		MainView::openMainMenu();
	}
};

class FormatMemoryCardViewJob : public paf::job::JobItem {
public:
	FormatMemoryCardViewJob() : paf::job::JobItem("FormatMemoryCardViewJob", NULL) {}
	virtual ~FormatMemoryCardViewJob() {}

	virtual int Run()
	{
		StorageFormatHelper helper;
		ErrorUtil errUtil;

		int ret = sceKernelPowerLock(0);
		if (ret != 0)
			return ret;

		helper.refreshDevices();
		bool hasImc = helper.hasInternalMemory();
		bool hasCard = helper.hasExternalCard();

		if (!hasImc) {
			ret = helper.formatTarget(6);
			if (ret == (int)0x80010013) {
				ret = (int)0x8019000C;
				sceKernelPowerUnlock(0);
				return ret;
			}
			if (ret != 0) {
				sceKernelPowerUnlock(0);
				return ret;
			}
		} else {
			ret = helper.formatTarget(5);
			if (ret != 0) {
				sceKernelPowerUnlock(0);
				return ret;
			}
			if (hasCard) {
				ret = helper.formatTarget(6);
				if (ret != 0) {
					sceKernelPowerUnlock(0);
					return ret;
				}
			}
		}

		ret = sceKernelPowerUnlock(0);
		if (ret == 0) {
			ret = sceKernelDelayThread(3000000);
			if (ret == 0)
				ret = errUtil.setBootMode(0xFF);
		}
		return ret;
	}

	virtual void Finish(int result)
	{
		ErrorUtil errUtil;
		if (result == 0) {
			if (s_formatBusyIndicator != NULL)
				s_formatBusyIndicator->Stop();
			s_formatPlugin->PageCloseAll();
			SafeModeApp::getInstance()->shutdown(true);
			return;
		}

		bool hideOk = false;
		paf::wstring msg;
		int errType = errUtil.formatKnownError(s_formatPlugin, result, &msg);
		if (errType != 0) {
			hideOk = (errType == 2);
		} else if (result == (int)0x8019000C) {
			const wchar_t *s = s_formatPlugin->GetString(paf::IDParam(0xDC27738Fu));
			if (s != NULL)
				msg = s;
		} else {
			const wchar_t *s = s_formatPlugin->GetString(paf::IDParam(0xC51AA4A4u));
			if (s != NULL)
				msg = s;
			errUtil.appendErrorCode(result, &msg);
		}

		paf::wstring emptyTitle;
		int dlgId = SceCommonGuiDialog_FA31832E(s_formatPlugin, emptyTitle, msg,
							&SceCommonGuiDialog_AF75CA6D,
							new FormatErrorDialogHandler());
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(dlgId, 12);
		if (btn != NULL) {
			btn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			if (hideOk) {
				btn->Hide(0.0f, 0.0f);
			} else {
				btn->AddEventCallback(UI_EVT_FOCUS_SWITCH_UP,
						      onFormatDialogButtonDummy, (void *)12);
				paf::graph::DrawObj *glow = btn->GetDrawObj(68);
				if (glow != NULL)
					glow->SetColor(colorFocusBlue());
				if (btn->IsInherit(paf::ui::ButtonBase::TypeName()))
					static_cast<paf::ui::ButtonBase *>(btn)->SetGlowAnim(7,
											     false);
			}
		}
	}
};

static __attribute__((noinline)) int registerRecoveryInfo(UpdateListProcessor *proc,
							  SystemUpdateRecoveryInfo *info)
{
	if (proc->m_rcvValue >= UPDATE_LIST_RECOVERY_MAX)
		return -1;
	proc->m_pRcvInfo_array[proc->m_rcvValue] = info;
	proc->m_rcvValue++;
	return 0;
}

static void terminateUpdateListProcessor(UpdateListProcessor *proc)
{
	if (proc->m_list_updata != NULL) {
		delete proc->m_list_updata;
		proc->m_list_updata = NULL;
	}
	if (proc->m_list_data != NULL) {
		delete proc->m_list_data;
		proc->m_list_data = NULL;
	}
}

} // namespace

FormatMemoryCardView::FormatMemoryCardView() : ViewBase()
{
}

FormatMemoryCardView::~FormatMemoryCardView()
{
}

void FormatMemoryCardView::setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index,
				       bool focused)
{
	if (focused)
		widget->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	s_formatButtonIds[index] = widgetId;
	if (!widget->m_touch_region_option)
		widget->m_enable_tap = false;

	widget->AddEventCallback(UI_EVT_FOCUS_IN, onFormatButtonFocusIn,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_OUT, onFormatButtonFocusOut,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_LEFT, onFormatButtonFocusLeft,
				 (void *)(intptr_t)index);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_RIGHT, onFormatButtonFocusRight,
				 (void *)(intptr_t)index);

	if (focused) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	} else {
		paf::graph::DrawObj *bg = widget->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorUnfocusDark());
	}
}

void FormatMemoryCardView::open()
{
	s_formatPage = switchPage(paf::IDParam(0x5AE85BCCu), paf::IDParam(0x2D8A6A44u), true,
				  paf::IDParam(0x636F7212u));

	if (MainView::hasInternalMemory()) {
		paf::ui::Widget *msgWidget = s_formatPage->FindChild(paf::IDParam(0xDB2D70C8u), 0);
		if (msgWidget != NULL && msgWidget->IsInherit(paf::ui::Text::TypeName())) {
			paf::ui::Text *text = static_cast<paf::ui::Text *>(msgWidget);
			text->Hide(0.0f, 0.0f);
			const wchar_t *str = m_plugin->GetString(paf::IDParam(0xC6EEDE60u));
			paf::wstring wstr;
			if (str != NULL)
				wstr = str;
			text->SetString(wstr);
			text->UpdateSize();
			text->Update();
			text->Show(0xff, NULL, NULL, 0.0f);
		}
	}

	paf::ui::Widget *noBtn = s_formatPage->FindChild(paf::IDParam(0x636F7212u), 0);
	if (noBtn != NULL)
		setupButton(noBtn, 0x636F7212u, 0, true);

	paf::ui::Widget *yesBtn = s_formatPage->FindChild(paf::IDParam(0x54195720u), 0);
	if (yesBtn != NULL)
		setupButton(yesBtn, 0x54195720u, 1, false);

	paf::wstring guideText;
	const wchar_t *enterStr =
		m_plugin->GetString(paf::IDParam(m_enterButtonAssign != 0 ? 0xBCF367FFu :
									    0x52611FF8u));
	if (enterStr != NULL)
		guideText = enterStr;
	const wchar_t *suffix = m_plugin->GetString(paf::IDParam(0xB7F752B8u));
	if (suffix != NULL)
		guideText.append(suffix);

	paf::ui::Widget *guide = s_formatPage->FindChild(paf::IDParam(0x7AB51987u), 0);
	if (guide != NULL && guide->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(guide)->SetString(guideText);
}

void FormatMemoryCardView::execute()
{
	paf::ui::Scene *busyPage = switchPage(paf::IDParam(0x2D8A6A44u), paf::IDParam(0xD58277C4u),
					      false, paf::IDParam(0x54195720u));
	s_formatPlugin = m_plugin;
	s_formatBusyIndicator = NULL;

	paf::ui::Widget *busy = busyPage->FindChild(paf::IDParam(0x5F982A27u), 0);
	if (busy != NULL && busy->IsInherit(paf::ui::BusyIndicator::TypeName()))
		s_formatBusyIndicator = static_cast<paf::ui::BusyIndicator *>(busy);

	if (s_formatBusyIndicator != NULL)
		s_formatBusyIndicator->Start();

	paf::common::SharedPtr<paf::job::JobItem> job(new FormatMemoryCardViewJob());
	paf::job::JobQueue::default_queue->Enqueue(job);
}

void FormatMemoryCardView::cancel()
{
	paf::Plugin::PageCloseParam closeParam;
	m_plugin->PageClose(paf::IDParam(0x2D8A6A44u), closeParam);
	MainView::openMainMenu();
}

/* ---------------- StorageFormatHelper ---------------- */

StorageFormatHelper::StorageFormatHelper()
	: m_hasInternalMemory(false), m_hasExternalCard(false)
{
	refreshDevices();
}

__attribute__((noinline)) int StorageFormatHelper::refreshDevices()
{
	m_hasInternalMemory = (vshFormatCheckDevice(1) == 0);
	m_hasExternalCard = (vshFormatCheckDevice(2) == 0);
	return 0;
}

__attribute__((noinline)) bool StorageFormatHelper::hasInternalMemory() const
{
	return m_hasInternalMemory;
}

__attribute__((noinline)) bool StorageFormatHelper::hasExternalCard() const
{
	return m_hasExternalCard;
}

int StorageFormatHelper::formatTarget(uint8_t target)
{
	int ret = 0;

	if (target == 0)
		ret = vshFormatPartition(7, 0);
	if (target == 1)
		ret = vshFormatPartition(5, 0);
	if (target == 2)
		ret = vshFormatPartition(11, 0);
	if (target == 3)
		ret = vshFormatPartition(8, 2);
	if (target == 5)
		ret = vshFormatPartition(8, 1);
	if (target == 6)
		ret = vshFormatPartition(8, 2);

	if (ret == 0 && target <= 2) {
		int mountId = 0;
		if (target == 0)
			mountId = 0x600;
		if (target == 1)
			mountId = 0x400;
		if (target == 2)
			mountId = 0x700;
		return (int)vshIoMount(mountId, NULL, 0, NULL, 0, 0);
	}
	return ret;
}

/* ---------------- UpdateXmlParser ---------------- */

void UpdateXmlParser::Listener::onWordParsed(int kind, paf::wstring text)
{
	if (kind == 0) {
		if (s_xmlEulaOut != NULL) {
			s_xmlEulaOut->append(text);
			s_xmlEulaOut->append(L"\n");
		}
	} else if (kind == 1) {
		if (s_xmlNewFeatureOut != NULL) {
			s_xmlNewFeatureOut->append(text);
			s_xmlNewFeatureOut->append(L"\n");
		}
	}
}

UpdateXmlParser::UpdateXmlParser()
	: m_parser(NULL), m_listReader(NULL), m_wordProcessor(NULL), m_listener()
{
}

UpdateXmlParser::~UpdateXmlParser()
{
}

int UpdateXmlParser::initializeUpdateList(SystemUpdateList *list,
					  SystemUpdateRecoveryInfo *sysdata,
					  SystemUpdateRecoveryInfo *preinst,
					  SystemUpdateRecoveryInfo *preinstPatch,
					  SystemUpdateRecoveryInfo *com)
{
	if (m_parser != NULL || m_listReader != NULL)
		return (int)0x80190005;

	m_parser = new bXCe::Sax::Parser();
	if (m_parser == NULL)
		return (int)0x80190001;

	int ret = m_parser->initialize(NULL);
	if (ret != 0)
		return ret;

	m_parser->setResolveAttributeEntity(true);
	m_parser->setResolveEntity(true);

	m_listReader = new UpdateListReader(list, 0);
	if (m_listReader == NULL)
		return (int)0x80190001;

	ret = m_listReader->Bgdl_81134D70();
	if (ret != 0)
		return ret;

	m_parser->setDocumentHandler(m_listReader);

	SceSblUsSpkgInfo info;

	sysdata->type = "systemdata";
	sysdata->version = 0;
	if (sceSblUsGetSpkgInfo(23, &info) == 0) {
		sysdata->version = (int)info.version;
		if (info.version < 0x01000010u)
			sysdata->version = 0x01000010;
		ret = registerRecoveryInfo(m_listReader, sysdata);
		if (ret != 0)
			return ret;
	}

	preinst->type = "preinst";
	preinst->version = 0;
	if (sceSblUsGetSpkgInfo(24, &info) == 0) {
		preinst->version = (int)info.version;
		ret = registerRecoveryInfo(m_listReader, preinst);
		if (ret != 0)
			return ret;
	}

	preinstPatch->type = "preinst_patch";
	preinstPatch->version = 0;
	if (sceSblUsGetSpkgInfo(28, &info) == 0) {
		preinstPatch->version = (int)info.version;
		ret = registerRecoveryInfo(m_listReader, preinstPatch);
		if (ret != 0)
			return ret;
	}

	com->type = "com";
	com->version = 0;
	ret = sceSblUsGetSpkgInfo(13, &info);
	if (ret == 0) {
		com->version = (int)info.version;
		ret = registerRecoveryInfo(m_listReader, com);
	} else if (ret == (int)0x800F0202) {
		ret = 0;
		com->url = "";
		com->size = 0;
	}
	return ret;
}

int UpdateXmlParser::initializePupWord(paf::wstring *eulaOut, paf::wstring *newFeatureOut)
{
	s_xmlEulaOut = eulaOut;
	s_xmlNewFeatureOut = newFeatureOut;

	if (m_parser != NULL || m_listReader != NULL || m_wordProcessor != NULL)
		return (int)0x80190005;

	eulaOut->clear();
	newFeatureOut->clear();

	m_parser = new bXCe::Sax::Parser();
	if (m_parser == NULL)
		return (int)0x80190001;

	int ret = m_parser->initialize(NULL);
	if (ret != 0)
		return ret;

	m_parser->setResolveAttributeEntity(true);
	m_parser->setResolveEntity(true);

	m_wordProcessor = new PupWordProcessor(&m_listener);
	ret = m_wordProcessor->initialize();
	if (ret == 0)
		m_parser->setDocumentHandler(m_wordProcessor);
	return ret;
}

int UpdateXmlParser::finalize()
{
	int ret = 0;
	if (m_listReader != NULL) {
		ret = m_listReader->Bgdl_8113329E();
		terminateUpdateListProcessor(m_listReader);
		delete m_listReader;
		m_listReader = NULL;
	}
	if (m_wordProcessor != NULL) {
		ret = m_wordProcessor->getResult();
		m_wordProcessor->finalize();
		delete m_wordProcessor;
		m_wordProcessor = NULL;
	}
	if (m_parser != NULL) {
		m_parser->terminate();
		delete m_parser;
		m_parser = NULL;
	}
	return ret;
}

int UpdateXmlParser::parse(const char *data, int size, bool isFinal)
{
	return m_parser->parse(data, size, isFinal);
}

/* ---------------- UpdateMtpReader ---------------- */

UpdateMtpReader::UpdateMtpReader()
	: m_fileSize(0), m_offset(0), m_reserved(0), m_file()
{
}

UpdateMtpReader::~UpdateMtpReader()
{
}

int UpdateMtpReader::open(const char *url, int kind)
{
	MtpHttpFileOpenArg arg;
	arg.file_type = MTP_HTTP_FILE_TYPE;
	arg.kind = kind;
	arg.url = url;
	arg.reserved = 0;
	arg.offset = 0;
	arg.bufferSize = 0x10000;
	arg.bufferPad = 0;
	arg.options[0] = 0x10000100u;
	arg.options[1] = 0;
	arg.options[2] = 0;

	m_offset = 0;
	int ret = m_file.Open(&arg);
	if (ret == 0)
		m_fileSize = (int)m_file.GetFileSize();
	return ret;
}

int UpdateMtpReader::close()
{
	return m_file.Close();
}

int UpdateMtpReader::read(void *buf, uint32_t size, bool *eof)
{
	uint32_t remain = (uint32_t)m_fileSize - m_offset;
	if (remain > size)
		remain = size;
	int ret = m_file.Read(buf, remain);
	if (ret >= 0) {
		m_offset += (uint32_t)ret;
		*eof = (m_offset >= (uint32_t)m_fileSize);
	}
	return ret;
}

int UpdateMtpReader::getFileSize() const
{
	return m_fileSize;
}

int UpdateMtpReader::abort()
{
	return m_file.Abort();
}

} // namespace safemode
