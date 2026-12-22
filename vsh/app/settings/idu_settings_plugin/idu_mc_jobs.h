/*
 * IDU settings plugin — memory card check, cleanup, and format jobs
 * (0x8104d442..0x8104f678 CEX).
 */
#ifndef IDU_SETTINGS_PLUGIN_IDU_MC_JOBS_H
#define IDU_SETTINGS_PLUGIN_IDU_MC_JOBS_H

#include <scetypes.h>
#include <job/job.h>
#include <widget/w_progress_bar.h>

class IduCheckMcJob : public paf::job::JobItem {
public:
	explicit IduCheckMcJob(bool isIdu)
		: paf::job::JobItem("SceSettingsIduCheckMc", NULL),
		  m_dialogId(-1),
		  m_isIdu(isIdu)
	{
	}

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	SceInt32 CheckDir(const char *path);
	static SceInt32 ShowMessageDialog(void *arg);
	static void OnPollMcRemoved(SceInt32 eventId, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);

	SceInt32 m_dialogId;
	bool m_isIdu;
};

class IduCleanupMcJob : public paf::job::JobItem {
public:
	explicit IduCleanupMcJob(bool isIdu)
		: paf::job::JobItem("SceSettingsIduCleanupMc", NULL),
		  m_dialogId(-1),
		  m_isIdu(isIdu)
	{
	}

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	static SceInt32 ShowWaitDialog(void *arg);

	SceInt32 m_dialogId;
	bool m_isIdu;
};

class IduFormatMcJob : public paf::job::JobItem {
public:
	IduFormatMcJob()
		: paf::job::JobItem("SceSettingsIduFormatMc", NULL),
		  m_dialogId(-1),
		  m_progressBar(NULL)
	{
	}

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	static SceInt32 ShowWaitDialog(void *arg);
	static void OnFormatProgress(SceUInt32 percent, void *arg);

	SceInt32 m_dialogId;
	paf::ui::ProgressBar *m_progressBar;
};

#endif /* IDU_SETTINGS_PLUGIN_IDU_MC_JOBS_H */
