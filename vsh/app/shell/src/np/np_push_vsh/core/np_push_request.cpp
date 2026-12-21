/*
 * np_push_request.cpp
 * Reimplementation of SceShell np_push_vsh Request state machine.
 */
#include "../np_push_internal.h"
#include <libkernel/libkernel.h>

extern "C" {

extern void SceNpCommonPs4_108738F2(void *refObj);
extern void SceNpCommonPs4_BA23AD76(void *refObj);
extern void *SceNpCommonPs4_AEC0DAC5(void *dst, const void *src);
extern void SceNpCommonPs4_988DFD87(void *reqAuth);
extern void SceNpCommonPs4_78CC9FCD(void *reqAuth);
extern int SceNpCommonPs4_191AEA9E(void *httpClient, const void *onlineId, void *reqAuth);

} /* extern "C" */

namespace sce {
namespace Np {
namespace Push {

struct PacketUser;
class Packet {
public:
	int SetTranId(const char *tranId);
	int GetTranId(char *outTranId);
	int GetQueryType(int *outType);
};
static inline int PacketSetTranId(void *pkt, const char *tranId) { return static_cast<Packet *>(pkt)->SetTranId(tranId); }
static inline int PacketGetTranId(void *pkt, char *outTranId) { return static_cast<Packet *>(pkt)->GetTranId(outTranId); }
static inline int PacketGetQueryType(void *pkt, int *outType) { return static_cast<Packet *>(pkt)->GetQueryType(outType); }



static SceInt32 s_nextRequestId = 0;

typedef PushListNode RequestListNode;
/* RequestCallback, SessionRequestLists, RefBaseStub, Request declared in np_push_internal.h */

Request::Request(int type, const void *onlineId, bool needAuth) {
	SceNpCommonPs4_108738F2(this);
	m_type = type;
	m_session = 0;
	SceNpCommonPs4_AEC0DAC5(m_onlineId, onlineId);
	m_needAuth = needAuth;
	sceClibMemset(m_transId, 0, sizeof(m_transId));
	m_state = STATE_IDLE;
	SceNpCommonPs4_1CC3A645(m_callout, GetCalloutContext());
	m_resStatus = 0;
	m_resError = (int)0x8055A200u;
	m_cb = 0;
	m_transType = -1;
	m_reqPkt = 0;
	m_resPkt = 0;
	int prev = SceNpCommonPs4_741F88FE(&s_nextRequestId);
	int id = prev + 1;
	if (prev == -1) {
		id = SceNpCommonPs4_741F88FE(&s_nextRequestId) + 1;
	}
	m_requestId = id;
	GenerateTranId(m_transId);
	m_prev = 0;
	m_next = 0;
}

Request::~Request() {
	if (m_state != STATE_IDLE) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"~Request",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_request.cpp",
			100,
			"ASSERT",
			"m_state == STATE_IDLE"));
	}
	if (m_resPkt != 0) {
		SceNpCommonPs4_93C97239(m_resPkt);
	}
	if (m_reqPkt != 0) {
		SceNpCommonPs4_93C97239(m_reqPkt);
	}
	SceNpCommonPs4_941B0290(m_callout);
	SceNpCommonPs4_1543D7EE(m_onlineId);
	SceNpCommonPs4_BA23AD76(this);
}

void Request::UnlinkFromList() {
	if (m_state <= STATE_IDLE) {
		return;
	}
	if (m_state <= STATE_RUNNING) {
		if (m_prev != 0) {
			m_prev->m_next = m_next;
		} else {
			m_session->runningTail = m_next;
		}
		if (m_next != 0) {
			m_next->m_prev = m_prev;
		} else {
			m_session->runningHead = m_prev;
		}
		m_state = STATE_IDLE;
		m_prev = 0;
		m_next = 0;
	} else if (m_state <= STATE_FINISHED) {
		if (m_prev != 0) {
			m_prev->m_next = m_next;
		} else {
			m_session->finishedTail = m_next;
		}
		if (m_next != 0) {
			m_next->m_prev = m_prev;
		} else {
			m_session->finishedHead = m_prev;
		}
		m_state = STATE_IDLE;
		m_prev = 0;
		m_next = 0;
	}
}

