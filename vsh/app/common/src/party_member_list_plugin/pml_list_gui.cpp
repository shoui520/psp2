/*
 * ScePmlListGui & PmlListItemFactory: PAF list GUI displaying party members
 * for single-select or multi-select invitation workflows.
 */
#include "party_member_list_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::math;
using namespace paf::thread;
using namespace paf::ui;
using namespace paf::ui::listview;

static const IDParam s_pmlListPageId(PML_RCO_PAGE_LIST);
static const v4 s_pmlListDefaultTint(0.6f, 0.6f, 0.6f, 1.0f);

static const PmlEventEntry s_pmlListEventTable[] = {
	{ 0, 0, NULL, NULL }
};

/* ---- PmlGuiComponent base ---- */

PmlGuiComponent::PmlGuiComponent(const char *mutexName)
	: m_observers(), m_mutex(mutexName, 0), m_notifying(false)
{
	if (m_observers.capacity() < 16)
		m_observers.reserve(16);
}

/* ---- Max-selection alert dialog handler ---- */

class PmlCloseDialogHandler : public PmlDialogEventHandler {
public:
	virtual ~PmlCloseDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
	}
};

/* ---- PmlListItemFactory ---- */

class PmlListItemFactory : public ItemFactory {
public:
	typedef void (*CreateCallback)(CreateParam &param, ListItem *item, void *userArg);

	PmlListItemFactory(Plugin *plugin, const IDParam &templateId,
			   const IDParam &itemId, PmlListGui *owner, CreateCallback cb)
		: m_plugin(plugin),
		  m_templateId(templateId),
		  m_itemId(itemId),
		  m_owner(owner),
		  m_createCb(cb)
	{
	}

	virtual ~PmlListItemFactory() {}

	virtual ListItem *Create(CreateParam &param)
	{
		Plugin::TemplateOpenParam tmplParam;
		m_plugin->TemplateOpen(param.m_parent, m_templateId, tmplParam);
		ListItem *item = (ListItem *)param.m_parent->FindChild(m_itemId, 0);
		if (m_createCb != NULL)
			m_createCb(param, item, m_owner);
		return item;
	}

	virtual void Start(StartParam &param)
	{
		ItemFactory::Start(param);
	}

	virtual void Stop(StopParam &param)
	{
		ItemFactory::Stop(param);
		if (m_owner != NULL) {
			string onlineId(param.m_item->m_name.m_id);
			m_owner->CancelAvatar(onlineId);
		}
	}

	virtual void Dispose(DisposeParam &param)
	{
		ItemFactory::Dispose(param);
	}

private:
	Plugin *m_plugin;
	IDParam m_templateId;
	IDParam m_itemId;
	PmlListGui *m_owner;
	CreateCallback m_createCb;
};

/* ---- PmlListGui ---- */

PmlListGui::PmlListGui(PmlPartyLibWrapperInterface *partyLib)
	: PmlGuiComponent("ScePmlListGui"),
	  m_param(),
	  m_selectedCount(0),
	  m_members(),
	  m_partyLib(partyLib)
{
	m_selectionCopy.type = 0;
	m_selectionCopy.maxNum = 0;
	m_selectionCopy.num = 0;
	m_selectionCopy.entries = NULL;
}

PmlListGui::~PmlListGui()
{
}

PmlResult PmlListGui::Open(PmlGuiParam *param)
{
	PmlResult res;
	PmlListGuiParam *listParam = (PmlListGuiParam *)param;
	m_param.m_isUpdate = listParam->m_isUpdate;
	m_param.m_openParam = listParam->m_openParam;
	if (m_param.m_openParam.selection != NULL) {
		sce_paf_memcpy(&m_selectionCopy, m_param.m_openParam.selection,
			       sizeof(PmlSelectionData));
	}
	m_selectedCount = (SceInt32)m_selectionCopy.num;
	res = OpenPage(this);
	return res;
}

PmlResult PmlListGui::Close()
{
	PmlResult res;
	res = ClosePage(this);
	return res;
}

