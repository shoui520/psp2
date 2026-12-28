#include "dailychecker_bg.h"

paf::list<DailyCheckerJobBase *> DailyCheckerJobBase::s_jobs;
paf::thread::RMutex DailyCheckerJobBase::s_mutex("SceDailyCheckerBgJob", 0);


DailyCheckerJobBase::DailyCheckerJobBase(const char *name,
					 const paf::job::JobItem::Option *option)
	: paf::job::JobItem(name, option)
{
	s_mutex.Lock();
	s_jobs.push_back(this);
	s_mutex.Unlock();
}

DailyCheckerJobBase::~DailyCheckerJobBase()
{
	s_mutex.Lock();
	s_jobs.remove(this);
	s_mutex.Unlock();
}

bool DailyCheckerJobBase::IsCritical(void)
{
	return true;
}

bool DailyCheckerJobBase::ShouldRun(void)
{
	return true;
}

void DailyCheckerJobBase::CancelNonCriticalJobs(void)
{
	s_mutex.Lock();
	for (paf::list<DailyCheckerJobBase *>::iterator it = s_jobs.begin();
	     it != s_jobs.end(); ++it) {
		DailyCheckerJobBase *job = *it;
		if (!job->IsCritical())
			job->Cancel();
	}
	s_mutex.Unlock();
}
