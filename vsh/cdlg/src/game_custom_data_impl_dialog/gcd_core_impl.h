/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * SceGcdCoreImpl, the thread that runs the game custom data requests.
 */
#ifndef GCD_IMPL_GCD_CORE_IMPL_H
#define GCD_IMPL_GCD_CORE_IMPL_H

#include <std/list>
#include <thread/thread.h>
#include "gcd_request.h"

namespace gcd_core {

class SceGcdCoreImpl : public IGcdCore, public paf::thread::Thread {
public:
	SceGcdCoreImpl(SceInt32 priority, SceSize stackSize);
	virtual ~SceGcdCoreImpl();

	virtual SceInt32 Initialize(SceInt32 libCtxId, const GcdWebApiOps *ops,
				    GcdCoreCallback cb, void *userData);
	virtual SceInt32 Terminate();
	virtual void AbortRequest(SceInt32 reqId);
	virtual SceInt32 RequestList(SceInt32 limit, SceInt32 offset, SceUInt32 fieldsMask);
	virtual SceInt32 RequestSend(const IGcdSendParam *param, bool forward);
	virtual SceInt32 RequestDetail(const char *itemId, SceUInt32 fieldsMask);
	virtual SceInt32 RequestGameData(const char *itemId, const DataSource *dest);
	virtual SceInt32 RequestThumbnail(const char *itemId, const DataSource *dest);
	virtual SceInt32 RequestIndexIcon(const char *itemId, const DataSource *dest);
	virtual SceInt32 RequestUpdateFlag(const char *itemId, SceInt32 flagKind);
	virtual SceInt32 RequestDelete(const char *itemId);

	SceInt32 CreateRequest(int libCtxId, const char *apiGroup, const char *path,
			       SceNpWebApiHttpMethod method, const SceNpWebApiContentParameter *content,
			       const void *extraData, SceInt64 *outReqId);
	void InvokeCallback(const GcdCallbackEvent &ev);

private:
	SceInt32 EnqueueRequest(const IntrusivePtr<GcdRequestBase> &req, SceUInt32 flags);
	SceInt32 ExecuteRequest(GcdRequestBase *req);
	virtual void EntryFunction();

	static void OnPush(SceInt32 userCtxId, SceInt32 cbId, const char *serviceName,
			   const PushUserInfo *fromUser, const PushUserInfo *toUser,
			   const char *dataType, const char *body, SceSize bodyLen, void *userArg);
	static void DefaultCallback(const GcdCallbackEvent *ev, void *userData);

	SceInt32 m_libCtxId;
	GcdCoreCallback m_callback;
	void *m_userData;
	paf::string m_onlineId;
	paf::list<IntrusivePtr<GcdRequestBase> > m_queue;
	Semaphore m_queueSema;
	Mutex m_queueMutex;
	GcdWebApiOps m_ops;
};

} /* namespace gcd_core */

#endif /* GCD_IMPL_GCD_CORE_IMPL_H */
