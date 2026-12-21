/*
 * bindlib/bindlib.h: SceBindLib internal classes for PSN account binding,
 * SceNpCommerce2 async requests, and SceBindLibJobQueue (0x81046ce0..0x81049de4).
 */
#ifndef INITIALSETUP_BINDLIB_H
#define INITIALSETUP_BINDLIB_H

#include <stdint.h>
#include <std/string>
#include <job/job.h>
#include "initialsetup_plugin/initialsetup_plugin.h"

namespace bindlib {

class Callback {
public:
	virtual ~Callback() {}
	virtual void Invoke(int32_t result) = 0;
};

class OpCallback {
public:
	virtual ~OpCallback() {}
	virtual void Invoke(int32_t result) = 0;
};

class FuncCallback : public OpCallback {
public:
	FuncCallback(NpAccountCallback cb, void *userdata)
		: m_callback(cb), m_userdata(userdata)
	{
	}
	virtual ~FuncCallback() {}
	virtual void Invoke(int32_t result)
	{
		if (m_callback != NULL)
			m_callback(result, m_userdata);
	}

private:
	NpAccountCallback m_callback;
	void *m_userdata;
};

template <typename T>
class MemberCallback : public Callback {
public:
	typedef void (T::*Method)(int32_t);

	MemberCallback(T *obj, Method method)
		: m_obj(obj), m_method(method), m_reserved(0)
	{
	}
	virtual ~MemberCallback() {}
	virtual void Invoke(int32_t result)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(result);
	}

private:
	T *m_obj;
	Method m_method;
	int32_t m_reserved;
};

class PowerTickGuard {
public:
	PowerTickGuard();
	virtual ~PowerTickGuard();
	void Start();

private:
	static void OnMainThreadTick(void *userdata);
	bool m_registered;
};

class Task {
public:
	inline __attribute__((noinline)) explicit Task(Callback *callback)
		: m_callback(callback)
	{
	}
	virtual ~Task();
	virtual void Start() = 0;
	virtual void Abort() = 0;
	virtual void FinishAndDelete(int32_t result);
	virtual void NotifyCallback(int32_t result);

protected:
	Callback *m_callback;
};

class JobTask : public Task, public paf::job::JobItem {
public:
	inline __attribute__((noinline)) JobTask(paf::job::JobQueue *queue, Callback *callback, const char *name)
		: Task(callback),
		  paf::job::JobItem((name != NULL) ? name : "SceBindLibJob", NULL),
		  m_queue(queue)
	{
	}
	virtual ~JobTask();
	virtual void Start();
	virtual void Abort();
	virtual void FinishAndDelete(int32_t result);
	virtual void Finish(int32_t result);

protected:
	paf::job::JobQueue *m_queue;
};

class Operation {
public:
	inline __attribute__((noinline)) Operation()
		: m_callback(NULL), m_result(0x7FFFFFFF)
	{
		m_powerTick.Start();
	}
	virtual ~Operation();
	virtual void Start(Callback *callback);
	virtual void Complete(int32_t result);
	virtual void DispatchComplete();
	virtual void Abort();

protected:
	Callback *m_callback;
	int32_t m_result;
	PowerTickGuard m_powerTick;
};

struct CommerceAccountData {
	uint8_t header[0x60];
	uint64_t accountId;
	const char *onlineId;
	const char *countryCode;
	const char *langCode;
	uint8_t mid[0x0c];
	int32_t age;
	uint8_t tail[0x14];
};

struct CommerceSubAccountData {
	uint8_t header[0x88];
	int32_t accountFlag;
	uint8_t tail[0x10];
};

struct CommerceCardTypeEntry {
	uint8_t header[0x60];
	const char *cardType;
	const char *displayName;
	uint8_t tail[4];
};

struct CommerceCardResult {
	uint8_t header[0x60];
	uint32_t cardTypeCount;
	uint8_t tail[0x1c];
};

struct CommerceCardDetail {
	uint8_t header[0x5c];
	const char *maskedNumber;
	const char *cardType;
	uint8_t mid[0x10];
	const char *holderName;
	uint8_t tail[0x08];
};

struct CommerceCardUpdateParam {
	uint8_t header[0x14];
	int32_t startMonth;
	int32_t startYear;
	int32_t expireMonth;
	int32_t expireYear;
	const char *securityCode;
	const char *issueNumber;
	uint8_t tail[0x38];
};

class AccountState {
public:
	inline __attribute__((always_inline)) AccountState()
		: m_accountId(0),
		  m_langIndex(-1),
		  m_yob(0),
		  m_mob(0),
		  m_dob(0),
		  m_accountFlag(0)
	{
		sce_paf_memset(m_email, 0, sizeof(m_email));
		sce_paf_memset(m_password, 0, sizeof(m_password));
		sce_paf_memset(m_onlineId, 0, sizeof(m_onlineId));
	}
	virtual ~AccountState();

	void ResetCredentials(const char *email, const char *password);
	int32_t UpdateFromCommerce(const CommerceAccountData *data);
	int32_t UpdateAccountFlag(const CommerceSubAccountData *data);
	int32_t BuildLegalUrl(uint32_t docType, paf::string *outUrl);

	static void Create();
	static void Destroy();

	char m_email[64];
	char m_password[31];
	char m_onlineId[17];
	uint64_t m_accountId;
	paf::string m_country;
	paf::string m_lang;
	int32_t m_langIndex;
	int32_t m_yob;
	int32_t m_mob;
	int32_t m_dob;
	int32_t m_accountFlag;
};

class CardState {
public:
	inline __attribute__((always_inline)) CardState()
		: m_isMaestroOrSolo(0),
		  m_langIndex(-1),
		  m_accountFlag(0)
	{
		sce_paf_memset(m_securityCode, 0, 5);
		sce_paf_memset(m_issueNumber, 0, 5);
	}
	virtual ~CardState();

	int32_t ParseFromCommerce(const void *buf, uint32_t size);
	void ClearCardType();
	void SetCardInput(const NpAccountCreateParam *param);

	static void Create();
	static void Destroy();

	int32_t m_isMaestroOrSolo;
	paf::string m_cardType;
	paf::string m_holderName;
	paf::string m_maskedNumber;
	paf::string m_displayName;
	int32_t m_langIndex;
	int32_t m_accountFlag;
	int32_t m_expireYear;
	int32_t m_expireMonth;
	char m_securityCode[8];
	int32_t m_startYear;
	int32_t m_startMonth;
	char m_issueNumber[8];
};

} /* namespace bindlib */

#endif /* INITIALSETUP_BINDLIB_H */
