/*
 * Debug settings — DebugCoredumpSettingsPage, DebugCoredumpListPage, CoreDumpManager
 * (0x810451a0..0x81046c00, 0x81047208..0x810487f8 CEX;
 *  TOOL adds 0x81048b58..0x81048e66 id_coredump_uploader_*).
 */
#include "debug_settings_plugin.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <job/job.h>
#include <thread/thread.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <buffer/buffer.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include <widget/w_progress_bar.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <registry_data_accessor.h>
#include <element_types.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <vshbridge.h>

extern "C" {
int vshCheckMemoryCard(int slot);
}

#define DEBUG_VSH_MOUNT_IMC0            0xD00
#define DEBUG_ERROR_VALIDATION_FAILED   ((SceInt32)0x8010084C)
#define DEBUG_MSG_PLEASE_WAIT           0x9F328FA0u
#define DEBUG_MSG_COPYING               0x59731C98u
#define DEBUG_MSG_CLEAR_ALL             0x47611287u
#define DEBUG_MSG_SELECT_ALL            0x969EBB29u
#define DEBUG_MSG_NO_ITEM               0x0F8F82B4u
#define DEBUG_MSG_DELETE                0xF1811D32u
#define DEBUG_MSG_COPY                  0xFC1F228Fu
#define DEBUG_MSG_CANCEL                0xADCD9ADFu
#define DEBUG_SOUND_CANCEL              0xC17D7980u
#define DEBUG_SOUND_ENTER               0x20413274u
#define DEBUG_ID_LIST_VIEW              0x90531F74u
#define DEBUG_TEMPLATE_CHECKBOX         0xF26D3A44u
#define DEBUG_ID_CHECKBOX_ITEM          0x88EC20EFu
#define DEBUG_EVENT_CHECKBOX_CHANGED    0x10000008
#if FW_TYPE_TOOL
#define DEBUG_MSG_UPLOADER_URL_CONFIRM  0x5225D0B2u
#endif

static const char *s_coredumpExecId = "coredump_exec";
static const char *s_coredumpCancelId = "coredump_cancel";
static const char *s_coredumpSelectAllId = "coredump_select_all";
static char s_coredumpItemIdBuf[0x20];

/* =========================================================================
 * CoreDumpManager & JobItems
 * ========================================================================= */

struct CoreDumpEntry {
	bool selected;
	paf::string name;
};

static void coreDumpPowerTick(void *userData)
{
	(void)userData;
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

class CoreDumpJobBase : public paf::job::JobItem {
public:
	CoreDumpJobBase(const char *name)
		: paf::job::JobItem(name, NULL),
		  m_waitDialogId(-1), m_progressDialogId(-1),
		  m_totalBytes(0), m_copiedBytes(0)
	{
		paf::common::MainThreadCallList::Register(coreDumpPowerTick, NULL);
	}

	virtual ~CoreDumpJobBase() {}
	virtual SceInt32 Run(void) { return 0; }
	virtual void Finish(SceInt32) {}

protected:
	void openWaitDialog(void)
	{
		paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
		paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_PLEASE_WAIT)));
		paf::wstring title;
		m_waitDialogId = SceCommonGuiDialog_6CE14F66(
			plugin, title, msg, &SceCommonGuiDialog_2A68B4A4, NULL, NULL);
	}

	void openProgressDialog(SceUInt32 msgHash)
	{
		paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
		m_totalBytes = 0;
		m_copiedBytes = 0;
		paf::wstring msg(plugin->GetString(paf::IDParam(msgHash)));
		paf::wstring title;
		m_progressDialogId = SceCommonGuiDialog_FA31832E(
			plugin, title, msg, &SceCommonGuiDialog_A0E0A437, 0);
	}

	void addProgressBytes(SceUInt32 bytes)
	{
		if (m_progressDialogId >= 0 && m_totalBytes != 0) {
			m_copiedBytes += bytes;
			paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_progressDialogId, 18);
			paf::ui::ProgressBar *bar = NULL;
			if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName()))
				bar = static_cast<paf::ui::ProgressBar *>(
					SceCommonGuiDialog_8947FC23(m_progressDialogId, 18));
			if (bar != NULL) {
				float pct = (static_cast<float>(m_copiedBytes) * 100.0f) /
					    static_cast<float>(m_totalBytes);
				bar->SetValueAsync(pct, true, paf::ui::ProgressBar::BAR_FORE);
			}
		}
	}

	void calcTotalCopySize(void)
	{
		paf::LocalFileStat st;
		m_totalBytes = 0;
		for (SceUInt32 i = 0; i < m_files.size(); ++i) {
			char path[0x100];
			sce_paf_snprintf(path, sizeof(path), "%s/%s", "imc0:data", m_files[i].c_str());
			path[sizeof(path) - 1] = '\0';
			if (paf::LocalFile::Getstat(path, &st) == 0)
				m_totalBytes += static_cast<SceUInt32>(st.st_size);
		}
	}

	paf::vector<paf::string> m_files;
	SceInt32 m_waitDialogId;
	SceInt32 m_progressDialogId;
	SceUInt32 m_totalBytes;
	SceUInt32 m_copiedBytes;
};

