/*
 * np_ipc2_server_eventflag.cpp
 * EventFlagServer and EventFlagSession for SceShell np_ipc2 server.
 */
#include "np_ipc2_internal.h"
#include <std/new>

namespace sce {
namespace Np {
namespace Ipc2 {

static const char *const kEventFlagSrcFile =
	"W:\\Build\\" NP_IPC2_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_ipc_ps4\\np_ipc2\\server\\np_ipc2_server_eventflag.cpp";

EventFlagServer::EventFlagServer()
	: m_server(NULL)
{
}

int EventFlagServer::Init(ServiceServer *server)
{
	m_server = server;
	return 0;
}

EventFlagSession::EventFlagSession(EventFlagServer *server)
	: m_server(server)
	, m_numEventFlags(0)
	, m_efPool(NULL)
	, m_efList(NULL)
{
}

EventFlagSession::~EventFlagSession()
{
	if (m_efList != NULL) {
		for (SceUInt32 i = 0; i < m_numEventFlags; i++) {
			typedef void (*DtorFn)(void *);
			DtorFn dtor = reinterpret_cast<DtorFn>(m_efList[i]->vtable[0]);
			dtor(m_efList[i]);
		}
		Free(m_efList);
		m_efList = NULL;
		Free(m_efPool);
		m_efPool = NULL;
	}
}

int EventFlagSession::Init(const char *serviceName, ServiceSession *session,
			   const EventFlagSessionConfig *config)
{
	if (m_efList != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kEventFlagSrcFile, 36,
			"ASSERT", "!IsInit()"));
	}
	if (config->numEventFlags > NP_IPC2_MAX_EVENT_FLAGS) {
		return SCE_NP_IPC2_ERROR_INVALID_CONFIG;
	}

	m_efPool = static_cast<NpIpc2EventFlagObj *>(
		Alloc(sizeof(NpIpc2EventFlagObj) * config->numEventFlags));
	if (m_efPool == NULL)
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;

	m_efList = static_cast<NpIpc2EventFlagObj **>(
		Alloc(sizeof(NpIpc2EventFlagObj *) * config->numEventFlags));
	if (m_efList == NULL) {
		Free(m_efPool);
		m_efPool = NULL;
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	for (SceUInt32 i = 0; i < config->numEventFlags; i++) {
		NpIpc2EventFlagObj *obj = new (&m_efPool[i]) NpIpc2EventFlagObj;
		if (obj != NULL) {
			SceNpCommonPs4_945AC0FC(obj);
		}
		m_efList[i] = obj;
	}
	m_numEventFlags = config->numEventFlags;

	{
		SceUID pid = session->GetIpmiSession()->getProcessId();
		for (SceUInt32 i = 0; i < config->numEventFlags; i++) {
			char evfName[32];
			sceClibSnprintf(evfName, sizeof(evfName), "%sEvf%02d%08x",
					serviceName, i, pid);
			int ret = SceNpCommonPs4_909FBD24(m_efList[i], evfName);
			if (ret < 0) {
				for (SceUInt32 j = 0; j < m_numEventFlags; j++) {
					typedef void (*DtorFn)(void *);
					DtorFn dtor = reinterpret_cast<DtorFn>(m_efList[j]->vtable[0]);
					dtor(m_efList[j]);
				}
				Free(m_efList);
				m_efList = NULL;
				Free(m_efPool);
				m_efPool = NULL;
				return ret;
			}
		}
	}
	return 0;
}

int EventFlagSession::SetEventFlag(SceUInt32 evfIndex, SceUInt64 bitPattern)
{
	if (m_efList == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetEventFlag", kEventFlagSrcFile, 116,
			"ASSERT", "IsInit()"));
	}
	if (evfIndex >= m_numEventFlags) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetEventFlag", kEventFlagSrcFile, 117,
			"ASSERT", "evfIndex < m_numEventFlag"));
	}
	return SceNpCommonPs4_0F1ED1EB(m_efList[evfIndex], bitPattern);
}

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */
