#include "vita_jsextobj_internal.h"

namespace SceWebCore {

VitaJSExtObject::VitaJSExtObject()
	: m_factory(NULL), m_objectIndex(-1)
{
}

int32_t VitaJSExtObject::RegisterPropertiesAndMethods(ICEJSExtObjectRegistrar *registrar)
{
	CERefPtr<ICEJSExtObjectRegistrar> regRef(registrar);
	uint32_t propCount = GetPropertyCount();

	for (uint32_t i = 0; i < propCount; ++i) {
		VitaJSExtPropertyDesc *desc = GetPropertyDesc(i);
		if (desc == NULL)
			break;
		uint16_t nameUtf16[32];
		size_t nameLen = ConvertUtf8ToUtf16(nameUtf16, sizeof(nameUtf16), desc->name);
		int32_t ret = CE_E_POINTER;
		if (regRef)
			ret = regRef->AddProperty(desc->id, nameUtf16, nameLen, desc->attributes);
		if (ret != CE_S_OK)
			return ret;
	}

	uint32_t methodCount = GetMethodCount();
	for (uint32_t j = 0; j < methodCount; ++j) {
		VitaJSExtMethodDesc *desc = GetMethodDesc(j);
		if (desc == NULL)
			break;
		uint16_t nameUtf16[32];
		size_t nameLen = ConvertUtf8ToUtf16(nameUtf16, sizeof(nameUtf16), desc->name);
		int32_t ret = CE_E_POINTER;
		if (regRef) {
			ret = regRef->AddMethod(desc->id, nameUtf16, nameLen,
			                        desc->argCount, desc->attributes);
		}
		if (ret != CE_S_OK)
			return ret;
	}

	return CE_S_OK;
}

int32_t VitaJSExtObject::CheckAndClearPropertyDirty(uint32_t propIndex, int32_t *outDirty)
{
	VitaJSExtPropertyDesc *desc = GetPropertyDesc(propIndex);
	if (desc == NULL)
		return CE_E_ACCESSDENIED;
	if (desc->isReadOnly != 0)
		return CE_E_ACCESSDENIED;
	if (desc->isDirty != 0) {
		desc->isDirty = 0;
		*outDirty = 1;
	} else {
		*outDirty = 0;
	}
	return CE_S_OK;
}

int32_t VitaJSExtObject::SetPropertyDirty(uint32_t propIndex, uint8_t dirty)
{
	VitaJSExtPropertyDesc *desc = GetPropertyDesc(propIndex);
	if (desc == NULL)
		return CE_E_ACCESSDENIED;
	if (desc->isReadOnly != 0)
		return CE_E_ACCESSDENIED;
	desc->isDirty = dirty;
	return CE_S_OK;
}

size_t VitaJSExtObject::Utf8ToUtf16(uint16_t *dst, size_t dstBytes, const char *src)
{
	return ConvertUtf8ToUtf16(dst, dstBytes, src);
}

size_t VitaJSExtObject::Utf16ToUtf8(char *dst, size_t dstBytes, const uint16_t *src)
{
	return ConvertUtf16ToUtf8(dst, dstBytes, src);
}

} /* namespace SceWebCore */
