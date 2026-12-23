#include "tel_operator_message_gui.h"

#include <std/set>
#include <common/encoded_string.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_list_item.h>
#include "filelist/db_filelist.h"
#include "tel_common.h"
#include "tel_set_shell_service_client_wrapper.h"

namespace telephony {
bool operator<(const TelSmsMessageId &a, const TelSmsMessageId &b)
{
	return a.GetValue() < b.GetValue();
}
namespace settings {

namespace {

static paf::set<TelSmsMessageId> s_selectedMessageIds;

static const paf::math::v4 s_sizeEmpty(940.0f, 100.0f, 0.0f, 0.0f);
static const paf::math::v4 s_sizeNormal(940.0f, 448.0f, 0.0f, 0.0f);
static const paf::math::v4 s_sizeEdit(940.0f, 384.0f, 0.0f, 0.0f);
static const paf::math::v4 s_itemSize(960.0f, 80.0f, 0.0f, 0.0f);
static const paf::math::v4 s_barMarginDelta(960.0f, 80.0f, 0.0f, 0.0f);
static const paf::math::v4 s_footerBarSize(960.0f, 64.0f, 0.0f, 0.0f);

static const SceUInt32 kHashTemplateListItem = 0xC4AD4138u;
static const SceUInt32 kHashListItemCell = 0xC01F990Fu;
static const SceUInt32 kHashListItemButton = 0x526B27A1u;
static const SceUInt32 kHashTextDate = 0xAADC20F1u;
static const SceUInt32 kHashTextFrom = 0x23639A8Du;
static const SceUInt32 kHashTextPreview = 0xEA015797u;
static const SceUInt32 kHashNewIcon = 0x269034AEu;
static const SceUInt32 kHashTemplateCheckBox = 0x902DD569u;
static const SceUInt32 kHashCheckBoxBody = 0x8BBB66F7u;
static const SceUInt32 kHashTemplateFileList = 0x6B724D84u;
static const SceUInt32 kHashFileList = 0x0D4A23C7u;
static const SceUInt32 kHashTemplateNoMsg = 0xC9029005u;
static const SceUInt32 kHashTextNoMsg = 0x31AC1D7Du;

static const SceUInt32 kMsgDelete = 0xF1811D32u;
static const SceUInt32 kMsgCancel = 0xADCD9ADFu;
static const SceUInt32 kMsgSelectAll = 0x969EBB29u;
static const SceUInt32 kMsgClearAll = 0x47611287u;

static const int kSmsStatusUnread = 7;
static const int kSmsStatusRead = 8;

/* 0x811041DC */
class TelDbTermOperationJobItem : public paf::job::JobItem {
public:
	explicit TelDbTermOperationJobItem(dbutil::Connection *conn)
		: paf::job::JobItem("TelDbTermOperationJobItem", NULL), m_conn(conn) {}
	virtual ~TelDbTermOperationJobItem() {}

	virtual SceInt32 Run()
	{
		if (m_conn != NULL) {
			paf::job::JobQueue *q = paf::ui::filelist::Manager::GetJobQueue(
				static_cast<paf::ui::filelist::Manager::QueueType>(0));

			q->WaitEmpty();
			m_conn->Close();
			delete m_conn;
			m_conn = NULL;
		}
		return 0;
	}
	virtual void Finish(SceInt32 result) { (void)result; }

private:
	dbutil::Connection *m_conn;
};

/* 0x81104044 / 0x811041A8 */
class TelDbConnectionOperationJobItem : public paf::job::JobItem {
public:
	TelDbConnectionOperationJobItem(TelOperatorMessageGui *owner,
					TelSetShellServiceClientWrapper *client)
		: paf::job::JobItem("TelDbConnectionOperationJobItem", NULL),
		  m_owner(owner),
		  m_conn(NULL),
		  m_client(client) {}
	virtual ~TelDbConnectionOperationJobItem() {}

	virtual SceInt32 Run()
	{
		if (IsCanceled())
			return 0;

		paf::string dbPath;
		int err = m_client->GetSmsDbPath(&dbPath);

		if (err != 0)
			return err;

		m_conn = new (telGetAllocator()) dbutil::Connection();
		if (m_conn == NULL)
			return TelHandlerBase::ERROR_NO_MEMORY;

		int openErr = 0;

		for (;;) {
			if (IsCanceled())
				return 0;
			openErr = m_conn->Open(dbPath, 0x10000001);
			if (openErr != static_cast<int>(0x80103205))
				break;
			m_conn->Close();
			paf::thread::Sleep(300);
		}
		if (openErr != 0) {
			m_conn->Close();
			delete m_conn;
			m_conn = NULL;
			return openErr;
		}
		int busyErr = m_conn->SetBusyTimeout(10000);

		if (busyErr != 0) {
			m_conn->Close();
			delete m_conn;
			m_conn = NULL;
			return busyErr;
		}
		return 0;
	}

