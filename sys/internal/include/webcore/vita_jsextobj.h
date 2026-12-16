#ifndef SCE_INTERNAL_WEBCORE_VITA_JSEXTOBJ_H
#define SCE_INTERNAL_WEBCORE_VITA_JSEXTOBJ_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

#ifdef __cplusplus
#ifndef SCE_WEB_PLUGIN_MINIMAL
#include <map>
#include <string>
#include <vector>
#endif

namespace SceWebCore {

/* COM-like interface IDs and status codes used by Sony's CE JS extension layer. */
static const uint32_t CE_IID_IUNKNOWN                  = 0x20956F1AU;
static const uint32_t CE_IID_JS_PRIVILEGE_EXT_OBJECT   = 0xE1A75F0CU;
static const uint32_t CE_IID_CERT_PROVIDER             = 0x712D7AB7U;
static const uint32_t CE_IID_JS_EXT_PLUGIN             = 0xADB7C8D0U;

static const int32_t CE_S_OK                           = 0;
static const int32_t CE_E_OUTOFMEMORY                  = (int32_t)0xA2400002U;
static const int32_t CE_E_INVALIDARG                   = (int32_t)0xA2400004U;
static const int32_t CE_E_POINTER                      = (int32_t)0xA2400008U;
static const int32_t CE_E_NOINTERFACE                  = (int32_t)0xA2400009U;
static const int32_t CE_E_NOTIMPL                      = (int32_t)0xA240000DU;
static const int32_t CE_E_ACCESSDENIED                 = (int32_t)0xA2400012U;

/* Generic CE reference-counted base interface. */
class ICEUnknown {
public:
	virtual int32_t QueryInterface(uint32_t iid, void **outInterface) = 0;
	virtual uint32_t AddRef(void) = 0;
	virtual uint32_t Release(void) = 0;
};

/* Smart pointer matching Sony's inline AddRef/Release pattern. */
template <typename T>
class CERefPtr {
public:
	CERefPtr() : m_ptr(NULL) {}
	explicit CERefPtr(T *ptr) : m_ptr(ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}
	~CERefPtr()
	{
		if (m_ptr != NULL)
			m_ptr->Release();
	}
	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	T **Receive() { return &m_ptr; }
	bool operator!() const { return m_ptr == NULL; }
	operator bool() const { return m_ptr != NULL; }
private:
	CERefPtr(const CERefPtr &);
	CERefPtr &operator=(const CERefPtr &);
	T *m_ptr;
};

#ifndef SCE_WEB_PLUGIN_MINIMAL
/* Certificate subject entry holding X.509 subject attributes (e.g. "commonName"). */
struct VitaCertSubject {
	void *vtable;
	uint32_t subjectType;
	uint32_t subjectFlags;
	uint32_t subjectEncoding;
	std::multimap<std::string, std::string> attributes;
};

/* Certificate wrapper returned by browser security context. */
class VitaCertInfo {
public:
	virtual ~VitaCertInfo() {}