void PmlListGui::RefreshList()
{
	PmlResult res;
	Plugin *plugin = FindPlugin();
	if (plugin == NULL)
		return;

	Widget *root = plugin->PageRoot(GetPageId());
	if (root == NULL)
		return;

	Text *emptyText = PmlFindChild<Text>(root, PML_RCO_TEXT_EMPTY);
	if (emptyText == NULL)
		return;

	emptyText->Hide(0xFF, NULL, NULL, 0.0f);

	PmlMemberList fetched;
	res = m_partyLib->GetPartyMembers(&fetched);

	if (res.GetCode() == PML_ERROR_NO_PARTY) {
		wstring msg(plugin->GetString(PmlHashId(PML_RCO_STR_NO_PARTY)));
		emptyText->SetString(msg);
		emptyText->Show(0xFF, NULL, NULL, 0.0f);
	} else if (res.GetCode() != 0) {
		PmlEvent errEv(PML_EVENT_ERROR_OCCURRED, res.GetCode(), -1);
		Notify(&errEv);
		return;
	} else if (fetched.m_members.empty()) {
		wstring msg(plugin->GetString(PmlHashId(PML_RCO_STR_NO_MEMBERS)));
		emptyText->SetString(msg);
		emptyText->Show(0xFF, NULL, NULL, 0.0f);
	}

	bool changed = (fetched.m_members.size() != m_members.m_members.size());
	if (!changed) {
		for (size_t i = 0; i < fetched.m_members.size(); ++i) {
			if (sceNpCmpNpId(fetched.m_members[i].GetNpId(),
					 m_members.m_members[i].GetNpId()) != 0 ||
			    fetched.m_members[i].GetStatus() !=
			    m_members.m_members[i].GetStatus() ||
			    sce_paf_strncmp(fetched.m_members[i].GetTitleName(),
					    m_members.m_members[i].GetTitleName(), 128) != 0) {
				changed = true;
				break;
			}
		}
	}
	if (!changed)
		return;

	if (m_selectionCopy.type == 1 && m_selectionCopy.num != 0) {
		vector<PmlMemberInfo>::iterator it = fetched.m_members.begin();
		while (it != fetched.m_members.end()) {
			bool erased = false;
			const char *memberId = it->GetNpId()->handle.data;
			size_t memberLen = sce_paf_strlen(memberId);
			for (SceInt32 i = 0; i < (SceInt32)m_selectionCopy.num; ++i) {
				const char *entryId = m_selectionCopy.entries[i].npId.handle.data;
				if (memberLen == sce_paf_strlen(entryId) &&
				    sce_paf_strncasecmp(memberId, entryId, memberLen) == 0) {
					if (m_selectionCopy.type == 1) {
						it->SetPreselected(1);
					} else {
						it = fetched.m_members.erase(it);
						erased = true;
					}
					break;
				}
			}
			if (!erased)
				++it;
		}
		if (fetched.m_members.empty()) {
			wstring msg(plugin->GetString(PmlHashId(PML_RCO_STR_NO_MEMBERS)));
			emptyText->SetString(msg);
			emptyText->Show(0xFF, NULL, NULL, 0.0f);
		}
	}

	if (m_selectionCopy.type == 1) {
		if (!fetched.m_members.empty()) {
			Button *confirmBtn = PmlFindChild<Button>(root, PML_RCO_BTN_CONFIRM);
			if (confirmBtn != NULL) {
				confirmBtn->Disable(false);
			} else {
				Plugin::TemplateOpenParam tmplParam;
				FindPlugin()->TemplateOpen(
					root, PmlHashId(PML_RCO_TMPL_CONFIRM_BTN), tmplParam);
				PmlFindChild<Button>(root, PML_RCO_BTN_CONFIRM);
				AddEventEntry(root, PmlHashId(PML_RCO_BTN_CONFIRM),
					      PML_CB_BTN_DECIDE,
					      (PmlMemberEventHandler)&PmlListGui::OnSendButton,
					      this);
			}
		}
		m_selectedCount = (SceInt32)m_selectionCopy.num;
	}

	m_members.m_members.clear();
	for (vector<PmlMemberInfo>::iterator it = fetched.m_members.begin();
	     it != fetched.m_members.end(); ++it) {
		PmlMemberInfo copy(it->GetNpId(), it->GetTitleName(), it->GetStatus());
		if (it->IsPreselected() != 0)
			copy.SetPreselected(1);
		m_members.m_members.push_back(copy);
	}

	CallQueue::main_thread_callqueue.Enqueue(NULL, RebuildListViewCallback, this);
}

