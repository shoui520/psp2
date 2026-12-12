/*
 * crash_report.h: SceCrashReport (NPXS10077) application types and shared state.
 */
#ifndef CRASH_REPORT_H
#define CRASH_REPORT_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_plane.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>

class ModeBase {
public:
	ModeBase();
	virtual const char *GetName();
	virtual ~ModeBase();

	static const char *s_className;
};

PAF_VECTOR_INLINE_DTOR(ModeBase *)

#define MODE_MANAGER_NONE	(-65535)
#define MODE_MANAGER_EXIT	(-1)

struct ModeEntry {
	int parent;
	ModeBase *(*create)(void);
};

struct ModeTable {
	const ModeEntry *entries;
	int count;
};

class ModeManager : public ModeTable {
public:
	ModeManager(const ModeTable &table);
	virtual ~ModeManager();
	virtual void OnUpdate() {}

	void Update();

	void ChangeMode(int mode)
	{
		if (m_currentMode != MODE_MANAGER_EXIT)
			m_nextMode = mode;
	}

	static void UpdateCallback(void *manager);

	paf::vector<ModeBase *> m_modes;
	int m_nextMode;
	int m_currentMode;
	int m_previousMode;
};

template<class T> ModeBase *ModeCreate()
{
	return new T;
}

enum CrashReportModeId {
	CRASH_REPORT_MODE_TOP = 0,
	CRASH_REPORT_MODE_CONFIRMATION = 1,
	CRASH_REPORT_MODE_EULA = 2,
	CRASH_REPORT_MODE_UPLOAD = 3,
	CRASH_REPORT_MODE_RESULT = 4,
	CRASH_REPORT_MODE_COUNT = 5
};

class CrashReportModeManager : public ModeManager {
public:
	CrashReportModeManager(const ModeTable &table, paf::Plugin *plugin);
	virtual ~CrashReportModeManager();

	paf::Plugin *m_plugin;
	paf::ui::Scene *m_rootPage;
};

extern CrashReportModeManager *g_modeManager;

/* Launch parameter accessors and application termination */
int CrashReportIsCafMode(void);
void CrashReportParseLaunchParam(const char *param);
const char *CrashReportGetTitleId(void);
const char *CrashReportGetCorefilePath(void);
uint32_t CrashReportGetUploaderMode(void);
void CrashReportSetComment(const paf::string &comment);
const paf::string &CrashReportGetComment(void);
int CrashReportDeleteAndExit(void);

class TopMode : public ModeBase {
public:
	TopMode();
	virtual const char *GetName();
	virtual ~TopMode();

	static const char *s_className;
};

class ConfirmationMode : public ModeBase {
public:
	ConfirmationMode();
	virtual const char *GetName();
	virtual ~ConfirmationMode();

	void BuildPage(bool isSystemError);
	void OnButtonDecide(paf::ui::Widget *widget);
	void OnTitleResize(paf::ui::Text *titleText);
	void OnButtonResize(paf::ui::Widget *widget);
	void OpenCommentInput(paf::ui::Widget *widget);
	void OnCommentCancel(paf::ui::TextBox *textBox);
	void OnCommentSubmit(paf::ui::TextBox *textBox);
	void OnCommentLineChange(paf::ui::TextBox *textBox);

	static const char *s_className;

	paf::ui::Widget *m_page;
	paf::ui::Widget *m_commentPage;
	paf::ui::ScrollView *m_scrollView;
	paf::ui::Plane *m_iconPlane;
	paf::ui::Button *m_cancelButton;
	paf::ui::Button *m_sendButton;
	paf::ui::Widget *m_commentButton;
	paf::string m_comment;
};

class EulaMode : public ModeBase {
public:
	EulaMode();
	virtual const char *GetName();
	virtual ~EulaMode();

	void OnButtonDecide(paf::ui::Widget *widget);
	void OnButtonResize(paf::ui::Widget *widget);
	void OnBodyTextResize(paf::ui::Text *text);
	void OnTitleTextResize(paf::ui::Text *text);

	static const char *s_className;

	paf::ui::Widget *m_page;
	paf::ui::Button *m_cancelButton;
	paf::ui::Button *m_acceptButton;
};

class UploadMode : public ModeBase {
public:
	UploadMode();
	virtual const char *GetName();
	virtual ~UploadMode();

	static const char *s_className;
};

class ResultMode : public ModeBase {
public:
	ResultMode();
	virtual const char *GetName();
	virtual ~ResultMode();

	static void SetResult(int status, int errorCode);

	static const char *s_className;
};

#endif
