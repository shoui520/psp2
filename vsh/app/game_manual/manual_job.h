/* A step of the application run as a job of paf's default queue. */
#ifndef GAME_MANUAL_MANUAL_JOB_H
#define GAME_MANUAL_MANUAL_JOB_H

#include <stdint.h>
#include <job/job.h>
#include <std/string>

class ManualApp;

class ManualJob : public paf::job::JobItem {
public:
	ManualJob(int32_t event, const paf::string &name, ManualApp *app);
	virtual ~ManualJob();

	virtual int Run();
	virtual void Finish(int result);

	int32_t m_event;
	paf::string m_param;
	ManualApp *m_app;
};

#endif