PmlResult PmlListGui::Update(PmlGuiParam *param)
{
	PmlResult res;
	PmlListGuiParam *listParam = (PmlListGuiParam *)param;
	m_param.m_isUpdate = listParam->m_isUpdate;
	m_param.m_openParam = listParam->m_openParam;

	Plugin *plugin = FindPlugin();
	if (plugin != NULL) {
		Widget *root = plugin->PageRoot(GetPageId());
		if (root != NULL) {
			ListView *listView = PmlFindChild<ListView>(root, PML_RCO_LIST_VIEW);
			if (listView != NULL && m_param.m_isUpdate == 1)
				RefreshList();
		}
	}
	return res;
}

IDParam PmlListGui::GetPageId()
{
	return s_pmlListPageId;
}

const PmlEventEntry *PmlListGui::GetEventTable()
{
	return s_pmlListEventTable;
}

void *PmlListGui::GetEventTarget()
{
	return this;
}

void PmlListGui::OnPageInit(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)event;
	(void)userArg;

	Widget *root = ((Widget *)handler)->m_scene;
	if (root == NULL || FindPlugin() == NULL)
		return;

	{
		Plugin::TemplateOpenParam tmplParam;
		FindPlugin()->TemplateOpen(root, PmlHashId(PML_RCO_TMPL_HEADER), tmplParam);
	}
	PmlFindChild<PlaneButton>(root, PML_RCO_BTN_BACK);
	AddEventEntry(root, PmlHashId(PML_RCO_BTN_BACK), PML_CB_BTN_DECIDE,
		      (PmlMemberEventHandler)&PmlListGui::OnBackButton, NULL);

	if (m_selectionCopy.type == 0) {
		Plugin::TemplateOpenParam tmplParam;
		FindPlugin()->TemplateOpen(root, PmlHashId(PML_RCO_TMPL_SINGLE_LIST), tmplParam);
	} else if (m_selectionCopy.type == 1) {
		Plugin::TemplateOpenParam tmplParam;
		FindPlugin()->TemplateOpen(root, PmlHashId(PML_RCO_TMPL_MULTI_LIST), tmplParam);
	}

	ListView *listView = PmlFindChild<ListView>(root, PML_RCO_LIST_VIEW);
	if (listView != NULL) {
		listView->SetScrollType(ListView::SCROLL_TYPE_VERTICAL);
		if (m_selectionCopy.type == 0) {
			listView->SetItemFactory(new PmlListItemFactory(
				FindPlugin(),
				PmlHashId(PML_RCO_TMPL_ITEM_SINGLE),
				PmlHashId(PML_RCO_LIST_ITEM_CHILD),
				this, SetupListItem));
		} else if (m_selectionCopy.type == 1) {
			listView->SetItemFactory(new PmlListItemFactory(
				FindPlugin(),
				PmlHashId(PML_RCO_TMPL_ITEM_MULTI),
				PmlHashId(PML_RCO_LIST_ITEM_CHILD),
				this, SetupListItem));
		}
		listView->ScePafWidget_40347A42(true);
		listView->InsertSegment(0, 1);
		v4 cellSize(0.0f, 80.0f, 0.0f, 0.0f);
		listView->SetCellSizeDefault(0, cellSize);
		listView->SetSegmentLayoutType(0, ListView::LAYOUT_TYPE_LIST);
	}

	RefreshList();
}

void PmlListGui::OnEnterEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userArg;
}

void PmlListGui::OnExitEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userArg;
}

void PmlListGui::OnBackButton(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userArg;

	PmlEvent ev(PML_EVENT_LIST_QUIT, -1, -1);
	Notify(&ev);
}

