/*
 * PmlPluginPageBase: shared PAF plugin/page lifecycle, event table wiring,
 * avatar surface application, and avatar job tracking for party_memberlist_plugin.
 */
#include "party_member_list_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::job;
using namespace paf::math;
using namespace paf::thread;
using namespace paf::ui;

const char paf::s_empty_name[] = "";

struct PmlPageEntry {
	uint32_t pageHash;
	PmlPluginPageBase *page;
};

static const v4 s_pmlPluginDefaultTint(0.6f, 0.6f, 0.6f, 1.0f);
static Widget *s_pmlOpenScene = NULL;
static list<PmlPageEntry> s_pmlPages;
static vector<PmlAvatarJob *> s_pmlAvatarJobs;

void PmlPluginPageBase::OnAvatarLoaded(const string &onlineId, SharedPtr<PmlAvatarJob> job)
{
	(void)onlineId;
	(void)job;
}

void PmlPluginPageBase::OnInitEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	OnPageInit(type, handler, event, userArg);
}

void PmlPluginPageBase::OnPageInit(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userArg;
}

void PmlPluginPageBase::OnEnterEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userArg;
}

void PmlPluginPageBase::OnExitEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userArg;
}

void PmlPluginPageBase::OnWidgetEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userArg;
}

void PmlEventPageBase::OnInitEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	Widget *scene = ((Widget *)handler)->m_scene;
	handler->AddEventListener(PML_CB_SCENE_ENTER,
				  new EventCBListener(PageEnterCallback, NULL), false);
	handler->AddEventListener(PML_CB_SCENE_EXIT,
				  new EventCBListener(PageExitCallback, NULL), false);

	m_events.clear();
	const PmlEventEntry *entry = GetEventTable();
	while (entry->handler != NULL) {
		AddEventEntry(scene, IDParam(s_empty_name, entry->idHash), entry->eventId,
			      entry->handler, entry->userArg);
		++entry;
	}
	OnPageInit(type, handler, event, userArg);
}

void PmlEventPageBase::OnWidgetEvent(int32_t type, Handler *handler, Event *event, void *userArg)
{
	uint32_t idHash = ((Widget *)handler)->m_name.GetIDHash();
	for (vector<PmlEventEntry>::iterator it = m_events.begin(); it != m_events.end(); ++it) {
		if (idHash == it->idHash && type == it->eventId) {
			PmlPluginPageBase *target = (PmlPluginPageBase *)GetEventTarget();
			(target->*(it->handler))(type, handler, event, userArg);
			return;
		}
	}
}

__attribute__((noinline)) void PmlPluginPageBase::RegisterChildEvent(Widget *root, IDParam id,
					   int32_t eventId, void *userArg)
{
	Widget *child = root->FindChild(id, 0);
	child->AddEventListener(eventId,
				new EventCBListener(ChildEventCallback, userArg), false);
}

__attribute__((noinline)) void PmlPluginPageBase::UnregisterChildEvent(Widget *root, IDParam id, int32_t eventId)
{
	Widget *child = root->FindChild(id, 0);
	child->DeleteEventCallback(eventId, ChildEventCallback, NULL);
}

void PmlEventPageBase::AddEventEntry(Widget *root, const IDParam &id, int32_t eventId,
				     PmlMemberEventHandler handler, void *userArg)
{
	uint32_t hash = id.GetIDHash();
	for (vector<PmlEventEntry>::iterator it = m_events.begin(); it != m_events.end(); ++it) {
		if (hash == it->idHash && eventId == it->eventId)
			return;
	}

	PmlEventEntry entry;
	entry.idHash = hash;
	entry.eventId = eventId;
	entry.handler = handler;
	entry.userArg = userArg;
	m_events.push_back(entry);

	PmlPluginPageBase::RegisterChildEvent(root, id, eventId, userArg);
}

void PmlEventPageBase::RemoveEventById(Widget *root, const IDParam &id)
{
	vector<PmlEventEntry>::iterator it = m_events.begin();
	while (it != m_events.end()) {
		if (id.GetIDHash() == it->idHash) {
			PmlPluginPageBase::UnregisterChildEvent(root, id, it->eventId);
			it = m_events.erase(it);
		} else {
			++it;
		}
	}
}

void PmlEventPageBase::RemoveEventEntry(Widget *root, const IDParam &id, int32_t eventId)
{
	for (vector<PmlEventEntry>::iterator it = m_events.begin(); it != m_events.end(); ++it) {
		if (id.GetIDHash() == it->idHash && eventId == it->eventId) {
			m_events.erase(it);
			break;
		}
	}
	PmlPluginPageBase::UnregisterChildEvent(root, id, eventId);
}

