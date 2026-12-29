/*
 * signup_nsx.cpp: NSX XML metadata parser (bXCe SAX) and fetch jobs
 * (0x81031576..0x81032bfc).
 */
#include <stddef.h>
#include <stdint.h>
#include <libbase64.h>
#include <common/shared_ptr.h>
#include <common/char_encoding.h>
#include <job/job.h>
#include <rtc/rtc.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/vector>
#include <system/system.h>
#include <url/url.h>
#include "bxce_internal.h"
#include "signup_models.h"
#include "signup_nsx.h"
#include "signup_plugin.h"

using namespace paf;
using namespace paf::common;
using namespace paf::job;

enum SignupNsxTag {
	NSX_TAG_UNKNOWN = 0,
	NSX_TAG_SPC = 1,
	NSX_TAG_MTRL = 2,
	NSX_TAG_URL = 3,
	NSX_TAG_DATA = 4,
	NSX_TAG_CNTRY = 5,
	NSX_TAG_LANG = 6
};

struct SignupNsxMaterial {
	paf::string id;
	paf::string url;
	paf::string data;
	paf::string lang;
	int32_t upperAgeLimit;
	int32_t ageLimit;
	int32_t langId;

	SignupNsxMaterial()
		: id(), url(), data(),
		  lang(), upperAgeLimit(-1), ageLimit(-1), langId(-2)
	{
	}

	void Reset()
	{
		id.assign(NULL, 0);
		url.assign(NULL, 0);
		data.assign(NULL, 0);
		lang.assign(NULL, 0);
		upperAgeLimit = -1;
		ageLimit = -1;
		langId = -2;
	}
};

static int32_t GetAttrValue(const bXCe::AttributeList *attrList, const char *name,
			    paf::string *outValue)
{
	const BxceAttr *attr = attrList->getAttribute(name, sce_paf_strlen(name));
	if (attr == NULL)
		return SIGNUP_ERROR_NSX_NOT_FOUND;
	outValue->assign(attr->value, attr->valueLength);
	return 0;
}

class SignupNsxHandler : public bXCe::Sax::DocumentHandler {
public:
	explicit SignupNsxHandler(int32_t targetSpcId);
	virtual ~SignupNsxHandler() {}

	virtual int startDocument(void *userData) { (void)userData; return 0; }
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData) { (void)userData; return 0; }
	virtual bool ShouldAcceptMaterial(const SignupNsxMaterial &material);

	void HandleSpcAttrs(const bXCe::AttributeList *attrList);
	void HandleMtrlAttrs(const bXCe::AttributeList *attrList);
	void HandleCntryAttrs(const bXCe::AttributeList *attrList);
	void HandleLangChars(const char *ch, int length);
	void CommitCountry();
	void CommitMaterial();

	int32_t m_targetSpcId;
	SignupCountryModel *m_country;
	int32_t m_languageId;
	int32_t m_userAge;
	SignupNsxMaterial m_material;
	int32_t m_activeSpcId;
	SignupNsxMaterial m_pending;
	paf::string m_pendingCountryLang;
	int32_t m_pendingCountryUpperAge;
	int32_t m_pendingCountryAge;
	paf::vector<int32_t> m_tagStack;
};

SignupNsxHandler::SignupNsxHandler(int32_t targetSpcId)
	: m_targetSpcId(targetSpcId),
	  m_country(NULL),
	  m_languageId(-1),
	  m_userAge(-1),
	  m_activeSpcId(0),
	  m_pendingCountryUpperAge(-1),
	  m_pendingCountryAge(-1)
{
	SignupRegionModel *region = g_signupRegion;
	m_country = &region->m_country;
	m_languageId = region->m_language.GetLocale(region->m_language.m_selectedIndex);

	rtc::DateTime now;
	SignupPlugin::GetCurrentDateTime(&now);
	int32_t nowYmd = now.year * 10000 + now.month * 100 + now.day;
	int32_t birthYmd = region->m_birthDate.m_year.GetValue() * 10000
			 + region->m_birthDate.m_month.GetValue() * 100
			 + region->m_birthDate.m_day.GetValue();
	m_userAge = (nowYmd - birthYmd) / 10000;
}

void SignupNsxHandler::HandleSpcAttrs(const bXCe::AttributeList *attrList)
{
	m_activeSpcId = -1;
	paf::string value;
	if (GetAttrValue(attrList, "id", &value) >= 0) {
		int32_t id = static_cast<int32_t>(sce_paf_strtol(value.c_str(), NULL, 0));
		if (id == m_targetSpcId)
			m_activeSpcId = id;
	}
}