void PmlListGui::OnAvatarLoaded(const string &onlineId, SharedPtr<PmlAvatarJob> job)
{
	Plugin *plugin = FindPlugin();
	if (plugin == NULL)
		return;

	Widget *root = plugin->PageRoot(GetPageId());
	if (root == NULL || job.get() == NULL)
		return;

	intrusive_ptr<Surface> avatarRef = job->m_avatarSurface;
	ListView *listView = PmlFindChild<ListView>(root, PML_RCO_LIST_VIEW);
	if (listView == NULL)
		return;

	int32_t cellNum = listView->GetCellNum(0);
	for (int32_t i = 0; i < cellNum; ++i) {
		ListItem *item = listView->GetListItem(0, i);
		if (item != NULL) {
			IDParam targetId(onlineId);
			if (item->m_name.GetIDHash() == targetId.GetIDHash()) {
				Plane *avatarPlane = PmlFindChild<Plane>(item, PML_RCO_PLANE_AVATAR);
				Button *itemBtn = PmlFindChild<Button>(item, PML_RCO_BTN_ITEM);
				Plane *panelPlane = PmlFindChild<Plane>(item, PML_RCO_PLANE_PANEL);
				ApplyAvatarSurface(job->m_avatarSurface,
						   (uint64_t)job->m_panelBgColor,
						   job->m_panelSurface,
						   avatarPlane, itemBtn, panelPlane);
				break;
			}
		}
	}
	job->ClearSelfRef();
}