	uint32_t version;
	uint32_t flags;
	std::vector<VitaCertSubject *> subjects;
	uint32_t issuerSerial;
	uint32_t notBeforeLow;
	uint32_t notBeforeHigh;
	uint32_t notAfterLow;
	uint32_t notAfterHigh;
	uint32_t verifyStatus;
	uint32_t hashAlgorithm;
	uint32_t keyBits;
	uint32_t chainDepth;
	uint32_t trustLevel;
	uint32_t extraFlags;
	bool cachedByFactory;
};

/* Browser interface queried with CE_IID_CERT_PROVIDER (0x712D7AB7). */
class ICECertProvider : public ICEUnknown {
public:
	virtual int32_t GetCertInfo(VitaCertInfo **outCert) = 0;
};

/* Browser URL interface passed into CreateInstance / cert checks. */
class ICEUrl : public ICEUnknown {
public:
	virtual int32_t GetScheme(int32_t *outScheme) = 0;
	virtual int32_t GetFullUrl(const uint16_t **outStr, size_t *outLen) = 0;
	virtual int32_t GetHost(const uint16_t **outStr, size_t *outLen) = 0;
};

/* JavaScript argument variant passed to VitaJSExtObject::InvokeMethod. */
class ICEJSVariant : public ICEUnknown {
public:
	virtual int32_t GetType(int32_t *outType) = 0;
	virtual int32_t GetUndefined(void) = 0;
	virtual int32_t GetNull(void) = 0;
	virtual int32_t GetBool(int32_t *outValue) = 0;
	virtual int32_t GetInt32(int32_t *outValue) = 0;
};

/* JavaScript return-value sink passed to VitaJSExtObject::InvokeMethod. */
class ICEJSValueSink : public ICEUnknown {
public:
	virtual int32_t SetUndefined(void *context) = 0;
	virtual int32_t SetNull(void *context) = 0;
	virtual int32_t SetBool(int32_t value, void *context) = 0;
	virtual int32_t SetInt32(int32_t value, void *context) = 0;
	virtual int32_t SetDouble(double value, void *context) = 0;
	virtual int32_t SetString(const uint16_t *str, size_t len, void *context) = 0;
};

/* Callback sink passed to EnumObjects (slot +0xC). */
class ICEJSExtObjectEnumerator : public ICEUnknown {
public:
	virtual int32_t OnObject(uint32_t index, const uint16_t *nameUtf16,
	                         size_t nameLen, uint32_t flags) = 0;
};

/* Callback sink passed to RegisterPropertiesAndMethods (slots +0xC and +0x10). */
class ICEJSExtObjectRegistrar : public ICEUnknown {
public:
	virtual int32_t AddProperty(int32_t propId, const uint16_t *nameUtf16,
	                            size_t nameLen, uint32_t attr) = 0;
	virtual int32_t AddMethod(int32_t methodId, const uint16_t *nameUtf16,
	                          size_t nameLen, uint32_t argCount, uint32_t attr) = 0;
};

/* Property descriptor returned by VitaJSExtObject::GetPropertyDesc(index). */
struct VitaJSExtPropertyDesc {
	int32_t id;
	const char *name;
	uint32_t valueType;
	uint32_t attributes;
	uint8_t isReadOnly;
	uint8_t isDirty;
};

/* Method descriptor returned by VitaJSExtObject::GetMethodDesc(index). */
struct VitaJSExtMethodDesc {
	int32_t id;
	const char *name;
	uint32_t returnType;
	uint32_t argCount;
	uint32_t attributes;
};

class VitaJSExtObjectFactory;

/*
 * Base class for privileged JavaScript extension objects (exported from
 * SceLibVitaJSExtObj, imported by jx_web_filtering.suprx).
 */
class VitaJSExtObject {
public:
	VitaJSExtObject();
	virtual ~VitaJSExtObject() {}

	virtual void OnInitialize(void) {}
	virtual uint32_t GetPropertyCount(void) { return 0; }
	virtual VitaJSExtPropertyDesc *GetPropertyDesc(uint32_t index) { return NULL; }
	virtual uint32_t GetMethodCount(void) { return 0; }
	virtual VitaJSExtMethodDesc *GetMethodDesc(uint32_t index) { return NULL; }

	virtual int32_t GetProperty(int32_t propId, void *outValue, int32_t *outType) = 0;
	virtual int32_t SetProperty(int32_t propId, const void *value, int32_t type,
	                            void *context) = 0;
	virtual int32_t InvokeMethod(int32_t methodId, const void *args, uint32_t argCount,
	                             void *outResult, int32_t *outType) = 0;

	int32_t RegisterPropertiesAndMethods(ICEJSExtObjectRegistrar *registrar);
	int32_t CheckAndClearPropertyDirty(uint32_t propIndex, int32_t *outDirty);
	int32_t SetPropertyDirty(uint32_t propIndex, uint8_t dirty);

	size_t Utf8ToUtf16(uint16_t *dst, size_t dstBytes, const char *src);
	size_t Utf16ToUtf8(char *dst, size_t dstBytes, const uint16_t *src);

	void SetOwnerFactory(VitaJSExtObjectFactory *factory, int32_t objectIndex)
	{
		m_factory = factory;
		m_objectIndex = objectIndex;
	}
	int32_t GetObjectIndex(void) const { return m_objectIndex; }

protected:
	VitaJSExtObjectFactory *m_factory;
	int32_t m_objectIndex;
};

/*
 * Base factory class for privileged JavaScript extension objects (exported from
 * SceLibVitaJSExtObj, subclassed by plugins such as jx_web_filtering.suprx).
 */
class VitaJSExtObjectFactory {
public:
	typedef VitaJSExtObject *(*CreateObjectFunc)(void);

