/*
 * signup_commerce.cpp: SceNpCommerce2 session lifecycle and async request tasks
 * (0x8102dada..0x8102fd4c).
 */
#include <stddef.h>
#include <stdint.h>
#include <common/char_encoding.h>
#include <kernel/sysmodule.h>
#include <std/string.h>
#include "signup_account_models.h"
#include "signup_commerce.h"
#include "signup_internal.h"

extern "C" {
int32_t sceNpCommerce2Init();
int32_t sceNpCommerce2Term();
int32_t sceNpCommerce2AbortReq(uint32_t reqId);
int32_t sceNpCommerce2DestroyReq(uint32_t reqId);

int32_t SceNpCommerce2_25C58D33();
int32_t SceNpCommerce2_AA090F5E(int32_t mode, uint32_t *outCtxId);
int32_t SceNpCommerce2_1EC16D19(uint32_t ctxId);
int32_t SceNpCommerce2_BC89C4D3(int32_t flag);
int32_t SceNpCommerce2_8ECAE666(uint32_t ctxId, int32_t env);

int32_t SceNpCommerce2_749C8571(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_D09A38DA(uint32_t reqId);
int32_t SceNpCommerce2_45ACE466(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_5A1ACD90(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_E8F39860(uint32_t reqId, const char *country, const char *lang,
				int32_t year, int32_t month, int32_t day, int32_t flag);
int32_t SceNpCommerce2_A6CC5E4A(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_2837D9E2(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_0DE0C8B1(const void *ctx, void *outInfo);

int32_t SceNpCommerce2_95C185B5(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_D3509F1B(uint32_t reqId);
int32_t SceNpCommerce2_8D8509B1(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_F8D3F362(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_C9C5EBF7(uint32_t reqId);
int32_t SceNpCommerce2_22640144(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_693EAE89(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_BD0555F8(uint32_t reqId, const char *onlineId, uint32_t onlineIdLen,
				const char *name, uint32_t nameLen, int32_t a, int32_t b, int32_t gender);
int32_t SceNpCommerce2_E6BB6285(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_65743DF2(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_E13EBC17(uint32_t reqId, const char *code1, const char *code2);
int32_t SceNpCommerce2_39E7EB72(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_76DA0D80(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_F50D7BE4(uint32_t reqId, int32_t flag);
int32_t SceNpCommerce2_F40D2B1E(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_B7D151D1(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_92DCC788(uint32_t reqId, const char *signInId, const char *password,
				int32_t questionId, const char *answer, uint32_t answerLen);
int32_t SceNpCommerce2_C81DF030(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_8F24F115(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_1B0B5798(const void *ctx, uint32_t index, void *out);

int32_t SceNpCommerce2_6E0F1699(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_BAB8A533(uint32_t reqId, const char *onlineId);
int32_t SceNpCommerce2_E89CF937(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_8AA18E16(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_528BF506(uint32_t reqId, const char *onlineId);
int32_t SceNpCommerce2_7B93B7A6(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_984036CB(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_F9730784(uint32_t reqId, const char *postalCode);
int32_t SceNpCommerce2_97BE12D0(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_4E4A2898(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_D4D3D6D2(uint32_t reqId, const void *addrParam);
int32_t SceNpCommerce2_E16A3E4F(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_1729CBC6(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_81C509DA(uint32_t reqId, int32_t optIn0, int32_t optIn1);
int32_t SceNpCommerce2_BC05DE41(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_E0B222F3(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_527C3D90(uint32_t reqId);
int32_t SceNpCommerce2_2AA6C91E(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_05002E87(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_E829D968(const void *ctx, void *outInfo);

int32_t SceNpCommerce2_DACD1180(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_EB8775F5(uint32_t reqId, const char *signInId, const char *password);
int32_t SceNpCommerce2_2D3073AF(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_BFC26DA2(void *outInfo, const void *buf, uint32_t size);

int32_t SceNpCommerce2_0C33B954(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_B9BC6885(uint32_t reqId);
int32_t SceNpCommerce2_A222BBDC(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_577F8BF3(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_D160F700(uint32_t reqId);
int32_t SceNpCommerce2_94AA1BFB(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_4C5EA07A(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_8B99ED11(uint32_t reqId, const void *billingParam, uint8_t useAddress);
int32_t SceNpCommerce2_4719EB55(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_4D7B5ACE(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_917646A1(uint32_t reqId);
int32_t SceNpCommerce2_C3765C32(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_4C406B2A(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_C7B04A45(uint32_t reqId, const char *signInId, const char *password);
int32_t SceNpCommerce2_BFDC7B9F(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_5D8B5B59(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_5AB115CE(const void *ctx, void *outInfo);

int32_t SceNpCommerce2_B75D54D3(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_FE0EB375(uint32_t reqId, int32_t flag, const char *signInId,
				const char *password, int32_t zero);
int32_t SceNpCommerce2_4A36892A(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_115DF6B1(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_B37493FA(const void *ctx, void *outInfo);
int32_t SceNpCommerce2_C46EB548(const void *ctx, void *outConfig);

int32_t SceNpCommerce2_EA4A4CAE(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_1CC9B661(uint32_t reqId);
int32_t SceNpCommerce2_85587466(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_2AF9CC74(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_B38AB217(uint32_t reqId);
int32_t SceNpCommerce2_C07A3248(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_F88D6E68(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_9F34247B(uint32_t reqId, const void *cardParam);
int32_t SceNpCommerce2_94B068D1(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_4615377F(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_536DA1DA(uint32_t reqId);
int32_t SceNpCommerce2_2AD3766D(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_53235A9F(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_3DF0BC8F(const void *ctx, void *outInfo);

int32_t SceNpCommerce2_27E08EFA(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_68CF4B6B(uint32_t reqId);
int32_t SceNpCommerce2_DDB75C18(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_027A054E(void *outInfo, const void *buf, uint32_t size);

int32_t SceNpCommerce2_CAC11D21(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_D7B43E47(uint32_t reqId);
int32_t SceNpCommerce2_9FA3DB36(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int32_t SceNpCommerce2_F762E758(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_447274CD(const void *ctx, void *outInfo);

int32_t SceNpCommerce2_AC9457D4(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_8EDA59C2(uint32_t reqId);
int32_t SceNpCommerce2_9E1F6D58(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int32_t SceNpCommerce2_C737A929(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_2DC2A0F9(uint32_t reqId);
int32_t SceNpCommerce2_7E3C9196(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
}

extern int32_t SignupCountryTableLoad(const void *buf, uint32_t size);
extern int32_t SignupSecQuestionsLoad(const void *buf, uint32_t size);

static const uint32_t COMMERCE_RECV_BUF_SIZE = 0x10000U;
static const char COMMERCE_TASK_NAME[] = "SceSignupCommerce2";
static const char EMPTY_CSTR[] = "";

static bool s_commerceReady = false;
static bool s_commerceModuleLoaded = false;
static bool s_commerceInited = false;
static bool s_commerceSessionActive = false;
static uint32_t s_commerceCtxId = 0;
static char *s_commerceRecvBuf = NULL;

struct NpCommerceErrorListCtx {
	uint8_t opaque[0x5C];
	uint32_t count;
};

struct NpCommerceErrorItem {
	uint8_t opaque[0x5C];
	uint32_t fieldId;
	uint32_t reserved;
};

struct NpCommerceAddressParam {
	uint8_t header[0x34];
	const char *line1;
	uint32_t line1Len;
	const char *line2;
	uint32_t line2Len;
	const char *line3;
	uint32_t line3Len;
	const char *city;
	uint32_t cityLen;
	const char *state;
	uint32_t stateLen;
	const char *postalCode;
	uint32_t postalCodeLen;
};

struct NpCommerceCardSubmitParam {
	uint8_t header[0x14];
	int32_t startYear;
	int32_t startMonth;
	int32_t expiryYear;
	int32_t expiryMonth;
	const char *cvv;
	const char *issueNumber;
	uint8_t tail[0x38];
};

struct NpCommerceBillingParam {
	const char *cardCode;
	uint32_t cardCodeLen;
	const char *holderName;
	uint32_t holderNameLen;
	const char *cardNumber;
	int32_t startYear;
	int32_t startMonth;
	int32_t expiryYear;
	int32_t expiryMonth;
	const char *cvv;
	const char *issueNumber;
	uint32_t cardHeaderTail[2];
	const char *line1;
	uint32_t line1Len;
	const char *line2;
	uint32_t line2Len;
	const char *line3;
	uint32_t line3Len;
	const char *city;
	uint32_t cityLen;
	const char *state;
	uint32_t stateLen;
	const char *postalCode;
	uint32_t postalCodeLen;
};

int32_t SignupCommerceSetEnv(int32_t mode)
{
	int32_t env;
	switch (mode) {
	case 1:
		env = 6;
		break;
	case 2:
		env = 1;
		break;
	case 3:
		env = 7;
		break;
	case 4:
		env = 8;
		break;
	default:
		env = 5;
		break;
	}
	return SceNpCommerce2_8ECAE666(s_commerceCtxId, env);
}

int32_t SignupCommerceInit()
{
	if (s_commerceReady)
		return 0;

	int32_t ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2);
	if (ret >= 0) {
		s_commerceModuleLoaded = true;
		if (!SceNpCommerce2_25C58D33()) {
			ret = sceNpCommerce2Init();
			if (ret < 0)
				goto cleanup;
			s_commerceInited = true;
		}
		s_commerceRecvBuf = static_cast<char *>(SignupMalloc(COMMERCE_RECV_BUF_SIZE));
		if (s_commerceRecvBuf == NULL) {
			ret = SIGNUP_ERR_COMMERCE_NO_MEM;
			goto cleanup;
		}
		ret = SceNpCommerce2_AA090F5E(2, &s_commerceCtxId);
		if (ret < 0)
			goto cleanup;
		for (int32_t flag = 3; flag <= 5; ++flag) {
			ret = SceNpCommerce2_BC89C4D3(flag);
			if (ret < 0)
				break;
		}
		if (ret >= 0) {
			SignupCommerceSetEnv(0);
			s_commerceReady = true;
		}
	}
cleanup:
	if (ret < 0 && s_commerceReady) {
		if (s_commerceCtxId != 0) {
			SceNpCommerce2_1EC16D19(s_commerceCtxId);
			s_commerceCtxId = 0;
		}
		if (s_commerceRecvBuf != NULL) {
			SignupFree(s_commerceRecvBuf);
			s_commerceRecvBuf = NULL;
		}
		s_commerceSessionActive = false;
		if (s_commerceInited) {
			sceNpCommerce2Term();
			s_commerceInited = false;
		}
		if (s_commerceModuleLoaded) {
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2);
			s_commerceModuleLoaded = false;
		}
		s_commerceReady = false;
	}
	return ret;
}

int32_t SignupCommerceTerm()
{
	if (s_commerceReady) {
		if (s_commerceCtxId != 0) {
			SceNpCommerce2_1EC16D19(s_commerceCtxId);
			s_commerceCtxId = 0;
		}
		if (s_commerceRecvBuf != NULL) {
			SignupFree(s_commerceRecvBuf);
			s_commerceRecvBuf = NULL;
		}
		s_commerceSessionActive = false;
		if (s_commerceInited) {
			sceNpCommerce2Term();
			s_commerceInited = false;
		}
		if (s_commerceModuleLoaded) {
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2);
			s_commerceModuleLoaded = false;
		}
		s_commerceReady = false;
	}
	return 0;
}

SignupCommerce2RequestTask::SignupCommerce2RequestTask(Callback1<int32_t> *callback)
	: SignupJobTask(SignupGetJobQueue(), callback, COMMERCE_TASK_NAME),
	  m_reqId(0),
	  m_respSize(0)
{
}

SignupCommerce2RequestTask::~SignupCommerce2RequestTask()
{
}

int32_t SignupCommerce2RequestTask::Run()
{
	int32_t ret = CreateReq();
	if (ret >= 0) {
		if (IsCanceled()) {
			ret = -1;
		} else {
			ret = SendReq();
			if (ret >= 0)
				ret = RecvResp();
		}
	}
	if (m_reqId != 0) {
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

void SignupCommerce2RequestTask::Finish(int32_t result)
{
	if (result == SIGNUP_ERR_COMMERCE_SESSION_EXPIRED)
		s_commerceSessionActive = false;
	SignupJobTask::Finish(result);
}

void SignupCommerce2RequestTask::Cancel()
{
	if (m_reqId != 0)
		sceNpCommerce2AbortReq(m_reqId);
	paf::job::JobItem::Cancel();
}

SignupCommerce2InitTask::SignupCommerce2InitTask(Callback1<int32_t> *callback)
	: SignupJobTask(SignupGetJobQueue(), callback, COMMERCE_TASK_NAME)
{
}

int32_t SignupCommerce2InitTask::Run()
{
	return SignupCommerceInit();
}

SignupCommerce2TermTask::SignupCommerce2TermTask(Callback1<int32_t> *callback)
	: SignupJobTask(SignupGetJobQueue(), callback, COMMERCE_TASK_NAME)
{
}

int32_t SignupCommerce2TermTask::Run()
{
	return SignupCommerceTerm();
}

int32_t SignupCommerce2LogoutTask::Run()
{
	return s_commerceSessionActive ? SignupCommerce2RequestTask::Run() : 0;
}

int32_t SignupCommerce2LogoutTask::CreateReq() { return SceNpCommerce2_C737A929(s_commerceCtxId, &m_reqId); }

int32_t SignupCommerce2LogoutTask::SendReq() { return SceNpCommerce2_2DC2A0F9(m_reqId); }

int32_t SignupCommerce2LogoutTask::RecvResp()
{
	return SceNpCommerce2_7E3C9196(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void SignupCommerce2LogoutTask::OnComplete(int32_t result)
{
	(void)result;
	s_commerceSessionActive = false;
	SignupTaskBase::OnComplete(0);
}

void SignupCommerceCloseSession()
{
	SignupCommerce2LogoutTask *task = new SignupCommerce2LogoutTask(NULL);
	if (task != NULL) {
		int32_t ret = task->Run();
		task->OnComplete(ret);
		delete task;
	}
}

int32_t SignupCommerce2GetCountryListTask::CreateReq() { return SceNpCommerce2_749C8571(s_commerceCtxId, &m_reqId); }

int32_t SignupCommerce2GetCountryListTask::SendReq() { return SceNpCommerce2_D09A38DA(m_reqId); }

int32_t SignupCommerce2GetCountryListTask::RecvResp()
{
	return SceNpCommerce2_45ACE466(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void SignupCommerce2GetCountryListTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0)
		ret = SignupCountryTableLoad(s_commerceRecvBuf, m_respSize);
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2CheckDobTask::Run()
{
	if (s_commerceSessionActive)
		SignupCommerceCloseSession();
	return SignupCommerce2RequestTask::Run();
}

int32_t Commerce2CheckDobTask::CreateReq() { return SceNpCommerce2_5A1ACD90(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CheckDobTask::SendReq()
{
	SignupRegionModel *r = g_signupRegion;
	const SignupCountryEntry *entry = r->m_country.GetEntry(r->m_country.m_selectedIndex);
	const char *lang = r->m_language.GetCode(r->m_language.m_selectedIndex);
	SignupSpinFieldModel *year = &r->m_birthDate.m_year;
	SignupSpinFieldModel *month = &r->m_birthDate.m_month;
	SignupSpinFieldModel *day = &r->m_birthDate.m_day;
	return SceNpCommerce2_E8F39860(m_reqId,
				       reinterpret_cast<const char *>(entry), lang,
				       year->GetValue(), month->GetValue(), day->GetValue(), 1);
}

int32_t Commerce2CheckDobTask::RecvResp()
{
	return SceNpCommerce2_A6CC5E4A(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2CheckDobTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0) {
		uint8_t ctx[92];
		uint8_t info[156];
		s_commerceSessionActive = true;
		ret = SceNpCommerce2_2837D9E2(ctx, s_commerceRecvBuf, m_respSize);
		if (ret >= 0) {
			ret = SceNpCommerce2_0DE0C8B1(ctx, info);
			if (ret >= 0) {
				ret = g_signupRegion->LoadFlagsFromCommerce(info);
				if (ret >= 0) {
					SignupAccountInfoModel::ApplyCommerceConfig(info);
					ret = 0;
				}
			}
		}
	}
	g_signupRegion->m_birthDate.SetError(ret);
	SignupTaskBase::OnComplete(ret);
}

int32_t SignupCommerce2AcceptEulaTask::CreateReq() { return SceNpCommerce2_76DA0D80(s_commerceCtxId, &m_reqId); }

int32_t SignupCommerce2AcceptEulaTask::SendReq() { return SceNpCommerce2_F50D7BE4(m_reqId, 0); }

int32_t SignupCommerce2AcceptEulaTask::RecvResp()
{
	return SceNpCommerce2_F40D2B1E(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

int32_t Commerce2GetSecQuestionsTask::CreateReq() { return SceNpCommerce2_95C185B5(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetSecQuestionsTask::SendReq() { return SceNpCommerce2_D3509F1B(m_reqId); }

int32_t Commerce2GetSecQuestionsTask::RecvResp()
{
	return SceNpCommerce2_8D8509B1(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2GetSecQuestionsTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0)
		ret = SignupSecQuestionsLoad(s_commerceRecvBuf, m_respSize);
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2GetStatesTask::CreateReq() { return SceNpCommerce2_F8D3F362(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetStatesTask::SendReq() { return SceNpCommerce2_C9C5EBF7(m_reqId); }

int32_t Commerce2GetStatesTask::RecvResp()
{
	return SceNpCommerce2_22640144(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2GetStatesTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret == SIGNUP_ERR_COMMERCE_NOT_FOUND)
		ret = 0;
	else if (ret >= 0)
		ret = SignupStateTableReload(s_commerceRecvBuf, m_respSize);
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2CheckSignInOnlineTask::Run()
{
	AccountCredentials &c = g_signupAccountInfo->m_credentials;
	if (c.m_signInId.m_status != 0 || c.m_password.m_status != 0 ||
	    g_signupAccountInfo->m_name.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2CheckSignInOnlineTask::CreateReq() { return SceNpCommerce2_B7D151D1(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CheckSignInOnlineTask::SendReq()
{
	SignupAccountInfoModel *info = g_signupAccountInfo;
	paf::string signInId;
	paf::string password;
	paf::string answer;
	info->m_credentials.m_signInId.ToUtf8(&signInId);
	info->m_credentials.m_password.ToUtf8(&password);
	int32_t qId = info->m_name.m_list.GetQuestionId(info->m_name.m_list.m_selectedIndex);
	info->m_name.m_name.ToUtf8(&answer);
	return SceNpCommerce2_92DCC788(m_reqId, signInId.c_str(), password.c_str(),
				       qId, answer.c_str(),
				       static_cast<uint32_t>(answer.size() + 1));
}

int32_t Commerce2CheckSignInOnlineTask::RecvResp()
{
	return SceNpCommerce2_C81DF030(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2CheckSignInOnlineTask::OnComplete(int32_t result)
{
	SignupAccountInfoModel *info = g_signupAccountInfo;
	AccountCredentials &creds = info->m_credentials;
	NameModel &name = info->m_name;
	int32_t signInErr = 0;
	int32_t passwordErr = 0;
	int32_t nameErr = 0;
	if (result == SIGNUP_ERR_NP_NAME_INVALID) {
		NpCommerceErrorListCtx ctx;
		if (SceNpCommerce2_8F24F115(&ctx, s_commerceRecvBuf, m_respSize) >= 0) {
			for (uint32_t i = 0; i < ctx.count; ++i) {
				NpCommerceErrorItem item;
				if (SceNpCommerce2_1B0B5798(&ctx, i, &item) < 0)
					continue;
				switch (item.fieldId - 13) {
				case 0:
					signInErr = result;
					break;
				case 1:
					break;
				case 2:
					passwordErr = result;
					break;
				case 3:
				case 4:
					break;
				case 5:
				case 6:
					nameErr = result;
					break;
				}
			}
		}
	} else {
		signInErr = result;
		passwordErr = result;
		nameErr = result;
	}
	creds.SetSignInIdError(signInErr);
	creds.SetPasswordError(passwordErr);
	name.SetServerError(nameErr);
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2VerifyCredentialsTask::Run()
{
	if (g_signupAccountInfo->m_fullName.m_status != 0 ||
	    g_signupAccountInfo->m_gender.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2VerifyCredentialsTask::CreateReq() { return SceNpCommerce2_693EAE89(s_commerceCtxId, &m_reqId); }

int32_t Commerce2VerifyCredentialsTask::SendReq()
{
	SignupAccountInfoModel *info = g_signupAccountInfo;
	paf::string first;
	paf::string last;
	info->m_fullName.m_first.ToUtf8(&first);
	info->m_fullName.m_last.ToUtf8(&last);
	return SceNpCommerce2_BD0555F8(m_reqId, first.c_str(),
				       static_cast<uint32_t>(first.size() + 1),
				       last.c_str(),
				       static_cast<uint32_t>(last.size() + 1),
				       0, 0, info->m_gender.m_selectedIndex);
}

int32_t Commerce2VerifyCredentialsTask::RecvResp()
{
	return SceNpCommerce2_E6BB6285(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2VerifyCredentialsTask::OnComplete(int32_t result)
{
	g_signupAccountInfo->m_fullName.SetServerError(result);
	g_signupAccountInfo->m_gender.SetServerError(result);
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2SetSecQuestionTask::Run()
{
	if (g_signupAccountInfo->m_postalCode.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2SetSecQuestionTask::CreateReq() { return SceNpCommerce2_65743DF2(s_commerceCtxId, &m_reqId); }

int32_t Commerce2SetSecQuestionTask::SendReq()
{
	PostalCodeModel &p = g_signupAccountInfo->m_postalCode;
	paf::string birthCode;
	paf::string postalCode;
	p.m_birthCode.ToUtf8(&birthCode);
	p.m_postalCode.ToUtf8(&postalCode);
	return SceNpCommerce2_E13EBC17(m_reqId, birthCode.c_str(), postalCode.c_str());
}

int32_t Commerce2SetSecQuestionTask::RecvResp()
{
	return SceNpCommerce2_39E7EB72(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2SetSecQuestionTask::OnComplete(int32_t result)
{
	g_signupAccountInfo->m_postalCode.SetServerError(result);
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2CheckOnlineIdTask::CreateReq() { return SceNpCommerce2_6E0F1699(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CheckOnlineIdTask::SendReq()
{
	paf::string onlineId;
	g_signupAccountInfo->m_credentials.m_onlineId.ToUtf8(&onlineId);
	return SceNpCommerce2_BAB8A533(m_reqId, onlineId.c_str());
}

int32_t Commerce2CheckOnlineIdTask::RecvResp()
{
	return SceNpCommerce2_E89CF937(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2CheckOnlineIdTask::OnComplete(int32_t result)
{
	g_signupAccountInfo->m_credentials.SetOnlineIdError(result);
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2CheckNameOnlineIdTask::Run()
{
	if (g_signupAccountInfo->m_credentials.m_onlineId.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2CheckNameOnlineIdTask::CreateReq() { return SceNpCommerce2_8AA18E16(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CheckNameOnlineIdTask::SendReq()
{
	paf::string onlineId;
	g_signupAccountInfo->m_credentials.m_onlineId.ToUtf8(&onlineId);
	return SceNpCommerce2_528BF506(m_reqId, onlineId.c_str());
}

int32_t Commerce2CheckNameOnlineIdTask::RecvResp()
{
	return SceNpCommerce2_7B93B7A6(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2CheckNameOnlineIdTask::OnComplete(int32_t result)
{
	g_signupAccountInfo->m_credentials.SetOnlineIdError(result);
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2PostalLookupTask::CreateReq() { return SceNpCommerce2_984036CB(s_commerceCtxId, &m_reqId); }

int32_t Commerce2PostalLookupTask::SendReq()
{
	paf::string postal;
	AddressFieldBase *field = g_signupAccountInfo->m_address.GetField(5);
	if (field != NULL)
		field->GetUtf8(&postal);
	size_t dash = postal.find("-");
	if (dash != paf::string::npos)
		postal.erase(dash, 1);
	return SceNpCommerce2_F9730784(m_reqId, postal.c_str());
}

int32_t Commerce2PostalLookupTask::RecvResp()
{
	return SceNpCommerce2_97BE12D0(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2PostalLookupTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0)
		ret = g_signupAccountInfo->m_address.LoadFromCurrentPostal(
			s_commerceRecvBuf, m_respSize);
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2SetAddressTask::Run()
{
	if (g_signupAccountInfo->m_address.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2SetAddressTask::CreateReq() { return SceNpCommerce2_4E4A2898(s_commerceCtxId, &m_reqId); }

int32_t Commerce2SetAddressTask::SendReq()
{
	AddressModel &addr = g_signupAccountInfo->m_address;
	paf::string line1;
	paf::string line2;
	paf::string line3;
	paf::string city;
	paf::string state;
	paf::string postalCode;
	addr.GetField(0)->GetUtf8(&line1);
	addr.GetField(1)->GetUtf8(&line2);
	addr.GetField(2)->GetUtf8(&line3);
	addr.GetField(3)->GetUtf8(&city);
	addr.GetField(4)->GetUtf8(&state);
	addr.GetField(5)->GetUtf8(&postalCode);
	NpCommerceAddressParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.line1 = line1.c_str();
	param.line1Len = static_cast<uint32_t>(line1.size() + 1);
	param.line2 = line2.c_str();
	param.line2Len = static_cast<uint32_t>(line2.size() + 1);
	param.line3 = line3.c_str();
	param.line3Len = static_cast<uint32_t>(line3.size() + 1);
	param.city = city.c_str();
	param.cityLen = static_cast<uint32_t>(city.size() + 1);
	param.state = state.c_str();
	param.stateLen = static_cast<uint32_t>(state.size() + 1);
	param.postalCode = postalCode.c_str();
	param.postalCodeLen = static_cast<uint32_t>(postalCode.size() + 1);
	return SceNpCommerce2_D4D3D6D2(m_reqId, &param);
}

int32_t Commerce2SetAddressTask::RecvResp()
{
	return SceNpCommerce2_E16A3E4F(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2SetAddressTask::OnComplete(int32_t result)
{
	g_signupAccountInfo->m_address.SetServerError(result);
	SignupTaskBase::OnComplete(result);
}

static int32_t MapOptInValue(int32_t selVal)
{
	if (selVal > 0) {
		if (selVal <= 1)
			return 1;
	} else if (selVal >= 0) {
		return 2;
	}
	return 0;
}

int32_t Commerce2SetOptInTask::Run()
{
	if (g_signupAccountInfo->m_optIn.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2SetOptInTask::CreateReq() { return SceNpCommerce2_1729CBC6(s_commerceCtxId, &m_reqId); }

int32_t Commerce2SetOptInTask::SendReq()
{
	OptInModel &opt = g_signupAccountInfo->m_optIn;
	int32_t optIn0 = MapOptInValue(opt.GetSelectionValue(0));
	int32_t optIn1 = MapOptInValue(opt.GetSelectionValue(1));
	return SceNpCommerce2_81C509DA(m_reqId, optIn0, optIn1);
}

int32_t Commerce2SetOptInTask::RecvResp()
{
	return SceNpCommerce2_BC05DE41(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2SetOptInTask::OnComplete(int32_t result)
{
	g_signupAccountInfo->m_optIn.m_status = (result < 0) ? 1 : 0;
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2CreateAccountTask::CreateReq() { return SceNpCommerce2_E0B222F3(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CreateAccountTask::SendReq() { return SceNpCommerce2_527C3D90(m_reqId); }

int32_t Commerce2CreateAccountTask::RecvResp()
{
	return SceNpCommerce2_2AA6C91E(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2CreateAccountTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	bool needsVerify = false;
	if (ret == SIGNUP_ERR_COMMERCE_EMAIL_UNVERIFIED) {
		needsVerify = true;
	} else if (ret < 0) {
		goto complete;
	}
	s_commerceSessionActive = false;
	uint8_t ctx[96];
	uint8_t info[152];
	ret = SceNpCommerce2_05002E87(ctx, s_commerceRecvBuf, m_respSize);
	if (ret >= 0) {
		ret = SceNpCommerce2_E829D968(ctx, info);
		if (ret >= 0) {
			SignupAccountInfoModel *account = g_signupAccountInfo;
			ret = account->LoadFlagsFromCommerce(info);
			if (ret >= 0)
				account->m_needsEmailVerify = needsVerify;
		}
	}
complete:
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2GetProfileTask::CreateReq() { return SceNpCommerce2_DACD1180(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetProfileTask::SendReq()
{
	SignupAuthModel *auth = g_signupAuth;
	paf::string signInId;
	paf::string password;
	auth->m_login.m_loginId.ToUtf8(&signInId);
	auth->m_login.m_password.ToUtf8(&password);
	return SceNpCommerce2_EB8775F5(m_reqId, signInId.c_str(), password.c_str());
}

int32_t Commerce2GetProfileTask::RecvResp()
{
	return SceNpCommerce2_2D3073AF(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

int32_t Commerce2GetBillingTask::CreateReq() { return SceNpCommerce2_0C33B954(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetBillingTask::SendReq() { return SceNpCommerce2_B9BC6885(m_reqId); }

int32_t Commerce2GetBillingTask::RecvResp()
{
	return SceNpCommerce2_A222BBDC(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2GetBillingTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0) {
		uint8_t info[116];
		ret = SceNpCommerce2_BFC26DA2(info, s_commerceRecvBuf, m_respSize);
		if (ret >= 0)
			ret = g_signupAccountInfo->m_address.LoadFromAccountInfo(info);
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2CheckSubBillingTask::CreateReq() { return SceNpCommerce2_577F8BF3(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CheckSubBillingTask::SendReq() { return SceNpCommerce2_D160F700(m_reqId); }

int32_t Commerce2CheckSubBillingTask::RecvResp()
{
	return SceNpCommerce2_94AA1BFB(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2CheckSubBillingTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0)
		ret = g_signupBilling->LoadFromCommerce(s_commerceRecvBuf, m_respSize);
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2VerifySubBillingTask::CreateReq() { return SceNpCommerce2_2AF9CC74(s_commerceCtxId, &m_reqId); }

int32_t Commerce2VerifySubBillingTask::SendReq() { return SceNpCommerce2_B38AB217(m_reqId); }

int32_t Commerce2VerifySubBillingTask::RecvResp()
{
	return SceNpCommerce2_C07A3248(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

int32_t Commerce2ConfirmSubAccountTask::CreateReq() { return SceNpCommerce2_4D7B5ACE(s_commerceCtxId, &m_reqId); }

int32_t Commerce2ConfirmSubAccountTask::SendReq() { return SceNpCommerce2_917646A1(m_reqId); }

int32_t Commerce2ConfirmSubAccountTask::RecvResp()
{
	return SceNpCommerce2_C3765C32(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2ConfirmSubAccountTask::OnComplete(int32_t result)
{
	if (result >= 0)
		s_commerceSessionActive = false;
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2SetBillingTask::Run()
{
	if (g_signupBilling->m_card.m_status != 0 ||
	    g_signupBilling->m_address.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2SetBillingTask::CreateReq() { return SceNpCommerce2_4C5EA07A(s_commerceCtxId, &m_reqId); }

int32_t Commerce2SetBillingTask::SendReq()
{
	NpCommerceBillingParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	BillingInfoModel *b = g_signupBilling;
	const char *cardCode = b->m_card.m_cardType.GetCode(
		b->m_card.m_cardType.m_selectedIndex);
	paf::string holder;
	paf::string number;
	paf::string cvv;
	paf::string issue;
	b->m_card.m_holderName.ToUtf8(&holder);
	b->m_card.m_number.ToUtf8(&number);
	b->m_card.m_cvv.ToUtf8(&cvv);
	b->m_card.m_issueNumber.ToUtf8(&issue);

	param.cardCode = cardCode;
	param.cardCodeLen = static_cast<uint32_t>(sce_paf_strlen(cardCode) + 1);
	param.holderName = holder.c_str();
	param.holderNameLen = static_cast<uint32_t>(holder.size() + 1);
	param.cardNumber = number.c_str();
	SignupSpinFieldModel *expiryMonth = &b->m_card.m_expiry.m_month;
	SignupSpinFieldModel *expiryYear = &b->m_card.m_expiry.m_year;
	param.expiryMonth = expiryMonth->GetValue();
	param.expiryYear = expiryYear->GetValue();
	if (b->m_card.m_cardType.GetSecurityType(b->m_card.m_cardType.m_selectedIndex) == 1) {
		param.cvv = cvv.c_str();
		param.issueNumber = EMPTY_CSTR;
		param.startYear = 0;
		param.startMonth = 0;
	} else {
		param.cvv = EMPTY_CSTR;
		SignupSpinFieldModel *startMonth = &b->m_card.m_start.m_month;
		SignupSpinFieldModel *startYear = &b->m_card.m_start.m_year;
		param.startMonth = startMonth->GetValue();
		param.startYear = startYear->GetValue();
		param.issueNumber = issue.c_str();
	}

	paf::string line1;
	paf::string line2;
	paf::string line3;
	paf::string city;
	paf::string state;
	paf::string postalCode;
	AddressModel *address = &g_signupBilling->m_address;
	address->GetField(0)->GetUtf8(&line1);
	address->GetField(1)->GetUtf8(&line2);
	address->GetField(2)->GetUtf8(&line3);
	address->GetField(3)->GetUtf8(&city);
	address->GetField(4)->GetUtf8(&state);
	address->GetField(5)->GetUtf8(&postalCode);
	param.line1 = line1.c_str();
	param.line1Len = static_cast<uint32_t>(line1.size() + 1);
	param.line2 = line2.c_str();
	param.line2Len = static_cast<uint32_t>(line2.size() + 1);
	param.line3 = line3.c_str();
	param.line3Len = static_cast<uint32_t>(line3.size() + 1);
	param.city = city.c_str();
	param.cityLen = static_cast<uint32_t>(city.size() + 1);
	param.state = state.c_str();
	param.stateLen = static_cast<uint32_t>(state.size() + 1);
	param.postalCode = postalCode.c_str();
	param.postalCodeLen = static_cast<uint32_t>(postalCode.size() + 1);

	return SceNpCommerce2_8B99ED11(m_reqId, &param,
				       g_signupBilling->m_saveFlag.m_enabled);
}

int32_t Commerce2SetBillingTask::RecvResp()
{
	return SceNpCommerce2_4719EB55(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2SetBillingTask::OnComplete(int32_t result)
{
	BillingInfoModel *billing = g_signupBilling;
	billing->m_card.SetServerError(result);
	billing->m_address.SetServerError(result);
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2LoginTask::Run()
{
	if (s_commerceSessionActive)
		SignupCommerceCloseSession();
	return SignupCommerce2RequestTask::Run();
}

int32_t Commerce2LoginTask::CreateReq() { return SceNpCommerce2_4C406B2A(s_commerceCtxId, &m_reqId); }

int32_t Commerce2LoginTask::SendReq()
{
	SignupAccountModel *account = g_signupAccount;
	paf::string loginId;
	paf::string password;
	account->m_login.m_loginId.ToUtf8(&loginId);
	account->m_login.m_password.ToUtf8(&password);
	return SceNpCommerce2_C7B04A45(m_reqId, loginId.c_str(), password.c_str());
}

int32_t Commerce2LoginTask::RecvResp()
{
	return SceNpCommerce2_BFDC7B9F(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2LoginTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret == SIGNUP_ERR_NP_NAME_INVALID) {
		ret = SIGNUP_ERR_COMMERCE_LOGIN_FAILED;
	} else if (ret >= 0) {
		uint8_t ctx[104];
		uint8_t info[152];
		ret = SceNpCommerce2_5D8B5B59(ctx, s_commerceRecvBuf, m_respSize);
		if (ret >= 0) {
			ret = SceNpCommerce2_5AB115CE(ctx, info);
			if (ret >= 0) {
				ret = g_signupRegion->LoadFromCommerce(info);
				if (ret >= 0)
					ret = g_signupAccount->SetOnlineIdFromCommerce(info);
			}
		}
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2AutoLoginTask::Run()
{
	if (s_commerceSessionActive)
		SignupCommerceCloseSession();
	return SignupCommerce2RequestTask::Run();
}

int32_t Commerce2AutoLoginTask::CreateReq() { return SceNpCommerce2_B75D54D3(s_commerceCtxId, &m_reqId); }

int32_t Commerce2AutoLoginTask::SendReq()
{
	SignupAccountModel *account = g_signupAccount;
	paf::string loginId;
	paf::string password;
	account->m_login.m_loginId.ToUtf8(&loginId);
	account->m_login.m_password.ToUtf8(&password);
	return SceNpCommerce2_FE0EB375(m_reqId, 1, loginId.c_str(), password.c_str(), 0);
}

int32_t Commerce2AutoLoginTask::RecvResp()
{
	return SceNpCommerce2_4A36892A(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2AutoLoginTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0) {
		uint8_t ctx[112];
		uint8_t info[152];
		uint8_t cfg[156];
		s_commerceSessionActive = true;
		ret = SceNpCommerce2_115DF6B1(ctx, s_commerceRecvBuf, m_respSize);
		if (ret >= 0) {
			ret = SceNpCommerce2_B37493FA(ctx, info);
			if (ret >= 0) {
				ret = g_signupRegion->LoadFromCommerce(info);
				if (ret >= 0) {
					ret = g_signupAccount->SetOnlineIdFromCommerce(info);
					if (ret >= 0) {
						ret = SceNpCommerce2_C46EB548(ctx, cfg);
						if (ret >= 0)
							ret = g_signupRegion->LoadFlagsFromCommerce(cfg);
					}
				}
			}
		}
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t SignupCommerce2PasswordLoginTask::Run()
{
	if (s_commerceSessionActive)
		SignupCommerceCloseSession();
	return SignupCommerce2RequestTask::Run();
}

int32_t SignupCommerce2PasswordLoginTask::CreateReq() { return SceNpCommerce2_B75D54D3(s_commerceCtxId, &m_reqId); }

int32_t SignupCommerce2PasswordLoginTask::SendReq()
{
	SignupAccountModel *account = g_signupAccount;
	paf::string loginId;
	paf::string password;
	account->m_login.m_loginId.ToUtf8(&loginId);
	account->m_login.m_password.ToUtf8(&password);
	return SceNpCommerce2_FE0EB375(m_reqId, 1, loginId.c_str(), password.c_str(), 0);
}

int32_t SignupCommerce2PasswordLoginTask::RecvResp()
{
	return SceNpCommerce2_4A36892A(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void SignupCommerce2PasswordLoginTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0 || ret == SIGNUP_ERR_COMMERCE_SUB_REQUIRED) {
		uint8_t ctx[112];
		uint8_t info[152];
		s_commerceSessionActive = true;
		int32_t err = SceNpCommerce2_115DF6B1(ctx, s_commerceRecvBuf, m_respSize);
		if (err < 0) {
			ret = err;
		} else {
			err = SceNpCommerce2_B37493FA(ctx, info);
			if (err < 0) {
				ret = err;
			} else {
				err = g_signupRegion->LoadFromCommerce(info);
				if (err < 0) {
					ret = err;
				} else {
					err = g_signupAccount->SetOnlineIdFromCommerce(info);
					if (err < 0)
						ret = err;
				}
			}
		}
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2MasterLoginTask::CreateReq() { return SceNpCommerce2_EA4A4CAE(s_commerceCtxId, &m_reqId); }

int32_t Commerce2MasterLoginTask::SendReq() { return SceNpCommerce2_1CC9B661(m_reqId); }

int32_t Commerce2MasterLoginTask::RecvResp()
{
	return SceNpCommerce2_85587466(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2MasterLoginTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0)
		ret = g_signupAccount->LoadCardTypes(s_commerceRecvBuf, m_respSize);
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2SubAccountRegisterTask::CreateReq() { return SceNpCommerce2_F88D6E68(s_commerceCtxId, &m_reqId); }

int32_t Commerce2SubAccountRegisterTask::SendReq()
{
	paf::string cvv;
	paf::string issue;
	CreditCardModel &card = g_signupAccount->m_card;
	NpCommerceCardSubmitParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	SignupSpinFieldModel *expiryMonth = &card.m_expiry.m_month;
	SignupSpinFieldModel *expiryYear = &card.m_expiry.m_year;
	param.expiryMonth = expiryMonth->GetValue();
	param.expiryYear = expiryYear->GetValue();
	if (card.m_cardType.GetSecurityType(card.m_cardType.m_selectedIndex) == 1) {
		card.m_cvv.ToUtf8(&cvv);
	} else {
		card.m_issueNumber.ToUtf8(&issue);
		SignupSpinFieldModel *startMonth = &card.m_start.m_month;
		SignupSpinFieldModel *startYear = &card.m_start.m_year;
		param.startMonth = startMonth->GetValue();
		param.startYear = startYear->GetValue();
	}
	param.cvv = cvv.c_str();
	param.issueNumber = issue.c_str();
	return SceNpCommerce2_9F34247B(m_reqId, &param);
}

int32_t Commerce2SubAccountRegisterTask::RecvResp()
{
	return SceNpCommerce2_94B068D1(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

int32_t SignupCommerce2SendResetMailTask::CreateReq() { return SceNpCommerce2_4615377F(s_commerceCtxId, &m_reqId); }

int32_t SignupCommerce2SendResetMailTask::SendReq() { return SceNpCommerce2_536DA1DA(m_reqId); }

int32_t SignupCommerce2SendResetMailTask::RecvResp()
{
	return SceNpCommerce2_2AD3766D(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void SignupCommerce2SendResetMailTask::OnComplete(int32_t result)
{
	if (result >= 0)
		s_commerceSessionActive = false;
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2GetSubProfileTask::Run()
{
	if (s_commerceSessionActive)
		SignupCommerceCloseSession();
	return SignupCommerce2RequestTask::Run();
}

int32_t Commerce2GetSubProfileTask::CreateReq() { return SceNpCommerce2_B75D54D3(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetSubProfileTask::SendReq()
{
	SignupAccountModel *account = g_signupAccount;
	paf::string loginId;
	paf::string password;
	account->m_login.m_loginId.ToUtf8(&loginId);
	account->m_login.m_password.ToUtf8(&password);
	return SceNpCommerce2_FE0EB375(m_reqId, 1, loginId.c_str(), password.c_str(), 0);
}

int32_t Commerce2GetSubProfileTask::RecvResp()
{
	return SceNpCommerce2_4A36892A(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2GetSubProfileTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0 || ret == SIGNUP_ERR_COMMERCE_SESSION_EXIST) {
		uint8_t ctx[112];
		uint8_t info[152];
		uint8_t cfg[156];
		s_commerceSessionActive = true;
		ret = SceNpCommerce2_115DF6B1(ctx, s_commerceRecvBuf, m_respSize);
		if (ret >= 0) {
			ret = SceNpCommerce2_B37493FA(ctx, info);
			if (ret >= 0) {
				ret = g_signupRegion->LoadFromCommerce(info);
				if (ret >= 0) {
					ret = g_signupAccount->SetOnlineIdFromCommerce(info);
					if (ret >= 0) {
						ret = SceNpCommerce2_C46EB548(ctx, cfg);
						if (ret >= 0) {
							ret = g_signupRegion->LoadFlagsFromCommerce(cfg);
							if (ret >= 0) {
								SignupAccountInfoModel::ApplyCommerceConfig(cfg);
								ret = 0;
							}
						}
					}
				}
			}
		}
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2GetNameInfoTask::CreateReq() { return SceNpCommerce2_27E08EFA(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetNameInfoTask::SendReq() { return SceNpCommerce2_68CF4B6B(m_reqId); }

int32_t Commerce2GetNameInfoTask::RecvResp()
{
	return SceNpCommerce2_DDB75C18(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2GetNameInfoTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0) {
		uint8_t res[92];
		uint8_t info[112];
		ret = SceNpCommerce2_53235A9F(res, s_commerceRecvBuf, m_respSize);
		if (ret >= 0) {
			ret = SceNpCommerce2_3DF0BC8F(res, info);
			if (ret >= 0) {
				SignupAccountInfoModel *account = g_signupAccountInfo;
				ret = account->m_fullName.LoadFromCommerce(info);
				if (ret >= 0)
					ret = account->m_gender.LoadFromCommerce(info);
			}
		}
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2GetAddressTask::CreateReq() { return SceNpCommerce2_CAC11D21(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetAddressTask::SendReq() { return SceNpCommerce2_D7B43E47(m_reqId); }

int32_t Commerce2GetAddressTask::RecvResp()
{
	return SceNpCommerce2_9FA3DB36(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2GetAddressTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret == SIGNUP_ERR_COMMERCE_NOT_FOUND) {
		ret = 0;
	} else if (ret >= 0) {
		uint8_t info[116];
		ret = SceNpCommerce2_027A054E(info, s_commerceRecvBuf, m_respSize);
		if (ret >= 0)
			ret = g_signupAccountInfo->m_address.LoadFromAccountInfo(info);
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2GetOptInTask::CreateReq() { return SceNpCommerce2_AC9457D4(s_commerceCtxId, &m_reqId); }

int32_t Commerce2GetOptInTask::SendReq() { return SceNpCommerce2_8EDA59C2(m_reqId); }

int32_t Commerce2GetOptInTask::RecvResp()
{
	return SceNpCommerce2_9E1F6D58(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2GetOptInTask::OnComplete(int32_t result)
{
	int32_t ret = result;
	if (ret >= 0) {
		uint8_t ctx[92];
		uint8_t info[100];
		ret = SceNpCommerce2_F762E758(ctx, s_commerceRecvBuf, m_respSize);
		if (ret >= 0) {
			ret = SceNpCommerce2_447274CD(ctx, info);
			if (ret >= 0)
				ret = g_signupAccountInfo->m_optIn.LoadFromCommerce(info);
		}
	}
	SignupTaskBase::OnComplete(ret);
}

int32_t Commerce2CheckSecurityTask::Run()
{
	if (g_signupAccountInfo->m_name.m_status != 0)
		return SignupCommerce2RequestTask::Run();
	return 0;
}

int32_t Commerce2CheckSecurityTask::CreateReq() { return SceNpCommerce2_B7D151D1(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CheckSecurityTask::SendReq()
{
	SignupAccountInfoModel *info = g_signupAccountInfo;
	int32_t qId = info->m_name.m_list.GetQuestionId(info->m_name.m_list.m_selectedIndex);
	paf::string answer;
	info->m_name.m_name.ToUtf8(&answer);
	return SceNpCommerce2_92DCC788(m_reqId, NULL, NULL, qId, answer.c_str(),
				       static_cast<uint32_t>(answer.size() + 1));
}

int32_t Commerce2CheckSecurityTask::RecvResp()
{
	return SceNpCommerce2_C81DF030(m_reqId, s_commerceRecvBuf,
				       COMMERCE_RECV_BUF_SIZE, &m_respSize);
}

void Commerce2CheckSecurityTask::OnComplete(int32_t result)
{
	g_signupAccountInfo->m_name.SetServerError(result);
	SignupTaskBase::OnComplete(result);
}

int32_t Commerce2CheckSingleOnlineIdTask::CreateReq() { return SceNpCommerce2_E0B222F3(s_commerceCtxId, &m_reqId); }

int32_t Commerce2CheckSingleOnlineIdTask::SendReq() { return SceNpCommerce2_527C3D90(m_reqId); }

int32_t Commerce2CheckSingleOnlineIdTask::RecvResp()
{
	int32_t ret = SceNpCommerce2_2AA6C91E(m_reqId, s_commerceRecvBuf,
					      COMMERCE_RECV_BUF_SIZE, &m_respSize);
	if (ret >= 0)
		SignupCommerceCloseSession();
	return ret;
}