void PmlListGui::SetupListItem(ItemFactory::CreateParam &param, ListItem *item, void *userArg)
{
	PmlListGui *self = (PmlListGui *)userArg;
	if (self == NULL)
		return;

	Plugin *plugin = FindPlugin();
	if (plugin == NULL)
		return;

	Widget *root = plugin->PageRoot(self->GetPageId());
	if (root == NULL || item == NULL)
		return;

	size_t cellIdx = (size_t)param.m_cell;
	string onlineId(self->m_members.m_members[cellIdx].GetNpId()->handle.data);
	PmlFindChild<ListView>(root, PML_RCO_LIST_VIEW);

	item->m_name = IDParam(onlineId);

	Button *itemBtn = PmlFindChild<Button>(item, PML_RCO_BTN_ITEM);
	if (itemBtn != NULL) {
		itemBtn->SetColor(s_pmlListDefaultTint, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		itemBtn->AddEventListener(PML_CB_BTN_DECIDE,
					  new EventCBListener(OnItemDecide, self), true);
	}

	Plane *avatarPlane = PmlFindChild<Plane>(item, PML_RCO_PLANE_AVATAR);
	if (avatarPlane != NULL) {
		intrusive_ptr<Surface> defaultTex =
			FindPlugin()->GetTexture(PmlHashId(PML_RCO_TEX_DEFAULT_AVATAR));
		avatarPlane->SetTexture(defaultTex, 0, 0);
	}

	Plane *panelPlane = PmlFindChild<Plane>(item, PML_RCO_PLANE_PANEL);
	if (panelPlane != NULL)
		panelPlane->Hide(0xFF, NULL, NULL, 0.0f);

	self->RequestAvatar(onlineId);

	Plane *statusPlane = PmlFindChild<Plane>(item, PML_RCO_PLANE_STATUS_ICON);
	if (statusPlane != NULL) {
		uint8_t status = self->m_members.m_members[cellIdx].GetStatus();
		uint32_t texId = PML_RCO_TEX_STATUS_DEFAULT;
		if (status == 2)
			texId = PML_RCO_TEX_STATUS_2;
		else if (status == 3)
			texId = PML_RCO_TEX_STATUS_3;
		intrusive_ptr<Surface> statusTex = FindPlugin()->GetTexture(PmlHashId(texId));
		statusPlane->SetTexture(statusTex, 0, 0);
	}

	EncodedString encOnlineId;
	ScePafMisc_09BAD2FF(&encOnlineId, onlineId, EncodedString::Encoding_Utf8);
	wstring wOnlineId(ScePafMisc_53948F03(&encOnlineId));
	ScePafMisc_B45A7521(&encOnlineId);
	Text *onlineIdText = PmlFindChild<Text>(item, PML_RCO_TEXT_ONLINE_ID);
	if (onlineIdText != NULL)
		onlineIdText->SetString(wOnlineId);

	string titleStr(self->m_members.m_members[cellIdx].GetTitleName());
	EncodedString encTitle;
	ScePafMisc_09BAD2FF(&encTitle, titleStr, EncodedString::Encoding_Utf8);
	wstring wTitle(ScePafMisc_53948F03(&encTitle));
	ScePafMisc_B45A7521(&encTitle);
	self->ReplaceNewlines(wTitle);

	Text *titleText = PmlFindChild<Text>(item, PML_RCO_TEXT_TITLE_NAME);
	if (titleText != NULL)
		titleText->SetString(wTitle);

	if (!titleStr.empty()) {
		Plane *titleIconPlane = PmlFindChild<Plane>(item, PML_RCO_PLANE_TITLE_ICON);
		if (titleIconPlane != NULL) {
			intrusive_ptr<Surface> titleTex =
				FindPlugin()->GetTexture(PmlHashId(PML_RCO_TEX_TITLE_ICON));
			titleIconPlane->SetTexture(titleTex, 0, 0);
		}

		Plane *platformPlane = PmlFindChild<Plane>(item, PML_RCO_PLANE_PLATFORM_ICON);
		if (platformPlane != NULL) {
			int platformType = sceNpGetPlatformType(
				self->m_members.m_members[cellIdx].GetNpId());
			if (platformType == 2) {
				intrusive_ptr<Surface> platTex =
					FindPlugin()->GetTexture(PmlHashId(PML_RCO_TEX_PLATFORM_PS3));
				platformPlane->SetTexture(platTex, 0, 0);
			} else if (platformType == 3) {
				intrusive_ptr<Surface> platTex =
					FindPlugin()->GetTexture(PmlHashId(PML_RCO_TEX_PLATFORM_VITA));
				platformPlane->SetTexture(platTex, 0, 0);
			}
			if (titleText != NULL) {
				titleText->AddEventListener(
					Handler::CB_STATE_READY,
					new EventCBListener(OnTitleTextReady, self), false);
			}
		}
	}

	if (self->m_selectionCopy.type == 1) {
		CheckBox *checkBox = PmlFindChild<CheckBox>(item, PML_RCO_CHECK_BOX);
		if (checkBox != NULL) {
			if (self->m_members.m_members[cellIdx].IsPreselected() != 0) {
				checkBox->Hide(0xFF, NULL, NULL, 0.0f);
			} else if (self->m_members.m_members[cellIdx].IsSelected() != 0) {
				checkBox->SetCheck(true, 0.0f, false);
			} else {
				checkBox->SetCheck(false, 0.0f, false);
			}
		}
	}
}

void PmlListGui::OnItemDecide(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)event;

	PmlListGui *self = (PmlListGui *)userArg;
	if (self == NULL)
		return;

	Plugin *plugin = FindPlugin();
	if (plugin == NULL)
		return;

	Widget *root = plugin->PageRoot(self->GetPageId());
	if (root == NULL || handler == NULL)
		return;

	Widget *parent = ((Widget *)handler)->m_parent;
	if (parent == NULL || !parent->IsInherit(ListItem::TypeName()))
		return;

	ListItem *listItem = (ListItem *)parent;
	size_t cellIdx = (size_t)listItem->GetCellIndex();

	if (self->m_selectionCopy.type == 0) {
		PmlTypedEvent<PmlMemberInfo> ev(PML_EVENT_SINGLE_SELECT, -1, -1);
		ev.m_data = self->m_members.m_members[cellIdx];
		self->Notify(&ev);
	}

	if (self->m_selectionCopy.type == 1) {
		if (self->m_members.m_members[cellIdx].IsPreselected() != 0)
			return;

		Button *confirmBtn = PmlFindChild<Button>(root, PML_RCO_BTN_CONFIRM);
		if (confirmBtn == NULL)
			return;

		CheckBox *checkBox = PmlFindChild<CheckBox>(listItem, PML_RCO_CHECK_BOX);
		if (checkBox == NULL)
			return;

		if (checkBox->IsChecked()) {
			checkBox->SetCheck(false, 0.0f, false);
			self->m_members.m_members[cellIdx].SetSelected(0);
			--self->m_selectedCount;
			if (self->m_selectedCount - (SceInt32)self->m_selectionCopy.num == 0)
				confirmBtn->Disable(false);
		} else if (self->m_selectionCopy.maxNum != 0 &&
			   (SceUInt32)(self->m_selectedCount + 1) > self->m_selectionCopy.maxNum) {
			checkBox->SetCheck(false, 0.0f, false);
			wchar_t numBuf[4];
			sce_paf_memset(numBuf, 0, sizeof(numBuf));
			sce_paf_swprintf(numBuf, 4, L"%ld", self->m_selectionCopy.maxNum);
			const wchar_t *fmt = plugin->GetString(PmlHashId(PML_RCO_STR_MAX_SELECT));
			wstring msg = PmlFormatMessage(fmt, numBuf);

			CommonGuiMessageDialogParam dlgParam;
			dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
			dlgParam.title.format = msg;
			dlgParam.defaultButton = 0;
			dlgParam.modal = true;
			dlgParam.cancelButton = 0;
			dlgParam.handler = new PmlCloseDialogHandler();
			SceCommonGuiDialog_20B141F1(&dlgParam);
		} else {
			checkBox->SetCheck(true, 0.0f, false);
			self->m_members.m_members[cellIdx].SetSelected(1);
			++self->m_selectedCount;
			if (self->m_selectedCount > 0)
				confirmBtn->Enable(false);
		}
	}
}