void PmlPluginPageBase::RequestAvatar(const string &onlineId)
{
	RMutex::main_thread_mutex.Lock();
	for (vector<PmlAvatarJob *>::iterator it = s_pmlAvatarJobs.begin();
	     it != s_pmlAvatarJobs.end(); ++it) {
		if ((*it)->m_onlineId == onlineId && !(*it)->IsCanceled()) {
			RMutex::main_thread_mutex.Unlock();
			return;
		}
	}

	PmlAvatarJob *rawJob = new PmlAvatarJob(onlineId.c_str());
	SharedPtr<PmlAvatarJob> jobPtr(rawJob);
	s_pmlAvatarJobs.push_back(rawJob);
	rawJob->SetFinishCallback(AvatarFinishCallback, this);
	rawJob->SetSelfRef(jobPtr);
	SharedPtr<JobItem> basePtr(jobPtr);
	PmlAvatarQueue::GetQueue()->Enqueue(basePtr);
	RMutex::main_thread_mutex.Unlock();
}

void PmlPluginPageBase::CancelAvatar(const string &onlineId)
{
	RMutex::main_thread_mutex.Lock();
	for (vector<PmlAvatarJob *>::iterator it = s_pmlAvatarJobs.begin();
	     it != s_pmlAvatarJobs.end(); ++it) {
		if ((*it)->m_onlineId == onlineId) {
			(*it)->Cancel();
			break;
		}
	}
	RMutex::main_thread_mutex.Unlock();
}

Plugin *PmlPluginPageBase::FindPlugin()
{
	return Plugin::Find("party_memberlist_plugin");
}

PmlResult PmlPluginPageBase::OpenPlugin()
{
	PmlResult res;
	return res;
}

PmlResult PmlPluginPageBase::ClosePlugin()
{
	PmlResult res;
	s_pmlOpenScene = NULL;
	return res;
}

void PmlPluginPageBase::AvatarFinishCallback(SceInt32 result,
					     SharedPtr<PmlAvatarJob> job,
					     void *userArg)
{
	(void)result;
	PmlAvatarJob *avatarJob = job.get();
	if (avatarJob == NULL || userArg == NULL)
		return;
	if (Plugin::Find("party_memberlist_plugin") == NULL)
		return;

	RMutex::main_thread_mutex.Lock();
	vector<PmlAvatarJob *>::iterator jit = s_pmlAvatarJobs.begin();
	while (jit != s_pmlAvatarJobs.end()) {
		if ((*jit)->m_onlineId == avatarJob->m_onlineId)
			jit = s_pmlAvatarJobs.erase(jit);
		else
			++jit;
	}

	if (s_pmlPages.size() == 0) {
		if (intrusive_ptr<Surface>(avatarJob->m_avatarSurface).get() != NULL) {
			intrusive_ptr<Surface> ref = avatarJob->m_avatarSurface;
			ref->Release();
		}
	} else {
		for (list<PmlPageEntry>::iterator pit = s_pmlPages.begin();
		     pit != s_pmlPages.end(); ++pit) {
			pit->page->OnAvatarLoaded(avatarJob->m_onlineId, job);
		}
	}
	RMutex::main_thread_mutex.Unlock();
}

