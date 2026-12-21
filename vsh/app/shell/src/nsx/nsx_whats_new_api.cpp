/*
 * nsx_whats_new_api.cpp
 * Shell WhatsNew/PushInfo init, material helpers, and NsxWhatsNewAccessor
 * (3.650.011-CEX: 0x8122ACC0..0x8122AD3F, 0x8122CC58..0x8122CDA7,
 *  0x8122CEBE..0x8122CF0F, 0x81230CE8..0x81230E13, 0x812327A8..0x812327F7).
 */
#include "nsx_internal.h"
#include <std/stdio.h>
#include <dir/dir.h>
#include <job/job.h>
#include <common/shared_ptr.h>
#include <file/localfile.h>

/* Shared XML tag names (0x815AA460..0x815AA568, initialized by __sti__ at 0x812320B0) */
const paf::string kNsxTagRoot("nsx");
const paf::string kNsxAttrMinSysVer("min-sys-ver");
const paf::string kNsxTagSpace("spc");
const paf::string kNsxAttrId("id");
const paf::string kNsxTagMaterial("mtrl");
const paf::string kNsxAttrMaterialId("id");
const paf::string kNsxAttrAnnotation("anno");
const paf::string kNsxAttrValidFrom("from");
const paf::string kNsxAttrValidUntil("until");
const paf::string kNsxAttrLastModified("lastm");
const paf::string kNsxTagDesc("desc");
const paf::string kNsxTagUrl("url");
const paf::string kNsxTagTarget("target");
const paf::string kNsxAttrTargetType("type");
const paf::string kNsxTagCountry("cntry");
const paf::string kNsxAttrMinAge("agelmt");
const paf::string kNsxAttrMaxAge("uagelmt");
const paf::string kNsxTagLang("lang");
const paf::string kNsxAnnoOperator("operator");
const paf::string kNsxAnnoEmergency("emergency");
const paf::string kNsxAnnoPicks("picks");
const paf::string kNsxAnnoEnabledValue("1");
const paf::string kNsxAnnoPicksEnabledValue("1");

extern "C" {
extern int SceLsdb_C2B7D81B(paf::string *outLang);
extern int SceLsdb_D8DF91EE(paf::rtc::Tick *outTick);
extern "C" int sceRegMgrGetKeyInt(const char *category, const char *name, int *outVal);
extern int sceKernelGetProcessId(void);
extern int sceKernelPowerTick(int type);
}

extern int npAccountIsSignedIn(void);
extern int npUpdateClockStart(int *outHandle, int flags, int pid);
extern int npSignInDialogGetStatus(int handle);
extern int npSignInDialogGetResult(int handle, int *outResult);
extern int liveareaCronRegister(void (*cb)(void *), void *arg);
extern void liveareaCronUnregister(void (*cb)(void *));
extern int liveareaCronEnqueueJob(paf::common::SharedPtr<paf::job::JobItem> &job);
void nsxWhatsNewCronCallback(void *arg);
extern int nsxLoadMaterialsFromXml(const paf::string &xmlPath, paf::rtc::Tick *tick,
				   paf::rtc::Tick *outNextRefreshTick,
				   paf::vector<NsxMaterialItem *> *outMaterials);
extern int nsxUpdateNsxObj(void *impl, bool forceRefresh);
extern void nsxPushInfoCheckRun(void);

class NsxClockUpdaterJob : public paf::job::JobItem {
public:
	NsxClockUpdaterJob() : paf::job::JobItem("SceNsxClockUpdaterJob", NULL), m_handle(0)
	{
		npUpdateClockStart(&m_handle, 0x10000114, sceKernelGetProcessId());
	}
	virtual ~NsxClockUpdaterJob() {}
	virtual int Run()
	{
		int result = 0;
		if (m_handle != 0) {
			while (npSignInDialogGetStatus(m_handle) != 2) {
				sceKernelPowerTick(1);
				paf::thread::Sleep(10);
			}
			npSignInDialogGetResult(m_handle, &result);
			m_handle = 0;
		}
		return result;
	}
	virtual void Finish(int result)
	{
		(void)result;
	}

private:
	int m_handle;			/* +0x1C */
};

static void nsxClockUpdaterCronCallback(void *arg)
{
	(void)arg;
	int autoSet = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/DATE", "set_automatically", &autoSet) == 0 &&
	    autoSet != 0) {
		paf::common::SharedPtr<paf::job::JobItem> job(new NsxClockUpdaterJob());
		liveareaCronEnqueueJob(job);
	}
}