void PmlListGui::OnTitleTextReady(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)event;

	PmlListGui *self = (PmlListGui *)userArg;
	if (self == NULL)
		return;

	Plugin *plugin = FindPlugin();
	if (plugin == NULL)
		return;

	Widget *root = plugin->PageRoot(self->GetPageId());
	if (root == NULL || handler == NULL)
		return;

	Widget *grandParent = ((Widget *)handler)->m_parent->m_parent;
	if (grandParent == NULL || !grandParent->IsInherit(ListItem::TypeName()))
		return;

	Text *textWidget = (Text *)handler;
	TextLayoutLineInfo lineInfo;
	if (textWidget->GetLineInfo(0, lineInfo) >= 0) {
		Widget *platIcon = textWidget->FindChild(PmlHashId(PML_RCO_PLANE_PLATFORM_ICON), 0);
		if (platIcon != NULL) {
			v4 pos(lineInfo.frame.extract_z() + 8.0f, 0.0f, 0.0f, 0.0f);
			platIcon->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			textWidget->DeleteEventCallback(Handler::CB_STATE_READY, NULL, NULL);
		}
	}
}

void PmlListGui::RebuildListViewCallback(void *arg)
{
	PmlListGui *self = (PmlListGui *)arg;
	if (self == NULL)
		return;

	Plugin *plugin = FindPlugin();
	if (plugin == NULL)
		return;

	Widget *root = plugin->PageRoot(self->GetPageId());
	if (root == NULL)
		return;

	ListView *listView = PmlFindChild<ListView>(root, PML_RCO_LIST_VIEW);
	if (listView == NULL)
		return;

	int32_t curNum = listView->GetCellNum(0);
	listView->DeleteCell(0, 0, (uint32_t)curNum);
	for (size_t i = 0; i < self->m_members.m_members.size(); ++i) {
		int32_t pos = listView->GetCellNum(0);
		listView->InsertCell(0, pos, 1);
	}
}

void PmlListGui::OnSendButton(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;

	PmlListGui *self = (PmlListGui *)userArg;
	if (self == NULL)
		return;

	PmlTypedEvent<PmlMemberList> ev(PML_EVENT_MULTI_SELECT, -1, -1);
	ev.m_data.m_members = self->m_members.m_members;
	self->Notify(&ev);
}