class CoreDumpLoadJob : public CoreDumpJobBase {
public:
	typedef void (*Callback)(SceInt32 err, const paf::vector<paf::string> &files, void *userData);

	CoreDumpLoadJob(Callback cb, void *userData);

	virtual ~CoreDumpLoadJob() {}

	static bool isCoreDumpFile(const char *name)
	{
		SceSize len = sce_paf_strlen(name);
		SceSize prefixLen = sce_paf_strlen("psp2core-");
		SceSize suffixLen = sce_paf_strlen("psp2dmp");
		if (len < prefixLen + suffixLen + 1)
			return false;
		if (sce_paf_strncmp(name, "psp2core-", prefixLen) != 0)
			return false;
		return sce_paf_strncmp(name + len - suffixLen, "psp2dmp", suffixLen) == 0;
	}

	virtual SceInt32 Run(void)
	{
		paf::Dir dir;
		paf::DirEnt ent;
		const char *dirPath = "imc0:data";
		bool mountedImc = true;

		if (vshIoMount(DEBUG_VSH_MOUNT_IMC0, NULL, 2, 0, 0, 0) != 0) {
			dirPath = "ux0:data";
			mountedImc = false;
		}
		if (!paf::LocalFile::Exists(dirPath))
			return (SceInt32)0x80010002;

		SceInt32 ret = dir.Open(dirPath);
		if (ret >= 0) {
			while (dir.Read(&ent) == 0) {
				if (ent.type == paf::DirEnt::Type_File && isCoreDumpFile(ent.name.c_str()))
					m_files.push_back(ent.name);
			}
			dir.Close();
		}
		if (mountedImc)
			vshIoUmount(DEBUG_VSH_MOUNT_IMC0, 1, 0, 0);
		paf::thread::Sleep(500);
		return ret;
	}

	virtual void Finish(SceInt32 result)
	{
		paf::common::MainThreadCallList::Unregister(coreDumpPowerTick, NULL);
		if (m_waitDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_waitDialogId);
			m_waitDialogId = -1;
		}
		if (m_callback != NULL)
			m_callback(result, m_files, m_userData);
	}

private:
	Callback m_callback;
	void *m_userData;
};

class CoreDumpCopyJob : public CoreDumpJobBase {
public:
	typedef void (*Callback)(SceInt32 err, void *userData);

	CoreDumpCopyJob(const paf::vector<paf::string> &files, Callback cb, void *userData);

	virtual ~CoreDumpCopyJob() {}