	virtual void Finish(SceInt32 result)
	{
		if (!IsCanceled()) {
			m_owner->OnDbConnectionReady(result, m_conn);
			return;
		}
		if (m_conn != NULL) {
			m_conn->Close();
			delete m_conn;
			m_conn = NULL;
		}
	}

private:
	TelOperatorMessageGui *m_owner;
	dbutil::Connection *m_conn;
	TelSetShellServiceClientWrapper *m_client;
};

class TelDbAccessCallback {
public:
	virtual ~TelDbAccessCallback() {}
	virtual void OnDbAccessFinished(const TelSmsMessage &msg) { (void)msg; }
};

/* 0x81103BF6..0x81104043 */
class TelDbAccessJob : public paf::job::JobItem {
public:
	TelDbAccessJob(dbutil::Connection *conn, TelDbAccessCallback *cb,
		       int status, SceInt64 messageId, SceInt64 peerId)
		: paf::job::JobItem("TelDbAccessJob", NULL),
		  m_conn(conn),
		  m_callback(cb),
		  m_status(status),
		  m_messageId(messageId),
		  m_peerId(peerId) {}
	virtual ~TelDbAccessJob() {}

	virtual SceInt32 Run()
	{
		if (IsCanceled())
			return 0;

		TelSmsMessageId msgId(m_messageId);
		TelSmsAddress smsAddr;
		TelPhoneNumber phoneNum;
		TelDateTime dateTime;
		paf::wstring body;
		dbutil::RefPtr<dbutil::Statement> stmt;

		paf::string idStr = telFormatString("%d", static_cast<int>(msgId.GetValue()));
		paf::string sql =
			"SELECT Message, strftime('%Y-%m-%d %H:%M:%f', DeliverTime, 'localtime') "
			"FROM SmsMessageTbl WHERE MessageId=" + idStr;

		if (m_conn->Prepare(sql, &stmt) == 0 && stmt->Step(1) == 0) {
			do {
				if (IsCanceled())
					break;
				dbutil::Value valMsg;
				dbutil::Value valDate;

				if (stmt->GetValue(0, &valMsg) != 0 ||
				    stmt->GetValue(1, &valDate) != 0)
					break;

				paf::string utf8Body(valMsg.data.text, valMsg.size);
				paf::common::EncodedString enc;
				ScePafMisc_09BAD2FF(&enc, utf8Body.c_str(),
						    paf::common::EncodedString::Encoding_Utf8);
				body = ScePafMisc_53948F03(&enc);
				ScePafMisc_B45A7521(&enc);

				paf::string dateStr(valDate.data.text, valDate.size);

				dateTime.ParseIsoString(dateStr);
			} while (stmt->Step(1) == 0);
		}

		if (!IsCanceled()) {
			paf::string peerStr = telFormatString("%ld", m_peerId);
			paf::string peerSql =
				"SELECT PhoneNumber FROM PeerTbl WHERE PeerID=" + peerStr;

			if (m_conn->Prepare(peerSql, &stmt) == 0 && stmt->Step(1) == 0) {
				do {
					if (IsCanceled())
						break;
					dbutil::Value valNum;

					if (stmt->GetValue(0, &valNum) != 0)
						break;
					paf::string numStr(valNum.data.text, valNum.size);

					phoneNum.SetDigits(numStr.c_str());
				} while (stmt->Step(1) == 0);
			}
		}

		SceInt32 ret = stmt->Finalize();

		smsAddr.CopyFrom(phoneNum, NULL);
		TelSmsPeerInfo peerInfo(smsAddr, m_status, m_status == kSmsStatusUnread, 0, 0);
		m_message.SetBody(body);
		m_message.SetMessageId(msgId);
		m_message.SetSinglePeer(peerInfo);
		m_message.SetHistoryTime(dateTime);
		return ret;
	}

