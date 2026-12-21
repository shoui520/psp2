/*
 * np_push_context.cpp
 * Push context management for SceShell np_push_vsh.
 *
 * Original path: vsh/app/common/src/np/np_push_vsh/core/np_push_context.cpp
 */
#include "../np_push_internal.h"

extern "C" {
extern int SceNpCommonPs4_21F316D6(const void *a, const void *b);
extern int SceNpCommonPs4_5B904477(void *outTime);
}
extern int npManagerGetCachedCredentials(void *out1, void *out2, SceUInt64 *outTimestamp);
extern int npAccountGetCachedNpId(SceNpId *outNpId);
extern int npAccountIsSignedIn(void);

namespace sce {
namespace Np {
namespace Push {

static const char *const kContextSrcFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_context.cpp";

static SceUInt32 s_nextContextId = 0;

/* UserAccountInfo declared in np_push_internal.h */

struct SessionInitialStatus {
	SceUInt32 onlineCount;
	SceUInt32 offlineCount;
	SceNpOnlineId onlineList[20];
	SceNpOnlineId offlineList[20];
};

class Session;
class UserContext;

/* External helpers in companion TUs */
extern void CtlOnContextTimeout(Ctl *ctl);
extern bool CtlIsRunning(Ctl *ctl);
extern int SessionRun(Session *session);
extern void SessionStop(Session *session);

/* UserContext methods declared in np_push_internal.h */
extern int UserContextNotifySessionLost(UserContext *uctx);
extern void UserRequestSetError(void *req, int err);
extern void UserContextNotifyError(UserContext *uctx, int err);

/* ContextBase0 and Context declared in np_push_internal.h */

Context::Context(Ctl *ctl)
{
	SceNpCommonPs4_4266D870(m_mutex);
	m_ctl = ctl;
	m_session = NULL;
	SceNpCommonPs4_1CC3A645(m_timer, GetCalloutContext());
	sceClibMemset(m_userContexts, 0, sizeof(m_userContexts));
	SceUInt32 id = (SceUInt32)SceNpCommonPs4_741F88FE(&s_nextContextId) + 1;
	if (id == 0) {
		id = (SceUInt32)SceNpCommonPs4_741F88FE(&s_nextContextId) + 1;
	}
	m_id = id;
}

Context::~Context()
{
	for (SceUInt32 i = 0; i < 32; ++i) {
		if (m_userContexts[i] != NULL) {
			delete m_userContexts[i];
		}
	}
	SceNpCommonPs4_941B0290(m_timer);
	if (m_session != NULL) {
		SceNpCommonPs4_93C97239(m_session);
	}
	SceNpCommonPs4_294F0B1A(m_mutex);
}

int Context::Init(void)
{
	int ret = SceNpCommonPs4_8AA7E995(m_mutex, "SceNpPushContext", 1);
	if (ret >= 0) {
		return 0;
	}
	return ret;
}

SceUInt32 Context::GetSessionId(void)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceUInt32 id = 0;
	if (m_session != NULL) {
		id = m_session->m_id;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return id;
}

SceUInt32 Context::GetSessionError(void)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceUInt32 err = 0;
	if (m_session != NULL) {
		err = m_session->m_lastError;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return err;
}

void Context::NotifyError(int err)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceNpCommonPs4_7A30E24E(m_timer);
	for (SceUInt32 i = 0; i < 32; ++i) {
		if (m_userContexts[i] != NULL) {
			UserContextNotifyError(m_userContexts[i], err);
		}
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

int Context::ConnectSession(void *connectArg)
{
	NP_PUSH_ASSERT("ConnectSession", kContextSrcFile, 394, !m_session);

	Session *session = NULL;
	int ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
	void *mem = SceNpCommonPs4_0C922423(0x110, GetAllocator());
	if (mem != NULL) {
		session = new (mem) Session();
		if (session != NULL) {
			SceNpCommonPs4_64BAC888(session);
			ret = session->Init();
			if (ret >= 0) {
				ret = session->RegisterHandler(static_cast<SessionHandler *>(connectArg));
			}
			if (ret >= 0) {
				ret = session->Start();
			}
			if (ret >= 0) {
				ret = SessionRun(session);
			}
		}
	}

	if (ret >= 0) {
		SceNpCommonPs4_A2A8493B(m_mutex);
		if (session != m_session) {
			if (m_session != NULL) {
				SceNpCommonPs4_93C97239(m_session);
			}
			m_session = session;
			SceNpCommonPs4_64BAC888(session);
		}
		m_updateInitialSessionStatus = false;
		SceNpCommonPs4_6BA5A164(m_mutex);
		SceNpCommonPs4_93C97239(session);
		return 0;
	}

	if (session != NULL) {
		SceNpCommonPs4_93C97239(session);
	}
	return ret;
}

void Context::DisconnectSession(SceUInt32 *outError)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceUInt32 err = 0;
	if (m_session != NULL) {
		err = m_session->m_lastError;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	*outError = err;

	if (m_session != NULL) {
		SessionStop(m_session);
		if (m_session != NULL) {
			SceNpCommonPs4_93C97239(m_session);
			m_session = NULL;
		}
		m_updateInitialSessionStatus = false;
	}

	SceNpCommonPs4_A2A8493B(m_mutex);
	SceNpCommonPs4_7A30E24E(m_timer);
	for (SceUInt32 i = 0; i < 32; ++i) {
		if (m_userContexts[i] != NULL) {
			UserContextNotifyError(m_userContexts[i], (int)0x8055A211u);
		}
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	SceNpCommonPs4_6BA5A164(m_mutex);
}

int Context::AddUserContext(const void *npIdStr, int retryInterval)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceUInt32 idx = 0;
	UserContext *uctx = NULL;
	while (m_userContexts[idx] != NULL) {
		++idx;
		if (idx >= 32) {
			SceNpCommonPs4_6BA5A164(m_mutex);
			return (int)0x8055A20Du;
		}
	}
	void *mem = SceNpCommonPs4_0C922423(0x60, GetAllocator());
	if (mem != NULL) {
		uctx = new (mem) UserContext(npIdStr, retryInterval != 0, static_cast<UserPresenceListener *>(static_cast<void *>((SceUInt8 *)m_ctl + 0x50)), NULL);
	}
	m_userContexts[idx] = uctx;
	SceNpCommonPs4_6BA5A164(m_mutex);
	if (uctx != NULL) {
		return (int)idx;
	}
	return NP_PUSH_ERROR_OUT_OF_MEMORY;
}

UserContext *Context::FindUserContext(const void *npIdStr, SceUInt32 *outIndex)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	for (SceUInt32 i = 0; i < 32; ++i) {
		UserContext *uctx = m_userContexts[i];
		if (uctx != NULL) {
			const SceUInt8 *src = (const SceUInt8 *)npIdStr + 4;
			char tmp[20];
			for (int j = 0; j < 20; ++j) {
				tmp[j] = (char)src[j];
			}
			char key[20];
			for (int j = 0; j < 20; ++j) {
				key[j] = tmp[j];
			}
			if (SceNpCommonPs4_21F316D6((const SceUInt8 *)uctx + 4, key) != 0) {
				*outIndex = i;
				SceNpCommonPs4_6BA5A164(m_mutex);
				return uctx;
			}
		}
	}
	*outIndex = 0xFFFFFFFFu;
	SceNpCommonPs4_6BA5A164(m_mutex);
	return NULL;
}

int Context::SyncAccounts(int retryInterval)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	int seen[32];
	sceClibMemset(seen, 0, sizeof(seen));

