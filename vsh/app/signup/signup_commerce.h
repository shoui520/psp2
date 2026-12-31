#pragma once

#include <stdint.h>
#include "signup_internal.h"

#define SIGNUP_ERR_COMMERCE_NOT_FOUND		static_cast<int32_t>(0x80551004U)
#define SIGNUP_ERR_COMMERCE_LOGIN_FAILED	static_cast<int32_t>(0x80551014U)
#define SIGNUP_ERR_COMMERCE_SESSION_EXIST	static_cast<int32_t>(0x80551058U)
#define SIGNUP_ERR_COMMERCE_SUB_REQUIRED	static_cast<int32_t>(0x80551064U)
#define SIGNUP_ERR_COMMERCE_EMAIL_UNVERIFIED	static_cast<int32_t>(0x80551072U)
#define SIGNUP_ERR_COMMERCE_NO_MEM		static_cast<int32_t>(0x80AF0022U)

int32_t SignupCommerceInit();
int32_t SignupCommerceTerm();
int32_t SignupCommerceSetEnv(int32_t mode);
void SignupCommerceCloseSession();

class SignupCommerce2RequestTask : public SignupJobTask {
public:
	explicit SignupCommerce2RequestTask(Callback1<int32_t> *callback);
	virtual ~SignupCommerce2RequestTask();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual int32_t CreateReq() = 0;
	virtual int32_t SendReq() = 0;
	virtual int32_t RecvResp() = 0;
	virtual void Cancel();

	uint32_t m_reqId;
	uint32_t m_respSize;
};

class SignupCommerce2InitTask : public SignupJobTask {
public:
	explicit SignupCommerce2InitTask(Callback1<int32_t> *callback);
	virtual int32_t Run();
};

class SignupCommerce2TermTask : public SignupJobTask {
public:
	explicit SignupCommerce2TermTask(Callback1<int32_t> *callback);
	virtual int32_t Run();
};

class SignupCommerce2LogoutTask : public SignupCommerce2RequestTask {
public:
	explicit SignupCommerce2LogoutTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class SignupCommerce2GetCountryListTask : public SignupCommerce2RequestTask {
public:
	explicit SignupCommerce2GetCountryListTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CheckDobTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CheckDobTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class SignupCommerce2AcceptEulaTask : public SignupCommerce2RequestTask {
public:
	explicit SignupCommerce2AcceptEulaTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
};

class Commerce2GetSecQuestionsTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetSecQuestionsTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2GetStatesTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetStatesTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CheckSignInOnlineTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CheckSignInOnlineTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2VerifyCredentialsTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2VerifyCredentialsTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2SetSecQuestionTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2SetSecQuestionTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CheckOnlineIdTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CheckOnlineIdTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CheckNameOnlineIdTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CheckNameOnlineIdTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2PostalLookupTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2PostalLookupTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2SetAddressTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2SetAddressTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2SetOptInTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2SetOptInTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CreateAccountTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CreateAccountTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2GetProfileTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetProfileTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
};

class Commerce2GetBillingTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetBillingTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CheckSubBillingTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CheckSubBillingTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2VerifySubBillingTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2VerifySubBillingTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
};

class Commerce2ConfirmSubAccountTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2ConfirmSubAccountTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2SetBillingTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2SetBillingTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2LoginTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2LoginTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2AutoLoginTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2AutoLoginTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class SignupCommerce2PasswordLoginTask : public SignupCommerce2RequestTask {
public:
	explicit SignupCommerce2PasswordLoginTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2MasterLoginTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2MasterLoginTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2SubAccountRegisterTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2SubAccountRegisterTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
};

class SignupCommerce2SendResetMailTask : public SignupCommerce2RequestTask {
public:
	explicit SignupCommerce2SendResetMailTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2GetSubProfileTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetSubProfileTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2GetNameInfoTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetNameInfoTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2GetAddressTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetAddressTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2GetOptInTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2GetOptInTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CheckSecurityTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CheckSecurityTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t Run();
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
	virtual void OnComplete(int32_t result);
};

class Commerce2CheckSingleOnlineIdTask : public SignupCommerce2RequestTask {
public:
	explicit Commerce2CheckSingleOnlineIdTask(Callback1<int32_t> *callback)
		: SignupCommerce2RequestTask(callback) {}
	virtual int32_t CreateReq();
	virtual int32_t SendReq();
	virtual int32_t RecvResp();
};