	SceInt32 copySingleFile(const char *srcPath, const char *dstPath)
	{
		paf::LocalFile srcFile;
		paf::LocalFile dstFile;
		paf::LocalFileStat st;

		SceInt32 ret = paf::LocalFile::Getstat(srcPath, &st);
		if (ret != 0)
			return ret;

		paf::common::SharedPtr<paf::Buffer> buf = paf::MallocBuffer::Allocate(0x2000);
		if (buf.get() == NULL)
			return -1;

		paf::LocalFile::OpenArg arg;
		arg.file_type = 1;
		arg.filename = srcPath;
		arg.flag = SCE_O_RDONLY;
		arg.mode = st.st_mode;
		ret = srcFile.Open(&arg);
		if (ret == 0) {
			arg.filename = dstPath;
			arg.flag = SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC;
			arg.mode = 0606;
			ret = dstFile.Open(&arg);
			if (ret == 0) {
				SceUInt64 remain = srcFile.GetFileSize();
				SceUInt64 writtenLast = 0;
				for (;;) {
					remain = (remain >= writtenLast) ? (remain - writtenLast) : 0;
					SceSize toRead = (remain > 0x2000) ? 0x2000 : static_cast<SceSize>(remain);
					SceInt32 nread = srcFile.Read(buf->GetAddr(), toRead);
					if (nread == 0)
						break;
					if (nread < 0) {
						ret = nread;
						break;
					}
					SceInt32 nwritten = dstFile.Write(buf->GetAddr(), nread);
					if (nwritten < 0) {
						ret = nwritten;
						break;
					}
					writtenLast = static_cast<SceUInt64>(nwritten);
					addProgressBytes(static_cast<SceUInt32>(nwritten));
				}
			}
		}
		if (ret >= 0)
			dstFile.Flush();
		srcFile.Close();
		dstFile.Close();
		return ret;
	}

	virtual SceInt32 Run(void)
	{
		if (vshIoMount(DEBUG_VSH_MOUNT_IMC0, NULL, 2, 0, 0, 0) != 0)
			return (SceInt32)0x80010013;

		calcTotalCopySize();
		for (SceUInt32 i = 0; i < m_files.size(); ++i) {
			char srcPath[0x100];
			char dstPath[0x100];
			sce_paf_snprintf(srcPath, sizeof(srcPath), "%s/%s", "imc0:data", m_files[i].c_str());
			srcPath[sizeof(srcPath) - 1] = '\0';
			sce_paf_snprintf(dstPath, sizeof(dstPath), "%s/%s", "ux0:data", m_files[i].c_str());
			dstPath[sizeof(dstPath) - 1] = '\0';
			SceInt32 err = copySingleFile(srcPath, dstPath);
			paf::thread::Sleep(500);
			if (err != 0)
				break;
		}
		vshIoUmount(DEBUG_VSH_MOUNT_IMC0, 1, 0, 0);
		return 0;
	}

	virtual void Finish(SceInt32 result)
	{
		paf::common::MainThreadCallList::Unregister(coreDumpPowerTick, NULL);
		if (m_progressDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_progressDialogId);
			m_progressDialogId = -1;
		}
		if (m_callback != NULL)
			m_callback(result, m_userData);
	}

private:
	Callback m_callback;
	void *m_userData;
};

class CoreDumpDeleteJob : public CoreDumpJobBase {
public:
	typedef void (*Callback)(SceInt32 err, void *userData);

	CoreDumpDeleteJob(const paf::vector<paf::string> &files, Callback cb, void *userData);

	virtual ~CoreDumpDeleteJob() {}

	virtual SceInt32 Run(void)
	{
		const char *dirPath = "imc0:data";
		bool mountedImc = true;
		if (vshIoMount(DEBUG_VSH_MOUNT_IMC0, NULL, 2, 0, 0, 0) != 0) {
			dirPath = "ux0:data";
			mountedImc = false;
		}
		for (SceUInt32 i = 0; i < m_files.size(); ++i) {
			char path[0x100];
			sce_paf_snprintf(path, sizeof(path), "%s/%s", dirPath, m_files[i].c_str());
			path[sizeof(path) - 1] = '\0';
			SceInt32 err = sceIoRemove(path);
			paf::thread::Sleep(500);
			if (err != 0)
				break;
		}
		if (mountedImc)
			vshIoUmount(DEBUG_VSH_MOUNT_IMC0, 1, 0, 0);
		return 0;
	}

	virtual void Finish(SceInt32 result)
	{
		paf::common::MainThreadCallList::Unregister(coreDumpPowerTick, NULL);
		if (m_waitDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_waitDialogId);
			m_waitDialogId = -1;
		}
		if (m_callback != NULL)
			m_callback(result, m_userData);
	}

private:
	Callback m_callback;
	void *m_userData;
};

CoreDumpLoadJob::CoreDumpLoadJob(Callback cb, void *userData)
	: CoreDumpJobBase("CoreDumpLoad"), m_callback(cb), m_userData(userData)
{
	m_files.clear();
	openWaitDialog();
}