	virtual void Finish(SceInt32 result)
	{
		(void)result;
		if (!IsCanceled())
			m_callback->OnDbAccessFinished(m_message);
	}

private:
	dbutil::Connection *m_conn;
	TelDbAccessCallback *m_callback;
	TelSmsMessage m_message;
	int m_status;
	SceInt64 m_messageId;
	SceInt64 m_peerId;
};

/* 0x811021FC..0x81103BF5 */
class TelSmsMessageVisualizer : public filelist::DBVisualizer, public TelDbAccessCallback {
public:
	TelSmsMessageVisualizer(paf::ui::Widget *listItem,
				paf::Plugin *plugin,
				paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
				TelOperatorMessageListCallback *cb)
		: filelist::DBVisualizer(listItem, plugin,
					 paf::IDParam(kHashTemplateListItem),
					 paf::IDParam(kHashListItemCell),
					 accessor),
		  m_listItem(listItem),
		  m_callback(cb),
		  m_editMode(0),
		  m_populated(false)
	{
		RequestUpdate(paf::string("Status, MessageID, PeerID"));
		GetListItem()->m_user_data[0] = this;

		paf::ui::Widget *btnW = GetListItem()->FindChild(paf::IDParam(kHashListItemButton), 0);

		if (btnW != NULL && btnW->IsInherit(paf::ui::Button::TypeName()))
			btnW->SetSize(s_itemSize);
	}

	/* 0x8110269E */
	virtual ~TelSmsMessageVisualizer()
	{
		if (m_dbJob.get() != NULL) {
			m_dbJob->Cancel();
			m_dbJob.reset();
		}
	}

	/* 0x81102792 */
	virtual void OnAccessorUpdated()
	{
		int status = static_cast<int>(m_recordAccessor->GetInt64("Status", 0));
		SceInt64 msgId = m_recordAccessor->GetInt64("MessageID", 0);
		SceInt64 peerId = m_recordAccessor->GetInt64("PeerID", 0);

		paf::intrusive_ptr<filelist::DBConnectionHolder> holder =
			m_recordAccessor->m_iterator->GetConnectionHolder();

		m_dbJob = paf::common::SharedPtr<paf::job::JobItem>(
			new (telGetAllocator()) TelDbAccessJob(
				holder->GetConnection(), this, status, msgId, peerId));
		paf::job::JobQueue::default_queue->Enqueue(m_dbJob);
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x8110299A */
	virtual void OnDbAccessFinished(const TelSmsMessage &msg)
	{
		if (!m_populated) {
			m_message = msg;

			paf::ui::Widget *item = GetListItem();
			paf::ui::Widget *dateW = item->FindChild(paf::IDParam(kHashTextDate), 0);

			if (dateW != NULL && dateW->IsInherit(paf::ui::Text::TypeName())) {
				TelDateTime dt = m_message.GetHistoryTime();
				paf::wstring dateStr = dt.FormatLocaleString();

				dateW->SetString(dateStr);
			}

			paf::ui::Widget *fromW = item->FindChild(paf::IDParam(kHashTextFrom), 0);

			if (fromW != NULL && fromW->IsInherit(paf::ui::Text::TypeName())) {
				paf::string numStr = telFormatString(
					"%s", m_message.GetFirstPeer().GetAddress().GetNumber().GetDigits());
				paf::common::EncodedString enc;
				ScePafMisc_09BAD2FF(&enc, numStr.c_str(),
						    paf::common::EncodedString::Encoding_Utf8);
				fromW->SetString(paf::wstring(ScePafMisc_53948F03(&enc)));
				ScePafMisc_B45A7521(&enc);
			}

			paf::ui::Widget *prevW = item->FindChild(paf::IDParam(kHashTextPreview), 0);

			if (prevW != NULL && prevW->IsInherit(paf::ui::Text::TypeName())) {
				paf::wstring preview = m_message.FormatDisplayBody();

				for (size_t i = 0; i < preview.size(); ++i) {
					if (preview[i] == L'\r' || preview[i] == L'\n' ||
					    preview[i] == 0x0D0A)
						preview[i] = L' ';
					if (i >= 200) {
						preview.erase(200, paf::wstring::npos);
						break;
					}
				}
				prevW->SetString(preview);
			}
			m_populated = true;
		}

		paf::ui::Widget *item = GetListItem();
		paf::ui::Widget *iconW = item->FindChild(paf::IDParam(kHashNewIcon), 0);
		paf::ui::Widget *btnW = item->FindChild(paf::IDParam(kHashListItemButton), 0);

		if (iconW != NULL && iconW->IsInherit(paf::ui::Plane::TypeName())) {
			float alpha = (m_message.GetFirstPeer().GetStatus() == kSmsStatusUnread)
					? 1.0f : 0.0f;
			iconW->SetMetaAlpha(alpha, NULL, 0x00010003, 0, 0.0f, NULL, NULL);
		}
		if (btnW != NULL && btnW->IsInherit(paf::ui::Button::TypeName())) {
			btnW->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					       OnButtonPressedStatic, this);
		}

		if (m_editMode == 1) {
			bool checked = (s_selectedMessageIds.find(m_message.GetMessageId()) !=
					s_selectedMessageIds.end());
			(void)checked;

			paf::ui::Widget *cbW = item->FindChild(paf::IDParam(kHashCheckBoxBody), 0);

			if (cbW != NULL && cbW->IsInherit(paf::ui::CheckBox::TypeName()))
				cbW->SetSize(s_itemSize);
			if (iconW != NULL)
				iconW->SetMetaAlpha(0.0f, NULL, 0x00010003, 0, 0.0f, NULL, NULL);
			if (btnW != NULL)
				btnW->Hide(2, NULL, NULL, 0.0f);
		} else {
			if (btnW != NULL)
				btnW->Show(2, NULL, NULL, 0.0f);
		}
	}