	if (CtlIsRunning(GetCtlInstance())) {
		char cred1[68];
		char cred2[36];
		SceUInt64 timestamp = 0;
		int ret = npManagerGetCachedCredentials(cred1, cred2, &timestamp);
		if (ret < 0) {
			SceNpCommonPs4_6BA5A164(m_mutex);
			return ret;
		}
		SceNpId npId;
		ret = npAccountGetCachedNpId(&npId);
		if (ret < 0) {
			SceNpCommonPs4_6BA5A164(m_mutex);
			return ret;
		}

		UserAccountInfo accounts[32];
		accounts[0].npId = npId;
		accounts[0].timestamp = timestamp;
		accounts[0].signedIn = (npAccountIsSignedIn() != 0) ? 1 : 0;
		accounts[0].pad = 0;

		for (int i = 0; i < 1; ++i) {
			SceUInt8 keyBuf[24];
			void *key = SceNpCommonPs4_D0787194(keyBuf, &accounts[i]);
			SceUInt32 idx = 0;
			UserContext *uctx = FindUserContext(key, &idx);
			SceNpCommonPs4_1543D7EE(keyBuf);
			if (uctx != NULL) {
				ret = uctx->UpdateAccount(&accounts[i], true);
				if (ret < 0) {
					SceNpCommonPs4_6BA5A164(m_mutex);
					return ret;
				}
				seen[idx] = 1;
			} else if (accounts[i].signedIn != 0) {
				SceUInt8 addBuf[24];
				void *addKey = SceNpCommonPs4_D0787194(addBuf, &accounts[i]);
				ret = AddUserContext(addKey, retryInterval);
				SceNpCommonPs4_1543D7EE(addBuf);
				if (ret < 0) {
					SceNpCommonPs4_6BA5A164(m_mutex);
					return ret;
				}
				seen[ret] = 1;
				ret = m_userContexts[ret]->UpdateAccount(&accounts[i], true);
				if (ret < 0) {
					SceNpCommonPs4_6BA5A164(m_mutex);
					return ret;
				}
			}
		}
	}