void SignupNsxHandler::HandleMtrlAttrs(const bXCe::AttributeList *attrList)
{
	if (m_activeSpcId <= 0 || m_material.id.size() != 0)
		return;

	paf::string value;
	if (GetAttrValue(attrList, "from", &value) < 0)
		return;
	rtc::Tick fromTick = 0;
	if (rtc::ParseRFC3339(&fromTick, value.c_str()) < 0)
		return;

	if (GetAttrValue(attrList, "until", &value) < 0)
		return;
	rtc::Tick untilTick = 0;
	if (rtc::ParseRFC3339(&untilTick, value.c_str()) < 0)
		return;

	rtc::Tick nowTick = 0;
	SignupPlugin::GetCurrentTick(&nowTick);
	if (nowTick >= fromTick && nowTick <= untilTick)
		GetAttrValue(attrList, "id", &m_pending.id);
}

void SignupNsxHandler::HandleCntryAttrs(const bXCe::AttributeList *attrList)
{
	if (m_pending.id.size() == 0)
		return;

	paf::string value;
	if (GetAttrValue(attrList, "agelmt", &value) < 0)
		return;
	m_pendingCountryAge = static_cast<int32_t>(sce_paf_strtol(value.c_str(), NULL, 0));

	if (GetAttrValue(attrList, "uagelmt", &value) < 0)
		return;
	m_pendingCountryUpperAge = static_cast<int32_t>(sce_paf_strtol(value.c_str(), NULL, 0));
}

int SignupNsxHandler::startElement(void *userData, const char *name, int length,
				   const bXCe::AttributeList *attrList)
{
	(void)userData;
	int32_t tag = NSX_TAG_UNKNOWN;
	switch (name[0]) {
	case 'c':
		if (sce_paf_strncmp(name, "cntry", static_cast<SceSize>(length)) == 0) {
			tag = NSX_TAG_CNTRY;
			HandleCntryAttrs(attrList);
		}
		break;
	case 'd':
		if (sce_paf_strncmp(name, "data", static_cast<SceSize>(length)) == 0)
			tag = NSX_TAG_DATA;
		break;
	case 'l':
		if (sce_paf_strncmp(name, "lang", static_cast<SceSize>(length)) == 0)
			tag = NSX_TAG_LANG;
		break;
	case 'm':
		if (sce_paf_strncmp(name, "mtrl", static_cast<SceSize>(length)) == 0) {
			tag = NSX_TAG_MTRL;
			HandleMtrlAttrs(attrList);
		}
		break;
	case 's':
		if (sce_paf_strncmp(name, "spc", static_cast<SceSize>(length)) == 0) {
			tag = NSX_TAG_SPC;
			HandleSpcAttrs(attrList);
		}
		break;
	case 'u':
		if (sce_paf_strncmp(name, "url", static_cast<SceSize>(length)) == 0)
			tag = NSX_TAG_URL;
		break;
	default:
		break;
	}
	m_tagStack.push_back(tag);
	return 0;
}

void SignupNsxHandler::HandleLangChars(const char *ch, int length)
{
	if (m_pending.id.size() == 0)
		return;

	paf::string value;
	value.assign(ch, static_cast<SceSize>(length));
	if (sce_paf_strcmp(value.c_str(), "all") == 0) {
		if (m_pending.langId < 0)
			m_pending.langId = -1;
		return;
	}

	int32_t langId = static_cast<int32_t>(sce_paf_strtol(value.c_str(), NULL, 0));
	if (m_languageId == langId)
		m_pending.langId = langId;
}

int SignupNsxHandler::characters(void *userData, const char *ch, int length)
{
	(void)userData;
	int32_t tag = m_tagStack[m_tagStack.size() - 1];
	switch (tag) {
	case NSX_TAG_URL:
		if (m_pending.id.size() != 0 && m_pending.url.size() == 0)
			m_pending.url.assign(ch, static_cast<SceSize>(length));
		break;
	case NSX_TAG_DATA:
		if (m_pending.id.size() != 0 && m_pending.data.size() == 0)
			m_pending.data.assign(ch, static_cast<SceSize>(length));
		break;
	case NSX_TAG_CNTRY:
		if (m_pending.id.size() != 0)
			m_pendingCountryLang.assign(ch, static_cast<SceSize>(length));
		break;
	case NSX_TAG_LANG:
		HandleLangChars(ch, length);
		break;
	default:
		break;
	}
	return 0;
}