	/* 0x8110384A */
	virtual void OnCheckChanged(bool checked)
	{
		int cellIdx = GetListItem()->GetCellIndex();
		TelEventWithPayload<TelSmsMessageId, 2> ev(0x1001A, cellIdx, checked ? 1 : 0,
							   m_message.GetMessageId());

		m_callback->OnMessageCheckChanged(ev);
	}

	/* 0x811038E0 */
	void OnItemButtonPressed()
	{
		TelEventWithPayload<TelSmsMessage, 1> ev(0x1001A, m_message);

		m_callback->OnMessagePressed(ev);

		if (m_message.GetFirstPeer().GetStatus() == kSmsStatusUnread) {
			paf::ui::Widget *iconW = NULL;
			if (GetListItem()->FindChild(paf::IDParam("", kHashNewIcon), 0) != NULL &&
			    GetListItem()->FindChild(paf::IDParam("", kHashNewIcon), 0)
				    ->IsInherit(paf::ui::Plane::TypeName())) {
				iconW = GetListItem()->FindChild(paf::IDParam("", kHashNewIcon), 0);
			}
			iconW->SetMetaAlpha(0.0f, NULL, 0x00010003, 0, 0.0f, NULL, NULL);

			TelSmsPeerInfo peer(m_message.GetFirstPeer());

			peer.SetStatus(kSmsStatusRead);
			m_message.SetSinglePeer(peer);
		}
	}

	void SetEditMode(int mode)
	{
		m_editMode = mode;
		if (m_message.IsValid())
			OnDbAccessFinished(m_message);
	}

private:
	static void OnButtonPressedStatic(int type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData)
	{
		(void)type;
		(void)handler;
		(void)event;
		TelSmsMessageVisualizer *self = static_cast<TelSmsMessageVisualizer *>(userData);

		if (self != NULL)
			self->OnItemButtonPressed();
	}

	paf::ui::Widget *m_listItem;
	TelSmsMessage m_message;
	TelOperatorMessageListCallback *m_callback;
	paf::common::SharedPtr<paf::job::JobItem> m_dbJob;
	int m_editMode;
	bool m_populated;
};

/* 0x811020D8..0x8110269D */
class TelSmsVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	TelSmsVisualizerFactory(paf::Plugin *plugin,
				TelOperatorMessageListCallback *cb,
				dbutil::Connection *conn,
				paf::ui::FileList *fileList)
		: m_plugin(plugin),
		  m_callback(cb),
		  m_conn(conn),
		  m_editMode(0),
		  m_editFlag(false),
		  m_fileList(fileList) {}

	/* 0x811020D8 */
	virtual ~TelSmsVisualizerFactory()
	{
		if (m_conn != NULL) {
			paf::common::SharedPtr<paf::job::JobItem> job(
				new (telGetAllocator()) TelDbTermOperationJobItem(m_conn));
			paf::job::JobQueue::default_queue->Enqueue(job);
		}
	}

	/* 0x8110257E */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *listItem,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	{
		TelSmsMessageVisualizer *vis = new TelSmsMessageVisualizer(
			listItem, m_plugin, accessor, m_callback);

		if (vis != NULL)
			vis->SetEditMode(m_editMode);
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis);
	}

	virtual paf::math::v4 GetVisualSize()
	{
		return paf::math::v4(0.0f, 80.0f, 0.0f, 0.0f);
	}

