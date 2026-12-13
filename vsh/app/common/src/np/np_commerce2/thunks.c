/*
 * SceNpCommerce2: forwarding functions of Sony's source files: each calls the reader its file uses
 * and returns its result.
 */

#include "np_commerce2_internal.h"

int npCommerce2ReadDateItem0x2c_81010B14(const NpCommerce2Item *result, NpCommerce2DateItem *item)
{
	return npCommerce2ReadDateItem0x2c(result, item);
}

int npCommerce2ReadDateItem0x2c_810115FC(const NpCommerce2Item *result, NpCommerce2DateItem *item)
{
	return npCommerce2ReadDateItem0x2c(result, item);
}

int npCommerce2ReadDateItem0x2c_810116FA(const NpCommerce2Item *result, NpCommerce2DateItem *item)
{
	return npCommerce2ReadDateItem0x2c(result, item);
}

int npCommerce2ReadDateItem0x2c_810117FC(const NpCommerce2Item *result, NpCommerce2DateItem *item)
{
	return npCommerce2ReadDateItem0x2c(result, item);
}

int npCommerce2ReadDateItem0x2c_810119A0(const NpCommerce2Item *result, NpCommerce2DateItem *item)
{
	return npCommerce2ReadDateItem0x2c(result, item);
}

int npCommerce2ReadDateItem0x2c_81012BD6(const NpCommerce2Item *result, NpCommerce2DateItem *item)
{
	return npCommerce2ReadDateItem0x2c(result, item);
}

int npCommerce2ReadCountItem0x2f_81010BEC(const NpCommerce2Item *result, NpCommerce2CountItem *item)
{
	return npCommerce2ReadCountItem0x2f(result, item);
}

int npCommerce2ReadCountItem0x2f_81011604(const NpCommerce2Item *result, NpCommerce2CountItem *item)
{
	return npCommerce2ReadCountItem0x2f(result, item);
}

int npCommerce2ReadCountItem0x2f_81011702(const NpCommerce2Item *result, NpCommerce2CountItem *item)
{
	return npCommerce2ReadCountItem0x2f(result, item);
}

int npCommerce2ReadCountItem0x2f_810118B0(const NpCommerce2Item *result, NpCommerce2CountItem *item)
{
	return npCommerce2ReadCountItem0x2f(result, item);
}

int npCommerce2ReadCountItem0x2f_810119A8(const NpCommerce2Item *result, NpCommerce2CountItem *item)
{
	return npCommerce2ReadCountItem0x2f(result, item);
}

int npCommerce2ReadEntry0x16_81014D62(const NpCommerce2Item *result, int index, NpCommerce2Entry *entry)
{
	return npCommerce2ReadEntry0x16(result, index, entry);
}

int npCommerce2ReadRecord0x30_81011C24(const NpCommerce2Item *result, NpCommerce2Record0x30 *record)
{
	return npCommerce2ReadRecord0x30(result, record);
}

int npCommerce2ReadRecord0x30_81012CE8(const NpCommerce2Item *result, NpCommerce2Record0x30 *record)
{
	return npCommerce2ReadRecord0x30(result, record);
}

int npCommerce2ReadRecord0x30_81014AA2(const NpCommerce2Item *result, NpCommerce2Record0x30 *record)
{
	return npCommerce2ReadRecord0x30(result, record);
}

int npCommerce2ReadRecord0x30_8101690C(const NpCommerce2Item *result, NpCommerce2Record0x30 *record)
{
	return npCommerce2ReadRecord0x30(result, record);
}

int npCommerce2ReadCountedText0x37_81011D84(const NpCommerce2Item *result, int index, NpCommerce2CountedText *item)
{
	return npCommerce2ReadCountedText0x37(result, index, item);
}

int npCommerce2ReadCountedText0x37_81014A92(const NpCommerce2Item *result, int index, NpCommerce2CountedText *item)
{
	return npCommerce2ReadCountedText0x37(result, index, item);
}

int npCommerce2ReadCountedText0x37_810168FC(const NpCommerce2Item *result, int index, NpCommerce2CountedText *item)
{
	return npCommerce2ReadCountedText0x37(result, index, item);
}

int npCommerce2ReadTextItem0x39_81011FC8(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextValueItem *item)
{
	return npCommerce2ReadTextItem0x39(result, index, item);
}

int npCommerce2ReadItem0x32_81012F80(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	return npCommerce2ReadItem0x32(result, item);
}

int npCommerce2ReadCount0x33_81013012(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	return npCommerce2ReadCount0x33(result, item);
}

int npCommerce2ReadItem0x32_81013A22(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	return npCommerce2ReadItem0x32(result, item);
}

int npCommerce2ReadCount0x33_81013A2A(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	return npCommerce2ReadCount0x33(result, item);
}

int npCommerce2ReadEntry0x16_8100D8E4(const NpCommerce2Item *result, int index, NpCommerce2Entry *entry)
{
	return npCommerce2ReadEntry0x16(result, index, entry);
}

int npCommerce2ReadTextItem0x39_81014A9A(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextValueItem *item)
{
	return npCommerce2ReadTextItem0x39(result, index, item);
}

int npCommerce2ReadTextItem0x39_81016904(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextValueItem *item)
{
	return npCommerce2ReadTextItem0x39(result, index, item);
}

int npCommerce2ReadItem0x58Of_810118A2(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	return npCommerce2ReadItem0x58(&result->commonData, (const char *)result->commonData.data, result->commonData.data_size, item);
}

int npCommerce2ReadItem0x58Of_810119B0(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	return npCommerce2ReadItem0x58(&result->commonData, (const char *)result->commonData.data, result->commonData.data_size, item);
}

int npCommerce2StartShellSlot_8101848C(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_81018494(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_8101849C(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_810184A4(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_810184AC(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_810184B4(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_810184BC(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_810184C4(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_810184CC(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}

int npCommerce2StartShellSlot_8101884A(int slotId, void *request)
{
	return npCommerce2StartShellSlot(slotId, request);
}
