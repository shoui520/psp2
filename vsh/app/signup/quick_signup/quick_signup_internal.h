#pragma once

#include <plugin.h>
#include <rtc/rtc.h>
#include <thread/thread.h>

class QuickSignupApp;

class QuickSignupPlugin {
public:
	explicit QuickSignupPlugin(paf::Plugin *plugin)
		: m_plugin(plugin), m_app(NULL), m_mutex("SceQuickSignup", 0)
	{
	}

	virtual ~QuickSignupPlugin();

	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static void StartInstance();
	static void StopInstance();
	static int32_t GetCurrentDateTime(paf::rtc::DateTime *date);
	static paf::Plugin *GetPlugin()
	{
		return s_instance != NULL ? s_instance->m_plugin : NULL;
	}

private:
	void Start();
	void OnAppFinished(int32_t result, void *userData);

	static QuickSignupPlugin *s_instance;
	paf::Plugin *m_plugin;
	QuickSignupApp *m_app;
	paf::thread::Mutex m_mutex;
};

void QuickSignupJobQueueInit();
void QuickSignupJobQueueTerm();

paf::ui::Scene *QuickSignupPageOpen(const paf::IDParam &id);
void QuickSignupPageClose(const paf::IDParam &id);
const wchar_t *QuickSignupGetString(const paf::IDParam &id);
paf::ui::Widget *QuickSignupCreateWidget(paf::ui::Widget *parent, const char *type,
					const paf::IDParam &id, const paf::IDParam &style);
paf::ui::Scene *QuickSignupPageOpenWithParam(const paf::IDParam &id, paf::Plugin::PageOpenParam &param);
int32_t QuickSignupTemplateOpen(paf::ui::Widget *parent, const paf::IDParam &id,
			       const paf::Plugin::TemplateOpenParam &param);
paf::ui::Widget *QuickSignupGetBackground();