	for (int i = 0; i < 32; ++i) {
		if (m_userContexts[i] != NULL && seen[i] == 0) {
			UserContextNotifySessionLost(m_userContexts[i]);
		}
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

void Context::RemoveUserContext(int index)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	if (m_userContexts[index] != NULL) {
		delete m_userContexts[index];
		m_userContexts[index] = NULL;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

int Context::UpdateInitialSessionStatus(int retryInterval)
{
	NP_PUSH_ASSERT("UpdateInitialSessionStatus", kContextSrcFile, 487, m_session);
	NP_PUSH_ASSERT("UpdateInitialSessionStatus", kContextSrcFile, 488, !m_updateInitialSessionStatus);

	SceNpCommonPs4_A2A8493B(m_mutex);
	int seen[32];
	sceClibMemset(seen, 0, sizeof(seen));

	const SessionInitialStatus *status =
		static_cast<const SessionInitialStatus *>(m_session->m_connBuf);
	if (status != NULL) {
		for (SceUInt32 i = 0; i < status->onlineCount; ++i) {
			SceUInt8 keyBuf[24];
			void *key = SceNpCommonPs4_D0787194(keyBuf, &status->onlineList[i]);
			SceUInt32 idx = 0;
			UserContext *uctx = FindUserContext(key, &idx);
			SceNpCommonPs4_1543D7EE(keyBuf);
			if (uctx != NULL) {
				uctx->SetInitialStatus(2);
				seen[idx] = 1;
			} else {
				SceUInt8 addBuf[24];
				void *addKey = SceNpCommonPs4_D0787194(addBuf, &status->onlineList[i]);
				int ret = AddUserContext(addKey, retryInterval);
				SceNpCommonPs4_1543D7EE(addBuf);
				if (ret < 0) {
					SceNpCommonPs4_6BA5A164(m_mutex);
					return ret;
				}
				m_userContexts[ret]->SetInitialStatus(2);
			}
		}

		for (SceUInt32 i = 0; i < status->offlineCount; ++i) {
			SceUInt8 keyBuf[24];
			void *key = SceNpCommonPs4_D0787194(keyBuf, &status->offlineList[i]);
			SceUInt32 idx = 0;
			UserContext *uctx = FindUserContext(key, &idx);
			SceNpCommonPs4_1543D7EE(keyBuf);
			if (uctx != NULL) {
				uctx->SetInitialStatus(3);
				seen[idx] = 1;
			} else {
				SceUInt8 addBuf[24];
				void *addKey = SceNpCommonPs4_D0787194(addBuf, &status->offlineList[i]);
				int ret = AddUserContext(addKey, retryInterval);
				SceNpCommonPs4_1543D7EE(addBuf);
				if (ret < 0) {
					SceNpCommonPs4_6BA5A164(m_mutex);
					return ret;
				}
				m_userContexts[ret]->SetInitialStatus(3);
			}
		}

		for (int i = 0; i < 32; ++i) {
			if (m_userContexts[i] != NULL && seen[i] == 0) {
				m_userContexts[i]->SetInitialStatus(4);
			}
		}
	}

	m_updateInitialSessionStatus = true;
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

int Context::Update(int tickInterval, int retryInterval)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceUInt32 now[2] = { 0, 0 };
	int ret = SceNpCommonPs4_5B904477(now);
	if (ret < 0) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return ret;
	}

	if (m_session == NULL) {
		for (int i = 0; i < 32; ++i) {
			if (m_userContexts[i] != NULL) {
				bool remove = false;
				m_userContexts[i]->TickNoSession(now, &remove);
				if (remove) {
					RemoveUserContext(i);
				}
			}
		}
	} else if (m_session->m_state == 3) {
		if (!m_updateInitialSessionStatus) {
			ret = UpdateInitialSessionStatus(retryInterval);
			if (ret < 0) {
				SceNpCommonPs4_6BA5A164(m_mutex);
				return ret;
			}
		}
		for (int i = 0; i < 32; ++i) {
			if (m_userContexts[i] != NULL) {
				bool remove = false;
				Session *sessRef = m_session;
				if (sessRef != NULL) {
					SceNpCommonPs4_64BAC888(sessRef);
				}
				ret = m_userContexts[i]->TickSessionReady(&sessRef, now, tickInterval, &remove);
				if (sessRef != NULL) {
					SceNpCommonPs4_93C97239(sessRef);
				}
				if (ret < 0) {
					SceNpCommonPs4_6BA5A164(m_mutex);
					return ret;
				}
				if (remove) {
					RemoveUserContext(i);
				}
			}
		}
	}

	SceUInt32 minTimeout = 0xFFFFFFFFu;
	for (int i = 0; i < 32; ++i) {
		if (m_userContexts[i] != NULL) {
			SceUInt32 t = m_userContexts[i]->GetNextTimeout(now);
			if (t != 0) {
				if (minTimeout != 0xFFFFFFFFu && t > minTimeout) {
					t = minTimeout;
				}
				minTimeout = t;
			}
		}
	}

	if (minTimeout == 0xFFFFFFFFu) {
		SceNpCommonPs4_7A30E24E(m_timer);
	} else {
		ret = SceNpCommonPs4_ED3D9A81(m_timer, minTimeout, static_cast<CalloutHandler *>(this));
		if (ret < 0) {
			SceNpCommonPs4_6BA5A164(m_mutex);
			return ret;
		}
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

int Context::DispatchEvent(int event)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	for (SceUInt32 i = 0; i < 32; ++i) {
		if (m_userContexts[i] != NULL) {
			int ret = m_userContexts[i]->HandleReply(reinterpret_cast<const SessionReply *>(static_cast<uintptr_t>(event)));
			if (ret < 0) {
				SceNpCommonPs4_6BA5A164(m_mutex);
				return ret;
			}
		}
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

int Context::HandleRequest(void **reqRef, bool *outHandled)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	SceUInt32 idx = 0;
	UserContext *uctx = FindUserContext((const SceUInt8 *)(*reqRef) + 16, &idx);
	if (uctx != NULL) {
		void *ref = *reqRef;
		if (ref != NULL) {
			SceNpCommonPs4_64BAC888(ref);
		}
		int ret = uctx->StartPresenceOnlineRequest(&ref, outHandled);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
		if (ret < 0) {
			SceNpCommonPs4_6BA5A164(m_mutex);
			return ret;
		}
	} else {
		UserRequestSetError(*reqRef, (int)0x8055A213u);
		*outHandled = false;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

void Context::OnCallout(void)
{
	CtlOnContextTimeout(m_ctl);
}

Context *ContextCreate(Ctl *ctl)
{
	void *raw = SceNpCommonPs4_0C922423(sizeof(Context), GetAllocator());
	return (raw != NULL) ? new (raw) Context(ctl) : NULL;
}

void ContextDestroy(Context *ctx)
{
	delete ctx;
}

int ContextInit(Context *ctx)
{
	return ctx->Init();
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
