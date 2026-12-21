/*
 * np_push_user_context.cpp
 * Per-user push presence state machine for SceShell np_push_vsh.
 *
 * Original path: vsh/app/common/src/np/np_push_vsh/core/np_push_user_context.cpp
 */
#include "../np_push_internal.h"

extern "C" {
extern void SceNpCommonPs4_AEC0DAC5(void *str);
extern int SceNpCommonPs4_5B904477(void *outTime);
extern int SceNpCommonPs4_477BD360(void *outData);
extern int SceNpCommonPs4_7DABC125(const void *now, const void *since, SceUInt32 duration, int flags, void *outRemain);
}

namespace sce {
namespace Np {
namespace Push {

static const char *const kUserContextSrcFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_user_context.cpp";

class Session;
/* Session methods declared in np_push_internal.h */
struct UserRequestNode;
extern void UserRequestSetError(void *req, int err);
extern void UserRequestAttachContext(UserRequestNode *req, SceUInt8 *uctx, bool *outHandled);

/* UserAccountInfo, UserRequestListHeader, SessionReply, UserPresenceListener, UserContext declared in np_push_internal.h */

UserContext::UserContext(const void *npIdStr, bool flag, UserPresenceListener *listener, UserRequestListHeader *reqList)
{
	(void)npIdStr;
	SceNpCommonPs4_AEC0DAC5(m_npIdStr);
	m_flag = flag;
	m_onlineTime = 0;
	m_accountState = 0;
	m_presenceState = 0;
	m_pendingReqType = 0;
	m_pendingReqId = 0;
	m_disconnectTime = 0;
	m_lastReqTime = 0;
	m_retryCount = 0;
	m_retrySec = 0;
	m_listener = listener;
	m_reqList = reqList;
	m_runningReqHead = NULL;
	m_runningReqTail = 0;
}

UserContext::~UserContext()
{
	if (m_runningReqHead != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"~UserContext", kUserContextSrcFile, 81, "ASSERT",
			"((this)->m_runningReqList.head) == 0"));
	}
	SceNpCommonPs4_1543D7EE(m_npIdStr);
}

void UserContext::SetUserRequestResult(int errCode)
{
	NP_PUSH_ASSERT("SetUserRequestResult", kUserContextSrcFile, 781, m_reqList != 0);
	void *mutex = m_reqList->mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	while (m_runningReqHead != NULL) {
		void *req = m_runningReqHead;
		if (*((int *)req + 3) != 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"SetUserRequestResult", kUserContextSrcFile, 793, "ASSERT",
				"req->GetType() == UserRequest::TYPE_SET_PRESENCE_ONLINE"));
		}
		UserRequestSetError(req, errCode);
	}
	SceNpCommonPs4_6BA5A164(mutex);
}

int UserContext::UpdateAccount(const UserAccountInfo *info, bool isNew)
{
	(void)isNew;
	if (info->signedIn == 0) {
		if (m_accountState != 4) {
			if (m_accountState == 2) {
				m_onlineTime = 0;
			}
			SetUserRequestResult((int)0x8055A214u);
			m_accountState = 4;
		}
		return 0;
	}
	if (m_accountState == 2) {
		return 0;
	}
	SceUInt64 now = 0;
	SceUInt8 data[8] = { 0 };
	int ret = SceNpCommonPs4_5B904477(&now);
	if (ret < 0) {
		return ret;
	}
	ret = SceNpCommonPs4_477BD360(data);
	if (ret < 0) {
		return ret;
	}
	m_onlineTime = now;
	m_accountState = 2;
	return 0;
}

int UserContext::HandleSessionLost(void)
{
	if (m_accountState != 4) {
		if (m_accountState == 2) {
			m_onlineTime = 0;
		}
		SetUserRequestResult((int)0x8055A214u);
		m_accountState = 4;
	}
	return 0;
}

