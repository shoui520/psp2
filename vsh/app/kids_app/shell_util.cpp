/*
 * The application's use of the shell (shell_util.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <kernel/appmgr.h>
#include <thread/thread.h>
#include "../../lowlayer/src/shell_svc/shell_util.h"
#include "shell_util.h"

using namespace paf;

extern "C" {
int sceAppMgrSetInfobarState(int visibility, int color, int transparency);
int SceShellUtil_5C5373B9(void);
#ifdef XUI_SHELL_UTIL_PANORAMA
int sceKernelPowerTick(int type);
#endif
}

#define INFOBAR_VISIBLE		1
#define INFOBAR_INVISIBLE	0

/* what waits for the shell's events */
class XuiShellUtil {
public:
	XuiShellUtil()
		: m_overallMutex("SceXuiShellUtilOverall", 0), m_mutex("SceXuiShellUtil", 0),
		  m_cond(m_mutex, "SceXuiShellUtil", 0)
	{
	}

	void OnEvent()
	{
		m_mutex.Lock();
		m_cond.NotifyAll();
		m_mutex.Unlock();
	}

	thread::Mutex m_overallMutex;
	thread::Mutex m_mutex;
	thread::Cond m_cond;
};

static XuiShellUtil *s_shellUtil = NULL;
/* the information bar's state (its color and transparency are never changed here) */
bool g_xuiInfobarVisible = true;
int32_t g_xuiInfobarColor = 0;
int32_t g_xuiInfobarTransparency = 0;

static void OnShellUtilEvent(int result, int event, int param, void *userdata)
{
	if (s_shellUtil != NULL)
		s_shellUtil->OnEvent();
}

int32_t XuiShellUtilInitialize()
{
	if (s_shellUtil == NULL) {
		s_shellUtil = new XuiShellUtil();
		if (s_shellUtil == NULL)
			return -1;
	}

	int32_t error = sceShellUtilInitEvents(0);

	if (error < 0)
		return error;
	error = sceShellUtilRegisterEventHandler(OnShellUtilEvent, NULL);
	if (error < 0)
		return error;
	return 0;
}

void XuiShellUtilTerminate()
{
	XuiShellUtil *shellUtil = s_shellUtil;

	if (shellUtil != NULL) {
		sceShellUtilRegisterEventHandler(NULL, NULL);
		SceShellUtil_5C5373B9();
		shellUtil->m_cond.NotifyAll();
		delete s_shellUtil;
		s_shellUtil = NULL;
	}
}

void XuiShowInfobar()
{
	sceAppMgrSetInfobarState(INFOBAR_VISIBLE, g_xuiInfobarColor, g_xuiInfobarTransparency);
	g_xuiInfobarVisible = true;
}

#ifdef XUI_SHELL_UTIL_PANORAMA
void XuiHideInfobar()
{
	sceAppMgrSetInfobarState(INFOBAR_INVISIBLE, g_xuiInfobarColor, g_xuiInfobarTransparency);
	g_xuiInfobarVisible = false;
}

int32_t XuiPowerTick(int32_t type)
{
	int32_t tickType = 0;

	if ((type & 1) != 0)
		tickType = 1;
	if ((type & 6) == 6)
		tickType |= 6;
	if ((type & 4) != 0)
		tickType |= 4;
	if (type == 0)
		tickType = 0;
	return sceKernelPowerTick(tickType);
}

__attribute__((noinline)) XuiShellUtilScope::XuiShellUtilScope(const char *name)
{
	(void)name;
}

__attribute__((noinline)) XuiShellUtilScope::~XuiShellUtilScope()
{
}
#endif

#ifdef XUI_SHELL_UTIL_PS_BTN
void XuiShellUtilLockPsButton()
{
	XuiShellUtil *shellUtil = s_shellUtil;

	if (shellUtil != NULL) {
		shellUtil->m_overallMutex.Lock();
		shellUtil->m_mutex.Lock();
		if (sceShellUtilLock(1) == 0)
			shellUtil->m_cond.Wait(0);
		shellUtil->m_mutex.Unlock();
		shellUtil->m_overallMutex.Unlock();
	}
}

void XuiShellUtilUnlockPsButton()
{
	XuiShellUtil *shellUtil = s_shellUtil;

	if (shellUtil != NULL) {
		shellUtil->m_overallMutex.Lock();
		shellUtil->m_mutex.Lock();
		if (sceShellUtilUnlock(1) == 0)
			shellUtil->m_cond.Wait(0);
		shellUtil->m_mutex.Unlock();
		shellUtil->m_overallMutex.Unlock();
	}
}
#endif