CoreDumpCopyJob::CoreDumpCopyJob(const paf::vector<paf::string> &files, Callback cb, void *userData)
	: CoreDumpJobBase("CoreDumpCopy"), m_callback(cb), m_userData(userData)
{
	m_files.clear();
	for (SceUInt32 i = 0; i < files.size(); ++i)
		m_files.push_back(files[i]);
	openProgressDialog(DEBUG_MSG_COPYING);
}

CoreDumpDeleteJob::CoreDumpDeleteJob(const paf::vector<paf::string> &files, Callback cb, void *userData)
	: CoreDumpJobBase("CoreDumpDelete"), m_callback(cb), m_userData(userData)
{
	m_files.clear();
	for (SceUInt32 i = 0; i < files.size(); ++i)
		m_files.push_back(files[i]);
	openWaitDialog();
}

class CoreDumpManager {
public:
	typedef void (*DoneCallback)(SceInt32 err, void *userData);

	static CoreDumpManager *instance(void)
	{
		if (s_instance == NULL)
			s_instance = new CoreDumpManager();
		return s_instance;
	}

	CoreDumpManager() : m_callback(NULL), m_userData(NULL) {}

	void clearEntries(void)
	{
		for (SceUInt32 i = 0; i < m_entries.size(); ++i) {
			if (m_entries[i] != NULL)
				delete m_entries[i];
		}
		m_entries.clear();
	}

	void startLoad(DoneCallback cb, void *userData)
	{
		m_callback = cb;
		m_userData = userData;
		clearEntries();
		paf::common::SharedPtr<paf::job::JobItem> job(
			new CoreDumpLoadJob(onLoadFinishedStatic, this));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}

	void startCopy(DoneCallback cb, void *userData)
	{
		m_callback = cb;
		m_userData = userData;
		paf::vector<paf::string> selected;
		for (SceUInt32 i = 0; i < m_entries.size(); ++i) {
			if (m_entries[i]->selected)
				selected.push_back(m_entries[i]->name);
		}
		paf::common::SharedPtr<paf::job::JobItem> job(
			new CoreDumpCopyJob(selected, onOpFinishedStatic, this));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}

	void startDelete(DoneCallback cb, void *userData)
	{
		m_callback = cb;
		m_userData = userData;
		paf::vector<paf::string> selected;
		for (SceUInt32 i = 0; i < m_entries.size(); ++i) {
			if (m_entries[i]->selected)
				selected.push_back(m_entries[i]->name);
		}
		paf::common::SharedPtr<paf::job::JobItem> job(
			new CoreDumpDeleteJob(selected, onOpFinishedStatic, this));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}

	SceInt32 getCount(void) const { return static_cast<SceInt32>(m_entries.size()); }

	paf::string getName(SceInt32 idx) const
	{
		if (idx >= 0 && static_cast<SceUInt32>(idx) < m_entries.size())
			return m_entries[idx]->name;
		return paf::string("");
	}

	void setSelected(SceInt32 idx, bool sel)
	{
		if (idx >= 0 && static_cast<SceUInt32>(idx) < m_entries.size())
			m_entries[idx]->selected = sel;
	}

	void setAllSelected(bool sel)
	{
		for (SceUInt32 i = 0; i < m_entries.size(); ++i)
			m_entries[i]->selected = sel;
	}

	bool isSelected(SceInt32 idx) const
	{
		if (idx >= 0 && static_cast<SceUInt32>(idx) < m_entries.size())
			return m_entries[idx]->selected;
		return false;
	}

	SceInt32 getSelectedCount(void) const
	{
		SceInt32 count = 0;
		for (SceUInt32 i = 0; i < m_entries.size(); ++i) {
			if (m_entries[i]->selected)
				++count;
		}
		return count;
	}

	bool canCopy(void) const
	{
		if (vshCheckMemoryCard(1) != 0 || vshCheckMemoryCard(2) != 0 ||
		    vshIoMount(DEBUG_VSH_MOUNT_IMC0, NULL, 2, 0, 0, 0) != 0)
			return false;
		vshIoUmount(DEBUG_VSH_MOUNT_IMC0, 1, 0, 0);
		return true;
	}