void SignupNsxHandler::CommitCountry()
{
	if (m_pending.id.size() == 0)
		return;

	if (m_pendingCountryLang.size() != 0 && m_pendingCountryAge >= 0) {
		bool replace = true;
		if (m_pending.lang.size() != 0 && m_pending.ageLimit >= 0) {
			if (sce_paf_strcmp(m_pending.lang.c_str(), "all") != 0)
				replace = false;
		}
		if (replace) {
			bool countryMatches = (sce_paf_strcmp(m_pendingCountryLang.c_str(), "all") == 0)
				|| m_country->EqualsCode(m_pendingCountryLang.c_str());
			if (countryMatches && m_userAge >= m_pendingCountryAge) {
				if (m_pendingCountryUpperAge < 0 || m_userAge <= m_pendingCountryUpperAge) {
					m_pending.lang = m_pendingCountryLang;
					m_pending.upperAgeLimit = m_pendingCountryUpperAge;
					m_pending.ageLimit = m_pendingCountryAge;
				}
			}
		}
	}

	m_pendingCountryLang.assign(NULL, 0);
	m_pendingCountryUpperAge = -1;
	m_pendingCountryAge = -1;
}

void SignupNsxHandler::CommitMaterial()
{
	if (m_pending.id.size() == 0)
		return;

	if (ShouldAcceptMaterial(m_pending)) {
		m_material.id = m_pending.id;
		m_material.url = m_pending.url;
		m_material.data = m_pending.data;
		m_material.lang = m_pending.lang;
		m_material.upperAgeLimit = m_pending.upperAgeLimit;
		m_material.ageLimit = m_pending.ageLimit;
		m_material.langId = m_pending.langId;
	}

	m_pending.Reset();
}

int SignupNsxHandler::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	switch (name[0]) {
	case 'c':
		if (sce_paf_strncmp(name, "cntry", static_cast<SceSize>(length)) == 0)
			CommitCountry();
		break;
	case 'm':
		if (sce_paf_strncmp(name, "mtrl", static_cast<SceSize>(length)) == 0)
			CommitMaterial();
		break;
	default:
		break;
	}
	if (m_tagStack.size() != 0)
		m_tagStack.pop_back();
	return 0;
}

bool SignupNsxHandler::ShouldAcceptMaterial(const SignupNsxMaterial &material)
{
	if (material.id.size() == 0)
		return false;
	return material.url.size() != 0
		&& material.ageLimit >= 0
		&& material.langId > -2;
}

/* ---- Helper: lowercase 2-letter country code for NSX URLs ---- */

static void FormatCountryCodeLower(char out[4])
{
	const SignupCountryEntry *entry =
		g_signupRegion->m_country.GetEntry(g_signupRegion->m_country.m_selectedIndex);
	out[0] = '\0';
	out[1] = '\0';
	out[2] = '\0';
	out[3] = '\0';
	if (entry != NULL) {
		const char *code = reinterpret_cast<const char *>(entry);
		out[0] = static_cast<char>((code[0] | 0x20) & 0xDF);
		out[1] = static_cast<char>((code[1] | 0x20) & 0xDF);
	}
}

/* ---- SignupNsxJobBase ---- */

SignupNsxJobBase::SignupNsxJobBase(SignupNsxClient *client, const char *url,
				   Callback2<SignupHttpRequestJob *, int32_t> *callback)
	: SignupHttpRequestJob(client, url, 0, 1, callback, "SceSignupNsx"),
	  m_parser(NULL)
{
}

SignupNsxJobBase::~SignupNsxJobBase()
{
	if (m_parser != NULL) {
		delete static_cast<bXCe::Sax::Parser *>(m_parser);
		m_parser = NULL;
	}
}

int32_t SignupNsxJobBase::Run()
{
	if (IsCanceled())
		return -1;

	int32_t ret = ExecuteHttp();
	if (ret < 0)
		return ret;

	if (m_buffer->GetSize() == 0)
		return SIGNUP_ERROR_NSX_EMPTY_BODY;

	bXCe::Sax::Parser *parser = new bXCe::Sax::Parser();
	m_parser = parser;
	ret = parser->initialize(NULL);
	if (ret >= 0)
		ret = ParseResponse();

	if (m_parser != NULL) {
		delete static_cast<bXCe::Sax::Parser *>(m_parser);
		m_parser = NULL;
	}
	return ret;
}

