#include "manual.h"
#include "manual_job.h"

using namespace paf;

ManualJob::ManualJob(int32_t event, const string &name, ManualApp *app)
	: JobItem(NULL, NULL), m_event(event), m_param(name), m_app(app)
{
}

ManualJob::~ManualJob()
{
}

int ManualJob::Run()
{
	return m_app->OnRun(m_event, m_param);
}

void ManualJob::Finish(int result)
{
	m_app->OnFinish(m_event, m_param, result);
}