	bool canDelete(void) const
	{
		return vshCheckMemoryCard(1) == 0;
	}

private:
	static void onLoadFinishedStatic(SceInt32 err, const paf::vector<paf::string> &files, void *userData)
	{
		static_cast<CoreDumpManager *>(userData)->onLoadFinished(err, files);
	}

	static void onOpFinishedStatic(SceInt32 err, void *userData)
	{
		CoreDumpManager *self = static_cast<CoreDumpManager *>(userData);
		if (self->m_callback != NULL)
			self->m_callback(err, self->m_userData);
	}

	void onLoadFinished(SceInt32 err, const paf::vector<paf::string> &files)
	{
		if (err == 0) {
			for (SceUInt32 i = 0; i < files.size(); ++i) {
				CoreDumpEntry *entry = new CoreDumpEntry();
				entry->name = files[i];
				entry->selected = false;
				m_entries.push_back(entry);
			}
		}
		if (m_callback != NULL)
			m_callback(err, m_userData);
	}

	static CoreDumpManager *s_instance;
	paf::vector<CoreDumpEntry *> m_entries;
	DoneCallback m_callback;
	void *m_userData;
};

CoreDumpManager *CoreDumpManager::s_instance = NULL;

/* =========================================================================
 * DebugCoredumpSettingsPage
 * ========================================================================= */

#if FW_TYPE_TOOL
static void onUploaderUrlConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(userData);
	paf::wstring label;
	if (widget != NULL)
		widget->GetString(label);
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(label, &utf8);
		SceSystemSettingsCore_51A8F9FA()->setString("/CONFIG/COREDUMP/UPLOADER/url", utf8.c_str());
		UIManager::reloadElement("id_coredump_uploader_url", false);
	} else {
		UIManager::reloadElement("id_coredump_uploader_url", false);
	}
}

static void showUploaderUrlConfirmDialog(paf::ui::Widget *widget)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_UPLOADER_URL_CONFIRM)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
				    onUploaderUrlConfirm, widget);
}
#endif

DebugCoredumpSettingsPage::DebugCoredumpSettingsPage() {}
DebugCoredumpSettingsPage::~DebugCoredumpSettingsPage() {}

bool DebugCoredumpSettingsPage::onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible)
{
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strncmp(elementId, "id_coredump_uploader_", 21) != 0)
		return false;
	if (sce_paf_strcmp(elementId + 21, "enable") != 0) {
		SceInt32 enable = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/COREDUMP/UPLOADER/enable_flag", &enable);
		if (enable == 0)
			*outVisible = false;
	}
	return true;
#else
	(void)elementId;
	(void)outVisible;
	return false;
#endif
}

bool DebugCoredumpSettingsPage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_coredump_uploader") == 0 ||
	    sce_paf_strcmp(elementId, "id_coredump_cr") == 0 ||
	    sce_paf_strcmp(elementId, "id_coredump_copy") == 0 ||
	    sce_paf_strcmp(elementId, "id_coredump_delete") == 0) {
		debugAdjustButtonLayout(widget);
		return true;
	}
	return false;
}

bool DebugCoredumpSettingsPage::onSetValue(SceInt32 *outErr, const char *elementId,
					   const char *value, paf::ui::Widget *widget)
{
	(void)value;
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_coredump_uploader_url") != 0)
		return false;
	showUploaderUrlConfirmDialog(widget);
	*outErr = DEBUG_ERROR_VALIDATION_FAILED;
	return true;
#else
	(void)elementId;
	(void)widget;
	return false;
#endif
}

bool DebugCoredumpSettingsPage::onUpdateValue(SceInt32 *outErr, const char *elementId,
					      const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_coredump_uploader_enable") != 0)
		return false;
	UIManager::reloadPage(false, NULL);
	return true;
#else
	(void)elementId;
	return false;
#endif
}

/* =========================================================================
 * DebugCoredumpListPage
 * ========================================================================= */

DebugCoredumpListPage::DebugCoredumpListPage()
	: m_scene(NULL), m_mode("")
{
}

DebugCoredumpListPage::~DebugCoredumpListPage() {}

void DebugCoredumpListPage::onLoadCompleteStatic(SceInt32 err, void *userData)
{
	static_cast<DebugCoredumpListPage *>(userData)->onLoadComplete(err);
}

