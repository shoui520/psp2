#ifndef VITA_JSEXTOBJ_INTERNAL_H
#define VITA_JSEXTOBJ_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

#ifdef __cplusplus
#include <webcore/vita_jsextobj.h>

extern "C" {
#endif

typedef struct SceWebPluginInitParam {
	uint32_t size;
	void *(*allocFunc)(size_t size);
	void (*freeFunc)(void *ptr);
} SceWebPluginInitParam;

int sceWebPluginInit(const SceWebPluginInitParam *param);
int sceWebPluginTerm(void);
SceUID sceWebLoadPlugin(const char *path, void **outPlugin);
int sceWebUnloadPlugin(void *plugin);

#ifdef __cplusplus
}

namespace SceWebCore {

/* Entry-point descriptor passed back through module_start callback. */
struct CEEntryPointDesc {
	const char *name;
	int32_t (*getEntryPoint)(int32_t reserved, ICEJSPrivilegeExtObject **outObj);
};

/* Implementation class embedded at +0 inside CEJSPrivilegeExtObjectWrapper. */
class CEJSPrivilegeExtObjectImpl {
public:
	CEJSPrivilegeExtObjectImpl();
	~CEJSPrivilegeExtObjectImpl();

	int32_t EnumObjects(ICEJSExtObjectEnumerator *enumerator);
	int32_t CreateInstance(uint32_t objectIndex, ICEUrl *url,
	                       int32_t *outDenied, VitaJSExtObject **outObj);
	int32_t DestroyInstance(VitaJSExtObject *obj);
	int32_t RegisterObject(VitaJSExtObject *obj, ICEJSExtObjectRegistrar *registrar);
	int32_t GetProperty(VitaJSExtObject *obj, int32_t propId,
	                    void *outValue, int32_t *outType);
	int32_t SetProperty(VitaJSExtObject *obj, int32_t propId,
	                    const void *value, int32_t type, void *context);
	int32_t CheckPropertyDirty(VitaJSExtObject *obj, uint32_t propIndex,
	                           int32_t *outDirty);
	int32_t InvokeMethod(VitaJSExtObject *obj, int32_t methodId,
	                     const void *args, uint32_t argCount,
	                     void *outResult, int32_t *outType);
	int32_t QueryObjectCapability(int32_t objectIndex, int32_t capability);
	int32_t UnregisterObject(VitaJSExtObject *obj, int32_t reason, int32_t flags);
};

/* COM wrapper class (12 bytes): m_impl (+0), m_iface (+4), m_refCount (+8). */
class CEJSPrivilegeExtObjectWrapper {
public:
	CEJSPrivilegeExtObjectWrapper();

	ICEJSPrivilegeExtObject *GetInterface(void);
	int32_t QueryInterface(uint32_t iid, void **outInterface);

	class XInterface : public ICEJSPrivilegeExtObject {
	public:
		virtual int32_t QueryInterface(uint32_t iid, void **outInterface);
		virtual uint32_t AddRef(void);
		virtual uint32_t Release(void);
		virtual int32_t EnumObjects(ICEJSExtObjectEnumerator *enumerator);
		virtual int32_t QueryObjectCapability(int32_t objectIndex, int32_t capability);
		virtual int32_t CreateInstance(uint32_t objectIndex, ICEUrl *url,
		                               int32_t *outDenied, VitaJSExtObject **outObj);
		virtual int32_t DestroyInstance(VitaJSExtObject *obj);
		virtual int32_t RegisterObject(VitaJSExtObject *obj,
		                               ICEJSExtObjectRegistrar *registrar);
		virtual int32_t UnregisterObject(VitaJSExtObject *obj, int32_t reason,
		                                 int32_t flags);
		virtual int32_t GetProperty(VitaJSExtObject *obj, int32_t propId,
		                            void *outValue, int32_t *outType);
		virtual int32_t SetProperty(VitaJSExtObject *obj, int32_t propId,
		                            const void *value, int32_t type, void *context);
		virtual int32_t CheckPropertyDirty(VitaJSExtObject *obj, uint32_t propIndex,
		                                   int32_t *outDirty);
		virtual int32_t InvokeMethod(VitaJSExtObject *obj, int32_t methodId,
		                             const void *args, uint32_t argCount,
		                             void *outResult, int32_t *outType);
	};

	CEJSPrivilegeExtObjectImpl m_impl;
	XInterface m_iface;
	volatile int32_t m_refCount;
};

/* Owning factory list singleton (function-local static in GetFactoryList()). */
class FactoryList {
public:
	FactoryList() : m_factories() {}
	~FactoryList();

	void PushBack(VitaJSExtObjectFactory *factory);
	void FinalizeRegistration(void);
	std::vector<VitaJSExtObjectFactory *> &Factories(void) { return m_factories; }

private:
	std::vector<VitaJSExtObjectFactory *> m_factories;
};

inline FactoryList &GetFactoryList(void)
{
	static FactoryList s_factoryList;
	return s_factoryList;
}

int32_t CEJSPrivilegeExtObjectGetEntryPoint(int32_t reserved,
                                            ICEJSPrivilegeExtObject **outObj);
int32_t RegisterFactory(VitaJSExtObjectFactory *factory);
int32_t LoadWebPlugins(void);
void UnloadWebPlugins(void);

size_t ConvertUtf8ToUtf16(uint16_t *dst, size_t dstBytes, const char *src);
size_t ConvertUtf16ToUtf8(char *dst, size_t dstBytes, const uint16_t *src);

} /* namespace SceWebCore */
#endif /* __cplusplus */

#endif /* VITA_JSEXTOBJ_INTERNAL_H */