__attribute__((noinline)) void Request::RemoveFromPending(void **outRef, Request *self) {
	*outRef = 0;
	RequestListNode *sentinel = self->m_session->pendingSentinel;
	RequestListNode *cur = (sentinel != 0) ? sentinel->next : 0;
	while (cur != sentinel) {
		if (cur->value == self) {
			*outRef = self;
			SceNpCommonPs4_64BAC888(self);
			PushRefList *pending = reinterpret_cast<PushRefList *>(&self->m_session->pendingSentinel);
			PushListNode *node = reinterpret_cast<PushListNode *>(cur);
			pending->EraseTyped<6, true>(&node);
			return;
		}
		cur = cur->next;
	}
}

int Request::Start(void *const *pktPtr, SessionRequestLists *session, int timeoutMs, RequestCallback *cb) {
	if (m_type != TYPE_REQUEST_TRANSACTION) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Start",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_request.cpp",
			265,
			"ASSERT",
			"m_type == TYPE_REQUEST_TRANSACTION"));
	}

	SceNpCommonPs4_A2A8493B(session->mutex);
	m_session = session;
	m_transType = static_cast<const int *>(*pktPtr)[3];
	int ret = PacketSetTranId(*pktPtr, m_transId);
	if (ret < 0) {
		SceNpCommonPs4_6BA5A164(session->mutex);
		return ret;
	}

	PushRefList *pending = reinterpret_cast<PushRefList *>(&session->pendingSentinel);
	PushListNode *node = pending->PushBack(this);
	if (node == 0) {
		SceNpCommonPs4_6BA5A164(session->mutex);
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}

	ret = SceNpCommonPs4_ED3D9A81(m_callout, timeoutMs, static_cast<CalloutHandler *>(this));
	if (ret >= 0) {
		void *pkt = *pktPtr;
		if (pkt != 0) {
			SceNpCommonPs4_64BAC888(pkt);
		}
		if (pkt != m_reqPkt) {
			if (m_reqPkt != 0) {
				SceNpCommonPs4_93C97239(m_reqPkt);
			}
			m_reqPkt = pkt;
			if (pkt != 0) {
				SceNpCommonPs4_64BAC888(pkt);
			}
		}
		if (pkt != 0) {
			SceNpCommonPs4_93C97239(pkt);
		}
		m_cb = cb;
		UnlinkFromList();
		m_prev = 0;
		m_next = m_session->runningTail;
		if (m_session->runningTail != 0) {
			m_session->runningTail->m_prev = this;
		}
		if (m_session->runningHead == 0) {
			m_session->runningHead = this;
		}
		m_session->runningTail = this;
		m_state = STATE_RUNNING;
		SceNpCommonPs4_6BA5A164(session->mutex);
		return 0;
	}

	void *removed = 0;
	RemoveFromPending(&removed, this);
	if (removed != 0) {
		SceNpCommonPs4_93C97239(removed);
	}
	SceNpCommonPs4_6BA5A164(session->mutex);
	return ret;
}

inline __attribute__((always_inline)) void Request::Cancel() {
	void *mutex = m_session->mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	SceNpCommonPs4_7A30E24E(m_callout);
	m_cb = 0;
	if (m_reqPkt != 0) {
		SceNpCommonPs4_93C97239(m_reqPkt);
		m_reqPkt = 0;
	}
	UnlinkFromList();
	void *removed = 0;
	RemoveFromPending(&removed, this);
	if (removed != 0) {
		SceNpCommonPs4_93C97239(removed);
	}
	SceNpCommonPs4_6BA5A164(mutex);
}

void Request::SetResultErrorImpl(int err) {
	if (m_type != TYPE_REQUEST_TRANSACTION && m_type != TYPE_QUERY_REQUEST) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetResultErrorImpl",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_request.cpp",
			568,
			"ASSERT",
			"m_type == TYPE_REQUEST_TRANSACTION || m_type == TYPE_QUERY_REQUEST"));
	}
	if (m_state == STATE_RUNNING) {
		m_resError = err;
		m_resStatus = 0;
		UnlinkFromList();
		m_prev = 0;
		m_next = m_session->finishedTail;
		if (m_session->finishedTail != 0) {
			m_session->finishedTail->m_prev = this;
		}
		if (m_session->finishedHead == 0) {
			m_session->finishedHead = this;
		}
		m_session->finishedTail = this;
		m_state = STATE_FINISHED;
	}
}