void DebugCoredumpListPage::onOpCompleteStatic(SceInt32 err, void *userData)
{
	(void)userData;
	if (err != 0)
		debugShowErrorDialog(err);
	UIManager::backToPage(NULL, false);
}

void DebugCoredumpListPage::onCheckBoxChanged(SceInt32 eventId, paf::ui::Handler *handler,
					      paf::ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	DebugCoredumpListPage *self = static_cast<DebugCoredumpListPage *>(userData);
	paf::ui::CheckBox *cb = NULL;
	if (handler != NULL &&
	    static_cast<paf::ui::Widget *>(handler)->IsInherit(paf::ui::CheckBox::TypeName()))
		cb = static_cast<paf::ui::CheckBox *>(handler);
	paf::string name = cb->m_name.GetID();
	bool checked = cb->IsChecked();
	SceInt32 idx = sce_paf_atoi(name.c_str() + sce_paf_strlen("coredump_item_"));
	CoreDumpManager::instance()->setSelected(idx, checked);
	self->updateFooterButtons();
}

bool DebugCoredumpListPage::onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	if ((sce_paf_strcmp(pageId, "coredump_copy") != 0 &&
	     sce_paf_strcmp(pageId, "coredump_delete") != 0) ||
	    mode != 0)
		return false;

	if (sce_paf_strcmp(pageId, "coredump_copy") == 0)
		m_mode = "copy";
	else
		m_mode = "delete";

	m_scene = scene;
	CoreDumpManager::instance()->startLoad(onLoadCompleteStatic, this);
	return true;
}

bool DebugCoredumpListPage::onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_coredump_copy") == 0) {
		*outVisible = (*outVisible && CoreDumpManager::instance()->canCopy());
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_coredump_delete") == 0) {
		*outVisible = (*outVisible && CoreDumpManager::instance()->canDelete());
		return true;
	}
	if (sce_paf_strcmp(elementId, "coredump_copy_panel") == 0 ||
	    sce_paf_strcmp(elementId, "coredump_delete_panel") == 0) {
		*outVisible = false;
		return true;
	}
	return false;
}

bool DebugCoredumpListPage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strncmp(elementId, "coredump_item_", 14) == 0) {
		paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
		paf::Plugin::TemplateOpenParam openParam;
		plugin->TemplateOpen(widget, paf::IDParam(DEBUG_TEMPLATE_CHECKBOX), openParam);
		paf::ui::Widget *cb = widget->FindChild(paf::IDParam(DEBUG_ID_CHECKBOX_ITEM), 0);
		cb->SetName(paf::IDParam(elementId));
		cb->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		cb->AddEventListener(DEBUG_EVENT_CHECKBOX_CHANGED,
				     new paf::ui::EventCBListener(onCheckBoxChanged, this),
				     false);
	}
	return false;
}

void DebugCoredumpListPage::updateFooterButtons(void)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	CoreDumpManager *mgr = CoreDumpManager::instance();

	paf::ui::Button *execBtn = NULL;
	if (m_scene->FindChild(paf::IDParam(s_coredumpExecId), 0) != NULL) {
		paf::ui::Widget *w = m_scene->FindChild(paf::IDParam(s_coredumpExecId), 0);
		if (w->IsInherit(paf::ui::Button::TypeName()))
			execBtn = static_cast<paf::ui::Button *>(
				m_scene->FindChild(paf::IDParam(s_coredumpExecId), 0));
	}
	if (mgr->getSelectedCount() > 0 && mgr->getCount() > 0)
		execBtn->Enable(false);
	else
		execBtn->Disable(false);

	paf::ui::Button *selAllBtn = NULL;
	if (m_scene->FindChild(paf::IDParam(s_coredumpSelectAllId), 0) != NULL) {
		paf::ui::Widget *w = m_scene->FindChild(paf::IDParam(s_coredumpSelectAllId), 0);
		if (w->IsInherit(paf::ui::Button::TypeName()))
			selAllBtn = static_cast<paf::ui::Button *>(
				m_scene->FindChild(paf::IDParam(s_coredumpSelectAllId), 0));
	}
	if (mgr->getCount() > 0)
		selAllBtn->Enable(false);
	else
		selAllBtn->Disable(false);

	if (mgr->getSelectedCount() == mgr->getCount()) {
		m_selectAllMode = false;
		selAllBtn->SetString(paf::wstring(plugin->GetString(paf::IDParam(DEBUG_MSG_CLEAR_ALL))));
	} else {
		m_selectAllMode = true;
		selAllBtn->SetString(paf::wstring(plugin->GetString(paf::IDParam(DEBUG_MSG_SELECT_ALL))));
	}
}