	/* 0x8110260E */
	void SetEditMode(int mode)
	{
		m_editMode = mode;
		if (mode == 0)
			m_editFlag = false;
		RefreshGeneratedItems(mode);
	}

	void RefreshGeneratedItems()
	{
		RefreshGeneratedItems(m_editMode);
	}

	void RefreshGeneratedItems(int mode)
	{
		int count = m_fileList->GetGeneratedNum();

		for (int i = 0; i < count; ++i) {
			paf::ui::FileList *fl = m_fileList;
			paf::ui::listview::ListPos pos = fl->GetGeneratedPos(i);
			paf::ui::Widget *item = fl->GetListItem(pos.m_segment, pos.m_cell);

			if (item != NULL) {
				TelSmsMessageVisualizer *vis =
					reinterpret_cast<TelSmsMessageVisualizer *>(item->m_user_data[0]);
				if (vis != NULL)
					vis->SetEditMode(mode);
			}
		}
	}

	dbutil::Connection *GetConnection() const { return m_conn; }

private:
	paf::Plugin *m_plugin;
	TelOperatorMessageListCallback *m_callback;
	dbutil::Connection *m_conn;
	int m_editMode;
	bool m_editFlag;
	paf::ui::FileList *m_fileList;
};

/* 0x81106594 */
static void onFileListDelete(paf::ui::Widget *widget, void *userData)
{
	(void)userData;
	if (widget != NULL && widget->IsInherit(paf::ui::FileList::TypeName())) {
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> empty;

		static_cast<paf::ui::FileList *>(widget)->SetSegmentSource(empty);
	}
}

static void onCellCountChangedStatic(filelist::DBCellSource *source, SceInt32 count, void *userData)
{
	(void)source;
	TelOperatorMessageGui *self = static_cast<TelOperatorMessageGui *>(userData);

	if (self != NULL)
		self->OnCellCountChanged(count);
}

} /* namespace */

/* 0x81104208 */
TelOperatorMessageGui::TelOperatorMessageGui()
	: TelGuiObservable("SceTelSetOpeMsgGui"),
	  m_fileList(NULL),
	  m_noMsgShown(false),
	  m_pendingConn(NULL),
	  m_noMsgText(NULL),
	  m_totalCount(0),
	  m_isActive(false),
	  m_client(NULL)
{
	paf::Plugin *plugin = GetPlugin();
	paf::wstring strDelete(plugin->GetString(paf::IDParam(kMsgDelete)));
	paf::wstring strCancel(plugin->GetString(paf::IDParam(kMsgCancel)));
	paf::wstring strSelectAll(plugin->GetString(paf::IDParam(kMsgSelectAll)));
	paf::wstring strClearAll(plugin->GetString(paf::IDParam(kMsgClearAll)));

	m_optionItems.push_back(TelOptionMenuItem(strDelete, m_noMsgShown));

	m_footerNoneSelected.push_back(TelFooterButtonItem(strCancel, false));
	m_footerNoneSelected.push_back(TelFooterButtonItem(strSelectAll, false));
	m_footerNoneSelected.push_back(TelFooterButtonItem(strDelete, true));

	m_footerSomeSelected.push_back(TelFooterButtonItem(strCancel, false));
	m_footerSomeSelected.push_back(TelFooterButtonItem(strSelectAll, false));
	m_footerSomeSelected.push_back(TelFooterButtonItem(strDelete, false));

	m_footerAllSelected.push_back(TelFooterButtonItem(strCancel, false));
	m_footerAllSelected.push_back(TelFooterButtonItem(strClearAll, false));
	m_footerAllSelected.push_back(TelFooterButtonItem(strDelete, false));
}

/* 0x81104840 */
TelOperatorMessageGui::~TelOperatorMessageGui()
{
	m_optionItems.clear();
	m_footerNoneSelected.clear();
	m_footerSomeSelected.clear();
	m_footerAllSelected.clear();
}

/* 0x81104BEE */
const char *TelOperatorMessageGui::GetPageId()
{
	return "telephony_operator_message";
}

/* 0x81104E60 */
void TelOperatorMessageGui::OnPageOpen()
{
	TelStringObject pageObj(GetPageId());
	TelPageEvent ev(0x1000A, -1, -1);
	ev.SetData(pageObj);

	NotifyObservers(ev);
}

/* 0x81104F62 */
void TelOperatorMessageGui::OnPageClose()
{
	if (m_dbConnJob.get() != NULL) {
		m_dbConnJob->Cancel();
		m_dbConnJob.reset();
	}
	TelStringObject pageObj(GetPageId());
	TelPageEvent ev(0x1000B, -1, -1);
	ev.SetData(pageObj);

	NotifyObservers(ev);
}

