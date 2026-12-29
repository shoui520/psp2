#pragma once

#include <stdint.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <std/list>
#include <std/string>
#include "signup_http.h"
#include "signup_internal.h"

#define SIGNUP_NSX_SPC_REGTOP		33028
#define SIGNUP_NSX_SPC_EMAILVERIFY	36893
#define SIGNUP_NSX_SPC_LEGALTEXT	404

#define SIGNUP_ERROR_NSX_NOT_FOUND	static_cast<int32_t>(0x80AF0025U)
#define SIGNUP_ERROR_NSX_NOMEM		static_cast<int32_t>(0x80AF0022U)
#define SIGNUP_ERROR_NSX_EMPTY_BODY	static_cast<int32_t>(0x81000009U)

typedef Callback3<int32_t, const paf::string &, const paf::string &> SignupNsxRegTopCallback;

class SignupNsxClient;

class SignupNsxJobBase : public SignupHttpRequestJob {
public:
	SignupNsxJobBase(SignupNsxClient *client, const char *url,
			 Callback2<SignupHttpRequestJob *, int32_t> *callback);
	virtual ~SignupNsxJobBase();
	virtual int32_t Run();
	virtual int32_t ParseResponse() = 0;

protected:
	void *m_parser;
};

class SignupNsxRegTopJob : public SignupNsxJobBase {
public:
	SignupNsxRegTopJob(SignupNsxClient *client,
			   Callback2<SignupHttpRequestJob *, int32_t> *onHttpDone,
			   SignupNsxRegTopCallback *onComplete);
	virtual ~SignupNsxRegTopJob();
	virtual void OnFinished(int32_t result);
	virtual int32_t ParseResponse();

	paf::string m_materialUrl;
	paf::string m_materialId;
	SignupNsxRegTopCallback *m_onComplete;
};

class SignupNsxEmailVerifyJob : public SignupNsxJobBase {
public:
	SignupNsxEmailVerifyJob(SignupNsxClient *client,
				Callback2<SignupHttpRequestJob *, int32_t> *onHttpDone,
				Callback1<int32_t> *onComplete);
	virtual ~SignupNsxEmailVerifyJob();
	virtual void OnFinished(int32_t result);
	virtual int32_t ParseResponse();

	Callback1<int32_t> *m_onComplete;
};

class SignupNsxLegalTextJob : public SignupNsxJobBase {
public:
	SignupNsxLegalTextJob(SignupNsxClient *client,
			      Callback2<SignupHttpRequestJob *, int32_t> *onHttpDone,
			      Callback1<int32_t> *onComplete);
	virtual ~SignupNsxLegalTextJob();
	virtual void OnFinished(int32_t result);
	virtual int32_t ParseResponse();

	Callback1<int32_t> *m_onComplete;
};

class SignupNsxClient : public SignupHttpClient {
public:
	explicit SignupNsxClient(paf::job::JobQueue *queue);
	virtual ~SignupNsxClient();

	void FetchRegTop(SignupNsxRegTopCallback *onComplete);
	void FetchEmailVerify(Callback1<int32_t> *onComplete);
	void FetchLegalText(Callback1<int32_t> *onComplete);
};
