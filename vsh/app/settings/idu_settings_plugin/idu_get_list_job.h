/*
 * IDU settings plugin — HTTP content list fetch job (0x8104f678..0x81051e40 CEX).
 */
#ifndef IDU_SETTINGS_PLUGIN_IDU_GET_LIST_JOB_H
#define IDU_SETTINGS_PLUGIN_IDU_GET_LIST_JOB_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include <file/httpfile.h>

class IduGetListJob : public paf::job::JobItem {
public:
	IduGetListJob(paf::vector<paf::string> *urlList, const paf::string &url, SceInt32 *outIsHtml);
	virtual ~IduGetListJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	paf::HttpFile *GetHttpFile() const { return m_httpFile; }

private:
	void AddUrl(const paf::string &entryUrl);
	static SceInt32 ShowWaitDialog(void *arg);
	static bool CompareUrls(const paf::string &a, const paf::string &b);

	SceInt32 m_dialogId;
	paf::vector<paf::string> *m_urlList;
	paf::string m_url;
	SceInt32 *m_outIsHtml;
	paf::HttpFile *m_httpFile;
};

#endif /* IDU_SETTINGS_PLUGIN_IDU_GET_LIST_JOB_H */