__attribute__((noinline)) int nsxWhatsNewLoadCache(void)
{
	liveareaCronRegister(nsxClockUpdaterCronCallback, NULL);
	return 0;
}

paf::rtc::Tick nsxGetNextRefreshTick(void)
{
	paf::rtc::Tick tick = 0;
	if (SceLsdb_D8DF91EE(&tick) != 0) {
		return 0;
	}
	return tick;
}

class NsxPushInfoCheckJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) NsxPushInfoCheckJob() : paf::job::JobItem("SceNsxPushInfoCheckJob", NULL) {}
	virtual ~NsxPushInfoCheckJob() {}
	virtual int Run()
	{
		nsxPushInfoCheckRun();
		return 0;
	}
	virtual void Finish(int result)
	{
		(void)result;
	}
};

class NsxUpdateNsxObjJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) NsxUpdateNsxObjJob(void *impl, void (*cb)(void *), void *cbArg, bool force)
		: paf::job::JobItem("SceNsxUpdateNsxObjJob", NULL),
		  m_impl(impl),
		  m_callback(cb),
		  m_callbackArg(cbArg),
		  m_force(force)
	{
	}
	virtual ~NsxUpdateNsxObjJob() {}
	virtual int Run()
	{
		return nsxUpdateNsxObj(m_impl, m_force);
	}
	virtual void Finish(int result)
	{
		(void)result;
		if (m_callback != NULL && !IsCanceled()) {
			m_callback(m_callbackArg);
		}
	}

private:
	void *m_impl;			/* +0x1C */
	void (*m_callback)(void *);	/* +0x20 */
	void *m_callbackArg;		/* +0x24 */
	bool m_force;			/* +0x28 */
};

__attribute__((noinline)) int nsxPushInfoEnqueueJob(void)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new NsxPushInfoCheckJob());
	return liveareaCronEnqueueJob(job);
}

__attribute__((noinline)) int nsxPushInfoOnAccountEvent(void)
{
	return nsxPushInfoEnqueueJob();
}

void nsxPushInfoCronCallback(void *arg)
{
	(void)arg;
	if (npAccountIsSignedIn() != 0) {
		nsxPushInfoEnqueueJob();
	}
}

/* NsxWhatsNewAccessor implementation object (0x30 bytes, 0x8122CEBE..0x8122D666) */
class NsxWhatsNewAccessorImpl {
public:
	NsxWhatsNewAccessorImpl(void (*cb)(void *), void *arg);
	~NsxWhatsNewAccessorImpl();
	int LoadMaterials(paf::vector<NsxMaterialItem *> *outMaterials,
			  paf::rtc::Tick *outNextRefreshTick);
	__attribute__((noinline)) int LoadMaterialsWrapper(paf::vector<NsxMaterialItem *> *outMaterials,
							   paf::rtc::Tick *outNextRefreshTick);
	int RequestUpdate(bool force);

private:
	paf::thread::Mutex m_mutex;	/* +0x00 (0x20 bytes) */
	bool m_updating;		/* +0x20 */
	void (*m_callback)(void *);	/* +0x24 */
	void *m_callbackArg;		/* +0x28 */
	SceUInt32 m_flags;		/* +0x2C */
};

__attribute__((noinline)) NsxWhatsNewAccessorImpl::NsxWhatsNewAccessorImpl(void (*cb)(void *), void *arg)
	: m_mutex("SceShellNsxAcsXmlMutex", 0),
	  m_updating(false),
	  m_callback(cb),
	  m_callbackArg(arg)
{
	liveareaCronRegister(nsxWhatsNewCronCallback, this);
}

__attribute__((noinline)) NsxWhatsNewAccessorImpl::~NsxWhatsNewAccessorImpl()
{
	liveareaCronUnregister(nsxWhatsNewCronCallback);
}

__attribute__((noinline)) int NsxWhatsNewAccessorImpl::LoadMaterials(paf::vector<NsxMaterialItem *> *outMaterials,
					   paf::rtc::Tick *outNextRefreshTick)
{
	m_mutex.Lock();
	paf::string lang;
	SceLsdb_C2B7D81B(&lang);

	char dirBuf[256];
	sce_paf_snprintf(dirBuf, sizeof(dirBuf), "ur0:shell/whats_new/%s", lang.c_str());
	paf::string baseDir(dirBuf);
	paf::string xmlPath = (baseDir + "/") + "whatsnew.xml";

	paf::rtc::Tick tick = nsxGetNextRefreshTick();
	if (tick != 0 && paf::LocalFile::Exists(xmlPath.c_str())) {
		int ret = nsxLoadMaterialsFromXml(xmlPath, &tick, outNextRefreshTick, outMaterials);
		if (ret != 0) {
			m_mutex.Unlock();
			return ret;
		}
		char imgBuf[256];
		sce_paf_snprintf(imgBuf, sizeof(imgBuf), "ur0:shell/whats_new/%s/img",
				 lang.c_str());
		paf::string imgDir(imgBuf);
		for (paf::vector<NsxMaterialItem *>::iterator it = outMaterials->begin();
		     it != outMaterials->end(); ++it) {
			NsxMaterialItem *item = *it;
			item->iconUrl = (imgDir + "/") + item->iconUrl;
		}
	}
	m_mutex.Unlock();
	return 0;
}

