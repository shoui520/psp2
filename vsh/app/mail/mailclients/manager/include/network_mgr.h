/*
 * NetworkRequest (0x8104E398..0x8104E4C8) and NetworkManager (0x8104BF08..0x8104E398).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_NETWORK_MGR_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_NETWORK_MGR_H

#include <stdint.h>
#include <np.h>
#include <std/list>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <common/ref_obj.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>

namespace mail {

class Address;
class GroupInfo;
class UiDb;

template<typename T>
class ValueBox : public paf::common::RefObj {
public:
	explicit ValueBox(const T &val)
		: paf::common::RefObj()
		, m_objectId(0)
		, m_value(val)
	{
	}
	ValueBox() : paf::common::RefObj(), m_objectId(0), m_value() {}
	virtual ~ValueBox() {}

	uint32_t m_objectId;
	T m_value;
};

class NetworkRequest : public paf::common::RefObj {
public:
	enum RequestType {
		REQ_LOOKUP_NPID         = 1,
		REQ_CHECK_RECIPIENT     = 2,
		REQ_CHECK_RECIPIENTS    = 3,
		REQ_FETCH_AVATAR        = 4,
		REQ_FETCH_GROUP_AVATARS = 5,
		REQ_LOAD_THUMB_SURFACE  = 6,
		REQ_GET_TITLE_INFO      = 7
	};

	explicit NetworkRequest(int32_t reqType);
	virtual ~NetworkRequest();

	void SetStringArg(int32_t index, const paf::string &val);
	void SetObjArg(int32_t index, paf::intrusive_ptr<paf::common::RefObj> obj);
	paf::intrusive_ptr<paf::common::RefObj> GetObjArg(int32_t index) { return m_objArgs[index]; }
	void SetResult(int32_t result);
	int32_t Wait(int32_t timeout);
	void Notify();

	uint32_t m_objectId;						/* +0x08 */
	int32_t m_reqType;						/* +0x0C */
	uint32_t m_flags;						/* +0x10 */
	int32_t m_result;						/* +0x14 */
	paf::string m_strArgs[2];					/* +0x18 (24B) */
	int64_t m_intArgs[2];						/* +0x30 (16B) */
	paf::intrusive_ptr<paf::common::RefObj> m_objArgs[2];		/* +0x40 (8B) */
	paf::thread::Semaphore m_sem;					/* +0x48 (4B) */
};

class NetworkManager : public paf::thread::Thread {
public:
	NetworkManager();
	virtual ~NetworkManager();

	int32_t Initialize();
	int32_t Finalize();
	void CheckCallbacks();
	bool IsNetConnected() const;
	bool IsSignedIn() const;

	paf::intrusive_ptr<NetworkRequest> RequestLookupNpId(
		paf::intrusive_ptr<Address> addr, bool urgent);
	paf::intrusive_ptr<NetworkRequest> RequestCheckRecipientsInternal(
		const paf::vector<paf::string> &onlineIds, bool urgent, int32_t reqType);
	paf::intrusive_ptr<NetworkRequest> RequestCheckSingleRecipient(
		const paf::string &onlineId, bool urgent);
	paf::intrusive_ptr<NetworkRequest> RequestCheckRecipients(
		const paf::vector<paf::string> &onlineIds, bool urgent);
	paf::intrusive_ptr<NetworkRequest> RequestFetchAvatar(
		paf::intrusive_ptr<Address> addr, bool urgent);
	paf::intrusive_ptr<NetworkRequest> RequestFetchGroupAvatars(
		paf::intrusive_ptr<GroupInfo> group, bool urgent, int32_t maxCount);
	paf::intrusive_ptr<NetworkRequest> RequestLoadThumbSurface(
		const paf::string &path, bool urgent);
	paf::intrusive_ptr<NetworkRequest> RequestGetTitleInfo(
		const paf::string &titleId, bool urgent);
	void CancelRequests(int32_t reqType, paf::intrusive_ptr<paf::common::RefObj> target);

	int32_t ProcessRequest(paf::intrusive_ptr<NetworkRequest> req);
	virtual void EntryFunction();

	static void OnNetCtlEvent(int32_t eventType, void *arg);
	static void OnNpServiceState(SceNpServiceState state, SceInt32 errCode, void *arg);

	/* Thread base at +0x00 (12B) */
	paf::list<paf::intrusive_ptr<NetworkRequest> > m_requests;	/* +0x0C (12B) */
	paf::intrusive_ptr<NetworkRequest> m_currentRequest;		/* +0x18 */
	paf::thread::Mutex m_mutex;					/* +0x20 (32B) */
	paf::thread::Semaphore m_sem;					/* +0x40 (4B) */
	int32_t m_netState;						/* +0x44 */
	int32_t m_npState;						/* +0x48 */
	UiDb *m_uiDb;							/* +0x4C */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_NETWORK_MGR_H */