void UserContext::SetState(int newState)
{
	int oldState = m_presenceState;
	if (oldState == newState) {
		return;
	}
	if (newState == 2) {
		SetUserRequestResult(0);
		m_listener->OnPresenceChanged(m_npIdStr, 0);
	} else if (oldState == 2) {
		if (newState == 0) {
			newState = 1;
			SceNpCommonPs4_5B904477(&m_disconnectTime);
		} else {
			m_listener->OnPresenceChanged(m_npIdStr, 1);
		}
	} else if (oldState == 1) {
		m_listener->OnPresenceChanged(m_npIdStr, 1);
	}
	m_presenceState = newState;
}

void UserContext::SetInitialStatus(int status)
{
	SetState(status);
}

SceUInt32 UserContext::GetNextTimeout(const SceUInt32 *now)
{
	SceUInt32 retryRemain = 0xFFFFFFFFu;
	if (m_lastReqTime != 0) {
		SceUInt32 dur = (m_retrySec != 0) ? (1000000u * m_retrySec) : 60000000u;
		SceUInt32 remain[2];
		if (SceNpCommonPs4_7DABC125(now, &m_lastReqTime, dur, 0, remain) == 0) {
			retryRemain = remain[0];
		}
	}
	SceUInt32 disconnectRemain = 0xFFFFFFFFu;
	if (m_presenceState == 1) {
		SceUInt32 remain[2];
		if (SceNpCommonPs4_7DABC125(now, &m_disconnectTime, 120000000u, 0, remain) == 0) {
			disconnectRemain = remain[0];
		}
	}
	return (retryRemain < disconnectRemain) ? retryRemain : disconnectRemain;
}

void UserContext::SetPendingRequest(SceUInt32 reqId, int reqType)
{
	if (m_pendingReqId != 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"RequestStart", kUserContextSrcFile, 361,
			"ASSERT", "m_reqId == INVALID_REQUEST_ID"));
	}
	if (reqId == 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"RequestStart", kUserContextSrcFile, 362,
			"ASSERT", "reqId != INVALID_REQUEST_ID"));
	}
	m_pendingReqId = reqId;
	m_pendingReqType = reqType;
}

int UserContext::ProcessRequest(Session **sessionRef, const SceUInt32 *now, int callback)
{
	if (m_lastReqTime != 0) {
		SceUInt32 dur = (m_retrySec != 0) ? (1000000u * m_retrySec) : 60000000u;
		SceUInt8 remain[8];
		if (SceNpCommonPs4_7DABC125(now, &m_lastReqTime, dur, 0, remain) == 0) {
			return 0;
		}
	}

	SceUInt32 reqId = 0;
	int reqType = 0;
	int ret;

	switch (m_accountState) {
	case 0:
	case 4:
		if (m_presenceState != 2 && m_presenceState != 3) {
			return 0;
		}
		ret = (*sessionRef)->SendLogout(m_npIdStr, callback, &reqId);
		if (ret < 0) {
			return ret;
		}
		reqType = 4;
		break;
	case 2:
		if (m_presenceState < 2 || m_presenceState == 4) {
			ret = (*sessionRef)->SendLogin(m_npIdStr, m_flag, true, callback, &reqId);
			if (ret < 0) {
				return ret;
			}
			reqType = 5;
		} else if (m_presenceState == 3) {
			ret = (*sessionRef)->SendChangeStatus(m_npIdStr, 0, (int)(uintptr_t)&m_onlineTime, callback, &reqId);
			if (ret < 0) {
				return ret;
			}
			reqType = 2;
		} else {
			return 0;
		}
		break;
	case 3:
		if (m_presenceState < 2 || m_presenceState == 4) {
			ret = (*sessionRef)->SendLogin(m_npIdStr, m_flag, true, callback, &reqId);
			if (ret < 0) {
				return ret;
			}
			reqType = 5;
		} else if (m_presenceState == 2) {
			ret = (*sessionRef)->SendChangeStatus(m_npIdStr, 1, 0, callback, &reqId);
			if (ret < 0) {
				return ret;
			}
			reqType = 3;
		} else {
			return 0;
		}
		break;
	default:
		return 0;
	}

	SetPendingRequest(reqId, reqType);
	ret = SceNpCommonPs4_5B904477(&m_lastReqTime);
	return (ret >= 0) ? 0 : ret;
}

