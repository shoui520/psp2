/*
 * IDU settings plugin — background download job (0x81048920..0x81049fe2 CEX).
 */
#ifndef IDU_SETTINGS_PLUGIN_IDU_DOWNLOAD_JOB_H
#define IDU_SETTINGS_PLUGIN_IDU_DOWNLOAD_JOB_H

#include <scetypes.h>
#include <job/job.h>
#include <file/httpfile.h>

class IduDownloadJob : public paf::job::JobItem {
public:
	IduDownloadJob(const char **urls, SceUInt32 count, const char *pluginName);
	virtual ~IduDownloadJob()
	{
		if (m_urls != NULL)
			sce_paf_free(m_urls);
	}

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);
	virtual SceInt32 ShowCancelingDialog();
	virtual const char *GetIconPath()
	{
		return NULL;
	}

	static SceInt32 ShowPreparingDialog(void *arg);

	SceInt32 m_dialogId;
	bool m_cancelable;
	const char **m_urls;
	SceUInt32 m_urlCount;
	SceUInt64 m_requiredSpace;
	SceUInt32 m_failedIndex;
	paf::HttpFile *m_httpFile;
	const char *m_pluginName;
};

class IduDownloadBackJob : public IduDownloadJob {
public:
	IduDownloadBackJob(const char **urls, SceUInt32 count, const char *pluginName)
		: IduDownloadJob(urls, count, pluginName)
	{
	}

	virtual void Finish(SceInt32 result);
};

SceUInt32 iduGetBgdlActiveCount(void);

#endif /* IDU_SETTINGS_PLUGIN_IDU_DOWNLOAD_JOB_H */