/* 0x81104CE8 */
int TelOperatorMessageGui::Initialize(TelSetShellServiceClientWrapper *client)
{
	m_client = client;
	RegisterHandler(this);
	return 0;
}

/* 0x81104CF8 */
int TelOperatorMessageGui::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

/* 0x81104BF8 */
void TelOperatorMessageGui::Open(const void *param)
{
	(void)param;
	m_noMsgShown = false;
	m_fileList = NULL;
	m_totalCount = 0;
	m_noMsgText = NULL;
}

/* 0x81104C08 */
void TelOperatorMessageGui::Close()
{
	m_fileList = NULL;
}

/* 0x81104C10 */
void TelOperatorMessageGui::Update(const void *param)
{
	struct UpdateParam {
		void *vptr;
		int pad;
		TelSmsMessageId messageId;
	};
	TelSmsMessageId id(static_cast<const UpdateParam *>(param)->messageId);
	paf::set<TelSmsMessageId>::iterator it = s_selectedMessageIds.find(id);

	if (it != s_selectedMessageIds.end())
		s_selectedMessageIds.erase(it);
	UpdateFooterState();
}

/* 0x811050C6 */
void TelOperatorMessageGui::OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	m_isActive = true;
	if (m_totalCount > 0)
		TelOptionMenuManager::ShowOptionMenu(m_page, m_optionItems, this);
}

/* 0x811050E8 */
void TelOperatorMessageGui::OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
{
	(void)pageId;
	(void)type;
	m_isActive = false;
	TelOptionMenuManager::HideOptionMenu(page);
}

/* 0x81104DFA */
void TelOperatorMessageGui::OnDbConnectionReady(int err, dbutil::Connection *conn)
{
	if (err != 0) {
		TelEventInfo ev(0x10020, err, -1);

		NotifyObservers(ev);
	} else {
		m_pendingConn = conn;
		sce_paf_printf_dummy();
		UIManager::reloadElement("telephony_msg_list", false);
	}
}

/* 0x811050F8 */
SceInt32 TelOperatorMessageGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strncmp("telephony_msg_list", elementId,
			    sce_paf_strlen("telephony_msg_list")) != 0)
		return 0;

	if (m_pendingConn == NULL) {
		m_dbConnJob = paf::common::SharedPtr<paf::job::JobItem>(
			new (telGetAllocator()) TelDbConnectionOperationJobItem(this, m_client));
		paf::job::JobQueue::default_queue->Enqueue(m_dbConnJob);
		return 0;
	}

	paf::Plugin *plugin = GetPlugin();
	paf::Plugin::TemplateOpenParam param;

	plugin->TemplateOpen(widget, paf::IDParam(kHashTemplateFileList), param);
	paf::ui::Widget *flW = widget->FindChild(paf::IDParam(kHashFileList), 0);

	m_fileList = (flW != NULL && flW->IsInherit(paf::ui::FileList::TypeName()))
			? static_cast<paf::ui::FileList *>(flW)
			: NULL;

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::DBVisualizerFactory> factory(
		new TelSmsVisualizerFactory(plugin, this, m_pendingConn, m_fileList));

	paf::string sql = telFormatString(
		"SELECT HistoryID, MessageID, PeerID, Status FROM SmsHistoryTbl "
		"WHERE Status=%d OR Status=%d ORDER BY MessageID DESC",
		kSmsStatusUnread, kSmsStatusRead);

	paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder(
		new (telGetAllocator()) filelist::DBConnectionHolder(m_pendingConn));

	m_pendingConn = NULL;

	paf::intrusive_ptr<filelist::DBBasicIteratorFactory> iterFactory(
		new (telGetAllocator()) filelist::DBBasicIteratorFactory(
			connHolder, sql, paf::common::SharedPtr<filelist::OwnedValueList>(),
			NULL, 0));
	paf::intrusive_ptr<filelist::DBIteratorFactory> baseIterFactory(iterFactory.get());
	paf::intrusive_ptr<filelist::DBCellSource> cellSource(
		new filelist::DBCellSource(factory, baseIterFactory));

	cellSource->SetRefreshMode(3);
	cellSource->SetCountCallback(onCellCountChangedStatic, this);

	paf::ui::filelist::SegmentListAccessor::OptionParam segParam;
	sce_paf_memset(&segParam, 0, sizeof(segParam));
	paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCellSource(cellSource.get());
	segSource->InsertSegment(0, baseCellSource, segParam);

	if (m_fileList != NULL) {
		m_fileList->SetSegmentSource(
			paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSource.get()));
		m_fileList->AddDeleteCB(onFileListDelete, NULL);
		m_fileList->SetSize(s_sizeNormal, NULL, 0x00010004, 0, 0.0f, NULL, NULL);
		m_fileList->SetMetaAlpha(0.0f, NULL, 0x00010003, 0, 0.0f, NULL, NULL);
	}
	return 0;
}