__attribute__((noinline)) int NsxWhatsNewAccessorImpl::LoadMaterialsWrapper(
	paf::vector<NsxMaterialItem *> *outMaterials, paf::rtc::Tick *outNextRefreshTick)
{
	return LoadMaterials(outMaterials, outNextRefreshTick);
}

int NsxWhatsNewAccessorImpl::RequestUpdate(bool force)
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new NsxUpdateNsxObjJob(this, m_callback, m_callbackArg, force));
	return liveareaCronEnqueueJob(job);
}

void nsxWhatsNewCronCallback(void *arg)
{
	static_cast<NsxWhatsNewAccessorImpl *>(arg)->RequestUpdate(false);
}

__attribute__((noinline)) paf::string nsxGetAnnotationString(const paf::map<paf::string, paf::string> &annotations,
				   const paf::string &key, const paf::string &defaultValue)
{
	paf::map<paf::string, paf::string>::iterator it =
		const_cast<paf::map<paf::string, paf::string> &>(annotations).find(key);
	if (it != annotations.end()) {
		return it->second;
	}
	return defaultValue;
}

__attribute__((noinline)) int nsxPushInfoInit(void)
{
	liveareaCronRegister(nsxPushInfoCronCallback, NULL);
	return 0;
}

int shellWhatsNewInit(bool clearCache)
{
	if (clearCache) {
		paf::Dir::RemoveRecursive("ur0:shell/whats_new");
		paf::Dir::RemoveRecursive("ur0:shell/push_info");
	}
	if (!paf::Dir::IsExist("ur0:shell/whats_new")) {
		paf::Dir::CreateRecursive("ur0:shell/whats_new");
	}
	if (!paf::Dir::IsExist("ur0:shell/push_info")) {
		paf::Dir::CreateRecursive("ur0:shell/push_info");
	}
	nsxWhatsNewLoadCache();
	nsxPushInfoInit();
	return 0;
}

void nsxFreeMaterialList(paf::vector<NsxMaterialItem *> *materials)
{
	for (paf::vector<NsxMaterialItem *>::iterator it = materials->begin();
	     it != materials->end(); ++it) {
		if (*it != NULL) {
			delete *it;
		}
	}
	materials->clear();
}

bool nsxMaterialIsEmergency(const NsxMaterialItem *material)
{
	return nsxGetAnnotationString(material->annotations, kNsxAnnoEmergency, paf::string()) ==
	       kNsxAnnoEnabledValue;
}

bool nsxMaterialIsPicks(const NsxMaterialItem *material)
{
	return nsxGetAnnotationString(material->annotations, kNsxAnnoPicks, paf::string()) ==
	       kNsxAnnoPicksEnabledValue;
}

int NsxWhatsNewAccessor::Terminate()
{
	if (impl != NULL) {
		delete impl;
		impl = NULL;
		return 0;
	}
	return 0;
}

NsxWhatsNewAccessor::~NsxWhatsNewAccessor()
{
	if (impl != NULL) {
		delete impl;
		impl = NULL;
	}
}

int NsxWhatsNewAccessor::Init(void (*callback)(void *), void *callbackArg)
{
	if (impl != NULL) {
		return kNsxErrorInvalidState;
	}
	impl = new NsxWhatsNewAccessorImpl(callback, callbackArg);
	return 0;
}

int NsxWhatsNewAccessor::LoadMaterials(paf::vector<NsxMaterialItem *> *outMaterials,
				       paf::rtc::Tick *outNextRefreshTick)
{
	if (impl != NULL) {
		return impl->LoadMaterialsWrapper(outMaterials, outNextRefreshTick);
	}
	return kNsxErrorInvalidState;
}

int NsxWhatsNewAccessor::RequestUpdate(bool forceRefresh)
{
	if (impl != NULL) {
		return impl->RequestUpdate(forceRefresh);
	}
	return kNsxErrorInvalidState;
}