	VitaJSExtObjectFactory(const char *name, CreateObjectFunc createFn, uint32_t flags);
	virtual ~VitaJSExtObjectFactory();

	virtual int32_t IsUrlAllowed(ICEUrl *url) { return 1; }
	virtual int32_t GetAllowedHostCount(void) { return 0; }
	virtual const char *GetAllowedHost(int32_t index) { return NULL; }

	VitaJSExtObject *CreateObject(void);
	void DestroyObject(VitaJSExtObject *obj);
	int32_t VerifyAndRegisterCert(ICEUrl *url, VitaCertInfo *cert);

	VitaCertInfo *FindCertByUrl(ICEUrl *url);
	char *ExtractUrlHost(ICEUrl *url, size_t *outLen);
	int32_t CheckUrlHost(ICEUrl *url, const char *pattern);
	int32_t CheckCertAttribute(ICEUrl *url, const char *attrName, const char *attrValue);

	const char *GetName(void) const { return m_name; }
	uint32_t GetFlags(void) const { return m_flags; }

protected:
	char m_name[32];
	uint32_t m_flags;
	CreateObjectFunc m_createFunc;
	std::map<std::string, VitaCertInfo *> m_certMap;
	uint32_t m_instanceCount;
};
#else
class VitaJSExtObjectFactory;
#endif /* !SCE_WEB_PLUGIN_MINIMAL */

/* Dynamic WebPlugin interface loaded via WebPlugin library (NID 0x3CC337B1). */
class IWebPlugin {
public:
	virtual ~IWebPlugin() {}
	virtual int32_t QueryInterface(uint32_t iid, void **outInterface) = 0;
	virtual void GetModuleHandle(SceUID *outModId, void **outFuncTable) = 0;
	virtual void SetModuleHandle(SceUID modId, void *funcTable) = 0;
};

/* Base reference-counted plugin sub-interface. */
class IWebPluginInterface {
public:
	virtual ~IWebPluginInterface() {}
	virtual void Initialize(void) = 0;
	virtual void Finalize(void) = 0;
};

/* Sub-interface queried from IWebPlugin using CE_IID_JS_EXT_PLUGIN (0xADB7C8D0). */
class IJSExtObjectPlugin : public IWebPluginInterface {
public:
	virtual VitaJSExtObjectFactory *GetFactory(void) = 0;
};

#ifndef SCE_WEB_PLUGIN_MINIMAL
/* Main browser COM interface exposed via CEJSPrivilegeExtObjectGetEntryPoint. */
class ICEJSPrivilegeExtObject : public ICEUnknown {
public:
	virtual int32_t EnumObjects(ICEJSExtObjectEnumerator *enumerator) = 0;
	virtual int32_t QueryObjectCapability(int32_t objectIndex, int32_t capability) = 0;
	virtual int32_t CreateInstance(uint32_t objectIndex, ICEUrl *url,
	                               int32_t *outDenied, VitaJSExtObject **outObj) = 0;
	virtual int32_t DestroyInstance(VitaJSExtObject *obj) = 0;
	virtual int32_t RegisterObject(VitaJSExtObject *obj,
	                               ICEJSExtObjectRegistrar *registrar) = 0;
	virtual int32_t UnregisterObject(VitaJSExtObject *obj, int32_t reason,
	                                 int32_t flags) = 0;
	virtual int32_t GetProperty(VitaJSExtObject *obj, int32_t propId,
	                            void *outValue, int32_t *outType) = 0;
	virtual int32_t SetProperty(VitaJSExtObject *obj, int32_t propId,
	                            const void *value, int32_t type, void *context) = 0;
	virtual int32_t CheckPropertyDirty(VitaJSExtObject *obj, uint32_t propIndex,
	                                   int32_t *outDirty) = 0;
	virtual int32_t InvokeMethod(VitaJSExtObject *obj, int32_t methodId,
	                             const void *args, uint32_t argCount,
	                             void *outResult, int32_t *outType) = 0;
};
#endif /* !SCE_WEB_PLUGIN_MINIMAL */

} /* namespace SceWebCore */
#endif /* __cplusplus */

#endif /* SCE_INTERNAL_WEBCORE_VITA_JSEXTOBJ_H */