/* ---- SignupNsxRegTopJob ---- */

SignupNsxRegTopJob::SignupNsxRegTopJob(SignupNsxClient *client,
				       Callback2<SignupHttpRequestJob *, int32_t> *onHttpDone,
				       SignupNsxRegTopCallback *onComplete)
	: SignupNsxJobBase(client, NULL, onHttpDone),
	  m_onComplete(onComplete)
{
	char cc[4];
	FormatCountryCodeLower(cc);
	const char *env = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_npEnv.c_str()
		: NULL;
	char buf[256];
	sce_paf_snprintf(buf, sizeof(buf),
			 "https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.PV.%s-REGTOP.xml",
			 env, cc);
	m_url = paf::string(buf);
}

SignupNsxRegTopJob::~SignupNsxRegTopJob()
{
	if (m_onComplete != NULL) {
		delete m_onComplete;
		m_onComplete = NULL;
	}
}

void SignupNsxRegTopJob::OnFinished(int32_t result)
{
	if (m_onComplete != NULL) {
		SignupNsxRegTopCallback *cb = m_onComplete;
		m_onComplete = NULL;
		cb->Invoke(result, m_materialId, m_materialUrl);
		delete cb;
	}
}

int32_t SignupNsxRegTopJob::ParseResponse()
{
	SignupNsxHandler *handler = new SignupNsxHandler(SIGNUP_NSX_SPC_REGTOP);
	if (handler == NULL)
		return SIGNUP_ERROR_NSX_NOMEM;

	bXCe::Sax::Parser *parser = static_cast<bXCe::Sax::Parser *>(m_parser);
	int32_t ret = SIGNUP_ERROR_NOMEM;
	if (parser != NULL) {
		parser->setDocumentHandler(handler);
		int32_t parseRet = parser->parse(
			static_cast<const char *>(m_buffer->GetAddr()),
			static_cast<int>(m_buffer->GetSize()), true);
		ret = (parseRet < 0) ? parseRet : 0;
	}

	if (ret >= 0) {
		if (handler->m_material.id.size() == 0) {
			ret = SIGNUP_ERROR_NSX_NOT_FOUND;
		} else {
			m_materialId = handler->m_material.id;
			m_materialUrl = handler->m_material.url;
		}
	}
	delete handler;
	return ret;
}

/* ---- SignupNsxEmailVerifyJob ---- */

SignupNsxEmailVerifyJob::SignupNsxEmailVerifyJob(
	SignupNsxClient *client,
	Callback2<SignupHttpRequestJob *, int32_t> *onHttpDone,
	Callback1<int32_t> *onComplete)
	: SignupNsxJobBase(client, NULL, onHttpDone),
	  m_onComplete(onComplete)
{
	char cc[4];
	FormatCountryCodeLower(cc);
	const char *env = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_npEnv.c_str()
		: NULL;
	char buf[256];
	sce_paf_snprintf(buf, sizeof(buf),
			 "https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.VT.%s-EMAILVERIFY.xml",
			 env, cc);
	m_url = paf::string(buf);
}

SignupNsxEmailVerifyJob::~SignupNsxEmailVerifyJob()
{
	if (m_onComplete != NULL) {
		delete m_onComplete;
		m_onComplete = NULL;
	}
}

