#include "vita_jsextobj_internal.h"

namespace SceWebCore {

CEJSPrivilegeExtObjectImpl::CEJSPrivilegeExtObjectImpl()
{
}

CEJSPrivilegeExtObjectImpl::~CEJSPrivilegeExtObjectImpl()
{
}

int32_t CEJSPrivilegeExtObjectImpl::EnumObjects(ICEJSExtObjectEnumerator *enumerator)
{
	CERefPtr<ICEJSExtObjectEnumerator> enumRef(enumerator);
	std::vector<VitaJSExtObjectFactory *> &factories = GetFactoryList().Factories();
	size_t count = factories.size();

	for (size_t i = 0; i < count; ++i) {
		VitaJSExtObjectFactory *factory = factories.at(i);
		uint16_t nameUtf16[32];
		size_t nameLen = ConvertUtf8ToUtf16(nameUtf16, sizeof(nameUtf16), factory->GetName());
		if (enumRef) {
			enumRef->OnObject(static_cast<uint32_t>(i), nameUtf16, nameLen,
			                  factory->GetFlags());
		}
	}
	return CE_S_OK;
}

static VitaCertInfo *QueryCertInfoFromUrl(ICEUrl *url)
{
	CERefPtr<ICEUrl> urlRef(url);
	VitaCertInfo *certInfo = NULL;
	CERefPtr<ICECertProvider> certProvider;

	if (urlRef) {
		ICECertProvider *rawProvider = NULL;
		if (urlRef->QueryInterface(CE_IID_CERT_PROVIDER,
		                           reinterpret_cast<void **>(&rawProvider)) >= 0) {
			*certProvider.Receive() = rawProvider;
			if (certProvider)
				certProvider->GetCertInfo(&certInfo);
		}
	}
	return certInfo;
}

int32_t CEJSPrivilegeExtObjectImpl::CreateInstance(uint32_t objectIndex, ICEUrl *url,
                                                   int32_t *outDenied,
                                                   VitaJSExtObject **outObj)
{
	VitaJSExtObjectFactory *factory = GetFactoryList().Factories().at(objectIndex);
	VitaCertInfo *certInfo = QueryCertInfoFromUrl(url);

	if (factory != NULL && factory->VerifyAndRegisterCert(url, certInfo) != 0) {
		VitaJSExtObject *obj = factory->CreateObject();
		if (obj != NULL) {
			obj->SetOwnerFactory(factory, static_cast<int32_t>(objectIndex));
			*outObj = obj;
			*outDenied = 0;
			return CE_S_OK;
		}
		*outDenied = 1;
		return CE_E_OUTOFMEMORY;
	}

	*outDenied = 1;
	return CE_E_OUTOFMEMORY;
}

int32_t CEJSPrivilegeExtObjectImpl::DestroyInstance(VitaJSExtObject *obj)
{
	if (obj != NULL) {
		uint32_t index = static_cast<uint32_t>(obj->GetObjectIndex());
		VitaJSExtObjectFactory *factory = GetFactoryList().Factories().at(index);
		if (factory != NULL)
			factory->DestroyObject(obj);
	}
	return CE_S_OK;
}

int32_t CEJSPrivilegeExtObjectImpl::RegisterObject(VitaJSExtObject *obj,
                                                   ICEJSExtObjectRegistrar *registrar)
{
	if (obj != NULL)
		return obj->RegisterPropertiesAndMethods(registrar);
	return CE_E_INVALIDARG;
}

int32_t CEJSPrivilegeExtObjectImpl::GetProperty(VitaJSExtObject *obj, int32_t propId,
                                                void *outValue, int32_t *outType)
{
	if (obj != NULL)
		return obj->GetProperty(propId, outValue, outType);
	return CE_E_INVALIDARG;
}

int32_t CEJSPrivilegeExtObjectImpl::SetProperty(VitaJSExtObject *obj, int32_t propId,
                                                const void *value, int32_t type,
                                                void *context)
{
	if (obj != NULL)
		return obj->SetProperty(propId, value, type, context);
	return CE_E_INVALIDARG;
}

int32_t CEJSPrivilegeExtObjectImpl::CheckPropertyDirty(VitaJSExtObject *obj,
                                                       uint32_t propIndex,
                                                       int32_t *outDirty)
{
	if (obj != NULL)
		return obj->CheckAndClearPropertyDirty(propIndex, outDirty);
	return CE_E_INVALIDARG;
}

int32_t CEJSPrivilegeExtObjectImpl::InvokeMethod(VitaJSExtObject *obj, int32_t methodId,
                                                 const void *args, uint32_t argCount,
                                                 void *outResult, int32_t *outType)
{
	if (obj != NULL)
		return obj->InvokeMethod(methodId, args, argCount, outResult, outType);
	return CE_E_INVALIDARG;
}

int32_t CEJSPrivilegeExtObjectImpl::QueryObjectCapability(int32_t objectIndex,
                                                          int32_t capability)
{
	(void)objectIndex;
	(void)capability;
	return CE_E_NOTIMPL;
}

int32_t CEJSPrivilegeExtObjectImpl::UnregisterObject(VitaJSExtObject *obj,
                                                     int32_t reason,
                                                     int32_t flags)
{
	(void)obj;
	(void)reason;
	(void)flags;
	return CE_E_NOTIMPL;
}

} /* namespace SceWebCore */