void DebugCoredumpListPage::setItemChecked(SceInt32 index, bool checked)
{
	paf::ui::ListView *listView = NULL;
	if (m_scene->FindChild(paf::IDParam(DEBUG_ID_LIST_VIEW), 0) != NULL) {
		paf::ui::Widget *w = m_scene->FindChild(paf::IDParam(DEBUG_ID_LIST_VIEW), 0);
		if (w->IsInherit(paf::ui::ListView::TypeName()))
			listView = static_cast<paf::ui::ListView *>(
				m_scene->FindChild(paf::IDParam(DEBUG_ID_LIST_VIEW), 0));
	}
	paf::ui::Widget *listItem = listView->GetListItem(0, index);
	sce_paf_snprintf(s_coredumpItemIdBuf, sizeof(s_coredumpItemIdBuf), "coredump_item_%d", index);
	paf::ui::Widget *itemWidget = listItem->FindChild(paf::IDParam(s_coredumpItemIdBuf), 0);
	if (itemWidget != NULL) {
		sce_paf_snprintf(s_coredumpItemIdBuf, sizeof(s_coredumpItemIdBuf), "coredump_item_%d", index);
		if (itemWidget->FindChild(paf::IDParam(s_coredumpItemIdBuf), 0) != NULL) {
			sce_paf_snprintf(s_coredumpItemIdBuf, sizeof(s_coredumpItemIdBuf), "coredump_item_%d", index);
			paf::ui::Widget *w = itemWidget->FindChild(paf::IDParam(s_coredumpItemIdBuf), 0);
			if (w->IsInherit(paf::ui::CheckBox::TypeName())) {
				sce_paf_snprintf(s_coredumpItemIdBuf, sizeof(s_coredumpItemIdBuf), "coredump_item_%d", index);
				paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(
					itemWidget->FindChild(paf::IDParam(s_coredumpItemIdBuf), 0));
				if (cb != NULL)
					cb->SetCheck(checked, 0.0f, false);
			}
		}
	}
}

bool DebugCoredumpListPage::onSetValue(SceInt32 *outErr, const char *elementId,
				       const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_coredump_copy") == 0) {
		UIManager::open("debug_settings.xml", "coredump_copy", 0);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_coredump_delete") == 0) {
		UIManager::open("debug_settings.xml", "coredump_delete", 0);
		return true;
	}
	if (sce_paf_strncmp(elementId, "coredump_item_", 14) == 0) {
		CoreDumpManager *mgr = CoreDumpManager::instance();
		SceInt32 idx = sce_paf_atoi(elementId + sce_paf_strlen("coredump_item_"));
		bool nextSel = !mgr->isSelected(idx);
		mgr->setSelected(idx, nextSel);
		setItemChecked(idx, nextSel);
		updateFooterButtons();
		return true;
	}
	if (sce_paf_strcmp(elementId, s_coredumpSelectAllId) == 0) {
		bool target = m_selectAllMode;
		*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		SceInt32 count = CoreDumpManager::instance()->getCount();
		for (SceInt32 i = 0; i < count; ++i)
			setItemChecked(i, target);
		CoreDumpManager::instance()->setAllSelected(m_selectAllMode);
		updateFooterButtons();
		return true;
	}
	if (sce_paf_strcmp(elementId, s_coredumpExecId) == 0) {
		*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		if (m_mode == "copy")
			CoreDumpManager::instance()->startCopy(onOpCompleteStatic, this);
		else
			CoreDumpManager::instance()->startDelete(onOpCompleteStatic, this);
		return true;
	}
	return false;
}