void SignupNsxEmailVerifyJob::OnFinished(int32_t result)
{
	if (m_onComplete != NULL) {
		Callback1<int32_t> *cb = m_onComplete;
		m_onComplete = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

int32_t SignupNsxEmailVerifyJob::ParseResponse()
{
	SignupNsxHandler *handler = new SignupNsxHandler(SIGNUP_NSX_SPC_EMAILVERIFY);
	if (handler == NULL)
		return SIGNUP_ERROR_NSX_NOMEM;

	bXCe::Sax::Parser *parser = static_cast<bXCe::Sax::Parser *>(m_parser);
	int32_t ret = SIGNUP_ERROR_NOMEM;
	if (parser != NULL) {
		parser->setDocumentHandler(handler);
		int32_t parseRet = parser->parse(
			static_cast<const char *>(m_buffer->GetAddr()),
			static_cast<int>(m_buffer->GetSize()), true);
		ret = (parseRet < 0) ? parseRet : 0;
	}

	if (ret >= 0) {
		if (handler->m_material.id.size() != 0)
			SignupPlugin::SetFlag(true);
		else
			SignupPlugin::SetFlag(false);
		ret = 0;
	}
	delete handler;
	return ret;
}

/* ---- SignupNsxLegalTextJob ---- */

SignupNsxLegalTextJob::SignupNsxLegalTextJob(
	SignupNsxClient *client,
	Callback2<SignupHttpRequestJob *, int32_t> *onHttpDone,
	Callback1<int32_t> *onComplete)
	: SignupNsxJobBase(client, NULL, onHttpDone),
	  m_onComplete(onComplete)
{
	char cc[4];
	FormatCountryCodeLower(cc);
	const char *modelStr = (paf::system::Model::GetType() == 1) ? "DC" : "VT";
	const char *env = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_npEnv.c_str()
		: NULL;
	char buf[256];
	sce_paf_snprintf(buf, sizeof(buf),
			 "https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.%s.%s-LEGALTEXT.xml",
			 env, modelStr, cc);
	m_url = paf::string(buf);
}

SignupNsxLegalTextJob::~SignupNsxLegalTextJob()
{
	if (m_onComplete != NULL) {
		delete m_onComplete;
		m_onComplete = NULL;
	}
}

void SignupNsxLegalTextJob::OnFinished(int32_t result)
{
	if (m_onComplete != NULL) {
		Callback1<int32_t> *cb = m_onComplete;
		m_onComplete = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

int32_t SignupNsxLegalTextJob::ParseResponse()
{
	g_signupRegion->SetSubtitleUtf8(NULL);

	SignupNsxHandler *handler = new SignupNsxHandler(SIGNUP_NSX_SPC_LEGALTEXT);
	if (handler == NULL)
		return SIGNUP_ERROR_NSX_NOMEM;

	bXCe::Sax::Parser *parser = static_cast<bXCe::Sax::Parser *>(m_parser);
	int32_t ret = SIGNUP_ERROR_NOMEM;
	if (parser != NULL) {
		parser->setDocumentHandler(handler);
		int32_t parseRet = parser->parse(
			static_cast<const char *>(m_buffer->GetAddr()),
			static_cast<int>(m_buffer->GetSize()), true);
		ret = (parseRet < 0) ? parseRet : 0;
	}

	if (ret >= 0 && handler->m_material.id.size() != 0) {
		paf::string encoded = handler->m_material.data;
		uint32_t encLen = encoded.size();
		uint32_t decCap = (encLen & ~3U) - (encLen >> 2) + 1;
		char *decoded = new char[decCap];
		if (decoded == NULL) {
			ret = SIGNUP_ERROR_NSX_NOMEM;
		} else {
			int32_t decRet = sceBase64Decoder(decoded, encoded.c_str(), encLen);
			if (decRet >= 0) {
				g_signupRegion->SetSubtitleUtf8(decoded);
				ret = 0;
			} else {
				ret = decRet;
			}
			delete[] decoded;
		}
	}
	delete handler;
	return ret;
}

/* ---- SignupNsxClient ---- */

SignupNsxClient::SignupNsxClient(JobQueue *queue) : SignupHttpClient(queue)
{
}

SignupNsxClient::~SignupNsxClient()
{
}

void SignupNsxClient::FetchRegTop(SignupNsxRegTopCallback *onComplete)
{
	SignupNsxRegTopJob *job = new SignupNsxRegTopJob(this, NULL, onComplete);
	SharedPtr<JobItem> item(static_cast<JobItem *>(job));
	m_activeJobs.push_back(item);
	m_jobQueue->Enqueue(item);
}

void SignupNsxClient::FetchEmailVerify(Callback1<int32_t> *onComplete)
{
	SignupNsxEmailVerifyJob *job = new SignupNsxEmailVerifyJob(this, NULL, onComplete);
	SharedPtr<JobItem> item(static_cast<JobItem *>(job));
	m_activeJobs.push_back(item);
	m_jobQueue->Enqueue(item);
}

void SignupNsxClient::FetchLegalText(Callback1<int32_t> *onComplete)
{
	SignupNsxLegalTextJob *job = new SignupNsxLegalTextJob(this, NULL, onComplete);
	SharedPtr<JobItem> item(static_cast<JobItem *>(job));
	m_activeJobs.push_back(item);
	m_jobQueue->Enqueue(item);
}