/* 0x811059E4 */
void *TelOperatorMessageGui::GetVisualizerFactory()
{
	if (m_fileList == NULL)
		return NULL;
	if (m_fileList->GetCellSource(0).get() == NULL)
		return NULL;
	paf::common::SharedPtr<filelist::DBVisualizerFactory> fac =
		static_cast<filelist::DBCellSource *>(m_fileList->GetCellSource(0).get())
			->m_visualizerFactory;
	return fac.get();
}

/* 0x81105AAA */
void TelOperatorMessageGui::OnCellCountChanged(int count)
{
	m_totalCount = count;
	if (count != 0) {
		if (m_noMsgShown) {
			m_noMsgText->DestroyWidget();
			m_noMsgShown = false;
			m_fileList->SetSize(s_sizeNormal, NULL, 0x00010004, 0, 0.0f, NULL, NULL);
		}
		if (!TelOptionMenuManager::IsFooterBarOpen(m_page) && m_isActive)
			TelOptionMenuManager::ShowOptionMenu(m_page, m_optionItems, this);
		return;
	}

	m_fileList->SetSize(s_sizeEmpty, NULL, 0x00010004, 0, 0.0f, NULL, NULL);
	if (!m_noMsgShown) {
		paf::Plugin *plugin = GetPlugin();
		paf::Plugin::TemplateOpenParam param;

		if (plugin->TemplateOpen(m_fileList->m_scene, paf::IDParam(kHashTemplateNoMsg),
					 param) == 0) {
			m_noMsgShown = true;
			m_noMsgText = TEL_FIND_CHILD(m_fileList->m_scene, paf::ui::Text,
						     kHashTextNoMsg);
			if (m_noMsgText != NULL) {
				m_noMsgText->SetParent(m_noMsgText->m_parent, NULL, 6);
				m_noMsgText->Hide(0xff, NULL, NULL, 0.0f);
				m_noMsgText->Show(0xff, new paf::Timer(300.0f, 0, 0, -1, NULL), NULL, 0.0f);
			}
		}
	}

	TelOptionMenuManager::HideFooterBar(m_page);
	TelOptionMenuManager::HideOptionMenu(m_page);
	UIManager::showBackButton();
	UIManager::focusDefaultWidget();

	if (GetVisualizerFactory() != NULL)
		static_cast<TelSmsVisualizerFactory *>(GetVisualizerFactory())->SetEditMode(0);
}

/* 0x81105E6C */
void TelOperatorMessageGui::EnterEditMode()
{
	s_selectedMessageIds.clear();
	TelOptionMenuManager::ShowFooterBar(m_page, m_footerNoneSelected, this, 0);
	TelOptionMenuManager::HideOptionMenu(m_page);
	UIManager::hideBackButton();

	if (GetVisualizerFactory() != NULL)
		static_cast<TelSmsVisualizerFactory *>(GetVisualizerFactory())->SetEditMode(1);

	m_fileList->m_parent->SetSize(s_sizeEdit, NULL, 0x00010004, 0, 0.0f, NULL, NULL);
	m_fileList->SetVerticalBarMargin(
		m_fileList->m_vertical_bar_margin -
		paf::math::v4(0.0f, s_footerBarSize.extract_y(), 0.0f, 0.0f));
	static_cast<paf::ui::Widget *>(m_fileList)->SetFocus(false);
}

/* 0x81105F3A */
void TelOperatorMessageGui::OnOptionSelected(int index)
{
	(void)index;
	EnterEditMode();
}

/* 0x81105F42 */
void TelOperatorMessageGui::ExitEditMode()
{
	CancelDelegateJob(0);
	TelOptionMenuManager::HideFooterBar(m_page);
	UIManager::showBackButton();
	TelOptionMenuManager::ShowOptionMenu(m_page, m_optionItems, this);

	if (GetVisualizerFactory() != NULL)
		static_cast<TelSmsVisualizerFactory *>(GetVisualizerFactory())->SetEditMode(0);

	m_fileList->m_parent->SetSize(s_sizeNormal, NULL, 0x00010004, 0, 0.0f, NULL, NULL);
	m_fileList->SetVerticalBarMargin(
		m_fileList->m_vertical_bar_margin +
		paf::math::v4(0.0f, s_footerBarSize.extract_y(), 0.0f, 0.0f));
}