void DebugCoredumpListPage::showNoItemText(void)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::ui::Widget *listView = m_scene->FindChild(paf::IDParam(DEBUG_ID_LIST_VIEW), 0);
	paf::ui::Widget *w = plugin->CreateWidget(
		listView, paf::ui::Text::TypeName(), paf::IDParam(paf::string("no_item")), paf::IDParam());
	if (w != NULL && w->IsInherit(paf::ui::Text::TypeName())) {
		w->SetAnchor(w->m_anchor_x, 2, w->m_anchor_z, NULL);
		w->SetAlign(w->m_align_x, 4, w->m_align_z, NULL);
		paf::math::v4 pos(0.0f, -168.0f, 0.0f, 0.0f);
		w->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		w->SetAdjust(2, w->m_adjust_y, w->m_adjust_z);
		w->SetAdjust(w->m_adjust_x, 2, w->m_adjust_z);
		paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		w->SetColor(white, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		w->SetString(paf::wstring(plugin->GetString(paf::IDParam(DEBUG_MSG_NO_ITEM))));
	}
}

static void assignButtonSound(paf::ui::Widget *btn, paf::Plugin *plugin, SceUInt32 soundHash)
{
	paf::ui::WidgetSoundParam::Sound *sounds = NULL;
	uint32_t soundNum = 0;
	if (ScePafToplevel_DA3D4AF0(plugin, paf::IDParam(soundHash), &sounds, &soundNum) == 0) {
		btn->m_sounds = sounds;
		btn->m_sound_num = static_cast<uint8_t>(soundNum);
	}
}

void DebugCoredumpListPage::setupFooter(void)
{
	SceUInt32 execMsg = (m_mode == "copy") ? DEBUG_MSG_COPY : DEBUG_MSG_DELETE;
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");

	paf::wstring cancelLabel(plugin->GetString(paf::IDParam(DEBUG_MSG_CANCEL)));
	paf::ui::Widget *cancelBtn = UIManager::addFooterButton(s_coredumpCancelId, &cancelLabel, 1);
	assignButtonSound(cancelBtn, plugin, DEBUG_SOUND_CANCEL);

	paf::wstring execLabel(plugin->GetString(paf::IDParam(execMsg)));
	paf::ui::Widget *execBtn = UIManager::addFooterButton(s_coredumpExecId, &execLabel, 2);
	assignButtonSound(execBtn, plugin, DEBUG_SOUND_ENTER);

	paf::wstring selAllLabel(plugin->GetString(paf::IDParam(DEBUG_MSG_SELECT_ALL)));
	paf::ui::Widget *selAllBtn = UIManager::addFooterButton(s_coredumpSelectAllId, &selAllLabel, 0);
	assignButtonSound(selAllBtn, plugin, DEBUG_SOUND_ENTER);

	paf::ui::Widget *container = new paf::ui::Widget(execBtn, NULL);
	paf::math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);
	container->SetSize(zeroSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	container->SetAnchor(1, container->m_anchor_y, container->m_anchor_z, NULL);
	selAllBtn->SetParent(container, NULL, 0);
	selAllBtn->SetAlign(2, selAllBtn->m_align_y, selAllBtn->m_align_z, NULL);
	selAllBtn->SetAnchor(1, selAllBtn->m_anchor_y, selAllBtn->m_anchor_z, NULL);
	paf::math::v4 offset(-10.0f, 0.0f, 0.0f, 0.0f);
	selAllBtn->SetPos(offset, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	UIManager::showFooter();
}

void DebugCoredumpListPage::onLoadComplete(SceInt32 err)
{
	if (err != 0) {
		debugShowErrorDialog(err);
		return;
	}
	CoreDumpManager *mgr = CoreDumpManager::instance();
	setupFooter();
	updateFooterButtons();
	if (mgr->getCount() != 0) {
		for (SceInt32 i = 0; i < mgr->getCount(); ++i) {
			ButtonElement *btn = new ButtonElement(true);
			sce_paf_snprintf(s_coredumpItemIdBuf, sizeof(s_coredumpItemIdBuf), "coredump_item_%d", i);
			SceAppSettings_5FD4997E(btn, "id", s_coredumpItemIdBuf);
			paf::string title = mgr->getName(i);
			SceAppSettings_5FD4997E(btn, "title", title.c_str());
			UIManager::addElement(NULL, btn);
		}
	} else {
		showNoItemText();
	}
}
