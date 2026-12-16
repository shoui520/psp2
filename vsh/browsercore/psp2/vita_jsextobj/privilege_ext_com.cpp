#include <stddef.h>
#include <stdint.h>
#include <sce_atomic.h>
#include "vita_jsextobj_internal.h"

namespace SceWebCore {

namespace {

inline CEJSPrivilegeExtObjectWrapper *WrapperFromInterface(
	CEJSPrivilegeExtObjectWrapper::XInterface *iface)
{
	if (iface == NULL)
		return NULL;
	return reinterpret_cast<CEJSPrivilegeExtObjectWrapper *>(
		reinterpret_cast<uintptr_t>(iface) -
		offsetof(CEJSPrivilegeExtObjectWrapper, m_iface));
}

inline int32_t AtomicIncrementRef(volatile int32_t *counter)
{
	int32_t oldVal;
	do {
		oldVal = *counter;
	} while (sceAtomicCompareAndSwap32Relaxed(counter, oldVal, oldVal + 1) != oldVal);
	return oldVal;
}

inline int32_t AtomicDecrementRef(volatile int32_t *counter)
{
	int32_t oldVal;
	do {
		oldVal = *counter;
	} while (sceAtomicCompareAndSwap32Relaxed(counter, oldVal, oldVal - 1) != oldVal);
	return oldVal - 1;
}

} /* namespace */

ICEJSPrivilegeExtObject *CEJSPrivilegeExtObjectWrapper::GetInterface(void)
{
	if (this == NULL)
		return NULL;
	return &m_iface;
}

CEJSPrivilegeExtObjectWrapper::CEJSPrivilegeExtObjectWrapper()
	: m_impl(), m_iface(), m_refCount(0)
{
}

int32_t CEJSPrivilegeExtObjectWrapper::QueryInterface(uint32_t iid, void **outInterface)
{
	switch (iid) {
	case CE_IID_IUNKNOWN:
	case CE_IID_JS_PRIVILEGE_EXT_OBJECT:
		*outInterface = (this != NULL) ? static_cast<ICEJSPrivilegeExtObject *>(&m_iface) : NULL;
		AtomicIncrementRef(&m_refCount);
		return CE_S_OK;
	default:
		return CE_E_NOINTERFACE;
	}
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::QueryInterface(
	uint32_t iid, void **outInterface)
{
	return WrapperFromInterface(this)->QueryInterface(iid, outInterface);
}

uint32_t CEJSPrivilegeExtObjectWrapper::XInterface::AddRef(void)
{
	CEJSPrivilegeExtObjectWrapper *outer = WrapperFromInterface(this);
	return static_cast<uint32_t>(AtomicIncrementRef(&outer->m_refCount));
}

uint32_t CEJSPrivilegeExtObjectWrapper::XInterface::Release(void)
{
	CEJSPrivilegeExtObjectWrapper *outer = WrapperFromInterface(this);
	volatile int32_t remaining = AtomicDecrementRef(&outer->m_refCount);
	if (remaining == 0 && outer != NULL)
		delete outer;
	return static_cast<uint32_t>(remaining);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::EnumObjects(
	ICEJSExtObjectEnumerator *enumerator)
{
	return WrapperFromInterface(this)->m_impl.EnumObjects(enumerator);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::QueryObjectCapability(
	int32_t objectIndex, int32_t capability)
{
	return WrapperFromInterface(this)->m_impl.QueryObjectCapability(objectIndex, capability);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::CreateInstance(
	uint32_t objectIndex, ICEUrl *url, int32_t *outDenied, VitaJSExtObject **outObj)
{
	return WrapperFromInterface(this)->m_impl.CreateInstance(
		objectIndex, url, outDenied, outObj);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::DestroyInstance(VitaJSExtObject *obj)
{
	return WrapperFromInterface(this)->m_impl.DestroyInstance(obj);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::RegisterObject(
	VitaJSExtObject *obj, ICEJSExtObjectRegistrar *registrar)
{
	return WrapperFromInterface(this)->m_impl.RegisterObject(obj, registrar);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::UnregisterObject(
	VitaJSExtObject *obj, int32_t reason, int32_t flags)
{
	return WrapperFromInterface(this)->m_impl.UnregisterObject(obj, reason, flags);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::GetProperty(
	VitaJSExtObject *obj, int32_t propId, void *outValue, int32_t *outType)
{
	return WrapperFromInterface(this)->m_impl.GetProperty(obj, propId, outValue, outType);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::SetProperty(
	VitaJSExtObject *obj, int32_t propId, const void *value, int32_t type, void *context)
{
	return WrapperFromInterface(this)->m_impl.SetProperty(obj, propId, value, type, context);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::CheckPropertyDirty(
	VitaJSExtObject *obj, uint32_t propIndex, int32_t *outDirty)
{
	return WrapperFromInterface(this)->m_impl.CheckPropertyDirty(obj, propIndex, outDirty);
}

int32_t CEJSPrivilegeExtObjectWrapper::XInterface::InvokeMethod(
	VitaJSExtObject *obj, int32_t methodId, const void *args, uint32_t argCount,
	void *outResult, int32_t *outType)
{
	return WrapperFromInterface(this)->m_impl.InvokeMethod(
		obj, methodId, args, argCount, outResult, outType);
}

} /* namespace SceWebCore */
