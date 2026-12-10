/*
 * The AVC decoder's properties.
 */
#include "be_avcdec_property.h"

BeAvcMemBlockTypeProperty::~BeAvcMemBlockTypeProperty()
{
	Clear();
}

BeAvcMemBlockTypeProperty::BeAvcMemBlockTypeProperty()
{
	m_name = "avc-memblock-type";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcMemBlockTypeProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT32;
	values[0].value.uint32Value = SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW;
	values[1].type = BE_PROPERTY_TYPE_UINT32;
	values[1].value.uint32Value = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW;
	return BeProperty::Set("avc-memblock-type", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAvcMemBlockTypeProperty::Set(uint32_t type)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT32;
	value.value.uint32Value = type;
	return BeProperty::Set("avc-memblock-type", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcInitWithUnmapMemProperty::~BeAvcInitWithUnmapMemProperty()
{
	Clear();
}

BeAvcInitWithUnmapMemProperty::BeAvcInitWithUnmapMemProperty()
{
	m_name = "avc-initwith-unmapmem";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcInitWithUnmapMemProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_UINT8;
	values[0].value.uint8Value = 1;
	values[1].type = BE_PROPERTY_TYPE_UINT8;
	values[1].value.uint8Value = 0;
	return BeProperty::Set("avc-initwith-unmapmem", BE_PROPERTY_KIND_LIST, values, 2);
}

bool BeAvcInitWithUnmapMemProperty::Set(uint8_t flag)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_UINT8;
	value.value.uint8Value = flag;
	return BeProperty::Set("avc-initwith-unmapmem", BE_PROPERTY_KIND_VALUE, &value, 1);
}

BeAvcAuInsertWaitProperty::~BeAvcAuInsertWaitProperty()
{
	Clear();
}

BeAvcAuInsertWaitProperty::BeAvcAuInsertWaitProperty()
{
	m_name = "avc-au-insert-wait";
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcAuInsertWaitProperty::SetSupported()
{
	BePropertyValue values[2];

	values[0].type = BE_PROPERTY_TYPE_INT32;
	values[0].value.int32Value = 0;
	values[1].type = BE_PROPERTY_TYPE_INT32;
	values[1].value.int32Value = 600000;
	return BeProperty::Set("avc-au-insert-wait", BE_PROPERTY_KIND_RANGE, values, 2);
}

bool BeAvcAuInsertWaitProperty::Set(int32_t wait)
{
	BePropertyValue value;

	value.type = BE_PROPERTY_TYPE_INT32;
	value.value.int32Value = wait;
	return BeProperty::Set("avc-au-insert-wait", BE_PROPERTY_KIND_VALUE, &value, 1);
}
