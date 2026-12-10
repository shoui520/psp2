/*
 * Sony CalendarCore dynamic module loader for libical / libicalss
 * (0x8101fe76..0x81020036).
 */
#include <kernel/modulemgr.h>

#include "calendar_core_types.h"

namespace {

static const char *const kCalendarModules[] = {
	"vs0:vsh/common/libical.suprx",
	"vs0:vsh/common/libicalss.suprx",
	NULL
};

static CalendarModuleLoader *s_moduleLoader = NULL;

} /* namespace */

CalendarModuleLoader::CalendarModuleLoader()
	: m_moduleIds()
{
}

CalendarModuleLoader::~CalendarModuleLoader()
{
}

CalendarModuleLoader *CalendarModuleLoader::Instance()
{
	if (s_moduleLoader == NULL)
		s_moduleLoader = new CalendarModuleLoader();
	return s_moduleLoader;
}

int CalendarModuleLoader::UnloadModules()
{
	int status = 0;
	int allOk = 1;

	for (paf::vector<SceUID>::iterator it = m_moduleIds.begin();
	     it != m_moduleIds.end(); ++it) {
		sceKernelStopUnloadModule(*it, 0, NULL, 0, NULL, &status);
		if (status != 0 && allOk != 0)
			allOk = 0;
	}
	m_moduleIds.clear();
	return allOk;
}

int CalendarModuleLoader::Terminate()
{
	CalendarSystemInfo::Destroy();
	return UnloadModules();
}

void CalendarModuleLoader::Destroy()
{
	if (s_moduleLoader != NULL) {
		s_moduleLoader->Terminate();
		delete s_moduleLoader;
		s_moduleLoader = NULL;
	}
}

int CalendarModuleLoader::LoadModules()
{
	int status = 0;
	const char *const *path = kCalendarModules;

	while (*path != NULL) {
		SceUID uid = sceKernelLoadStartModule(*path, 0, NULL, 0, NULL, &status);
		if (uid < 0)
			return 0;
		m_moduleIds.push_back(uid);
		++path;
	}
	return 1;
}

int CalendarModuleLoader::Initialize()
{
	if (LoadModules() == 0)
		return 0;
	CalendarSystemInfo::Instance()->Initialize();
	return 1;
}

void CalendarModuleLoader::Update()
{
}
