/*
 * SceGameManual (vs0:app/NPXS10027/eboot.bin): the software manual viewer.
 * The application opens the manual of the title whose path it is started with and shows its
 * pages in a file list. No debug record names its files or classes: the names here are ours.
 */
#ifndef GAME_MANUAL_MANUAL_H
#define GAME_MANUAL_MANUAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <allocator/heap_allocator.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <livespace_db/lsdb_keys.h>
#include <std/string>
#include <timer/timer.h>
#include <widget/core/focus.h>
#include <widget/core/widget.h>

#include "manual_content.h"
#include "manual_history.h"

#define MANUAL_ERROR_NOT_READY		((int32_t)0x80101101)
#define MANUAL_ERROR_NO_MEMORY		((int32_t)0x80101102)
#define MANUAL_ERROR_NO_DOCUMENT	((int32_t)0x80101103)
#define MANUAL_ERROR_BAD_VERSION	((int32_t)0x80101104)
#define MANUAL_ERROR_NO_PARAMETER	((int32_t)0x80101107)
#define MANUAL_ERROR_BAD_PBP		((int32_t)0x80101122)
#define MANUAL_ERROR_BAD_PATH		((int32_t)0x80101126)
#define MANUAL_ERROR_BAD_LICENSE	((int32_t)0x80101143)
#define MANUAL_ERROR_BROKEN		((int32_t)0x80101150)
#define MANUAL_ERROR_NO_MANUAL		((int32_t)0x80101151)
#define MANUAL_ERROR_BROKEN_PAGE	((int32_t)0x80101164)
#define MANUAL_ERROR_NO_CARD		((int32_t)0x80101166)

/* a title outside its license's period */
#define MANUAL_ERROR_LICENSE_EXPIRED	((int32_t)0x80800011)
#define MANUAL_ERROR_LICENSE_NOT_YET	((int32_t)0x80800018)

class ManualErrorDialog;
class ManualSource;
class ManualViewer;

/* the steps of the application, run as jobs or told by the error dialog */
enum ManualEvent {
	MANUAL_EVENT_NONE = 0,
	MANUAL_EVENT_OPEN = 1,
	MANUAL_EVENT_EXIT = 5
};

/* which health warning is shown before the first page */
enum ManualWarning {
	MANUAL_WARNING_ENGLISH = 0,
	MANUAL_WARNING_COMMON = 1,
	MANUAL_WARNING_JAPAN = 2,
	MANUAL_WARNING_AMERICA = 3
};

class ManualApp {
public:
	ManualApp();
	~ManualApp();

	static int32_t Start(paf::Plugin *plugin);
	static void Stop();

	int32_t Initialize(paf::Plugin *plugin);
	inline void Terminate();
	inline void Clear();

	bool IsGameCard() const;
	void ShowError(int32_t error, int32_t event);
	int32_t Enqueue(int32_t event, const paf::string &name);
	int32_t InitPath();
	int32_t InitHeaps();
	void SaveHistory();
	void Release();

	/* a step's work, and what follows it on the main thread */
	int32_t OnRun(int32_t event, const paf::string &name);
	void OnEvent(int32_t event, int32_t result);
	void OnFinish(int32_t event, const paf::string &name, int32_t result);
	void OnDialog(int32_t id, int32_t button, int32_t event);

	void HideViewer();
	int32_t GetContentType() const;
	bool HasWarningPage() const;
	int32_t GetWarningType() const;
	paf::string GetPagePath(int32_t page) const;

	bool m_initialized;
	paf::Plugin *m_plugin;
	void *m_loadMemory;
	SceUID m_loadMemoryId;
	void *m_decodeMemory;
	SceUID m_decodeMemoryId;
	void *m_surfaceMemory;
	paf::memory::HeapAllocator *m_loadHeap;
	paf::memory::HeapAllocator *m_decodeHeap;
	paf::graph::SurfacePool *m_surfacePool;
	int32_t m_reserved;
	ManualViewer *m_viewer;
	ManualErrorDialog *m_errorDialog;
	ManualContent m_content;
	ManualHistory m_history;
	ManualSource *m_source;
	paf::string m_path;
	paf::string m_subPath;
	paf::string m_titleId;
	int32_t m_dialogId;
	int32_t m_startPage;
	int32_t m_error;
	paf::string m_manualPath;
};

/* the plugin's error page: a message, or a dialog with an OK button */
class ManualErrorDialog {
public:
	ManualErrorDialog(ManualApp *app);
	~ManualErrorDialog();

	int32_t OpenDialog(int32_t error, uint32_t message);
	void GetErrorText(paf::wstring &text, int32_t error);
	void Show(int32_t error, paf::IDParam message, bool simple);
	static void OnButton(int32_t id, int32_t button, void *userdata, int32_t error);

	ManualApp *m_app;
	int32_t m_dialogId;
};

/* a widget's child when it is of the type */
#define MANUAL_FIND_CHILD(parent, type, hash)						\
	((parent)->FindChild(paf::IDParam(hash), 0) != NULL &&				\
	 (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(type::TypeName()) ?	\
	 static_cast<type *>((parent)->FindChild(paf::IDParam(hash), 0)) : NULL)

/* shown over the time, or at once */
static inline void ManualShowWidget(paf::ui::Widget *widget, float time)
{
	if (time > 0.0f)
		widget->Show(0xff, new paf::Timer(time), NULL, 0.0f);
	else
		widget->Show(0xff, NULL, NULL, 0.0f);
}

#endif