void PmlPluginPageBase::ApplyAvatarSurface(intrusive_ptr<Surface> avatar,
					   uint64_t panelColor,
					   intrusive_ptr<Surface> panel,
					   Plane *avatarPlane,
					   Button *itemButton,
					   Plane *panelPlane)
{
	if (avatarPlane == NULL)
		return;

	Plugin *plugin = Plugin::Find("party_memberlist_plugin");
	if (plugin == NULL)
		return;

	if (avatar.get() != NULL)
		avatarPlane->SetTexture(avatar, 0, 0);

	float r = (float)((panelColor >> 24) & 0xFFU) / 255.0f;
	float g = (float)((panelColor >> 16) & 0xFFU) / 255.0f;
	float b = (float)((panelColor >> 8) & 0xFFU) / 255.0f;
	float a = (float)(panelColor & 0xFFU) / 255.0f;
	v4 color(r, g, b, a);

	if (itemButton != NULL && panelPlane != NULL) {
		if (panelColor != 0)
			itemButton->SetColor(color, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		if (panel.get() != NULL) {
			panelPlane->SetTexture(panel, 0, 0);
			intrusive_ptr<Surface> maskTex =
				plugin->GetTexture(PmlHashId(PML_RCO_TEX_PANEL_MASK));
			panelPlane->SetTexture(maskTex, 0, 1);
			panelPlane->Show(0xFF, NULL, NULL, 0.0f);
		} else {
			panelPlane->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}
}

void PmlPluginPageBase::ReplaceNewlines(wstring &text)
{
	size_t len = text.size();
	for (size_t i = 0; i < len; ++i) {
		if (text[i] == L'\n')
			text[i] = L' ';
	}
}

PmlResult PmlPluginPageBase::OpenPage(PmlPluginPageBase *page)
{
	PmlResult res;
	IDParam pageId = page->GetPageId();

	PmlPageEntry entry;
	entry.pageHash = pageId.GetIDHash();
	entry.page = page;
	s_pmlPages.push_back(entry);

	Plugin *plugin = Plugin::Find("party_memberlist_plugin");
	if (plugin == NULL)
		return res;

	RMutex::main_thread_mutex.Lock();
	{
		InitEventFunctionEntry entries[2] = {
			{ pageId, PageInitCallback },
			{ IDParam(), NULL },
		};
		plugin->SetInitEventHandler(entries);

		Plugin::PageOpenParam openParam;
		openParam.event_handler_table = NULL;
		openParam.transition_type = Plugin::TransitionType_SlideFromBottom;

		Widget *scene = plugin->PageOpen(pageId, openParam);
		s_pmlOpenScene = scene;
		if (scene != NULL)
			ScePafWidget_42C5A4D4(scene, 0, 0);
	}
	RMutex::main_thread_mutex.Unlock();
	return res;
}

PmlResult PmlPluginPageBase::ClosePage(PmlPluginPageBase *page)
{
	PmlResult res;
	IDParam pageId = page->GetPageId();

	for (list<PmlPageEntry>::iterator it = s_pmlPages.begin(); it != s_pmlPages.end(); ++it) {
		if (it->pageHash == pageId.GetIDHash()) {
			s_pmlPages.erase(it);
			break;
		}
	}

	PmlAvatarQueue::CancelAll();

	Plugin *plugin = Plugin::Find("party_memberlist_plugin");
	if (plugin != NULL) {
		RMutex::main_thread_mutex.Lock();
		{
			Plugin::PageCloseParam closeParam;
			closeParam.transition_type = Plugin::TransitionType_SlideFromBottom;
			plugin->PageClose(pageId, closeParam);
			s_pmlAvatarJobs.clear();
		}
		RMutex::main_thread_mutex.Unlock();
	}
	return res;
}

void PmlPluginPageBase::PageInitCallback(int32_t type, Handler *handler,
					 Event *event, void *userArg)
{
	uint32_t hash = ((Widget *)handler)->m_name.GetIDHash();
	for (list<PmlPageEntry>::iterator it = s_pmlPages.begin(); it != s_pmlPages.end(); ++it) {
		if (it->pageHash == hash)
			it->page->OnInitEvent(type, handler, event, userArg);
	}
}

void PmlPluginPageBase::PageEnterCallback(int32_t type, Handler *handler,
					  Event *event, void *userArg)
{
	uint32_t hash = ((Widget *)handler)->m_name.GetIDHash();
	for (list<PmlPageEntry>::iterator it = s_pmlPages.begin(); it != s_pmlPages.end(); ++it) {
		if (it->pageHash == hash)
			it->page->OnEnterEvent(type, handler, event, userArg);
	}
}

void PmlPluginPageBase::ChildEventCallback(int32_t type, Handler *handler,
					   Event *event, void *userArg)
{
	uint32_t hash = ((Widget *)handler)->m_scene->m_name.GetIDHash();
	for (list<PmlPageEntry>::iterator it = s_pmlPages.begin(); it != s_pmlPages.end(); ++it) {
		if (it->pageHash == hash) {
			it->page->OnWidgetEvent(type, handler, event, userArg);
			return;
		}
	}
}

void PmlPluginPageBase::PageExitCallback(int32_t type, Handler *handler,
					 Event *event, void *userArg)
{
	uint32_t hash = ((Widget *)handler)->m_name.GetIDHash();
	for (list<PmlPageEntry>::iterator it = s_pmlPages.begin(); it != s_pmlPages.end(); ++it) {
		if (it->pageHash == hash)
			it->page->OnExitEvent(type, handler, event, userArg);
	}
}