void UserContext::TickNoSession(const SceUInt32 *now, bool *outRemove)
{
	if (outRemove != NULL) {
		*outRemove = false;
	}
	if (m_presenceState == 1) {
		SceUInt8 remain[8];
		if (SceNpCommonPs4_7DABC125(now, &m_disconnectTime, 120000000u, 0, remain) == 0) {
			return;
		}
	}
	if (m_presenceState == 1) {
		SetState(0);
	}
	if (outRemove != NULL &&
	    (m_presenceState == 0 || m_presenceState == 4) &&
	    (m_accountState == 0 || m_accountState == 4)) {
		*outRemove = true;
	}
}

int UserContext::TickSessionReady(Session **sessionRef, const SceUInt32 *now, int callback, bool *outRemove)
{
	*outRemove = false;
	if (m_pendingReqId != 0) {
		return 0;
	}
	TickNoSession(now, NULL);
	if ((m_presenceState == 0 || m_presenceState == 4) &&
	    (m_accountState == 0 || m_accountState == 4)) {
		*outRemove = true;
		return 0;
	}
	Session *sess = *sessionRef;
	if (sess != NULL) {
		SceNpCommonPs4_64BAC888(sess);
	}
	int ret = ProcessRequest(&sess, now, callback);
	if (sess != NULL) {
		SceNpCommonPs4_93C97239(sess);
	}
	return (ret < 0) ? ret : 0;
}

int UserContext::HandleReply(const SessionReply *reply)
{
	if (m_pendingReqId == 0 || m_pendingReqId != reply->reqId) {
		return 0;
	}
	if (reply->errCode != 0) {
		m_pendingReqId = 0;
		m_pendingReqType = 0;
		m_retryCount += 1;
		m_retrySec = reply->retrySec;
		SetUserRequestResult(reply->errCode);
		return 0;
	}
	int nextState;
	if (m_pendingReqType == 5) {
		switch (reply->status) {
		case 0:
		case 2:
			nextState = 3;
			break;
		case 1:
			nextState = 2;
			break;
		default:
			return (int)0x8055A22Cu;
		}
	} else {
		nextState = m_pendingReqType;
	}
	m_pendingReqType = 0;
	m_pendingReqId = 0;
	m_retryCount = 0;
	m_retrySec = 0;
	m_lastReqTime = 0;
	SetState(nextState);
	return 0;
}

void UserContext::NotifyError(int errCode)
{
	if (m_pendingReqId != 0) {
		m_pendingReqType = 0;
		m_pendingReqId = 0;
		m_retryCount = 0;
		m_retrySec = 0;
		m_lastReqTime = 0;
	}
	SetState(0);
	SetUserRequestResult(errCode);
}

int UserContext::StartPresenceOnlineRequest(void **reqRef, bool *outHandled)
{
	if (*reqRef == 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StartPresenceOnlineRequest", kUserContextSrcFile, 831, "ASSERT",
			"req"));
	}
	if (*((int *)*reqRef + 3) != 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StartPresenceOnlineRequest", kUserContextSrcFile, 832, "ASSERT",
			"req->GetType() == UserRequest::TYPE_SET_PRESENCE_ONLINE"));
	}
	void *req = *reqRef;
	if (m_accountState != 2) {
		UserRequestSetError(req, (int)0x8055A214u);
		*outHandled = false;
	} else if (m_presenceState == 2) {
		UserRequestSetError(req, 0);
		*outHandled = false;
	} else {
		UserRequestAttachContext(reinterpret_cast<UserRequestNode *>(req), reinterpret_cast<SceUInt8 *>(this), outHandled);
	}
	return 0;
}

void UserContextNotifyError(UserContext *uctx, int errCode)
{
	uctx->NotifyError(errCode);
}

int UserContextNotifySessionLost(UserContext *uctx)
{
	return uctx->HandleSessionLost();
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
