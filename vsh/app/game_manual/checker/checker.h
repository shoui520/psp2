/* The checker's application: the content's check run as a job, and the page that shows its logs. */
#ifndef CHECKER_CHECKER_H
#define CHECKER_CHECKER_H

#include <stddef.h>
#include <stdint.h>
#include <common/shared_ptr.h>
#include <versatileparam/idparam.h>
#include <job/job.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <widget/w_busyindicator.h>
#include <livespace_db/lsdb_value.h>
#include "pub_log.h"

#define CHECKER_ERROR_NO_PAGE		((int32_t)0x80101101)
#define CHECKER_ERROR_NO_MEMORY		((int32_t)0x80101102)
#define CHECKER_ERROR_CANCELED		((int32_t)0x80101108)

/* the resource's IDs */
#define CHECKER_ID_PAGE_MAIN		0x5FCD170Eu	/* page_main */
#define CHECKER_ID_PAGE_ERROR		0x70161365u	/* page_error */
#define CHECKER_ID_ERROR_TEXT		0xD0791765u	/* dialog_text1 */
#define CHECKER_ID_BUSY_INDICATOR	0x1332D6FCu	/* busyindicator */
#define CHECKER_ID_LIST_VIEW		0x90531F74u	/* list_view */
#define CHECKER_ID_LOG_TEXT		0xF13AFDD0u
#define CHECKER_ID_WAIT_TEXT		0xA11DE0F9u
#define CHECKER_ID_MSG_WAIT		0x632B6733u	/* msg_wait */
#define CHECKER_ID_MSG_ERROR		0xC51AA4A4u	/* msg_error_occurred */

/* the application's steps: each is run as a job, and followed on the main thread */
enum CheckerEvent {
	CHECKER_EVENT_START = 1,
	CHECKER_EVENT_DELETE_LOGS = 2,
	CHECKER_EVENT_CHECK = 3,
	CHECKER_EVENT_EXIT = 4
};

class Checker;
class CheckerApp;
class CheckerViewer;

/* a widget's child when it is of the type */
#define CHECKER_FIND_CHILD(parent, type, hash)						\
	((parent)->FindChild(paf::IDParam(hash), 0) != NULL &&				\
	 (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(type::TypeName()) ?	\
	 static_cast<type *>((parent)->FindChild(paf::IDParam(hash), 0)) : NULL)

/* a step run as a job of paf's default queue */
class CheckerJob : public paf::job::JobItem {
public:
	CheckerJob(int32_t event, const paf::string &name, CheckerApp *app)
		: JobItem(NULL, NULL), m_event(event), m_param(name), m_app(app)
	{
	}
	virtual ~CheckerJob()
	{
	}

	virtual int Run();
	virtual void Finish(int result);

	int32_t m_event;
	paf::string m_param;
	CheckerApp *m_app;
};

/* the plugin's error page */
class CheckerErrorDialog {
public:
	CheckerErrorDialog(CheckerApp *app);
	~CheckerErrorDialog();

	void GetErrorText(paf::wstring &text, int32_t error);
	void Show(int32_t error, paf::IDParam message);

	CheckerApp *m_app;
};

class CheckerApp {
public:
	CheckerApp()
		: m_initialized(false), m_plugin(NULL), m_checker(NULL), m_viewer(NULL),
		  m_errorDialog(NULL), m_dialogId(-1)
	{
	}
	~CheckerApp();

	static int32_t Start(paf::Plugin *plugin);
	static void Stop();

	void ShowError(int32_t error, int32_t event);
	int32_t Enqueue(int32_t event, const paf::string &name);
	int32_t Open();
	int32_t InitArgument();
	int32_t Release();

	inline int32_t Initialize(paf::Plugin *plugin);
	inline void Terminate();

	void OnEvent(int32_t event, int32_t result);
	void OnFinish(int32_t event, const paf::string &name, int32_t result);
	static void OnDialog(int32_t id, int32_t button, void *userdata);

	bool m_initialized;
	paf::Plugin *m_plugin;
	/* the content to check: a title ID, or a theme's name after "theme:" */
	paf::string m_argument;
	Checker *m_checker;
	CheckerViewer *m_viewer;
	CheckerErrorDialog *m_errorDialog;
	paf::common::SharedPtr<paf::job::JobItem> m_job;
	int32_t m_dialogId;
};

/* the page with the list of the logs and the text of the one chosen */
class CheckerViewer {
public:
	CheckerViewer(CheckerApp *app);
	~CheckerViewer();

	void ShowBusy(bool show);
	void ShowWait(bool show);
	int32_t Open(paf::ui::Widget *page);
	void ShowResult();

	static void OnItem(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void OnTextReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
	static void OnWaitTextReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userdata);
	static void OnTextShown(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);

	CheckerApp *m_app;
	paf::vector<int32_t> m_items;
	paf::ui::BusyIndicator *m_busyIndicator;
	bool m_busyPlaced;
	bool m_busy;
};

/* the check of a content, and its logs */
class Checker {
public:
	Checker(CheckerApp *app);
	~Checker();

	int32_t Run(paf::job::JobItem *job, int32_t event);
	int32_t Check(paf::job::JobItem *job, const paf::string &name, bool theme);

	/* the logs' list: a summary, then one for each content */
	int32_t GetLogNum() const;
	int32_t GetLogName(int32_t index, paf::wstring &name, uint32_t *color);
	const char *GetLogText(int32_t index);
	int32_t WriteMessage(CLogMessage *message, char *text, int32_t size);

	/* what a log is of, or'ed with the level of its most severe message */
	enum LogType {
		LOG_SUMMARY = 0x100,
		LOG_APP = 0x200,
		LOG_PATCH = 0x300,
		LOG_ADDITIONAL_CONTENT = 0x400,
		LOG_THEME = 0x500,
		LOG_TYPE_MASK = 0xf00,
		LOG_LEVEL_MASK = 0x0ff
	};

	CheckerApp *m_app;
	paf::common::SharedPtr<LsdbAppInfo> m_info;
	char *m_text;
	CFileLog *m_log;
	paf::vector<uint16_t> m_logs;
};

#endif