void Request::SetResultReceivedReqTransResponse(void *const *pktPtr) {
	if (m_type != TYPE_REQUEST_TRANSACTION) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetResultReceivedReqTransResponse",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_request.cpp",
			483,
			"ASSERT",
			"m_type == TYPE_REQUEST_TRANSACTION"));
	}
	void *mutex = m_session->mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	if (m_state != STATE_RUNNING) {
		SceNpCommonPs4_6BA5A164(mutex);
		return;
	}

	int status = 0;
	int code = -1;
	int ret = PacketGetReturnCode(*pktPtr, &code);
	if (ret >= 0) {
		if (code == 0 ||
		    (m_transType == 1001 && code == 0x00201401) ||
		    (m_transType == 1002 && code == 0x00201403)) {
			m_resStatus = 0;
			m_resError = 0;
		} else {
			if (!PacketHasErrorSource(*pktPtr)) {
				status = 2;
			} else {
				ret = PacketGetErrorSource(*pktPtr, &status);
				if (ret < 0) {
					SetResultErrorImpl(ret);
					SceNpCommonPs4_6BA5A164(mutex);
					return;
				}
			}
			SceUInt32 mapped = (code >= 0 && code <= 0x00BFFFFF)
				? (static_cast<SceUInt32>(code) | 0x82000000u)
				: 0x82FFFFFFu;
			m_resStatus = status;
			m_resError = static_cast<int>(mapped);
		}

		void *pkt = *pktPtr;
		if (pkt != 0) {
			SceNpCommonPs4_64BAC888(pkt);
		}
		if (pkt != m_resPkt) {
			if (m_resPkt != 0) {
				SceNpCommonPs4_93C97239(m_resPkt);
			}
			m_resPkt = pkt;
			if (pkt != 0) {
				SceNpCommonPs4_64BAC888(pkt);
			}
		}
		if (pkt != 0) {
			SceNpCommonPs4_93C97239(pkt);
		}
		UnlinkFromList();
		m_prev = 0;
		m_next = m_session->finishedTail;
		if (m_session->finishedTail != 0) {
			m_session->finishedTail->m_prev = this;
		}
		if (m_session->finishedHead == 0) {
			m_session->finishedHead = this;
		}
		m_session->finishedTail = this;
		m_state = STATE_FINISHED;
	} else {
		SetResultErrorImpl(ret);
	}
	SceNpCommonPs4_6BA5A164(mutex);
}

void Request::SetResultReceivedQueryResponse(void *const *pktPtr) {
	if (m_type != TYPE_QUERY_REQUEST) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetResultReceivedQueryResponse",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_request.cpp",
			379,
			"ASSERT",
			"m_type == TYPE_QUERY_REQUEST"));
	}
	void *mutex = m_session->mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	if (m_state != STATE_RUNNING) {
		SceNpCommonPs4_6BA5A164(mutex);
		return;
	}

	int resType = 0;
	int ret = PacketGetQueryType(*pktPtr, &resType);
	if (ret >= 0) {
		if (resType == 3) {
			m_resStatus = 0;
			m_resError = 0;
		} else if (resType == 4) {
			int status = 0;
			int code = -1;
			if (PacketHasErrorSource(*pktPtr)) {
				ret = PacketGetErrorSource(*pktPtr, &status);
				if (ret < 0) {
					SetResultErrorImpl(ret);
					SceNpCommonPs4_6BA5A164(mutex);
					return;
				}
			}
			if (status == 2) {
				ret = PacketGetReturnCode(*pktPtr, &code);
				if (ret < 0) {
					SetResultErrorImpl(ret);
					SceNpCommonPs4_6BA5A164(mutex);
					return;
				}
				ProtocolVersion verInfo = GetPushProtocolVersion(0);
				if (verInfo == ProtocolVersion(0x10000)) {
					m_resError = (int)0x8055A20Eu;
				} else {
					SceUInt32 mapped = (code >= 0 && code <= 0x00BFFFFF)
						? (static_cast<SceUInt32>(code) | 0x82000000u)
						: 0x82FFFFFFu;
					m_resError = static_cast<int>(mapped);
				}
			} else if (status == 1) {
				m_resError = 0;
			} else {
				m_resError = (int)0x8055A220u;
			}
			m_resStatus = status;
		} else {
			m_resError = (int)0x8055A221u;
			m_resStatus = 0;
		}

		void *pkt = *pktPtr;
		if (pkt != 0) {
			SceNpCommonPs4_64BAC888(pkt);
		}
		if (pkt != m_resPkt) {
			if (m_resPkt != 0) {
				SceNpCommonPs4_93C97239(m_resPkt);
			}
			m_resPkt = pkt;
			if (pkt != 0) {
				SceNpCommonPs4_64BAC888(pkt);
			}
		}
		if (pkt != 0) {
			SceNpCommonPs4_93C97239(pkt);
		}
		UnlinkFromList();
		m_prev = 0;
		m_next = m_session->finishedTail;
		if (m_session->finishedTail != 0) {
			m_session->finishedTail->m_prev = this;
		}
		if (m_session->finishedHead == 0) {
			m_session->finishedHead = this;
		}
		m_session->finishedTail = this;
		m_state = STATE_FINISHED;
	} else {
		SetResultErrorImpl(ret);
	}
	SceNpCommonPs4_6BA5A164(mutex);
}