/* 0x81105FFC */
void TelOperatorMessageGui::SelectAllMessages(bool select)
{
	s_selectedMessageIds.clear();
	if (select) {
		StartDelegateJob(0);
	} else if (GetVisualizerFactory() != NULL) {
		static_cast<TelSmsVisualizerFactory *>(GetVisualizerFactory())->RefreshGeneratedItems();
	}
}

void TelOperatorMessageGui::UpdateFooterState()
{
	if (m_totalCount == static_cast<int>(s_selectedMessageIds.size()))
		TelOptionMenuManager::UpdateFooterBar(m_page, m_footerAllSelected);
	else if (s_selectedMessageIds.size() == 0)
		TelOptionMenuManager::UpdateFooterBar(m_page, m_footerNoneSelected);
	else
		TelOptionMenuManager::UpdateFooterBar(m_page, m_footerSomeSelected);
}

/* 0x81104D04 */
void TelOperatorMessageGui::OnMessageCheckChanged(const TelEventWithPayload<TelSmsMessageId, 2> &ev)
{
	bool checked = (ev.GetEventResult() != 0);
	TelSmsMessageId msgId(ev.GetDataRef());

	if (checked)
		s_selectedMessageIds.insert(msgId);
	else
		s_selectedMessageIds.erase(msgId);
	UpdateFooterState();
}

/* 0x81104CF8 */
void TelOperatorMessageGui::OnMessagePressed(const TelEventWithPayload<TelSmsMessage, 1> &ev)
{
	NotifyObservers(ev);
}

/* 0x811060AA */
void TelOperatorMessageGui::OnFooterButtonPressed(int index)
{
	if (index == 1) {
		SelectAllMessages(m_totalCount != static_cast<int>(s_selectedMessageIds.size()));
		return;
	}
	if (index != 2) {
		ExitEditMode();
		return;
	}

	TelObjectList<TelSmsMessageId> ids;

	for (paf::set<TelSmsMessageId>::iterator it = s_selectedMessageIds.begin();
	     it != s_selectedMessageIds.end(); ++it) {
		ids.GetItems().push_back(*it);
	}

	TelEventWithPayload<TelObjectList<TelSmsMessageId>, 4> ev(0x1005B, ids);

	NotifyObservers(ev);
}

/* 0x811062E0 */
int TelOperatorMessageGui::OnDelegateJobRun(unsigned int jobId)
{
	if (IsDelegateJobCanceled(jobId))
		return 0;

	TelSmsVisualizerFactory *fac = static_cast<TelSmsVisualizerFactory *>(GetVisualizerFactory());

	if (fac == NULL || fac->GetConnection() == NULL)
		return static_cast<int>(0x80AF0083);

	dbutil::Connection *conn = fac->GetConnection();
	dbutil::RefPtr<dbutil::Statement> stmt;
	paf::string sql = telFormatString(
		"SELECT MessageID FROM SmsHistoryTbl WHERE Status=%d OR Status=%d "
		"ORDER BY MessageID DESC",
		kSmsStatusUnread, kSmsStatusRead);
	TelObjectList<TelSmsMessageId> collected;

	if (conn->Prepare(sql, &stmt) == 0) {
		while (!IsDelegateJobCanceled(jobId) && stmt->Step(1) == 0) {
			dbutil::Value val;

			stmt->GetValue(0, &val);
			TelSmsMessageId id(val.data.integer);

			collected.GetItems().push_back(id);
		}
	}

	SceInt32 ret = stmt->Finalize();

	if (ret == 0) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		for (size_t i = 0; i < collected.GetItems().size(); ++i)
			s_selectedMessageIds.insert(collected.GetItems()[i]);
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
	return ret;
}

/* 0x811064EE */
void TelOperatorMessageGui::OnDelegateJobFinish(unsigned int jobId)
{
	if (!IsDelegateJobCanceled(jobId) && jobId == 0 && GetVisualizerFactory() != NULL) {
		static_cast<TelSmsVisualizerFactory *>(GetVisualizerFactory())->RefreshGeneratedItems();
	}
}

} /* namespace settings */
} /* namespace telephony */
