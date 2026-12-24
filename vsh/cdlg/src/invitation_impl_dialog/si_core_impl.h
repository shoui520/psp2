/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SceSiCoreImpl, the thread that runs the session invitation requests.
 */
#ifndef INVITATION_IMPL_SI_CORE_IMPL_H
#define INVITATION_IMPL_SI_CORE_IMPL_H

#include <std/list>
#include <thread/thread.h>
#include "si_request.h"

namespace si_core {

class SceSiCoreImpl : public ISiCore, public paf::thread::Thread {
public:
	SceSiCoreImpl();
	virtual ~SceSiCoreImpl();

	virtual SceInt32 Initialize(SceInt32 libCtxId, const SiWebApiOps *ops,
				    SiCoreCallback cb, void *userData);
	virtual SceInt32 Terminate();
	virtual void AbortRequest(SceInt32 reqId);
	virtual SceInt32 RequestCreateSession(const ISiCreateSessionParam *param);
	virtual SceInt32 RequestUpdateSession(const char *sessionId,
					      const ISiUpdateSessionParam *param);
	virtual SceInt32 RequestDeleteSession(const char *sessionId);
	virtual SceInt32 RequestJoinSession(const char *sessionId);
	virtual SceInt32 RequestLeaveSession(const char *sessionId, const char *onlineId);
	virtual SceInt32 RequestSessionList(SceUInt32 fieldsMask);
	virtual SceInt32 RequestSessionInfo(const char *sessionId, SceUInt32 fieldsMask);
	virtual SceInt32 RequestSessionData(const char *sessionId, const DataSource *dest);
	virtual SceInt32 RequestSessionImage(const char *sessionId, const DataSource *dest);
	virtual SceInt32 RequestChangeableSessionData(const char *sessionId,
						      const DataSource *dest);
	virtual SceInt32 RequestUploadSessionImage(const char *sessionId,
						   const DataSource *src);
	virtual SceInt32 RequestUploadChangeableSessionData(const char *sessionId,
							    const DataSource *src);
	virtual SceInt32 RequestSendInvitation(const char *sessionId,
					       const ISiSendInvitationParam *param,
					       bool forward);
	virtual SceInt32 RequestUpdateInvitationFlag(const char *invitationId,
						     SceUInt32 flagMask);
	virtual SceInt32 RequestDeleteInvitation(const char *invitationId);
	virtual SceInt32 RequestLastInvitationId();
	virtual SceInt32 RequestInvitationList(SceUInt32 fieldsMask, SceUInt64 sinceUpdateTick,
					       SceInt32 seenFilter);
	virtual SceInt32 RequestInvitationDetail(const char *invitationId,
						 SceUInt32 fieldsMask);
	virtual SceInt32 RequestInvitationData(const char *invitationId,
					       const DataSource *dest);
	virtual SceInt32 RequestIndexIcon(const char *invitationId,
					  const DataSource *dest);
	SceInt32 CreateRequest(int libCtxId, const char *apiGroup, const char *path,
			       SceNpWebApiHttpMethod method, const SceNpWebApiContentParameter *content,
			       const void *extraData, SceInt64 *outReqId);
	void InvokeCallback(const SiCallbackEvent &ev);

private:
	SceInt32 EnqueueRequest(const IntrusivePtr<SiRequestBase> &req, SceUInt32 flags);
	SceInt32 ExecuteRequest(SiRequestBase *req);
	void OnPushEvent(SceInt32 userCtxId, SceInt32 cbId, const char *serviceName,
			 const PushUserInfo *fromUser, const PushUserInfo *toUser,
			 const char *dataType, const char *body, SceSize bodyLen);
	virtual void EntryFunction();

	static void OnPush(SceInt32 userCtxId, SceInt32 cbId, const char *serviceName,
			   const PushUserInfo *fromUser, const PushUserInfo *toUser,
			   const char *dataType, const char *body, SceSize bodyLen, void *userArg);
	static void DefaultCallback(const SiCallbackEvent *ev, void *userData);

	SceInt32 m_libCtxId;
	SiCoreCallback m_callback;
	void *m_userData;
	paf::string m_onlineId;
	paf::list<IntrusivePtr<SiRequestBase> > m_queue;
	Semaphore m_queueSema;
	Mutex m_queueMutex;
	SiWebApiOps m_ops;
};

} /* namespace si_core */

#endif /* INVITATION_IMPL_SI_CORE_IMPL_H */