void Request::SetResultError(int err) {
	if (m_type != TYPE_REQUEST_TRANSACTION && m_type != TYPE_QUERY_REQUEST) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetResultError",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_request.cpp",
			598,
			"ASSERT",
			"m_type == TYPE_REQUEST_TRANSACTION || m_type == TYPE_QUERY_REQUEST"));
	}
	void *mutex = m_session->mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	SetResultErrorImpl(err);
	SceNpCommonPs4_6BA5A164(mutex);
}

inline __attribute__((always_inline)) void Request::PopIfReady(void **outRef) {
	void *mutex = m_session->mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	bool ready = (m_type == TYPE_REQUEST_TRANSACTION || m_type == TYPE_QUERY_REQUEST)
		? (m_state == STATE_FINISHED)
		: (m_state == STATE_RUNNING);
	if (!ready) {
		*outRef = 0;
		SceNpCommonPs4_6BA5A164(mutex);
		return;
	}
	UnlinkFromList();
	RemoveFromPending(outRef, this);
	SceNpCommonPs4_6BA5A164(mutex);
}

void Request::InvokeCallback() {
	if (m_cb == 0) {
		return;
	}
	void *resPkt = m_resPkt;
	if (resPkt != 0) {
		SceNpCommonPs4_64BAC888(resPkt);
	}
	m_cb->OnComplete(m_requestId, m_type, m_resError, &resPkt, m_userParamLo, m_userParamHi);
	if (resPkt != 0) {
		SceNpCommonPs4_93C97239(resPkt);
	}
}

int Request::PrepareSendPacket(void *httpClient, void **outPkt) {
	void *pkt = m_reqPkt;
	if (pkt != 0) {
		SceNpCommonPs4_64BAC888(pkt);
	}
	if (m_needAuth) {
		char reqAuth[0x110];
		SceNpCommonPs4_988DFD87(reqAuth);
		int ret = SceNpCommonPs4_191AEA9E(httpClient, m_onlineId, reqAuth);
		if (ret >= 0) {
			ret = PacketSetAuthAccessToken(pkt, reqAuth);
		}
		SceNpCommonPs4_78CC9FCD(reqAuth);
		if (ret < 0) {
			if (pkt != 0) {
				SceNpCommonPs4_93C97239(pkt);
			}
			return ret;
		}
	}
	if (pkt != *outPkt) {
		if (*outPkt != 0) {
			SceNpCommonPs4_93C97239(*outPkt);
		}
		*outPkt = pkt;
		if (pkt != 0) {
			SceNpCommonPs4_64BAC888(pkt);
		}
	}
	if (m_reqPkt != 0) {
		SceNpCommonPs4_93C97239(m_reqPkt);
		m_reqPkt = 0;
	}
	if (pkt != 0) {
		SceNpCommonPs4_93C97239(pkt);
	}
	return 0;
}

void Request::OnCalloutTimeout() {
	SetResultError((int)0x8055A212u);
	reinterpret_cast<Session *>(m_session)->DisconnectCmd();
}

void RequestCancel(void *req) {
	static_cast<Request *>(req)->Cancel();
}

void RequestSetError(void *req, int err) {
	static_cast<Request *>(req)->SetResultError(err);
}

void RequestGetNext(void **outReqRef, void *req) {
	static_cast<Request *>(req)->PopIfReady(outReqRef);
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
